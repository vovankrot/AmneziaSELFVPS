"""Linux/WSL: real Naive HTTPS/QUIC + Caddy, no TUN, routes or OS trust changes."""
import argparse
import concurrent.futures
import contextlib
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
import time

PAYLOAD = bytes(range(256)) * 4096
ROOT = Path(__file__).resolve().parent


def port():
    with socket.socket() as tcp, socket.socket(type=socket.SOCK_DGRAM) as udp:
        tcp.bind(('127.0.0.1', 0))
        value = tcp.getsockname()[1]
        udp.bind(('127.0.0.1', value))
        return value


def command(args, **kwargs):
    result = subprocess.run(args, capture_output=True, timeout=35, **kwargs)
    if result.returncode:
        raise RuntimeError(f'{Path(args[0]).name} failed ({result.returncode})')
    return result


def certificates(folder):
    command(['openssl', 'req', '-x509', '-newkey', 'rsa:2048', '-nodes',
             '-keyout', 'ca.key', '-out', 'ca.pem', '-days', '1',
             '-subj', '/CN=SELFVPS temporary loopback CA',
             '-addext', 'basicConstraints=critical,CA:TRUE'], cwd=folder)
    command(['openssl', 'req', '-newkey', 'rsa:2048', '-nodes', '-keyout', 'leaf.key',
             '-out', 'leaf.csr', '-subj', '/CN=localhost'], cwd=folder)
    (folder / 'leaf.ext').write_text('subjectAltName=DNS:localhost,IP:127.0.0.1\n'
                                    'basicConstraints=critical,CA:FALSE\n'
                                    'extendedKeyUsage=serverAuth\n')
    command(['openssl', 'x509', '-req', '-in', 'leaf.csr', '-CA', 'ca.pem',
             '-CAkey', 'ca.key', '-CAcreateserial', '-out', 'leaf.pem', '-days', '1',
             '-extfile', 'leaf.ext'], cwd=folder)


@contextlib.contextmanager
def running(args, folder, label, listen_port, env):
    with (folder / (label + '.log')).open('wb') as log:
        proc = subprocess.Popen(args, cwd=folder, env=env, stdout=log, stderr=log)
        try:
            deadline = time.monotonic() + 12
            while True:
                if proc.poll() is not None:
                    raise RuntimeError(label + ' exited before startup')
                try:
                    with socket.create_connection(('127.0.0.1', listen_port), timeout=.2):
                        break
                except OSError:
                    if time.monotonic() > deadline:
                        raise RuntimeError(label + ' startup timed out')
                    time.sleep(.05)
            yield proc
        finally:
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait(timeout=5)


class Origin(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'

    def do_GET(self):
        self.send_response(200)
        self.send_header('Content-Length', str(len(PAYLOAD)))
        self.end_headers()
        self.wfile.write(PAYLOAD)

    def do_POST(self):
        size = int(self.headers['Content-Length'])
        assert size <= len(PAYLOAD)
        digest = hashlib.sha256(self.rfile.read(size)).hexdigest().encode()
        self.send_response(200)
        self.send_header('Content-Length', str(len(digest)))
        self.end_headers()
        self.wfile.write(digest)

    def log_message(self, *args):
        pass


def net_events(path):
    for line in path.read_text(errors='replace').splitlines():
        try:
            event = json.loads(line.rstrip(','))
        except json.JSONDecodeError:
            continue
        if isinstance(event, dict):
            event = event.get('event', event)
            if 'type' in event:
                yield event


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--report', type=Path)
    args = parser.parse_args()
    naive = (ROOT / 'bin/naive-linux-amd64').resolve()
    caddy = (ROOT / 'bin/caddy-naive-linux-amd64').resolve()
    for binary in (naive, caddy):
        binary.chmod(0o755)
    checks = []

    def passed(label):
        checks.append(label)
        print('PASS', label, flush=True)

    with tempfile.TemporaryDirectory(prefix='selfvps-naive-') as temp, contextlib.ExitStack() as stack:
        folder = Path(temp)
        certificates(folder)
        plain = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Origin)
        secure = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Origin)
        tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        tls.load_cert_chain(folder / 'leaf.pem', folder / 'leaf.key')
        secure.socket = tls.wrap_socket(secure.socket, server_side=True)
        for server in (plain, secure):
            server.daemon_threads = True
            threading.Thread(target=server.serve_forever, daemon=True).start()
            stack.callback(server.server_close)
            stack.callback(server.shutdown)
        env = os.environ.copy()
        env.update(XDG_DATA_HOME=str(folder / 'data'), XDG_CONFIG_HOME=str(folder / 'config'),
                   SSL_CERT_FILE=str(folder / 'ca.pem'), SSL_CERT_DIR=str(folder / 'empty-ca-dir'))
        env['GODEBUG'] = env.get('GODEBUG', '') + ',multipathtcp=0'
        for key in ('HTTP_PROXY', 'HTTPS_PROXY', 'ALL_PROXY', 'http_proxy', 'https_proxy', 'all_proxy'):
            env.pop(key, None)
        (folder / 'empty-ca-dir').mkdir()
        (folder / 'empty-ca.pem').write_text('')
        from create_config import create
        production = create(folder / 'production-profile', 'vpn.example.com', 'operator@example.com')
        adapted = json.loads(command([str(caddy), 'adapt', '--config', str(production / 'Caddyfile'),
                                      '--adapter', 'caddyfile'], env=env).stdout)
        def objects(value):
            if isinstance(value, dict):
                yield value
                for child in value.values():
                    yield from objects(child)
            elif isinstance(value, list):
                for child in value:
                    yield from objects(child)
        handlers = [item for item in objects(adapted) if item.get('handler') == 'forward_proxy']
        assert len(handlers) == 1 and handlers[0]['auth_credentials']
        assert 'probe_resistance' in handlers[0]
        assert not handlers[0].get('disable_insecure_upstreams_check')
        assert adapted['admin']['disabled']
        passed('generated production Caddyfile parsed, authenticated and probe-resistant')
        upload = folder / 'upload.bin'
        upload.write_bytes(PAYLOAD)
        expected = hashlib.sha256(PAYLOAD).hexdigest().encode()
        server_port = port()
        caddyfile = folder / 'Caddyfile'
        caddyfile.write_text(f'''{{
    admin off
    auto_https off
    persist_config off
    servers {{
        protocols h1 h2 h3
    }}
}}
https://127.0.0.1:{server_port} {{
    bind 127.0.0.1
    tls "{folder / 'leaf.pem'}" "{folder / 'leaf.key'}"
    route {{
        forward_proxy {{
            basic_auth pilot test-only-password
            hide_ip
            hide_via
            probe_resistance
            ports {plain.server_port} {secure.server_port}
            acl {{
                allow 127.0.0.1
                deny all
            }}
        }}
        respond "Service available" 200
    }}
}}
''')
        command([str(caddy), 'validate', '--config', str(caddyfile), '--adapter', 'caddyfile'], env=env)
        passed('Caddy configuration validation')
        stack.enter_context(running([str(caddy), 'run', '--config', str(caddyfile),
                                     '--adapter', 'caddyfile'], folder, 'server', server_port, env))
        curl_base = ['curl', '--disable', '--silent', '--show-error', '--fail', '--max-time', '7',
                     '--noproxy', '', '--cacert', str(folder / 'ca.pem')]
        probe = command(curl_base + [f'https://127.0.0.1:{server_port}/'], env=env)
        assert probe.stdout == b'Service available'
        passed('unauthenticated website fallback')

        for protocol in ('https', 'quic'):
            for label, trusted, password in (('good', True, 'test-only-password'),
                                              ('bad-auth', True, 'incorrect-password'),
                                              ('untrusted-tls', False, 'test-only-password')):
                listen_port = port()
                config = folder / f'{protocol}-{label}.json'
                netlog = folder / f'{protocol}-{label}-netlog.json'
                config.write_text(json.dumps({'listen': f'socks://127.0.0.1:{listen_port}',
                    'proxy': f'{protocol}://pilot:{password}@127.0.0.1:{server_port}',
                    'log-net-log': str(netlog)}))
                client_env = dict(env)
                if not trusted:
                    client_env['SSL_CERT_FILE'] = str(folder / 'empty-ca.pem')
                with running([str(naive), str(config)], folder, protocol + '-' + label,
                             listen_port, client_env):
                    proxy_args = ['--proxy', f'socks5h://127.0.0.1:{listen_port}']
                    url = f'http://127.0.0.1:{plain.server_port}/'
                    if label != 'good':
                        result = subprocess.run(curl_base + proxy_args + [url],
                                                capture_output=True, timeout=12, env=env)
                        assert result.returncode != 0 and result.stdout != PAYLOAD
                        passed(protocol + '/' + label + ' refused')
                        continue
                    assert command(curl_base + proxy_args + [url], env=env).stdout == PAYLOAD
                    passed(protocol + '/1 MiB download integrity')
                    assert command(curl_base + proxy_args + ['--data-binary', '@' + str(upload), url], env=env).stdout == expected
                    passed(protocol + '/1 MiB upload integrity')
                    secure_url = f'https://127.0.0.1:{secure.server_port}/'
                    assert command(curl_base + proxy_args + [secure_url], env=env).stdout == PAYLOAD
                    passed(protocol + '/inner HTTPS certificate verified')
                    def download(_):
                        return command(curl_base + proxy_args + [url], env=env).stdout == PAYLOAD
                    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
                        assert all(pool.map(download, range(4)))
                    passed(protocol + '/4 concurrent streams')
                    denied = subprocess.run(curl_base + proxy_args + ['http://127.0.0.1:1/'],
                                            capture_output=True, timeout=12, env=env)
                    assert denied.returncode != 0
                    passed(protocol + '/unapproved destination port refused')
                    with socket.create_connection(('127.0.0.1', listen_port), timeout=2) as sock:
                        sock.sendall(b'\x05\x01\x00')
                        assert sock.recv(2) == b'\x05\x00'
                        sock.sendall(b'\x05\x03\x00\x01\x7f\x00\x00\x01\x00\x00')
                        assert sock.recv(10)[1] == 7
                    passed(protocol + '/SOCKS UDP explicitly unsupported')
                events = list(net_events(netlog))
                headers = [h.lower() for e in events for h in e.get('params', {}).get('headers', [])
                           if isinstance(h, str)]
                if not any(h.startswith('padding:') for h in headers):
                    print('NetLog diagnostics:', len(events), 'events;',
                          sorted({h.split(':', 1)[0] for h in headers if not h.startswith(':')}),
                          'header names;', 'padding text present=', 'padding' in netlog.read_text().lower(),
                          'record keys=', sorted(events[0]) if events else [],
                          'parameter key samples=', [sorted(e.get('params', {})) for e in events[:6]])
                assert any(h.startswith('padding:') for h in headers), 'Naive padding negotiation absent'
                passed(protocol + '/Naive padding negotiated')
    report = {'checks': checks, 'passed': len(checks), 'systemChanges': False,
              'scope': 'Linux WSL localhost, official binaries; no public server or Windows TUN test'}
    if args.report:
        args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'{len(checks)} checks passed; no routes, services, firewall or system CA changed')


if __name__ == '__main__':
    main()
