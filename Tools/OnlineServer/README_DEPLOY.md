# Kachi Wars — Self-Hosted Online Server & UE 5.9 Wasm Deployment Guide

This folder (`Tools/OnlineServer/`) provides a **zero-dependency, self-hosted** multiplayer & browser delivery stack for **Kachi Wars UE** (designed for `simso-main` / `kachiwars.simsotech.com` or local LAN/Tailscale hosts like `100.67.151.48:8090`).

## Architecture Overview

```text
  Native Clients (Windows/Mac)         Browser Clients (UE 5.9 Wasm / WebGPU)
     |                 |                     |                        |
     | HTTP /api/*     | Direct UDP          | HTTPS /play/ + /api/*  | WSS /ws-relay
     v                 | (7777-7799)         v                        v
  +--------------------+--------------------------------------------------+
  |  Nginx (443 TLS, COOP/COEP headers, WS Upgrade)                       |
  |    -> Node.js server.mjs (127.0.0.1:8090, ZERO npm dependencies)      |
  |       1. Lobby API & Dedicated Room Orchestrator (/api/*)             |
  |       2. RFC-6455 WebSocket-to-UDP Relay (/ws-relay?target=...)       |
  |       3. Cross-Origin Isolated Wasm Host (/play/ -> wasm-dist/)       |
  +---------------------------------------------------+-------------------+
                                                      | Local UDP (7777-7799)
                                                      v
                                        UE Dedicated Server(s)
                                     (KachiWarsServer, headless)
```

---

## 1. Quick Start — Run the Online Lobby + WS Relay + Wasm Host

### Option A: Native Node.js 20+ (Fastest)

No `npm install` needed — `server.mjs` uses only Node built-ins (`http`, `dgram`, `crypto`, `fs`, `path`, `child_process`, `url`).

```bash
cd Tools/OnlineServer
PORT=8090 PUBLIC_HOST=100.67.151.48 node server.mjs
```

Verify immediately:
```bash
curl http://127.0.0.1:8090/api/health
```

### Option B: Docker Compose (Recommended for `simso-main`)

```bash
cd Tools/OnlineServer

# Registry + Wasm host + WS relay pointing at a dedicated server on host port 7777:
PUBLIC_HOST=kachiwars.simsotech.com \
PUBLIC_ORIGIN=https://kachiwars.simsotech.com \
DEFAULT_DEDICATED_ENDPOINT=kachiwars.simsotech.com:7777 \
WS_RELAY_TARGET_HOST=host.docker.internal \
docker compose up -d --build

docker compose logs -f kachiwars-online
```

> **Firewall ports to open on `simso-main`:**
> - `443/tcp` (and `80/tcp` for Let's Encrypt redirect) if using Nginx
> - `8090/tcp` if connecting directly over Tailscale (`http://100.67.151.48:8090`)
> - `7777-7799/udp` for native UE game clients connecting to Dedicated Server slots

---

## 2. Hosting a UE Dedicated Server (3 Modes)

`server.mjs` automatically chooses its hosting mode based on environment variables:

| Mode | Trigger Env Var | Behavior when player clicks **HOST ONLINE LOBBY** |
| :--- | :--- | :--- |
| **1. Auto-Spawn Dedicated** | `DEDICATED_SERVER_BIN=/path/to/KachiWarsServer.sh` | Allocates a free UDP port (`7777..7799`), spawns a headless `KachiWarsServer` process with `-KWOnline=1 -KWLobby=1 -KWApiUrl=...`, auto-cleans on exit, returns `mode: "dedicated"`. |
| **2. Fixed Dedicated Slot** | `DEFAULT_DEDICATED_ENDPOINT=kachiwars.simsotech.com:7777` | Routes players directly to your always-on Dedicated Server on `:7777`, registers/updates the room, returns `mode: "dedicated"`. |
| **3. Listen-Host Registry** | *(neither set — default)* | Registers the native Windows/Mac host in the live Online Room Browser so friends can 1-click JOIN; returns `mode: "listen"`. |

### Launching an Always-On Dedicated Server Manually

**Windows (PowerShell):**
```powershell
powershell -ExecutionPolicy Bypass -File Tools\OnlineServer\start_dedicated_server.ps1 `
  -ApiUrl http://100.67.151.48:8090 `
  -PublicEndpoint 100.67.151.48:7777 `
  -RoomName "Kachi Wars Official #1" `
  -MapName L_Arena -TeamSize 4 -KillLimit 50
```
*(If a packaged `KachiWarsServer.exe` isn't built yet, `start_dedicated_server.ps1` can fall back to `UnrealEditor-Cmd.exe <uproject> <map> -server` for quick local testing.)*

**Linux (`simso-main`):**
```bash
chmod +x Tools/OnlineServer/start_dedicated_server.sh
SERVER_BIN=/opt/kachiwars-server/KachiWarsServer.sh \
API_URL=http://127.0.0.1:8090 \
PUBLIC_ENDPOINT=kachiwars.simsotech.com:7777 \
ROOM_NAME="Kachi Wars Official #1" \
./Tools/OnlineServer/start_dedicated_server.sh
```

The server registers via `POST /api/rooms/register`, sends live player/phase heartbeats via `PUT /api/rooms/:id/heartbeat`, and removes itself cleanly on shutdown (`DELETE /api/rooms/:id`). Rooms silent for > 25 seconds are automatically pruned.

---

## 3. Production Nginx Setup (`kachiwars.simsotech.com`)

UE 5.9 Wasm requires **Cross-Origin Isolation** (`COOP` + `COEP`) so `SharedArrayBuffer` and WebGPU pthreads work in browsers, plus WebSocket upgrade headers for `/ws-relay`.

```bash
sudo cp Tools/OnlineServer/nginx-kachiwars-wasm.conf /etc/nginx/sites-available/kachiwars
sudo ln -sf /etc/nginx/sites-available/kachiwars /etc/nginx/sites-enabled/kachiwars
sudo nginx -t && sudo systemctl reload nginx
sudo certbot --nginx -d kachiwars.simsotech.com
```

Verify headers after deploying:
```bash
curl -I https://kachiwars.simsotech.com/play/
# Expect:
#   Cross-Origin-Opener-Policy: same-origin
#   Cross-Origin-Embedder-Policy: require-corp
#   Cross-Origin-Resource-Policy: cross-origin
```

---

## 4. Deploying a UE 5.9 Wasm Build into `wasm-dist/`

Follow Epic Games' official guide (*Getting Started with UE 5.9 on the Web (Wasm)*, tutorial `k8z03`):

1. **Install Unreal Engine 5.9 (Preview/Release)** via the Epic Games Launcher (ensure the **Wasm** target platform is checked under Engine Installation Options).
2. **Install Emscripten `6.0.10` & set `WASM_EMSDK_ROOT`** on Windows:
   ```powershell
   powershell -ExecutionPolicy Bypass -File Tools\Wasm\setup_emsdk_6_0_10.ps1
   ```
3. **Package KachiWarsUE for Wasm** (builds, cooks, archives, and copies straight into `Tools\OnlineServer\wasm-dist\`):
   ```powershell
   powershell -ExecutionPolicy Bypass -File Tools\Wasm\package_wasm.ps1 -Config Shipping
   ```
4. **Deploy to `simso-main`**:
   Copy the contents of `Tools/OnlineServer/wasm-dist/` (`index.html`, `*.wasm`, `*.js`, `*.data`, plus any pre-compressed `*.br` / `*.gz` assets) into `Tools/OnlineServer/wasm-dist/` on `simso-main`.
   - `server.mjs` detects `wasm-dist/index.html` immediately (no container restart needed — `/api/health` switches to `"wasmReady": true`).
   - Open **`https://kachiwars.simsotech.com/play/`** (or `http://127.0.0.1:8090/play/` locally) in Chrome/Edge/Firefox with WebGPU enabled!

---

## 5. Standalone Python WebSocket-to-UDP Relay (`ws_relay.py`)

Node's `server.mjs` already includes a built-in RFC-6455 `/ws-relay` endpoint. If you prefer running a standalone Python relay matching Epic's tutorial (`ws_relay.py`), zero external pip packages are required:

```bash
python3 Tools/OnlineServer/ws_relay.py \
  --listen-host 0.0.0.0 \
  --listen-port 8091 \
  --udp-host 127.0.0.1 \
  --udp-port 7777 \
  --port-min 7777 \
  --port-max 7799
```

Both Node's `/ws-relay` and `ws_relay.py` enforce an **SSRF target allowlist** (only loopback or explicitly configured dedicated server hosts within the `7777-7799` UDP port range) and close idle sockets after 60 seconds.

---

## 6. Environment Variable Reference (`server.mjs`)

| Variable | Default | Description |
| :--- | :--- | :--- |
| `HOST` | `0.0.0.0` | HTTP/WS bind address |
| `PORT` | `8090` | HTTP/WS listen port |
| `PUBLIC_HOST` | *(from `Host` header)* | Public hostname/IP used when formatting `connectEndpoint` |
| `PUBLIC_ORIGIN` | *(auto `ws://`/`wss://`)* | Explicit public origin (e.g. `https://kachiwars.simsotech.com`) for `wsRelayUrl` |
| `DEDICATED_SERVER_BIN` | *(empty)* | Mode 1: path to headless UE `KachiWarsServer` binary to spawn per room |
| `DEDICATED_SERVER_EXTRA_ARGS` | *(empty)* | Extra CLI flags appended to spawned dedicated server processes |
| `DEDICATED_PORT_MIN` / `MAX` | `7777` / `7799` | Dedicated server UDP port pool and `/ws-relay` allowed port range |
| `DEFAULT_DEDICATED_ENDPOINT` | *(empty)* | Mode 2: always-on dedicated server endpoint (`host:port`) |
| `WS_RELAY_TARGET_HOST` | *(auto)* | Internal UDP host `/ws-relay` connects to (e.g. `host.docker.internal` or `127.0.0.1`) |
| `WS_RELAY_ALLOWED_HOSTS` | `127.0.0.1,localhost,::1` | Extra comma-separated SSRF-allowed relay target hosts |
| `WS_RELAY_IDLE_MS` | `60000` | WebSocket-to-UDP idle disconnect timeout in ms |
| `ROOM_STALE_MS` | `25000` | Heartbeat expiration threshold in ms |
| `WASM_DIST_DIR` | `./wasm-dist` | Directory containing packaged UE 5.9 Wasm files |
