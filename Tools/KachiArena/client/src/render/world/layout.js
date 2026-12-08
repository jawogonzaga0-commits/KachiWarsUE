// City arena layout: streets, blocks, clearance rules. World coords 0..MAP on X/Z.
import { BASES, BASE_RADIUS, MAP_SIZE } from '@kachi/shared/src/constants.js';
import { CAMPS } from '@kachi/shared/src/creeps.js';
import { RUNE_SPOTS } from '@kachi/shared/src/runes.js';
import { TELEPORTS } from '@kachi/shared/src/teleports.js';
import { LEGENDS } from '@kachi/shared/src/creeps.js';
import { SHOPS } from '@kachi/shared/src/shops.js';
const RUNE_PTS = Object.values(RUNE_SPOTS).flat();
// other map systems that must stay open (teleport pads, legend arenas, duel arena, outside trader): [x, z, keep-out radius]
export const DUEL_ARENA = { x: 60, z: 60, r: 7 }; // mirror of server/src/sim/duel.js DUEL.arena (test-map.js checks they match)
const KEEP = [...TELEPORTS.filter((p) => p.kind === 'return').map((p) => [p.x, p.z, 3]), ...LEGENDS.spots.map((p) => [p.x, p.z, 7]), ...SHOPS.filter((s) => !s.team).map((s) => [s.x, s.z, 3])];

export const M = MAP_SIZE;
export const WALK = 3; // sidewalk width
// Ring avenues around the central plaza + one boulevard from each base.
export const STREETS = [
  { a: [-80, 40], b: [200, 40], w: 9 },
  { a: [-80, 80], b: [200, 80], w: 9 },
  { a: [40, -80], b: [40, 200], w: 9 },
  { a: [80, -80], b: [80, 200], w: 9 },
  { a: [BASES.A.x, BASES.A.z], b: [40, 40], w: 8, diag: true },
  { a: [80, 80], b: [BASES.B.x, BASES.B.z], w: 8, diag: true },
];
export const RING = [40, 80];

// Block interiors (inside sidewalks). i = x column, j = z row.
const E = [[-80, 40 - 4.5 - WALK], [40 + 4.5 + WALK, 80 - 4.5 - WALK], [80 + 4.5 + WALK, 200]];
const TYPES = [['baseA', 'alley', 'park'], ['shops', 'plaza', 'park'], ['build', 'data', 'baseB']];
export const BLOCKS = [];
for (let i = 0; i < 3; i++) for (let j = 0; j < 3; j++)
  BLOCKS.push({ type: TYPES[i][j], x0: E[i][0], x1: E[i][1], z0: E[j][0], z1: E[j][1] });

export function segDist(x, z, s) {
  const [ax, az] = s.a, [bx, bz] = s.b, dx = bx - ax, dz = bz - az;
  const t = Math.max(0, Math.min(1, ((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz)));
  return Math.hypot(x - ax - t * dx, z - az - t * dz);
}
/** distance from the nearest carriageway edge (negative = on the road) */
export const streetDist = (x, z) => Math.min(...STREETS.map((s) => segDist(x, z, s) - s.w / 2));

/** true when a prop of radius r at (x,z) keeps >=6 from camps (beyond their leash), bases and lanes */
export function clear(x, z, r = 0, lane = 6) {
  for (const c of CAMPS) if (Math.hypot(x - c.x, z - c.z) < 9 + r) return false; // >=6 rule + margin
  for (const b of Object.values(BASES)) if (Math.hypot(x - b.x, z - b.z) < BASE_RADIUS + 6 + r) return false;
  for (const p of RUNE_PTS) if (Math.hypot(x - p.x, z - p.z) < 4 + r) return false; // rune spots stay open
  for (const [kx, kz, kr] of KEEP) if (Math.hypot(x - kx, z - kz) < kr + r) return false;
  if (Math.hypot(x - DUEL_ARENA.x, z - DUEL_ARENA.z) < DUEL_ARENA.r + 4 + r) return false;
  return streetDist(x, z) >= lane + r;
}

export function rng(seed) { return () => ((seed = (seed * 16807) % 2147483647) / 2147483647); }

// Street lamps on the sidewalks (thin poles, exempt from the lane rule but kept off camps/bases).
export const LAMPS = [];
for (const s of STREETS.filter((s) => !s.diag)) {
  const horiz = s.a[1] === s.b[1], c = horiz ? s.a[1] : s.a[0];
  for (let t = -30; t <= 150; t += 15) {
    if (RING.some((r) => Math.abs(t - r) < 9)) continue;
    for (const side of [-1, 1]) {
      const off = c + side * (s.w / 2 + 0.8), x = horiz ? t : off, z = horiz ? off : t;
      const near = [...CAMPS, ...Object.values(BASES)].some((p) => Math.hypot(x - p.x, z - p.z) < 10);
      if (!near) LAMPS.push({ x, z, ry: horiz ? (side > 0 ? 0 : Math.PI) : (side > 0 ? Math.PI / 2 : -Math.PI / 2) });
    }
  }
}
for (const s of STREETS.filter((s) => s.diag)) for (const t of [0.45, 0.8]) for (const side of [-1, 1]) {
  const x = s.a[0] + (s.b[0] - s.a[0]) * t, z = s.a[1] + (s.b[1] - s.a[1]) * t, o = (s.w / 2 + 0.8) * side / Math.SQRT2;
  const p = { x: x + o, z: z - o, ry: side > 0 ? Math.PI * 3 / 4 : -Math.PI / 4 };
  if (![...CAMPS, ...Object.values(BASES)].some((q) => Math.hypot(p.x - q.x, p.z - q.z) < 10)) LAMPS.push(p);
}

export const STORES = {
  A: { x: -12, z: -12, ry: Math.PI / 4 },          // faces the base diagonally
  B: { x: 138, z: 101, ry: -Math.PI / 4 },       // east edge, angled toward the camera
};
export const SCREEN = { x: 60, y: 7.5, z: 3.5, ry: 0 }; // owner 5 Dec: moved from the centre plaza to the top edge of the map (was distracting) // boss holo-screen, above/behind the boss from the camera
