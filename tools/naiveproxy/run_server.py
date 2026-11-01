"""Run the reviewed Linux Caddy in the foreground; never install/restart a service."""
import argparse
import os
from pathlib import Path
import subprocess

from run_client import reviewed_binary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('config', type=Path)
    parser.add_argument('--validate', action='store_true')
    args = parser.parse_args()
    if os.name == 'nt':
        parser.error('Use Linux/WSL for this reviewed server binary')
    path = args.config.resolve(strict=True)
    binary = reviewed_binary('linux-server')
    env = os.environ.copy()
    # Match the defensive MPTCP-off policy discussed in the upstream review.
    # This changes only the new child process, not the OS or other services.
    env['GODEBUG'] = env.get('GODEBUG', '') + ',multipathtcp=0'
    raise SystemExit(subprocess.call([str(binary), 'validate' if args.validate else 'run',
                                      '--config', str(path), '--adapter', 'caddyfile'], env=env))


if __name__ == '__main__':
    main()
