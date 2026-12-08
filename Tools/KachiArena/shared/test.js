import assert from 'node:assert/strict';
import * as C from './src/constants.js';
import * as P from './src/protocol.js';
import { HEROES, HERO_IDS, ABILITY_KINDS, statsAtLevel, abilityDmg } from './src/heroes.js';
import * as M from './src/math.js';
import * as X from './src/xp.js';

assert.equal(C.TICK_RATE, 20);
assert.equal(C.MAP_SIZE, 120);
assert.deepEqual(HERO_IDS.slice(0, 6), ['kachi-feudal', 'kachi-mage', 'kachi-engineer', 'kachi-ranger', 'kachi-brawler', 'kachi-shadow']);
assert.equal(HERO_IDS.length, 16);
assert.deepEqual(['str', 'agi', 'int'].map(p => HERO_IDS.filter(id => HEROES[id].primary === p).length), [5, 6, 5]);
for (const h of Object.values(HEROES)) {
  assert.equal(h.model, h.id + '.glb');
  assert.ok(/^#[0-9a-f]{6}$/i.test(h.color) && !/^#(ff[cd]|ffff00|ffd)/i.test(h.color), h.id + ' color');
  for (const k of ['hp', 'mp', 'attackDmg', 'armor']) assert.equal(typeof h.growth[k], 'number', h.id + ' growth ' + k);
  const s1 = statsAtLevel(h.id, 1);
  assert.ok(s1.hp >= 450 && s1.hp <= 1100, h.id + ' hp balance');
  for (const k of ['hp', 'magicResist', 'speed', 'attackRange', 'attackDmg', 'attackCd', 'str', 'agi', 'int']) assert.ok(s1[k] > 0, h.id + k);
  assert.ok(['str', 'agi', 'int'].includes(h.primary), h.id + ' primary');
  assert.ok(h.passive?.name && (h.forms || (h.awaken?.duration >= 20 && h.awaken.duration <= 30)), h.id + ' passive/awaken');
  assert.ok(h.super?.name && h.attackTiming && h.castTime !== 0, h.id + ' super/timing');
  for (const slot of ['Q', 'W', 'E', 'R']) {
    const a = h.abilities[slot];
    assert.ok(a, h.id + slot);
    assert.ok(ABILITY_KINDS.includes(a.kind), a.kind);
    for (const k of ['mp', 'cd', 'range', 'radius', 'dmg']) assert.equal(typeof a[k], 'number', h.id + slot + k);
  }
}
assert.ok(statsAtLevel('kachi-mage', 5).hp > HEROES['kachi-mage'].stats.hp);
assert.equal(abilityDmg(HEROES['kachi-mage'].abilities.Q, 1), 99.8); // 105 x TUNE_NEW mage dmg 0.95

assert.equal(P.encode({ t: 'stop' }), '{"t":"stop"}');
assert.equal(P.decode('bad'), null);
assert.ok(P.validateClientMsg({ t: 'cast', slot: 'Q', x: 1, z: 2 }));
assert.ok(P.validateClientMsg({ t: 'useItem', slot: 0, x: 1, z: 2, targetId: 'u3' }));
assert.ok(!P.validateClientMsg({ t: 'useItem', slot: 6, x: 1, z: 2 }));
assert.ok(P.validateClientMsg({ t: 'attack', targetId: 'c1' }) && P.validateClientMsg({ t: 'attackMove', x: 3, z: 4 }) && P.validateClientMsg({ t: 'hold' }));
assert.ok(!P.validateClientMsg({ t: 'cast', slot: 'X', x: 1, z: 2 }));
assert.ok(P.validateClientMsg({ t: 'chat', text: '-r' }) && P.validateClientMsg({ t: 'chat', text: 'gg', team: true }));
assert.ok(!P.validateClientMsg({ t: 'chat', text: '' }) && !P.validateClientMsg({ t: 'chat', text: 'x'.repeat(141) }));
assert.ok(P.validateClientMsg({ t: 'setSettings', settings: { mode: 'score', killTarget: 50, duels: true, pick: 'random', noCd: true, rpg: false } }));
assert.ok(!P.validateClientMsg({ t: 'setSettings', settings: { killTarget: 7 } }) && !P.validateClientMsg({ t: 'setSettings', settings: { mode: 'x' } }));
assert.ok(!P.validateClientMsg({ t: 'pickTeam', team: 'C' }));
assert.ok(!P.validateClientMsg({ t: 'nope' }));
assert.ok(P.validateClientMsg({ t: 'sell', slot: 2 }) && P.validateClientMsg({ t: 'dropItem', slot: 0 }) && P.validateClientMsg({ t: 'pickup', gid: 3 }) && P.validateClientMsg({ t: 'buyback' }) && P.validateClientMsg({ t: 'buy', itemId: 'rtx-gpu', shopId: 'A-parts' }));
assert.ok(!P.validateClientMsg({ t: 'sell', slot: 6 }) && !P.validateClientMsg({ t: 'pickup', gid: 'x' }));

assert.equal(M.dist({ x: 0, z: 0 }, { x: 3, z: 4 }), 5);
assert.equal(M.clamp(5, 0, 3), 3);
assert.ok(M.segmentCircleHit({ x: 0, z: 0 }, { x: 10, z: 0 }, { x: 5, z: 0.5 }, 1));
assert.ok(!M.segmentCircleHit({ x: 0, z: 0 }, { x: 10, z: 0 }, { x: 5, z: 3 }, 1));
assert.deepEqual(M.moveToward({ x: 0, z: 0 }, { x: 10, z: 0 }, 2), { x: 2, z: 0 });

assert.equal(X.levelForXp(0), 1);
assert.equal(X.levelForXp(X.XP_TABLE[18]), 18);
assert.equal(X.levelForXp(1e9), 18);
for (let l = 2; l <= 18; l++) assert.ok(X.XP_TABLE[l] > X.XP_TABLE[l - 1]);
assert.ok(X.xpForKill(5) > X.xpForKill(1));
assert.equal(X.XP_TABLE[6], 1000); assert.equal(X.XP_TABLE[18], 8500); // Dota 1 table x0.5
console.log('shared OK');
const B = await import('./src/brand.js');
const CR = await import('./src/creeps.js');
const IT = await import('./src/items.js');
assert.equal(B.GAME_NAME, 'PC WORTH: KACHI ARENA');
assert.ok(!Object.values(B.COLORS).some((c) => /^#?(ff[cd]|ffff00|ffd)/i.test(c)));
assert.ok(CR.CAMPS.length >= 15);
for (const c of CR.CAMPS) {
  assert.ok(c.x >= 0 && c.x <= 120 && c.z >= 0 && c.z <= 120);
  const lim = c.tier === 1 ? 15 : 25;
  assert.ok(M.dist(c, C.BASES.A) > lim && M.dist(c, C.BASES.B) > lim, c.id);
  if (c.x + c.z !== 120) assert.ok(CR.CAMPS.some((o) => o.x === 120 - c.x && o.z === 120 - c.z && o.spawns.join() === c.spawns.join()), 'mirror ' + c.id);
  if (c.tier === 5) assert.equal(c.x + c.z, 120, c.id);
  for (const s of c.spawns) assert.ok(CR.CREEPS[s], s);
}
assert.deepEqual(CR.CAMPS.find((c) => c.id === 'boss').spawns, ['blue-screen-titan']);
for (const e of CR.EVOLVE_CHAIN) assert.ok(CR.CREEPS[e].evolving, e);
for (const k of CR.CREEP_IDS) for (const f of ['hp', 'dmg', 'xp', 'gold', 'respawnS']) assert.ok(CR.CREEPS[k][f] > 0);
assert.equal(IT.PART_IDS.length, 19);
assert.equal(IT.CONSUMABLE_IDS.length, 11);
for (const c of IT.CONSUMABLE_IDS) assert.ok(IT.ITEMS[c].active && IT.ITEMS[c].consumable.charges > 0, c);
assert.equal(IT.ITEM_IDS.filter((i) => IT.ITEMS[i].parts && !IT.ITEMS[i].secret).length, 42); // +6 Legends of IT fusions
assert.equal(IT.EXCLUSIVE_IDS.length, 6);
for (const h of HERO_IDS.slice(0, 6)) assert.equal(IT.EXCLUSIVE_IDS.filter((i) => IT.ITEMS[i].heroOnly === h).length, 1, h);
for (const i of Object.values(IT.ITEMS)) for (const p of i.parts || []) assert.ok(IT.ITEMS[p], i.id + ' part ' + p);
assert.equal(IT.quote('overclocked-rig', [], 'kachi-mage').cost, 900 + 500 + 300 + IT.BUY_FINISHED_TAX);
assert.equal(IT.quote('overclocked-rig', ['rtx-gpu', 'recipe-overclocked-rig'], 'kachi-mage').cost, 500); // owned scroll is used
assert.equal(IT.quote('overclocked-rig', ['rtx-gpu'], 'kachi-mage').cost, 800);
assert.ok(IT.quote('feudal-katana-case', [], 'kachi-mage').error);
for (const i of Object.values(IT.ITEMS)) assert.ok(i.cost > 0 && (Object.keys(i.bonus).length || i.consumable || i.recipeFor), i.id);
// items v3: every non-consumable grants attributes or stats; tiers priced by level; procs; recipes; rare + legendary; shops
for (const i of Object.values(IT.ITEMS)) if (!i.consumable && !i.recipeFor) assert.ok(Object.keys(i.bonus).length > 0 && i.fit, i.id + ' v3 stats');
const avg = (t) => { const v = IT.ITEM_IDS.filter((x) => IT.ITEMS[x].tier === t && !IT.ITEMS[x].secret).map((x) => IT.ITEMS[x].cost); return v.reduce((a, b) => a + b, 0) / v.length; };
assert.ok(avg(1) < avg(2) && avg(2) < avg(3) && avg(3) < avg(4), 'cost rises by tier');
for (const k of ['bash', 'maim', 'cleave', 'chain', 'lifesteal', 'critChance', 'manaBurnOnHit', 'evasion', 'spellShield']) assert.ok(Object.values(IT.ITEMS).some((i) => i.bonus[k]), 'proc ' + k);
assert.equal(IT.ITEMS['recipe-surge-hammer'].cost, 350);
assert.deepEqual(IT.missingLeaves('surge-hammer', ['rtx-gpu']), ['tower-frame', 'recipe-surge-hammer']);
assert.ok(!IT.directBuy('ray-traced-reaper', []) && IT.directBuy('ddos-hammer', []) && !IT.directBuy('cable-cleaver', []), 'direct buy rule');
assert.equal(IT.LEGENDARY_IDS.length, 2); assert.equal(IT.sellValue('quantum-core-blade', 0, 0), 0);
assert.equal(IT.sellValue('rtx-gpu', 0, 5), 900); assert.equal(IT.sellValue('rtx-gpu', 0, 60), 450); assert.equal(IT.sellValue('recipe-surge-hammer', 0, 60), 350);
const SH = await import('./src/shops.js');
for (const sh of SH.SHOPS) for (const id of SH.stockOf(sh.kind)) assert.ok(IT.ITEMS[id], sh.id + ' stocks ' + id);
for (const t of ['A', 'B']) for (const k of ['consumables', 'parts', 'recipes', 'tier3', 'tier4']) { const sh = SH.SHOPS.find((s) => s.team === t && s.kind === k); assert.ok(sh && M.dist(sh, C.BASES[t]) <= C.BASE_RADIUS, t + k); }
const out = SH.SHOPS.find((s) => s.kind === 'outside'); assert.ok(out && !out.team && Math.abs(M.dist(out, C.BASES.A) - M.dist(out, C.BASES.B)) < 0.01, 'neutral outside shop, equidistant');
for (const r of IT.RARE_IDS) assert.ok(SH.stockOf('outside').includes(r) && !SH.stockOf('parts').includes(r), r);
assert.ok(SH.shopFor({ x: C.BASES.A.x, z: C.BASES.A.z, team: 'A' }, 'rtx-gpu') && !SH.shopFor({ x: 60, z: 30, team: 'A' }, 'rtx-gpu'), 'proximity');
assert.ok(!SH.shopFor({ x: C.BASES.B.x, z: C.BASES.B.z, team: 'A' }, 'rtx-gpu'), 'no buying in enemy base');
console.log('brand/creeps/items OK');
assert.ok(P.validateClientMsg({ t: 'levelSkill', slot: 'STATS' }) && !P.validateClientMsg({ t: 'levelSkill', slot: 'F' }));
{ const Hx = await import('./src/heroes.js');
  assert.ok(Math.abs(Hx.mitigate(100, 'physical', { armor: 5 }) - 100 * (1 - 0.3 / 1.3)) < 1e-9, 'WC3 armor');
  assert.ok(Hx.mitigate(100, 'physical', { armor: -5 }) > 100 && Hx.mitigate(100, 'magic', { armor: -5, magicResist: 0.2 }) === 80, 'negative armor amplifies; magic separate');
  assert.ok(IT.ITEMS['sentry-scanner'] && IT.ITEMS['debug-dust'] && IT.ITEMS['safe-mode-boot'] && IT.ITEMS['packet-sniffer'].bonus.trueSight, 'detection / invuln items'); }
console.log('armor/detection OK');
assert.equal(IT.COMPONENT_IDS.length, 18); // +6 Legends of IT components
for (const c of IT.COMPONENT_IDS) { assert.ok(IT.ITEMS[c].bossDrop.boss && ['rare', 'epic', 'legendary'].includes(IT.ITEMS[c].rarity), c); assert.ok(IT.quote(c, [], 'kachi-mage').error, c + ' not buyable'); assert.ok(Object.values(IT.ITEMS).some((i) => i.parts?.includes(c)), c + ' used in a recipe'); }
const CRm = await import('./src/creeps.js'); for (const c of IT.COMPONENT_IDS) assert.ok(Object.values(CRm.CREEPS).some((k) => k.name === IT.ITEMS[c].bossDrop.boss), c + ' boss exists');
assert.equal(IT.sellValue('bios-fragment', 0, 99), 250); assert.ok(!IT.directBuy('bios-codex', []) && IT.missingLeaves('bios-codex', []).includes('bios-fragment'));
console.log('boss components OK');
// runes (3f6)
{ const R = await import('./src/runes.js');
  assert.equal(R.nextRuneAt('power', 0), 120); assert.equal(R.nextRuneAt('power', 120), 240); assert.equal(R.nextRuneAt('bounty', 0), 180);
  assert.equal(R.RUNE_TYPES.length, 8);
  for (const d of Object.values(R.RUNE_POOL)) assert.ok(d.dur >= 30 && d.dur <= 45 && !/^#(ff[cd]|ffff00|ffd)/i.test(d.color));
  assert.ok(R.bountyReward(600).gold > R.bountyReward(0).gold); }
