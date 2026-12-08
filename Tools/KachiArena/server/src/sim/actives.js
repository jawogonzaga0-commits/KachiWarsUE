// WC3/DotA-style orders (attack target, attack-move, hold) and active items (C2S useItem).
// game.js calls stepOrder() each tick before plain move/auto-attack, and activesSnap() in the snapshot.
import { ITEMS } from '@kachi/shared/src/items.js';
import { MAP_SIZE } from '../shared.js';
import { autoAttack, applyActive, spendCharge, untargetable } from './items.js';
import { BASES } from '../shared.js';
import { dist, clamp } from './vec.js';
import { isWatcher } from './duel.js';
import { calmNeutral } from './creeps.js';

const findUnit = (g, id) => g.units.get(id) ?? [...g.units.values()].find((v) => String(v.id) === String(id));
const ready = (g, pid) => { const u = g.unitOf(pid); return u && u.state !== 'dead' && !isWatcher(g, u) ? u : null; };

// ---- orders: C2S attack / attackMove / hold ----
export function handleOrder(g, pid, m) {
  const u = ready(g, pid); if (!u) return null;
  if (m.t === 'attack') {
    const t = findUnit(g, m.targetId);
    if (!t || t.team === u.team || t.state === 'dead' || untargetable(g, u.team, t)) return 'attack an enemy or creep';
    u.order = { kind: 'attack', targetId: t.id };
  } else if (m.t === 'attackMove') u.order = { kind: 'amove', x: clamp(m.x, 0, MAP_SIZE), z: clamp(m.z, 0, MAP_SIZE) };
  else if (m.t === 'hold') u.order = { kind: 'hold' };
  u.moveTo = null; u.attackTarget = null;
  return null;
}

function nearestEnemy(g, u, range) {
  let t = null, best = range;
  for (const e of g.enemies(u)) { if (calmNeutral(e)) continue; const d = dist(u, e) + (e.creep ? 3 : 0); if (d <= best) { best = d; t = e; } } // prefer heroes
  return t;
}
// Chase (unless holding) and swing. Same swing rules as game.js auto-attack.
function swing(g, u, t, chase) {
  u.attackTarget = t.id; u.state = 'attack';
  const reach = u.st.attackRange + (t.creep ? (t.def?.radius || 0.8) : 0);
  if (dist(u, t) > reach) { if (chase) g.moveToward(u, t, reach - 0.2); else u.state = 'idle'; return; }
  u.rot = Math.atan2(t.x - u.x, t.z - u.z);
  if (u.attackTimer <= 0 && !u.swing) g.startAttack(u, t, reach);
}
// ---- skill targeting: server-side validation by ability.targetType (shared/src/heroes.js) ----
// Returns undefined = cast now, null = queued (walk into range then cast), string = error code for the client.
const UNIT_TT = { 'unit-enemy': 'enemy', 'unit-ally': 'ally', 'unit-any': 'any' };
const validFor = (u, t, want) => t && t.state !== 'dead' && (want === 'any' || (want === 'enemy') === (t.team !== u.team));
export function precast(g, u, slot, ab, x, z, targetId) {
  const tt = ab.targetType, range = ab.range || 0;
  if (!(tt in UNIT_TT) && tt !== 'ally-or-self' && tt !== 'aoe-point') return undefined;
  if (u.order?.kind === 'cast' && u.order.slot === slot && u.order.go) return undefined; // queued cast arriving
  let t = null;
  if (tt in UNIT_TT || (tt === 'ally-or-self' && targetId != null)) {
    t = targetId != null ? findUnit(g, targetId) : null;
    if (!validFor(u, t, UNIT_TT[tt] || 'ally')) return 'invalid target';
    if (t && t.team !== u.team && untargetable(g, u.team, t)) return 'invalid target';
    if (t === u || dist(u, t) <= range + 1) return undefined;
  } else {
    if (ab.kind === 'blink' || !Number.isFinite(+x) || !Number.isFinite(+z)) return undefined; // blink clamps to max range
    if (dist(u, { x: +x, z: +z }) <= range + 0.5) return undefined;
  }
  u.order = { kind: 'cast', slot, x: +x, z: +z, targetId: t?.id ?? null, range };
  u.moveTo = null; u.attackTarget = null;
  return null;
}

// Returns true when the order consumed this tick.
export function stepOrder(g, u) {
  const o = u.order; if (!o) return false;
  if (o.kind === 'cast' || o.kind === 'item') { // walk into range, then cast
    const t = o.targetId != null ? g.units.get(o.targetId) : null;
    if (o.targetId != null && (!t || t.state === 'dead')) { u.order = null; u.state = 'idle'; return true; }
    const p = t || o;
    u.state = 'move';
    if (!g.moveToward(u, p, Math.max(0.2, o.range - 0.3))) return true;
    u.state = 'idle';
    if (o.kind === 'item') { u.order = null; useItem(g, u.owner, o.slot, p.x, p.z, o.targetId); return true; }
    o.go = true; g.cmdCast(u.owner, o.slot, p.x, p.z, o.targetId ?? undefined);
    if (u.order === o) u.order = null;
    return true;
  }
  if (o.kind === 'attack') {
    const t = g.units.get(o.targetId);
    if (!t || t.state === 'dead') { u.order = null; u.attackTarget = null; u.state = 'idle'; return true; }
    swing(g, u, t, true); return true;
  }
  if (o.kind === 'amove') {
    const t = nearestEnemy(g, u, u.st.attackRange + 4);
    if (t) { swing(g, u, t, true); return true; }
    u.attackTarget = null; u.state = 'move';
    if (g.moveToward(u, o, 0.2)) { u.order = null; u.state = 'idle'; }
    return true;
  }
  if (o.kind === 'hold') {
    const t = nearestEnemy(g, u, u.st.attackRange + 0.8);
    if (t) swing(g, u, t, false); else { u.attackTarget = null; u.state = 'idle'; }
    return true;
  }
  return false;
}

// ---- active items: C2S {t:'useItem', slot, x, z, targetId?} ----
export function useItem(g, pid, slot, x, z, targetId) {
  const u = g.unitOf(pid);
  if (!u || u.state === 'dead') return 'not ready';
  if (isWatcher(g, u)) return 'watching the duel';
  if (u.stun > 0) return 'stunned';
  const id = u.items[slot]?.id ?? u.items[slot];
  const a = ITEMS[id]?.active;
  if (!a) return 'no active item in that slot';
  const icd = (u.icd ??= {});
  if ((icd[id] || 0) > g.time) return 'on cooldown';
  let t = null;
  if (a.target === 'enemy') {
    t = targetId != null ? findUnit(g, targetId) : null;
    if (!t) t = [...g.enemies(u)].sort((p, q) => dist(p, { x, z }) - dist(q, { x, z }))[0];
    if (!t || t.team === u.team || t.state === 'dead' || untargetable(g, u.team, t)) return 'invalid target';
    if (dist(u, t) > a.range + 1) { // WC3: walk into range, then use
      if (targetId == null) return 'out of range';
      u.order = { kind: 'item', slot, targetId: t.id, range: a.range }; u.moveTo = null; u.attackTarget = null;
      return null;
    }
  }
  switch (a.kind) {
    case 'blink': {
      const dx = x - u.x, dz = z - u.z, d = Math.hypot(dx, dz) || 1, k = Math.min(1, a.range / d);
      g.fx.push({ kind: 'teleport', x: u.x, z: u.z, id: u.id + ':from' });
      Object.assign(u, { x: clamp(u.x + dx * k, 0, MAP_SIZE), z: clamp(u.z + dz * k, 0, MAP_SIZE), moveTo: null, order: null, attackTarget: null, state: 'idle' });
      u.rot = Math.atan2(dx, dz);
      g.fx.push({ kind: 'teleport', x: u.x, z: u.z, id: u.id });
      break;
    }
    case 'heal': u.hp = Math.min(u.maxHp, u.hp + a.amount); g.fx.push({ kind: 'heal', x: u.x, z: u.z, id: u.id }); break;
    case 'shield': u.shield = (u.shield || 0) + a.amount; g.effects.push({ type: 'shield', target: u, left: a.duration }); g.fx.push({ kind: 'heal', x: u.x, z: u.z, id: u.id }); break;
    case 'haste': u.hasteUntil = g.time + a.duration; u.hastePct = a.pct; g.fx.push({ kind: 'heal', x: u.x, z: u.z, id: u.id }); break;
    case 'slow': // slow + purge
      t.slowT = Math.max(t.slowT || 0, a.duration); t.slowPct = Math.max(t.slowPct || 0, a.slowPct);
      t.shield = 0; t.counter = 0; t.overclockUntil = 0; t.hasteUntil = 0;
      g.fx.push({ kind: 'aoe', x: u.x, z: u.z, x2: t.x, z2: t.z, r: 1.5, id: u.id });
      break;
    case 'nuke':
      g.fx.push({ kind: 'aoe', x: u.x, z: u.z, x2: t.x, z2: t.z, r: 1.5, id: u.id });
      g.damageRaw(u, t, a.dmg, 'magic');
      break;
    default: if (!applyActive(g, u, a, t, x, z, BASES[u.team])) return 'unknown active';
  }
  spendCharge(u, id);
  icd[id] = g.settings?.noCd ? 0 : g.time + a.cd;
  g.fx.push({ kind: 'item-use', x: u.x, z: u.z, id: u.id, owner: u.owner, item: id, ak: a.kind, x2: t ? t.x : x, z2: t ? t.z : z, ...(t ? { target: t.id } : {}) });
  return null;
}

// Speed multiplier from haste actives (used by game.moveToward).
export const hasteMul = (g, u) => (u.hasteUntil > g.time ? 1 + (u.hastePct || 0) : 1);

// Extra snapshot fields for heroes: item cooldowns left (by item id), K/D, current order.
export function activesSnap(g, u) {
  const icd = {};
  for (const [id, at] of Object.entries(u.icd || {})) if (at > g.time) icd[id] = Math.round((at - g.time) * 10) / 10;
  return { icd, k: u.kills || 0, d: u.deaths || 0, ...(u.order ? { order: u.order.kind } : {}) };
}
