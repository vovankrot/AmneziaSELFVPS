"""Generate a separate Naive client + authenticated Caddy config, no deployment."""
import argparse
import ipaddress
import json
from pathlib import Path
import re
import secrets
from urllib.parse import quote


def create(directory, domain, email, listen_port=1080, server_port=443):
    domain = domain.strip().lower().encode('idna').decode('ascii')
    if (len(domain) > 253 or '.' not in domain or
        not all(re.fullmatch(r'[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?', p) for p in domain.split('.'))):
        raise ValueError('Use a fully qualified server domain')
    try:
        ipaddress.ip_address(domain)
    except ValueError:
        pass
    else:
        raise ValueError('Use a domain with a valid TLS certificate, not an IP address')
    if not re.fullmatch(r'[A-Za-z0-9._+%-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}', email):
        raise ValueError('Invalid certificate contact email')
    if not all(1 <= p <= 65535 for p in (listen_port, server_port)):
        raise ValueError('Port outside 1..65535')
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=False)
    try:
        directory.chmod(0o700)
    except OSError:
        pass
    user = 'selfvps'
    password = secrets.token_urlsafe(32)
    config = {'listen': f'socks://127.0.0.1:{listen_port}',
              'proxy': f'https://{quote(user, safe="")}:{quote(password, safe="")}@{domain}:{server_port}'}
    (directory / 'client.json').write_text(json.dumps(config, indent=2) + '\n', encoding='utf-8')
    caddy = f'''{{
    admin off
    persist_config off
    order forward_proxy before respond
}}
:{server_port}, {domain}:{server_port} {{
    tls {email}
    forward_proxy {{
        basic_auth {user} {password}
        hide_ip
        hide_via
        probe_resistance
    }}
    respond "Service available" 200
}}
'''
    (directory / 'Caddyfile').write_text(caddy, encoding='utf-8')
    for path in directory.iterdir():
        try:
            path.chmod(0o600)
        except OSError:
            pass
    return directory


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', required=True)
    parser.add_argument('--domain', required=True)
    parser.add_argument('--email', required=True)
    parser.add_argument('--listen-port', type=int, default=1080)
    parser.add_argument('--server-port', type=int, default=443)
    args = parser.parse_args()
    print('Created private configs:', create(args.directory, args.domain, args.email,
                                             args.listen_port, args.server_port))
