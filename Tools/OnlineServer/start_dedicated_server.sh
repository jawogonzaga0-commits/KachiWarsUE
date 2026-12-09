#!/usr/bin/env bash
# Launch a headless Kachi Wars UE Dedicated Server on Linux and register it with the Online Lobby API.
# Supports both true TargetType.Server (`KachiWarsServer.sh`) and headless Linux Game fallback
# (`KachiWars.sh` launched with `?listen?KWDedicated=1 -KWDedicatedServer -nullrhi -nosound`).
#
# Usage:
#   ./start_dedicated_server.sh
#   API_URL=https://game.pcworth.com PUBLIC_ENDPOINT=222.127.105.14:7777 \
#   SERVER_BIN=/opt/kachiwars-server/KachiWarsServer.sh ./start_dedicated_server.sh
#   API_URL=https://game.pcworth.com PUBLIC_ENDPOINT=222.127.105.14:7777 \
#   SERVER_BIN=/opt/kachiwars-server/KachiWars.sh ./start_dedicated_server.sh

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"

SERVER_BIN="${SERVER_BIN:-}"
MAP_NAME="${MAP_NAME:-L_Arena}"
PORT="${PORT:-7777}"
API_URL="${API_URL:-http://127.0.0.1:8090}"
API_URL="${API_URL%/}"
ROOM_ID="${ROOM_ID:-kw-ded-${PORT}}"
ROOM_NAME="${ROOM_NAME:-PC_Worth_Dedicated_Arena}"
PUBLIC_ENDPOINT="${PUBLIC_ENDPOINT:-}"
TEAM_SIZE="${TEAM_SIZE:-4}"
KILL_LIMIT="${KILL_LIMIT:-50}"
FILL_BOTS="${FILL_BOTS:-1}"
KW_AUTH_SECRET="${KW_AUTH_SECRET:-}"
KW_ROOM_PASS="${KW_ROOM_PASS:-}"
KW_MATCH_ID="${KW_MATCH_ID:-}"
KW_EXTRA_ARGS="${KW_EXTRA_ARGS:-}"

if [[ -z "${PUBLIC_ENDPOINT}" ]]; then
  API_HOST="$(printf '%s' "${API_URL}" | sed -E 's#^[a-zA-Z]+://([^/:]+).*#\1#')"
  PUBLIC_ENDPOINT="${API_HOST:-127.0.0.1}:${PORT}"
fi

if [[ "${MAP_NAME}" == /Game/* ]]; then
  MAP_PATH="${MAP_NAME}"
else
  MAP_PATH="/Game/KachiWars/Maps/${MAP_NAME}"
fi

HEADLESS_GAME="0"

if [[ -z "${SERVER_BIN}" ]]; then
  for candidate in \
    "${PROJECT_DIR}/Builds/LinuxServer/KachiWarsServer.sh" \
    "${PROJECT_DIR}/Builds/LinuxServer/LinuxServer/KachiWarsServer.sh" \
    "${PROJECT_DIR}/Builds/LinuxServer/KachiWars/Binaries/Linux/KachiWarsServer" \
    "${PROJECT_DIR}/Builds/LinuxServer/LinuxServer/KachiWars/Binaries/Linux/KachiWarsServer" \
    "/opt/kachiwars-server/KachiWarsServer.sh" \
    "/opt/kachiwars-server/KachiWars/Binaries/Linux/KachiWarsServer" \
    "/srv/kachiwars-ue/builds/LinuxServer/LinuxServer/KachiWarsServer.sh"
  do
    if [[ -x "${candidate}" ]]; then
      SERVER_BIN="${candidate}"
      HEADLESS_GAME="0"
      break
    fi
  done
fi

if [[ -z "${SERVER_BIN}" ]]; then
  for candidate in \
    "${PROJECT_DIR}/Builds/LinuxHeadless/KachiWars.sh" \
    "${PROJECT_DIR}/Builds/LinuxHeadless/Linux/KachiWars.sh" \
    "${PROJECT_DIR}/Builds/LinuxHeadless/Linux/KachiWars/Binaries/Linux/KachiWars" \
    "${PROJECT_DIR}/Builds/Linux/KachiWars.sh" \
    "/opt/kachiwars-server/KachiWars.sh" \
    "/opt/kachiwars-server/KachiWars/Binaries/Linux/KachiWars" \
    "/srv/kachiwars-ue/builds/LinuxHeadless/Linux/KachiWars.sh"
  do
    if [[ -x "${candidate}" ]]; then
      SERVER_BIN="${candidate}"
      HEADLESS_GAME="1"
      break
    fi
  done
else
  BIN_BASE="$(basename "${SERVER_BIN}")"
  if [[ ! "${BIN_BASE}" =~ Server(\.sh)?$ ]]; then
    HEADLESS_GAME="1"
  fi
fi

if [[ -z "${SERVER_BIN}" || ! -x "${SERVER_BIN}" ]]; then
  echo "ERROR: Could not find executable KachiWarsServer.sh / KachiWars.sh." >&2
  echo "Set SERVER_BIN=/path/to/KachiWarsServer.sh (or KachiWars.sh) and retry." >&2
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
ROOM_NAME_DISPLAY="${ROOM_NAME//_/ }"
if command -v curl >/dev/null 2>&1; then
  PAYLOAD=$(printf '{"roomId":"%s","roomName":"%s","hostName":"Dedicated Server","connectEndpoint":"%s","port":%d,"mapName":"%s","teamSize":%d,"killLimit":%d,"playerCount":0,"maxPlayers":%d,"phase":"LOBBY","isDedicated":true,"fillBots":%s,"protocolVersion":3}' \
    "${ROOM_ID}" "${ROOM_NAME_DISPLAY//\"/}" "${PUBLIC_ENDPOINT}" "${PORT}" "${MAP_NAME}" "${TEAM_SIZE}" "${KILL_LIMIT}" "${MAX_PLAYERS}" "${FILL_BOTS_JSON}")
  if curl -fsS -X POST --max-time 5 -H "Content-Type: application/json" -d "${PAYLOAD}" "${API_URL}/api/rooms/register" >/dev/null 2>&1; then
    echo "[dedicated] Pre-registered room '${ROOM_ID}' at ${API_URL}/api/rooms/register"
  else
    echo "[dedicated] Warning: Could not pre-register with ${API_URL}; UE server will send heartbeats once online."
  fi
fi

# Normalize room name to underscore-safe token for UE CLI parsing (KWGameMode converts '_' -> ' ')
ROOM_NAME_CLI="${ROOM_NAME// /_}"

MAP_ARG="${MAP_PATH}"
ARGS=(
  -log
  -unattended
  -nop4
  "-Port=${PORT}"
  -KWOnline=1
  -KWLobby=1
  -KWDedicatedServer
  -KWDedicatedLobby
  "-KWTeamSize=${TEAM_SIZE}"
  "-KWKillLimit=${KILL_LIMIT}"
  "-KWFillBots=${FILL_BOTS}"
  "-KWOnlineApi=${API_URL}"
  "-KWApiUrl=${API_URL}"
  "-KWRoomId=${ROOM_ID}"
  "-KWRoomName=${ROOM_NAME_CLI}"
  "-KWPublicEndpoint=${PUBLIC_ENDPOINT}"
)

if [[ "${HEADLESS_GAME}" == "1" ]]; then
  MAP_ARG="${MAP_PATH}?listen?KWDedicated=1"
  ARGS+=(-nullrhi -nosound)
fi

if [[ -n "${KW_MATCH_ID}" ]]; then
  ARGS+=("-KWMatchId=${KW_MATCH_ID}")
fi

if [[ -n "${KW_AUTH_SECRET}" ]]; then
  ARGS+=("-KWAuthSecret=${KW_AUTH_SECRET}")
fi

# Password-locked Host Custom Lobby rooms: PreLogin rejects joins without a matching ?KWRoomPass=
if [[ -n "${KW_ROOM_PASS}" ]]; then
  ARGS+=("-KWRoomPass=${KW_ROOM_PASS}")
fi

if [[ -n "${KW_EXTRA_ARGS}" ]]; then
  read -r -a EXTRA_ARR <<< "${KW_EXTRA_ARGS}"
  ARGS+=("${EXTRA_ARR[@]}")
fi

echo "================================================================"
echo " Launching Kachi Wars Dedicated Server (Linux)"
echo " Mode     : $(if [[ "${HEADLESS_GAME}" == "1" ]]; then echo 'Headless Linux Game (KachiWars -KWDedicatedServer -nullrhi)'; else echo 'Dedicated Server (KachiWarsServer)'; fi)"
echo " Binary   : ${SERVER_BIN}"
echo " Map Arg  : ${MAP_ARG}"
echo " UDP Port : ${PORT}  |  Endpoint: ${PUBLIC_ENDPOINT}"
echo " Lobby API: ${API_URL}  |  RoomId: ${ROOM_ID}  |  RoomName: ${ROOM_NAME_CLI}"
echo " Auth Sec : $(if [[ -n "${KW_AUTH_SECRET}" ]]; then echo 'SET (match-result signing enabled)'; else echo 'UNSET'; fi)"
echo "================================================================"

exec "${SERVER_BIN}" "${MAP_ARG}" "${ARGS[@]}"
