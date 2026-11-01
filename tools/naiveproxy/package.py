"""Package only reviewed pilot files and verify every ZIP member by readback."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parent
FILES = [
    'README.md', 'VERIFICATION.md', 'assets.lock.json', 'fetch.py',
    'create_config.py', 'run_client.py', 'run_server.py', 'test_config.py',
    'test_loopback.py', 'test_windows.py', 'package.py',
    'verification/linux-loopback.json', 'verification/windows-smoke.json',
]


def digest(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    files = list(FILES)
    lock = json.loads((ROOT / 'assets.lock.json').read_text(encoding='utf-8'))
    for asset in lock['assets']:
        name = 'bin/' + asset['filename']
        if digest((ROOT / name).read_bytes()) != asset['sha256']:
            raise ValueError('Binary checksum mismatch: ' + name)
        files.append(name)
        licenses = sorted((ROOT / 'bin' / 'licenses' / asset['role']).glob('*'))
        if not licenses:
            raise ValueError('Missing licenses: ' + asset['role'])
        files.extend(p.relative_to(ROOT).as_posix() for p in licenses if p.is_file())
    output = args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    prefix = 'SELFVPS-NaiveProxy-pilot/'
    hashes = {}
    with zipfile.ZipFile(output, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as archive:
        for name in files:
            data = (ROOT / name).read_bytes()
            hashes[prefix + name] = digest(data)
            archive.writestr(prefix + name, data)
    with zipfile.ZipFile(output) as archive:
        if archive.testzip() is not None or set(archive.namelist()) != set(hashes):
            raise ValueError('ZIP inventory/CRC mismatch')
        for name, expected in hashes.items():
            if digest(archive.read(name)) != expected:
                raise ValueError('ZIP readback mismatch: ' + name)
    checksum = digest(output.read_bytes())
    output.with_suffix(output.suffix + '.sha256').write_text(
        checksum + '  ' + output.name + '\n', encoding='ascii')
    audit = {'archive': output.name, 'sha256': checksum, 'bytes': output.stat().st_size,
             'verifiedMembers': len(hashes), 'memberSha256': hashes,
             'includesPrivateProfilesOrKeys': False,
             'scope': 'Standalone pilot; no Amnezia integration or VPS deployment'}
    output.with_suffix('.audit.json').write_text(json.dumps(audit, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({k: v for k, v in audit.items() if k != 'memberSha256'}, indent=2))


if __name__ == '__main__':
    main()
