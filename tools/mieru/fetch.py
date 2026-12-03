"""Fetch upstream reference and license; build_client.py restores the patched client."""
import hashlib
import io
import json
from pathlib import Path
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[2]
def verified(data, expected):
    if hashlib.sha256(data).hexdigest() != expected: raise ValueError('SHA-256 mismatch')
    return data
def main():
    lock=json.loads(Path(__file__).with_name('assets.lock.json').read_text(encoding='utf-8'))
    asset=next(a for a in lock['assets'] if a['role']=='windows-client')
    folder=ROOT/'deploy/prebuilt-selfvps/windows/x64/mieru'; folder.mkdir(parents=True,exist_ok=True)
    reference=(ROOT/'.local/mieru'/lock['version']); reference.mkdir(parents=True,exist_ok=True)
    binary=reference/'windows-mieru.exe'
    if binary.exists(): verified(binary.read_bytes(),asset['sha256'])
    else:
        data=verified(urllib.request.urlopen(asset['url'],timeout=60).read(),asset['archive_sha256'])
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            if archive.namelist().count(asset['member']) != 1: raise ValueError('Unexpected archive')
            binary.write_bytes(verified(archive.read(asset['member']),asset['sha256']))
    notice=folder/'LICENSE'
    if notice.exists(): verified(notice.read_bytes(),lock['license_sha256'])
    else: notice.write_bytes(verified(urllib.request.urlopen(lock['license_url'],timeout=30).read(),lock['license_sha256']))
    bundled=folder/'mieru.exe'
    if bundled.exists(): verified(bundled.read_bytes(),lock['client_build']['sha256'])
    print('Verified upstream Mieru '+lock['version']+' reference and license; run build_client.py to restore patched product binary')
if __name__ == '__main__': main()
