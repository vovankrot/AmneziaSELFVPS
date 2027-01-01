"""Record reviewed binaries. Run deliberately after changing a dependency.
Verification never calls this generator automatically.
"""
from pathlib import Path
import hashlib, json, re, subprocess
root=Path(__file__).resolve().parents[1]
server='client/server_scripts/mieru/mita.tar.gz'
entries=[dict(path=server,sha256=hashlib.sha256((root/server).read_bytes()).hexdigest(),
              source='https://github.com/enfein/mieru/tree/v3.41.0',
              revision='v3.41.0 + tools/mieru/build_server.py',architecture='linux-amd64',
              toolchain='go1.27.3',license='GPL-3.0')]
submodule=subprocess.check_output(['git','-C',str(root/'client/3rd-prebuilt'),'rev-parse','HEAD'],text=True).strip()
for directory in ['deploy/prebuilt-selfvps/windows/x64','deploy/prebuilt-selfvps/android','client/3rd-prebuilt/deploy-prebuilt/windows/x64']:
    for path in sorted((root/directory).rglob('*')):
        if not path.is_file() or path.suffix not in ('.exe','.dll','.sys','.so','.inf','.cat','.aar'): continue
        data=path.read_bytes(); digest=hashlib.sha256(data).hexdigest()
        rel=path.relative_to(root).as_posix()
        own=directory.startswith('deploy/')
        toolchain=re.search(rb'go1\.\d+\.\d+',data)
        source='https://github.com/amnezia-vpn/3rd-prebuilt'
        revision=submodule; license='See upstream source and deploy/license'
        if own:
            if path.name.startswith('mullvad-split-tunnel.'):
                source='https://github.com/mullvad/mullvadvpn-app-binaries/tree/main/x86_64-pc-windows-msvc/split-tunnel'; revision='1.3.0.0; source 0a0eb97f67d1dbcb3d08bda66d3b24f465d95475'; license='GPL-3.0 / MPL-2.0; bundled licenses/mullvad-split-tunnel'
            elif 'anytls/' in rel:
                source='https://github.com/anytls/anytls-go'; revision='2012ef89768409f45437f1c06a7af5f6eea402ad + tools/anytls-security/patch.py'; license='Upstream repository does not contain a LICENSE file at this revision; review before public distribution'
            elif 'mieru/' in rel:
                source='https://github.com/enfein/mieru'; revision='v3.41.0 (adc9a97a613353578f06784b2cd61f3816e4cc69) + tools/mieru/patch_local_udp.py; Go 1.27.3'; license='GPL-3.0-or-later; see mieru/LICENSE'
            elif 'naiveproxy/' in rel:
                source='https://github.com/klzgrad/naiveproxy'; revision='v154.0.8037.49-5; official Windows x64 release'; license='BSD-3-Clause; see naiveproxy/LICENSE'
            elif 'hysteria/' in rel:
                source='https://github.com/HyNetworks/hysteria'; revision='2.14.1 (9e099131c474a699d2c310bab676d0d717c497f0)'; license='MIT'
            elif path.name == 'amnezia_xray.dll':
                source='https://github.com/amnezia-vpn/amnezia-xray-bindings'; revision='f9871bb9344e69a61865b9a2efba029e125ec980 + XTLS/Xray-core v26.12.22 (cb0b20ee851d) + legacy outbound and Salamander normalization + tools/xray-core-compat (public-address VLESS/mKCP/Salamander guard)'; license='GPL-3.0 (bindings); MPL-2.0 (Xray core)'
            elif path.name == 'libxray.aar':
                source='https://github.com/amnezia-vpn/amnezia-libxray'; revision='e8cc06d7427251fa549093e7cc32c28b0f5fbafa + XTLS/Xray-core v26.12.22 (cb0b20ee851d) + legacy outbound and Salamander normalization + tools/xray-core-compat (public-address VLESS/mKCP/Salamander guard)'; license='MIT (wrapper); MPL-2.0 (Xray core)'
            elif rel.endswith('tunnel.dll'):
                source='https://github.com/amnezia-vpn/amneziawg-windows'; revision='3.0.2'; license='MIT'
            else:
                source='https://github.com/amnezia-vpn/amneziawg-android'; revision='3.0.1'; license='Apache-2.0 / bundled upstream licenses'
            path.with_name(path.name+'.sha256').write_text(digest+'\n')
        entries.append(dict(path=rel,sha256=digest,source=source,revision=revision,
            architecture='android-multi-abi' if path.suffix == '.aar' else 'arm64-v8a' if '/android/' in rel else 'windows-x64',
            toolchain=toolchain.group().decode() if toolchain else 'Not embedded; inherited audited binary snapshot',license=license))
blobs={'sys':'a3b826300e48acc385cbc8fe94fb138b6cf4ca20','inf':'cb1339196acbcb02ceebfef7cb8a965c7deed8b8','cat':'7e8c568d76c493d0871a8864326e4c9d1093dfaa'}
for entry in entries:
    if entry['path'].startswith('deploy/') and Path(entry['path']).name.startswith('mullvad-split-tunnel.'):
        entry['upstreamGitBlobSha1']=blobs[Path(entry['path']).suffix[1:]]
(root/'deploy/prebuilt-selfvps/manifest.json').write_text(json.dumps({'formatVersion':1,'files':entries},indent=2)+'\n')
print(f'Recorded {len(entries)} files. Review source metadata before publishing.')
