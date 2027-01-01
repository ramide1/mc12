#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 1 ]]; then
    echo "Usage: $0 <path-to-minecraft_server.jar> [port] [max-packets]" >&2
    exit 1
fi

SERVER_JAR="$(realpath "$1")"
PORT="${2:-25567}"
MAX_PACKETS="${3:-100}"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CLIENT="${REPO_ROOT}/build/mc125_client"

if [[ ! -f "${SERVER_JAR}" ]]; then
    echo "Server JAR not found: ${SERVER_JAR}" >&2
    exit 1
fi
if [[ ! -x "${CLIENT}" ]]; then
    echo "Client binary not found or not executable: ${CLIENT}" >&2
    exit 1
fi

TMP_DIR="$(mktemp -d /tmp/mc125_vanilla_e2e_XXXXXX)"
SERVER_PID=""
cleanup() {
    if [[ -n "${SERVER_PID}" ]] && kill -0 "${SERVER_PID}" 2>/dev/null; then
        kill "${SERVER_PID}" 2>/dev/null || true
        wait "${SERVER_PID}" 2>/dev/null || true
    fi
    rm -rf "${TMP_DIR}"
}
trap cleanup EXIT

cp "${SERVER_JAR}" "${TMP_DIR}/server.jar"
cat > "${TMP_DIR}/server.properties" << PROP
allow-nether=false
level-name=e2e_world
enable-query=false
allow-flight=false
server-port=${PORT}
level-type=DEFAULT
enable-rcon=false
level-seed=12345
server-ip=127.0.0.1
max-build-height=256
spawn-npcs=false
white-list=false
spawn-animals=false
online-mode=false
pvp=true
difficulty=1
gamemode=0
max-players=5
spawn-monsters=false
generate-structures=false
view-distance=4
motd=MC125 E2E Test
PROP

(cd "${TMP_DIR}" && exec java -Xmx512M -Xms256M -jar server.jar nogui > server.log 2>&1 < /dev/null) &
SERVER_PID=$!

READY=0
for _ in $(seq 1 40); do
    if grep -q "Done (" "${TMP_DIR}/server.log" 2>/dev/null; then
        READY=1
        break
    fi
    if ! kill -0 "${SERVER_PID}" 2>/dev/null; then
        break
    fi
    sleep 0.5
done

if [[ "${READY}" -ne 1 ]]; then
    echo "Vanilla server failed to become ready:" >&2
    cat "${TMP_DIR}/server.log" >&2
    exit 1
fi

echo "[PING]"
PING_OUT="$(timeout 10 "${CLIENT}" ping 127.0.0.1 "${PORT}")"
echo "${PING_OUT}"
grep -q "MOTD: MC125 E2E Test" <<< "${PING_OUT}"

echo "[CONNECT]"
CONN_OUT="$(timeout 15 "${CLIENT}" connect 127.0.0.1 "${PORT}" E2ETester --max-packets "${MAX_PACKETS}")"
echo "${CONN_OUT}"
grep -q "Logged in:" <<< "${CONN_OUT}"
grep -q "Session summary:" <<< "${CONN_OUT}"

sleep 0.5
if ! grep -q "E2ETester .* logged in" "${TMP_DIR}/server.log"; then
    echo "Server did not record E2ETester login:" >&2
    tail -n 20 "${TMP_DIR}/server.log" >&2
    exit 1
fi
if ! grep -q "E2ETester lost connection:" "${TMP_DIR}/server.log"; then
    echo "Server did not record E2ETester disconnect:" >&2
    tail -n 20 "${TMP_DIR}/server.log" >&2
    exit 1
fi

echo "VANILLA E2E PASSED"
