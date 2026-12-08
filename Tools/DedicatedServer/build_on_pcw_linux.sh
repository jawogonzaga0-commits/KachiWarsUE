#!/usr/bin/env bash
# ==============================================================================
# Kachi Wars UE 5.9 — Linux Headless Dedicated Server Builder for pcw-ai-web
# ==============================================================================
# Builds the native Linux `KachiWarsServer` target (preferred, when UE_ROOT is a
# UE 5.9 source build) or headless Linux `KachiWars` target under /srv/kachiwars-ue
# using low CPU/IO priority (`nice -n 19 ionice -c 3`) and a hard cap on parallel
# compile actions (default: 24 cores max). Uses NO personal tokens on the server.
#
# Usage (on pcw-ai-web):
#   UE_ROOT=/srv/ue59-src MAX_CORES=24 \
#     bash /srv/kachiwars-ue/KachiWarsUE/Tools/DedicatedServer/build_on_pcw_linux.sh
#
# Output:
#   /srv/kachiwars-ue/builds/LinuxServer/KachiWarsServer.sh   (source build)
#   or /srv/kachiwars-ue/builds/LinuxHeadless/KachiWars.sh    (installed build)
# ==============================================================================
set -euo pipefail

WORK_ROOT="${WORK_ROOT:-/srv/kachiwars-ue}"
PROJECT_DIR="${PROJECT_DIR:-${WORK_ROOT}/KachiWarsUE}"
UPROJECT="${PROJECT_DIR}/KachiWarsUE.uproject"
UE_ROOT="${UE_ROOT:-/srv/ue59-src}"
# Default to Development: UE 5.9 Linux Shipping headless builds hang before opening
# UDP 7777 and suppress -log stdout diagnostics; Development opens UDP 7777 reliably.
CONFIG="${CONFIG:-Development}"
MAX_CORES="${MAX_CORES:-24}"
MAPS="${MAPS:-/Game/KachiWars/Maps/L_Arena+/Game/KachiWars/Maps/L_Arena_3Lane+/Game/KachiWars/Maps/L_Arena_Skybridge+/Game/KachiWars/Maps/L_Arena_Tropical}"

if [[ ! -f "${UPROJECT}" ]]; then
  echo "ERROR: KachiWarsUE.uproject not found at ${UPROJECT}" >&2
  exit 1
fi

RUNUAT="${UE_ROOT}/Engine/Build/BatchFiles/RunUAT.sh"
if [[ ! -x "${RUNUAT}" ]]; then
  echo "ERROR: RunUAT.sh not found/executable at ${RUNUAT}. Set UE_ROOT=/path/to/UE_5.9." >&2
  exit 1
fi

# Restrict UnrealBuildTool parallel actions to MAX_CORES (default 24)
UBT_CFG_DIR="${HOME}/.config/Unreal Engine/UnrealBuildTool"
mkdir -p "${UBT_CFG_DIR}"
cat > "${UBT_CFG_DIR}/BuildConfiguration.xml" <<EOF
<?xml version="1.0" encoding="utf-8" ?>
<Configuration xmlns="https://www.unrealengine.com/BuildConfiguration">
  <BuildConfiguration>
    <MaxParallelActions>${MAX_CORES}</MaxParallelActions>
  </BuildConfiguration>
  <LocalExecutor>
    <MaxProcessorCount>${MAX_CORES}</MaxProcessorCount>
  </LocalExecutor>
</Configuration>
EOF

IS_INSTALLED=0
if [[ -f "${UE_ROOT}/Engine/Build/InstalledBuild.txt" ]]; then
  IS_INSTALLED=1
fi

if [[ "${IS_INSTALLED}" -eq 0 ]]; then
  ARCHIVE_DIR="${WORK_ROOT}/builds/LinuxServer"
  MODE_LABEL="Linux Dedicated Server (KachiWarsServer)"
  UAT_MODE_ARGS=(-server -noclient "-serverconfig=${CONFIG}")
else
  ARCHIVE_DIR="${WORK_ROOT}/builds/LinuxHeadless"
  MODE_LABEL="Headless Linux Game Server (KachiWars -KWDedicatedServer -nullrhi)"
  UAT_MODE_ARGS=("-clientconfig=${CONFIG}")
fi

mkdir -p "${ARCHIVE_DIR}"

echo "================================================================"
echo " Building Kachi Wars UE 5.9 on $(hostname)"
echo " Mode       : ${MODE_LABEL}"
echo " UE_ROOT    : ${UE_ROOT}"
echo " Project    : ${UPROJECT}"
echo " ArchiveDir : ${ARCHIVE_DIR}"
echo " Priority   : nice -n 19 ionice -c 3 | MaxCores=${MAX_CORES}"
echo " Maps       : ${MAPS}"
echo "================================================================"

nice -n 19 ionice -c 3 "${RUNUAT}" BuildCookRun \
  "-project=${UPROJECT}" \
  -noP4 \
  -platform=Linux \
  "${UAT_MODE_ARGS[@]}" \
  "-map=${MAPS}" \
  -build \
  -cook \
  -stage \
  -pak \
  -iostore \
  -archive \
  "-archivedirectory=${ARCHIVE_DIR}" \
  -utf8output \
  -unattended \
  -AdditionalCookerOptions="-unattended -nopause -nosplash -nullrhi"

echo ""
echo "Build complete: ${ARCHIVE_DIR}"
if [[ "${IS_INSTALLED}" -eq 0 ]]; then
  echo "Start command (registers to https://game.pcworth.com on UDP 7777 — cross-play ready for .exe UDP + Browser Wasm relay):"
  echo "  API_URL=https://game.pcworth.com PUBLIC_ENDPOINT=222.127.105.14:7777 PORT=7777 MAP_NAME=L_Arena \\"
  echo "    SERVER_BIN=${ARCHIVE_DIR}/LinuxServer/KachiWarsServer.sh \\"
  echo "    bash ${PROJECT_DIR}/Tools/OnlineServer/start_dedicated_server.sh"
else
  echo "Start command (headless game fallback on UDP 7777 — cross-play ready for .exe UDP + Browser Wasm relay):"
  echo "  ${ARCHIVE_DIR}/Linux/KachiWars.sh '/Game/KachiWars/Maps/L_Arena?listen?KWDedicated=1' \\"
  echo "    -KWDedicatedServer -nullrhi -nosound -unattended -nop4 -log -Port=7777 \\"
  echo "    -KWOnline=1 -KWLobby=1 -KWOnlineApi=https://game.pcworth.com \\"
  echo "    -KWRoomId=kw-ded-7777 -KWRoomName=Kachi_Wars_Dedicated_Arena \\"
  echo "    -KWPublicEndpoint=222.127.105.14:7777 -KWTeamSize=4 -KWKillLimit=50 -KWFillBots=1"
fi
