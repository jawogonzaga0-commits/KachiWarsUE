// Neutral creeps (team 'N'): tiered camps, time scaling, abilities, leader auras, boss rewards,
// and the top-arena evolving bosses. Data lives in shared/src/creeps.js.
import { CREEPS, CAMPS, ZONES, LEVEL_UP_PCT, BOSS_MILESTONE, isBossDef, creepScale as timeScale, EVOLVE_CHAIN, EVOLVE } from '../shared.js';

// Centre zone creeps gain up to 3 levels over the match (on top of global time scaling).
const zoneLevels = (camp, t) => (ZONES[camp.zone]?.levelUps || []).filter(s => t >= s).length;
const creepScale = (t, camp) => timeScale(t) * (1 + LEVEL_UP_PCT * zoneLevels(camp, t));
import { dist } from './vec.js';
import { legendStep, legendKilled } from './legends.js';

// Passive neutrals (owner 5 Dec): a camp that is not fighting. Hero idle auto-acquire and attack-move skip these,
// so walking past a camp never pulls it; right-click (attack order) or abilities still start the fight.
export const calmNeutral = (e) => e.team === 'N' && e.creep && !e.attackTarget;
// WC3-style leash (docs/CREEPS.md): radius from the camp centre by tier; boss camps 18.
export const leashOf = (camp) => camp.leashR ??= (camp.spawns.some(k => isBossDef(CREEPS[k]) || CREEPS[k]?.size === 'boss') ? 18 : ({ 1: 12, 2: 14 }[camp.tier] || 16));
const RETURN_SPEED = 1.35, CALM_S = 3;
const leashCamp = (g, camp) => { for (const m of g.units.values()) if (m.creep && m.camp === camp && m.state !== 'dead') { m.attackTarget = null; m.cswing = null; if (dist(m, m.home) > 0.5) m.leashing = true; } };

// (Re)apply a creep's stats for its kind, the match time and its evolve stack.
export function applyStats(g, u) {
  const c = CREEPS[u.heroId], k = creepScale(g.time, u.camp) * Math.pow(1 + EVOLVE.hpDmgPct, u.stack || 0);
  u.def = c;
  u.maxHp = Math.round(c.hp * k); u.hp = u.maxHp;
  u.baseDmg = c.dmg * k; u.baseArmor = (c.armor || 0) + EVOLVE.armor * (u.stack || 0);
  u.reward = 1 + EVOLVE.rewardPct * (u.stack || 0);
  u.lvl = u.camp.tier + zoneLevels(u.camp, g.time) + (u.stack || 0);
  Object.assign(u.st, { speed: c.speed, attackRange: c.attackRange, attackDmg: u.baseDmg, attackCd: c.attackCd, armor: u.baseArmor });
  u.abT = c.ability ? c.ability.cd * 0.5 : 0;
}

export function spawnCreeps(g) {
  let n = 0;
  for (const camp of CAMPS) camp.spawns.forEach((type, i) => {
    const many = camp.spawns.length > 1, a = (i / camp.spawns.length) * Math.PI * 2;
    const home = { x: camp.x + Math.sin(a) * 2 * many, z: camp.z + Math.cos(a) * 2 * many };
    const u = {
      id: 'c' + ++n, owner: null, heroId: type, team: 'N', creep: true, camp, home, leader: i === 0, tier: camp.tier,
      x: home.x, z: home.z, rot: 0, lvl: camp.tier, xp: 0, gold: 0, items: [], st: { hp: 0, mp: 0, hpRegen: 0, mpRegen: 0 },
      hp: 0, maxHp: 0, mp: 0, maxMp: 0, state: 'idle', moveTo: null, attackTarget: null, attackTimer: 0,
      cds: { Q: 0, W: 0, E: 0, R: 0 }, respawn: 0, shield: 0, counter: 0, stun: 0, slowT: 0, slowPct: 0, cdr: 0,
      stack: 0, stage: camp.evolve != null ? camp.evolve : undefined,
    };
    applyStats(g, u);
    g.units.set(u.id, u);
  });
}

const mates = (g, u) => [...g.units.values()].filter(o => o.creep && o.camp === u.camp && o.state !== 'dead');

function useAbility(g, u, t) {
  const ab = u.def.ability;
  if (!ab || (u.abT -= 1 / g.tickRate) > 0) return;
  u.abT = ab.cd;
  const k = creepScale(g.time, u.camp) * Math.pow(1 + EVOLVE.hpDmgPct, u.stack || 0);
  if (ab.kind === 'heal') {
    const m = mates(g, u).reduce((b, o) => (!b || o.hp / o.maxHp < b.hp / b.maxHp ? o : b), null);
    if (m) { m.hp = Math.min(m.maxHp, m.hp + m.maxHp * ab.pct); g.fx.push({ kind: 'heal', x: m.x, z: m.z, id: m.id }); }
    return;
  }
  const hit = ab.kind === 'aoe' ? g.enemies(u).filter(e => dist(e, u) <= ab.r) : [t];
  g.fx.push({ kind: ab.kind === 'aoe' ? 'aoe' : 'attack', x: u.x, z: u.z, x2: t.x, z2: t.z, r: ab.r, id: u.id });
  for (const e of hit) {
    if (ab.dmg) g.damage(u, e, ab.dmg * k);
    const stun = ab.kind === 'stun' ? ab.dur : ab.stun;
    if (stun) e.stun = Math.max(e.stun || 0, stun);
    const sp = ab.kind === 'slow' ? ab.pct : ab.slowPct;
    if (sp) { e.slowPct = Math.max(e.slowPct || 0, sp); e.slowT = Math.max(e.slowT || 0, ab.dur || ab.slowS); }
  }
}

export function creepStep(g, u) {
  if (u.state === 'dead') {
    u.respawn -= 1 / g.tickRate;
    if (u.respawn <= 0) {
      Object.assign(u, { x: u.home.x, z: u.home.z, state: 'idle', attackTarget: null, leashing: false, stun: 0, slowT: 0, slowPct: 0 });
      applyStats(g, u); // picks up time scaling (and evolved kind)
      if (u.def.evolving) g.fx.push({ kind: 'boss-evolve', name: u.def.name, stage: u.stage, stack: u.stack, x: u.x, z: u.z, id: u.id });
    }
    return;
  }
  // leader aura: living leader buffs camp-mates
  const lead = !u.leader && [...g.units.values()].find(o => o.creep && o.camp === u.camp && o.leader);
  const aura = lead && lead.state !== 'dead' && lead.def.aura;
  u.st.attackDmg = u.baseDmg * (1 + (aura ? aura.dmg : 0)) * (1 + 0.1 * (u.enrage || 0));
  u.st.armor = u.baseArmor + (aura ? aura.armor : 0);
  if (u.legend && legendStep(g, u)) return; // Legends of IT mechanics (legends.js); true = busy (channel, dive, fake death)
  if (u.stun > 0) { u.cswing = null; return; }
  if (u.cswing) { // wind-up -> attack point (damage), like heroes' swing
    const sw = u.cswing, tt = g.units.get(sw.t);
    if (!tt || tt.state === 'dead' || u.leashing || dist(u, tt) > sw.reach + 1.5) { u.cswing = null; g.fx.push({ kind: 'atkCancel', id: u.id }); }
    else { u.rot = Math.atan2(tt.x - u.x, tt.z - u.z); if (--sw.ticks <= 0) { u.cswing = null; landSwing(g, u, tt, sw); } return; }
  }
  // out of combat near its spot: slow regen (2%/s small, 1%/s elite/boss), only if no hero hit it for CALM_S
  const big = isBossDef(u.def) || u.def.size === 'boss' || u.def.elite;
  if (!u.attackTarget && dist(u, u.home) <= 3 && g.time - (u.lastHurt || -99) >= CALM_S && u.hp < u.maxHp) {
    u.hp = Math.min(u.maxHp, u.hp + u.maxHp * (big ? 0.01 : 0.02) / g.tickRate);
    if (u.hp >= u.maxHp) u.enrage = 0;
  }
  if (u.leashing) { // walk home a bit faster than normal; no heal on arrival (regen above)
    const sp = u.st.speed; u.st.speed = sp * RETURN_SPEED;
    const home = g.moveToward(u, u.home, 0.3); u.st.speed = sp;
    if (home) { u.leashing = false; u.state = 'idle'; } else u.state = 'move';
    return;
  }
  let t = u.attackTarget && g.units.get(u.attackTarget);
  if (t && t.state === 'dead') { u.attackTarget = null; t = null; if (dist(u, u.home) > 0.5) { u.leashing = true; return; } }
  if (t && dist(u, u.camp) > leashOf(u.camp)) { // pulled past the leash: whole camp walks home
    if (isBossDef(u.def)) u.enrage = Math.min(3, (u.enrage || 0) + 1); // bosses resist kiting: +10% dmg per pull
    leashCamp(g, u.camp); return;
  }
  // owner 5 Dec: neutral monsters (incl. bosses and legends) are PASSIVE: no proximity aggro. They only fight back when
  // they or a camp-mate are attacked (creepAggro on hit); legend scripted moves only run while they have a target.
  if (!t) { u.state = 'idle'; return; }
  u.attackTarget = t.id; u.state = 'attack';
  const reach = u.st.attackRange + (u.def.radius || 0.8); // big bodies are pushed apart by collision
  if (dist(u, t) > reach) { g.moveToward(u, t, reach - 0.2); return; }
  u.rot = Math.atan2(t.x - u.x, t.z - u.z);
  useAbility(g, u, t);
  if (u.state === 'dead' || t.state === 'dead') return;
  if (u.attackTimer <= 0) {
    u.attackTimer = u.st.attackCd;
    g.fx.push({ kind: 'attack', x: u.x, z: u.z, x2: t.x, z2: t.z, id: u.id });
    const big = isBossDef(u.def) || u.def.size === 'boss';
    const ticks = Math.max(1, Math.round(u.st.attackCd * (big ? 0.45 : 0.3) * g.tickRate)); // attack point
    const idx = u.def.seq3 ? (u.seq = ((u.seq ?? -1) + 1) % 3) : 0; // legends: 3-move attack sequence
    u.cswing = { t: t.id, ticks, reach, idx };
    g.fx.push({ kind: 'atk', id: u.id, target: t.id, idx, ranged: u.st.attackRange > 4, creep: 1, pointMs: Math.round(ticks / g.tickRate * 1000), x: u.x, z: u.z, x2: t.x, z2: t.z });
  }
}

// Attack point: 3rd move of a legend sequence hits 1.6x and splashes 50% around the target (r 2.5).
function landSwing(g, u, tt, sw) {
  if (sw.idx !== 2) return g.damage(u, tt, u.st.attackDmg);
  g.damage(u, tt, u.st.attackDmg * 1.6);
  g.fx.push({ kind: 'aoe', x: tt.x, z: tt.z, r: 2.5, id: u.id });
  for (const e of g.enemies(u)) if (e !== tt && dist(e, tt) <= 2.5) g.damage(u, e, u.st.attackDmg * 0.5);
}

// Called when a creep is hit (or spots a hero): it and its camp mates aggro together.
export function creepAggro(g, creep, src) {
  if (!src || src.team === 'N' || !creep.camp) return;
  creep.lastHurt = g.time;
  if (dist(src, creep.camp) > leashOf(creep.camp) + 2) return; // can't be lured beyond the leash limit
  for (const u of g.units.values()) if (u.creep && u.camp === creep.camp && u.state !== 'dead' && (u.leashing ? u === creep : !u.attackTarget)) { u.leashing = false; u.attackTarget = src.id; } // re-aggro while returning (WC3)
}

// Called from Game.kill for creep victims. Returns {xp, gold} for the normal payout.
export function onCreepKilled(g, killer, victim, near) {
  const d = victim.def, z = ZONES[victim.camp.zone] || {}, mul = (victim.reward || 1) * creepScale(g.time, victim.camp);
  const out = { xp: d.xp * mul * (z.xpMul ?? 1), gold: Math.round(d.gold * mul * (z.goldMul ?? 1)) };
  if (isBossDef(d)) { // team boss milestone: title + teleport
    g.bossKills ??= { A: 0, B: 0 };
    if (++g.bossKills[killer.team] === BOSS_MILESTONE.kills) {
      for (const a of g.units.values()) if (!a.creep && a.team === killer.team) { a.title = BOSS_MILESTONE.title; a.canTeleport = true; }
      g.fx.push({ kind: 'milestone', team: killer.team, title: BOSS_MILESTONE.title, x: victim.x, z: victim.z });
    }
  }
  const buff = (list, r) => { for (const a of list) { a.buffDmg = r.buffDmg; a.buffUntil = g.time + r.buffS; } };
  if (victim.legend) legendKilled(g, killer, victim); // Legends of IT: team gold + XP (legends.js)
  else if (d.teamReward) { // centre boss: whole team gold + buff
    const team = [...g.units.values()].filter(o => !o.creep && o.team === killer.team);
    for (const a of team) a.gold += d.teamReward.gold;
    buff(team, d.teamReward);
    g.fx.push({ kind: 'boss-kill', team: killer.team, name: d.name, x: victim.x, z: victim.z, id: victim.id });
  } else if (d.reward) buff([killer, ...near], d.reward);
  if (d.evolving) { // next kind in the chain, one stack stronger
    victim.stack = (victim.stack || 0) + 1;
    victim.stage = (victim.stage + 1) % EVOLVE_CHAIN.length;
    victim.heroId = EVOLVE_CHAIN[victim.stage];
    victim.respawn = Math.min(EVOLVE.respawnMaxS, EVOLVE.respawnMinS + 10 * victim.stack);
  }
  return out;
}
