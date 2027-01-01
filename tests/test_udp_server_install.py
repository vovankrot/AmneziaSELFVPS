"""Run host bootstrap with no access to real administrative commands."""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import tarfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SCRIPTS = ROOT / "client/server_scripts"
BASH = r"C:\Program Files\Git\bin\bash.exe" if os.name == "nt" else "/bin/bash"

STUBS = r"""
set -u
PATH=/no-tools
which() { echo "/mock/$1"; }
docker() { :; }
fuser() { :; }
lsof() { :; }
uname() { :; }
systemctl() { echo active; }
fail2ban-server() { :; }
cat() { if [[ $1 == /proc/sys/net/core/rmem_max ]]; then echo "$limit"; fi; }
sudo() {
    case "$1" in
      test) return "$missing";;
      tee) while IFS= read -r line; do echo "$2 $line" >&2; done;;
      *) echo "$*" >&2;;
    esac
}
"""


class ServerPackages(unittest.TestCase):
    def test_udp_bootstrap(self):
        for name in ("amnezia-mieru", "amnezia-xray"):
            script = (SCRIPTS / "install_docker.sh").read_text().replace("$CONTAINER_NAME", name)
            for limit in (212992, 1048576, 67108864):
                for missing in (0, 1):
                    with self.subTest(name=name, limit=limit, missing=missing):
                        setup = f"limit={limit}\nmissing={missing}\n"
                        r = subprocess.run([BASH, "--noprofile", "--norc"], input=STUBS + setup + script,
                                           capture_output=True, text=True, check=True)
                        expected = []
                        if limit < 1048576:
                            expected.append("sysctl -w net.core.rmem_max=1048576")
                            if missing:
                                expected.extend("/etc/sysctl.d/90-amnezia-udp.conf " + line for line in
                                                ("# managed-by: amnezia-bootstrap", "net.core.rmem_max=1048576"))
                        self.assertEqual(r.stderr.splitlines(), expected)

    def test_mieru_package(self):
        package = SCRIPTS / "mieru/mita.tar.gz"
        digest = hashlib.sha256(package.read_bytes()).hexdigest()
        manifest = json.loads((ROOT / "deploy/prebuilt-selfvps/manifest.json").read_text(encoding="utf-8"))
        self.assertIn(digest, [f["sha256"] for f in manifest["files"]
                               if f["path"] == package.relative_to(ROOT).as_posix()])
        self.assertIn(digest, (ROOT / "client/core/controllers/serverController.cpp").read_text(encoding="utf-8"))
        recipe = (SCRIPTS / "mieru/Dockerfile").read_text()
        with tarfile.open(package) as archive:
            self.assertEqual(sorted(archive.getnames()), ["LICENSE", "mita"])
            for name in archive.getnames():
                self.assertTrue(archive.getmember(name).isfile())
                self.assertIn(hashlib.sha256(archive.extractfile(name).read()).hexdigest(), recipe)


if __name__ == "__main__":
    unittest.main()
