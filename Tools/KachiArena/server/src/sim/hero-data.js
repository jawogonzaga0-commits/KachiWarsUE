// Maps shared hero data onto what the sim needs.
import { getHero, statsAtLevel, rankAbility } from '../shared.js';

export const heroStats = (heroId, lvl = 1) => statsAtLevel(heroId, lvl);

const KIND = { skillshot: 'projectile', ally: 'shield', stance: 'counter', self: 'counter' };

// awakened=true merges the hero's awaken.skills[slot] overrides.
// rank (1..4, R 1..3) scales dmg/cd/mp/radius/durations via RANKS; omitted = unscaled base data.
export function heroAbility(heroId, slot, awakened = false, rank = 0) {
  const h = getHero(heroId);
  const base = slot === 'F' ? h?.super : h?.abilities?.[slot];
  if (!base) return null;
  let a = awakened && h.awaken?.skills?.[slot] ? { ...base, ...h.awaken.skills[slot] } : base;
  if (rank > 0 && slot !== 'F') a = rankAbility(a, slot, rank);
  const d = a.durations ?? {};
  let kind = KIND[a.kind] ?? a.kind;
  if (kind === 'aoe' && d.tick) kind = 'zone'; // ticking aoe = zone/channel
  return {
    ...a, kind, slot, dmgType: a.dmgType || 'physical',
    radius: a.radius || 1, speed: a.speed ?? 40,
    duration: d.zone ?? d.channel ?? d.stance ?? d.shield ?? 2,
    tick: d.tick ?? 0.5,
  };
}
