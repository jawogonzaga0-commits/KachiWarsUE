// Mechanics tests for the 10 new heroes (server/src/sim/newheroes.js).
import assert from 'node:assert/strict';
import { Game } from './src/sim/game.js';
import { HERO_IDS } from './src/shared.js';

function duel(a, b, extra = []) {
  const ps = [{ id: 'p1', heroId: a, team: 'A' }, { id: 'p2', heroId: b, team: 'B' }, ...extra];
  const g = new Game(ps, { noCd: true });
  for (const u of g.units.values()) if (u.creep || u.guardian) g.units.delete(u.id);
  const [u, e] = [g.unitOf('p1'), g.unitOf('p2')];
  for (const x of [u, e, ...extra.map(p => g.unitOf(p.id))]) { x.xp = 1e7; x.lvl = 18; x.ranks = { Q: 4, W: 4, E: 4, R: 3, STATS: 0 }; x.skillPts = 0; g.recalc(x); x.hp = x.maxHp; x.mp = x.maxMp = 9999; x.x = 60; x.z = 60; }
  e.x = 63; u.rot = Math.PI / 2;
  return { g, u, e, run: (s) => { for (let i = 0; i < s * 20; i++) g.step(); } };
}
const cast = (g, u, s, x, z, id) => g.cmdCast(u.owner, s, x, z, id);

// every hero: each slot casts without throwing, sim stays finite
for (const h of HERO_IDS) {
  const { g, u, e, run } = duel(h, 'kachi-brawler');
  for (const s of ['Q', 'W', 'E', 'R', 'F', 'D']) { const tgt = ['W', 'E'].includes(s) && /cloud|firewall|sysadmin|clipboard|dronemaster/.test(h) ? u : e; cast(g, u, s, tgt.x, tgt.z, tgt.id); run(1.2); }
  run(3);
  assert.ok(Number.isFinite(u.x) && Number.isFinite(e.hp), h);
}
console.log('all 16 cast OK');

{ const { g, u, e, run } = duel('kachi-kitsune', 'kachi-brawler'); // formswap
  assert.equal(cast(g, u, 'D'), null); assert.equal(u.form, 'alt'); assert.ok(u.st.attackRange < 3, 'fox is melee');
  cast(g, u, 'Q', e.x, e.z, e.id); run(1); assert.ok(e.hp < e.maxHp, 'pounce hits');
  g.settings.noCd = false; u.swapReadyAt = 0; cast(g, u, 'D'); assert.equal(u.form, 'base'); assert.equal(cast(g, u, 'D'), 'on cooldown'); }
{ const { g, u, e, run } = duel('kachi-sysadmin', 'kachi-brawler'); // bluescreen
  cast(g, u, 'F', e.x, e.z); run(1.2); assert.ok(e.silenceUntil > g.time && e.nhGlitchUntil > g.time, 'silenced + glitch'); const hp = e.hp; run(2.5); assert.ok(e.hp < hp - 150, 'reboot burst'); }
{ const ally = { id: 'p3', heroId: 'kachi-mage', team: 'A' };
  const { g, u, e, run } = duel('kachi-cloud', 'kachi-brawler', [ally]); const m = g.unitOf('p3'); m.x = 61; // cloudsync
  cast(g, u, 'F'); run(1); assert.ok(u.nhLink && m.nhLink === u.nhLink, 'linked');
  const a0 = u.hp, b0 = m.hp; g.damageRaw(e, m, 200, 'true'); assert.ok(Math.abs((a0 - u.hp) - (b0 - m.hp)) < 1 && a0 - u.hp > 50, 'shared'); }
{ const { g, u, e, run } = duel('kachi-overclocker', 'kachi-brawler'); // heat + gamble
  for (let i = 0; i < 5; i++) g.landBasic(u, e, { mult: 1, final: false, ch: {} }); assert.equal(u.nhHeat, 40); const ias = u.st.ias;
  cast(g, u, 'F'); run(1); assert.ok(u.st.ias > ias + 0.5 && u.nhGamble, 'gamble ias'); run(1); const hp = e.hp; cast(g, u, 'F'); assert.ok(!u.nhGamble && e.hp < hp, 'vent recast');
  cast(g, u, 'W'); run(0.5); assert.equal(u.nhHeat, 0, 'vent W resets heat'); }
{ const { g, u, e, run } = duel('kachi-firewall', 'kachi-brawler'); // wall
  e.x = 66; cast(g, u, 'F', 70, 60); run(1); assert.ok(g.nhWalls?.length === 1); e.x = 64.5; e.z = 60; run(1.2); assert.ok(e.slowT > 0 && e.hp < e.maxHp, 'wall burns+slows');
  cast(g, u, 'R'); run(1.5); assert.ok(e.tauntUntil > 0 && e.attackTarget === u.id, 'taunt'); }
{ const { g, u, e, run } = duel('kachi-clipboard', 'kachi-brawler'); // copyult
  assert.equal(cast(g, u, 'F'), 'nothing to copy');
  cast(g, e, 'R', u.x, u.z); run(1); assert.equal(cast(g, u, 'F'), null); run(1); assert.ok(u.nhCopy, 'copied');
  const hp = e.hp; cast(g, u, 'F', e.x, e.z, e.id); run(3); assert.ok(!u.nhCopy && e.hp < hp, 'pasted'); }
{ const { g, u, e, run } = duel('kachi-rewind', 'kachi-brawler'); // rewind + save state
  cast(g, u, 'F'); run(1); const sx = u.x; u.x = 80; u.hp = 50; run(4); assert.ok(Math.abs(u.x - sx) < 0.5 && u.hp > 50, 'rewound to mark');
  cast(g, u, 'W'); run(0.5); u.x = 70; assert.equal(cast(g, u, 'W'), null); assert.ok(Math.abs(u.x - sx) < 0.5, 'snap back'); }
{ const { g, u, e, run } = duel('kachi-dronemaster', 'kachi-brawler'); // botnet + summon + passive drones
  e.hp = 99999; e.maxHp = 99999; cast(g, u, 'F'); run(2); assert.ok(e.hp < 99999 - 300, 'botnet dives');
  cast(g, u, 'W', 70, 60); run(1); assert.ok(g.wards.some(w => w.team === 'A'), 'recon ward');
  const h0 = e.hp; g.landBasic(u, e, { mult: 1, final: false, ch: {} }); assert.ok(h0 - e.hp > u.st.attackDmg * 0.3, 'wingmates'); }
{ const { g, u, e, run } = duel('kachi-defrag', 'kachi-brawler'); // defrag grid slam + stacks
  e.x = 66; cast(g, u, 'F', 62, 60); run(1.2); assert.ok(e.x < 65.5, 'pulled'); run(1.2); assert.ok(e.hp < e.maxHp - 150, 'slam');
  g.landBasic(u, e, { mult: 1, final: false, ch: {} }); assert.ok(e.nhFrag[u.id].n >= 1, 'fragmented'); }
{ const { g, u, e, run } = duel('kachi-kitsune', 'kachi-brawler'); // clones
  cast(g, u, 'F'); run(1); assert.ok([...g.units.values()].some(c => c.nhClone && c.master === u.id && c.form === 'alt'), 'clone in other form'); run(7); assert.ok(![...g.units.values()].some(c => c.nhClone), 'clone expires'); }
{ const { g, u, run } = duel('kachi-rgb', 'kachi-brawler'); // rgbphase
  cast(g, u, 'F'); run(0.8); assert.equal(u.nhPhase.cur, 0); run(1.5); assert.equal(u.nhPhase.cur, 1); const ar = u.st.armor; assert.equal(cast(g, u, 'F'), null); run(3); assert.equal(u.nhPhase.cur, 1); assert.ok(u.st.armor === ar, 'locked blue'); }
{ const { g, u, e, run } = duel('kachi-cloud', 'kachi-brawler'); // tether
  cast(g, u, 'Q', e.x, e.z, e.id); run(2); assert.ok(e.hp < e.maxHp && e.slowT > 0, 'tether drains'); }
{ const { g, u, e, run } = duel('kachi-firewall', 'kachi-brawler'); // cone + front block
  cast(g, u, 'E', e.x, e.z); run(1); assert.ok(e.hp < e.maxHp && e.slowT > 0, 'cone');
  u.rot = Math.PI / 2; const a = g.unitOf('p1'); const front = (() => { const h = a.hp; g.damage(e, a, 100); return h - a.hp; })(); u.rot = -Math.PI / 2; const back = (() => { const h = a.hp; g.damage(e, a, 100); return h - a.hp; })(); assert.ok(front < back, 'packet filter'); }
{ const { g, u, e, run } = duel('kachi-sysadmin', 'kachi-brawler'); // android twist
  u.lvl = 18; cast(g, u, 'D'); run(1.5); for (let i = 0; i < 4; i++) g.landBasic(u, e, { mult: 1, final: false, ch: {} }); assert.ok(e.silenceUntil > g.time, 'silenceHit twist'); }
console.log('new hero mechanics OK');
