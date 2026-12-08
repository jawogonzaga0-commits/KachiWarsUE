// Guardian Statue siege balance (owner 5 Dec): own statue untouchable; enemy statue killable only by an end-game team or a Siege Breaker.
import assert from 'node:assert';
import { Game } from './src/sim/game.js';
import { handleOrder } from './src/sim/actives.js';
import { HERO_IDS } from '@kachi/shared/src/heroes.js';
import { TIER_IDS, ITEMS } from '@kachi/shared/src/items.js';
const tier4 = TIER_IDS(4), tier2 = TIER_IDS(2);
const BREAKER = ['zero-day-reaper', 'dragon-heart-psu', 'hydra-firewall', 'quantum-core-blade', 'titan-mainframe', 'ray-traced-reaper'];
function siege(n, lvl, items, secs = 300) {
  const ps = Array.from({ length: n }, (_, i) => ({ id: 'p' + i, name: 'p' + i, heroId: HERO_IDS[i % HERO_IDS.length], team: 'A' }));
  const g = new Game(ps, { mode: 'kills', killTarget: 999 });
  const st = g.units.get('gB0'), own = g.units.get('gA0');
  for (const p of ps) { const u = g.unitOf(p.id); while (u.lvl < lvl) g.giveXp(u, 1e5); u.items = items(p, +p.id.slice(1)); g.recalc(u); u.hp = u.maxHp; }
  const steps = secs * 20;
  for (const p of ps) Object.assign(g.unitOf(p.id), { x: st.x - 12, z: st.z - 12 }); // start just outside its range
  for (let i = 0; i < steps && st.state !== 'dead'; i++) {
    if (i % 20 === 0) for (const p of ps) { const u = g.unitOf(p.id); if (u.state !== 'dead') handleOrder(g, p.id, { t: 'attack', targetId: 'gB0' }); }
    g.step();
  }
  return { t: Math.round(g.time), dead: st.state === 'dead', hpPct: Math.round(100 * st.hp / st.maxHp), own: own.hp === own.maxHp, gold: g.unitOf('p0').gold };
}
// own team cannot target / damage its own statue
{ const g = new Game([{ id: 'a', name: 'a', heroId: HERO_IDS[0], team: 'A' }], { mode: 'kills', killTarget: 30 });
  assert.ok(handleOrder(g, 'a', { t: 'attack', targetId: 'gA0' }), 'own statue rejects attack orders');
  const s = g.units.get('gA0'), hp = s.hp; g.damage(g.unitOf('a'), s, 5000); g.damageRaw(g.unitOf('a'), s, 5000); assert.equal(s.hp, hp, 'own statue takes no damage'); }
const rnd = (seed) => { let s = seed; return () => (s = (s * 16807) % 2147483647) / 2147483647; };
const r1 = siege(5, 10, () => tier2.slice(0, 6), 240); console.log('5x lv10 tier-2', r1); assert.ok(!r1.dead, 'fresh mid-game team must fail');
const r2 = siege(5, 18, (p, i) => tier4.slice(i % 4, i % 4 + 6).concat(tier4).slice(0, 6), 300); console.log('5x lv18 tier-4', r2); assert.ok(r2.dead, 'end-game team must win');
const r3 = siege(1, 18, () => BREAKER, 600); console.log('1x lv18 Siege Breaker', r3); assert.ok(r3.dead, 'Siege Breaker must win (slowly)');
const R = rnd(7), all = Object.keys(ITEMS).filter((k) => !ITEMS[k].consumable && !ITEMS[k].recipeFor);
const r4 = siege(1, 18, () => Array.from({ length: 6 }, () => all[(R() * all.length) | 0]), 600); console.log('1x lv18 random items', r4); assert.ok(!r4.dead, 'random build must fail');
assert.ok(r2.gold > 1500, 'statue reward paid');
console.log('guardian siege OK');
// 360 deg coverage: an enemy hitting the statue from behind (corner side) or a side is shot back first, even with another enemy closer
for (const [dx, dz, side] of [[1.8, 1.8, 'behind'], [2.5, -1, 'side'], [-2, -2, 'front']]) {
  const g = new Game([{ id: 'a', name: 'a', heroId: HERO_IDS[3], team: 'A' }, { id: 'b', name: 'b', heroId: HERO_IDS[0], team: 'A' }], { mode: 'kills', killTarget: 999 });
  const st = g.units.get('gB0'), a = g.unitOf('a'), b = g.unitOf('b');
  Object.assign(a, { x: st.x + dx * 3, z: st.z + dz * 3 }); Object.assign(b, { x: st.x - 1.5, z: st.z + 1.5 }); b.moveTo = null; b.stun = 1e9; // b: closer, idle enemy
  a.items = ['zero-day-reaper']; g.recalc(a); const hp0 = a.hp;
  for (let i = 0; i < 80; i++) { if (i % 10 === 0) handleOrder(g, 'a', { t: 'attack', targetId: 'gB0' }); g.step(); if (st.attackTarget === a.id) a.wasTargeted = true; if (st.attackTarget === b.id && a.state !== 'dead' && (st.hitBy?.[a.id] ?? -9) > g.time - 1) a.bFirst = true; }
  if (!a.wasTargeted || a.bFirst) console.log(side, st.x, st.z, a.x, a.z, a.state, a.attackTarget, st.attackTarget, a.hp, b.x, b.z);
  assert.ok(a.wasTargeted && !a.bFirst, `statue targets the attacker from ${side} first`); assert.ok(a.hp < hp0, `attacker from ${side} gets shot`);
}
console.log('guardian 360 OK');
