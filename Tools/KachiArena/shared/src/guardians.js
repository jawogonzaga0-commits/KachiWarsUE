// Base Guardians (docs/SPEC-ATTRIBUTES-SHOPS.md 3f3, docs/GAME-DESIGN.md): tower-style defenders at each base plaza edge.
import { BASES, MAP_SIZE } from './constants.js';

export const GUARDIAN = {
  name: 'Guardian Statue', hp: 60000, armor: 30, magicResist: 0.7, dmg: 260, ramp: 0.35, rampMax: 2.0, attackCd: 0.6, range: 19,
  pointS: 0.5, projSpeed: 48, regenPct: 0.002, idleRegenPct: 0.03, idleAfterS: 5, respawnS: 240, radius: 1.6,
  // Siege rules (owner 5 Dec): only the ENEMY statue can be hit; it is killable but near-impossible.
  baseSiegeMul: 0.05, perEndgameMul: 0.05, breakerMul: 0.35, // damage dealt x (0.05 + 0.05 per tier-4 / legendary item); Siege Breaker x0.35 but armor-piercing
  crowdFree: 2,                            // attackers holding < 2 end-game items split damage by the number of enemy heroes near the statue
  reward: { gold: 1500, xp: 2500 },        // every hero of the killing team
};
// Counter-build ("Siege Breaker", docs/GAME-DESIGN.md): true strike + lifesteal + spell shield all owned -> attacks pierce the
// statue's armor (true damage), siege mul 1, and its shots stop ramping on that hero.
export const isEndgame = (it) => !!it && (it.tier === 4 || !!it.legendary);
export function siegeProfile(items, ITEMS) {
  const list = (items || []).map((id) => ITEMS[id]).filter(Boolean);
  const has = (k) => list.some((i) => i.bonus?.[k]);
  const endgame = list.filter(isEndgame).length;
  const breaker = has('trueStrike') && has('lifesteal') && has('spellShield');
  return { endgame, breaker, mul: breaker ? GUARDIAN.breakerMul : Math.min(1, GUARDIAN.baseSiegeMul + GUARDIAN.perEndgameMul * endgame) };
}
// Dota-1 'well' style (owner 5 Dec): ONE guardian per base standing in the base heart as a STATUE behind the NPC shop arc (9 m from the fountain, toward the map corner); long range + fast fire covering the whole base (the fountain
// where heroes spawn/heal), always invulnerable, punishing any enemy hero that dives the base.
export const GUARDIAN_SPOTS = [
  { id: 'gA0', team: 'A', x: BASES.A.x - 6.4, z: BASES.A.z - 6.4 },
  { id: 'gB0', team: 'B', x: BASES.B.x + 6.4, z: BASES.B.z + 6.4 },
];
