# Fork-owned prebuilt binaries

Binaries that this fork ships but upstream's `client/3rd-prebuilt` submodule does
not carry. Everything here is layered **on top of** the submodule during staging,
so the submodule itself stays pristine and can be updated from upstream without
conflicts.

`build_installer.ps1` copies the submodule prebuilts first, then overwrites with
whatever is found here (step 5, "Copying prebuilt binaries"). Layout mirrors
`client/3rd-prebuilt/deploy-prebuilt/`, so `windows/x64/foo.exe` lands next to the
client executable.

## Why this exists

The Windows `naiveproxy/` folder contains the unmodified official
NaïveProxy v154.0.8037.49-5 x64 binary and its bundled license. Its archive
and executable hashes are pinned in `tools/naiveproxy/assets.lock.json`;
the launcher also checks the executable SHA-256 before every connection.
It is part of the common Windows installer starting with 5.0.0.38.


`client/3rd-prebuilt` is a submodule pointing at Amnezia's repository. Anything
dropped into its working tree lives only on the machine that put it there — it
cannot be committed to this repository, so a fresh `git clone` produces a build
missing those files. Keeping fork binaries here instead makes the repository
self-contained.

## Contents

| File | Source | Why it is here |
|------|--------|----------------|
| `windows/x64/amnezia_xray.dll` | Official Amnezia bindings plus XTLS/Xray-core 26.12.22 | Sources, pinned Go dependencies and compatibility shim: `tools/xray-bindings`. Preserves the old Salamander wire format for existing profiles. |
| `android/libxray.aar` | Amnezia libxray plus XTLS/Xray-core 26.12.22 | Sources and build recipe: `tools/xray-mobile`. Four ABIs, 16 KiB ELF alignment, preserved geo assets and legacy Salamander compatibility. |
| `windows/x64/mullvad-split-tunnel.sys`, `.inf`, `.cat` | Official Mullvad 1.3.0.0, source `0a0eb97f67d1dbcb3d08bda66d3b24f465d95475` | Signed driver update; client uses the 32-byte sublayer initialization ABI. Installer resets/unloads the old driver before replacement and stages the unchanged catalog through PnPUtil. Licenses and corresponding source URL are bundled in `licenses/mullvad-split-tunnel`. |
| `windows/x64/mullvad-split-tunnel.sys`, `.inf`, `.cat` | Official signed Mullvad 1.3.0.0 | Client supports the new initialization ABI; installer resets and unloads the previous driver before replacement. Bundled licenses and source reference: `licenses/mullvad-split-tunnel`. |
| `windows/x64/tunnel.dll` | [`amneziawg-windows`](https://github.com/amnezia-vpn/amneziawg-windows) v3.1.20260814 | AmneziaWG 3.1 support, including `RandomTrailers` and `DisableCookies`. The submodule's copy is an April 2026 build that predates AWG3 and **rejects** a config containing `HeaderProtectionKey` or `ContentPaddingAddition` outright, killing the tunnel rather than ignoring the keys. |
| `windows/x64/hysteria/hysteria.exe` | [Hysteria 2.14.1](https://github.com/HyNetworks/hysteria/releases/tag/app/v2.14.1), commit `9e099131c474a699d2c310bab676d0d717c497f0` | Windows amd64 release verified against the GitHub release digest; SHA-256 and Go 1.27.5 toolchain recorded in `manifest.json`. |
| `windows/x64/anytls/anytls-client.exe` | AnyTLS | Protocol this fork added; never existed upstream. |
| `android/arm64-v8a/libwg-go.so`, `libwg.so`, `libwg-quick.so` | [`amneziawg-android`](https://github.com/amnezia-vpn/amneziawg-android) v3.0.1, NDK r27c | AmneziaWG 3 for Android. Same story as `tunnel.dll`: the submodule's build has no AWG3 support. `client/cmake/android.cmake` prefers these and warns when falling back. |

## Rebuilding tunnel.dll

Needs Go (1.25+, or any Go with `GOTOOLCHAIN=auto` so it can fetch one) and a
MinGW toolchain. Same command upstream's own Conan recipe uses:

```bash
curl -L -o awg.zip https://github.com/amnezia-vpn/amneziawg-windows/archive/refs/tags/v3.1.20260814.zip
# Pin upstream commit e90531d15802cb976773f3b63443bc281f738ca3.
# manifest.json records the downloaded API source archive digest and DLL digest.
sha256sum awg.zip
unzip -q awg.zip && cd amneziawg-windows-3.1.20260814

export GOOS=windows GOARCH=amd64 CGO_ENABLED=1
export CC=/path/to/mingw64/bin/gcc.exe
export CGO_CFLAGS="-Wall -Wno-unused-function -Wno-switch -DWINVER=0x0601"
export CGO_LDFLAGS="-Wl,--dynamicbase -Wl,--nxcompat -Wl,--export-all-symbols -Wl,--high-entropy-va"

go build -buildmode c-shared -ldflags="-w -s" -trimpath -o tunnel.dll .
```

Sanity-check the result actually speaks AWG3 before shipping it — these strings
are absent from any pre-AWG3 build:

```bash
strings -a tunnel.dll | grep -E "header_protection_key|content_padding_addition"
```

Then drop it in `windows/x64/` and refresh `tunnel.dll.sha256`.

## Rebuilding the Android natives

Needs a Linux host (the `libwg-go` Makefile only knows Go hashes for
`linux-amd64` and macOS) plus the Android NDK r27c and CMake. WSL works. No Go
needed up front — the Makefile downloads and patches its own.

```bash
git clone --depth 1 --recurse-submodules --branch v3.0.1 \
    https://github.com/amnezia-vpn/amneziawg-android.git
cmake -S amneziawg-android/tunnel/tools -B build \
    -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake \
    -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 \
    -DANDROID_PACKAGE_NAME=org.amnezia.vpn \
    -DGRADLE_USER_HOME=build/gradle_user_home \
    -DCMAKE_LIBRARY_OUTPUT_DIRECTORY=build/out
cmake --build build --target libwg-go.so libwg.so libwg-quick.so
$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip --strip-unneeded build/out/*.so
```

`ANDROID_PACKAGE_NAME` is baked into the socket path inside `libwg-go.so`, so it
has to match the app's package.

> If you extract the NDK zip with `python3 -m zipfile`, **don't**. It silently
> drops symlinks — `bin/clang` becomes a text file containing `clang-18` — and
> CMake then reports "C compiler identification is unknown". Use `unzip`, or an
> extractor that handles symlinks and permission bits.

Verify the same way as the Windows build before shipping:

```bash
strings -a libwg-go.so | grep -E "header_protection_key|content_padding_addition"
```

Only `arm64-v8a` is built today, matching the APK this fork ships. The other ABIs
still fall back to the submodule's pre-AWG3 prebuilts, and `android.cmake` emits
a CMake warning when that happens.

## Link libraries and release verification

The current `client/3rd-prebuilt` revision includes tracked Windows OpenSSL
`libcrypto.lib` and `libssl.lib` files. Initialize the submodules before building;
the old note that a clean clone necessarily lacks these libraries is obsolete.

`manifest.json` records the actual SHA-256, source revision, architecture and
available toolchain information for each shipped executable/native library.
`tools/verify-prebuilts.ps1` runs before packaging and rejects changed, missing
or unrecorded binaries. Updating the manifest is a deliberate review step,
not an automatic part of the build. The hardened AnyTLS rebuild procedure is
documented in `tools/anytls-security/README.md`.

Mieru 3.41.0 Windows x64 is built with Go 1.27.3 from pinned upstream source
plus a private local SOCKS UDP bind patch. The Linux Mita build includes UDP receive buffer
and relay shutdown fixes. Restore/build instructions and source/license provenance are
in `tools/mieru/README.md`; all reviewed hashes are in its `assets.lock.json`.
