// Runes (docs/SPEC-ATTRIBUTES-SHOPS.md 3f6): power "?" mystery runes (random effect rolled on pickup) and bounty runes.
// Spawns at a RANDOM spot from the kind's set; an unclaimed rune despawns when the next of its kind spawns.
// Buffs live in u.ist (items.js addStatus) as RUNE_STATUS keys, so they reach the snapshot `sts` list automatically.
import { RUNE_SPOTS, RUNE_TIMERS, RUNE_PICK_R, RUNE_POOL, RUNE_TYPES, RUNE_STATUS as RS, BOUNTY, bountyReward, nextRuneAt } from '@kachi/shared/src/runes.js';
import { addStatus, has } from './items.js';
import { giveGold } from './economy.js';
import { heroStats } from './hero-data.js';
import { dist } from './vec.js';

const KINDS = Object.keys(RUNE_TIMERS);
export function initRunes(g) {
  if (process.env.KA_NO_RUNES) return; // balance A/B baseline
  g.runes = { next: Object.fromEntries(KINDS.map((k) => [k, RUNE_TIMERS[k].first])), active: [], seq: 0 };
}

export function spawnRune(g, kind, spot) {
  const R = g.runes;
  for (const r of R.active.filter((r) => r.kind === kind)) g.fx.push({ kind: 'rune-despawn', rid: r.rid, type: r.type, x: r.x, z: r.z });
  R.active = R.active.filter((r) => r.kind !== kind);
  const set = RUNE_SPOTS[kind], s = spot || set[Math.floor((g.runeRng || Math.random)() * set.length) % set.length];
  const r = { rid: 'r' + (++R.seq), kind, type: kind === 'bounty' ? 'bounty' : 'mystery', spot: s.id, x: s.x, z: s.z, at: g.time };
  R.active.push(r);
  g.fx.push({ kind: 'rune-spawn', rid: r.rid, type: r.type, rk: kind, spot: s.id, x: s.x, z: s.z });
  return r;
}

// Apply a power-rune buff (type from RUNE_POOL) to hero u.
export function applyRune(g, u, type) {
  const d = RUNE_POOL[type], T = g.time;
  addStatus(g, u, RS[type], d.dur);
  if (type === 'invis') u.invisUntil = Math.max(u.invisUntil || 0, T + d.dur);
  if (type === 'shield') { const amt = Math.round(u.maxHp * d.absorbPct); u.shield = (u.shield || 0) + amt; u.runeShieldAmt = amt; }
  if (type === 'illusion') spawnIllusions(g, u, d);
}

function pick(g, u, r) {
  g.runes.active = g.runes.active.filter((x) => x !== r);
  if (r.kind === 'bounty') {
    const rw = bountyReward(g.time);
    giveGold(g, u, rw.gold, 'rune'); g.giveXp(u, rw.xp);
    for (const a of g.allies(u)) if (a !== u && !a.creep) { giveGold(g, a, rw.gold * BOUNTY.allyGoldPct, 'rune'); g.giveXp(a, rw.xp * BOUNTY.allyXpPct); }
    g.fx.push({ kind: 'rune-pick', rid: r.rid, type: 'bounty', id: u.id, team: u.team, gold: rw.gold, xp: rw.xp, x: r.x, z: r.z });
    return 'bounty';
  }
  const type = g.runeForce || RUNE_TYPES[Math.floor((g.runeRng || Math.random)() * RUNE_TYPES.length) % RUNE_TYPES.length];
  applyRune(g, u, type);
  g.fx.push({ kind: 'rune-pick', rid: r.rid, type, name: RUNE_POOL[type].name, dur: RUNE_POOL[type].dur, id: u.id, team: u.team, x: r.x, z: r.z });
  return type;
}

// ---- Illusions: creep-flagged copies (bots/economy/duels ignore them), deal 35% and take 300% damage, follow their master.
function spawnIllusions(g, u, d) {
  for (let i = 0; i < d.count; i++) {
    const a = (i ? 1 : -1) * Math.PI / 2 + (u.rot || 0), id = 'il' + (++g.runes.seq);
    const il = {
      ...u, id, owner: null, bot: false, creep: true, summon: true, illusion: true, master: u.id, def: { name: 'Illusion', radius: 0.8, size: 'hero', illusion: true }, illUntil: g.time + d.dur,
      x: u.x + Math.sin(a) * 1.6, z: u.z + Math.cos(a) * 1.6, ist: { [RS.illusion]: g.time + d.dur }, istv: {}, cds: { ...u.cds }, lastCast: {},
      ranks: undefined, items: [...u.items], stash: [], charges: {}, gold: 0, awakened: false, order: null, swing: null, dash: null,
      moveTo: null, attackTarget: u.attackTarget, state: 'idle', shield: 0, counter: 0, brain: undefined, marks: undefined, invisUntil: 0,
    };
    g.units.set(id, il);
    g.fx.push({ kind: 'rune-illusion', id, master: u.id, x: il.x, z: il.z });
  }
}
export const illusionDmg = (src, tgt, amount) => amount * (src?.illusion ? RUNE_POOL.illusion.dmgOut : 1) * (tgt?.illusion ? RUNE_POOL.illusion.dmgIn : 1);
export function removeIllusion(g, u) {
  u.state = 'dead'; u.hp = 0; g.units.delete(u.id);
  g.fx.push({ kind: 'death', x: u.x, z: u.z, id: u.id, ill: 1 });
}
// Per-tick illusion AI (before the hero step): expire, else mirror the master's target / follow it.
export function stepIllusion(g, u) {
  const m = g.units.get(u.master);
  if (g.time >= u.illUntil || !m || m.state === 'dead') { removeIllusion(g, u); return true; }
  const t = m.attackTarget && g.units.get(m.attackTarget);
  if (t && t.state !== 'dead' && t.team !== u.team) { u.attackTarget = t.id; u.moveTo = null; if (u.state === 'move') u.state = 'attack'; }
  else if (dist(u, m) > 6) { u.moveTo = { x: m.x, z: m.z }; u.state = 'move'; u.attackTarget = null; }
  return false;
}

// ---- buff hooks used by game.js ----
export const runeMoveMul = (g, u) => (has(g, u, RS.haste) ? RUNE_POOL.haste.moveMul : 1);
export const runeAtkCdMul = (g, u) => (has(g, u, RS.overclock) ? 1 / (1 + RUNE_POOL.overclock.ias) : 1);
export const runeArcane = (g, u) => (has(g, u, RS.arcane) ? RUNE_POOL.arcane : null);
export const runeBaseDmg = (g, src) => (src && !src.creep && has(g, src, RS.double) ? heroStats(src.heroId, src.lvl).attackDmg * RUNE_POOL.double.baseDmg : 0);
// Any damage taken breaks Regeneration.
export function runeOnDamaged(g, t, amount) { if (amount > 0 && t.ist?.[RS.regen] > g.time) { t.ist[RS.regen] = 0; g.fx.push({ kind: 'rune-break', id: t.id, type: 'regen', x: t.x, z: t.z }); } }

function stepBuffs(g, u, DT) {
  const T = g.time, ist = u.ist;
  if (!ist) return;
  if (ist[RS.regen] > T) {
    const k = DT / RUNE_POOL.regen.fullOverS;
    u.hp = Math.min(u.maxHp, u.hp + u.maxHp * k); u.mp = Math.min(u.maxMp, u.mp + u.maxMp * k);
    if (u.hp >= u.maxHp && u.mp >= u.maxMp) ist[RS.regen] = 0;
  }
  if (ist[RS.invis] > T && !(u.invisUntil > T)) ist[RS.invis] = 0; // broken by attack / cast
  if (u.runeShieldAmt && (!(ist[RS.shield] > T) || !(u.shield > 0))) { u.shield = Math.max(0, (u.shield || 0) - u.runeShieldAmt); if (!(u.shield > 0)) u.shield = 0; ist[RS.shield] = 0; u.runeShieldAmt = 0; }
}

export function stepRunes(g, DT) {
  const R = g.runes; if (!R) return;
  for (const k of KINDS) if (g.time >= R.next[k]) { spawnRune(g, k); R.next[k] = nextRuneAt(k, g.time); }
  for (const u of g.units.values()) {
    if (u.creep || u.state === 'dead') continue;
    stepBuffs(g, u, DT);
    for (const r of R.active) if (Math.hypot(u.x - r.x, u.z - r.z) <= RUNE_PICK_R) { pick(g, u, r); break; }
  }
}

// Snapshot: spots, next drop times, active runes; per-unit rune buff timers (rn).
export function runesSnap(g) {
  const R = g.runes; if (!R) return {};
  const r1 = (v) => Math.round(v * 10) / 10;
  return { runes: { next: Object.fromEntries(KINDS.map((k) => [k, r1(R.next[k] - g.time)])), active: R.active.map((r) => ({ rid: r.rid, type: r.type, rk: r.kind, spot: r.spot, x: r.x, z: r.z })) } };
}
export function runeUnitSnap(g, u) {
  if (!u.ist) return {};
  let o = null;
  for (const t of RUNE_TYPES) { const left = (u.ist[RS[t]] || 0) - g.time; if (left > 0) (o ??= {})[t] = Math.ceil(left); }
  return o ? { rn: o, ...(u.illusion ? { ill: 1 } : {}) } : u.illusion ? { ill: 1 } : {};
}
