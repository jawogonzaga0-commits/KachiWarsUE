#!/usr/bin/env bash
# ==============================================================================
# Kachi Wars — 1-Command Ubuntu/Debian Two-App Simso Production Installer (v2.0)
# ==============================================================================
# Production URL target: https://www.pcworth.com/kachiwar (default BASE_PATH=/kachiwar)
#
# Installs and configures:
#   - Node.js 22 LTS runtime & zero-dependency Kachi Wars Server (server.mjs v2.0.0)
#   - App A (LoL-Style Web Lobby SPA): Tools/LobbyWeb/dist -> /opt/kachiwars/lobby-dist
#   - App B (UE 5.9 WASM WebGPU Engine): wasm-dist/ -> /opt/kachiwars/wasm-dist
#   - Persistent JSON database directory -> /opt/kachiwars/data
#   - Strong HMAC-SHA256 KW_AUTH_SECRET & KW_JWT_SECRET in /opt/kachiwars/server.env
#   - Caddy v2 HTTPS/WSS reverse proxy (automatic Let's Encrypt or local TLS)
#   - /etc/systemd/system/kachiwars-server.service (auto-start on boot)
#   - UFW firewall rules: 22/tcp, 80/tcp, 443/tcp, 8090/tcp, 7777:7800/udp
#   - Live verification of /kachiwar/api/health, /kachiwar/, and /kachiwar/engine/
#
# Usage (Simso Production behind www.pcworth.com Nginx/Cloudflare):
#   sudo bash deploy_public_server.sh \
#     --public-ip 100.84.133.34 \
#     --public-url https://www.pcworth.com/kachiwar \
#     --base-path /kachiwar \
#     --auth-secret "$(openssl rand -hex 32)" \
#     --skip-caddy
#
# Usage (Standalone HTTPS + Auto-Spawn Linux Dedicated Server):
#   sudo bash deploy_public_server.sh \
#     --public-ip 100.84.133.34 \
#     --public-url https://www.pcworth.com/kachiwar \
#     --orchestrator-mode process \
#     --dedicated-bin /opt/kachiwars/dedicated/KachiWarsServer.sh
# ==============================================================================

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

PUBLIC_IP=""
PUBLIC_URL=""
DOMAIN=""
BASE_PATH="/kachiwar"
BASE_PATH_EXPLICIT="0"
LOBBY_DIST_SRC=""
WASM_DIST_SRC=""
BUILD_LOBBY="0"
AUTH_SECRET=""
JWT_SECRET=""
ORCHESTRATOR_MODE=""
DEDICATED_BIN=""
DEDICATED_DOCKER_IMAGE="kachiwars-dedi:latest"
AGONES_ALLOCATOR_URL=""
DEFAULT_ENDPOINT=""
PORT="8090"
MATCHMAKING_AUTO_START_SEC="6"
ACME_EMAIL=""
SKIP_UFW="0"
SKIP_CADDY="0"

usage() {
  cat <<'EOF'
Kachi Wars Two-App Public Server Setup (Ubuntu/Debian — server.mjs v2.0.0)

Required:
  --public-ip <IP>                 Public IPv4 address of this server (e.g. 100.84.133.34)

Optional:
  --public-url <URL>               Full public URL (e.g. https://www.pcworth.com/kachiwar).
                                   Automatically derives PUBLIC_ORIGIN, DOMAIN, and BASE_PATH.
  --base-path <PATH>               Subpath mount prefix (default: /kachiwar; "" disables subpath)
  --domain <DOMAIN>                Public domain for Caddy automatic Let's Encrypt HTTPS/WSS
                                   (e.g. www.pcworth.com or 100-84-133-34.sslip.io).
  --lobby-dist <DIR>               Path to built App A LobbyWeb/dist directory
                                   (auto-detects ../LobbyWeb/dist or ./lobby-dist).
  --build-lobby                    Force rebuilding ../LobbyWeb via npm ci && npm run build.
  --wasm-dist <DIR>                Path to packaged App B UE 5.9 wasm-dist directory
                                   (default: ./wasm-dist alongside this script).
  --auth-secret <SECRET>           Shared HMAC-SHA256 KW_AUTH_SECRET for match tokens &
                                   /api/internal/match-result (auto-generated if omitted).
  --jwt-secret <SECRET>            Optional KW_JWT_SECRET for App A auth sessions
                                   (auto-generated if omitted).
  --orchestrator-mode <MODE>       Dedicated server orchestrator: none | process | docker | agones
                                   (auto-set to `process` when --dedicated-bin is provided).
  --dedicated-bin <PATH>           Path to Linux UE Dedicated Server executable/wrapper
                                   (e.g. /opt/kachiwars/dedicated/KachiWarsServer.sh).
  --dedicated-docker-image <IMG>   Docker image for ORCHESTRATOR_MODE=docker
                                   (default: kachiwars-dedi:latest).
  --agones-allocator-url <URL>     Agones allocator URL for ORCHESTRATOR_MODE=agones.
  --default-endpoint <IP:PORT>     Always-on Dedicated Server endpoint (e.g. 100.84.133.34:7777).
  --port <PORT>                    Internal Node HTTP/WS listen port (default: 8090)
  --matchmaking-auto-start <SEC>   Seconds before solo/partial queue auto-starts (default: 6)
  --acme-email <EMAIL>             Email for Let's Encrypt certificate notifications (optional)
  --skip-caddy                     Skip installing/configuring Caddy (behind existing Nginx)
  --skip-ufw                       Skip modifying UFW firewall rules
  -h, --help                       Show this help message
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --public-ip)
      PUBLIC_IP="${2:-}"
      shift 2
      ;;
    --public-url)
      PUBLIC_URL="${2:-}"
      shift 2
      ;;
    --base-path)
      BASE_PATH="${2:-}"
      BASE_PATH_EXPLICIT="1"
      shift 2
      ;;
    --domain)
      DOMAIN="${2:-}"
      shift 2
      ;;
    --lobby-dist)
      LOBBY_DIST_SRC="${2:-}"
      shift 2
      ;;
    --build-lobby)
      BUILD_LOBBY="1"
      shift 1
      ;;
    --wasm-dist)
      WASM_DIST_SRC="${2:-}"
      shift 2
      ;;
    --auth-secret)
      AUTH_SECRET="${2:-}"
      shift 2
      ;;
    --jwt-secret)
      JWT_SECRET="${2:-}"
      shift 2
      ;;
    --orchestrator-mode)
      ORCHESTRATOR_MODE="${2:-}"
      shift 2
      ;;
    --dedicated-bin)
      DEDICATED_BIN="${2:-}"
      shift 2
      ;;
    --dedicated-docker-image)
      DEDICATED_DOCKER_IMAGE="${2:-kachiwars-dedi:latest}"
      shift 2
      ;;
    --agones-allocator-url)
      AGONES_ALLOCATOR_URL="${2:-}"
      shift 2
      ;;
    --default-endpoint)
      DEFAULT_ENDPOINT="${2:-}"
      shift 2
      ;;
    --port)
      PORT="${2:-8090}"
      shift 2
      ;;
    --matchmaking-auto-start)
      MATCHMAKING_AUTO_START_SEC="${2:-6}"
      shift 2
      ;;
    --acme-email)
      ACME_EMAIL="${2:-}"
      shift 2
      ;;
    --skip-caddy)
      SKIP_CADDY="1"
      shift 1
      ;;
    --skip-ufw)
      SKIP_UFW="1"
      shift 1
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "ERROR: Unknown argument: $1" >&2
      usage
      exit 1
      ;;
  esac
done

if [[ "${EUID}" -ne 0 ]]; then
  echo "ERROR: Please run this script with sudo or as root." >&2
  exit 1
fi

if [[ -z "${PUBLIC_IP}" ]]; then
  echo "ERROR: --public-ip <IPv4> is required." >&2
  usage
  exit 1
fi

if ! [[ "${PUBLIC_IP}" =~ ^([0-9]{1,3}\.){3}[0-9]{1,3}$ ]]; then
  echo "WARNING: '${PUBLIC_IP}' does not look like an IPv4 address." >&2
  echo "         UE 5.9 Wasm SocketSubsystemWasm requires IPv4 literals in connectEndpoint." >&2
fi

if [[ ! -f "${SCRIPT_DIR}/server.mjs" ]]; then
  echo "ERROR: Could not find server.mjs alongside deploy_public_server.sh (${SCRIPT_DIR})." >&2
  exit 1
fi

# Resolve orchestrator mode default cleanly
if [[ -z "${ORCHESTRATOR_MODE}" ]]; then
  if [[ -n "${AGONES_ALLOCATOR_URL}" ]]; then
    ORCHESTRATOR_MODE="agones"
  elif [[ -n "${DEDICATED_BIN}" ]]; then
    ORCHESTRATOR_MODE="process"
  else
    ORCHESTRATOR_MODE="none"
  fi
fi

case "${ORCHESTRATOR_MODE}" in
  none|process|docker|agones) ;;
  *)
    echo "ERROR: Invalid --orchestrator-mode '${ORCHESTRATOR_MODE}'. Must be none|process|docker|agones." >&2
    exit 1
    ;;
esac

# Derive DOMAIN and BASE_PATH from --public-url when supplied (e.g. https://www.pcworth.com/kachiwar)
PUBLIC_URL="${PUBLIC_URL%/}"
if [[ -n "${PUBLIC_URL}" ]]; then
  URL_NO_SCHEME="${PUBLIC_URL#http://}"
  URL_NO_SCHEME="${URL_NO_SCHEME#https://}"
  URL_HOSTPORT="${URL_NO_SCHEME%%/*}"
  URL_HOST="${URL_HOSTPORT%%:*}"
  if [[ -z "${DOMAIN}" && -n "${URL_HOST}" && ! "${URL_HOST}" =~ ^([0-9]{1,3}\.){3}[0-9]{1,3}$ ]]; then
    DOMAIN="${URL_HOST}"
  fi
  if [[ "${BASE_PATH_EXPLICIT}" != "1" && "${URL_NO_SCHEME}" == */* ]]; then
    URL_PATH="/${URL_NO_SCHEME#*/}"
    BASE_PATH="${URL_PATH%/}"
  fi
fi

# Normalize BASE_PATH (leading slash, no trailing slash; empty disables extra subpath mount)
if [[ -n "${BASE_PATH}" && "${BASE_PATH}" != "/" ]]; then
  BASE_PATH="/${BASE_PATH#/}"
  BASE_PATH="${BASE_PATH%/}"
else
  if [[ "${BASE_PATH}" == "/" ]]; then
    BASE_PATH=""
  fi
fi

if [[ -n "${PUBLIC_URL}" ]]; then
  PUBLIC_ORIGIN="${PUBLIC_URL}"
elif [[ -n "${DOMAIN}" ]]; then
  PUBLIC_ORIGIN="https://${DOMAIN}${BASE_PATH}"
else
  PUBLIC_ORIGIN="https://${PUBLIC_IP}${BASE_PATH}"
fi

echo "================================================================"
echo " Kachi Wars Two-App Simso Production Deployment (v2.0.0)"
echo " Public IP     : ${PUBLIC_IP}"
echo " Public URL    : ${PUBLIC_ORIGIN}/"
echo " Engine URL    : ${PUBLIC_ORIGIN}/engine/"
echo " Base Path     : ${BASE_PATH:-<root only>}"
echo " HTTPS Domain  : ${DOMAIN:-<none — using https://${PUBLIC_IP} with tls internal>}"
echo " Node Port     : ${PORT}"
echo " Orchestrator  : ${ORCHESTRATOR_MODE}"
echo " Dedicated Bin : ${DEDICATED_BIN:-<not configured>}"
echo " Default Slot  : ${DEFAULT_ENDPOINT:-<none>}"
echo "================================================================"

# ------------------------------------------------------------------------------
# 1. Install prerequisites + Node.js 20+
# ------------------------------------------------------------------------------
echo "[1/7] Checking base packages and Node.js 20+..."
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq ca-certificates curl gnupg debian-keyring debian-archive-keyring apt-transport-https ufw

NEED_NODE=1
if command -v node >/dev/null 2>&1; then
  NODE_MAJOR="$(node -p 'Number(process.versions.node.split(".")[0])' 2>/dev/null || echo 0)"
  if [[ "${NODE_MAJOR}" -ge 20 ]]; then
    echo "      Node.js $(node -v) already installed."
    NEED_NODE=0
  fi
fi

if [[ "${NEED_NODE}" -eq 1 ]]; then
  echo "      Installing Node.js 22 LTS from NodeSource..."
  mkdir -p /etc/apt/keyrings
  curl -fsSL https://deb.nodesource.com/gpgkey/nodesource-repo.gpg.key \
    | gpg --dearmor --yes -o /etc/apt/keyrings/nodesource.gpg
  echo "deb [signed-by=/etc/apt/keyrings/nodesource.gpg] https://deb.nodesource.com/node_22.x nodistro main" \
    > /etc/apt/sources.list.d/nodesource.list
  apt-get update -qq
  apt-get install -y -qq nodejs
  echo "      Installed Node.js $(node -v)."
fi

NODE_BIN="$(command -v node)"

# ------------------------------------------------------------------------------
# 2. Install Caddy v2 (automatic HTTPS + WSS reverse proxy)
# ------------------------------------------------------------------------------
if [[ "${SKIP_CADDY}" != "1" ]]; then
  echo "[2/7] Checking Caddy v2..."
  if ! command -v caddy >/dev/null 2>&1; then
    echo "      Installing official Caddy v2 package..."
    curl -1sLf 'https://dl.cloudsmith.io/public/caddy/stable/gpg.key' \
      | gpg --dearmor --yes -o /usr/share/keyrings/caddy-stable-archive-keyring.gpg
    curl -1sLf 'https://dl.cloudsmith.io/public/caddy/stable/debian.deb.txt' \
      > /etc/apt/sources.list.d/caddy-stable.list
    apt-get update -qq
    apt-get install -y -qq caddy
  fi
  echo "      Caddy version: $(caddy version)"
else
  echo "[2/7] Skipping Caddy install/configuration (--skip-caddy)."
fi

# ------------------------------------------------------------------------------
# 3. Resolve & optionally build App A (LobbyWeb/dist) and App B (wasm-dist)
# ------------------------------------------------------------------------------
echo "[3/7] Preparing App A (LobbyWeb/dist) and App B (wasm-dist)..."
LOBBY_SRC_REPO="$(cd "${SCRIPT_DIR}/.." && pwd)/LobbyWeb"

if [[ "${BUILD_LOBBY}" == "1" ]] || { [[ -z "${LOBBY_DIST_SRC}" ]] && [[ -f "${LOBBY_SRC_REPO}/package.json" ]] && [[ ! -f "${LOBBY_SRC_REPO}/dist/index.html" ]]; }; then
  if [[ -f "${LOBBY_SRC_REPO}/package.json" ]]; then
    echo "      Building App A (Tools/LobbyWeb)..."
    (
      cd "${LOBBY_SRC_REPO}"
      if [[ -f package-lock.json ]]; then
        npm ci --no-audit --no-fund
      else
        npm install --no-audit --no-fund
      fi
      npm run build
    )
  else
    echo "      WARNING: --build-lobby requested, but ${LOBBY_SRC_REPO}/package.json was not found." >&2
  fi
fi

if [[ -z "${LOBBY_DIST_SRC}" ]]; then
  for candidate in "${LOBBY_SRC_REPO}/dist" "${SCRIPT_DIR}/lobby-dist"; do
    if [[ -f "${candidate}/index.html" ]]; then
      LOBBY_DIST_SRC="${candidate}"
      break
    fi
  done
fi

if [[ -z "${WASM_DIST_SRC}" ]]; then
  WASM_DIST_SRC="${SCRIPT_DIR}/wasm-dist"
fi

# ------------------------------------------------------------------------------
# 4. Create /opt/kachiwars layout, secrets & copy Two-App server files
# ------------------------------------------------------------------------------
echo "[4/7] Creating /opt/kachiwars directory layout & syncing artifacts..."
if ! id -u kachiwars >/dev/null 2>&1; then
  useradd --system --home-dir /opt/kachiwars --shell /usr/sbin/nologin kachiwars
fi

mkdir -p \
  /opt/kachiwars/server \
  /opt/kachiwars/lobby-dist \
  /opt/kachiwars/wasm-dist \
  /opt/kachiwars/data \
  /opt/kachiwars/dedicated

cp -f "${SCRIPT_DIR}/server.mjs" /opt/kachiwars/server/server.mjs
for optional_file in package.json ws_relay.py start_dedicated_server.sh Caddyfile nginx-kachiwars-wasm.conf docker-compose.simso.yml; do
  if [[ -f "${SCRIPT_DIR}/${optional_file}" ]]; then
    cp -f "${SCRIPT_DIR}/${optional_file}" "/opt/kachiwars/server/${optional_file}"
  fi
done
chmod +x /opt/kachiwars/server/server.mjs
if [[ -f /opt/kachiwars/server/start_dedicated_server.sh ]]; then
  chmod +x /opt/kachiwars/server/start_dedicated_server.sh
fi

if [[ -n "${LOBBY_DIST_SRC}" && -d "${LOBBY_DIST_SRC}" && -n "$(ls -A "${LOBBY_DIST_SRC}" 2>/dev/null || true)" ]]; then
  echo "      Syncing App A LobbyWeb/dist (${LOBBY_DIST_SRC}) -> /opt/kachiwars/lobby-dist/..."
  rm -rf /opt/kachiwars/lobby-dist/*
  cp -a "${LOBBY_DIST_SRC}/." /opt/kachiwars/lobby-dist/
else
  echo "      WARNING: App A LobbyWeb/dist not found yet; /opt/kachiwars/lobby-dist/ left empty." >&2
fi

if [[ -d "${WASM_DIST_SRC}" && -n "$(ls -A "${WASM_DIST_SRC}" 2>/dev/null || true)" ]]; then
  echo "      Syncing App B wasm-dist (${WASM_DIST_SRC}) -> /opt/kachiwars/wasm-dist/..."
  rm -rf /opt/kachiwars/wasm-dist/*
  cp -a "${WASM_DIST_SRC}/." /opt/kachiwars/wasm-dist/
else
  echo "      Note: App B wasm-dist/ is empty; upload packaged UE 5.9 Wasm files into /opt/kachiwars/wasm-dist/."
fi

# Preserve existing KW_AUTH_SECRET / KW_JWT_SECRET on upgrade unless overridden
if [[ -z "${AUTH_SECRET}" && -f /opt/kachiwars/server.env ]]; then
  AUTH_SECRET="$(grep -E '^KW_AUTH_SECRET=' /opt/kachiwars/server.env | head -n1 | cut -d= -f2- || true)"
fi
if [[ -z "${AUTH_SECRET}" ]]; then
  AUTH_SECRET="$("${NODE_BIN}" -e "console.log(require('node:crypto').randomBytes(32).toString('hex'))")"
  echo "      Generated new 256-bit KW_AUTH_SECRET in /opt/kachiwars/server.env."
fi

if [[ -z "${JWT_SECRET}" && -f /opt/kachiwars/server.env ]]; then
  JWT_SECRET="$(grep -E '^KW_JWT_SECRET=' /opt/kachiwars/server.env | head -n1 | cut -d= -f2- || true)"
fi
if [[ -z "${JWT_SECRET}" ]]; then
  JWT_SECRET="$("${NODE_BIN}" -e "console.log(require('node:crypto').randomBytes(32).toString('hex'))")"
  echo "      Generated new 256-bit KW_JWT_SECRET in /opt/kachiwars/server.env."
fi

ALLOWED_HOSTS="127.0.0.1,localhost,::1,${PUBLIC_IP}"
if [[ -n "${DOMAIN}" ]]; then
  ALLOWED_HOSTS="${ALLOWED_HOSTS},${DOMAIN}"
fi

cat > /opt/kachiwars/server.env <<EOF
# Kachi Wars Two-App Online Server v2.0.0 Environment (managed by deploy_public_server.sh)
NODE_ENV=production
HOST=0.0.0.0
PORT=${PORT}
BASE_PATH=${BASE_PATH}
PUBLIC_HOST=${PUBLIC_IP}
PUBLIC_ORIGIN=${PUBLIC_ORIGIN}
KW_AUTH_SECRET=${AUTH_SECRET}
KW_JWT_SECRET=${JWT_SECRET}
ORCHESTRATOR_MODE=${ORCHESTRATOR_MODE}
DEDICATED_DOCKER_IMAGE=${DEDICATED_DOCKER_IMAGE}
DEDICATED_SERVER_BIN=${DEDICATED_BIN}
DEFAULT_DEDICATED_ENDPOINT=${DEFAULT_ENDPOINT}
AGONES_ALLOCATOR_URL=${AGONES_ALLOCATOR_URL}
DEDICATED_PORT_MIN=7777
DEDICATED_PORT_MAX=7800
MATCHMAKING_AUTO_START_SEC=${MATCHMAKING_AUTO_START_SEC}
ALLOWED_RELAY_HOSTS=${ALLOWED_HOSTS}
WS_RELAY_ALLOWED_HOSTS=${ALLOWED_HOSTS}
WS_RELAY_IDLE_MS=60000
ROOM_STALE_MS=25000
LOBBY_DIST_DIR=/opt/kachiwars/lobby-dist
WASM_DIST_DIR=/opt/kachiwars/wasm-dist
DATA_DIR=/opt/kachiwars/data
EOF

chown -R kachiwars:kachiwars /opt/kachiwars
chmod 640 /opt/kachiwars/server.env

# ------------------------------------------------------------------------------
# 5. Write systemd service & Two-App Caddyfile
# ------------------------------------------------------------------------------
echo "[5/7] Writing /etc/systemd/system/kachiwars-server.service..."
cat > /etc/systemd/system/kachiwars-server.service <<EOF
[Unit]
Description=Kachi Wars Two-App Simso Server (App A Lobby, App B UE 5.9 WASM, WS Hub, Matchmaking & UDP Relay)
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=kachiwars
Group=kachiwars
WorkingDirectory=/opt/kachiwars/server
EnvironmentFile=/opt/kachiwars/server.env
ExecStart=${NODE_BIN} /opt/kachiwars/server/server.mjs
Restart=always
RestartSec=3
LimitNOFILE=65536
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
EOF

if [[ "${SKIP_CADDY}" != "1" ]]; then
  echo "      Writing /etc/caddy/Caddyfile..."
  WS_PATHS="/udp /udp/ /ws-relay /ws-relay/ /ws-lobby /ws-lobby/"
  API_PATHS="/api/*"
  ENGINE_PATHS="/engine/*"
  REDIR_LINES="	redir /engine /engine/ 301"
  if [[ -n "${BASE_PATH}" ]]; then
    WS_PATHS="${BASE_PATH}/udp ${BASE_PATH}/udp/ ${BASE_PATH}/ws-relay ${BASE_PATH}/ws-relay/ ${BASE_PATH}/ws-lobby ${BASE_PATH}/ws-lobby/ ${WS_PATHS}"
    API_PATHS="${BASE_PATH}/api/* ${API_PATHS}"
    ENGINE_PATHS="${BASE_PATH}/engine/* ${ENGINE_PATHS}"
    REDIR_LINES="	redir ${BASE_PATH} ${BASE_PATH}/ 301
	redir ${BASE_PATH}/engine ${BASE_PATH}/engine/ 301
	redir /engine /engine/ 301"
  fi

  if [[ -n "${DOMAIN}" ]]; then
    cat > /etc/caddy/Caddyfile <<EOF
{
$(if [[ -n "${ACME_EMAIL}" ]]; then echo "	email ${ACME_EMAIL}"; fi)
}

${DOMAIN} {
${REDIR_LINES}

	@ws_endpoints path ${WS_PATHS}
	handle @ws_endpoints {
		reverse_proxy 127.0.0.1:${PORT} {
			flush_interval -1
			header_up X-Forwarded-Host {host}
			header_up X-Forwarded-Proto {scheme}
		}
	}

	@api path ${API_PATHS}
	handle @api {
		reverse_proxy 127.0.0.1:${PORT} {
			flush_interval -1
			header_up X-Forwarded-Host {host}
			header_up X-Forwarded-Proto {scheme}
		}
	}

	@engine path ${ENGINE_PATHS}
	handle @engine {
		header Cross-Origin-Opener-Policy "same-origin"
		header Cross-Origin-Embedder-Policy "require-corp"
		header Cross-Origin-Resource-Policy "cross-origin"
		reverse_proxy 127.0.0.1:${PORT} {
			flush_interval -1
			header_up X-Forwarded-Host {host}
			header_up X-Forwarded-Proto {scheme}
		}
	}

	handle {
		header Cross-Origin-Opener-Policy "same-origin"
		header Cross-Origin-Embedder-Policy "require-corp"
		header Cross-Origin-Resource-Policy "cross-origin"
		reverse_proxy 127.0.0.1:${PORT} {
			flush_interval -1
			header_up X-Forwarded-Host {host}
			header_up X-Forwarded-Proto {scheme}
		}
	}
}
EOF
  else
    cat > /etc/caddy/Caddyfile <<EOF
# Self-signed HTTPS for bare Public IP (${PUBLIC_IP}).
# For browser-trusted HTTPS with zero warnings, re-run with:
#   --public-url https://www.pcworth.com/kachiwar
# or:
#   --domain $(printf '%s' "${PUBLIC_IP}" | tr '.' '-').sslip.io
https://${PUBLIC_IP} {
	tls internal
${REDIR_LINES}

	@ws_endpoints path ${WS_PATHS}
	handle @ws_endpoints {
		reverse_proxy 127.0.0.1:${PORT} {
			flush_interval -1
			header_up X-Forwarded-Host {host}
			header_up X-Forwarded-Proto {scheme}
		}
	}

	@api path ${API_PATHS}
	handle @api {
		reverse_proxy 127.0.0.1:${PORT} {
			flush_interval -1
			header_up X-Forwarded-Host {host}
			header_up X-Forwarded-Proto {scheme}
		}
	}

	@engine path ${ENGINE_PATHS}
	handle @engine {
		header Cross-Origin-Opener-Policy "same-origin"
		header Cross-Origin-Embedder-Policy "require-corp"
		header Cross-Origin-Resource-Policy "cross-origin"
		reverse_proxy 127.0.0.1:${PORT} {
			flush_interval -1
			header_up X-Forwarded-Host {host}
			header_up X-Forwarded-Proto {scheme}
		}
	}

	handle {
		header Cross-Origin-Opener-Policy "same-origin"
		header Cross-Origin-Embedder-Policy "require-corp"
		header Cross-Origin-Resource-Policy "cross-origin"
		reverse_proxy 127.0.0.1:${PORT} {
			flush_interval -1
			header_up X-Forwarded-Host {host}
			header_up X-Forwarded-Proto {scheme}
		}
	}
}
EOF
  fi

  caddy validate --config /etc/caddy/Caddyfile
fi

# ------------------------------------------------------------------------------
# 6. Configure UFW Firewall
# ------------------------------------------------------------------------------
if [[ "${SKIP_UFW}" != "1" ]]; then
  echo "[6/7] Configuring UFW firewall (22/tcp, 80/tcp, 443/tcp, ${PORT}/tcp, 7777:7800/udp)..."
  ufw allow 22/tcp comment 'SSH' >/dev/null
  ufw allow 80/tcp comment 'HTTP ACME / redirect' >/dev/null
  ufw allow 443/tcp comment 'HTTPS + WSS (Kachi Wars Web)' >/dev/null
  ufw allow "${PORT}/tcp" comment 'Kachi Wars Node API/WS/Relay' >/dev/null
  ufw allow 7777:7800/udp comment 'Kachi Wars UE Dedicated Servers' >/dev/null
  if ufw status | grep -qi "Status: inactive"; then
    ufw --force enable >/dev/null
  fi
else
  echo "[6/7] Skipping UFW configuration (--skip-ufw)."
fi

# ------------------------------------------------------------------------------
# 7. Enable, Start Services & Verify /api/health, App A /, and App B /engine/
# ------------------------------------------------------------------------------
echo "[7/7] Starting kachiwars-server and verifying Two-App endpoints..."
systemctl daemon-reload
systemctl enable --now kachiwars-server
systemctl restart kachiwars-server
if [[ "${SKIP_CADDY}" != "1" ]]; then
  systemctl enable --now caddy
  systemctl restart caddy
fi

HEALTH_URL="http://127.0.0.1:${PORT}${BASE_PATH}/api/health"
LOBBY_URL="http://127.0.0.1:${PORT}${BASE_PATH}/"
ENGINE_URL="http://127.0.0.1:${PORT}${BASE_PATH}/engine/"

HEALTH_BODY=""
for attempt in 1 2 3 4 5 6 7 8 9 10; do
  if HEALTH_BODY="$(curl -fsS --max-time 3 "${HEALTH_URL}" 2>/dev/null)"; then
    break
  fi
  sleep 0.5
done

if [[ -z "${HEALTH_BODY}" ]]; then
  echo "ERROR: kachiwars-server did not respond on ${HEALTH_URL}." >&2
  journalctl -u kachiwars-server -n 40 --no-pager >&2 || true
  exit 1
fi

LOBBY_STATUS="$(curl -sS -o /dev/null -w '%{http_code}' --max-time 5 "${LOBBY_URL}" || echo 000)"
ENGINE_STATUS="$(curl -sS -o /dev/null -w '%{http_code}' --max-time 5 "${ENGINE_URL}" || echo 000)"
ENGINE_HEADERS="$(curl -sSI --max-time 5 "${ENGINE_URL}" 2>/dev/null || true)"

if [[ "${LOBBY_STATUS}" != "200" ]]; then
  echo "ERROR: App A Lobby endpoint ${LOBBY_URL} returned HTTP ${LOBBY_STATUS} (expected 200)." >&2
  journalctl -u kachiwars-server -n 30 --no-pager >&2 || true
  exit 1
fi

if [[ "${ENGINE_STATUS}" != "200" ]]; then
  echo "WARNING: App B Engine endpoint ${ENGINE_URL} returned HTTP ${ENGINE_STATUS}." >&2
  echo "         Upload packaged UE 5.9 Wasm files into /opt/kachiwars/wasm-dist/ to activate WebGPU play." >&2
fi

COOP_OK="no"
COEP_OK="no"
if printf '%s' "${ENGINE_HEADERS}" | grep -qi '^cross-origin-opener-policy:.*same-origin'; then COOP_OK="yes"; fi
if printf '%s' "${ENGINE_HEADERS}" | grep -qi '^cross-origin-embedder-policy:.*require-corp'; then COEP_OK="yes"; fi

WSS_ORIGIN="${PUBLIC_ORIGIN/https:/wss:}"
WSS_ORIGIN="${WSS_ORIGIN/http:/ws:}"

echo ""
echo "================================================================"
echo " Kachi Wars Two-App Simso Server is LIVE!"
echo "================================================================"
echo " Health API    : ${HEALTH_URL} -> 200 OK"
echo " Health JSON   : ${HEALTH_BODY}"
echo " App A Lobby   : ${LOBBY_URL} -> HTTP ${LOBBY_STATUS}  (Public: ${PUBLIC_ORIGIN}/)"
echo " App B Engine  : ${ENGINE_URL} -> HTTP ${ENGINE_STATUS}  (COOP=${COOP_OK}, COEP=${COEP_OK}, Public: ${PUBLIC_ORIGIN}/engine/)"
echo " Lobby WS Hub  : ${WSS_ORIGIN}/ws-lobby"
echo " UE 5.9 Relay  : ${WSS_ORIGIN}/udp?to=${PUBLIC_IP}:7777"
echo " Native UDP    : ${PUBLIC_IP}:7777-7800 (bypass Cloudflare orange-cloud!)"
echo " HMAC Secret   : stored in /opt/kachiwars/server.env (KW_AUTH_SECRET, chmod 640)"
echo "----------------------------------------------------------------"
echo " Next Steps:"
echo "   1. Copy packaged UE 5.9 Wasm files into /opt/kachiwars/wasm-dist/"
echo "      (no restart needed — ${BASE_PATH}/engine/ activates immediately)."
if [[ ! -f /opt/kachiwars/lobby-dist/index.html ]]; then
  echo "   2. Copy built App A LobbyWeb/dist/* into /opt/kachiwars/lobby-dist/."
fi
if [[ "${ORCHESTRATOR_MODE}" == "none" && -z "${DEFAULT_ENDPOINT}" ]]; then
  echo "   3. Configure Dedicated Servers by setting ORCHESTRATOR_MODE (process|docker|agones)"
  echo "      or DEFAULT_DEDICATED_ENDPOINT in /opt/kachiwars/server.env, sharing the same"
  echo "      KW_AUTH_SECRET with your Linux Dedicated Server container / Agones Fleet."
fi
echo "   4. If proxying under https://www.pcworth.com/kachiwar behind Cloudflare:"
echo "      - Paste Option A from /opt/kachiwars/server/nginx-kachiwars-wasm.conf (or Caddyfile)"
echo "      - Add Cloudflare Transform Rule (COOP/COEP ONLY on /kachiwar/*) & bypass cache on"
echo "        /kachiwar/api/*, /kachiwar/ws-lobby, /kachiwar/udp, and /kachiwar/engine/*.utoc|*.ucas"
echo " Logs: journalctl -u kachiwars-server -f"
echo "================================================================"
