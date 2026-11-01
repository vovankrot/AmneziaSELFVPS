"""Native loopback integration of production C++ DNS router, Xray DLL and Naive.
No TUN or OS changes. HTTP CONNECT relay is a disposable local test fixture;
outer HTTPS/padding is tested separately with official Caddy in WSL.
"""
import base64
import concurrent.futures
import contextlib
import http.server
import json
import os
import random
from pathlib import Path
import select
import socket
import socketserver
import struct
import subprocess
import tempfile
import threading
import sys

from test_xray_interop import running_dll, receive
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools/naiveproxy'))
from test_loopback import Origin, PAYLOAD, running

ROOT = Path(__file__).resolve().parents[1]
DNS_ANSWER = socket.inet_aton('203.0.113.7')

def port():
    for _ in range(100):
        number = random.SystemRandom().randint(20000, 59999)
        try:
            with socket.socket() as tcp, socket.socket(type=socket.SOCK_DGRAM) as udp:
                tcp.bind(('127.0.0.1', number)); udp.bind(('127.0.0.1', number))
                return number
        except OSError: pass
    raise RuntimeError('No free test port')


class Dns(socketserver.BaseRequestHandler):
    def handle(self):
        size = struct.unpack('!H', receive(self.request, 2))[0]
        query = receive(self.request, size)
        self.server.queries.append(query)
        answer = query[:2] + b'\x81\x80\x00\x01\x00\x01\x00\x00\x00\x00' + query[12:]
        answer += b'\xc0\x0c\x00\x01\x00\x01\x00\x00\x00\x3c\x00\x04' + DNS_ANSWER
        self.request.sendall(struct.pack('!H', len(answer)) + answer)


class Relay(socketserver.StreamRequestHandler):
    def handle(self):
        line = self.rfile.readline().decode().split()
        headers = {}
        while True:
            value = self.rfile.readline()
            if value in (b'\r\n', b'\n', b''): break
            key, _, val = value.decode().partition(':')
            headers[key.lower()] = val.strip()
        if headers.get('proxy-authorization') != 'Basic ' + base64.b64encode(b'pilot:test-only').decode():
            self.request.sendall(b'HTTP/1.1 407 Proxy Authentication Required\r\nContent-Length: 0\r\n\r\n')
            return
        if len(line) != 3 or line[0] != 'CONNECT': return
        target = line[1]
        self.server.targets.append(target)
        if target == '1.1.1.1:53':
            dest = self.server.dns_port
        elif target == f'127.0.0.1:{self.server.origin_port}':
            dest = self.server.origin_port
        else: return
        with socket.create_connection(('127.0.0.1', dest), timeout=4) as upstream:
            self.request.sendall(b'HTTP/1.1 200 Connection Established\r\n\r\n')
            while True:
                readable, _, _ = select.select([self.request, upstream], [], [], 5)
                if not readable: return
                for source in readable:
                    data = source.recv(65536)
                    if not data: return
                    (upstream if source is self.request else self.request).sendall(data)


def auth(sock):
    sock.sendall(b'\x05\x01\x02'); assert receive(sock, 2) == b'\x05\x02'
    sock.sendall(b'\x01\x05pilot\x09test-only'); assert receive(sock, 2) == b'\x01\x00'


def main():
    binary = ROOT / 'build/naiveproxy-regressions/Release/naiveproxy-regressions.exe'
    env = os.environ.copy(); env['PATH'] = 'C:/Qt/6.8.3/msvc2022_64/bin;' + env['PATH']
    checks = []
    with tempfile.TemporaryDirectory(prefix='selfvps-naive-bridge-') as temp, contextlib.ExitStack() as stack:
        folder = Path(temp)
        def server(cls, handler):
            srv = cls(('127.0.0.1', 0), handler); srv.daemon_threads = True
            threading.Thread(target=srv.serve_forever, daemon=True).start()
            stack.callback(srv.server_close); stack.callback(srv.shutdown)
            return srv
        origin = server(http.server.ThreadingHTTPServer, Origin)
        dns = server(socketserver.ThreadingTCPServer, Dns); dns.queries = []
        relay = server(socketserver.ThreadingTCPServer, Relay)
        relay.targets = []; relay.dns_port = dns.server_address[1]; relay.origin_port = origin.server_port
        upstream_port = port(); front_port = port()
        profile = folder / 'naive.json'
        profile.write_text(json.dumps({'listen': f'socks://127.0.0.1:{upstream_port}',
            'proxy': f'http://pilot:test-only@127.0.0.1:{relay.server_address[1]}'}))
        stack.enter_context(running([str(ROOT / 'deploy/prebuilt-selfvps/windows/x64/naiveproxy/naive.exe'), str(profile)], folder, 'naive', upstream_port, env))
        path = folder / 'router.json'
        subprocess.run([str(binary), '--router', str(upstream_port), str(path)], env=env, check=True)
        config = json.loads(path.read_text())
        config['inbounds'][0]['port'] = front_port
        config['inbounds'][0]['settings']['accounts'] = [{'user': 'pilot', 'pass': 'test-only'}]
        stack.enter_context(running_dll(ROOT / 'deploy/prebuilt-selfvps/windows/x64/amnezia_xray.dll', config, folder, 'bridge'))
        request = ['curl.exe', '--disable', '--silent', '--show-error', '--fail', '--max-time', '6', '--noproxy', '',
                   '--proxy', f'socks5h://pilot:test-only@127.0.0.1:{front_port}', f'http://127.0.0.1:{origin.server_port}/']
        def get(_=0): return subprocess.run(request, capture_output=True, timeout=10)
        result = get(); assert result.returncode == 0 and result.stdout == PAYLOAD, result.stderr
        checks.append('native Xray -> Naive -> HTTP CONNECT: 1 MiB integrity')
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            assert all(r.returncode == 0 and r.stdout == PAYLOAD for r in pool.map(get, range(4)))
        checks.append('four concurrent streams through the production DNS router')
        with socket.create_connection(('127.0.0.1', front_port), timeout=3) as control:
            auth(control)
            control.sendall(b'\x05\x03\x00\x01\x00\x00\x00\x00\x00\x00')
            response = receive(control, 10); assert response[1] == 0
            udp_address = socket.inet_ntoa(response[4:8]); udp_port = struct.unpack('!H', response[8:])[0]
            with socket.socket(type=socket.SOCK_DGRAM) as udp:
                udp.settimeout(4)
                query = b'\x12\x34\x01\x00\x00\x01\x00\x00\x00\x00\x00\x00\x04test\x07example\x00\x00\x01\x00\x01'
                envelope = b'\x00\x00\x00\x01' + socket.inet_aton('172.29.172.254') + struct.pack('!H', 53)
                udp.sendto(envelope + query, (udp_address, udp_port))
                reply, _ = udp.recvfrom(4096)
                assert reply[10:12] == b'\x12\x34' and reply.endswith(DNS_ANSWER)
                assert dns.queries == [query] and '1.1.1.1:53' in relay.targets
                checks.append('UDP DNS rewritten to TCP, through Naive, with verified response')
                before = len(relay.targets)
                udp.sendto(envelope[:8] + struct.pack('!H', 443) + b'blocked UDP', (udp_address, udp_port))
                udp.settimeout(.8)
                try: udp.recvfrom(4096); raise AssertionError('Non-DNS UDP unexpectedly answered')
                except socket.timeout: pass
                assert len(relay.targets) == before
                checks.append('non-DNS UDP blocked before upstream relay')
        print(json.dumps({'passed': len(checks), 'checks': checks,
            'scope': 'Native Windows loopback; no TUN, no public server, outer TLS tested separately in WSL'}, indent=2))


if __name__ == '__main__': main()
