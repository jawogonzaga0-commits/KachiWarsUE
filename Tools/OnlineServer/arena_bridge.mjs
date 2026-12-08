/**
 * Kachi Arena — Zero-Dependency In-Process Engine & WebSocket Bridge
 *
 * Mounts the authoritative 20-tick Kachi Arena simulation (Tools/KachiArena/server/src/room.js)
 * directly inside Kachi Wars' unified single-port OnlineServer (server.mjs) without requiring
 * the external `ws` package at runtime.
 *
 * Wraps server.mjs's native RFC-6455 WebSocket framing engine into a `ws`-compatible EventEmitter
 * adapter (`readyState`, `send()`, `close()`, `terminate()`, `ping()`, `on('message'|'close')`)
 * with server-initiated ping/pong keepalive and multi-frame / large-frame decoding.
 */

import crypto from 'node:crypto';
import EventEmitter from 'node:events';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);

// ============================================================================
// Configuration & Path Resolution
// ============================================================================

const ARENA_DIST_ENV = (process.env.ARENA_DIST_DIR || '').trim();
const DEFAULT_ARENA_DIST_DIR = path.resolve(__dirname, '..', 'KachiArena', 'client', 'dist');
const DOCKER_ARENA_DIST_DIR = path.resolve(__dirname, 'arena-dist');

const ARENA_SERVER_ENV = (process.env.ARENA_SERVER_DIR || '').trim();
const DEFAULT_ARENA_SERVER_DIR = path.resolve(__dirname, '..', 'KachiArena', 'server', 'src');
const DOCKER_ARENA_SERVER_DIR = path.resolve(__dirname, 'kachi-arena', 'server', 'src');

const MIN_APP_VERSION = (process.env.ARENA_MIN_APP_VERSION || process.env.MIN_APP_VERSION || '0.0.0').trim();
const WS_ARENA_PING_INTERVAL_MS = 25_000;
const WS_ARENA_IDLE_MS = 120_000;
const WS_ARENA_MAX_WRITE_BUFFER = 4 * 1024 * 1024;

export function getEffectiveArenaDistDir() {
  if (ARENA_DIST_ENV) return path.resolve(ARENA_DIST_ENV);
  try {
    if (fs.statSync(path.join(DEFAULT_ARENA_DIST_DIR, 'index.html')).isFile()) {
      return DEFAULT_ARENA_DIST_DIR;
    }
  } catch {
    // check docker fallback
  }
  try {
    if (fs.statSync(path.join(DOCKER_ARENA_DIST_DIR, 'index.html')).isFile()) {
      return DOCKER_ARENA_DIST_DIR;
    }
  } catch {
    // neither exists yet
  }
  return DEFAULT_ARENA_DIST_DIR;
}

export function isArenaClientReady() {
  try {
    return fs.statSync(path.join(getEffectiveArenaDistDir(), 'index.html')).isFile();
  } catch {
    return false;
  }
}

export function getArenaClientVersion() {
  let clientBuild = null;
  try {
    const html = fs.readFileSync(path.join(getEffectiveArenaDistDir(), 'index.html'));
    clientBuild = crypto.createHash('sha1').update(html).digest('hex').slice(0, 12);
  } catch {
    clientBuild = null;
  }
  return {
    clientBuild,
    minAppVersion: MIN_APP_VERSION || '0.0.0',
  };
}

function resolveArenaServerSrcDir() {
  const candidates = [];
  if (ARENA_SERVER_ENV) candidates.push(path.resolve(ARENA_SERVER_ENV));
  candidates.push(DEFAULT_ARENA_SERVER_DIR);
  candidates.push(DOCKER_ARENA_SERVER_DIR);

  for (const dir of candidates) {
    try {
      if (
        fs.statSync(path.join(dir, 'room.js')).isFile() &&
        fs.statSync(path.join(dir, 'shared.js')).isFile()
      ) {
        return dir;
      }
    } catch {
      // try next candidate
    }
  }
  return null;
}

// ============================================================================
// Dynamic In-Process Engine Loader
// ============================================================================

let engine = null;
let engineLoadError = null;
let resolvedServerDir = null;
let loadPromise = null;

/** Map<string, Room> mirroring room.js active rooms without modifying room.js */
const trackedRooms = new Map();

/** Set<{ id, client, ws }> of active Arena WebSocket connections */
const activeClients = new Set();

let nextClientSeq = 1;

export async function initArenaBridge() {
  if (engine) return true;
  if (loadPromise) return loadPromise;

  loadPromise = (async () => {
    const srcDir = resolveArenaServerSrcDir();
    if (!srcDir) {
      engineLoadError = `Kachi Arena server/src not found (checked ${DEFAULT_ARENA_SERVER_DIR} and ${DOCKER_ARENA_SERVER_DIR})`;
      console.warn(`[arena-bridge] ${engineLoadError}`);
      return false;
    }

    try {
      const roomUrl = pathToFileURL(path.join(srcDir, 'room.js')).href;
      const sharedUrl = pathToFileURL(path.join(srcDir, 'shared.js')).href;
      const [roomMod, sharedMod] = await Promise.all([import(roomUrl), import(sharedUrl)]);

      engine = {
        createRoom: roomMod.createRoom,
        getRoom: roomMod.getRoom,
        resumeSession: roomMod.resumeSession,
        sessionInfo: roomMod.sessionInfo,
        surrenderSession: roomMod.surrenderSession,
        decode: sharedMod.decode,
        encode: sharedMod.encode,
        validateClientMsg: sharedMod.validateClientMsg,
        MAX_PLAYERS: sharedMod.MAX_PLAYERS || 10,
      };
      resolvedServerDir = srcDir;
      engineLoadError = null;
      return true;
    } catch (err) {
      engineLoadError = err instanceof Error ? err.message : String(err);
      console.warn(`[arena-bridge] Failed to load Kachi Arena engine from ${srcDir}: ${engineLoadError}`);
      return false;
    } finally {
      loadPromise = null;
    }
  })();

  return loadPromise;
}

export function isArenaEngineReady() {
  return engine !== null;
}

export function isArenaAvailable() {
  return engine !== null && isArenaClientReady();
}

export function getArenaDiagnostics() {
  return {
    engineReady: isArenaEngineReady(),
    clientReady: isArenaClientReady(),
    available: isArenaAvailable(),
    serverSrcDir: resolvedServerDir || DEFAULT_ARENA_SERVER_DIR,
    distDir: getEffectiveArenaDistDir(),
    loadError: engineLoadError,
  };
}

// ============================================================================
// Room Tracking & Status API (/api/arena/rooms)
// ============================================================================

function pruneTrackedRooms() {
  if (!engine) {
    trackedRooms.clear();
    return;
  }
  for (const [code, room] of trackedRooms.entries()) {
    if (engine.getRoom(code) !== room) {
      trackedRooms.delete(code);
    }
  }
}

export function getArenaRoomsStatus() {
  pruneTrackedRooms();
  const roomsList = [];
  const maxPlayers = engine ? engine.MAX_PLAYERS : 10;

  for (const room of trackedRooms.values()) {
    roomsList.push({
      code: room.code,
      state: room.state,
      players: room.players ? room.players.size : 0,
      maxPlayers,
      mode: room.settings?.mode || 'kills',
      duels: Boolean(room.settings?.duels),
    });
  }

  roomsList.sort((a, b) => {
    const aLobby = a.state === 'lobby' ? 0 : 1;
    const bLobby = b.state === 'lobby' ? 0 : 1;
    if (aLobby !== bLobby) return aLobby - bLobby;
    return a.code.localeCompare(b.code);
  });

  return {
    ok: true,
    available: isArenaAvailable(),
    activeRooms: roomsList.length,
    onlinePlayers: activeClients.size,
    rooms: roomsList,
  };
}

// ============================================================================
// ws-Compatible RFC-6455 Adapter
// ============================================================================

class ArenaWsAdapter extends EventEmitter {
  static CONNECTING = 0;
  static OPEN = 1;
  static CLOSING = 2;
  static CLOSED = 3;

  constructor(socket, head, wsHelpers, maxFrameBytes = 1_048_576) {
    super();
    this.CONNECTING = 0;
    this.OPEN = 1;
    this.CLOSING = 2;
    this.CLOSED = 3;

    this._socket = socket;
    this._encodeWsFrame = wsHelpers.encodeWsFrame;
    this._buildCloseFrame = wsHelpers.buildCloseFrame;
    this.readyState = 1; // OPEN (handshake already completed)
    this._lastActivity = Date.now();

    this._keepaliveTimer = setInterval(() => {
      if (this.readyState !== 1) return;
      if (Date.now() - this._lastActivity > WS_ARENA_IDLE_MS) {
        this.close(1000, 'Idle timeout');
        return;
      }
      this.ping();
    }, WS_ARENA_PING_INTERVAL_MS);
    this._keepaliveTimer.unref();

    wsHelpers.attachWsFrameParser(socket, head, {
      maxFrameBytes,
      onActivity: () => {
        this._lastActivity = Date.now();
      },
      onClose: (code, reason) => {
        this.close(code, reason);
      },
      onMessage: (opcode, payload) => {
        this._lastActivity = Date.now();
        this.emit('message', payload, opcode === 0x2);
      },
    });
  }

  send(data) {
    if (this.readyState !== 1 || this._socket.destroyed || !this._socket.writable) return;
    if (this._socket.writableLength > WS_ARENA_MAX_WRITE_BUFFER) {
      this.close(1008, 'Backpressure limit exceeded');
      return;
    }
    try {
      let opcode = 0x1;
      let payload;
      if (typeof data === 'string') {
        opcode = 0x1;
        payload = Buffer.from(data, 'utf8');
      } else if (Buffer.isBuffer(data)) {
        opcode = 0x2;
        payload = data;
      } else if (ArrayBuffer.isView(data)) {
        opcode = 0x2;
        payload = Buffer.from(data.buffer, data.byteOffset, data.byteLength);
      } else {
        opcode = 0x1;
        payload = Buffer.from(String(data ?? ''), 'utf8');
      }
      this._socket.write(this._encodeWsFrame(opcode, payload));
    } catch {
      this.close(1011, 'Write failed');
    }
  }

  ping(data = '') {
    if (this.readyState !== 1 || this._socket.destroyed || !this._socket.writable) return;
    try {
      const payload = Buffer.isBuffer(data) ? data : Buffer.from(String(data || ''), 'utf8');
      this._socket.write(this._encodeWsFrame(0x9, payload));
    } catch {
      this.close(1011, 'Ping failed');
    }
  }

  close(code = 1000, reason = '') {
    if (this.readyState >= 2) return;
    this.readyState = 2; // CLOSING
    clearInterval(this._keepaliveTimer);
    try {
      if (!this._socket.destroyed && this._socket.writable) {
        this._socket.write(this._buildCloseFrame(code, reason));
        this._socket.end();
      }
    } catch {
      // ignore socket teardown error
    }
    setTimeout(() => {
      if (!this._socket.destroyed) this._socket.destroy();
    }, 250).unref();
    this.readyState = 3; // CLOSED
    this.emit('close', code, Buffer.from(String(reason || ''), 'utf8'));
  }

  terminate() {
    if (this.readyState >= 2) return;
    this.readyState = 3;
    clearInterval(this._keepaliveTimer);
    try {
      if (!this._socket.destroyed) this._socket.destroy();
    } catch {
      // ignore
    }
    this.emit('close', 1006, Buffer.alloc(0));
  }
}

// ============================================================================
// WebSocket Upgrade Entrypoint
// ============================================================================

export function handleArenaWsUpgrade(req, socket, head, wsHelpers, { maxFrameBytes = 1_048_576 } = {}) {
  if (!engine) {
    wsHelpers.rejectUpgrade(
      socket,
      '503 Service Unavailable',
      'Kachi Arena engine is not loaded on this server'
    );
    return;
  }

  wsHelpers.completeWsHandshake(req, socket);

  const ws = new ArenaWsAdapter(socket, head, wsHelpers, maxFrameBytes);
  const client = {
    id: 'p' + nextClientSeq++,
    name: 'Kachi',
    ws,
    room: null,
    token: crypto.randomBytes(16).toString('hex'),
  };

  const entry = { client, ws };
  activeClients.add(entry);

  const {
    encode,
    decode,
    validateClientMsg,
    createRoom,
    getRoom,
    resumeSession,
    sessionInfo,
    surrenderSession,
  } = engine;

  const send = (m) => {
    if (ws.readyState === 1) ws.send(encode(m));
  };
  const err = (msg) => send({ t: 'error', msg });

  send({ t: 'welcome', playerId: client.id, token: client.token });

  ws.on('message', (raw) => {
    let m;
    try {
      m = decode(typeof raw === 'string' ? raw : raw.toString('utf8'));
    } catch {
      return err('bad json');
    }
    if (!m || typeof m.t !== 'string') return err('bad message');
    if (!validateClientMsg(m)) return err('invalid ' + m.t);

    try {
      switch (m.t) {
        case 'resume': {
          if (client.room) return send({ t: 'resumeFailed' });
          return resumeSession(client, m.token) || send({ t: 'resumeFailed' });
        }
        case 'session': {
          return send(sessionInfo(m.token) || { t: 'resumeFailed' });
        }
        case 'surrender': {
          if (m.token && !client.room) {
            const ok = surrenderSession(m.token);
            pruneTrackedRooms();
            return ok ? send({ t: 'surrendered' }) : send({ t: 'resumeFailed' });
          }
          if (!client.room) return err('not in a room');
          client.room.surrender(client.id);
          client.room = null;
          pruneTrackedRooms();
          return send({ t: 'surrendered' });
        }
        case 'ping': {
          return send({ t: 'pong', c: m.c });
        }
        case 'hello': {
          client.name = String(m.name || 'Kachi').slice(0, 20);
          return;
        }
        case 'createRoom': {
          if (client.room) {
            client.room.leave(client);
            pruneTrackedRooms();
            client.token = crypto.randomBytes(16).toString('hex');
            send({ t: 'welcome', playerId: client.id, token: client.token });
          }
          const r = createRoom();
          trackedRooms.set(r.code, r);
          const e = r.join(client);
          if (e) {
            pruneTrackedRooms();
            return err(e);
          }
          return;
        }
        case 'joinRoom': {
          const r = getRoom(m.code);
          if (!r) return err('room not found');
          trackedRooms.set(r.code, r);
          if (client.room && client.room !== r) {
            client.room.leave(client);
            pruneTrackedRooms();
            client.token = crypto.randomBytes(16).toString('hex');
            send({ t: 'welcome', playerId: client.id, token: client.token });
          }
          const e = r.join(client);
          return e && err(e);
        }
        default: {
          if (!client.room) return err('not in a room');
          const e = client.room.handle(client, m);
          if (e) err(e);
        }
      }
    } catch (ex) {
      console.error(`[arena-bridge] Error handling '${m.t}' from ${client.id}:`, ex);
      err('internal server error');
    }
  });

  ws.on('close', () => {
    activeClients.delete(entry);
    try {
      client.room?.leave(client, true);
    } catch (ex) {
      console.error(`[arena-bridge] Error leaving room on close for ${client.id}:`, ex);
    }
    pruneTrackedRooms();
  });
}

// ============================================================================
// Graceful Shutdown
// ============================================================================

export function shutdownArenaBridge() {
  for (const entry of Array.from(activeClients)) {
    try {
      entry.ws.close(1001, 'Server shutting down');
    } catch {
      // ignore
    }
  }
  activeClients.clear();

  for (const room of Array.from(trackedRooms.values())) {
    try {
      room.close();
    } catch {
      // ignore
    }
  }
  trackedRooms.clear();
}
