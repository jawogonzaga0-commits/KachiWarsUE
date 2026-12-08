// Server item logic: buy (with recipe pricing), WC3-style auto-combine, item stats, crit/lifesteal,
// auras, exclusive skill upgrades and secret drops. game.js only calls the exported hooks.
import { ITEMS, MAX_ITEMS, MAX_CDR, DEFAULT_CRIT_MULT, SECRET_DROPS, quote } from '@kachi/shared/src/items.js';
import { cc } from './status.js';
// Legendary pool: one copy of each legendary in the world (held or on the ground).
export const legendTaken = (g, id) => [...g.units.values()].some((o) => !o.creep && (o.items.includes(id) || o.stash?.includes(id))) || (g.ground || []).some((x) => x.item === id);
export function legendPicked(g, u, id) { g.fx.push({ kind: 'announce', text: 'LEGENDARY', sub: ITEMS[id].name, team: u.team, id: u.id, item: id, legend: 1 }); }

const CRAFTED = Object.values(ITEMS).filter((i) => i.parts).sort((a, b) => a.tier - b.tier);
const FLAT = new Set(['hp', 'mp', 'speed', 'attackDmg', 'hpRegen', 'mpRegen', 'armor', 'magicResist']);
// Summed combat extras kept in u.ix (see shared/src/items.js header).
const IX = ['spellVamp', 'tenacity', 'armorPen', 'magicPen', 'thorns', 'vsCreepPct', 'vsBossPct'];
// Non-stacking (orb / proc) rules, docs/ITEMS.md: highest single source wins; evasion stacks multiplicatively.
const MAXK = ['lifesteal', 'slowOnHit', 'manaBurnOnHit', 'cleave'];
const PROCS = ['bash', 'maim', 'chain'];
const CAP = { critChance: 0.6, evasion: 0.5, tenacity: 0.6, magicPen: 0.5 };
export const BASH_CD = 2, CLEAVE_R = 2.5, CHAIN_R = 6;

const secretsOf = (u) => (u.secrets ??= []);

export function buyItem(g, u, itemId) {
  const it = ITEMS[itemId];
  if (!it) return 'unknown item';
  const q = quote(itemId, u.items, u.heroId, secretsOf(u));
  if (q.error) return q.error;
  if (u.gold < q.cost) return 'not enough gold';
  if (it.legendary && legendTaken(g, itemId)) return 'already in the world';
  const toStash = (u.stash ??= []).length < MAX_ITEMS && !!u._inBase;
  if (it.consumable) { // stacks in one slot
    const ch = (u.charges ??= {});
    if (u.items.includes(itemId)) { if ((ch[itemId] || 0) >= it.consumable.max) return 'stack full'; }
    else if (u.items.length >= MAX_ITEMS) { if (!toStash || u.stash.includes(itemId)) return 'inventory full'; u.gold -= q.cost; u.stash.push(itemId); ch[itemId] = it.consumable.charges; g.fx.push({ kind: 'buy', x: u.x, z: u.z, id: u.id, item: itemId, stash: 1 }); return null; }
    else u.items = [...u.items, itemId];
    u.gold -= q.cost; ch[itemId] = Math.min(it.consumable.max, (ch[itemId] || 0) + it.consumable.charges);
    g.fx.push({ kind: 'buy', x: u.x, z: u.z, id: u.id, item: itemId });
    return null;
  }
  const left = u.items.filter((_, i) => !q.consumed.includes(i));
  if (left.length + 1 > MAX_ITEMS && !wouldCombine([...u.items, itemId])) {
    if (!toStash || q.consumed.length) return 'inventory full';
    u.gold -= q.cost; u.stash.push(itemId); (u.bought ??= []).push({ id: itemId, t: g.time });
    g.fx.push({ kind: 'buy', x: u.x, z: u.z, id: u.id, item: itemId, stash: 1 }); return null; // bag full at base: stash
  }
  u.gold -= q.cost; u.items = [...left, itemId]; (u.bought ??= []).push({ id: itemId, t: g.time });
  if (it.legendary) legendPicked(g, u, itemId);
  if (it.parts) discover(g, u, it);
  autoCombine(g, u);
  g.recalc(u);
  g.fx.push({ kind: 'buy', x: u.x, z: u.z, id: u.id, item: itemId });
  return null;
}

// Parts (+ recipe scroll for non-secret builds with a recipe cost) -> remaining bag, or null.
function canCombine(items, r) {
  const pool = [...items];
  for (const p of r.parts) { const i = pool.indexOf(p); if (i < 0) return null; pool.splice(i, 1); }
  if (r.recipeCost > 0 && !r.secret) { const i = pool.indexOf('recipe-' + r.id); if (i < 0) return null; pool.splice(i, 1); }
  return pool;
}
const wouldCombine = (items) => CRAFTED.some((r) => canCombine(items, r));

// Combine whenever all parts are owned and the recipe is affordable (repeats for tier 3).
export function autoCombine(g, u) {
  for (let changed = true; changed;) {
    changed = false;
    for (const r of CRAFTED) {
      const rest = canCombine(u.items, r);
      const pay = r.secret ? r.recipeCost : 0; // hidden recipes are paid in gold, others need the scroll
      if (!rest || u.gold < pay || (r.legendary && legendTaken(g, r.id))) continue;
      u.gold -= pay; u.items = [...rest, r.id];
      g.fx.push({ kind: 'craft', x: u.x, z: u.z, id: u.id, owner: u.owner, item: r.id, name: r.name, secret: !!r.secret });
      discover(g, u, r); if (r.legendary) legendPicked(g, u, r.id);
      changed = true; break;
    }
  }
}

function discover(g, u, it) {
  if (!it.secret || secretsOf(u).includes(it.id)) return;
  u.secrets.push(it.id);
  g.fx.push({ kind: 'secret', x: u.x, z: u.z, id: u.id, owner: u.owner, item: it.id, name: it.name });
}

// For the creep agent / boss hooks: put an item straight into a hero's inventory.
export function giveDrop(g, unit, itemId) {
  const it = ITEMS[itemId];
  if (!unit || unit.creep || !it) return false;
  discover(g, unit, it);
  if (unit.items.length >= MAX_ITEMS) { unit.gold += it.cost; g.fx.push({ kind: 'drop', id: unit.id, owner: unit.owner, item: itemId, name: it.name, sold: true, x: unit.x, z: unit.z }); return false; }
  unit.items = [...unit.items, itemId];
  g.fx.push({ kind: 'drop', id: unit.id, owner: unit.owner, item: itemId, name: it.name, x: unit.x, z: unit.z });
  autoCombine(g, unit); g.recalc(unit);
  return true;
}

// Called from Game.kill after a creep dies: secret boss drops.
export function onCreepKill(g, killer, victim) {
  if (!killer || killer.creep) return;
  if (victim.def?.evolving && !killer.items.includes(SECRET_DROPS.evolvingBoss)) giveDrop(g, killer, SECRET_DROPS.evolvingBoss);
  const kills = g.bossKills?.[killer.team] || 0;
  g.itemMilestone ??= {};
  if (kills >= SECRET_DROPS.bossMilestoneKills && !g.itemMilestone[killer.team]) {
    g.itemMilestone[killer.team] = true;
    for (const a of g.units.values()) if (!a.creep && a.team === killer.team) giveDrop(g, a, SECRET_DROPS.bossMilestone);
  }
}

// Adds item bonuses into `st`; sets u.ix (combat extras) and returns capped cdr.
export function applyItemStats(u, st) {
  let cdr = 0, miss = 1; const ix = { critMult: DEFAULT_CRIT_MULT, critChance: 0, atkSpd: 0, spellShield: 0, skill: {}, str: 0, agi: 0, int: 0 };
  for (const k of [...IX, ...MAXK]) ix[k] = 0;
  for (const id of u.items) {
    const it = ITEMS[id]; if (!it) continue;
    for (const [k, v] of Object.entries(it.bonus)) {
      if (k === 'cdrPct') cdr += v;
      else if (k === 'atkSpdPct') ix.atkSpd += v;
      else if (k === 'str' || k === 'agi' || k === 'int') ix[k] += v;
      else if (IX.includes(k)) ix[k] += v;
      else if (MAXK.includes(k)) ix[k] = Math.max(ix[k], v);
      else if (k === 'evasion') miss *= 1 - v;
      else if (PROCS.includes(k)) { if (!ix[k] || v.chance > ix[k].chance) ix[k] = v; }
      else if (k === 'critChance') { if (v > ix.critChance) { ix.critChance = v; ix.critMult = it.bonus.critMult || DEFAULT_CRIT_MULT; } }
      else if (k === 'critMult') continue;
      else if (k === 'trueStrike') ix.trueStrike = true;
      else if (k === 'trueSight') ix.trueSight = Math.max(ix.trueSight || 0, v);
      else if (k === 'spellShield') ix.spellShield = ix.spellShield ? Math.min(ix.spellShield, v) : v;
      else if (FLAT.has(k)) st[k] = (st[k] || 0) + v;
    }
    if (it.skill) ix.skill[it.skill.slot] = it.skill;
  }
  ix.evasion = 1 - miss;
  for (const [k, c] of Object.entries(CAP)) ix[k] = Math.min(c, ix[k]);
  if (u.istv?.atkSpd && u.ist?.atkSpd > (u._now || 0)) ix.atkSpd += u.istv.atkSpd;
  u.ix = ix;
  return Math.min(MAX_CDR, cdr);
}
// Exclusive skill upgrade multipliers.
export const skillDmgMul = (u, slot) => u.ix?.skill[slot]?.dmgMul ?? 1;
export const skillCdMul = (u, slot) => u.ix?.skill[slot]?.cdMul ?? 1;

// ---- timed item statuses: u.ist[key] = until, u.istv[key] = value. Shown in the snapshot `sts` list. ----
export const has = (g, u, k) => (u.ist?.[k] || 0) > g.time;
export function addStatus(g, u, k, dur, val) {
  (u.ist ??= {})[k] = Math.max(u.ist[k] || 0, g.time + dur);
  if (val != null) (u.istv ??= {})[k] = val;
}
export const itemStatuses = (g, u) => {
  const s = Object.keys(u.ist || {}).filter((k) => u.ist[k] > g.time);
  if (u.ix?.spellShield && (u.ssReadyAt || 0) <= g.time) s.push('spellShield');
  if (u.ix?.trueStrike && !s.includes('trueStrike')) s.push('trueStrike');
  if (u.ix?.trueSight) s.push('trueSight');
  return s;
};
// Invisible units are skipped by enemy targeting unless inside an enemy Ward Cam circle.
// Invisibility (item Smoke Cache or skill invis): hidden from enemies unless detected (true sight). Detection: own team's
// Ward Cam / Sentry Scanner circles, allied heroes with a trueSight aura item, 'revealed' status (Debug Dust, Ranger Q,
// Engineer skills). Monsters (guardians/bosses) have true sight. AoE still hits invisible units (g.enemies(u, true)).
export const INVIS_FADE_S = 0.5; // casting while invisible: you fade in after this
export const isInvis = (g, o) => has(g, o, 'invis') || o.invisUntil > g.time;
export const hiddenFrom = (g, viewerTeam, o) => {
  if (!isInvis(g, o) || viewerTeam === 'N' || has(g, o, 'revealed')) return false;
  if ((g.wards || []).some((w) => w.team === viewerTeam && w.until > g.time && Math.hypot(o.x - w.x, o.z - w.z) <= w.r)) return false;
  for (const h of g.units.values()) if (!h.creep && h.team === viewerTeam && h.state !== 'dead' && h.ix?.trueSight && Math.hypot(o.x - h.x, o.z - h.z) <= h.ix.trueSight) return false;
  return true;
};
// Untargetable by enemy orders / auto-acquire: hidden or invulnerable.
export const untargetable = (g, viewerTeam, o) => has(g, o, 'invuln') || hiddenFrom(g, viewerTeam, o);
export const trueStrike = (g, u) => !!u?.ix?.trueStrike || has(g, u || {}, 'trueStrike');

// Auto-attack with crit + aura damage (lifesteal etc. in postHit).
export function autoAttack(g, u, t) {
  let dmg = u.st.attackDmg + (u.aura?.attackDmg || 0), crit = false;
  if (u.ix && Math.random() < u.ix.critChance) { dmg *= u.ix.critMult; crit = true; }
  if (u.ist?.invis) u.ist.invis = 0; // attacking breaks Smoke Cache
  const before = t.hp + (t.shield || 0);
  g.critHit = crit; g.damage(u, t, dmg); g.critHit = false;
  if (crit) g.fx.push({ kind: 'crit', x: t.x, z: t.z, id: t.id, dmg: Math.round(dmg) });
  if (!u.creep && u.ix && (t.state === 'dead' || t.hp + (t.shield || 0) < before)) onHitProcs(g, u, t, dmg);
}
const isBoss = (t) => t.creep && (t.def?.boss || t.def?.evolving || t.def?.miniBoss || t.def?.areaBoss);
// Attack procs (only on attacks that landed): bash, maim, cleave, chain lightning. One roll each; highest item wins.
export function onHitProcs(g, u, t, dmg) {
  const ix = u.ix, melee = u.st.attackRange <= 4;
  if (ix.bash && t.state !== 'dead' && (u.bashReadyAt || 0) <= g.time && Math.random() < ix.bash.chance * (melee ? 1 : 0.5)) {
    u.bashReadyAt = g.time + BASH_CD;
    if (!isBoss(t) && !has(g, t, 'immune')) cc(g, t, 'stun', ix.bash.stun);
    g.damageRaw(u, t, ix.bash.dmg, 'magic');
    g.fx.push({ kind: 'bash', x: t.x, z: t.z, id: t.id, by: u.id });
  }
  if (ix.maim && t.state !== 'dead' && Math.random() < ix.maim.chance) {
    t.slowPct = Math.max(t.slowPct || 0, ix.maim.slow); t.slowT = Math.max(t.slowT || 0, ix.maim.dur);
    g.fx.push({ kind: 'maim', x: t.x, z: t.z, id: t.id });
  }
  if (ix.cleave && melee) {
    for (const e of g.enemies(u, true)) if (e !== t && Math.hypot(e.x - t.x, e.z - t.z) <= CLEAVE_R) g.damageRaw(u, e, dmg * ix.cleave, 'physical');
    g.fx.push({ kind: 'cleave', x: t.x, z: t.z, id: u.id, r: CLEAVE_R });
  }
  if (ix.chain && Math.random() < ix.chain.chance) {
    const hit = new Set(), pts = []; let cur = t;
    for (let n = 0; n < ix.chain.bounces && cur; n++) {
      hit.add(cur); pts.push([Math.round(cur.x * 10) / 10, Math.round(cur.z * 10) / 10]);
      g.damageRaw(u, cur, ix.chain.dmg, 'magic');
      let nx = null, bd = CHAIN_R;
      for (const e of g.enemies(u)) { if (hit.has(e)) continue; const d = Math.hypot(e.x - cur.x, e.z - cur.z); if (d < bd) { bd = d; nx = e; } }
      cur = nx;
    }
    g.fx.push({ kind: 'chain', id: u.id, x: u.x, z: u.z, pts });
  }
}

// Before damage: spell shield, evasion, damage amp, bonus vs creeps/bosses. Returns new amount (0 = blocked).
export function preHit(g, src, tgt, amount, ab) {
  if (!src || src === tgt) return amount;
  if (ab && !src.creep && src.team !== tgt.team && tgt.ix?.spellShield && (tgt.ssReadyAt || 0) <= g.time) {
    tgt.ssReadyAt = g.time + tgt.ix.spellShield; tgt._ssBlockT = g.time;
    g.fx.push({ kind: 'spellshield', x: tgt.x, z: tgt.z, id: tgt.id });
    return 0;
  }
  if (!ab && tgt.ix?.evasion && !trueStrike(g, src) && Math.random() < tgt.ix.evasion) { g.fx.push({ kind: 'miss', x: tgt.x, z: tgt.z, id: tgt.id }); return 0; }
  if (has(g, src, 'dmgAmp')) amount *= 1 + (src.istv.dmgAmp || 0);
  if (tgt.creep && src.ix) amount *= 1 + (tgt.def?.boss || tgt.def?.evolving || tgt.def?.teamReward ? src.ix.vsBossPct + src.ix.vsCreepPct : src.ix.vsCreepPct);
  return amount;
}
// Mitigation stats with armor/magic penetration and Armor Break applied.
export function mitStats(g, src, tgt, shred = 0) {
  const armor = (tgt.st.armor || 0) - shred + (tgt.aura?.armor || 0) - (src?.ix?.armorPen || 0) - (has(g, tgt, 'armorBreak') ? tgt.istv.armorBreak : 0);
  const mr = (tgt.st.magicResist || 0) * (1 - (src?.ix?.magicPen || 0));
  return { ...tgt.st, armor, magicResist: mr };
}
// After damage: lifesteal (auto-attacks) / spell vamp (skills), on-hit slow + mana burn, thorns + reflect.
export function postHit(g, src, tgt, dealt, ab) {
  if (!src || dealt <= 0 || src === tgt) return;
  if (!src.creep && src.ix && src.state !== 'dead') {
    const burst = has(g, src, 'lsBurst') ? src.istv.lsBurst : 0;
    const vamp = (ab ? src.ix.spellVamp : src.ix.lifesteal) + burst;
    if (vamp > 0) { src.hp = Math.min(src.maxHp, src.hp + dealt * vamp); if (!ab) g.fx.push({ kind: 'lifesteal', x: src.x, z: src.z, x2: tgt.x, z2: tgt.z, id: src.id }); }
    if (!ab && src.ix.slowOnHit && tgt.state !== 'dead') { tgt.slowPct = Math.max(tgt.slowPct || 0, src.ix.slowOnHit); tgt.slowT = Math.max(tgt.slowT || 0, 1); }
    if (!ab && src.ix.manaBurnOnHit && tgt.maxMp && tgt.state !== 'dead') { const burn = Math.min(tgt.mp, src.ix.manaBurnOnHit); tgt.mp -= burn; if (burn >= 1) g.damageRaw(src, tgt, burn * 0.5, 'magic'); } // Dota-style mana burn: half the burnt mana as damage
  }
  const back = (!ab ? tgt.ix?.thorns || 0 : 0) + (has(g, tgt, 'reflect') ? tgt.istv.reflect : 0);
  if (back > 0 && src.state !== 'dead' && tgt.state !== 'dead') g.damageRaw(tgt, src, dealt * back, 'true');
}

// ---- clickable actives / consumables (called from actives.js useItem for kinds it does not handle) ----
export function applyActive(g, u, a, t, x, z, BASE) {
  const allyHeroes = () => [...g.units.values()].filter((o) => !o.creep && o.team === u.team && o.state !== 'dead');
  switch (a.kind) {
    case 'hot': addStatus(g, u, 'hot', a.duration, a.amount / a.duration); break;
    case 'mana': u.mp = Math.min(u.maxMp, u.mp + a.amount); break;
    case 'cleanse': cleanse(g, u); break;
    case 'immune': cleanse(g, u); addStatus(g, u, 'immune', a.duration); break;
    case 'ward': { const p = clampTo(u, x, z, a.range); (g.wards ??= []).push({ team: u.team, x: p.x, z: p.z, r: a.radius, until: g.time + a.duration, ...(a.sentry ? { sentry: 1 } : {}) }); g.fx.push({ kind: 'ward', team: u.team, x: p.x, z: p.z, r: a.radius, dur: a.duration, ...(a.sentry ? { sentry: 1 } : {}) }); break; }
    case 'invuln': addStatus(g, u, 'invuln', a.duration); g.fx.push({ kind: 'invuln', id: u.id, x: u.x, z: u.z, dur: a.duration }); break;
    case 'dust': for (const e of g.units.values()) if (e.team !== u.team && e.team !== 'N' && e.state !== 'dead' && Math.hypot(e.x - u.x, e.z - u.z) <= a.radius) { addStatus(g, e, 'revealed', a.duration); e.slowPct = Math.max(e.slowPct || 0, a.slowPct); e.slowT = Math.max(e.slowT || 0, a.duration); } g.fx.push({ kind: 'aoe', x: u.x, z: u.z, x2: u.x, z2: u.z, r: a.radius, id: u.id }); break;
    case 'atkSpd': if (a.trueStrike) addStatus(g, u, 'trueStrike', a.duration); addStatus(g, u, 'atkSpd', a.duration, a.pct); u._now = g.time; g.recalc(u); u.atkSpdEnd = g.time + a.duration; break;
    case 'invis': addStatus(g, u, 'invis', a.duration); u.attackTarget = null; break;
    case 'recall': u.recall = { at: g.time + a.channel, x: u.x, z: u.z, hp: u.hp, base: BASE }; addStatus(g, u, 'recall', a.channel); break;
    case 'zone': { const p = clampTo(u, x, z, a.range); (g.itemZones ??= []).push({ team: u.team, x: p.x, z: p.z, r: a.radius, slow: a.slowPct, until: g.time + a.duration, src: u }); g.fx.push({ kind: 'aoe', x: u.x, z: u.z, x2: p.x, z2: p.z, r: a.radius, id: u.id }); break; }
    case 'dmgAmp': case 'reflect': case 'lsBurst': addStatus(g, u, a.kind, a.duration, a.pct); break;
    case 'armorBreak': addStatus(g, t, 'armorBreak', a.duration, a.amount); break;
    case 'silence': if (!has(g, t, 'immune')) t.silenceUntil = Math.max(t.silenceUntil || 0, g.time + a.duration * (1 - (t.ix?.tenacity || 0))); break;
    case 'root': if (!has(g, t, 'immune')) addStatus(g, t, 'root', a.duration * (1 - (t.ix?.tenacity || 0))); break;
    case 'manaBurn': { const burn = Math.min(t.mp || 0, a.amount); t.mp -= burn; if (burn > 0) g.damageRaw(u, t, burn, 'magic'); break; }
    case 'hasteAura': for (const o of allyHeroes()) if (Math.hypot(o.x - u.x, o.z - u.z) <= a.radius) { o.hasteUntil = g.time + a.duration; o.hastePct = a.pct; } break;
    default: return false;
  }
  if (t && t !== u) g.fx.push({ kind: 'aoe', x: u.x, z: u.z, x2: t.x, z2: t.z, r: 1.2, id: u.id });
  return true;
}
const clampTo = (u, x, z, r) => { const dx = x - u.x, dz = z - u.z, d = Math.hypot(dx, dz) || 1, k = Math.min(1, r / d); return { x: u.x + dx * k, z: u.z + dz * k }; };
function cleanse(g, u) {
  u.stun = 0; u.slowT = 0; u.slowPct = 0; u.silenceUntil = 0; u.blindUntil = 0;
  if (u.ist) { u.ist.root = 0; u.ist.armorBreak = 0; }
  g.fx.push({ kind: 'heal', x: u.x, z: u.z, id: u.id });
}
// After a consumable is used: spend one charge, drop the item at 0.
export function spendCharge(u, id) {
  if (!ITEMS[id]?.consumable) return;
  const ch = (u.charges ??= {}); ch[id] = (ch[id] || 1) - 1;
  if (ch[id] <= 0) { delete ch[id]; u.items = u.items.filter((x) => x !== id); }
}

// Tenacity / immunity on every CC source: scale any new stun/slow/silence gained this tick (or cancel it).
function stepCC(g, u, dt) {
  const p = (u._cc ??= { stun: 0, slowT: 0, sil: 0 });
  const immune = has(g, u, 'immune') || u._ssBlockT === g.time, ten = immune ? 1 : u.ix?.tenacity || 0;
  if (ten > 0) {
    const base = Math.max(0, p.stun - dt);
    if (u.stun > base + 1e-6) u.stun = base + (u.stun - base) * (1 - ten);
    const baseS = Math.max(0, p.slowT - dt);
    if (u.slowT > baseS + 1e-6) u.slowT = baseS + (u.slowT - baseS) * (1 - ten);
    if ((u.silenceUntil || 0) > p.sil + 1e-6) u.silenceUntil = Math.max(p.sil, g.time) + (u.silenceUntil - Math.max(p.sil, g.time)) * (1 - ten);
    if (immune) { if (u.ist) u.ist.root = 0; if (!u.slowT) u.slowPct = 0; }
  }
  p.stun = u.stun || 0; p.slowT = u.slowT || 0; p.sil = u.silenceUntil || 0;
}
// Recomputes allied auras twice a second and applies aura regen each tick. Call once per tick.
export function stepItems(g, dt) {
  if (g.tick % 10 === 0) {
    const heroes = [...g.units.values()].filter((u) => !u.creep);
    for (const u of heroes) u.aura = null;
    for (const src of heroes) {
      if (src.state === 'dead') continue;
      for (const id of src.items) {
        const a = ITEMS[id]?.bonus.aura; if (!a) continue;
        for (const o of heroes) {
          if (o.team !== src.team || o.state === 'dead' || Math.hypot(o.x - src.x, o.z - src.z) > a.radius) continue;
          const b = (o.aura ??= { hpRegen: 0, armor: 0, attackDmg: 0 });
          b.hpRegen = Math.max(b.hpRegen, a.hpRegen || 0); b.armor = Math.max(b.armor, a.armor || 0); b.attackDmg = Math.max(b.attackDmg, a.attackDmg || 0);
        }
      }
    }
  }
  for (const u of g.units.values()) {
    if (u.state === 'dead') { if (u.recall) u.recall = null; continue; }
    if (u.aura?.hpRegen) u.hp = Math.min(u.maxHp, u.hp + u.aura.hpRegen * dt);
    if (u.creep) { if (u.ist) stepCC(g, u, dt); continue; }
    stepCC(g, u, dt);
    if (has(g, u, 'hot')) u.hp = Math.min(u.maxHp, u.hp + u.istv.hot * dt);
    if (has(g, u, 'root')) { u.slowPct = 1; u.slowT = Math.max(u.slowT || 0, dt * 2); }
    if (u.atkSpdEnd && u.atkSpdEnd <= g.time) { u.atkSpdEnd = 0; u._now = g.time; g.recalc(u); }
    if (u.recall) {
      const r = u.recall;
      if (Math.hypot(u.x - r.x, u.z - r.z) > 0.3 || u.hp < r.hp - 1 || u.stun > 0) { u.recall = null; if (u.ist) u.ist.recall = 0; }
      else if (g.time >= r.at) { u.recall = null; Object.assign(u, { x: r.base.x, z: r.base.z, moveTo: null, order: null, attackTarget: null, state: 'idle' }); g.fx.push({ kind: 'teleport', x: u.x, z: u.z, id: u.id }); }
      else r.hp = Math.min(r.hp, u.hp + 1);
    }
  }
  if (g.itemZones?.length) {
    g.itemZones = g.itemZones.filter((z) => z.until > g.time);
    for (const z of g.itemZones) for (const e of g.units.values()) {
      if (e.team === z.team || e.state === 'dead' || Math.hypot(e.x - z.x, e.z - z.z) > z.r) continue;
      e.slowPct = Math.max(e.slowPct || 0, z.slow); e.slowT = Math.max(e.slowT || 0, 0.3);
    }
  }
  if (g.wards?.length && g.tick % 20 === 0) g.wards = g.wards.filter((w) => w.until > g.time);
}
