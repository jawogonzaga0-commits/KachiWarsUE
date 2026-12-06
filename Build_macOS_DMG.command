#!/usr/bin/env bash
# Double-click this file in macOS Finder to build KachiWars.app and generate Builds/KachiWars_macOS.dmg
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "${PROJECT_DIR}"

if ! bash "${PROJECT_DIR}/Tools/Build_macOS_DMG.sh" "$@"; then
  echo ""
  echo "Build failed. Press Enter to close..."
  read -r _
  exit 1
fi

echo ""
echo "Success! Press Enter to close..."
read -r _
