# Windows Xray binding

Sources: `amnezia-vpn/amnezia-xray-bindings` commit
`f9871bb9344e69a61865b9a2efba029e125ec980` (GPL-3.0).
`go.mod`/`go.sum` pin the official XTLS/Xray-core 26.10.21 release commit
`1b1647cd9ddf` and its dependencies (core: MPL-2.0).

`compat.go` preserves old SELFVPS Salamander profiles: their formerly ignored
`packetSize` field must not select the new, incompatible Gecko wire format.
The six exported C functions retain the existing Amnezia ABI.

The build prepares the shared core patch in `../xray-core-compat`: it preserves
public-address VLESS/mKCP/plain Salamander profiles rejected by new upstream.
See that directory for the exact scope, source verification and security meaning.

Build with Go's pinned 1.27.3 toolchain and a MinGW x64 compiler:

```powershell
./tools/xray-bindings/build.ps1 -Compiler /path/to/gcc.exe
```

Builds only the overlay DLL. Does not install it, restart services or update the
manifest automatically. Review the SHA-256 in `deploy/prebuilt-selfvps/manifest.json`
after changing/rebuilding a dependency. The current source copy is the
corresponding source for the shipped modified binding.

Transport verification: `tests/test_xray_interop.py` runs isolated DLL processes
over loopback, including old/new interoperability for mKCP, Salamander,
REALITY/XHTTP, REALITY/Vision and Shadowsocks 2022. No system tunnel is involved.
