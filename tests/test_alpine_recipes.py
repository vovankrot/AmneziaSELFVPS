"""Validate updated recipe packages and real configure scripts in a disposable WSL chroot.

Requires the official Alpine 3.24.3 minirootfs archive, its SHA256 file and
Xray Linux amd64 release archive in --assets. Does not create interfaces,
change routes/firewall, start Docker, or run services on the host.
"""
import argparse
import hashlib
import io
import os
from pathlib import Path
import re
import subprocess
import tarfile
import uuid

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--assets', type=Path, required=True)
args = parser.parse_args()
archive = args.assets / 'alpine-minirootfs.tar.gz'
assert hashlib.sha256(archive.read_bytes()).hexdigest() == (
    args.assets / 'alpine-minirootfs.sha256').read_text().split()[0]
packages = set()
for dockerfile in (ROOT / 'client/server_scripts').rglob('Dockerfile'):
    content = dockerfile.read_text(encoding='utf-8')
    if 'FROM alpine:3.24.3@sha256:' not in content:
        continue
    for line in content.splitlines():
        if 'apk add ' in line:
            packages.update(x for x in line.split('apk add ', 1)[1].split() if not x.startswith('-'))
assert all(re.fullmatch('[a-z0-9+_.-]+', p) for p in packages)

shell = r'''#!/bin/bash
set -euo pipefail
export PATH=/usr/share/easy-rsa:$PATH
export XRAY_LOCATION_ASSET=/usr/bin
curl -fL --connect-timeout 20 --max-time 90 https://github.com/cbeuw/Cloak/releases/download/v2.8.0/ck-server-linux-amd64-v2.8.0 -o /usr/bin/ck-server
chmod +x /usr/bin/ck-server
curl -fL --connect-timeout 20 --max-time 90 https://github.com/shadowsocks/shadowsocks-rust/releases/download/v1.18.1/shadowsocks-v1.18.1.x86_64-unknown-linux-musl.tar.xz -o /selfvps-tests/shadowsocks.tar.xz
tar -Jxf /selfvps-tests/shadowsocks.tar.xz -C /usr/bin
ssserver --version
git clone --depth 1 --branch 0.9.5 https://github.com/3proxy/3proxy.git /selfvps-tests/3proxy
cd /selfvps-tests/3proxy
ln -s Makefile.Linux Makefile
if ! make -j2 >/selfvps-tests/3proxy-build.log 2>&1; then cat /selfvps-tests/3proxy-build.log; exit 1; fi
test -x bin/3proxy
echo 'PASS: 3proxy source builds on Alpine 3.24 / GCC 15'
cd /
easyrsa --version
openvpn --version | head -n 2
ip6tables --version
wg --version
unzip -o /selfvps-tests/Xray-linux-64.zip xray -d /usr/bin >/dev/null
chmod +x /usr/bin/xray
xray version | head -n 1
mkdir -p /opt/amnezia/xray /opt/amnezia/ssxray /opt/amnezia/openvpn
export XRAY_SERVER_PORT=44433 XRAY_SITE_NAME=www.example.com
export XRAY_KCP_MTU=1200 XRAY_KCP_TTI=20 XRAY_KCP_UPLINK=20 XRAY_KCP_DOWNLINK=20
export XRAY_KCP_CONGESTION=false XRAY_KCP_READ_BUFFER=2 XRAY_KCP_WRITE_BUFFER=2
export XRAY_FINALMASK_BLOCK=''
bash /selfvps-tests/xray/configure_container.sh
old_uuid=$(cat /opt/amnezia/xray/xray_uuid.key)
old_mask=$(cat /opt/amnezia/xray/xray_salamander.key)
export XRAY_FINALMASK_BLOCK=', "finalmask": {"udp": [{"type": "salamander", "settings": {"password": "temporary-test-mask"}}]}'
bash /selfvps-tests/xray/configure_container.sh
test "$old_uuid" = "$(cat /opt/amnezia/xray/xray_uuid.key)"
test "$old_mask" = "$(cat /opt/amnezia/xray/xray_salamander.key)"
echo 'PASS: Xray mKCP and FinalMask configure + persistent keys'
bash /selfvps-tests/xray_reality/configure_container.sh
old_uuid=$(cat /opt/amnezia/xray/xray_uuid.key)
old_private=$(cat /opt/amnezia/xray/xray_private.key)
old_public=$(cat /opt/amnezia/xray/xray_public.key)
bash /selfvps-tests/xray_reality/configure_container.sh
test "$old_uuid" = "$(cat /opt/amnezia/xray/xray_uuid.key)"
test "$old_private" = "$(cat /opt/amnezia/xray/xray_private.key)"
test "$old_public" = "$(cat /opt/amnezia/xray/xray_public.key)"
echo 'PASS: Xray REALITY/XHTTP configure + persistent keys'
export SSXRAY_SERVER_PORT=44434 SSXRAY_CIPHER=2022-blake3-aes-256-gcm
bash /selfvps-tests/ssxray/configure_container.sh
# Validate without loading geoip databases or starting a listener.
unzip -o /selfvps-tests/Xray-linux-64.zip geoip.dat -d /usr/bin >/dev/null
xray run -test -config /opt/amnezia/ssxray/server.json
echo 'PASS: SSXray configure'
export OPENVPN_PORT=44435 OPENVPN_TRANSPORT_PROTO=udp
export OPENVPN_SUBNET_IP=10.8.1.0 OPENVPN_SUBNET_MASK=255.255.255.0
export OPENVPN_CIPHER=AES-256-GCM OPENVPN_HASH=SHA256 OPENVPN_TLS_AUTH=''
export OPENVPN_ADDITIONAL_SERVER_CONFIG=''
for recipe in openvpn openvpn_cloak openvpn_shadowsocks; do
  for ncp in '' ncp-disable; do
    export OPENVPN_NCP_DISABLE="$ncp"
    bash /selfvps-tests/$recipe/configure_container.sh
    if ! openvpn --config /opt/amnezia/openvpn/server.conf --show-ciphers >/selfvps-tests/openvpn-options.log 2>&1; then
      cat /selfvps-tests/openvpn-options.log
      exit 1
    fi
  done
done
echo 'PASS: OpenVPN config options with and without legacy NCP setting'
mkdir -p /selfvps-tests/pki-check
cd /selfvps-tests/pki-check
export EASYRSA_BATCH=1 EASYRSA_REQ_CN=SELFVPS-test EASYRSA_ALGO=ec EASYRSA_CURVE=prime256v1
easyrsa init-pki
easyrsa build-ca nopass
easyrsa gen-req AmneziaReq nopass
easyrsa sign-req server AmneziaReq
easyrsa gen-crl
openvpn --genkey secret /selfvps-tests/pki-check/ta.key
test -s pki/issued/AmneziaReq.crt && test -s pki/crl.pem
echo 'PASS: EasyRSA CA, request, signing, CRL and OpenVPN key generation'
'''

stream = io.BytesIO()
with tarfile.open(fileobj=stream, mode='w') as bundle:
    with tarfile.open(archive) as source:
        for member in source:
            bundle.addfile(member, source.extractfile(member) if member.isfile() else None)
    for name in ('xray', 'xray_reality', 'ssxray', 'openvpn', 'openvpn_cloak', 'openvpn_shadowsocks'):
        bundle.add(ROOT / f'client/server_scripts/{name}/configure_container.sh',
                   arcname=f'selfvps-tests/{name}/configure_container.sh')
    bundle.add(args.assets / 'Xray-linux-64.zip', arcname='selfvps-tests/Xray-linux-64.zip')
    data = shell.encode()
    info = tarfile.TarInfo('selfvps-tests/run.sh')
    info.size = len(data)
    bundle.addfile(info, io.BytesIO(data))

# All stages run in one WSL invocation; no dependency on /tmp persisting across WSL shutdown.
test_root = '/tmp/selfvps-alpine-test-' + uuid.uuid4().hex
command = (f'set -eu; mkdir -p {test_root}; '
           f'tar -xf - -C {test_root}; cp /etc/resolv.conf {test_root}/etc/resolv.conf; '
           f'mknod -m 666 {test_root}/dev/null c 1 3; '
           f'mknod -m 666 {test_root}/dev/random c 1 8; '
           f'mknod -m 666 {test_root}/dev/urandom c 1 9; '
           f'chroot {test_root} /bin/sh -c "apk add --no-cache ' + ' '.join(sorted(packages)) +
           ' && /bin/bash /selfvps-tests/run.sh"')
result = subprocess.run(['C:/Windows/System32/wsl.exe', '-d', 'Ubuntu', '--cd', '/', '-u', 'root',
                         '--', 'sh', '-c', command], input=stream.getvalue(),
                        env=dict(os.environ, PATH=r'C:\Windows\System32'),
                        capture_output=True, timeout=240)
(args.assets / 'alpine-recipe-test.log').write_bytes(result.stdout + result.stderr)
print(result.stdout.decode(errors='replace')[-6000:])
print(result.stderr.decode(errors='replace')[-3000:])
assert result.returncode == 0, result.returncode
