// Webhook dedicated-server orchestrator (ORCHESTRATOR_MODE=webhook): lobby <-> spawner agent contract test.
// Starts an in-process fake spawner agent that verifies the HMAC signature, then runs server.mjs against it.
// Usage: node webhook_orchestrator_test.mjs [path/to/server.mjs] [tempDataDir]
import { spawn } from 'node:child_process';
import crypto from 'node:crypto';
import fs from 'node:fs';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const serverPath = process.argv[2] || path.resolve(here, '../../OnlineServer/server.mjs');
const dataDir = process.argv[3] || path.join(os.tmpdir(), `kw-webhook-orch-test-${process.pid}`);
const badDataDir = `${dataDir}-misconfigured`;
for (const d of [dataDir, badDataDir]) fs.rmSync(d, { recursive: true, force: true });

const PORT = 18192, B = `http://127.0.0.1:${PORT}`;
const BAD_PORT = 18193, BB = `http://127.0.0.1:${BAD_PORT}`;
// Random per run (no literal secrets in the repo): 40 chars, a too-short 21 chars, and the match secret
const SECRET = crypto.randomBytes(20).toString('hex');
const SHORT_SECRET = crypto.randomBytes(21).toString('hex').slice(0, 21);
const AUTH_SECRET = crypto.randomBytes(16).toString('hex');
const PW = 'Lock-pw1';
const RELAY_HOST = '10.99.0.5';
const BUSY_MSG = 'All match hosts are busy. Try again in a few minutes.';
const UNREACHABLE_MSG = 'Match host service is not reachable. Try again shortly.';
const sleep = ms => new Promise(r => setTimeout(r, ms));
let pass = 0, fail = 0; const ok = (c, name, extra = '') => { c ? pass++ : fail++; console.log(`${c ? 'PASS' : 'FAIL'}  ${name}${c ? '' : '  ' + extra}`); };

// ---------------------------------------------------------------- fake spawner agent
const agent = { requests: [], badSig: 0, mode: 'ok', nextPort: 7901, matches: new Map(), orphans: new Map(), signatures: [] };
// Same contract as the real agent: HMAC over "<ts>.<METHOD>.<path with query as sent>.<raw body>"
const sign = (ts, method, pathWithQuery, raw) => crypto.createHmac('sha256', SECRET).update(`${ts}.${String(method).toUpperCase()}.${pathWithQuery}.${raw}`).digest('hex');
function verify(req, raw) {
  const ts = String(req.headers['x-kw-timestamp'] || '');
  const sig = String(req.headers['x-kw-signature'] || '');
  if (!/^\d{9,12}$/.test(ts) || Math.abs(Date.now() / 1000 - Number(ts)) > 60) return false;
  if (!/^[0-9a-f]{64}$/.test(sig)) return false;
  return crypto.timingSafeEqual(Buffer.from(sig, 'hex'), Buffer.from(sign(ts, req.method, req.url, raw), 'hex'));
}
const send = (res, status, obj) => { res.writeHead(status, { 'Content-Type': 'application/json' }); res.end(JSON.stringify(obj)); };
const fake = http.createServer((req, res) => {
  let raw = '';
  req.on('data', d => raw += d);
  req.on('end', async () => {
    const url = new URL(req.url, 'http://x');
    if (req.method === 'GET' && url.pathname === '/healthz') return send(res, 200, { ok: true });
    const valid = verify(req, raw);
    let body = null; try { body = raw ? JSON.parse(raw) : null; } catch {}
    const rec = { method: req.method, path: url.pathname, raw, body, valid, at: Date.now() };
    agent.requests.push(rec);
    if (req.headers['x-kw-signature']) agent.signatures.push(String(req.headers['x-kw-signature']));
    if (!valid) { agent.badSig++; return send(res, 401, { ok: false, error: 'bad signature' }); }
    if (req.method === 'POST' && url.pathname === '/v1/matches') {
      if (agent.mode === 'busy') return send(res, 503, { ok: false, error: BUSY_MSG });
      if (agent.mode === 'hang') { await sleep(3500); return send(res, 503, { ok: false, error: 'too late' }); }
      const relayPort = agent.nextPort++;
      const containerName = `kw-match-${body.matchId}`;
      agent.matches.set(body.matchId, { matchId: body.matchId, containerName, startedAt: new Date().toISOString() });
      return send(res, 201, { ok: true, matchId: body.matchId, containerName, relayHost: RELAY_HOST, relayPort, publicEndpoint: `play.example.test:${relayPort}` });
    }
    const del = url.pathname.match(/^\/v1\/matches\/([^/]+)$/);
    if (req.method === 'DELETE' && del) {
      const id = decodeURIComponent(del[1]);
      agent.matches.delete(id); agent.orphans.delete(id);
      return send(res, 200, { ok: true });
    }
    if (req.method === 'GET' && url.pathname === '/v1/matches') {
      const matches = [...agent.matches.values(), ...agent.orphans.values()];
      return send(res, 200, { ok: true, slotsTotal: 4, slotsFree: Math.max(0, 4 - matches.length), matches });
    }
    return send(res, 404, { ok: false, error: 'not found' });
  });
});
await new Promise(r => fake.listen(0, '127.0.0.1', r));
const FAKE_URL = `http://127.0.0.1:${fake.address().port}`;

// ---------------------------------------------------------------- lobby processes
const baseEnv = { ...process.env, HOST: '127.0.0.1', KW_AUTH_SECRET: AUTH_SECRET, BASE_PATH: '', DEFAULT_DEDICATED_ENDPOINT: '', DEDICATED_SERVER_BIN: '', AGONES_ALLOCATOR_URL: '', http_proxy: '', https_proxy: '', HTTP_PROXY: '', HTTPS_PROXY: '', NO_PROXY: '127.0.0.1' };
const startLobby = (port, dir, extra) => {
  const p = spawn(process.execPath, [serverPath], { env: { ...baseEnv, PORT: String(port), DATA_DIR: dir, ORCHESTRATOR_MODE: 'webhook', DEDICATED_WEBHOOK_URL: FAKE_URL, ...extra }, stdio: ['ignore', 'pipe', 'pipe'] });
  p.log = ''; p.stdout.on('data', d => p.log += d); p.stderr.on('data', d => p.log += d);
  return p;
};
const IDLE_MS = 8000;
const EMPTY_MS = 1000;
const srv = startLobby(PORT, dataDir, { DEDICATED_WEBHOOK_SECRET: SECRET, DEDICATED_WEBHOOK_TIMEOUT_MS: '2000', DEDICATED_WEBHOOK_RECONCILE_MS: '1500', DEDICATED_BOOT_GRACE_MS: '10000', ROOM_STALE_MS: '5000', DEDICATED_IDLE_RELEASE_MS: String(IDLE_MS), DEDICATED_EMPTY_CLOSE_MS: String(EMPTY_MS) });
let bad = null;

const j = async (base, m, p, body) => { const r = await fetch(base + p, { method: m, headers: { 'Content-Type': 'application/json' }, body: body ? JSON.stringify(body) : undefined }); const raw = await r.text(); let t = raw; try { t = JSON.parse(raw); } catch {} return { s: r.status, b: t, raw }; };
const L = (m, p, body) => j(B, m, p, body);
const waitHealth = async (base) => { for (let i = 0; i < 60; i++) { try { if ((await fetch(base + '/api/health')).ok) return true; } catch {} await sleep(250); } return false; };
const lastPost = () => [...agent.requests].reverse().find(r => r.method === 'POST');
const deletesFor = (id) => agent.requests.filter(r => r.method === 'DELETE' && r.path === `/v1/matches/${id}`);
const waitFor = async (fn, ms = 4000) => { const end = Date.now() + ms; while (Date.now() < end) { if (await fn()) return true; await sleep(200); } return Boolean(await fn()); };
const listRoom = async (id) => { const r = await L('GET', '/api/rooms'); return (r.b.rooms || []).find(x => x.roomId === id); };
const upgradeStatus = (to) => new Promise((resolve) => {
  const req = http.request({ host: '127.0.0.1', port: PORT, path: `/udp?to=${encodeURIComponent(to)}`, headers: { Connection: 'Upgrade', Upgrade: 'websocket', 'Sec-WebSocket-Version': '13', 'Sec-WebSocket-Key': crypto.randomBytes(16).toString('base64') } });
  req.on('upgrade', (res, socket) => { socket.destroy(); resolve(res.statusCode); });
  req.on('response', (res) => { res.resume(); resolve(res.statusCode); });
  req.on('error', () => resolve(0));
  req.setTimeout(3000, () => { req.destroy(); resolve(-1); });
  req.end();
});
const createBody = (extra = {}) => ({ hostName: 'Host', roomName: 'Webhook Arena', mapName: 'L_Arena_Tropical', teamSize: 2, killLimit: 30, fillBots: false, classId: 'kachi', protocolVersion: 3, playerId: 'host1', ...extra });

try {
  ok(await waitHealth(B), 'lobby (webhook mode) started');

  // --- fake agent sanity: it rejects unsigned / wrongly signed requests
  const unsigned = await fetch(`${FAKE_URL}/v1/matches`);
  const wrong = await fetch(`${FAKE_URL}/v1/matches`, { headers: { 'X-KW-Timestamp': String(Math.floor(Date.now() / 1000)), 'X-KW-Signature': 'ab'.repeat(32) } });
  const stale = Math.floor(Date.now() / 1000) - 3600;
  const old = await fetch(`${FAKE_URL}/v1/matches`, { headers: { 'X-KW-Timestamp': String(stale), 'X-KW-Signature': sign(stale, 'GET', '/v1/matches', '') } });
  const nowTs = String(Math.floor(Date.now() / 1000));
  const replay = await fetch(`${FAKE_URL}/v1/matches/x`, { method: 'DELETE', headers: { 'X-KW-Timestamp': nowTs, 'X-KW-Signature': sign(nowTs, 'GET', '/v1/matches', '') } });
  ok(unsigned.status === 401 && wrong.status === 401 && old.status === 401 && replay.status === 401, 'fake agent rejects unsigned / bad-signature / stale-timestamp / GET-signature-replayed-as-DELETE with 401');
  agent.badSig = 0; agent.requests.length = 0; agent.signatures.length = 0;

  // --- health
  const h = await L('GET', '/api/health');
  ok(h.b.dedicatedMode === 'webhook' && h.b.dedicatedCapable === true && h.b.orchestratorMode === 'webhook', 'health: dedicatedMode=webhook, dedicatedCapable=true', JSON.stringify({ m: h.b.dedicatedMode, c: h.b.dedicatedCapable, o: h.b.orchestratorMode }));

  // --- open dedicated create -> signed POST /v1/matches with the right fields
  const c1 = await L('POST', '/api/rooms/create', createBody());
  const p1 = lastPost();
  ok(c1.s === 201 && c1.b.mode === 'dedicated', 'create -> 201 dedicated', JSON.stringify(c1.b).slice(0, 300));
  ok(p1 && p1.valid && p1.path === '/v1/matches', 'agent got a correctly signed POST /v1/matches', JSON.stringify(p1 && { v: p1.valid, p: p1.path }));
  const b1 = (p1 && p1.body) || {};
  const room1 = c1.b.room || {};
  const keys = ['matchId', 'roomId', 'roomName', 'mapPath', 'teamSize', 'killLimit', 'fillBots', 'requireAuthToken', 'roomPass'];
  ok(keys.every(k => k in b1) && Object.keys(b1).length === keys.length, 'POST body has exactly the contract fields', JSON.stringify(Object.keys(b1)));
  ok(b1.roomName === 'Webhook Arena' && b1.mapPath === '/Game/KachiWars/Maps/L_Arena_Tropical' && b1.teamSize === 2 && b1.killLimit === 30 && b1.fillBots === false && b1.requireAuthToken === false && b1.roomPass === '', 'POST body values (map path, team size, kill limit, fillBots, requireAuthToken, roomPass "")', JSON.stringify(b1));
  ok(b1.matchId && b1.matchId === room1.matchId && b1.roomId === room1.roomId && room1.roomId === room1.matchId, 'POST matchId/roomId match the room (roomId = matchId, so the dedi self-registers into it)', JSON.stringify({ b1, r: { roomId: room1.roomId, matchId: room1.matchId } }));
  ok(!p1.raw.includes(AUTH_SECRET) && !p1.raw.includes(SECRET), 'POST body carries no auth / webhook secret');
  ok(c1.b.connectEndpoint === 'play.example.test:7901' && String(c1.b.wsRelayUrl).includes(`to=${encodeURIComponent(`${RELAY_HOST}:7901`)}`), 'create reply: connectEndpoint = publicEndpoint, wsRelayUrl -> relay target', JSON.stringify({ ce: c1.b.connectEndpoint, ws: c1.b.wsRelayUrl }));
  const v1 = await listRoom(room1.roomId);
  ok(v1 && v1.orchestrator === 'webhook' && v1.isDedicated && v1.connectEndpoint === 'play.example.test:7901' && String(v1.wsRelayUrl).includes(`to=${encodeURIComponent(`${RELAY_HOST}:7901`)}`), 'GET /api/rooms lists the room with wsRelayUrl to the relay target', JSON.stringify(v1));

  // --- the relay host/port were added to the /udp allowlist
  const up1 = await upgradeStatus(`${RELAY_HOST}:7901`);
  const up2 = await upgradeStatus('10.99.0.6:7901');
  ok(up1 === 101 && up2 === 403, '/udp relay accepts the agent relay target, still blocks other hosts', JSON.stringify({ up1, up2 }));

  // --- the match host self-registers (roomId = matchId): merges into the pre-created room
  const reg = await L('POST', '/api/rooms/register', { roomId: room1.roomId, matchId: room1.matchId, roomName: 'Webhook Arena', hostName: 'Dedicated Server', connectEndpoint: '172.17.0.2:7777', port: 7777, mapName: 'L_Arena_Tropical', teamSize: 2, killLimit: 30, playerCount: 1, maxPlayers: 4, phase: 'LOBBY', isDedicated: true, fillBots: false, protocolVersion: 3 });
  const v1b = await listRoom(room1.roomId);
  ok(reg.s === 200 && v1b && v1b.orchestrator === 'webhook' && v1b.playerCount === 1 && v1b.connectEndpoint === 'play.example.test:7901' && String(v1b.wsRelayUrl).includes(encodeURIComponent(`${RELAY_HOST}:7901`)), 'dedi register merges into the webhook room (keeps agent endpoint / relay)', JSON.stringify(v1b));
  const roomsWithMatch = ((await L('GET', '/api/rooms')).b.rooms || []).filter(r => r.matchId === room1.matchId);
  ok(roomsWithMatch.length === 1, 'no duplicate room after the dedi registers', String(roomsWithMatch.length));

  // --- room deletion -> agent DELETE (still works after the register merge)
  const d1 = await L('DELETE', `/api/rooms/${room1.roomId}`);
  ok(d1.s === 200 && await waitFor(() => deletesFor(room1.matchId).length > 0), 'DELETE /api/rooms/:id -> agent gets DELETE /v1/matches/<matchId>', JSON.stringify(d1.b));
  ok(deletesFor(room1.matchId).every(r => r.valid && r.raw === ''), 'DELETE is signed over an empty body');

  // --- password-locked create forwards roomPass, list hides the endpoint
  const c2 = await L('POST', '/api/rooms/create', createBody({ roomName: 'Locked Webhook', password: PW }));
  const p2 = lastPost();
  const room2 = c2.b.room || {};
  ok(c2.s === 201 && p2 && p2.valid && p2.body.roomPass === PW, 'locked create forwards roomPass to the agent', JSON.stringify({ s: c2.s, pass: p2 && p2.body && p2.body.roomPass === PW }));
  ok(c2.b.connectEndpoint === 'play.example.test:7902' && room2.hasPassword === true && String(c2.b.wsRelayUrl).includes(encodeURIComponent(`${RELAY_HOST}:7902`)), 'locked create: creator reply has the endpoint', JSON.stringify(c2.b).slice(0, 300));
  const v2 = await listRoom(room2.roomId);
  ok(v2 && v2.hasPassword === true && v2.connectEndpoint === '' && v2.wsRelayUrl === '', 'GET /api/rooms hides the locked room endpoint / relay', JSON.stringify(v2));
  const tok = await L('POST', `/api/rooms/${room2.roomId}/join-token`, { playerId: 'j1', playerName: 'J1', password: PW, spectator: true });
  ok(tok.s === 200 && tok.b.connectEndpoint === 'play.example.test:7902', 'join-token with the password reveals the webhook endpoint', JSON.stringify(tok.b).slice(0, 200));
  const locked2At = Date.now();

  // --- agent busy (503) -> lobby 503 with the agent message
  agent.mode = 'busy';
  const c3 = await L('POST', '/api/rooms/create', createBody({ roomName: 'Busy' }));
  ok(c3.s === 503 && c3.b.ok === false && c3.b.error === BUSY_MSG, 'agent 503 -> lobby 503 with the agent message', JSON.stringify(c3));

  // --- agent hangs past DEDICATED_WEBHOOK_TIMEOUT_MS -> 503 not reachable
  agent.mode = 'hang';
  const c4 = await L('POST', '/api/rooms/create', createBody({ roomName: 'Hang' }));
  ok(c4.s === 503 && c4.b.error === UNREACHABLE_MSG, 'agent timeout -> 503 "not reachable"', JSON.stringify(c4));
  const hungId = (lastPost() && lastPost().body && lastPost().body.matchId) || '';
  ok(hungId && await waitFor(() => deletesFor(hungId).some(r => r.valid && r.raw === '')), 'agent timeout -> lobby cancels that match with a signed DELETE (no unowned host)', hungId);
  agent.mode = 'ok';
  const roomCount = ((await L('GET', '/api/rooms')).b.rooms || []).length;
  ok(roomCount === 1, 'failed creates left no rooms behind', String(roomCount));

  // --- reconcile: orphans reported by GET /v1/matches are stopped (old ones only); live rooms are kept
  agent.orphans.set('m-orphan-old', { matchId: 'm-orphan-old', containerName: 'kw-match-m-orphan-old', startedAt: new Date(Date.now() - 600_000).toISOString() });
  agent.orphans.set('m-orphan-young', { matchId: 'm-orphan-young', containerName: 'kw-match-m-orphan-young', startedAt: new Date().toISOString() });
  const getsBefore = agent.requests.filter(r => r.method === 'GET').length;
  ok(await waitFor(() => deletesFor('m-orphan-old').length > 0, 6000), 'reconcile loop DELETEs an old orphan match');
  await waitFor(() => agent.requests.filter(r => r.method === 'GET').length >= getsBefore + 2, 5000);
  const gets = agent.requests.filter(r => r.method === 'GET');
  ok(gets.length >= 2 && gets.every(r => r.valid && r.raw === '' && r.path === '/v1/matches'), 'reconcile GET /v1/matches is signed over an empty body', String(gets.length));
  ok(deletesFor('m-orphan-young').length === 0, 'reconcile keeps an orphan younger than DEDICATED_BOOT_GRACE_MS');
  const stillListed = await listRoom(room2.roomId);
  ok(stillListed && deletesFor(room2.matchId).length === 0, 'reconcile does not stop the match of a live room', JSON.stringify({ listed: Boolean(stillListed), dels: deletesFor(room2.matchId).length }));

  // --- lobby-restart recovery: a running match host re-creates its room by heartbeat (relay host not allowlisted
  // any more); reconcile adopts it and restores the relay target for the agent-reported container name only
  agent.orphans.set('m-readopt', { matchId: 'm-readopt', containerName: 'kachiwars-dedi-9', startedAt: new Date(Date.now() - 600_000).toISOString() });
  const hbBody = { roomId: 'm-readopt', matchId: 'm-readopt', roomName: 'Readopt', hostName: 'Dedicated Server', connectEndpoint: 'kachiwars-dedi-9:7777', mapName: 'L_Arena', teamSize: 2, killLimit: 30, playerCount: 0, maxPlayers: 4, phase: 'LOBBY', isDedicated: true, fillBots: true, protocolVersion: 3 };
  // Sent "from" the bridge network (the dedi container), not loopback
  const sendReadoptBeat = () => fetch(`${B}/api/rooms/m-readopt/heartbeat`, { method: 'PUT', headers: { 'Content-Type': 'application/json', 'X-Forwarded-For': '172.18.0.9' }, body: JSON.stringify(hbBody) }).then(r => r.text());
  await sendReadoptBeat();
  const ra0 = await listRoom('m-readopt');
  const adopted = await waitFor(async () => { await sendReadoptBeat(); const r = await listRoom('m-readopt'); return r && String(r.wsRelayUrl).includes(encodeURIComponent('kachiwars-dedi-9:7777')); }, 6000);
  ok(ra0 && ra0.wsRelayUrl === '' && adopted && deletesFor('m-readopt').length === 0, 'reconcile adopts a re-registered match host and restores its relay target', JSON.stringify({ before: ra0 && ra0.wsRelayUrl, adopted, dels: deletesFor('m-readopt').length }));
  agent.orphans.delete('m-readopt');
  await L('DELETE', '/api/rooms/m-readopt');

  // --- stale prune (no heartbeat after the boot grace) -> agent DELETE
  const waitMs = Math.max(0, locked2At + 10_000 - Date.now()) + 8000;
  const pruned = await waitFor(async () => { await L('GET', '/api/rooms'); return deletesFor(room2.matchId).length > 0; }, waitMs);
  ok(pruned && !(await listRoom(room2.roomId)), 'stale room prune -> agent gets DELETE for its match', JSON.stringify({ pruned }));

  // --- idle release (DEDICATED_IDLE_RELEASE_MS): the match host keeps heartbeating, but an empty room with no
  // reservations is released and its match host stopped; occupied / reserved rooms are kept
  const idleCreatedAt = Date.now();
  const cIdle = await L('POST', '/api/rooms/create', createBody({ roomName: 'Idle Empty' }));
  const cBusy = await L('POST', '/api/rooms/create', createBody({ roomName: 'Idle Players' }));
  const cRes = await L('POST', '/api/rooms/create', createBody({ roomName: 'Idle Reserved' }));
  const cLeft = await L('POST', '/api/rooms/create', createBody({ roomName: 'Idle Everyone Left' }));
  const rIdle = cIdle.b.room || {}, rBusy = cBusy.b.room || {}, rRes = cRes.b.room || {}, rLeft = cLeft.b.room || {};
  ok(cIdle.s === 201 && cBusy.s === 201 && cRes.s === 201 && cLeft.s === 201, 'idle: four webhook rooms created', JSON.stringify([cIdle.s, cBusy.s, cRes.s, cLeft.s]));
  const beat = (room, playerCount) => L('PUT', `/api/rooms/${room.roomId}/heartbeat`, { roomId: room.roomId, matchId: room.matchId, roomName: room.roomName, connectEndpoint: '172.17.0.2:7777', mapName: 'L_Arena_Tropical', teamSize: 2, killLimit: 30, playerCount, maxPlayers: 4, phase: 'LOBBY', isDedicated: true, protocolVersion: 3 });
  // First beats end the boot grace (as a booted match host does)
  await Promise.all([beat(rIdle, 0), beat(rBusy, 1), beat(rRes, 0), beat(rLeft, 1)]);
  const resTok = await L('POST', `/api/rooms/${rRes.roomId}/join-token`, { playerId: 'idle-joiner', playerName: 'Joiner' });
  ok(resTok.s === 200 && resTok.b.matchToken, 'idle: join-token reserved a slot in the reserved room', JSON.stringify(resTok.b).slice(0, 200));
  await sleep(2500); // let a sweep see the player in rLeft
  await beat(rLeft, 1);
  const idleStart = Date.now();
  let idleReleasedAt = 0, leftReleasedAt = 0;
  const idleEnd = idleStart + IDLE_MS + 6000;
  while (Date.now() < idleEnd) {
    const beats = [beat(rBusy, 1), beat(rRes, 0)];
    if (!idleReleasedAt) beats.push(beat(rIdle, 0));
    if (!leftReleasedAt) beats.push(beat(rLeft, 0));
    await Promise.all(beats);
    if (!idleReleasedAt && deletesFor(rIdle.matchId).length > 0) idleReleasedAt = Date.now();
    if (!leftReleasedAt && deletesFor(rLeft.matchId).length > 0) leftReleasedAt = Date.now();
    await sleep(400);
  }
  const idleDels = deletesFor(rIdle.matchId);
  ok(idleReleasedAt > 0 && idleDels.length > 0 && idleDels.every(r => r.valid && r.raw === ''), 'idle: empty heartbeating webhook room released -> agent gets a signed DELETE', JSON.stringify({ idleReleasedAt: idleReleasedAt && idleReleasedAt - idleStart, dels: idleDels.length }));
  ok(idleReleasedAt - idleCreatedAt >= IDLE_MS, 'idle: not released before DEDICATED_IDLE_RELEASE_MS elapsed', String(idleReleasedAt - idleCreatedAt));
  ok(/\[orchestrator:webhook\] Releasing idle room /.test(srv.log) && srv.log.includes(`match=${rIdle.matchId} (no players for`), 'idle: one release line logged');
  ok(deletesFor(rBusy.matchId).length === 0 && Boolean(await listRoom(rBusy.roomId)), 'idle: room with playerCount > 0 (heartbeat) is NOT released', JSON.stringify({ dels: deletesFor(rBusy.matchId).length }));
  ok(deletesFor(rRes.matchId).length === 0 && Boolean(await listRoom(rRes.roomId)), 'idle: room with a fresh join-token reservation is NOT released', JSON.stringify({ dels: deletesFor(rRes.matchId).length }));
  ok(leftReleasedAt > 0 && !(await listRoom(rLeft.roomId)), 'idle: room everyone left is released and leaves the list', JSON.stringify({ leftReleasedAt: leftReleasedAt && leftReleasedAt - idleStart }));
  ok(leftReleasedAt - idleStart >= EMPTY_MS && leftReleasedAt - idleStart < IDLE_MS - 2000, 'idle: room everyone left closes after DEDICATED_EMPTY_CLOSE_MS, well before DEDICATED_IDLE_RELEASE_MS', String(leftReleasedAt - idleStart));
  for (const r of [rIdle, rBusy, rRes, rLeft]) await L('DELETE', `/api/rooms/${r.roomId}`);

  // --- signatures / secrets
  ok(agent.badSig === 0, 'every lobby request carried a valid signature (no 401s)', String(agent.badSig));

  // --- misconfigured webhook mode (short secret): not capable, no crash
  bad = startLobby(BAD_PORT, badDataDir, { DEDICATED_WEBHOOK_SECRET: SHORT_SECRET });
  ok(await waitHealth(BB), 'misconfigured lobby still starts');
  const hb = await j(BB, 'GET', '/api/health');
  ok(hb.b.dedicatedCapable === false && hb.b.dedicatedMode === 'none' && hb.b.orchestratorMode === 'webhook', 'misconfigured: dedicatedCapable=false', JSON.stringify({ c: hb.b.dedicatedCapable, m: hb.b.dedicatedMode, e: hb.b.orchestratorConfigError }));
  const postsBefore = agent.requests.filter(r => r.method === 'POST').length;
  const cb = await j(BB, 'POST', '/api/rooms/create', createBody({ roomName: 'Fallback', connectEndpoint: '127.0.0.1:7781', port: 7781 }));
  ok(cb.s === 201 && cb.b.mode === 'listen' && agent.requests.filter(r => r.method === 'POST').length === postsBefore, 'misconfigured: create falls back to listen-host, agent not called', JSON.stringify(cb.b).slice(0, 200));
  ok(bad.exitCode === null && /DEDICATED_WEBHOOK_SECRET is missing or shorter than 32/.test(bad.log), 'misconfigured: clear error logged, process alive');
  ok(!bad.log.includes(SHORT_SECRET), 'misconfigured: secret not logged');

  // --- nothing sensitive in the lobby output
  const leaks = [SECRET, PW, AUTH_SECRET, ...agent.signatures].filter(s => srv.log.includes(s));
  ok(leaks.length === 0, 'lobby stdout/stderr never contains the webhook secret, signatures, roomPass or auth secret', `${leaks.length} leak(s)`);
  ok(srv.exitCode === null, 'webhook lobby still running');
} catch (e) { fail++; console.log('ERROR', e); }
finally {
  srv.kill(); if (bad) bad.kill(); fake.close(); await sleep(300);
  console.log(`\n${pass} passed, ${fail} failed`);
  if (fail) { console.log(srv.log.split('\n').slice(-25).join('\n')); if (bad) console.log(bad.log.split('\n').slice(-10).join('\n')); }
  for (const d of [dataDir, badDataDir]) fs.rmSync(d, { recursive: true, force: true });
  process.exit(fail ? 1 : 0);
}
