// Idle showcase magic (owner 5 Dec): when a hero stands idle >= 8 s out of combat, every 10-18 s she plays a real clip
// (idle_show_1/idle_show_2 from Tripo; until those exist, her attack/cast clip at low speed) and this layers subtle VFX
// in her signature inscription on the bones. Body motion comes ONLY from clips (no code bone twisting); no clip = nothing.
import { PAL, follow } from './recipes.js';

const SHOW = {
  'kachi-feudal': (V, f, alive, d) => { // sword kata: crimson petal arcs + slash light trail off the blade
    V.emit(f('hand'), { tex: 'petal', rate: 26, duration: d, life: [0.5, 0.9], size: [0.3, 0.15], speed: 0.8, acc: [0, -1.5, 0], color: PAL.crimson, rotSpeed: 4, alive });
    V.emit(f('hand'), { tex: 'streak', rate: 30, duration: d, life: 0.18, size: [1.1, 0.3], color: PAL.white, alpha: 0.7, rotSpeed: 0, alive });
    V.decal(f('feet'), { tex: 'sigFeudal', size: [2.6, 2.6], life: d, color: PAL.crimson, spin: 0.5, alpha: 0.35, fadeIn: 0.4, alive }); },
  'kachi-mage': (V, f, alive, d) => { // chant: rotating circuit mandala, rising runes, staff glow
    V.decal(f('feet'), { tex: 'sigMage', size: [3, 3], life: d, color: PAL.blue, spin: 0.8, alpha: 0.5, fadeIn: 0.4, alive });
    V.emit(f('feet'), { tex: 'glyph', rate: 7, duration: d, radius: 1.1, shape: 'ring', life: [1, 1.4], size: [0.35, 0.2], speed: 0.9, up: 1, color: PAL.cyan, upright: true, alpha: 0.8, alive });
    V.emit(f('hand'), { tex: 'bCore', rate: 20, duration: d, life: 0.15, size: [0.7, 0.4], color: PAL.cyan, alpha: 0.8, rotSpeed: 0, alive }); },
  'kachi-engineer': (V, f, alive, d) => { // holo-blueprint panels + gear sparks around the hands
    for (const b of ['hand', 'lhand']) {
      V.emit(f(b), { tex: 'sigEngineer', rate: 3, duration: d, life: 0.9, size: [0.6, 0.9], color: PAL.cyan, alpha: 0.55, rotSpeed: 1.2, alive });
      V.emit(f(b), { tex: 'ember', rate: 10, duration: d, radius: 0.2, life: [0.2, 0.4], size: [0.25, 0.04], speed: 2, up: 0.4, acc: [0, -10, 0], color: PAL.white, alive }); } },
  'kachi-ranger': (V, f, alive, d) => { // arrow spin + crosshair glints
    V.emit(f('hand'), { tex: 'sigRanger', rate: 4, duration: d, life: 0.6, size: [0.5, 0.9], color: PAL.cyan, alpha: 0.7, rotSpeed: 6, alive });
    V.emit(f('hand'), { tex: 'bGlint', rate: 6, duration: d, radius: 0.5, life: 0.2, size: [0.8, 0.2], color: PAL.white, rotSpeed: 0, alive }); },
  'kachi-brawler': (V, f, alive, d) => { // shadowboxing: red impact puffs on the fists + hex-bolt shock rings underfoot
    for (const b of ['hand', 'lhand']) V.emit(f(b), { tex: 'bHit', rate: 3, duration: d, life: 0.3, size: [0.5, 1.1], color: PAL.red, alpha: 0.8, rotSpeed: 0, alive });
    V.emit(f('feet'), { tex: 'sigBrawler', rate: 1.2, duration: d, life: 0.7, size: [0.6, 2.6], color: PAL.red, alpha: 0.4, rotSpeed: 0.5, alive }); },
  'kachi-shadow': (V, f, alive, d) => { // hand seal: glitch sigil + smoke wisps
    V.emit(f('hand'), { tex: 'sigShadow', rate: 4, duration: d, life: 0.5, size: [0.7, 1.1], color: PAL.violet, alpha: 0.75, rotSpeed: -2, alive });
    V.emit(f('chest'), { tex: 'wisp', rate: 5, duration: d, radius: 0.5, life: [0.8, 1.2], size: [0.6, 0.9], speed: 0.5, up: 1, color: PAL.violet, alpha: 0.45, upright: true, alive });
    V.emit(f('hand'), { tex: 'pixel', rate: 10, duration: d, radius: 0.3, life: [0.3, 0.5], size: [0.18, 0.08], speed: 0.8, color: PAL.royal, alive }); },
};

// Called from life.js each frame for a hero view. L = v.lf, calm = idle & out of combat, order = any order/move/attack.
export function idleShow(G, v, u, dt, L, calm, order) {
  const ga = G?.actions?.grand; if (!ga || !SHOW[v.kind]) return;
  if (L.show) {
    L.show.t += dt;
    if (order || v.forceKind !== 'show' || L.show.t > L.show.d) { if (order && v.forceKind === 'show') v.release(0.1); L.show = null; L.showNext = v.clock + 10 + Math.random() * 8; }
    return;
  }
  L.showNext ??= v.clock + 10 + Math.random() * 8;
  if (!calm || L.idleT < 8 || v.clock < L.showNext) return;
  const keys = ['idle_show_1', 'idle_show_2'].filter((k) => v.actions?.[k]);
  const key = keys.length ? keys[Math.floor(Math.random() * keys.length)] : (v.actions?.cast ? 'cast' : v.actions?.attack ? 'attack' : null);
  if (!key) { L.showNext = v.clock + 15; return; } // no real clip: show nothing
  const real = keys.length > 0, dur = v.actions[key].getClip().duration, ts = real ? 1 : 0.45, d = Math.min(4, dur / ts);
  if (!v.oneShot(key, { timeScale: ts, until: d, kind: 'show', fade: 0.3 })) return;
  const show = L.show = { t: 0, d }, alive = () => L.show === show && !v.disposed;
  SHOW[v.kind](ga.V, (part) => follow(ga.ctx, u.id, part), alive, d);
}
