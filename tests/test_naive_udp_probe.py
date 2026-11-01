"""Failure/success checks for the actual asynchronous C++ SOCKS UDP probe."""
import os
from pathlib import Path
import socket
import socketserver
import struct
import subprocess
import threading

ROOT = Path(__file__).resolve().parents[1]

def receive(sock, size):
    data = b''
    while len(data) < size:
        part = sock.recv(size-len(data))
        if not part: raise EOFError()
        data += part
    return data

class Fixture(socketserver.BaseRequestHandler):
    def handle(self):
        assert receive(self.request, 3) == bytes.fromhex('050100')
        self.request.sendall(bytes.fromhex('0500'))
        assert receive(self.request, 10)[:4] == bytes.fromhex('05030001')
        if self.server.mode == 'refused':
            self.request.sendall(bytes.fromhex('050700017f0000010000')); return
        with socket.socket(type=socket.SOCK_DGRAM) as udp:
            udp.bind(('127.0.0.1', 0)); udp.settimeout(4)
            response = bytes.fromhex('0500000100000000' if self.server.mode == 'wildcard' else '050000017f000001') + struct.pack('!H', udp.getsockname()[1])
            # Split reply also exercises asynchronous accumulation of a SOCKS reply.
            self.request.sendall(response[:3]); self.request.sendall(response[3:])
            packet, peer = udp.recvfrom(4096)
            assert packet[:10] == bytes.fromhex('00000001010101010035')
            answer = bytearray(packet); answer[12] |= 128
            if self.server.mode == 'wrong-token': answer[10] ^= 255
            if self.server.mode in ('success','wildcard'): udp.sendto(answer, peer)
            elif self.server.mode == 'wrong-token': udp.sendto(answer, peer)
            elif self.server.mode == 'wrong-peer':
                with socket.socket(type=socket.SOCK_DGRAM) as other: other.sendto(answer, peer)
            self.request.settimeout(4)
            try: self.request.recv(1)
            except socket.timeout: pass

def main():
    env = os.environ.copy(); env['PATH'] = 'C:/Qt/6.8.3/msvc2022_64/bin;' + env['PATH']
    exe = ROOT/'build/naiveproxy-regressions/Release/naiveproxy-regressions.exe'
    for mode in ('success', 'wildcard', 'refused', 'wrong-token', 'wrong-peer', 'timeout'):
        with socketserver.ThreadingTCPServer(('127.0.0.1', 0), Fixture) as server:
            server.daemon_threads = True; server.mode = mode
            threading.Thread(target=server.serve_forever, daemon=True).start()
            try:
                result = subprocess.run([str(exe),'--udp-probe',str(server.server_address[1]),'1.1.1.1','53'],
                                        capture_output=True,env=env,timeout=6)
                assert (result.returncode == 0) == (mode in ('success','wildcard')), (mode, result.stderr)
                print('PASS:', mode, flush=True)
            finally: server.shutdown()

if __name__ == '__main__': main()
