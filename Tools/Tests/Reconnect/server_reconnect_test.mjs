import { spawn } from 'node:child_process';
import fs from 'node:fs';
const [serverPath, dataDir] = process.argv.slice(2);
fs.rmSync(dataDir, { recursive: true, force: true });
const PORT = 18190, B = `http://127.0.0.1:${PORT}`;
const srv = spawn(process.execPath, [serverPath], { env: { ...process.env, PORT: String(PORT), HOST: '127.0.0.1', DATA_DIR: dataDir, KW_AUTH_SECRET: 'test-secret', BASE_PATH: '', MATCHMAKING_AUTO_START_SEC: '1', ORCHESTRATOR_MODE: 'none', http_proxy: '', https_proxy: '', NO_PROXY: '127.0.0.1' }, stdio: ['ignore', 'pipe', 'pipe'] });
let log = ''; srv.stdout.on('data', d => log += d); srv.stderr.on('data', d => log += d);
const sleep = ms => new Promise(r => setTimeout(r, ms));
const j = async (m, p, body) => { const r = await fetch(B + p, { method: m, headers: { 'Content-Type': 'application/json' }, body: body ? JSON.stringify(body) : undefined }); let t = await r.text(); try { t = JSON.parse(t); } catch {} return { s: r.status, b: t }; };
let pass = 0, fail = 0; const ok = (c, name, extra = '') => { c ? pass++ : fail++; console.log(`${c ? 'PASS' : 'FAIL'}  ${name}${c ? '' : '  ' + extra}`); };
try {
  for (let i = 0; i < 40; i++) { try { if ((await fetch(B + '/api/health')).ok) break; } catch {} await sleep(250); }
  const beat = phase => j('PUT', '/api/rooms/kw-ded-test/heartbeat', { roomName: 'Test Dedi', connectEndpoint: '127.0.0.1:7799', port: 7799, mapName: 'L_Arena', teamSize: 1, killLimit: 50, playerCount: 0, maxPlayers: 2, phase, isDedicated: true, fillBots: true, protocolVersion: 3 });
  const reg = await j('POST', '/api/rooms/register', { roomId: 'kw-ded-test', roomName: 'Test Dedi', hostName: 'Dedicated Server', connectEndpoint: '127.0.0.1:7799', port: 7799, mapName: 'L_Arena', teamSize: 1, killLimit: 50, playerCount: 0, maxPlayers: 2, phase: 'LOBBY', isDedicated: true, fillBots: true, protocolVersion: 3 });
  ok(reg.s === 200 || reg.s === 201, 'register dedicated room', JSON.stringify(reg));
  ok((await j('GET', '/api/matchmaking/active?playerId=p1')).b.active === false, 'no active match before queueing');
  const q = id => j('POST', '/api/matchmaking/join', { playerId: id, playerName: id.toUpperCase(), classId: 'kachi', teamSize: 1, killLimit: 50, fillBots: true, mapName: 'L_Arena', platform: 'win64', protocolVersion: 3 });
  const j1 = await q('p1'), j2 = await q('p2');
  ok(j1.s === 200 && j2.s === 200, 'two players join the queue', JSON.stringify([j1.b, j2.b]).slice(0, 300));
  let st; for (let i = 0; i < 40; i++) { st = await j('GET', '/api/matchmaking/status?playerId=p1'); await j('GET', '/api/matchmaking/status?playerId=p2'); if (st.b.status === 'matched' || st.b.status === 'unavailable') break; await sleep(500); }
  ok(st.b.status === 'matched', 'p1 gets matched to the dedicated room', JSON.stringify(st.b).slice(0, 400));
  const firstToken = st.b.matchToken;
  await sleep(1100);
  const a1 = await j('GET', '/api/matchmaking/active?playerId=p1');
  ok(a1.b.active === true && a1.b.handoff && a1.b.handoff.connectEndpoint === '127.0.0.1:7799', 'active match reported for p1 (pre-start)', JSON.stringify(a1.b).slice(0, 400));
  const h = a1.b.handoff || {};
  ok(typeof h.matchToken === 'string' && h.matchToken.length > 20 && h.matchToken !== firstToken, 'reconnect hands out a freshly signed token');
  ok(h.matchId === st.b.matchId || Boolean(h.matchId), 'handoff carries matchId/hero/team', JSON.stringify(h));
  ok(h.heroId === 'kachi' && (h.team === 0 || h.team === 1) && h.playerId === 'p1', 'handoff hero/team/player are the originals');
  ok((await j('GET', '/api/matchmaking/active?playerId=stranger')).b.active === false, 'a player not in the match gets nothing');
  await beat('ACTIVE'); await beat('ACTIVE');
  const rq = await q('p1');
  ok(rq.s === 409 && rq.b.status === 'in_match' && rq.b.handoff, 'queueing again while in a live match is refused with reconnect info', JSON.stringify(rq).slice(0, 300));
  // host hiccup: room drops off the list, then the same host registers again while the match is still running
  const del = await j('DELETE', '/api/rooms/kw-ded-test');
  ok(del.s === 200 || del.s === 204, 'room removed from the list (simulated missed heartbeats)', JSON.stringify(del));
  ok((await j('GET', '/api/matchmaking/active?playerId=p1')).b.active === false, 'not offered while the host is unlisted');
  await j('POST', '/api/rooms/register', { roomId: 'kw-ded-test', roomName: 'Test Dedi', hostName: 'Dedicated Server', connectEndpoint: '127.0.0.1:7799', port: 7799, mapName: 'L_Arena', teamSize: 1, killLimit: 50, playerCount: 1, maxPlayers: 2, phase: 'ACTIVE', isDedicated: true, fillBots: true, protocolVersion: 3 });
  await beat('ACTIVE');
  const back = await j('GET', '/api/matchmaking/active?playerId=p1');
  ok(back.b.active === true && back.b.handoff.heroId === 'kachi', 'reconnect info survives the host re-registering', JSON.stringify(back.b).slice(0, 200));
  const ab = await j('POST', '/api/matchmaking/abandon', { playerId: 'p1' });
  ok(ab.b.abandoned === 1, 'abandon releases the reconnect slot', JSON.stringify(ab.b));
  ok((await j('GET', '/api/matchmaking/active?playerId=p1')).b.active === false, 'abandoned player is no longer offered the match');
  ok((await j('GET', '/api/matchmaking/active?playerId=p2')).b.active === true, 'other player can still reconnect');
  await beat('LOBBY'); await beat('LOBBY');
  ok((await j('GET', '/api/matchmaking/active?playerId=p2')).b.active === false, 'match is forgotten once the host falls back to its lobby');
  const rq2 = await q('p2'); ok(rq2.s === 200, 'p2 can queue again afterwards', JSON.stringify(rq2.b).slice(0, 200));
} catch (e) { fail++; console.log('ERROR', e); }
finally { srv.kill(); await sleep(300); console.log(`\n${pass} passed, ${fail} failed`); if (fail) console.log(log.split('\n').slice(-15).join('\n')); fs.rmSync(dataDir, { recursive: true, force: true }); process.exit(fail ? 1 : 0); }
