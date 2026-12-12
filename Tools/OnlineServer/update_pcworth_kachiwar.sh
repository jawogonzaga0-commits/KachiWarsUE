#!/usr/bin/env bash
# Safe, idempotent updater for https://www.pcworth.com/kachiwar/
# Deploys the UE 5.9 Wasm + WebGPU 4-map Shipping bundle (Classic Coliseum v2 PBR,
# 3-Lane Cyber Rift, Skybridge ARAM, and Tropical Unite Island with PC Worth Center Logo,
# Pokémon UNITE scoring/goals/jump pads/final-2-min 2x, Blu's 3D monsters, and T1-T6 + Core Lv.5 Shop)
# while STRICTLY PRESERVING PC Worth's SSO files (kw-config.js, kw-account.js) and
# Rain's customized index.html!
#
# Usage:
#   bash update_pcworth_kachiwar.sh /var/www/pcworth/kachiwar
#   bash update_pcworth_kachiwar.sh /var/www/pcworth/kachiwar /path/to/KachiWars_Wasm_v1.3.20.zip
#   bash update_pcworth_kachiwar.sh /var/www/pcworth/kachiwar <wasm_zip> <arena_zip_url|arena_zip|arena_dist_dir>
#
# Kachi Arena (Blu's Three.js client) is deployed next to the Wasm game at <webroot>/arena
# (https://www.pcworth.com/kachiwar/arena/). Arena options (args or environment):
#   ARENA_SRC     3rd arg or env: zip URL, local zip, or a local client/dist folder.
#                 Default: KachiArena_Web_v<ver>.zip from the same v<ver>-wasm GitHub release as the Wasm zip
#                 (built by Tools/OnlineServer/package_kachiarena_web.ps1).
#   ARENA_WS_URL  WebSocket the arena connects to (written into <webroot>/arena/ka-config.js).
#                 Default: wss://game.pcworth.com/kachiwar/arena/ws
#                 game.pcworth.com must run the current server.mjs (with arena_bridge.mjs) for this to work.
#   SKIP_ARENA=1  Do not touch <webroot>/arena at all.
#   ARENA_REWRITE_CONFIG=1  Regenerate ka-config.js from ARENA_WS_URL even if one already exists
#                 (by default an existing ka-config.js is preserved).
set -euo pipefail

WEBROOT="${1:-}"
ZIP_SRC="${2:-https://github.com/jawogonzaga0-commits/KachiWarsUE/releases/download/v1.3.20-wasm/KachiWars_Wasm_v1.3.20.zip}"
ARENA_SRC="${3:-${ARENA_SRC:-}}"
ARENA_WS_URL_EXPLICIT="${ARENA_WS_URL:+1}"
ARENA_WS_URL="${ARENA_WS_URL:-wss://game.pcworth.com/kachiwar/arena/ws}"
SKIP_ARENA="${SKIP_ARENA:-0}"
ARENA_REWRITE_CONFIG="${ARENA_REWRITE_CONFIG:-0}"
KW_RELEASES_BASE="https://github.com/jawogonzaga0-commits/KachiWarsUE/releases/download"

if [[ -z "$WEBROOT" || ! -d "$WEBROOT" ]]; then
  echo "Usage: $0 <kachiwar_webroot_dir> [zip_url_or_local_path] [arena_zip_url|arena_zip|arena_dist_dir]" >&2
  exit 1
fi
# Normalise the web root (no trailing slash) so "$WEBROOT/arena" is always a direct child.
WEBROOT="$(cd "$WEBROOT" && pwd -P)"

if [[ "$SKIP_ARENA" != "1" ]]; then
  if [[ -z "$ARENA_SRC" ]]; then
    # Derive the arena zip from the same release version as the Wasm zip.
    WASM_VER=""
    if [[ "$ZIP_SRC" =~ KachiWars_Wasm_v([0-9]+(\.[0-9]+)+)\.zip$ ]]; then
      WASM_VER="${BASH_REMATCH[1]}"
    elif [[ "$ZIP_SRC" =~ /v([0-9]+(\.[0-9]+)+)-wasm/ ]]; then
      WASM_VER="${BASH_REMATCH[1]}"
    fi
    if [[ -z "$WASM_VER" ]]; then
      echo "ERROR: cannot derive the release version from '$ZIP_SRC' to locate KachiArena_Web_v<ver>.zip." >&2
      echo "       Pass the arena zip/dist as the 3rd argument (or ARENA_SRC=...), or set SKIP_ARENA=1." >&2
      exit 1
    fi
    if [[ "$ZIP_SRC" =~ ^https?:// ]]; then
      ARENA_SRC="${ZIP_SRC%/*}/KachiArena_Web_v${WASM_VER}.zip"
    else
      ARENA_SRC="$KW_RELEASES_BASE/v${WASM_VER}-wasm/KachiArena_Web_v${WASM_VER}.zip"
    fi
  fi
  # ka-config.js embeds this inside a JS string: only allow plain ws(s):// URLs.
  ws_url_re="^wss?://[^[:space:]\"'\\\\<>\`]+\$"
  if [[ ! "$ARENA_WS_URL" =~ $ws_url_re ]]; then
    echo "ERROR: ARENA_WS_URL must be a ws:// or wss:// URL without quotes/spaces (got '$ARENA_WS_URL')" >&2
    exit 1
  fi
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

# Fetch + validate the Kachi Arena client BEFORE touching the web root, so a bad arena
# source never leaves a half-updated site.
ARENA_ROOT=""
if [[ "$SKIP_ARENA" != "1" ]]; then
  ARENA_STAGE="$TMPDIR/arena_stage"
  mkdir -p "$ARENA_STAGE"
  if [[ -d "$ARENA_SRC" ]]; then
    echo "[arena] Copying Kachi Arena client from folder $ARENA_SRC ..."
    cp -a "$ARENA_SRC/." "$ARENA_STAGE/"
  else
    ARENA_ZIP="$TMPDIR/KachiArena_Web.zip"
    if [[ "$ARENA_SRC" =~ ^https?:// ]]; then
      echo "[arena] Downloading Kachi Arena client from $ARENA_SRC ..."
      curl -fL --retry 3 "$ARENA_SRC" -o "$ARENA_ZIP" || {
        echo "ERROR: could not download Kachi Arena zip $ARENA_SRC (upload it to the release, pass a 3rd arg/ARENA_SRC, or set SKIP_ARENA=1)" >&2
        exit 3
      }
    elif [[ -f "$ARENA_SRC" ]]; then
      cp "$ARENA_SRC" "$ARENA_ZIP"
    else
      echo "ERROR: ARENA_SRC '$ARENA_SRC' is not a URL, zip file, or folder (set SKIP_ARENA=1 to skip the arena)" >&2
      exit 3
    fi
    unzip -q "$ARENA_ZIP" -d "$ARENA_STAGE"
  fi
  # Accept a zip/folder that wraps the build in one top-level folder (e.g. dist/).
  ARENA_ROOT="$ARENA_STAGE"
  if [[ ! -f "$ARENA_ROOT/index.html" ]]; then
    shopt -s nullglob
    arena_entries=("$ARENA_ROOT"/*)
    shopt -u nullglob
    if [[ ${#arena_entries[@]} -eq 1 && -f "${arena_entries[0]}/index.html" ]]; then
      ARENA_ROOT="${arena_entries[0]}"
    fi
  fi
  if [[ ! -f "$ARENA_ROOT/index.html" ]] || ! compgen -G "$ARENA_ROOT/assets/index-*.js" > /dev/null; then
    echo "ERROR: Invalid Kachi Arena build — missing index.html or assets/index-*.js (expected the contents of Tools/KachiArena/client/dist)" >&2
    exit 3
  fi
  if [[ -n "$(find "$ARENA_ROOT" -name '*\\*' -print -quit)" ]]; then
    echo "ERROR: Kachi Arena archive has backslash paths (zipped with an old Compress-Archive); rebuild it with package_kachiarena_web.ps1" >&2
    exit 3
  fi
  if [[ -e "$ARENA_ROOT/arena" ]]; then
    echo "ERROR: Kachi Arena build contains a nested 'arena' entry; refusing to deploy arena/arena" >&2
    exit 3
  fi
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
    arena|arena.new|arena.old)
      # The arena client is deployed separately below; copying it here would nest arena/arena.
      echo "  [skip] Wasm archive entry '$base' (Kachi Arena is deployed separately)"
      continue
      ;;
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

if [[ "$SKIP_ARENA" != "1" ]]; then
  ARENA_DIR="$WEBROOT/arena"
  ARENA_NEW="$WEBROOT/arena.new"
  ARENA_OLD="$WEBROOT/arena.old"
  echo "[arena] Staging Kachi Arena client into $ARENA_NEW ..."
  rm -rf "$ARENA_NEW" "$ARENA_OLD"   # leftovers from an interrupted run
  mkdir "$ARENA_NEW"
  cp -a "$ARENA_ROOT/." "$ARENA_NEW/"

  # ka-config.js tells the static page where the arena WebSocket lives (page-relative ./ws
  # does not exist on the static web root). Precedence: live copy > copy shipped in the build > generated.
  if [[ -f "$ARENA_DIR/ka-config.js" && "$ARENA_REWRITE_CONFIG" != "1" ]]; then
    echo "  [keep] Preserving existing $ARENA_DIR/ka-config.js"
    cp -a "$ARENA_DIR/ka-config.js" "$ARENA_NEW/ka-config.js"
    if [[ -n "$ARENA_WS_URL_EXPLICIT" ]] && ! grep -qF "$ARENA_WS_URL" "$ARENA_NEW/ka-config.js"; then
      echo "  [warn] ARENA_WS_URL=$ARENA_WS_URL differs from the preserved ka-config.js; rerun with ARENA_REWRITE_CONFIG=1 to replace it." >&2
    fi
  elif [[ -f "$ARENA_NEW/ka-config.js" && "$ARENA_REWRITE_CONFIG" != "1" ]]; then
    echo "  [keep] Using ka-config.js shipped in the arena build"
  else
    echo "  [write] ka-config.js -> $ARENA_WS_URL"
    cat > "$ARENA_NEW/ka-config.js" <<EOF
// Kachi Arena runtime config, written by update_pcworth_kachiwar.sh and preserved on later deploys.
// The arena WebSocket is served by server.mjs (arena_bridge.mjs) on the game API host.
// A ?ws= or ?server= query parameter still overrides this.
(function () {
  var q = new URLSearchParams(location.search);
  if (!window.KACHI_SERVER && !q.get('ws') && !q.get('server')) {
    window.KACHI_SERVER = '$ARENA_WS_URL';
  }
})();
EOF
  fi

  # Load ka-config.js before the module bundle (idempotent: skipped when already referenced).
  if grep -q 'ka-config\.js' "$ARENA_NEW/index.html"; then
    echo "  [ok] index.html already loads ka-config.js"
  else
    KA_TAG='<script src="./ka-config.js"></script>'
    if grep -qiE '<script[^>]*type=["'"'"']?module' "$ARENA_NEW/index.html"; then
      awk -v tag="$KA_TAG" '
        !done && tolower($0) ~ /<script[^>]*type=["'"'"']?module/ {
          match($0, /^[ \t]*/); print substr($0, 1, RLENGTH) tag; done = 1
        }
        { print }' "$ARENA_NEW/index.html" > "$ARENA_NEW/index.html.tmp"
    elif grep -qi '</head>' "$ARENA_NEW/index.html"; then
      awk -v tag="$KA_TAG" '
        !done && tolower($0) ~ /<\/head>/ { print "  " tag; done = 1 }
        { print }' "$ARENA_NEW/index.html" > "$ARENA_NEW/index.html.tmp"
    else
      echo "ERROR: cannot find a module <script> or </head> in arena index.html to inject ka-config.js" >&2
      exit 4
    fi
    mv "$ARENA_NEW/index.html.tmp" "$ARENA_NEW/index.html"
    grep -q 'ka-config\.js' "$ARENA_NEW/index.html" || { echo "ERROR: ka-config.js injection failed" >&2; exit 4; }
    echo "  [inject] index.html now loads ./ka-config.js before the module script"
  fi
  # Pre-compressed index.html.br would be stale after the injection; drop it.
  rm -f "$ARENA_NEW/index.html.br" "$ARENA_NEW/index.html.gz"

  # Swap: arena -> arena.old, arena.new -> arena, then remove arena.old.
  if [[ -e "$ARENA_DIR" || -L "$ARENA_DIR" ]]; then
    mv "$ARENA_DIR" "$ARENA_OLD"
  fi
  if [[ -e "$ARENA_DIR" ]]; then
    echo "ERROR: $ARENA_DIR still exists after moving it aside; refusing to nest arena.new inside it" >&2
    exit 4
  fi
  mv "$ARENA_NEW" "$ARENA_DIR"
  rm -rf "$ARENA_OLD"
  echo "[arena] Kachi Arena deployed to $ARENA_DIR (WebSocket: see $ARENA_DIR/ka-config.js)"
fi

echo "[4/4] Done! Updated $WEBROOT with v1.3.20-wasm (Support & Tank Item Armory: 16 new T1-T6 + Core Lv.1-5 items with custom icons, TANK & SUP shop tabs, HealPower, Tenacity, Thornmail reflect, 12m Guardian Armor Aura, Sanctuary Wave, Rescue Cleanse & Fortress Mode actives; plus 2 new unique Strength pure-melee heroes: Kachi Titan with dual hydraulic seismic power-fists & Kachi Brutus with double-bladed crimson plasma greataxe & ripper claw, complete with bespoke melee animations, Niagara VFX, skill icons, 3D portraits & 12-hero UI)."
echo "Note: Remember to purge Cloudflare cache for /kachiwar/wasm-compat.js, /kachiwar/wasm-play.js, /kachiwar/wasm-manifest.json, /kachiwar/wasm-cache.json, and /kachiwar/sw.js so browsers load the new build immediately."
if [[ "$SKIP_ARENA" != "1" ]]; then
  echo "Kachi Arena: also purge /kachiwar/arena/, /kachiwar/arena/index.html and /kachiwar/arena/ka-config.js"
  echo "  (assets/index-*.js are content-hashed and need no purge)."
  echo "Kachi Arena multiplayer needs game.pcworth.com to run the CURRENT server.mjs (with arena_bridge.mjs)"
  ARENA_WS_EFFECTIVE="$(grep -oE "wss?://[^'\"[:space:]]+" "$WEBROOT/arena/ka-config.js" 2>/dev/null | head -n1 || true)"
  echo "  serving the arena WebSocket at ${ARENA_WS_EFFECTIVE:-$ARENA_WS_URL} (check arenaWsPaths in: curl -s https://game.pcworth.com/api/health)"
fi
