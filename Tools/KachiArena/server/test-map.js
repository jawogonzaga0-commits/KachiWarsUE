// Map layout test (FoC-like zone remake, docs/CREEPS.md): every system's spot is inside the map, keeps clear of every other
// system, is fair for both teams, and reachable (the arena has no server-side walls; props avoid these spots via
// client/src/render/world/layout.js clear(), which this test also checks). Then a short sim: passive camps + teleport pads.
import assert from 'node:assert/strict';
import { CAMPS, CREEPS, ZONES, LEGENDS } from '@kachi/shared/src/creeps.js';
import { RUNE_SPOTS } from '@kachi/shared/src/runes.js';
import { SHOPS } from '@kachi/shared/src/shops.js';
import { GUARDIAN_SPOTS } from '@kachi/shared/src/guardians.js';
import { TELEPORTS, TP, enableTeleports } from '@kachi/shared/src/teleports.js';
enableTeleports();
import { BASES, BASE_RADIUS, MAP_SIZE } from '@kachi/shared/src/constants.js';
import { DUEL } from './src/sim/duel.js';
import { Game } from './src/sim/game.js';

const M = MAP_SIZE, d = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);
const spots = [
  ...CAMPS.map((c) => ({ sys: 'camp', id: c.id, x: c.x, z: c.z, r: c.spawns.length > 1 ? 3 : 2.5 })),
  ...Object.values(RUNE_SPOTS).flat().map((p) => ({ sys: 'rune', id: p.id, x: p.x, z: p.z, r: 1.6 })),
  ...LEGENDS.spots.map((p) => ({ sys: 'legend', id: p.id, x: p.x, z: p.z, r: 4 })),
  { sys: 'duel', id: 'duel', x: DUEL.arena.x, z: DUEL.arena.z, r: DUEL.arena.r + 3 },
  ...SHOPS.map((s) => ({ sys: 'shop', id: s.id, x: s.x, z: s.z, r: 1, base: !!s.team })),
  ...GUARDIAN_SPOTS.map((s) => ({ sys: 'guardian', id: s.id, x: s.x, z: s.z, r: 1.6, base: true })),
  ...TELEPORTS.map((p) => ({ sys: 'tp', id: p.id, x: p.x, z: p.z, r: TP.padR, base: p.kind === 'base' })),
];
const inBase = (p) => Object.values(BASES).some((b) => d(p, b) <= BASE_RADIUS + 2);
for (const p of spots) {
  assert.ok(p.x - p.r >= 0 && p.x + p.r <= M && p.z - p.r >= 0 && p.z + p.r <= M, 'inside map ' + p.id);
  if (p.base) assert.ok(inBase(p), 'base system inside its base ' + p.id); else assert.ok(!Object.values(BASES).some((b) => d(p, b) < BASE_RADIUS + 6 + p.r), 'field system clear of bases ' + p.id);
}
for (let i = 0; i < spots.length; i++) for (let j = i + 1; j < spots.length; j++) {
  const a = spots[i], b = spots[j];
  const gap = a.base && b.base ? 0.4 : 2; // base furniture sits close together (shop arc, pads, statue)
  assert.ok(d(a, b) >= a.r + b.r + gap, `overlap ${a.id} / ${b.id}: ${d(a, b).toFixed(1)} < ${(a.r + b.r + gap).toFixed(1)}`);
}
// fairness: every team-A thing has a team-B twin at the same distance from its own base
const dA = (p) => d(p, BASES.A), dB = (p) => d(p, BASES.B);
for (const p of TELEPORTS.filter((t) => t.team === 'A')) {
  const q = TELEPORTS.find((t) => t.id === p.id.replace(/^A/, 'B'));
  assert.ok(q && Math.abs(dA(p) - dB(q)) < 0.05 && Math.abs(Math.hypot(p.to.x - BASES.A.x, p.to.z - BASES.A.z) - Math.hypot(q.to.x - BASES.B.x, q.to.z - BASES.B.z)) < 0.05, 'tp fair ' + p.id);
}
for (const k of ['power', 'bounty']) assert.equal(RUNE_SPOTS[k].map(dA).sort().join(), RUNE_SPOTS[k].map(dB).sort().join(), 'runes fair ' + k);
assert.ok(Math.abs(dA(DUEL.arena) - dB(DUEL.arena)) < 0.05 && LEGENDS.spots.every((p) => Math.abs(dA(p) - dB(p)) < 0.05), 'duel/legends equidistant');
for (const c of CAMPS) assert.ok(ZONES[c.zone], 'zone ' + c.zone);
// FoC structure: EXP zones pay XP > gold, gold zones the reverse; final boss in the vault; centre levels up
assert.ok(ZONES['exp-w'].xpMul > 1 && ZONES['exp-w'].goldMul < 1 && ZONES['gold-s'].goldMul > 1 && ZONES.centre.levelUps.length === 3);
assert.equal(CAMPS.find((c) => c.id === 'boss').zone, 'vault');
const creeps = CAMPS.reduce((n, c) => n + c.spawns.length, 0);
assert.ok(creeps >= 60 && creeps <= 84, 'creep count ' + creeps);
// props: layout clear() keeps every spot open (client module is plain JS)
assert.equal(JSON.stringify((await import('../client/src/render/world/layout.js')).DUEL_ARENA), JSON.stringify(DUEL.arena), 'client duel arena matches server');
const L = await import('../client/src/render/world/layout.js').catch(() => null);
if (L) for (const p of spots.filter((s) => !s.base)) assert.ok(!L.clear(p.x, p.z, 0, -99), 'props clear of ' + p.id);
console.log(`map layout OK: ${CAMPS.length} camps / ${creeps} creeps, ${spots.length} spots, no overlaps, fair`);

// ---- sim: passive camps, teleport pads ----
{
  const g = new Game([{ id: 'p1', heroId: 'kachi-feudal', team: 'A' }, { id: 'p2', heroId: 'kachi-mage', team: 'B' }]);
  const u = g.unitOf('p1'), e = g.unitOf('p2'); e.x = 110; e.z = 110;
  const step = (n) => { for (let i = 0; i < n; i++) g.step(); };
  const c = CAMPS.find((k) => k.id === 't1-a1'), mates = [...g.units.values()].filter((m) => m.creep && m.camp === c);
  Object.assign(u, { x: c.x + 1.5, z: c.z }); u.moveTo = null; step(60);
  assert.ok(mates.every((m) => !m.attackTarget && m.hp === m.maxHp) && u.hp === u.maxHp, 'standing in a camp does not aggro it');
  g.units.get(mates[1].id); g.damage(u, mates[1], 1);
  step(2); assert.ok(mates.every((m) => m.attackTarget === u.id), 'hitting one creep aggroes the whole camp');
  for (const m of mates) Object.assign(m, { x: m.home.x, z: m.home.z, attackTarget: null, cswing: null, leashing: false });
  // teleport: stand on base pad -> centre spring; damage cancels; cooldown; return pad -> home
  const pad = TELEPORTS.find((p) => p.id === 'A-centre'), ret = TELEPORTS.find((p) => p.id === 'A-centre-ret');
  Object.assign(u, { x: pad.x, z: pad.z, hp: u.maxHp, state: 'idle', attackTarget: null }); u.order = null; u.moveTo = null; u.tpCdUntil = 0;
  step(Math.ceil(TP.channelS * 20) + 2);
  assert.ok(d(u, ret) < 0.5, 'base pad sends to the centre: ' + u.x + ',' + u.z);
  step(20); assert.ok(d(u, ret) < 0.5, 'no instant bounce back');
  u.x += 3; step(2); u.x -= 3; u.tpCdUntil = 0; step(10); g.damage(e, u, 5); step(Math.ceil(TP.channelS * 20) + 2);
  assert.ok(d(u, ret) < 0.5, 'damage cancels the channel');
  u.x += 3; step(2); u.x -= 3; step(Math.ceil(TP.channelS * 20) + 2);
  assert.ok(d(u, pad) < 0.5, 'return pad brings you home');
  Object.assign(u, { x: pad.x, z: pad.z }); u.tpLock = null; step(Math.ceil(TP.channelS * 20) + 2);
  assert.ok(d(u, pad) < 0.5, 'cooldown blocks a second jump');
  Object.assign(e, { x: TELEPORTS.find((p) => p.id === 'A-exp').x, z: TELEPORTS.find((p) => p.id === 'A-exp').z }); e.stun = 0; e.moveTo = null; e.state = 'idle';
  const ex = e.x; step(Math.ceil(TP.channelS * 20) + 2); assert.ok(e.x === ex || d(e, BASES.A) > 2, 'enemy cannot use your pads');
  console.log('passive camps + teleport pads OK');
}
// bots reach far camps through the pads
{
  const players = ['A', 'B'].flatMap((t) => [0, 1].map((i) => ({ id: t + i, heroId: 'kachi-feudal', team: t, bot: true })));
  const g = new Game(players); let jumps = 0;
  for (let i = 0; i < 20 * 600; i++) { g.step(); jumps += g.fx.filter((f) => f.kind === 'tp-in').length; g.fx.length = 0; }
  console.log('bot teleports in 10 min:', jumps);
}
