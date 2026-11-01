FROM alpine:3.21@sha256:ce64758a109eb420d874a118f87920e625e12d3634e03b4a5573fd9f6e5d3507
LABEL maintainer="AmneziaSELFVPS"
# Official prebuilt is Linux x64. Fail explicitly on other server architectures.
RUN test "$(uname -m)" = x86_64 || { echo 'NaiveProxy pilot requires Linux x64 VPS' >&2; exit 1; }
RUN apk add --no-cache bash curl ca-certificates openssl dumb-init xz tzdata
RUN curl --fail --location --retry 3 --proto '=https' --tlsv1.2 \
      https://github.com/klzgrad/forwardproxy/releases/download/v2.11.7-naive2/caddy-forwardproxy-naive.tar.xz -o /tmp/server.tar.xz && \
    echo 'c273dc07dd79c5919f97639cbdcb559d40ce90475dbd8aac80641b0a8c8065ff  /tmp/server.tar.xz' | sha256sum -c - && \
    mkdir /tmp/server && tar -xJf /tmp/server.tar.xz -C /tmp/server && \
    cp /tmp/server/caddy-forwardproxy-naive/caddy /usr/bin/caddy && \
    echo 'ee571de2ed6d68dd29c1f83e5dbc62d043982c65d73ea230b78389253743527c  /usr/bin/caddy' | sha256sum -c - && \
    mkdir -p /usr/share/licenses/naiveproxy && cp /tmp/server/caddy-forwardproxy-naive/LICENSE /usr/share/licenses/naiveproxy/LICENSE && \
    chmod 755 /usr/bin/caddy && /usr/bin/caddy version && \
    rm -rf /tmp/server /tmp/server.tar.xz
RUN mkdir -p /opt/amnezia/naiveproxy && printf '#!/bin/sh\nexec tail -f /dev/null\n' > /opt/amnezia/start.sh && chmod 755 /opt/amnezia/start.sh
ENV TZ=UTC XDG_DATA_HOME=/opt/amnezia/naiveproxy/data XDG_CONFIG_HOME=/opt/amnezia/naiveproxy/config GODEBUG=multipathtcp=0
ENTRYPOINT ["dumb-init", "/opt/amnezia/start.sh"]
