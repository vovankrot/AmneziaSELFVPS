#!/bin/sh
set -eu
if [ ! -s /opt/amnezia/mieru/server.json ]; then exec tail -f /dev/null; fi
unset MITA_CONFIG_FILE
export GODEBUG=multipathtcp=0
export MITA_CONFIG_JSON_FILE=/opt/amnezia/mieru/server.json
export MITA_UDS_PATH=/opt/amnezia/mieru/control.sock
exec mita run
