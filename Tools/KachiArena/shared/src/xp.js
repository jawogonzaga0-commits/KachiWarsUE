import { MAX_LEVEL } from './constants.js';
// Total XP needed to reach level L (index = level). Level 1 = 0.
// Dota 1 (6.8x) cumulative table x0.5 for our ~12-20 min matches: 200,500,900,1400,2000,... 17000 at 18.
export const DOTA1_XP = [0, 0, 200, 500, 900, 1400, 2000, 2600, 3200, 4400, 5400, 6000, 8200, 9000, 10400, 11900, 13500, 15200, 17000];
export const XP_SCALE = 0.5;
export const XP_TABLE = DOTA1_XP.slice(0, MAX_LEVEL + 1).map((v) => v * XP_SCALE);
// Beyond 18 (rpg mode): +900 per level.
export const xpAt = (l) => l <= MAX_LEVEL ? XP_TABLE[l] : XP_TABLE[MAX_LEVEL] + (l - MAX_LEVEL) * 900;

export function levelForXp(xp) {
  let lvl = 1;
  while (lvl < MAX_LEVEL && xp >= XP_TABLE[lvl + 1]) lvl++;
  return lvl;
}
export const xpToNext = (xp) => {
  const lvl = levelForXp(xp);
  return lvl >= MAX_LEVEL ? 0 : XP_TABLE[lvl + 1] - xp;
};
// XP for killing a hero of victimLevel; shared among assisters by caller.
export const xpForKill = (victimLevel) => 100 + victimLevel * 25;
export const ASSIST_RADIUS = 15;         // nearby allies share kill XP
export const PASSIVE_XP_PER_S = 2;       // trickle so nobody falls too far behind
// Ultimate (R) unlocks at these levels; basic skills rank at any level.
export const ULT_LEVELS = [6, 12, 18]; // R rank 1/2/3
