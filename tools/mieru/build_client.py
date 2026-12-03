"""Build the pinned client with the local-UDP bind patch, no system installation."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
import urllib.request
from patch_local_udp import apply

ROOT=Path(__file__).resolve().parents[2]
SOURCE_SHA='a8a0db1bcc20673de858ee03244b48ed46082c4c08d4c783b3aa1cbe059497ab'
def main():
    lock=json.loads(Path(__file__).with_name('assets.lock.json').read_text(encoding='utf-8'))
    folder=(ROOT/'.local/mieru'/lock['version']); archive=folder/'source.tar.gz'
    if not archive.exists():
        archive.parent.mkdir(parents=True,exist_ok=True)
        archive.write_bytes(urllib.request.urlopen('https://api.github.com/repos/enfein/mieru/tarball/v3.40.0',timeout=60).read())
    if hashlib.sha256(archive.read_bytes()).hexdigest()!=SOURCE_SHA: raise ValueError('Pinned source archive SHA-256 mismatch')
    source=Path(tempfile.mkdtemp(prefix='client-source-',dir=folder))
    with tarfile.open(archive) as tar:
        for member in tar.getmembers():
            relative=Path(*Path(member.name).parts[1:])
            target=(source/relative).resolve()
            if not target.is_relative_to(source.resolve()): raise ValueError('Archive path escapes source directory')
            if member.isfile():
                target.parent.mkdir(parents=True,exist_ok=True)
                target.write_bytes(tar.extractfile(member).read())
    apply(source)
    env=os.environ.copy(); env['CGO_ENABLED']='0'; env['GOMODCACHE']=str(ROOT/'.local/go-mod')
    env['GOTOOLCHAIN']='go1.27.3'
    go=shutil.which('go'); assert go,'Go is required'
    def run(*args): subprocess.run([go,*args],cwd=source,env=env,check=True)
    run('fmt','./pkg/socks5')
    run('vet','./pkg/socks5')
    run('test','./pkg/socks5','-timeout','120s')
    output=source/'mieru.exe'
    run('build','-trimpath','-buildvcs=false','-ldflags=-s -w','-o',str(output),'./cmd/mieru')
    digest=hashlib.sha256(output.read_bytes()).hexdigest()
    lock=json.loads(Path(__file__).with_name('assets.lock.json').read_text(encoding='utf-8'))
    if digest!=lock['client_build']['sha256']: raise ValueError('Built client differs from reviewed binary; product binary was not replaced')
    shutil.copyfile(output,ROOT/'deploy/prebuilt-selfvps/windows/x64/mieru/mieru.exe')
    report={'upstreamVersion':'v3.40.0','upstreamCommit':'9812207bb8aefc3dd4dcc6a5ce268bf5e28b6c54',
            'sourceArchiveSha256':SOURCE_SHA,'patch':'tools/mieru/patch_local_udp.py','sha256':digest,
            'toolchain':subprocess.check_output([go,'version'],text=True,env=env).strip(),
            'validation':'go fmt/vet/test pkg/socks5; full upstream container suite not run (local Docker Engine unavailable)'}
    (folder/'client-build-report.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,indent=2))
if __name__=='__main__': main()
