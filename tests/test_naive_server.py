"""WSL-only isolated test of the embedded server configure script and Caddyfile."""
import json
import os
from pathlib import Path
import stat
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BINARY = ROOT / 'tools/naiveproxy/bin/caddy-naive-linux-amd64'
SOURCE = ROOT / 'client/server_scripts/naiveproxy/configure_container.sh'

def main():
    with tempfile.TemporaryDirectory(prefix='selfvps-naive-server-') as temp:
        folder = Path(temp)
        local_bin = folder / 'bin'; local_bin.mkdir()
        (local_bin / 'caddy').symlink_to(BINARY)
        BINARY.chmod(0o755)
        env = os.environ.copy(); env['PATH'] = str(local_bin) + ':' + env['PATH']
        env['GODEBUG'] = 'multipathtcp=0'
        script = SOURCE.read_text().replace('CONFIG_DIR=/opt/amnezia/naiveproxy', f'CONFIG_DIR={folder}/config')
        script = script.replace('$NAIVE_DOMAIN', '8.8.8.8').replace('$NAIVE_PORT', '8443')
        def run(text):
            return subprocess.run(['bash', '-c', text], env=env, capture_output=True, timeout=20)
        result = run(script); assert result.returncode == 0, result.stderr.decode()
        config = folder / 'config'
        password = (config / 'password.key').read_bytes()
        assert len(password.strip()) == 64
        assert stat.S_IMODE((config / 'password.key').stat().st_mode) == 0o600
        assert (config / 'domain').read_text().strip() == '8.8.8.8'
        result = run(script); assert result.returncode == 0, result.stderr.decode()
        assert (config / 'password.key').read_bytes() == password
        result = subprocess.run([str(BINARY), 'adapt', '--config', str(config/'Caddyfile'), '--adapter', 'caddyfile'],
                                capture_output=True, env=env, timeout=10, check=True)
        adapted = json.loads(result.stdout)
        encoded = json.dumps(adapted)
        assert 'forward_proxy' in encoded and 'probe_resistance' in encoded
        issuers = adapted['apps']['tls']['automation']['policies'][0]['issuers']
        assert all(issuer['challenges']['tls-alpn']['disabled'] for issuer in issuers)
        assert all(issuer['profile'] == 'shortlived' for issuer in issuers)
        assert all(server['protocols'] == ['h1', 'h2'] for server in adapted['apps']['http']['servers'].values())
        assert password.strip().decode() in (config/'Caddyfile').read_text()
        invalid = script.replace("DOMAIN='8.8.8.8'", "DOMAIN='bad.example;id'")
        assert run(invalid).returncode != 0
        assert (config/'password.key').read_bytes() == password
        print('PASS: embedded Caddy config, real validation, password retention, private permissions, invalid domain refusal')

if __name__ == '__main__': main()
