test -n "$CONTAINER_NAME" || exit 1
sudo docker run -d \
--log-driver json-file --log-opt max-size=10m --log-opt max-file=1 \
--restart always \
-p '$NAIVE_PORT:$NAIVE_PORT/tcp' \
-p '80:80/tcp' \
--name "$CONTAINER_NAME" "$CONTAINER_NAME"
sudo docker network connect amnezia-dns-net "$CONTAINER_NAME" 2>/dev/null || true
