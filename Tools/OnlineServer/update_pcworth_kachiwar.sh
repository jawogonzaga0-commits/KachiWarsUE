#!/usr/bin/env bash
# Safe, idempotent updater for https://www.pcworth.com/kachiwar/
# Deploys the UE 5.9 Wasm + WebGPU 3-map Shipping bundle (Classic Coliseum v2 PBR,
# 3-Lane Cyber Rift, Skybridge ARAM + updated tower rules for both Skybridge & 3-Lane)
# while STRICTLY PRESERVING PC Worth's SSO files (kw-config.js, kw-account.js) and
# Rain's customized index.html!
#
# Usage:
#   bash update_pcworth_kachiwar.sh /var/www/pcworth/kachiwar
#   bash update_pcworth_kachiwar.sh /var/www/pcworth/kachiwar /path/to/KachiWars_Wasm_v1.3.1.zip
set -euo pipefail

WEBROOT="${1:-}"
ZIP_SRC="${2:-https://github.com/jawogonzaga0-commits/KachiWarsUE/releases/download/v1.3.1-wasm/KachiWars_Wasm_v1.3.1.zip}"

if [[ -z "$WEBROOT" || ! -d "$WEBROOT" ]]; then
  echo "Usage: $0 <kachiwar_webroot_dir> [zip_url_or_local_path]" >&2
  exit 1
fi

TMPDIR="$(mktemp -d)"
trap 'rm -rf "$TMPDIR"' EXIT

ZIP_FILE="$TMPDIR/KachiWars_Wasm.zip"
if [[ "$ZIP_SRC" =~ ^https?:// ]]; then
  echo "[1/4] Downloading Wasm bundle from $ZIP_SRC ..."
  curl -fL --retry 3 "$ZIP_SRC" -o "$ZIP_FILE"
else
  cp "$ZIP_SRC" "$ZIP_FILE"
fi

STAGE="$TMPDIR/stage"
mkdir -p "$STAGE"
echo "[2/4] Extracting archive..."
unzip -q "$ZIP_FILE" -d "$STAGE"

if [[ ! -f "$STAGE/wasm-manifest.json" || ! -f "$STAGE/KachiWarsUE/Content/Paks/pakchunk0-Wasm.ucas" ]]; then
  echo "ERROR: Invalid Wasm archive — missing wasm-manifest.json or pakchunk0-Wasm.ucas" >&2
  exit 2
fi

echo "[3/4] Syncing UE 5.9 Wasm binaries, paks & manifests into $WEBROOT (preserving kw-config.js, kw-account.js & existing index.html)..."
# Clean old UE binary/pak subtrees so stale chunks never mismatch wasm-manifest.json
rm -rf "$WEBROOT/Engine" "$WEBROOT/KachiWarsUE"
cp -a "$STAGE/Engine" "$WEBROOT/Engine"
cp -a "$STAGE/KachiWarsUE" "$WEBROOT/KachiWarsUE"

# Update root UE loader JS, Service Worker, manifests, and .br siblings (never touch kw-*.js)
for f in "$STAGE"/*; do
  base="$(basename "$f")"
  case "$base" in
    Engine|KachiWarsUE|kw-*.js) continue ;;
    index.html|index.html.br)
      if [[ -f "$WEBROOT/index.html" ]]; then
        echo "  [keep] Preserving existing $WEBROOT/$base (new template saved to $WEBROOT/index.ue-latest.html)"
        [[ "$base" == "index.html" ]] && cp -a "$f" "$WEBROOT/index.ue-latest.html"
        continue
      fi
      ;;
  esac
  cp -a "$f" "$WEBROOT/$base"
done

echo "[4/4] Done! Updated $WEBROOT with v1.3.1-wasm (Classic Coliseum v2 PBR, 3-Lane Cyber Rift & Skybridge ARAM with ramping/defense-pen tower rules)."
echo "Note: Remember to purge Cloudflare cache for /kachiwar/wasm-manifest.json, /kachiwar/wasm-cache.json, and /kachiwar/sw.js so browsers load the new build immediately."
