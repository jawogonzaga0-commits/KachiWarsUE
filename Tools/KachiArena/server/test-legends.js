// Legends of IT (docs/SPEC-ATTRIBUTES-SHOPS.md 3f10): rotation, spots, rewards + component, each boss mechanic, 3-move sequence.
import assert from 'node:assert';
import { Game } from './src/sim/game.js';
import { HERO_IDS } from '@kachi/shared/src/heroes.js';
import { CREEPS, LEGENDS, LEGEND_IDS, CAMPS } from '@kachi/shared/src/creeps.js';
import { ITEMS } from '@kachi/shared/src/items.js';
import { spawnLegend } from './src/sim/legends.js';

const mk = () => new Game([0, 1, 2, 3].map(i => ({ id: 'p' + i, name: 'p' + i, heroId: HERO_IDS[i], team: i % 2 ? 'B' : 'A' })), { mode: 'kills', killTarget: 999 });
const heroes = (g) => [...g.units.values()].filter(u => !u.creep);
const park = (g) => { for (const u of heroes(g)) Object.assign(u, { x: u.team === 'A' ? 6 : 114, z: u.team === 'A' ? 6 : 114, moveTo: null, attackTarget: null, bot: false }); };
const step = (g, s) => { const fx = []; for (let i = 0; i < Math.round(s * 20); i++) { g.step(); fx.push(...g.fx.splice(0)); } return fx; };
const near = (g, h, L, d = 2) => Object.assign(h, { x: L.x + d, z: L.z, moveTo: null });
const fight = (g, h, L) => { near(g, h, L); L.attackTarget = h.id; };
const fresh = (kind) => { const g = mk(); park(g); g.legends.nextAt = 1e9; const L = spawnLegend(g, kind, 0); return { g, L, h: heroes(g)[0], h2: heroes(g)[2] }; };

// data: 6 original legends, parody names only, one component + one fusion each
assert.equal(LEGEND_IDS.length, 6);
for (const k of LEGEND_IDS) {
  const c = Object.values(ITEMS).find(i => i.component && i.bossDrop.boss === CREEPS[k].name);
  assert.ok(c && c.bossDrop.chance === 1 && c.rarity === 'legendary', k + ' component');
  assert.ok(Object.values(ITEMS).some(i => i.parts?.includes(c.id)), k + ' fusion');
}
// spots: point mirrors on the anti-diagonal (equal distance to both bases), clear of camps
for (const s of LEGENDS.spots) {
  assert.equal(s.x + s.z, 120); assert.ok(LEGENDS.spots.some(o => o.x === 120 - s.x && o.z === 120 - s.z));
  assert.ok(CAMPS.every(c => Math.hypot(c.x - s.x, c.z - s.z) >= 8), s.id + ' clear of camps');
}
// rotation: nothing before 12:00, then exactly one; next one ~4 min after it falls; ignored legend leaves
{ const g = mk(); park(g);
  const fx = step(g, 719); assert.ok(!fx.some(f => f.kind === 'legend-spawn')); assert.ok(![...g.units.values()].some(u => u.legend));
  for (const h of heroes(g)) Object.assign(h, { hp: 1e9, maxHp: 1e9 }); park(g);
  const f2 = step(g, 2); const sp = f2.find(f => f.kind === 'legend-spawn'); assert.ok(sp, 'spawns at 12:00');
  assert.ok(f2.some(f => f.kind === 'announce' && f.legend && f.ping), 'global announce + minimap ping');
  assert.equal([...g.units.values()].filter(u => u.legend).length, 1);
  const L = g.units.get(sp.id); const killer = heroes(g)[0];
  const gold0 = heroes(g).map(h => h.gold), xp0 = heroes(g).map(h => h.xp);
  g.kill(killer, L); // first kind = GPU King (no fake death)
  heroes(g).forEach((h, i) => { if (h.team === killer.team) { assert.ok(h.gold >= gold0[i] + LEGENDS.teamReward.gold); assert.ok(h.xp > xp0[i]); } });
  assert.ok((g.ground || []).some(it => ITEMS[it.item]?.bossDrop?.boss === L.def.name), 'legendary component drops');
  step(g, LEGENDS.cleanupS + 1); assert.ok(!g.units.has(L.id), 'removed after the fight'); assert.equal(g.legends.cur, null);
  step(g, LEGENDS.everyS - 10); assert.ok(!g.legends.cur);
  const f3 = step(g, 12); const sp2 = f3.find(f => f.kind === 'legend-spawn'); assert.ok(sp2, 'next ~4 min later');
  assert.notEqual(sp2.heroId, sp.heroId); assert.notEqual(g.units.get(sp2.id).camp.x, L.camp.x, 'alternates spots');
  park(g); const f4 = step(g, LEGENDS.stayS + 1); assert.ok(f4.some(f => f.kind === 'legend-leave'), 'ignored legend leaves');
}
// GPU King: armour stacks when hit, decays; Founders Edition drones
{ const { g, L, h } = fresh('legend-leather-jacket-gpu-king'); h.hp = h.maxHp = 1e9;
  const a0 = L.st.armor;
  for (let i = 0; i < 6; i++) { g.damage(h, L, 50); step(g, 0.3); }
  assert.ok(L.armorStacks >= 5 && L.st.armor > a0 + 5, 'armour stacks');
  park(g); L.attackTarget = null; L.leashing = true; const s = L.armorStacks; step(g, 6); assert.ok(L.armorStacks < s, 'decays');
  fight(g, h, L); const fx = step(g, 8); assert.ok(fx.some(f => f.kind === 'legend-summon' && f.heroId === 'legend-founders-drone'), 'drones');
  assert.ok([...g.units.values()].filter(u => u.heroId === 'legend-founders-drone' && u.state !== 'dead').length <= L.legend.maxDrones);
  const ranged = fx.find(f => f.kind === 'atk' && f.id === L.id); assert.ok(ranged?.ranged, 'visible projectile (ranged atk)');
}
// 3-move sequence: idx 0,1,2 cycling, 3rd move hits harder + splash
{ const { g, L, h } = fresh('legend-steam-overlord'); h.hp = h.maxHp = 1e9; fight(g, h, L);
  const idx = step(g, 6).filter(f => f.kind === 'atk' && f.id === L.id).map(f => f.idx);
  assert.deepEqual(idx.slice(0, 4), [0, 1, 2, 0]);
}
// Turtleneck Visionary: fake death at 0 HP, invulnerable, then 'one more thing' revive in form 2; second death is real
{ const { g, L, h } = fresh('legend-turtleneck-visionary'); h.hp = h.maxHp = 1e9; fight(g, h, L);
  g.damageRaw(h, L, 1e7, 'true');
  assert.notEqual(L.state, 'dead'); assert.ok(L.fakeUntil > g.time);
  g.damageRaw(h, L, 1e7, 'true'); assert.notEqual(L.state, 'dead', 'invulnerable while faking');
  const fx = step(g, L.legend.fakeS + 0.2); assert.ok(fx.some(f => f.kind === 'legend-revive'));
  assert.equal(L.form, 2); assert.ok(L.hp > L.maxHp * 0.5);
  g.damageRaw(h, L, 1e7, 'true'); assert.equal(L.state, 'dead', 'revives only once');
}
// Steam Overlord: 'coming soon' shown but never cast; Summer Sale drains nearby gold into its bounty
{ const { g, L, h } = fresh('legend-steam-overlord'); h.hp = h.maxHp = 1e9; h.gold = 1000; fight(g, h, L);
  const fx = step(g, 20);
  assert.ok(fx.some(f => f.kind === 'legend-soon')); assert.ok(fx.some(f => f.kind === 'legend-sale'));
  assert.ok(h.gold < 1000 && L.saleBank > 0, 'gold drained');
}
// Window Emperor: pop-up minions; Update & Restart stuns after the 2 s bar; a stun interrupts it
{ const { g, L, h } = fresh('legend-window-emperor'); h.hp = h.maxHp = 1e9; fight(g, h, L); h.ccImmuneUntil = 0;
  let fx = step(g, 12);
  assert.ok(fx.some(f => f.kind === 'legend-summon' && f.heroId === 'legend-popup'));
  const ch = fx.find(f => f.kind === 'legend-channel'); assert.ok(ch && ch.dur === 2);
  assert.ok(fx.some(f => f.kind === 'legend-update') || L.chan, 'channel runs');
  if (L.chan) fx = step(g, 2.1);
  assert.ok(fx.some(f => f.kind === 'legend-update'));
}
{ const { g, L, h } = fresh('legend-window-emperor'); h.hp = h.maxHp = 1e9; fight(g, h, L); L.lt.update = 0; L.lt.popup = 99;
  step(g, 0.2); assert.ok(L.chan, 'channelling'); L.stun = 0.5; const fx = step(g, 0.1);
  assert.ok(fx.some(f => f.kind === 'legend-interrupt') && !L.chan, 'interrupted by stun');
  assert.ok(!(h.stun > 0), 'no stun landed');
}
// Rocket Baron: always airborne in snapshots; dive-bomb telegraph then hit; speech bubble every 8 s
{ const { g, L, h } = fresh('legend-rocket-baron'); h.hp = h.maxHp = 1e9; fight(g, h, L);
  const snap = g.snapshot().units.find(u => u.id === L.id); assert.ok(snap.lg.air > 0, 'hover height');
  const fx = step(g, 9);
  const dv = fx.find(f => f.kind === 'legend-dive'); assert.ok(dv && dv.ms > 0, 'dive telegraph');
  assert.ok(fx.some(f => f.kind === 'legend-dive-hit')); assert.ok(fx.some(f => f.kind === 'legend-bubble'));
  const hp0 = L.hp; g.damage(h, L, 100); assert.ok(L.hp < hp0, 'melee hits the hovering baron');
}
// Penguin Sage: forks into 2 weaker copies at 50%; feature window reflects damage
{ const { g, L, h } = fresh('legend-penguin-sage'); h.hp = h.maxHp = 1e9; fight(g, h, L);
  g.damageRaw(h, L, L.maxHp * 0.55, 'true'); const fx = step(g, 0.1);
  const fk = fx.find(f => f.kind === 'legend-fork'); assert.ok(fk && fk.ids.length === 2);
  for (const id of fk.ids) { const c = g.units.get(id); assert.ok(c.maxHp < L.maxHp && c.baseDmg < L.baseDmg, 'weaker copies'); }
  L.featureUntil = g.time + 3; const hh = h.hp; g.damageRaw(h, L, 1000, 'true'); assert.ok(h.hp < hh, 'reflect');
  g.kill(h, L); for (const id of fk.ids) g.kill(h, g.units.get(id));
  assert.equal((g.ground || []).filter(it => it.item === 'penguin-kernel').length, 1, 'one component (main only)');
}
console.log('legends OK');
