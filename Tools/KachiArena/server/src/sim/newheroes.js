// Engine for the 10 new heroes (shared/src/heroes-new.js, docs/HEROES-NEW.md, docs/HEROES.md "New-hero mechanics").
// Hooks called from game.js / abilities.js:
//   castNew (custom skills + generic cone / twin projectiles), nhRecast (recast-to-trigger skills), nhOnCast,
//   nhStats (buff stat layer), nhDamageMul / nhOnHit (skill + passive damage), nhBasicMul / nhOnBasic (basic attacks + Android twists),
//   nhLinkSplit / nhOnDamaged (damageRaw), nhTick (per-unit upkeep), nhStatuses / nhSnap (snapshot).
// New effects live in g.effects as { type: 'nh', step(g, ef, dt) -> keep }.
import { getHero } from '../shared.js';
import { dist, segDist, clamp } from './vec.js';
import { cc, cleanse } from './status.js';
import { addStatus } from './items.js';

let startDash; // set by abilities.js (avoids an import cycle)
export const nhInit = (sd) => { startDash = sd; };

const pv = (u) => (!u || u.creep) ? null : getHero(u.heroId)?.passive;
const tw = (u) => (u?.awakened && !u.revealUntil ? getHero(u.heroId)?.awaken?.twist : null) || null;
const r3 = (u) => (u.ranks?.R || 0) >= 3;
const heroes = (list) => list.filter(e => !e.creep);
const effect = (g, o) => g.effects.push({ type: 'nh', ...o });
const heal = (g, t, amt) => { if (t.state !== 'dead' && amt > 0) t.hp = Math.min(t.maxHp, t.hp + amt); };
const slow = (e, pct, dur) => { if (!(pct > 0) || !(dur > 0)) return; e.slowPct = Math.max(e.slowPct || 0, pct); e.slowT = Math.max(e.slowT || 0, dur); };
const angDiff = (a, b) => { let d = a - b; while (d > Math.PI) d -= 2 * Math.PI; while (d < -Math.PI) d += 2 * Math.PI; return d; };
const inCone = (u, e, rot, arc, R) => dist(u, e) <= R && (arc >= 6.2 || Math.abs(angDiff(Math.atan2(e.x - u.x, e.z - u.z), rot)) <= arc / 2);
const P = (v) => Math.round(v * 100) / 100;
const nhB = (g, u, key, until, mods) => { (u.nhB ??= {})[key] = { until, ...mods }; g.recalc(u); };
const applyDur = (g, e, ab) => { const d = ab.durations || {}; if (d.stun) cc(g, e, 'stun', d.stun); if (d.silence && !ab.silence) cc(g, e, 'silence', d.silence); if (ab.slowPct) slow(e, ab.slowPct, d.slow || 1.5); };
const unitAt = (g, id) => (id != null ? g.units.get(id) : null);
const near = (g, u, p, R, pred) => [...g.units.values()].filter(o => o !== u && o.state !== 'dead' && !o.guardian && dist(o, p) <= R && pred(o)).sort((a, b) => dist(a, p) - dist(b, p))[0];

// Pick the ally a shield / heal goes to: the clicked ally, else the nearest ally to the point (else self).
function allyTarget(g, u, tgt, targetId) {
  let t = unitAt(g, targetId);
  if (!t || t.team !== u.team || t.state === 'dead') { t = u; let best = 4; for (const a of g.allies(u)) { const d = dist(a, tgt); if (d < best) { best = d; t = a; } } }
  return t;
}
function giveShield(g, u, t, ab, amt) {
  t.shield = Math.max(t.shield || 0, amt);
  g.effects.push({ type: 'shield', target: t, left: ab.durations?.shield ?? ab.duration ?? 3 });
}
const shieldAmt = (u, ab) => ((ab.shield ?? 120) + (ab.shieldPerLvl ?? 0) * (u.lvl - 1));

// ---------------- generic pieces used by several new heroes ----------------
function cone(g, u, ab, fx) {
  const R = Math.max(ab.range || 0, ab.radius || 0), arc = ab.arc || 1.6;
  for (const e of g.enemies(u, true)) if (inCone(u, e, u.rot, arc, R)) {
    if (ab.rootOnce && !e.creep) cc(g, e, 'root', ab.rootOnce);
    g.damage(u, e, g.abDmg(u, ab), ab); applyDur(g, e, ab);
  }
  u.state = 'cast'; u.castTime = 0.25;
  fx({ x: u.x, z: u.z, rot: P(u.rot), r: R, arc });
}
function twinProj(g, u, ab, dir, n, fx) {
  const base = Math.atan2(dir.x, dir.z);
  for (let i = 0; i < n; i++) {
    const a = base + (i - (n - 1) / 2) * 0.16, d = { x: Math.sin(a), z: Math.cos(a) }, sid = 's' + (++g.projSeq);
    g.effects.push({ type: 'proj', sid, kind: 'projectile', owner: u, x: u.x, z: u.z, dir: d, left: ab.range || 8, ab: { ...ab, dmgMult: (ab.dmgMult || 1) * (n > 1 ? 0.65 : 1) } });
    fx({ pid: sid, x: u.x, z: u.z, x2: u.x + d.x * (ab.range || 8), z2: u.z + d.z * (ab.range || 8), twin: n });
  }
}
function delayed(g, u, left, fire) { effect(g, { owner: u, left, step(g, ef, dt) { ef.left -= dt; if (ef.left > 0) return true; fire(); return false; } }); }

// ---------------- custom skills (key = slot, 'foxQ' etc. for Kitsune's fox form) ----------------
const H = {
  'kachi-firewall': {
    R(c) { const { g, u, ab } = c; // planted hex dome: zone ticks (generic) + taunt every 1s + ally damage reduction
      g.effects.push({ type: 'zone', follow: true, owner: u, x: u.x, z: u.z, left: ab.duration, tickT: 0, ab });
      effect(g, { owner: u, left: ab.duration, tt: 0, step(g, ef, dt) {
        ef.left -= dt; ef.tt -= dt; if (u.state === 'dead') return false;
        for (const a of g.allies(u)) if (!a.creep && dist(a, u) <= ab.radius) { a.nhDr = 0.2; a.nhDrUntil = g.time + 0.3; }
        if (ef.tt <= 0) { ef.tt = 1; for (const e of heroes(g.enemies(u, true))) if (dist(e, u) <= ab.radius) taunt(g, e, u, 1); }
        return ef.left > 0; } });
      u.state = 'cast'; u.castTime = Math.min(ab.duration, 0.6);
      c.fx({ x: u.x, z: u.z, r: ab.radius, dur: ab.duration });
    },
    F(c) { const { g, u, ab, dir } = c; // burning wall segment
      const L = ab.length || 12, mid = { x: u.x + dir.x * Math.min(6, c.reach), z: u.z + dir.z * Math.min(6, c.reach) };
      const a = { x: clamp(mid.x - dir.z * L / 2, 0, g.size), z: clamp(mid.z + dir.x * L / 2, 0, g.size) }, b = { x: clamp(mid.x + dir.z * L / 2, 0, g.size), z: clamp(mid.z - dir.x * L / 2, 0, g.size) };
      const dur = ab.durations?.zone || 7, hitAt = new Map();
      const wall = { owner: u, team: u.team, a, b, until: g.time + dur, bonus: ab.allyProjBonus || 0.25 };
      (g.nhWalls ??= []).push(wall);
      effect(g, { owner: u, left: dur, step(g, ef, dt) {
        ef.left -= dt;
        for (const e of g.enemies(u, true)) if (segDist(e, a, b) <= ab.radius && !(hitAt.get(e) > g.time - 1)) {
          hitAt.set(e, g.time); g.damage(u, e, g.abDmg(u, ab), ab); slow(e, ab.slowPct || 0.5, ab.durations?.slow || 2);
        }
        if (ef.left > 0) return true; g.nhWalls = g.nhWalls.filter(w => w !== wall); return false; } });
      c.fx({ x: P(a.x), z: P(a.z), x2: P(b.x), z2: P(b.z), dur });
    },
  },
  'kachi-defrag': {
    W(c) { const { g, u, ab } = c; const d = ab.durations?.buff || 4;
      nhB(g, u, 'spin', g.time + d, { speed: 0.3, ias: 0.25 }); u.nhSlowNext = ab.evolved ? 3 : 1; u.nhSlowN = 0;
      c.fx({ x: u.x, z: u.z, dur: d });
    },
    E(c) { const { g, u, ab, end } = c; // magnetise a point
      for (const e of g.enemies(u, true)) if (dist(e, end) <= ab.radius) {
        g.damage(u, e, g.abDmg(u, ab), ab);
        if (e.state !== 'dead' && !e.guardian && !e.def?.boss) { const d = dist(e, end) || 1, k = Math.min(d, ab.pullTo ?? 1.5); startDash(g, e, { x: end.x + (e.x - end.x) / d * k, z: end.z + (e.z - end.z) / d * k }, { style: 'pulled', forced: true, speed: 28 }); }
      }
      c.fx({ x: end.x, z: end.z, r: ab.radius });
    },
    R(c) { const { g, u, ab, end } = c; // leap + crash
      c.fx({ x: u.x, z: u.z, x2: end.x, z2: end.z });
      startDash(g, u, end, { style: 'leap', speed: 26, onEnd: () => {
        if (u.state === 'dead') return;
        for (const e of g.enemies(u, true)) if (dist(e, u) <= ab.radius) { g.damage(u, e, g.abDmg(u, ab), ab); applyDur(g, e, ab); }
        g.fx.push({ kind: 'kachi-defrag:crash', id: u.id, x: P(u.x), z: P(u.z), r: ab.radius });
      } });
    },
    F(c) { const { g, u, ab, end } = c; // pull everyone into a 3x3 grid, then slam
      const list = g.enemies(u, true).filter(e => dist(e, end) <= ab.radius && !e.guardian && !e.def?.boss);
      list.forEach((e, i) => { const gx = (i % 3) - 1, gz = Math.floor(i / 3) % 3 - 1; startDash(g, e, { x: end.x + gx * 1.2, z: end.z + gz * 1.2 }, { style: 'pulled', forced: true, speed: Math.max(10, dist(e, end) / (ab.gridDelay || 0.8)) }); });
      delayed(g, u, ab.gridDelay || 0.8, () => {
        for (const e of g.enemies(u, true)) if (dist(e, end) <= 3) { g.damage(u, e, g.abDmg(u, ab), ab); applyDur(g, e, ab); }
        g.fx.push({ kind: 'kachi-defrag:slam', id: u.id, x: P(end.x), z: P(end.z), r: 3 });
      });
      c.fx({ x: end.x, z: end.z, r: ab.radius, delay: ab.gridDelay || 0.8 });
    },
  },
  'kachi-cloud': {
    Q(c) { const { g, u, ab, tgt, targetId } = c; // Upload Link tether (ally: heal, enemy: damage + slow)
      const first = unitAt(g, targetId) || near(g, u, tgt, 3, o => !o.creep || o.team !== u.team);
      if (!first || dist(u, first) > ab.range + 2) return c.fx({ x: u.x, z: u.z, miss: 1 });
      const set = [first];
      if (ab.bounce) { const b = near(g, first, first, 8, o => o !== u && (o.team === first.team) && !o.creep); if (b) set.push(b); }
      for (const t of set) tether(g, u, t, ab, ab.durations?.tether || 3);
    },
    W(c) { const { g, u, ab } = c; const dmg = g.abDmg(u, ab);
      for (const e of g.enemies(u, true)) if (dist(e, u) <= ab.radius) g.damage(u, e, dmg, ab);
      for (const a of g.allies(u)) if (!a.creep && dist(a, u) <= ab.radius) { heal(g, a, dmg * (ab.healPct || 0.6)); if (ab.hot) { a.hotUntil = g.time + ab.hot.dur; a.hotRate = ab.hot.rate; } }
      u.state = 'cast'; u.castTime = 0.3; c.fx({ x: u.x, z: u.z, r: ab.radius });
    },
    E(c) { const { g, u, ab, tgt, targetId } = c; // Sync Dash to an ally
      const t = allyTarget(g, u, tgt, targetId); const d = dist(u, t) || 1;
      const to = t === u ? c.end : { x: t.x - (t.x - u.x) / d * 1, z: t.z - (t.z - u.z) / d * 1 };
      c.fx({ x: u.x, z: u.z, x2: to.x, z2: to.z, target: t.id });
      startDash(g, u, to, { style: 'dash', speed: ab.speed || 35 });
      for (const a of new Set([u, t])) { nhB(g, a, 'sync', g.time + 2, { speed: 0.2 }); if (ab.shield) giveShield(g, u, a, { durations: { shield: 3 } }, ab.shield); }
      if (t !== u && ab.cleanse) cleanse(g, t);
    },
    R(c) { const { g, u, ab, tgt, targetId } = c; // Server Mirror: big shield, heals 30% if broken
      const t = allyTarget(g, u, tgt, targetId), amt = shieldAmt(u, ab) * (ab.dmgMult || 1);
      giveShield(g, u, t, ab, amt);
      effect(g, { owner: u, left: ab.durations?.shield || 5, step(g, ef, dt) { ef.left -= dt; if (t.state === 'dead') return false;
        if (t.shield <= 0.5 && ef.left > 0.05) { heal(g, t, amt * 0.3); g.fx.push({ kind: 'kachi-cloud:mirror-break', id: t.id, x: P(t.x), z: P(t.z) }); return false; }
        return ef.left > 0; } });
      c.fx({ x: t.x, z: t.z, id: t.id, src: u.id });
    },
    F(c) { const { g, u, ab } = c; // Cloud Sync: share damage between up to 4 linked allies
      const members = [u, ...heroes(g.allies(u)).filter(a => a !== u && dist(a, u) <= ab.radius).sort((a, b) => dist(a, u) - dist(b, u)).slice(0, ab.links || 3)];
      const link = { members, until: g.time + (ab.durations?.link || 6) };
      for (const m of members) m.nhLink = link;
      c.fx({ x: u.x, z: u.z, ids: members.map(m => m.id), dur: ab.durations?.link || 6 });
    },
  },
  'kachi-kitsune': {
    E(c) { const { g, u, ab, end } = c; // Leaf Step: blink + decoy (visual) + brief invis (castBuffs)
      c.fx({ x: u.x, z: u.z, x2: end.x, z2: end.z, decoy: 1.5 });
      u.x = clamp(end.x, 0, g.size); u.z = clamp(end.z, 0, g.size); u.moveTo = null; u.state = 'idle';
    },
    foxW(c) { const { g, u, ab } = c; nhB(g, u, 'mirage', g.time + (ab.durations?.evade || 2), { speed: 0.3 }); c.fx({ x: u.x, z: u.z }); },
    F(c) { const { g, u, ab } = c; // Dual Monitor: a clone in the other form
      const dur = ab.durations?.clone || 6, a = (u.rot || 0) + Math.PI / 2, id = 'nc' + (++g.projSeq);
      const cl = { ...u, id, owner: null, bot: false, creep: true, summon: true, illusion: true, nhClone: ab.cloneDmg || 0.6, master: u.id, def: { name: 'Kitsune Clone', radius: 0.8, size: 'hero', illusion: true },
        illUntil: g.time + dur, x: clamp(u.x + Math.sin(a) * 1.6, 0, g.size), z: clamp(u.z + Math.cos(a) * 1.6, 0, g.size), ist: { illusion: g.time + dur }, istv: {}, cds: { ...u.cds }, lastCast: {},
        ranks: { ...u.ranks }, items: [...u.items], stash: [], charges: {}, gold: 0, awakened: false, order: null, swing: null, dash: null, form: u.form === 'alt' ? 'base' : 'alt',
        moveTo: null, attackTarget: u.attackTarget, state: 'idle', shield: 0, counter: 0, brain: undefined, marks: undefined, invisUntil: 0, nhB: undefined };
      g.units.set(id, cl);
      c.fx({ x: u.x, z: u.z, clone: id, form: cl.form, dur });
    },
  },
  'kachi-overclocker': {
    W(c) { const { g, u, ab } = c; const heat = u.nhHeat || 0, R = ab.radius;
      const dmg = g.abDmg(u, ab) + 1.5 * heat, a2 = { ...ab, stunAll: heat >= 60 ? ab.stunAll : 0 };
      for (const e of g.enemies(u, true)) if (dist(e, u) <= R) g.damage(u, e, dmg, a2);
      if (!(u.nhNitroUntil > g.time)) setHeat(g, u, 0);
      u.state = 'cast'; u.castTime = 0.25; c.fx({ x: u.x, z: u.z, r: R, heat: Math.round(heat) });
    },
    E(c) { const { g, u, ab, end } = c; const from = { x: u.x, z: u.z };
      const d0 = startDash(g, u, end, { style: 'slide', speed: ab.speed || 38 });
      const to = { x: d0.tx, z: d0.tz }, dur = 3;
      effect(g, { owner: u, left: dur, step(g, ef, dt) { ef.left -= dt;
        for (const e of g.enemies(u, true)) if (segDist(e, from, to) <= 1.2) slow(e, ab.slowPct || 0.3, ab.durations?.slow || 1.5);
        return ef.left > 0; } });
      c.fx({ x: from.x, z: from.z, x2: to.x, z2: to.z, dur });
    },
    R(c) { const { g, u, ab } = c; const d = ab.durations?.buff || 6; u.nhNitroUntil = g.time + d; setHeat(g, u, 100); c.fx({ x: u.x, z: u.z, dur: d }); },
    F(c) { const { g, u, ab } = c; const d = ab.durations?.buff || 8;
      u.nhGamble = { until: g.time + d, taken: 0, ab }; nhB(g, u, 'gamble', g.time + d, { ias: ab.ias || 0.6 });
      c.fx({ x: u.x, z: u.z, dur: d });
    },
  },
  'kachi-rewind': {
    W(c) { const { g, u, ab } = c; u.nhSave = { x: u.x, z: u.z, hp: u.hp, until: g.time + (ab.recallMark || 3), ab }; c.fx({ x: u.x, z: u.z, dur: ab.recallMark || 3 }); },
    R(c) { const { g, u, ab, targetId, tgt } = c; // Speedrun: 5 passes through the target
      const t = unitAt(g, targetId) || near(g, u, tgt, 4, o => o.team !== u.team);
      if (!t) return;
      let n = 0; const step = 1.8 / 5;
      const pass = () => {
        if (n >= 5 || t.state === 'dead' || u.state === 'dead') { u.state = 'idle'; return; }
        const d = dist(u, t) || 1, beyond = { x: t.x + (t.x - u.x) / d * 2, z: t.z + (t.z - u.z) / d * 2 };
        startDash(g, u, beyond, { style: 'dash', speed: Math.max(30, (dist(u, beyond)) / step), onEnd: () => {
          if (t.state !== 'dead' && u.state !== 'dead') { g.damage(u, t, g.abDmg(u, ab), ab); for (const e of g.enemies(u, true)) if (e !== t && dist(e, t) <= 2.5) g.damage(u, e, g.abDmg(u, ab) * 0.5, ab); }
          n++; pass(); } });
      };
      c.fx({ x: u.x, z: u.z, target: t.id, dur: 1.8 }); u.moveTo = null; pass();
    },
    F(c) { const { g, u, ab } = c; const d = ab.durations?.mark || 4;
      u.nhRewind = { x: u.x, z: u.z, hp: u.hp, mp: u.mp, until: g.time + d, ab }; c.fx({ x: u.x, z: u.z, dur: d });
    },
  },
  'kachi-rgb': {
    Q(c) { const { g, u, ab, dir } = c; const two = u.lastCast.E >= g.time - 2;
      const n = two ? 2 : 1, base = Math.atan2(dir.x, dir.z);
      for (let i = 0; i < n; i++) { const a = base + (n > 1 ? (i ? 0.18 : -0.18) : 0); ring(g, u, { ...ab, dmgMult: (ab.dmgMult || 1) * (two ? 0.8 : 1) }, { x: Math.sin(a), z: Math.cos(a) }, c.fx); }
    },
    W(c) { const { g, u, ab, end, dir } = c; const n = ab.twin || 1;
      for (let i = 0; i < n; i++) { const o = (i - (n - 1) / 2) * ab.radius * 1.6, p = { x: clamp(end.x + dir.x * o, 0, g.size), z: clamp(end.z + dir.z * o, 0, g.size) };
        c.fx({ x: p.x, z: p.z, r: ab.radius, delay: 0.6 });
        delayed(g, u, 0.6, () => { for (const e of g.enemies(u, true)) if (dist(e, p) <= ab.radius) { g.damage(u, e, g.abDmg(u, ab) * (n > 1 ? 0.7 : 1), ab); applyDur(g, e, ab); } g.fx.push({ kind: 'kachi-rgb:spot-hit', id: u.id, x: P(p.x), z: P(p.z), r: ab.radius }); }); }
    },
    E(c) { const { g, u, ab, end } = c;
      const d0 = startDash(g, u, end, { ab, style: 'dash', speed: ab.speed || 40, onEnd: () => { const bs = ab.blinkStrike; if (!bs || u.state === 'dead') return;
        for (const e of g.enemies(u, true)) if (dist(e, u) <= bs.radius) g.damage(u, e, bs.dmg + 8 * (u.lvl - 1), { ...ab, dmgType: bs.dmgType });
        g.fx.push({ kind: 'kachi-rgb:dive-burst', id: u.id, x: P(u.x), z: P(u.z) }); } });
      c.fx({ x: d0.fx, z: d0.fz, x2: d0.tx, z2: d0.tz, dur: d0.dur });
    },
    F(c) { const { g, u, ab } = c; u.nhPhase = { start: g.time, until: g.time + (ab.durations?.buff || 10), every: ab.durations?.phase || 1.5, lock: null, cur: -1, ab }; stepPhase(g, u); c.fx({ x: u.x, z: u.z, dur: ab.durations?.buff || 10 }); },
  },
  'kachi-sysadmin': {
    W(c) { const { g, u, ab, targetId, tgt } = c; // Permission Denied
      const t = unitAt(g, targetId) || near(g, u, tgt, 3, o => o.team !== u.team);
      if (!t || t.team === u.team) return c.fx({ x: u.x, z: u.z, miss: 1 });
      const sil = ab.silence || ab.durations?.silence || 2, a2 = { ...ab, silence: 0 };
      const hit = ab.radius > 1 ? g.enemies(u, true).filter(e => dist(e, t) <= ab.radius) : [t];
      for (const e of hit) { g.damage(u, e, g.abDmg(u, ab), a2); cc(g, e, 'silence', sil); }
      c.fx({ x: u.x, z: u.z, x2: t.x, z2: t.z, target: t.id, r: ab.radius > 1 ? ab.radius : 0 });
    },
    R(c) { const { g, u, ab, end } = c; c.fx({ x: end.x, z: end.z, r: ab.radius, delay: 1 });
      delayed(g, u, 1, () => { for (const e of g.enemies(u, true)) if (dist(e, end) <= ab.radius) { g.damage(u, e, g.abDmg(u, ab), ab); applyDur(g, e, ab); } g.fx.push({ kind: 'kachi-sysadmin:restart', id: u.id, x: P(end.x), z: P(end.z), r: ab.radius }); });
    },
    F(c) { const { g, u, ab, end } = c; const d = ab.durations?.silence || 2;
      for (const e of g.enemies(u, true)) if (dist(e, end) <= ab.radius) { cc(g, e, 'silence', d); e.nhGlitchUntil = g.time + d; g.fx.push({ kind: 'hud-glitch', id: e.id, dur: d }); }
      delayed(g, u, d, () => { for (const e of g.enemies(u, true)) if (dist(e, end) <= ab.radius) g.damage(u, e, g.abDmg(u, ab), ab); g.fx.push({ kind: 'kachi-sysadmin:reboot', id: u.id, x: P(end.x), z: P(end.z), r: ab.radius }); });
      c.fx({ x: end.x, z: end.z, r: ab.radius, delay: d });
    },
  },
  'kachi-clipboard': {
    W(c) { const { g, u, ab, targetId, tgt } = c; // Cut and Paste
      const t = unitAt(g, targetId) || near(g, u, tgt, 3, o => o.team !== u.team);
      if (!t || t.team === u.team) return c.fx({ x: u.x, z: u.z, miss: 1 });
      g.damage(u, t, g.abDmg(u, ab), ab);
      if (t.state !== 'dead' && !t.guardian && !t.def?.boss) { const d = dist(u, t) || 1, k = Math.min(4, Math.max(0, d - 1.5)); startDash(g, t, { x: t.x - (t.x - u.x) / d * k, z: t.z - (t.z - u.z) / d * k }, { style: 'pulled', forced: true, speed: 30 }); }
      cc(g, t, 'stun', ab.stunRiposte || ab.durations?.stun || 0.4);
      c.fx({ x: t.x, z: t.z, x2: u.x, z2: u.z, target: t.id });
    },
    E(c) { const { g, u, ab, tgt, targetId } = c; const t = allyTarget(g, u, tgt, targetId);
      const lost = (t.nhLog || []).filter(([ts]) => ts >= g.time - 2).reduce((s, [, a]) => s + a, 0);
      heal(g, t, lost * (ab.healPct || 0.6) + 30 + 4 * u.lvl); if (ab.cleanse && t !== u) cleanse(g, t);
      c.fx({ x: t.x, z: t.z, id: t.id, src: u.id, amt: Math.round(lost) });
    },
    R(c) { const { g, u, ab, targetId, tgt } = c; // Layer Swap
      const t = unitAt(g, targetId) || near(g, u, tgt, 3, o => !o.creep);
      if (!t || t.guardian || t.def?.boss) return c.fx({ x: u.x, z: u.z, miss: 1 });
      const a = { x: u.x, z: u.z }, b = { x: t.x, z: t.z };
      c.fx({ x: a.x, z: a.z, x2: b.x, z2: b.z, target: t.id });
      u.x = b.x; u.z = b.z; t.x = a.x; t.z = a.z; u.dash = null; t.dash = null; u.moveTo = null;
      if (t.team !== u.team) { t.state = t.state === 'cast' ? 'idle' : t.state; t.castSlot = null; } // swap breaks channels
      const hit = new Set();
      for (const p of [a, b]) for (const e of g.enemies(u, true)) if (!hit.has(e) && dist(e, p) <= ab.radius) { hit.add(e); g.damage(u, e, g.abDmg(u, ab), ab); }
    },
    F(c) { const { g, u } = c; // the copy was taken in nhRecast (precheck); casting stores it for the paste
      const cp = copyCandidate(g, u, c.ab);
      if (cp) { u.nhCopy = { ab: { ...cp.ab, srcHero: cp.heroId, dmgMult: (cp.ab.dmgMult || 1) * (c.ab.copyPower || 0.7), shield: cp.ab.shield ? cp.ab.shield * (c.ab.copyPower || 0.7) : cp.ab.shield, mp: 0 }, until: g.time + (c.ab.copyWindow || 15), name: cp.ab.name };
        c.fx({ x: u.x, z: u.z, from: cp.casterId, name: cp.ab.name }); }
    },
  },
  'kachi-dronemaster': {
    Q(c) { const { g, u, ab, targetId, tgt } = c; const t = unitAt(g, targetId) || near(g, u, tgt, 3, o => o.team !== u.team);
      if (!t || t.team === u.team) return c.fx({ x: u.x, z: u.z, miss: 1 });
      const n = ab.twin || (ab.bounce ? 2 : 1);
      for (let i = 0; i < n; i++) dive(g, u, t, { ...ab, dmgMult: (ab.dmgMult || 1) * (n > 1 ? 0.6 : 1) }, i * 0.12, c.fx);
    },
    W(c) { const { g, u, ab, end } = c; const dur = ab.durations?.zone || 8, R = ab.radius || 8;
      (g.wards ??= []).push({ team: u.team, x: end.x, z: end.z, r: R, until: g.time + dur, sentry: 1 });
      effect(g, { owner: u, left: dur, tt: 0, step(g, ef, dt) { ef.left -= dt; ef.tt -= dt;
        if (ef.tt <= 0) { ef.tt = 0.5; for (const e of heroes(g.enemies(u, true))) if (dist(e, end) <= R) { addStatus(g, e, 'revealed', 1); if (ab.evolved && ab.dmg) g.damage(u, e, ab.dmg * 0.5, { ...ab, slot: 'W', dmgPerLvl: 0 }); } }
        return ef.left > 0; } });
      c.fx({ x: end.x, z: end.z, r: R, dur });
    },
    E(c) { const { g, u, ab, tgt, targetId } = c; const t = allyTarget(g, u, tgt, targetId), amt = shieldAmt(u, ab);
      giveShield(g, u, t, ab, amt); if (ab.healPct) heal(g, t, amt * ab.healPct);
      effect(g, { owner: u, left: ab.durations?.shield || 4, step(g, ef, dt) { ef.left -= dt; if (ef.left > 0 && t.state !== 'dead') return true;
        if (t.state !== 'dead') { for (const e of g.enemies(u, true)) if (dist(e, t) <= 3) g.damage(u, e, 40 + 8 * u.lvl, { ...ab, dmgType: 'magic', slot: 'E' }); g.fx.push({ kind: 'kachi-dronemaster:swarm-zap', id: t.id, x: P(t.x), z: P(t.z) }); }
        return false; } });
      c.fx({ x: t.x, z: t.z, id: t.id, src: u.id });
    },
    R(c) { const { g, u, ab, dir } = c; const a = { x: u.x, z: u.z }, b = { x: clamp(u.x + dir.x * ab.range, 0, g.size), z: clamp(u.z + dir.z * ab.range, 0, g.size) };
      c.fx({ x: a.x, z: a.z, x2: b.x, z2: b.z, delay: 0.8 });
      delayed(g, u, 0.8, () => { for (const e of g.enemies(u, true)) if (segDist(e, a, b) <= ab.radius) g.damage(u, e, g.abDmg(u, ab), ab); g.fx.push({ kind: 'kachi-dronemaster:bombs', id: u.id, x: P(a.x), z: P(a.z), x2: P(b.x), z2: P(b.z) }); });
    },
    F(c) { const { g, u, ab } = c; const sw = { n: ab.drones || 6, until: g.time + (ab.durations?.swarm || 8) };
      effect(g, { owner: u, tt: 0, step(g, ef, dt) { ef.tt -= dt; if (g.time >= sw.until || u.state === 'dead') return false;
        if (ef.tt > 0) return true; ef.tt = 0.6;
        const t = g.enemies(u).filter(e => dist(e, u) <= ab.range).sort((a, b) => (a.creep - b.creep) || a.hp - b.hp)[0];
        if (!t) return true;
        for (let i = 0; i < sw.n && t.state !== 'dead'; i++) g.damage(u, t, ab.dmg * (ab.dmgMult || 1), ab);
        g.fx.push({ kind: 'kachi-dronemaster:botnet-dive', id: u.id, target: t.id, n: sw.n, x: P(t.x), z: P(t.z) });
        if (t.state === 'dead' && !t.creep) sw.n += ab.spawnOnKill || 1;
        return true; } });
      c.fx({ x: u.x, z: u.z, n: sw.n, dur: ab.durations?.swarm || 8 });
    },
  },
};

function tether(g, u, t, ab, dur) {
  const ally = t.team === u.team, dmg = g.abDmg(u, ab), heal25 = 25;
  effect(g, { owner: u, left: dur, tt: 0, step(g, ef, dt) {
    ef.left -= dt; ef.tt -= dt;
    if (u.state === 'dead' || t.state === 'dead' || dist(u, t) > 11) { g.fx.push({ kind: 'kachi-cloud:tether-break', id: u.id, target: t.id }); return false; }
    t.nhTetherUntil = g.time + 0.2;
    if (ally) heal(g, t, heal25 * dt);
    else if (ef.tt <= 0) { ef.tt = 0.5; g.damage(u, t, dmg / (dur / 0.5), ab); slow(t, 0.2, 0.6); }
    return ef.left > 0; } });
  g.fx.push({ kind: 'kachi-cloud:tether', id: u.id, target: t.id, ally: ally ? 1 : 0, dur });
}
function ring(g, u, ab, d, fx) { // chakram out and back (each leg hits each enemy once)
  const R = ab.range || 12, hitOut = new Set(), hitBack = new Set(); let out = true, p = { x: u.x, z: u.z }, travelled = 0;
  effect(g, { owner: u, step(g, ef, dt) {
    const sp = (ab.speed || 34) * dt, from = { ...p };
    if (out) { p.x += d.x * sp; p.z += d.z * sp; travelled += sp; if (travelled >= R) out = false; }
    else { const k = dist(p, u) || 1; if (k <= sp + 0.5 || u.state === 'dead') return false; p.x += (u.x - p.x) / k * sp; p.z += (u.z - p.z) / k * sp; }
    const set = out ? hitOut : hitBack;
    for (const e of g.enemies(u, true)) if (!set.has(e) && segDist(e, from, p) <= Math.max(1, ab.radius)) {
      set.add(e); g.damage(u, e, g.abDmg(u, ab), ab);
      if (ab.bounce && out && set.size === 1) for (const o of g.enemies(u, true).filter(o => o !== e && dist(o, e) <= 6).slice(0, ab.bounce)) { g.damage(u, o, g.abDmg(u, ab) * 0.5, ab); g.fx.push({ kind: 'kachi-rgb:prism', id: u.id, x: P(e.x), z: P(e.z), x2: P(o.x), z2: P(o.z) }); }
    }
    return true; } });
  fx({ x: u.x, z: u.z, x2: u.x + d.x * R, z2: u.z + d.z * R, back: 1, speed: ab.speed || 34 });
}
function dive(g, u, t, ab, wait, fx) { // homing drone, explodes on arrival
  const p = { x: u.x, z: u.z }; let w = wait;
  effect(g, { owner: u, step(g, ef, dt) {
    if (w > 0) { w -= dt; return true; }
    if (t.state === 'dead') return false;
    const k = dist(p, t), sp = (ab.speed || 30) * dt;
    if (k > sp + 0.4) { p.x += (t.x - p.x) / k * sp; p.z += (t.z - p.z) / k * sp; return true; }
    for (const e of g.enemies(u, true)) if (dist(e, t) <= ab.radius) g.damage(u, e, g.abDmg(u, ab), ab);
    g.fx.push({ kind: 'kachi-dronemaster:dive-hit', id: u.id, x: P(t.x), z: P(t.z), r: ab.radius });
    return false; } });
  fx({ x: u.x, z: u.z, x2: t.x, z2: t.z, target: t.id, delay: wait });
}
function taunt(g, e, u, secs) {
  if (e.ccImmuneUntil > g.time || e.revealUntil > g.time) return;
  e.tauntUntil = g.time + secs * (1 - Math.min(0.6, e.st?.tenacity || 0)); e.tauntBy = u.id;
  e.attackTarget = u.id; e.order = { kind: 'attack', targetId: u.id }; e.moveTo = null;
}

// ---------------- dispatch ----------------
export function castNew(g, u, ab, tgt, targetId, end, dir, fx, reach) {
  const hid = ab.srcHero || u.heroId, h = H[hid];
  const key = (u.form === 'alt' && 'QWE'.includes(ab.slot) && !ab.srcHero ? 'fox' : '') + ab.slot;
  const fn = h?.[key];
  const c = { g, u, ab, tgt, targetId, end, dir, fx, reach };
  if (fn) { fn(c); return true; }
  if (!getHero(hid)?.nh) return false;
  if (ab.targetType === 'cone') { cone(g, u, ab, fx); return true; }
  if (ab.kind === 'projectile' && ab.twin > 1) { twinProj(g, u, ab, dir, ab.twin, fx); return true; }
  if (ab.kind === 'aoe' && !ab.durations?.tick) { // instant aoe with CC
    const c0 = ab.range ? end : { x: u.x, z: u.z };
    for (const e of g.enemies(u, true)) if (dist(e, c0) <= ab.radius) { g.damage(u, e, g.abDmg(u, ab), ab); applyDur(g, e, ab); }
    u.state = 'cast'; u.castTime = 0.3; fx({ x: c0.x, z: c0.z, r: ab.radius }); return true;
  }
  return false;
}

// Recast-to-trigger skills + prechecks. undefined = normal cast, null = handled, string = error.
export function nhRecast(g, u, slot, x, z, targetId) {
  const T = g.time;
  if (slot === 'W' && u.nhSave?.until > T) { // Rewind: snap back to the save point
    const S = u.nhSave; u.nhSave = null;
    g.fx.push({ kind: 'kachi-rewind:snap', id: u.id, x: P(u.x), z: P(u.z), x2: P(S.x), z2: P(S.z) });
    u.x = S.x; u.z = S.z; u.dash = null; u.moveTo = null; u.slowT = 0; u.slowPct = 0; u.rootUntil = 0;
    if (S.ab.healPct && S.hp > u.hp) heal(g, u, (S.hp - u.hp) * S.ab.healPct);
    return null;
  }
  if (slot !== 'F') return undefined;
  if (u.nhRewind?.until > T) { doRewind(g, u); return null; }
  if (u.nhGamble?.until > T) { vent(g, u); return null; }
  if (u.nhPhase?.until > T && u.nhPhase.lock == null) { u.nhPhase.lock = u.nhPhase.cur; g.fx.push({ kind: 'kachi-rgb:phase-lock', id: u.id, phase: PHASES[u.nhPhase.cur], x: P(u.x), z: P(u.z) }); return null; }
  if (u.nhCopy?.until > T) { // paste the copied ultimate
    const ab = { ...u.nhCopy.ab, slot: 'F' }; u.nhCopy = null;
    const tx = Number.isFinite(+x) ? +x : u.x, tz = Number.isFinite(+z) ? +z : u.z;
    u.rot = Math.atan2(tx - u.x, tz - u.z);
    g.fx.push({ kind: 'kachi-clipboard:paste', id: u.id, x: P(u.x), z: P(u.z), name: ab.name, src: ab.srcHero });
    g.castAbilityNow(u, ab, { x: tx, z: tz }, targetId);
    return null;
  }
  if (getHero(u.heroId)?.super?.kind === 'copyult' && u.lvl >= 18 && !(u.cds.F > 0) && !copyCandidate(g, u, getHero(u.heroId).super)) return 'nothing to copy';
  return undefined;
}
function copyCandidate(g, u, sp) {
  const T = g.time;
  return (g.nhUlts || []).filter(r => r.team !== u.team && r.t >= T - (sp.copyWindow || 15) && dist(r, u) <= (sp.range || 18) && !(r.ab.kind === 'copyult')).sort((a, b) => b.t - a.t)[0] || null;
}

// After a successful cast (mana spent): passives that react to casting.
export function nhOnCast(g, u, slot, ab, mpCost, tgt, targetId) {
  const T = g.time, p = pv(u);
  if ((slot === 'R' || slot === 'F') && !u.creep) { (g.nhUlts ??= []).push({ team: u.team, heroId: u.heroId, casterId: u.id, x: u.x, z: u.z, t: T, ab: { ...ab, slot } }); if (g.nhUlts.length > 12) g.nhUlts.shift(); }
  if (!p) return;
  if (p.type === 'rhythm' && u.nhBeat) { u.mp = Math.min(u.maxMp, u.mp + mpCost * 0.2); u.nhBeat = false; }
  if (p.type === 'heat' && slot === 'Q') addHeat(g, u, 20);
  if (u.form === 'alt' && slot === 'Q' && targetId) { const t = g.units.get(targetId); if (t?.marks?.[u.id]?.Q >= T - 4) { u.mp = Math.min(u.maxMp, u.mp + mpCost); g.fx.push({ kind: 'kachi-kitsune:free-pounce', id: u.id }); } }
  if (p.type === 'echoCast' && (slot === 'Q' || slot === 'W') && !ab.echo && Math.random() < p.chance) // Clipboard History
    (g.pendingCasts ||= []).push({ u, ab: { ...ab, slot, echo: true, dmgMult: (ab.dmgMult || 1) * p.pct }, tgt, targetId, at: T + 0.5 + (ab.impactMs || 0) / 1000 });
  for (const cl of g.units.values()) if (cl.nhClone && cl.master === u.id && cl.state !== 'dead' && 'QWER'.includes(slot)) // Dual Monitor clones mirror skills
    (g.pendingCasts ||= []).push({ u: cl, ab: { ...ab, slot, echo: true, dmgMult: (ab.dmgMult || 1) * cl.nhClone }, tgt, targetId, at: T + (ab.impactMs || 0) / 1000 + 0.05 });
}

// ---------------- stats / damage hooks ----------------
export function nhStats(u, st) {
  for (const b of Object.values(u.nhB || {})) { if (b.speed) st.speed *= 1 + b.speed; if (b.ias) st.ias = (st.ias || 0) + b.ias; if (b.armor) st.armor = (st.armor || 0) + b.armor; }
  if (u.nhHeat) st.ias = (st.ias || 0) + u.nhHeat * 0.004;
}
const PHASES = ['red', 'blue', 'cyan'];
export function nhDamageMul(g, src, tgt, amount, ab) {
  const T = g.time;
  if (src?.nhClone && ab) amount *= src.nhClone / 0.35; // clone skills: 60% (illusionDmg applies 35% afterwards)
  const p = pv(src);
  if (p && ab) {
    if (p.type === 'stackHit') { const s = tgt.nhFrag?.[src.id]; if (s && s.until > T) amount *= 1 + s.n * (ab.slot === 'R' ? 0.12 : p.perStack); }
    if (p.type === 'silenceAmp' && ab.dmgType === 'magic' && (tgt.silenceUntil > T || tgt.stun > 0)) amount *= 1 + p.bonus;
  }
  if (src?.nhPhase?.until > T && src.nhPhase.cur === 0) amount *= 1 + (src.nhPhase.ab.phases?.red?.dmg || 0.35);
  if (src && ab && g.nhWalls?.length) for (const w of g.nhWalls) if (w.team === src.team && w.owner !== src && segCross(src, tgt, w.a, w.b)) { amount *= 1 + w.bonus; break; }
  const q = pv(tgt);
  if (q?.type === 'frontBlock' && src && Math.abs(angDiff(Math.atan2(src.x - tgt.x, src.z - tgt.z), tgt.rot || 0)) <= (q.arc || 1.6) / 2) amount *= 1 - q.blockPct;
  if (tgt.nhDrUntil > T) amount *= 1 - (tgt.nhDr || 0);
  return amount;
}
const ccw = (a, b, c) => (c.z - a.z) * (b.x - a.x) > (b.z - a.z) * (c.x - a.x);
const segCross = (a, b, c, d) => ccw(a, c, d) !== ccw(b, c, d) && ccw(a, b, c) !== ccw(a, b, d);

// After a skill hit landed (ab set).
export function nhOnHit(g, src, tgt, ab) {
  if (!src || src.creep || !ab) return;
  if (src.heroId === 'kachi-firewall' && ab.slot === 'Q' && !tgt.creep && src.dash?.ab === ab) { cc(g, tgt, 'stun', ab.durations?.stun || 0.6); if (!ab.pierce) { src.dash = null; src.state = 'idle'; } }
  if (src.heroId === 'kachi-defrag' && ab.slot === 'Q') frag(g, src, tgt, 2);
}
function frag(g, u, t, n) { const p = pv(u); if (!p || p.type !== 'stackHit' || t.state === 'dead') return; const s = ((t.nhFrag ??= {})[u.id] ??= { n: 0, until: 0 }); if (s.until < g.time) s.n = 0; s.n = Math.min(p.stacks, s.n + n); s.until = g.time + p.dur; }

export function nhBasicMul(g, u, t) {
  const p = pv(u); if (!p) return 1;
  let m = 1;
  if (p.type === 'rhythm' && ++u.nhBeatN % p.every === 0) { m *= 1 + p.bonus; u.nhBeat = true; g.fx.push({ kind: 'kachi-rgb:beat', id: u.id, x: P(t.x), z: P(t.z) }); }
  if (p.type === 'momentum' && u.nhMoved > 0.5) { m *= 1 + Math.min(p.max, u.nhMoved * p.perUnit); u.nhMoved = 0; }
  return m;
}
export function nhOnBasic(g, u, t) {
  const p = pv(u); if (!p) return;
  const T = g.time, base = u.st.attackDmg;
  u.nhLastHit = T;
  if (p.type === 'heat') { addHeat(g, u, p.perHit); if (u.nhNitroUntil > T) for (const e of g.enemies(u, true)) if (e !== t && dist(e, t) <= 2.5) g.damageRaw(u, e, base * 0.4, 'physical'); }
  if (p.type === 'stackHit') frag(g, u, t, 1);
  if (u.nhSlowNext && u.nhB?.spin?.until > T && t.state !== 'dead' && ++u.nhSlowN % u.nhSlowNext === 0) { slow(t, 0.4, 1.5); if (u.nhSlowNext === 1) u.nhSlowNext = 0; }
  if (p.type === 'drones' && t.state !== 'dead') {
    const tw0 = tw(u), n = tw0?.drones ? (r3(u) ? tw0.r3.droneN : tw0.drones.n) : p.n;
    g.damageRaw(u, t, n * (p.dmg + p.perLvl * (u.lvl - 1)), 'magic');
    g.fx.push({ kind: 'kachi-dronemaster:wingmates', id: u.id, target: t.id, n });
  }
  const w = tw(u); if (!w) return;
  const n = (u.nhAwN = (u.nhAwN || 0) + 1);
  if (w.bash && n % w.bash.every === 0) { const R = r3(u) ? w.r3.bashRadius : w.bash.radius; for (const e of g.enemies(u, true)) if (dist(e, t) <= R) { if (e !== t) g.damageRaw(u, e, base * w.bash.pct, 'physical'); cc(g, e, 'stun', w.bash.stun); } g.fx.push({ kind: 'aw-bash', id: u.id, x: P(t.x), z: P(t.z), r: R }); }
  if (w.quake && n % w.quake.every === 0) { const R = r3(u) ? w.r3.quakeRadius : w.quake.radius; for (const e of g.enemies(u, true)) if (dist(e, t) <= R) { if (e !== t) g.damageRaw(u, e, base * w.quake.pct, 'physical'); slow(e, w.quake.slow, 1.5); } g.fx.push({ kind: 'aw-quake', id: u.id, x: P(t.x), z: P(t.z), r: R }); }
  if (w.flurry && n % w.flurry.every === 0) { const k = r3(u) ? w.r3.flurryHits : w.flurry.hits; for (let i = 0; i < k && t.state !== 'dead'; i++) g.damageRaw(u, t, base * w.flurry.pct, 'physical'); g.fx.push({ kind: 'aw-flurry', id: u.id, target: t.id, n: k }); }
  if (w.afterimage && n % w.afterimage.every === 0 && t.state !== 'dead') { g.damageRaw(u, t, base * (r3(u) ? w.r3.afterimagePct : w.afterimage.pct), 'physical'); g.fx.push({ kind: 'aw-afterimage', id: u.id, target: t.id, x: P(u.x), z: P(u.z) }); }
  if (w.bounce) { const k = r3(u) ? w.r3.bounceN : w.bounce.n; let from = t; const seen = new Set([t]);
    for (let i = 0; i < k; i++) { const nx = g.enemies(u).filter(e => !seen.has(e) && dist(e, from) <= w.bounce.radius).sort((a, b) => dist(a, from) - dist(b, from))[0]; if (!nx) break; seen.add(nx); g.damageRaw(u, nx, base * w.bounce.pct, 'physical'); g.fx.push({ kind: 'aw-bounce', id: u.id, x: P(from.x), z: P(from.z), x2: P(nx.x), z2: P(nx.z) }); from = nx; } }
  if (w.silenceHit && n % w.silenceHit.every === 0) { cc(g, t, 'silence', r3(u) ? w.r3.silenceDur : w.silenceHit.dur); g.fx.push({ kind: 'aw-silence', id: u.id, target: t.id }); }
  if (w.ink) { const k = r3(u) ? w.r3.inkChain : w.ink.chain; let from = t; const seen = new Set([t]);
    for (let i = 0; i < k; i++) { const nx = g.enemies(u).filter(e => !seen.has(e) && dist(e, from) <= 6).sort((a, b) => dist(a, from) - dist(b, from))[0]; if (!nx) break; seen.add(nx); g.damageRaw(u, nx, base * w.ink.pct, 'magic'); g.fx.push({ kind: 'aw-ink', id: u.id, x: P(from.x), z: P(from.z), x2: P(nx.x), z2: P(nx.z) }); from = nx; } }
}

// damageRaw: Cloud Sync splits damage evenly between linked allies. Returns true when it handled the hit.
export function nhLinkSplit(g, src, tgt, amount, type) {
  const L = tgt.nhLink; if (!L || g.nhSplitting) return false;
  if (!(L.until > g.time)) { tgt.nhLink = null; return false; }
  const live = L.members.filter(m => m.state !== 'dead'); if (live.length < 2) return false;
  g.nhSplitting = true; try { for (const m of live) g.damageRaw(src, m, amount / live.length, type); } finally { g.nhSplitting = false; }
  return true;
}
export function nhOnDamaged(g, t, amount) { if (amount > 0 && !t.creep && getHero(t.heroId)) { (t.nhLog ??= []).push([g.time, amount]); if (t.nhLog.length > 30) t.nhLog.splice(0, 10); } }

// ---------------- per-unit upkeep ----------------
function addHeat(g, u, n) { setHeat(g, u, Math.min(100, (u.nhHeat || 0) + n)); }
function setHeat(g, u, v) { const old = Math.floor((u.nhHeat || 0) / 5); u.nhHeat = v; if (Math.floor(v / 5) !== old) g.recalc(u); }
function vent(g, u) { const G = u.nhGamble; u.nhGamble = null; if (u.nhB) delete u.nhB.gamble; g.recalc(u);
  const ab = G.ab, dmg = (ab.dmg || 60) + G.taken;
  for (const e of g.enemies(u, true)) if (dist(e, u) <= (ab.radius || 5)) g.damage(u, e, dmg, { ...ab, slot: 'F', dmgPerLvl: 0, dmg });
  g.fx.push({ kind: 'kachi-overclocker:vent-gamble', id: u.id, x: P(u.x), z: P(u.z), r: ab.radius || 5, dmg: Math.round(dmg) });
}
function doRewind(g, u) { const S = u.nhRewind; u.nhRewind = null;
  g.fx.push({ kind: 'kachi-rewind:rewind', id: u.id, x: P(u.x), z: P(u.z), x2: P(S.x), z2: P(S.z) });
  u.x = S.x; u.z = S.z; u.dash = null; u.moveTo = null; u.hp = Math.min(u.maxHp, Math.max(1, S.hp)); u.mp = Math.min(u.maxMp, S.mp);
  for (const e of g.enemies(u, true)) if (dist(e, u) <= (S.ab.radius || 3)) g.damage(u, e, S.ab.dmg || 150, { ...S.ab, slot: 'F' });
}
function stepPhase(g, u) { const F = u.nhPhase, cur = F.lock ?? Math.floor((g.time - F.start) / F.every) % 3;
  if (cur !== F.cur) { F.cur = cur; nhB(g, u, 'phase', F.until, cur === 1 ? { armor: F.ab.phases?.blue?.armor || 12 } : {}); g.fx.push({ kind: 'kachi-rgb:phase', id: u.id, phase: PHASES[cur], x: P(u.x), z: P(u.z) }); }
}
export function nhTick(g, u, dt) {
  const T = g.time;
  if (u.nhB) { let ch = false; for (const k in u.nhB) if (u.nhB[k].until <= T) { delete u.nhB[k]; ch = true; } if (ch) g.recalc(u); }
  if (u.nhSave && u.nhSave.until <= T) u.nhSave = null;
  if (u.nhRewind && u.nhRewind.until <= T) doRewind(g, u);
  if (u.nhGamble) { const dmg = u.maxHp * (u.nhGamble.ab.heatDps || 0.03) * dt; u.hp = Math.max(1, u.hp - dmg); u.nhGamble.taken += dmg; if (u.nhGamble.until <= T) vent(g, u); }
  if (u.nhPhase) { if (u.nhPhase.until <= T) { u.nhPhase = null; if (u.nhB?.phase) { delete u.nhB.phase; g.recalc(u); } }
    else { stepPhase(g, u); if (u.nhPhase.cur === 2) { const c = u.nhPhase.ab.phases?.cyan || {}; for (const a of g.allies(u)) if (!a.creep && dist(a, u) <= (c.radius || 6)) heal(g, a, (c.heal || 40) * dt); } } }
  if (u.nhLink && !(u.nhLink.until > T)) u.nhLink = null;
  if (u.nhCopy && u.nhCopy.until <= T) u.nhCopy = null;
  const p = pv(u); if (!p) return;
  if (p.type === 'heat') {
    if (u.nhNitroUntil > T) { if (u.nhHeat !== 100) setHeat(g, u, 100); }
    else { if (T - (u.nhLastHit || -9) > 3 && u.nhHeat > 0) setHeat(g, u, Math.max(0, u.nhHeat - 10 * dt)); if (u.nhHeat >= 100) u.hp = Math.max(1, u.hp - u.maxHp * 0.01 * dt); }
  }
  if (p.type === 'momentum') { const l = u.nhLastPos; if (l) { const d = Math.hypot(u.x - l.x, u.z - l.z); u.nhMoved = Math.max(0, (u.nhMoved || 0) * (1 - dt / 2) + (d < 3 ? d : 0)); } u.nhLastPos = { x: u.x, z: u.z }; }
  if (p.type === 'allyRegen' && g.tick % 4 === 0) for (const a of g.allies(u)) if (!a.creep && dist(a, u) <= p.radius) heal(g, a, p.regen * (a.hp < a.maxHp * 0.3 ? 2 : 1) * dt * 4);
  const w = tw(u);
  if (w?.tetherAll && g.tick % 4 === 0) { const k = r3(u) ? w.r3.tetherN : w.tetherAll.n; for (const a of heroes(g.allies(u)).filter(a => a !== u && dist(a, u) <= 8).sort((a, b) => a.hp / a.maxHp - b.hp / b.maxHp).slice(0, k)) { heal(g, a, w.tetherAll.heal * dt * 4); a.nhTetherUntil = T + 0.3; } }
}

// ---------------- snapshot ----------------
export function nhStatuses(g, u) {
  const T = g.time, s = [];
  if (u.tauntUntil > T) s.push('taunt');
  if (u.nhTetherUntil > T) s.push('tether');
  if (u.nhLink?.until > T) s.push('link');
  if (u.nhGlitchUntil > T) s.push('glitch');
  if (u.nhHeat >= 100) s.push('overheat');
  if (u.nhPhase?.until > T) s.push('phase-' + PHASES[u.nhPhase.cur]);
  if (u.nhSave?.until > T || u.nhRewind?.until > T) s.push('savepoint');
  if (u.nhFrag) for (const k in u.nhFrag) if (u.nhFrag[k].until > T && u.nhFrag[k].n > 0) { s.push('fragmented'); break; }
  return s;
}
export function nhSnap(g, u) {
  if (u.creep) return {};
  const o = {};
  if (u.nhHeat > 0) o.heat = Math.round(u.nhHeat);
  if (u.nhCopy?.until > g.time) o.copy = u.nhCopy.name;
  if (u.nhSave?.until > g.time) o.save = { x: P(u.nhSave.x), z: P(u.nhSave.z) };
  if (u.nhRewind?.until > g.time) o.save = { x: P(u.nhRewind.x), z: P(u.nhRewind.z) };
  if (u.nhPhase?.until > g.time) o.phase = PHASES[u.nhPhase.cur] + (u.nhPhase.lock != null ? '!' : '');
  return Object.keys(o).length ? { nh: o } : {};
}

// Mark heroes handled here; small data patches the engine relies on.
import { HEROES } from '../shared.js';
for (const id of Object.keys(H)) if (HEROES[id]) HEROES[id].nh = true;
if (HEROES['kachi-firewall']) HEROES['kachi-firewall'].abilities.E.reveal = 3;
if (HEROES['kachi-rewind']) HEROES['kachi-rewind'].abilities.Q.pierce = true;
if (HEROES['kachi-kitsune']?.forms) HEROES['kachi-kitsune'].forms.alt.abilities.E.spellVamp = 0.2;
