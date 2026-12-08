// Ability kinds + ongoing effects (projectiles, zones).
import { dist, segDist, clamp } from './vec.js';
import { getHero } from '../shared.js';
import { cc, castBuffs } from './status.js';
import { castTimestop } from './timestop.js';
import { castNew, nhInit } from './newheroes.js';

export function castAbility(g, u, ab, tgt, targetId) {
  const dx = tgt.x - u.x, dz = tgt.z - u.z, d = Math.hypot(dx, dz) || 1e-9;
  const range = ab.range || 8;
  const reach = Math.min(d, range);
  const end = { x: u.x + (dx / d) * reach, z: u.z + (dz / d) * reach };
  const dir = { x: dx / d, z: dz / d };
  const fx = extra => g.fx.push({ kind: `${u.heroId}:${ab.kind}`, id: u.id, slot: ab.slot, ...(ab.evolved ? { evo: 1, evoName: ab.evoName } : {}), ...extra });

  if (ab.kind !== 'shield') castBuffs(g, u, ab); // ccImmune / evade / invis / reflect / cleanse / hot
  if (ab.resetSlot && u.cds[ab.resetSlot] != null) u.cds[ab.resetSlot] = 0; // evolved: refresh another skill
  if (castNew(g, u, ab, tgt, targetId, end, dir, fx, reach)) return; // 10 new heroes (newheroes.js)
  switch (ab.kind) {
    case 'backstab': { // Shadow: appear behind the enemy nearest the target point, hit around her
      const v = g.enemies(u).filter(e => dist(e, end) <= 3 && dist(e, u) <= range + 2).sort((a, b) => dist(a, end) - dist(b, end))[0];
      const p = v ? { x: v.x + dir.x * 1.2, z: v.z + dir.z * 1.2 } : end;
      fx({ x: u.x, z: u.z, x2: p.x, z2: p.z, ...(v ? { target: v.id } : {}) });
      u.x = clamp(p.x, 0, g.size); u.z = clamp(p.z, 0, g.size); u.moveTo = null;
      if (v) u.rot = Math.atan2(v.x - u.x, v.z - u.z);
      for (const e of g.enemies(u, true)) if (dist(e, u) <= ab.radius) g.damage(u, e, g.abDmg(u, ab), ab);
      break;
    }
    case 'dash': { // move through enemies, hitting each on the line (reverse: backflip away from the cursor)
      const to = ab.reverse ? { x: u.x - dir.x * range, z: u.z - dir.z * range } : end;
      const d0 = startDash(g, u, to, { ab, style: ab.reverse ? 'flip' : 'dash' }); // travels over time; hits each enemy as it passes (stepDash)
      fx({ x: d0.fx, z: d0.fz, x2: d0.tx, z2: d0.tz, dur: d0.dur });
      break;
    }
    case 'blink': {
      fx({ x: u.x, z: u.z, x2: end.x, z2: end.z });
      u.x = clamp(end.x, 0, g.size); u.z = clamp(end.z, 0, g.size);
      u.moveTo = null; u.state = 'idle';
      if (ab.blinkStrike) { const bs = ab.blinkStrike; // evolved: arrival burst
        for (const e of g.enemies(u, true)) if (dist(e, u) <= bs.radius) g.damage(u, e, bs.dmg + 8 * (u.lvl - 1), { ...ab, dmgType: bs.dmgType });
        fx({ x: u.x, z: u.z, evolved: true }); }
      break;
    }
    case 'projectile':
    case 'pull':
      { const sid = 's' + (++g.projSeq); // moves on the server; snapshot 'prj' carries its position under this id
        g.effects.push({ type: 'proj', sid, kind: ab.kind, owner: u, x: u.x, z: u.z, dir, left: range, ab });
        fx({ pid: sid, x: u.x, z: u.z, x2: u.x + dir.x * range, z2: u.z + dir.z * range }); }
      break;
    case 'shield': {
      let t = targetId && g.units.get(targetId);
      if (!t || t.team !== u.team || t.state === 'dead') {
        t = u; let best = 4;
        for (const a of g.allies(u)) { const dd = dist(a, tgt); if (dd < best) { best = dd; t = a; } }
      }
      const pv = getHero(u.heroId)?.passive, boost = pv?.type === 'shieldBoost' && t.hp < t.maxHp * 0.5 ? 1 + pv.bonus : 1;
      const sh = ((ab.shield ?? 150) + (ab.shieldPerLvl ?? 0) * (u.lvl - 1)) * boost;
      const targets = ab.shieldAoE ? g.allies(u).filter(a => !a.creep && dist(a, t) <= ab.shieldAoE) : [t];
      if (!targets.includes(t)) targets.push(t);
      for (const a of targets) {
        a.shield = Math.max(a.shield || 0, sh);
        g.effects.push({ type: 'shield', target: a, left: ab.duration });
        if (ab.hot || ab.cleanse) castBuffs(g, u, ab, a); // HoT / cleanse go to the shielded ally
        if (ab.healPct) a.hp = Math.min(a.maxHp, a.hp + sh * ab.healPct); // evolved: also heals
      }
      fx({ x: t.x, z: t.z, id: t.id, src: u.id });
      break;
    }
    case 'counter':
      u.counter = ab.duration; u.blockPct = ab.blockPct ?? 0.8; u.riposte = g.abDmg(u, ab); u.stunRiposte = ab.stunRiposte || 0;
      fx({ x: u.x, z: u.z });
      break;
    case 'zone': {
      if (ab.selfShield) { u.shield = Math.max(u.shield, ab.selfShield); g.effects.push({ type: 'shield', target: u, left: ab.duration }); }
      const c = ab.range ? end : { x: u.x, z: u.z };
      const offs = ab.twin ? [-ab.twin / 2, ab.twin / 2] : [0]; // evolved: twin zones side by side
      for (const o of offs) g.effects.push({ type: 'zone', follow: !ab.range, owner: u, x: clamp(c.x - dir.z * o, 0, g.size), z: clamp(c.z + dir.x * o, 0, g.size), left: ab.duration, tickT: 0, ab });
      fx({ x: c.x, z: c.z });
      break;
    }
    // ---- secret super ultimates (slot F) ----
    case 'requiem': { // Feudal: dash-chain to every recently marked enemy hero in range
      const marked = g.enemies(u).filter(e => !e.creep && dist(u, e) <= range &&
        Object.values(e.marks?.[u.id] || {}).some(t => t >= g.time - (ab.markWindow || 6)));
      const next = (i) => { // dash to each marked hero in turn, striking on arrival
        const e = marked[i];
        if (!e) { u.state = 'cast'; u.castTime = 0.4; return; }
        fx({ x: u.x, z: u.z, x2: e.x, z2: e.z, id: e.id });
        startDash(g, u, e, { style: 'dash', speed: 40, onEnd: () => { if (e.state !== 'dead') g.damage(u, e, g.abDmg(u, ab), ab); next(i + 1); } });
      };
      u.moveTo = null; next(0);
      break;
    }
    case 'fortress': { // Engineer: square of turret zones around the target point
      const k = ab.spread || 5;
      for (const [ox, oz] of [[-1, -1], [1, -1], [-1, 1], [1, 1]].slice(0, ab.turrets || 4)) {
        const c = { x: clamp(end.x + ox * k * 0.7, 0, g.size), z: clamp(end.z + oz * k * 0.7, 0, g.size) };
        g.effects.push({ type: 'zone', follow: false, owner: u, x: c.x, z: c.z, left: ab.duration, tickT: 0, ab });
      }
      fx({ x: end.x, z: end.z });
      break;
    }
    case 'orbital': { // Ranger: delayed beam anywhere on the map
      g.effects.push({ type: 'delayed', owner: u, x: tgt.x, z: tgt.z, left: ab.delay || 1.75, ab });
      fx({ x: tgt.x, z: tgt.z, delay: ab.delay || 1.75, radius: ab.radius });
      break;
    }
    case 'timestop': castTimestop(g, u, ab, end); break; // Mage F: Ctrl+Z Freeze
    case 'blackout': { // Shadow: blind all enemy heroes, crit buff for herself
      const d = ab.durations || {};
      for (const e of g.enemies(u)) if (!e.creep) { e.blindUntil = g.time + (d.blind || 4); e.blindMiss = ab.missPct ?? 0.6; }
      u.critUntil = g.time + (d.crit || 5); u.critMult = ab.critMult || 1.8;
      fx({ x: u.x, z: u.z });
      break;
    }
    case 'aoe':
    default: {
      const c = ab.range ? end : { x: u.x, z: u.z };
      for (const e of g.enemies(u, true)) if (dist(e, c) <= ab.radius) g.damage(u, e, g.abDmg(u, ab), ab);
      u.state = 'cast'; u.castTime = 0.3;
      fx({ x: c.x, z: c.z });
    }
  }
}

// Forced/self movement over time (dash, backflip, leap, pull, knockback) instead of one-tick teleports.
// Speed ~25-35 u/s, duration from distance, clamped to the map; same distance + damage as before.
// fx 'dash' {id, x,z, x2,z2, dur, style} lets the client play the dash clip, trail and afterimages.
export function startDash(g, u, to, o = {}) {
  const tx = clamp(to.x, 0, g.size), tz = clamp(to.z, 0, g.size), d = Math.hypot(tx - u.x, tz - u.z);
  const dur = Math.max(0.1, d / (o.speed || 30));
  if (u.dash?.onEnd) { const f = u.dash.onEnd; u.dash = null; f(); } // a new dash replaces the old one
  u.dash = { fx: u.x, fz: u.z, tx, tz, t: 0, dur, ab: o.ab, hit: new Set(), forced: !!o.forced, onEnd: o.onEnd };
  u.moveTo = null;
  if (d > 0.05) { u.rot = o.style === 'flip' || o.style === 'pulled' || o.style === 'knock' ? Math.atan2(u.x - tx, u.z - tz) : Math.atan2(tx - u.x, tz - u.z); }
  g.fx.push({ kind: 'dash', id: u.id, style: o.style || 'dash', x: Math.round(u.x * 100) / 100, z: Math.round(u.z * 100) / 100, x2: Math.round(tx * 100) / 100, z2: Math.round(tz * 100) / 100, dur: Math.round(dur * 1000) / 1000 });
  return u.dash;
}
// Returns true while the dash owns the unit this tick.
export function stepDash(g, u, dt) {
  const D = u.dash; if (!D) return false;
  if (u.state === 'dead' || (!D.forced && u.stun > 0)) { u.dash = null; return false; } // stun interrupts a self-dash where it is
  const from = { x: u.x, z: u.z };
  D.t = Math.min(D.dur, D.t + dt); const k = D.t / D.dur;
  u.x = D.fx + (D.tx - D.fx) * k; u.z = D.fz + (D.tz - D.fz) * k;
  if (D.ab && D.ab.radius) for (const e of g.enemies(u, true)) if (!D.hit.has(e) && segDist(e, from, u) <= D.ab.radius) { D.hit.add(e); g.damage(u, e, g.abDmg(u, D.ab), D.ab); }
  if (k >= 1) { u.dash = null; if (u.state !== 'dead' && !D.forced && u.state !== 'cast') u.state = 'idle'; D.onEnd?.(); }
  return true;
}

export function updateEffects(g, dt) {
  const keep = [];
  for (const ef of g.effects) {
    if (ef.type === 'proj') {
      const step = Math.min(ef.ab.speed * dt, ef.left);
      const from = { x: ef.x, z: ef.z };
      ef.x += ef.dir.x * step; ef.z += ef.dir.z * step; ef.left -= step;
      const hit = g.enemies(ef.owner, true).find(e => !ef.hitSet?.has(e) && segDist(e, from, ef) <= Math.max(1, ef.ab.radius));
      if (hit) {
        const ab = ef.ab.bounce && !ef.hops ? { ...ef.ab, silence: 0 } : ef.ab; // ricochet: only bounced hits silence
        g.hitCtx = { pid: ef.sid }; g.damage(ef.owner, hit, g.abDmg(ef.owner, ab), ab); g.hitCtx = null;
        if (ef.kind === 'pull') { // drag target next to caster
          const o = ef.owner, d = dist(o, hit) || 1, k = ef.ab.pullTo ?? 2;
          startDash(g, hit, { x: o.x + ((hit.x - o.x) / d) * k, z: o.z + ((hit.z - o.z) / d) * k }, { style: 'pulled', forced: true, speed: 32 });
          hit.moveTo = null;
          cc(g, hit, 'stun', ef.ab.durations?.stun ?? 0);
        }
        (ef.hitSet ??= new Set()).add(hit);
        if (ef.ab.pierce && ef.left > 0) { keep.push(ef); continue; } // evolved: pierce
        if ((ef.hops || 0) < (ef.ab.bounce || 0)) { // evolved: bounce to the nearest other enemy
          const nx = g.enemies(ef.owner, true).filter(e => !ef.hitSet.has(e) && dist(e, hit) <= 8).sort((a, b) => dist(a, hit) - dist(b, hit))[0];
          if (nx) { const d = dist(hit, nx) || 1; Object.assign(ef, { x: hit.x, z: hit.z, dir: { x: (nx.x - hit.x) / d, z: (nx.z - hit.z) / d }, left: 9, hops: (ef.hops || 0) + 1 }); keep.push(ef); continue; }
        }
        continue;
      }
      if (ef.left > 0) keep.push(ef);
    } else if (ef.type === 'zone') {
      ef.left -= dt; ef.tickT -= dt;
      if (ef.follow) { if (ef.owner.state === 'dead') continue; ef.x = ef.owner.x; ef.z = ef.owner.z; }
      if (ef.tickT <= 0) {
        ef.tickT = ef.ab.tick; // dmg applied each tick
        for (const e of g.enemies(ef.owner, true)) if (dist(e, ef) <= ef.ab.radius) {
          if (ef.ab.rootOnce && !(ef.rooted ??= new Set()).has(e)) { ef.rooted.add(e); cc(g, e, 'root', ef.ab.rootOnce); } // evolved root
          g.damage(ef.owner, e, g.abDmg(ef.owner, ef.ab), ef.ab);
          if (ef.ab.slowPct) { e.slowPct = ef.ab.slowPct; e.slowT = ef.ab.durations?.slow ?? 1; }
        }
        g.fx.push({ kind: 'zone', x: ef.x, z: ef.z, id: ef.owner.id });
      }
      if (ef.left > 0) keep.push(ef);
    } else if (ef.type === 'aproj') { // homing basic-attack projectile; a blink (sudden jump) makes it miss
      const t = ef.target, dd = dist(ef, t);
      if (t.state === 'dead' || dd > ef.last + 3) { g.fx.push({ kind: 'projEnd', pid: ef.pid }); continue; }
      const step = ef.speed * dt;
      if (dd <= step + 0.5) { g.landBasic(ef.owner, t, ef.hit, ef.pid); continue; }
      ef.x += (t.x - ef.x) / dd * step; ef.z += (t.z - ef.z) / dd * step; ef.last = dd - step;
      keep.push(ef);
    } else if (ef.type === 'delayed') {
      ef.left -= dt;
      if (ef.left > 0) { keep.push(ef); continue; }
      for (const e of g.enemies(ef.owner, true)) if (dist(e, ef) <= ef.ab.radius) g.damage(ef.owner, e, g.abDmg(ef.owner, ef.ab), ef.ab);
      g.fx.push({ kind: `${ef.owner.heroId}:orbital-hit`, x: ef.x, z: ef.z, id: ef.owner.id });
    } else if (ef.type === 'nh') { // new-hero effects (newheroes.js)
      if (ef.step(g, ef, dt)) keep.push(ef);
    } else if (ef.type === 'shield') {
      ef.left -= dt;
      if (ef.left > 0 && ef.target.shield > 0) keep.push(ef); else ef.target.shield = 0;
    }
  }
  g.effects = keep;
}

nhInit(startDash);
