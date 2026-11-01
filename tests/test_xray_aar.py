"""Check release AAR ABI coverage, core patch, 16 KiB segments and geo snapshot."""
import argparse
import hashlib
import struct
import zipfile


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--aar', required=True)
parser.add_argument('--baseline', required=True)
args = parser.parse_args()
with zipfile.ZipFile(args.aar) as new, zipfile.ZipFile(args.baseline) as old:
    assert new.testzip() is None
    libraries = [name for name in new.namelist() if name.startswith('jni/') and name.endswith('.so')]
    assert {name.split('/')[1] for name in libraries} == {'arm64-v8a', 'armeabi-v7a', 'x86', 'x86_64'}
    for name in libraries:
        data = new.read(name)
        assert data[:4] == b'\x7fELF' and data[5] == 1
        is64 = data[4] == 2
        offset = struct.unpack_from('<Q' if is64 else '<I', data, 32 if is64 else 28)[0]
        size, count = struct.unpack_from('<HH', data, 54 if is64 else 42)
        loads = 0
        for i in range(count):
            start = offset + i * size
            if struct.unpack_from('<I', data, start)[0] == 1:
                alignment = struct.unpack_from('<Q' if is64 else '<I', data, start + (48 if is64 else 28))[0]
                assert alignment >= 16384, (name, alignment)
                loads += 1
        assert loads and b'selfvpsLegacySalamander' in data, name
        print(f'PASS {name}: compatibility patch, {loads} aligned LOAD segments')
    assets = {name for name in old.namelist() if name.startswith('assets/') and not name.endswith('/')}
    assert assets
    for name in assets:
        assert hashlib.sha256(new.read(name)).digest() == hashlib.sha256(old.read(name)).digest(), name
    assert 'classes.jar' in new.namelist()
    print(f'PASS {len(assets)} baseline assets preserved')
