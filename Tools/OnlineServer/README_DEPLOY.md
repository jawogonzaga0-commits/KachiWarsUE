# Kachi Wars — Production Deployment Guide (`https://www.pcworth.com/kachiwar`)

This folder (`Tools/OnlineServer/`) provides a **zero-dependency, production-ready** multiplayer and UE 5.9 Wasm WebGPU delivery stack for **Kachi Wars UE**, mounted cleanly at **`https://www.pcworth.com/kachiwar`** (configurable via `BASE_PATH`, default `/kachiwar`) without colliding with PC Worth's main storefront (`/`) or store API (`/api/*`).

---

## Architecture Overview (`www.pcworth.com/kachiwar` + Cloudflare)

```text
  Native Clients (Windows / Mac)              Browser Clients (UE 5.9 Wasm / WebGPU)
     |                      |                    |                             |
     | HTTPS                | Direct UDP         | HTTPS                       | WSS (Port 443)
     | /kachiwar/api/*      | (7777-7800/udp)    | /kachiwar/*                 | /kachiwar/udp?to=<IP>:7777
     | (Cloudflare OK)      | (GREY-CLOUD / IP!) | (Cloudflare orange-cloud)   | (Cloudflare orange-cloud)
     v                      |                    v                             v
  +-------------------------+-----------------------------------------------------------------+
  |  Cloudflare Edge (www.pcworth.com)                                                        |
  |    * /kachiwar/*  -> Transform Rule: COOP/COEP/CORP ONLY on /kachiwar/*                   |
  |    * /kachiwar/*  -> Bypass cache/compression on /api/*, /udp, and 206 IoStore ranges     |
  |    * /            -> PC Worth Storefront (100% UNTOUCHED — zero COEP interference!)       |
  +-------------------------------------------------------------------+-----------------------+
                                                                      | Reverse Proxy
                                                                      | (Nginx or Caddy, strictly /kachiwar)
                                                                      v
  +-------------------------------------------------------------------------------------------+
  |  Node.js server.mjs (127.0.0.1:8090, BASE_PATH=/kachiwar, ZERO npm dependencies)          |
  |    1. Lobby Registry & Dedicated Room Orchestrator (/kachiwar/api/rooms* & /api/rooms*)   |
  |    2. League-of-Legends Matchmaking Queue (/kachiwar/api/matchmaking/{join,status,leave}) |
  |    3. RFC-6455 WS-to-UDP Relay (/kachiwar/udp?to=... & /udp & /kachiwar/ws-relay)         |
  |       * Hairpin-NAT safe: PUBLIC_HOST:<port> transparently routes to 127.0.0.1:<port>     |
  |    4. Cross-Origin Isolated Wasm Host (/kachiwar/ -> wasm-dist/, .br + uncompressed 206)  |
  +-------------------------------------------------------------------+-----------------------+
                                                                      | Local UDP (127.0.0.1:7777-7800)
                                                                      v
                                                        UE Dedicated Server(s)
                                                     (KachiWarsServer, headless)
```

> **CRITICAL Browser Security Rule (HTTPS Secure Context):**
> Chrome, Edge, and Firefox **require HTTPS** (`https://` + `wss://`) on any non-loopback public IP or domain for **`SharedArrayBuffer`**, **`WebGPU`**, and **Service Workers**. Only `http://127.0.0.1` is exempt on local loopback.

---

## 1. Step-by-Step Production Setup for `https://www.pcworth.com/kachiwar`

### Step 1 — Deploy Kachi Wars Online Server on Your Game VPS (Ubuntu/Debian)

Copy `Tools/OnlineServer/` to your Linux VPS and run the 1-command installer:

```bash
# If www.pcworth.com's existing Nginx/Cloudflare proxies /kachiwar/* to this VPS on :8090:
sudo bash deploy_public_server.sh \
  --public-ip 203.0.113.10 \
  --public-url https://www.pcworth.com/kachiwar \
  --base-path /kachiwar \
  --dedicated-bin /opt/kachiwars/dedicated/KachiWarsServer.sh \
  --skip-caddy

# OR if this server ALSO terminates HTTPS directly via Caddy:
sudo bash deploy_public_server.sh \
  --public-ip 203.0.113.10 \
  --public-url https://www.pcworth.com/kachiwar \
  --base-path /kachiwar \
  --dedicated-bin /opt/kachiwars/dedicated/KachiWarsServer.sh
```

What `deploy_public_server.sh` automates:
1. Installs **Node.js 22 LTS** (if Node 20+ is missing) and **Caddy v2** (unless `--skip-caddy`).
2. Provisions `/opt/kachiwars/{server,wasm-dist,dedicated}` and `/opt/kachiwars/server.env` (`BASE_PATH=/kachiwar`, `PUBLIC_HOST=<PUBLIC_IP>`, `PUBLIC_ORIGIN=https://www.pcworth.com/kachiwar`).
3. Writes `/etc/systemd/system/kachiwars-server.service` and starts it automatically on boot.
4. Configures UFW rules: `22/tcp`, `80/tcp`, `443/tcp`, `8090/tcp`, and `7777:7800/udp`.
5. Verifies `curl http://127.0.0.1:8090/kachiwar/api/health`.

### Step 2 — Add the `/kachiwar` Subpath Block to `www.pcworth.com` (Nginx or Caddy)

Because `server.mjs` natively serves `/kachiwar/*`, `/kachiwar/api/*`, `/kachiwar/udp`, and `/kachiwar/ws-relay`, you only need to forward `/kachiwar` cleanly — **zero impact on PC Worth's root `/` store or `/api/*`!**

#### Nginx (Paste inside existing `www.pcworth.com` `server { listen 443 ssl; }` block)
See **Option A** in `Tools/OnlineServer/nginx-kachiwars-wasm.conf`:
- `location = /kachiwar { return 301 /kachiwar/; }`
- `location ^~ /kachiwar/udp` and `location ^~ /kachiwar/ws-relay` (WebSocket upgrade + `proxy_buffering off` + 3600s timeouts)
- `location ^~ /kachiwar/api/` (`proxy_buffering off`)
- `location ^~ /kachiwar/` (`^~` prevents store regex asset rules from hijacking `.js`/`.wasm`, emits `COOP`/`COEP`/`CORP` ONLY on `/kachiwar/*`, `gzip off`, `proxy_buffering off`, `proxy_max_temp_file_size 0` for IoStore 206 byte ranges)

#### Caddy (Paste inside existing `www.pcworth.com` site block)
See **Option A** in `Tools/OnlineServer/Caddyfile`:
- `redir /kachiwar /kachiwar/ 301`
- `@kachiwar_ws path /kachiwar/udp /kachiwar/udp/ /kachiwar/ws-relay /kachiwar/ws-relay/` -> `reverse_proxy ... { flush_interval -1 }`
- `handle /kachiwar/api/*` -> `reverse_proxy ... { flush_interval -1 }`
- `handle /kachiwar/*` -> `header Cross-Origin-Opener-Policy "same-origin"`, `Cross-Origin-Embedder-Policy "require-corp"`, `Cross-Origin-Resource-Policy "cross-origin"`, `reverse_proxy ... { flush_interval -1 }`

### Step 3 — Required Cloudflare Settings for `www.pcworth.com/kachiwar/*`

Configure these **4 rules** in the Cloudflare dashboard for `pcworth.com`:

1. **Response Header Transform Rule** *(strictly scoped to `/kachiwar/*` so PC Worth store payment/analytics embeds on `/` are never blocked!)*:
   - **When incoming requests match:** `starts_with(http.request.uri.path, "/kachiwar/")`
   - **Set static response headers:**
     - `Cross-Origin-Opener-Policy` = `same-origin`
     - `Cross-Origin-Embedder-Policy` = `require-corp`
     - `Cross-Origin-Resource-Policy` = `cross-origin`
2. **Cache & Configuration Rules** *(preserves UE 5.9 IoStore HTTP `206` Byte Ranges & live API)*:
   - **Cache Rule #1 (Dynamic API & WS):**
     - Match: `starts_with(http.request.uri.path, "/kachiwar/api/") or starts_with(http.request.uri.path, "/kachiwar/udp") or starts_with(http.request.uri.path, "/kachiwar/ws-relay")`
     - Action: **Bypass cache**
   - **Cache / Compression Rule #2 (UE 5.9 IoStore 206 Byte Range Safety):**
     - Match: `starts_with(http.request.uri.path, "/kachiwar/") and (ends_with(http.request.uri.path, ".utoc") or ends_with(http.request.uri.path, ".ucas") or ends_with(http.request.uri.path, ".pak") or ends_with(http.request.uri.path, ".data"))`
     - Action: **Bypass cache** (or disable Cloudflare automatic compression on Range responses so `206 Partial Content` always delivers raw uncompressed bytes required by UE 5.9 `webdoctor.py`)
   - **Configuration Rule (for `starts_with(http.request.uri.path, "/kachiwar/")`):**
     - Disable **Rocket Loader**, **Auto Minify**, **Email Address Obfuscation**, and **Polish** so Emscripten/UE JS loaders and Wasm binaries are never altered.
3. **WebSockets (Network -> WebSockets: ON):**
   - Enables browser UE 5.9 Wasm datagrams over **`wss://www.pcworth.com/kachiwar/udp?to=<PUBLIC_IP>:<PORT>`** through Cloudflare's orange-cloud proxy on port 443.
4. **Grey-Cloud DNS-Only Record for Native Windows/Mac UDP (`7777-7800/udp`):**
   - Cloudflare orange-cloud proxies HTTP/HTTPS/WebSockets only — **NOT raw UDP**.
   - Create a **DNS-only (grey-cloud)** A-record such as `game.pcworth.com -> <PUBLIC_IP>` (and set `PUBLIC_HOST=<PUBLIC_IP>` on `server.mjs` because UE 5.9 Wasm `FInternetAddrWasm::SetIp` expects IPv4 literals).
   - Native Windows/Mac clients connect via direct UDP `<PUBLIC_IP>:7777-7800`, while Browser clients play through Cloudflare orange-cloud `wss://www.pcworth.com/kachiwar/udp`!

### Step 4 — Verify Production Endpoints

```bash
# 1. Subpath trailing-slash redirect
curl -I https://www.pcworth.com/kachiwar
# Expect: 301 or 302 -> Location: /kachiwar/

# 2. Cross-Origin Isolation headers strictly on /kachiwar/
curl -I https://www.pcworth.com/kachiwar/
# Expect:
#   Cross-Origin-Opener-Policy: same-origin
#   Cross-Origin-Embedder-Policy: require-corp
#   Cross-Origin-Resource-Policy: cross-origin

# 3. Live Online Health + Matchmaking API
curl -s https://www.pcworth.com/kachiwar/api/health
# Expect: {"ok":true,"basePath":"/kachiwar","matchmakingQueued":0,"wsRelayPath":"/kachiwar/udp",...}

# 4. Verify PC Worth store root `/` does NOT carry COEP (store stays untouched!)
curl -I https://www.pcworth.com/
```

---

## 2. Docker Compose Deployment

### Option A: Behind Existing `www.pcworth.com` Nginx / Cloudflare Proxy

```bash
cd Tools/OnlineServer

PUBLIC_HOST=203.0.113.10 \
PUBLIC_ORIGIN=https://www.pcworth.com/kachiwar \
BASE_PATH=/kachiwar \
DEFAULT_DEDICATED_ENDPOINT=203.0.113.10:7777 \
WS_RELAY_TARGET_HOST=host.docker.internal \
MATCHMAKING_AUTO_START_SEC=6 \
docker compose up -d --build
```

### Option B: Standalone HTTPS + WSS with Built-in Caddy (`--profile tls`)

```bash
cd Tools/OnlineServer

PUBLIC_HOST=203.0.113.10 \
KACHIWARS_DOMAIN=www.pcworth.com \
PUBLIC_ORIGIN=https://www.pcworth.com/kachiwar \
BASE_PATH=/kachiwar \
DEFAULT_DEDICATED_ENDPOINT=203.0.113.10:7777 \
WS_RELAY_TARGET_HOST=host.docker.internal \
docker compose --profile tls up -d --build
```

*(Testing on a bare Public IP without a domain yet? Use free `sslip.io` — e.g. `KACHIWARS_DOMAIN=203-0-113-10.sslip.io` — for instant trusted Let's Encrypt HTTPS.)*

### Option C: Local Native Node.js 20+ (Zero Dependencies, No `npm install`)

```bash
cd Tools/OnlineServer
PORT=8090 BASE_PATH=/kachiwar PUBLIC_HOST=127.0.0.1 node server.mjs
```

Verify locally:
- Wasm WebGPU: `http://127.0.0.1:8090/kachiwar/` (and legacy `http://127.0.0.1:8090/play/`)
- Health API: `http://127.0.0.1:8090/kachiwar/api/health` (and legacy `http://127.0.0.1:8090/api/health`)

---

## 3. League-of-Legends-Style Matchmaking Queue & Dedicated Servers

### Matchmaking API Endpoints (mounted at BOTH `/kachiwar/api/matchmaking/*` and `/api/matchmaking/*`)

| Endpoint | Request | Behavior |
| :--- | :--- | :--- |
| `POST /kachiwar/api/matchmaking/join` | `{ playerId, playerName, classId, teamSize, killLimit, fillBots, mapName }` | Immediately returns `status: "matched"` if an open compatible `LOBBY` room exists. Otherwise enqueues into bucket `${mapName}:${teamSize}:${killLimit}` and auto-allocates a Dedicated Server when `>= min(2, teamSize * 2)` players queue OR after `MATCHMAKING_AUTO_START_SEC` (default `6s` when `fillBots !== false`). |
| `GET /kachiwar/api/matchmaking/status?playerId=<id>` | Query param `playerId` | Returns `{ ok, status: "queued" \| "matched" \| "idle", queueCount, targetPlayers, elapsedSec, message, room }`. Matched rooms are retained for 45s so every polling client receives the assignment cleanly. |
| `POST /kachiwar/api/matchmaking/leave` | `{ playerId }` | Removes the player from the queue/match table and returns `{ ok: true, removed }`. |

If `!dedicatedCapable`, queued players remain in `status: "queued"` and are **instantly matched** the moment any host creates or registers a compatible room via `POST /kachiwar/api/rooms`, `POST /kachiwar/api/rooms/create`, or `POST /kachiwar/api/rooms/register` (or their root `/api/*` equivalents).

### Dedicated Server Hosting Modes

| Mode | Trigger Env Var | Behavior on **FIND MATCH** / **HOST CUSTOM LOBBY** |
| :--- | :--- | :--- |
| **1. Auto-Spawn Dedicated** *(Recommended)* | `DEDICATED_SERVER_BIN=/opt/kachiwars/dedicated/KachiWarsServer.sh` | Allocates a free UDP port (`7777..7800`), spawns a headless `KachiWarsServer` process with `-KWOnline=1 -KWLobby=1 -KWApiUrl=...`, auto-cleans on exit, returns `mode: "dedicated"`. |
| **2. Fixed Dedicated Slot** | `DEFAULT_DEDICATED_ENDPOINT=203.0.113.10:7777` | Routes matched/hosted players directly to your always-on Dedicated Server on `:7777` and returns `mode: "dedicated"`. |
| **3. Listen-Host Registry** | *(neither set — default)* | Registers native Windows/Mac listen hosts in the live Online Room Browser and matches queued players to them; returns `mode: "listen"`. |

---

## 4. Native UE 5.9 Wasm WebSocket-to-UDP Relay (`/kachiwar/udp` & `/udp`)

UE 5.9 Wasm (`SocketSubsystemWasm.cpp`) tunnels UDP datagrams over WebSockets to `<WebRelay>/udp?to=<ipv4>:<port>`:
- When served from `https://www.pcworth.com/kachiwar/`, the Wasm page passes `-WebRelay=www.pcworth.com/kachiwar`, so browser clients automatically open **`wss://www.pcworth.com/kachiwar/udp?to=<PUBLIC_IP>:<PORT>`** on port 443!
- **`server.mjs`** handles `/kachiwar/udp`, `/kachiwar/ws-relay`, `/udp`, and `/ws-relay` simultaneously with zero extra framing bytes (`1 WS binary 0x2 frame === 1 raw UDP datagram`).
- **Hairpin NAT Avoidance:** Targets matching `PUBLIC_HOST` on dedicated ports (`7777-7800`) transparently route locally to `127.0.0.1:<port>` (or `WS_RELAY_TARGET_HOST` in Docker).
- **SSRF Protection:** Targets outside `ALLOWED_RELAY_HOSTS` or outside `DEDICATED_PORT_MIN..DEDICATED_PORT_MAX` are rejected with `403 Forbidden`.

---

## 5. Deploying a UE 5.9 Wasm Build into `wasm-dist/`

1. **Install Emscripten `6.0.10` & verify UE 5.9 Wasm SDK** (Windows PowerShell):
   ```powershell
   powershell -ExecutionPolicy Bypass -File Tools\Wasm\setup_emsdk_6_0_10.ps1
   ```
2. **Package KachiWarsUE for Wasm** (copies output directly into `Tools\OnlineServer\wasm-dist\`):
   ```powershell
   powershell -ExecutionPolicy Bypass -File Tools\Wasm\package_wasm.ps1 -Config Shipping
   ```
3. **Upload to your public server**:
   ```bash
   rsync -avz --delete Tools/OnlineServer/wasm-dist/ root@203.0.113.10:/opt/kachiwars/wasm-dist/
   ```
   - `server.mjs` detects `wasm-dist/index.html` immediately without restart (`/kachiwar/api/health` flips to `"wasmReady": true`).
   - Play live at **`https://www.pcworth.com/kachiwar/`**!

---

## 6. Firewall & Cloud Security Group Checklist

| Port / Protocol | Purpose | Cloudflare Proxied? |
| :--- | :--- | :--- |
| `80/tcp` & `443/tcp` | Public HTTPS `/kachiwar/*`, `/kachiwar/api/*`, WSS `/kachiwar/udp` | Yes (orange-cloud) |
| `7777-7800/udp` | Direct UDP for native Windows/Mac UE game clients | **NO** (direct IP or grey-cloud `game.pcworth.com`) |
| `8090/tcp` | Upstream Node server (open only to reverse proxy / internal network) | Internal / LAN only |

---

## 7. Environment Variable Reference (`server.mjs`)

| Variable | Default | Description |
| :--- | :--- | :--- |
| `HOST` | `0.0.0.0` | HTTP/WS bind address |
| `PORT` | `8090` | HTTP/WS listen port |
| `BASE_PATH` | `/kachiwar` | Subpath mount prefix (normalized `/<name>`; set `""` to disable subpath mount; legacy `/play/`, `/api/*`, `/udp`, `/ws-relay` always remain active) |
| `PUBLIC_HOST` | *(from `Host` header)* | Server's **Public IPv4** for `connectEndpoint` (automatically allowlisted & hairpin-NAT bypassed to `127.0.0.1`) |
| `PUBLIC_ORIGIN` | *(auto `http`/`https`)* | Full public URL (e.g. `https://www.pcworth.com/kachiwar`) used for `wsRelayUrl` |
| `DEDICATED_SERVER_BIN` | *(empty)* | Mode 1: path to headless UE `KachiWarsServer` binary to spawn per match/room |
| `DEDICATED_SERVER_EXTRA_ARGS` | *(empty)* | Extra CLI flags appended to spawned dedicated server processes |
| `DEDICATED_PORT_MIN` / `MAX` | `7777` / `7800` | Dedicated server UDP port pool and `/udp` + `/ws-relay` allowed port range |
| `DEFAULT_DEDICATED_ENDPOINT` | *(empty)* | Mode 2: always-on dedicated server endpoint (`<ipv4>:7777`) |
| `MATCHMAKING_AUTO_START_SEC` | `6` | Seconds before a solo/partial queue (`fillBots: true`) auto-spawns a Dedicated Arena |
| `MATCHMAKING_STALE_MS` | `90000` | Evict queued players who stopped polling `/api/matchmaking/status` |
| `WS_RELAY_TARGET_HOST` | *(auto `127.0.0.1`)* | Internal UDP destination when proxying `PUBLIC_HOST` (`host.docker.internal` in Docker) |
| `ALLOWED_RELAY_HOSTS` | `127.0.0.1,localhost,::1` (+ `PUBLIC_HOST`) | Comma-separated SSRF-allowed UDP relay target hosts (legacy alias: `WS_RELAY_ALLOWED_HOSTS`) |
| `WS_RELAY_IDLE_MS` | `60000` | WebSocket-to-UDP idle disconnect timeout in ms |
| `ROOM_STALE_MS` | `25000` | Room heartbeat expiration threshold in ms |
| `WASM_DIST_DIR` | `./wasm-dist` | Directory containing packaged UE 5.9 Wasm files |
