#!/usr/bin/env node
// Integration test for spawner/agent.mjs using a fake docker CLI (no real Docker needed).
// Run: node KachiWarsUE/Tools/DedicatedServer/spawner/test/spawner_agent_test.mjs
import { spawn } from 'node:child_process';
import crypto from 'node:crypto';
import fs from 'node:fs';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const TOO_SHORT = crypto.randomBytes(8).toString('hex').slice(0, 15); // below the 32-char minimum

const HERE = path.dirname(fileURLToPath(import.meta.url));
const AGENT = path.resolve(HERE, '..', 'agent.mjs');
const FAKE_DOCKER = path.join(HERE, 'fake_docker.mjs');

const WEBHOOK_SECRET = crypto.randomBytes(32).toString('hex');
const KW_AUTH_SECRET = crypto.randomBytes(32).toString('hex');
const ROOM_PASS = 'Pa55.word!';
const BUSY_MSG = 'All match hosts are busy. Try again in a few minutes.';

let passed = 0;
let failed = 0;
function check(name, cond, detail = '') {
  if (cond) {
    passed++;
    console.log(`PASS ${name}`);
  } else {
    failed++;
    console.log(`FAIL ${name}${detail ? ` -- ${detail}` : ''}`);
  }
}

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

function freePort() {
  return new Promise((resolve, reject) => {
    const s = net.createServer();
    s.listen(0, '127.0.0.1', () => {
      const { port } = s.address();
      s.close(() => resolve(port));
    });
    s.on('error', reject);
  });
}

function startAgent(extraEnv, stateDir) {
  const env = {
    PATH: process.env.PATH,
    AGENT_HOST: '127.0.0.1',
    WEBHOOK_SECRET,
    KW_AUTH_SECRET,
    DEDI_IMAGE: 'kachiwars-dedi:test',
    DEDI_NETWORK: 'kachiwars-web_default',
    SLOTS: '2',
    REAPER_INTERVAL_MS: '200',
    MAX_MATCH_MINUTES: '5',
    DOCKER_CMD: `${process.execPath} ${FAKE_DOCKER} ${stateDir}`,
    ...extraEnv,
  };
  const child = spawn(process.execPath, [AGENT], { env, stdio: ['ignore', 'pipe', 'pipe'] });
  const out = { text: '' };
  child.stdout.on('data', (d) => (out.text += d));
  child.stderr.on('data', (d) => (out.text += d));
  const exited = new Promise((resolve) => child.on('exit', (code) => resolve(code)));
  return { child, out, exited };
}

// Signed string: "<ts>.<METHOD>.<path with query as sent>.<raw body>"
function sign(ts, method, pathWithQuery, body) {
  return crypto
    .createHmac('sha256', WEBHOOK_SECRET)
    .update(`${ts}.${String(method).toUpperCase()}.${pathWithQuery}.${body}`)
    .digest('hex');
}

async function call(base, method, p, { body, signed = true, ts, sig } = {}) {
  const raw = body === undefined ? '' : typeof body === 'string' ? body : JSON.stringify(body);
  const headers = {};
  if (raw) headers['Content-Type'] = 'application/json';
  if (signed) {
    const t = String(ts ?? Math.floor(Date.now() / 1000));
    headers['X-KW-Timestamp'] = t;
    headers['X-KW-Signature'] = sig ?? sign(t, method, p, raw);
  }
  const res = await fetch(base + p, { method, headers, body: raw || undefined });
  let json = null;
  try {
    json = await res.json();
  } catch {
    /* empty */
  }
  return { status: res.status, json };
}

function readCalls(stateDir) {
  try {
    return fs
      .readFileSync(path.join(stateDir, 'calls.jsonl'), 'utf8')
      .split('\n')
      .filter(Boolean)
      .map((l) => JSON.parse(l));
  } catch {
    return [];
  }
}
const runCalls = (sd) => readCalls(sd).filter((c) => c.argv[0] === 'run');
const rmCalls = (sd) => readCalls(sd).filter((c) => c.argv[0] === 'rm');
const readState = (sd) => JSON.parse(fs.readFileSync(path.join(sd, 'state.json'), 'utf8'));
const writeState = (sd, s) => fs.writeFileSync(path.join(sd, 'state.json'), JSON.stringify(s));

async function waitFor(fn, ms = 4000) {
  const end = Date.now() + ms;
  while (Date.now() < end) {
    if (await fn()) return true;
    await sleep(50);
  }
  return false;
}

function startBody(matchId, extra = {}) {
  return {
    matchId,
    roomId: `room-${matchId}`,
    roomName: "Juan's Arena",
    mapPath: '/Game/KachiWars/Maps/L_Arena',
    teamSize: 4,
    killLimit: 50,
    fillBots: true,
    requireAuthToken: true,
    roomPass: '',
    ...extra,
  };
}

async function main() {
  const tmpRoot = fs.mkdtempSync(path.join(os.tmpdir(), 'kw-spawner-test-'));
  const agents = [];
  try {
    // ------------------------------------------------------------------ main agent
    const sd = path.join(tmpRoot, 'a');
    fs.mkdirSync(sd);
    const port = await freePort();
    const base = `http://127.0.0.1:${port}`;
    const A = startAgent({ AGENT_PORT: String(port) }, sd);
    agents.push(A);
    const up = await waitFor(async () => {
      try {
        return (await fetch(base + '/healthz')).ok;
      } catch {
        return false;
      }
    });
    check('agent starts and listens', up, A.out.text);
    if (!up) throw new Error('agent did not start');

    // --- auth
    let r = await call(base, 'GET', '/healthz', { signed: false });
    check('healthz unsigned -> 200 {ok:true}', r.status === 200 && r.json?.ok === true && Object.keys(r.json).length === 1);

    r = await call(base, 'GET', '/v1/matches', { signed: false });
    check('unsigned GET -> 401', r.status === 401 && r.json?.error === 'unauthorized');
    r = await call(base, 'POST', '/v1/matches', { body: startBody('m-unsigned'), signed: false });
    check('unsigned POST -> 401', r.status === 401);
    r = await call(base, 'POST', '/v1/matches', { body: startBody('m-badsig'), sig: 'ab'.repeat(32) });
    check('bad signature -> 401', r.status === 401);
    r = await call(base, 'POST', '/v1/matches', { body: startBody('m-badsig2'), sig: 'nothex' });
    check('malformed signature -> 401', r.status === 401);
    {
      const old = Math.floor(Date.now() / 1000) - 120;
      r = await call(base, 'POST', '/v1/matches', { body: startBody('m-old'), ts: old });
      check('old timestamp (valid sig) -> 401', r.status === 401);
      const future = Math.floor(Date.now() / 1000) + 120;
      r = await call(base, 'GET', '/v1/matches', { ts: future });
      check('future timestamp -> 401', r.status === 401);
    }
    {
      // Signature over a different body must fail.
      const t = String(Math.floor(Date.now() / 1000));
      const s = sign(t, 'POST', '/v1/matches', JSON.stringify(startBody('m-other')));
      r = await call(base, 'POST', '/v1/matches', { body: startBody('m-tamper'), ts: t, sig: s });
      check('signature for different body -> 401', r.status === 401);
    }
    check('no docker run after rejected requests', runCalls(sd).length === 0);

    // --- valid start #1 (password-locked)
    r = await call(base, 'POST', '/v1/matches', { body: startBody('m1', { roomPass: ROOM_PASS }) });
    check(
      'valid start -> 201 kachiwars-dedi-1',
      r.status === 201 &&
        r.json?.ok === true &&
        r.json.matchId === 'm1' &&
        r.json.containerName === 'kachiwars-dedi-1' &&
        r.json.relayHost === 'kachiwars-dedi-1' &&
        r.json.relayPort === 7777 &&
        r.json.publicEndpoint === 'kachiwars-dedi-1:7777',
      JSON.stringify(r)
    );
    {
      const runs = runCalls(sd);
      const run = runs[0];
      const argvText = run ? run.argv.join(' ') : '';
      check('exactly one docker run', runs.length === 1, String(runs.length));
      check(
        'argv has no secret values / roomPass',
        run && !argvText.includes(KW_AUTH_SECRET) && !argvText.includes(WEBHOOK_SECRET) && !argvText.includes(ROOM_PASS)
      );
      check(
        'argv has hardening flags',
        run &&
          ['--rm', '--pids-limit', '--cap-drop', 'ALL', 'no-new-privileges:true', '--tmpfs', 'max-size=10m', 'max-file=3'].every((f) =>
            run.argv.includes(f)
          ) &&
          run.argv.includes('--network') &&
          run.argv[run.argv.indexOf('--network') + 1] === 'kachiwars-web_default' &&
          run.argv[run.argv.length - 1] === 'kachiwars-dedi:test'
      );
      check('argv has labels', run && run.argv.includes('kachiwars.spawner=1') && run.argv.includes('kachiwars.match-id=m1'));
      check('no -p when PUBLISH_UDP=0', run && !run.argv.includes('-p'));
      check(
        'env-file had KW_AUTH_SECRET and KW_ROOM_PASS keys',
        run && Array.isArray(run.envKeys) && run.envKeys.includes('KW_AUTH_SECRET') && run.envKeys.includes('KW_ROOM_PASS'),
        JSON.stringify(run?.envKeys)
      );
      check(
        'env-file has expected entrypoint keys',
        run &&
          ['GAME_PORT', 'MAP_PATH', 'KW_MATCH_ID', 'KW_ROOM_ID', 'KW_ROOM_NAME', 'KW_ONLINE_API', 'KW_PUBLIC_ENDPOINT', 'KW_TEAM_SIZE', 'KW_KILL_LIMIT', 'KW_FILL_BOTS', 'KW_REQUIRE_AUTH_TOKEN'].every(
            (k) => run.envKeys.includes(k)
          )
      );
      check('env-file mode was 0600', run && run.envFileMode === '600', run?.envFileMode);
      check('env-file deleted after run', run && run.envFile && !fs.existsSync(run.envFile) && !fs.existsSync(path.dirname(run.envFile)));
    }

    // --- start #2 (no password) -> slot 2
    r = await call(base, 'POST', '/v1/matches', { body: startBody('m2', { requireAuthToken: false, fillBots: false }) });
    check('second start -> 201 kachiwars-dedi-2', r.status === 201 && r.json?.containerName === 'kachiwars-dedi-2', JSON.stringify(r));
    {
      const run = runCalls(sd)[1];
      check('requireAuthToken=false still sets KW_REQUIRE_AUTH_TOKEN', run && run.envKeys.includes('KW_REQUIRE_AUTH_TOKEN'));
      check('no KW_ROOM_PASS key when roomPass empty', run && !run.envKeys.includes('KW_ROOM_PASS'));
    }

    // --- idempotent
    r = await call(base, 'POST', '/v1/matches', { body: startBody('m1', { roomPass: ROOM_PASS }) });
    check(
      'same matchId again -> same container, no new run',
      r.status === 201 && r.json?.containerName === 'kachiwars-dedi-1' && runCalls(sd).length === 2,
      JSON.stringify(r)
    );

    // --- full
    r = await call(base, 'POST', '/v1/matches', { body: startBody('m3') });
    check('slots full -> 503', r.status === 503 && r.json?.ok === false && r.json?.error === BUSY_MSG, JSON.stringify(r));
    // Names the lobby really sends: emoji ZWJ sequence, and a surrogate half left by its 48-code-unit slice
    for (const roomName of ['Fam \u{1F468}‍\u{1F469}', ('x'.repeat(47) + '\u{1F600}').slice(0, 48)]) {
      r = await call(base, 'POST', '/v1/matches', { body: startBody('m3', { roomName }) });
      check('emoji / split-surrogate roomName passes validation (503 busy, not 400)', r.status === 503, JSON.stringify(r));
    }

    // --- invalid input
    const bad = [
      ['bad mapPath (traversal)', startBody('m4', { mapPath: '/Game/../etc/passwd' })],
      ['bad mapPath (prefix)', startBody('m4', { mapPath: '/Engine/Maps/X' })],
      ['bad matchId', startBody('m 4;rm')],
      ['bad roomId', startBody('m4', { roomId: '../x' })],
      ['bad roomPass (short)', startBody('m4', { roomPass: 'ab' })],
      ['bad roomPass (chars)', startBody('m4', { roomPass: 'abc def$' })],
      ['bad teamSize', startBody('m4', { teamSize: 6 })],
      ['bad killLimit', startBody('m4', { killLimit: '50' })],
      ['bad fillBots', startBody('m4', { fillBots: 'yes' })],
      ['bad roomName (too long)', startBody('m4', { roomName: 'x'.repeat(49) })],
      ['bad roomName (newline)', startBody('m4', { roomName: 'a\nKW_AUTH_SECRET=x' })],
    ];
    for (const [name, body] of bad) {
      r = await call(base, 'POST', '/v1/matches', { body });
      check(`${name} -> 400`, r.status === 400 && r.json?.ok === false, JSON.stringify(r));
    }
    r = await call(base, 'POST', '/v1/matches', { body: '{not json' });
    check('invalid JSON -> 400', r.status === 400);
    r = await call(base, 'POST', '/v1/matches', { body: JSON.stringify({ pad: 'x'.repeat(17 * 1024) }) });
    check('body > 16 KB -> 413', r.status === 413, JSON.stringify(r));
    check('no docker run for invalid input', runCalls(sd).length === 2);

    // --- list
    r = await call(base, 'GET', '/v1/matches');
    check(
      'GET lists 2 matches, 0 free',
      r.status === 200 &&
        r.json?.ok === true &&
        r.json.slotsTotal === 2 &&
        r.json.slotsFree === 0 &&
        r.json.matches.length === 2 &&
        r.json.matches.some((m) => m.matchId === 'm1' && m.containerName === 'kachiwars-dedi-1' && m.startedAt),
      JSON.stringify(r.json)
    );

    // --- replay: a valid signature for GET /v1/matches must not authorize a DELETE (method + path are signed)
    {
      const t = String(Math.floor(Date.now() / 1000));
      const getSig = sign(t, 'GET', '/v1/matches', '');
      const okGet = await call(base, 'GET', '/v1/matches', { ts: t, sig: getSig });
      const rmBefore = rmCalls(sd).length;
      const replayX = await call(base, 'DELETE', '/v1/matches/x', { ts: t, sig: getSig });
      const replayM1 = await call(base, 'DELETE', '/v1/matches/m1', { ts: t, sig: getSig });
      check(
        'GET /v1/matches signature replayed as DELETE /v1/matches/x -> 401 (and not as DELETE of a live match)',
        okGet.status === 200 && replayX.status === 401 && replayM1.status === 401 && rmCalls(sd).length === rmBefore,
        JSON.stringify({ get: okGet.status, x: replayX.status, m1: replayM1.status })
      );
      const delSig = sign(t, 'DELETE', '/v1/matches/x', '');
      const otherPath = await call(base, 'DELETE', '/v1/matches/m1', { ts: t, sig: delSig });
      check('DELETE signature for another path -> 401', otherPath.status === 401 && rmCalls(sd).length === rmBefore);
    }

    // --- delete
    r = await call(base, 'DELETE', '/v1/matches/m2');
    check('DELETE -> 200', r.status === 200 && r.json?.ok === true);
    check(
      'DELETE called docker rm -f kachiwars-dedi-2',
      rmCalls(sd).some((c) => c.argv.join(' ') === 'rm -f kachiwars-dedi-2')
    );
    r = await call(base, 'GET', '/v1/matches');
    check('slot freed after DELETE', r.json?.slotsFree === 1 && r.json.matches.length === 1, JSON.stringify(r.json));
    r = await call(base, 'DELETE', '/v1/matches/does-not-exist');
    check('DELETE absent -> 200', r.status === 200 && r.json?.ok === true);
    r = await call(base, 'DELETE', '/v1/matches/m2', { signed: false });
    check('unsigned DELETE -> 401', r.status === 401);

    r = await call(base, 'POST', '/v1/matches', { body: startBody('m3') });
    check('start after DELETE reuses slot 2', r.status === 201 && r.json?.containerName === 'kachiwars-dedi-2', JSON.stringify(r));

    // --- foreign container occupying a slot name is skipped
    {
      const st = readState(sd);
      delete st.containers['kachiwars-dedi-2'];
      st.containers['kachiwars-dedi-2'] = { id: 'x', labels: {}, state: 'running' }; // not ours
      writeState(sd, st);
      r = await call(base, 'POST', '/v1/matches', { body: startBody('m5') });
      check('foreign kachiwars-dedi-2 blocks slot -> 503', r.status === 503, JSON.stringify(r));
      const st2 = readState(sd);
      check('foreign container not removed', !!st2.containers['kachiwars-dedi-2']);
      delete st2.containers['kachiwars-dedi-2'];
      writeState(sd, st2);
    }

    // --- reaper: over-age container
    {
      const st = readState(sd);
      st.containers['kachiwars-dedi-1'].labels['kachiwars.started-at'] = new Date(Date.now() - 2 * 3600 * 1000).toISOString();
      writeState(sd, st);
      const gone = await waitFor(() => !readState(sd).containers['kachiwars-dedi-1']);
      check('reaper removed over-age container', gone && rmCalls(sd).some((c) => c.argv.join(' ') === 'rm -f kachiwars-dedi-1'));
    }
    // --- reaper: exited container
    {
      r = await call(base, 'POST', '/v1/matches', { body: startBody('m6') });
      check('start m6 -> slot 1', r.status === 201 && r.json?.containerName === 'kachiwars-dedi-1', JSON.stringify(r));
      const st = readState(sd);
      st.containers['kachiwars-dedi-1'].state = 'exited';
      writeState(sd, st);
      const gone = await waitFor(() => !readState(sd).containers['kachiwars-dedi-1']);
      check('reaper removed exited container', gone);
    }

    // --- logs never contain secrets
    await sleep(100);
    check(
      'agent logs contain no secrets / roomPass',
      !A.out.text.includes(KW_AUTH_SECRET) && !A.out.text.includes(WEBHOOK_SECRET) && !A.out.text.includes(ROOM_PASS)
    );
    check('agent logs start/stop/reap lines', /start matchId=m1 container=kachiwars-dedi-1 slot=1/.test(A.out.text) && /stop matchId=m2/.test(A.out.text) && /reap matchId=m1/.test(A.out.text));

    // ------------------------------------------------------------------ PUBLISH_UDP agent
    {
      const sd2 = path.join(tmpRoot, 'b');
      fs.mkdirSync(sd2);
      const port2 = await freePort();
      const base2 = `http://127.0.0.1:${port2}`;
      const B = startAgent(
        { AGENT_PORT: String(port2), PUBLISH_UDP: '1', PUBLIC_UDP_HOST: 'game.example.com', GAME_PORT_BASE: '7800', SLOTS: '3' },
        sd2
      );
      agents.push(B);
      await waitFor(async () => {
        try {
          return (await fetch(base2 + '/healthz')).ok;
        } catch {
          return false;
        }
      });
      await call(base2, 'POST', '/v1/matches', { body: startBody('p1') });
      r = await call(base2, 'POST', '/v1/matches', { body: startBody('p2') });
      check(
        'PUBLISH_UDP=1 -> publicEndpoint host:base+N-1',
        r.status === 201 && r.json?.publicEndpoint === 'game.example.com:7801' && r.json.relayHost === 'kachiwars-dedi-2',
        JSON.stringify(r)
      );
      const run = runCalls(sd2)[1];
      check('PUBLISH_UDP=1 -> -p 7801:7777/udp', run && run.argv.join(' ').includes('-p 7801:7777/udp'));
      B.child.kill('SIGTERM');
      await B.exited;
    }

    // ------------------------------------------------------------------ refuses short secrets
    for (const [name, extra] of [
      ['short WEBHOOK_SECRET', { WEBHOOK_SECRET: TOO_SHORT }],
      ['short KW_AUTH_SECRET', { KW_AUTH_SECRET: TOO_SHORT }],
      ['missing AGENT_HOST', { AGENT_HOST: '' }],
    ]) {
      const sd3 = path.join(tmpRoot, `c-${name.replace(/\W+/g, '_')}`);
      fs.mkdirSync(sd3);
      const C = startAgent({ AGENT_PORT: String(await freePort()), ...extra }, sd3);
      agents.push(C);
      const code = await Promise.race([C.exited, sleep(3000).then(() => 'timeout')]);
      check(
        `agent refuses to start with ${name}`,
        typeof code === 'number' && code !== 0 && !C.out.text.includes(TOO_SHORT),
        `exit=${code}`
      );
    }

    A.child.kill('SIGTERM');
    await A.exited;
  } catch (e) {
    check('test harness', false, e.stack || String(e));
  } finally {
    for (const a of agents) if (a.child.exitCode === null) a.child.kill('SIGKILL');
    fs.rmSync(tmpRoot, { recursive: true, force: true });
  }

  console.log(`\nSUMMARY: ${passed} passed, ${failed} failed`);
  process.exit(failed ? 1 : 0);
}

main();
