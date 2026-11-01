"""Fault-inject the REALITY Dockerfile download step, without a Docker daemon.

Pass the official pinned-release Xray-linux-64.zip with --archive. The actual
sha256sum utility checks it; curl/unzip are replaced with local fixtures.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BASH = r'C:\Program Files\Git\bin\bash.exe'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--archive', type=Path, required=True)
archive = parser.parse_args().archive.resolve()
assert archive.is_file(), archive
fixtures = {
    'uname': '#!/bin/bash\nprintf "%s\\n" "$ARCH"\n',
    'curl': '''#!/bin/bash
set -eu
[ "$SCENARIO" != download-failed ] || exit 22
while [ "$1" != -o ]; do shift; done
if [ "$SCENARIO" = corrupt ]; then
    printf 'corrupt archive' > "$2"
else
    cp "$ARCHIVE" "$2"
fi
''',
    'unzip': '''#!/bin/bash
set -eu
echo unpacked >> "$FIXTURE/calls"
touch "$FIXTURE/bin/xray"
''',
}
for recipe in ('xray', 'xray_reality', 'ssxray'):
    dockerfile = (ROOT / f'client/server_scripts/{recipe}/Dockerfile').read_text()
    start = dockerfile.index('RUN set -eux;')
    step = dockerfile[start:].split('\n\n', 1)[0].removeprefix('RUN ')
    step = step.replace('/root/xray.zip', '$FIXTURE/archive.zip')
    step = step.replace('/usr/bin/', '$FIXTURE/bin/')
    for scenario in ['success', 'corrupt', 'download-failed', 'unsupported-arch', 'wrong-version']:
        with tempfile.TemporaryDirectory(prefix='selfvps-xray-download-') as temp:
            folder = Path(temp)
            (folder / 'bin').mkdir()
            for name, body in fixtures.items():
                (folder / name).write_text(body, encoding='utf-8', newline='\n')
            (folder / 'download.sh').write_text(step + '\n', encoding='utf-8', newline='\n')
            env = dict(os.environ, FIXTURE=folder.as_posix(), ARCHIVE=archive.as_posix(),
                       SCENARIO=scenario, ARCH='mips' if scenario == 'unsupported-arch' else 'x86_64',
                       XRAY_RELEASE='v0.0.0' if scenario == 'wrong-version' else 'v26.10.21')
            result = subprocess.run([BASH, '-c',
                'export FIXTURE="$(cygpath -u "$FIXTURE")" ARCHIVE="$(cygpath -u "$ARCHIVE")"; '
                'export PATH="$FIXTURE:$PATH"; bash "$FIXTURE/download.sh"'],
                env=env, capture_output=True, text=True)
            assert (result.returncode == 0) == (scenario == 'success'), (scenario, result.stdout, result.stderr)
            assert (folder / 'calls').exists() == (scenario == 'success'), 'Untrusted archive reached unzip'
            if scenario == 'success':
                assert not (folder / 'archive.zip').exists(), 'Archive not cleaned up'
            print('PASS:', recipe, scenario)
