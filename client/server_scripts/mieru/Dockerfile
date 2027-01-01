FROM alpine:3.21@sha256:ce64758a109eb420d874a118f87920e625e12d3634e03b4a5573fd9f6e5d3507
LABEL maintainer="AmneziaSELFVPS"
RUN test "$(uname -m)" = x86_64 || { echo 'Mieru requires Linux x64 VPS' >&2; exit 1; }
RUN apk add --no-cache bash curl ca-certificates openssl dumb-init tzdata && \
    addgroup -S mita && adduser -S -G mita mita
COPY mita.tar.gz /tmp/mita.tar.gz
RUN mkdir -p /usr/share/licenses/mieru && \
    tar -xzf /tmp/mita.tar.gz -C /usr/bin mita && \
    tar -xzf /tmp/mita.tar.gz -C /usr/share/licenses/mieru LICENSE && \
    echo 'bfef2af63920548c950b4c27b659e2f7a4d960276e862cc6be0b4126ed3d2098  /usr/bin/mita' | sha256sum -c - && \
    echo '3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986  /usr/share/licenses/mieru/LICENSE' | sha256sum -c - && \
    chmod 755 /usr/bin/mita && rm /tmp/mita.tar.gz
RUN mkdir -p /opt/amnezia/mieru && chmod 700 /opt/amnezia/mieru && \
    printf '#!/bin/sh\nexec tail -f /dev/null\n' > /opt/amnezia/start.sh && chmod 755 /opt/amnezia/start.sh
ENV TZ=UTC GODEBUG=multipathtcp=0 MITA_CONFIG_JSON_FILE=/opt/amnezia/mieru/server.json MITA_UDS_PATH=/opt/amnezia/mieru/control.sock
ENTRYPOINT ["dumb-init", "/opt/amnezia/start.sh"]
