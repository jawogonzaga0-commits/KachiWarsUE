# Kachi Wars — Production Deployment Guide (Two-App Simso + Linux Dedicated Server + Agones)

This deployment stack powers **Kachi Wars UE 5.9** at **`https://www.pcworth.com/kachiwar`** (hosted on **`simso-main-server` / `100.84.133.34`** behind Cloudflare) using a **Two-App League-of-Legends architecture** strictly scoped to `/kachiwar*` so PC Worth's main storefront (`/`) and store API (`/api/*`) are **100% untouched**.

---

## 1. Two-App Simso Architecture Overview

```text
  Browser Players (Desktop WebGPU)                  Native Players (Windows / Mac)
     |                      |                          |                     |
     | HTTPS                | WSS (Port 443)           | HTTPS               | Direct UDP
     | /kachiwar/ (App A)   | /kachiwar/ws-lobby       | /kachiwar/api/*     | 7777-7800/udp
     | /kachiwar/engine/    | /kachiwar/udp?to=...     | (Cloudflare OK)     | (GREY-CLOUD / IP!)
     | (App B UE 5.9 WASM)  | (Cloudflare orange)      |                     |
     v                      v                          v                     |
  +----------------------------------------------------------------------+   |
  |  Cloudflare Edge (www.pcworth.com)                                   |   |
  |    * /kachiwar/*          -> COOP/COEP/CORP Transform Rule ONLY here |   |
  |    * /kachiwar/api/*,ws*  -> Bypass Cache                            |   |
  |    * /kachiwar/engine/*   -> Preserve 206 Byte Ranges (.utoc/.ucas)  |   |
  |    * /                    -> PC Worth Storefront (100% UNTOUCHED!)   |   |
  +--------------------------------------+-------------------------------+   |
                                         | Reverse Proxy (Nginx / Caddy)     |
                                         | Strictly `/kachiwar*`             |
                                         v                                   |
  +----------------------------------------------------------------------+   |
  |  kachiwars-web (Node.js 22, server.mjs v2.0.0, ZERO npm deps)        |   |
  |    * App A: /kachiwar/         -> Tools/LobbyWeb/dist (React+Vite)   |   |
  |    * App B: /kachiwar/engine/  -> wasm-dist/ (UE 5.9 WebGPU + .br)   |   |
  |    * Lobby WS: /kachiwar/ws-lobby (Presence, Chat, Champ Select)     |   |
  |    * UDP Relay: /kachiwar/udp  -> Hairpin-NAT safe + SSRF allowlist  |   |
  |    * REST API: /kachiwar/api/* -> Auth, Profile, Store, Matchmaking  |   |
  |    * HMAC-SHA256 Match Token Signer (KW_AUTH_SECRET)                 |   |
  |    * Pluggable Orchestrator: none | process | docker | agones        |   |
  +--------------------------------------+-------------------------------+   |
                                         | Allocate + Post-Match Result      |
                                         v                                   v
                    +---------------------------------------------------------+
                    |  Authoritative UE 5.9 Linux Dedicated Server(s)         |
                    |  (Tools/DedicatedServer/Dockerfile, non-root uid 1001)  |
                    |    * Verifies HMAC KWToken in KWGameMode::PreLogin      |
                    |    * Enforces matchmaker-locked Hero & Team             |
                    |    * Reports final KDA/Winner to /api/internal/match-result
                    |    * Calls Agones SDK /ready, /health, /shutdown        |
                    +---------------------------------------------------------+
```

### Player Flow (App A -> App B -> Dedicated Server -> Post-Game)
1. Player visits **`https://www.pcworth.com/kachiwar/`** (**App A — React/Vite LoL Lobby SPA**), signs in or clicks **Quick Play as Guest**, chats/adds friends over `wss://www.pcworth.com/kachiwar/ws-lobby`, and clicks **FIND MATCH**.
2. Match pops -> **30s Champion Select** (while App A silently prewarms App B via `/kachiwar/engine/wasm-cache.json`).
3. On **LOCK IN**, `server.mjs` allocates a Dedicated Server (via `process`, `docker`, `agones`, or `DEFAULT_DEDICATED_ENDPOINT`), signs an expiring **HMAC-SHA256 `matchToken`** (`<expUnixSec>.<hmacHex>` over `matchId|playerId|heroId|team|expUnixSec`), and pushes `MATCH_START`.
4. App A saves the payload in `sessionStorage['kw_active_match']` and navigates cleanly to **`https://www.pcworth.com/kachiwar/engine/?autostart=match`** (**App B — Full-Tab UE 5.9 WASM WebGPU Engine** with dedicated 4GB heap).
5. UE 5.9 connects through `wss://www.pcworth.com/kachiwar/udp?to=<IP>:<PORT>`, passes `?KWToken=...&KWHero=...&KWTeam=...&KWPlayerId=...`, and the Dedicated Server validates the HMAC signature in `AKWGameMode::PreLogin`.
6. When the match ends, the Dedicated Server POSTs the verified match result to `/kachiwar/api/internal/match-result` (updating MMR, Rank, Kachi Coins, and Match History), and App B returns the player to **`/kachiwar/?view=postgame`**.

---

## 2. Simso Production Deployment (`docker-compose.simso.yml`)

Target host: **`simso-main-server` (`100.84.133.34`)**.

> **Build Context Note:** `Tools/OnlineServer/Dockerfile` is a **multi-stage build** whose build context is **`KachiWarsUE/Tools/`** (`context: ..`, `dockerfile: OnlineServer/Dockerfile` in `docker-compose.simso.yml`). Stage 1 builds `Tools/LobbyWeb/` (`npm ci && npm run build`) and Stage 2 packages `Tools/OnlineServer/server.mjs` (v2.0.0) + `/app/lobby-dist` as non-root `node` on `node:22-alpine`.

### Option 2A — Core Simso Stack (Behind Existing `www.pcworth.com` Nginx/Cloudflare)

```bash
cd Tools/OnlineServer

# Generate a strong shared HMAC secret once and store safely in .env:
cat > .env <<EOF
PUBLIC_HOST=100.84.133.34
PUBLIC_ORIGIN=https://www.pcworth.com/kachiwar
BASE_PATH=/kachiwar
KW_AUTH_SECRET=$(openssl rand -hex 32)
ORCHESTRATOR_MODE=none
DEDICATED_DOCKER_IMAGE=kachiwars-dedi:latest
EOF

docker compose -f docker-compose.simso.yml up -d --build
```

### Option 2B — Core Stack + Built-in Caddy Automatic HTTPS/WSS (`--profile tls`)

```bash
cd Tools/OnlineServer
KACHIWARS_DOMAIN=www.pcworth.com \
docker compose -f docker-compose.simso.yml --profile tls up -d --build
```

*(Testing on a bare IP without DNS yet? Use free `sslip.io` — e.g. `KACHIWARS_DOMAIN=100-84-133-34.sslip.io` — for instant trusted Let's Encrypt HTTPS/WSS.)*

### Option 2C — Core Stack + Pre-Warmed Linux Dedicated Server on UDP `7777` (`--profile dedicated`)

First build `kachiwars-dedi:latest` (see Section 5 below), then set in `.env`:

```env
DEFAULT_DEDICATED_ENDPOINT=100.84.133.34:7777
WS_RELAY_TARGET_HOST=kachiwars-dedi
```

And launch both containers together:

```bash
docker compose -f docker-compose.simso.yml --profile dedicated up -d --build
```

### Option 2D — Dynamic Per-Match Docker Spawner (`ORCHESTRATOR_MODE=docker`)

1. Ensure `kachiwars-dedi:latest` is built on `simso-main-server`.
2. In `.env`, set `ORCHESTRATOR_MODE=docker`, `DEDI_CPUS=2.0`, `DEDI_MEM=2g`, and `WS_RELAY_TARGET_HOST=host.docker.internal`.
3. Uncomment `- /var/run/docker.sock:/var/run/docker.sock` on `kachiwars-web` in `docker-compose.simso.yml` (ensure container user has Docker socket permission).
4. Run `docker compose -f docker-compose.simso.yml up -d --build`.

### Deploying / Updating App B (`wasm-dist/`)

`./wasm-dist` is bind-mounted read-only at `/app/wasm-dist` — you can update UE 5.9 Wasm builds **without rebuilding the container**:

```bash
rsync -avz --delete Tools/OnlineServer/wasm-dist/ simso@100.84.133.34:/opt/kachiwars/Tools/OnlineServer/wasm-dist/
```

### Deploying Kachi Arena to the static `www.pcworth.com/kachiwar/` web root

The live `/kachiwar/` web root is static files; the game API and WebSockets run on `https://game.pcworth.com`.
`update_pcworth_kachiwar.sh` deploys Blu's Kachi Arena Three.js client to `<webroot>/arena`
(`https://www.pcworth.com/kachiwar/arena/`) in the same run as the UE Wasm bundle.

1. Build and zip the client on Windows (slow, the zip is about 200 MB):
   ```powershell
   powershell -ExecutionPolicy Bypass -File Tools\OnlineServer\package_kachiarena_web.ps1 -Version 1.3.3
   ```
   This runs `npm ci` (if needed) and `npm run build -w client` in `Tools/KachiArena`, checks `client/dist`,
   and writes `Builds/KachiArena_Web_v<ver>.zip` (prints size and SHA256). Upload it to the GitHub release
   `v<ver>-wasm`, next to `KachiWars_Wasm_v<ver>.zip`.
2. On the web host:
   ```bash
   bash update_pcworth_kachiwar.sh /var/www/pcworth/kachiwar                       # arena zip from the same release
   bash update_pcworth_kachiwar.sh /var/www/pcworth/kachiwar <wasm.zip> <arena.zip|client/dist folder|URL>
   ARENA_WS_URL=wss://game.pcworth.com/kachiwar/arena/ws bash update_pcworth_kachiwar.sh ...
   SKIP_ARENA=1 bash update_pcworth_kachiwar.sh ...                                 # leave arena/ untouched
   ```
   The arena is validated before anything changes, staged in `arena.new`, and swapped in
   (`arena` -> `arena.old` -> removed). Running it twice is safe and never creates `arena/arena`.
3. Purge Cloudflare: `/kachiwar/arena/`, `/kachiwar/arena/index.html`, `/kachiwar/arena/ka-config.js`
   (the hashed `assets/index-*.js` files need no purge).

**`arena/ka-config.js`.** A static web root has no page-relative `./ws`, so the script writes
`arena/ka-config.js`, which sets `window.KACHI_SERVER` to `ARENA_WS_URL` (default
`wss://game.pcworth.com/kachiwar/arena/ws`). It also adds `<script src="./ka-config.js"></script>` before the module
script in `arena/index.html`. An existing `ka-config.js` is always kept; set `ARENA_REWRITE_CONFIG=1` to regenerate it.
`?ws=` / `?server=` on the page URL still override it for testing.

**Server requirement.** `game.pcworth.com` must run the current `server.mjs` with `arena_bridge.mjs`, and it must accept
the arena WebSocket at the URL in `ka-config.js`. With `BASE_PATH=/kachiwar` it serves both `/kachiwar/arena/ws` and `/arena/ws`.
With no `BASE_PATH` only `/arena/ws` exists, so set `ARENA_WS_URL=wss://game.pcworth.com/arena/ws`.
Check it with `curl -s https://game.pcworth.com/api/health` (look for `arenaWsPath` / `arenaWsPaths`).
Any proxy in front of it (Caddy Option A/B, nginx, Cloudflare WebSockets ON) must pass `/kachiwar/arena/ws` through.

---

## 3. 1-Command Native Ubuntu/Debian Setup (`deploy_public_server.sh`)

If deploying directly on Ubuntu/Debian with `systemd` + Caddy (instead of Docker):

```bash
# Behind existing www.pcworth.com Nginx/Cloudflare (skip local Caddy):
sudo bash Tools/OnlineServer/deploy_public_server.sh \
  --public-ip 100.84.133.34 \
  --public-url https://www.pcworth.com/kachiwar \
  --base-path /kachiwar \
  --build-lobby \
  --skip-caddy

# OR with local Caddy HTTPS + auto-spawning Linux Dedicated Server:
sudo bash Tools/OnlineServer/deploy_public_server.sh \
  --public-ip 100.84.133.34 \
  --public-url https://www.pcworth.com/kachiwar \
  --orchestrator-mode process \
  --dedicated-bin /opt/kachiwars/dedicated/KachiWarsServer.sh
```

What `deploy_public_server.sh` automates:
1. Installs **Node.js 22 LTS** and (unless `--skip-caddy`) **Caddy v2**.
2. Syncs **App A** (`LobbyWeb/dist` -> `/opt/kachiwars/lobby-dist`), **App B** (`wasm-dist` -> `/opt/kachiwars/wasm-dist`), and creates persistent `/opt/kachiwars/data`.
3. Generates and preserves cryptographically strong `KW_AUTH_SECRET` and `KW_JWT_SECRET` in `/opt/kachiwars/server.env` (`chmod 640`).
4. Installs `/etc/systemd/system/kachiwars-server.service`, configures UFW (`22/tcp`, `80/tcp`, `443/tcp`, `8090/tcp`, `7777:7800/udp`), and starts the stack.
5. Verifies live responses on `/kachiwar/api/health`, `/kachiwar/` (App A), and `/kachiwar/engine/` (App B + COOP/COEP headers).

---

## 4. Nginx, Caddy & Cloudflare Configuration (`www.pcworth.com/kachiwar`)

All Kachi Wars routes live strictly inside `/kachiwar*` so PC Worth's main storefront (`/`, checkout, payment iframes, store `/api/*`) is never affected.

### Reverse Proxy Integration (Nginx or Caddy)
- **Nginx:** Paste **Option A** from `Tools/OnlineServer/nginx-kachiwars-wasm.conf` inside the existing `server { server_name www.pcworth.com; ... }` HTTPS block:
  - `location = /kachiwar` -> `301 /kachiwar/` and `location = /kachiwar/engine` -> `301 /kachiwar/engine/`
  - `location ^~ /kachiwar/udp`, `/kachiwar/ws-relay`, and `/kachiwar/ws-lobby` -> WebSocket upgrade, `gzip off`, `proxy_buffering off`, `3600s` timeouts
  - `location ^~ /kachiwar/api/` -> JSON REST API, `proxy_buffering off`
  - `location ^~ /kachiwar/engine/` -> App B UE 5.9 WASM (`gzip off`, `proxy_buffering off`, `proxy_max_temp_file_size 0`, COOP/COEP/CORP, forwards `Accept-Encoding`/`Range`/`If-Range` for `206` IoStore chunks & `.br` sidecars)
  - `location ^~ /kachiwar/` -> App A Lobby SPA (COOP/COEP/CORP strictly scoped to `/kachiwar/*`)
- **Caddy:** Paste **Option A** from `Tools/OnlineServer/Caddyfile` inside the existing `www.pcworth.com` site block (`flush_interval -1`, no `encode` on `/kachiwar/engine/*`).

### Required Cloudflare Rules for `pcworth.com`
1. **Response Header Transform Rule** *(ONLY on `/kachiwar/*` — never on store `/`!)*:
   - Match: `starts_with(http.request.uri.path, "/kachiwar/")`
   - Set static headers:
     - `Cross-Origin-Opener-Policy` = `same-origin`
     - `Cross-Origin-Embedder-Policy` = `require-corp`
     - `Cross-Origin-Resource-Policy` = `cross-origin`
2. **Cache Rule #1 (Bypass Live API & WebSockets):**
   - Match: `starts_with(http.request.uri.path, "/kachiwar/api/") or starts_with(http.request.uri.path, "/kachiwar/ws-lobby") or starts_with(http.request.uri.path, "/kachiwar/udp") or starts_with(http.request.uri.path, "/kachiwar/ws-relay")`
   - Action: **Bypass cache**
3. **Cache / Compression Rule #2 (UE 5.9 IoStore 206 Byte Range Safety):**
   - Match: `starts_with(http.request.uri.path, "/kachiwar/engine/") and (ends_with(http.request.uri.path, ".utoc") or ends_with(http.request.uri.path, ".ucas") or ends_with(http.request.uri.path, ".pak") or ends_with(http.request.uri.path, ".data"))`
   - Action: **Bypass cache** so `206 Partial Content` returns raw uncompressed bytes (`webdoctor.py` compliant).
4. **Configuration Rule (`starts_with(http.request.uri.path, "/kachiwar/")`):**
   - Disable **Rocket Loader**, **Auto Minify**, **Email Address Obfuscation**, and **Polish**.
5. **Network -> WebSockets: ON** (powers `wss://www.pcworth.com/kachiwar/ws-lobby` and `wss://www.pcworth.com/kachiwar/udp`).
6. **Native Windows/Mac UDP (`7777-7800/udp`):** Create a **grey-cloud (DNS-only)** A-record (e.g. `game.pcworth.com -> 100.84.133.34`) and keep `PUBLIC_HOST=100.84.133.34` (IPv4 literal required by UE 5.9 Wasm).

### Production Smoke Tests

```bash
# 1. Canonical subpath redirects
curl -I https://www.pcworth.com/kachiwar
curl -I https://www.pcworth.com/kachiwar/engine

# 2. App A Lobby SPA + COOP/COEP headers
curl -I https://www.pcworth.com/kachiwar/

# 3. App B UE 5.9 WASM Engine + COOP/COEP headers
curl -I https://www.pcworth.com/kachiwar/engine/

# 4. Unified v2.0.0 Health JSON (verify lobbyReady, wasmReady, orchestratorMode)
curl -s https://www.pcworth.com/kachiwar/api/health

# 5. Confirm PC Worth storefront `/` has ZERO COEP headers
curl -I https://www.pcworth.com/
```

---

## 5. Building & Containerizing the Linux Dedicated Server (`Tools/DedicatedServer/`)

### Step 1 — Build the Linux Server Binary (`build_linux_server.ps1`)

`Tools/DedicatedServer/build_linux_server.ps1` auto-detects UE 5.9 (including `%USERPROFILE%\Epic Games\UE_5.9`), verifies the Linux Cross-Compile SDK via `RunUAT.bat Turnkey -command=VerifySdk -platform=Linux`, and supports **both** Unreal build models:

- **Path A — True Linux Dedicated Server (`TargetType.Server` -> `KachiWarsServer.sh`, Recommended for Production/Agones):**
  Requires a **UE 5.9 GitHub source build** (Epic Launcher binary installs contain `Engine\Build\InstalledBuild.txt` and cannot compile `TargetType.Server`):
  ```powershell
  powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1 `
    -EngineRoot "D:\UE_5.9_Source" -Config Shipping
  ```
  *Or build directly on Linux using Epic's official container image:*
  ```bash
  docker run --rm -v "$PWD:/workspace" ghcr.io/epicgames/unreal-engine:dev-5.9 \
    /home/ue4/UnrealEngine/Engine/Build/BatchFiles/RunUAT.sh BuildCookRun \
    -project=/workspace/KachiWarsUE.uproject -noP4 -platform=Linux -server -noclient \
    -serverconfig=Shipping -map=/Game/KachiWars/Maps/L_Arena+/Game/KachiWars/Maps/L_Arena_3Lane \
    -cook -build -stage -pak -iostore -archive -archivedirectory=/workspace/Builds/LinuxServer \
    -utf8output -unattended
  ```

- **Path B — Immediate Headless Linux Game Server (Works with Epic Games Launcher UE 5.9):**
  Enable **Target Platforms -> Linux** in Epic Games Launcher -> UE 5.9 -> Options, then run:
  ```powershell
  powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1 `
    -HeadlessGame -Config Shipping
  ```

### Step 2 — Build the Minimal Ubuntu 24.04 Container (`Tools/DedicatedServer/Dockerfile`)

`Tools/DedicatedServer/Dockerfile` runs as non-root `ue` (`uid 1001`) and **automatically detects** whether `/game` contains `KachiWarsServer.sh` (true Dedicated Server) or `KachiWars.sh` (launches with `?listen?KWDedicated=1 -KWDedicatedServer -nullrhi -nosound`). It forwards `-Port`, `-KWOnlineApi`, `-KWMatchId`, `-KWAuthSecret`, and automatically adds `-KWAgones=1` whenever `AGONES_SDK_HTTP_PORT` is injected by Kubernetes Agones.

```bash
# For True Linux Dedicated Server output:
docker build -f Tools/DedicatedServer/Dockerfile Builds/LinuxServer/LinuxServer -t kachiwars-dedi:latest

# OR for Headless Epic Launcher Linux Game output:
docker build -f Tools/DedicatedServer/Dockerfile Builds/LinuxHeadless/Linux -t kachiwars-dedi:latest

# Push to container registry for Kubernetes / Agones:
docker tag kachiwars-dedi:latest ghcr.io/simsotech/kachiwars-dedi:latest
docker push ghcr.io/simsotech/kachiwars-dedi:latest
```

---

## 6. Kubernetes & Agones Auto-Scaling (`Tools/K8s/agones-fleet.yaml`)

For horizontal scaling beyond a single Simso host (4 to 60 concurrent matches / up to 600 simultaneous players per cluster):

### Step 1 — Install Agones on Your Kubernetes Cluster

```bash
helm repo add agones https://agones.dev/chart/stable
helm repo update
helm install agones agones/agones --namespace agones-system --create-namespace
```

Ensure cluster worker nodes allow UDP host ports **`7000-8000/udp`** (Agones dynamic `hostPort` range) in your cloud firewall / security group.

### Step 2 — Provision `kachiwars` Namespace, Secrets, Fleet & FleetAutoscaler

```bash
# 1. Create the namespace and production secret with the EXACT SAME KW_AUTH_SECRET as server.mjs
kubectl create namespace kachiwars --dry-run=client -o yaml | kubectl apply -f -
kubectl -n kachiwars create secret generic kachiwars-secrets \
  --from-literal=KW_AUTH_SECRET="<SAME_SECRET_AS_SERVER_MJS>" \
  --from-literal=KW_ONLINE_API="https://www.pcworth.com/kachiwar" \
  --dry-run=client -o yaml | kubectl apply -f -

# 2. Apply Fleet (4 Packed replicas, UDP 7777, Agones SDK 9358) & FleetAutoscaler (Buffer 4, 4..60)
#    (Update the `image:` field in Tools/K8s/agones-fleet.yaml to your pushed registry image first!)
kubectl apply -f Tools/K8s/agones-fleet.yaml

# 3. Verify warm GameServers transition to `Ready`
kubectl -n kachiwars get fleet,fleetautoscaler,gameservers
```

### Step 3 — Connect `server.mjs` to Agones (`ORCHESTRATOR_MODE=agones`)

Configure `kachiwars-web` with:

```env
ORCHESTRATOR_MODE=agones
AGONES_ALLOCATOR_URL=https://<agones-allocator-endpoint>/gameserverallocation
KW_AUTH_SECRET=<SAME_SECRET_AS_K8S_SECRET>
```

When players lock in Champion Select:
1. `server.mjs` requests a `GameServerAllocation` from `kachiwars-arena-fleet` (see the commented example at the bottom of `Tools/K8s/agones-fleet.yaml`).
2. Agones atomically marks one pre-warmed `Ready` pod as `Allocated` and returns its `<PublicIP>:<DynamicUDPPort>` within milliseconds.
3. The `FleetAutoscaler` immediately spins up a replacement pod so **4 hot servers** are always waiting in buffer (up to `maxReplicas: 60`).
4. When the match finishes, `AKWGameMode` POSTs the match summary to `/kachiwar/api/internal/match-result` and calls `POST http://127.0.0.1:9358/shutdown` so Agones recycles the pod cleanly.

---

## 7. Firewall & Environment Variable Reference

### Required Ports

| Port / Protocol | Purpose | Cloudflare Proxied? |
| :--- | :--- | :--- |
| `80/tcp` & `443/tcp` | Public HTTPS `/kachiwar/*`, `/kachiwar/engine/*`, `/kachiwar/api/*`, WSS `/kachiwar/ws-lobby` & `/kachiwar/udp` | Yes (orange-cloud) |
| `7777-7800/udp` | Direct UDP for native Windows/Mac clients (Simso single host) | **NO** (direct IP or grey-cloud `game.pcworth.com`) |
| `7000-8000/udp` | Dynamic Agones `hostPort` UDP range (Kubernetes worker nodes) | **NO** (direct node IP) |
| `8090/tcp` | Internal `kachiwars-web` upstream (reverse proxy / LAN only) | Internal only |

### `kachiwars-web` (`server.mjs` v2.0.0) Environment Variables

| Variable | Default | Description |
| :--- | :--- | :--- |
| `HOST` / `PORT` | `0.0.0.0` / `8090` | HTTP + WebSocket listen address and port |
| `BASE_PATH` | `/kachiwar` | Subpath mount prefix (`""` disables subpath; legacy root routes stay active) |
| `PUBLIC_HOST` | *(from `Host`)* | Public **IPv4** literal for `connectEndpoint` & direct native UDP (`100.84.133.34` on Simso) |
| `PUBLIC_ORIGIN` | `https://www.pcworth.com/kachiwar` | Full public origin used to build `wss://.../kachiwar/udp` and `ws-lobby` URLs |
| `LOBBY_DIST_DIR` | `../LobbyWeb/dist` (`/app/lobby-dist` in Docker) | App A React/Vite Lobby SPA build directory |
| `WASM_DIST_DIR` | `./wasm-dist` (`/app/wasm-dist` in Docker) | App B packaged UE 5.9 Wasm WebGPU directory |
| `DATA_DIR` | `./data` (`/app/data` in Docker) | Persistent JSON database directory (`store.json`) |
| `KW_AUTH_SECRET` | *(dev fallback — **SET IN PROD**)* | Shared HMAC-SHA256 secret for Match Session Tokens & `/api/internal/match-result` |
| `KW_JWT_SECRET` | *(auto-generated & persisted)* | HMAC-SHA256 secret for App A Bearer auth tokens |
| `ORCHESTRATOR_MODE` | `none` | Dedicated Server allocation backend: `none`, `process`, `docker`, or `agones` |
| `DEDICATED_DOCKER_IMAGE` | `kachiwars-dedi:latest` | Dedicated server container image (`ORCHESTRATOR_MODE=docker`) |
| `DEDI_CPUS` / `DEDI_MEM` | `2.0` / `2g` | CPU and memory limits per spawned match container (`ORCHESTRATOR_MODE=docker`) |
| `DEDICATED_SERVER_BIN` | *(empty)* | Linux dedicated server executable path (`ORCHESTRATOR_MODE=process`) |
| `AGONES_ALLOCATOR_URL` | *(empty)* | Agones GameServerAllocation HTTP endpoint (`ORCHESTRATOR_MODE=agones`) |
| `DEFAULT_DEDICATED_ENDPOINT` | *(empty)* | Fixed always-on dedicated server endpoint (`<ipv4>:7777`, e.g. `--profile dedicated`) |
| `DEDICATED_PORT_MIN` / `MAX` | `7777` / `7800` | Dedicated UDP port pool & `/udp` SSRF allowed port range |
| `WS_RELAY_TARGET_HOST` | `127.0.0.1` | Internal hairpin-NAT target (`host.docker.internal` or `kachiwars-dedi` in Docker) |
| `ALLOWED_RELAY_HOSTS` | `127.0.0.1,localhost,::1` (+ `PUBLIC_HOST`) | Comma-separated SSRF allowlist for WS-to-UDP relay |
| `MATCHMAKING_AUTO_START_SEC` | `6` | Seconds before partial/solo matchmaking queue starts with bots |

### Dedicated Server Container (`Tools/DedicatedServer/Dockerfile`) Environment Variables

| Variable | Default | Description |
| :--- | :--- | :--- |
| `GAME_PORT` | `7777` | UDP listen port (`-Port=${GAME_PORT}`) |
| `MAP_PATH` | `/Game/KachiWars/Maps/L_Arena` | Arena map path (`L_Arena` or `L_Arena_3Lane`) |
| `KW_ONLINE_API` | *(empty)* | Backend API base URL for heartbeats & `/api/internal/match-result` |
| `KW_MATCH_ID` | *(empty)* | Match/Room ID (`-KWMatchId=...`) |
| `KW_AUTH_SECRET` | *(empty)* | Shared HMAC-SHA256 secret (`-KWAuthSecret=...`, enables `PreLogin` enforcement) |
| `KW_PUBLIC_ENDPOINT` | *(empty)* | Advertised `<IP>:<PORT>` for room registration |
| `AGONES_SDK_HTTP_PORT` | *(injected by Agones)* | Automatically appends `-KWAgones=1` when non-empty |
| `KW_EXTRA_ARGS` | *(empty)* | Additional space-delimited UE server CLI flags |
