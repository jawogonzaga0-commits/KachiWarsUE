# syntax=docker/dockerfile:1
# ==============================================================================
# Kachi Wars UE 5.9 — Authoritative Linux Dedicated Server Container
# ==============================================================================
# Minimal Ubuntu 24.04 runtime image that supports BOTH:
#   1. True UE 5.9 Source-Built Linux Dedicated Server (`TargetType.Server`):
#        /game/KachiWarsServer.sh  or  /game/KachiWars/Binaries/Linux/KachiWarsServer
#   2. Headless Epic Launcher Linux Game Server fallback:
#        /game/KachiWars.sh  or  /game/KachiWars/Binaries/Linux/KachiWars
#        (auto-launched with `?listen?KWDedicated=1 -KWDedicatedServer -nullrhi -nosound`)
#
# Build Examples:
#   # From packaged LinuxServer archive directory:
#   docker build -f Tools/DedicatedServer/Dockerfile Builds/LinuxServer -t kachiwars-dedi:latest
#
#   # From packaged Headless Linux Game archive directory:
#   docker build -f Tools/DedicatedServer/Dockerfile Builds/LinuxHeadless/Linux -t kachiwars-dedi:latest
#
#   # From KachiWarsUE repo root using SERVER_BUILD_DIR build arg:
#   docker build -f Tools/DedicatedServer/Dockerfile \
#     --build-arg SERVER_BUILD_DIR=Builds/LinuxServer/LinuxServer \
#     -t kachiwars-dedi:latest .
#
# Runtime Examples:
#   docker run --rm -p 7777:7777/udp \
#     -e GAME_PORT=7777 \
#     -e MAP_PATH=/Game/KachiWars/Maps/L_Arena \
#     -e KW_ONLINE_API=https://game.pcworth.com \
#     -e KW_PUBLIC_ENDPOINT=222.127.105.14:7777 \
#     -e KW_ROOM_ID=kw-ded-7777 \
#     -e KW_ROOM_NAME=PC_Worth_Dedicated_Arena \
#     -e KW_AUTH_SECRET=replace-with-shared-hmac-secret \
#     kachiwars-dedi:latest
# ==============================================================================

FROM ubuntu:24.04

ARG SERVER_BUILD_DIR=.

ENV DEBIAN_FRONTEND=noninteractive

# Install minimal runtime libraries required by UE 5.9 Linux servers
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        ca-certificates \
        curl \
        libstdc++6 \
        libgcc-s1 \
        zlib1g \
        libssl3t64 \
    && rm -rf /var/lib/apt/lists/*

# Create non-root user `ue` with UID/GID 1001 (avoids Ubuntu 24.04 default UID 1000 `ubuntu` user)
RUN groupadd --gid 1001 ue \
    && useradd --uid 1001 --gid 1001 --create-home --shell /bin/bash ue \
    && mkdir -p /game /game/Saved/Logs \
    && chown -R ue:ue /game

# Copy packaged Linux Dedicated Server (or headless Linux Game) build into /game
COPY --chown=ue:ue ${SERVER_BUILD_DIR} /game

# Ensure Linux launcher scripts & ELF binaries are executable even when staged from Windows
RUN find /game -maxdepth 5 \
    \( -name '*.sh' -o -name 'KachiWarsServer' -o -name 'KachiWarsServer-*' \
       -o -name 'KachiWars' -o -name 'KachiWars-*' \
       -o -name 'KachiWarsUEServer' -o -name 'KachiWarsUE' \) \
    -type f -exec chmod 0755 {} + 2>/dev/null || true

# Install smart entrypoint supporting BOTH true KachiWarsServer.sh and headless KachiWars.sh
COPY --chmod=0755 <<'EOF' /usr/local/bin/kw-entrypoint.sh
#!/usr/bin/env bash
set -euo pipefail

GAME_PORT="${GAME_PORT:-7777}"
MAP_PATH="${MAP_PATH:-/Game/KachiWars/Maps/L_Arena}"
KW_ONLINE_API="${KW_ONLINE_API:-}"
KW_ROOM_ID="${KW_ROOM_ID:-}"
KW_MATCH_ID="${KW_MATCH_ID:-}"
KW_AUTH_SECRET="${KW_AUTH_SECRET:-}"
KW_ROOM_PASS="${KW_ROOM_PASS:-}"
KW_REQUIRE_AUTH_TOKEN="${KW_REQUIRE_AUTH_TOKEN:-}"
KW_PUBLIC_ENDPOINT="${KW_PUBLIC_ENDPOINT:-}"
KW_TEAM_SIZE="${KW_TEAM_SIZE:-4}"
KW_KILL_LIMIT="${KW_KILL_LIMIT:-50}"
KW_FILL_BOTS="${KW_FILL_BOTS:-1}"
KW_ROOM_NAME="${KW_ROOM_NAME:-PC_Worth_Dedicated_Arena}"
KW_ROOM_NAME="${KW_ROOM_NAME// /_}"
KW_EXTRA_ARGS="${KW_EXTRA_ARGS:-}"
AGONES_SDK_HTTP_PORT="${AGONES_SDK_HTTP_PORT:-}"

EFFECTIVE_ROOM_ID="${KW_ROOM_ID:-${KW_MATCH_ID}}"

# Normalize short map names (e.g. L_Arena -> /Game/KachiWars/Maps/L_Arena)
if [[ "${MAP_PATH}" != /Game/* ]]; then
  MAP_PATH="/Game/KachiWars/Maps/${MAP_PATH}"
fi

# Detect binary mode: prefer true TargetType.Server, fall back to headless Linux Game build
SERVER_BIN=""
SERVER_MODE=""

for candidate in \
  "/game/KachiWarsServer.sh" \
  "/game/LinuxServer/KachiWarsServer.sh" \
  "/game/KachiWarsUE/Binaries/Linux/KachiWarsServer" \
  "/game/KachiWarsUE/Binaries/Linux/KachiWarsServer-Linux-Shipping" \
  "/game/LinuxServer/KachiWarsUE/Binaries/Linux/KachiWarsServer" \
  "/game/KachiWars/Binaries/Linux/KachiWarsServer" \
  "/game/LinuxServer/KachiWars/Binaries/Linux/KachiWarsServer" \
  "/game/KachiWarsUEServer.sh" \
  "/game/LinuxServer/KachiWarsUEServer.sh" \
  "/game/KachiWarsUE/Binaries/Linux/KachiWarsUEServer"
do
  if [[ -f "${candidate}" ]]; then
    SERVER_BIN="${candidate}"
    SERVER_MODE="dedicated"
    break
  fi
done

if [[ -z "${SERVER_BIN}" ]]; then
  for candidate in \
    "/game/KachiWars.sh" \
    "/game/Linux/KachiWars.sh" \
    "/game/KachiWarsUE/Binaries/Linux/KachiWars" \
    "/game/KachiWarsUE/Binaries/Linux/KachiWars-Linux-Shipping" \
    "/game/Linux/KachiWarsUE/Binaries/Linux/KachiWars" \
    "/game/KachiWars/Binaries/Linux/KachiWars" \
    "/game/Linux/KachiWars/Binaries/Linux/KachiWars" \
    "/game/KachiWarsUE.sh" \
    "/game/Linux/KachiWarsUE.sh" \
    "/game/KachiWarsUE/Binaries/Linux/KachiWarsUE"
  do
    if [[ -f "${candidate}" ]]; then
      SERVER_BIN="${candidate}"
      SERVER_MODE="headless-game"
      break
    fi
  done
fi

if [[ -z "${SERVER_BIN}" ]]; then
  echo "[kw-dedi] ERROR: No Linux UE server binary found under /game." >&2
  echo "[kw-dedi] Expected KachiWarsServer.sh (TargetType.Server) or KachiWars.sh (Headless Linux Game)." >&2
  ls -la /game >&2 || true
  exit 1
fi

if [[ ! -x "${SERVER_BIN}" ]]; then
  chmod +x "${SERVER_BIN}" 2>/dev/null || true
fi

MAP_ARG="${MAP_PATH}"
ARGS=(
  -log
  -unattended
  -nop4
  "-Port=${GAME_PORT}"
  -KWOnline=1
  -KWLobby=1
  -KWDedicatedServer
  "-KWTeamSize=${KW_TEAM_SIZE}"
  "-KWKillLimit=${KW_KILL_LIMIT}"
  "-KWFillBots=${KW_FILL_BOTS}"
  "-KWRoomName=${KW_ROOM_NAME}"
)

if [[ "${SERVER_MODE}" == "headless-game" ]]; then
  # Epic Launcher Linux Game build running in authoritative headless dedicated mode.
  # Cap tick rate to 30 FPS (-MaxFPS=30) so headless-game matches NetServerMaxTickRate=30 and never burns
  # through Docker --cpus CFS quota (which causes periodic 40-100 ms kernel stalls -> ping spikes + hitches).
  MAP_ARG="${MAP_PATH}?listen?KWDedicated=1"
  ARGS+=(-nullrhi -nosound -MaxFPS=30)
fi

if [[ -n "${KW_ONLINE_API}" ]]; then
  ARGS+=("-KWOnlineApi=${KW_ONLINE_API}" "-KWApiUrl=${KW_ONLINE_API}")
fi

if [[ -n "${KW_MATCH_ID}" ]]; then
  ARGS+=("-KWMatchId=${KW_MATCH_ID}")
fi

if [[ -n "${EFFECTIVE_ROOM_ID}" ]]; then
  ARGS+=("-KWRoomId=${EFFECTIVE_ROOM_ID}")
fi

if [[ -n "${KW_AUTH_SECRET}" ]]; then
  ARGS+=("-KWAuthSecret=${KW_AUTH_SECRET}")
fi

# Password-locked Host Custom Lobby rooms: PreLogin rejects joins without a matching ?KWRoomPass=
if [[ -n "${KW_ROOM_PASS}" ]]; then
  ARGS+=("-KWRoomPass=${KW_ROOM_PASS}")
fi

# PreLogin HMAC token gate: auto-enabled whenever KW_AUTH_SECRET is provided at runtime.
# Set KW_REQUIRE_AUTH_TOKEN=0/false/no/off to explicitly allow unsigned Room Browser joins,
# or 1/true/yes/on to force strict mode explicitly.
REQUIRE_AUTH_GATE=0
AUTH_GATE_SOURCE="open-no-secret"
case "${KW_REQUIRE_AUTH_TOKEN,,}" in
  "")
    if [[ -n "${KW_AUTH_SECRET}" ]]; then
      REQUIRE_AUTH_GATE=1
      AUTH_GATE_SOURCE="auto-from-secret"
      ARGS+=("-KWRequireAuthToken=1")
    fi
    ;;
  1|true|yes|on)
    REQUIRE_AUTH_GATE=1
    AUTH_GATE_SOURCE="explicit"
    ARGS+=("-KWRequireAuthToken=1")
    ;;
  0|false|no|off)
    REQUIRE_AUTH_GATE=0
    AUTH_GATE_SOURCE="explicit-open"
    ARGS+=("-KWRequireAuthToken=0")
    ;;
  *)
    echo "[kw-dedi] WARNING: Unrecognized KW_REQUIRE_AUTH_TOKEN='${KW_REQUIRE_AUTH_TOKEN}'; falling back to auto." >&2
    if [[ -n "${KW_AUTH_SECRET}" ]]; then
      REQUIRE_AUTH_GATE=1
      AUTH_GATE_SOURCE="auto-from-secret"
      ARGS+=("-KWRequireAuthToken=1")
    fi
    ;;
esac

if [[ -n "${KW_PUBLIC_ENDPOINT}" ]]; then
  ARGS+=("-KWPublicEndpoint=${KW_PUBLIC_ENDPOINT}")
fi

if [[ -n "${AGONES_SDK_HTTP_PORT}" ]]; then
  ARGS+=("-KWAgones=1")
fi

if [[ -n "${KW_EXTRA_ARGS}" ]]; then
  # Split space-delimited extra flags safely into ARGS
  read -r -a EXTRA_ARR <<< "${KW_EXTRA_ARGS}"
  ARGS+=("${EXTRA_ARR[@]}")
fi

if [[ "${REQUIRE_AUTH_GATE}" -eq 1 ]]; then
  if [[ "${AUTH_GATE_SOURCE}" == "auto-from-secret" ]]; then
    PRELOGIN_GATE_DESC="STRICT (-KWRequireAuthToken=1, auto from KW_AUTH_SECRET)"
  else
    PRELOGIN_GATE_DESC="STRICT (-KWRequireAuthToken=1, explicit)"
  fi
else
  if [[ "${AUTH_GATE_SOURCE}" == "explicit-open" ]]; then
    PRELOGIN_GATE_DESC="OPEN (-KWRequireAuthToken=0, explicit)"
  else
    PRELOGIN_GATE_DESC="OPEN (no KW_AUTH_SECRET)"
  fi
fi

echo "================================================================"
echo " Kachi Wars UE 5.9 Dedicated Server Container"
echo " Mode         : ${SERVER_MODE}"
echo " Binary       : ${SERVER_BIN}"
echo " Map Arg      : ${MAP_ARG}"
echo " UDP Port     : ${GAME_PORT}"
echo " Endpoint     : ${KW_PUBLIC_ENDPOINT:-<unset>}"
echo " Online API   : ${KW_ONLINE_API:-<unset>}"
echo " Room ID      : ${EFFECTIVE_ROOM_ID:-<auto>}"
echo " Room Name    : ${KW_ROOM_NAME}"
echo " Match ID     : ${KW_MATCH_ID:-<unset>}"
echo " Auth Secret  : $(if [[ -n "${KW_AUTH_SECRET}" ]]; then echo 'SET'; else echo 'UNSET'; fi)"
echo " PreLogin Gate: ${PRELOGIN_GATE_DESC}"
echo " Agones SDK   : $(if [[ -n "${AGONES_SDK_HTTP_PORT}" ]]; then echo "ENABLED (http://127.0.0.1:${AGONES_SDK_HTTP_PORT})"; else echo 'OFF'; fi)"
echo "================================================================"

exec "${SERVER_BIN}" "${MAP_ARG}" "${ARGS[@]}" "$@"
EOF

# Strip any accidental Windows CR bytes from heredoc entrypoint (safe guard if checked out with CRLF)
RUN sed -i 's/\r$//' /usr/local/bin/kw-entrypoint.sh

WORKDIR /game
USER ue

ENV GAME_PORT=7777 \
    MAP_PATH=/Game/KachiWars/Maps/L_Arena \
    KW_ONLINE_API="" \
    KW_PUBLIC_ENDPOINT="" \
    KW_ROOM_ID="" \
    KW_MATCH_ID="" \
    KW_ROOM_NAME="PC_Worth_Dedicated_Arena" \
    KW_AUTH_SECRET="" \
    KW_REQUIRE_AUTH_TOKEN="" \
    KW_TEAM_SIZE=4 \
    KW_KILL_LIMIT=50 \
    KW_FILL_BOTS=1

EXPOSE 7777/udp

# Verify the UE server is bound and listening on UDP GAME_PORT via kernel socket table
HEALTHCHECK --interval=15s --timeout=5s --start-period=30s --retries=3 \
  CMD bash -c 'HEX_PORT=$(printf "%04X" "${GAME_PORT:-7777}"); grep -qiE ":${HEX_PORT}[[:space:]]" /proc/net/udp /proc/net/udp6'

ENTRYPOINT ["/usr/local/bin/kw-entrypoint.sh"]
