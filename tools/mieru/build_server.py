"""Build Linux mita with larger UDP receive queues, using the locked Mieru sources."""
import hashlib
import json
import os
import shutil
from pathlib import Path
import subprocess
import tarfile
import tempfile
import urllib.request

ROOT = Path(__file__).resolve().parents[2]


def patch(source):
    mux = source / "pkg/protocol/mux.go"
    code = mux.read_text(encoding="utf-8")
    start = code.index("conn, err := m.packetListenerFactory.ListenPacket(")
    pos = code.index('\t\twg.Done()\n\t\tlog.Infof("Mux is listening', start)
    code = code[:pos] + """		if udp, ok := conn.(*net.UDPConn); ok {
			if err := udp.SetReadBuffer(1 << 20); err != nil {
				log.Warnf("UDP listener receive buffer: %v", err)
			}
		}
""" + code[pos:]
    mux.write_text(code, encoding="utf-8", newline="\n")
    handler = source / "pkg/socks5/handler.go"
    code = handler.read_text(encoding="utf-8")
    for method in ("handleAssociatePacketOverStream", "handleAssociateDatagram"):
        start = code.index("func (s *Server) " + method + "(")
        pos = code.index("\n\n", code.index('udpConn, err := net.ListenUDP("udp", nil)', start))
        code = code[:pos] + """
	if err := udpConn.SetReadBuffer(1 << 20); err != nil {
		log.Warnf("UDP relay receive buffer: %v", err)
	}""" + code[pos:]
    handler.write_text(code, encoding="utf-8", newline="\n")

    # Either half of the relay can fail first. Close the other endpoint to
    # unblock its read and keep only the first error, regardless of Go type.
    relay = source / "pkg/socks5/udp.go"
    code = relay.read_text(encoding="utf-8").replace('\t"sync/atomic"\n', '')
    start = code.index("func RunUDPAssociateLoop(")
    end = code.index("// RunUDPForwardingLoop", start)
    loop = code[start:end].replace("var udpErr atomic.Value", """var udpErr error
	var once sync.Once
	stop := func(err error) {
		once.Do(func() {
			udpErr = err
			udpConn.Close()
			conn.Close()
		})
	}""")
    loop = loop.replace("\t\tdefer udpConn.Close()\n", "")
    loop = loop.replace("if udpErr.Load() == nil {\n\t\t\t\t\tudpErr.Store(err)\n\t\t\t\t}", "stop(err)")
    loop = loop.replace("udpErr.Store(err)", "stop(err)").replace("udpErr.Load().(error)", "udpErr")
    if loop.count("stop(err)") != 4 or "udpErr." in loop:
        raise ValueError("Unexpected Mieru UDP relay source")
    relay.write_text(code[:start] + loop + code[end:], encoding="utf-8", newline="\n")


def main():
    lock = json.loads(Path(__file__).with_name("assets.lock.json").read_text(encoding="utf-8"))
    folder = ROOT / ".local/mieru" / lock["version"]
    archive = folder / "source.tar.gz"
    if not archive.exists():
        folder.mkdir(parents=True, exist_ok=True)
        url = "https://api.github.com/repos/enfein/mieru/tarball/" + lock["version"]
        with urllib.request.urlopen(url, timeout=60) as response:
            data = response.read()
        if hashlib.sha256(data).hexdigest() != lock["client_build"]["source_archive_sha256"]:
            raise ValueError("Downloaded source archive mismatch")
        archive.write_bytes(data)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != lock["client_build"]["source_archive_sha256"]:
        raise ValueError("Source archive mismatch")
    env = dict(os.environ, GOTOOLCHAIN=lock["client_build"]["toolchain"],
               GOMODCACHE=str(ROOT / ".local/go-mod"), CGO_ENABLED="0", GOOS="linux", GOARCH="amd64")
    with tempfile.TemporaryDirectory(dir=folder) as temp:
        with tarfile.open(archive) as tar:
            tar.extractall(temp, filter="data")
        source, = Path(temp).iterdir()
        patch(source)
        shutil.copyfile(Path(__file__).with_name("relay_exit_test.go"), source / "pkg/socks5/relay_exit_test.go")
        host = {k: v for k, v in env.items() if k not in ("GOOS", "GOARCH")}
        subprocess.run(["go", "test", "./pkg/socks5", "-run", "^TestSelfVPSRelayExit$",
                        "-count=20", "-timeout=45s"], cwd=source, env=host, check=True)
        output = folder / "mita-udp"
        for args in (["vet", "./pkg/protocol", "./pkg/socks5"],
                     ["build", "-trimpath", "-buildvcs=false", "-ldflags=-s -w", "-o", str(output), "./cmd/mita"]):
            subprocess.run(["go", *args], cwd=source, env=env, check=True)
        digest = hashlib.sha256(output.read_bytes()).hexdigest()
        print(digest, output)
        with tarfile.open(ROOT / "client/server_scripts/mieru/mita.tar.gz") as package:
            if digest != hashlib.sha256(package.extractfile("mita").read()).hexdigest():
                raise ValueError("Rebuilt server differs from bundled binary")
            if hashlib.sha256(package.extractfile("LICENSE").read()).hexdigest() != lock["license_sha256"]:
                raise ValueError("Bundled license mismatch")


if __name__ == "__main__":
    main()
