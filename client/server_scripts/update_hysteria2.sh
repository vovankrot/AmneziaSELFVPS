#!/bin/bash
# Upgrade in place; never regenerate credentials, certificates or client records.
set -euo pipefail
container=amnezia-hysteria2
version=v2.13.0
docker inspect "$container" >/dev/null
test "$(docker inspect -f '{{.State.Running}}' "$container")" = true
work=$(mktemp -d)
changed=0
locked=0
cleanup() {
    status=$1
    trap - EXIT
    if [ "$status" -ne 0 ] && [ "$changed" = 1 ]; then
        echo 'Update failed; restoring the previous Hysteria binary' >&2
        docker stop -t 10 "$container" >/dev/null || true
        if ! { docker cp "$work/previous" "$container:/usr/bin/hysteria" && docker start "$container"; }; then
            echo "ROLLBACK FAILED: previous binary retained at $work/previous" >&2
            if [ "$locked" = 1 ]; then rmdir /tmp/selfvps-hysteria-update.lock; fi
            exit "$status"
        fi
    fi
    if [ "$locked" = 1 ]; then rmdir /tmp/selfvps-hysteria-update.lock; fi
    rm -rf -- "$work"
    exit "$status"
}
trap 'cleanup $?' EXIT
mkdir /tmp/selfvps-hysteria-update.lock 2>/dev/null || { echo 'Another Hysteria update is active' >&2; exit 1; }
locked=1
arch=$(docker exec "$container" uname -m)
case "$arch" in
    x86_64) asset=hysteria-linux-amd64; sha=907ba8c9693edb104b20582681fb7dc15639d5b64a9cbb616a7b539190a86691 ;;
    aarch64) asset=hysteria-linux-arm64; sha=a68a61a84452ca250ce0368202521965ca9cc9d801a404f1dc9008ac6cf677a7 ;;
    armv7l) asset=hysteria-linux-arm; sha=c75aa753fbe1a5263c266244285326ac7fe83617543cea00de2fc4bb79f89db6 ;;
    *) echo "Unsupported architecture: $arch" >&2; exit 1 ;;
esac
echo "Downloading Hysteria $version ($arch)"
curl -fL --retry 3 --connect-timeout 20 --max-time 180 \
    "https://github.com/HyNetworks/hysteria/releases/download/app/$version/$asset" -o "$work/hysteria"
echo "$sha  $work/hysteria" | sha256sum -c -
chmod 755 "$work/hysteria"
docker cp "$container:/usr/bin/hysteria" "$work/previous"
before=$(docker exec "$container" sh -c 'find /opt/amnezia/hysteria2 -type f -exec sha256sum {} \; | sort' | sha256sum)
docker cp "$work/hysteria" "$container:/usr/bin/hysteria.selfvps-new"
docker exec "$container" /usr/bin/hysteria.selfvps-new version | grep -F "$version"
changed=1
docker exec "$container" mv /usr/bin/hysteria.selfvps-new /usr/bin/hysteria
docker restart -t 10 "$container" >/dev/null
sleep 3
test "$(docker inspect -f '{{.State.Running}}' "$container")" = true
docker exec "$container" pidof hysteria >/dev/null
docker exec "$container" /usr/bin/hysteria version | grep -F "$version"
after=$(docker exec "$container" sh -c 'find /opt/amnezia/hysteria2 -type f -exec sha256sum {} \; | sort' | sha256sum)
test "$before" = "$after"
echo "SELFVPS_HYSTERIA_UPDATE_OK $version; configuration and credentials preserved"
