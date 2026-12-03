# SELFVPS legacy transport compatibility

The pinned Xray core is v26.11.9 (676eaf66f8f0). Its public-address
validation rejects existing SELFVPS VLESS/mKCP/Salamander profiles.
`prepare.ps1` copies the verified Go module into ignored `core/` and changes
one VLESS guard to call `selfvpsLegacySalamander`. The shared module cache is
never edited. Both client wrappers use this local module replacement.

The exception accepts exactly mKCP + one plain Salamander UDP mask with a valid
password. Unmasked VLESS, other transports/masks and Trojan retain upstream
validation. Salamander remains obfuscation; this patch adds no cryptography.
MPL-2.0 applies to the copied core and this core modification.

Build either wrapper using its build.ps1; preparation runs automatically.
Run tests/test_xray_public_config.py against the resulting Windows DLL to test
public IPv4/IPv6/domain configurations without starting a network connection.
