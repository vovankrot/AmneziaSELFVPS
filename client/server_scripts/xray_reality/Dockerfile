FROM alpine:3.24.3@sha256:b3413572228e34bd1c9245f5565e6cd127005655e8a7899aef33d8e83255c9e6
LABEL maintainer="AmneziaVPN"

# Same xray-core build as the sibling mKCP container (client/server_scripts/xray/) --
# this one just gets configured for TCP + REALITY + XTLS-Vision instead. Kept on the
# same pinned release so both server containers run identical xray-core. by vovankrot
ARG XRAY_RELEASE="v26.12.22"

RUN apk add --no-cache curl unzip bash openssl netcat-openbsd dumb-init rng-tools xz iptables ip6tables
RUN apk --update upgrade --no-cache

RUN mkdir -p /opt/amnezia
RUN echo -e "#!/bin/bash\ntail -f /dev/null" > /opt/amnezia/start.sh
RUN chmod a+x /opt/amnezia/start.sh

RUN mkdir -p /opt/amnezia/xray

RUN set -eux; \
  test "$XRAY_RELEASE" = v26.12.22; \
  case "$(uname -m)" in \
    x86_64) asset="Xray-linux-64.zip"; hash="70d9c5eaee8950b117c1a00ee118ae1e65d3bfd4217c7447a4b37b0cb9d7d34e" ;; \
    aarch64) asset="Xray-linux-arm64-v8a.zip"; hash="8285bb6947cd549abdee391ec022860bdf1230a410b4fc57bd2ecbedbe9c4bd6" ;; \
    armv7l) asset="Xray-linux-arm32-v7a.zip"; hash="e3cc6a228c80c19083cb5a4499d84c060bfa27f8273af22ef88a74ca0aa3cfe6" ;; \
    *) echo "Unsupported XRay architecture" >&2; exit 1 ;; \
  esac; \
  curl -fL --retry 3 --connect-timeout 20 --max-time 180 "https://github.com/XTLS/Xray-core/releases/download/${XRAY_RELEASE}/${asset}" -o /root/xray.zip; \
  printf '%s  %s\n' "$hash" /root/xray.zip | sha256sum -c -; \
  unzip /root/xray.zip -d /usr/bin/; \
  chmod a+x /usr/bin/xray; \
  rm /root/xray.zip

# Tune network
RUN echo -e " \n\
  fs.file-max = 51200 \n\
  \n\
  net.core.rmem_max = 67108864 \n\
  net.core.wmem_max = 67108864 \n\
  net.core.netdev_max_backlog = 250000 \n\
  net.core.somaxconn = 4096 \n\
  net.core.default_qdisc=fq \n\
  \n\
  net.ipv4.tcp_syncookies = 1 \n\
  net.ipv4.tcp_tw_reuse = 1 \n\
  net.ipv4.tcp_fin_timeout = 30 \n\
  net.ipv4.tcp_keepalive_time = 1200 \n\
  net.ipv4.ip_local_port_range = 10000 65000 \n\
  net.ipv4.tcp_max_syn_backlog = 8192 \n\
  net.ipv4.tcp_max_tw_buckets = 5000 \n\
  net.ipv4.tcp_fastopen = 3 \n\
  net.ipv4.tcp_mem = 25600 51200 102400 \n\
  net.ipv4.tcp_rmem = 4096 87380 67108864 \n\
  net.ipv4.tcp_wmem = 4096 65536 67108864 \n\
  net.ipv4.tcp_mtu_probing = 1 \n\
  net.ipv4.tcp_congestion_control = bbr \n\
  " | sed -e 's/^\s\+//g' | tee -a /etc/sysctl.conf && \
  mkdir -p /etc/security && \
  echo -e " \n\
  * soft nofile 51200 \n\
  * hard nofile 51200 \n\
  " | sed -e 's/^\s\+//g' | tee -a /etc/security/limits.conf

ENV TZ=UTC

ENTRYPOINT [ "dumb-init", "/opt/amnezia/start.sh" ]
