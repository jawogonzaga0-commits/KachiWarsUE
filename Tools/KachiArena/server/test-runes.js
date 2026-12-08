// Runes (docs/SPEC-ATTRIBUTES-SHOPS.md 3f6): timers, random spots, pickup roll, each buff, regen break, illusion damage rules, bounty gold.
import assert from 'node:assert';
import { Game } from './src/sim/game.js';
import { HERO_IDS } from '@kachi/shared/src/heroes.js';
import { RUNE_SPOTS, RUNE_POOL, RUNE_TYPES, RUNE_STATUS as RS, bountyReward } from '@kachi/shared/src/runes.js';
import { CAMPS } from '@kachi/shared/src/creeps.js';
import { SHOPS } from '@kachi/shared/src/shops.js';
import { applyRune, spawnRune } from './src/sim/runes.js';

const mk = (n = 2) => new Game(Array.from({ length: n }, (_, i) => ({ id: 'p' + i, name: 'p' + i, heroId: HERO_IDS[i % HERO_IDS.length], team: i % 2 ? 'B' : 'A' })), { mode: 'kills', killTarget: 999 });
const park = (g) => { for (const u of g.units.values()) if (!u.creep) Object.assign(u, { x: u.team === 'A' ? 6 : 114, z: u.team === 'A' ? 6 : 114, moveTo: null }); };
const run = (g, s) => { for (let i = 0; i < s * 20; i++) g.step(); };

// spots: symmetric sets, clear of camps / shops
for (const [k, set] of Object.entries(RUNE_SPOTS)) {
  assert.ok(set.length >= 4, k + ' spot set');
  for (const s of set) {
    assert.ok(set.some((o) => o.x === 120 - s.x && o.z === 120 - s.z), `${s.id} has a mirror`);
    assert.ok(CAMPS.every((c) => Math.hypot(c.x - s.x, c.z - s.z) >= 10), `${s.id} clear of camps`);
    assert.ok(SHOPS.every((c) => Math.hypot(c.x - s.x, c.z - s.z) >= 8), `${s.id} clear of shops`);
  }
}
// spawn timing: bounty at 0:00 then every 3:00; power at 2:00 then every 2:00; old rune despawns on the next spawn
{ const g = mk(); park(g); const seen = [];
  for (let i = 0; i < 20 * 361; i++) { g.step(); for (const f of g.snapshot().fx) if (f.kind === 'rune-spawn' || f.kind === 'rune-despawn') seen.push([f.kind, f.rk || f.type, Math.round(g.time)]); }
  const sp = (k) => seen.filter((e) => e[0] === 'rune-spawn' && e[1] === k).map((e) => e[2]);
  assert.deepEqual(sp('bounty'), [0, 180, 360]); assert.deepEqual(sp('power'), [120, 240, 360]);
  assert.equal(seen.filter((e) => e[0] === 'rune-despawn').length, 4, 'unclaimed runes despawn when the next spawns');
  assert.equal(g.runes.active.length, 2);
  const s = g.snapshot().runes; assert.ok(s.next.power > 0 && s.active.length === 2 && s.active.some((r) => r.type === 'mystery'));
}
// random spot from the set
{ const g = mk(); park(g); const hit = new Set();
  for (let i = 0; i < 80; i++) hit.add(spawnRune(g, 'power').spot);
  assert.equal(hit.size, RUNE_SPOTS.power.length, 'all power spots get used'); assert.ok([...hit].every((id) => RUNE_SPOTS.power.some((s) => s.id === id))); }
// pickup by walking over rolls a random effect from the pool
{ const g = mk(); park(g); const u = g.unitOf('p0'), got = new Set();
  for (let i = 0; i < 60; i++) { const r = spawnRune(g, 'power'); Object.assign(u, { x: r.x, z: r.z, ist: {}, invisUntil: 0 }); g.step(); const f = g.snapshot().fx.find((f) => f.kind === 'rune-pick'); assert.ok(f && RUNE_TYPES.includes(f.type)); got.add(f.type); for (const o of [...g.units.values()]) if (o.illusion) g.units.delete(o.id); }
  assert.ok(got.size >= 6, 'roll covers the pool: ' + [...got]); }
// each buff
{ const g = mk(); park(g); const u = g.unitOf('p0'), e = g.unitOf('p1'); run(g, 1);
  const sts = () => g.snapshot().units.find((x) => x.id === u.id).sts || [];
  // haste
  let x0 = u.x; u.moveTo = { x: 60, z: 6 }; u.state = 'move'; run(g, 1); const base = u.x - x0;
  applyRune(g, u, 'haste'); x0 = u.x; run(g, 1); assert.ok(u.x - x0 > base * 1.5, 'haste'); assert.ok(sts().includes(RS.haste));
  assert.ok(g.snapshot().units.find((x) => x.id === u.id).rn.haste > 0, 'buff timer in snapshot');
  // overclock: attack cooldown shorter
  Object.assign(u, { x: 60, z: 60, moveTo: null, state: 'idle' }); u.attackTimer = 0; g.startAttack(u, e, 99); const cd0 = u.attackTimer; u.swing = null;
  applyRune(g, u, 'overclock'); u.attackTimer = 0; g.startAttack(u, e, 99); u.swing = null; assert.ok(Math.abs(u.attackTimer - cd0 / 1.8) < 1e-6, 'overclock +80% attack speed');
  // double damage: basic attack adds base damage
  Object.assign(e, { x: 61, z: 60, hp: e.maxHp }); e.st.armor = 0; const dm = (fn) => { e.hp = e.maxHp; fn(); return e.maxHp - e.hp; };
  const d0 = dm(() => g.damage(u, e, 100)); applyRune(g, u, 'double'); const d1 = dm(() => g.damage(u, e, 100)); assert.ok(d1 > d0 * 1.4, 'double damage');
  // arcane: -30% mana + cooldown
  u.ist = {}; u.mp = u.maxMp; u.cds.Q = 0; const mp0 = u.mp; g.cmdCast(u.owner, 'Q', e.x, e.z); const c0 = u.cds.Q, used0 = mp0 - u.mp;
  run(g, 3); u.cds.Q = 0; u.mp = u.maxMp; applyRune(g, u, 'arcane'); g.cmdCast(u.owner, 'Q', e.x, e.z); assert.ok(Math.abs(u.cds.Q - c0 * 0.7) < 0.06 && Math.abs((u.maxMp - u.mp) - used0 * 0.7) < 1, 'arcane');
  // shield: absorb barrier, removed when the rune ends
  u.shield = 0; applyRune(g, u, 'shield'); assert.equal(Math.round(u.shield), Math.round(u.maxHp * RUNE_POOL.shield.absorbPct)); u.ist[RS.shield] = g.time; g.step(); assert.equal(u.shield, 0, 'rune shield expires');
  // invisibility: until attack
  applyRune(g, u, 'invis'); assert.ok(u.invisUntil > g.time + 40); g.damage(u, e, 1); g.step(); assert.ok(!(u.ist[RS.invis] > g.time), 'attack breaks rune invis');
  // regeneration heals, breaks on damage
  u.hp = u.maxHp * 0.3; applyRune(g, u, 'regen'); const h0 = u.hp; run(g, 1); assert.ok(u.hp > h0 + u.maxHp * 0.14, 'regen heals ~20%/s');
  g.damage(e, u, 10); const h1 = u.hp; run(g, 1); assert.ok(u.hp - h1 < u.maxHp * 0.05 && !(u.ist[RS.regen] > g.time), 'regen breaks on damage');
}
// illusions: 2 copies, 35% damage out, 300% damage in, die without bounty, expire
{ const g = mk(); park(g); const u = g.unitOf('p0'), e = g.unitOf('p1'); Object.assign(u, { x: 60, z: 30 }); Object.assign(e, { x: 62, z: 30 });
  applyRune(g, u, 'illusion'); const ils = [...g.units.values()].filter((o) => o.illusion); assert.equal(ils.length, 2);
  e.st.armor = 0; e.hp = e.maxHp; g.damageRaw(ils[0], e, 100, 'true'); assert.equal(Math.round(e.maxHp - e.hp), 35, 'illusion deals 35%');
  const il = ils[1]; il.hp = il.maxHp; g.damageRaw(e, il, 100, 'true'); assert.equal(Math.round(il.maxHp - il.hp), 300, 'illusion takes 300%');
  const g0 = e.gold, k0 = e.kills || 0; g.damageRaw(e, il, 1e6, 'true'); assert.ok(!g.units.has(il.id) && (e.kills || 0) === k0 && e.gold === g0, 'killing an illusion gives nothing');
  assert.ok(g.snapshot().units.some((x) => x.id === ils[0].id && x.ill), 'snapshot marks illusions');
  run(g, RUNE_POOL.illusion.dur + 1); assert.ok(![...g.units.values()].some((o) => o.illusion), 'illusions expire'); }
// bounty gold scales with match time; picker + a little to allies
{ assert.ok(bountyReward(900).gold > bountyReward(0).gold * 2);
  const g = new Game([{ id: 'a', name: 'a', heroId: HERO_IDS[0], team: 'A' }, { id: 'b', name: 'b', heroId: HERO_IDS[1], team: 'A' }], { mode: 'kills', killTarget: 999 });
  park(g); g.step(); g.time = 600; g.runes.next = { power: 1e9, bounty: 1e9 }; const r = spawnRune(g, 'bounty'), a = g.unitOf('a'), b = g.unitOf('b'), ga = a.gold, gb = b.gold, xa = a.xp;
  Object.assign(a, { x: r.x, z: r.z }); g.step(); const rw = bountyReward(600);
  assert.ok(a.gold - ga >= rw.gold && a.gold - ga < rw.gold + 5, 'bounty gold'); assert.ok(b.gold - gb >= rw.gold * 0.3 - 1 && b.gold - gb < rw.gold * 0.3 + 5, 'ally share'); assert.ok(a.xp - xa >= rw.xp, 'bounty xp'); }
console.log('runes OK');
