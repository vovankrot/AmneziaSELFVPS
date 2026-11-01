# Android Xray wrapper

Corresponding source for the SELFVPS Android AAR, based on
`amnezia-vpn/amnezia-libxray` commit `e8cc06d7427251fa549093e7cc32c28b0f5fbafa`
(MIT). `go.mod`/`go.sum` pin official Xray core 26.10.21, commit `1b1647cd9ddf`
(MPL-2.0), and all dependencies. Local changes are in `xray/compat.go` and
`xray/xray.go`: load JSON through a reader and preserve the old Salamander
meaning of profiles with an ignored `packetSize` value.

The shared local module replacement in `../xray-core-compat` also preserves
public-address VLESS/mKCP/plain Salamander profiles. `build.ps1` prepares this
verified core copy before compiling; the module cache remains unmodified.

`build.ps1` uses Go 1.27.3, NDK r27c and the pinned gomobile version. It builds
all four Android ABIs with 16 KiB ELF segment alignment. Existing audited geo
assets are copied from the baseline AAR, not downloaded from a floating URL.
Generated assets and build products are ignored here; the release AAR belongs
in `deploy/prebuilt-selfvps/android/` with its reviewed checksum and manifest entry.

The CMake Android build requires that overlay. No device installation is run
by this script. Native VPN/device lifecycle testing remains a separate check.
