"""Loopback transport checks for the actual old/new Xray binding DLLs.

No TUN, WFP, system routes or remote servers are used. Each DLL runs in its
own child process. REALITY's camouflage target is an ephemeral local TLS server.
"""
import argparse
import base64
import contextlib
import ctypes
import datetime
import json
from pathlib import Path
import socket
import socketserver
import ssl
import struct
import subprocess
import sys
import tempfile
import threading
import time
import uuid


def worker(dll, config, ready):
    lib = ctypes.CDLL(str(Path(dll).resolve()))
    lib.amnezia_xray_configure.argtypes = [ctypes.c_char_p]
    lib.amnezia_xray_configure.restype = ctypes.c_void_p
    lib.amnezia_xray_free.argtypes = [ctypes.c_void_p]
    for name in ('amnezia_xray_start', 'amnezia_xray_stop'):
        getattr(lib, name).restype = ctypes.c_void_p
    def check(error):
        if error:
            message = ctypes.string_at(error).decode(errors='replace')
            lib.amnezia_xray_free(error)
            raise RuntimeError(message)
    # Exercise the callback ABI as well as the six public export names.
    callback_type = ctypes.CFUNCTYPE(None, ctypes.c_size_t, ctypes.c_void_p)
    callback = callback_type(lambda fd, ctx: None)
    lib.amnezia_xray_setsockcallback.argtypes = [callback_type, ctypes.c_void_p]
    lib.amnezia_xray_setsockcallback.restype = ctypes.c_void_p
    check(lib.amnezia_xray_setsockcallback(callback, None))
    check(lib.amnezia_xray_configure(Path(config).read_bytes()))
    check(lib.amnezia_xray_start())
    Path(ready).write_text('ready')
    sys.stdin.readline()
    check(lib.amnezia_xray_stop())


def port():
    # Windows reserves some UDP ranges independently of TCP (Hyper-V/WSL).
    for _ in range(100):
        with socket.socket() as sock, socket.socket(type=socket.SOCK_DGRAM) as udp:
            sock.bind(('127.0.0.1', 0))
            number = sock.getsockname()[1]
            try:
                udp.bind(('127.0.0.1', number))
                return number
            except OSError:
                continue
    raise RuntimeError('No free TCP+UDP loopback port found')


@contextlib.contextmanager
def running_dll(dll, config, folder, label):
    config_path = folder / f'{label}.json'
    ready = folder / f'{label}.ready'
    config_path.write_text(json.dumps(config))
    with (folder / f'{label}.log').open('w') as log:
        proc = subprocess.Popen([sys.executable, __file__, '--worker', str(dll),
                                 str(config_path), str(ready)], stdin=subprocess.PIPE,
                                stdout=log, stderr=log, text=True)
        try:
            deadline = time.monotonic() + 15
            while not ready.exists():
                if proc.poll() is not None or time.monotonic() > deadline:
                    raise RuntimeError((folder / f'{label}.log').read_text())
                time.sleep(.05)
            yield
        except BaseException:
            log.flush()
            print(f'{label} log:\n' + (folder / f'{label}.log').read_text(), file=sys.stderr)
            raise
        finally:
            if proc.poll() is None:
                try:
                    proc.communicate('\n', timeout=8)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
                    raise RuntimeError(f'{label}: DLL stop hung')
            if proc.returncode != 0:
                raise RuntimeError((folder / f'{label}.log').read_text())


class Echo(socketserver.BaseRequestHandler):
    def handle(self):
        try:
            while data := self.request.recv(65536):
                self.request.sendall(data)
        except ConnectionResetError:
            pass


class TlsTarget(socketserver.BaseRequestHandler):
    def handle(self):
        try:
            with self.server.context.wrap_socket(self.request, server_side=True) as conn:
                conn.recv(4096)
                conn.sendall(b'HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n')
        except (ssl.SSLError, OSError):
            pass


def receive(sock, size):
    value = b''
    while len(value) < size:
        part = sock.recv(size - len(value))
        assert part, 'Connection closed before echo completed'
        value += part
    return value


def socks_echo(socks_port, echo_port):
    with socket.create_connection(('127.0.0.1', socks_port), timeout=10) as sock:
        sock.sendall(b'\x05\x01\x00')
        assert receive(sock, 2) == b'\x05\x00'
        sock.sendall(b'\x05\x01\x00\x01\x7f\x00\x00\x01' + struct.pack('!H', echo_port))
        reply = receive(sock, 4)
        assert reply[:2] == b'\x05\x00', reply
        receive(sock, (4 if reply[3] == 1 else 16) + 2)
        payload = b'SELFVPS loopback transport verification\0' * 2048
        sock.sendall(payload)
        assert receive(sock, len(payload)) == payload


def configs(mode, server_port, socks_port, tls_port, echo_port):
    from cryptography.hazmat.primitives.asymmetric import x25519
    from cryptography.hazmat.primitives import serialization
    user = str(uuid.uuid4())
    server_stream = {'network': 'kcp', 'kcpSettings': {'mtu': 1200, 'tti': 20,
                     'uplinkCapacity': 20, 'downlinkCapacity': 20, 'congestion': False,
                     'readBufferSize': 2, 'writeBufferSize': 2}}
    client_stream = json.loads(json.dumps(server_stream))
    if mode == 'salamander':
        mask = {'udp': [{'type': 'salamander', 'settings': {'password': 'loopback-only',
                                                         'packetSize': '100-200'}}]}
        server_stream['finalmask'] = mask
        client_stream['finalmask'] = mask
    if mode.startswith('reality'):
        key = x25519.X25519PrivateKey.generate()
        encode = lambda raw: base64.urlsafe_b64encode(raw).decode().rstrip('=')
        private = encode(key.private_bytes(serialization.Encoding.Raw,
                                          serialization.PrivateFormat.Raw, serialization.NoEncryption()))
        public = encode(key.public_key().public_bytes(serialization.Encoding.Raw,
                                                       serialization.PublicFormat.Raw))
        network = 'xhttp' if mode == 'reality-xhttp' else 'tcp'
        server_stream = {'network': network, 'security': 'reality', 'realitySettings': {
            'dest': f'127.0.0.1:{tls_port}', 'serverNames': ['localhost'],
            'privateKey': private, 'shortIds': ['0123456789abcdef']}}
        client_stream = {'network': network, 'security': 'reality', 'realitySettings': {
            'serverName': 'localhost', 'fingerprint': 'chrome', 'publicKey': public,
            'shortId': '0123456789abcdef'}}
        if network == 'xhttp':
            for stream in (server_stream, client_stream):
                stream['xhttpSettings'] = {'path': '/selfvps-test', 'mode': 'packet-up'}
    flow = 'xtls-rprx-vision' if mode == 'reality-vision' else ''
    inbound = {'listen': '127.0.0.1', 'port': server_port, 'protocol': 'vless',
               'settings': {'clients': [{'id': user, 'flow': flow}], 'decryption': 'none'},
               'streamSettings': server_stream}
    outbound = {'protocol': 'vless', 'settings': {'vnext': [{'address': '127.0.0.1',
                'port': server_port, 'users': [{'id': user, 'encryption': 'none', 'flow': flow}]}]},
                'streamSettings': client_stream}
    if mode == 'shadowsocks':
        password = base64.b64encode(bytes(range(32))).decode()
        inbound = {'listen': '127.0.0.1', 'port': server_port, 'protocol': 'shadowsocks',
                   'settings': {'method': '2022-blake3-aes-256-gcm', 'password': password,
                                'network': 'tcp,udp'}}
        outbound = {'protocol': 'shadowsocks', 'settings': {'servers': [
            {'address': '127.0.0.1', 'port': server_port, 'method': '2022-blake3-aes-256-gcm',
             'password': password}]}}
    # New upstream blocks private proxy destinations by default. Authorize only
    # this test's loopback echo endpoint; production templates keep the default.
    server = {'log': {'loglevel': 'info'}, 'inbounds': [inbound],
              'outbounds': [{'protocol': 'freedom', 'settings': {'finalRules': [
                  {'action': 'allow', 'ip': ['127.0.0.1/32'], 'port': str(echo_port)}]}}]}
    client = {'log': {'loglevel': 'info'}, 'inbounds': [{'listen': '127.0.0.1',
              'port': socks_port, 'protocol': 'socks', 'settings': {'udp': True}}],
              'outbounds': [outbound]}
    return server, client


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--new-dll', type=Path, required=True)
    parser.add_argument('--old-dll', type=Path, required=True)
    parser.add_argument('--mode', action='append')
    parser.add_argument('--pair', action='append')
    args = parser.parse_args()
    from cryptography import x509
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import ec
    with tempfile.TemporaryDirectory(prefix='selfvps-xray-interop-') as temp:
        folder = Path(temp)
        key = ec.generate_private_key(ec.SECP256R1())
        name = x509.Name([x509.NameAttribute(x509.NameOID.COMMON_NAME, 'localhost')])
        now = datetime.datetime.now(datetime.timezone.utc)
        cert = (x509.CertificateBuilder().subject_name(name).issuer_name(name)
                .public_key(key.public_key()).serial_number(x509.random_serial_number())
                .not_valid_before(now - datetime.timedelta(minutes=1))
                .not_valid_after(now + datetime.timedelta(hours=1))
                .add_extension(x509.SubjectAlternativeName([x509.DNSName('localhost')]), False)
                .sign(key, hashes.SHA256()))
        (folder / 'cert.pem').write_bytes(cert.public_bytes(serialization.Encoding.PEM))
        (folder / 'key.pem').write_bytes(key.private_bytes(serialization.Encoding.PEM,
            serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
        with socketserver.ThreadingTCPServer(('127.0.0.1', 0), Echo) as echo, \
             socketserver.ThreadingTCPServer(('127.0.0.1', 0), TlsTarget) as tls, \
             contextlib.ExitStack() as cleanup:
            echo.daemon_threads = tls.daemon_threads = True
            tls.context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            tls.context.minimum_version = ssl.TLSVersion.TLSv1_3
            tls.context.set_alpn_protocols(['h2', 'http/1.1'])
            tls.context.load_cert_chain(folder / 'cert.pem', folder / 'key.pem')
            for server in (echo, tls):
                threading.Thread(target=server.serve_forever, daemon=True).start()
                cleanup.callback(server.shutdown)
            for mode in (args.mode or ('mkcp', 'salamander', 'reality-xhttp', 'reality-vision', 'shadowsocks')):
                for label, server_dll, client_dll in (
                    ('new-new', args.new_dll, args.new_dll),
                    ('new-old', args.new_dll, args.old_dll),
                    ('old-new', args.old_dll, args.new_dll),
                    ('old-old', args.old_dll, args.old_dll),
                ):
                    if args.pair and label not in args.pair:
                        continue
                    server_port, socks_port = port(), port()
                    server_config, client_config = configs(mode, server_port, socks_port,
                                                           tls.server_address[1], echo.server_address[1])
                    prefix = mode + '-' + label
                    with running_dll(server_dll, server_config, folder, prefix + '-server'), \
                         running_dll(client_dll, client_config, folder, prefix + '-client'):
                        socks_echo(socks_port, echo.server_address[1])
                    print('PASS:', mode, label, flush=True)


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == '--worker':
        worker(*sys.argv[2:])
    else:
        main()
