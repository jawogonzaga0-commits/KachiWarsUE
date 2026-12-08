// Legends of IT (docs/SPEC-ATTRIBUTES-SHOPS.md 3f10): six original parody bosses, one at a time at a legend spot
// after 12:00, ~4 min apart. Data: shared/src/creeps.js (CREEPS[legend-*].legend, LEGENDS). Units are creeps
// (team 'N') so leash/regen/aggro/3-move sequence come from creeps.js; this file adds the per-boss mechanics.
import { CREEPS, LEGENDS, LEGEND_IDS } from '../shared.js';
import { applyStats } from './creeps.js';
import { cc } from './status.js';
import { dist } from './vec.js';

const DT = (g) => 1 / g.tickRate;
const heroesNear = (g, u, r) => [...g.units.values()].filter(o => !o.creep && o.team !== 'N' && o.state !== 'dead' && dist(o, u) <= r);
const inFight = (u) => !!u.attackTarget && !u.leashing;

export function initLegends(g) { g.legends = { n: 0, idx: 0, spot: 0, nextAt: LEGENDS.firstS, cur: null }; }

function makeUnit(g, kind, camp, x, z, extra = {}) {
  const L = g.legends;
  const u = {
    id: 'L' + ++L.n, owner: null, heroId: kind, team: 'N', creep: true, camp, home: { x, z }, leader: false, tier: camp.tier,
    x, z, rot: 0, lvl: camp.tier, xp: 0, gold: 0, items: [], st: { hp: 0, mp: 0, hpRegen: 0, mpRegen: 0 },
    hp: 0, maxHp: 0, mp: 0, maxMp: 0, state: 'idle', moveTo: null, attackTarget: null, attackTimer: 0,
    cds: { Q: 0, W: 0, E: 0, R: 0 }, respawn: 0, shield: 0, counter: 0, stun: 0, slowT: 0, slowPct: 0, cdr: 0, stack: 0, ...extra,
  };
  applyStats(g, u);
  g.units.set(u.id, u);
  return u;
}

// Spawn the next legend in the rotation (exported for tests: spawnLegend(g, kind?, spotIdx?)).
export function spawnLegend(g, kind, spotIdx) {
  const L = g.legends;
  kind ??= LEGEND_IDS[L.idx++ % LEGEND_IDS.length];
  const spot = LEGENDS.spots[(spotIdx ?? L.spot++) % LEGENDS.spots.length];
  const camp = { id: spot.id + '-' + L.n, zone: 'legend', tier: 5, x: spot.x, z: spot.z, leash: 12, leashR: 18, spawns: [kind] };
  const u = makeUnit(g, kind, camp, spot.x, spot.z, { legend: CREEPS[kind].legend, spawnAt: g.time, lt: {} });
  const lg = u.legend, t = u.lt;
  t.drone = lg.droneCd * 0.5; t.distort = lg.distortCd; t.soon = 3; t.sale = lg.saleCd * 0.6; t.popup = lg.popupCd * 0.5;
  t.update = lg.updateCd * 0.7; t.dive = lg.diveCd * 0.6; t.bubble = lg.bubbleS; t.feature = lg.featureCd * 0.6;
  L.cur = { main: u, camp };
  g.fx.push({ kind: 'legend-spawn', id: u.id, heroId: kind, name: u.def.name, x: u.x, z: u.z });
  g.fx.push({ kind: 'announce', text: 'A LEGEND APPEARS', sub: u.def.name, legend: 1, ping: 1, x: u.x, z: u.z });
  return u;
}

const campUnits = (g, camp) => [...g.units.values()].filter(o => o.camp === camp);

// Once a tick (game.step): rotation, despawn of an ignored legend, cleanup after the fight.
export function stepLegends(g) {
  const L = g.legends; if (!L) return;
  const c = L.cur;
  if (!c) { if (g.time >= L.nextAt) spawnLegend(g); return; }
  const live = campUnits(g, c.camp).filter(o => o.state !== 'dead');
  const bossesLive = live.some(o => o.legend || o.heroId === 'legend-penguin-fork');
  if (!bossesLive) { // fallen (main + forks): clean up after the death animation
    c.doneAt ??= g.time;
    if (g.time - c.doneAt >= LEGENDS.cleanupS) end(g, c);
    return;
  }
  const m = c.main;
  if (m.state !== 'dead' && !inFight(m) && m.hp >= m.maxHp * 0.98 && g.time - m.spawnAt >= LEGENDS.stayS) { // nobody came: it leaves
    g.fx.push({ kind: 'legend-leave', id: m.id, name: m.def.name, x: m.x, z: m.z });
    end(g, c);
  }
}
function end(g, c) {
  for (const o of campUnits(g, c.camp)) g.units.delete(o.id);
  g.legends.cur = null; g.legends.nextAt = g.time + LEGENDS.everyS;
}

function summon(g, u, kind, n, max, extra) {
  const have = campUnits(g, u.camp).filter(o => o.heroId === kind && o.state !== 'dead').length;
  const out = [];
  for (let i = 0; i < Math.min(n, max - have); i++) {
    const a = Math.random() * Math.PI * 2;
    const m = makeUnit(g, kind, u.camp, u.x + Math.sin(a) * 2.5, u.z + Math.cos(a) * 2.5, extra);
    m.home = { x: u.camp.x + Math.sin(a) * 2.5, z: u.camp.z + Math.cos(a) * 2.5 };
    m.attackTarget = u.attackTarget; out.push(m);
    g.fx.push({ kind: 'legend-summon', id: m.id, by: u.id, heroId: kind, x: m.x, z: m.z });
  }
  return out;
}

const BUBBLES = [
  { text: 'TO THE MOON!', self: 'dmg' }, { text: 'FUNDING SECURED!', self: 'heal' },
  { text: 'BETA AUTOPILOT!', foe: 'slow' }, { text: 'POSTING AT 3 AM!', foe: 'silence' },
];

// Per tick for a living legend (from creepStep, after aura stats). Returns true when it must not act normally.
export function legendStep(g, u) {
  const lg = u.legend, t = u.lt, dt = DT(g), T = g.time, fight = inFight(u);
  for (const k in t) if (typeof t[k] === 'number') t[k] -= dt;
  switch (lg.kind) {
    case 'gpu': { // armour stacks from hits (decay when not hit), Founders Edition drones
      if ((u.armorStacks || 0) > 0 && T - (u.lastStackAt || 0) >= lg.decayS && t.decay <= 0) { u.armorStacks--; t.decay = lg.decayS; }
      u.st.armor += (u.armorStacks || 0) * lg.armorPerHit;
      if (fight && t.drone <= 0) { t.drone = lg.droneCd; summon(g, u, 'legend-founders-drone', lg.drones, lg.maxDrones); g.fx.push({ kind: 'legend-banner', id: u.id, text: 'FOUNDERS EDITION!', x: u.x, z: u.z }); }
      return false;
    }
    case 'turtleneck': {
      if (u.fakeUntil) { // lying "dead"
        if (T < u.fakeUntil) { u.cswing = null; u.state = 'idle'; return true; }
        u.fakeUntil = 0; u.form = 2; u.state = 'idle';
        u.hp = u.maxHp * lg.reviveHpPct; u.baseDmg *= lg.form2Dmg; u.st.speed = u.def.speed * lg.form2Speed;
        g.fx.push({ kind: 'legend-revive', id: u.id, text: 'ONE MORE THING…', x: u.x, z: u.z });
        return true;
      }
      if (u.form === 2) {
        u.st.speed = u.def.speed * lg.form2Speed;
        if (fight && t.distort <= 0) { // Reality Distortion: AoE + silence
          t.distort = lg.distortCd;
          g.fx.push({ kind: 'aoe', x: u.x, z: u.z, r: lg.distortR, id: u.id, legend: 'distort' });
          g.fx.push({ kind: 'legend-banner', id: u.id, text: 'REALITY DISTORTION!', x: u.x, z: u.z });
          for (const e of g.enemies(u)) if (dist(e, u) <= lg.distortR) { g.damage(u, e, lg.distortDmg); cc(g, e, 'silence', lg.distortSilence); }
        }
      }
      return false;
    }
    case 'steam': {
      if (fight && t.soon <= 0) { t.soon = lg.soonCd; g.fx.push({ kind: 'legend-soon', id: u.id, text: 'PART THREE: COMING SOON™', x: u.x, z: u.z }); } // shown, never cast (joke)
      if (fight && t.sale <= 0) { t.sale = lg.saleCd; u.saleUntil = T + lg.saleS; g.fx.push({ kind: 'legend-sale', id: u.id, text: 'SUMMER SALE!', r: lg.saleR, dur: lg.saleS, x: u.x, z: u.z }); }
      if (u.saleUntil > T) { // drain gold of heroes in range into the boss's bounty
        const tick = Math.floor(T) !== Math.floor(T - dt);
        for (const h of heroesNear(g, u, lg.saleR)) {
          const amt = Math.min(h.gold, lg.saleGoldPerS * dt); h.gold -= amt; u.saleBank = (u.saleBank || 0) + amt;
          (u.saleTaken ??= {})[h.id] = (u.saleTaken[h.id] || 0) + amt;
          if (tick && u.saleTaken[h.id] >= 1) { g.fx.push({ kind: 'legend-drain', id: h.id, by: u.id, amt: Math.round(u.saleTaken[h.id]), x: h.x, z: h.z }); u.saleTaken[h.id] = 0; }
        }
      }
      return false;
    }
    case 'window': {
      if (u.chan) { // "Update & Restart": 2 s progress bar; interrupted by a stun or big burst
        const c = u.chan;
        if (u.stun > 0 || c.hp0 - u.hp >= u.maxHp * lg.interruptPct) {
          u.chan = null; g.fx.push({ kind: 'legend-interrupt', id: u.id, text: 'UPDATE FAILED', x: u.x, z: u.z }); return u.stun > 0;
        }
        if (T >= c.until) {
          u.chan = null;
          g.fx.push({ kind: 'legend-update', id: u.id, text: 'RESTARTING…', r: lg.updateR, x: u.x, z: u.z });
          for (const e of g.enemies(u)) if (!e.creep && dist(e, u) <= lg.updateR) cc(g, e, 'stun', lg.updateStun);
        }
        return true;
      }
      if (fight && t.popup <= 0) { t.popup = lg.popupCd; summon(g, u, 'legend-popup', lg.popups, lg.maxPopups); g.fx.push({ kind: 'legend-banner', id: u.id, text: 'POP-UP BLOCKER NOT FOUND', x: u.x, z: u.z }); }
      if (fight && t.update <= 0 && !(u.stun > 0) && heroesNear(g, u, lg.updateR).length) {
        t.update = lg.updateCd; u.chan = { until: T + lg.updateS, hp0: u.hp }; u.cswing = null;
        g.fx.push({ kind: 'legend-channel', id: u.id, text: 'UPDATE & RESTART', dur: lg.updateS, r: lg.updateR, x: u.x, z: u.z });
        return true;
      }
      return false;
    }
    case 'rocket': {
      if (u.bubbleUntil > T) u.st.attackDmg *= 1.3;
      if (t.bubble <= 0) { // random speech-bubble buff/debuff every 8 s
        t.bubble = lg.bubbleS;
        const b = BUBBLES[Math.floor(Math.random() * BUBBLES.length)];
        if (b.self === 'dmg') u.bubbleUntil = T + 5;
        if (b.self === 'heal') u.hp = Math.min(u.maxHp, u.hp + u.maxHp * 0.04);
        for (const e of b.foe ? heroesNear(g, u, 9) : []) {
          if (b.foe === 'slow') { e.slowPct = Math.max(e.slowPct || 0, 0.35); e.slowT = Math.max(e.slowT || 0, 2.5); } else cc(g, e, 'silence', 1.5);
        }
        g.fx.push({ kind: 'legend-bubble', id: u.id, text: b.text, good: b.self ? 1 : 0, x: u.x, z: u.z });
      }
      if (u.dive) { // telegraphed dive-bomb
        if (u.stun > 0) { u.dive = null; return false; }
        if (T < u.dive.at) return true;
        const d = u.dive; u.dive = null; u.x = d.x; u.z = d.z;
        g.fx.push({ kind: 'legend-dive-hit', id: u.id, r: lg.diveR, x: d.x, z: d.z });
        for (const e of g.enemies(u)) if (dist(e, d) <= lg.diveR) { g.damage(u, e, u.st.attackDmg * lg.diveMul); cc(g, e, 'knockup', 0.5); }
        return true;
      }
      if (fight && t.dive <= 0 && !(u.stun > 0)) {
        const tg = heroesNear(g, u, lg.diveRange).filter(h => dist(h, u.camp) <= u.camp.leashR);
        if (tg.length) {
          const h = tg[Math.floor(Math.random() * tg.length)];
          t.dive = lg.diveCd; u.dive = { x: h.x, z: h.z, at: T + lg.diveWarnS }; u.cswing = null;
          g.fx.push({ kind: 'legend-dive', id: u.id, r: lg.diveR, ms: lg.diveWarnS * 1000, x: h.x, z: h.z });
          return true;
        }
      }
      return false;
    }
    case 'penguin': {
      if (fight && t.feature <= 0) { t.feature = lg.featureCd; u.featureUntil = T + lg.featureS; g.fx.push({ kind: 'legend-banner', id: u.id, text: "NOT A BUG, IT'S A FEATURE", x: u.x, z: u.z }); }
      if (!u.forked && u.hp <= u.maxHp * lg.forkAt) {
        u.forked = true;
        const f = summon(g, u, 'legend-penguin-fork', lg.forks, lg.forks);
        for (const m of f) { m.maxHp = m.hp = Math.round(u.maxHp * lg.forkHpPct); m.baseDmg = u.baseDmg * lg.forkDmgPct; m.st.attackDmg = m.baseDmg; }
        g.fx.push({ kind: 'legend-fork', id: u.id, ids: f.map(m => m.id), text: 'git fork', x: u.x, z: u.z });
      }
      return false;
    }
  }
  return false;
}

// damageRaw hook (after hp loss): GPU King armour stacks, Penguin reflect.
export function legendHurt(g, u, src, amount) {
  const lg = u.legend;
  if (lg.kind === 'gpu' && src && !src.creep) {
    if (g.time - (u.lastStackAt || -9) >= 0.25) { u.armorStacks = Math.min(lg.maxStacks, (u.armorStacks || 0) + 1); u.lastStackAt = g.time; u.lt.decay = lg.decayS; }
  } else if (lg.kind === 'penguin' && u.featureUntil > g.time && src && !src.creep && src.state !== 'dead' && !g.inReflect) {
    g.inReflect = true; g.damageRaw(u, src, amount * lg.reflectPct, 'magic'); g.inReflect = false;
    g.fx.push({ kind: 'legend-reflect', id: u.id, target: src.id, x: src.x, z: src.z });
  }
}
// kill hook: Turtleneck Visionary fake-dies once. Returns true when the kill is cancelled.
export function legendLethal(g, u) {
  if (u.legend.kind !== 'turtleneck' || u.revived) return false;
  u.revived = true; u.hp = 1; u.fakeUntil = g.time + u.legend.fakeS; u.attackTarget = null; u.cswing = null; u.chan = null;
  g.fx.push({ kind: 'legend-fake-death', id: u.id, name: u.def.name, x: u.x, z: u.z });
  return true;
}
export const legendInvuln = (g, u) => !!(u.legend && u.fakeUntil); // until the revive is processed

// onCreepKilled hook (main legend only): team gold + XP for every hero of the killer's team, plus the Summer Sale bank.
export function legendKilled(g, killer, victim) {
  const r = LEGENDS.teamReward, team = [...g.units.values()].filter(o => !o.creep && o.team === killer.team);
  for (const a of team) { a.gold += r.gold; g.giveXp(a, r.xp); }
  if (victim.saleBank) killer.gold += Math.round(victim.saleBank);
  g.fx.push({ kind: 'boss-kill', team: killer.team, name: victim.def.name, x: victim.x, z: victim.z, id: victim.id, legend: 1, gold: r.gold, xp: r.xp });
  for (const o of campUnits(g, victim.camp)) if (o !== victim && o.state !== 'dead' && o.heroId !== 'legend-penguin-fork') { o.state = 'dead'; o.hp = 0; g.fx.push({ kind: 'death', id: o.id, x: o.x, z: o.z }); } // summons pop with their master
}

export function legendSnap(g, u) {
  const o = {}, T = g.time;
  if (u.legend.kind === 'rocket') o.air = u.legend.hover;
  if (u.armorStacks) o.stk = u.armorStacks;
  if (u.form) o.form = u.form;
  if (u.fakeUntil > T) o.fake = 1;
  if (u.chan) o.chan = Math.round((1 - (u.chan.until - T) / u.legend.updateS) * 100) / 100;
  if (u.saleUntil > T) o.sale = 1;
  if (u.featureUntil > T) o.feat = 1;
  if (u.dive) o.dive = [Math.round(u.dive.x * 10) / 10, Math.round(u.dive.z * 10) / 10];
  return { lg: o };
}

// Capture/QA only (KA_TEST_LEGENDS=1): every legend at its own spot, Penguin already forked, a legendary drop on the ground.
export const TEST_SPOTS = [[40, 80], [80, 40], [62, 100], [100, 62], [20, 64], [64, 20]];
export function testLegends(g) {
  g.legends.nextAt = 1e9;
  LEGEND_IDS.forEach((k, i) => {
    const u = spawnLegend(g, k, 0), [x, z] = TEST_SPOTS[i];
    Object.assign(u, { x, z, home: { x, z } }); Object.assign(u.camp, { x, z });
    if (u.legend.kind === 'penguin') u.hp = u.maxHp * 0.45;
  });
  import('./inventory.js').then(({ dropComponent }) => { const h = [...g.units.values()].find(o => !o.creep); const L = [...g.units.values()].find(o => o.legend); if (h && L) dropComponent(g, h, { ...L, x: 36, z: 76 }); });
}
