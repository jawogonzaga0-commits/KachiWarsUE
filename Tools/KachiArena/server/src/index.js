// Kachi Arena WebSocket server. PORT env, default 7350.
// Also serves the built client (client/dist, or STATIC_DIR) over HTTP on the same port.
import http from 'node:http';
import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { WebSocketServer } from 'ws';
import { decode, encode, validateClientMsg } from './shared.js';
import { randomBytes } from 'node:crypto';
import { createRoom, getRoom, resumeSession, sessionInfo, surrenderSession } from './room.js';

const PORT = Number(process.env.PORT || 7350);
const STATIC = path.resolve(process.env.STATIC_DIR || fileURLToPath(new URL('../../client/dist', import.meta.url)));
const MIME = { '.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.css': 'text/css', '.json': 'application/json',
  '.png': 'image/png', '.jpg': 'image/jpeg', '.svg': 'image/svg+xml', '.mp4': 'video/mp4', '.webm': 'video/webm', '.glb': 'model/gltf-binary', '.gltf': 'model/gltf+json',
  '.woff': 'font/woff', '.woff2': 'font/woff2', '.mp3': 'audio/mpeg', '.ogg': 'audio/ogg', '.wav': 'audio/wav', '.ico': 'image/x-icon',
  '.yml': 'text/yaml', '.exe': 'application/octet-stream', '.dmg': 'application/octet-stream', '.zip': 'application/zip', '.blockmap': 'application/octet-stream' };
// Desktop auto-update feed (latest.yml, latest-mac.yml, installers) served from UPDATES_DIR (default repo updates/).
const UPDATES = path.resolve(process.env.UPDATES_DIR || fileURLToPath(new URL('../../updates', import.meta.url)));
const MIN_APP_VERSION = process.env.MIN_APP_VERSION || '0.0.0';
const clientBuild = () => { try { return crypto.createHash('sha1').update(fs.readFileSync(path.join(STATIC, 'index.html'))).digest('hex').slice(0, 12); } catch { return null; } };
const httpServer = http.createServer((req, res) => {
  if (req.url === '/healthz') { res.writeHead(200); return res.end('ok'); }
  let rel; try { rel = decodeURIComponent(new URL(req.url, 'http://x').pathname); } catch { res.writeHead(400); return res.end(); }
  if (rel === '/version') {
    res.writeHead(200, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store', 'Access-Control-Allow-Origin': '*' });
    return res.end(JSON.stringify({ clientBuild: clientBuild(), minAppVersion: MIN_APP_VERSION }));
  }
  const isUpd = rel.startsWith('/updates/');
  const root = isUpd ? UPDATES : STATIC;
  let file = path.join(root, isUpd ? rel.slice(9) : rel);
  if (!file.startsWith(root)) { res.writeHead(403); return res.end(); }
  fs.stat(file, (e, st) => {
    if (isUpd && (e || st.isDirectory())) { res.writeHead(404); return res.end(); }
    if (e || st.isDirectory()) file = path.join(STATIC, 'index.html');
    if (isUpd) { res.writeHead(200, { 'Content-Type': MIME[path.extname(file).toLowerCase()] || 'application/octet-stream', 'Content-Length': st.size, 'Cache-Control': 'no-cache' }); return fs.createReadStream(file).pipe(res); }
    fs.readFile(file, (e2, buf) => {
      if (e2) { res.writeHead(404); return res.end('client not built (npm run build -w client)'); }
      res.writeHead(200, { 'Content-Type': MIME[path.extname(file).toLowerCase()] || 'application/octet-stream', ...(file.endsWith('.html') || file.endsWith('.yml') ? { 'Cache-Control': 'no-cache' } : {}) });
      res.end(buf);
    });
  });
});
const wss = new WebSocketServer({ server: httpServer });
let nextId = 1;

wss.on('connection', ws => {
  const client = { id: 'p' + nextId++, name: 'Kachi', ws, room: null, token: randomBytes(16).toString('hex') };
  const send = m => ws.readyState === 1 && ws.send(encode(m));
  const err = msg => send({ t: 'error', msg });
  send({ t: 'welcome', playerId: client.id, token: client.token });

  ws.on('message', raw => {
    let m;
    try { m = decode(raw.toString()); } catch { return err('bad json'); }
    if (!m || typeof m.t !== 'string') return err('bad message');
    if (!validateClientMsg(m)) return err('invalid ' + m.t);
    switch (m.t) {
      case 'resume': {
        if (client.room) return send({ t: 'resumeFailed' });
        return resumeSession(client, m.token) || send({ t: 'resumeFailed' });
      }
      case 'session': // match info for the "continue or surrender" screen, without attaching
        return send(sessionInfo(m.token) || { t: 'resumeFailed' });
      case 'surrender': {
        if (m.token && !client.room) return surrenderSession(m.token) ? send({ t: 'surrendered' }) : send({ t: 'resumeFailed' });
        if (!client.room) return err('not in a room');
        client.room.surrender(client.id); client.room = null;
        return send({ t: 'surrendered' });
      }
      case 'ping': return send({ t: 'pong', c: m.c });
      case 'hello': client.name = String(m.name || 'Kachi').slice(0, 20); return;
      case 'createRoom': {
        if (client.room) { client.room.leave(client); client.token = randomBytes(16).toString('hex'); send({ t: 'welcome', playerId: client.id, token: client.token }); }
        const r = createRoom();
        const e = r.join(client); return e && err(e);
      }
      case 'joinRoom': {
        const r = getRoom(m.code); if (!r) return err('room not found');
        if (client.room && client.room !== r) { client.room.leave(client); client.token = randomBytes(16).toString('hex'); send({ t: 'welcome', playerId: client.id, token: client.token }); }
        const e = r.join(client); return e && err(e);
      }
      default: {
        if (!client.room) return err('not in a room');
        const e = client.room.handle(client, m); if (e) err(e);
      }
    }
  });
  ws.on('close', () => client.room?.leave(client, true));
});

httpServer.listen(PORT, () => console.log(`Kachi Arena server listening on http://localhost:${PORT} (ws on same port)`));
