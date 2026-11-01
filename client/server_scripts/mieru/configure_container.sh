#!/bin/bash
set -euo pipefail
umask 077
CONFIG_DIR=/opt/amnezia/mieru
PORT='$MIERU_PORT'
[[ "$PORT" =~ ^[0-9]{1,5}$ ]] && (( PORT >= 1025 && PORT <= 65535 )) || exit 1
mkdir -p "$CONFIG_DIR"
chmod 700 "$CONFIG_DIR"
cd "$CONFIG_DIR"
if [ ! -s password.key ]; then openssl rand -hex 32 > password.key; fi
PASSWORD=$(cat password.key)
[[ "$PASSWORD" =~ ^[0-9a-f]{64}$ ]] || exit 1
cat > server.json <<EOF
{
  "portBindings": [{"port": $PORT, "protocol": "TCP"}, {"port": $PORT, "protocol": "UDP"}],
  "users": [{"name": "selfvps", "password": "$PASSWORD"}],
  "loggingLevel": "WARN",
  "mtu": 1400,
  "dns": {"dualStack": "PREFER_IPv4"}
}
EOF
printf '%s\n' "$PORT" > port
chmod 600 password.key server.json port
