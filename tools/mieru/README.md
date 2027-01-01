# Mieru 3.41.0 in SELFVPS

Windows x64 client and Linux x64 server. Upstream tag `v3.41.0` resolves to
commit `adc9a97a613353578f06784b2cd61f3816e4cc69`.

- Release: https://github.com/enfein/mieru/releases/tag/v3.41.0
- Client documentation: https://github.com/enfein/mieru/blob/v3.41.0/docs/client-install.md
- Server documentation: https://github.com/enfein/mieru/blob/v3.41.0/docs/server-install.md
- License: GPL-3.0-or-later, bundled at `deploy/prebuilt-selfvps/windows/x64/mieru/LICENSE`.

Both application TCP and UDP use the selected outer transport. The app offers
TCP, UDP and TCP + UDP in the settings and installation wizard. Forced modes
generate one `portBindings` entry; TCP + UDP generates both entries for the
same VPS port. It uses upstream random selection for new transport connections,
not traffic-type routing or guaranteed failover. Existing TCP/UDP choices stay
unchanged. The persisted combined setting is `tcpandudp` (existing enum value 2),
and the compact profile uses `TCP+UDP`.
No domain, TLS certificate, Xray bridge or direct UDP fallback is needed.
The isolated `amnezia-mieru` container exposes the configured port over both
TCP and UDP. The client uploads the bundled Linux Mita build before Docker builds the image.

The Windows client is built from the pinned upstream source with
`patch_local_udp.py`. This private client-only helper binds the local SOCKS
UDP relay to the IPv4 address of its corresponding local TCP connection,
falling back to loopback. The production TCP listener uses loopback.
Upstream otherwise binds that relay on all IPv4 interfaces. The patch does
not change the protocol, server, generated code or public API. Outer UDP
transport sockets remain under upstream transport management.

Restore/build from the project root (Python, Go with toolchain download,
and network access required):

```powershell
python tools/mieru/fetch.py
python tools/mieru/build_client.py
```

`fetch.py` preserves the official client as a reference under `.local/mieru`;
it never installs it over the patched product binary. The builder verifies
the source archive, extracts into an isolated workspace, applies the patch,
runs `go fmt`, `go vet` and SOCKS package tests, and builds with Go 1.27.3,
`CGO_ENABLED=0`, `-trimpath -buildvcs=false -ldflags="-s -w"`. It verifies the
reviewed output hash before replacing the product binary. Archive, reference,
server and product hashes are recorded in `assets.lock.json`.

For 3.41.0, the Windows build passed the SOCKS package tests, including the
loopback bind regression, and was reproduced from the pinned archive.
The full upstream Docker suite requires a running Linux Docker Engine.
The previous 3.39.0 build also passed live tests against an isolated VPS
container over both outer transports, including TCP and UDP echo, concurrent
HTTPS, DNS and wrong-password rejection.

The app uses foreground `mieru run`, a private temporary JSON, no RPC or
global daemon configuration, and discards raw helper logs. Before TUN setup
it probes TCP and UDP through SOCKS, with a second destination available for
each probe. If TCP succeeds and neither UDP destination answers, the app
starts the tunnel and displays a UDP warning. Helper failure stops the
connection, and cleanup uses the existing asynchronous teardown.

Transport changes update the client profile locally. Changing the port
requires replacing the Docker container to publish the new TCP and UDP
ports. The existing password is copied to the replacement, and the previous
container remains available for rollback until the new listeners and port
bindings pass the health check.

Mita's default private TCP destination policy is retained. If AmneziaDNS is
selected, this protocol uses 1.1.1.1/1.0.0.1 inside the VPN and displays a
warning. Global DNS settings are unchanged. Other user DNS settings remain
as configured; private TCP resolvers can be rejected by Mita.

### Linux server UDP buffer build

Run `python tools/mieru/build_server.py` with Python 3.12+ and Go to build
`.local/mieru/v3.41.0/mita-udp` from the pinned archive. The Linux amd64
server requests a 1 MiB receive buffer on its UDP listener and 1 MiB on
each UDP association. Check the effective limits with `ss -uanm` inside the
network namespace. On the tested kernel both effective limits were 2 MiB. Empty sockets do not reserve the entire limit.
The wire format is unchanged. The relay closes both endpoints once on
the first terminal error. The local Go regression test checks both shutdown
orders, including the case where a UDP read fails before the stream closes.

The build script verifies its output against the bundled server. The Qt
resource `client/server_scripts/mieru/mita.tar.gz` contains the Linux binary
and its license. The prebuilt manifest and the uploader check the archive
digest. Docker checks both extracted files. This applies on new installs,
reinstalls and port changes initiated by this client. Updating Windows or
changing only the local transport leaves existing containers untouched.

For Mieru and Xray mKCP, host preparation raises `net.core.rmem_max` to
1048576 only if lower. It leaves the host queue, TCP congestion control
and firewall policies to the administrator and Docker. It does not undo
settings introduced by previous versions.

Mita 3.41.0 requires user hints. Mieru clients through 3.30.1 and
Mihomo clients through 1.19.23 cannot use a newly installed 3.41.0 server.
Keep the existing server until those clients have been upgraded.
