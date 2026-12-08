// Shared status engine (hero skills + items). Fields live on the unit; statusSnap lists them as unit.sts.
// CC goes through cc(): respects ccImmuneUntil and tenacity (st.tenacity 0..1 shortens CC).
export function cc(g, t, kind, secs) {
  if (!t || t.state === 'dead' || !(secs > 0)) return false;
  if (t.revealUntil > g.time) return false; // Android reveal: invulnerable transform
  if (t.ccImmuneUntil > g.time) { g.fx.push({ kind: 'immune', id: t.id, x: t.x, z: t.z }); return false; }
  const d = secs * (1 - Math.min(0.6, t.st?.tenacity || 0));
  if (kind === 'stun' || kind === 'knockup') { t.stun = Math.max(t.stun || 0, d); t.moveTo = null; if (kind === 'knockup') t.airUntil = g.time + Math.min(d, 0.8); }
  else if (kind === 'root') t.rootUntil = Math.max(t.rootUntil || 0, g.time + d);
  else if (kind === 'silence') t.silenceUntil = Math.max(t.silenceUntil || 0, g.time + d);
  return true;
}
export function cleanse(g, t) {
  Object.assign(t, { stun: 0, slowT: 0, slowPct: 0, rootUntil: 0, silenceUntil: 0, shredUntil: 0, blindUntil: 0 });
  g.fx.push({ kind: 'cleanse', id: t.id, x: t.x, z: t.z });
}
// Self/target buffs an ability grants on cast (ab fields: ccImmune, evade, invis, hot, reflect, cleanse).
export function castBuffs(g, u, ab, target = u) {
  const T = g.time;
  if (ab.cleanse) cleanse(g, target);
  if (ab.ccImmune) u.ccImmuneUntil = Math.max(u.ccImmuneUntil || 0, T + (ab.ccImmune === true ? ab.duration : ab.ccImmune));
  if (ab.evade) { u.evadeUntil = T + ab.evade.dur; u.evadePct = ab.evade.pct; }
  if (ab.invis) u.invisUntil = T + ab.invis;
  if (ab.reflect) { u.reflectUntil = T + ab.duration; u.reflectPct = ab.reflect; }
  if (ab.hot) { target.hotUntil = T + ab.hot.dur; target.hotRate = ab.hot.rate; }
}
// Per-tick upkeep: heal-over-time.
export function stepStatus(g, u, dt) {
  if (u.hotUntil > g.time) u.hp = Math.min(u.maxHp, u.hp + u.hotRate * dt);
}
// Armor after shred (physical mitigation).
export const shredArmor = (g, t) => (t.shredUntil > g.time ? t.shredAmt || 0 : 0);
export function statusList(g, u) {
  const T = g.time, s = [];
  if (u.rootUntil > T) s.push('root');
  if (u.silenceUntil > T) s.push('silence');
  if (u.airUntil > T) s.push('knockup');
  if (u.ccImmuneUntil > T) s.push('ccImmune');
  if (u.shredUntil > T) s.push('armorShred');
  if (u.evadeUntil > T) s.push('evasion');
  if (u.invisUntil > T) s.push('invis');
  if (u.hotUntil > T) s.push('hot');
  if (u.reflectUntil > T) s.push('reflect');
  if (u.blindUntil > T) s.push('blind');
  if (u.critUntil > T) s.push('crit');
  return s;
}
