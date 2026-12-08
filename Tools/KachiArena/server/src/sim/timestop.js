// "Ctrl+Z Freeze" time-stop dome (Mage F, kind 'timestop'). docs/STUDY-TRANSFORM-ULTIMATES.md owner idea A.
// Enemies inside at cast freeze (no movement, casting, attacks, cooldown/regen ticks); enemy projectiles inside hang mid-air.
// Damage dealt to a frozen unit is BANKED (raw, pre-mitigation, per source/type) and released x bankMult when time resumes,
// together with the dome's own shatter damage. fx: 'timestop' (start), 'ts-bank' (banked hit), 'timestop-end' (release).
import { dist, clamp } from './vec.js';
import { has } from './items.js';

export const isFrozen = (g, u) => u.frozenUntil > g.time;

export function castTimestop(g, u, ab, end) {
  const dur = ab.durations?.freeze ?? 3, r = ab.radius;
  const c = { x: clamp(end.x, 0, g.size), z: clamp(end.z, 0, g.size) };
  const frozen = [];
  for (const e of g.enemies(u, true)) {
    if (dist(e, c) > r || e.guardian || has(g, e, 'invuln')) continue;
    e.frozenUntil = g.time + dur; e.bank = []; e.frozenBy = u.id;
    e.moveTo = null; e.swing = null; if (e.dash && !e.dash.forced) e.dash = null;
    frozen.push(e);
  }
  for (const ef of g.effects) if ((ef.type === 'proj' || ef.type === 'aproj') && ef.owner.team !== u.team && dist(ef, c) <= r) ef.frozenUntil = g.time + dur;
  g.effects.push({ type: 'timestop', owner: u, x: c.x, z: c.z, r, left: dur, frozen, ab });
  g.fx.push({ kind: 'timestop', id: u.id, x: c.x, z: c.z, r, dur, ids: frozen.map(e => e.id), voice: 'F' });
}

// damageRaw hook: returns true when the hit was banked instead of applied.
export function bankHit(g, src, tgt, amount, type) {
  if (!(tgt.frozenUntil > g.time) || !tgt.bank) return false;
  tgt.bank.push({ src, amount, type });
  g.fx.push({ kind: 'ts-bank', target: tgt.id, id: src?.id, dmg: Math.round(amount), x: tgt.x, z: tgt.z });
  return true;
}

// Runs inside updateEffects' slot (game.step): frozen projectiles are held out of the normal update.
export function stepTimestops(g, dt) {
  const keep = [];
  for (const ef of g.effects) {
    if (ef.type !== 'timestop') { keep.push(ef); continue; }
    ef.left -= dt;
    if (ef.left > 0) { keep.push(ef); continue; }
    let total = 0;
    for (const e of ef.frozen) {
      const bank = e.bank || []; e.frozenUntil = 0; e.bank = null;
      if (e.state === 'dead') continue;
      const k = ef.ab.bankMult || 1;
      for (const b of bank) { if (e.state === 'dead') break; const hp0 = e.hp; g.damageRaw(b.src, e, b.amount * k, b.type); total += hp0 - Math.max(0, e.hp); }
      if (e.state !== 'dead') { const hp0 = e.hp; g.damage(ef.owner, e, g.abDmg(ef.owner, ef.ab), ef.ab); total += hp0 - Math.max(0, e.hp); }
    }
    g.fx.push({ kind: 'timestop-end', id: ef.owner.id, x: ef.x, z: ef.z, r: ef.r, released: Math.round(total) });
  }
  g.effects = keep;
}
