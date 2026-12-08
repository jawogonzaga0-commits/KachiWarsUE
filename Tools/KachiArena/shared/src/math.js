// Small XZ-plane vector helpers. Vectors are {x, z}.
export const vec = (x = 0, z = 0) => ({ x, z });
export const add = (a, b) => ({ x: a.x + b.x, z: a.z + b.z });
export const sub = (a, b) => ({ x: a.x - b.x, z: a.z - b.z });
export const scale = (a, s) => ({ x: a.x * s, z: a.z * s });
export const dot = (a, b) => a.x * b.x + a.z * b.z;
export const len = (a) => Math.hypot(a.x, a.z);
export const dist = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);
export const dist2 = (a, b) => (a.x - b.x) ** 2 + (a.z - b.z) ** 2;
export const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));
export const lerp = (a, b, t) => a + (b - a) * t;
export function normalize(a) {
  const l = len(a);
  return l > 1e-9 ? { x: a.x / l, z: a.z / l } : { x: 0, z: 0 };
}
// Facing angle (radians) from a to b; rot convention: atan2(dx, dz).
export const angleTo = (a, b) => Math.atan2(b.x - a.x, b.z - a.z);
// Move from a toward b by at most maxStep.
export function moveToward(a, b, maxStep) {
  const d = dist(a, b);
  if (d <= maxStep || d < 1e-9) return { x: b.x, z: b.z };
  const k = maxStep / d;
  return { x: a.x + (b.x - a.x) * k, z: a.z + (b.z - a.z) * k };
}
// Point at most `range` from origin toward target.
export const clampRange = (origin, target, range) => moveToward(origin, target, range);
export const clampToMap = (p, size, margin = 0) =>
  ({ x: clamp(p.x, margin, size - margin), z: clamp(p.z, margin, size - margin) });
// Closest point on segment ab to p.
export function closestOnSegment(p, a, b) {
  const ab = sub(b, a);
  const l2 = dot(ab, ab);
  const t = l2 > 0 ? clamp(dot(sub(p, a), ab) / l2, 0, 1) : 0;
  return { x: a.x + ab.x * t, z: a.z + ab.z * t };
}
// True if a circle (center c, radius r) touches segment a->b of half-width w.
export const segmentCircleHit = (a, b, c, r, w = 0) => dist(closestOnSegment(c, a, b), c) <= r + w;
export const circleHit = (a, ra, b, rb) => dist2(a, b) <= (ra + rb) ** 2;
