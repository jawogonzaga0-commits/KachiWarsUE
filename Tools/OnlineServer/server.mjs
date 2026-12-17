#!/usr/bin/env node
/**
 * Kachi Wars — Unified Simso League-of-Legends Backend, Orchestrator, UDP Relay & Dual Web Host (v2.0.0)
 *
 * Zero-dependency Node.js 20+ server providing seven services on a single port
 * (simultaneously mounted under configurable BASE_PATH, default /kachiwar, AND root /):
 *   1. App A React/Vite Lobby SPA Host (/kachiwar/ and /, with COOP/COEP/CORP)
 *   2. App B UE 5.9 Wasm WebGPU Host (/kachiwar/engine/, /engine/, /play/ — 100% webdoctor.py compliant)
 *   3. Accounts, Profiles, Friends, Cosmetics Store & Match History (/api/auth/*, /api/profile*, /api/friends/*, /api/store*)
 *   4. Real-Time LoL Lobby WebSocket Hub (/kachiwar/ws-lobby & /ws-lobby) — Presence, Chat, Champ Select, Match Handoff
 *   5. League-of-Legends Matchmaking + Interactive Champ Select + HMAC-SHA256 Match Token Signer (/api/matchmaking/*)
 *   6. Pluggable Dedicated Server Orchestrator (none | endpoint | process | docker | agones | webhook) + Room Registry (/api/rooms*)
 *   7. Built-in RFC-6455 WebSocket-to-UDP Binary Relay (/kachiwar/udp, /udp, /kachiwar/ws-relay, /ws-relay)
 *   8. Embedded Kachi Arena 16-Hero Three.js Client & 20-Tick Authoritative Engine (/kachiwar/arena/, /arena/, /kachiwar/arena/ws, /arena/ws)
 */

import http from 'node:http';
import dgram from 'node:dgram';
import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import {
  initArenaBridge,
  isArenaAvailable,
  isArenaClientReady,
  isArenaEngineReady,
  getEffectiveArenaDistDir,
  getArenaClientVersion,
  getArenaRoomsStatus,
  getArenaDiagnostics,
  handleArenaWsUpgrade,
  shutdownArenaBridge,
} from './arena_bridge.mjs';

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);

// ============================================================================
// Configuration
// ============================================================================

const SERVER_VERSION = '2.0.0';
const PROTOCOL_VERSION = 3;
const WS_GUID = '258EAFA5-E914-47DA-95CA-C5AB0DC85B11';
const DEFAULT_KW_AUTH_SECRET = 'kachiwars-simso-dev-secret-change-me';

function normalizeBasePath(raw) {
  if (raw === undefined || raw === null) return '/kachiwar';
  const trimmed = String(raw).trim();
  if (!trimmed || trimmed === '/') return '';
  const collapsed = trimmed.replace(/\/{2,}/g, '/').replace(/\/+$/, '');
  if (!collapsed || collapsed === '/') return '';
  return collapsed.startsWith('/') ? collapsed : '/' + collapsed;
}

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

const HOST = process.env.HOST || '0.0.0.0';
const PORT = clampInt(process.env.PORT, 8090, 1, 65535);
const BASE_PATH = normalizeBasePath(process.env.BASE_PATH);
const PUBLIC_HOST_ENV = (process.env.PUBLIC_HOST || '').trim();
const PUBLIC_ORIGIN_ENV = (process.env.PUBLIC_ORIGIN || '').trim().replace(/\/+$/, '');

// Static hosting directories
const LOBBY_DIST_ENV = (process.env.LOBBY_DIST_DIR || '').trim();
const DEFAULT_LOBBY_DIST_DIR = path.resolve(__dirname, '..', 'LobbyWeb', 'dist');
const DOCKER_LOBBY_DIST_DIR = path.resolve(__dirname, 'lobby-dist');
const WASM_DIST_DIR = path.resolve(
  process.env.WASM_DIST_DIR ? process.env.WASM_DIST_DIR : path.join(__dirname, 'wasm-dist')
);
const DATA_DIR = path.resolve(
  process.env.DATA_DIR ? process.env.DATA_DIR : path.join(__dirname, 'data')
);
const STORE_FILE_PATH = path.join(DATA_DIR, 'store.json');

// Security secrets
const RAW_KW_AUTH_SECRET = (process.env.KW_AUTH_SECRET || '').trim();
const KW_AUTH_SECRET = RAW_KW_AUTH_SECRET || DEFAULT_KW_AUTH_SECRET;
const IS_DEFAULT_AUTH_SECRET = !RAW_KW_AUTH_SECRET;
const ENV_JWT_SECRET = (process.env.KW_JWT_SECRET || '').trim();
const MATCH_TOKEN_TTL_SEC = clampInt(process.env.MATCH_TOKEN_TTL_SEC, 900, 60, 86_400);
const JWT_TTL_SEC = clampInt(process.env.KW_JWT_TTL_SEC, 7 * 86_400, 300, 90 * 86_400);

// Pluggable Dedicated Server Orchestrator config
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

const DEDICATED_DOCKER_IMAGE = (process.env.DEDICATED_DOCKER_IMAGE || 'kachiwars-dedi:latest').trim();
const DEDI_CPUS = (process.env.DEDI_CPUS || '1.5').trim();
const DEDI_MEM = (process.env.DEDI_MEM || '1536m').trim();
const KW_ONLINE_API_INTERNAL = (process.env.KW_ONLINE_API_INTERNAL || '').trim().replace(/\/+$/, '');

const AGONES_ALLOCATOR_URL = (process.env.AGONES_ALLOCATOR_URL || '').trim();
const AGONES_NAMESPACE = (process.env.AGONES_NAMESPACE || 'kachiwars').trim();
const AGONES_FLEET = (process.env.AGONES_FLEET || 'kachiwars-arena-fleet').trim();
const AGONES_AUTH_TOKEN = (process.env.AGONES_AUTH_TOKEN || '').trim();

// Webhook orchestrator: a host-side "spawner agent" starts / stops one match-host container per room over
// signed HTTP (the lobby container has no Docker socket). The secret is never logged or sent in clear.
const DEDICATED_WEBHOOK_URL = (process.env.DEDICATED_WEBHOOK_URL || '').trim().replace(/\/+$/, '');
const DEDICATED_WEBHOOK_SECRET = (process.env.DEDICATED_WEBHOOK_SECRET || '').trim();
const DEDICATED_WEBHOOK_SECRET_MIN_LEN = 32;
const DEDICATED_WEBHOOK_TIMEOUT_MS = clampInt(process.env.DEDICATED_WEBHOOK_TIMEOUT_MS, 20_000, 1_000, 120_000);
const DEDICATED_WEBHOOK_RECONCILE_MS = clampInt(
  process.env.DEDICATED_WEBHOOK_RECONCILE_MS,
  60_000,
  1_000,
  3_600_000
);

function resolveOrchestratorMode() {
  const raw = (process.env.ORCHESTRATOR_MODE || '').trim().toLowerCase();
  if (raw === 'process' || raw === 'spawn') return 'process';
  if (raw === 'docker') return 'docker';
  if (raw === 'agones') return 'agones';
  // Only when set explicitly (never auto-selected from other env vars)
  if (raw === 'webhook') return 'webhook';
  if (raw === 'endpoint') return 'endpoint';
  if (raw === 'none') return 'none';
  if (AGONES_ALLOCATOR_URL) return 'agones';
  if (DEDICATED_SERVER_BIN) return 'process';
  if (DEFAULT_DEDICATED_ENDPOINT) return 'endpoint';
  return 'none';
}

const ORCHESTRATOR_MODE = resolveOrchestratorMode();

function getWebhookConfigError() {
  if (!DEDICATED_WEBHOOK_URL) return 'DEDICATED_WEBHOOK_URL is not set';
  let parsed;
  try {
    parsed = new URL(DEDICATED_WEBHOOK_URL);
  } catch {
    return 'DEDICATED_WEBHOOK_URL is not a valid URL';
  }
  if (parsed.protocol !== 'http:' && parsed.protocol !== 'https:') {
    return 'DEDICATED_WEBHOOK_URL must start with http:// or https://';
  }
  if (DEDICATED_WEBHOOK_SECRET.length < DEDICATED_WEBHOOK_SECRET_MIN_LEN) {
    return `DEDICATED_WEBHOOK_SECRET is missing or shorter than ${DEDICATED_WEBHOOK_SECRET_MIN_LEN} characters`;
  }
  return '';
}

// Misconfigured webhook mode: log once, keep running, just not dedicated-capable (no crash)
const WEBHOOK_CONFIG_ERROR = ORCHESTRATOR_MODE === 'webhook' ? getWebhookConfigError() : '';
const WEBHOOK_READY = ORCHESTRATOR_MODE === 'webhook' && !WEBHOOK_CONFIG_ERROR;
if (ORCHESTRATOR_MODE === 'webhook' && WEBHOOK_CONFIG_ERROR) {
  console.error(
    `[orchestrator:webhook] ERROR: ${WEBHOOK_CONFIG_ERROR}. Dedicated server hosting is disabled until this is fixed.`
  );
}

// WebSocket relay & timeouts
const WS_RELAY_TARGET_HOST_ENV = (process.env.WS_RELAY_TARGET_HOST || '').trim();
const WS_RELAY_DEFAULT_HOST = (process.env.WS_RELAY_DEFAULT_HOST || '127.0.0.1').trim();
const WS_RELAY_DEFAULT_PORT = clampInt(
  process.env.WS_RELAY_DEFAULT_PORT,
  DEDICATED_PORT_MIN,
  1024,
  65535
);
const WS_RELAY_IDLE_MS = clampInt(process.env.WS_RELAY_IDLE_MS, 60_000, 5_000, 3_600_000);
const WS_LOBBY_IDLE_MS = clampInt(process.env.WS_LOBBY_IDLE_MS, 300_000, 15_000, 3_600_000);
const WS_MAX_FRAME_BYTES = clampInt(process.env.WS_MAX_FRAME_BYTES, 1_048_576, 4096, 16_777_216);
// Tight per-client TCP send-buffer cap for UDP-over-WS relay (~0.3 s of traffic) to eliminate TCP bufferbloat ping spikes.
const WS_RELAY_MAX_QUEUE_BYTES = clampInt(process.env.WS_RELAY_MAX_QUEUE_BYTES, 32_768, 4096, 262_144);

const ROOM_STALE_MS = clampInt(process.env.ROOM_STALE_MS, 25_000, 5_000, 300_000);
const DEDICATED_BOOT_GRACE_MS = clampInt(
  process.env.DEDICATED_BOOT_GRACE_MS,
  45_000,
  10_000,
  300_000
);
// Release (delete room + stop its match host) an empty room that has had no real human players and no
// slot reservations for this long. DEDICATED_IDLE_RELEASE_MS covers a room nobody has entered yet;
// DEDICATED_EMPTY_CLOSE_MS covers a room that had players and is empty again (everyone left).
const DEDICATED_IDLE_RELEASE_MS = clampInt(process.env.DEDICATED_IDLE_RELEASE_MS, 90_000, 1_000, 7_200_000);
const DEDICATED_EMPTY_CLOSE_MS = clampInt(process.env.DEDICATED_EMPTY_CLOSE_MS, 20_000, 1_000, 7_200_000);
const MATCHMAKING_AUTO_START_SEC = clampInt(process.env.MATCHMAKING_AUTO_START_SEC, 6, 1, 300);
const MATCHMAKING_CHAMP_POP_MS = clampInt(process.env.MATCHMAKING_CHAMP_POP_MS, 1500, 100, 15_000);
const CHAMP_SELECT_DURATION_MS = clampInt(process.env.CHAMP_SELECT_DURATION_MS, 30_000, 5_000, 120_000);
// Legacy (UE) queuers on a server with no Dedicated capability wait this long for someone to host an open
// lobby; after that /status answers status 'unavailable' and drops the entry.
const MATCHMAKING_NO_DEDI_WAIT_SEC = clampInt(process.env.MATCHMAKING_NO_DEDI_WAIT_SEC, 30, 5, 600);
// Both clients poll /status every ~1.5 s, so 8 s is about 5 missed polls (ghost entries after a tab close or quit).
const MATCHMAKING_STALE_MS = clampInt(process.env.MATCHMAKING_STALE_MS, 8_000, 3_000, 600_000);
// Legacy (UE) entries get a longer window: the Wasm build polls from the browser main loop, which pauses
// in a hidden tab, so a player who switches tabs while queued must not be dropped after a few seconds.
const MATCHMAKING_LEGACY_STALE_MS = clampInt(
  process.env.MATCHMAKING_LEGACY_STALE_MS,
  Math.max(30_000, MATCHMAKING_STALE_MS),
  MATCHMAKING_STALE_MS,
  600_000
);
const MATCHMAKING_MATCHED_TTL_MS = 60_000;
const MAX_BODY_BYTES = 131_072;

const MAP_SHORT_TO_UE_PATH = new Map([
  ['L_Arena', '/Game/KachiWars/Maps/L_Arena'],
  ['L_Arena_3Lane', '/Game/KachiWars/Maps/L_Arena_3Lane'],
  ['L_Arena_Skybridge', '/Game/KachiWars/Maps/L_Arena_Skybridge'],
  ['L_Arena_Tropical', '/Game/KachiWars/Maps/L_Arena_Tropical'],
]);

const MAP_SHORT_TO_LABEL = new Map([
  ['L_Arena', 'Classic Coliseum'],
  ['L_Arena_3Lane', '3-Lane Cyber Rift'],
  ['L_Arena_Skybridge', 'Skybridge ARAM'],
  ['L_Arena_Tropical', 'Tropical Unite'],
]);

// Canonical KachiWarsUE C++ Hero ClassIds (UKWHeroData::GetClasses()) + friendly aliases
const CANONICAL_HEROES = [
  'kachi',
  'ryuji',
  'aegis',
  'seraphina',
  'vex',
  'nova',
  'kage',
  'freya',
  'ignis',
  'volt',
  'titan',
  'brutus',
  'reaper',
  'vanguard',
  'havoc',
  'azure',
  'shogun',
  'sylvan',
  'glacia',
  'nightshade',
  'tigra',
  'maverick',
  'pulsar',
  'stella',
  'ember',
  'jade',
  'raven',
];
const CANONICAL_HERO_SET = new Set(CANONICAL_HEROES);
const HERO_ALIAS_MAP = new Map([
  ['kachi', 'kachi'],
  ['ryuji', 'ryuji'],
  ['kurogane', 'ryuji'],
  ['aegis', 'aegis'],
  ['seraphina', 'seraphina'],
  ['seraph', 'seraphina'],
  ['vex', 'vex'],
  ['chronos', 'vex'],
  ['nova', 'nova'],
  ['kage', 'kage'],
  ['viper', 'kage'],
  ['freya', 'freya'],
  ['frost', 'freya'],
  ['ignis', 'ignis'],
  ['volt', 'volt'],
]);

function normalizeHeroId(raw, fallback = 'kachi') {
  if (typeof raw !== 'string') return fallback;
  const key = raw.trim().toLowerCase();
  if (!key) return fallback;
  return HERO_ALIAS_MAP.get(key) || (CANONICAL_HERO_SET.has(key) ? key : fallback);
}

// Pre-seeded Kachi Wars Cosmetics Store (6 items)
const STORE_ITEMS = [
  {
    id: 'skin_cyber_blaze',
    name: 'Cyber Blaze Skin',
    heroId: 'kachi',
    category: 'skin',
    rarity: 'LEGENDARY',
    price: 1200,
    accent: '#ff4500',
    description: 'Overclocked plasma-forged martial armor for Kachi Blaze with crimson flame trails.',
  },
  {
    id: 'skin_neon_ronin',
    name: 'Neon Ronin Blade',
    heroId: 'ryuji',
    category: 'weapon',
    rarity: 'EPIC',
    price: 950,
    accent: '#00e5ff',
    description: 'Holographic cyan monomolecular katana forged for Kurogane in the PC Worth Cyber Forge.',
  },
  {
    id: 'crest_golden_aegis',
    name: 'Golden Aegis Crest',
    heroId: 'aegis',
    category: 'crest',
    rarity: 'EPIC',
    price: 800,
    accent: '#f5b83d',
    description: 'Gilded vanguard shield emblem projecting a hexagonal titanium ward.',
  },
  {
    id: 'banner_astral',
    name: 'Astral Banner',
    heroId: 'seraphina',
    category: 'banner',
    rarity: 'RARE',
    price: 600,
    accent: '#8b5cf6',
    description: 'Animated starlight profile banner radiating Seraphina cosmic oracle runes.',
  },
  {
    id: 'aura_volt_overcharge',
    name: 'Volt Overcharge Aura',
    heroId: 'volt',
    category: 'aura',
    rarity: 'LEGENDARY',
    price: 1400,
    accent: '#38bdf8',
    description: 'High-voltage arc-lightning field crackling across your lobby nameplate and spawn.',
  },
  {
    id: 'emote_pcworth_pro',
    name: 'PC Worth Pro Emote',
    heroId: null,
    category: 'emote',
    rarity: 'RARE',
    price: 450,
    accent: '#10b981',
    description: 'Holographic GG EZ rig-flex emote deployable in lobby chat and arena victories.',
  },
];
const STORE_ITEMS_BY_ID = new Map(STORE_ITEMS.map((item) => [item.id, item]));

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

const parsedDefaultDedicated = parseHostPort(DEFAULT_DEDICATED_ENDPOINT, DEDICATED_PORT_MIN);
if (parsedDefaultDedicated) {
  ALLOWED_RELAY_HOSTS.add(parsedDefaultDedicated.host.toLowerCase());
  ALLOWED_RELAY_PORTS.add(parsedDefaultDedicated.port);
}

// ============================================================================
// Persistent JSON Store (Accounts, Profiles, Friends, Store, Match History)
// ============================================================================

function computeRankTier(mmr) {
  const n = Number(mmr) || 1200;
  if (n < 900) return 'IRON';
  if (n < 1100) return 'BRONZE';
  if (n < 1300) return 'SILVER';
  if (n < 1500) return 'GOLD';
  if (n < 1700) return 'PLATINUM';
  if (n < 1900) return 'DIAMOND';
  return 'CHALLENGER';
}

function computeRankDisplay(mmr) {
  const n = Number(mmr) || 1200;
  const tier = computeRankTier(n);
  if (tier === 'CHALLENGER') return 'CHALLENGER';
  const baseMap = {
    IRON: 700,
    BRONZE: 900,
    SILVER: 1100,
    GOLD: 1300,
    PLATINUM: 1500,
    DIAMOND: 1700,
  };
  const offset = Math.max(0, n - (baseMap[tier] ?? 1100));
  const division = offset >= 150 ? 'I' : offset >= 100 ? 'II' : offset >= 50 ? 'III' : 'IV';
  return `${tier} ${division}`;
}

function createEmptyStore() {
  return {
    version: 2,
    meta: {
      jwtSecret: ENV_JWT_SECRET || crypto.randomBytes(32).toString('hex'),
      createdAt: Date.now(),
    },
    users: {},
    history: [],
    recordedMatches: {},
  };
}

let store = createEmptyStore();
let JWT_SECRET = ENV_JWT_SECRET || store.meta.jwtSecret;

function loadStoreFromDisk() {
  try {
    fs.mkdirSync(DATA_DIR, { recursive: true });
    if (fs.existsSync(STORE_FILE_PATH)) {
      const raw = fs.readFileSync(STORE_FILE_PATH, 'utf8');
      const parsed = JSON.parse(raw);
      if (parsed && typeof parsed === 'object') {
        store = {
          version: 2,
          meta: {
            jwtSecret:
              ENV_JWT_SECRET ||
              (parsed.meta && typeof parsed.meta.jwtSecret === 'string' && parsed.meta.jwtSecret) ||
              crypto.randomBytes(32).toString('hex'),
            createdAt: (parsed.meta && parsed.meta.createdAt) || Date.now(),
          },
          users: parsed.users && typeof parsed.users === 'object' ? parsed.users : {},
          history: Array.isArray(parsed.history) ? parsed.history : [],
          recordedMatches:
            parsed.recordedMatches && typeof parsed.recordedMatches === 'object'
              ? parsed.recordedMatches
              : {},
        };
      }
    }
    JWT_SECRET = ENV_JWT_SECRET || store.meta.jwtSecret;
    saveStoreToDisk();
  } catch (err) {
    console.error(`[store] Failed to load ${STORE_FILE_PATH}, starting fresh:`, err.message);
    store = createEmptyStore();
    JWT_SECRET = ENV_JWT_SECRET || store.meta.jwtSecret;
  }
}

function saveStoreToDisk() {
  try {
    fs.mkdirSync(DATA_DIR, { recursive: true });
    const serialized = JSON.stringify(store, null, 2);
    const tmpPath = `${STORE_FILE_PATH}.${process.pid}.tmp`;
    fs.writeFileSync(tmpPath, serialized, 'utf8');
    try {
      fs.renameSync(tmpPath, STORE_FILE_PATH);
    } catch {
      fs.writeFileSync(STORE_FILE_PATH, serialized, 'utf8');
      try {
        fs.unlinkSync(tmpPath);
      } catch {
        // ignore
      }
    }
  } catch (err) {
    console.error(`[store] Failed to persist ${STORE_FILE_PATH}:`, err.message);
  }
}

loadStoreFromDisk();

// ============================================================================
// Runtime State
// ============================================================================

const serverStartMs = Date.now();

/** Map<roomId, InternalRoom> */
const rooms = new Map();

/** Set<number> of currently reserved UDP ports */
const reservedPorts = new Set();

/** Set<WsRelaySession> of active WS-to-UDP relay sessions */
const activeRelays = new Set();

/** Map<playerId, Set<LobbyWsClient>> */
const lobbyClientsByPlayer = new Map();

/** Set<LobbyWsClient> */
const allLobbyClients = new Set();

/** Map<playerId, 'online' | 'in_queue' | 'champ_select' | 'in_game'> */
const playerStatusOverrides = new Map();

/** Ring buffers for live chat */
const globalChatHistory = [];
const matchChatHistory = new Map(); // Map<matchId, Array<ChatMsg>>
const MAX_CHAT_HISTORY = 50;

/**
 * Matchmaking & Champ Select state:
 * - matchmakingQueue: Map<playerId, QueueEntry> (both legacy & useChampSelect)
 * - matchmakingMatches: Map<playerId, MatchedEntry> (legacy rooms + v2 MATCH_START handoffs)
 * - champSelectSessions: Map<matchId, ChampSelectSession>
 * - playerChampSelectMap: Map<playerId, matchId>
 * - activeMatches: Map<matchId, ActiveMatchRecord>
 * - allocatingBuckets: Set<bucketKey>
 */
const matchmakingQueue = new Map();
const matchmakingMatches = new Map();
const champSelectSessions = new Map();
const playerChampSelectMap = new Map();
const activeMatches = new Map();
const allocatingBuckets = new Set();
const bucketPopTimers = new Map(); // Map<bucketKey, Timeout>

// ============================================================================
// Auth (PBKDF2 + HS256 Session JWT) & Exact HMAC-SHA256 Match Token Signer
// ============================================================================

function base64UrlEncode(input) {
  const buf = Buffer.isBuffer(input) ? input : Buffer.from(String(input), 'utf8');
  return buf.toString('base64').replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/g, '');
}

function base64UrlDecode(str) {
  if (typeof str !== 'string' || !str) return null;
  let b64 = str.replace(/-/g, '+').replace(/_/g, '/');
  while (b64.length % 4 !== 0) b64 += '=';
  try {
    return Buffer.from(b64, 'base64');
  } catch {
    return null;
  }
}

function timingSafeStringEqual(a, b) {
  if (typeof a !== 'string' || typeof b !== 'string') return false;
  const bufA = Buffer.from(a, 'utf8');
  const bufB = Buffer.from(b, 'utf8');
  if (bufA.length !== bufB.length) return false;
  return crypto.timingSafeEqual(bufA, bufB);
}

function hashPasswordPbkdf2(password) {
  const salt = crypto.randomBytes(16).toString('hex');
  const derived = crypto.pbkdf2Sync(String(password), salt, 100_000, 32, 'sha256').toString('hex');
  return `${salt}:${derived}`;
}

function verifyPasswordPbkdf2(password, storedHash) {
  if (typeof storedHash !== 'string' || !storedHash.includes(':')) return false;
  const [salt, expectedHex] = storedHash.split(':');
  if (!salt || !expectedHex) return false;
  try {
    const derived = crypto.pbkdf2Sync(String(password), salt, 100_000, 32, 'sha256').toString('hex');
    return timingSafeStringEqual(derived, expectedHex);
  } catch {
    return false;
  }
}

// ----------------------------------------------------------------------------
// Room passwords ("Host Custom Lobby"): only the pbkdf2 hash is kept on the room (room._passwordHash).
// Same "salt:hex" format as hashPasswordPbkdf2, but computed off the event loop (rooms re-send the
// password on register / heartbeat, and join-token checks it).
// ----------------------------------------------------------------------------
const ROOM_PASSWORD_RE = /^[A-Za-z0-9_.!@-]{4,24}$/;
const ROOM_PASSWORD_ERROR = 'Room password must be 4-24 letters, numbers or - _ . ! @';
const ROOM_PASSWORD_FAIL_WINDOW_MS = 60_000;
const ROOM_PASSWORD_MAX_FAILS = 5;
// `${clientIp}|${roomId}` -> timestamps of wrong tries within the window
const roomPasswordFailures = new Map();
let roomPasswordFailuresSweptAt = 0;

function pbkdf2HexAsync(password, salt) {
  return new Promise((resolve, reject) => {
    crypto.pbkdf2(String(password), salt, 100_000, 32, 'sha256', (err, key) =>
      err ? reject(err) : resolve(key.toString('hex'))
    );
  });
}

async function hashRoomPassword(password) {
  const salt = crypto.randomBytes(16).toString('hex');
  return `${salt}:${await pbkdf2HexAsync(password, salt)}`;
}

async function verifyRoomPassword(password, storedHash) {
  if (typeof password !== 'string' || !password) return false;
  if (typeof storedHash !== 'string' || !storedHash.includes(':')) return false;
  const [salt, expectedHex] = storedHash.split(':');
  if (!salt || !expectedHex) return false;
  try {
    return timingSafeStringEqual(await pbkdf2HexAsync(password, salt), expectedHex);
  } catch {
    return false;
  }
}

// Read the optional `password` field of a room request body.
// present=false: key absent (keep whatever the room has); password '' = open room; ok=false = invalid.
function readRoomPasswordField(body) {
  if (!body || typeof body !== 'object' || !Object.prototype.hasOwnProperty.call(body, 'password')) {
    return { present: false, ok: true, password: '' };
  }
  const raw = body.password;
  if (raw === undefined || raw === null || raw === '') return { present: true, ok: true, password: '' };
  if (typeof raw !== 'string' || !ROOM_PASSWORD_RE.test(raw)) return { present: true, ok: false, password: '' };
  return { present: true, ok: true, password: raw };
}

// Lock for a register / heartbeat. Those routes are unauthenticated (anyone can read a roomId from the list),
// so the lock of an EXISTING room is fixed: it can never be cleared, changed or added there. A new room
// (lobby restarted / room pruned) takes the sent password. proved=true when the caller re-sent the current
// password (the real host always does); only then may a register move the room's endpoint. The reply is the
// same either way (no password-guessing oracle), and these replies never reveal a locked room's endpoint.
async function resolveRoomPasswordForUpdate(field, existingRoom) {
  if (!existingRoom) {
    return { hash: field.password ? await hashRoomPassword(field.password) : null, proved: false };
  }
  const current =
    typeof existingRoom._passwordHash === 'string' && existingRoom._passwordHash ? existingRoom._passwordHash : null;
  if (!current) return { hash: null, proved: false };
  const proved = Boolean(field.password) && (await verifyRoomPassword(field.password, current));
  return { hash: current, proved };
}

function sweepRoomPasswordFailures(now) {
  if (now - roomPasswordFailuresSweptAt < 10_000) return;
  roomPasswordFailuresSweptAt = now;
  for (const [key, list] of roomPasswordFailures) {
    const fresh = list.filter((t) => now - t < ROOM_PASSWORD_FAIL_WINDOW_MS);
    if (fresh.length) roomPasswordFailures.set(key, fresh);
    else roomPasswordFailures.delete(key);
  }
}

function roomPasswordFailureCount(key, now) {
  sweepRoomPasswordFailures(now);
  const list = roomPasswordFailures.get(key);
  if (!list) return 0;
  const fresh = list.filter((t) => now - t < ROOM_PASSWORD_FAIL_WINDOW_MS);
  if (fresh.length) roomPasswordFailures.set(key, fresh);
  else roomPasswordFailures.delete(key);
  return fresh.length;
}

function recordRoomPasswordFailure(key, now) {
  const list = roomPasswordFailures.get(key) || [];
  list.push(now);
  roomPasswordFailures.set(key, list);
}

function signSessionJwt(user) {
  const nowSec = Math.floor(Date.now() / 1000);
  const headerB64 = base64UrlEncode(JSON.stringify({ alg: 'HS256', typ: 'JWT' }));
  const payloadB64 = base64UrlEncode(
    JSON.stringify({
      sub: user.playerId,
      username: user.username,
      isGuest: Boolean(user.isGuest),
      iat: nowSec,
      exp: nowSec + JWT_TTL_SEC,
    })
  );
  const signingInput = `${headerB64}.${payloadB64}`;
  const sig = crypto
    .createHmac('sha256', JWT_SECRET)
    .update(signingInput, 'utf8')
    .digest();
  return `${signingInput}.${base64UrlEncode(sig)}`;
}

function verifySessionJwt(token) {
  if (typeof token !== 'string' || !token.trim()) return null;
  const parts = token.trim().split('.');
  if (parts.length !== 3) return null;
  const [headerB64, payloadB64, sigB64] = parts;
  const signingInput = `${headerB64}.${payloadB64}`;
  const expectedSigB64 = base64UrlEncode(
    crypto.createHmac('sha256', JWT_SECRET).update(signingInput, 'utf8').digest()
  );
  if (!timingSafeStringEqual(sigB64, expectedSigB64)) return null;

  const payloadBuf = base64UrlDecode(payloadB64);
  if (!payloadBuf) return null;
  try {
    const payload = JSON.parse(payloadBuf.toString('utf8'));
    if (!payload || typeof payload !== 'object' || !payload.sub) return null;
    const nowSec = Math.floor(Date.now() / 1000);
    if (typeof payload.exp === 'number' && payload.exp < nowSec) return null;
    return payload;
  } catch {
    return null;
  }
}

function extractBearerToken(req, urlObj = null) {
  const authHeader = req && req.headers ? req.headers.authorization : '';
  if (typeof authHeader === 'string' && authHeader.trim()) {
    const match = authHeader.trim().match(/^Bearer\s+(.+)$/i);
    if (match) return match[1].trim();
  }
  if (urlObj && urlObj.searchParams) {
    const qTok = urlObj.searchParams.get('token');
    if (qTok && qTok.trim()) return qTok.trim();
  }
  return '';
}

function getAuthenticatedUser(req, urlObj = null) {
  const token = extractBearerToken(req, urlObj);
  if (!token) return null;
  const payload = verifySessionJwt(token);
  if (!payload) return null;
  const user = store.users[payload.sub];
  return user || null;
}

/**
 * EXACT HMAC-SHA256 Match Session Token Contract (matches C++ KWHmacAuth.h byte-for-byte):
 * - Canonical payload: `${matchId}|${playerId}|${heroId}|${team}|${expUnixSec}` (UTF-8)
 * - Signature: HMAC-SHA256(secret, payload) as 64 lowercase hex chars
 * - Token string: `${expUnixSec}.${sigHex}`
 */
function computeMatchHmacHex({ secret = KW_AUTH_SECRET, matchId, playerId, heroId, team, expUnixSec }) {
  const payload = `${matchId}|${playerId}|${heroId}|${Number(team)}|${Number(expUnixSec)}`;
  return crypto.createHmac('sha256', String(secret)).update(payload, 'utf8').digest('hex');
}

function signMatchToken({ matchId, playerId, heroId, team, secret = KW_AUTH_SECRET, ttlSec = MATCH_TOKEN_TTL_SEC }) {
  const expUnixSec = Math.floor(Date.now() / 1000) + ttlSec;
  const sigHex = computeMatchHmacHex({
    secret,
    matchId,
    playerId,
    heroId,
    team,
    expUnixSec,
  });
  return {
    matchToken: `${expUnixSec}.${sigHex}`,
    expUnixSec,
    sigHex,
  };
}

function verifyMatchToken(token, { secret = KW_AUTH_SECRET, matchId, playerId, heroId, team, nowUnixSec }) {
  if (typeof token !== 'string') return { ok: false, error: 'Missing token' };
  const dotIdx = token.indexOf('.');
  if (dotIdx <= 0 || dotIdx !== token.lastIndexOf('.')) {
    return { ok: false, error: 'Malformed token format' };
  }
  const expStr = token.slice(0, dotIdx);
  const sigHex = token.slice(dotIdx + 1);
  if (!/^\d+$/.test(expStr) || !/^[0-9a-f]{64}$/.test(sigHex)) {
    return { ok: false, error: 'Invalid token encoding' };
  }
  const expUnixSec = Number.parseInt(expStr, 10);
  const nowSec = Number.isFinite(nowUnixSec) ? nowUnixSec : Math.floor(Date.now() / 1000);
  if (expUnixSec + 30 < nowSec) {
    return { ok: false, error: 'Token expired' };
  }
  const expectedHex = computeMatchHmacHex({ secret, matchId, playerId, heroId, team, expUnixSec });
  if (!timingSafeStringEqual(sigHex, expectedHex)) {
    return { ok: false, error: 'Invalid signature' };
  }
  return { ok: true, expUnixSec };
}

// ============================================================================
// User & Profile Helpers
// ============================================================================

function sanitizeSingleLine(value, maxLen = 64) {
  if (typeof value !== 'string') return '';
  return value.replace(/[\r\n\t\0]/g, ' ').trim().slice(0, maxLen);
}

function sanitizeCliToken(value, maxLen = 64) {
  return sanitizeSingleLine(value, maxLen).replace(/["'`$\\;|&<>]/g, '');
}

function sanitizeRoomId(raw) {
  if (typeof raw !== 'string') return '';
  return raw.trim().replace(/[^A-Za-z0-9_-]/g, '').slice(0, 64);
}

function sanitizeUsername(raw) {
  if (typeof raw !== 'string') return '';
  return raw.replace(/[\r\n\t\0]/g, ' ').replace(/\s+/g, ' ').trim().slice(0, 24);
}

function generateRoomId() {
  return `kw-${crypto.randomBytes(4).toString('hex')}`;
}

function generateMatchId() {
  return `m-${crypto.randomBytes(5).toString('hex')}`;
}

function findUserByUsername(username) {
  const target = sanitizeUsername(username).toLowerCase();
  if (!target) return null;
  for (const user of Object.values(store.users)) {
    if (user && user.usernameLower === target) return user;
  }
  return null;
}

function createUserRecord({ username, passwordHash = null, isGuest = false }) {
  const now = Date.now();
  const playerId = `${isGuest ? 'g' : 'u'}-${crypto.randomBytes(6).toString('hex')}`;
  const mmr = 1200;
  const user = {
    playerId,
    username,
    usernameLower: username.toLowerCase(),
    passwordHash,
    isGuest: Boolean(isGuest),
    level: 1,
    xp: 0,
    mmr,
    rankTier: computeRankTier(mmr),
    rank: computeRankDisplay(mmr),
    coins: 2500,
    ownedSkins: [],
    friends: [],
    stats: {
      wins: 0,
      losses: 0,
      matches: 0,
      kills: 0,
      deaths: 0,
      assists: 0,
      totalGold: 0,
    },
    createdAt: now,
    updatedAt: now,
  };
  store.users[playerId] = user;
  saveStoreToDisk();
  return user;
}

function getEffectivePlayerStatus(playerId) {
  const clients = lobbyClientsByPlayer.get(playerId);
  const connected = Boolean(clients && clients.size > 0);
  if (playerChampSelectMap.has(playerId)) return 'champ_select';
  if (matchmakingQueue.has(playerId)) return 'in_queue';
  const override = playerStatusOverrides.get(playerId);
  if (override && (connected || override === 'in_game')) return override;
  return connected ? 'online' : 'offline';
}

function serializeFriend(friendUser) {
  if (!friendUser) return null;
  return {
    playerId: friendUser.playerId,
    username: friendUser.username,
    level: friendUser.level || 1,
    mmr: friendUser.mmr || 1200,
    rank: friendUser.rank || computeRankDisplay(friendUser.mmr || 1200),
    rankTier: friendUser.rankTier || computeRankTier(friendUser.mmr || 1200),
    status: getEffectivePlayerStatus(friendUser.playerId),
  };
}

function serializeUser(user) {
  if (!user) return null;
  const stats = user.stats || { wins: 0, losses: 0, matches: 0, kills: 0, deaths: 0, assists: 0, totalGold: 0 };
  const matches = stats.matches || (stats.wins || 0) + (stats.losses || 0);
  const winRate = matches > 0 ? Math.round(((stats.wins || 0) / matches) * 100) : 0;
  const friendList = [];
  for (const fid of Array.isArray(user.friends) ? user.friends : []) {
    const f = store.users[fid];
    if (f) friendList.push(serializeFriend(f));
  }
  return {
    playerId: user.playerId,
    username: user.username,
    isGuest: Boolean(user.isGuest),
    level: user.level || 1,
    xp: user.xp || 0,
    mmr: user.mmr || 1200,
    rank: user.rank || computeRankDisplay(user.mmr || 1200),
    rankTier: user.rankTier || computeRankTier(user.mmr || 1200),
    coins: Number.isFinite(user.coins) ? user.coins : 2500,
    ownedSkins: Array.isArray(user.ownedSkins) ? [...user.ownedSkins] : [],
    friends: friendList,
    status: getEffectivePlayerStatus(user.playerId),
    stats: {
      wins: stats.wins || 0,
      losses: stats.losses || 0,
      matches,
      kills: stats.kills || 0,
      deaths: stats.deaths || 0,
      assists: stats.assists || 0,
      totalGold: stats.totalGold || 0,
      winRate,
    },
    createdAt: user.createdAt,
  };
}

function getPlayerHistory(playerId, limit = 50) {
  return store.history
    .filter((entry) => entry && entry.playerId === playerId)
    .sort((a, b) => (b.playedAt || 0) - (a.playedAt || 0))
    .slice(0, limit);
}

// ============================================================================
// Network / Host / Path Helpers
// ============================================================================

function normalizeRemoteIp(req) {
  const xff = req && req.headers ? req.headers['x-forwarded-for'] : '';
  let ip = '';
  if (typeof xff === 'string' && xff.trim()) {
    ip = xff.split(',')[0].trim();
  } else if (req && req.socket && req.socket.remoteAddress) {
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
  const fwdHost = req && req.headers ? req.headers['x-forwarded-host'] : '';
  if (typeof fwdHost === 'string' && fwdHost.trim()) {
    return fwdHost.split(',')[0].trim();
  }
  if (req && req.headers && typeof req.headers.host === 'string' && req.headers.host.trim()) {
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
  const fwdProto = String((req && req.headers && req.headers['x-forwarded-proto']) || '')
    .split(',')[0]
    .trim()
    .toLowerCase();
  const isTls = fwdProto === 'https' || Boolean(req && req.socket && req.socket.encrypted);
  const scheme = isTls ? 'wss' : 'ws';
  const hostHeader = getEffectiveRequestHostHeader(req);
  return `${scheme}://${hostHeader}`;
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
        // use as-is
      }
    }
    return wsBase;
  }
  const wsOrigin = getEffectiveWsOrigin(req);
  return BASE_PATH ? `${wsOrigin}${BASE_PATH}` : wsOrigin;
}

function getEffectiveRelayHost(req) {
  if (PUBLIC_ORIGIN_ENV) {
    try {
      const parsed = new URL(PUBLIC_ORIGIN_ENV);
      const existingPath = (parsed.pathname || '').replace(/\/+$/, '');
      const mount = existingPath && existingPath !== '/' ? existingPath : BASE_PATH;
      return `${parsed.host}${mount}`;
    } catch {
      // fall through
    }
  }
  const hostHeader = getEffectiveRequestHostHeader(req);
  return `${hostHeader}${BASE_PATH}`;
}

function getInternalApiUrl() {
  if (KW_ONLINE_API_INTERNAL) return KW_ONLINE_API_INTERNAL;
  return `http://127.0.0.1:${PORT}${BASE_PATH}`;
}

function isRelayTargetAllowed(host, port) {
  if (!host || !Number.isInteger(port)) return false;
  const lowerHost = host.toLowerCase();
  if (!ALLOWED_RELAY_HOSTS.has(lowerHost)) return false;
  const inRange = port >= DEDICATED_PORT_MIN && port <= DEDICATED_PORT_MAX;
  return inRange || ALLOWED_RELAY_PORTS.has(port);
}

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
  } else if (PUBLIC_HOST_ENV && parsed.host.toLowerCase() === PUBLIC_HOST_ENV.toLowerCase()) {
    targetHost = WS_RELAY_TARGET_HOST_ENV || '127.0.0.1';
  }

  if (!isRelayTargetAllowed(targetHost, parsed.port)) {
    return null;
  }
  const normalizedHost =
    targetHost === '::1' || targetHost.toLowerCase() === 'localhost' ? '127.0.0.1' : targetHost;
  return `${normalizedHost}:${parsed.port}`;
}

function buildWsRelayUrl(req, relayTarget) {
  if (!relayTarget) return '';
  const wsBase = getEffectiveWsBaseUrl(req);
  return `${wsBase}/udp?to=${encodeURIComponent(relayTarget)}`;
}

function resolveUeMapPath(mapName) {
  const clean = sanitizeSingleLine(mapName || 'L_Arena', 128);
  if (clean.startsWith('/Game/')) return clean;
  const shortName = extractShortMapName(clean);
  return MAP_SHORT_TO_UE_PATH.get(shortName) || `/Game/KachiWars/Maps/${shortName}`;
}

function extractShortMapName(mapName) {
  const clean = sanitizeSingleLine(mapName || 'L_Arena', 128);
  if (!clean) return 'L_Arena';
  const lastSlash = clean.lastIndexOf('/');
  const leaf = lastSlash >= 0 ? clean.slice(lastSlash + 1) : clean;
  const dot = leaf.indexOf('.');
  const raw = dot > 0 ? leaf.slice(0, dot) : leaf;
  const low = raw.toLowerCase();
  if (low.includes('tropical') || low.includes('unite')) return 'L_Arena_Tropical';
  if (low.includes('skybridge')) return 'L_Arena_Skybridge';
  if (low.includes('3lane')) return 'L_Arena_3Lane';
  return MAP_SHORT_TO_UE_PATH.has(raw) ? raw : 'L_Arena';
}

function getMapDisplayLabel(mapName) {
  return MAP_SHORT_TO_LABEL.get(extractShortMapName(mapName)) || 'Classic Coliseum';
}

function getEffectiveLobbyDistDir() {
  if (LOBBY_DIST_ENV) return path.resolve(LOBBY_DIST_ENV);
  try {
    if (fs.statSync(path.join(DEFAULT_LOBBY_DIST_DIR, 'index.html')).isFile()) {
      return DEFAULT_LOBBY_DIST_DIR;
    }
  } catch {
    // check docker fallback
  }
  try {
    if (fs.statSync(path.join(DOCKER_LOBBY_DIST_DIR, 'index.html')).isFile()) {
      return DOCKER_LOBBY_DIST_DIR;
    }
  } catch {
    // neither exists yet
  }
  return DEFAULT_LOBBY_DIST_DIR;
}

function isLobbyReady() {
  try {
    return fs.statSync(path.join(getEffectiveLobbyDistDir(), 'index.html')).isFile();
  } catch {
    return false;
  }
}

function isWasmReady() {
  try {
    return fs.statSync(path.join(WASM_DIST_DIR, 'index.html')).isFile();
  } catch {
    return false;
  }
}

function getDedicatedMode() {
  if (ORCHESTRATOR_MODE === 'process' && DEDICATED_SERVER_BIN) return 'spawn';
  if (ORCHESTRATOR_MODE === 'docker' && DEDICATED_DOCKER_IMAGE) return 'docker';
  if (ORCHESTRATOR_MODE === 'agones' && AGONES_ALLOCATOR_URL) return 'agones';
  if (WEBHOOK_READY) return 'webhook';
  if (DEFAULT_DEDICATED_ENDPOINT) return 'endpoint';
  return 'none';
}

function isDedicatedCapable() {
  if (ORCHESTRATOR_MODE === 'process' && Boolean(DEDICATED_SERVER_BIN)) return true;
  if (ORCHESTRATOR_MODE === 'docker' && Boolean(DEDICATED_DOCKER_IMAGE)) return true;
  if (ORCHESTRATOR_MODE === 'agones' && Boolean(AGONES_ALLOCATOR_URL)) return true;
  if (WEBHOOK_READY) return true;
  if (Boolean(DEFAULT_DEDICATED_ENDPOINT)) return true;
  return false;
}

// Public view of a room. A password-locked room hides how to reach it (connectEndpoint / wsRelayUrl are "")
// unless reveal=true: only for the room's creator (POST /api/rooms reply), a successful
// join-token, and players already in that room's match. room._passwordHash is never serialized.
function serializeRoom(room, req, { reveal = false } = {}) {
  const hasPassword = Boolean(room._passwordHash);
  const hidden = hasPassword && !reveal;
  const wsRelayUrl = hidden
    ? ''
    : room._relayTarget
      ? buildWsRelayUrl(req, room._relayTarget)
      : room.wsRelayUrl || '';
  return {
    roomId: room.roomId,
    roomName: room.roomName,
    hostName: room.hostName,
    connectEndpoint: hidden ? '' : room.connectEndpoint,
    wsRelayUrl,
    hasPassword,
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
    requireAuthToken: Boolean(room.requireAuthToken),
    matchId: room.matchId || null,
    orchestrator: room.orchestrator || null,
    updatedAt: room.updatedAt,
  };
}

// ============================================================================
// Pluggable Dedicated Server Orchestrator (none | endpoint | process | docker | agones | webhook)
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

function stopDockerContainer(containerName) {
  if (!containerName) return;
  try {
    console.log(`[orchestrator:docker] Stopping container ${containerName}`);
    const child = spawn('docker', ['rm', '-f', containerName], {
      stdio: 'ignore',
      windowsHide: true,
    });
    child.on('error', () => {});
  } catch {
    // ignore
  }
}

function cleanupRoomResources(room, roomId) {
  if (!room) return;
  if (room._spawnedPort) reservedPorts.delete(room._spawnedPort);
  if (room._proc) killChildProcess(room._proc, roomId);
  if (room._dockerContainerName) stopDockerContainer(room._dockerContainerName);
  if (room._webhookMatchId) stopWebhookMatch(room._webhookMatchId);
}

// Rooms recently released by idle/empty cleanup (roomId -> expiresAt) so a dying match host's
// late register/heartbeat cannot resurrect a zombie room during teardown.
const recentlyReleasedRooms = new Map();
const RECENTLY_RELEASED_TTL_MS = 180_000;
// Always-on self-registered rooms (the permanent match host) are never auto-closed when empty; the host resets
// itself to the lobby, and closing it would only hide it from the room list until its next register.
const ALWAYS_ON_ROOM_IDS = new Set(
  String(process.env.ALWAYS_ON_ROOM_IDS ?? 'kw-ded-7777')
    .split(',')
    .map((id) => id.trim())
    .filter(Boolean)
);

function pruneStaleRooms() {
  const now = Date.now();
  for (const [rid, exp] of recentlyReleasedRooms.entries()) {
    if (exp <= now) recentlyReleasedRooms.delete(rid);
  }
  for (const [roomId, room] of rooms.entries()) {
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
      cleanupRoomResources(room, roomId);
      continue;
    }

    const isSpawnedHost = Boolean(
      (WEBHOOK_READY && room._webhookMatchId) || room._dockerContainerName || room._proc
    );
    const isAutoClosableEmptyLobby =
      isSpawnedHost ||
      room.orchestrator === 'listen' ||
      (room.orchestrator === 'self-registered' && Boolean(room.matchId) && !ALWAYS_ON_ROOM_IDS.has(roomId));
    if (isAutoClosableEmptyLobby && isWebhookRoomIdle(room, now)) {
      const idleSec = Math.round((now - room._lastOccupiedAt) / 1000);
      if (WEBHOOK_READY && room._webhookMatchId) {
        console.log(
          `[orchestrator:webhook] Releasing idle room ${roomId} match=${room._webhookMatchId} (no players for ${idleSec} s)`
        );
      } else if (room._dockerContainerName || room._proc) {
        const hostTag = room._dockerContainerName
          ? `docker=${room._dockerContainerName}`
          : `proc pid=${room._proc?.pid || '?'}`;
        console.log(
          `[orchestrator] Releasing idle room ${roomId} (${hostTag}, no players for ${idleSec} s)`
        );
      } else {
        console.log(
          `[rooms] Closing empty online lobby ${roomId} (${room.orchestrator}, no human players for ${idleSec} s)`
        );
      }
      recentlyReleasedRooms.set(roomId, now + RECENTLY_RELEASED_TTL_MS);
      openRoomRosters.delete(roomId);
      rooms.delete(roomId);
      cleanupRoomResources(room, roomId);
    }
  }
}

// Auto-closable rooms (webhook / docker / process / listen / matchId-bound): playerCount 0 and no live slot
// reservations for DEDICATED_EMPTY_CLOSE_MS once a player has been in the room (or shorter once phase === 'ENDED'),
// else DEDICATED_IDLE_RELEASE_MS. Occupied rooms refresh _lastOccupiedAt here as well.
function isWebhookRoomIdle(room, now) {
  if (!Number.isFinite(room._lastOccupiedAt)) room._lastOccupiedAt = now;
  if ((Number(room.playerCount) || 0) > 0) room._hadPlayers = true;
  if ((Number(room.playerCount) || 0) > 0 || roomReservedSlots(room) > 0) {
    room._lastOccupiedAt = now;
    return false;
  }
  const isEnded = String(room.phase || '').toUpperCase() === 'ENDED';
  const limit = isEnded
    ? Math.min(DEDICATED_EMPTY_CLOSE_MS, 10_000)
    : room._hadPlayers
      ? DEDICATED_EMPTY_CLOSE_MS
      : DEDICATED_IDLE_RELEASE_MS;
  return now - room._lastOccupiedAt > limit;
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
  matchId,
  roomName,
  mapName,
  port,
  teamSize,
  killLimit,
  fillBots,
  connectEndpoint,
  requireAuthToken = false,
  roomPassword = '',
}) {
  const mapPath = resolveUeMapPath(mapName);
  const safeRoomName = sanitizeCliToken(roomName, 48) || roomId;
  const safeMatchId = sanitizeCliToken(matchId || roomId, 64) || roomId;
  const internalApiUrl = getInternalApiUrl();

  const args = [
    mapPath,
    '-log',
    `-Port=${port}`,
    '-KWOnline=1',
    '-KWLobby=1',
    '-KWDedicatedServer',
    `-KWTeamSize=${teamSize}`,
    `-KWKillLimit=${killLimit}`,
    `-KWFillBots=${fillBots ? 1 : 0}`,
    `-KWApiUrl=${internalApiUrl}`,
    `-KWOnlineApi=${internalApiUrl}`,
    `-KWMatchId=${safeMatchId}`,
    `-KWAuthSecret=${KW_AUTH_SECRET}`,
    ...(requireAuthToken ? ['-KWRequireAuthToken=1'] : []),
    // Validated by ROOM_PASSWORD_RE (no spaces / quotes). Never logged: the spawn log below prints no args.
    ...(roomPassword ? [`-KWRoomPass=${roomPassword}`] : []),
    `-KWRoomId=${roomId}`,
    `-KWRoomName=${safeRoomName}`,
    `-KWPublicEndpoint=${connectEndpoint}`,
    ...DEDICATED_SERVER_EXTRA_ARGS,
  ];

  console.log(
    `[orchestrator:process] Spawning room=${roomId} match=${safeMatchId} port=${port}${roomPassword ? ' (password-locked)' : ''}: ${DEDICATED_SERVER_BIN}`
  );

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
      if (text && /Error|Fatal|Listening|KWOnline|Lobby|PreLogin/i.test(text)) {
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

function spawnDedicatedDockerContainer({
  matchId,
  roomId,
  mapName,
  port,
  teamSize,
  killLimit,
  fillBots,
  requireAuthToken = false,
  roomPassword = '',
}) {
  return new Promise((resolve) => {
    const safeMatchId = sanitizeRoomId(matchId || roomId) || generateMatchId();
    const containerName = `kw-match-${safeMatchId}`;
    const mapPath = resolveUeMapPath(mapName);
    const internalApiUrl = getInternalApiUrl();

    const dockerArgs = [
      'run',
      '-d',
      '--rm',
      '--name',
      containerName,
      `--cpus=${DEDI_CPUS}`,
      `--memory=${DEDI_MEM}`,
      '-p',
      `${port}:${port}/udp`,
      '-e',
      `GAME_PORT=${port}`,
      '-e',
      `MAP_PATH=${mapPath}`,
      '-e',
      `KW_MATCH_ID=${safeMatchId}`,
      '-e',
      `KW_AUTH_SECRET=${KW_AUTH_SECRET}`,
      ...(requireAuthToken ? ['-e', 'KW_EXTRA_ARGS=-KWRequireAuthToken=1'] : []),
      // The container entrypoint turns KW_ROOM_PASS into -KWRoomPass. Passed as "-e KW_ROOM_PASS" (value taken
      // from the docker CLI's own env below) so the plaintext never shows up on a command line or in a log.
      ...(roomPassword ? ['-e', 'KW_ROOM_PASS'] : []),
      '-e',
      `KW_ONLINE_API=${internalApiUrl}`,
      '-e',
      `KW_TEAM_SIZE=${teamSize}`,
      '-e',
      `KW_KILL_LIMIT=${killLimit}`,
      '-e',
      `KW_FILL_BOTS=${fillBots ? 1 : 0}`,
      DEDICATED_DOCKER_IMAGE,
    ];

    console.log(
      `[orchestrator:docker] Launching ${containerName} (port=${port}, image=${DEDICATED_DOCKER_IMAGE}${roomPassword ? ', password-locked' : ''})`
    );

    let stdout = '';
    let stderr = '';
    const child = spawn('docker', dockerArgs, {
      stdio: ['ignore', 'pipe', 'pipe'],
      windowsHide: true,
      ...(roomPassword ? { env: { ...process.env, KW_ROOM_PASS: roomPassword } } : {}),
    });

    child.stdout.on('data', (chunk) => {
      stdout += chunk.toString('utf8');
    });
    child.stderr.on('data', (chunk) => {
      stderr += chunk.toString('utf8');
    });
    child.on('error', (err) => {
      resolve({ ok: false, error: `Docker spawn error: ${err.message}` });
    });
    child.on('exit', (code) => {
      if (code === 0) {
        resolve({
          ok: true,
          containerName,
          containerId: stdout.trim().slice(0, 64),
        });
      } else {
        resolve({
          ok: false,
          error: `docker run exited with code ${code}: ${stderr.trim() || stdout.trim()}`.slice(0, 300),
        });
      }
    });
  });
}

async function allocateAgonesGameServer({ matchId, mapName }) {
  if (!AGONES_ALLOCATOR_URL) {
    return { ok: false, error: 'AGONES_ALLOCATOR_URL is not configured' };
  }
  const controller = new AbortController();
  const timeout = setTimeout(() => controller.abort(), 10_000);
  timeout.unref();

  try {
    const headers = { 'Content-Type': 'application/json' };
    if (AGONES_AUTH_TOKEN) {
      headers.Authorization = `Bearer ${AGONES_AUTH_TOKEN}`;
    }
    const payload = {
      namespace: AGONES_NAMESPACE,
      gameServerSelectors: [
        {
          matchLabels: {
            'agones.dev/fleet': AGONES_FLEET,
          },
        },
      ],
      metadata: {
        labels: {
          'kachiwars.gg/match-id': sanitizeRoomId(matchId) || 'match',
        },
        annotations: {
          'kachiwars.gg/map': extractShortMapName(mapName || 'L_Arena'),
        },
      },
    };

    const resp = await fetch(AGONES_ALLOCATOR_URL, {
      method: 'POST',
      headers,
      body: JSON.stringify(payload),
      signal: controller.signal,
    });
    const text = await resp.text();
    if (!resp.ok) {
      return { ok: false, error: `Agones allocator HTTP ${resp.status}: ${text.slice(0, 200)}` };
    }
    const data = JSON.parse(text);
    const statusObj = data.status || data;
    const address = statusObj.address || '';
    const ports = Array.isArray(statusObj.ports) ? statusObj.ports : [];
    const gamePort = ports.length > 0 ? Number(ports[0].port) : 0;
    if (!address || !Number.isInteger(gamePort) || gamePort < 1 || gamePort > 65535) {
      return { ok: false, error: 'Agones allocation response missing address or port' };
    }
    // Allow WS-to-UDP relay to reach this dynamically allocated Agones pod
    ALLOWED_RELAY_HOSTS.add(address.toLowerCase());
    ALLOWED_RELAY_PORTS.add(gamePort);
    return {
      ok: true,
      address,
      port: gamePort,
      gameServerName: statusObj.gameServerName || '',
      connectEndpoint: `${address}:${gamePort}`,
    };
  } catch (err) {
    return { ok: false, error: `Agones allocation failed: ${err.message}` };
  } finally {
    clearTimeout(timeout);
  }
}

// ---------------------------------------------------------------------------
// Webhook orchestrator client (spawner agent on the host, signed HTTP)
// Every request except GET /healthz carries X-KW-Timestamp (unix seconds) and
// X-KW-Signature = hex HMAC-SHA256(secret, `${timestamp}.${METHOD}.${pathWithQuery}.${rawBody}`)
// (METHOD upper-case, path as sent incl. any URL base path, rawBody "" for GET / DELETE).
// Never log: the secret, signatures, or the roomPass in the POST body.
// ---------------------------------------------------------------------------

const WEBHOOK_UNREACHABLE_ERROR = 'Match host service is not reachable. Try again shortly.';
const WEBHOOK_BUSY_ERROR = 'All match hosts are busy. Try again in a few minutes.';
// Match ids with a POST /v1/matches in flight (the reconcile loop must not treat them as orphans)
const webhookPendingMatchIds = new Set();
// DELETEs still running (shutdown waits for them, bounded by its exit timer)
const webhookPendingDeletes = new Set();
// Orphan match id -> first time the reconcile loop saw it without a room (fallback age when startedAt is unusable)
const webhookOrphanFirstSeen = new Map();

function describeFetchError(err) {
  if (!err) return 'unknown error';
  if (err.name === 'AbortError' || err.name === 'TimeoutError') return `timeout after ${DEDICATED_WEBHOOK_TIMEOUT_MS} ms`;
  const code = err.cause && (err.cause.code || err.cause.name);
  return sanitizeSingleLine(String(code || err.message || err.name || 'network error'), 120);
}

async function callDedicatedWebhook(method, apiPath, bodyObj) {
  const rawBody = bodyObj === undefined ? '' : JSON.stringify(bodyObj);
  const timestamp = String(Math.floor(Date.now() / 1000));
  const verb = String(method).toUpperCase();
  // Sign the path exactly as it goes on the wire (incl. any base path of DEDICATED_WEBHOOK_URL), so the agent
  // can bind the signature to method + path and a captured GET cannot be replayed as a DELETE.
  let target;
  try {
    target = new URL(`${DEDICATED_WEBHOOK_URL}${apiPath}`);
  } catch {
    return { reachable: false, status: 0, data: null, error: 'invalid webhook URL' };
  }
  const pathWithQuery = `${target.pathname}${target.search}`;
  const signature = crypto
    .createHmac('sha256', DEDICATED_WEBHOOK_SECRET)
    .update(`${timestamp}.${verb}.${pathWithQuery}.${rawBody}`)
    .digest('hex');
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), DEDICATED_WEBHOOK_TIMEOUT_MS);
  timer.unref();
  try {
    const headers = {
      'X-KW-Timestamp': timestamp,
      'X-KW-Signature': signature,
      Accept: 'application/json',
    };
    if (rawBody) headers['Content-Type'] = 'application/json';
    const resp = await fetch(target, {
      method: verb,
      headers,
      body: rawBody || undefined,
      signal: controller.signal,
    });
    const text = await resp.text();
    let data = null;
    try {
      data = text ? JSON.parse(text) : null;
    } catch {
      data = null;
    }
    return { reachable: true, status: resp.status, data };
  } catch (err) {
    return { reachable: false, status: 0, data: null, error: describeFetchError(err) };
  } finally {
    clearTimeout(timer);
  }
}

function webhookReplyError(data) {
  return data && typeof data.error === 'string' ? sanitizeSingleLine(data.error, 200) : '';
}

async function startWebhookMatch({
  matchId,
  roomId,
  roomName,
  mapName,
  teamSize,
  killLimit,
  fillBots,
  requireAuthToken = false,
  roomPassword = '',
}) {
  // The match / auth secret is NOT sent (the agent has its own copy); roomPass only travels in this body.
  const payload = {
    matchId,
    roomId,
    roomName,
    mapPath: resolveUeMapPath(mapName),
    teamSize,
    killLimit,
    fillBots: Boolean(fillBots),
    requireAuthToken: Boolean(requireAuthToken),
    roomPass: roomPassword || '',
  };
  console.log(
    `[orchestrator:webhook] Requesting match host room=${roomId} match=${matchId}${roomPassword ? ' (password-locked)' : ''}`
  );
  webhookPendingMatchIds.add(matchId);
  let res;
  try {
    res = await callDedicatedWebhook('POST', '/v1/matches', payload);
  } finally {
    webhookPendingMatchIds.delete(matchId);
  }

  if (!res.reachable) {
    console.error(`[orchestrator:webhook] Match host service unreachable for match=${matchId} (${res.error})`);
    // A timed-out POST may still be queued / running on the agent: cancel it (idempotent, runs after the start
    // in the agent's lock) so no unowned match host boots and self-registers as a room nobody created.
    stopWebhookMatch(matchId);
    return { ok: false, statusCode: 503, error: WEBHOOK_UNREACHABLE_ERROR };
  }
  const data = res.data;
  if (res.status >= 500 && res.status !== 503) stopWebhookMatch(matchId); // e.g. docker run timed out but went on
  if (res.status === 503) {
    const error = webhookReplyError(data) || WEBHOOK_BUSY_ERROR;
    console.warn(`[orchestrator:webhook] No free match host for match=${matchId}: ${error}`);
    return { ok: false, statusCode: 503, error };
  }
  if ((res.status !== 201 && res.status !== 200) || !data || data.ok !== true) {
    const error = webhookReplyError(data) || `Match host service error (HTTP ${res.status}).`;
    console.error(`[orchestrator:webhook] Start failed for match=${matchId}: HTTP ${res.status} ${error}`);
    return { ok: false, statusCode: 503, error };
  }

  const relayHost = typeof data.relayHost === 'string' ? data.relayHost.trim() : '';
  const relayPort = Number(data.relayPort);
  if (
    !relayHost ||
    relayHost.length > 253 ||
    !/^[A-Za-z0-9.-]+$/.test(relayHost) ||
    !Number.isInteger(relayPort) ||
    relayPort < 1 ||
    relayPort > 65535
  ) {
    console.error(`[orchestrator:webhook] Start reply for match=${matchId} has no valid relayHost / relayPort`);
    const agentMatchId = sanitizeRoomId(data.matchId) || matchId;
    stopWebhookMatch(agentMatchId);
    return { ok: false, statusCode: 503, error: 'Match host service sent an invalid reply. Try again shortly.' };
  }
  const parsedPublic = parseHostPort(typeof data.publicEndpoint === 'string' ? data.publicEndpoint : '', relayPort);
  const relayTarget = `${relayHost}:${relayPort}`;
  const connectEndpoint = parsedPublic ? `${parsedPublic.host}:${parsedPublic.port}` : relayTarget;
  const containerName = sanitizeSingleLine(typeof data.containerName === 'string' ? data.containerName : '', 128);

  // Allow the WS-to-UDP relay to reach this match host (same as Agones allocations)
  ALLOWED_RELAY_HOSTS.add(relayHost.toLowerCase());
  ALLOWED_RELAY_PORTS.add(relayPort);

  console.log(
    `[orchestrator:webhook] Match host started match=${matchId} container=${containerName || '?'} relay=${relayTarget}`
  );
  return {
    ok: true,
    matchId: sanitizeRoomId(data.matchId) || matchId,
    containerName,
    relayTarget,
    connectEndpoint,
  };
}

// Fire-and-forget DELETE (idempotent on the agent). Errors are logged briefly, never thrown.
function stopWebhookMatch(matchId) {
  const safeMatchId = sanitizeRoomId(matchId);
  if (!safeMatchId || !WEBHOOK_READY) return null;
  console.log(`[orchestrator:webhook] Stopping match host match=${safeMatchId}`);
  const p = callDedicatedWebhook('DELETE', `/v1/matches/${encodeURIComponent(safeMatchId)}`)
    .then((res) => {
      if (!res.reachable) {
        console.warn(`[orchestrator:webhook] Stop match=${safeMatchId} failed (${res.error}); the reconcile loop retries`);
      } else if (res.status < 200 || res.status >= 300) {
        console.warn(`[orchestrator:webhook] Stop match=${safeMatchId} answered HTTP ${res.status}`);
      }
    })
    .catch(() => {})
    .finally(() => webhookPendingDeletes.delete(p));
  webhookPendingDeletes.add(p);
  return p;
}

function parseWebhookStartedAt(raw) {
  if (typeof raw === 'number' && Number.isFinite(raw) && raw > 0) {
    return raw < 1e12 ? raw * 1000 : raw; // unix seconds or ms
  }
  if (typeof raw === 'string' && raw.trim()) {
    if (/^\d+(\.\d+)?$/.test(raw.trim())) return parseWebhookStartedAt(Number(raw.trim()));
    const t = Date.parse(raw);
    if (Number.isFinite(t)) return t;
  }
  return null;
}

// Stops match hosts the agent runs that no live room uses (orphans after a lobby restart / failed DELETE)
let webhookReconcileRunning = false;
async function reconcileWebhookMatches() {
  if (!WEBHOOK_READY || webhookReconcileRunning) return;
  webhookReconcileRunning = true;
  try {
    const res = await callDedicatedWebhook('GET', '/v1/matches');
    if (!res.reachable) {
      console.warn(`[orchestrator:webhook] Reconcile: match host service unreachable (${res.error})`);
      return;
    }
    if (res.status !== 200 || !res.data || !Array.isArray(res.data.matches)) {
      console.warn(`[orchestrator:webhook] Reconcile: unexpected reply HTTP ${res.status}`);
      return;
    }
    pruneStaleRooms();
    const live = new Set(webhookPendingMatchIds);
    const roomsByMatch = new Map();
    for (const room of rooms.values()) {
      for (const id of [room._webhookMatchId, room.matchId, room.roomId]) {
        if (!id) continue;
        live.add(id);
        if (!roomsByMatch.has(id)) roomsByMatch.set(id, room);
      }
    }
    const now = Date.now();
    const seen = new Set();
    for (const m of res.data.matches) {
      const matchId = sanitizeRoomId(m && m.matchId);
      if (!matchId) continue;
      seen.add(matchId);
      if (live.has(matchId)) {
        webhookOrphanFirstSeen.delete(matchId);
        // A dedi that re-registered after a lobby restart: adopt it so its room's cleanup stops the host
        const room = roomsByMatch.get(matchId);
        if (room && room.isDedicated && !room._webhookMatchId) {
          room._webhookMatchId = matchId;
          room._lastOccupiedAt = now; // the idle-release clock starts at adoption
          // After a lobby restart the in-memory relay allowlist no longer has this host, so the heartbeat-created
          // room got no relay target. Restore it, only for the container name the agent itself reports.
          const host = typeof m.containerName === 'string' ? m.containerName.trim().toLowerCase() : '';
          const ep = parseHostPort(room.connectEndpoint, 0);
          if (!room._relayTarget && host && /^[a-z0-9.-]{1,253}$/.test(host) && ep && ep.port > 0 && ep.host.toLowerCase() === host) {
            ALLOWED_RELAY_HOSTS.add(host);
            ALLOWED_RELAY_PORTS.add(ep.port);
            room._relayTarget = `${host}:${ep.port}`;
          }
        }
        continue;
      }
      if (!webhookOrphanFirstSeen.has(matchId)) webhookOrphanFirstSeen.set(matchId, now);
      const startedAt = parseWebhookStartedAt(m.startedAt);
      const ageMs = now - (startedAt !== null ? startedAt : webhookOrphanFirstSeen.get(matchId));
      if (ageMs < DEDICATED_BOOT_GRACE_MS) continue;
      console.log(`[orchestrator:webhook] Reconcile: stopping orphan match host match=${matchId}`);
      webhookOrphanFirstSeen.delete(matchId);
      stopWebhookMatch(matchId);
    }
    for (const id of Array.from(webhookOrphanFirstSeen.keys())) {
      if (!seen.has(id)) webhookOrphanFirstSeen.delete(id);
    }
  } catch (err) {
    console.warn(`[orchestrator:webhook] Reconcile failed: ${describeFetchError(err)}`);
  } finally {
    webhookReconcileRunning = false;
  }
}

async function createDedicatedRoom({
  req,
  matchId,
  roomName,
  hostName,
  mapName,
  teamSize,
  killLimit,
  maxPlayers,
  fillBots,
  hostClassId,
  protocolVersion,
  requireAuthToken = false,
  // Host Custom Lobby password: plaintext only travels to the spawned server; the room keeps the hash.
  roomPassword = '',
  passwordHash = null,
}) {
  const now = Date.now();
  const lockHash = roomPassword && passwordHash ? passwordHash : null;
  const safeHostName = sanitizeSingleLine(hostName || 'Dedicated Server', 32) || 'Dedicated Server';
  const safeRoomName =
    sanitizeSingleLine(roomName || safeHostName, 48) || safeHostName;
  const safeMapName = extractShortMapName(mapName || 'L_Arena');
  const safeTeamSize = clampInt(teamSize, 4, 1, 5);
  const safeKillLimit = clampInt(killLimit, 50, 5, 500);
  const safeMaxPlayers = clampInt(maxPlayers, safeTeamSize * 2, 2, 10);
  const safeFillBots = fillBots !== undefined ? Boolean(fillBots) : true;
  const safeHostClassId = normalizeHeroId(hostClassId || 'kachi', 'kachi');
  const safeProtocol = clampInt(protocolVersion, PROTOCOL_VERSION, 1, 999);
  const effectiveMatchId = sanitizeRoomId(matchId) || generateMatchId();

  // Mode 1: ORCHESTRATOR_MODE === 'process' (spawn local UE Dedicated Server binary)
  if (ORCHESTRATOR_MODE === 'process' && DEDICATED_SERVER_BIN) {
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
        matchId: effectiveMatchId,
        roomName: safeRoomName,
        mapName: safeMapName,
        port,
        teamSize: safeTeamSize,
        killLimit: safeKillLimit,
        fillBots: safeFillBots,
        connectEndpoint,
        requireAuthToken,
        roomPassword: lockHash ? roomPassword : '',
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
      matchId: effectiveMatchId,
      orchestrator: 'process',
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
      requireAuthToken: Boolean(requireAuthToken),
      updatedAt: now,
      _proc: child,
      _dockerContainerName: null,
      _spawnedPort: port,
      _bootGraceUntil: now + DEDICATED_BOOT_GRACE_MS,
      _lastOccupiedAt: now,
      _hadPlayers: false,
      _relayTarget: relayTarget,
      _passwordHash: lockHash,
    };
    rooms.set(roomId, room);
    return { ok: true, room };
  }

  // Mode 2: ORCHESTRATOR_MODE === 'docker' (ephemeral per-match Docker container)
  if (ORCHESTRATOR_MODE === 'docker' && DEDICATED_DOCKER_IMAGE) {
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

    const launch = await spawnDedicatedDockerContainer({
      matchId: effectiveMatchId,
      roomId,
      mapName: safeMapName,
      port,
      teamSize: safeTeamSize,
      killLimit: safeKillLimit,
      fillBots: safeFillBots,
      requireAuthToken,
      roomPassword: lockHash ? roomPassword : '',
    });
    if (!launch.ok) {
      reservedPorts.delete(port);
      return { ok: false, statusCode: 503, error: launch.error };
    }

    const room = {
      roomId,
      matchId: effectiveMatchId,
      orchestrator: 'docker',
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
      requireAuthToken: Boolean(requireAuthToken),
      updatedAt: now,
      _proc: null,
      _dockerContainerName: launch.containerName,
      _spawnedPort: port,
      _bootGraceUntil: now + DEDICATED_BOOT_GRACE_MS,
      _lastOccupiedAt: now,
      _hadPlayers: false,
      _relayTarget: relayTarget,
      _passwordHash: lockHash,
    };
    rooms.set(roomId, room);
    return { ok: true, room };
  }

  // Mode 3: ORCHESTRATOR_MODE === 'agones' (Kubernetes Agones GameServerAllocation)
  if (ORCHESTRATOR_MODE === 'agones' && AGONES_ALLOCATOR_URL) {
    // Room password: an Agones allocation picks an already-running fleet server and only carries labels /
    // annotations (readable cluster-wide), so the plaintext is NOT sent there. Locked Agones rooms are gated
    // by the lobby only (hidden endpoint + join-token check); in-game -KWRoomPass needs a fleet-side hook.
    const alloc = await allocateAgonesGameServer({
      matchId: effectiveMatchId,
      mapName: safeMapName,
    });
    if (!alloc.ok) {
      return { ok: false, statusCode: 503, error: alloc.error };
    }

    const roomId = generateRoomId();
    const relayTarget = computeRelayTargetForEndpoint(alloc.connectEndpoint, false);
    const wsRelayUrl = buildWsRelayUrl(req, relayTarget);

    const room = {
      roomId,
      matchId: effectiveMatchId,
      orchestrator: 'agones',
      roomName: safeRoomName,
      hostName: safeHostName,
      connectEndpoint: alloc.connectEndpoint,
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
      requireAuthToken: Boolean(requireAuthToken),
      updatedAt: now,
      _proc: null,
      _dockerContainerName: null,
      _spawnedPort: null,
      _bootGraceUntil: now + DEDICATED_BOOT_GRACE_MS,
      _relayTarget: relayTarget,
      _passwordHash: lockHash,
    };
    rooms.set(roomId, room);
    return { ok: true, room };
  }

  // Mode 3b: ORCHESTRATOR_MODE === 'webhook' (spawner agent on the host starts one match-host container)
  if (WEBHOOK_READY) {
    // roomId = matchId: the match host gets KW_MATCH_ID (its entrypoint uses KW_ROOM_ID or else KW_MATCH_ID as
    // -KWRoomId), so its self-registration (/api/rooms/register + heartbeats) lands on this pre-created room.
    const roomId = rooms.has(effectiveMatchId) ? generateRoomId() : effectiveMatchId;
    const launch = await startWebhookMatch({
      matchId: effectiveMatchId,
      roomId,
      roomName: safeRoomName,
      mapName: safeMapName,
      teamSize: safeTeamSize,
      killLimit: safeKillLimit,
      fillBots: safeFillBots,
      requireAuthToken,
      roomPassword: lockHash ? roomPassword : '',
    });
    if (!launch.ok) {
      return { ok: false, statusCode: launch.statusCode || 503, error: launch.error };
    }

    const relayTarget = launch.relayTarget;
    const wsRelayUrl = buildWsRelayUrl(req, relayTarget);
    const room = {
      roomId,
      matchId: effectiveMatchId,
      orchestrator: 'webhook',
      roomName: safeRoomName,
      hostName: safeHostName,
      connectEndpoint: launch.connectEndpoint,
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
      requireAuthToken: Boolean(requireAuthToken),
      updatedAt: Date.now(),
      _proc: null,
      _dockerContainerName: null,
      _webhookMatchId: launch.matchId,
      _webhookContainerName: launch.containerName,
      _spawnedPort: null,
      _bootGraceUntil: Date.now() + DEDICATED_BOOT_GRACE_MS,
      _lastOccupiedAt: Date.now(), // idle-release clock (see isWebhookRoomIdle)
      _relayTarget: relayTarget,
      _passwordHash: lockHash,
    };
    rooms.set(roomId, room);
    return { ok: true, room };
  }

  // Mode 4: Pre-running Default Dedicated Endpoint (ORCHESTRATOR_MODE = 'none' | 'endpoint')
  if (DEFAULT_DEDICATED_ENDPOINT) {
    // The single shared server never receives -KWRoomPass and its room is never released, so a lock here would
    // stick to the shared server for every later host. Refuse password rooms in this mode instead.
    if (lockHash) {
      return {
        ok: false,
        statusCode: 400,
        error: 'Password rooms are not available on this server yet. Host without a password.',
      };
    }
    let existingRoom = null;
    for (const r of rooms.values()) {
      if (r.isDedicated && r.connectEndpoint === DEFAULT_DEDICATED_ENDPOINT) {
        existingRoom = r;
        break;
      }
    }
    // The single shared server is someone's password-locked custom lobby: never reuse it for another
    // room / matchmaking (that would hand its endpoint out or drop the lock).
    if (existingRoom && existingRoom._passwordHash) {
      return {
        ok: false,
        statusCode: 409,
        error: 'The dedicated server is in use by a password-protected room.',
      };
    }
    if (existingRoom && existingRoom.mapName && extractShortMapName(existingRoom.mapName) !== safeMapName) {
      return {
        ok: false,
        statusCode: 503,
        error: `Dedicated server is currently running ${getMapDisplayLabel(existingRoom.mapName)}; ${getMapDisplayLabel(safeMapName)} is not available on this single-server host.`,
      };
    }
    // Room password: this server is already running, so the plaintext cannot be passed to it (no -KWRoomPass);
    // a locked room here is gated by the lobby only (hidden endpoint + join-token check).

    const roomId = existingRoom ? existingRoom.roomId : generateRoomId();
    const relayTarget = computeRelayTargetForEndpoint(DEFAULT_DEDICATED_ENDPOINT, false);
    const wsRelayUrl = buildWsRelayUrl(req, relayTarget);

    const room = {
      roomId,
      matchId: effectiveMatchId,
      orchestrator: 'endpoint',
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
      requireAuthToken: existingRoom ? Boolean(existingRoom.requireAuthToken) : false,
      updatedAt: now,
      _proc: null,
      _dockerContainerName: null,
      _spawnedPort: null,
      _bootGraceUntil: 0,
      _relayTarget: relayTarget,
      _passwordHash: lockHash,
      _reservations: existingRoom ? existingRoom._reservations : undefined,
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

// ============================================================================
// Real-Time LoL Lobby WebSocket Hub Helpers
// ============================================================================

function sendWsJson(client, obj) {
  if (!client || client.closed || client.socket.destroyed || !client.socket.writable) return;
  try {
    const buf = Buffer.from(JSON.stringify(obj), 'utf8');
    client.socket.write(encodeWsFrame(0x1, buf));
  } catch {
    client.close(1011, 'Write failed');
  }
}

function sendToPlayerWs(playerId, obj) {
  const set = lobbyClientsByPlayer.get(playerId);
  if (!set || set.size === 0) return false;
  for (const client of set) {
    sendWsJson(client, obj);
  }
  return true;
}

function broadcastLobbyWs(obj, excludeClient = null) {
  for (const client of allLobbyClients) {
    if (excludeClient && client === excludeClient) continue;
    sendWsJson(client, obj);
  }
}

function getOnlinePresenceList() {
  const list = [];
  for (const [playerId, clients] of lobbyClientsByPlayer.entries()) {
    if (!clients || clients.size === 0) continue;
    const first = clients.values().next().value;
    const user = store.users[playerId];
    list.push({
      playerId,
      username: (user && user.username) || first.username,
      rank: (user && user.rank) || 'SILVER II',
      rankTier: (user && user.rankTier) || 'SILVER',
      mmr: (user && user.mmr) || 1200,
      status: getEffectivePlayerStatus(playerId),
    });
  }
  list.sort((a, b) => a.username.localeCompare(b.username));
  return list;
}

function broadcastPresenceUpdate(changedPlayerId = null) {
  let changed = null;
  if (changedPlayerId) {
    const user = store.users[changedPlayerId];
    changed = {
      playerId: changedPlayerId,
      username: (user && user.username) || changedPlayerId,
      status: getEffectivePlayerStatus(changedPlayerId),
    };
  }
  broadcastLobbyWs({
    type: 'presence',
    players: getOnlinePresenceList(),
    changed,
    serverTime: Date.now(),
  });
}

function setPlayerPresence(playerId, status) {
  if (!playerId) return;
  if (status === 'offline') {
    playerStatusOverrides.delete(playerId);
  } else {
    playerStatusOverrides.set(playerId, status);
  }
  broadcastPresenceUpdate(playerId);
}

// ============================================================================
// Matchmaking Engine & Interactive Champ Select Sessions
// ============================================================================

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

// Queue size shown to a queued player. Without a dedicated server UE and LobbyWeb entries share a bucket
// but can never be matched together, so only entries of the same kind are counted.
function getQueueCountForEntry(entry) {
  const bucket = getBucketPlayers(entry.bucketKey);
  if (isDedicatedCapable()) return bucket.length;
  return bucket.filter((e) => Boolean(e.useChampSelect) === Boolean(entry.useChampSelect)).length;
}

// Open-room slot reservations: a slot handed out by matchmaking stays taken until the host's heartbeat
// reports the player (or the reservation expires), so a room cannot be overfilled between heartbeats.
const ROOM_RESERVATION_TTL_MS = 30_000;

function roomReservedSlots(room) {
  if (!room || !room._reservations) return 0;
  const now = Date.now();
  for (const [pid, exp] of room._reservations) {
    if (now >= exp) room._reservations.delete(pid);
  }
  return room._reservations.size;
}

function roomFreeSlots(room) {
  if (!room) return 0;
  return Math.max(0, room.maxPlayers - room.playerCount - roomReservedSlots(room));
}

function reserveRoomSlot(room, playerId) {
  if (!room || !playerId) return;
  if (!room._reservations) room._reservations = new Map();
  room._reservations.set(playerId, Date.now() + ROOM_RESERVATION_TTL_MS);
  room._lastOccupiedAt = Date.now(); // a player is on the way: restart the webhook idle-release clock
}

function releaseRoomReservations(room, count) {
  if (!room || !room._reservations || count <= 0) return;
  // Map keeps insertion order, so this releases the oldest reservations first
  for (const pid of [...room._reservations.keys()].slice(0, count)) room._reservations.delete(pid);
}

function getEntryProtocolVersion(entry) {
  const v = Number(entry && entry.protocolVersion);
  return Number.isFinite(v) && v > 0 ? v : PROTOCOL_VERSION;
}

// Can a legacy queue entry (or join request) with this protocol / dedicated requirement use this room?
// Rooms owned by an active champ-select match are token-gated for that match's players only.
function roomAcceptsQueueEntry(room, { protocolVersion = PROTOCOL_VERSION, requireDedicated = false } = {}) {
  if (!room) return false;
  // Password-locked custom lobbies are join-by-password only: never auto-picked by matchmaking / quickplay.
  if (room._passwordHash) return false;
  if (Number(room.protocolVersion) !== Number(protocolVersion)) return false;
  if (requireDedicated && (!room.isDedicated || !room._relayTarget)) return false;
  if (room.matchId && activeMatches.has(room.matchId)) return false;
  return true;
}

// A legacy entry can get a freshly allocated Dedicated Server only when this server can allocate one
// and the entry runs the same protocol as the server's own dedicated build.
function canAllocateDedicatedForEntry(entry) {
  return isDedicatedCapable() && getEntryProtocolVersion(entry) === PROTOCOL_VERSION;
}

function findCompatibleLobbyRoom({
  mapName,
  teamSize,
  protocolVersion = PROTOCOL_VERSION,
  requireDedicated = false,
}) {
  const cleanMap = extractShortMapName(mapName || 'L_Arena');
  const candidates = [];
  for (const room of rooms.values()) {
    if (String(room.phase || '').toUpperCase() !== 'LOBBY') continue;
    if (room.mapName !== cleanMap) continue;
    if (room.teamSize !== teamSize) continue;
    if (!roomAcceptsQueueEntry(room, { protocolVersion, requireDedicated })) continue;
    if (roomFreeSlots(room) <= 0) continue;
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
  // Must equal the dedicated server's -KWMatchId so its PreLogin accepts the signed KWToken.
  const signMatchId = String(room.matchId || room.roomId);
  const occupiedBefore = (Number(room.playerCount) || 0) + roomReservedSlots(room);
  const queueCount = Math.max(matchedCount, Math.min(room.maxPlayers, occupiedBefore + matchedCount));
  let nextSlot = occupiedBefore;
  for (const entry of entries) {
    matchmakingQueue.delete(entry.playerId);
    reserveRoomSlot(room, entry.playerId);
    const elapsedSec = Math.max(0, Math.round(((now - entry.joinedAt) / 1000) * 10) / 10);
    let team = null;
    let heroId = null;
    let matchToken = null;
    let tokenExpiresAt = null;
    if (room.isDedicated) {
      // UE team 0 = Red, 1 = Blue; alternate by slot order
      team = nextSlot % 2;
      nextSlot += 1;
      heroId = normalizeHeroId(entry.classId, 'kachi');
      const signed = signMatchToken({ matchId: signMatchId, playerId: entry.playerId, heroId, team });
      matchToken = signed.matchToken;
      tokenExpiresAt = signed.expUnixSec;
    }
    rememberOpenRoomPlayer(room, {
      playerId: entry.playerId,
      playerName: entry.playerName,
      heroId: heroId || normalizeHeroId(entry.classId, 'kachi'),
      team,
      signMatchId,
    });
    matchmakingMatches.set(entry.playerId, {
      mode: 'legacy',
      playerId: entry.playerId,
      matchId: signMatchId,
      team,
      heroId,
      matchToken,
      tokenExpiresAt,
      roomId: room.roomId,
      roomSnapshot: room,
      queueCount,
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

// The one body shape for every legacy status:'matched' reply (/join and /status).
function legacyMatchedBody(m, req) {
  const liveRoom = rooms.get(m.roomId) || m.roomSnapshot;
  return {
    ok: true,
    status: 'matched',
    queueCount: m.queueCount,
    targetPlayers: m.targetPlayers,
    elapsedSec: m.elapsedSec,
    message: m.message,
    room: liveRoom ? serializeRoom(liveRoom, req) : null,
    matchId: m.matchId != null ? String(m.matchId) : String((liveRoom && (liveRoom.matchId || liveRoom.roomId)) || ''),
    team: m.team === 0 || m.team === 1 ? m.team : null,
    heroId: m.heroId || null,
    matchToken: m.matchToken || null,
    tokenExpiresAt: Number.isFinite(m.tokenExpiresAt) ? m.tokenExpiresAt : null,
  };
}

// Reply body for a matchmakingMatches record: champ-select handoff, legacy 'matched', or 'unavailable'.
// An 'unavailable' record is single-use and is removed once reported.
function matchRecordReplyBody(m, req) {
  if (m.mode === 'champ_select') {
    // The client got the handoff over HTTP, so a lobby-socket reconnect must not replay it
    m.wsDelivered = true;
    return {
      ok: true,
      status: 'match_start',
      ...m.handoff,
      handoff: m.handoff,
      message: m.message,
    };
  }
  if (m.mode === 'unavailable') {
    matchmakingMatches.delete(m.playerId);
    return { ok: false, status: 'unavailable', error: m.error || 'No online game server is available.' };
  }
  return legacyMatchedBody(m, req);
}

// Drop a player's pending match record and hand back the open-room slot it reserved, if any.
function clearPlayerMatchRecord(playerId) {
  const m = matchmakingMatches.get(playerId);
  if (!m) return false;
  matchmakingMatches.delete(playerId);
  if (m.mode === 'legacy' && m.roomId) {
    const room = rooms.get(m.roomId);
    if (room && room._reservations) room._reservations.delete(playerId);
  }
  return true;
}

// ----------------------------------------------------------------------------
// Reconnect to a running match (GET /api/matchmaking/active, POST /api/matchmaking/abandon)
// ----------------------------------------------------------------------------
// Two sources say "this player belongs to that room's match":
//  - activeMatches   : champ-select / allocated matches (keyed by matchId)
//  - openRoomRosters : queue players matched straight into an open room (keyed by roomId). Kept apart from
//                      activeMatches because roomAcceptsQueueEntry() treats an activeMatches room as private.
const openRoomRosters = new Map();
// A match that never left the host's lobby is only offered for this long (covers allocation + loading).
const RECONNECT_PRESTART_WINDOW_MS = 10 * 60_000;
// A host that misses its heartbeats is pruned from the room list after ROOM_STALE_MS. Keep the reconnect
// record this long so a hiccup (or a host restart under the same room id) does not cost players their slot.
const RECONNECT_ROOM_MISSING_GRACE_MS = 3 * 60_000;

function forEachReconnectRecord(fn) {
  for (const [key, rec] of activeMatches.entries()) fn(activeMatches, key, rec);
  for (const [key, rec] of openRoomRosters.entries()) fn(openRoomRosters, key, rec);
}

// Follow one record's room: remember once the match went live, and forget the record when the room is gone or
// the host fell back to its lobby afterwards (everyone left / host reset without a result).
// Returns the room while the match can still be rejoined, otherwise null.
function trackReconnectRecord(collection, key, rec, now = Date.now()) {
  if (!rec || !rec.roomId) return null;
  if (collection === activeMatches && !rec.dedicatedAvailable) return null;
  const room = rooms.get(rec.roomId);
  if (!room) {
    // Not rejoinable while the room is unlisted, but only forgotten after the grace period
    if (!rec.roomMissingSince) rec.roomMissingSince = now;
    if (now - rec.roomMissingSince > RECONNECT_ROOM_MISSING_GRACE_MS) collection.delete(key);
    return null;
  }
  rec.roomMissingSince = 0;
  const phase = String(room.phase || 'LOBBY').toUpperCase();
  if (phase === 'ENDED') return null; // the result report (or the host reset) clears the record
  if (phase !== 'LOBBY') {
    rec.sawLive = true;
    return room;
  }
  if (rec.sawLive || now - rec.startedAt > RECONNECT_PRESTART_WINDOW_MS) {
    collection.delete(key);
    return null;
  }
  return room;
}

function sweepReconnectRecords() {
  const now = Date.now();
  forEachReconnectRecord((collection, key, rec) => trackReconnectRecord(collection, key, rec, now));
}

// The match this player belongs to, has not abandoned and can still rejoin, or null. A running match wins
// over one that is still in its lobby.
function findReconnectableMatch(playerId) {
  if (!playerId) return null;
  const now = Date.now();
  let best = null;
  forEachReconnectRecord((collection, key, rec) => {
    const me = rec.players.find((p) => p.playerId === playerId && !p.isBot);
    if (!me || me.abandoned) return;
    const room = trackReconnectRecord(collection, key, rec, now);
    if (!room) return;
    if (!best || (rec.sawLive && !best.rec.sawLive)) best = { rec, me, room };
  });
  return best;
}

// Give up this player's reconnect slots. liveToo=false only drops matches that have not started yet.
function abandonReconnectSlots(playerId, { matchId = '', liveToo = true } = {}) {
  let abandoned = 0;
  forEachReconnectRecord((collection, key, rec) => {
    if (matchId && rec.matchId !== matchId && key !== matchId) return;
    if (!liveToo && rec.sawLive) return;
    const me = rec.players.find((p) => p.playerId === playerId && !p.isBot);
    if (!me || me.abandoned) return;
    me.abandoned = true;
    abandoned += 1;
  });
  return abandoned;
}

// Queue players matched straight into an open room: remember who got which team / hero there.
function rememberOpenRoomPlayer(room, { playerId, playerName, heroId, team, signMatchId }) {
  const now = Date.now();
  let rec = openRoomRosters.get(room.roomId);
  if (rec && !trackReconnectRecord(openRoomRosters, room.roomId, rec, now)) rec = null;
  if (!rec) {
    rec = {
      matchId: signMatchId,
      signMatchId,
      signToken: Boolean(room.isDedicated),
      roomId: room.roomId,
      mapName: room.mapName,
      teamSize: room.teamSize,
      killLimit: room.killLimit,
      fillBots: room.fillBots,
      connectEndpoint: room.connectEndpoint,
      players: [],
      startedAt: now,
    };
    openRoomRosters.set(room.roomId, rec);
  }
  rec.players = rec.players.filter((p) => p.playerId !== playerId);
  rec.players.push({ playerId, playerName, heroId, team, isBot: false });
}

// Same shape as the MATCH_START handoff, with a freshly signed match token (the original one expires after
// MATCH_TOKEN_TTL_SEC, long before a match ends).
function buildReconnectHandoff({ rec, me, room }, req) {
  let matchToken = '';
  let tokenExpiresAt = null;
  if (rec.signToken !== false && me.heroId && (me.team === 0 || me.team === 1)) {
    const signed = signMatchToken({
      matchId: rec.signMatchId || rec.matchId,
      playerId: me.playerId,
      heroId: me.heroId,
      team: me.team,
    });
    matchToken = signed.matchToken;
    tokenExpiresAt = signed.expUnixSec;
  }
  return {
    reconnect: true,
    matchId: rec.matchId,
    matchToken,
    tokenExpiresAt,
    connectEndpoint: room.connectEndpoint || rec.connectEndpoint,
    mapName: rec.mapName,
    heroId: me.heroId,
    team: me.team,
    playerId: me.playerId,
    playerName: me.playerName,
    relayHost: getEffectiveRelayHost(req),
    // The player is already in this room's match, so the endpoint is not hidden from them
    wsRelayUrl: serializeRoom(room, req, { reveal: true }).wsRelayUrl,
    dedicatedAvailable: Boolean(room.isDedicated),
    practiceFallback: false,
    teamSize: rec.teamSize,
    killLimit: rec.killLimit,
    fillBots: rec.fillBots,
    roomId: room.roomId,
    roomName: room.roomName,
    phase: room.phase,
    live: Boolean(rec.sawLive),
    startedAt: rec.startedAt,
  };
}

// What a pre-locked legacy (UE) player sees while the web players of its champ-select session are still picking.
function legacyChampSelectWaitBody(session, playerId) {
  const p = session.players.find((x) => x.playerId === playerId);
  const humans = session.players.filter((x) => !x.isBot).length;
  const remainingSec = Math.max(0, Math.ceil((session.deadlineMs - Date.now()) / 1000));
  const elapsedSec = Math.max(
    0,
    Math.round(((Date.now() - ((p && p.joinedAt) || session.createdAt)) / 1000) * 10) / 10
  );
  return {
    ok: true,
    status: 'queued',
    queueCount: humans,
    queueSize: humans,
    playersInQueue: humans,
    targetPlayers: (p && p.targetPlayers) || Math.min(2, session.teamSize * 2),
    elapsedSec,
    message:
      session.phase === 'champ_select'
        ? `Match found! Waiting for other players to lock in champions (${remainingSec}s)...`
        : 'Match found! Starting Dedicated Arena...',
    room: null,
  };
}

function matchQueuedPlayersToRoom(room, excludePlayerId = '') {
  if (excludePlayerId) {
    matchmakingQueue.delete(excludePlayerId);
  }
  if (!room) return 0;
  if (String(room.phase || '').toUpperCase() !== 'LOBBY') return 0;
  const freeSlots = roomFreeSlots(room);
  if (freeSlots <= 0) return 0;

  const compatible = [];
  for (const entry of matchmakingQueue.values()) {
    if (entry.useChampSelect) continue; // Champ-select lobby clients go through champ select flow
    if (
      entry.mapName === room.mapName &&
      entry.teamSize === room.teamSize &&
      roomAcceptsQueueEntry(room, {
        protocolVersion: getEntryProtocolVersion(entry),
        requireDedicated: Boolean(entry.requireDedicated),
      })
    ) {
      compatible.push(entry);
    }
  }
  if (compatible.length === 0) return 0;

  compatible.sort((a, b) => a.joinedAt - b.joinedAt);
  const picked = compatible.slice(0, freeSlots);
  return assignMatchedPlayers(picked, room, 'Match found! Joining open match lobby...');
}

function serializeChampSelectForPlayer(session, viewerPlayerId = null) {
  const viewer = viewerPlayerId
    ? session.players.find((p) => p.playerId === viewerPlayerId)
    : null;
  return {
    matchId: session.matchId,
    phase: session.phase,
    mapName: session.mapName,
    teamSize: session.teamSize,
    killLimit: session.killLimit,
    fillBots: session.fillBots,
    team: viewer ? viewer.team : 0,
    deadlineMs: session.deadlineMs,
    remainingMs: Math.max(0, session.deadlineMs - Date.now()),
    players: session.players.map((p) => ({
      playerId: p.playerId,
      playerName: p.playerName,
      team: p.team,
      slot: p.slot,
      heroId: p.heroId,
      locked: p.locked,
      accepted: p.accepted,
      isBot: p.isBot,
    })),
  };
}

function broadcastChampSelectEvent(session, type) {
  for (const p of session.players) {
    if (p.isBot) continue;
    const serialized = serializeChampSelectForPlayer(session, p.playerId);
    sendToPlayerWs(p.playerId, {
      type,
      ...serialized,
      match: serialized,
    });
  }
}

// Remove a player from whatever champ-select session they are mapped to (used by /join and /leave).
// If every remaining human is already locked, the session is finalized right away instead of waiting
// out the deadline timer.
function removePlayerFromChampSelect(playerId) {
  const csId = playerChampSelectMap.get(playerId);
  if (!csId) return false;
  playerChampSelectMap.delete(playerId);
  const session = champSelectSessions.get(csId);
  if (session && session.phase === 'champ_select') {
    session.players = session.players.filter((p) => p.playerId !== playerId);
    if (session.players.every((p) => p.isBot)) {
      if (session._deadlineTimer) clearTimeout(session._deadlineTimer);
      session._deadlineTimer = null;
      champSelectSessions.delete(csId);
      matchChatHistory.delete(csId);
    } else {
      broadcastChampSelectEvent(session, 'CHAMP_UPDATE');
      if (session.players.every((p) => p.isBot || p.locked)) {
        // Not awaited: the leaver's reply must not wait on dedicated-room allocation
        finalizeChampSelectMatch(session, session.reqSnapshot).catch((err) => {
          console.error(`[champ-select] Finalize after leave failed for ${csId}:`, err);
        });
      }
    }
  }
  return true;
}

function createChampSelectSession(entries, req) {
  const now = Date.now();
  const leader = entries[0];
  const matchId = generateMatchId();
  const teamSize = leader.teamSize;
  const maxSlots = teamSize * 2;
  const players = [];
  const teamCounts = [0, 0];

  // Assign human players alternating across Team 0 (Red, west) and Team 1 (Blue, east)
  entries.slice(0, maxSlots).forEach((entry, idx) => {
    matchmakingQueue.delete(entry.playerId);
    const team = teamCounts[0] <= teamCounts[1] ? 0 : 1;
    const slot = teamCounts[team];
    teamCounts[team] += 1;
    // UE (legacy queue) clients have no champ-select UI: they enter pre-locked on their queued classId
    // and later get a legacy 'matched' record carrying the room and their match token.
    const legacyClient = !entry.useChampSelect;
    players.push({
      playerId: entry.playerId,
      playerName: entry.playerName,
      team,
      slot,
      heroId: normalizeHeroId(entry.classId || 'kachi', 'kachi'),
      locked: legacyClient,
      accepted: legacyClient,
      legacyClient,
      isBot: false,
      joinedAt: entry.joinedAt,
      targetPlayers: entry.targetPlayers,
    });
    playerChampSelectMap.set(entry.playerId, matchId);
  });

  // Fill remaining slots with AI bots if fillBots is enabled
  if (leader.fillBots !== false) {
    const usedHeroes = new Set(players.map((p) => p.heroId));
    let botIdx = 0;
    for (let team = 0; team <= 1; team++) {
      while (teamCounts[team] < teamSize) {
        const slot = teamCounts[team];
        let botHero = CANONICAL_HEROES[(botIdx + team * 3) % CANONICAL_HEROES.length];
        for (let tries = 0; tries < CANONICAL_HEROES.length; tries++) {
          const cand = CANONICAL_HEROES[(botIdx + tries) % CANONICAL_HEROES.length];
          if (!usedHeroes.has(cand)) {
            botHero = cand;
            break;
          }
        }
        usedHeroes.add(botHero);
        botIdx += 1;
        players.push({
          playerId: `bot-${matchId}-${team}-${slot}`,
          playerName: `AI ${botHero.charAt(0).toUpperCase() + botHero.slice(1)}`,
          team,
          slot,
          heroId: botHero,
          locked: true,
          accepted: true,
          isBot: true,
        });
        teamCounts[team] += 1;
      }
    }
  }

  const session = {
    matchId,
    phase: 'champ_select',
    mapName: leader.mapName,
    teamSize,
    killLimit: leader.killLimit,
    fillBots: leader.fillBots !== false,
    createdAt: now,
    deadlineMs: now + CHAMP_SELECT_DURATION_MS,
    players,
    reqSnapshot: {
      headers: req && req.headers ? { ...req.headers } : {},
      socket: req && req.socket ? { encrypted: Boolean(req.socket.encrypted), remoteAddress: req.socket.remoteAddress } : {},
    },
    _deadlineTimer: null,
    _finalizing: null,
    _handoffsByPlayer: new Map(),
  };

  session._deadlineTimer = setTimeout(() => {
    autoLockExpiredChampSelect(matchId).catch((err) => {
      console.error(`[champ-select] Auto-lock error for ${matchId}:`, err);
    });
  }, CHAMP_SELECT_DURATION_MS);
  session._deadlineTimer.unref();

  champSelectSessions.set(matchId, session);
  for (const p of players) {
    if (!p.isBot) setPlayerPresence(p.playerId, 'champ_select');
  }

  console.log(
    `[champ-select] Started session ${matchId} (${session.mapName} ${teamSize}v${teamSize}, humans=${entries.length})`
  );
  broadcastChampSelectEvent(session, 'CHAMP_SELECT_START');
  return session;
}

async function autoLockExpiredChampSelect(matchId) {
  const session = champSelectSessions.get(matchId);
  if (!session || session.phase !== 'champ_select') return;
  for (const p of session.players) {
    if (!p.isBot && !p.locked) {
      p.heroId = normalizeHeroId(p.heroId || 'kachi', 'kachi');
      p.locked = true;
      p.accepted = true;
    }
  }
  broadcastChampSelectEvent(session, 'CHAMP_UPDATE');
  await finalizeChampSelectMatch(session, session.reqSnapshot);
}

async function finalizeChampSelectMatch(session, req) {
  if (session._finalizing) return session._finalizing;

  session._finalizing = (async () => {
    if (session._deadlineTimer) {
      clearTimeout(session._deadlineTimer);
      session._deadlineTimer = null;
    }
    session.phase = 'starting';
    const effectiveReq = req || session.reqSnapshot || { headers: {} };
    const humanPlayers = session.players.filter((p) => !p.isBot);

    let connectEndpoint = 'LOCAL_PRACTICE';
    let wsRelayUrl = '';
    let dedicatedAvailable = false;
    let allocatedRoom = null;

    if (isDedicatedCapable()) {
      const alloc = await createDedicatedRoom({
        req: effectiveReq,
        matchId: session.matchId,
        roomName: `Match ${session.matchId}`,
        hostName: 'Matchmaker',
        mapName: session.mapName,
        teamSize: session.teamSize,
        killLimit: session.killLimit,
        maxPlayers: session.teamSize * 2,
        fillBots: session.fillBots,
        hostClassId: (humanPlayers[0] && humanPlayers[0].heroId) || 'kachi',
        protocolVersion: PROTOCOL_VERSION,
        requireAuthToken: true,
      });
      if (alloc.ok && alloc.room) {
        allocatedRoom = alloc.room;
        connectEndpoint = alloc.room.connectEndpoint;
        wsRelayUrl = serializeRoom(alloc.room, effectiveReq, { reveal: true }).wsRelayUrl;
        dedicatedAvailable = true;
      } else {
        console.warn(
          `[champ-select] Dedicated allocation unavailable for ${session.matchId} (${alloc.error}); falling back to LOCAL_PRACTICE`
        );
      }
    }

    const relayHost = getEffectiveRelayHost(effectiveReq);
    const now = Date.now();

    // Track active match for post-match reporting
    activeMatches.set(session.matchId, {
      matchId: session.matchId,
      mapName: session.mapName,
      teamSize: session.teamSize,
      killLimit: session.killLimit,
      fillBots: session.fillBots,
      connectEndpoint,
      dedicatedAvailable,
      roomId: allocatedRoom ? allocatedRoom.roomId : null,
      players: session.players.map((p) => ({
        playerId: p.playerId,
        playerName: p.playerName,
        heroId: p.heroId,
        team: p.team,
        isBot: p.isBot,
      })),
      startedAt: now,
    });

    // Players who left or re-queued into another session (map entry gone or pointing elsewhere) are skipped,
    // so this finalize cannot clobber their new queue / session state.
    const deliverablePlayers = humanPlayers.filter(
      (p) => playerChampSelectMap.get(p.playerId) === session.matchId
    );
    const webHumanCount = deliverablePlayers.filter((p) => !p.legacyClient).length;
    const practiceMessage =
      webHumanCount > 1
        ? 'No online game server available - each player is starting a local practice match vs bots.'
        : 'Practice match vs bots (no online game server available).';

    for (const p of humanPlayers) {
      if (playerChampSelectMap.get(p.playerId) !== session.matchId) continue;

      const { matchToken, expUnixSec } = signMatchToken({
        matchId: session.matchId,
        playerId: p.playerId,
        heroId: p.heroId,
        team: p.team,
      });

      const handoff = {
        matchId: session.matchId,
        matchToken,
        tokenExpiresAt: expUnixSec,
        connectEndpoint,
        mapName: session.mapName,
        heroId: p.heroId,
        team: p.team,
        playerId: p.playerId,
        playerName: p.playerName,
        relayHost,
        wsRelayUrl,
        dedicatedAvailable,
        // true when no dedicated server was available and the player is sent to a local practice match
        practiceFallback: !dedicatedAvailable,
        teamSize: session.teamSize,
        killLimit: session.killLimit,
        fillBots: session.fillBots,
      };

      session._handoffsByPlayer.set(p.playerId, handoff);
      playerChampSelectMap.delete(p.playerId);

      const elapsedSec = Math.max(
        0,
        Math.round(((now - (p.joinedAt || session.createdAt)) / 1000) * 10) / 10
      );
      const targetPlayers = p.targetPlayers || Math.min(2, session.teamSize * 2);

      if (p.legacyClient) {
        // UE (legacy queue) client: it only understands status 'matched' with a room, so give it a legacy
        // record carrying the dedicated room plus its signed token. UE cannot run LOCAL_PRACTICE from a
        // handoff, so without a room it gets a single-use 'unavailable' answer instead.
        if (allocatedRoom) {
          matchmakingMatches.set(p.playerId, {
            mode: 'legacy',
            playerId: p.playerId,
            matchId: String(allocatedRoom.matchId || session.matchId),
            team: p.team,
            heroId: p.heroId,
            matchToken,
            tokenExpiresAt: expUnixSec,
            roomId: allocatedRoom.roomId,
            roomSnapshot: allocatedRoom,
            queueCount: deliverablePlayers.length,
            targetPlayers,
            elapsedSec,
            message: 'Match found! Dedicated arena ready.',
            matchedAt: now,
            expiresAt: now + MATCHMAKING_MATCHED_TTL_MS,
          });
        } else {
          matchmakingMatches.set(p.playerId, {
            mode: 'unavailable',
            playerId: p.playerId,
            matchId: session.matchId,
            error: 'Match found, but no online game server could be started. Please try FIND MATCH again or play LOCAL SOLO.',
            matchedAt: now,
            expiresAt: now + MATCHMAKING_MATCHED_TTL_MS,
          });
        }
        setPlayerPresence(p.playerId, allocatedRoom ? 'in_game' : 'online');
        continue;
      }

      matchmakingMatches.set(p.playerId, {
        mode: 'champ_select',
        playerId: p.playerId,
        matchId: session.matchId,
        handoff,
        roomId: allocatedRoom ? allocatedRoom.roomId : null,
        roomSnapshot: allocatedRoom,
        queueCount: deliverablePlayers.length,
        targetPlayers,
        elapsedSec,
        message: dedicatedAvailable ? 'Match ready! Launching into Dedicated Arena...' : practiceMessage,
        matchedAt: now,
        expiresAt: now + MATCHMAKING_MATCHED_TTL_MS,
        wsDelivered: false,
      });

      setPlayerPresence(p.playerId, 'in_game');
      const delivered = sendToPlayerWs(p.playerId, {
        type: 'MATCH_START',
        ...handoff,
        message: dedicatedAvailable ? 'Match ready! Launching into Dedicated Arena...' : practiceMessage,
        payload: handoff,
      });
      const cached = matchmakingMatches.get(p.playerId);
      if (cached) cached.wsDelivered = delivered;
    }

    session.phase = 'started';
    // Keep session briefly for late HTTP responses, then delete
    const cleanupTimer = setTimeout(() => {
      champSelectSessions.delete(session.matchId);
      matchChatHistory.delete(session.matchId);
    }, 30_000);
    cleanupTimer.unref();

    console.log(
      `[champ-select] Match ${session.matchId} started (dedicatedAvailable=${dedicatedAvailable}, endpoint=${connectEndpoint})`
    );
    return session._handoffsByPlayer;
  })();

  return session._finalizing;
}

function handleChampSelectHover({ matchId, playerId, heroId }) {
  const resolvedMatchId = matchId || playerChampSelectMap.get(playerId);
  if (!resolvedMatchId) return { ok: false, statusCode: 404, error: 'Champ select session not found' };
  const session = champSelectSessions.get(resolvedMatchId);
  if (!session || session.phase !== 'champ_select') {
    return { ok: false, statusCode: 404, error: 'Champ select session is not active' };
  }
  const player = session.players.find((p) => !p.isBot && p.playerId === playerId);
  if (!player) {
    return { ok: false, statusCode: 403, error: 'Player is not in this champ select session' };
  }
  if (player.locked) {
    return { ok: false, statusCode: 409, error: 'Hero is already locked in' };
  }
  player.heroId = normalizeHeroId(heroId, player.heroId || 'kachi');
  player.accepted = true;
  broadcastChampSelectEvent(session, 'CHAMP_UPDATE');
  return { ok: true, session, player };
}

function handleMatchAccept({ matchId, playerId }) {
  const resolvedMatchId = matchId || playerChampSelectMap.get(playerId);
  if (!resolvedMatchId) return { ok: false, statusCode: 404, error: 'Match session not found' };
  const session = champSelectSessions.get(resolvedMatchId);
  if (!session) return { ok: false, statusCode: 404, error: 'Match session not found' };
  const player = session.players.find((p) => !p.isBot && p.playerId === playerId);
  if (!player) return { ok: false, statusCode: 403, error: 'Player not in match session' };
  player.accepted = true;
  broadcastChampSelectEvent(session, 'CHAMP_UPDATE');
  return { ok: true, session, player };
}

async function lockChampionForMatch({ matchId, playerId, heroId, req }) {
  const resolvedMatchId = matchId || playerChampSelectMap.get(playerId);
  if (!resolvedMatchId) {
    return { ok: false, statusCode: 404, error: 'Champ select session not found' };
  }
  const session = champSelectSessions.get(resolvedMatchId);
  if (!session) {
    // Check if already started and handoff cached
    const matched = matchmakingMatches.get(playerId);
    if (matched && matched.mode === 'champ_select' && matched.matchId === resolvedMatchId && matched.handoff) {
      return { ok: true, started: true, handoff: matched.handoff };
    }
    return { ok: false, statusCode: 404, error: 'Champ select session not found' };
  }

  if (session.phase === 'started' && session._handoffsByPlayer.has(playerId)) {
    return { ok: true, started: true, handoff: session._handoffsByPlayer.get(playerId) };
  }

  const player = session.players.find((p) => !p.isBot && p.playerId === playerId);
  if (!player) {
    return { ok: false, statusCode: 403, error: 'Player is not in this champ select session' };
  }

  if (heroId) {
    player.heroId = normalizeHeroId(heroId, player.heroId || 'kachi');
  }
  player.accepted = true;
  player.locked = true;
  broadcastChampSelectEvent(session, 'CHAMP_UPDATE');

  const allHumansLocked = session.players.every((p) => p.isBot || p.locked);
  if (!allHumansLocked) {
    return {
      ok: true,
      started: false,
      waitingForOthers: true,
      matchId: session.matchId,
      heroId: player.heroId,
      team: player.team,
      match: serializeChampSelectForPlayer(session, playerId),
    };
  }

  const handoffs = await finalizeChampSelectMatch(session, req);
  return {
    ok: true,
    started: true,
    handoff: handoffs.get(playerId),
  };
}

function scheduleChampSelectPop(bucketKey, req) {
  if (bucketPopTimers.has(bucketKey)) return;
  const reqSnapshot = {
    headers: req && req.headers ? { ...req.headers } : {},
    socket: req && req.socket ? { encrypted: Boolean(req.socket.encrypted), remoteAddress: req.socket.remoteAddress } : {},
  };
  const timer = setTimeout(() => {
    bucketPopTimers.delete(bucketKey);
    // Prune first so the pop timer cannot promote an entry that has already gone stale
    pruneMatchmaking();
    evaluateMatchmakingBucket(bucketKey, reqSnapshot).catch((err) => {
      console.error(`[matchmaking] Champ-select pop error (${bucketKey}):`, err);
    });
  }, MATCHMAKING_CHAMP_POP_MS);
  timer.unref();
  bucketPopTimers.set(bucketKey, timer);
}

async function evaluateMatchmakingBucket(bucketKey, req) {
  let bucket = getBucketPlayers(bucketKey);
  if (bucket.length === 0) return null;

  const dedicatedCapable = isDedicatedCapable();
  let csResult = null;

  // App A Champ Select Queue flow. One bucket holds both UE (legacy) and LobbyWeb entries: the champ-select
  // flow is chosen if any entry uses it, and UE entries join the draft pre-locked on their classId.
  // Without a dedicated server every handoff is LOCAL_PRACTICE, which UE cannot join and which humans
  // cannot share, so then only the useChampSelect entries go to champ select, one human per session.
  if (bucket.some((e) => e.useChampSelect)) {
    // While a legacy allocation for this bucket is in flight its UE entries belong to that room, so they
    // are left out of champ select (otherwise the freshly spawned server would get no players).
    const csBucket =
      dedicatedCapable && !allocatingBuckets.has(bucketKey) ? bucket : bucket.filter((e) => e.useChampSelect);
    const csLeader = csBucket[0];
    const targetPlayers = Math.min(2, csLeader.teamSize * 2);
    const oldestElapsedMs = Date.now() - csLeader.joinedAt;
    const hasEnoughHumans = csBucket.length >= targetPlayers;
    // Without a dedicated server the match is practice anyway, so a solo pop does not need fillBots.
    const canSoloPop = !dedicatedCapable || csBucket.some((e) => e.fillBots !== false);
    const soloPopReady = canSoloPop && oldestElapsedMs >= MATCHMAKING_CHAMP_POP_MS;

    if (!hasEnoughHumans && !soloPopReady) {
      if (canSoloPop) {
        scheduleChampSelectPop(bucketKey, req);
      }
    } else {
      const existingTimer = bucketPopTimers.get(bucketKey);
      if (existingTimer) {
        clearTimeout(existingTimer);
        bucketPopTimers.delete(bucketKey);
      }

      const picked = dedicatedCapable
        ? csBucket.slice(0, csLeader.teamSize * 2)
        : csBucket.slice(0, 1);
      const session = createChampSelectSession(picked, req);
      csResult = { champSelectSession: session, matchedCount: picked.length };

      // A session of only pre-locked UE players has nobody left to pick: start it right away.
      if (session.players.every((p) => p.isBot || p.locked)) {
        await finalizeChampSelectMatch(session, req);
      }

      // Without a dedicated server the remaining web players pop on their own sessions next.
      if (!dedicatedCapable && getBucketPlayers(bucketKey).some((e) => e.useChampSelect)) {
        scheduleChampSelectPop(bucketKey, req);
      }
    }

    if (dedicatedCapable) return csResult;
    bucket = getBucketPlayers(bucketKey).filter((e) => !e.useChampSelect);
    if (bucket.length === 0) return csResult;
  }

  const leader = bucket[0];
  const leaderProtocol = getEntryProtocolVersion(leader);
  // If any player in a cross-play bucket requires a dedicated WS-relay room (e.g. Browser Wasm),
  // never match the bucket into a PC-only listen room.
  const bucketRequireDedicated = bucket.some((e) => Boolean(e.requireDedicated));

  // Legacy UE in-game matchmaking flow
  const openRoom = findCompatibleLobbyRoom({
    mapName: leader.mapName,
    teamSize: leader.teamSize,
    protocolVersion: leaderProtocol,
    requireDedicated: bucketRequireDedicated,
  });
  if (openRoom) {
    // findCompatibleLobbyRoom guarantees at least one free (unreserved) slot
    const freeSlots = Math.max(1, roomFreeSlots(openRoom));
    const picked = bucket.slice(0, freeSlots);
    assignMatchedPlayers(picked, openRoom, 'Joined open match lobby!');
    return { room: openRoom, matchedCount: picked.length };
  }

  if (!canAllocateDedicatedForEntry(leader) || allocatingBuckets.has(bucketKey)) {
    return csResult;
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
      requireAuthToken: true,
    });
    if (!alloc.ok) {
      console.warn(`[matchmaking] Dedicated allocation failed for ${bucketKey}: ${alloc.error}`);
      return null;
    }

    // Only legacy entries: a web entry that joined during the allocation goes through champ select
    const freshBucket = getBucketPlayers(bucketKey).filter((e) => !e.useChampSelect);
    const picked = freshBucket.slice(0, roomFreeSlots(alloc.room));
    if (picked.length === 0) {
      // Everyone left (or was matched elsewhere) during the allocation: do not leave an idle server behind.
      // The shared 'endpoint' room is reused by other matches, so only per-match rooms are released.
      if (alloc.room.orchestrator !== 'endpoint') {
        console.log(`[matchmaking] Releasing unused dedicated room ${alloc.room.roomId} (${bucketKey})`);
        rooms.delete(alloc.room.roomId);
        cleanupRoomResources(alloc.room, alloc.room.roomId);
      }
      return csResult;
    }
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
    const staleMs = entry.useChampSelect ? MATCHMAKING_STALE_MS : MATCHMAKING_LEGACY_STALE_MS;
    if (now - entry.lastSeenAt > staleMs) {
      matchmakingQueue.delete(playerId);
      setPlayerPresence(playerId, 'online');
    }
  }
  // Clean stale active match metadata older than 2 hours
  for (const [matchId, rec] of activeMatches.entries()) {
    if (now - rec.startedAt > 2 * 3_600_000) {
      activeMatches.delete(matchId);
    }
  }
  for (const [roomId, rec] of openRoomRosters.entries()) {
    if (now - rec.startedAt > 2 * 3_600_000) {
      openRoomRosters.delete(roomId);
    }
  }
}

function formatQueuedMessage(entry, queueCount, elapsedSec) {
  if (entry.useChampSelect) {
    const dedicatedCapable = isDedicatedCapable();
    const practiceSuffix = dedicatedCapable ? '' : ' (practice - no online server)';
    if (entry.fillBots !== false || !dedicatedCapable) {
      const popSec = MATCHMAKING_CHAMP_POP_MS / 1000;
      const remaining = Math.max(0, Math.ceil(popSec - elapsedSec));
      return remaining > 0
        ? `Finding match (${queueCount}/${entry.targetPlayers}) — entering Champion Select in ${remaining}s...${practiceSuffix}`
        : `Match found! Entering Champion Select...${practiceSuffix}`;
    }
    return `Searching for players (${queueCount}/${entry.targetPlayers})...`;
  }
  if (!canAllocateDedicatedForEntry(entry)) {
    const remaining = Math.max(0, Math.ceil(MATCHMAKING_NO_DEDI_WAIT_SEC - elapsedSec));
    const why = isDedicatedCapable()
      ? `a lobby running your game version (protocol ${getEntryProtocolVersion(entry)})`
      : 'a hosted lobby (no Dedicated Server)';
    return `Waiting for ${why} — ${remaining}s...`;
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
  if (matchmakingQueue.size > 0) {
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
}, 2_000);
pruneInterval.unref();

// Webhook mode: stop match hosts no live room uses (every 60 s by default)
const webhookReconcileInterval = WEBHOOK_READY
  ? setInterval(() => {
      reconcileWebhookMatches().catch(() => {});
    }, DEDICATED_WEBHOOK_RECONCILE_MS)
  : null;
if (webhookReconcileInterval) webhookReconcileInterval.unref();

// ============================================================================
// HTTP Helpers
// ============================================================================

function getBaseCorsHeaders() {
  return {
    'Access-Control-Allow-Origin': '*',
    'Access-Control-Allow-Methods': 'GET, POST, PUT, DELETE, OPTIONS',
    'Access-Control-Allow-Headers': 'Content-Type, Authorization, X-Requested-With, X-KW-Auth-Secret',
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
// API Route Handlers (/api/* and ${BASE_PATH}/api/*)
// ============================================================================

async function handleApiRequest(req, res, urlObj) {
  const { pathname } = urlObj;
  const method = (req.method || 'GET').toUpperCase();

  if (method === 'OPTIONS') {
    res.writeHead(204, getBaseCorsHeaders());
    res.end();
    return;
  }

  // --------------------------------------------------------------------------
  // GET /api/health
  // --------------------------------------------------------------------------
  if ((method === 'GET' || method === 'HEAD') && pathname === '/api/health') {
    pruneStaleRooms();
    pruneMatchmaking();
    const arenaStatus = getArenaRoomsStatus();
    const payload = {
      ok: true,
      serverTime: Date.now(),
      uptimeSec: Math.floor((Date.now() - serverStartMs) / 1000),
      version: SERVER_VERSION,
      basePath: BASE_PATH,
      rooms: rooms.size,
      matchmakingQueued: matchmakingQueue.size,
      activeChampSelects: champSelectSessions.size,
      activeMatches: activeMatches.size,
      onlineLobbyUsers: lobbyClientsByPlayer.size,
      matchmakingAutoStartSec: MATCHMAKING_AUTO_START_SEC,
      dedicatedCapable: isDedicatedCapable(),
      dedicatedMode: getDedicatedMode(),
      orchestratorMode: ORCHESTRATOR_MODE,
      ...(ORCHESTRATOR_MODE === 'webhook' ? { orchestratorConfigError: WEBHOOK_CONFIG_ERROR || null } : {}),
      lobbyReady: isLobbyReady(),
      wasmReady: isWasmReady(),
      arenaAvailable: isArenaAvailable(),
      arenaActiveRooms: arenaStatus.activeRooms,
      arenaOnlinePlayers: arenaStatus.onlinePlayers,
      arenaEngineReady: isArenaEngineReady(),
      arenaClientReady: isArenaClientReady(),
      arenaWsPath: BASE_PATH ? `${BASE_PATH}/arena/ws` : '/arena/ws',
      arenaWsPaths: BASE_PATH
        ? [`${BASE_PATH}/arena/ws`, `${BASE_PATH}/arena-ws`, '/arena/ws', '/arena-ws']
        : ['/arena/ws', '/arena-ws'],
      wsLobbyPath: BASE_PATH ? `${BASE_PATH}/ws-lobby` : '/ws-lobby',
      wsLobbyPaths: BASE_PATH ? [`${BASE_PATH}/ws-lobby`, '/ws-lobby'] : ['/ws-lobby'],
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

  // --------------------------------------------------------------------------
  // GET /api/arena/rooms (Embedded Kachi Arena live room & player status)
  // --------------------------------------------------------------------------
  if ((method === 'GET' || method === 'HEAD') && pathname === '/api/arena/rooms') {
    const status = getArenaRoomsStatus();
    if (method === 'HEAD') {
      res.writeHead(200, {
        ...getBaseCorsHeaders(),
        'Content-Type': 'application/json; charset=utf-8',
        'Cache-Control': 'no-store',
      });
      res.end();
      return;
    }
    sendJson(res, 200, status);
    return;
  }

  // --------------------------------------------------------------------------
  // Auth: POST /api/auth/register, /api/auth/login, /api/auth/guest
  // --------------------------------------------------------------------------
  if (method === 'POST' && pathname === '/api/auth/register') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    const username = sanitizeUsername(body.username || '');
    const password = typeof body.password === 'string' ? body.password : '';
    if (username.length < 2 || !/^[A-Za-z0-9_ .-]+$/.test(username)) {
      sendJson(res, 400, {
        ok: false,
        error: 'Username must be 2–24 characters (letters, numbers, spaces, _, -, .).',
      });
      return;
    }
    if (password.length < 4 || password.length > 128) {
      sendJson(res, 400, { ok: false, error: 'Password must be between 4 and 128 characters.' });
      return;
    }
    if (findUserByUsername(username)) {
      sendJson(res, 409, { ok: false, error: 'Username is already taken.' });
      return;
    }

    const passwordHash = hashPasswordPbkdf2(password);
    const user = createUserRecord({ username, passwordHash, isGuest: false });
    const token = signSessionJwt(user);
    sendJson(res, 201, {
      ok: true,
      token,
      user: serializeUser(user),
    });
    return;
  }

  if (method === 'POST' && pathname === '/api/auth/login') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    const username = sanitizeUsername(body.username || '');
    const password = typeof body.password === 'string' ? body.password : '';
    if (!username || !password) {
      sendJson(res, 400, { ok: false, error: 'Username and password are required.' });
      return;
    }

    const user = findUserByUsername(username);
    if (!user || !user.passwordHash || !verifyPasswordPbkdf2(password, user.passwordHash)) {
      sendJson(res, 401, { ok: false, error: 'Invalid username or password.' });
      return;
    }

    const token = signSessionJwt(user);
    sendJson(res, 200, {
      ok: true,
      token,
      user: serializeUser(user),
    });
    return;
  }

  if (method === 'POST' && pathname === '/api/auth/guest') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    let requested = sanitizeUsername(body.username || '');
    if (requested.length < 2) {
      requested = `Guest_${crypto.randomBytes(2).toString('hex').toUpperCase()}`;
    }
    let finalName = requested;
    if (findUserByUsername(finalName)) {
      const suffix = `_${crypto.randomBytes(2).toString('hex').toUpperCase()}`;
      finalName = (requested.slice(0, 24 - suffix.length) + suffix).trim();
    }

    const user = createUserRecord({ username: finalName, passwordHash: null, isGuest: true });
    const token = signSessionJwt(user);
    sendJson(res, 201, {
      ok: true,
      token,
      user: serializeUser(user),
    });
    return;
  }

  // --------------------------------------------------------------------------
  // Profile, History, Friends & Store
  // --------------------------------------------------------------------------
  if (method === 'GET' && pathname === '/api/profile') {
    const user = getAuthenticatedUser(req, urlObj);
    if (!user) {
      sendJson(res, 401, { ok: false, error: 'Authentication required' });
      return;
    }
    sendJson(res, 200, {
      ok: true,
      user: serializeUser(user),
      recentMatches: getPlayerHistory(user.playerId, 10),
    });
    return;
  }

  if (method === 'GET' && pathname === '/api/profile/history') {
    const authUser = getAuthenticatedUser(req, urlObj);
    const queryPlayerId = sanitizeSingleLine(urlObj.searchParams.get('playerId') || '', 64);
    const targetPlayerId = (authUser && authUser.playerId) || queryPlayerId;
    if (!targetPlayerId) {
      sendJson(res, 401, { ok: false, error: 'Authentication required' });
      return;
    }
    const limit = clampInt(urlObj.searchParams.get('limit'), 50, 1, 100);
    const history = getPlayerHistory(targetPlayerId, limit);
    sendJson(res, 200, {
      ok: true,
      playerId: targetPlayerId,
      history,
    });
    return;
  }

  if (method === 'POST' && pathname === '/api/friends/add') {
    const user = getAuthenticatedUser(req, urlObj);
    if (!user) {
      sendJson(res, 401, { ok: false, error: 'Authentication required' });
      return;
    }
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    const targetUsername = sanitizeUsername(body.username || body.friendUsername || '');
    if (!targetUsername) {
      sendJson(res, 400, { ok: false, error: 'Friend username is required.' });
      return;
    }
    const targetUser = findUserByUsername(targetUsername);
    if (!targetUser) {
      sendJson(res, 404, { ok: false, error: `Player "${targetUsername}" not found.` });
      return;
    }
    if (targetUser.playerId === user.playerId) {
      sendJson(res, 400, { ok: false, error: 'You cannot add yourself as a friend.' });
      return;
    }

    if (!Array.isArray(user.friends)) user.friends = [];
    if (!Array.isArray(targetUser.friends)) targetUser.friends = [];

    if (!user.friends.includes(targetUser.playerId)) {
      user.friends.push(targetUser.playerId);
      user.updatedAt = Date.now();
    }
    if (!targetUser.friends.includes(user.playerId)) {
      targetUser.friends.push(user.playerId);
      targetUser.updatedAt = Date.now();
    }
    saveStoreToDisk();

    sendToPlayerWs(targetUser.playerId, {
      type: 'friend_added',
      friend: serializeFriend(user),
    });

    const serialized = serializeUser(user);
    sendJson(res, 200, {
      ok: true,
      friend: serializeFriend(targetUser),
      friends: serialized.friends,
      user: serialized,
    });
    return;
  }

  const removeFriendMatch = pathname.match(/^\/api\/friends\/([^/]+)$/);
  if (method === 'DELETE' && removeFriendMatch) {
    const user = getAuthenticatedUser(req, urlObj);
    if (!user) {
      sendJson(res, 401, { ok: false, error: 'Authentication required' });
      return;
    }
    const targetId = sanitizeSingleLine(decodeURIComponent(removeFriendMatch[1]), 64);
    if (Array.isArray(user.friends)) {
      user.friends = user.friends.filter((id) => id !== targetId);
    }
    const targetUser = store.users[targetId];
    if (targetUser && Array.isArray(targetUser.friends)) {
      targetUser.friends = targetUser.friends.filter((id) => id !== user.playerId);
    }
    saveStoreToDisk();
    const serialized = serializeUser(user);
    sendJson(res, 200, { ok: true, friends: serialized.friends, user: serialized });
    return;
  }

  if (method === 'GET' && pathname === '/api/store') {
    const user = getAuthenticatedUser(req, urlObj);
    const ownedSet = new Set(user && Array.isArray(user.ownedSkins) ? user.ownedSkins : []);
    const items = STORE_ITEMS.map((item) => ({
      ...item,
      owned: ownedSet.has(item.id),
    }));
    sendJson(res, 200, {
      ok: true,
      items,
      coins: user ? user.coins : null,
      ownedSkins: user ? [...ownedSet] : [],
    });
    return;
  }

  if (method === 'POST' && pathname === '/api/store/buy') {
    const user = getAuthenticatedUser(req, urlObj);
    if (!user) {
      sendJson(res, 401, { ok: false, error: 'Authentication required' });
      return;
    }
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    const itemId = sanitizeSingleLine(body.itemId || body.id || '', 64);
    const item = STORE_ITEMS_BY_ID.get(itemId);
    if (!item) {
      sendJson(res, 404, { ok: false, error: `Unknown store item "${itemId}".` });
      return;
    }
    if (!Array.isArray(user.ownedSkins)) user.ownedSkins = [];
    if (user.ownedSkins.includes(item.id)) {
      sendJson(res, 409, { ok: false, error: `You already own ${item.name}.` });
      return;
    }
    if ((user.coins || 0) < item.price) {
      sendJson(res, 400, {
        ok: false,
        error: `Insufficient Kachi Coins (need ${item.price}, have ${user.coins || 0}).`,
      });
      return;
    }

    user.coins -= item.price;
    user.ownedSkins.push(item.id);
    user.updatedAt = Date.now();
    saveStoreToDisk();

    sendJson(res, 200, {
      ok: true,
      item: { ...item, owned: true },
      coins: user.coins,
      ownedSkins: [...user.ownedSkins],
      user: serializeUser(user),
    });
    return;
  }

  // --------------------------------------------------------------------------
  // Internal Dedicated Server Post-Match Result Recording
  // POST /api/internal/match-result
  // --------------------------------------------------------------------------
  if (method === 'POST' && pathname === '/api/internal/match-result') {
    const headerSecret =
      (typeof req.headers['x-kw-auth-secret'] === 'string' && req.headers['x-kw-auth-secret'].trim()) ||
      extractBearerToken(req, urlObj);

    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    const providedSecret = headerSecret || (typeof body.authSecret === 'string' ? body.authSecret.trim() : '');
    if (!providedSecret || !timingSafeStringEqual(providedSecret, KW_AUTH_SECRET)) {
      sendJson(res, 401, { ok: false, error: 'Unauthorized internal callback secret' });
      return;
    }

    const matchId = sanitizeRoomId(body.matchId || '') || generateMatchId();
    if (store.recordedMatches[matchId]) {
      sendJson(res, 200, {
        ok: true,
        duplicate: true,
        matchId,
        updatedPlayers: [],
      });
      return;
    }

    const winningTeam = clampInt(body.winningTeam, 0, 0, 1);
    const durationSec = clampInt(body.durationSec, 0, 0, 86_400);
    const reason = sanitizeSingleLine(body.reason || 'MatchComplete', 64) || 'MatchComplete';
    const reportedRoomId = sanitizeRoomId(body.roomId || '');
    const activeRec = activeMatches.get(matchId);
    const reportedRoom = reportedRoomId ? rooms.get(reportedRoomId) : null;
    const mapName = extractShortMapName(
      body.mapName || (activeRec && activeRec.mapName) || (reportedRoom && reportedRoom.mapName) || 'L_Arena'
    );
    const hasRedScore = body.redScore !== undefined && body.redScore !== null && Number.isFinite(Number(body.redScore));
    const hasBlueScore = body.blueScore !== undefined && body.blueScore !== null && Number.isFinite(Number(body.blueScore));
    const redScore = hasRedScore ? clampInt(body.redScore, 0, 0, 100_000) : undefined;
    const blueScore = hasBlueScore ? clampInt(body.blueScore, 0, 0, 100_000) : undefined;
    const playersList = Array.isArray(body.players) ? body.players : [];
    const playedAt = Date.now();

    const updatedPlayers = [];
    for (const p of playersList) {
      if (!p || typeof p !== 'object') continue;
      const pid = sanitizeSingleLine(p.playerId || '', 64);
      const pname = sanitizeUsername(p.name || p.playerName || '');
      const user = (pid && store.users[pid]) || (pname && findUserByUsername(pname)) || null;

      const team = clampInt(p.team, 0, 0, 1);
      const won = team === winningTeam;
      const heroId = normalizeHeroId(p.heroId || p.classId || 'kachi', 'kachi');
      const kills = clampInt(p.kills, 0, 0, 999);
      const deaths = clampInt(p.deaths, 0, 0, 999);
      const assists = clampInt(p.assists, 0, 0, 999);
      const gold = clampInt(p.gold, 0, 0, 10_000_000);
      const coinsDelta = won ? 250 : 120;
      const mmrDelta = won ? 24 : -18;
      const xpDelta = won ? 150 : 75;

      if (user) {
        user.coins = (user.coins || 0) + coinsDelta;
        user.mmr = Math.max(100, (user.mmr || 1200) + mmrDelta);
        user.rankTier = computeRankTier(user.mmr);
        user.rank = computeRankDisplay(user.mmr);
        user.xp = (user.xp || 0) + xpDelta;
        user.level = 1 + Math.floor(user.xp / 500);
        if (!user.stats) {
          user.stats = { wins: 0, losses: 0, matches: 0, kills: 0, deaths: 0, assists: 0, totalGold: 0 };
        }
        user.stats.matches = (user.stats.matches || 0) + 1;
        if (won) user.stats.wins = (user.stats.wins || 0) + 1;
        else user.stats.losses = (user.stats.losses || 0) + 1;
        user.stats.kills = (user.stats.kills || 0) + kills;
        user.stats.deaths = (user.stats.deaths || 0) + deaths;
        user.stats.assists = (user.stats.assists || 0) + assists;
        user.stats.totalGold = (user.stats.totalGold || 0) + gold;
        user.updatedAt = playedAt;

        const historyEntry = {
          matchId,
          playerId: user.playerId,
          username: user.username,
          heroId,
          team,
          winningTeam,
          won,
          kills,
          deaths,
          assists,
          gold,
          durationSec,
          mapName,
          reason,
          ...(hasRedScore ? { redScore } : {}),
          ...(hasBlueScore ? { blueScore } : {}),
          coinsDelta,
          mmrDelta,
          newMmr: user.mmr,
          newRank: user.rank,
          newRankTier: user.rankTier,
          playedAt,
        };
        store.history.push(historyEntry);

        setPlayerPresence(user.playerId, 'online');
        sendToPlayerWs(user.playerId, {
          type: 'MATCH_RESULT',
          ...historyEntry,
          user: serializeUser(user),
        });

        updatedPlayers.push({
          playerId: user.playerId,
          username: user.username,
          won,
          coinsDelta,
          mmrDelta,
          coins: user.coins,
          mmr: user.mmr,
          rank: user.rank,
          rankTier: user.rankTier,
        });
      }
    }

    // Cap total global history array to avoid unbounded growth
    if (store.history.length > 5000) {
      store.history.splice(0, store.history.length - 5000);
    }
    store.recordedMatches[matchId] = playedAt;
    activeMatches.delete(matchId);
    if (reportedRoomId) {
      openRoomRosters.delete(reportedRoomId);
    }
    for (const [rosterKey, rosterRec] of openRoomRosters.entries()) {
      if (
        rosterKey === matchId ||
        (rosterRec &&
          (rosterRec.matchId === matchId || (reportedRoomId && rosterRec.roomId === reportedRoomId)))
      ) {
        openRoomRosters.delete(rosterKey);
      }
    }
    saveStoreToDisk();

    sendJson(res, 200, {
      ok: true,
      matchId,
      winningTeam,
      durationSec,
      mapName,
      ...(hasRedScore ? { redScore } : {}),
      ...(hasBlueScore ? { blueScore } : {}),
      updatedPlayers,
    });
    return;
  }

  // --------------------------------------------------------------------------
  // Matchmaking & Interactive Champ Select (/api/matchmaking/*)
  // --------------------------------------------------------------------------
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

    const authUser = getAuthenticatedUser(req, urlObj);
    const playerId =
      sanitizeSingleLine(body.playerId || (authUser && authUser.playerId) || '', 64) ||
      `p-${crypto.randomBytes(4).toString('hex')}`;

    // Still in a running match: no second queue (League-style). The client reconnects or abandons first.
    // A match that has not started yet does not block: queueing again simply gives that slot up.
    const liveMatch = findReconnectableMatch(playerId);
    if (!liveMatch || !liveMatch.rec.sawLive) {
      abandonReconnectSlots(playerId, { liveToo: false });
    } else {
      sendJson(res, 409, {
        ok: false,
        status: 'in_match',
        error: 'You are still in a match - reconnect to it, or leave that match first.',
        matchId: liveMatch.rec.matchId,
        handoff: buildReconnectHandoff(liveMatch, req),
        room: serializeRoom(liveMatch.room, req),
      });
      return;
    }

    const playerName =
      sanitizeSingleLine(body.playerName || (authUser && authUser.username) || 'Player', 32) || 'Player';
    const classId = normalizeHeroId(body.classId || body.heroId || 'kachi', 'kachi');
    const teamSize = clampInt(body.teamSize, 4, 1, 5);
    const killLimit = clampInt(body.killLimit, 50, 5, 500);
    const fillBots = body.fillBots !== false;
    const mapName = extractShortMapName(body.mapName || body.map || 'L_Arena');
    const useChampSelect = Boolean(body.useChampSelect);
    const targetPlayers = Math.min(2, teamSize * 2);
    // Missing protocolVersion means an older client of the current protocol
    const protocolVersion = clampInt(body.protocolVersion, PROTOCOL_VERSION, 1, 999);
    const rawPlatform = String(body.platform || '').trim().toLowerCase();
    const platform = rawPlatform === 'wasm' || rawPlatform === 'win64' || rawPlatform === 'mac' ? rawPlatform : '';
    // Browser (Wasm) builds can only reach dedicated rooms that have a WS relay.
    const requireDedicated = body.requireDedicated === true || platform === 'wasm';
    // When Dedicated Server orchestration is active, merge `ded` and `any` into a single cross-play
    // bucket so Windows .exe and Browser Wasm players match into the same Dedicated Arena together.
    const bucketModeTag = isDedicatedCapable() ? 'crossplay' : requireDedicated ? 'ded' : 'any';
    const bucketKey = `${mapName}:${teamSize}:${killLimit}:p${protocolVersion}:${bucketModeTag}`;

    // Clear stale queue/match/champ-select state for this player before joining anew
    matchmakingQueue.delete(playerId);
    clearPlayerMatchRecord(playerId);
    removePlayerFromChampSelect(playerId);

    const now = Date.now();
    const entry = {
      playerId,
      playerName,
      classId,
      mapName,
      teamSize,
      killLimit,
      fillBots,
      useChampSelect,
      protocolVersion,
      requireDedicated,
      platform,
      bucketKey,
      targetPlayers,
      joinedAt: now,
      lastSeenAt: now,
    };

    // Legacy flow: immediately join an existing open compatible LOBBY room if one exists
    if (!useChampSelect) {
      const openRoom = findCompatibleLobbyRoom({ mapName, teamSize, protocolVersion, requireDedicated });
      if (openRoom) {
        assignMatchedPlayers([entry], openRoom, 'Joined open match lobby!');
        const openMatch = matchmakingMatches.get(playerId);
        if (openMatch) {
          sendJson(res, 200, legacyMatchedBody(openMatch, req));
          return;
        }
      }
    }

    matchmakingQueue.set(playerId, entry);
    if (useChampSelect) {
      setPlayerPresence(playerId, 'in_queue');
    }

    await evaluateMatchmakingBucket(bucketKey, req);

    // Check if promoted immediately to champ select (e.g., >=2 players matched!)
    const activeCsId = playerChampSelectMap.get(playerId);
    if (activeCsId) {
      const session = champSelectSessions.get(activeCsId);
      if (session) {
        if (!useChampSelect) {
          // UE has no champ-select UI: it keeps polling as 'queued' until its 'matched' record exists
          sendJson(res, 200, { ...legacyChampSelectWaitBody(session, playerId), playerId });
          return;
        }
        const serialized = serializeChampSelectForPlayer(session, playerId);
        sendJson(res, 200, {
          ok: true,
          status: 'champ_select',
          ...serialized,
          champSelect: serialized,
          message: 'Match found! Select and lock your Champion.',
        });
        return;
      }
    }

    const matched = matchmakingMatches.get(playerId);
    if (matched) {
      sendJson(res, 200, matchRecordReplyBody(matched, req));
      return;
    }

    const bucketCount = getQueueCountForEntry(entry);
    sendJson(res, 200, {
      ok: true,
      status: 'queued',
      playerId,
      useChampSelect,
      queueCount: bucketCount,
      queueSize: bucketCount,
      playersInQueue: bucketCount,
      targetPlayers,
      elapsedSec: 0,
      message: formatQueuedMessage(entry, bucketCount, 0),
      room: null,
    });
    return;
  }

  if (method === 'GET' && pathname === '/api/matchmaking/status') {
    pruneStaleRooms();
    pruneMatchmaking();

    const authUser = getAuthenticatedUser(req, urlObj);
    const playerId = sanitizeSingleLine(
      urlObj.searchParams.get('playerId') || (authUser && authUser.playerId) || '',
      64
    );
    if (!playerId) {
      sendJson(res, 400, { ok: false, error: 'Missing playerId query parameter' });
      return;
    }

    // Champ-select session reply: web players get the draft; pre-locked UE (legacy) players keep seeing
    // 'queued' (also while the session is 'starting', so they never see 'idle' during room allocation).
    const champSelectReplyBody = (csId, message) => {
      const session = csId ? champSelectSessions.get(csId) : null;
      if (!session) return null;
      const me = session.players.find((p) => p.playerId === playerId);
      if (me && me.legacyClient) {
        if (session.phase === 'champ_select' || session.phase === 'starting') {
          return legacyChampSelectWaitBody(session, playerId);
        }
        return null;
      }
      if (session.phase !== 'champ_select') return null;
      const serialized = serializeChampSelectForPlayer(session, playerId);
      return { ok: true, status: 'champ_select', ...serialized, champSelect: serialized, message };
    };

    const csBody = champSelectReplyBody(playerChampSelectMap.get(playerId), 'Champion Select in progress.');
    if (csBody) {
      sendJson(res, 200, csBody);
      return;
    }

    const matched = matchmakingMatches.get(playerId);
    if (matched) {
      sendJson(res, 200, matchRecordReplyBody(matched, req));
      return;
    }

    const entry = matchmakingQueue.get(playerId);
    if (entry) {
      entry.lastSeenAt = Date.now();
      await evaluateMatchmakingBucket(entry.bucketKey, req);

      const newCsBody = champSelectReplyBody(
        playerChampSelectMap.get(playerId),
        'Match found! Select and lock your Champion.'
      );
      if (newCsBody) {
        sendJson(res, 200, newCsBody);
        return;
      }

      const nowMatched = matchmakingMatches.get(playerId);
      if (nowMatched) {
        sendJson(res, 200, matchRecordReplyBody(nowMatched, req));
        return;
      }

      const elapsedSec = Math.max(0, Math.round(((Date.now() - entry.joinedAt) / 1000) * 10) / 10);

      // Legacy (UE) entry that no Dedicated Server can serve and no open lobby appeared for: give up
      // with an error the UE client already shows (it stops the queue on ok:false).
      if (
        matchmakingQueue.get(playerId) === entry &&
        !entry.useChampSelect &&
        !canAllocateDedicatedForEntry(entry) &&
        elapsedSec >= MATCHMAKING_NO_DEDI_WAIT_SEC
      ) {
        matchmakingQueue.delete(playerId);
        setPlayerPresence(playerId, 'online');
        sendJson(res, 200, {
          ok: false,
          status: 'unavailable',
          error: isDedicatedCapable()
            ? `No open lobby for your game version (protocol ${getEntryProtocolVersion(entry)}) was found. Please update the game, use HOST CUSTOM LOBBY, or play LOCAL SOLO.`
            : 'No open lobby found and this server has no Dedicated Server. Use HOST CUSTOM LOBBY (queued players will join it) or play LOCAL SOLO.',
        });
        return;
      }

      const bucketCount = getQueueCountForEntry(entry);
      sendJson(res, 200, {
        ok: true,
        status: 'queued',
        queueCount: bucketCount,
        queueSize: bucketCount,
        playersInQueue: bucketCount,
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

  if (method === 'POST' && pathname === '/api/matchmaking/accept') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }
    const authUser = getAuthenticatedUser(req, urlObj);
    const playerId = sanitizeSingleLine(body.playerId || (authUser && authUser.playerId) || '', 64);
    const matchId = sanitizeRoomId(body.matchId || '');
    if (!playerId) {
      sendJson(res, 400, { ok: false, error: 'Missing playerId' });
      return;
    }
    const resAccept = handleMatchAccept({ matchId, playerId });
    if (!resAccept.ok) {
      sendJson(res, resAccept.statusCode || 400, { ok: false, error: resAccept.error });
      return;
    }
    const serialized = serializeChampSelectForPlayer(resAccept.session, playerId);
    sendJson(res, 200, { ok: true, status: 'champ_select', ...serialized, champSelect: serialized });
    return;
  }

  if (method === 'POST' && pathname === '/api/matchmaking/select') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }
    const authUser = getAuthenticatedUser(req, urlObj);
    const playerId = sanitizeSingleLine(body.playerId || (authUser && authUser.playerId) || '', 64);
    const matchId = sanitizeRoomId(body.matchId || '');
    const heroId = sanitizeSingleLine(body.heroId || body.classId || '', 32);
    if (!playerId) {
      sendJson(res, 400, { ok: false, error: 'Missing playerId' });
      return;
    }
    const resHover = handleChampSelectHover({ matchId, playerId, heroId });
    if (!resHover.ok) {
      sendJson(res, resHover.statusCode || 400, { ok: false, error: resHover.error });
      return;
    }
    const serialized = serializeChampSelectForPlayer(resHover.session, playerId);
    sendJson(res, 200, { ok: true, status: 'champ_select', ...serialized, champSelect: serialized });
    return;
  }

  if (method === 'POST' && pathname === '/api/matchmaking/lock') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    const authUser = getAuthenticatedUser(req, urlObj);
    const playerId = sanitizeSingleLine(body.playerId || (authUser && authUser.playerId) || '', 64);
    const matchId = sanitizeRoomId(body.matchId || '');
    const heroId = sanitizeSingleLine(body.heroId || body.classId || '', 32);

    if (!playerId) {
      sendJson(res, 400, { ok: false, error: 'Missing playerId' });
      return;
    }

    const lockRes = await lockChampionForMatch({ matchId, playerId, heroId, req });
    if (!lockRes.ok) {
      sendJson(res, lockRes.statusCode || 400, { ok: false, error: lockRes.error });
      return;
    }

    if (lockRes.started && lockRes.handoff) {
      const lockedRecord = matchmakingMatches.get(playerId);
      if (lockedRecord && lockedRecord.mode === 'champ_select') lockedRecord.wsDelivered = true;
      sendJson(res, 200, {
        ok: true,
        status: 'match_start',
        ...lockRes.handoff,
        handoff: lockRes.handoff,
      });
      return;
    }

    sendJson(res, 200, {
      ok: true,
      status: 'locked',
      waitingForOthers: true,
      matchId: lockRes.matchId,
      heroId: lockRes.heroId,
      team: lockRes.team,
      champSelect: lockRes.match,
    });
    return;
  }

  // GET /api/matchmaking/active?playerId= : the running match this player can rejoin (fresh token), if any.
  if (method === 'GET' && pathname === '/api/matchmaking/active') {
    pruneStaleRooms();
    const authUser = getAuthenticatedUser(req, urlObj);
    const playerId = sanitizeSingleLine(
      urlObj.searchParams.get('playerId') || (authUser && authUser.playerId) || '',
      64
    );
    if (!playerId) {
      sendJson(res, 400, { ok: false, error: 'Missing playerId query parameter' });
      return;
    }
    const liveMatch = findReconnectableMatch(playerId);
    if (!liveMatch) {
      sendJson(res, 200, { ok: true, active: false, status: 'idle' });
      return;
    }
    sendJson(res, 200, {
      ok: true,
      active: true,
      status: 'in_match',
      matchId: liveMatch.rec.matchId,
      handoff: buildReconnectHandoff(liveMatch, req),
      room: serializeRoom(liveMatch.room, req),
    });
    return;
  }

  // POST /api/matchmaking/abandon { playerId, matchId? } : give up the reconnect slot (hero stays AI-controlled).
  if (method === 'POST' && pathname === '/api/matchmaking/abandon') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }
    const authUser = getAuthenticatedUser(req, urlObj);
    const playerId = sanitizeSingleLine(body.playerId || (authUser && authUser.playerId) || '', 64);
    const onlyMatchId = sanitizeSingleLine(body.matchId || '', 96);
    const abandoned = playerId ? abandonReconnectSlots(playerId, { matchId: onlyMatchId }) : 0;
    if (abandoned > 0) setPlayerPresence(playerId, 'online');
    sendJson(res, 200, { ok: true, abandoned });
    return;
  }

  if (method === 'POST' && pathname === '/api/matchmaking/leave') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    const authUser = getAuthenticatedUser(req, urlObj);
    const playerId = sanitizeSingleLine(
      body.playerId || urlObj.searchParams.get('playerId') || (authUser && authUser.playerId) || '',
      64
    );
    const removedQueue = playerId ? matchmakingQueue.delete(playerId) : false;
    const removedMatch = playerId ? clearPlayerMatchRecord(playerId) : false;
    const removedChampSelect = Boolean(playerId) && removePlayerFromChampSelect(playerId);

    if (playerId) {
      setPlayerPresence(playerId, 'online');
    }

    sendJson(res, 200, {
      ok: true,
      removed: Boolean(removedQueue || removedMatch || removedChampSelect),
    });
    return;
  }

  // --------------------------------------------------------------------------
  // Rooms API (/api/rooms*)
  // --------------------------------------------------------------------------
  if (method === 'GET' && pathname === '/api/rooms') {
    pruneStaleRooms();
    const list = [];
    for (const room of rooms.values()) {
      if (room.requireAuthToken) continue;
      list.push(serializeRoom(room, req));
    }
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

  if (method === 'POST' && (pathname === '/api/rooms' || pathname === '/api/rooms/create')) {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    // Host Custom Lobby password (plaintext stays in this handler only, for the dedicated spawn call)
    const passwordField = readRoomPasswordField(body);
    if (!passwordField.ok) {
      sendJson(res, 400, { ok: false, error: ROOM_PASSWORD_ERROR });
      return;
    }

    pruneStaleRooms();
    pruneMatchmaking();

    const authUser = getAuthenticatedUser(req, urlObj);
    const hostName = sanitizeSingleLine((authUser && authUser.username) || body.hostName || 'Player', 32) || 'Player';
    const roomName =
      sanitizeSingleLine(body.roomName || hostName, 48) || hostName;
    const mapName = extractShortMapName(body.mapName || body.map || 'L_Arena');
    const teamSize = clampInt(body.teamSize, 4, 1, 5);
    const killLimit = clampInt(body.killLimit, 50, 5, 500);
    const maxPlayers = clampInt(body.maxPlayers, teamSize * 2, 2, 10);
    const fillBots = body.fillBots !== undefined ? Boolean(body.fillBots) : true;
    const hostClassId = normalizeHeroId(body.classId || body.hostClassId || 'kachi', 'kachi');
    const protocolVersion = clampInt(body.protocolVersion, PROTOCOL_VERSION, 1, 999);
    const hostPlayerId = sanitizeSingleLine(body.playerId || '', 64);
    const now = Date.now();

    if (isDedicatedCapable()) {
      const roomPassword = passwordField.password;
      const passwordHash = roomPassword ? await hashRoomPassword(roomPassword) : null;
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
        roomPassword,
        passwordHash,
      });
      if (!alloc.ok) {
        sendJson(res, alloc.statusCode || 503, { ok: false, error: alloc.error });
        return;
      }

      const room = alloc.room;
      matchQueuedPlayersToRoom(room, hostPlayerId);

      // Reply to the room's own creator: full endpoint even when locked
      const hostView = serializeRoom(room, req, { reveal: true });
      sendJson(res, 201, {
        ok: true,
        mode: 'dedicated',
        roomId: room.roomId,
        connectEndpoint: room.connectEndpoint,
        wsRelayUrl: hostView.wsRelayUrl,
        room: hostView,
      });
      return;
    }

    // Listen Host / Custom Registry Fallback
    const roomId = sanitizeRoomId(body.roomId) || generateRoomId();
    const passwordHash = passwordField.password ? await hashRoomPassword(passwordField.password) : null;
    // Never overwrite a password-locked room through create (same answer with or without its password)
    if (rooms.get(roomId) && rooms.get(roomId)._passwordHash) {
      sendJson(res, 409, { ok: false, error: 'This room id is already in use.', roomId });
      return;
    }
    const clientPort = clampInt(body.port, DEDICATED_PORT_MIN, 1, 65535);
    const parsedClientEndpoint = parseHostPort(body.connectEndpoint, clientPort);
    const connectEndpoint = parsedClientEndpoint
      ? `${parsedClientEndpoint.host}:${parsedClientEndpoint.port}`
      : `${normalizeRemoteIp(req)}:${clientPort}`;
    const relayTarget = computeRelayTargetForEndpoint(connectEndpoint, false);
    const wsRelayUrl = buildWsRelayUrl(req, relayTarget);

    const listenPlayerCount = clampInt(body.playerCount, 1, 0, maxPlayers);
    const room = {
      roomId,
      matchId: null,
      orchestrator: 'listen',
      roomName,
      hostName,
      connectEndpoint,
      wsRelayUrl,
      mapName,
      teamSize,
      killLimit,
      playerCount: listenPlayerCount,
      maxPlayers,
      phase: sanitizeSingleLine(body.phase || 'LOBBY', 24) || 'LOBBY',
      hostClassId,
      protocolVersion,
      isDedicated: false,
      fillBots,
      updatedAt: now,
      _proc: null,
      _dockerContainerName: null,
      _spawnedPort: null,
      _bootGraceUntil: 0,
      _lastOccupiedAt: now,
      _hadPlayers: listenPlayerCount > 0,
      _relayTarget: relayTarget,
      _passwordHash: passwordHash,
    };
    rooms.set(roomId, room);
    matchQueuedPlayersToRoom(room, hostPlayerId);

    sendJson(res, 201, {
      ok: true,
      mode: 'listen',
      roomId,
      connectEndpoint,
      wsRelayUrl,
      room: serializeRoom(room, req, { reveal: true }),
    });
    return;
  }

  if (method === 'POST' && pathname === '/api/rooms/register') {
    let body;
    try {
      body = await readJsonBody(req);
    } catch (err) {
      sendJson(res, err.statusCode || 400, { ok: false, error: err.message });
      return;
    }

    const passwordField = readRoomPasswordField(body);
    if (!passwordField.ok) {
      sendJson(res, 400, { ok: false, error: ROOM_PASSWORD_ERROR });
      return;
    }

    pruneStaleRooms();

    const roomId = sanitizeRoomId(body.roomId) || generateRoomId();
    // An existing room keeps its lock (see resolveRoomPasswordForUpdate); a new room takes the sent password
    const existingBefore = rooms.get(roomId);
    if (!existingBefore) {
      const releasedUntil = recentlyReleasedRooms.get(roomId) || 0;
      if (releasedUntil > Date.now()) {
        sendJson(res, 410, { ok: false, error: 'Room was closed because no playing accounts remained.' });
        return;
      }
    }
    const passwordUpdate = await resolveRoomPasswordForUpdate(passwordField, existingBefore);
    const passwordHash = passwordUpdate.hash;
    const existing = rooms.get(roomId);
    if (existing !== existingBefore) {
      sendJson(res, 409, { ok: false, error: 'The room changed. Try again.', roomId });
      return;
    }
    // A locked room's endpoint only moves when the caller re-sent its password (stops redirecting its players)
    const keepLockedEndpoint = Boolean(existing && existing._passwordHash && !passwordUpdate.proved);
    // A webhook match host registering into its pre-created room: the agent's relay / public endpoint is
    // authoritative (the server inside the container does not know its host-side address)
    const keepEndpoint = keepLockedEndpoint || Boolean(existing && existing._webhookMatchId);
    const now = Date.now();
    const teamSize = clampInt(body.teamSize, existing ? existing.teamSize : 4, 1, 5);
    const killLimit = clampInt(body.killLimit, existing ? existing.killLimit : 50, 5, 500);
    const maxPlayers = clampInt(body.maxPlayers, teamSize * 2, 2, 10);
    const serverPort = clampInt(body.port, DEDICATED_PORT_MIN, 1, 65535);
    const parsedEndpoint = keepEndpoint ? null : parseHostPort(body.connectEndpoint, serverPort);
    const connectEndpoint = parsedEndpoint
      ? `${parsedEndpoint.host}:${parsedEndpoint.port}`
      : existing
        ? existing.connectEndpoint
        : `${getEffectivePublicHost(req)}:${serverPort}`;

    const isDedicated = body.isDedicated !== undefined ? Boolean(body.isDedicated) : true;
    const isLocalHost =
      normalizeRemoteIp(req) === '127.0.0.1' ||
      (parsedEndpoint && parsedEndpoint.host.toLowerCase() === getEffectivePublicHost(req).toLowerCase());
    const relayTarget = keepEndpoint
      ? existing._relayTarget
      : computeRelayTargetForEndpoint(connectEndpoint, isDedicated && isLocalHost);
    const wsRelayUrl = keepEndpoint ? existing.wsRelayUrl : buildWsRelayUrl(req, relayTarget);

    const room = {
      roomId,
      matchId: sanitizeRoomId(body.matchId) || (existing && existing.matchId) || null,
      orchestrator: (existing && existing.orchestrator) || 'self-registered',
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
      hostClassId: normalizeHeroId(
        body.hostClassId || body.classId || (existing && existing.hostClassId) || 'kachi',
        'kachi'
      ),
      protocolVersion: clampInt(body.protocolVersion, PROTOCOL_VERSION, 1, 999),
      isDedicated,
      fillBots: body.fillBots !== undefined ? Boolean(body.fillBots) : existing ? existing.fillBots : true,
      requireAuthToken: existing ? Boolean(existing.requireAuthToken) : Boolean(body.requireAuthToken),
      updatedAt: now,
      _proc: existing ? existing._proc : null,
      _dockerContainerName: existing ? existing._dockerContainerName : null,
      _webhookMatchId: existing ? existing._webhookMatchId || null : null,
      _webhookContainerName: existing ? existing._webhookContainerName || '' : '',
      _spawnedPort: existing ? existing._spawnedPort : null,
      _bootGraceUntil: 0,
      _relayTarget: relayTarget,
      // Keep matchmaking slot reservations across re-registration; arrived players release theirs
      _reservations: existing ? existing._reservations : undefined,
      _lastOccupiedAt: existing && Number.isFinite(existing._lastOccupiedAt) ? existing._lastOccupiedAt : now,
      _hadPlayers: existing ? Boolean(existing._hadPlayers) : false,
      _passwordHash: passwordHash,
    };
    if (room.playerCount > 0) {
      room._lastOccupiedAt = now;
      room._hadPlayers = true;
    }
    if (existing) releaseRoomReservations(room, room.playerCount - (Number(existing.playerCount) || 0));

    rooms.set(roomId, room);
    pruneMatchmaking();
    matchQueuedPlayersToRoom(room);
    // Unauthenticated route: a locked room's endpoint / relay stay blank here too (the host already knows them)
    const registerView = serializeRoom(room, req);
    sendJson(res, 200, {
      ok: true,
      roomId,
      connectEndpoint: registerView.connectEndpoint,
      wsRelayUrl: registerView.wsRelayUrl,
      room: registerView,
    });
    return;
  }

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

    // Room password: only a heartbeat that re-creates a missing room (lobby restarted) sets the lock; an existing
    // room keeps its own lock (unauthenticated route, see resolveRoomPasswordForUpdate)
    const passwordField = readRoomPasswordField(body);
    if (!passwordField.ok) {
      sendJson(res, 400, { ok: false, error: ROOM_PASSWORD_ERROR });
      return;
    }
    const passwordHash =
      !rooms.get(roomId) && passwordField.password ? await hashRoomPassword(passwordField.password) : null;

    // Reconnect bookkeeping: note matches that went live / hosts that fell back to their lobby (one beat behind)
    sweepReconnectRecords();

    let room = rooms.get(roomId);
    const now = Date.now();

    if (!room) {
      const releasedUntil = recentlyReleasedRooms.get(roomId) || 0;
      if (releasedUntil > now) {
        sendJson(res, 410, { ok: false, error: 'Room was closed because no playing accounts remained.' });
        return;
      }
      if (body.connectEndpoint || body.roomName) {
        const teamSize = clampInt(body.teamSize, 4, 1, 5);
        const maxPlayers = clampInt(body.maxPlayers, teamSize * 2, 2, 10);
        const parsedEp = parseHostPort(body.connectEndpoint, DEDICATED_PORT_MIN);
        const connectEndpoint = parsedEp
          ? `${parsedEp.host}:${parsedEp.port}`
          : `${normalizeRemoteIp(req)}:${DEDICATED_PORT_MIN}`;
        const isDedicated = body.isDedicated !== undefined ? Boolean(body.isDedicated) : true;
        const isLocal =
          normalizeRemoteIp(req) === '127.0.0.1' ||
          (parsedEp && parsedEp.host.toLowerCase() === getEffectivePublicHost(req).toLowerCase());
        const relayTarget = computeRelayTargetForEndpoint(connectEndpoint, isDedicated && isLocal);

        room = {
          roomId,
          matchId: sanitizeRoomId(body.matchId) || null,
          orchestrator: 'self-registered',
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
          hostClassId: normalizeHeroId(body.hostClassId || body.classId || 'kachi', 'kachi'),
          protocolVersion: clampInt(body.protocolVersion, PROTOCOL_VERSION, 1, 999),
          isDedicated,
          fillBots: body.fillBots !== undefined ? Boolean(body.fillBots) : true,
          updatedAt: now,
          _proc: null,
          _dockerContainerName: null,
          _spawnedPort: null,
          _bootGraceUntil: 0,
          _lastOccupiedAt: now,
          _relayTarget: relayTarget,
          _passwordHash: passwordHash,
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
        const prevPlayerCount = room.playerCount;
        room.playerCount = clampInt(body.playerCount, room.playerCount, 0, room.maxPlayers);
        // Hand reserved matchmaking slots back as players actually arrive (no double counting)
        releaseRoomReservations(room, room.playerCount - prevPlayerCount);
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
      if (typeof body.hostName === 'string' && body.hostName.trim()) {
        room.hostName = sanitizeSingleLine(body.hostName, 32);
      }
      if (body.fillBots !== undefined) {
        room.fillBots = Boolean(body.fillBots);
      }
      if (typeof body.hostClassId === 'string' && body.hostClassId.trim()) {
        room.hostClassId = normalizeHeroId(body.hostClassId, room.hostClassId || 'kachi');
      }
      room._bootGraceUntil = 0;
      room.updatedAt = now;
      if ((Number(room.playerCount) || 0) > 0) {
        room._lastOccupiedAt = now;
        room._hadPlayers = true;
      }
    }

    pruneMatchmaking();
    matchQueuedPlayersToRoom(room);

    sendJson(res, 200, {
      ok: true,
      roomId,
      updatedAt: room.updatedAt,
      // Unauthenticated route: a locked room's endpoint / relay stay blank (the host already knows them)
      room: serializeRoom(room, req),
    });
    return;
  }

  const joinTokenMatch = pathname.match(/^\/api\/rooms\/([^/]+)\/join-token$/);
  if (method === 'POST' && joinTokenMatch) {
    const roomId = sanitizeRoomId(decodeURIComponent(joinTokenMatch[1]));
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

    pruneStaleRooms();
    const room = rooms.get(roomId);
    if (!room) {
      sendJson(res, 404, { ok: false, error: 'Room not found', roomId });
      return;
    }

    const authUser = getAuthenticatedUser(req, urlObj);
    const playerId = sanitizeSingleLine(
      (authUser && authUser.playerId) || body.playerId || '',
      64
    );
    const playerName =
      sanitizeSingleLine(
        (authUser && authUser.username) || body.playerName || 'Player',
        32
      ) || 'Player';
    if (!playerId) {
      sendJson(res, 400, { ok: false, error: 'playerId is required' });
      return;
    }

    // Password-locked room: check BEFORE any slot is reserved or token signed
    let roomPass = '';
    if (room._passwordHash) {
      const failKey = `${normalizeRemoteIp(req)}|${room.roomId}`;
      const nowMs = Date.now();
      if (roomPasswordFailureCount(failKey, nowMs) >= ROOM_PASSWORD_MAX_FAILS) {
        sendJson(res, 429, {
          ok: false,
          error: 'Too many wrong tries. Wait a minute and try again.',
          code: 'ROOM_PASSWORD_RATE',
        });
        return;
      }
      const given = typeof body.password === 'string' ? body.password : '';
      const lockHash = room._passwordHash;
      if (!given || !(await verifyRoomPassword(given, lockHash))) {
        // An empty try (client did not know the room is locked) does not count toward the limit
        if (given) recordRoomPasswordFailure(failKey, nowMs);
        sendJson(res, 403, { ok: false, error: 'Wrong room password.', code: 'ROOM_PASSWORD' });
        return;
      }
      // The room may have been removed / re-locked while the hash was being checked
      const current = rooms.get(roomId);
      if (current !== room || room._passwordHash !== lockHash) {
        sendJson(res, 409, { ok: false, error: 'The room changed. Refresh and try again.', roomId });
        return;
      }
      roomPass = given;
    }

    const spectator = Boolean(body.spectator);
    const existingRoster = openRoomRosters.get(room.roomId);
    const existingMember =
      existingRoster && Array.isArray(existingRoster.players)
        ? existingRoster.players.find((p) => p.playerId === playerId && !p.isBot && !p.abandoned)
        : null;

    const requestedHero = body.heroId || body.classId;
    const heroId = normalizeHeroId(
      requestedHero || (existingMember && existingMember.heroId) || 'kachi',
      'kachi'
    );

    let team;
    if (spectator) {
      team = 2; // the match server checks the token against ?KWTeam=spectator
    } else if (body.team === 0 || body.team === 1 || body.team === '0' || body.team === '1') {
      team = Number(body.team);
    } else if (existingMember && (existingMember.team === 0 || existingMember.team === 1)) {
      team = existingMember.team;
    } else {
      const occupied = (Number(room.playerCount) || 0) + roomReservedSlots(room);
      team = occupied % 2;
    }

    const signMatchId = String(room.matchId || room.roomId);
    let matchToken = '';
    let tokenExpiresAt = null;
    if (room.isDedicated) {
      const signed = signMatchToken({
        matchId: signMatchId,
        playerId,
        heroId,
        team,
      });
      matchToken = signed.matchToken;
      tokenExpiresAt = signed.expUnixSec;
    }

    if (!spectator) {
      reserveRoomSlot(room, playerId);
      rememberOpenRoomPlayer(room, {
        playerId,
        playerName,
        heroId,
        team,
        signMatchId,
      });
    }

    // Open room, or the caller just proved the password: full endpoint / relay
    const serialized = serializeRoom(room, req, { reveal: true });
    sendJson(res, 200, {
      ok: true,
      matchId: signMatchId,
      matchToken,
      tokenExpiresAt,
      roomId: room.roomId,
      roomName: room.roomName,
      connectEndpoint: room.connectEndpoint,
      wsRelayUrl: serialized.wsRelayUrl,
      mapName: room.mapName,
      heroId,
      team,
      teamSize: room.teamSize,
      killLimit: room.killLimit,
      fillBots: room.fillBots,
      dedicatedAvailable: Boolean(room.isDedicated),
      spectator,
      hasPassword: Boolean(room._passwordHash),
      // Echo of the password this caller sent, so the client can forward it to the game (-KWRoomPass)
      roomPass,
    });
    return;
  }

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
    cleanupRoomResources(room, roomId);

    sendJson(res, 200, { ok: true, removed: true, roomId });
    return;
  }

  sendJson(res, 404, { ok: false, error: `Unknown API route: ${method} ${pathname}` });
}

// ============================================================================
// Shared RFC-6455 WebSocket Framing Engine
// ============================================================================

function encodeWsFrame(opcode, payloadBuffer) {
  const payload = Buffer.isBuffer(payloadBuffer)
    ? payloadBuffer
    : Buffer.from(payloadBuffer || '');
  const len = payload.length;
  const headerLen = len < 126 ? 2 : len <= 0xffff ? 4 : 10;
  const frame = Buffer.allocUnsafe(headerLen + len);
  frame[0] = 0x80 | (opcode & 0x0f);

  if (len < 126) {
    frame[1] = len;
  } else if (len <= 0xffff) {
    frame[1] = 126;
    frame.writeUInt16BE(len, 2);
  } else {
    frame[1] = 127;
    frame.writeBigUInt64BE(BigInt(len), 2);
  }

  if (len > 0) {
    payload.copy(frame, headerLen);
  }
  return frame;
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

function completeWsHandshake(req, socket) {
  const wsKey = req.headers['sec-websocket-key'];
  const acceptKey = crypto.createHash('sha1').update(wsKey.trim() + WS_GUID).digest('base64');
  const responseHeaders = [
    'HTTP/1.1 101 Switching Protocols',
    'Upgrade: websocket',
    'Connection: Upgrade',
    `Sec-WebSocket-Accept: ${acceptKey}`,
  ];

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
}

function attachWsFrameParser(socket, head, { maxFrameBytes = WS_MAX_FRAME_BYTES, onMessage, onClose, onActivity }) {
  let rxBuffer = Buffer.alloc(0);
  let fragOpcode = 0;
  let fragChunks = [];
  let fragTotalLen = 0;
  let stopped = false;

  function stop(code, reason) {
    if (stopped) return;
    stopped = true;
    onClose(code, reason);
  }

  function processIncomingBytes(chunk) {
    if (stopped || !chunk || chunk.length === 0) return;
    if (onActivity) onActivity();
    rxBuffer = rxBuffer.length === 0 ? chunk : Buffer.concat([rxBuffer, chunk]);

    while (rxBuffer.length >= 2 && !stopped) {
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
        if (bigLen > BigInt(maxFrameBytes)) {
          stop(1009, 'Frame too large');
          return;
        }
        payloadLen = Number(bigLen);
        offset += 8;
      }

      if (payloadLen > maxFrameBytes) {
        stop(1009, 'Frame too large');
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

      if (opcode === 0x8) {
        stop(1000, '');
        return;
      }
      if (opcode === 0x9) {
        if (!socket.destroyed && socket.writable) {
          socket.write(encodeWsFrame(0xA, payload));
        }
        continue;
      }
      if (opcode === 0xA) {
        continue;
      }

      if (opcode === 0x1 || opcode === 0x2) {
        if (fin && fragChunks.length === 0) {
          onMessage(opcode, payload);
        } else {
          fragOpcode = opcode;
          fragChunks = [payload];
          fragTotalLen = payload.length;
        }
      } else if (opcode === 0x0 && fragOpcode !== 0) {
        fragTotalLen += payload.length;
        if (fragTotalLen > maxFrameBytes) {
          stop(1009, 'Fragmented message too large');
          return;
        }
        fragChunks.push(payload);
        if (fin) {
          const full = Buffer.concat(fragChunks, fragTotalLen);
          const msgOp = fragOpcode;
          fragOpcode = 0;
          fragChunks = [];
          fragTotalLen = 0;
          onMessage(msgOp, full);
        }
      } else {
        stop(1002, 'Unsupported opcode');
        return;
      }
    }
  }

  socket.on('data', processIncomingBytes);
  socket.on('end', () => stop(1000, ''));
  socket.on('close', () => stop(1000, ''));
  socket.on('error', () => stop(1011, 'Socket error'));

  if (head && head.length > 0) {
    processIncomingBytes(head);
  }
}

// ============================================================================
// WebSocket Upgrade Router (/udp, /ws-relay, /ws-lobby + ${BASE_PATH}/*)
// ============================================================================

function handleWsUpgrade(req, socket, head) {
  let urlObj;
  try {
    urlObj = new URL(req.url || '/', `http://${req.headers.host || 'localhost'}`);
  } catch {
    rejectUpgrade(socket, '400 Bad Request', 'Malformed URL');
    return;
  }

  const upgradeHeader = String(req.headers.upgrade || '').toLowerCase();
  const wsKey = req.headers['sec-websocket-key'];
  if (upgradeHeader !== 'websocket' || typeof wsKey !== 'string' || !wsKey.trim()) {
    rejectUpgrade(socket, '400 Bad Request', 'Invalid WebSocket upgrade headers');
    return;
  }

  const normWsPath = (urlObj.pathname || '/').replace(/\/{2,}/g, '/');
  const effectiveWsPath =
    BASE_PATH && normWsPath.startsWith(BASE_PATH + '/')
      ? normWsPath.slice(BASE_PATH.length)
      : normWsPath;

  const isNativeUdpPath = effectiveWsPath === '/udp' || effectiveWsPath === '/udp/';
  const isLegacyRelayPath = effectiveWsPath === '/ws-relay' || effectiveWsPath === '/ws-relay/';
  const isLobbyPath = effectiveWsPath === '/ws-lobby' || effectiveWsPath === '/ws-lobby/';
  const isArenaWsPath =
    effectiveWsPath === '/arena/ws' ||
    effectiveWsPath === '/arena/ws/' ||
    effectiveWsPath === '/arena-ws' ||
    effectiveWsPath === '/arena-ws/';

  if (isArenaWsPath) {
    handleArenaWsUpgrade(
      req,
      socket,
      head,
      {
        encodeWsFrame,
        buildCloseFrame,
        rejectUpgrade,
        completeWsHandshake,
        attachWsFrameParser,
      },
      { maxFrameBytes: WS_MAX_FRAME_BYTES }
    );
    return;
  }

  if (isLobbyPath) {
    handleWsLobbyUpgrade(req, socket, head, urlObj);
    return;
  }

  if (isNativeUdpPath || isLegacyRelayPath) {
    handleWsUdpRelayUpgrade(req, socket, head, urlObj, isNativeUdpPath);
    return;
  }

  const supported = BASE_PATH
    ? `${BASE_PATH}/udp, ${BASE_PATH}/ws-relay, ${BASE_PATH}/ws-lobby, ${BASE_PATH}/arena/ws, ${BASE_PATH}/arena-ws, /udp, /ws-relay, /ws-lobby, /arena/ws, /arena-ws`
    : '/udp, /ws-relay, /ws-lobby, /arena/ws, /arena-ws';
  rejectUpgrade(socket, '404 Not Found', `WebSocket endpoints are: ${supported}`);
}

function handleWsLobbyUpgrade(req, socket, head, urlObj) {
  const user = getAuthenticatedUser(req, urlObj);
  if (!user) {
    rejectUpgrade(socket, '401 Unauthorized', 'Valid session token (?token=<jwt> or Bearer) required');
    return;
  }

  completeWsHandshake(req, socket);

  const playerId = user.playerId;
  const username = user.username;
  let lastActivity = Date.now();

  const client = {
    socket,
    playerId,
    username,
    connectedAt: lastActivity,
    closed: false,
    close(code = 1000, reason = '') {
      if (client.closed) return;
      client.closed = true;
      clearInterval(idleTimer);
      allLobbyClients.delete(client);
      const set = lobbyClientsByPlayer.get(playerId);
      if (set) {
        set.delete(client);
        if (set.size === 0) {
          lobbyClientsByPlayer.delete(playerId);
          if (playerStatusOverrides.get(playerId) === 'online') {
            playerStatusOverrides.delete(playerId);
          }
        }
      }
      broadcastPresenceUpdate(playerId);
      try {
        if (!socket.destroyed && socket.writable) {
          socket.write(buildCloseFrame(code, reason));
          socket.end();
        }
      } catch {
        // ignore
      }
      setTimeout(() => {
        if (!socket.destroyed) socket.destroy();
      }, 250).unref();
    },
  };

  allLobbyClients.add(client);
  if (!lobbyClientsByPlayer.has(playerId)) {
    lobbyClientsByPlayer.set(playerId, new Set());
  }
  lobbyClientsByPlayer.get(playerId).add(client);

  const idleTimer = setInterval(() => {
    if (Date.now() - lastActivity > WS_LOBBY_IDLE_MS) {
      client.close(1000, 'Idle timeout');
    }
  }, 15_000);
  idleTimer.unref();

  // Send initial welcome + presence + recent global chat
  sendWsJson(client, {
    type: 'welcome',
    playerId,
    username,
    status: getEffectivePlayerStatus(playerId),
    players: getOnlinePresenceList(),
    recentChat: globalChatHistory.slice(-25),
    serverTime: Date.now(),
  });
  broadcastPresenceUpdate(playerId);

  // If player already has an active champ select, sync them immediately
  const activeCsId = playerChampSelectMap.get(playerId);
  if (activeCsId) {
    const session = champSelectSessions.get(activeCsId);
    if (session && session.phase === 'champ_select') {
      const serialized = serializeChampSelectForPlayer(session, playerId);
      sendWsJson(client, { type: 'CHAMP_SELECT_START', ...serialized, match: serialized });
    }
  }

  // Replay a MATCH_START that was never pushed (the socket was down when the match started). Only an
  // undelivered handoff is replayed, so returning to the lobby after a launch never re-sends an old match.
  const pendingMatch = matchmakingMatches.get(playerId);
  if (
    pendingMatch &&
    pendingMatch.mode === 'champ_select' &&
    pendingMatch.handoff &&
    !pendingMatch.wsDelivered &&
    Date.now() < pendingMatch.expiresAt
  ) {
    pendingMatch.wsDelivered = true;
    sendWsJson(client, {
      type: 'MATCH_START',
      ...pendingMatch.handoff,
      message: pendingMatch.message,
      payload: pendingMatch.handoff,
    });
  }

  const reqSnapshot = {
    headers: { ...req.headers },
    socket: { encrypted: Boolean(req.socket && req.socket.encrypted), remoteAddress: req.socket && req.socket.remoteAddress },
  };

  attachWsFrameParser(socket, head, {
    maxFrameBytes: 65_536,
    onActivity: () => {
      lastActivity = Date.now();
    },
    onClose: (code, reason) => client.close(code, reason),
    onMessage: (_opcode, payload) => {
      let msg;
      try {
        msg = JSON.parse(payload.toString('utf8'));
      } catch {
        sendWsJson(client, { type: 'error', error: 'Invalid JSON message' });
        return;
      }
      if (!msg || typeof msg !== 'object') return;

      const msgType = String(msg.type || '').trim();

      if (msgType === 'ping') {
        sendWsJson(client, { type: 'pong', ts: msg.ts || Date.now(), serverTime: Date.now() });
        return;
      }

      if (msgType === 'presence') {
        const nextStatus = String(msg.status || '').trim();
        if (['online', 'in_queue', 'champ_select', 'in_game'].includes(nextStatus)) {
          setPlayerPresence(playerId, nextStatus);
        }
        return;
      }

      if (msgType === 'chat') {
        const channel = sanitizeSingleLine(String(msg.channel || 'global'), 64) || 'global';
        const text = sanitizeSingleLine(String(msg.text || ''), 300);
        if (!text) return;

        const chatMsg = {
          id: `msg-${crypto.randomBytes(4).toString('hex')}`,
          type: 'chat',
          channel,
          senderId: playerId,
          senderName: username,
          text,
          timestamp: Date.now(),
        };

        if (channel.startsWith('match:')) {
          const matchId = sanitizeRoomId(channel.slice(6));
          if (!matchId) return;
          if (!matchChatHistory.has(matchId)) matchChatHistory.set(matchId, []);
          const arr = matchChatHistory.get(matchId);
          arr.push(chatMsg);
          if (arr.length > MAX_CHAT_HISTORY) arr.shift();

          const recipients = new Set([playerId]);
          const cs = champSelectSessions.get(matchId);
          if (cs) {
            for (const p of cs.players) {
              if (!p.isBot) recipients.add(p.playerId);
            }
          }
          const active = activeMatches.get(matchId);
          if (active) {
            for (const p of active.players) {
              if (!p.isBot) recipients.add(p.playerId);
            }
          }
          for (const rid of recipients) {
            sendToPlayerWs(rid, chatMsg);
          }
        } else {
          globalChatHistory.push(chatMsg);
          if (globalChatHistory.length > MAX_CHAT_HISTORY) globalChatHistory.shift();
          broadcastLobbyWs(chatMsg);
        }
        return;
      }

      if (msgType === 'match_accept') {
        const resAcc = handleMatchAccept({
          matchId: sanitizeRoomId(msg.matchId || ''),
          playerId,
        });
        if (!resAcc.ok) {
          sendWsJson(client, { type: 'error', error: resAcc.error });
        }
        return;
      }

      if (msgType === 'champ_select') {
        const resSel = handleChampSelectHover({
          matchId: sanitizeRoomId(msg.matchId || ''),
          playerId,
          heroId: sanitizeSingleLine(msg.heroId || '', 32),
        });
        if (!resSel.ok) {
          sendWsJson(client, { type: 'error', error: resSel.error });
        }
        return;
      }

      if (msgType === 'champ_lock') {
        lockChampionForMatch({
          matchId: sanitizeRoomId(msg.matchId || ''),
          playerId,
          heroId: sanitizeSingleLine(msg.heroId || '', 32),
          req: reqSnapshot,
        })
          .then((resLock) => {
            if (!resLock.ok) {
              sendWsJson(client, { type: 'error', error: resLock.error });
            }
          })
          .catch((err) => {
            console.error('[ws-lobby] champ_lock error:', err);
            sendWsJson(client, { type: 'error', error: 'Failed to lock champion' });
          });
        return;
      }
    },
  });
}

function handleWsUdpRelayUpgrade(req, socket, head, urlObj, isNativeUdpPath) {
  let targetHost = WS_RELAY_DEFAULT_HOST;
  let targetPort = WS_RELAY_DEFAULT_PORT;

  const toParam = urlObj.searchParams.get('to');
  const targetParam = urlObj.searchParams.get('target');
  const hostParam = urlObj.searchParams.get('host');
  const portParam = urlObj.searchParams.get('port');
  const combinedParam = isNativeUdpPath ? toParam || targetParam : targetParam || toParam;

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

  const udpTargetIp = resolveLocalUdpDestination(targetHost, targetPort);
  completeWsHandshake(req, socket);

  const udpSocket = dgram.createSocket({ type: 'udp4', recvBufferSize: 262_144, sendBufferSize: 262_144 });
  let closed = false;
  let lastActivity = Date.now();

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
    // Drop stale datagrams once TCP write queue exceeds WS_RELAY_MAX_QUEUE_BYTES (32 KB) so congested
    // browser links stay responsive instead of accumulating seconds of bufferbloat ping spikes.
    if (socket.writableLength > WS_RELAY_MAX_QUEUE_BYTES) return;
    lastActivity = Date.now();
    try {
      // Zero extra framing bytes: 1 UDP datagram === 1 RFC-6455 binary (0x2) WebSocket message
      socket.write(encodeWsFrame(0x2, msg));
    } catch {
      session.close(1011, 'Write failed');
    }
  });

  let lastTransientDnsLogAt = 0;
  udpSocket.on('error', (err) => {
    // Freshly spawned webhook containers (e.g. kachiwars-dedi-1) can return ENOTFOUND/EAI_AGAIN for
    // ~1-2 s while Docker attaches them to the bridge network; keep the WS session alive so UE retries succeed.
    if (err && (err.code === 'ENOTFOUND' || err.code === 'EAI_AGAIN')) {
      const now = Date.now();
      if (now - lastTransientDnsLogAt >= 2000) {
        lastTransientDnsLogAt = now;
        console.warn(`[ws-relay] Waiting for container DNS (${session.target}): ${err.message}`);
      }
      return;
    }
    console.error(`[ws-relay] UDP socket error (${session.target}): ${err.message}`);
    session.close(1011, 'UDP relay error');
  });

  udpSocket.bind(0, '0.0.0.0');

  const idleTimer = setInterval(() => {
    if (Date.now() - lastActivity > WS_RELAY_IDLE_MS) {
      session.close(1000, 'Idle timeout');
    }
  }, 10_000);
  idleTimer.unref();

  attachWsFrameParser(socket, head, {
    maxFrameBytes: WS_MAX_FRAME_BYTES,
    onActivity: () => {
      lastActivity = Date.now();
    },
    onClose: (code, reason) => session.close(code, reason),
    onMessage: (_opcode, payload) => {
      if (closed || !payload || payload.length === 0) return;
      lastActivity = Date.now();
      udpSocket.send(payload, targetPort, udpTargetIp, (err) => {
        if (err && !closed) {
          if (err.code === 'ENOTFOUND' || err.code === 'EAI_AGAIN') {
            const now = Date.now();
            if (now - lastTransientDnsLogAt >= 2000) {
              lastTransientDnsLogAt = now;
              console.warn(`[ws-relay] Waiting for container DNS (${session.target}): ${err.message}`);
            }
            return;
          }
          console.error(`[ws-relay] UDP send error (${session.target}): ${err.message}`);
        }
      });
    },
  });
}

// ============================================================================
// Dual Static Web Host (App A Lobby SPA + App B UE 5.9 Wasm — webdoctor.py Compliant)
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
  '.webmanifest': 'application/manifest+json; charset=utf-8',
  '.map': 'application/json; charset=utf-8',
  '.png': 'image/png',
  '.jpg': 'image/jpeg',
  '.jpeg': 'image/jpeg',
  '.webp': 'image/webp',
  '.avif': 'image/avif',
  '.gif': 'image/gif',
  '.svg': 'image/svg+xml',
  '.ico': 'image/x-icon',
  '.woff': 'font/woff',
  '.woff2': 'font/woff2',
  '.ttf': 'font/ttf',
  '.otf': 'font/otf',
  '.mp3': 'audio/mpeg',
  '.ogg': 'audio/ogg',
  '.wav': 'audio/wav',
  '.m4a': 'audio/mp4',
  '.aac': 'audio/aac',
  '.mp4': 'video/mp4',
  '.webm': 'video/webm',
  '.glb': 'model/gltf-binary',
  '.gltf': 'model/gltf+json',
  '.ktx2': 'image/ktx2',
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
  return /[.-][0-9a-zA-Z_-]{8,}\./.test(fileName);
}

function resolveSafeFileInDir(rootDir, relUrlPath) {
  if (!relUrlPath || relUrlPath.includes('\0')) return null;
  let decoded;
  try {
    decoded = decodeURIComponent(relUrlPath);
  } catch {
    return null;
  }
  // Normalize double-slash segments (<dir>//<name>) per UE 5.9 webdoctor.py compliance
  const normalized = decoded.replace(/\/{2,}/g, '/').replace(/^\/+/, '');
  const candidate = path.resolve(rootDir, normalized || 'index.html');
  const rootWithSep = rootDir.endsWith(path.sep) ? rootDir : rootDir + path.sep;
  if (candidate !== rootDir && !candidate.startsWith(rootWithSep)) {
    return null;
  }
  return candidate;
}

function serveFileFromRoot(req, res, rootDir, relPath, { forceNoCache = false, extraHeaders = {} } = {}) {
  const targetPath = resolveSafeFileInDir(rootDir, relPath);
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

  // UE 5.9 Wasm webdoctor.py rule: Range requests MUST serve raw uncompressed bytes (206);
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
  const baseName = path.basename(targetPath);
  const cacheControl =
    forceNoCache || ext === '.html' || ext === '.htm' || !isHashedAsset(baseName)
      ? 'no-cache'
      : 'public, max-age=31536000, immutable';
  const etag = `W/"${stat.size.toString(16)}-${Math.floor(stat.mtimeMs).toString(16)}-${contentEncoding || 'raw'}"`;

  const headers = {
    ...getCrossOriginIsolationHeaders(),
    'Access-Control-Allow-Origin': '*',
    'Access-Control-Expose-Headers': 'Content-Range, Content-Length',
    'Accept-Ranges': 'bytes',
    'Content-Type': mimeType,
    'Cache-Control': cacheControl,
    ETag: etag,
    'Last-Modified': stat.mtime.toUTCString(),
    Vary: 'Accept-Encoding',
    ...extraHeaders,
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

function getArenaIsolationHeaders() {
  return {
    'Cross-Origin-Opener-Policy': 'same-origin',
    'Cross-Origin-Embedder-Policy': 'require-corp',
    'Cross-Origin-Resource-Policy': 'same-origin',
  };
}

function sendArenaVersion(req, res) {
  const versionInfo = getArenaClientVersion();
  const body = Buffer.from(JSON.stringify(versionInfo), 'utf8');
  const headers = {
    ...getBaseCorsHeaders(),
    ...getArenaIsolationHeaders(),
    'Content-Type': 'application/json; charset=utf-8',
    'Content-Length': String(body.length),
    'Cache-Control': 'no-store',
  };
  res.writeHead(200, headers);
  res.end((req.method || 'GET').toUpperCase() === 'HEAD' ? undefined : body);
}

function tryServeArenaFile(req, res, relPath) {
  const arenaDir = getEffectiveArenaDistDir();
  const extraHeaders = getArenaIsolationHeaders();
  if (serveFileFromRoot(req, res, arenaDir, relPath, { forceNoCache: false, extraHeaders })) {
    return true;
  }
  const cleanRel = (relPath || '').replace(/^\/+/, '');
  const hasExt = path.extname(cleanRel).length > 0;
  if (!hasExt && isArenaClientReady()) {
    return serveFileFromRoot(req, res, arenaDir, 'index.html', { forceNoCache: true, extraHeaders });
  }
  return false;
}

function handleArenaSubpath(req, res, rel) {
  if (tryServeArenaFile(req, res, rel)) return;
  if (!isArenaClientReady() && (rel === 'index.html' || !path.extname(rel))) {
    res.writeHead(503, {
      ...getArenaIsolationHeaders(),
      'Content-Type': 'text/plain; charset=utf-8',
      'Cache-Control': 'no-store',
    });
    res.end('Kachi Arena client is not built yet (run npm run build -w client in Tools/KachiArena).');
    return;
  }
  res.writeHead(404, {
    ...getArenaIsolationHeaders(),
    'Content-Type': 'text/plain; charset=utf-8',
  });
  res.end('Arena asset not found');
}

function tryServeWasmFile(req, res, relPath) {
  return serveFileFromRoot(req, res, WASM_DIST_DIR, relPath, { forceNoCache: true });
}

function tryServeLobbyFile(req, res, relPath) {
  const lobbyDir = getEffectiveLobbyDistDir();
  if (serveFileFromRoot(req, res, lobbyDir, relPath, { forceNoCache: false })) {
    return true;
  }
  // SPA client-side route fallback for extensionless paths (e.g. /kachiwar/store, /kachiwar/champions)
  const cleanRel = (relPath || '').replace(/^\/+/, '');
  const hasExt = path.extname(cleanRel).length > 0;
  if (!hasExt && isLobbyReady()) {
    return serveFileFromRoot(req, res, lobbyDir, 'index.html', { forceNoCache: true });
  }
  return false;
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

function renderStatusLandingHtml(req) {
  pruneStaleRooms();
  pruneMatchmaking();
  const uptimeSec = Math.floor((Date.now() - serverStartMs) / 1000);
  const publicHost = getEffectivePublicHost(req);
  const lobbyReady = isLobbyReady();
  const wasmReady = isWasmReady();
  const arenaReady = isArenaAvailable();
  const engineUrl = `${BASE_PATH || ''}/engine/`;
  const arenaUrl = `${BASE_PATH || ''}/arena/`;

  return `<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8" />
  <meta name="viewport" content="width=device-width, initial-scale=1" />
  <title>Kachi Wars v${SERVER_VERSION} — Simso Lobby &amp; UE 5.9 Wasm Host</title>
  <style>
    :root {
      color-scheme: dark;
      --bg: #060b16;
      --panel: #0c1628;
      --border: #1e293b;
      --text: #e2e8f0;
      --muted: #94a3b8;
      --accent: #00e5ff;
      --ok: #10b981;
      --warn: #f5b83d;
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
    .wrap { max-width: 920px; margin: 0 auto; }
    h1 { margin: 0 0 8px; font-size: 28px; letter-spacing: 0.02em; }
    .sub { color: var(--muted); margin: 0 0 24px; }
    .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(170px, 1fr)); gap: 14px; margin-bottom: 24px; }
    .card { background: var(--panel); border: 1px solid var(--border); border-radius: 12px; padding: 16px; }
    .label { font-size: 11px; text-transform: uppercase; letter-spacing: 0.08em; color: var(--muted); margin-bottom: 6px; }
    .val { font-size: 19px; font-weight: 700; }
    .ok { color: var(--ok); }
    .warn { color: var(--warn); }
    .accent { color: var(--accent); }
    a.btn { display: inline-block; padding: 10px 18px; border-radius: 8px; background: var(--accent); color: #060b16; font-weight: 700; text-decoration: none; margin-right: 10px; }
    code { font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace; color: var(--accent); }
    .badge { display: inline-block; padding: 4px 10px; border-radius: 999px; font-size: 12px; font-weight: 600; background: rgba(0, 229, 255, 0.14); color: var(--accent); margin-right: 8px; margin-bottom: 8px; }
  </style>
</head>
<body>
  <div class="wrap">
    <h1>PC WORTH &middot; KACHI WARS v${SERVER_VERSION}</h1>
    <p class="sub">Unified Simso League-of-Legends Backend: App A Lobby SPA, App B UE 5.9 Wasm Engine, Auth/Store/History, Real-Time WebSocket Hub, HMAC Match Signer &amp; UDP Relay.</p>

    <div class="grid">
      <div class="card"><div class="label">Server Health</div><div class="val ok">ONLINE</div></div>
      <div class="card"><div class="label">App A Lobby SPA</div><div class="val ${lobbyReady ? 'ok' : 'warn'}">${lobbyReady ? 'READY' : 'NOT BUILT'}</div></div>
      <div class="card"><div class="label">App B UE 5.9 Wasm</div><div class="val ${wasmReady ? 'ok' : 'warn'}">${wasmReady ? 'READY' : 'NOT DEPLOYED'}</div></div>
      <div class="card"><div class="label">App C Kachi Arena</div><div class="val ${arenaReady ? 'ok' : 'warn'}">${arenaReady ? 'READY' : 'NOT BUILT'}</div></div>
      <div class="card"><div class="label">Orchestrator</div><div class="val accent">${escapeHtml(ORCHESTRATOR_MODE.toUpperCase())}</div></div>
      <div class="card"><div class="label">Online Lobby Users</div><div class="val accent">${lobbyClientsByPlayer.size}</div></div>
    </div>

    <div class="card" style="margin-bottom:20px;">
      <div class="label">Quick Launch &amp; Endpoints</div>
      <div style="margin:10px 0 14px;">
        ${arenaReady ? `<a class="btn" href="${escapeHtml(arenaUrl)}">Launch Kachi Arena (16-Hero Brawl)</a>` : ''}
        ${wasmReady ? `<a class="btn" href="${escapeHtml(engineUrl)}">Launch 3D UE 5.9 Arena</a>` : ''}
      </div>
      <div style="color:var(--muted);font-size:13px;line-height:1.7;">
        Host: <code>${escapeHtml(publicHost)}</code> &middot; Uptime: <code>${uptimeSec}s</code><br/>
        App A Lobby: <code>${escapeHtml(BASE_PATH || '')}/</code> &middot;
        App B Engine: <code>${escapeHtml(engineUrl)}</code> &middot;
        App C Arena: <code>${escapeHtml(arenaUrl)}</code> &middot;
        Health: <code>${escapeHtml(BASE_PATH || '')}/api/health</code><br/>
        WS Lobby: <code>${escapeHtml(BASE_PATH || '')}/ws-lobby</code> &middot;
        WS Arena: <code>${escapeHtml(BASE_PATH || '')}/arena/ws</code> &middot;
        WS UDP Relay: <code>${escapeHtml(BASE_PATH || '')}/udp</code>
      </div>
    </div>

    <div class="card">
      <div class="label">Browser Isolation Status</div>
      <div>
        <span class="badge" id="coiBadge">Cross-Origin Isolated: checking...</span>
        <span class="badge" id="sabBadge">SharedArrayBuffer: checking...</span>
        <span class="badge" id="webgpuBadge">WebGPU: checking...</span>
      </div>
    </div>
  </div>
  <script>
    (function () {
      document.getElementById('coiBadge').textContent = 'Cross-Origin Isolated: ' + (window.crossOriginIsolated ? 'YES' : 'NO');
      document.getElementById('sabBadge').textContent = 'SharedArrayBuffer: ' + (typeof SharedArrayBuffer !== 'undefined' ? 'AVAILABLE' : 'BLOCKED');
      document.getElementById('webgpuBadge').textContent = 'WebGPU: ' + (navigator.gpu ? 'AVAILABLE' : 'UNAVAILABLE');
    })();
  </script>
</body>
</html>`;
}

function sendStatusLanding(req, res) {
  const html = Buffer.from(renderStatusLandingHtml(req), 'utf8');
  res.writeHead(200, {
    ...getCrossOriginIsolationHeaders(),
    'Content-Type': 'text/html; charset=utf-8',
    'Content-Length': String(html.length),
    'Cache-Control': 'no-cache',
  });
  res.end((req.method || 'GET').toUpperCase() === 'HEAD' ? undefined : html);
}

function sendStaticNotFound(res, text = 'Not Found') {
  res.writeHead(404, {
    ...getCrossOriginIsolationHeaders(),
    'Content-Type': 'text/plain; charset=utf-8',
  });
  res.end(text);
}

function handleWasmSubpath(req, res, rel) {
  if (tryServeWasmFile(req, res, rel)) return;
  if (rel === 'index.html') {
    sendStatusLanding(req, res);
    return;
  }
  sendStaticNotFound(res, 'Wasm asset not found');
}

function handleLobbySubpath(req, res, rel) {
  if (isLobbyReady()) {
    if (tryServeLobbyFile(req, res, rel)) return;
    sendStaticNotFound(res, 'Lobby asset not found');
    return;
  }
  // Clean fallback when LobbyWeb/dist/index.html is not built yet
  if (tryServeWasmFile(req, res, rel)) return;
  if (rel === 'index.html' || !path.extname(rel)) {
    sendStatusLanding(req, res);
    return;
  }
  sendStaticNotFound(res, 'Asset not found');
}

function handleStaticRequest(req, res, urlObj) {
  // Collapse consecutive slashes (<dir>//<name>) per UE 5.9 webdoctor.py compliance
  const pathname = (urlObj.pathname || '/').replace(/\/{2,}/g, '/');
  const method = (req.method || 'GET').toUpperCase();

  if (
    method === 'OPTIONS' &&
    (pathname === '/arena/version' || (BASE_PATH && pathname === `${BASE_PATH}/arena/version`))
  ) {
    res.writeHead(204, { ...getBaseCorsHeaders(), ...getArenaIsolationHeaders() });
    res.end();
    return;
  }

  if (method !== 'GET' && method !== 'HEAD') {
    res.writeHead(405, {
      ...getCrossOriginIsolationHeaders(),
      'Content-Type': 'text/plain; charset=utf-8',
    });
    res.end('Method Not Allowed');
    return;
  }

  // 0. App C (Kachi Arena) under BASE_PATH: /kachiwar/arena -> 302 /kachiwar/arena/, /kachiwar/arena/version, /kachiwar/arena/*
  if (BASE_PATH && pathname === `${BASE_PATH}/arena`) {
    res.writeHead(302, {
      ...getArenaIsolationHeaders(),
      Location: `${BASE_PATH}/arena/${urlObj.search || ''}`,
    });
    res.end();
    return;
  }
  if (BASE_PATH && pathname === `${BASE_PATH}/arena/version`) {
    sendArenaVersion(req, res);
    return;
  }
  if (BASE_PATH && pathname.startsWith(`${BASE_PATH}/arena/`)) {
    const rel = pathname.slice(`${BASE_PATH}/arena/`.length) || 'index.html';
    handleArenaSubpath(req, res, rel);
    return;
  }

  // 1. App B under BASE_PATH: /kachiwar/engine -> 302 /kachiwar/engine/ and /kachiwar/engine/* -> wasm-dist/
  if (BASE_PATH && pathname === `${BASE_PATH}/engine`) {
    res.writeHead(302, {
      ...getCrossOriginIsolationHeaders(),
      Location: `${BASE_PATH}/engine/${urlObj.search || ''}`,
    });
    res.end();
    return;
  }
  if (BASE_PATH && pathname.startsWith(`${BASE_PATH}/engine/`)) {
    const rel = pathname.slice(`${BASE_PATH}/engine/`.length) || 'index.html';
    handleWasmSubpath(req, res, rel);
    return;
  }

  // 2. App A under BASE_PATH: /kachiwar -> 302 /kachiwar/ and /kachiwar/* -> LobbyWeb/dist/ (or fallback)
  if (BASE_PATH && pathname === BASE_PATH) {
    res.writeHead(302, {
      ...getCrossOriginIsolationHeaders(),
      Location: `${BASE_PATH}/${urlObj.search || ''}`,
    });
    res.end();
    return;
  }
  if (BASE_PATH && pathname.startsWith(`${BASE_PATH}/`)) {
    const rel = pathname.slice(BASE_PATH.length + 1) || 'index.html';
    handleLobbySubpath(req, res, rel);
    return;
  }

  // 2b. App C (Kachi Arena) at root: /arena -> 302 /arena/, /arena/version, /arena/*
  if (pathname === '/arena') {
    res.writeHead(302, {
      ...getArenaIsolationHeaders(),
      Location: `/arena/${urlObj.search || ''}`,
    });
    res.end();
    return;
  }
  if (pathname === '/arena/version') {
    sendArenaVersion(req, res);
    return;
  }
  if (pathname.startsWith('/arena/')) {
    const rel = pathname.slice('/arena/'.length) || 'index.html';
    handleArenaSubpath(req, res, rel);
    return;
  }

  // 3. App B at root: /engine -> 302 /engine/ and /engine/* -> wasm-dist/
  if (pathname === '/engine') {
    res.writeHead(302, {
      ...getCrossOriginIsolationHeaders(),
      Location: `/engine/${urlObj.search || ''}`,
    });
    res.end();
    return;
  }
  if (pathname.startsWith('/engine/')) {
    const rel = pathname.slice('/engine/'.length) || 'index.html';
    handleWasmSubpath(req, res, rel);
    return;
  }

  // 4. Legacy App B: /play -> 302 /play/ and /play/* -> wasm-dist/
  if (pathname === '/play') {
    res.writeHead(302, {
      ...getCrossOriginIsolationHeaders(),
      Location: `/play/${urlObj.search || ''}`,
    });
    res.end();
    return;
  }
  if (pathname.startsWith('/play/')) {
    const rel = pathname.slice('/play/'.length) || 'index.html';
    handleWasmSubpath(req, res, rel);
    return;
  }

  // 5. Root / and /* -> App A Lobby SPA (with fallback to wasm-dist/ -> status HTML)
  const rootRel = pathname.replace(/^\/+/, '') || 'index.html';
  handleLobbySubpath(req, res, rootRel);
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
  handleWsUpgrade(req, socket, head);
});

await initArenaBridge();

server.listen(PORT, HOST, () => {
  const arenaDiag = getArenaDiagnostics();
  console.log(`====================================================================`);
  console.log(` Kachi Wars Simso Backend v${SERVER_VERSION} (Node ${process.version})`);
  console.log(` Listening        : http://${HOST}:${PORT}`);
  if (BASE_PATH) {
    console.log(` App A Lobby URL  : http://127.0.0.1:${PORT}${BASE_PATH}/ (lobbyReady=${isLobbyReady()})`);
    console.log(` App B Engine URL : http://127.0.0.1:${PORT}${BASE_PATH}/engine/ (wasmReady=${isWasmReady()})`);
    console.log(` App C Arena URL  : http://127.0.0.1:${PORT}${BASE_PATH}/arena/ (arenaAvailable=${arenaDiag.available}, engine=${arenaDiag.engineReady}, client=${arenaDiag.clientReady})`);
    console.log(` Subpath Health   : http://127.0.0.1:${PORT}${BASE_PATH}/api/health`);
    console.log(` Subpath WS Lobby : ws://127.0.0.1:${PORT}${BASE_PATH}/ws-lobby?token=<jwt>`);
    console.log(` Subpath WS Arena : ws://127.0.0.1:${PORT}${BASE_PATH}/arena/ws`);
    console.log(` Subpath UDP Rly  : ws://127.0.0.1:${PORT}${BASE_PATH}/udp?to=127.0.0.1:${WS_RELAY_DEFAULT_PORT}`);
  }
  console.log(` Root Arena URL   : http://127.0.0.1:${PORT}/arena/ (ws://127.0.0.1:${PORT}/arena/ws)`);
  console.log(` Root Health API  : http://127.0.0.1:${PORT}/api/health`);
  console.log(` Legacy Wasm URL  : http://127.0.0.1:${PORT}/play/ (wasmReady=${isWasmReady()})`);
  console.log(` Orchestrator     : ${ORCHESTRATOR_MODE} (dedicatedCapable=${isDedicatedCapable()}, ports ${DEDICATED_PORT_MIN}-${DEDICATED_PORT_MAX})`);
  if (WEBHOOK_READY) {
    // Origin only (no path / credentials); the secret is never printed
    console.log(` Webhook Agent    : ${new URL(DEDICATED_WEBHOOK_URL).origin} (timeout ${DEDICATED_WEBHOOK_TIMEOUT_MS} ms, reconcile every ${DEDICATED_WEBHOOK_RECONCILE_MS} ms, idle release after ${DEDICATED_IDLE_RELEASE_MS} ms, empty close after ${DEDICATED_EMPTY_CLOSE_MS} ms)`);
  } else if (ORCHESTRATOR_MODE === 'webhook') {
    console.log(` Webhook Agent    : NOT CONFIGURED (${WEBHOOK_CONFIG_ERROR})`);
  }
  console.log(` Data Store       : ${STORE_FILE_PATH}`);
  console.log(` Lobby Dist Dir   : ${getEffectiveLobbyDistDir()}`);
  console.log(` Wasm Dist Dir    : ${WASM_DIST_DIR}`);
  console.log(` Arena Dist Dir   : ${arenaDiag.distDir}`);
  console.log(` Arena Server Src : ${arenaDiag.serverSrcDir}`);
  console.log(` Relay Allowlist  : ${Array.from(ALLOWED_RELAY_HOSTS).join(', ')} (ports ${DEDICATED_PORT_MIN}-${DEDICATED_PORT_MAX})`);
  if (PUBLIC_ORIGIN_ENV) {
    console.log(` Public Origin    : ${PUBLIC_ORIGIN_ENV}`);
  }
  if (PUBLIC_HOST_ENV) {
    console.log(` Public Host      : ${PUBLIC_HOST_ENV} (hairpin-NAT safe -> ${WS_RELAY_TARGET_HOST_ENV || '127.0.0.1'})`);
  }
  if (IS_DEFAULT_AUTH_SECRET) {
    console.warn(` [WARN] KW_AUTH_SECRET is unset — using development default secret! Set KW_AUTH_SECRET in production.`);
  }
  console.log(`====================================================================`);
});

function shutdown(signal) {
  console.log(`\n[server] Received ${signal}, shutting down cleanly...`);
  clearInterval(pruneInterval);
  if (webhookReconcileInterval) clearInterval(webhookReconcileInterval);

  shutdownArenaBridge();

  for (const timer of bucketPopTimers.values()) {
    clearTimeout(timer);
  }
  bucketPopTimers.clear();

  for (const session of champSelectSessions.values()) {
    if (session._deadlineTimer) clearTimeout(session._deadlineTimer);
  }
  champSelectSessions.clear();

  for (const client of Array.from(allLobbyClients)) {
    client.close(1001, 'Server shutting down');
  }
  for (const session of Array.from(activeRelays)) {
    session.close(1001, 'Server shutting down');
  }
  for (const [roomId, room] of rooms.entries()) {
    cleanupRoomResources(room, roomId);
  }
  rooms.clear();
  reservedPorts.clear();
  saveStoreToDisk();

  server.close(() => {
    // Let webhook DELETEs started above finish (the 3 s timer below still bounds the exit)
    Promise.allSettled(Array.from(webhookPendingDeletes)).then(() => process.exit(0));
  });
  setTimeout(() => process.exit(0), 3000).unref();
}

process.on('SIGINT', () => shutdown('SIGINT'));
process.on('SIGTERM', () => shutdown('SIGTERM'));
