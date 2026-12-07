FROM node:22-alpine

WORKDIR /app

# Zero-dependency server: only copy runtime files
COPY package.json server.mjs ws_relay.py ./
RUN mkdir -p /app/wasm-dist && chown -R node:node /app

USER node

ENV NODE_ENV=production \
    HOST=0.0.0.0 \
    PORT=8090 \
    DEDICATED_PORT_MIN=7777 \
    DEDICATED_PORT_MAX=7799 \
    WASM_DIST_DIR=/app/wasm-dist

EXPOSE 8090/tcp
EXPOSE 7777-7799/udp

HEALTHCHECK --interval=15s --timeout=5s --start-period=5s --retries=3 \
  CMD node -e "fetch('http://127.0.0.1:' + (process.env.PORT || 8090) + '/api/health').then(r => process.exit(r.ok ? 0 : 1)).catch(() => process.exit(1))"

CMD ["node", "server.mjs"]
