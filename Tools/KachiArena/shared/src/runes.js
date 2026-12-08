// Runes (docs/SPEC-ATTRIBUTES-SHOPS.md 3f6 + owner refinement 5 Dec).
// Each drop picks a RANDOM spot from its type's set; spots are point-symmetric (x,z) <-> (120-x,120-z) so both teams are equal,
// and sit >=8 m from camps, shops and street carriageways (props avoid them via render/world/layout.js clear()).
export const RUNE_SPOTS = {
  power: [ // mid/river: the first pair is equidistant from both bases
    { id: 'p-mid-w', x: 49, z: 71 }, { id: 'p-mid-e', x: 71, z: 49 },
    { id: 'p-south', x: 62, z: 22 }, { id: 'p-north', x: 58, z: 98 },
  ],
  bounty: [ // jungle edges, three per side
    { id: 'b-a1', x: 30, z: 70 }, { id: 'b-a2', x: 70, z: 30 }, { id: 'b-a3', x: 24, z: 62 },
    { id: 'b-b1', x: 90, z: 50 }, { id: 'b-b2', x: 50, z: 90 }, { id: 'b-b3', x: 96, z: 58 },
  ],
};
// first = first drop time (s), every = interval; an unclaimed rune despawns when the next of its kind spawns.
export const RUNE_TIMERS = { power: { first: 120, every: 120 }, bounty: { first: 0, every: 180 } };
export const RUNE_PICK_R = 1.6;   // walk-over radius
export const RUNE_WARN_S = 10;    // countdown rings at every possible spot in the last 10 s
// Power pool (rolled on pickup: the dropped rune is a "?" mystery). dur in seconds (30-45).
export const RUNE_POOL = {
  haste:     { name: 'Haste', dur: 30, color: '#ff4d6d', moveMul: 1.6 },                 // near max move speed
  overclock: { name: 'Overclock', dur: 40, color: '#ff8a3d', ias: 0.8 },                 // attack speed +80%
  double:    { name: 'Double Damage', dur: 40, color: '#4d8bff', baseDmg: 1 },           // +100% base attack damage
  regen:     { name: 'Regeneration', dur: 30, color: '#3dff8a', fullOverS: 5 },          // full HP/MP over 5 s; breaks on damage
  invis:     { name: 'Invisibility', dur: 45, color: '#b38cff' },                        // until attack/cast
  illusion:  { name: 'Illusion', dur: 35, color: '#4dfff0', count: 2, dmgOut: 0.35, dmgIn: 3 },
  arcane:    { name: 'Arcane', dur: 40, color: '#ff4dd2', cdMul: 0.7, mpMul: 0.7 },      // -30% cooldowns and mana cost
  shield:    { name: 'Shield', dur: 35, color: '#9fe6ff', absorbPct: 0.35 },            // barrier = 35% max HP
};
export const RUNE_TYPES = Object.keys(RUNE_POOL);
export const RUNE_STATUS = Object.fromEntries(RUNE_TYPES.map((k) => [k, 'rune' + k[0].toUpperCase() + k.slice(1)])); // unit.sts keys
// Bounty: gold scales with match time; small XP to the picker, a little to allies.
export const BOUNTY = { gold0: 60, goldPerMin: 8, xp0: 60, xpPerMin: 10, allyGoldPct: 0.3, allyXpPct: 0.25 };
export const bountyReward = (timeS) => {
  const m = Math.max(0, timeS) / 60;
  return { gold: Math.round(BOUNTY.gold0 + BOUNTY.goldPerMin * m), xp: Math.round(BOUNTY.xp0 + BOUNTY.xpPerMin * m) };
};
// Next spawn time (s) strictly after t for a rune kind.
export const nextRuneAt = (kind, t) => {
  const { first, every } = RUNE_TIMERS[kind];
  return t < first ? first : first + (Math.floor((t - first) / every) + 1) * every;
};
