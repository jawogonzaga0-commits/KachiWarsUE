#!/usr/bin/env bash
# Kachi Wars — One-Click macOS .app & .dmg Generator (Unreal Engine 5.8)
# Usage:
#   ./Tools/Build_macOS_DMG.sh                  # Full Development build + DMG (default)
#   ./Tools/Build_macOS_DMG.sh Shipping         # Full Shipping release build + DMG
#   ./Tools/Build_macOS_DMG.sh --dmg-only       # Repackage existing Builds/Mac/*.app into DMG only
#   UE_ROOT="/path/to/UE_5.8" ./Tools/Build_macOS_DMG.sh Development

set -euo pipefail

CONFIG="Development"
DMG_ONLY=0
for arg in "$@"; do
  case "${arg}" in
    --dmg-only)
      DMG_ONLY=1
      ;;
    Development|Shipping|DebugGame)
      CONFIG="${arg}"
      ;;
    -h|--help)
      echo "Usage: $0 [Development|Shipping|DebugGame] [--dmg-only]"
      exit 0
      ;;
    *)
      echo "Unknown option: ${arg}"
      echo "Usage: $0 [Development|Shipping|DebugGame] [--dmg-only]"
      exit 1
      ;;
  esac
done

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
UPROJECT="${PROJECT_DIR}/KachiWarsUE.uproject"
OUT_DIR="${PROJECT_DIR}/Builds"
DMG_STAGE="${OUT_DIR}/DMGStage"
DMG_OUT="${OUT_DIR}/KachiWars_macOS.dmg"
ICNS_SRC="${PROJECT_DIR}/Build/Mac/Application.icns"

echo "=== Kachi Wars macOS .app & .dmg Generator ==="
echo "Project : ${UPROJECT}"
echo "Config  : ${CONFIG}"
echo "Mode    : $([[ ${DMG_ONLY} -eq 1 ]] && echo 'DMG-Only (reuse existing .app)' || echo 'Full Build + Cook + Package + DMG')"
echo "Output  : ${DMG_OUT}"

mkdir -p "${OUT_DIR}"

if [[ ${DMG_ONLY} -eq 0 ]]; then
  # Locate Unreal Engine 5.8 installation on macOS
  if [[ -z "${UE_ROOT:-}" ]]; then
    for candidate in \
      "/Users/Shared/Epic Games/UE_5.8" \
      "/Applications/Epic Games/UE_5.8" \
      "$HOME/Epic Games/UE_5.8"; do
      if [[ -x "${candidate}/Engine/Build/BatchFiles/RunUAT.sh" ]]; then
        UE_ROOT="${candidate}"
        break
      fi
    done
  fi

  if [[ -z "${UE_ROOT:-}" || ! -x "${UE_ROOT}/Engine/Build/BatchFiles/RunUAT.sh" ]]; then
    echo "ERROR: Could not find Unreal Engine 5.8 RunUAT.sh."
    echo "Install UE 5.8 via Epic Games Launcher or set UE_ROOT=/path/to/UE_5.8"
    exit 1
  fi

  if ! command -v xcodebuild >/dev/null 2>&1; then
    echo "ERROR: Xcode / Xcode Command Line Tools not found. Install Xcode from the App Store first."
    exit 1
  fi

  echo "UE_ROOT : ${UE_ROOT}"

  # Clear any Windows Zen projectstore cache if present
  rm -f "${PROJECT_DIR}/Saved/Cooked/Mac/ue.projectstore"

  echo ""
  echo "[1/3] Building, cooking (L_Arena + L_Arena_3Lane), and staging Mac .app..."
  "${UE_ROOT}/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
    -project="${UPROJECT}" \
    -noP4 \
    -platform=Mac \
    -clientconfig="${CONFIG}" \
    -target=KachiWars \
    -build \
    -cook \
    -skipiostore \
    -map=/Game/KachiWars/Maps/L_Arena+/Game/KachiWars/Maps/L_Arena_3Lane \
    -stage \
    -pak \
    -archive \
    -archivedirectory="${OUT_DIR}" \
    -nodebuginfo \
    -unattended \
    -utf8output
else
  echo ""
  echo "[1/3] Skipping UE BuildCookRun (--dmg-only)..."
fi

# Locate the staged .app bundle (UE 5.8 outputs under Builds/Mac or Builds/MacNoEditor)
APP_BUNDLE=""
for candidate in \
  "${OUT_DIR}/Mac/KachiWars.app" \
  "${OUT_DIR}/Mac/KachiWarsUE.app" \
  "${OUT_DIR}/MacNoEditor/KachiWars.app" \
  "${OUT_DIR}/MacNoEditor/KachiWarsUE.app"; do
  if [[ -d "${candidate}" ]]; then
    APP_BUNDLE="${candidate}"
    break
  fi
done

if [[ -z "${APP_BUNDLE}" ]]; then
  APP_BUNDLE="$(find "${OUT_DIR}" -maxdepth 3 -name "*.app" -type d | head -n 1 || true)"
fi

if [[ -z "${APP_BUNDLE}" || ! -d "${APP_BUNDLE}" ]]; then
  echo "ERROR: Could not find packaged .app bundle under ${OUT_DIR}"
  exit 1
fi

echo ""
echo "[2/3] Patching LAN Info.plist permissions, applying icon & signing ${APP_BUNDLE}..."

# Inject macOS Sequoia/Sonoma Local Network permission prompt so Mac <-> Windows LAN works cleanly
INFO_PLIST="${APP_BUNDLE}/Contents/Info.plist"
if [[ -f "${INFO_PLIST}" && -x "/usr/libexec/PlistBuddy" ]]; then
  /usr/libexec/PlistBuddy -c "Delete :NSLocalNetworkUsageDescription" "${INFO_PLIST}" 2>/dev/null || true
  /usr/libexec/PlistBuddy -c "Add :NSLocalNetworkUsageDescription string Kachi Wars uses your local network to discover and join LAN matches with nearby Mac and Windows players." "${INFO_PLIST}" || true
  /usr/libexec/PlistBuddy -c "Delete :CFBundleDisplayName" "${INFO_PLIST}" 2>/dev/null || true
  /usr/libexec/PlistBuddy -c "Add :CFBundleDisplayName string Kachi Wars" "${INFO_PLIST}" || true
fi

if [[ -f "${ICNS_SRC}" && -d "${APP_BUNDLE}/Contents/Resources" ]]; then
  cp -f "${ICNS_SRC}" "${APP_BUNDLE}/Contents/Resources/Application.icns"
  cp -f "${ICNS_SRC}" "${APP_BUNDLE}/Contents/Resources/UE.icns" 2>/dev/null || true
fi

# Clear any extended attributes & ad-hoc sign so Apple Silicon Macs launch cleanly
xattr -cr "${APP_BUNDLE}" 2>/dev/null || true
SIGN_IDENTITY="${MAC_SIGN_IDENTITY:--}"
codesign --force --deep --sign "${SIGN_IDENTITY}" "${APP_BUNDLE}" || true

echo ""
echo "[3/3] Generating compressed drag-to-Applications DMG -> ${DMG_OUT}..."
# Detach any stale mounted volume with the same name
if [[ -d "/Volumes/Kachi Wars" ]]; then
  hdiutil detach "/Volumes/Kachi Wars" -force 2>/dev/null || true
fi

rm -rf "${DMG_STAGE}" "${DMG_OUT}"
mkdir -p "${DMG_STAGE}"
cp -R "${APP_BUNDLE}" "${DMG_STAGE}/KachiWars.app"
ln -s /Applications "${DMG_STAGE}/Applications"

hdiutil create \
  -volname "Kachi Wars" \
  -srcfolder "${DMG_STAGE}" \
  -ov \
  -format UDZO \
  -imagekey zlib-level=9 \
  "${DMG_OUT}"

rm -rf "${DMG_STAGE}"

echo ""
echo "=== DONE ==="
ls -lh "${DMG_OUT}"
echo "Double-click ${DMG_OUT} and drag KachiWars.app into Applications to install."
if command -v open >/dev/null 2>&1 && [[ -t 1 ]]; then
  open -R "${DMG_OUT}" 2>/dev/null || true
fi
