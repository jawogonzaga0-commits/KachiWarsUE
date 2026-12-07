#!/usr/bin/env bash
# ==============================================================================
# Kachi Wars — 1-Command Ubuntu/Debian Public Multiplayer Server Installer
# ==============================================================================
# Production URL target: https://www.pcworth.com/kachiwar (default BASE_PATH=/kachiwar)
#
# Installs and configures:
#   - Node.js 20+ runtime & zero-dependency Kachi Wars Online Server (server.mjs)
#   - Caddy v2 HTTPS/WSS reverse proxy (automatic Let's Encrypt or local TLS)
#   - /opt/kachiwars directory layout & kachiwars system service user
#   - /etc/systemd/system/kachiwars-server.service (auto-start on boot)
#   - UFW firewall rules: 22/tcp, 80/tcp, 443/tcp, 8090/tcp, 7777:7800/udp
#   - Live health verification on both /api/health and <BASE_PATH>/api/health
#
# Usage (Production https://www.pcworth.com/kachiwar):
#   sudo bash deploy_public_server.sh \
#     --public-ip 203.0.113.10 \
#     --public-url https://www.pcworth.com/kachiwar \
#     --base-path /kachiwar \
#     --dedicated-bin /opt/kachiwars/dedicated/KachiWarsServer.sh
#
# Usage (Standalone domain or free sslip.io trusted HTTPS):
#   sudo bash deploy_public_server.sh \
#     --public-ip 203.0.113.10 \
#     --domain 203-0-113-10.sslip.io \
#     --base-path /kachiwar
# ==============================================================================

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

PUBLIC_IP=""
PUBLIC_URL=""
DOMAIN=""
BASE_PATH="/kachiwar"
BASE_PATH_EXPLICIT="0"
DEDICATED_BIN=""
DEFAULT_ENDPOINT=""
PORT="8090"
MATCHMAKING_AUTO_START_SEC="6"
ACME_EMAIL=""
SKIP_UFW="0"
SKIP_CADDY="0"

usage() {
  cat <<'EOF'
Kachi Wars Public Server Setup (Ubuntu/Debian)

Required:
  --public-ip <IP>                Public IPv4 address of this server (e.g. 203.0.113.10)

Optional:
  --public-url <URL>              Full public URL (e.g. https://www.pcworth.com/kachiwar).
                                  Automatically derives PUBLIC_ORIGIN, DOMAIN, and BASE_PATH.
  --base-path <PATH>              Subpath mount prefix (default: /kachiwar; "" disables subpath)
  --domain <DOMAIN>               Public domain for Caddy automatic Let's Encrypt HTTPS/WSS
                                  (e.g. www.pcworth.com or 203-0-113-10.sslip.io).
                                  If omitted, Caddy serves https://<PUBLIC_IP> with tls internal.
  --dedicated-bin <PATH>          Path to Linux UE Dedicated Server executable/wrapper
                                  (e.g. /opt/kachiwars/dedicated/KachiWarsServer.sh) for Mode 1 auto-spawn.
  --default-endpoint <IP:PORT>    Always-on Dedicated Server endpoint (e.g. 203.0.113.10:7777) for Mode 2.
  --port <PORT>                   Internal Node HTTP/WS listen port (default: 8090)
  --matchmaking-auto-start <SEC>  Seconds before solo/partial queue auto-starts with bots (default: 6)
  --acme-email <EMAIL>            Email for Let's Encrypt certificate notifications (optional)
  --skip-caddy                    Skip installing/configuring Caddy (use when behind existing www.pcworth.com Nginx)
  --skip-ufw                      Skip modifying UFW firewall rules
  -h, --help                      Show this help message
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
    --dedicated-bin)
      DEDICATED_BIN="${2:-}"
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
echo " Kachi Wars Public Multiplayer Server Deployment"
echo " Public IP     : ${PUBLIC_IP}"
echo " Public URL    : ${PUBLIC_ORIGIN}/"
echo " Base Path     : ${BASE_PATH:-<root only>}"
echo " HTTPS Domain  : ${DOMAIN:-<none — using https://${PUBLIC_IP} with tls internal>}"
echo " Node Port     : ${PORT}"
echo " Dedicated Bin : ${DEDICATED_BIN:-<not configured yet>}"
echo " Default Slot  : ${DEFAULT_ENDPOINT:-<none>}"
echo "================================================================"

# ------------------------------------------------------------------------------
# 1. Install prerequisites + Node.js 20+
# ------------------------------------------------------------------------------
echo "[1/6] Checking base packages and Node.js 20+..."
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
  echo "[2/6] Checking Caddy v2..."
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
  echo "[2/6] Skipping Caddy install/configuration (--skip-caddy)."
fi

# ------------------------------------------------------------------------------
# 3. Create /opt/kachiwars layout & copy server files
# ------------------------------------------------------------------------------
echo "[3/6] Creating /opt/kachiwars directory layout..."
if ! id -u kachiwars >/dev/null 2>&1; then
  useradd --system --home-dir /opt/kachiwars --shell /usr/sbin/nologin kachiwars
fi

mkdir -p /opt/kachiwars/server /opt/kachiwars/wasm-dist /opt/kachiwars/dedicated

cp -f "${SCRIPT_DIR}/server.mjs" /opt/kachiwars/server/server.mjs
for optional_file in package.json ws_relay.py start_dedicated_server.sh Caddyfile nginx-kachiwars-wasm.conf; do
  if [[ -f "${SCRIPT_DIR}/${optional_file}" ]]; then
    cp -f "${SCRIPT_DIR}/${optional_file}" "/opt/kachiwars/server/${optional_file}"
  fi
done
chmod +x /opt/kachiwars/server/server.mjs
if [[ -f /opt/kachiwars/server/start_dedicated_server.sh ]]; then
  chmod +x /opt/kachiwars/server/start_dedicated_server.sh
fi

if [[ -d "${SCRIPT_DIR}/wasm-dist" ]] && [[ -n "$(ls -A "${SCRIPT_DIR}/wasm-dist" 2>/dev/null || true)" ]]; then
  echo "      Syncing existing wasm-dist/ into /opt/kachiwars/wasm-dist/..."
  cp -a "${SCRIPT_DIR}/wasm-dist/." /opt/kachiwars/wasm-dist/
fi

ALLOWED_HOSTS="127.0.0.1,localhost,::1,${PUBLIC_IP}"
if [[ -n "${DOMAIN}" ]]; then
  ALLOWED_HOSTS="${ALLOWED_HOSTS},${DOMAIN}"
fi

cat > /opt/kachiwars/server.env <<EOF
# Kachi Wars Online Server Environment (managed by deploy_public_server.sh)
NODE_ENV=production
HOST=0.0.0.0
PORT=${PORT}
BASE_PATH=${BASE_PATH}
PUBLIC_HOST=${PUBLIC_IP}
PUBLIC_ORIGIN=${PUBLIC_ORIGIN}
DEDICATED_PORT_MIN=7777
DEDICATED_PORT_MAX=7800
DEDICATED_SERVER_BIN=${DEDICATED_BIN}
DEFAULT_DEDICATED_ENDPOINT=${DEFAULT_ENDPOINT}
MATCHMAKING_AUTO_START_SEC=${MATCHMAKING_AUTO_START_SEC}
ALLOWED_RELAY_HOSTS=${ALLOWED_HOSTS}
WS_RELAY_ALLOWED_HOSTS=${ALLOWED_HOSTS}
WS_RELAY_IDLE_MS=60000
ROOM_STALE_MS=25000
WASM_DIST_DIR=/opt/kachiwars/wasm-dist
EOF

chown -R kachiwars:kachiwars /opt/kachiwars
chmod 640 /opt/kachiwars/server.env

# ------------------------------------------------------------------------------
# 4. Write systemd service & Caddyfile
# ------------------------------------------------------------------------------
echo "[4/6] Writing /etc/systemd/system/kachiwars-server.service..."
cat > /etc/systemd/system/kachiwars-server.service <<EOF
[Unit]
Description=Kachi Wars Online Lobby, Matchmaking, UE 5.9 UDP Relay & Wasm Host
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
  WS_PATHS="/udp /udp/ /ws-relay /ws-relay/"
  API_PATHS="/api/*"
  REDIR_LINE=""
  if [[ -n "${BASE_PATH}" ]]; then
    WS_PATHS="${BASE_PATH}/udp ${BASE_PATH}/udp/ ${BASE_PATH}/ws-relay ${BASE_PATH}/ws-relay/ ${WS_PATHS}"
    API_PATHS="${BASE_PATH}/api/* ${API_PATHS}"
    REDIR_LINE="	redir ${BASE_PATH} ${BASE_PATH}/ 301"
  fi

  if [[ -n "${DOMAIN}" ]]; then
    cat > /etc/caddy/Caddyfile <<EOF
{
$(if [[ -n "${ACME_EMAIL}" ]]; then echo "	email ${ACME_EMAIL}"; fi)
}

${DOMAIN} {
${REDIR_LINE}

	@ws_relay path ${WS_PATHS}
	handle @ws_relay {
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
${REDIR_LINE}

	@ws_relay path ${WS_PATHS}
	handle @ws_relay {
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
# 5. Configure UFW Firewall
# ------------------------------------------------------------------------------
if [[ "${SKIP_UFW}" != "1" ]]; then
  echo "[5/6] Configuring UFW firewall (22/tcp, 80/tcp, 443/tcp, ${PORT}/tcp, 7777:7800/udp)..."
  ufw allow 22/tcp comment 'SSH' >/dev/null
  ufw allow 80/tcp comment 'HTTP ACME / redirect' >/dev/null
  ufw allow 443/tcp comment 'HTTPS + WSS (Kachi Wars Web)' >/dev/null
  ufw allow "${PORT}/tcp" comment 'Kachi Wars Node API/Relay' >/dev/null
  ufw allow 7777:7800/udp comment 'Kachi Wars UE Dedicated Servers' >/dev/null
  if ufw status | grep -qi "Status: inactive"; then
    ufw --force enable >/dev/null
  fi
else
  echo "[5/6] Skipping UFW configuration (--skip-ufw)."
fi

# ------------------------------------------------------------------------------
# 6. Enable & Start Services + Health Verification
# ------------------------------------------------------------------------------
echo "[6/6] Enabling and starting kachiwars-server..."
systemctl daemon-reload
systemctl enable --now kachiwars-server
systemctl restart kachiwars-server
if [[ "${SKIP_CADDY}" != "1" ]]; then
  systemctl enable --now caddy
  systemctl restart caddy
fi

HEALTH_URL="http://127.0.0.1:${PORT}${BASE_PATH}/api/health"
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

WSS_ORIGIN="${PUBLIC_ORIGIN/https:/wss:}"
WSS_ORIGIN="${WSS_ORIGIN/http:/ws:}"

echo ""
echo "================================================================"
echo " Kachi Wars Public Server is LIVE!"
echo "================================================================"
echo " Local Health  : ${HEALTH_URL}"
echo " Response      : ${HEALTH_BODY}"
echo " Play in Web   : ${PUBLIC_ORIGIN}/"
echo " Online API    : ${PUBLIC_ORIGIN}/api/health"
echo " Matchmaking   : ${PUBLIC_ORIGIN}/api/matchmaking/join"
echo " UE 5.9 Relay  : ${WSS_ORIGIN}/udp?to=${PUBLIC_IP}:7777"
echo " Native UDP    : ${PUBLIC_IP}:7777-7800 (bypass Cloudflare orange-cloud!)"
echo "----------------------------------------------------------------"
echo " Next Steps:"
echo "   1. Copy packaged UE 5.9 Wasm files into /opt/kachiwars/wasm-dist/"
echo "      (no restart needed — ${BASE_PATH:-/play}/ activates immediately)."
if [[ -z "${DEDICATED_BIN}" && -z "${DEFAULT_ENDPOINT}" ]]; then
  echo "   2. Deploy Linux UE Dedicated Server into /opt/kachiwars/dedicated/ and set"
  echo "      DEDICATED_SERVER_BIN=/opt/kachiwars/dedicated/KachiWarsServer.sh"
  echo "      in /opt/kachiwars/server.env, then run: sudo systemctl restart kachiwars-server"
fi
echo "   3. If proxying under https://www.pcworth.com/kachiwar behind Cloudflare:"
echo "      - Paste Option A from /opt/kachiwars/server/nginx-kachiwars-wasm.conf (or Caddyfile)"
echo "      - Add Cloudflare Transform Rule (COOP/COEP ONLY on /kachiwar/*) & disable Rocket Loader"
echo "      - Keep native UDP 7777-7800 on direct Public IP or grey-cloud game.pcworth.com"
echo " Logs: journalctl -u kachiwars-server -f"
echo "================================================================"
