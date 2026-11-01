"""Fetch only the reviewed, hash-locked pilot binaries; installs no services."""
import hashlib
import io
import json
import os
from pathlib import Path
import tarfile
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parent


def sha(data):
    return hashlib.sha256(data).hexdigest()


def fetch():
    lock = json.loads((ROOT / 'assets.lock.json').read_text(encoding='utf-8'))
    dest = ROOT / 'bin'
    dest.mkdir(exist_ok=True)
    for asset in lock['assets']:
        target = dest / asset['filename']
        if target.exists() and sha(target.read_bytes()) == asset['sha256']:
            print('Verified', asset['role'], asset['version'])
            continue
        request = urllib.request.Request(asset['url'], headers={'User-Agent': 'SELFVPS-NaiveProxy-pilot'})
        with urllib.request.urlopen(request, timeout=90) as response:
            data = response.read(64 * 1024 * 1024 + 1)
        if len(data) > 64 * 1024 * 1024 or sha(data) != asset['archive_sha256']:
            raise ValueError('Archive SHA-256 mismatch: ' + asset['role'])
        entries = []
        if asset['url'].endswith('.zip'):
            with zipfile.ZipFile(io.BytesIO(data)) as archive:
                entries = [(name, archive.read(name)) for name in archive.namelist()
                           if not name.endswith('/') and
                           (Path(name).name == asset['member_basename'] or
                            Path(name).name.lower().startswith(('license', 'copying')))]
        else:
            with tarfile.open(fileobj=io.BytesIO(data), mode='r:xz') as archive:
                entries = [(member.name, archive.extractfile(member).read())
                           for member in archive.getmembers() if member.isfile() and
                           (Path(member.name).name == asset['member_basename'] or
                            Path(member.name).name.lower().startswith(('license', 'copying')))]
        binaries = [blob for name, blob in entries if Path(name).name == asset['member_basename']]
        if len(binaries) != 1 or sha(binaries[0]) != asset['sha256']:
            raise ValueError('Binary SHA-256 mismatch: ' + asset['role'])
        target.write_bytes(binaries[0])
        if os.name != 'nt':
            target.chmod(0o755)
        licenses = dest / 'licenses' / asset['role']
        licenses.mkdir(parents=True, exist_ok=True)
        for name, blob in entries:
            if Path(name).name != asset['member_basename']:
                (licenses / Path(name).name).write_bytes(blob)
        print('Fetched and verified', asset['role'], asset['version'])


if __name__ == '__main__':
    fetch()
