FROM alpine:3.21@sha256:ce64758a109eb420d874a118f87920e625e12d3634e03b4a5573fd9f6e5d3507
LABEL maintainer="AmneziaSELFVPS"
RUN test "$(uname -m)" = x86_64 || { echo 'Mieru requires Linux x64 VPS' >&2; exit 1; }
RUN apk add --no-cache bash curl ca-certificates openssl dumb-init tzdata && \
    addgroup -S mita && adduser -S -G mita mita
RUN curl --fail --location --retry 3 --proto '=https' --tlsv1.2 \
      https://github.com/enfein/mieru/releases/download/v3.39.0/mita_3.39.0_linux_amd64.tar.gz -o /tmp/mita.tar.gz && \
    echo 'ea35fdef84bef1378f32b74a2d5a883d508a49dd4e64dba9a3a8363beed5798c  /tmp/mita.tar.gz' | sha256sum -c - && \
    tar -xzf /tmp/mita.tar.gz -C /usr/bin mita && \
    echo '8418176b9ea6c57783a8776e5a2a4ca07d6c055b833ad33d8ab21727b86a769c  /usr/bin/mita' | sha256sum -c - && \
    chmod 755 /usr/bin/mita && rm /tmp/mita.tar.gz && \
    mkdir -p /usr/share/licenses/mieru && \
    curl --fail --location --retry 3 --proto '=https' --tlsv1.2 \
      https://raw.githubusercontent.com/enfein/mieru/v3.39.0/LICENSE -o /usr/share/licenses/mieru/LICENSE && \
    echo '3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986  /usr/share/licenses/mieru/LICENSE' | sha256sum -c -
RUN mkdir -p /opt/amnezia/mieru && chmod 700 /opt/amnezia/mieru && \
    printf '#!/bin/sh\nexec tail -f /dev/null\n' > /opt/amnezia/start.sh && chmod 755 /opt/amnezia/start.sh
ENV TZ=UTC GODEBUG=multipathtcp=0 MITA_CONFIG_JSON_FILE=/opt/amnezia/mieru/server.json MITA_UDS_PATH=/opt/amnezia/mieru/control.sock
ENTRYPOINT ["dumb-init", "/opt/amnezia/start.sh"]
