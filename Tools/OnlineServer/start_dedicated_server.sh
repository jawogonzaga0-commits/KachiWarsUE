#!/usr/bin/env bash
# Launch a headless Kachi Wars UE Dedicated Server on Linux and register it with the Online Lobby API.
#
# Usage:
#   ./start_dedicated_server.sh
#   API_URL=http://127.0.0.1:8090 PUBLIC_ENDPOINT=kachiwars.simsotech.com:7777 \
#   SERVER_BIN=/opt/kachiwars-server/KachiWarsServer.sh ./start_dedicated_server.sh

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"

SERVER_BIN="${SERVER_BIN:-}"
MAP_NAME="${MAP_NAME:-L_Arena}"
PORT="${PORT:-7777}"
API_URL="${API_URL:-http://127.0.0.1:8090}"
API_URL="${API_URL%/}"
ROOM_ID="${ROOM_ID:-kw-ded-${PORT}}"
ROOM_NAME="${ROOM_NAME:-Kachi Wars Dedicated Arena}"
PUBLIC_ENDPOINT="${PUBLIC_ENDPOINT:-}"
TEAM_SIZE="${TEAM_SIZE:-4}"
KILL_LIMIT="${KILL_LIMIT:-50}"
FILL_BOTS="${FILL_BOTS:-1}"

if [[ -z "${PUBLIC_ENDPOINT}" ]]; then
  API_HOST="$(printf '%s' "${API_URL}" | sed -E 's#^[a-zA-Z]+://([^/:]+).*#\1#')"
  PUBLIC_ENDPOINT="${API_HOST:-127.0.0.1}:${PORT}"
fi

if [[ "${MAP_NAME}" == /Game/* ]]; then
  MAP_PATH="${MAP_NAME}"
else
  MAP_PATH="/Game/KachiWars/Maps/${MAP_NAME}"
fi

if [[ -z "${SERVER_BIN}" ]]; then
  for candidate in \
    "${PROJECT_DIR}/Builds/LinuxServer/KachiWarsServer.sh" \
    "${PROJECT_DIR}/Builds/LinuxServer/KachiWars/Binaries/Linux/KachiWarsServer" \
    "/opt/kachiwars-server/KachiWarsServer.sh" \
    "/opt/kachiwars-server/KachiWars/Binaries/Linux/KachiWarsServer"
  do
    if [[ -x "${candidate}" ]]; then
      SERVER_BIN="${candidate}"
      break
    fi
  done
fi

if [[ -z "${SERVER_BIN}" || ! -x "${SERVER_BIN}" ]]; then
  echo "ERROR: Could not find executable KachiWarsServer.sh / KachiWarsServer." >&2
  echo "Set SERVER_BIN=/path/to/KachiWarsServer.sh and retry." >&2
  exit 1
fi

MAX_PLAYERS=$((TEAM_SIZE * 2))
FILL_BOTS_JSON="true"
if [[ "${FILL_BOTS}" == "0" || "${FILL_BOTS}" == "false" ]]; then
  FILL_BOTS="0"
  FILL_BOTS_JSON="false"
else
  FILL_BOTS="1"
fi

# Best-effort unregister on exit
cleanup() {
  if command -v curl >/dev/null 2>&1; then
    curl -fsS -X DELETE --max-time 3 "${API_URL}/api/rooms/${ROOM_ID}" >/dev/null 2>&1 || true
  fi
}
trap cleanup EXIT INT TERM

# Pre-register room with Lobby API (non-fatal if API is still starting)
if command -v curl >/dev/null 2>&1; then
  PAYLOAD=$(printf '{"roomId":"%s","roomName":"%s","hostName":"Dedicated Server","connectEndpoint":"%s","port":%d,"mapName":"%s","teamSize":%d,"killLimit":%d,"playerCount":0,"maxPlayers":%d,"phase":"LOBBY","isDedicated":true,"fillBots":%s,"protocolVersion":3}' \
    "${ROOM_ID}" "${ROOM_NAME//\"/}" "${PUBLIC_ENDPOINT}" "${PORT}" "${MAP_NAME}" "${TEAM_SIZE}" "${KILL_LIMIT}" "${MAX_PLAYERS}" "${FILL_BOTS_JSON}")
  if curl -fsS -X POST --max-time 5 -H "Content-Type: application/json" -d "${PAYLOAD}" "${API_URL}/api/rooms/register" >/dev/null 2>&1; then
    echo "[dedicated] Pre-registered room '${ROOM_ID}' at ${API_URL}/api/rooms/register"
  else
    echo "[dedicated] Warning: Could not pre-register with ${API_URL}; UE server will send heartbeats once online."
  fi
fi

echo "================================================================"
echo " Launching Kachi Wars Dedicated Server (Linux)"
echo " Binary   : ${SERVER_BIN}"
echo " Map      : ${MAP_PATH}"
echo " UDP Port : ${PORT}  |  Endpoint: ${PUBLIC_ENDPOINT}"
echo " Lobby API: ${API_URL}  |  RoomId: ${ROOM_ID}"
echo "================================================================"

exec "${SERVER_BIN}" \
  "${MAP_PATH}" \
  -log \
  -unattended \
  -nop4 \
  "-Port=${PORT}" \
  -KWOnline=1 \
  -KWLobby=1 \
  -KWDedicatedServer \
  -KWDedicatedLobby \
  "-KWTeamSize=${TEAM_SIZE}" \
  "-KWKillLimit=${KILL_LIMIT}" \
  "-KWFillBots=${FILL_BOTS}" \
  "-KWOnlineApi=${API_URL}" \
  "-KWApiUrl=${API_URL}" \
  "-KWRoomId=${ROOM_ID}" \
  "-KWRoomName=${ROOM_NAME}" \
  "-KWPublicEndpoint=${PUBLIC_ENDPOINT}"
