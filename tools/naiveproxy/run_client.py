"""Run only the reviewed Naive binary with an authenticated HTTPS loopback profile."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parent


def reviewed_binary(role):
    lock = json.loads((ROOT / 'assets.lock.json').read_text(encoding='utf-8'))
    asset = next(item for item in lock['assets'] if item['role'] == role)
    path = ROOT / 'bin' / asset['filename']
    if not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != asset['sha256']:
        raise ValueError('Reviewed binary missing or modified. Run fetch.py first.')
    if os.name != 'nt':
        path.chmod(0o755)
    return path


def validate_client(config):
    if set(config) != {'listen', 'proxy'}:
        raise ValueError('Pilot accepts only listen and proxy fields; diagnostic/TLS override fields are not allowed')
    listen = urlsplit(config['listen'])
    if (listen.scheme != 'socks' or listen.hostname != '127.0.0.1' or
            not listen.port or listen.username or listen.password or listen.path or listen.query or listen.fragment):
        raise ValueError('SOCKS listener must use 127.0.0.1 with an explicit port')
    proxy = urlsplit(config['proxy'])
    if (proxy.scheme != 'https' or not proxy.hostname or not proxy.username or
            not proxy.password or not proxy.port or proxy.path or proxy.query or proxy.fragment):
        raise ValueError('Pilot requires an authenticated HTTPS proxy with an explicit port')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('config', type=Path)
    args = parser.parse_args()
    path = args.config.resolve(strict=True)
    validate_client(json.loads(path.read_text(encoding='utf-8')))
    binary = reviewed_binary('windows-client' if os.name == 'nt' else 'linux-client')
    print('Starting separate localhost SOCKS client. Stop with Ctrl+C.', flush=True)
    # Credentials stay in the profile, not in the process arguments or console.
    raise SystemExit(subprocess.call([str(binary), str(path)]))


if __name__ == '__main__':
    main()
