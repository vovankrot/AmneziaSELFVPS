"""Native Windows client smoke test. Outer TLS/padding interop is tested in WSL."""
import argparse
import concurrent.futures
import contextlib
import datetime
import hashlib
import http.server
import json
import os
from pathlib import Path
import socket
import ssl
import subprocess
import tempfile
import threading

from test_loopback import Origin, PAYLOAD, port, running


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    binary = Path(__file__).resolve().parent / 'bin/naive-windows-amd64.exe'
    checks = []
    with tempfile.TemporaryDirectory(prefix='selfvps-naive-win-') as temp, contextlib.ExitStack() as stack:
        folder = Path(temp)
        server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Origin)
        server.daemon_threads = True
        threading.Thread(target=server.serve_forever, daemon=True).start()
        stack.callback(server.server_close)
        stack.callback(server.shutdown)
        env = os.environ.copy()
        for key in ('HTTP_PROXY', 'HTTPS_PROXY', 'ALL_PROXY', 'http_proxy', 'https_proxy', 'all_proxy'):
            env.pop(key, None)
        relay_port = port()
        relay = folder / 'relay.json'
        relay.write_text(json.dumps({'listen': f'http://pilot:test-only@127.0.0.1:{relay_port}'}))
        stack.enter_context(running([str(binary), str(relay)], folder, 'relay', relay_port, env))
        curl_base = ['curl.exe', '--disable', '--silent', '--show-error', '--fail',
                     '--max-time', '6', '--noproxy', '']
        for label, password in (('good', 'test-only'), ('bad-auth', 'incorrect')):
            socks_port = port()
            config = folder / (label + '.json')
            config.write_text(json.dumps({'listen': f'socks://127.0.0.1:{socks_port}',
                'proxy': f'http://pilot:{password}@127.0.0.1:{relay_port}'}))
            with running([str(binary), str(config)], folder, label, socks_port, env):
                request = curl_base + ['--proxy', f'socks5h://127.0.0.1:{socks_port}',
                                       f'http://127.0.0.1:{server.server_port}/']
                def get(_=0):
                    return subprocess.run(request, capture_output=True, timeout=10, env=env)
                result = get()
                if label == 'good':
                    assert result.returncode == 0 and result.stdout == PAYLOAD
                    checks.append('native Windows SOCKS + authenticated HTTP CONNECT, 1 MiB integrity')
                    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
                        assert all(x.returncode == 0 and x.stdout == PAYLOAD for x in pool.map(get, range(4)))
                    checks.append('native Windows 4 concurrent streams')
                    with socket.create_connection(('127.0.0.1', socks_port), timeout=2) as sock:
                        sock.sendall(b'\x05\x01\x00')
                        assert sock.recv(2) == b'\x05\x00'
                        sock.sendall(b'\x05\x03\x00\x01\x7f\x00\x00\x01\x00\x00')
                        assert sock.recv(10)[1] == 7
                    checks.append('native Windows SOCKS UDP refused')
                else:
                    assert result.returncode != 0
                    checks.append('native Windows bad proxy password refused')
        # Prove the native client rejects an untrusted TLS proxy. No CA installation.
        from cryptography import x509
        from cryptography.hazmat.primitives import hashes, serialization
        from cryptography.hazmat.primitives.asymmetric import rsa
        import ipaddress
        key = rsa.generate_private_key(public_exponent=65537, key_size=2048)
        subject = x509.Name([x509.NameAttribute(x509.NameOID.COMMON_NAME, 'localhost')])
        now = datetime.datetime.now(datetime.timezone.utc)
        cert = (x509.CertificateBuilder().subject_name(subject).issuer_name(subject)
                .public_key(key.public_key()).serial_number(x509.random_serial_number())
                .not_valid_before(now - datetime.timedelta(minutes=1))
                .not_valid_after(now + datetime.timedelta(hours=1))
                .add_extension(x509.SubjectAlternativeName([x509.IPAddress(ipaddress.ip_address('127.0.0.1'))]), False)
                .sign(key, hashes.SHA256()))
        (folder / 'tls.pem').write_bytes(cert.public_bytes(serialization.Encoding.PEM))
        (folder / 'tls.key').write_bytes(key.private_bytes(serialization.Encoding.PEM,
            serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.load_cert_chain(folder / 'tls.pem', folder / 'tls.key')
        tls_server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Origin)
        tls_server.daemon_threads = True
        tls_server.socket = tls.wrap_socket(tls_server.socket, server_side=True)
        threading.Thread(target=tls_server.serve_forever, daemon=True).start()
        stack.callback(tls_server.server_close)
        stack.callback(tls_server.shutdown)
        socks_port = port()
        config = folder / 'untrusted.json'
        config.write_text(json.dumps({'listen': f'socks://127.0.0.1:{socks_port}',
            'proxy': f'https://pilot:test-only@127.0.0.1:{tls_server.server_port}'}))
        with running([str(binary), str(config)], folder, 'untrusted', socks_port, env):
            result = subprocess.run(curl_base + ['--proxy', f'socks5h://127.0.0.1:{socks_port}',
                f'http://127.0.0.1:{server.server_port}/'], capture_output=True, timeout=10, env=env)
            assert result.returncode != 0
            checks.append('native Windows untrusted TLS proxy refused')
    for check in checks:
        print('PASS', check)
    if args.report:
        args.report.write_text(json.dumps({'passed': len(checks), 'checks': checks,
            'scope': 'Windows localhost smoke; positive outer TLS/padding validated separately in WSL'}, indent=2) + '\n')


if __name__ == '__main__':
    main()
