"""Compile production Prefs.kt and test concurrent reuse with JVM Android/Keystore doubles.

This tests preference lifecycle and serialization calls, not Android encryption itself.
"""
import os
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
cache = Path(os.environ['USERPROFILE']) / '.gradle/caches/modules-2/files-2.1'
java = Path(os.environ['ProgramFiles']) / 'Java/jdk-21/bin/java.exe'

def jar(module, version=None):
    paths = list((cache / module).rglob('*.jar'))
    if version:
        paths = [p for p in paths if version in p.parts]
    if not paths:
        raise RuntimeError(f'Missing cached compiler dependency: {module}')
    return paths[0]

stdlib = jar('org.jetbrains.kotlin/kotlin-stdlib', '2.0.20')
annotations = jar('org.jetbrains/annotations')
compiler = [jar('org.jetbrains.kotlin/kotlin-compiler-embeddable', '2.0.20'), stdlib,
            jar('org.jetbrains.kotlin/kotlin-script-runtime'), jar('org.jetbrains.kotlin/kotlin-reflect'),
            jar('org.jetbrains.intellij.deps/trove4j'), annotations,
            jar('org.jetbrains.kotlinx/kotlinx-coroutines-core-jvm')]
output = root / 'build-installer/android-prefs-regressions/classes'
output.mkdir(parents=True, exist_ok=True)
sources = list((root / 'tests/android-prefs-regressions').glob('*.kt'))
sources += [root / 'client/android/utils/src/main/kotlin/Prefs.kt']
env = {k.upper(): v for k, v in os.environ.items()}
subprocess.run([str(java), '-cp', os.pathsep.join(map(str, compiler)),
                'org.jetbrains.kotlin.cli.jvm.K2JVMCompiler', '-no-stdlib', '-no-reflect',
                '-jvm-target', '17', '-classpath', os.pathsep.join(map(str, [stdlib, annotations])),
                '-d', str(output), *map(str, sources)], env=env, check=True)
for mode in ('encrypted', 'fallback'):
    subprocess.run([str(java), '-cp', os.pathsep.join(map(str, [output, stdlib])),
                    'org.amnezia.vpn.util.MainKt', mode], env=env, check=True)
