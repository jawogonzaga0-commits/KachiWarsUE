# ==============================================================================
# Kachi Arena — Standalone 20-Tick Authoritative Server + Three.js Web Client
# ==============================================================================
# Multi-stage Node.js 22 Alpine container for running Kachi Arena as an isolated
# Server OS service (`kachiwars-arena` on TCP 7350).
#
# Build Context: `KachiWarsUE/Tools/KachiArena`
#
#   Stage 1 (client-builder): Installs workspace deps and builds Vite + Three.js
#                             production bundle -> /src/client/dist
#   Stage 2 (runtime):        Minimal Node.js 22 Alpine non-root (`node`) runtime
#                             serving /healthz, /version, built client/dist, and
#                             the 20-tick authoritative WebSocket engine from
#                             server/src/index.js on PORT=7350.
#
# Manual Build Command (from KachiWarsUE repo root):
#   docker build -f Tools/KachiArena/Dockerfile Tools/KachiArena -t kachiwars-arena:latest
#
# Run Command:
#   docker run -d --name kachiwars-arena --restart unless-stopped \
#     -p 7350:7350/tcp kachiwars-arena:latest
# ==============================================================================

# ------------------------------------------------------------------------------
# Stage 1: Build Three.js + Vite Client (`@kachi/client`)
# ------------------------------------------------------------------------------
FROM node:22-alpine AS client-builder

WORKDIR /src

# Copy workspace manifests first for optimal Docker layer caching
COPY package.json package-lock.json* ./
COPY shared/package.json ./shared/
COPY client/package.json ./client/
COPY server/package.json ./server/

RUN if [ -f package-lock.json ]; then \
      npm ci --no-audit --no-fund || npm install --no-audit --no-fund; \
    else \
      npm install --no-audit --no-fund; \
    fi

# Copy only shared + client source/public assets (skip any host client/dist)
COPY shared/ ./shared/
COPY client/index.html client/vite.config.js ./client/
COPY client/src/ ./client/src/
COPY client/public/ ./client/public/

RUN npm run build -w client

# ------------------------------------------------------------------------------
# Stage 2: Minimal Production Node.js 22 Alpine Runtime
# ------------------------------------------------------------------------------
FROM node:22-alpine AS runtime

WORKDIR /app

# Copy workspace metadata, shared protocol/hero data, and authoritative 20-tick server
COPY package.json ./package.json
COPY shared/ ./shared/
COPY server/package.json ./server/package.json
COPY server/src/ ./server/src/

# Copy built Three.js client bundle and pure-JS `ws` runtime dependency (no vite/three bloat)
COPY --from=client-builder /src/client/dist ./client/dist
COPY --from=client-builder /src/node_modules/ws ./node_modules/ws

# Wire @kachi/shared workspace symlink and enforce non-root ownership
RUN mkdir -p /app/node_modules/@kachi \
    && ln -s ../../shared /app/node_modules/@kachi/shared \
    && chown -R node:node /app

USER node

ENV NODE_ENV=production \
    PORT=7350 \
    STATIC_DIR=/app/client/dist \
    MIN_APP_VERSION=0.0.0

EXPOSE 7350/tcp

HEALTHCHECK --interval=15s --timeout=5s --start-period=10s --retries=3 \
  CMD node -e "fetch('http://127.0.0.1:' + (process.env.PORT || 7350) + '/healthz').then(r => process.exit(r.ok ? 0 : 1)).catch(() => process.exit(1))"

CMD ["node", "server/src/index.js"]
