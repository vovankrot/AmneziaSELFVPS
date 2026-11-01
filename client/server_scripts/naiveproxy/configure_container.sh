#!/bin/bash
set -euo pipefail
umask 077
CONFIG_DIR=/opt/amnezia/naiveproxy
DOMAIN='$NAIVE_DOMAIN'
PORT='$NAIVE_PORT'
# Also validate in the container so invalid imported settings cannot render config.
[[ "$DOMAIN" =~ ^([a-zA-Z0-9]([a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?\.)+[a-zA-Z]{2,63}$ || "$DOMAIN" =~ ^([0-9]{1,3}\.){3}[0-9]{1,3}$ ]] || { echo 'ERROR: valid NaiveProxy domain or public IPv4 required' >&2; exit 1; }
[[ "$PORT" =~ ^[0-9]{1,5}$ ]] && (( PORT > 0 && PORT <= 65535 && PORT != 80 )) || exit 1
mkdir -p "$CONFIG_DIR"
chmod 700 "$CONFIG_DIR"
cd "$CONFIG_DIR"
if [ ! -s password.key ]; then openssl rand -hex 32 > password.key; fi
PASSWORD=$(cat password.key)
[[ "$PASSWORD" =~ ^[0-9a-f]{64}$ ]] || exit 1
cat > Caddyfile <<EOF
{
    admin off
    persist_config off
    auto_https disable_redirects
    default_sni $DOMAIN
    order forward_proxy before respond
    servers {
        protocols h1 h2
    }
    storage file_system {
        root $CONFIG_DIR/data/caddy
    }
}
:$PORT, https://$DOMAIN:$PORT {
    tls {
        issuer acme {
            dir https://acme-v02.api.letsencrypt.org/directory
            profile shortlived
            disable_tlsalpn_challenge
        }
    }
    forward_proxy {
        basic_auth selfvps $PASSWORD
        hide_ip
        hide_via
        probe_resistance
    }
    respond "Service ready" 200
}
EOF
chmod 600 password.key Caddyfile
printf '%s\n' "$DOMAIN" > domain
printf '%s\n' "$PORT" > port
caddy validate --config "$CONFIG_DIR/Caddyfile" --adapter caddyfile
