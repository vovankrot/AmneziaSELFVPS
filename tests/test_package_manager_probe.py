"""Run the shipped SSH script with tool failures, then feed its output to Qt's parser."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BASH = r'C:\Program Files\Git\bin\bash.exe'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--parser', type=Path, required=True)
binary = parser.parse_args().parser.resolve()
script = ROOT / 'client/server_scripts/check_server_is_busy.sh'

cases = [
    ('free', 'apt-get', 1, None, 'free'),
    ('noisy-free', 'apt-get', 1, None, 'free'),
    ('busy-dpkg', 'apt-get', 0, None, 'busy'),
    ('busy-dnf', 'dnf', 0, None, 'busy'),
    ('busy-yum', 'yum', 0, None, 'busy'),
    ('busy-zypper', 'zypper', 0, None, 'busy'),
    ('busy-pacman', 'pacman', 0, None, 'busy'),
    ('pgrep-error-fallback-busy', 'apt-get', 2, 'dpkg', 'busy'),
    ('pgrep-error-fallback-free', 'apt-get', 2, 'sshd', 'free'),
    ('ps-only-busy', 'apt-get', None, '/usr/bin/apt-get', 'busy'),
    ('ps-only-truncated-name', 'apt-get', None, 'unattended-upgr', 'busy'),
    ('ps-only-free', 'apt-get', None, 'sshd', 'free'),
    ('ps-failed', 'apt-get', None, 'FAIL', 'unknown'),
    ('missing-tools', 'apt-get', None, None, 'unknown'),
    ('unsupported-manager', None, 1, None, 'unknown'),
]

for name, manager, pgrep_rc, ps_output, expected in cases:
    with tempfile.TemporaryDirectory(prefix='selfvps-busy-') as temp:
        folder = Path(temp)
        tools = {}
        if manager:
            tools[manager] = 'exit 0'
        if pgrep_rc is not None:
            tools['pgrep'] = f'exit {pgrep_rc}'
        if ps_output is not None:
            tools['ps'] = 'exit 2' if ps_output == 'FAIL' else f"printf '%s\\n' '{ps_output}'"
            tools['awk'] = 'exec /usr/bin/awk "$@"'
        for tool, body in tools.items():
            (folder / tool).write_text('#!/bin/bash\n' + body + '\n', newline='\n')
        # A controlled PATH keeps tests independent of local package processes.
        result = subprocess.run([BASH, '-c',
            'fixture=$(cygpath -u "$1"); script=$(cygpath -u "$2"); '
            'export PATH="$fixture"; '
            + ("printf 'SSH warning\\n' >&2; printf 'Welcome banner\\n'; " if name == 'noisy-free' else '')
            + 'source "$script"', 'test', folder.as_posix(), script.as_posix()],
            capture_output=True, text=True, timeout=10)
        parsed = subprocess.check_output([str(binary), '--parse-busy'],
            input=result.stdout + result.stderr, text=True).strip()
        assert parsed == expected, (name, parsed, result.stdout, result.stderr)
        assert (result.returncode == 0) == (expected != 'unknown'), (name, result.returncode)
        print('PASS:', name)

# A transport failure/truncation must never authorize installation or cause busy retries.
for output, expected in [
    ('', 'unknown'), ('SSH warning', 'unknown'), ('ps not installed', 'unknown'),
    ('SERVER_FR', 'unknown'), ('warning SERVER_FREE text', 'unknown'),
    ('SERVER_FREE\nSERVER_BUSY\n', 'unknown'), ('SERVER_FREE\nSERVER_FREE\n', 'unknown'),
    ('SERVER_FREE\nSERVER_PROBE_UNKNOWN\n', 'unknown'),
    ('sshd warning\nSERVER_FREE\r\n', 'free'),
]:
    parsed = subprocess.check_output([str(binary), '--parse-busy'], input=output, text=True).strip()
    assert parsed == expected, (output, parsed)
print('PASS: truncated, noisy and contradictory SSH replies')
