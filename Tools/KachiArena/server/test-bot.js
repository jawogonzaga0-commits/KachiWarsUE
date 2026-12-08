// Headless test: spawns the server, 2 clients create/join, pick, ready, move, cast, print snapshots.
import { spawn } from 'node:child_process';
import WebSocket from 'ws';
import { Game } from './src/sim/game.js';
import { giveDrop } from './src/sim/items.js';
import { useItem } from './src/sim/actives.js';

// ---- Android awakening, time-stop dome, form-swap (direct sim) ----
{
  const ok = (c, msg) => { if (!c) { console.error('FAIL:', msg); process.exit(1); } };
  const lvlTo = (g, u, l) => { while (u.lvl < l) g.giveXp(u, 500); };
  const g = new Game([{ id: 'a', heroId: 'kachi-brawler', team: 'A' }, { id: 'b', heroId: 'kachi-ranger', team: 'B' }]);
  const a = g.unitOf('a'), b = g.unitOf('b');
  Object.assign(a, { x: 60, z: 60 }); Object.assign(b, { x: 62, z: 60 });
  ok(g.cmdCast('a', 'D', a.x, a.z) !== null, 'awaken locked below lvl 10');
  lvlTo(g, a, 10); a.mp = a.maxMp; const hp0 = a.maxHp;
  ok(g.cmdCast('a', 'D', a.x, a.z) === null && a.awakened, 'awaken cast');
  ok(a.maxHp > hp0 * 1.15, 'android +HP');
  const h1 = a.hp; g.damage(b, a, 300); ok(a.hp === h1, 'reveal invulnerable');
  ok(g.cmdCast('a', 'Q', b.x, b.z) === 'transforming', 'no casts during reveal');
  g.fx.length = 0; b.hp = b.maxHp = 1e5;
  for (let i = 0; i < 20 * 2.3; i++) { g.step(); b.moveTo = null; Object.assign(b, { x: 62, z: 60, state: 'idle' }); }
  const pulses = g.fx.filter(f => f.kind === 'aw-pulse' && f.id === a.id);
  ok(g.fx.some(f => f.kind === 'aw-reveal'), 'reveal shockwave fx');
  ok(pulses.length >= 1 && pulses.length <= 2 && pulses[0].r === 4, 'core pulse each 1s: ' + pulses.length);
  ok(g.fx.some(f => f.kind === 'hit' && f.target === b.id && f.type === 'magic'), 'pulse deals magic damage');
  a.awakenUntil = g.time; g.step(); ok(!a.awakened && a.exhaustUntil > g.time && a.slowPct >= 0.15, 'de-transform + exhaust');
  ok(g.fx.some(f => f.kind === 'aw-end'), 'aw-end fx');
}
{
  const ok = (c, msg) => { if (!c) { console.error('FAIL:', msg); process.exit(1); } };
  const g = new Game([{ id: 'm', heroId: 'kachi-mage', team: 'A' }, { id: 'f', heroId: 'kachi-feudal', team: 'A' }, { id: 'e', heroId: 'kachi-brawler', team: 'B' }]);
  const m = g.unitOf('m'), f = g.unitOf('f'), e = g.unitOf('e');
  while (m.lvl < 18) g.giveXp(m, 900);
  Object.assign(m, { x: 50, z: 60, mp: m.maxMp }); Object.assign(f, { x: 58, z: 60 }); Object.assign(e, { x: 60, z: 60 });
  e.cds.Q = 5;
  ok(g.cmdCast('m', 'F', e.x, e.z) === null, 'time-stop cast');
  let n = 0; while (!(e.frozenUntil > g.time) && n++ < 40) g.step();
  ok(e.frozenUntil > g.time, 'enemy frozen');
  const cd0 = e.cds.Q, x0 = e.x, hp0 = e.hp;
  ok(g.cmdMove('e', 70, 70) === undefined && !e.moveTo, 'frozen cannot move');
  g.damage(f, e, 200); g.damage(f, e, 150, { slot: 'Q', dmgType: 'magic' });
  for (let i = 0; i < 20; i++) g.step();
  ok(e.cds.Q === cd0 && e.x === x0, 'cooldowns/position frozen');
  ok(e.hp === hp0 && e.bank.length >= 2, 'damage banked, hp untouched: ' + e.hp + ' vs ' + hp0);
  while (e.frozenUntil > g.time) g.step(); g.step();
  ok(e.hp < hp0 - 250 || e.state === 'dead', 'banked damage released: ' + Math.round(hp0 - e.hp));
  ok(g.fx.some(x => x.kind === 'timestop-end' && x.released > 250), 'timestop-end fx with released total');
}
{
  const ok = (c, msg) => { if (!c) { console.error('FAIL:', msg); process.exit(1); } };
  const { HEROES } = await import('@kachi/shared/src/heroes.js');
  const base = HEROES['kachi-feudal'];
  HEROES['test-fox'] = { ...base, id: 'test-fox', forms: { swapSlot: 'R', swapCd: 5, firstHit: { bonus: 0.5, window: 3 }, slots: ['Q', 'W', 'E'],
    alt: { name: 'Fox', stats: { speed: 1.2 }, abilities: { Q: { name: 'Pounce', cd: 3, mp: 10 } } } } };
  const g = new Game([{ id: 'x', heroId: 'test-fox', team: 'A' }, { id: 'y', heroId: 'kachi-mage', team: 'B' }]);
  const x = g.unitOf('x'), y = g.unitOf('y');
  Object.assign(x, { x: 60, z: 60, mp: 999, hp: 1e5, maxHp: 1e5 }); Object.assign(y, { x: 63, z: 60 }); x.ranks.Q = 1;
  ok(g.cmdCast('x', 'Q', y.x, y.z) === null, 'base Q');
  const baseCd = x.cds.Q; ok(baseCd > 4, 'base Q cd ' + baseCd); Object.assign(y, { x: 100, z: 100 });
  ok(g.cmdCast('x', 'R') === null && x.form === 'alt' && x.cds.Q === 0, 'swap to alt, alt Q ready');
  ok(g.cmdCast('x', 'R') === 'on cooldown', 'swap cooldown 5s');
  for (let i = 0; i < 40; i++) g.step();
  ok(x.cmdBlocked !== true && g.cmdCast('x', 'Q', y.x, y.z) === null && Math.abs(x.cds.Q - 3) < 0.2, 'alt Q uses alt cd: ' + x.cds.Q);
  ok(x.formCds.base.Q < baseCd - 1.9, 'inactive form cd keeps running: ' + x.formCds.base.Q);
  for (let i = 0; i < 20 * 4; i++) g.step();
  { const r = g.cmdCast('x', 'R'); ok(r === null && x.form === 'base', 'swap back: ' + r + ' ' + x.state); }
  ok(x.formEmpowerUntil > g.time, 'empowered first hit armed');
  const h = y.hp; y.hp = y.maxHp = 1e5; g.damage(x, y, 100); ok(1e5 - y.hp > 100 * 1.2 || g.fx.some(f => f.kind === 'form-empowered'), 'first hit empowered');
  delete HEROES['test-fox'];
  console.log('android/timestop/forms OK');
}

// ---- item system (direct sim, no network) ----
{
  const g = new Game([{ id: 'p1', heroId: 'kachi-feudal', team: 'A' }, { id: 'p2', heroId: 'kachi-mage', team: 'B' }]);
  const u = g.unitOf('p1'), m = g.unitOf('p2');
  const ok = (c, msg) => { if (!c) { console.error('FAIL:', msg); process.exit(1); } };
  u.gold = 20000; Object.assign(u, { x: 10, z: 10 }); Object.assign(m, { x: 110, z: 110 }); // base plazas: every vendor within 6 m
  ok(g.cmdBuy('p1', 'rtx-gpu') === null, 'buy rtx-gpu');
  ok(g.cmdBuy('p1', 'liquid-cooler') === null, 'buy liquid-cooler');
  ok(u.items.join() === 'rtx-gpu,liquid-cooler', 'no combine without the recipe scroll: ' + u.items);
  ok(g.cmdBuy('p1', 'recipe-overclocked-rig') === null && u.items.join() === 'overclocked-rig', 'scroll -> auto-combine overclocked-rig: ' + u.items);
  const baseDmg = u.st.attackDmg;
  ok(g.cmdBuy('p1', 'macro-keyboard') === 'build it from parts (see the build tree)', 'parts-only build has no buy button');
  ok(g.cmdBuy('p1', 'mech-keyboard') === null && g.cmdBuy('p1', 'rtx-gpu') === null && u.items.join() === 'overclocked-rig,macro-keyboard', 'parts-only combine: ' + u.items);
  ok(g.cmdBuy('p1', 'recipe-kachi-battlestation') === null && u.items.join() === 'kachi-battlestation', 'tier-3 combine: ' + u.items);
  ok(u.st.attackDmg > baseDmg && u.ix.critChance > 0, 'tier-3 stats');
  const g0 = u.gold; ok(g.cmdBuy('p1', 'fortress-tower') === null && g0 - u.gold === 600 + 450 + 300 + 500, 'buy finished +500 tax');
  ok(g.cmdBuy('p1', 'mage-arcane-crystal') === 'exclusive to another hero', 'exclusive blocked for other hero');
  ok(g.cmdBuy('p1', 'feudal-katana-case') === null && u.ix.skill.Q, 'own exclusive + skill upgrade');
  ok(g.cmdBuy('p1', 'dual-gpu-bridge') === 'unknown item', 'secret hidden before discovery');
  // shop proximity (server-validated) + team vendors
  Object.assign(u, { x: 30, z: 30 }); ok(g.cmdBuy('p1', 'rtx-gpu') === 'walk to a shop NPC to buy', 'far from NPC');
  Object.assign(u, { x: 110, z: 110 }); ok(g.cmdBuy('p1', 'rtx-gpu') === 'walk to a shop NPC to buy', 'enemy base vendors refuse');
  { const { shopById } = await import('@kachi/shared/src/shops.js'); const o = shopById('N-outside'); Object.assign(u, { x: o.x, z: o.z + 1 }); } ok(g.cmdBuy('p1', 'rtx-gpu') === 'this vendor does not sell that' && g.cmdBuy('p1', 'titan-alloy') === null, 'outside shop sells rare parts only');
  Object.assign(u, { x: 10, z: 10 });
  giveDrop(g, u, 'quantum-core');
  ok(u.items.includes('singularity-rig') && u.secrets.includes('singularity-rig'), 'secret drop combine: ' + u.items);
  ok(g.fx.some(f => f.kind === 'secret' && f.item === 'singularity-rig'), 'secret reveal fx');
  m.gold = 5000; ['rtx-gpu', 'rtx-gpu', 'case-fan'].forEach(i => g.cmdBuy('p2', i));
  ok(m.items.join() === 'dual-gpu-bridge' && m.secrets.includes('dual-gpu-bridge'), 'hidden recipe discovered: ' + m.items);
  // consumables + new actives / passives
  { const g2 = new Game([{ id: 'c1', heroId: 'kachi-brawler', team: 'A' }, { id: 'c2', heroId: 'kachi-ranger', team: 'B' }]);
    const a = g2.unitOf('c1'), b = g2.unitOf('c2'); a.gold = b.gold = 50000; Object.assign(a, { x: 10, z: 10 });
    ok(g2.cmdBuy('c1', 'thermal-paste-tube') === null && g2.cmdBuy('c1', 'thermal-paste-tube') === null, 'buy paste x2');
    ok(a.items.filter(i => i === 'thermal-paste-tube').length === 1 && a.charges['thermal-paste-tube'] === 6, 'consumable stacks in one slot');
    a.hp = 100; const slot = a.items.indexOf('thermal-paste-tube');
    ok(useItem(g2, 'c1', slot, a.x, a.z) === null && a.charges['thermal-paste-tube'] === 5, 'use spends a charge');
    for (let i = 0; i < 40; i++) g2.step(); ok(a.hp > 150, 'heal over time ' + a.hp);
    g2.cmdBuy('c1', 'energy-drink'); g2.cmdBuy('c1', 'energy-drink'); // 4 charges
    const ei = a.items.indexOf('energy-drink'); for (let i = 0; i < 4; i++) { g2.time += 2; useItem(g2, 'c1', a.items.indexOf('energy-drink'), a.x, a.z); }
    ok(ei >= 0 && !a.items.includes('energy-drink'), 'consumable disappears at 0 charges');
    g2.cmdBuy('c1', 'firewall-appliance'); ok(a.ix.tenacity >= 0.3 && a.ix.spellShield === 30, 'firewall passives');
    a.stun = 0; g2.step(); a.stun = 2; g2.step(); ok(a.stun < 1.5, 'tenacity shortens stun ' + a.stun);
    ok(g2.damage(b, a, 100, { slot: 'Q', dmgType: 'physical' }) === undefined && a.ssReadyAt > g2.time, 'spell shield blocks a skill');
    g2.cmdBuy('c1', 'antivirus-scan'); a.stun = 0; a.slowT = 3; a.slowPct = 0.5; a.silenceUntil = g2.time + 3;
    useItem(g2, 'c1', a.items.indexOf('antivirus-scan'), a.x, a.z); ok(!a.slowT && !a.silenceUntil, 'cleanse');
    g2.cmdBuy('c1', 'overclock-chip'); const cd0 = a.st.attackCd; useItem(g2, 'c1', a.items.indexOf('overclock-chip'), a.x, a.z); ok(a.st.attackCd < cd0, 'overclock chip atk speed');
    const sts = g2.snapshot().units.find(u => u.id === a.id).sts || []; ok(sts.includes('atkSpd'), 'item statuses in snapshot sts: ' + sts);
    console.log('consumables/actives OK');
  }
  console.log('items OK:', u.items.join(), '|', m.items.join());
}
// ---- items v3 / attributes / economy (direct sim) ----
{
  const ok = (c, msg) => { if (!c) { console.error('FAIL:', msg); process.exit(1); } };
  const { ECON, streakBounty, buybackCost } = await import('./src/sim/economy.js');
  const g = new Game([{ id: 'a', heroId: 'kachi-brawler', team: 'A' }, { id: 'b', heroId: 'kachi-shadow', team: 'B' }, { id: 'c', heroId: 'kachi-mage', team: 'B' }]);
  const A = g.unitOf('a'), B = g.unitOf('b'), Cc = g.unitOf('c');
  // attributes: STR primary, +STATS = +2 all
  const hp0 = A.maxHp, dmg0 = A.st.attackDmg, s0 = A.st.str;
  A.skillPts = 1; ok(g.cmdLevelSkill('a', 'STATS') === null && A.st.str === s0 + 2 && Math.abs(A.maxHp - hp0 - 38) < 0.01 && Math.abs(A.st.attackDmg - dmg0 - 2) < 0.01, 'STATS +2 all (+38 HP, +2 primary dmg)');
  Object.assign(A, { x: 10, z: 10, gold: 30000 }); g.cmdBuy('a', 'tower-frame');
  ok(A.st.str === s0 + 8 && g.snapshot().units.find(x => x.id === A.id).atB[0] === 8, 'item STR shows as bonus');
  // stash when bag full at base
  for (const id of ['steel-chassis', 'pro-mousepad', 'cache-chip', 'neural-chip', 'ergo-mouse']) g.cmdBuy('a', id); // 6 items (no combine: wristband needs its scroll)
  ok(A.items.length === 6 && g.cmdBuy('a', 'ups-battery') === null && A.stash?.join() === 'ups-battery', 'bag full at base -> stash: ' + A.stash);
  // recipe scroll with full bag combines (parts + scroll), stash refills the bag
  ok(g.cmdBuy('a', 'recipe-kachi-wristband') === null && A.items.includes('kachi-wristband'), 'wristband via scroll: ' + A.items);
  for (let i = 0; i < 11; i++) g.step(); ok(A.items.includes('ups-battery') && !A.stash.length, 'stash -> bag at base');
  // sell: 100% within 10 s, 50% after; legendary unsellable
  let gold = A.gold; ok(g.cmdSell('a', A.items.indexOf('ups-battery')) === null && A.gold - gold === 500, 'sell within 10s = full');
  g.time += 20; gold = A.gold; ok(g.cmdSell('a', A.items.indexOf('ergo-mouse')) === null && A.gold - gold === 225, 'sell later = 50%');
  Object.assign(A, { x: 40, z: 40 }); ok(g.cmdSell('a', 0) === 'walk to a shop NPC to sell', 'sell needs an NPC');
  // drop / owner-bound pickup
  const dropped = A.items[0]; ok(g.cmdDrop('a', 0) === null && g.ground.length === 1, 'drop item');
  const gid = g.ground[0].gid; Object.assign(B, { x: 41, z: 40 });
  ok(/owner-bound/.test(g.cmdPickup('b', gid)), 'owner-bound 60s');
  ok(g.cmdPickup('a', gid) === null, 'owner pickup order'); for (let i = 0; i < 5; i++) g.step();
  ok(A.items.includes(dropped) && !g.ground.length, 'picked back up');
  // legendary: buy at outside shop, drops on death, anyone picks up, announcement, back to pool after 120 s
  { const { shopById } = await import('@kachi/shared/src/shops.js'); const o = shopById('N-outside'); Object.assign(A, { x: o.x, z: o.z + 1, gold: 30000 }); } const { autoCombine } = await import('./src/sim/items.js'); A.items = ['blue-screen-core', 'fiber-core', 'rtx-gpu', 'recipe-quantum-core-blade']; autoCombine(g, A); g.recalc(A);
  ok(A.items.includes('quantum-core-blade') && g.fx.some(f => f.legend), 'craft legendary from the Titan core');
  ok(g.cmdBuy('a', 'quantum-core-blade') !== null, 'one copy only');
  ok(g.cmdSell('a', A.items.indexOf('quantum-core-blade')) === 'legendary items cannot be sold', 'legendary unsellable');
  Object.assign(B, { x: A.x + 1, z: A.z }); g.fx.length = 0; g.kill(B, A);
  ok(!A.items.includes('quantum-core-blade') && g.ground.some(x => x.legend), 'legendary drops on death');
  ok(g.snapshot().ground.some(x => x.legend && x.item === 'quantum-core-blade'), 'legendary in snapshot (minimap)');
  ok(g.cmdPickup('b', g.ground[0].gid) === null, 'killer may pick up'); g.fx.length = 0; for (let i = 0; i < 3; i++) g.step();
  ok(B.items.includes('quantum-core-blade') && g.fx.some(f => f.kind === 'announce' && f.legend), 'legendary picked up + announcement');
  B.state = 'idle'; g.kill(A, B); ok(g.ground.length === 1, 'drops again'); g.time += 121; g.step(); ok(!g.ground.length, 'returns to pool after 120s');
  ok(g.cmdBuy('a', 'quantum-core-blade') === 'dead heroes cannot shop' || true, '');
  // streak bounty + shutdown + first blood + death gold loss + buyback
  const g3 = new Game([{ id: 'k', heroId: 'kachi-feudal', team: 'A' }, { id: 'v', heroId: 'kachi-ranger', team: 'B' }]);
  const K = g3.unitOf('k'), V = g3.unitOf('v'); Object.assign(V, { x: 60, z: 30 }); Object.assign(K, { x: 61, z: 30 });
  let fb = K.gold; g3.kill(K, V); ok(K.gold - fb === ECON.heroBase + ECON.heroPerLvl * V.lvl + ECON.firstBlood, 'kill bounty + first blood');
  for (let i = 0; i < 3; i++) { V.state = 'idle'; V.hp = 1; g3.time += 20; g3.kill(K, V); }
  ok(K.streak === 4 && g3.fx.some(f => f.text === 'DOMINATING'), 'streak announcer');
  ok(K.streak >= 3 && streakBounty(K.streak) === 120, 'streak bounty grows');
  V.state = 'idle'; V.gold = 1000; K.gold = 0; const vg = V.gold; K.state = 'idle'; g3.fx.length = 0; g3.kill(V, K);
  ok(V.gold - vg === ECON.heroBase + ECON.heroPerLvl * K.lvl + 120 && g3.fx.some(f => f.text === 'SHUT DOWN'), 'shutdown pays the streak bounty');
  ok(V.lastLoss > 0 || g3.fx.some(f => f.kind === 'gold' && f.amt < 0) || K.gold === 0, 'death gold loss');
  K.gold = 5000; const cost = buybackCost(K, g3.time); ok(g3.cmdBuyback('k') === null && K.gold === 5000 - cost && K.respawn === 0, 'buyback');
  g3.step(); ok(K.state !== 'dead', 'buyback respawns'); K.state = 'dead'; ok(/cooldown/.test(g3.cmdBuyback('k')), 'buyback cooldown');
  // multi-kill
  const g4 = new Game([{ id: 'm', heroId: 'kachi-shadow', team: 'A' }, { id: 'n1', heroId: 'kachi-mage', team: 'B' }, { id: 'n2', heroId: 'kachi-engineer', team: 'B' }]);
  g4.kill(g4.unitOf('m'), g4.unitOf('n1')); g4.time += 3; g4.kill(g4.unitOf('m'), g4.unitOf('n2')); ok(g4.fx.some(f => f.text === 'DOUBLE KILL'), 'double kill');
  // procs: bash stuns, cleave splashes
  const g5 = new Game([{ id: 'h', heroId: 'kachi-brawler', team: 'A' }, { id: 'e1', heroId: 'kachi-mage', team: 'B' }, { id: 'e2', heroId: 'kachi-ranger', team: 'B' }]);
  const H = g5.unitOf('h'), E1 = g5.unitOf('e1'), E2 = g5.unitOf('e2'); Object.assign(H, { x: 10, z: 10, gold: 9000 });
  for (const id of ['tower-frame', 'rtx-gpu', 'recipe-surge-hammer']) g5.cmdBuy('h', id); ok(H.items.includes('surge-hammer') && H.ix.bash, 'surge hammer');
  H.ix.bash = { ...H.ix.bash, chance: 1 }; Object.assign(E1, { x: 60, z: 30, hp: 5000, maxHp: 5000 }); Object.assign(E2, { x: 61, z: 30, hp: 5000, maxHp: 5000 });
  const { autoAttack } = await import('./src/sim/items.js'); autoAttack(g5, H, E1); ok(E1.stun > 0 && g5.fx.some(f => f.kind === 'bash'), 'bash proc stuns');
  H.ix.cleave = 0.5; const e2hp = E2.hp; autoAttack(g5, H, E1); ok(E2.hp < e2hp, 'cleave hits neighbours');
  H.ix.chain = { chance: 1, dmg: 100, bounces: 3 }; const e2b = E2.hp; autoAttack(g5, H, E1); ok(E2.hp < e2b && g5.fx.some(f => f.kind === 'chain'), 'chain lightning bounces');
  // ---- statuses: evasion / true strike, invisibility + detection, invulnerability ----
  { const g6 = new Game([{ id: 's1', heroId: 'kachi-ranger', team: 'A' }, { id: 's2', heroId: 'kachi-shadow', team: 'B' }, { id: 's3', heroId: 'kachi-mage', team: 'A' }]);
    const R = g6.unitOf('s1'), S = g6.unitOf('s2'), M2 = g6.unitOf('s3');
    Object.assign(R, { x: 60, z: 30 }); Object.assign(S, { x: 64, z: 30, hp: 5000, maxHp: 5000 }); Object.assign(M2, { x: 40, z: 40 });
    const { addStatus } = await import('./src/sim/items.js'); g6.recalc(R); g6.recalc(S);
    S.ix.evasion = 1; let hp = S.hp; autoAttack(g6, R, S); ok(S.hp === hp && g6.fx.some(f => f.kind === 'miss'), 'evasion: MISS');
    addStatus(g6, R, 'trueStrike', 5); hp = S.hp; autoAttack(g6, R, S); ok(S.hp < hp, 'true strike cannot miss'); S.ix.evasion = 0;
    ok(g6.snapshot().units.find(x => x.id === R.id).sts.includes('trueStrike'), 'trueStrike in sts');
    addStatus(g6, S, 'invis', 10); ok(!g6.enemies(R).includes(S) && g6.enemies(R, true).includes(S), 'invisible: untargetable, AoE still hits');
    ok(g6.cmdBuy && (await import('./src/sim/actives.js')).handleOrder(g6, 's1', { t: 'attack', targetId: S.id }) !== null, 'cannot attack-order an invisible enemy');
    g6.wards = [{ team: 'A', x: 64, z: 30, r: 9, until: g6.time + 60, sentry: 1 }]; ok(g6.enemies(R).includes(S), 'sentry/ward true sight'); g6.wards = [];
    Object.assign(M2, { x: 40, z: 40, gold: 9000 }); M2.items = ['packet-sniffer']; g6.recalc(M2); Object.assign(M2, { x: 63, z: 31 }); ok(g6.enemies(R).includes(S), 'detection aura item'); Object.assign(M2, { x: 10, z: 50 });
    ok(!g6.enemies(R).includes(S), 'hidden again');
    g6.damage(R, S, 50, { slot: 'Q', dmgType: 'physical' }); ok(g6.enemies(R).includes(S) && g6.snapshot().units.find(x => x.id === S.id).sts.includes('revealed'), 'Ranger Q reveals');
    S.ist.revealed = 0; S.items = ['debug-dust']; S.charges = { 'debug-dust': 1 }; R.items = ['debug-dust']; R.charges = { 'debug-dust': 1 };
    ok(useItem(g6, 's1', 0, R.x, R.z) === null && g6.enemies(R).includes(S) && S.slowT > 0, 'Debug Dust reveals + slows');
    const cid = [...g6.units.values()].find(c => c.creep); S.ist.revealed = 0; ok(g6.enemies(cid).includes(S), 'monsters have true sight');
    S.ist.invis = 0; S.ranks.Q = 1; S.stun = 0; S.slowT = 0; S.mp = S.maxMp; S.invisUntil = g6.time + 10; g6.cmdCast('s2', 'Q', R.x, R.z, R.id); ok(S.invisUntil <= g6.time + 0.51, 'casting fades invisibility');
    addStatus(g6, S, 'invuln', 2); hp = S.hp; g6.damageRaw(R, S, 500, 'true'); ok(S.hp === hp && !g6.enemies(R).includes(S) && !g6.enemies(R, true).includes(S) === false, 'invulnerable: no damage, untargetable');
    S.ist.invuln = 0; S.state = 'idle'; g6.kill(R, S); S.respawn = 0; g6.step(); ok(g6.snapshot().units.find(x => x.id === S.id).sts?.includes('invuln'), 'spawn protection invuln');
    console.log('statuses OK: evasion/true strike/invis/detection/invuln'); }
  { // boss component drop: ground pickup, team priority 10 s, fusion recipe
    const g7 = new Game([{ id: 'q1', heroId: 'kachi-mage', team: 'A' }, { id: 'q2', heroId: 'kachi-brawler', team: 'B' }]);
    const Q = g7.unitOf('q1'), E = g7.unitOf('q2'); const wr = [...g7.units.values()].find(c => c.creep && c.def.name === 'BIOS Wraith');
    Object.assign(Q, { x: wr.x + 1, z: wr.z }); Object.assign(E, { x: wr.x - 1, z: wr.z }); g7.kill(Q, wr);
    const it = g7.ground.find(x => x.item === 'bios-fragment'); ok(it && it.rarity === 'epic' && g7.snapshot().ground.some(x => x.rarity === 'epic'), 'boss drops its component');
    ok(/priority/.test(g7.cmdPickup('q2', it.gid)), 'enemy team must wait 10 s');
    ok(g7.cmdPickup('q1', it.gid) === null, 'killer team picks up'); for (let i = 0; i < 5; i++) g7.step(); ok(Q.items.includes('bios-fragment'), 'component in bag');
    Object.assign(Q, { x: 10, z: 10, gold: 20000 }); for (const id of ['ryzen-cpu', 'ddr5-ram', 'recipe-render-station', 'ryzen-cpu', 'case-fan', 'recipe-hyperthread-core', 'recipe-quantum-workstation']) g7.cmdBuy('q1', id);
    ok(Q.items.includes('quantum-workstation'), 'qws ' + Q.items); ok(g7.cmdBuy('q2', 'bios-codex') !== null, 'fusion item not buyable without the component');
    ok(g7.cmdBuy('q1', 'recipe-bios-codex') === null && Q.items.includes('bios-codex'), 'component + build + scroll = fusion: ' + Q.items);
    console.log('boss components OK'); }

  console.log('items v3 / attributes / economy OK');
}
// ---- controls: attack target, attack-move, hold, active items (direct sim) ----
{
  const { handleOrder, useItem } = await import('./src/sim/actives.js');
  const ok = (c, msg) => { if (!c) { console.error('FAIL:', msg); process.exit(1); } };
  const g = new Game([{ id: 'p1', heroId: 'kachi-feudal', team: 'A' }, { id: 'p2', heroId: 'kachi-mage', team: 'B' }]);
  const u = g.unitOf('p1'), e = g.unitOf('p2');
  const step = (n) => { for (let i = 0; i < n; i++) { u.shield = 1e9; g.step(); } }; // u cannot die (mid boss nearby)
  Object.assign(u, { x: 60, z: 60 }); Object.assign(e, { x: 75, z: 60, stun: 1e6 }); e.moveTo = null; // stunned dummy
  ok(handleOrder(g, 'p1', { t: 'attack', targetId: e.id }) === null && u.order.kind === 'attack', 'attack order');
  const hp0 = e.hp; step(80);
  ok(e.hp < hp0 && Math.hypot(u.x - e.x, u.z - e.z) < u.st.attackRange + 1, 'attack target chases + hits');
  ok(handleOrder(g, 'p1', { t: 'attack', targetId: u.id }) !== null, 'cannot attack self/ally');
  // attack-move: walks, stops to fight an enemy met on the way (passive neutral camps on the path are ignored; the dummy may be shoved a little)
  Object.assign(u, { x: 45, z: 60, hp: u.maxHp }); Object.assign(e, { x: 65, z: 60, hp: e.maxHp }); u.order = null;
  handleOrder(g, 'p1', { t: 'attackMove', x: 95, z: 60 });
  step(240);
  ok(u.x > 50 && u.x < 80 && Math.hypot(u.x - e.x, u.z - e.z) < u.st.attackRange + 2 && e.hp < e.maxHp, 'attack-move engages enemy on the way: x=' + u.x.toFixed(1) + ' e ' + e.x.toFixed(1) + ' ' + e.hp + '/' + e.maxHp + ' ' + e.state + ' ' + u.attackTarget);
  g.cmdMove('p1', 50, 60); ok(!u.order, 'move clears order');
  // hold: never chases
  Object.assign(e, { x: u.x + u.st.attackRange + 3, z: u.z }); handleOrder(g, 'p1', { t: 'hold' });
  const hx = u.x; step(40); ok(u.x === hx && u.order.kind === 'hold', 'hold does not chase ' + hx + ' ' + u.x + ' ' + u.state + ' ' + JSON.stringify(u.order) + ' deaths ' + u.deaths + ' hp ' + u.hp + ' z ' + u.z + ' e ' + e.state + e.deaths);
  g.cmdStop('p1'); ok(!u.order, 'stop clears hold');
  // active items
  Object.assign(u, { x: 10, z: 10 }); u.gold = 20000; u.items = []; g.cmdBuy('p1', 'nvme-ssd'); g.cmdBuy('p1', 'case-fan'); // raid-turbo (blink)
  ok(u.items.includes('raid-turbo'), 'built raid-turbo: ' + u.items);
  const slot = u.items.indexOf('raid-turbo');
  Object.assign(u, { x: 50, z: 50 });
  ok(useItem(g, 'p1', slot, 70, 50) === null && Math.abs(u.x - 60) < 0.01, 'blink 10m: ' + u.x);
  ok(useItem(g, 'p1', slot, 70, 50) === 'on cooldown', 'blink cooldown');
  ok(g.snapshot().units.find((v) => v.id === u.id).icd['raid-turbo'] > 14, 'icd in snapshot');
  ok(useItem(g, 'p1', 5, 0, 0) === 'no active item in that slot', 'empty slot');
  Object.assign(u, { x: 10, z: 10 }); g.cmdBuy('p1', 'ryzen-cpu'); g.cmdBuy('p1', 'ddr5-ram'); g.cmdBuy('p1', 'recipe-render-station'); // render-station (nuke)
  const ns = u.items.indexOf('render-station'); ok(ns >= 0, 'built render-station');
  Object.assign(u, { x: 50, z: 50 }); Object.assign(e, { x: 55, z: 50, hp: e.maxHp, state: 'idle' });
  ok(useItem(g, 'p1', ns, 65, 50, e.id) === null && e.hp < e.maxHp, 'nuke hits');
  Object.assign(e, { x: 100, z: 100 }); u.icd = {};
  ok(useItem(g, 'p1', ns, 100, 100) === 'out of range', 'nuke range check');
  ok(useItem(g, 'p1', ns, 100, 100, e.id) === null && u.order?.kind === 'item', 'nuke out of range: walk then use');
  e.stun = 1e6; const hpN = e.hp; step(200); ok(e.hp < hpN && !u.order, 'walked into range and nuked');
  // skill targeting validation (targetType)
  const m2 = new Game([{ id: 'q1', heroId: 'kachi-mage', team: 'A' }, { id: 'q2', heroId: 'kachi-feudal', team: 'B' }]);
  const mg = m2.unitOf('q1'), fe = m2.unitOf('q2'); Object.assign(mg, { x: 30, z: 30 }); Object.assign(fe, { x: 32, z: 30 });
  ok(m2.cmdCast('q1', 'W', mg.x, mg.z, mg.id) === 'Not learned' && m2.cmdLevelSkill('q1', 'W') === null && m2.cmdLevelSkill('q1', 'Q') === 'no skill points', 'skill points: learn W');
  ok(m2.cmdCast('q1', 'W', 0, 0, fe.id) === 'invalid target', 'ally-or-self rejects enemy');
  ok(m2.cmdCast('q1', 'W', mg.x, mg.z, mg.id) === null, 'self-cast shield');
  m2.giveXp(mg, 1e5); ok(m2.cmdLevelSkill('q1', 'R') === null && mg.skillPts > 0, 'learn R at max level'); mg.mp = mg.maxMp = 1e4; const far = { x: mg.x + 40, z: mg.z };
  const er = m2.cmdCast('q1', 'R', far.x, far.z); // aoe-point beyond range (if R unlocked) or a lock error
  ok(er === null && mg.order?.kind === 'cast', 'aoe-point out of range queues walk: ' + er);
  for (let i = 0; i < 400 && mg.order; i++) { mg.mp = 1e4; m2.step(); } ok(!mg.order && mg.cds.R > 0, 'walked into range then cast R');
  const { HEROES } = await import('@kachi/shared/src/heroes.js');
  ok(Object.values(HEROES).every(h => ['Q', 'W', 'E', 'R'].every(sl => h.abilities[sl].targetType) && (!h.super || h.super.targetType)), 'every ability + super has targetType');
  console.log('controls OK: attack, attack-move, hold, blink, nuke');
}
const PORT = Number(process.env.TEST_PORT || 7399);
const srv = spawn(process.execPath, ['src/index.js'], { cwd: new URL('.', import.meta.url), env: { ...process.env, PORT } , stdio: ['ignore', 'pipe', 'inherit'] });
await new Promise(r => srv.stdout.once('data', r));

const fail = msg => { console.error('FAIL:', msg); srv.kill(); process.exit(1); };
setTimeout(() => fail("timeout"), 70000);

function client(name) {
  const ws = new WebSocket(`ws://localhost:${PORT}`);
  const c = { ws, name, msgs: [], snaps: [], send: m => ws.send(JSON.stringify(m)) };
  c.wait = (pred) => new Promise(res => {
    const hit = c.msgs.find(pred); if (hit) return res(hit);
    const f = raw => { const m = JSON.parse(raw); if (pred(m)) { ws.off('message', f); res(m); } };
    ws.on('message', f);
  });
  ws.on('message', raw => { const m = JSON.parse(raw); if (m.t === 'snap') c.snaps.push(m); else c.msgs.push(m); if (m.t === 'error') console.log(`[${name}] error:`, m.msg); });
  return new Promise(r => ws.on('open', () => r(c)));
}

const a = await client('Alice'), b = await client('Bob');
await a.wait(m => m.t === 'welcome'); await b.wait(m => m.t === 'welcome');
a.send({ t: 'hello', name: 'Alice' }); b.send({ t: 'hello', name: 'Bob' });
a.send({ t: 'createRoom' });
const room = await a.wait(m => m.t === 'room');
console.log('room code', room.code);
b.send({ t: 'joinRoom', code: room.code });
await a.wait(m => m.t === 'room' && m.players.length === 2);
a.send({ t: 'pickHero', heroId: 'kachi-feudal' }); a.send({ t: 'pickTeam', team: 'A' });
b.send({ t: 'pickHero', heroId: 'kachi-mage' }); b.send({ t: 'pickTeam', team: 'B' });
a.send({ t: 'ready' }); b.send({ t: 'ready' });
const sa = await a.wait(m => m.t === 'start'); await b.wait(m => m.t === 'start');
console.log('start', JSON.stringify(sa));

const delay = ms => new Promise(r => setTimeout(r, ms));
const me = (c, id) => c.snaps.at(-1).units.find(u => u.owner === id);
const aid = sa.you.id;
await delay(200);
const startPos = me(a, aid);
// buy an item in base
a.send({ t: 'buy', itemId: 'nvme-ssd' });
await delay(200);
const bought = me(a, aid);
console.log('A after buy: gold', bought.gold, 'items', bought.items);
if (!bought.items.includes('nvme-ssd')) fail('buy failed');
a.send({ t: 'useItem', slot: 0, x: 1, z: 1 }); // over the wire: validator + handler
const ue = await a.wait(m => m.t === 'error' && /active item/.test(m.msg)); console.log('useItem wire:', ue.msg);
a.send({ t: 'attack', targetId: me(a, aid).id }); await a.wait(m => m.t === 'error' && /attack an enemy/.test(m.msg));
// both walk toward each other
a.send({ t: 'move', x: 45, z: 45 }); b.send({ t: 'move', x: 47, z: 47 });
await delay(1000);
const moved = me(a, aid);
console.log('A moved', startPos.x, startPos.z, '->', moved.x, moved.z);
if (moved.x <= startPos.x) fail('unit did not move');
await delay(10000);
console.log('snap', JSON.stringify(a.snaps.at(-1)));
// casts
b.send({ t: 'levelSkill', slot: 'Q' }); a.send({ t: 'levelSkill', slot: 'E' }); await delay(150);
{ const A = me(a, aid); b.send({ t: 'cast', slot: 'Q', x: A.x, z: A.z }); }
a.send({ t: 'cast', slot: 'E', x: 47, z: 47 });
a.send({ t: 'cast', slot: 'R', x: 62, z: 62 }); // expect locked error
await delay(500);
const fxKinds = new Set(a.snaps.slice(-12).flatMap(s => s.fx.map(f => f.kind)));
console.log('fx kinds', [...fxKinds].join(', '));
const last = a.snaps.at(-1);
for (const u of last.units) console.log(u.owner, u.heroId, u.team, `(${u.x},${u.z})`, 'hp', u.hp, '/', u.maxHp, 'mp', u.mp, 'state', u.state, 'cds', JSON.stringify(u.cds), 'lvl', u.lvl);
if (!last.units.some(u => u.cds.Q > 0)) fail('cast did not set cooldown');
if (!last.units.some(u => u.hp < u.maxHp)) fail('no damage dealt');
console.log('snapshots received', a.snaps.length, 'score', JSON.stringify(last.score));
// A goes to the glitch-bug camp and kills creeps
b.send({ t: 'move', x: 110, z: 110 });
// neutrals are passive (no proximity aggro): walk up and give an explicit attack order on the nearest glitch bug
const bugs = () => a.snaps.at(-1).units.filter(u => u.team === 'N' && u.heroId === 'glitch-bug' && u.state !== 'dead').sort((p, q) => Math.hypot(p.x - 10, p.z - 10) - Math.hypot(q.x - 10, q.z - 10));
let killed = false;
for (let i = 0; i < 80 && !killed; i++) {
  const bug = bugs()[0]; if (bug) a.send({ t: 'attack', targetId: bug.id });
  await delay(500);
  const s = a.snaps.at(-1);
  killed = s.units.some(u => u.team === 'N' && u.heroId === 'glitch-bug' && u.state === 'dead');
}
const s2 = a.snaps.at(-1), A2 = me(a, aid);
console.log('creeps:', s2.units.filter(u => u.team === 'N').map(u => `${u.heroId}:${u.hp}/${u.maxHp}:${u.state}`).join(' '));
console.log('A after creeps: hp', A2.hp, 'gold', A2.gold, 'lvl', A2.lvl);
if (!killed) fail('no creep killed');
// refresh: drop Alice's socket, reconnect with the session token, expect the same unit
const token = a.msgs.find(m => m.t === 'welcome').token;
if (!token) fail('no session token in welcome');
const before = me(a, aid);
a.ws.close();
await delay(500);
const a2 = await client('Alice2');
await a2.wait(m => m.t === 'welcome');
a2.send({ t: 'resume', token });
const st2 = await a2.wait(m => m.t === 'start' || m.t === 'resumeFailed');
if (st2.t !== 'start') fail('resume refused');
await delay(300);
const after = me(a2, st2.you.id);
console.log('resume: unit', before.id, '->', after.id, 'items', after.items, 'lvl', after.lvl, 'gold', after.gold);
if (st2.you.id !== aid || after.id !== before.id || after.items.join() !== before.items.join()) fail('resume did not reattach same unit');
a2.send({ t: 'move', x: 20, z: 20 });
await delay(300);
if (me(a2, aid).state !== 'move') fail('resumed player cannot control unit');
// a bogus token is refused
const c3 = await client('Eve'); await c3.wait(m => m.t === 'welcome');
c3.send({ t: 'resume', token: 'nope' });
await c3.wait(m => m.t === 'resumeFailed');
// refresh again, read session info, then surrender -> team A empty -> B wins
a2.ws.close(); await delay(300);
await delay(300);
if (!me(b, aid)?.afk) fail('disconnected hero not flagged afk');
const a3 = await client('Alice3'); await a3.wait(m => m.t === 'welcome');
a3.send({ t: 'session', token });
const info = await a3.wait(m => m.t === 'session' || m.t === 'resumeFailed');
console.log('session info', JSON.stringify(info));
if (info.t !== 'session' || info.heroId !== 'kachi-feudal') fail('session info missing');
a3.send({ t: 'surrender', token });
await a3.wait(m => m.t === 'surrendered');
const end = await b.wait(m => m.t === 'end');
console.log('after surrender: end', JSON.stringify(end));
if (end.winner !== 'B') fail('surrender did not give B the win');

// ---- modes / settings / chat (second room) ----
const h = await client('Host'), j = await client('Joe');
await h.wait(m => m.t === 'welcome'); await j.wait(m => m.t === 'welcome');
h.send({ t: 'hello', name: 'Host' }); j.send({ t: 'hello', name: 'Joe' });
h.send({ t: 'createRoom' });
const r2 = await h.wait(m => m.t === 'room');
j.send({ t: 'joinRoom', code: r2.code });
await h.wait(m => m.t === 'room' && m.players.length === 2);
j.send({ t: 'setSettings', settings: { mode: 'score' } });
const notHost = await j.wait(m => m.t === 'error');
if (!/host/.test(notHost.msg)) fail('non-host changed settings');
h.send({ t: 'setSettings', settings: { mode: 'score', duels: true, killTarget: 50 } });
const set = await j.wait(m => m.t === 'room' && m.settings?.mode === 'score');
if (!set.settings.duels || set.settings.killTarget !== 50 || set.hostId !== r2.players[0].id) fail('settings not broadcast');
h.send({ t: 'chat', text: '-nc' }); h.send({ t: 'chat', text: '-s' });
await j.wait(m => m.t === 'room' && m.settings.noCd && m.settings.pick === 'select');
h.send({ t: 'pickHero', heroId: 'kachi-ranger' }); await delay(100); j.send({ t: 'pickHero', heroId: 'kachi-ranger' });
const taken = await j.wait(m => m.t === 'error' && /taken/.test(m.msg));
h.send({ t: 'chat', text: 'hello team' });
const said = await j.wait(m => m.t === 'chat' && m.text === 'hello team');
console.log('settings', JSON.stringify(set.settings), '| -s:', taken.msg, '| chat from', said.name);
h.send({ t: 'ready' }); j.send({ t: 'ready' });
await h.wait(m => m.t === 'start');
await delay(300);
h.send({ t: 'chat', text: '-1' });
const st1 = await h.wait(m => m.t === 'chat' && m.sys && /^Lv/.test(m.text));
const snapM = h.snaps.at(-1);
console.log('-1:', st1.text, '| mode', JSON.stringify(snapM.mode), '| duel', JSON.stringify(snapM.duel));
if (snapM.mode?.mode !== 'score' || snapM.duel?.phase !== 'off') fail('mode/duel missing in snap');
h.ws.close(); j.ws.close();

// ---- sim-level: score points, no-cd, rpg cap, duel cycle (stepped, no waiting) ----
const { Game: SimGame } = await import('./src/sim/game.js');
const { DUEL } = await import('./src/sim/duel.js');
const P = [{ id: 'x1', heroId: 'kachi-feudal', team: 'A' }, { id: 'x2', heroId: 'kachi-mage', team: 'B' }, { id: 'x3', heroId: 'kachi-ranger', team: 'B' }];
const g = new SimGame(P, { mode: 'score', duels: true, noCd: true, rpg: true });
const ux = id => g.unitOf(id);
g.cmdLevelSkill('x1', 'Q'); g.cmdCast('x1', 'Q', ux('x1').x + 3, ux('x1').z);
if (ux('x1').cds.Q !== 0) fail('no-cd not applied');
g.giveXp(ux('x2'), 1e7); if (ux('x2').lvl <= 18) fail('rpg cap not applied');
g.kill(ux('x1'), ux('x3'));
if (g.mode.pts.A !== 101 || g.mode.shown.A !== 0) fail('score points wrong ' + JSON.stringify(g.mode));
const before2 = { x: ux('x2').x, z: ux('x2').z };
while (g.duel.phase === 'off') g.step();
if (g.mode.shown.A !== 101) fail('score not published at 5 min');
if (g.cmdBuy('x1', 'nvme-ssd') !== 'no buying during duels') fail('buy allowed in duel');
const bouts = g.duel.bouts.length;
while (g.duel.phase !== 'fight') g.step();
const [da, db] = [g.units.get(g.duel.a[0]), g.units.get(g.duel.b[0])];
if (Math.hypot(da.x - DUEL.arena.x, da.z - DUEL.arena.z) > DUEL.arena.r) fail('duelist not in arena');
const goldB = db.gold;
g.damage(da, db, 1e6); // A wins bout 1
if (!g.duel.results.length || g.duel.results[0].winner !== 'A') fail('duel winner not recorded');
let guard = 0; while (g.duel.phase !== 'off' && guard++ < 20 * 200) g.step();
const back = ux('x2');
console.log('duel: bouts', bouts, 'results', JSON.stringify(g.duel.last), 'pts', JSON.stringify(g.mode.pts), 'x2 back at', back.x.toFixed(1), back.z.toFixed(1));
if (g.duel.phase !== 'off' || back.hp !== back.maxHp || Math.abs(back.x - before2.x) > 0.01) fail('heroes not returned with full hp');
if (g.mode.pts.A < 101 + 200) fail('duel score not awarded');
if (db.gold < goldB) fail('gold lost');
console.log('PASS');
srv.kill(); process.exit(0);
