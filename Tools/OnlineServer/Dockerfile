# ==============================================================================
# Kachi Wars — Unified Three-App Simso Online Server (Multi-Stage Dockerfile)
# ==============================================================================
# Build Context: `KachiWarsUE/Tools/` (parent of OnlineServer/, LobbyWeb/, KachiArena/)
#
#   Stage 1 (lobby-builder): Builds Application A (React + Vite LoL Web Lobby)
#                            from Tools/LobbyWeb/ -> /src/LobbyWeb/dist
#   Stage 2 (arena-builder): Builds Application C (Three.js + Vite Kachi Arena)
#                            from Tools/KachiArena/ -> /src/KachiArena/client/dist
#   Stage 3 (runtime):       Zero-dependency Node.js 22 Alpine runtime running
#                            Tools/OnlineServer/server.mjs + arena_bridge.mjs as
#                            non-root `node` user, serving:
#                              - App A Lobby SPA     -> /app/lobby-dist (/kachiwar/)
#                              - App B UE 5.9 WASM   -> /app/wasm-dist  (/kachiwar/engine/)
#                              - App C Kachi Arena   -> /app/arena-dist (/kachiwar/arena/)
#                              - Arena 20-Tick Sim   -> /app/kachi-arena/server/src (/kachiwar/arena/ws)
#                              - Persistent JSON DB  -> /app/data       (store.json)
#                              - WS Lobby + UDP Relay + Auth/Matchmaking API
#
# Manual Build Command (from KachiWarsUE repo root):
#   docker build -f Tools/OnlineServer/Dockerfile Tools -t kachiwars-web:latest
#
# Or via Simso Production Compose (from Tools/OnlineServer/):
#   docker compose -f docker-compose.simso.yml up -d --build
# ==============================================================================

# ------------------------------------------------------------------------------
# Stage 1: Build Application A (Tools/LobbyWeb React + Vite + TypeScript SPA)
# ------------------------------------------------------------------------------
FROM node:22-alpine AS lobby-builder

WORKDIR /src/LobbyWeb

# Copy dependency manifests first for optimal Docker layer caching
COPY LobbyWeb/package.json LobbyWeb/package-lock.json* ./

# Prefer deterministic `npm ci` when lockfile exists; fall back safely if omitted
RUN if [ -f package-lock.json ]; then \
      npm ci --no-audit --no-fund; \
    else \
      npm install --no-audit --no-fund; \
    fi

# Copy LobbyWeb source and build production bundle (base: './' for /kachiwar/ subpath)
COPY LobbyWeb/ ./
RUN npm run build

# ------------------------------------------------------------------------------
# Stage 2: Build Application C (Tools/KachiArena Three.js + Vite Client)
# ------------------------------------------------------------------------------
FROM node:22-alpine AS arena-builder

WORKDIR /src/KachiArena

# Copy workspace manifests first for optimal Docker layer caching
COPY KachiArena/package.json KachiArena/package-lock.json* ./
COPY KachiArena/shared/package.json ./shared/
COPY KachiArena/client/package.json ./client/
COPY KachiArena/server/package.json ./server/

RUN if [ -f package-lock.json ]; then \
      npm ci --no-audit --no-fund || npm install --no-audit --no-fund; \
    else \
      npm install --no-audit --no-fund; \
    fi

# Copy KachiArena shared + client source and build production bundle (base: './')
COPY KachiArena/shared ./shared
COPY KachiArena/client ./client
RUN npm run build -w client

# ------------------------------------------------------------------------------
# Stage 3: Production Node.js 22 Alpine Runtime (Zero External Dependencies)
# ------------------------------------------------------------------------------
FROM node:22-alpine AS runtime

WORKDIR /app

# Copy zero-dependency Online Server v2.0.0 + Kachi Arena bridge runtime files
COPY OnlineServer/package.json OnlineServer/server.mjs OnlineServer/arena_bridge.mjs OnlineServer/ws_relay.py ./

# Copy built Application A (LobbyWeb/dist) into /app/lobby-dist
COPY --from=lobby-builder /src/LobbyWeb/dist ./lobby-dist

# Copy built Application C (KachiArena/client/dist) into /app/arena-dist
COPY --from=arena-builder /src/KachiArena/client/dist ./arena-dist

# Copy Kachi Arena authoritative 20-tick engine & @kachi/shared (zero external npm deps at runtime)
COPY KachiArena/package.json ./kachi-arena/package.json
COPY KachiArena/shared ./kachi-arena/shared
COPY KachiArena/server/package.json ./kachi-arena/server/package.json
COPY KachiArena/server/src ./kachi-arena/server/src

# Wire @kachi/shared workspace link + mount points for App B UE 5.9 WASM dist and persistent data
RUN mkdir -p /app/kachi-arena/node_modules/@kachi /app/wasm-dist /app/data \
    && ln -s ../../shared /app/kachi-arena/node_modules/@kachi/shared \
    && chown -R node:node /app

USER node

ENV NODE_ENV=production \
    HOST=0.0.0.0 \
    PORT=8090 \
    BASE_PATH=/kachiwar \
    LOBBY_DIST_DIR=/app/lobby-dist \
    WASM_DIST_DIR=/app/wasm-dist \
    ARENA_DIST_DIR=/app/arena-dist \
    ARENA_SERVER_DIR=/app/kachi-arena/server/src \
    DATA_DIR=/app/data \
    ORCHESTRATOR_MODE=none \
    DEDICATED_PORT_MIN=7777 \
    DEDICATED_PORT_MAX=7800

EXPOSE 8090/tcp
EXPOSE 7777-7800/udp

VOLUME ["/app/wasm-dist", "/app/data"]

# Healthcheck against http://127.0.0.1:8090/kachiwar/api/health
HEALTHCHECK --interval=15s --timeout=5s --start-period=10s --retries=3 \
  CMD node -e "const bp = (process.env.BASE_PATH === undefined ? '/kachiwar' : process.env.BASE_PATH).replace(/\/+$/, ''); fetch('http://127.0.0.1:' + (process.env.PORT || 8090) + bp + '/api/health').then(r => process.exit(r.ok ? 0 : 1)).catch(() => process.exit(1))"

CMD ["node", "server.mjs"]
