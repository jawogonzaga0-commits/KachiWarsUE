#!/usr/bin/env node
// =============================================================================
// Kachi Wars spawner agent (zero dependencies, Node 18+)
// -----------------------------------------------------------------------------
// Runs on the Linux Docker host as a systemd service. The lobby container
// (kachiwars-online, no Docker socket) calls this agent over HMAC-signed HTTP
// to start/stop one Linux match-host container (kachiwars-dedi-N) per room.
//
// Stateless: running matches are always derived from `docker ps` labels.
// Secrets (KW_AUTH_SECRET, room passwords) only ever go into a per-run 0600
// --env-file that is deleted as soon as `docker run` returns. They are never
// put on a command line and never logged.
// =============================================================================

import http from 'node:http';
import crypto from 'node:crypto';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { execFile } from 'node:child_process';

// ----------------------------------------------------------------------------
// Logging (never pass secrets, roomPass, signatures or env-file contents here)
// ----------------------------------------------------------------------------
function log(msg) {
  console.log(`${new Date().toISOString()} [kw-spawner] ${msg}`);
}
function logErr(msg) {
  console.error(`${new Date().toISOString()} [kw-spawner] ERROR ${msg}`);
}

// ----------------------------------------------------------------------------
// Configuration
// ----------------------------------------------------------------------------
function fail(msg) {
  logErr(`config: ${msg}`);
  process.exit(2);
}

function envStr(name, def = '') {
  const v = process.env[name];
  return v === undefined || v === '' ? def : String(v).trim();
}

function envInt(name, def, min, max) {
  const raw = envStr(name, String(def));
  if (!/^[0-9]+$/.test(raw)) fail(`${name} must be an integer`);
  const n = Number(raw);
  if (n < min || n > max) fail(`${name} must be between ${min} and ${max}`);
  return n;
}

function envSecret(name) {
  const v = process.env[name] || '';
  // No whitespace/control chars: the value goes into a docker --env-file line.
  if (v.length < 32 || !/^[\x21-\x7E]+$/.test(v)) {
    fail(`${name} must be set, at least 32 characters, printable ASCII without spaces`);
  }
  return v;
}

function loadConfig() {
  const cfg = {};
  cfg.agentHost = envStr('AGENT_HOST');
  if (!cfg.agentHost) fail('AGENT_HOST is required (bind address, e.g. the kachiwars-web_default gateway IP)');
  if (!/^[0-9A-Fa-f:.]{2,45}$/.test(cfg.agentHost)) fail('AGENT_HOST must be an IP address');
  cfg.agentPort = envInt('AGENT_PORT', 8795, 1, 65535);
  cfg.webhookSecret = envSecret('WEBHOOK_SECRET');
  cfg.kwAuthSecret = envSecret('KW_AUTH_SECRET');
  if (cfg.webhookSecret === cfg.kwAuthSecret) fail('WEBHOOK_SECRET and KW_AUTH_SECRET must be different');

  cfg.dediImage = envStr('DEDI_IMAGE');
  if (!cfg.dediImage) fail('DEDI_IMAGE is required (e.g. kachiwars-dedi:v1.3.9)');
  if (!/^[A-Za-z0-9][A-Za-z0-9._/:@-]{0,199}$/.test(cfg.dediImage)) fail('DEDI_IMAGE has invalid characters');
  cfg.dediNetwork = envStr('DEDI_NETWORK', 'kachiwars-web_default');
  if (!/^[A-Za-z0-9][A-Za-z0-9_.-]{0,99}$/.test(cfg.dediNetwork)) fail('DEDI_NETWORK has invalid characters');
  cfg.slots = envInt('SLOTS', 3, 1, 20);
  cfg.dediCpus = envStr('DEDI_CPUS', '2');
  if (!/^[0-9]{1,2}(\.[0-9]{1,2})?$/.test(cfg.dediCpus) || Number(cfg.dediCpus) <= 0) fail('DEDI_CPUS must be a positive number');
  cfg.dediMem = envStr('DEDI_MEM', '2g');
  if (!/^[0-9]{1,6}[bkmgBKMG]?$/.test(cfg.dediMem)) fail('DEDI_MEM must look like 2g / 2048m');
  cfg.maxMatchMinutes = envInt('MAX_MATCH_MINUTES', 90, 1, 24 * 60);
  cfg.publishUdp = envStr('PUBLISH_UDP', '0') === '1';
  cfg.publicUdpHost = envStr('PUBLIC_UDP_HOST');
  if (cfg.publishUdp && !/^[A-Za-z0-9.-]{1,253}$/.test(cfg.publicUdpHost)) {
    fail('PUBLISH_UDP=1 requires PUBLIC_UDP_HOST (hostname or IPv4)');
  }
  cfg.gamePortBase = envInt('GAME_PORT_BASE', 7777, 1024, 65535 - 20);
  cfg.kwOnlineApi = envStr('KW_ONLINE_API', 'http://kachiwars-online:8090');
  if (!/^https?:\/\/[A-Za-z0-9._:\/-]{1,200}$/.test(cfg.kwOnlineApi)) fail('KW_ONLINE_API must be an http(s) URL');
  cfg.dockerCmd = envStr('DOCKER_CMD', 'sudo -n docker').split(/\s+/).filter(Boolean);
  if (cfg.dockerCmd.length === 0) fail('DOCKER_CMD is empty');
  // Optional tuning (mainly for tests).
  cfg.reaperIntervalMs = envInt('REAPER_INTERVAL_MS', 30000, 100, 3600000);
  cfg.dockerTimeoutMs = envInt('DOCKER_TIMEOUT_MS', 120000, 1000, 600000);
  return cfg;
}

const CFG = loadConfig();

const MAX_BODY = 16 * 1024;
const SIG_WINDOW_S = 60;
const LABEL_SPAWNER = 'kachiwars.spawner';
const LABEL_MATCH = 'kachiwars.match-id';
const LABEL_STARTED = 'kachiwars.started-at';
const NAME_PREFIX = 'kachiwars-dedi-';
const RELAY_PORT = 7777;
const BUSY_MSG = 'All match hosts are busy. Try again in a few minutes.';

const RE_ID = /^[A-Za-z0-9_-]{1,64}$/;
const RE_MAP = /^\/Game\/[A-Za-z0-9_/]{1,120}$/;
const RE_PASS = /^[A-Za-z0-9_.!@-]{4,24}$/;
const RE_NAME = /^kachiwars-dedi-([0-9]{1,2})$/;

// ----------------------------------------------------------------------------
// Docker helpers
// ----------------------------------------------------------------------------
function docker(args) {
  const [cmd, ...pre] = CFG.dockerCmd;
  return new Promise((resolve) => {
    execFile(
      cmd,
      [...pre, ...args],
      { timeout: CFG.dockerTimeoutMs, maxBuffer: 8 * 1024 * 1024, windowsHide: true },
      (err, stdout, stderr) => {
        resolve({
          ok: !err,
          code: err ? (typeof err.code === 'number' ? err.code : -1) : 0,
          stdout: String(stdout || ''),
          stderr: String(stderr || ''),
        });
      }
    );
  });
}

function shortErr(r) {
  // stderr from docker never contains our secrets (they only live in the env file).
  return (r.stderr || r.stdout || `exit ${r.code}`).split('\n').filter(Boolean)[0]?.slice(0, 200) || `exit ${r.code}`;
}

function parseLabels(raw) {
  const out = {};
  if (raw && typeof raw === 'object') return { ...raw };
  for (const part of String(raw || '').split(',')) {
    const i = part.indexOf('=');
    if (i > 0) out[part.slice(0, i)] = part.slice(i + 1);
  }
  return out;
}

function parsePsLines(stdout) {
  const rows = [];
  for (const line of stdout.split('\n')) {
    const t = line.trim();
    if (!t) continue;
    try {
      rows.push(JSON.parse(t));
    } catch {
      /* ignore malformed line */
    }
  }
  return rows;
}

function isRunning(row) {
  if (row.State) return String(row.State).toLowerCase() === 'running';
  return /^Up\b/i.test(String(row.Status || ''));
}

// All containers created by this agent (running or not).
async function listOurContainers() {
  const r = await docker(['ps', '-a', '--filter', `label=${LABEL_SPAWNER}=1`, '--format', '{{json .}}']);
  if (!r.ok) throw new Error(`docker ps failed: ${shortErr(r)}`);
  return parsePsLines(r.stdout).map((row) => {
    const labels = parseLabels(row.Labels);
    const name = String(row.Names || '').split(',')[0].replace(/^\//, '');
    const m = RE_NAME.exec(name);
    return {
      id: row.ID || '',
      name,
      slot: m ? Number(m[1]) : null,
      matchId: labels[LABEL_MATCH] || '',
      startedAt: labels[LABEL_STARTED] || '',
      running: isRunning(row),
    };
  });
}

// Every container (ours or not) whose name blocks a kachiwars-dedi-N slot.
async function listOccupiedNames() {
  const r = await docker(['ps', '-a', '--filter', `name=${NAME_PREFIX}`, '--format', '{{.Names}}']);
  if (!r.ok) throw new Error(`docker ps failed: ${shortErr(r)}`);
  return new Set(
    r.stdout
      .split('\n')
      .map((s) => s.trim().replace(/^\//, ''))
      .filter(Boolean)
  );
}

async function removeContainer(name) {
  return docker(['rm', '-f', name]);
}

function publicEndpointFor(slot, containerName) {
  return CFG.publishUdp ? `${CFG.publicUdpHost}:${CFG.gamePortBase + slot - 1}` : `${containerName}:${RELAY_PORT}`;
}

function sanitizeRoomName(name) {
  const s = String(name || '')
    .replace(/[^A-Za-z0-9_-]+/g, '_')
    .replace(/_+/g, '_')
    .replace(/^_+|_+$/g, '')
    .slice(0, 48);
  return s || 'Kachi_Wars_Room';
}

async function runContainer(slot, req) {
  const containerName = `${NAME_PREFIX}${slot}`;
  const publicEndpoint = publicEndpointFor(slot, containerName);
  const startedAt = new Date().toISOString();

  const env = [
    ['GAME_PORT', String(RELAY_PORT)],
    ['MAP_PATH', req.mapPath],
    ['KW_MATCH_ID', req.matchId],
    ['KW_ROOM_ID', req.roomId],
    ['KW_ROOM_NAME', sanitizeRoomName(req.roomName)],
    ['KW_ONLINE_API', CFG.kwOnlineApi],
    ['KW_PUBLIC_ENDPOINT', publicEndpoint],
    ['KW_TEAM_SIZE', String(req.teamSize)],
    ['KW_KILL_LIMIT', String(req.killLimit)],
    ['KW_FILL_BOTS', req.fillBots ? '1' : '0'],
    ['KW_AUTH_SECRET', CFG.kwAuthSecret],
  ];
  // Always explicit: when omitted, the image's entrypoint auto-enables the PreLogin
  // token gate because KW_AUTH_SECRET is set, and Room Browser joins carry no signed
  // match token yet. The secret still signs match results either way.
  env.push(['KW_REQUIRE_AUTH_TOKEN', req.requireAuthToken ? '1' : '0']);
  if (req.roomPass) env.push(['KW_ROOM_PASS', req.roomPass]);
  for (const [k, v] of env) {
    if (/[\r\n\0]/.test(v)) throw new Error(`refusing env value with newline for ${k}`);
  }

  const args = [
    'run',
    '-d',
    '--rm',
    '--name',
    containerName,
    '--network',
    CFG.dediNetwork,
    '--cpus',
    CFG.dediCpus,
    '--memory',
    CFG.dediMem,
    '--pids-limit',
    '512',
    '--tmpfs',
    '/tmp',
    '--cap-drop',
    'ALL',
    '--security-opt',
    'no-new-privileges:true',
    '--log-opt',
    'max-size=10m',
    '--log-opt',
    'max-file=3',
    '--label',
    `${LABEL_SPAWNER}=1`,
    '--label',
    `${LABEL_MATCH}=${req.matchId}`,
    '--label',
    `${LABEL_STARTED}=${startedAt}`,
  ];

  let dir = null;
  try {
    dir = await fs.mkdtemp(path.join(os.tmpdir(), 'kw-spawner-'));
    await fs.chmod(dir, 0o700);
    const envFile = path.join(dir, 'run.env');
    await fs.writeFile(envFile, env.map(([k, v]) => `${k}=${v}`).join('\n') + '\n', { mode: 0o600, flag: 'wx' });
    args.push('--env-file', envFile);
    if (CFG.publishUdp) args.push('-p', `${CFG.gamePortBase + slot - 1}:${RELAY_PORT}/udp`);
    args.push(CFG.dediImage);
    const r = await docker(args);
    return { ok: r.ok, err: r.ok ? '' : shortErr(r), containerName, publicEndpoint, startedAt };
  } finally {
    if (dir) await fs.rm(dir, { recursive: true, force: true }).catch(() => {});
  }
}

// ----------------------------------------------------------------------------
// Mutex: serializes start / stop / reap so two requests never take one slot.
// ----------------------------------------------------------------------------
let chain = Promise.resolve();
function withLock(fn) {
  const p = chain.then(fn, fn);
  chain = p.catch(() => {});
  return p;
}

// ----------------------------------------------------------------------------
// Handlers
// ----------------------------------------------------------------------------
function validateStart(b) {
  if (!b || typeof b !== 'object' || Array.isArray(b)) return 'body must be a JSON object';
  if (typeof b.matchId !== 'string' || !RE_ID.test(b.matchId)) return 'invalid matchId';
  if (typeof b.roomId !== 'string' || !RE_ID.test(b.roomId)) return 'invalid roomId';
  if (typeof b.mapPath !== 'string' || !RE_MAP.test(b.mapPath) || b.mapPath.includes('//')) return 'invalid mapPath';
  if (!Number.isInteger(b.teamSize) || b.teamSize < 1 || b.teamSize > 5) return 'invalid teamSize';
  if (!Number.isInteger(b.killLimit) || b.killLimit < 1 || b.killLimit > 500) return 'invalid killLimit';
  if (typeof b.fillBots !== 'boolean') return 'invalid fillBots';
  if (typeof b.requireAuthToken !== 'boolean') return 'invalid requireAuthToken';
  const pass = b.roomPass === undefined || b.roomPass === null ? '' : b.roomPass;
  if (typeof pass !== 'string' || (pass !== '' && !RE_PASS.test(pass))) return 'invalid roomPass';
  const name = b.roomName === undefined || b.roomName === null ? '' : b.roomName;
  // Only control chars are refused: emoji ZWJ (Cf), a surrogate half left by the lobby's 48-unit slice (Cs) or
  // new emoji (Cn) are fine, sanitizeRoomName() reduces the name to [A-Za-z0-9_-] before it is used.
  if (typeof name !== 'string' || [...name].length > 48 || /\p{Cc}/u.test(name)) return 'invalid roomName';
  return null;
}

async function handleStart(body) {
  const err = validateStart(body);
  if (err) return [400, { ok: false, error: err }];
  const req = {
    matchId: body.matchId,
    roomId: body.roomId,
    roomName: body.roomName || '',
    mapPath: body.mapPath,
    teamSize: body.teamSize,
    killLimit: body.killLimit,
    fillBots: body.fillBots,
    requireAuthToken: body.requireAuthToken,
    roomPass: body.roomPass || '',
  };

  return withLock(async () => {
    const ours = await listOurContainers();

    // Idempotent: same matchId already running -> return it.
    const existing = ours.find((c) => c.matchId === req.matchId && c.running && c.slot);
    if (existing) {
      log(`start matchId=${req.matchId} container=${existing.name} slot=${existing.slot} (already running)`);
      return [
        201,
        {
          ok: true,
          matchId: req.matchId,
          containerName: existing.name,
          relayHost: existing.name,
          relayPort: RELAY_PORT,
          publicEndpoint: publicEndpointFor(existing.slot, existing.name),
        },
      ];
    }

    // Clean out exited leftovers of ours so their names become free.
    for (const c of ours.filter((x) => !x.running)) {
      await removeContainer(c.name);
      log(`reap matchId=${c.matchId || '-'} container=${c.name} slot=${c.slot ?? '-'} reason=exited`);
    }

    const ourRunningNames = new Set(ours.filter((c) => c.running).map((c) => c.name));
    const occupied = await listOccupiedNames();
    let slot = null;
    for (let n = 1; n <= CFG.slots; n++) {
      const name = `${NAME_PREFIX}${n}`;
      if (!ourRunningNames.has(name) && !occupied.has(name)) {
        slot = n;
        break;
      }
    }
    if (!slot) {
      log(`start matchId=${req.matchId} rejected: no free slot (${CFG.slots} total)`);
      return [503, { ok: false, error: BUSY_MSG }];
    }

    const r = await runContainer(slot, req);
    if (!r.ok) {
      logErr(`start matchId=${req.matchId} container=${r.containerName} slot=${slot} failed: ${r.err}`);
      return [500, { ok: false, error: 'Failed to start match host.' }];
    }
    log(`start matchId=${req.matchId} container=${r.containerName} slot=${slot}`);
    return [
      201,
      {
        ok: true,
        matchId: req.matchId,
        containerName: r.containerName,
        relayHost: r.containerName,
        relayPort: RELAY_PORT,
        publicEndpoint: r.publicEndpoint,
      },
    ];
  });
}

async function handleStop(matchId) {
  if (!RE_ID.test(matchId)) return [400, { ok: false, error: 'invalid matchId' }];
  return withLock(async () => {
    const ours = await listOurContainers();
    const hits = ours.filter((c) => c.matchId === matchId);
    for (const c of hits) {
      const r = await removeContainer(c.name);
      if (r.ok) log(`stop matchId=${matchId} container=${c.name} slot=${c.slot ?? '-'}`);
      else logErr(`stop matchId=${matchId} container=${c.name} slot=${c.slot ?? '-'} failed: ${shortErr(r)}`);
    }
    if (hits.length === 0) log(`stop matchId=${matchId} (no container)`);
    return [200, { ok: true }];
  });
}

async function handleList() {
  const ours = await listOurContainers();
  const running = ours.filter((c) => c.running && c.slot);
  let occupied;
  try {
    occupied = await listOccupiedNames();
  } catch {
    occupied = new Set(running.map((c) => c.name));
  }
  let free = 0;
  for (let n = 1; n <= CFG.slots; n++) if (!occupied.has(`${NAME_PREFIX}${n}`)) free++;
  return [
    200,
    {
      ok: true,
      slotsTotal: CFG.slots,
      slotsFree: free,
      matches: running.map((c) => ({ matchId: c.matchId, containerName: c.name, startedAt: c.startedAt })),
    },
  ];
}

// ----------------------------------------------------------------------------
// Reaper: remove exited containers and those older than MAX_MATCH_MINUTES.
// ----------------------------------------------------------------------------
async function reapOnce() {
  return withLock(async () => {
    const ours = await listOurContainers();
    const maxAgeMs = CFG.maxMatchMinutes * 60 * 1000;
    const now = Date.now();
    for (const c of ours) {
      let reason = null;
      if (!c.running) reason = 'exited';
      else {
        const t = Date.parse(c.startedAt);
        if (Number.isFinite(t) && now - t > maxAgeMs) reason = `max-age>${CFG.maxMatchMinutes}m`;
      }
      if (!reason) continue;
      const r = await removeContainer(c.name);
      if (r.ok) log(`reap matchId=${c.matchId || '-'} container=${c.name} slot=${c.slot ?? '-'} reason=${reason}`);
      else logErr(`reap matchId=${c.matchId || '-'} container=${c.name} failed: ${shortErr(r)}`);
    }
  });
}

let reaping = false;
async function reaperTick() {
  if (reaping) return;
  reaping = true;
  try {
    await reapOnce();
  } catch (e) {
    logErr(`reaper: ${e.message}`);
  } finally {
    reaping = false;
  }
}

// ----------------------------------------------------------------------------
// HTTP plumbing
// ----------------------------------------------------------------------------
function send(res, status, obj) {
  const body = JSON.stringify(obj);
  res.writeHead(status, {
    'Content-Type': 'application/json; charset=utf-8',
    'Content-Length': Buffer.byteLength(body),
    'Cache-Control': 'no-store',
  });
  res.end(body);
}

function readBody(req) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    let size = 0;
    let done = false;
    req.on('data', (c) => {
      if (done) return;
      size += c.length;
      if (size > MAX_BODY) {
        done = true;
        reject(Object.assign(new Error('too large'), { tooLarge: true }));
        return;
      }
      chunks.push(c);
    });
    req.on('end', () => {
      if (!done) {
        done = true;
        resolve(Buffer.concat(chunks));
      }
    });
    req.on('error', (e) => {
      if (!done) {
        done = true;
        reject(e);
      }
    });
  });
}

// Signed string: "<ts>.<METHOD>.<path with query, exactly as received>.<raw body>". Binding the method and
// path means a captured signed GET /v1/matches cannot be replayed as DELETE /v1/matches/<id> in the window.
function verifySignature(req, rawBody) {
  const ts = req.headers['x-kw-timestamp'];
  const sig = req.headers['x-kw-signature'];
  if (typeof ts !== 'string' || typeof sig !== 'string') return false;
  if (!/^[0-9]{1,12}$/.test(ts)) return false;
  if (Math.abs(Math.floor(Date.now() / 1000) - Number(ts)) > SIG_WINDOW_S) return false;
  if (!/^[0-9a-fA-F]{64}$/.test(sig)) return false;
  const method = String(req.method || '').toUpperCase();
  const pathWithQuery = String(req.url || '');
  const expected = crypto
    .createHmac('sha256', CFG.webhookSecret)
    .update(`${ts}.${method}.${pathWithQuery}.`)
    .update(rawBody)
    .digest();
  const given = Buffer.from(sig, 'hex');
  return given.length === expected.length && crypto.timingSafeEqual(given, expected);
}

const server = http.createServer(async (req, res) => {
  try {
    const url = new URL(req.url || '/', 'http://agent.local');
    const p = url.pathname;
    const method = req.method || 'GET';

    if (method === 'GET' && p === '/healthz') {
      req.resume();
      return send(res, 200, { ok: true });
    }

    let raw;
    try {
      raw = await readBody(req);
    } catch (e) {
      if (e.tooLarge) {
        res.setHeader('Connection', 'close');
        return send(res, 413, { ok: false, error: 'payload too large' });
      }
      return send(res, 400, { ok: false, error: 'bad request' });
    }

    if (!verifySignature(req, raw)) return send(res, 401, { ok: false, error: 'unauthorized' });

    if (p === '/v1/matches' && method === 'POST') {
      let body;
      try {
        body = JSON.parse(raw.toString('utf8'));
      } catch {
        return send(res, 400, { ok: false, error: 'invalid JSON' });
      }
      const [status, obj] = await handleStart(body);
      return send(res, status, obj);
    }
    if (p === '/v1/matches' && method === 'GET') {
      const [status, obj] = await handleList();
      return send(res, status, obj);
    }
    const m = /^\/v1\/matches\/([^/]+)$/.exec(p);
    if (m && method === 'DELETE') {
      let id;
      try {
        id = decodeURIComponent(m[1]);
      } catch {
        return send(res, 400, { ok: false, error: 'invalid matchId' });
      }
      const [status, obj] = await handleStop(id);
      return send(res, status, obj);
    }
    return send(res, 404, { ok: false, error: 'not found' });
  } catch (e) {
    logErr(`request ${req.method} ${String(req.url || '').split('?')[0]}: ${e.message}`);
    if (!res.headersSent) send(res, 500, { ok: false, error: 'internal error' });
  }
});

server.headersTimeout = 15000;
server.requestTimeout = 30000;

server.on('error', (e) => {
  logErr(`listen ${CFG.agentHost}:${CFG.agentPort}: ${e.message}`);
  process.exit(1);
});

server.listen(CFG.agentPort, CFG.agentHost, () => {
  log(
    `listening on ${CFG.agentHost}:${CFG.agentPort} slots=${CFG.slots} image=${CFG.dediImage} network=${CFG.dediNetwork} ` +
      `publishUdp=${CFG.publishUdp ? 1 : 0} maxMatchMinutes=${CFG.maxMatchMinutes}`
  );
  reaperTick();
});

const reaperTimer = setInterval(reaperTick, CFG.reaperIntervalMs);

function shutdown(sig) {
  log(`${sig} received, shutting down (match containers keep running)`);
  clearInterval(reaperTimer);
  server.close(() => process.exit(0));
  setTimeout(() => process.exit(0), 3000).unref();
}
process.on('SIGTERM', () => shutdown('SIGTERM'));
process.on('SIGINT', () => shutdown('SIGINT'));
