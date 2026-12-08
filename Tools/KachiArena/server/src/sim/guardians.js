// Base Guardians: high-HP ranged defenders. Target priority: enemy hero hitting an allied hero in range > closest enemy hero/summon.
// Damage ramps on the same target. Own team can never hurt it; enemies only through the siege rules (shared/src/guardians.js). Ignore neutral creeps.
import { GUARDIAN as G, GUARDIAN_SPOTS, siegeProfile } from '@kachi/shared/src/guardians.js';
import { ITEMS } from '@kachi/shared/src/items.js';
import { dist } from './vec.js';

export function spawnGuardians(g) {
  for (const s of GUARDIAN_SPOTS) g.units.set(s.id, {
    id: s.id, owner: null, guardian: true, creep: true, heroId: 'guardian', team: s.team, home: { x: s.x, z: s.z },
    x: s.x, z: s.z, rot: 0, lvl: 10, hp: G.hp, maxHp: G.hp, mp: 0, maxMp: 0, state: 'idle', attackTimer: 0, attackTarget: null,
    def: { name: G.name, size: 'boss', radius: G.radius, attackCd: G.attackCd }, st: { armor: G.armor, magicResist: 0.6, attackDmg: G.dmg, attackRange: G.range, attackCd: G.attackCd, speed: 0 },
    items: [], cds: {}, stun: 0, slowT: 0, slowPct: 0, respawn: 0, shield: 0, counter: 0,
  });
}
// Own team (or a source-less hit on a statue) never damages it.
export const guardianImmune = (g, u, src) => !!u.guardian && (!src || src.team === u.team);
const enemyHeroesNear = (g, u) => [...g.units.values()].filter(o => !o.creep && o.team !== u.team && o.state !== 'dead' && dist(o, u) <= G.range);
// Siege rules: returns the adjusted { amount, type } or null when nothing lands.
export function guardianHit(g, src, u, amount, type) {
  if (guardianImmune(g, u, src)) return null;
  const hero = src;
  const p = siegeProfile(hero.items, ITEMS);
  amount *= p.mul;
  if (p.endgame < G.crowdFree) amount /= Math.max(1, enemyHeroesNear(g, u).length);
  if (type === 'magic') { amount *= 1 - G.magicResist; type = 'true'; } // 70% magic resist (over the hero 60% cap)
  else if (p.breaker && type === 'physical') type = 'true';            // Siege Breaker pierces the statue's armor
  u.lastSiegedAt = g.time; (u.hitBy ??= {})[src.id] = g.time;
  return { amount, type };
}

const isTarget = (o, u) => o.team !== u.team && o.team !== 'N' && !o.guardian && o.state !== 'dead' && !(o.creep && !o.summon);
function pick(g, u) {
  const inR = [...g.units.values()].filter(o => isTarget(o, u) && dist(o, u) <= G.range);
  if (!inR.length) return null;
  const sieger = inR.filter(o => o.attackTarget === u.id || (u.hitBy?.[o.id] ?? -1e9) > g.time - 2).sort((a, b) => dist(a, u) - dist(b, u))[0]; // 360 deg, no line-of-sight: whoever hits the statue is shot first
  if (sieger) return sieger;
  const aggressor = inR.find(o => o.attackTarget && g.units.get(o.attackTarget)?.team === u.team && !g.units.get(o.attackTarget)?.creep);
  if (aggressor) return aggressor;
  const cur = u.attackTarget && inR.find(o => o.id === u.attackTarget);
  return cur || inR.sort((a, b) => dist(a, u) - dist(b, u))[0];
}

export function stepGuardian(g, u, DT) {
  if (u.state === 'dead') {
    if ((u.respawn -= DT) <= 0) Object.assign(u, { hp: u.maxHp, state: 'idle', x: u.home.x, z: u.home.z, ramp: 0 });
    return;
  }
  const idle = g.time - (u.lastSiegedAt ?? -1e9) > G.idleAfterS && !enemyHeroesNear(g, u).length;
  u.hp = Math.min(u.maxHp, u.hp + u.maxHp * (idle ? G.idleRegenPct : G.regenPct) * DT);
  u.attackTimer = Math.max(0, u.attackTimer - DT);
  if (u.gswing) { // wind-up -> fire at the attack point
    const t = g.units.get(u.gswing.t);
    if (!t || t.state === 'dead' || dist(t, u) > G.range + 2) { u.gswing = null; g.fx.push({ kind: 'atkCancel', id: u.id }); return; }
    u.rot = Math.atan2(t.x - u.x, t.z - u.z);
    if ((u.gswing.left -= DT) > 0) return;
    const pid = 'g' + (++g.projSeq), dmg = G.dmg * (1 + (u.ramp || 0));
    g.gprojs ??= []; g.gprojs.push({ pid, u, t, x: u.x, z: u.z, dmg });
    g.fx.push({ kind: 'proj', pid, id: u.id, target: t.id, x: u.x, z: u.z, speed: G.projSpeed, big: 1 });
    u.gswing = null;
    return;
  }
  const t = pick(g, u);
  if (!t) { u.attackTarget = null; u.state = 'idle'; u.ramp = 0; return; }
  if (t.id !== u.attackTarget) u.ramp = 0;
  u.attackTarget = t.id; u.state = 'attack'; u.rot = Math.atan2(t.x - u.x, t.z - u.z);
  if (u.attackTimer > 0) return;
  u.attackTimer = G.attackCd; u.gswing = { t: t.id, left: G.pointS };
  g.fx.push({ kind: 'atk', id: u.id, target: t.id, idx: 0, ranged: true, creep: 1, pointMs: Math.round(G.pointS * 1000), x: u.x, z: u.z, x2: t.x, z2: t.z });
}

// Move guardian projectiles; on arrival deal damage (fx 'hit' comes from g.damage) and ramp.
export function stepGuardianProjs(g, DT) {
  if (!g.gprojs?.length) return;
  g.gprojs = g.gprojs.filter(p => {
    if (p.t.state === 'dead') { g.fx.push({ kind: 'projEnd', pid: p.pid }); return false; }
    const d = dist(p, p.t), s = G.projSpeed * DT;
    if (d > s + 0.5) { p.x += (p.t.x - p.x) / d * s; p.z += (p.t.z - p.z) / d * s; return true; }
    g.damage(p.u, p.t, p.dmg); g.fx.push({ kind: 'projEnd', pid: p.pid });
    p.u.ramp = siegeProfile(p.t.items, ITEMS).breaker ? 0 : Math.min(G.rampMax, (p.u.ramp || 0) + G.ramp); // BIOS-lock sustain: no ramp on a Siege Breaker
    return false;
  });
}

export function guardianKilled(g, u, killer) {
  u.respawn = G.respawnS; u.gswing = null; u.ramp = 0; g.fx.push({ kind: 'guardian-down', team: u.team, x: u.x, z: u.z, id: u.id });
  const team = killer?.team && killer.team !== u.team ? killer.team : u.team === 'A' ? 'B' : 'A';
  for (const h of g.units.values()) if (!h.creep && h.team === team) { h.gold += G.reward.gold; g.giveXp(h, G.reward.xp); }
  g.fx.push({ kind: 'announce', team, text: 'STATUE DESTROYED', sub: `+${G.reward.gold} G each`, legend: 1, x: u.x, z: u.z });
}
