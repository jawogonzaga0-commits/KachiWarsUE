#!/usr/bin/env node
/**
 * Kachi Wars — Self-Hosted Online Server, WebSocket-to-UDP Relay & UE 5.9 Wasm Web Host
 *
 * Zero-dependency Node.js 20+ server providing four services on a single port
 * (simultaneously mounted under configurable BASE_PATH, default /kachiwar, AND legacy root paths):
 *   1. HTTP Online Lobby Registry & Dedicated Room Orchestrator API (/kachiwar/api/rooms* & /api/rooms*)
 *   2. League-of-Legends-Style Matchmaking Queue API (/kachiwar/api/matchmaking/* & /api/matchmaking/*)
 *   3. Built-in RFC-6455 WebSocket-to-UDP Relay (/kachiwar/udp, /udp, /kachiwar/ws-relay, /ws-relay)
 *   4. UE 5.9 Wasm Static Web Host with mandatory COOP/COEP headers (/kachiwar/, /play/, and /)
 */

import http from 'node:http';
import dgram from 'node:dgram';
import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);

// ============================================================================
// Configuration
// ============================================================================

const SERVER_VERSION = '1.2.0';
const PROTOCOL_VERSION = 3;
const WS_GUID = '258EAFA5-E914-47DA-95CA-C5AB0DC85B11';

function normalizeBasePath(raw) {
  if (raw === undefined || raw === null) return '/kachiwar';
  const trimmed = String(raw).trim();
  if (!trimmed || trimmed === '/') return '';
  const collapsed = trimmed.replace(/\/{2,}/g, '/').replace(/\/+$/, '');
  if (!collapsed || collapsed === '/') return '';
  return collapsed.startsWith('/') ? collapsed : '/' + collapsed;
}

const HOST = process.env.HOST || '0.0.0.0';
const PORT = clampInt(process.env.PORT, 8090, 1, 65535);
const BASE_PATH = normalizeBasePath(process.env.BASE_PATH);
const PUBLIC_HOST_ENV = (process.env.PUBLIC_HOST || '').trim();
const PUBLIC_ORIGIN_ENV = (process.env.PUBLIC_ORIGIN || '').trim().replace(/\/+$/, '');

const DEDICATED_SERVER_BIN = (process.env.DEDICATED_SERVER_BIN || '').trim();
const DEDICATED_SERVER_EXTRA_ARGS = splitArgString(process.env.DEDICATED_SERVER_EXTRA_ARGS || '');
const DEDICATED_PORT_MIN = clampInt(process.env.DEDICATED_PORT_MIN, 7777, 1024, 65535);
const DEDICATED_PORT_MAX = clampInt(
  process.env.DEDICATED_PORT_MAX,
  Math.max(DEDICATED_PORT_MIN, 7800),
  DEDICATED_PORT_MIN,
  65535
);

const DEFAULT_DEDICATED_ENDPOINT = (process.env.DEFAULT_DEDICATED_ENDPOINT || '').trim();
const WS_RELAY_TARGET_HOST_ENV = (process.env.WS_RELAY_TARGET_HOST || '').trim();
const WS_RELAY_DEFAULT_HOST = (process.env.WS_RELAY_DEFAULT_HOST || '127.0.0.1').trim();
const WS_RELAY_DEFAULT_PORT = clampInt(
  process.env.WS_RELAY_DEFAULT_PORT,
  DEDICATED_PORT_MIN,
  1024,
  65535
);
const WS_RELAY_IDLE_MS = clampInt(process.env.WS_RELAY_IDLE_MS, 60_000, 5_000, 3_600_000);
const WS_MAX_FRAME_BYTES = clampInt(process.env.WS_MAX_FRAME_BYTES, 1_048_576, 4096, 16_777_216);

const ROOM_STALE_MS = clampInt(process.env.ROOM_STALE_MS, 25_000, 5_000, 300_000);
const DEDICATED_BOOT_GRACE_MS = clampInt(
  process.env.DEDICATED_BOOT_GRACE_MS,
  45_000,
  10_000,
  300_000
);
const MATCHMAKING_AUTO_START_SEC = clampInt(process.env.MATCHMAKING_AUTO_START_SEC, 6, 1, 300);
const MATCHMAKING_STALE_MS = clampInt(process.env.MATCHMAKING_STALE_MS, 90_000, 15_000, 600_000);
const MATCHMAKING_MATCHED_TTL_MS = 45_000;
const MAX_BODY_BYTES = 65_536;

const WASM_DIST_DIR = path.resolve(
  process.env.WASM_DIST_DIR ? process.env.WASM_DIST_DIR : path.join(__dirname, 'wasm-dist')
);

const MAP_SHORT_TO_UE_PATH = new Map([
  ['L_Arena', '/Game/KachiWars/Maps/L_Arena'],
  ['L_Arena_3Lane', '/Game/KachiWars/Maps/L_Arena_3Lane'],
]);

// Build SSRF-safe WebSocket relay allowlist (loopback + PUBLIC_HOST + explicitly configured hosts/ports)
const ALLOWED_RELAY_HOSTS = new Set(['127.0.0.1', 'localhost', '::1']);
const ALLOWED_RELAY_PORTS = new Set();

if (PUBLIC_HOST_ENV) {
  ALLOWED_RELAY_HOSTS.add(PUBLIC_HOST_ENV.toLowerCase());
}
if (WS_RELAY_TARGET_HOST_ENV) {
  ALLOWED_RELAY_HOSTS.add(WS_RELAY_TARGET_HOST_ENV.toLowerCase());
}
for (const envVar of [process.env.ALLOWED_RELAY_HOSTS, process.env.WS_RELAY_ALLOWED_HOSTS]) {
  if (!envVar) continue;
  for (const raw of envVar.split(',')) {
    const h = raw.trim().toLowerCase();
    if (h) ALLOWED_RELAY_HOSTS.add(h);
  }
}
const parsedDefaultDedicated = parseHostPort(DEFAULT_DEDICATED_ENDPOINT, DEDICATED_PORT_MIN);
if (parsedDefaultDedicated) {
  ALLOWED_RELAY_HOSTS.add(parsedDefaultDedicated.host.toLowerCase());
  ALLOWED_RELAY_PORTS.add(parsedDefaultDedicated.port);
}

// ============================================================================
// Runtime State
// ============================================================================

const serverStartMs = Date.now();

/**
 * Map<roomId, InternalRoom>
 * InternalRoom holds public room fields plus private `_proc`, `_spawnedPort`, `_bootGraceUntil`.
 */
const rooms = new Map();

/** Set of currently reserved UDP ports for spawned dedicated server processes */
const reservedPorts = new Set();

/** Set of active WS-to-UDP relay sessions for cleanup and telemetry */
const activeRelays = new Set();

/**
 * Matchmaking queue state:
 * - matchmakingQueue: Map<playerId, QueueEntry>
 * - matchmakingMatches: Map<playerId, MatchedEntry> (kept for 45s so every polling client gets the match)
 * - allocatingBuckets: Set<bucketKey> (prevents duplicate dedicated spawns on concurrent polls)
 */
const matchmakingQueue = new Map();
const matchmakingMatches = new Map();
const allocatingBuckets = new Set();

// ============================================================================
// Utility Helpers
// ============================================================================

function clampInt(raw, fallback, min, max) {
  if (raw === undefined || raw === null || raw === '') return fallback;
  const n = Number.parseInt(String(raw), 10);
  if (!Number.isFinite(n)) return fallback;
  return Math.max(min, Math.min(max, n));
}

function splitArgString(str) {
  if (!str || !str.trim()) return [];
  const args = [];
  const regex = /"([^"]*)"|'([^']*)'|(\S+)/g;
  let match;
  while ((match = regex.exec(str)) !== null) {
    args.push(match[1] ?? match[2] ?? match[3]);
  }
  return args;
}

function parseHostPort(endpoint, defaultPort = 7777) {
  if (!endpoint || typeof endpoint !== 'string') return null;
  let clean = endpoint.trim();
  if (!clean) return null;
  clean = clean.replace(/^[a-z]+:\/\//i, '').split('/')[0];
  if (!clean) return null;

  let host = clean;
  let port = defaultPort;

  if (clean.startsWith('[')) {
    const closing = clean.indexOf(']');
    if (closing === -1) return null;
    host = clean.slice(1, closing);
    const rest = clean.slice(closing + 1);
    if (rest.startsWith(':')) {
      const p = Number.parseInt(rest.slice(1), 10);
      if (!Number.isFinite(p) || p < 1 || p > 65535) return null;
      port = p;
    }
  } else {
    const lastColon = clean.lastIndexOf(':');
    if (lastColon > 0 && clean.indexOf(':') === lastColon) {
      host = clean.slice(0, lastColon);
      const p = Number.parseInt(clean.slice(lastColon + 1), 10);
      if (!Number.isFinite(p) || p < 1 || p > 65535) return null;
      port = p;
    }
  }

  host = host.trim();
  if (!host || /\s/.test(host)) return null;
  return { host, port };
}

function normalizeRemoteIp(req) {
  const xff = req.headers['x-forwarded-for'];
  let ip = '';
  if (typeof xff === 'string' && xff.trim()) {
    ip = xff.split(',')[0].trim();
  } else if (req.socket && req.socket.remoteAddress) {
    ip = req.socket.remoteAddress;
  }
  if (ip.startsWith('::ffff:')) {
    ip = ip.slice(7);
  }
  if (!ip || ip === '::1') {
    ip = '127.0.0.1';
  }
  return ip;
}

function getEffectiveRequestHostHeader(req) {
  const fwdHost = req.headers['x-forwarded-host'];
  if (typeof fwdHost === 'string' && fwdHost.trim()) {
    return fwdHost.split(',')[0].trim();
  }
  if (typeof req.headers.host === 'string' && req.headers.host.trim()) {
    return req.headers.host.trim();
  }
  return `${PUBLIC_HOST_ENV || '127.0.0.1'}:${PORT}`;
}

function getEffectivePublicHost(req) {
  if (PUBLIC_HOST_ENV) return PUBLIC_HOST_ENV;
  if (PUBLIC_ORIGIN_ENV) {
    try {
      return new URL(PUBLIC_ORIGIN_ENV).hostname;
    } catch {
      // fall through
    }
  }
  const parsed = parseHostPort(getEffectiveRequestHostHeader(req), PORT);
  return parsed ? parsed.host : '127.0.0.1';
}

function getEffectiveWsOrigin(req) {
  if (PUBLIC_ORIGIN_ENV) {
    if (PUBLIC_ORIGIN_ENV.startsWith('https://')) {
      return 'wss://' + PUBLIC_ORIGIN_ENV.slice('https://'.length);
    }
    if (PUBLIC_ORIGIN_ENV.startsWith('http://')) {
      return 'ws://' + PUBLIC_ORIGIN_ENV.slice('http://'.length);
    }
    return PUBLIC_ORIGIN_ENV;
  }
  const fwdProto = String(req.headers['x-forwarded-proto'] || '').split(',')[0].trim().toLowerCase();
  const isTls = fwdProto === 'https' || Boolean(req.socket && req.socket.encrypted);
  const scheme = isTls ? 'wss' : 'ws';
  const hostHeader = getEffectiveRequestHostHeader(req);
  return `${scheme}://${hostHeader}`;
}

function isRelayTargetAllowed(host, port) {
  if (!host || !Number.isInteger(port)) return false;
  const lowerHost = host.toLowerCase();
  if (!ALLOWED_RELAY_HOSTS.has(lowerHost)) return false;
  const inRange = port >= DEDICATED_PORT_MIN && port <= DEDICATED_PORT_MAX;
  return inRange || ALLOWED_RELAY_PORTS.has(port);
}

/**
 * Resolve the actual local UDP destination for an already-allowlisted relay target.
 * When a browser client connects to our own PUBLIC_HOST on a dedicated server port,
 * transparently route to 127.0.0.1 (or WS_RELAY_TARGET_HOST in Docker) to avoid
 * cloud/VPS hairpin NAT failures.
 */
function resolveLocalUdpDestination(targetHost, targetPort) {
  const lower = targetHost.toLowerCase();
  if (lower === 'localhost' || targetHost === '::1' || targetHost === '127.0.0.1') {
    return '127.0.0.1';
  }
  const inDedicatedRange =
    (targetPort >= DEDICATED_PORT_MIN && targetPort <= DEDICATED_PORT_MAX) ||
    ALLOWED_RELAY_PORTS.has(targetPort);
  if (PUBLIC_HOST_ENV && lower === PUBLIC_HOST_ENV.toLowerCase() && inDedicatedRange) {
    return WS_RELAY_TARGET_HOST_ENV || '127.0.0.1';
  }
  return targetHost;
}

function computeRelayTargetForEndpoint(connectEndpoint, isLocalDedicated = false) {
  const parsed = parseHostPort(connectEndpoint, DEDICATED_PORT_MIN);
  if (!parsed) return null;

  let targetHost = parsed.host;
  if (WS_RELAY_TARGET_HOST_ENV && isLocalDedicated) {
    targetHost = WS_RELAY_TARGET_HOST_ENV;
  } else if (isLocalDedicated) {
    targetHost = '127.0.0.1';
  } else if (
    PUBLIC_HOST_ENV &&
    parsed.host.toLowerCase() === PUBLIC_HOST_ENV.toLowerCase()
  ) {
    targetHost = WS_RELAY_TARGET_HOST_ENV || '127.0.0.1';
  }

  if (!isRelayTargetAllowed(targetHost, parsed.port)) {
    return null;
  }
  const normalizedHost = targetHost === '::1' || targetHost.toLowerCase() === 'localhost'
    ? '127.0.0.1'
    : targetHost;
  return `${normalizedHost}:${parsed.port}`;
}

function getEffectiveWsBaseUrl(req) {
  if (PUBLIC_ORIGIN_ENV) {
    let wsBase = PUBLIC_ORIGIN_ENV;
    if (wsBase.startsWith('https://')) {
      wsBase = 'wss://' + wsBase.slice('https://'.length);
    } else if (wsBase.startsWith('http://')) {
      wsBase = 'ws://' + wsBase.slice('http://'.length);
    }
    if (BASE_PATH) {
      try {
        const parsed = new URL(PUBLIC_ORIGIN_ENV);
        const existingPath = (parsed.pathname || '/').replace(/\/+$/, '');
        if (!existingPath || existingPath === '/') {
          return `${wsBase}${BASE_PATH}`;
        }
      } catch {
        // non-standard PUBLIC_ORIGIN_ENV; use as-is
      }
    }
    return wsBase;
  }
  const wsOrigin = getEffectiveWsOrigin(req);
  return BASE_PATH ? `${wsOrigin}${BASE_PATH}` : wsOrigin;
}

function buildWsRelayUrl(req, relayTarget) {
  if (!relayTarget) return '';
  const wsBase = getEffectiveWsBaseUrl(req);
  return `${wsBase}/udp?to=${encodeURIComponent(relayTarget)}`;
}

function resolveUeMapPath(mapName) {
  const clean = sanitizeSingleLine(mapName || 'L_Arena', 128);
  if (clean.startsWith('/Game/')) return clean;
  return MAP_SHORT_TO_UE_PATH.get(clean) || `/Game/KachiWars/Maps/${clean}`;
}

function extractShortMapName(mapName) {
  const clean = sanitizeSingleLine(mapName || 'L_Arena', 128);
  if (!clean) return 'L_Arena';
  const lastSlash = clean.lastIndexOf('/');
  const leaf = lastSlash >= 0 ? clean.slice(lastSlash + 1) : clean;
  const dot = leaf.indexOf('.');
  return dot > 0 ? leaf.slice(0, dot) : leaf;
}

function sanitizeSingleLine(value, maxLen = 64) {
  if (typeof value !== 'string') return '';
  return value.replace(/[\r\n\t\0]/g, ' ').trim().slice(0, maxLen);
}

function sanitizeCliToken(value, maxLen = 64) {
  return sanitizeSingleLine(value, maxLen).replace(/["'`$\\;|&<>]/g, '');
}

function sanitizeRoomId(raw) {
  if (typeof raw !== 'string') return '';
  const cleaned = raw.trim().replace(/[^A-Za-z0-9_-]/g, '').slice(0, 64);
  return cleaned;
}

function generateRoomId() {
  return `kw-${crypto.randomBytes(4).toString('hex')}`;
}

function isWasmReady() {
  try {
    return fs.statSync(path.join(WASM_DIST_DIR, 'index.html')).isFile();
  } catch {
    return false;
  }
}

function getDedicatedMode() {
  if (DEDICATED_SERVER_BIN) return 'spawn';
  if (DEFAULT_DEDICATED_ENDPOINT) return 'endpoint';
  return 'none';
}

function isDedicatedCapable() {
  return Boolean(DEDICATED_SERVER_BIN || DEFAULT_DEDICATED_ENDPOINT);
}

function serializeRoom(room, req) {
  const wsRelayUrl = room._relayTarget
    ? buildWsRelayUrl(req, room._relayTarget)
    : (room.wsRelayUrl || '');
  return {
    roomId: room.roomId,
    roomName: room.roomName,
    hostName: room.hostName,
    connectEndpoint: room.connectEndpoint,
    wsRelayUrl,
    mapName: room.mapName,
    teamSize: room.teamSize,
    killLimit: room.killLimit,
    playerCount: room.playerCount,
    maxPlayers: room.maxPlayers,
    phase: room.phase,
    hostClassId: room.hostClassId,
    protocolVersion: room.protocolVersion,
    isDedicated: room.isDedicated,
    fillBots: room.fillBots,
    updatedAt: room.updatedAt,
  };
}

// ============================================================================
// Room Registry & Dedicated Server Process Lifecycle
// ============================================================================

function killChildProcess(proc, roomId) {
  if (!proc || proc.killed || proc.exitCode !== null) return;
  try {
    console.log(`[dedicated] Stopping server process for room ${roomId} (pid=${proc.pid})`);
    proc.kill('SIGTERM');
    const timer = setTimeout(() => {
      if (proc.exitCode === null) {
        try {
          proc.kill('SIGKILL');
        } catch {
          // already dead
        }
      }
    }, 5000);
    timer.unref();
  } catch {
    // ignore
  }
}

function pruneStaleRooms() {
  const now = Date.now();
  for (const [roomId, room] of rooms.entries()) {
    // If a dedicated server was just spawned and is still booting, allow boot grace window
    if (room._bootGraceUntil && now < room._bootGraceUntil) {
      if (room._proc && room._proc.exitCode !== null) {
        rooms.delete(roomId);
        if (room._spawnedPort) reservedPorts.delete(room._spawnedPort);
      }
      continue;
    }

    if (now - room.updatedAt > ROOM_STALE_MS) {
      console.log(`[rooms] Pruning stale room ${roomId} (${room.roomName})`);
      rooms.delete(roomId);
      if (room._spawnedPort) reservedPorts.delete(room._spawnedPort);
      if (room._proc) killChildProcess(room._proc, roomId);
    }
  }
}

function probeUdpPortFree(port) {
  return new Promise((resolve) => {
    const sock = dgram.createSocket('udp4');
    sock.once('error', () => {
      try {
        sock.close();
      } catch {
        // ignore
      }
      resolve(false);
    });
    sock.bind(port, '0.0.0.0', () => {
      sock.close(() => resolve(true));
    });
  });
}

async function allocateDedicatedPort() {
  for (let port = DEDICATED_PORT_MIN; port <= DEDICATED_PORT_MAX; port++) {
    if (reservedPorts.has(port)) continue;
    const free = await probeUdpPortFree(port);
    if (free) {
      reservedPorts.add(port);
      return port;
    }
  }
  return null;
}

function spawnDedicatedServerProcess({
  roomId,
  roomName,
  mapName,
  port,
  teamSize,
  killLimit,
  fillBots,
  connectEndpoint,
}) {
  const mapPath = resolveUeMapPath(mapName);
  const safeRoomName = sanitizeCliToken(roomName, 48) || roomId;

  const args = [
    mapPath,
    '-log',
    `-Port=${port}`,
    '-KWOnline=1',
    '-KWLobby=1',
    `-KWTeamSize=${teamSize}`,
    `-KWKillLimit=${killLimit}`,
    `-KWFillBots=${fillBots ? 1 : 0}`,
    `-KWApiUrl=http://127.0.0.1:${PORT}`,
    `-KWRoomId=${roomId}`,
    `-KWRoomName=${safeRoomName}`,
    `-KWPublicEndpoint=${connectEndpoint}`,
    ...DEDICATED_SERVER_EXTRA_ARGS,
  ];

  console.log(`[dedicated] Spawning room=${roomId} port=${port}: ${DEDICATED_SERVER_BIN} ${args.join(' ')}`);

  const isWinBatch = process.platform === 'win32' && /\.(bat|cmd)$/i.test(DEDICATED_SERVER_BIN);
  const child = isWinBatch
    ? spawn('cmd.exe', ['/d', '/c', DEDICATED_SERVER_BIN, ...args], {
        stdio: ['ignore', 'pipe', 'pipe'],
        windowsHide: true,
      })
    : spawn(DEDICATED_SERVER_BIN, args, {
        stdio: ['ignore', 'pipe', 'pipe'],
        windowsHide: true,
      });

  if (child.stdout) {
    child.stdout.on('data', (chunk) => {
      const text = chunk.toString('utf8').trim();
      if (text && /Error|Fatal|Listening|KWOnline|Lobby/i.test(text)) {
        console.log(`[dedicated:${roomId}:${port}] ${text.slice(0, 300)}`);
      }
    });
  }
  if (child.stderr) {
    child.stderr.on('data', (chunk) => {
      const text = chunk.toString('utf8').trim();
      if (text) {
        console.error(`[dedicated:${roomId}:${port}:err] ${text.slice(0, 300)}`);
      }
    });
  }

  child.on('error', (err) => {
    console.error(`[dedicated:${roomId}:${port}] Spawn error: ${err.message}`);
    reservedPorts.delete(port);
    const existing = rooms.get(roomId);
    if (existing && existing._proc === child) {
      rooms.delete(roomId);
    }
  });

  child.on('exit', (code, signal) => {
    console.log(`[dedicated:${roomId}:${port}] Exited (code=${code}, signal=${signal})`);
    reservedPorts.delete(port);
    const existing = rooms.get(roomId);
    if (existing && existing._proc === child) {
      rooms.delete(roomId);
    }
  });

  return child;
}

// ============================================================================
// Dedicated Room Allocation & League-of-Legends-Style Matchmaking Engine
// ============================================================================

async function createDedicatedRoom({
  req,
  roomName,
  hostName,
  mapName,
  teamSize,
  killLimit,
  maxPlayers,
  fillBots,
  hostClassId,
  protocolVersion,
}) {
  const now = Date.now();
  const safeHostName = sanitizeSingleLine(hostName || 'Dedicated Server', 32) || 'Dedicated Server';
  const safeRoomName =
    sanitizeSingleLine(roomName || `${safeHostName}'s Arena`, 48) || `${safeHostName}'s Arena`;
  const safeMapName = extractShortMapName(mapName || 'L_Arena');
  const safeTeamSize = clampInt(teamSize, 4, 1, 5);
  const safeKillLimit = clampInt(killLimit, 50, 5, 500);
  const safeMaxPlayers = clampInt(maxPlayers, safeTeamSize * 2, 2, 10);
  const safeFillBots = fillBots !== undefined ? Boolean(fillBots) : true;
  const safeHostClassId = sanitizeSingleLine(hostClassId || 'kachi', 32) || 'kachi';
  const safeProtocol = clampInt(protocolVersion, PROTOCOL_VERSION, 1, 999);

  // Mode 1: Spawn headless UE Dedicated Server binary
  if (DEDICATED_SERVER_BIN) {
    const port = await allocateDedicatedPort();
    if (!port) {
      return {
        ok: false,
        statusCode: 503,
        error: `All dedicated server ports (${DEDICATED_PORT_MIN}-${DEDICATED_PORT_MAX}) are currently in use.`,
      };
    }

    const roomId = generateRoomId();
    const publicHost = getEffectivePublicHost(req);
    const connectEndpoint = `${publicHost}:${port}`;
    const relayTarget = computeRelayTargetForEndpoint(connectEndpoint, true);
    const wsRelayUrl = buildWsRelayUrl(req, relayTarget);

    let child;
    try {
      child = spawnDedicatedServerProcess({
        roomId,
        roomName: safeRoomName,
        mapName: safeMapName,
        port,
        teamSize: safeTeamSize,
        killLimit: safeKillLimit,
        fillBots: safeFillBots,
        connectEndpoint,
      });
    } catch (err) {
      reservedPorts.delete(port);
      return {
        ok: false,
        statusCode: 500,
        error: `Failed to launch dedicated server: ${err.message}`,
      };
    }

    const room = {
      roomId,
      roomName: safeRoomName,
      hostName: safeHostName,
      connectEndpoint,
      wsRelayUrl,
      mapName: safeMapName,
      teamSize: safeTeamSize,
      killLimit: safeKillLimit,
      playerCount: 0,
      maxPlayers: safeMaxPlayers,
      phase: 'LOBBY',
      hostClassId: safeHostClassId,
      protocolVersion: safeProtocol,
      isDedicated: true,
      fillBots: safeFillBots,
      updatedAt: now,
      _proc: child,
      _spawnedPort: port,
      _bootGraceUntil: now + DEDICATED_BOOT_GRACE_MS,
      _relayTarget: relayTarget,
    };
    rooms.set(roomId, room);
    return { ok: true, room };
  }

  // Mode 2: Pre-running Default Dedicated Endpoint
  if (DEFAULT_DEDICATED_ENDPOINT) {
    let existingRoom = null;
    for (const r of rooms.values()) {
      if (r.isDedicated && r.connectEndpoint === DEFAULT_DEDICATED_ENDPOINT) {
        existingRoom = r;
        break;
      }
    }

    const roomId = existingRoom ? existingRoom.roomId : generateRoomId();
    const relayTarget = computeRelayTargetForEndpoint(DEFAULT_DEDICATED_ENDPOINT, false);
    const wsRelayUrl = buildWsRelayUrl(req, relayTarget);

    const room = {
      roomId,
      roomName: safeRoomName,
      hostName: safeHostName,
      connectEndpoint: DEFAULT_DEDICATED_ENDPOINT,
      wsRelayUrl,
      mapName: safeMapName,
      teamSize: safeTeamSize,
      killLimit: safeKillLimit,
      playerCount: existingRoom ? existingRoom.playerCount : 0,
      maxPlayers: safeMaxPlayers,
      phase: existingRoom ? existingRoom.phase : 'LOBBY',
      hostClassId: safeHostClassId,
      protocolVersion: safeProtocol,
      isDedicated: true,
      fillBots: safeFillBots,
      updatedAt: now,
      _proc: null,
      _spawnedPort: null,
      _bootGraceUntil: 0,
      _relayTarget: relayTarget,
    };
    rooms.set(roomId, room);
    return { ok: true, room };
  }

  return {
    ok: false,
    statusCode: 503,
    error: 'Server is not configured for Dedicated Server hosting.',
  };
}

function getBucketPlayers(bucketKey) {
  const list = [];
  for (const entry of matchmakingQueue.values()) {
    if (entry.bucketKey === bucketKey) {
      list.push(entry);
    }
  }
  list.sort((a, b) => a.joinedAt - b.joinedAt);
  return list;
}

function findCompatibleLobbyRoom({ mapName, teamSize }) {
  const cleanMap = extractShortMapName(mapName || 'L_Arena');
  const candidates = [];
  for (const room of rooms.values()) {
    if (String(room.phase || '').toUpperCase() !== 'LOBBY') continue;
    if (room.mapName !== cleanMap) continue;
    if (room.teamSize !== teamSize) continue;
    if (room.playerCount >= room.maxPlayers) continue;
    candidates.push(room);
  }
  if (candidates.length === 0) return null;
  candidates.sort((a, b) => {
    if (a.isDedicated !== b.isDedicated) return a.isDedicated ? -1 : 1;
    if (a.playerCount !== b.playerCount) return b.playerCount - a.playerCount;
    return b.updatedAt - a.updatedAt;
  });
  return candidates[0];
}

function assignMatchedPlayers(entries, room, message) {
  if (!entries || entries.length === 0 || !room) return 0;
  const now = Date.now();
  const matchedCount = entries.length;
  for (const entry of entries) {
    matchmakingQueue.delete(entry.playerId);
    const elapsedSec = Math.max(0, Math.round(((now - entry.joinedAt) / 1000) * 10) / 10);
    matchmakingMatches.set(entry.playerId, {
      playerId: entry.playerId,
      roomId: room.roomId,
      roomSnapshot: room,
      queueCount: Math.max(matchedCount, Math.min(room.maxPlayers, room.playerCount + matchedCount)),
      targetPlayers: entry.targetPlayers,
      elapsedSec,
      message,
      matchedAt: now,
      expiresAt: now + MATCHMAKING_MATCHED_TTL_MS,
    });
  }
  console.log(
    `[matchmaking] Matched ${matchedCount} player(s) -> room=${room.roomId} (${room.roomName}, ${room.connectEndpoint})`
  );
  return matchedCount;
}

function matchQueuedPlayersToRoom(room, excludePlayerId = '') {
  if (excludePlayerId) {
    matchmakingQueue.delete(excludePlayerId);
  }
  if (!room) return 0;
  if (String(room.phase || '').toUpperCase() !== 'LOBBY') return 0;
  const freeSlots = Math.max(0, room.maxPlayers - room.playerCount);
  if (freeSlots <= 0) return 0;

  const compatible = [];
  for (const entry of matchmakingQueue.values()) {
    if (entry.mapName === room.mapName && entry.teamSize === room.teamSize) {
      compatible.push(entry);
    }
  }
  if (compatible.length === 0) return 0;

  compatible.sort((a, b) => a.joinedAt - b.joinedAt);
  const picked = compatible.slice(0, freeSlots);
  return assignMatchedPlayers(picked, room, 'Match found! Joining open match lobby...');
}

async function evaluateMatchmakingBucket(bucketKey, req) {
  const bucket = getBucketPlayers(bucketKey);
  if (bucket.length === 0) return null;

  const leader = bucket[0];
  const openRoom = findCompatibleLobbyRoom({
    mapName: leader.mapName,
    teamSize: leader.teamSize,
  });
  if (openRoom) {
    const freeSlots = Math.max(1, openRoom.maxPlayers - openRoom.playerCount);
    const picked = bucket.slice(0, freeSlots);
    assignMatchedPlayers(picked, openRoom, 'Joined open match lobby!');
    return { room: openRoom, matchedCount: picked.length };
  }

  if (!isDedicatedCapable() || allocatingBuckets.has(bucketKey)) {
    return null;
  }

  const targetPlayers = Math.min(2, leader.teamSize * 2);
  const oldestElapsedSec = (Date.now() - leader.joinedAt) / 1000;
  const hasEnoughPlayers = bucket.length >= targetPlayers;
  const autoStartReady =
    bucket.some((e) => e.fillBots !== false) && oldestElapsedSec >= MATCHMAKING_AUTO_START_SEC;

  if (!hasEnoughPlayers && !autoStartReady) {
    return null;
  }

  allocatingBuckets.add(bucketKey);
  try {
    const alloc = await createDedicatedRoom({
      req: req || { headers: {} },
      roomName: `Quick Match ${leader.teamSize}v${leader.teamSize}`,
      hostName: 'Matchmaker',
      mapName: leader.mapName,
      teamSize: leader.teamSize,
      killLimit: leader.killLimit,
      maxPlayers: leader.teamSize * 2,
      fillBots: bucket.some((e) => e.fillBots !== false),
      hostClassId: leader.classId,
      protocolVersion: PROTOCOL_VERSION,
    });
    if (!alloc.ok) {
      console.warn(`[matchmaking] Dedicated allocation failed for ${bucketKey}: ${alloc.error}`);
      return null;
    }

    const freshBucket = getBucketPlayers(bucketKey);
    const picked = freshBucket.slice(0, alloc.room.maxPlayers);
    const msg = hasEnoughPlayers
      ? 'Match found! Dedicated arena ready.'
      : 'Match found! Starting Dedicated Arena with AI bots.';
    assignMatchedPlayers(picked, alloc.room, msg);
    return { room: alloc.room, matchedCount: picked.length };
  } finally {
    allocatingBuckets.delete(bucketKey);
  }
}

function pruneMatchmaking() {
  const now = Date.now();
  for (const [playerId, match] of matchmakingMatches.entries()) {
    if (now >= match.expiresAt) {
      matchmakingMatches.delete(playerId);
    }
  }
  for (const [playerId, entry] of matchmakingQueue.entries()) {
    if (now - entry.lastSeenAt > MATCHMAKING_STALE_MS) {
      matchmakingQueue.delete(playerId);
    }
  }
}

function formatQueuedMessage(entry, queueCount, elapsedSec) {
  if (!isDedicatedCapable()) {
    return 'Waiting for an open lobby or Dedicated Server...';
  }
  if (entry.fillBots !== false) {
    const remaining = Math.max(0, Math.ceil(MATCHMAKING_AUTO_START_SEC - elapsedSec));
    if (remaining > 0) {
      return `Searching for players (${queueCount}/${entry.targetPlayers}) — auto-starting in ${remaining}s...`;
    }
    return `Allocating Dedicated Arena (${queueCount}/${entry.targetPlayers})...`;
  }
  return `Searching for players (${queueCount}/${entry.targetPlayers})...`;
}

// Periodic background stale-room & matchmaking sweep
const pruneInterval = setInterval(() => {
  pruneStaleRooms();
  pruneMatchmaking();
  if (isDedicatedCapable() && matchmakingQueue.size > 0) {
    const bucketKeys = new Set();
    for (const entry of matchmakingQueue.values()) {
      bucketKeys.add(entry.bucketKey);
    }
    for (const key of bucketKeys) {
      evaluateMatchmakingBucket(key, { headers: {} }).catch((err) => {
        console.error(`[matchmaking] Background bucket sweep error (${key}):`, err);
      });
    }
  }
}, 5_000);
pruneInterval.unref();

// ============================================================================
// HTTP Helpers
// ============================================================================

function getBaseCorsHeaders() {
  return {
    'Access-Control-Allow-Origin': '*',
    'Access-Control-Allow-Methods': 'GET, POST, PUT, DELETE, OPTIONS',
    'Access-Control-Allow-Headers': 'Content-Type, Authorization, X-Requested-With',
    'Access-Control-Max-Age': '86400',
    'Cross-Origin-Resource-Policy': 'cross-origin',
  };
}

function getCrossOriginIsolationHeaders() {
  return {
    'Cross-Origin-Opener-Policy': 'same-origin',
    'Cross-Origin-Embedder-Policy': 'require-corp',
    'Cross-Origin-Resource-Policy': 'cross-origin',
  };
}

function sendJson(res, statusCode, payload, extraHeaders = {}) {
  const body = Buffer.from(JSON.stringify(payload), 'utf8');
  res.writeHead(statusCode, {
    ...getBaseCorsHeaders(),
    'Content-Type': 'application/json; charset=utf-8',
    'Content-Length': String(body.length),
    'Cache-Control': 'no-store',
    ...extraHeaders,
  });
  res.end(body);
}

function readJsonBody(req) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    let total = 0;
    req.on('data', (chunk) => {
      total += chunk.length;
      if (total > MAX_BODY_BYTES) {
        const err = new Error('Request payload too large');
        err.statusCode = 413;
        reject(err);
        req.destroy();
        return;
      }
      chunks.push(chunk);
    });
    req.on('end', () => {
      if (chunks.length === 0) {
        resolve({});
        return;
      }
      const raw = Buffer.concat(chunks).toString('utf8').trim();
      if (!raw) {
        resolve({});
        return;
      }
      try {
        const parsed = JSON.parse(raw);
        if (!parsed || typeof parsed !== 'object' || Array.isArray(parsed)) {
          const err = new Error('JSON body must be an object');
          err.statusCode = 400;
          reject(err);
          return;
        }
        resolve(parsed);
      } catch {
        const err = new Error('Invalid JSON payload');
        err.statusCode = 400;
        reject(err);
      }
    });
    req.on('error', (err) => reject(err));
  });
}

// ============================================================================
// API Route Handlers (/api/*)
// ============================================================================

async function handleApiRequest(req, res, urlObj) {
  const { pathname } = urlObj;
  const method = (req.method || 'GET').toUpperCase();

  if (method === 'OPTIONS') {
    res.writeHead(204, getBaseCorsHeaders());
    res.end();
    return;
  }

  // GET /api/health
  if ((method === 'GET' || method === 'HEAD') && pathname === '/api/health') {
    pruneStaleRooms();
    pruneMatchmaking();
    const payload = {
      ok: true,
      serverTime: Date.now(),
      uptimeSec: Math.floor((Date.now() - serverStartMs) / 1000),
      version: SERVER_VERSION,
      basePath: BASE_PATH,
      rooms: rooms.size,
      matchmakingQueued: matchmakingQueue.size,
      matchmakingAutoStartSec: MATCHMAKING_AUTO_START_SEC,
      dedicatedCapable: isDedicatedCapable(),
      dedicatedMode: getDedicatedMode(),
      wasmReady: isWasmReady(),
      wsRelayPath: BASE_PATH ? `${BASE_PATH}/udp` : '/udp',
      wsRelayPaths: BASE_PATH
        ? [`${BASE_PATH}/udp`, `${BASE_PATH}/ws-relay`, '/udp', '/ws-relay']
        : ['/udp', '/ws-relay'],
      activeWsRelays: activeRelays.size,
      publicHost: getEffectivePublicHost(req),
      protocolVersion: PROTOCOL_VERSION,
    };
    if (method === 'HEAD') {
      res.writeHead(200, {
        ...getBaseCorsHeaders(),
        'Content-Type': 'application/json; charset=utf-8',
        'Cache-Control': 'no-store',
      });
      res.end();
      return;
    }
    sendJson(res, 200, payload);
    return;
  }

  // POST /api/matchmaking/join
  if (method === 'POST' && pathname === '/api/matchmaking/join') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    pruneStaleRooms();
    pruneMatchmaking();

    const playerId =
      sanitizeSingleLine(body.playerId || '', 64) || `p-${crypto.randomBytes(4).toString('hex')}`;
    const playerName = sanitizeSingleLine(body.playerName || 'Player', 32) || 'Player';
    const classId = sanitizeSingleLine(body.classId || 'kachi', 32) || 'kachi';
    const teamSize = clampInt(body.teamSize, 4, 1, 5);
    const killLimit = clampInt(body.killLimit, 50, 5, 500);
    const fillBots = body.fillBots !== false;
    const mapName = extractShortMapName(body.mapName || 'L_Arena');
    const targetPlayers = Math.min(2, teamSize * 2);
    const bucketKey = `${mapName}:${teamSize}:${killLimit}`;

    // Clear any stale prior queue/match entry for this player before joining anew
    matchmakingQueue.delete(playerId);
    matchmakingMatches.delete(playerId);

    // 1. Immediately join an existing open compatible LOBBY room if one exists
    const openRoom = findCompatibleLobbyRoom({ mapName, teamSize });
    if (openRoom) {
      const queueCount = Math.min(openRoom.maxPlayers, Math.max(1, openRoom.playerCount + 1));
      sendJson(res, 200, {
        ok: true,
        status: 'matched',
        queueCount,
        targetPlayers,
        elapsedSec: 0,
        message: 'Joined open match lobby!',
        room: serializeRoom(openRoom, req),
      });
      return;
    }

    // 2. Otherwise enqueue player into their matchmaking bucket
    const now = Date.now();
    const entry = {
      playerId,
      playerName,
      classId,
      mapName,
      teamSize,
      killLimit,
      fillBots,
      bucketKey,
      targetPlayers,
      joinedAt: now,
      lastSeenAt: now,
    };
    matchmakingQueue.set(playerId, entry);

    // 3. Evaluate immediately (e.g., if bucket reached targetPlayers and server is dedicated-capable)
    await evaluateMatchmakingBucket(bucketKey, req);

    const matched = matchmakingMatches.get(playerId);
    if (matched) {
      const liveRoom = rooms.get(matched.roomId) || matched.roomSnapshot;
      sendJson(res, 200, {
        ok: true,
        status: 'matched',
        queueCount: matched.queueCount,
        targetPlayers: matched.targetPlayers,
        elapsedSec: matched.elapsedSec,
        message: matched.message,
        room: serializeRoom(liveRoom, req),
      });
      return;
    }

    const bucketCount = getBucketPlayers(bucketKey).length;
    sendJson(res, 200, {
      ok: true,
      status: 'queued',
      queueCount: bucketCount,
      targetPlayers,
      elapsedSec: 0,
      message: formatQueuedMessage(entry, bucketCount, 0),
      room: null,
    });
    return;
  }

  // GET /api/matchmaking/status?playerId=<id>
  if (method === 'GET' && pathname === '/api/matchmaking/status') {
    pruneStaleRooms();
    pruneMatchmaking();

    const playerId = sanitizeSingleLine(urlObj.searchParams.get('playerId') || '', 64);
    if (!playerId) {
      sendJson(res, 400, { ok: false, error: 'Missing playerId query parameter' });
      return;
    }

    const matched = matchmakingMatches.get(playerId);
    if (matched) {
      const liveRoom = rooms.get(matched.roomId) || matched.roomSnapshot;
      sendJson(res, 200, {
        ok: true,
        status: 'matched',
        queueCount: matched.queueCount,
        targetPlayers: matched.targetPlayers,
        elapsedSec: matched.elapsedSec,
        message: matched.message,
        room: serializeRoom(liveRoom, req),
      });
      return;
    }

    const entry = matchmakingQueue.get(playerId);
    if (entry) {
      entry.lastSeenAt = Date.now();
      await evaluateMatchmakingBucket(entry.bucketKey, req);

      const nowMatched = matchmakingMatches.get(playerId);
      if (nowMatched) {
        const liveRoom = rooms.get(nowMatched.roomId) || nowMatched.roomSnapshot;
        sendJson(res, 200, {
          ok: true,
          status: 'matched',
          queueCount: nowMatched.queueCount,
          targetPlayers: nowMatched.targetPlayers,
          elapsedSec: nowMatched.elapsedSec,
          message: nowMatched.message,
          room: serializeRoom(liveRoom, req),
        });
        return;
      }

      const elapsedSec = Math.max(0, Math.round(((Date.now() - entry.joinedAt) / 1000) * 10) / 10);
      const bucketCount = getBucketPlayers(entry.bucketKey).length;
      sendJson(res, 200, {
        ok: true,
        status: 'queued',
        queueCount: bucketCount,
        targetPlayers: entry.targetPlayers,
        elapsedSec,
        message: formatQueuedMessage(entry, bucketCount, elapsedSec),
        room: null,
      });
      return;
    }

    sendJson(res, 200, {
      ok: true,
      status: 'idle',
      queueCount: 0,
      targetPlayers: 0,
      elapsedSec: 0,
      message: 'Not in matchmaking queue.',
      room: null,
    });
    return;
  }

  // POST /api/matchmaking/leave
  if (method === 'POST' && pathname === '/api/matchmaking/leave') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    const playerId = sanitizeSingleLine(
      body.playerId || urlObj.searchParams.get('playerId') || '',
      64
    );
    const removedQueue = playerId ? matchmakingQueue.delete(playerId) : false;
    const removedMatch = playerId ? matchmakingMatches.delete(playerId) : false;

    sendJson(res, 200, {
      ok: true,
      removed: Boolean(removedQueue || removedMatch),
    });
    return;
  }

  // GET /api/rooms
  if (method === 'GET' && pathname === '/api/rooms') {
    pruneStaleRooms();
    const list = [];
    for (const room of rooms.values()) {
      list.push(serializeRoom(room, req));
    }
    // Sort: LOBBY first, then newest updatedAt
    list.sort((a, b) => {
      const aLobby = a.phase === 'LOBBY' ? 0 : 1;
      const bLobby = b.phase === 'LOBBY' ? 0 : 1;
      if (aLobby !== bLobby) return aLobby - bLobby;
      return b.updatedAt - a.updatedAt;
    });
    sendJson(res, 200, {
      ok: true,
      serverTime: Date.now(),
      rooms: list,
    });
    return;
  }

  // POST /api/rooms or POST /api/rooms/create
  if (method === 'POST' && (pathname === '/api/rooms' || pathname === '/api/rooms/create')) {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    pruneStaleRooms();
    pruneMatchmaking();

    const hostName = sanitizeSingleLine(body.hostName || 'Player', 32) || 'Player';
    const roomName =
      sanitizeSingleLine(body.roomName || `${hostName}'s Arena`, 48) || `${hostName}'s Arena`;
    const mapName = extractShortMapName(body.mapName || 'L_Arena');
    const teamSize = clampInt(body.teamSize, 4, 1, 5);
    const killLimit = clampInt(body.killLimit, 50, 5, 500);
    const maxPlayers = clampInt(body.maxPlayers, teamSize * 2, 2, 10);
    const fillBots = body.fillBots !== undefined ? Boolean(body.fillBots) : true;
    const hostClassId = sanitizeSingleLine(body.classId || body.hostClassId || 'kachi', 32) || 'kachi';
    const protocolVersion = clampInt(body.protocolVersion, PROTOCOL_VERSION, 1, 999);
    const hostPlayerId = sanitizeSingleLine(body.playerId || '', 64);
    const now = Date.now();

    // Mode 1 (DEDICATED_SERVER_BIN) or Mode 2 (DEFAULT_DEDICATED_ENDPOINT)
    if (isDedicatedCapable()) {
      const alloc = await createDedicatedRoom({
        req,
        roomName,
        hostName,
        mapName,
        teamSize,
        killLimit,
        maxPlayers,
        fillBots,
        hostClassId,
        protocolVersion,
      });
      if (!alloc.ok) {
        sendJson(res, alloc.statusCode || 503, { ok: false, error: alloc.error });
        return;
      }

      const room = alloc.room;
      matchQueuedPlayersToRoom(room, hostPlayerId);

      sendJson(res, 201, {
        ok: true,
        mode: 'dedicated',
        roomId: room.roomId,
        connectEndpoint: room.connectEndpoint,
        wsRelayUrl: serializeRoom(room, req).wsRelayUrl,
        room: serializeRoom(room, req),
      });
      return;
    }

    // Mode 3: Lobby Registry / Listen Host Fallback
    const roomId = sanitizeRoomId(body.roomId) || generateRoomId();
    const clientPort = clampInt(body.port, DEDICATED_PORT_MIN, 1, 65535);
    const parsedClientEndpoint = parseHostPort(body.connectEndpoint, clientPort);
    const connectEndpoint = parsedClientEndpoint
      ? `${parsedClientEndpoint.host}:${parsedClientEndpoint.port}`
      : `${normalizeRemoteIp(req)}:${clientPort}`;
    const relayTarget = computeRelayTargetForEndpoint(connectEndpoint, false);
    const wsRelayUrl = buildWsRelayUrl(req, relayTarget);

    const room = {
      roomId,
      roomName,
      hostName,
      connectEndpoint,
      wsRelayUrl,
      mapName,
      teamSize,
      killLimit,
      playerCount: clampInt(body.playerCount, 1, 0, maxPlayers),
      maxPlayers,
      phase: sanitizeSingleLine(body.phase || 'LOBBY', 24) || 'LOBBY',
      hostClassId,
      protocolVersion,
      isDedicated: false,
      fillBots,
      updatedAt: now,
      _proc: null,
      _spawnedPort: null,
      _bootGraceUntil: 0,
      _relayTarget: relayTarget,
    };
    rooms.set(roomId, room);
    matchQueuedPlayersToRoom(room, hostPlayerId);

    sendJson(res, 201, {
      ok: true,
      mode: 'listen',
      roomId,
      connectEndpoint,
      wsRelayUrl,
      room: serializeRoom(room, req),
    });
    return;
  }

  // POST /api/rooms/register (self-registration for manually launched UE Dedicated Servers)
  if (method === 'POST' && pathname === '/api/rooms/register') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    pruneStaleRooms();

    const roomId = sanitizeRoomId(body.roomId) || generateRoomId();
    const existing = rooms.get(roomId);
    const now = Date.now();
    const teamSize = clampInt(body.teamSize, existing ? existing.teamSize : 4, 1, 5);
    const killLimit = clampInt(body.killLimit, existing ? existing.killLimit : 50, 5, 500);
    const maxPlayers = clampInt(body.maxPlayers, teamSize * 2, 2, 10);
    const serverPort = clampInt(body.port, DEDICATED_PORT_MIN, 1, 65535);
    const parsedEndpoint = parseHostPort(body.connectEndpoint, serverPort);
    const connectEndpoint = parsedEndpoint
      ? `${parsedEndpoint.host}:${parsedEndpoint.port}`
      : existing
        ? existing.connectEndpoint
        : `${getEffectivePublicHost(req)}:${serverPort}`;

    const isDedicated = body.isDedicated !== undefined ? Boolean(body.isDedicated) : true;
    const isLocalHost =
      normalizeRemoteIp(req) === '127.0.0.1' ||
      (parsedEndpoint && parsedEndpoint.host.toLowerCase() === getEffectivePublicHost(req).toLowerCase());
    const relayTarget = computeRelayTargetForEndpoint(connectEndpoint, isDedicated && isLocalHost);
    const wsRelayUrl = buildWsRelayUrl(req, relayTarget);

    const room = {
      roomId,
      roomName:
        sanitizeSingleLine(body.roomName || (existing && existing.roomName) || 'Kachi Wars Dedicated', 48) ||
        'Kachi Wars Dedicated',
      hostName:
        sanitizeSingleLine(body.hostName || (existing && existing.hostName) || 'Dedicated Server', 32) ||
        'Dedicated Server',
      connectEndpoint,
      wsRelayUrl,
      mapName: extractShortMapName(body.mapName || (existing && existing.mapName) || 'L_Arena'),
      teamSize,
      killLimit,
      playerCount: clampInt(body.playerCount, existing ? existing.playerCount : 0, 0, maxPlayers),
      maxPlayers,
      phase: sanitizeSingleLine(body.phase || (existing && existing.phase) || 'LOBBY', 24) || 'LOBBY',
      hostClassId:
        sanitizeSingleLine(
          body.hostClassId || body.classId || (existing && existing.hostClassId) || 'kachi',
          32
        ) || 'kachi',
      protocolVersion: clampInt(body.protocolVersion, PROTOCOL_VERSION, 1, 999),
      isDedicated,
      fillBots: body.fillBots !== undefined ? Boolean(body.fillBots) : (existing ? existing.fillBots : true),
      updatedAt: now,
      _proc: existing ? existing._proc : null,
      _spawnedPort: existing ? existing._spawnedPort : null,
      _bootGraceUntil: 0,
      _relayTarget: relayTarget,
    };

    rooms.set(roomId, room);
    pruneMatchmaking();
    matchQueuedPlayersToRoom(room);
    sendJson(res, 200, {
      ok: true,
      roomId,
      connectEndpoint,
      wsRelayUrl,
      room: serializeRoom(room, req),
    });
    return;
  }

  // PUT /api/rooms/:id/heartbeat
  const heartbeatMatch = pathname.match(/^\/api\/rooms\/([^/]+)\/heartbeat$/);
  if (method === 'PUT' && heartbeatMatch) {
    const roomId = sanitizeRoomId(decodeURIComponent(heartbeatMatch[1]));
    if (!roomId) {
      sendJson(res, 400, { ok: false, error: 'Invalid roomId' });
      return;
    }

    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    let room = rooms.get(roomId);
    const now = Date.now();

    if (!room) {
      // Allow seamless self-healing re-registration if heartbeat carries endpoint/roomName
      if (body.connectEndpoint || body.roomName) {
        const teamSize = clampInt(body.teamSize, 4, 1, 5);
        const maxPlayers = clampInt(body.maxPlayers, teamSize * 2, 2, 10);
        const parsedEp = parseHostPort(body.connectEndpoint, DEDICATED_PORT_MIN);
        const connectEndpoint = parsedEp
          ? `${parsedEp.host}:${parsedEp.port}`
          : `${normalizeRemoteIp(req)}:${DEDICATED_PORT_MIN}`;
        const isDedicated = body.isDedicated !== undefined ? Boolean(body.isDedicated) : true;
        const isLocal = normalizeRemoteIp(req) === '127.0.0.1';
        const relayTarget = computeRelayTargetForEndpoint(connectEndpoint, isDedicated && isLocal);

        room = {
          roomId,
          roomName: sanitizeSingleLine(body.roomName || 'Kachi Wars Arena', 48) || 'Kachi Wars Arena',
          hostName: sanitizeSingleLine(body.hostName || 'Server', 32) || 'Server',
          connectEndpoint,
          wsRelayUrl: buildWsRelayUrl(req, relayTarget),
          mapName: extractShortMapName(body.mapName || 'L_Arena'),
          teamSize,
          killLimit: clampInt(body.killLimit, 50, 5, 500),
          playerCount: clampInt(body.playerCount, 0, 0, maxPlayers),
          maxPlayers,
          phase: sanitizeSingleLine(body.phase || 'LOBBY', 24) || 'LOBBY',
          hostClassId: sanitizeSingleLine(body.hostClassId || body.classId || 'kachi', 32) || 'kachi',
          protocolVersion: clampInt(body.protocolVersion, PROTOCOL_VERSION, 1, 999),
          isDedicated,
          fillBots: body.fillBots !== undefined ? Boolean(body.fillBots) : true,
          updatedAt: now,
          _proc: null,
          _spawnedPort: null,
          _bootGraceUntil: 0,
          _relayTarget: relayTarget,
        };
        rooms.set(roomId, room);
      } else {
        sendJson(res, 404, { ok: false, error: 'Room not found' });
        return;
      }
    } else {
      if (body.teamSize !== undefined && Number(body.teamSize) > 0) {
        room.teamSize = clampInt(body.teamSize, room.teamSize, 1, 5);
      }
      if (body.maxPlayers !== undefined && Number(body.maxPlayers) > 0) {
        room.maxPlayers = clampInt(body.maxPlayers, room.teamSize * 2, 2, 10);
      } else if (body.teamSize !== undefined && Number(body.teamSize) > 0) {
        room.maxPlayers = room.teamSize * 2;
      }
      if (body.playerCount !== undefined) {
        room.playerCount = clampInt(body.playerCount, room.playerCount, 0, room.maxPlayers);
      }
      if (body.killLimit !== undefined && Number(body.killLimit) > 0) {
        room.killLimit = clampInt(body.killLimit, room.killLimit, 5, 500);
      }
      if (typeof body.phase === 'string' && body.phase.trim()) {
        room.phase = sanitizeSingleLine(body.phase, 24);
      }
      if (typeof body.mapName === 'string' && body.mapName.trim()) {
        room.mapName = extractShortMapName(body.mapName);
      }
      if (typeof body.roomName === 'string' && body.roomName.trim()) {
        room.roomName = sanitizeSingleLine(body.roomName, 48);
      }
      if (body.fillBots !== undefined) {
        room.fillBots = Boolean(body.fillBots);
      }
      if (typeof body.hostClassId === 'string' && body.hostClassId.trim()) {
        room.hostClassId = sanitizeSingleLine(body.hostClassId, 32);
      }
      room._bootGraceUntil = 0;
      room.updatedAt = now;
    }

    pruneMatchmaking();
    matchQueuedPlayersToRoom(room);

    sendJson(res, 200, {
      ok: true,
      roomId,
      updatedAt: room.updatedAt,
      room: serializeRoom(room, req),
    });
    return;
  }

  // DELETE /api/rooms/:id
  const deleteMatch = pathname.match(/^\/api\/rooms\/([^/]+)$/);
  if (method === 'DELETE' && deleteMatch) {
    const roomId = sanitizeRoomId(decodeURIComponent(deleteMatch[1]));
    if (!roomId) {
      sendJson(res, 400, { ok: false, error: 'Invalid roomId' });
      return;
    }

    const room = rooms.get(roomId);
    if (!room) {
      sendJson(res, 404, { ok: false, removed: false, error: 'Room not found', roomId });
      return;
    }

    rooms.delete(roomId);
    if (room._spawnedPort) reservedPorts.delete(room._spawnedPort);
    if (room._proc) killChildProcess(room._proc, roomId);

    sendJson(res, 200, { ok: true, removed: true, roomId });
    return;
  }

  sendJson(res, 404, { ok: false, error: `Unknown API route: ${method} ${pathname}` });
}

// ============================================================================
// RFC-6455 WebSocket-to-UDP Relay (/udp?to=<ip>:<port> & /ws-relay?target=<ip>:<port>)
// ============================================================================

function encodeWsFrame(opcode, payloadBuffer) {
  const payload = Buffer.isBuffer(payloadBuffer)
    ? payloadBuffer
    : Buffer.from(payloadBuffer || '');
  const len = payload.length;
  let header;

  if (len < 126) {
    header = Buffer.allocUnsafe(2);
    header[0] = 0x80 | (opcode & 0x0f);
    header[1] = len;
  } else if (len <= 0xffff) {
    header = Buffer.allocUnsafe(4);
    header[0] = 0x80 | (opcode & 0x0f);
    header[1] = 126;
    header.writeUInt16BE(len, 2);
  } else {
    header = Buffer.allocUnsafe(10);
    header[0] = 0x80 | (opcode & 0x0f);
    header[1] = 127;
    header.writeBigUInt64BE(BigInt(len), 2);
  }

  return len === 0 ? header : Buffer.concat([header, payload]);
}

function buildCloseFrame(code = 1000, reason = '') {
  const reasonBuf = Buffer.from(reason, 'utf8').subarray(0, 123);
  const body = Buffer.allocUnsafe(2 + reasonBuf.length);
  body.writeUInt16BE(code, 0);
  if (reasonBuf.length > 0) {
    reasonBuf.copy(body, 2);
  }
  return encodeWsFrame(0x8, body);
}

function rejectUpgrade(socket, statusLine, message) {
  try {
    socket.write(
      `HTTP/1.1 ${statusLine}\r\n` +
        'Content-Type: text/plain; charset=utf-8\r\n' +
        'Connection: close\r\n' +
        `Content-Length: ${Buffer.byteLength(message)}\r\n` +
        '\r\n' +
        message
    );
  } catch {
    // ignore
  }
  socket.destroy();
}

function handleWsRelayUpgrade(req, socket, head) {
  let urlObj;
  try {
    urlObj = new URL(req.url || '/', `http://${req.headers.host || 'localhost'}`);
  } catch {
    rejectUpgrade(socket, '400 Bad Request', 'Malformed URL');
    return;
  }

  // Support both subpath-mounted (/kachiwar/udp, /kachiwar/ws-relay) and root (/udp, /ws-relay)
  const normWsPath = (urlObj.pathname || '/').replace(/\/{2,}/g, '/');
  const effectiveWsPath =
    BASE_PATH && normWsPath.startsWith(BASE_PATH + '/')
      ? normWsPath.slice(BASE_PATH.length)
      : normWsPath;

  const isNativeUdpPath = effectiveWsPath === '/udp' || effectiveWsPath === '/udp/';
  const isLegacyRelayPath = effectiveWsPath === '/ws-relay' || effectiveWsPath === '/ws-relay/';
  if (!isNativeUdpPath && !isLegacyRelayPath) {
    const supported = BASE_PATH
      ? `${BASE_PATH}/udp, ${BASE_PATH}/ws-relay, /udp, /ws-relay`
      : '/udp, /ws-relay';
    rejectUpgrade(socket, '404 Not Found', `WebSocket endpoints are: ${supported}`);
    return;
  }

  const upgradeHeader = String(req.headers.upgrade || '').toLowerCase();
  const wsKey = req.headers['sec-websocket-key'];
  if (upgradeHeader !== 'websocket' || typeof wsKey !== 'string' || !wsKey.trim()) {
    rejectUpgrade(socket, '400 Bad Request', 'Invalid WebSocket upgrade headers');
    return;
  }

  // Determine UDP relay target with strict SSRF allowlist.
  // - UE 5.9 Wasm SocketSubsystemWasm.cpp uses /udp?to=<ipv4>:<port>
  // - Legacy/custom clients use /ws-relay?target=<ip>:<port> or ?host=<ip>&port=<port>
  let targetHost = WS_RELAY_DEFAULT_HOST;
  let targetPort = WS_RELAY_DEFAULT_PORT;

  const toParam = urlObj.searchParams.get('to');
  const targetParam = urlObj.searchParams.get('target');
  const hostParam = urlObj.searchParams.get('host');
  const portParam = urlObj.searchParams.get('port');
  const combinedParam = isNativeUdpPath ? (toParam || targetParam) : (targetParam || toParam);

  if (combinedParam) {
    if (isNativeUdpPath && !combinedParam.includes(':')) {
      rejectUpgrade(socket, '400 Bad Request', 'Invalid to parameter (expected <ip>:<port>)');
      return;
    }
    const parsed = parseHostPort(combinedParam, WS_RELAY_DEFAULT_PORT);
    if (!parsed) {
      rejectUpgrade(socket, '400 Bad Request', 'Invalid relay destination parameter');
      return;
    }
    targetHost = parsed.host;
    targetPort = parsed.port;
  } else if (hostParam || portParam) {
    if (hostParam) targetHost = hostParam.trim();
    if (portParam) {
      const p = Number.parseInt(portParam, 10);
      if (!Number.isFinite(p) || p < 1 || p > 65535) {
        rejectUpgrade(socket, '400 Bad Request', 'Invalid port parameter');
        return;
      }
      targetPort = p;
    }
  } else if (isNativeUdpPath) {
    rejectUpgrade(socket, '400 Bad Request', 'Missing required ?to=<ip>:<port> parameter');
    return;
  }

  if (!isRelayTargetAllowed(targetHost, targetPort)) {
    console.warn(`[ws-relay:${urlObj.pathname}] Blocked disallowed target ${targetHost}:${targetPort}`);
    rejectUpgrade(
      socket,
      '403 Forbidden',
      `Relay target ${targetHost}:${targetPort} is not in the server allowlist`
    );
    return;
  }

  // Transparently route PUBLIC_HOST on dedicated ports to local 127.0.0.1 (or WS_RELAY_TARGET_HOST)
  // so browser clients connecting via public IP never fail due to cloud/VPS hairpin NAT restrictions.
  const udpTargetIp = resolveLocalUdpDestination(targetHost, targetPort);

  // Complete RFC-6455 handshake
  const acceptKey = crypto.createHash('sha1').update(wsKey.trim() + WS_GUID).digest('base64');
  const responseHeaders = [
    'HTTP/1.1 101 Switching Protocols',
    'Upgrade: websocket',
    'Connection: Upgrade',
    `Sec-WebSocket-Accept: ${acceptKey}`,
  ];

  // Echo first requested subprotocol (e.g. 'binary' used by Emscripten/UE Wasm clients)
  const reqProto = req.headers['sec-websocket-protocol'];
  if (typeof reqProto === 'string' && reqProto.trim()) {
    const firstProto = reqProto
      .split(',')[0]
      .trim()
      .replace(/[^A-Za-z0-9._-]/g, '');
    if (firstProto) {
      responseHeaders.push(`Sec-WebSocket-Protocol: ${firstProto}`);
    }
  }

  socket.setNoDelay(true);
  socket.write(responseHeaders.join('\r\n') + '\r\n\r\n');

  // Create dedicated UDP4 socket mapped to this browser WebSocket client
  const udpSocket = dgram.createSocket('udp4');
  let closed = false;
  let lastActivity = Date.now();
  let rxBuffer = Buffer.alloc(0);
  let fragOpcode = 0;
  let fragChunks = [];
  let fragTotalLen = 0;

  const session = {
    socket,
    udpSocket,
    target: `${udpTargetIp}:${targetPort}`,
    close(code = 1000, reason = '') {
      if (closed) return;
      closed = true;
      clearInterval(idleTimer);
      activeRelays.delete(session);
      try {
        if (!socket.destroyed && socket.writable) {
          socket.write(buildCloseFrame(code, reason));
          socket.end();
        }
      } catch {
        // ignore
      }
      try {
        udpSocket.close();
      } catch {
        // ignore
      }
      setTimeout(() => {
        if (!socket.destroyed) socket.destroy();
      }, 250).unref();
    },
  };
  activeRelays.add(session);

  udpSocket.on('message', (msg) => {
    if (closed || socket.destroyed || !socket.writable) return;
    // Match Epic UE 5.9 ws_relay.py UDP backpressure semantics: drop datagram rather than buffering unboundedly
    if (socket.writableLength > WS_MAX_FRAME_BYTES) return;
    lastActivity = Date.now();
    try {
      // Zero extra framing bytes: 1 UDP datagram === 1 RFC-6455 binary (0x2) WebSocket message
      socket.write(encodeWsFrame(0x2, msg));
    } catch {
      session.close(1011, 'Write failed');
    }
  });

  udpSocket.on('error', (err) => {
    console.error(`[ws-relay] UDP socket error (${session.target}): ${err.message}`);
    session.close(1011, 'UDP relay error');
  });

  udpSocket.bind(0, '0.0.0.0');

  function forwardToUdp(payload) {
    if (closed || !payload || payload.length === 0) return;
    lastActivity = Date.now();
    udpSocket.send(payload, targetPort, udpTargetIp, (err) => {
      if (err && !closed) {
        console.error(`[ws-relay] UDP send error (${session.target}): ${err.message}`);
      }
    });
  }

  function processIncomingBytes(chunk) {
    if (closed || !chunk || chunk.length === 0) return;
    lastActivity = Date.now();
    rxBuffer = rxBuffer.length === 0 ? chunk : Buffer.concat([rxBuffer, chunk]);

    while (rxBuffer.length >= 2 && !closed) {
      const b0 = rxBuffer[0];
      const b1 = rxBuffer[1];
      const fin = (b0 & 0x80) !== 0;
      const opcode = b0 & 0x0f;
      const masked = (b1 & 0x80) !== 0;
      let payloadLen = b1 & 0x7f;
      let offset = 2;

      if (payloadLen === 126) {
        if (rxBuffer.length < offset + 2) return;
        payloadLen = rxBuffer.readUInt16BE(offset);
        offset += 2;
      } else if (payloadLen === 127) {
        if (rxBuffer.length < offset + 8) return;
        const bigLen = rxBuffer.readBigUInt64BE(offset);
        if (bigLen > BigInt(WS_MAX_FRAME_BYTES)) {
          session.close(1009, 'Frame too large');
          return;
        }
        payloadLen = Number(bigLen);
        offset += 8;
      }

      if (payloadLen > WS_MAX_FRAME_BYTES) {
        session.close(1009, 'Frame too large');
        return;
      }

      const maskLen = masked ? 4 : 0;
      const frameEnd = offset + maskLen + payloadLen;
      if (rxBuffer.length < frameEnd) return;

      let maskKey = null;
      if (masked) {
        maskKey = rxBuffer.subarray(offset, offset + 4);
        offset += 4;
      }

      const payload = Buffer.allocUnsafe(payloadLen);
      rxBuffer.copy(payload, 0, offset, offset + payloadLen);
      if (maskKey) {
        for (let i = 0; i < payloadLen; i++) {
          payload[i] ^= maskKey[i & 3];
        }
      }

      rxBuffer = frameEnd === rxBuffer.length ? Buffer.alloc(0) : rxBuffer.subarray(frameEnd);

      // Control frames (opcode >= 0x8)
      if (opcode === 0x8) {
        // Close
        session.close(1000, '');
        return;
      }
      if (opcode === 0x9) {
        // Ping -> reply with Pong
        if (!socket.destroyed && socket.writable) {
          socket.write(encodeWsFrame(0xA, payload));
        }
        continue;
      }
      if (opcode === 0xA) {
        // Pong
        continue;
      }

      // Data frames (Binary 0x2, Text 0x1, Continuation 0x0)
      if (opcode === 0x1 || opcode === 0x2) {
        if (fin && fragChunks.length === 0) {
          forwardToUdp(payload);
        } else {
          fragOpcode = opcode;
          fragChunks = [payload];
          fragTotalLen = payload.length;
        }
      } else if (opcode === 0x0 && fragOpcode !== 0) {
        fragTotalLen += payload.length;
        if (fragTotalLen > WS_MAX_FRAME_BYTES) {
          session.close(1009, 'Fragmented message too large');
          return;
        }
        fragChunks.push(payload);
        if (fin) {
          const full = Buffer.concat(fragChunks, fragTotalLen);
          fragOpcode = 0;
          fragChunks = [];
          fragTotalLen = 0;
          forwardToUdp(full);
        }
      } else {
        session.close(1002, 'Unsupported opcode');
        return;
      }
    }
  }

  socket.on('data', processIncomingBytes);
  socket.on('end', () => session.close(1000, ''));
  socket.on('close', () => session.close(1000, ''));
  socket.on('error', () => session.close(1011, 'Socket error'));

  const idleTimer = setInterval(() => {
    if (Date.now() - lastActivity > WS_RELAY_IDLE_MS) {
      session.close(1000, 'Idle timeout');
    }
  }, 10_000);
  idleTimer.unref();

  if (head && head.length > 0) {
    processIncomingBytes(head);
  }
}

// ============================================================================
// UE 5.9 Wasm Static Web Host (/play/ and /)
// ============================================================================

const MIME_TYPES = {
  '.html': 'text/html; charset=utf-8',
  '.htm': 'text/html; charset=utf-8',
  '.js': 'application/javascript; charset=utf-8',
  '.mjs': 'application/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8',
  '.wasm': 'application/wasm',
  '.data': 'application/octet-stream',
  '.pak': 'application/octet-stream',
  '.utoc': 'application/octet-stream',
  '.ucas': 'application/octet-stream',
  '.bin': 'application/octet-stream',
  '.symbols': 'text/plain; charset=utf-8',
  '.json': 'application/json; charset=utf-8',
  '.map': 'application/json; charset=utf-8',
  '.png': 'image/png',
  '.jpg': 'image/jpeg',
  '.jpeg': 'image/jpeg',
  '.webp': 'image/webp',
  '.svg': 'image/svg+xml',
  '.ico': 'image/x-icon',
  '.woff2': 'font/woff2',
  '.txt': 'text/plain; charset=utf-8',
};

function getMimeType(filePath) {
  const lower = filePath.toLowerCase();
  const ext = path.extname(lower);
  if (ext === '.br' || ext === '.gz') {
    const innerExt = path.extname(lower.slice(0, -ext.length));
    return MIME_TYPES[innerExt] || 'application/octet-stream';
  }
  return MIME_TYPES[ext] || 'application/octet-stream';
}

function isHashedAsset(fileName) {
  return /[.-][0-9a-f]{8,}\./i.test(fileName);
}

function resolveSafeWasmFile(relUrlPath) {
  if (!relUrlPath || relUrlPath.includes('\0')) return null;
  let decoded;
  try {
    decoded = decodeURIComponent(relUrlPath);
  } catch {
    return null;
  }
  // Normalize double-slash segments (<dir>//<name>) per UE 5.9 webdoctor.py compliance
  const normalized = decoded.replace(/\/{2,}/g, '/').replace(/^\/+/, '');
  const candidate = path.resolve(WASM_DIST_DIR, normalized || 'index.html');
  const rootWithSep = WASM_DIST_DIR.endsWith(path.sep) ? WASM_DIST_DIR : WASM_DIST_DIR + path.sep;
  if (candidate !== WASM_DIST_DIR && !candidate.startsWith(rootWithSep)) {
    return null;
  }
  return candidate;
}

function tryServeWasmFile(req, res, relPath) {
  const targetPath = resolveSafeWasmFile(relPath);
  if (!targetPath) return false;

  const rangeHeader = req.headers.range;
  const isRangeReq = typeof rangeHeader === 'string' && rangeHeader.trim().length > 0;
  const acceptEncoding = String(req.headers['accept-encoding'] || '').toLowerCase();
  const wantsBr = /\bbr\b/.test(acceptEncoding);
  const wantsGzip = /\bgzip\b/.test(acceptEncoding);

  let fileToServe = null;
  let contentEncoding = null;
  let stat = null;

  const ext = path.extname(targetPath).toLowerCase();
  const alreadyCompressedExt = ext === '.br' ? 'br' : ext === '.gz' ? 'gzip' : null;

  // UE 5.9 Wasm rule (Docs/GettingStarted.md): Range requests MUST serve raw uncompressed bytes (206);
  // whole-file GETs prefer pre-compressed .br / .gz sidecars.
  if (!isRangeReq && !alreadyCompressedExt) {
    if (wantsBr) {
      try {
        const s = fs.statSync(targetPath + '.br');
        if (s.isFile()) {
          fileToServe = targetPath + '.br';
          contentEncoding = 'br';
          stat = s;
        }
      } catch {
        // not present
      }
    }
    if (!fileToServe && wantsGzip) {
      try {
        const s = fs.statSync(targetPath + '.gz');
        if (s.isFile()) {
          fileToServe = targetPath + '.gz';
          contentEncoding = 'gzip';
          stat = s;
        }
      } catch {
        // not present
      }
    }
  }

  if (!fileToServe) {
    try {
      const s = fs.statSync(targetPath);
      if (s.isFile()) {
        fileToServe = targetPath;
        contentEncoding = alreadyCompressedExt;
        stat = s;
      }
    } catch {
      return false;
    }
  }

  if (!fileToServe || !stat) return false;

  const mimeType = getMimeType(targetPath);
  const etag = `W/"${stat.size.toString(16)}-${Math.floor(stat.mtimeMs).toString(16)}"`;
  const headers = {
    ...getCrossOriginIsolationHeaders(),
    'Access-Control-Allow-Origin': '*',
    'Access-Control-Expose-Headers': 'Content-Range, Content-Length',
    'Accept-Ranges': 'bytes',
    'Content-Type': mimeType,
    'Cache-Control': 'no-cache',
    ETag: etag,
    'Last-Modified': stat.mtime.toUTCString(),
    Vary: 'Accept-Encoding',
  };

  if (isRangeReq) {
    const m = /^bytes=(\d*)-(\d*)$/i.exec(rangeHeader.trim());
    if (!m || (!m[1] && !m[2])) {
      res.writeHead(416, { ...headers, 'Content-Range': `bytes */${stat.size}` });
      res.end();
      return true;
    }
    let start = m[1] ? Number(m[1]) : Math.max(0, stat.size - Number(m[2]));
    let end = m[2] && m[1] ? Number(m[2]) : stat.size - 1;
    if (end >= stat.size) end = stat.size - 1;
    if (Number.isNaN(start) || Number.isNaN(end) || start < 0 || start > end || start >= stat.size) {
      res.writeHead(416, { ...headers, 'Content-Range': `bytes */${stat.size}` });
      res.end();
      return true;
    }
    const chunkSize = end - start + 1;
    headers['Content-Range'] = `bytes ${start}-${end}/${stat.size}`;
    headers['Content-Length'] = String(chunkSize);
    res.writeHead(206, headers);
    if ((req.method || 'GET').toUpperCase() === 'HEAD') {
      res.end();
      return true;
    }
    const rstream = fs.createReadStream(fileToServe, { start, end });
    rstream.on('error', () => {
      if (!res.headersSent) res.writeHead(500, getCrossOriginIsolationHeaders());
      res.end();
    });
    rstream.pipe(res);
    return true;
  }

  headers['Content-Length'] = String(stat.size);
  if (contentEncoding) {
    headers['Content-Encoding'] = contentEncoding;
  }

  if (req.headers['if-none-match'] === etag) {
    res.writeHead(304, headers);
    res.end();
    return true;
  }

  res.writeHead(200, headers);
  if ((req.method || 'GET').toUpperCase() === 'HEAD') {
    res.end();
    return true;
  }

  const stream = fs.createReadStream(fileToServe);
  stream.on('error', () => {
    if (!res.headersSent) {
      res.writeHead(500, getCrossOriginIsolationHeaders());
    }
    res.end();
  });
  stream.pipe(res);
  return true;
}

function renderStatusLandingHtml(req) {
  pruneStaleRooms();
  pruneMatchmaking();
  const uptimeSec = Math.floor((Date.now() - serverStartMs) / 1000);
  const publicHost = getEffectivePublicHost(req);
  const dedicatedMode = getDedicatedMode();
  const roomCount = rooms.size;
  const queuedCount = matchmakingQueue.size;
  const wasmReady = isWasmReady();

  return `<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>Kachi Wars — Online Server &amp; UE 5.9 Wasm Host</title>
  <style>
    :root {
      color-scheme: dark;
      --bg: #070b14;
      --panel: #0f172a;
      --border: #1e293b;
      --text: #e2e8f0;
      --muted: #94a3b8;
      --accent: #38bdf8;
      --ok: #34d399;
      --warn: #fbbf24;
    }
    * { box-sizing: border-box; }
    body {
      margin: 0;
      font-family: system-ui, -apple-system, Segoe UI, Roboto, sans-serif;
      background: radial-gradient(circle at top, #111c33 0%, var(--bg) 60%);
      color: var(--text);
      min-height: 100vh;
      padding: 32px 20px;
    }
    .wrap { max-width: 880px; margin: 0 auto; }
    h1 { margin: 0 0 8px; font-size: 28px; letter-spacing: 0.02em; }
    .sub { color: var(--muted); margin: 0 0 24px; }
    .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(190px, 1fr)); gap: 14px; margin-bottom: 24px; }
    .card { background: var(--panel); border: 1px solid var(--border); border-radius: 12px; padding: 16px; }
    .label { font-size: 12px; text-transform: uppercase; letter-spacing: 0.08em; color: var(--muted); margin-bottom: 6px; }
    .val { font-size: 20px; font-weight: 700; }
    .ok { color: var(--ok); }
    .warn { color: var(--warn); }
    .accent { color: var(--accent); }
    pre {
      background: #020617;
      border: 1px solid var(--border);
      border-radius: 10px;
      padding: 14px;
      overflow-x: auto;
      font-size: 13px;
      line-height: 1.5;
      color: #cbd5e1;
    }
    code { font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace; color: var(--accent); }
    .badge {
      display: inline-block;
      padding: 4px 10px;
      border-radius: 999px;
      font-size: 12px;
      font-weight: 600;
      background: rgba(56, 189, 248, 0.14);
      color: var(--accent);
      margin-right: 8px;
      margin-bottom: 8px;
    }
    table { width: 100%; border-collapse: collapse; margin-top: 10px; font-size: 14px; }
    th, td { text-align: left; padding: 10px 8px; border-bottom: 1px solid var(--border); }
    th { color: var(--muted); font-weight: 600; font-size: 12px; text-transform: uppercase; }
  </style>
</head>
<body>
  <div class="wrap">
    <h1>KACHI WARS &mdash; Online Lobby &amp; UE 5.9 Wasm Host</h1>
    <p class="sub">Self-hosted Lobby Registry, Dedicated Room Orchestrator, RFC-6455 WebSocket-to-UDP Relay, and Cross-Origin Isolated Wasm Host.</p>

    <div class="grid">
      <div class="card">
        <div class="label">Server Health</div>
        <div class="val ok" id="healthStatus">ONLINE</div>
      </div>
      <div class="card">
        <div class="label">Active Rooms</div>
        <div class="val accent" id="roomCount">${roomCount}</div>
      </div>
      <div class="card">
        <div class="label">Matchmaking Queue</div>
        <div class="val accent" id="matchmakingQueued">${queuedCount}</div>
      </div>
      <div class="card">
        <div class="label">Dedicated Mode</div>
        <div class="val">${dedicatedMode.toUpperCase()}</div>
      </div>
      <div class="card">
        <div class="label">UE 5.9 Wasm Build</div>
        <div class="val ${wasmReady ? 'ok' : 'warn'}">${wasmReady ? `READY (${escapeHtml(BASE_PATH || '/play')}/)` : 'NOT DEPLOYED'}</div>
      </div>
    </div>

    <div class="card" style="margin-bottom:20px;">
      <div class="label">Browser Readiness Checks</div>
      <div id="browserChecks">
        <span class="badge" id="coiBadge">Cross-Origin Isolated: checking...</span>
        <span class="badge" id="sabBadge">SharedArrayBuffer: checking...</span>
        <span class="badge" id="webgpuBadge">WebGPU: checking...</span>
      </div>
      <div style="color:var(--muted);font-size:13px;margin-top:6px;">
        Host: <code>${escapeHtml(publicHost)}</code> &middot;
        Public URL: <code>${escapeHtml(PUBLIC_ORIGIN_ENV ? (PUBLIC_ORIGIN_ENV.endsWith(BASE_PATH) ? PUBLIC_ORIGIN_ENV + '/' : PUBLIC_ORIGIN_ENV + BASE_PATH + '/') : `https://www.pcworth.com${BASE_PATH || '/kachiwar'}/`)}</code> &middot;
        Local: <code>http://127.0.0.1:${PORT}${escapeHtml(BASE_PATH || '/play')}/</code> &middot;
        API: <code>./api/health</code> &middot;
        Matchmaking: <code>./api/matchmaking/*</code> &middot;
        Relay: ${BASE_PATH ? `<code>${escapeHtml(BASE_PATH)}/udp</code> &amp; ` : ''}<code>/udp</code> &middot;
        Uptime: <code id="uptimeSec">${uptimeSec}s</code>
      </div>
    </div>

    <div class="card" style="margin-bottom:20px;">
      <div class="label">Live Rooms</div>
      <div id="roomsWrap">Loading rooms...</div>
    </div>

    <div class="card">
      <div class="label">Deploy UE 5.9 Wasm Build</div>
      <p style="margin:6px 0 12px;color:var(--muted);font-size:14px;">
        Drop your packaged UE 5.9 Wasm files (<code>index.html</code>, <code>*.wasm</code>, <code>*.js</code>, <code>*.data</code>) into
        <code>Tools/OnlineServer/wasm-dist/</code> and refresh <code>${escapeHtml(BASE_PATH || '/play')}/</code>.
      </p>
      <pre># 1. Install Emscripten 6.0.10 &amp; verify UE 5.9 Wasm SDK (Windows PowerShell)
powershell -ExecutionPolicy Bypass -File Tools\\Wasm\\setup_emsdk_6_0_10.ps1

# 2. Package KachiWarsUE for Wasm and copy into Tools\\OnlineServer\\wasm-dist\\
powershell -ExecutionPolicy Bypass -File Tools\\Wasm\\package_wasm.ps1

# 3. Play directly in a WebGPU-capable browser
https://www.pcworth.com${escapeHtml(BASE_PATH || '/kachiwar')}/
http://127.0.0.1:${PORT}${escapeHtml(BASE_PATH || '/kachiwar')}/</pre>
    </div>
  </div>
  <script>
    (function () {
      const coi = Boolean(window.crossOriginIsolated);
      const sab = typeof SharedArrayBuffer !== 'undefined';
      const gpu = Boolean(navigator.gpu);
      document.getElementById('coiBadge').textContent = 'Cross-Origin Isolated: ' + (coi ? 'YES' : 'NO');
      document.getElementById('sabBadge').textContent = 'SharedArrayBuffer: ' + (sab ? 'AVAILABLE' : 'BLOCKED');
      document.getElementById('webgpuBadge').textContent = 'WebGPU: ' + (gpu ? 'AVAILABLE' : 'UNAVAILABLE');

      const apiBase = /^\\/play(\\/|$)/.test(window.location.pathname) ? '/api' : './api';

      async function refresh() {
        try {
          const [hRes, rRes] = await Promise.all([fetch(apiBase + '/health'), fetch(apiBase + '/rooms')]);
          const h = await hRes.json();
          const r = await rRes.json();
          document.getElementById('roomCount').textContent = String(h.rooms ?? 0);
          document.getElementById('matchmakingQueued').textContent = String(h.matchmakingQueued ?? 0);
          document.getElementById('uptimeSec').textContent = (h.uptimeSec ?? 0) + 's';
          const list = r.rooms || [];
          const wrap = document.getElementById('roomsWrap');
          if (!list.length) {
            wrap.innerHTML = '<div style="color:var(--muted);font-size:14px;">No active rooms yet. Host one from the Kachi Wars ONLINE tab or launch a dedicated server.</div>';
          } else {
            const rows = list.map((rm) =>
              '<tr><td>' + esc(rm.roomName) + '</td><td>' + esc(rm.mapName) + '</td><td>' +
              esc(rm.phase) + '</td><td>' + esc(rm.playerCount + '/' + rm.maxPlayers) + '</td><td><code>' +
              esc(rm.connectEndpoint) + '</code></td></tr>'
            ).join('');
            wrap.innerHTML = '<table><thead><tr><th>Room</th><th>Map</th><th>Phase</th><th>Players</th><th>Endpoint</th></tr></thead><tbody>' + rows + '</tbody></table>';
          }
        } catch {
          document.getElementById('healthStatus').textContent = 'UNREACHABLE';
        }
      }
      function esc(s) {
        return String(s ?? '').replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
      }
      refresh();
      setInterval(refresh, 5000);
    })();
  </script>
</body>
</html>`;
}

function escapeHtml(str) {
  return String(str ?? '').replace(/[&<>"']/g, (c) => ({
    '&': '&amp;',
    '<': '&lt;',
    '>': '&gt;',
    '"': '&quot;',
    "'": '&#39;',
  })[c]);
}

function handleStaticRequest(req, res, urlObj) {
  // Collapse consecutive slashes (<dir>//<name>) per UE 5.9 webdoctor.py compliance
  const pathname = (urlObj.pathname || '/').replace(/\/{2,}/g, '/');
  const method = (req.method || 'GET').toUpperCase();

  if (method !== 'GET' && method !== 'HEAD') {
    res.writeHead(405, {
      ...getCrossOriginIsolationHeaders(),
      'Content-Type': 'text/plain; charset=utf-8',
    });
    res.end('Method Not Allowed');
    return;
  }

  // Redirect BASE_PATH -> BASE_PATH/ (e.g. /kachiwar -> /kachiwar/) so relative UE assets resolve cleanly
  if (BASE_PATH && pathname === BASE_PATH) {
    res.writeHead(302, {
      ...getCrossOriginIsolationHeaders(),
      Location: `${BASE_PATH}/${urlObj.search || ''}`,
    });
    res.end();
    return;
  }

  // Serve BASE_PATH/* (e.g. /kachiwar/*) from wasm-dist/
  if (BASE_PATH && pathname.startsWith(BASE_PATH + '/')) {
    const rel = pathname.slice(BASE_PATH.length + 1) || 'index.html';
    if (tryServeWasmFile(req, res, rel)) return;

    if (rel === 'index.html') {
      const html = Buffer.from(renderStatusLandingHtml(req), 'utf8');
      res.writeHead(200, {
        ...getCrossOriginIsolationHeaders(),
        'Content-Type': 'text/html; charset=utf-8',
        'Content-Length': String(html.length),
        'Cache-Control': 'no-cache',
      });
      res.end(method === 'HEAD' ? undefined : html);
      return;
    }

    res.writeHead(404, {
      ...getCrossOriginIsolationHeaders(),
      'Content-Type': 'text/plain; charset=utf-8',
    });
    res.end('Wasm asset not found');
    return;
  }

  // Redirect /play -> /play/ so relative paths in UE index.html resolve properly
  if (pathname === '/play') {
    res.writeHead(302, {
      ...getCrossOriginIsolationHeaders(),
      Location: '/play/' + (urlObj.search || ''),
    });
    res.end();
    return;
  }

  // Serve /play/* from wasm-dist/
  if (pathname.startsWith('/play/')) {
    const rel = pathname.slice('/play/'.length) || 'index.html';
    if (tryServeWasmFile(req, res, rel)) return;

    if (rel === 'index.html') {
      const html = Buffer.from(renderStatusLandingHtml(req), 'utf8');
      res.writeHead(200, {
        ...getCrossOriginIsolationHeaders(),
        'Content-Type': 'text/html; charset=utf-8',
        'Content-Length': String(html.length),
        'Cache-Control': 'no-cache',
      });
      res.end(method === 'HEAD' ? undefined : html);
      return;
    }

    res.writeHead(404, {
      ...getCrossOriginIsolationHeaders(),
      'Content-Type': 'text/plain; charset=utf-8',
    });
    res.end('Wasm asset not found');
    return;
  }

  // Root / fallback: serve wasm-dist/index.html if built, else status landing page
  if (pathname === '/' || pathname === '/index.html') {
    if (isWasmReady() && tryServeWasmFile(req, res, 'index.html')) {
      return;
    }
    const html = Buffer.from(renderStatusLandingHtml(req), 'utf8');
    res.writeHead(200, {
      ...getCrossOriginIsolationHeaders(),
      'Content-Type': 'text/html; charset=utf-8',
      'Content-Length': String(html.length),
      'Cache-Control': 'no-cache',
    });
    res.end(method === 'HEAD' ? undefined : html);
    return;
  }

  // Root-relative Wasm assets (when playing at /)
  if (tryServeWasmFile(req, res, pathname.slice(1))) {
    return;
  }

  res.writeHead(404, {
    ...getCrossOriginIsolationHeaders(),
    'Content-Type': 'text/plain; charset=utf-8',
  });
  res.end('Not Found');
}

// ============================================================================
// HTTP Server Bootstrap & Graceful Shutdown
// ============================================================================

const server = http.createServer(async (req, res) => {
  let urlObj;
  try {
    urlObj = new URL(req.url || '/', `http://${req.headers.host || 'localhost'}`);
  } catch {
    sendJson(res, 400, { ok: false, error: 'Malformed request URL' });
    return;
  }

  try {
    const normPath = (urlObj.pathname || '/').replace(/\/{2,}/g, '/');
    if (BASE_PATH && normPath.startsWith(BASE_PATH + '/api/')) {
      const strippedUrl = new URL(urlObj.href);
      strippedUrl.pathname = normPath.slice(BASE_PATH.length);
      await handleApiRequest(req, res, strippedUrl);
      return;
    }
    if (normPath.startsWith('/api/')) {
      const normUrl = new URL(urlObj.href);
      normUrl.pathname = normPath;
      await handleApiRequest(req, res, normUrl);
      return;
    }
    handleStaticRequest(req, res, urlObj);
  } catch (err) {
    console.error(`[http] Unhandled error on ${req.method} ${req.url}:`, err);
    if (!res.headersSent) {
      sendJson(res, 500, { ok: false, error: 'Internal server error' });
    } else {
      res.end();
    }
  }
});

server.on('upgrade', (req, socket, head) => {
  handleWsRelayUpgrade(req, socket, head);
});

server.listen(PORT, HOST, () => {
  console.log(`================================================================`);
  console.log(` Kachi Wars Online Server v${SERVER_VERSION} (Node ${process.version})`);
  console.log(` Listening       : http://${HOST}:${PORT}`);
  if (BASE_PATH) {
    console.log(` Subpath Wasm URL: http://127.0.0.1:${PORT}${BASE_PATH}/ (wasmReady=${isWasmReady()})`);
    console.log(` Subpath Health  : http://127.0.0.1:${PORT}${BASE_PATH}/api/health`);
    console.log(` Subpath Matchmk : http://127.0.0.1:${PORT}${BASE_PATH}/api/matchmaking/{join,status,leave}`);
    console.log(` Subpath UDP Rly : ws://127.0.0.1:${PORT}${BASE_PATH}/udp?to=127.0.0.1:${WS_RELAY_DEFAULT_PORT}`);
  }
  console.log(` Health API      : http://127.0.0.1:${PORT}/api/health`);
  console.log(` Rooms API       : http://127.0.0.1:${PORT}/api/rooms (+ /api/rooms/create)`);
  console.log(` Matchmaking API : http://127.0.0.1:${PORT}/api/matchmaking/{join,status,leave} (autoStart=${MATCHMAKING_AUTO_START_SEC}s)`);
  console.log(` UE 5.9 UDP Relay: ws://127.0.0.1:${PORT}/udp?to=127.0.0.1:${WS_RELAY_DEFAULT_PORT}`);
  console.log(` Legacy WS Relay : ws://127.0.0.1:${PORT}/ws-relay?target=127.0.0.1:${WS_RELAY_DEFAULT_PORT}`);
  console.log(` Relay Allowlist : ${Array.from(ALLOWED_RELAY_HOSTS).join(', ')} (ports ${DEDICATED_PORT_MIN}-${DEDICATED_PORT_MAX})`);
  console.log(` Legacy Wasm URL : http://127.0.0.1:${PORT}/play/ (wasmReady=${isWasmReady()})`);
  console.log(` Dedicated Mode  : ${getDedicatedMode()} (ports ${DEDICATED_PORT_MIN}-${DEDICATED_PORT_MAX})`);
  if (PUBLIC_ORIGIN_ENV) {
    console.log(` Public Origin   : ${PUBLIC_ORIGIN_ENV}`);
  }
  if (PUBLIC_HOST_ENV) {
    console.log(` Public Host     : ${PUBLIC_HOST_ENV} (hairpin-NAT safe -> ${WS_RELAY_TARGET_HOST_ENV || '127.0.0.1'})`);
  }
  if (DEFAULT_DEDICATED_ENDPOINT) {
    console.log(` Default Endpoint: ${DEFAULT_DEDICATED_ENDPOINT}`);
  }
  if (DEDICATED_SERVER_BIN) {
    console.log(` Dedicated Bin   : ${DEDICATED_SERVER_BIN}`);
  }
  console.log(`================================================================`);
});

function shutdown(signal) {
  console.log(`\n[server] Received ${signal}, shutting down cleanly...`);
  clearInterval(pruneInterval);

  for (const session of Array.from(activeRelays)) {
    session.close(1001, 'Server shutting down');
  }
  for (const [roomId, room] of rooms.entries()) {
    if (room._proc) {
      killChildProcess(room._proc, roomId);
    }
  }
  rooms.clear();
  reservedPorts.clear();

  server.close(() => {
    process.exit(0);
  });
  setTimeout(() => process.exit(0), 3000).unref();
}

process.on('SIGINT', () => shutdown('SIGINT'));
process.on('SIGTERM', () => shutdown('SIGTERM'));
