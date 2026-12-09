// Host Custom Lobby room passwords: lobby-service contract test.
// Usage: node room_password_test.mjs [path/to/server.mjs] [tempDataDir]
import { spawn } from 'node:child_process';
import crypto from 'node:crypto';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const serverPath = process.argv[2] || path.resolve(here, '../../OnlineServer/server.mjs');
const dataDir = process.argv[3] || path.join(os.tmpdir(), `kw-room-password-test-${process.pid}`);
fs.rmSync(dataDir, { recursive: true, force: true });
const PORT = 18191, B = `http://127.0.0.1:${PORT}`;
const srv = spawn(process.execPath, [serverPath], { env: { ...process.env, PORT: String(PORT), HOST: '127.0.0.1', DATA_DIR: dataDir, KW_AUTH_SECRET: crypto.randomBytes(16).toString('hex'), BASE_PATH: '', MATCHMAKING_AUTO_START_SEC: '1', ORCHESTRATOR_MODE: 'none', DEFAULT_DEDICATED_ENDPOINT: '', http_proxy: '', https_proxy: '', NO_PROXY: '127.0.0.1' }, stdio: ['ignore', 'pipe', 'pipe'] });
let log = ''; srv.stdout.on('data', d => log += d); srv.stderr.on('data', d => log += d);
const sleep = ms => new Promise(r => setTimeout(r, ms));
const j = async (m, p, body) => { const r = await fetch(B + p, { method: m, headers: { 'Content-Type': 'application/json' }, body: body ? JSON.stringify(body) : undefined }); const raw = await r.text(); let t = raw; try { t = JSON.parse(raw); } catch {} return { s: r.status, b: t, raw }; };
let pass = 0, fail = 0; const ok = (c, name, extra = '') => { c ? pass++ : fail++; console.log(`${c ? 'PASS' : 'FAIL'}  ${name}${c ? '' : '  ' + extra}`); };

const PW = 'Kachi-pw.1!';
const HASH_RE = /[0-9a-f]{32}:[0-9a-f]{64}/;
const PW_ERROR = 'Room password must be 4-24 letters, numbers or - _ . ! @';
const clean = (res) => !HASH_RE.test(res.raw) && !res.raw.includes('_passwordHash');
const listRoom = async (id) => { const r = await j('GET', '/api/rooms'); return { r, room: (r.b.rooms || []).find(x => x.roomId === id) }; };
const reg = (id, extra = {}) => j('POST', '/api/rooms/register', { roomId: id, roomName: `Room ${id}`, hostName: 'Host', connectEndpoint: '127.0.0.1:7781', port: 7781, mapName: 'L_Arena', teamSize: 1, killLimit: 50, playerCount: 1, maxPlayers: 2, phase: 'LOBBY', isDedicated: false, fillBots: true, protocolVersion: 3, ...extra });
const tok = (id, extra = {}) => j('POST', `/api/rooms/${id}/join-token`, { playerId: 'joiner', playerName: 'Joiner', heroId: 'kachi', spectator: true, ...extra });

try {
  for (let i = 0; i < 40; i++) { try { if ((await fetch(B + '/api/health')).ok) break; } catch {} await sleep(250); }

  // --- register a locked listen-host room and an open one
  const lr = await reg('kw-locked', { password: PW });
  ok(lr.s === 200 && lr.b.room && lr.b.room.hasPassword === true, 'register locked listen-host room', JSON.stringify(lr.b).slice(0, 300));
  // register is unauthenticated (anyone can read a roomId from the list): it never reveals a locked endpoint
  ok(lr.b.connectEndpoint === '' && lr.b.wsRelayUrl === '' && lr.b.room.connectEndpoint === '' && lr.b.room.wsRelayUrl === '', 'register reply does not reveal the locked endpoint / relay', JSON.stringify(lr.b).slice(0, 300));
  ok(clean(lr) && !lr.raw.includes(PW), 'register reply has no hash and no plaintext password');
  const or = await reg('kw-open', { connectEndpoint: '127.0.0.1:7782', port: 7782 });
  ok(or.s === 200 && or.b.room.hasPassword === false, 'register open room', JSON.stringify(or.b).slice(0, 300));
  ok(or.b.connectEndpoint === '127.0.0.1:7782' && or.b.room.connectEndpoint === '127.0.0.1:7782', 'open room register reply unchanged (full endpoint)', JSON.stringify(or.b).slice(0, 300));
  const hostRelay = String(or.b.room.wsRelayUrl || '').replace('7782', '7781');

  const { r: list, room: lockedView } = await listRoom('kw-locked');
  ok(lockedView && lockedView.hasPassword === true, 'GET /api/rooms: locked room has hasPassword=true', JSON.stringify(lockedView));
  ok(lockedView && lockedView.connectEndpoint === '' && lockedView.wsRelayUrl === '', 'GET /api/rooms: locked room endpoint and relay are blank', JSON.stringify(lockedView));
  ok(clean(list) && !list.raw.includes(PW), 'GET /api/rooms: no hash / plaintext anywhere in the list');
  const openView = (list.b.rooms || []).find(x => x.roomId === 'kw-open');
  ok(openView && openView.hasPassword === false && openView.connectEndpoint === '127.0.0.1:7782', 'GET /api/rooms: open room unaffected', JSON.stringify(openView));

  // --- join-token
  const t0 = await tok('kw-locked');
  ok(t0.s === 403 && t0.b.code === 'ROOM_PASSWORD' && t0.b.error === 'Wrong room password.' && !t0.b.matchToken, 'join-token without password -> 403 ROOM_PASSWORD', JSON.stringify(t0.b));
  const t1 = await tok('kw-locked', { password: 'wrong-pw' });
  ok(t1.s === 403 && t1.b.code === 'ROOM_PASSWORD', 'join-token wrong password -> 403', JSON.stringify(t1.b));
  const t2 = await tok('kw-locked', { password: PW });
  ok(t2.s === 200 && t2.b.ok === true && t2.b.connectEndpoint === '127.0.0.1:7781' && t2.b.wsRelayUrl === hostRelay, 'join-token right password -> 200 with full endpoint/relay', JSON.stringify(t2.b).slice(0, 300));
  ok(t2.b.roomPass === PW, 'join-token right password echoes roomPass');
  ok(clean(t2), 'join-token reply has no hash');
  const to = await tok('kw-open');
  ok(to.s === 200 && to.b.roomPass === '' && to.b.connectEndpoint === '127.0.0.1:7782', 'open room join-token unchanged (roomPass "")', JSON.stringify(to.b).slice(0, 300));
  const toPw = await tok('kw-open', { password: 'whatever' });
  ok(toPw.s === 200 && toPw.b.roomPass === '', 'open room ignores a sent password');

  // --- rate limit: 1 wrong so far; 4 more wrong are 403, the 6th wrong try is 429
  let codes = [];
  for (let i = 0; i < 4; i++) codes.push((await tok('kw-locked', { password: `bad-${i}xx` })).s);
  ok(codes.every(c => c === 403), 'wrong tries 2-5 -> 403', JSON.stringify(codes));
  const t6 = await tok('kw-locked', { password: 'bad-6xx' });
  ok(t6.s === 429 && t6.b.code === 'ROOM_PASSWORD_RATE' && t6.b.error === 'Too many wrong tries. Wait a minute and try again.', '6th wrong try within a minute -> 429 ROOM_PASSWORD_RATE', JSON.stringify(t6));
  const t7 = await tok('kw-locked', { password: PW });
  ok(t7.s === 429, 'while rate-limited even the right password is refused', JSON.stringify(t7.b));
  ok((await tok('kw-open')).s === 200, 'rate limit is per room (open room still joinable from the same IP)');

  // --- invalid passwords are rejected on create / register / heartbeat
  const bads = ['abc', 'has space', 'x'.repeat(25), 'semi;colon', 1234];
  const badCodes = [];
  for (const bad of bads) {
    const c = await j('POST', '/api/rooms', { roomId: 'kw-bad', hostName: 'Bad', connectEndpoint: '127.0.0.1:7783', port: 7783, password: bad });
    badCodes.push(c.s === 400 && c.b.ok === false && c.b.error === PW_ERROR);
  }
  ok(badCodes.every(Boolean), 'invalid password on POST /api/rooms -> 400 with contract message', JSON.stringify(badCodes));
  const badCreate = await j('POST', '/api/rooms/create', { hostName: 'Bad', password: 'no' });
  ok(badCreate.s === 400 && badCreate.b.error === PW_ERROR, 'invalid password on /api/rooms/create -> 400');
  ok((await reg('kw-bad2', { password: 'a b' })).s === 400, 'invalid password on register -> 400');
  ok((await j('PUT', '/api/rooms/kw-locked/heartbeat', { password: '!!' })).s === 400, 'invalid password on heartbeat -> 400');
  ok(!(await listRoom('kw-bad')).room, 'rejected create did not add a room');

  // --- valid create (listen-host branch)
  const cr = await j('POST', '/api/rooms', { roomId: 'kw-created', hostName: 'Maker', roomName: 'Private', connectEndpoint: '127.0.0.1:7784', port: 7784, mapName: 'L_Arena', teamSize: 1, password: 'abcd' });
  ok(cr.s === 201 && cr.b.connectEndpoint === '127.0.0.1:7784' && cr.b.room.hasPassword === true && cr.b.room.connectEndpoint === '127.0.0.1:7784', 'create with password -> 201, host reply has endpoint', JSON.stringify(cr.b).slice(0, 300));
  const crView = (await listRoom('kw-created')).room;
  ok(crView && crView.hasPassword && crView.connectEndpoint === '', 'created locked room is hidden in the list', JSON.stringify(crView));
  const crOpen = await j('POST', '/api/rooms/create', { roomId: 'kw-created-open', hostName: 'Maker', connectEndpoint: '127.0.0.1:7785', port: 7785, password: '' });
  ok(crOpen.s === 201 && crOpen.b.room.hasPassword === false, 'create with password "" -> open room');

  // --- heartbeat / register (unauthenticated): an existing room's lock is fixed, locked endpoints never revealed
  const hb1 = await j('PUT', '/api/rooms/kw-locked/heartbeat', { playerCount: 1, phase: 'LOBBY' });
  ok(hb1.s === 200 && hb1.b.room.hasPassword === true && hb1.b.room.connectEndpoint === '' && hb1.b.room.wsRelayUrl === '' && clean(hb1), 'heartbeat without password key keeps the lock, endpoint not revealed', JSON.stringify(hb1.b).slice(0, 300));
  const hbHost = await j('PUT', '/api/rooms/kw-locked/heartbeat', { playerCount: 1, phase: 'LOBBY', password: PW });
  ok(hbHost.s === 200 && hbHost.b.room.hasPassword === true && hbHost.b.room.connectEndpoint === '' && clean(hbHost) && !hbHost.raw.includes(PW), 'host heartbeat with its password: still locked, same reply (no password oracle)', JSON.stringify(hbHost.b).slice(0, 300));
  ok((await listRoom('kw-locked')).room.hasPassword === true, 'list still shows the room locked after heartbeat');
  const rr = await reg('kw-locked', { playerCount: 1 });
  ok(rr.s === 200 && rr.b.room.hasPassword === true && rr.b.connectEndpoint === '', 're-register without password key keeps the lock, endpoint not revealed', JSON.stringify(rr.b).slice(0, 200));
  const rrSame = await reg('kw-locked', { password: PW });
  ok(rrSame.s === 200 && rrSame.b.room.hasPassword === true, 're-register with the same password keeps the lock');

  // --- someone who only knows the roomId (kw-created, password 'abcd', endpoint 127.0.0.1:7784)
  const hbClear = await j('PUT', '/api/rooms/kw-created/heartbeat', { playerCount: 1, password: '' });
  ok(hbClear.s === 200 && hbClear.b.room.hasPassword === true && hbClear.b.room.connectEndpoint === '', 'heartbeat with password "" cannot unlock an existing room', JSON.stringify(hbClear.b).slice(0, 200));
  const regClear = await reg('kw-created', { connectEndpoint: '127.0.0.1:7784', port: 7784, password: '' });
  ok(regClear.s === 200 && regClear.b.room.hasPassword === true && regClear.b.connectEndpoint === '', 'register with password "" cannot unlock it either', JSON.stringify(regClear.b).slice(0, 200));
  const hbOther = await j('PUT', '/api/rooms/kw-created/heartbeat', { password: 'attacker1' });
  const regOther = await reg('kw-created', { connectEndpoint: '127.0.0.1:7784', port: 7784, password: 'attacker1' });
  ok(hbOther.s === 200 && regOther.s === 200 && hbOther.b.room.hasPassword && regOther.b.room.hasPassword, 'heartbeat / register with another password are accepted as no-ops');
  ok((await tok('kw-created', { password: 'attacker1' })).s === 403, 'another password sent on heartbeat / register did not re-lock the room');
  const hijack = await reg('kw-created', { connectEndpoint: '10.66.66.66:7000', port: 7000 });
  ok(hijack.s === 200 && hijack.b.connectEndpoint === '' && !hijack.raw.includes('7784'), 'register without the password does not reveal the endpoint', JSON.stringify(hijack.b).slice(0, 200));
  const tKeep = await tok('kw-created', { password: 'abcd' });
  ok(tKeep.s === 200 && tKeep.b.connectEndpoint === '127.0.0.1:7784' && tKeep.b.roomPass === 'abcd', 'register without the password cannot move the locked room endpoint', JSON.stringify(tKeep.b).slice(0, 200));
  await reg('kw-created', { connectEndpoint: '127.0.0.1:7786', port: 7786, password: 'abcd' });
  const tMoved = await tok('kw-created', { password: 'abcd' });
  ok(tMoved.s === 200 && tMoved.b.connectEndpoint === '127.0.0.1:7786', 'the host (re-sends the password) can still move its endpoint', JSON.stringify(tMoved.b).slice(0, 200));
  const reCreate = await j('POST', '/api/rooms', { roomId: 'kw-created', hostName: 'X', connectEndpoint: '10.66.66.66:7001', port: 7001 });
  const reCreatePw = await j('POST', '/api/rooms', { roomId: 'kw-created', hostName: 'X', connectEndpoint: '10.66.66.66:7001', port: 7001, password: 'abcd' });
  ok(reCreate.s === 409 && reCreatePw.s === 409 && !reCreate.raw.includes('7786') && !reCreatePw.raw.includes('7786'), 'create cannot overwrite a locked room id (with or without its password)', JSON.stringify([reCreate.b, reCreatePw.b]).slice(0, 300));
  const hb3 = await j('PUT', '/api/rooms/kw-created-open/heartbeat', { password: 'newpass1' });
  ok(hb3.s === 200 && hb3.b.room.hasPassword === false, 'heartbeat with a password cannot lock someone else\'s open room', JSON.stringify(hb3.b).slice(0, 200));
  ok((await tok('kw-created-open')).s === 200, 'that open room still joins without a password');

  // --- lobby restarted: the host's heartbeat re-creates its missing room with the lock
  const hbNew = await j('PUT', '/api/rooms/kw-hb-new/heartbeat', { roomName: 'HB New', hostName: 'Host', connectEndpoint: '127.0.0.1:7787', port: 7787, mapName: 'L_Arena', teamSize: 1, playerCount: 1, maxPlayers: 2, phase: 'LOBBY', isDedicated: false, protocolVersion: 3, password: 'newpass1' });
  ok(hbNew.s === 200 && hbNew.b.room.hasPassword === true && hbNew.b.room.connectEndpoint === '', 'heartbeat for a missing room re-creates it locked', JSON.stringify(hbNew.b).slice(0, 200));
  const tNew = await tok('kw-hb-new', { password: 'newpass1' });
  ok(tNew.s === 200 && tNew.b.roomPass === 'newpass1' && tNew.b.connectEndpoint === '127.0.0.1:7787', 'join-token accepts the password set by that heartbeat', JSON.stringify(tNew.b).slice(0, 200));

  // --- matchmaking never picks a locked room (teamSize 3 so earlier rooms do not interfere)
  const mmRoom = (id, port, extra = {}) => j('POST', '/api/rooms/register', { roomId: id, roomName: id, hostName: 'Dedicated Server', connectEndpoint: `127.0.0.1:${port}`, port, mapName: 'L_Arena', teamSize: 3, killLimit: 50, playerCount: 0, maxPlayers: 6, phase: 'LOBBY', isDedicated: true, fillBots: true, protocolVersion: 3, ...extra });
  ok((await mmRoom('kw-mm-locked', 7790, { password: 'mmsecret' })).s === 200, 'register locked dedicated room for matchmaking');
  const q = await j('POST', '/api/matchmaking/join', { playerId: 'mm1', playerName: 'MM1', classId: 'kachi', teamSize: 3, killLimit: 50, fillBots: true, mapName: 'L_Arena', platform: 'win64', protocolVersion: 3 });
  ok(q.s === 200 && q.b.status !== 'matched', 'FIND MATCH does not join the locked room', JSON.stringify(q.b).slice(0, 300));
  await sleep(1500);
  const st1 = await j('GET', '/api/matchmaking/status?playerId=mm1');
  ok(!(st1.b.status === 'matched' && st1.b.room && st1.b.room.roomId === 'kw-mm-locked'), 'queued player is still not placed in the locked room', JSON.stringify(st1.b).slice(0, 300));
  await j('PUT', '/api/rooms/kw-mm-locked/heartbeat', { playerCount: 0, phase: 'LOBBY' });
  const st2 = await j('GET', '/api/matchmaking/status?playerId=mm1');
  ok(st2.b.status !== 'matched', 'locked room heartbeat does not pull queued players in', JSON.stringify(st2.b).slice(0, 300));
  await mmRoom('kw-mm-open', 7791);
  let st3; for (let i = 0; i < 10; i++) { st3 = await j('GET', '/api/matchmaking/status?playerId=mm1'); if (st3.b.status === 'matched') break; await sleep(300); }
  ok(st3.b.status === 'matched' && st3.b.room && st3.b.room.roomId === 'kw-mm-open', 'queued player goes to the open room instead', JSON.stringify(st3.b).slice(0, 300));

  // --- no hash in any GET /api/rooms output, and nothing sensitive in the server log
  const finalList = await j('GET', '/api/rooms');
  ok(clean(finalList) && !finalList.raw.includes('mmsecret') && !finalList.raw.includes('newpass1'), 'final room list leaks no hash / plaintext');
  ok(![PW, 'mmsecret', 'newpass1', 'attacker1'].some(p => log.includes(p)) && !HASH_RE.test(log), 'server log contains no password or hash');
} catch (e) { fail++; console.log('ERROR', e); }
finally { srv.kill(); await sleep(300); console.log(`\n${pass} passed, ${fail} failed`); if (fail) console.log(log.split('\n').slice(-15).join('\n')); fs.rmSync(dataDir, { recursive: true, force: true }); process.exit(fail ? 1 : 0); }
