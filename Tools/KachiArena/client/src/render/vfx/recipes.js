import { spawnTurret } from '../props.js';
// Mapping table: game fx event -> VFX recipe. Timings/attach points documented in docs/VFX-MAP.md.
// Brand palette only (navy / red / white / cyan / blue). No yellow or gold anywhere.
import * as THREE from 'three';
import { assemble } from '../parts.js';
import { HEROES } from '@kachi/shared/src/heroes.js';
import { ITEMS } from '@kachi/shared/src/items.js';
const _w = new THREE.Vector3();

export const PAL = { red: 0xd7262e, crimson: 0xff3d45, white: 0xffffff, cyan: 0x3fd6ff, ice: 0xbfefff, blue: 0x3c78ff, royal: 0x2f5bd6, navy: 0x14204a, violet: 0x6a5cff, smoke: 0x9aa6c8, dark: 0x1b2340 };
export const HERO_TINT = {
  'kachi-feudal': [PAL.crimson, PAL.white], 'kachi-mage': [PAL.blue, PAL.cyan], 'kachi-engineer': [PAL.cyan, PAL.white],
  'kachi-ranger': [PAL.cyan, PAL.blue], 'kachi-brawler': [PAL.red, PAL.cyan], 'kachi-shadow': [PAL.violet, PAL.royal],
};
// 3f8 signature inscription per hero (Astra flat glyph masks, client/public/vfx/sig_*.webp): ground sigils, awaken,
// level-up, ultimate wind-up, weapon-trail sparks and the lvl-18 halo all use the same hero motif.
export const HERO_GLYPH = {
  'kachi-feudal': 'sigFeudal', 'kachi-mage': 'sigMage', 'kachi-engineer': 'sigEngineer',
  'kachi-ranger': 'sigRanger', 'kachi-brawler': 'sigBrawler', 'kachi-shadow': 'sigShadow',
};
export const glyphOf = (heroId) => HERO_GLYPH[heroId] || 'runeOuter';

// Anchor helpers. ctx = { units, ground(x,z) }
const BONES = { hand: 'RightHand', lhand: 'LeftHand', chest: 'Spine2', head: 'Head', hips: 'Hips', lfoot: 'LeftFoot', rfoot: 'RightFoot' };
export function boneOf(view, part) {
  const m = view?.model; if (!m) return null;
  view.vfxBones ??= {};
  if (!(part in view.vfxBones)) {
    const n = BONES[part] || part;
    view.vfxBones[part] = m.getObjectByName('mixamorig' + n) || m.getObjectByName('mixamorig:' + n) || m.getObjectByName('mixamorig_' + n) || null;
  }
  return view.vfxBones[part];
}
const HEIGHT = { feet: 0, hips: 1.0, chest: 1.5, head: 2.3, hand: 1.3, lhand: 1.3, over: 3.0 };
// returns a getter that follows the unit (bone when the GLB is loaded, else a height offset on the root)
export function follow(ctx, id, part = 'feet', fallback) {
  const out = { x: 0, y: 0, z: 0 };
  return () => {
    const v = ctx.units?.views.get(id);
    if (!v || v.disposed) return fallback || null;
    if (part === 'hand' && v.vfxHand) part = v.vfxHand;
    if (part !== 'feet' && part !== 'over') {
      const b = boneOf(v, part);
      if (b) { b.getWorldPosition(_w); out.x = _w.x; out.y = _w.y; out.z = _w.z; return out; }
    }
    const p = v.root.position; out.x = p.x; out.y = p.y + (HEIGHT[part] ?? 1); out.z = p.z; return out;
  };
}
const pt = (ctx, x, z, y = 0) => ({ x, y: ctx.ground(x, z) + y, z });
const dirOf = (fx) => { const dx = (fx.x2 ?? fx.x) - fx.x, dz = (fx.z2 ?? fx.z) - fx.z, d = Math.hypot(dx, dz) || 1; return { x: dx / d, z: dz / d, d }; };
const abil = (heroId, slot) => HEROES[heroId]?.abilities?.[slot];

// ---------- reusable layers ----------
const L = {
  sparks: (V, at, color, n = 14, speed = 6) => V.burst(at, { tex: 'ember', n, life: [0.25, 0.5], size: [0.55, 0.08], speed: [speed * 0.5, speed], up: 0.45, acc: [0, -14, 0], color, fadeOut: 0.5 }),
  flash: (V, at, color, size = 2.2, life = 0.14) => V.burst(at, { tex: 'burst', n: 1, life, size: [size * 0.6, size], color, fadeIn: 0.01, fadeOut: 0.8, rotSpeed: 0 }),
  star: (V, at, color, size = 1.4) => V.burst(at, { tex: 'star4', n: 1, life: 0.22, size: [size, size * 0.2], color, fadeIn: 0.01, fadeOut: 0.9, rotSpeed: 0, rot: 0.78 }),
  shock: (V, at, color, r = 3, life = 0.45, tex = 'ring') => V.decal(at, { tex, size: [r * 0.3, r * 2], life, color, ease: 'out', fadeOut: 0.7 }),
  puff: (V, at, color = PAL.smoke, n = 6, size = 1.6) => V.burst(at, { tex: 'smoke', additive: false, n, life: [0.7, 1.1], size: [size * 0.5, size * 1.6], speed: [0.6, 1.4], up: 0.5, drag: 1.5, color, alpha: 0.55, fadeOut: 0.6, rotSpeed: 0.6 }),
  column: (V, at, color, h = 5, life = 0.6, w = 1.4) => V.beam({ x: at.x, y: at.y, z: at.z }, { x: at.x, y: at.y + h, z: at.z }, { tex: 'shaft', width: w, life, color, fadeIn: 0.05, fadeOut: 0.6 }),
  circle: (V, at, color, r, life, extra = {}) => { V.decal(at, { tex: 'runeOuter', size: [r * 2, r * 2], life, color, spin: 0.5, fadeIn: 0.15, ...extra }); V.decal(at, { tex: 'runeMiddle', size: [r * 1.4, r * 1.4], life, color, spin: -0.8, fadeIn: 0.2, ...extra }); },
  slash: (V, a, b, color, w = 1.4, life = 0.24) => V.beam(a, b, { tex: 'streak', width: w, life, color, fadeIn: 0.02, fadeOut: 0.8, shrink: true }),
  bolt: (V, a, b, color, w = 0.9, life = 0.25) => V.beam(a, b, { tex: 'lightning', width: w * 2.6, life, color, flicker: true, fadeIn: 0.02 }),
  trail: (V, get, color, dur = 0.3, tex = 'ember', size = 0.45) => V.emit(get, { tex, rate: 90, duration: dur, life: [0.15, 0.3], size: [size, 0.02], speed: 0.4, color, fadeOut: 0.7 }),
  // hero signature seal on the ground: big slow-spinning inscription + counter-spinning inner copy
  sigil: (V, at, heroId, color, r, life, extra = {}) => { const g = glyphOf(heroId);
    V.decal(at, { tex: g, size: [r * 2, r * 2], life, color, spin: 0.35, fadeIn: 0.15, alpha: 0.95, ...extra });
    V.decal(at, { tex: g, size: [r * 1.15, r * 1.15], life, color: PAL.white, spin: -0.7, fadeIn: 0.2, alpha: 0.5, ...extra }); },
  windup: (V, ctx, id, color, t = 0.25) => { const h = follow(ctx, id, 'hand'); V.emit(h, { tex: 'star4', rate: 30, duration: t, life: 0.18, size: [0.9, 0.1], color, rotSpeed: 3 }); },
};

// Astra/Tripo 3D skill object (render/parts.js, parts spec models/props/parts/vfx-<asset>.json): follows get() for life s,
// flies along its motion (local +Y = travel direction), per-part spin. Empty group until the GLBs exist (textures carry the look).
const _d = new THREE.Vector3(), _up = new THREE.Vector3(0, 1, 0), NOMAT = { dispose() {} };
// Hero tint for the white glow parts of a GLB: one cached clone per (material, colour), same shader program (no compile).
const GLOW = /glow|emis|led|light|core|neon/i, tinted = new Map();
export function glowTint(root, color) {
  root.traverse((o) => {
    if (!o.isMesh || o.userData.tint === color) return;
    const tint = (m) => {
      const glow = GLOW.test(m.name || '') || (m.emissive && m.emissive.getHex() !== 0); if (!glow) return m;
      const k = m.uuid + '|' + color;
      if (!tinted.has(k)) { const c = m.clone(); if (c.emissive) c.emissive.setHex(color); else c.color?.setHex(color); tinted.set(k, c); }
      return tinted.get(k);
    };
    o.material = Array.isArray(o.material) ? o.material.map(tint) : tint(o.material); o.userData.tint = color;
  });
}
export function model3d(V, asset, get, life, { scale = 1, spin = 0, tint } = {}) {
  if (!V.scene || !V.custom) return null;
  const g = assemble('vfx-' + asset), last = { x: NaN, y: 0, z: 0 }; let t = 0;
  g.material = NOMAT; g.scale.setScalar(scale); // shared GLB materials: never disposed by VfxSystem
  return V.custom(g, { life, fadeIn: 0, fadeOut: 0, place: (fx) => {
    const p = get(fx.t); if (!p) return; const dt = fx.t - t; t = fx.t;
    if (last.x === last.x) { _d.set(p.x - last.x, p.y - last.y, p.z - last.z); if (_d.lengthSq() > 1e-6) g.quaternion.setFromUnitVectors(_up, _d.normalize()); }
    else if (spin) g.rotation.set(0, 0, 0);
    if (spin) g.rotateY(spin * dt);
    g.position.set(p.x, p.y, p.z); last.x = p.x; last.y = p.y; last.z = p.z; g.tick(dt);
    if (tint != null) glowTint(g, tint); // GLB parts swap in async: tag-checked, so a cheap no-op once tinted
  } });
}

// projectile visual travelling from a to b at speed (u/s). head = glowing sprite + trail; onArrive callback.
function projectile(V, a, b, speed, color, opts = {}, onArrive) {
  const d = Math.hypot(b.x - a.x, b.z - a.z) || 0.01, T = Math.min(opts.maxT ?? 1.2, d / speed);
  const t0 = V.time, cur = { x: a.x, y: a.y, z: a.z };
  const get = () => { const k = Math.min(1, (V.time - t0) / T); cur.x = a.x + (b.x - a.x) * k; cur.y = a.y + (b.y - a.y) * k + (opts.arc ?? 0) * 4 * k * (1 - k); cur.z = a.z + (b.z - a.z) * k; return cur; };
  V.emit(get, { tex: opts.head ?? 'burst', rate: 60, duration: T, life: 0.12, size: [opts.size ?? 1.0, (opts.size ?? 1) * 0.6], color: PAL.white, rotSpeed: 6 });
  V.emit(get, { tex: opts.trailTex ?? 'ember', rate: opts.rate ?? 120, duration: T, life: [0.18, 0.35], size: [opts.trail ?? 0.6, 0.05], speed: 0.6, color, fadeOut: 0.8 });
  if (opts.model) model3d(V, opts.model, () => get(), T, { scale: opts.modelScale ?? 1.6, tint: color });
  if (onArrive) V.later(T, () => onArrive({ ...cur }));
  return T;
}

// ---------- hero abilities: key `${heroId}:${slot}` ----------
export const ABILITY_FX = {
  // Kachi Feudal (crimson / white). Q dash: server teleports instantly -> red blade streak along the path, sparks at the end.
  'kachi-feudal:Q': (V, ctx, fx) => {
    const [c] = HERO_TINT['kachi-feudal'], a = pt(ctx, fx.x, fx.z, 1.1), b = pt(ctx, fx.x2, fx.z2, 1.1);
    L.slash(V, a, b, c, 2.8, 0.35); L.slash(V, a, b, PAL.white, 0.9, 0.22); L.slash(V, a, b, c, 1.6, 0.3);
    V.burst(a, { tex: 'petal', n: 14, life: [0.5, 0.9], size: [0.35, 0.2], speed: 1.5, dir: dirOf(fx), len: dirOf(fx).d, up: 0.3, acc: [0, -2, 0], color: c, rotSpeed: 4 });
    L.trail(V, follow(ctx, fx.id, 'hand'), c, 0.35);
    V.later(0.05, () => { L.flash(V, b, c, 2.2); L.sparks(V, b, PAL.white, 16); });
  },
  'kachi-feudal:W': (V, ctx, fx) => { // counter stance 1.5s: guard ring under feet + rim sparks
    const f = follow(ctx, fx.id, 'feet'), dur = abil('kachi-feudal', 'W').durations.stance;
    V.decal(f, { tex: 'ring', size: [4.6, 5], life: dur, color: PAL.crimson, pulse: 2, alpha: 0.8, fadeIn: 0.1 });
    V.decal(f, { tex: 'sigFeudal', size: [3.8, 3.8], life: dur, color: PAL.white, spin: 1.5, alpha: 0.85 });
    V.emit(follow(ctx, fx.id, 'hand'), { tex: 'star4', rate: 14, duration: dur, life: 0.25, size: [0.8, 0.1], color: PAL.white });
  },
  'kachi-feudal:E': (V, ctx, fx) => pullFx(V, ctx, fx, abil('kachi-feudal', 'E'), { c: PAL.crimson, glyph: 'sigFeudal', wake: 'petal', core: 'tendril', model: 'ribbon-hook' }), // silk ribbon throw + reel-in
  'kachi-feudal:R': (V, ctx, fx) => { // 2s channel blade flurry: petal storm + random slashes inside radius, follows caster
    const ab = abil('kachi-feudal', 'R'), dur = ab.durations.channel, r = ab.radius, f = follow(ctx, fx.id, 'feet');
    V.decal(f, { tex: 'spiral', size: [r * 1.6, r * 2], life: dur, color: PAL.crimson, spin: 5, alpha: 0.75 });
    L.sigil(V, f, 'kachi-feudal', PAL.crimson, r, dur, { alpha: 0.7 });
    V.emit(f, { tex: 'petal', rate: 70, duration: dur, life: [0.6, 1.0], size: [0.45, 0.25], radius: r * 0.8, height: 2.2, speed: 3, up: 0.1, color: PAL.crimson, rotSpeed: 5, local: false });
    for (let t = 0; t < dur; t += ab.durations.tick) V.later(t, () => {
      const p = f(); if (!p) return;
      for (let i = 0; i < 3; i++) { const a = Math.random() * 6.28, rr = Math.random() * r * 0.8, cx = p.x + Math.cos(a) * rr, cz = p.z + Math.sin(a) * rr, s = Math.random() * 6.28;
        L.slash(V, { x: cx - Math.cos(s) * 1.4, y: p.y + 0.6 + Math.random() * 1.2, z: cz - Math.sin(s) * 1.4 }, { x: cx + Math.cos(s) * 1.4, y: p.y + 1 + Math.random(), z: cz + Math.sin(s) * 1.4 }, i ? PAL.white : PAL.crimson, 0.8, 0.16); }
    });
  },
  // Kachi Mage (blue / cyan)
  'kachi-mage:Q': (V, ctx, fx) => {
    const h = follow(ctx, fx.id, 'hand')() || pt(ctx, fx.x, fx.z, 1.3), b = pt(ctx, fx.x2, fx.z2, 1.2), ab = abil('kachi-mage', 'Q');
    L.flash(V, h, PAL.cyan, 1.4, 0.12);
    projectile(V, { ...h }, b, ab.speed, PAL.cyan, { head: 'burst', size: 1.3, trailTex: 'glyph', trail: 0.5, rate: 40, model: 'circuit-bolt' });
    projectile(V, { ...h }, b, ab.speed, PAL.blue, { head: 'ember', size: 0.8, trail: 0.7 });
  },
  'kachi-mage:W': (V, ctx, fx) => shieldFx(V, ctx, fx, PAL.cyan, abil('kachi-mage', 'W').durations.shield, 'emVolt'),
  'kachi-mage:E': (V, ctx, fx) => { blinkFx(V, ctx, fx, PAL.cyan, 'shard'); const b = pt(ctx, fx.x2, fx.z2);
    for (let i = 0; i < 3; i++) { const a = i * 2.09; model3d(V, 'wafer-shard', (t) => ({ x: b.x + Math.cos(a) * (0.6 + t * 2), y: b.y + 0.8 + t * 2.4 - t * t * 3, z: b.z + Math.sin(a) * (0.6 + t * 2) }), 0.6, { scale: 1.2, spin: 7, tint: PAL.cyan }); } },
  'kachi-mage:R': (V, ctx, fx) => { // storm zone 4s at target point: rune circle + lightning strikes each 0.5s tick
    const ab = abil('kachi-mage', 'R'), c = pt(ctx, fx.x, fx.z), r = ab.radius, dur = ab.durations.zone;
    L.sigil(V, c, 'kachi-mage', PAL.blue, r, dur, { alpha: 0.85 });
    V.decal(c, { tex: 'emVolt', size: [r * 0.7, r * 0.7], life: dur, color: PAL.cyan, alpha: 0.8, fadeIn: 0.2 });
    V.burst({ ...c, y: c.y + 6 }, { tex: 'smoke', additive: false, n: 10, radius: r * 0.7, life: [dur * 0.8, dur], size: [3, 5], speed: 0.2, color: PAL.dark, alpha: 0.5, fadeIn: 0.2, fadeOut: 0.3, rotSpeed: 0.2 });
    for (let t = 0.1; t < dur; t += ab.durations.tick / 2) V.later(t, () => {
      const a = Math.random() * 6.28, rr = Math.random() * r * 0.85, x = c.x + Math.cos(a) * rr, z = c.z + Math.sin(a) * rr, g = pt(ctx, x, z);
      L.bolt(V, { x, y: g.y + 7, z }, g, PAL.cyan, 1.1, 0.18); L.flash(V, { ...g, y: g.y + 0.3 }, PAL.white, 1.6); L.shock(V, g, PAL.cyan, 1.0, 0.3); L.sparks(V, g, PAL.cyan, 6, 4);
    });
  },
  // Kachi Engineer (cyan / white): zones at target point
  'kachi-engineer:Q': (V, ctx, fx) => { // fan turret 4s: spinning wind spiral + zap beams each tick
    const ab = abil('kachi-engineer', 'Q'), c = pt(ctx, fx.x, fx.z), dur = ab.durations.zone;
    L.column(V, c, PAL.cyan, 4, 0.4, 1.2); L.shock(V, c, PAL.cyan, 2, 0.4);
    V.decal(c, { tex: 'spiral', size: [2.4, 2.4], life: dur, color: PAL.cyan, spin: 9, alpha: 0.9 });
    V.decal(c, { tex: 'ring', size: [ab.radius * 2, ab.radius * 2], life: dur, color: PAL.cyan, alpha: 0.6, pulse: 2 });
    V.decal(c, { tex: 'sigEngineer', size: [ab.radius * 1.6, ab.radius * 1.6], life: dur, color: PAL.cyan, alpha: 0.75, spin: 0.8, fadeIn: 0.15 });
    for (let t = 0; t < dur; t += ab.durations.tick) V.later(t, () => { L.shock(V, c, PAL.cyan, ab.radius * 0.9, 0.35, 'bRingThin'); V.burst({ ...c, y: c.y + 1.2 }, { tex: 'bZap', n: 1, radius: ab.radius * 0.6, life: 0.16, size: [0.9, 1.2], color: PAL.cyan, alpha: 0.6, rotSpeed: 0 }); });
    V.emit(() => ({ x: c.x, y: c.y + 1.4, z: c.z }), { tex: 'star4', rate: 5, duration: dur, life: 0.2, size: [0.5, 0.1], color: PAL.cyan, alpha: 0.5 }); // was white 1.2 m at head height: blew heroes out to white
    if (V.scene && !ctx.showcase) { const n = fx.evo || fx.twin ? 2 : 1; for (let i = 0; i < n; i++) spawnTurret(V.scene, c.x + (n > 1 ? (i ? 1.3 : -1.3) : 0), c.y, c.z, dur); } // deployed Fan Turret model (Twin Turret Array = 2)
  },
  'kachi-engineer:W': (V, ctx, fx) => { // thermal paste 3s slow patch: dark ripple + rising wisps
    const ab = abil('kachi-engineer', 'W'), c = pt(ctx, fx.x, fx.z), r = ab.radius, dur = ab.durations.zone;
    V.decal(c, { tex: 'whirl', size: [r * 1.8, r * 2], life: dur, color: PAL.ice, alpha: 0.7, spin: 0.4, ease: 'out', fadeIn: 0.15 });
    V.decal(c, { tex: 'ripple', size: [r * 1.2, r * 2.1], life: dur, color: PAL.cyan, alpha: 0.6, spin: -0.2 });
    V.emit(() => c, { tex: 'wisp', rate: 12, duration: dur, radius: r * 0.8, life: [0.9, 1.3], size: [0.9, 1.4], speed: 0.6, up: 1, color: PAL.cyan, alpha: 0.7, upright: true });
    // tube squeeze splat on landing + blueprint edge + snowflake motes (thermal = slow), readable at default zoom
    model3d(V, 'paste-syringe', (t) => ({ x: c.x, y: c.y + 0.4 + Math.max(0, 3 - t * 12), z: c.z }), 0.9, { scale: 1.4, spin: 6, tint: PAL.cyan }); // tube squeezed onto the patch
    L.flash(V, { ...c, y: c.y + 0.5 }, PAL.ice, 1.6, 0.18); L.shock(V, c, PAL.cyan, r, 0.4);
    V.burst({ ...c, y: c.y + 0.4 }, { tex: 'droplet', n: 16, life: [0.4, 0.7], size: [0.5, 0.3], speed: [3, 6], up: 0.7, acc: [0, -14, 0], color: PAL.ice });
    V.decal(c, { tex: 'sigEngineer', size: [r * 2.1, r * 2.1], life: dur, color: PAL.ice, alpha: 0.55, spin: -0.3, fadeIn: 0.2 });
    V.emit(() => c, { tex: 'snow', rate: 8, duration: dur, radius: r * 0.85, life: [0.8, 1.1], size: [0.5, 0.3], speed: 0.5, up: 1, color: PAL.white, rotSpeed: 1 });
  },
  'kachi-engineer:E': (V, ctx, fx) => { // surge protector: bolt from the Engineer to the ally, then the shield seal
    const from = follow(ctx, fx.src ?? fx.id, 'hand')(), to = follow(ctx, fx.id, 'chest')();
    if (from && to && Math.hypot(from.x - to.x, from.z - to.z) > 1) L.bolt(V, { ...from }, { ...to }, PAL.cyan, 1, 0.25);
    shieldFx(V, ctx, fx, PAL.cyan, abil('kachi-engineer', 'E').durations.shield, 'stShield', 'sigEngineer'); },
  'kachi-engineer:R': (V, ctx, fx) => { // server rack drop 5s: fall from sky (0.25s), impact shock + cracks, pulsing rings each tick
    const ab = abil('kachi-engineer', 'R'), c = pt(ctx, fx.x, fx.z), r = ab.radius, dur = ab.durations.zone;
    L.column(V, c, PAL.cyan, 9, 0.35, 2.2);
    V.decal(c, { tex: 'sigEngineer', size: [r * 0.5, r * 2], life: 0.3, color: PAL.white, ease: 'out', spin: 3, alpha: 1 }); // drop-zone warning seal
    V.later(0.25, () => {
      L.sigil(V, c, 'kachi-engineer', PAL.cyan, r, dur - 0.25, { alpha: 0.7 });
      V.burst({ ...c, y: c.y + 0.6 }, { tex: 'pixel', n: 22, life: [0.6, 1], size: [0.35, 0.2], speed: [5, 10], up: 0.6, acc: [0, -18, 0], color: PAL.cyan, rotSpeed: 4 }); // keycap/chip shrapnel
      L.flash(V, { ...c, y: c.y + 1 }, PAL.white, 5, 0.2); L.shock(V, c, PAL.cyan, r, 0.6); L.puff(V, c, PAL.smoke, 10, 2.2);
      V.burst(c, { tex: 'pebble', additive: false, n: 18, life: [0.6, 1], size: [0.4, 0.3], speed: [5, 9], up: 0.6, acc: [0, -18, 0], color: 0x9aa0b4 });
      V.decal(c, { tex: 'rupture', size: [r * 1.4, r * 1.5], life: dur - 0.25, color: PAL.cyan, alpha: 0.85, ease: 'out' });
      for (let t = 0; t < dur - 0.3; t += ab.durations.tick) V.later(t, () => L.shock(V, c, PAL.cyan, r * 0.8, 0.5, 'ring'));
    });
  },
  // Kachi Ranger (cyan / blue)
  'kachi-ranger:Q': (V, ctx, fx) => {
    const h = follow(ctx, fx.id, 'hand')() || pt(ctx, fx.x, fx.z, 1.3), b = pt(ctx, fx.x2, fx.z2, 1.2), ab = abil('kachi-ranger', 'Q');
    projectile(V, { ...h }, b, ab.speed, PAL.cyan, { head: 'star4', size: 1.0, trailTex: 'ember', trail: 0.5, model: 'fibre-arrow', modelScale: 1.3 });
    L.slash(V, h, { x: h.x + dirOf(fx).x * 4, y: h.y, z: h.z + dirOf(fx).z * 4 }, PAL.cyan, 0.5, 0.2);
  },
  'kachi-ranger:W': (V, ctx, fx) => { // arrow rain: 0.35s flight, then 8 needle strikes over 0.6s
    const ab = abil('kachi-ranger', 'W'), c = pt(ctx, fx.x, fx.z), r = ab.radius;
    V.decal(c, { tex: 'sigRanger', size: [r * 2, r * 2], life: 0.9, color: PAL.cyan, alpha: 0.9, spin: 0.6, fadeIn: 0.1 });
    for (let i = 0; i < 10; i++) V.later(0.2 + i * 0.06, () => {
      const a = Math.random() * 6.28, rr = Math.random() * r, x = c.x + Math.cos(a) * rr, z = c.z + Math.sin(a) * rr, g = pt(ctx, x, z);
      V.beam({ x: x - 0.4, y: g.y + 5, z }, g, { tex: 'streak', width: 0.35, life: 0.14, color: PAL.cyan }); L.star(V, { ...g, y: g.y + 0.2 }, PAL.white, 1); L.sparks(V, g, PAL.blue, 4, 3);
    });
  },
  'kachi-ranger:E': (V, ctx, fx) => { const a = pt(ctx, fx.x, fx.z, 0.6), b = pt(ctx, fx.x2, fx.z2, 0.6); L.slash(V, a, b, PAL.cyan, 1.0, 0.25); L.puff(V, pt(ctx, fx.x, fx.z), PAL.ice, 4, 1.1); L.trail(V, follow(ctx, fx.id, 'feet'), PAL.cyan, 0.3); },
  'kachi-ranger:R': (V, ctx, fx) => { // gigabit lance: muzzle flash + long beam + travelling head
    const h = follow(ctx, fx.id, 'hand')() || pt(ctx, fx.x, fx.z, 1.3), b = pt(ctx, fx.x2, fx.z2, 1.2), ab = abil('kachi-ranger', 'R');
    L.flash(V, h, PAL.cyan, 3, 0.2); L.shock(V, pt(ctx, fx.x, fx.z), PAL.cyan, 2.5, 0.4);
    V.beam(h, b, { tex: 'shaft', width: 1.6, life: 0.6, color: PAL.cyan, grow: 0.05, fadeOut: 0.7 });
    V.beam(h, b, { tex: 'lightning', width: 2, life: 0.45, color: PAL.white, flicker: true });
    projectile(V, { ...h }, b, ab.speed, PAL.blue, { head: 'burst', size: 2, trail: 1.0, maxT: 0.6 });
  },
  // Kachi Brawler (red / cyan)
  'kachi-brawler:Q': (V, ctx, fx) => pullFx(V, ctx, fx, abil('kachi-brawler', 'Q'), { c: PAL.cyan, c2: PAL.red, glyph: 'sigBrawler', wake: 'ember', core: 'lightning', w: fx.evo ? 1.4 : 1 }), // PSU cable hook + drag-back
  'kachi-brawler:W': (V, ctx, fx) => { const f = follow(ctx, fx.id, 'feet'), dur = abil('kachi-brawler', 'W').durations?.stance ?? 1.5;
    V.decal(f, { tex: 'sigBrawler', size: [4, 4], life: dur, color: PAL.cyan, spin: 1, alpha: 0.85 });
    V.decal(f, { tex: 'ring', size: [4.6, 5], life: dur, color: PAL.red, pulse: 2, alpha: 0.7 });
    V.emit(follow(ctx, fx.id, 'chest'), { tex: 'shard', rate: 10, duration: dur, life: 0.4, radius: 1, size: [0.5, 0.2], color: PAL.ice }); },
  'kachi-brawler:E': (V, ctx, fx) => { // PSU slam: impact on ground at feet
    const c = pt(ctx, fx.x, fx.z), r = abil('kachi-brawler', 'E').radius;
    L.flash(V, { ...c, y: c.y + 0.4 }, PAL.white, 3.5, 0.15); L.shock(V, c, PAL.red, r, 0.45); L.shock(V, c, PAL.cyan, r * 0.7, 0.35);
    V.decal(c, { tex: 'rupture', size: [r * 1.3, r * 1.4], life: 1.2, color: PAL.red, ease: 'out' });
    V.burst(c, { tex: 'pebble', additive: false, n: 16, life: [0.5, 0.9], size: [0.35, 0.3], speed: [5, 8], up: 0.6, acc: [0, -18, 0], color: 0x9aa0b4 });
    L.puff(V, c, PAL.smoke, 7, 1.8);
  },
  'kachi-brawler:R': (V, ctx, fx) => { // overvolt rampage: crackling body aura following caster
    const ab = abil('kachi-brawler', 'R'), dur = ab.durations?.channel ?? ab.durations?.zone ?? 3, f = follow(ctx, fx.id, 'feet'), ch = follow(ctx, fx.id, 'chest');
    V.decal(f, { tex: 'emVolt', size: [ab.radius * 1.2, ab.radius * 1.2], life: dur, color: PAL.cyan, spin: 1, alpha: 0.7 });
    L.sigil(V, f, 'kachi-brawler', PAL.red, ab.radius, dur, { alpha: 0.6 });
    V.decal(f, { tex: 'ring', size: [ab.radius * 2, ab.radius * 2], life: dur, color: PAL.red, pulse: 2, alpha: 0.5 });
    V.emit(ch, { tex: 'ember', rate: 30, duration: dur, radius: 0.8, life: [0.2, 0.4], size: [0.4, 0.05], speed: 3, up: 0.3, color: PAL.cyan });
    for (let t = 0; t < dur; t += 0.15) V.later(t, () => { const p = ch(); if (!p) return; const a = Math.random() * 6.28, rr = 1 + Math.random() * (ab.radius - 1);
      L.bolt(V, { ...p }, pt(ctx, p.x + Math.cos(a) * rr, p.z + Math.sin(a) * rr, 0.2), Math.random() < 0.5 ? PAL.cyan : PAL.white, 0.6, 0.12); });
  },
  // Kachi Shadow (violet / royal blue, dark smoke)
  'kachi-shadow:Q': (V, ctx, fx) => { const a = pt(ctx, fx.x, fx.z, 1.1), b = pt(ctx, fx.x2, fx.z2, 1.1);
    V.beam(a, b, { tex: 'tendril', width: 1.4, life: 0.35, color: PAL.violet }); L.slash(V, a, b, PAL.white, 0.4, 0.15);
    L.puff(V, pt(ctx, fx.x, fx.z), PAL.dark, 5, 1.4); V.later(0.05, () => { L.flash(V, b, PAL.violet, 2.2); L.sparks(V, b, PAL.white, 12); }); },
  'kachi-shadow:W': (V, ctx, fx) => blinkFx(V, ctx, fx, PAL.violet, 'wisp', PAL.dark),
  'kachi-shadow:E': (V, ctx, fx) => { const h = follow(ctx, fx.id, 'hand')() || pt(ctx, fx.x, fx.z, 1.3), b = pt(ctx, fx.x2, fx.z2, 1.2), ab = abil('kachi-shadow', 'E');
    projectile(V, { ...h }, b, ab.speed, PAL.violet, { head: 'star4', size: 1.2, trailTex: 'glyph', trail: 0.35, rate: 50 }); },
  'kachi-shadow:R': (V, ctx, fx) => { // blackout: eclipse dome closes (0.2s), true-damage cut flashes
    const c = pt(ctx, fx.x, fx.z), r = abil('kachi-shadow', 'R').radius;
    V.decal(c, { tex: 'eclipse', size: [r * 2.6, r * 2], life: 1.1, color: PAL.violet, additive: false, alpha: 0.9, ease: 'out' });
    V.decal(c, { tex: 'rift', size: [r * 0.6, r * 2], life: 1.3, color: PAL.violet, ease: 'out' });
    V.decal(c, { tex: 'sigShadow', size: [r * 0.8, r * 2.1], life: 1.4, color: PAL.violet, ease: 'out', spin: -0.8, alpha: 0.95 });
    V.burst({ ...c, y: c.y + 0.5 }, { tex: 'smoke', additive: false, n: 14, radius: r * 0.8, life: [0.8, 1.2], size: [2, 3.4], speed: 0.5, color: PAL.dark, alpha: 0.7 });
    for (let i = 0; i < 6; i++) V.later(0.2 + i * 0.07, () => { const s = Math.random() * 6.28, rr = Math.random() * r * 0.7, x = c.x + Math.cos(s + 1) * rr, z = c.z + Math.sin(s + 1) * rr;
      L.slash(V, pt(ctx, x - Math.cos(s) * 2, z - Math.sin(s) * 2, 1), pt(ctx, x + Math.cos(s) * 2, z + Math.sin(s) * 2, 1.4), PAL.white, 0.7, 0.14); });
  },
};

// tether skillshot that latches and reels back (Feudal E ribbon, Brawler Q cable hook): thick coloured line from the
// hand to the travelling head (hero glyph spinning), latch flash + glyph pop on arrival, then the line snaps back to the
// hand over 0.3 s with a wake of particles so the pull reads clearly at default zoom.
function pullFx(V, ctx, fx, ab, o) {
  const hand = follow(ctx, fx.id, 'hand'), h = hand() || pt(ctx, fx.x, fx.z, 1.3), b = pt(ctx, fx.x2, fx.z2, 1.2), c2 = o.c2 ?? PAL.white, w = o.w ?? 1;
  const T = projectile(V, { ...h }, b, ab?.speed || 25, o.c, { head: o.glyph, size: 1.7 * w, trailTex: o.wake, trail: 0.6, rate: 90, model: o.model });
  const tip = { ...h }, t0 = V.time, tipAt = () => { const k = Math.min(1, (V.time - t0) / T); tip.x = h.x + (b.x - h.x) * k; tip.y = h.y + (b.y - h.y) * k; tip.z = h.z + (b.z - h.z) * k; return tip; };
  V.beam(hand, tipAt, { tex: 'streak', width: 1.4 * w, life: T + 0.1, color: o.c, fadeIn: 0.02 });
  V.beam(hand, tipAt, { tex: o.core, width: 0.8 * w, life: T + 0.1, color: c2, flicker: o.core === 'lightning', fadeIn: 0.02 });
  V.later(T, () => {
    L.flash(V, b, o.c, 3.2, 0.2); L.sparks(V, b, PAL.white, 16);
    V.burst(b, { tex: o.glyph, n: 1, life: 0.5, size: [1, 3.4 * w], color: o.c, fadeIn: 0.01, fadeOut: 0.6, rotSpeed: 3 });
    V.burst(b, { tex: o.wake, n: 18, life: [0.5, 0.9], size: [0.5, 0.2], speed: [2, 5], up: 0.5, acc: [0, -3, 0], color: o.c, rotSpeed: 5 });
    V.decal(pt(ctx, b.x, b.z), { tex: o.glyph, size: [0.6, 3.6 * w], life: 0.6, color: o.c, ease: 'out', spin: 2, fadeOut: 0.6 });
    const end = { ...b }, t1 = V.time, cur = { ...b }, back = () => { const p = hand(); if (!p) return end; const k = Math.min(1, (V.time - t1) / 0.3); cur.x = end.x + (p.x - end.x) * k; cur.y = end.y + (p.y - end.y) * k; cur.z = end.z + (p.z - end.z) * k; return cur; };
    V.beam(hand, back, { tex: 'streak', width: 1.7 * w, life: 0.35, color: o.c, fadeOut: 0.5 });
    V.beam(hand, back, { tex: o.core, width: 0.9 * w, life: 0.35, color: c2, flicker: o.core === 'lightning', fadeOut: 0.5 });
    V.emit(back, { tex: o.wake, rate: 90, duration: 0.3, life: [0.4, 0.7], size: [0.45, 0.2], speed: 1, color: o.c, rotSpeed: 4 });
  });
}
function shieldFx(V, ctx, fx, color, dur, emblem, seal = 'halo') { // on the shielded target (fx.id), loops for shield duration
  const tid = fx.id, f = follow(ctx, tid, 'feet', pt(ctx, fx.x, fx.z)), ch = follow(ctx, tid, 'chest', pt(ctx, fx.x, fx.z, 1.4));
  L.flash(V, { ...ch() }, color, 2.4, 0.18);
  V.decal(f, { tex: seal, size: [2.6, 3], life: dur, color, spin: 0.8, alpha: 0.8, ease: 'out' });
  V.decal(f, { tex: emblem, size: [1.6, 1.6], life: dur, color: PAL.white, alpha: 0.5 });
  V.emit(f, { tex: 'glyph', rate: 6, duration: dur, radius: 1.2, shape: 'ring', life: [1, 1.4], size: [0.45, 0.3], speed: 1.2, up: 1, color, upright: true, alpha: 0.85 });
}
function blinkFx(V, ctx, fx, color, tex, smoke) { // depart puff at x,z; arrive flash at x2,z2 (server moves instantly)
  const a = pt(ctx, fx.x, fx.z), b = pt(ctx, fx.x2, fx.z2);
  V.burst({ ...a, y: a.y + 1 }, { tex, n: 14, life: [0.4, 0.7], size: [0.7, 0.2], speed: [2, 4], up: 0.4, color, radius: 0.4 });
  if (smoke) L.puff(V, a, smoke, 6, 1.6);
  L.shock(V, a, color, 1.6, 0.35);
  L.column(V, b, color, 4, 0.35, 1.3); L.shock(V, b, PAL.white, 2, 0.4); L.flash(V, { ...b, y: b.y + 1.2 }, color, 2.2);
  V.burst({ ...b, y: b.y + 0.2 }, { tex, n: 10, life: [0.3, 0.6], size: [0.6, 0.1], speed: [1, 2.5], up: 0.8, color, radius: 0.6 });
}

// ---------- generic game events (fx.kind) ----------
export const EVENT_FX = {
  attack: (V, ctx, fx) => { // auto-attack / creep attack: arrives at the impact moment
    const v = ctx.units?.views.get(fx.id), d = Math.hypot((fx.x2 ?? fx.x) - fx.x, (fx.z2 ?? fx.z) - fx.z);
    const hero = v?.kind && HEROES[v.kind], tint = HERO_TINT[v?.kind]?.[0] ?? PAL.crimson, b = pt(ctx, fx.x2 ?? fx.x, fx.z2 ?? fx.z, 1.1);
    if (d > 3.2) { const h = follow(ctx, fx.id, 'hand')() || pt(ctx, fx.x, fx.z, 1.3); V.beam({ ...h }, b, { tex: 'streak', width: 0.4, life: 0.12, color: tint }); }
    else if (hero) { const s = Math.random() * 6.28; L.slash(V, { x: b.x - Math.cos(s) * 0.9, y: b.y + 0.5, z: b.z - Math.sin(s) * 0.9 }, { x: b.x + Math.cos(s) * 0.9, y: b.y - 0.3, z: b.z + Math.sin(s) * 0.9 }, tint, 0.6, 0.14); }
    L.star(V, b, PAL.white, hero ? 1.1 : 0.8); L.sparks(V, b, tint, hero ? 6 : 4, 4);
  },
  aoe: (V, ctx, fx) => { const c = pt(ctx, fx.x2 ?? fx.x, fx.z2 ?? fx.z); L.shock(V, c, PAL.red, fx.r ?? 3, 0.5); L.puff(V, c, PAL.smoke, 4, 1.4); },
  hit: (V, ctx, fx) => { const b = follow(ctx, fx.target ?? fx.id, 'chest', pt(ctx, fx.x, fx.z, 1.2))() || pt(ctx, fx.x, fx.z, 1.2); L.flash(V, { ...b }, PAL.white, 1.8); L.sparks(V, { ...b }, PAL.cyan, 10, 5); },
  crit: (V, ctx, fx) => { const b = pt(ctx, fx.x, fx.z, 1.3); L.flash(V, b, PAL.red, 3.6, 0.32); L.star(V, b, PAL.white, 3); L.sparks(V, b, PAL.crimson, 18, 7); L.shock(V, pt(ctx, fx.x, fx.z), PAL.red, 1.4, 0.3); },
  lifesteal: (V, ctx, fx) => { // red motes fly from target to attacker chest over 0.35s
    const to = follow(ctx, fx.id, 'chest'), from = pt(ctx, fx.x2, fx.z2, 1.2);
    for (let i = 0; i < 5; i++) V.later(i * 0.04, () => { const p = to(); if (!p) return; projectile(V, { x: from.x + Math.random() - 0.5, y: from.y + Math.random() * 0.6, z: from.z + Math.random() - 0.5 }, { ...p }, 14, PAL.crimson, { head: 'ember', size: 0.6, trail: 0.3, rate: 40, arc: 0.6 }); });
    V.later(0.3, () => { const p = to(); if (p) L.flash(V, { ...p }, PAL.crimson, 1.4); });
  },
  heal: (V, ctx, fx) => { V.burst(pt(ctx, fx.x, fx.z, 0.2), { tex: 'star4', n: 10, radius: 0.8, life: [0.6, 1], size: [0.5, 0.1], speed: 2, up: 1, color: PAL.cyan }); },
  windup: (V, ctx, fx) => { // cast wind-up (server sends before impact; fx.ms = time to impact): hand charge + feet sigil
    const [c1, c2] = HERO_TINT[fx.heroId] ?? [PAL.crimson, PAL.white], t = Math.max(0.08, (fx.ms ?? 250) / 1000);
    V.emit(follow(ctx, fx.id, 'hand'), { tex: 'burst', rate: 40, duration: t, life: 0.14, size: [0.5, 1.1], color: c1, rotSpeed: 4 });
    V.emit(follow(ctx, fx.id, 'hand'), { tex: 'ember', rate: 50, duration: t, radius: 0.6, life: 0.2, size: [0.3, 0.05], speed: -2.5, color: c2 });
    if (fx.slot === 'R') V.decal(follow(ctx, fx.id, 'feet'), { tex: glyphOf(fx.heroId), size: [1, 3], life: t + 0.15, color: c1, spin: 3, alpha: 0.8, ease: 'out' });
  },
  zone: () => {}, // zone ticks are already animated by the cast recipe
  combo: (V, ctx, fx) => { const b = pt(ctx, fx.x, fx.z, 1.6); L.flash(V, b, PAL.crimson, 2.8, 0.18); V.burst(b, { tex: 'star6', n: 8, life: 0.5, size: [0.9, 0.1], speed: 4, up: 0.2, color: PAL.white }); },
  riposte: (V, ctx, fx) => { const b = pt(ctx, fx.x, fx.z, 1.2); L.star(V, b, PAL.white, 2.6); L.shock(V, pt(ctx, fx.x, fx.z), PAL.crimson, 2.5, 0.35); L.sparks(V, b, PAL.white, 14, 6); },
  awaken: (V, ctx, fx) => { // burst + 25s aura loop (seamless flame flipbook + rune circle) on the awakened hero
    const v = ctx.units?.views.get(fx.id), [c1, c2] = HERO_TINT[v?.kind] ?? [PAL.crimson, PAL.white], dur = HEROES[v?.kind]?.awaken?.duration ?? 25;
    const f = follow(ctx, fx.id, 'feet'), p = f() || pt(ctx, fx.x, fx.z);
    L.column(V, { ...p }, c1, 9, 0.9, 3); L.shock(V, { ...p }, c2, 5, 0.6); L.flash(V, { ...p, y: p.y + 1.4 }, PAL.white, 5, 0.25);
    V.decal({ ...p }, { tex: glyphOf(v?.kind), size: [1, 7], life: 1.2, color: c1, ease: 'out', spin: 1.2, fadeOut: 0.5 });
    V.burst({ ...p, y: p.y + 0.3 }, { tex: 'glyph', n: 16, radius: 1.4, shape: 'ring', life: [0.8, 1.2], size: [0.6, 0.3], speed: 3, up: 1, color: c2, upright: true });
    const alive = () => { const w = ctx.units?.views.get(fx.id); return !!w && w.placeholder?.visible !== false; };
    // the looping body aura is the 'awaken' status aura (statuses.js), driven by the snapshot; dur/alive kept for showcase fallback
    if (ctx.showcase) { V.decal(f, { tex: glyphOf(v?.kind), size: [3.2, 3.2], life: dur, color: c1, spin: 0.4, alpha: 0.55, fadeIn: 0.3, alive }); V.emit(f, { tex: 'flame', rate: 16, duration: dur, radius: 0.7, shape: 'ring', life: [0.5, 0.9], size: [0.9, 0.25], speed: 1.6, up: 1, color: c1, upright: true, fps: 24, alpha: 0.8, alive }); }
  },
  levelup: (V, ctx, fx) => { const p = follow(ctx, fx.id, 'feet')() || pt(ctx, fx.x, fx.z), kind = ctx.units?.views.get(fx.id)?.kind;
    L.column(V, { ...p }, PAL.cyan, 6, 0.9, 1.8);
    if (HERO_GLYPH[kind]) { const c = HERO_TINT[kind][0]; V.decal({ ...p }, { tex: HERO_GLYPH[kind], size: [0.8, 4], life: 1.1, color: c, ease: 'out', spin: 1.5, fadeOut: 0.55 });
      V.burst({ ...p, y: p.y + 2.6 }, { tex: HERO_GLYPH[kind], n: 1, life: 0.9, size: [1.2, 2.2], color: c, fadeIn: 0.05, fadeOut: 0.6, rotSpeed: 1.5 }); } L.shock(V, { ...p }, PAL.white, 2.6, 0.6, 'ring');
    V.burst({ ...p, y: p.y + 0.2 }, { tex: 'glyph', n: 12, radius: 1, shape: 'ring', life: [0.9, 1.2], size: [0.5, 0.3], speed: 2.6, up: 1, color: PAL.cyan, upright: true });
    V.burst({ ...p, y: p.y + 1 }, { tex: 'star4', n: 10, radius: 0.8, life: [0.5, 0.9], size: [0.6, 0.1], speed: 3, up: 0.9, color: PAL.white }); },
  death: (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z);
    L.puff(V, { ...p, y: p.y + 0.6 }, PAL.smoke, 10, 2); V.burst({ ...p, y: p.y + 1 }, { tex: 'wisp', n: 8, radius: 0.6, life: [0.9, 1.4], size: [1.2, 1.6], speed: 1.6, up: 1, color: PAL.royal, alpha: 0.7, upright: true });
    L.sparks(V, { ...p, y: p.y + 1 }, PAL.white, 12, 4); V.decal(p, { tex: 'scorch', size: [2.4, 3], life: 2.5, color: 0x000000, additive: false, alpha: 0.5, fadeIn: 0.1 }); },
  respawn: (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z); L.circle(V, p, PAL.cyan, 1.8, 1.2); L.column(V, p, PAL.white, 7, 0.8, 2); L.flash(V, { ...p, y: p.y + 1.3 }, PAL.cyan, 3.5, 0.25); },
  teleport: (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z); L.circle(V, p, PAL.cyan, 1.6, 0.9); L.column(V, p, PAL.cyan, 6, 0.6, 1.6);
    V.burst({ ...p, y: p.y + 0.4 }, { tex: 'wisp', n: 10, radius: 0.8, life: [0.6, 1], size: [1, 1.3], speed: 2, up: 1, color: PAL.cyan, upright: true }); },
  'boss-evolve': (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z);
    L.circle(V, p, PAL.red, 4, 2.2); L.shock(V, p, PAL.crimson, 7, 0.8); L.column(V, p, PAL.red, 10, 1.2, 4);
    V.emit(() => p, { tex: 'flame', rate: 50, duration: 1.6, radius: 3.6, shape: 'ring', life: [0.6, 0.9], size: [1.4, 0.3], speed: 1.5, up: 1, color: PAL.red, upright: true, fps: 24 }); },
  'boss-kill': (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z);
    L.flash(V, { ...p, y: p.y + 2 }, PAL.white, 9, 0.35); L.shock(V, p, PAL.cyan, 9, 0.9); L.shock(V, p, PAL.white, 5, 0.6);
    V.burst({ ...p, y: p.y + 1 }, { tex: 'star6', n: 30, life: [0.8, 1.4], size: [0.9, 0.1], speed: [5, 10], up: 0.7, acc: [0, -6, 0], color: PAL.cyan });
    L.puff(V, p, PAL.smoke, 12, 3); },
  milestone: () => {},
  'duel-start': (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z); L.circle(V, p, PAL.red, 5, 2.5); L.shock(V, p, PAL.white, 8, 0.8); },
  'duel-fight': (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z); L.flash(V, { ...p, y: p.y + 2 }, PAL.crimson, 6, 0.3); L.shock(V, p, PAL.red, 7, 0.6); },
  'duel-win': (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z); V.burst({ ...p, y: p.y + 1 }, { tex: 'star6', n: 24, life: [0.8, 1.2], size: [0.8, 0.1], speed: [4, 8], up: 0.8, acc: [0, -6, 0], color: PAL.cyan }); },
  'duel-end': () => {},
  buy: (V, ctx, fx) => { const f = follow(ctx, fx.id, 'feet', pt(ctx, fx.x, fx.z)); V.decal(f, { tex: 'ring', size: [0.6, 2.4], life: 0.5, color: PAL.cyan, ease: 'out' });
    V.burst(f, { tex: 'star6', n: 8, radius: 0.6, life: [0.5, 0.8], size: [0.5, 0.1], speed: 2.4, up: 1, color: PAL.white, local: true }); },
  craft: (V, ctx, fx) => { const p = follow(ctx, fx.id, 'chest', pt(ctx, fx.x, fx.z, 1.4))(); if (!p) return; L.flash(V, { ...p }, fx.secret ? PAL.crimson : PAL.cyan, 3, 0.25);
    V.burst({ ...p }, { tex: 'star6', n: 16, life: [0.5, 0.9], size: [0.7, 0.1], speed: [3, 5], up: 0.5, color: PAL.white }); L.shock(V, pt(ctx, fx.x, fx.z), PAL.cyan, 2.4, 0.5); },
  secret: (V, ctx, fx) => EVENT_FX.craft(V, ctx, { ...fx, secret: true }),
  drop: () => {},
  slow: (V, ctx, fx) => L.shock(V, pt(ctx, fx.x, fx.z), PAL.ice, 2, 0.4, 'ripple'),
  stun: (V, ctx, fx) => L.star(V, pt(ctx, fx.x, fx.z, 2.4), PAL.white, 1.2),
};

// ---------- item actives (server fx 'item-use' with ak = active kind, x2/z2/target) ----------
// Every active gets its own PC-part motif + status glyph, big enough to read at default zoom. Tier-3 / secret items
// (the evolved forms) play 1.4x bigger with an extra white seal + light column.
const ITEM_COL = { haste: PAL.cyan, shield: PAL.ice, nuke: PAL.blue, blink: PAL.cyan, heal: PAL.crimson, armorBreak: PAL.red, silence: PAL.violet,
  slow: PAL.ice, dmgAmp: PAL.red, reflect: 0xc8d6ff, manaBurn: PAL.blue, lsBurst: PAL.crimson, hasteAura: PAL.cyan, root: PAL.cyan, immune: PAL.white,
  hot: PAL.ice, mana: PAL.blue, cleanse: PAL.white, ward: PAL.cyan, atkSpd: PAL.cyan, invis: PAL.violet, recall: PAL.cyan, dust: PAL.ice, invuln: PAL.white, zone: PAL.red };
const ITEM_GLYPH = { haste: 'stHaste', shield: 'stShield', nuke: 'bMagic', blink: 'stHaste', heal: 'stHeal', armorBreak: 'stArmor', silence: 'stSilence',
  slow: 'stSlow', dmgAmp: 'stDmg', reflect: 'stShield', manaBurn: 'emVoid', lsBurst: 'stHeal', hasteAura: 'stHaste', root: 'stRoot', immune: 'stShield',
  hot: 'stHeal', mana: 'emFrost', cleanse: 'stHeal', ward: 'sigRanger', atkSpd: 'stDmg', invis: 'stInvis', recall: 'sigEngineer', dust: 'stInvis', invuln: 'stShield', zone: 'stSlow' };
const ON_TARGET = new Set(['nuke', 'armorBreak', 'silence', 'slow', 'manaBurn', 'root']);
function itemUse(V, ctx, fx) {
  const it = ITEMS[fx.item], ak = fx.ak || it?.active?.kind; if (!ak) return;
  const evo = it?.tier === 3 || !!it?.secret, S = evo ? 1.4 : 1, col = ITEM_COL[ak] ?? PAL.cyan, g = ITEM_GLYPH[ak] ?? 'runeMiddle';
  const me = follow(ctx, fx.id, 'feet', pt(ctx, fx.x, fx.z)), meP = me() || pt(ctx, fx.x, fx.z), hand = follow(ctx, fx.id, 'hand')() || pt(ctx, fx.x, fx.z, 1.3);
  const tgtF = fx.target != null ? follow(ctx, fx.target, 'chest', pt(ctx, fx.x2, fx.z2, 1.3)) : null;
  const seal = (at, r, life = 0.7) => { V.decal(at, { tex: g, size: [r * 0.4, r * 2 * S], life, color: col, ease: 'out', spin: 1.4, fadeIn: 0.02, fadeOut: 0.55, alpha: 1 });
    if (evo) V.decal(at, { tex: 'runeOuter', size: [r * 0.5, r * 2.5 * S], life: life + 0.2, color: PAL.white, ease: 'out', spin: -1, fadeOut: 0.6, alpha: 0.7 }); };
  const pop = (at, size = 1.6) => V.burst({ ...at }, { tex: g, n: 1, life: 0.8, size: [size * 0.6 * S, size * 1.3 * S], color: col, fadeIn: 0.03, fadeOut: 0.5, rotSpeed: 0, vel: { x: 0, y: 1.2, z: 0 } });
  if (ON_TARGET.has(ak) && tgtF) { // cast line from the hand + glyph + effect on the enemy
    const to = tgtF() || pt(ctx, fx.x2, fx.z2, 1.3);
    if (ak === 'nuke') projectile(V, { ...hand }, { ...to }, 26, col, { head: 'bCore', size: 1.8 * S, trailTex: 'pixel', trail: 0.5, rate: 80, maxT: 0.4 }, (p) => { L.flash(V, p, PAL.white, 4 * S, 0.2); V.burst(p, { tex: 'bElec', n: 1, life: 0.4, size: [3 * S, 4.5 * S], color: col, fadeIn: 0.01, rotSpeed: 0 }); L.sparks(V, p, PAL.cyan, 16); L.shock(V, pt(ctx, p.x, p.z), col, 3 * S, 0.45); });
    else { L.bolt(V, { ...hand }, { ...to }, col, 0.9 * S, 0.3); L.flash(V, { ...to }, col, 2.6 * S, 0.18); }
    const ground = pt(ctx, to.x, to.z);
    V.later(ak === 'nuke' ? 0.3 : 0.05, () => { seal(ground, 1.8); pop({ ...to, y: to.y + 1.3 }, 1.8); });
    if (ak === 'armorBreak') V.burst({ ...to }, { tex: 'pixel', n: 18, life: [0.4, 0.8], size: [0.35, 0.2], speed: [3, 6], up: 0.6, acc: [0, -14, 0], color: PAL.red, rotSpeed: 5 }); // keycap shrapnel
    if (ak === 'root') V.decal(ground, { tex: 'vineCracks', size: [2.6 * S, 2.6 * S], life: 1.5, color: PAL.cyan, fadeIn: 0.05, ease: 'out', alpha: 0.9 });
    if (ak === 'manaBurn') V.burst({ ...to }, { tex: 'glyph', n: 14, life: [0.5, 0.9], size: [0.5, 0.2], speed: [2, 4], up: 0.6, color: PAL.blue, upright: true });
    if (ak === 'slow') V.burst({ ...to }, { tex: 'snow', n: 12, life: [0.6, 1], size: [0.6, 0.3], speed: [2, 4], up: 0.4, color: PAL.ice, rotSpeed: 2 });
    return;
  }
  if (ak === 'blink') { // SSD/NVMe blink trail: pixel streak along the path + glyphs at both ends
    const a = pt(ctx, fx.x, fx.z, 1), b = me() ? { ...me(), y: (me().y || 0) + 1 } : pt(ctx, fx.x2, fx.z2, 1);
    V.beam(a, b, { tex: 'streak', width: 1.6 * S, life: 0.4, color: col, fadeIn: 0.02 }); V.beam(a, b, { tex: 'lightning', width: 0.9, life: 0.3, color: PAL.white, flicker: true });
    V.burst(a, { tex: 'pixel', n: 24, radius: 0.6, life: [0.4, 0.8], size: [0.35, 0.15], speed: [1, 3], up: 0.4, color: col, rotSpeed: 3 });
    seal(pt(ctx, a.x, a.z), 1.6, 0.5); seal(pt(ctx, b.x, b.z), 2, 0.6); return;
  }
  if (ak === 'ward' || ak === 'zone') { // thrown device: arc from the hand to the point, landing seal
    const p = pt(ctx, fx.x2 ?? fx.x, fx.z2 ?? fx.z, 0.4);
    projectile(V, { ...hand }, p, 18, col, { head: ak === 'zone' ? 'stShield' : 'sigRanger', size: 1.2, trail: 0.4, arc: 0.9, maxT: 0.6 }, (q) => {
      const gp = pt(ctx, q.x, q.z); L.flash(V, { ...q }, col, 2.6, 0.18); seal(gp, ak === 'zone' ? (it?.active?.radius ?? 4) : 1.6, 0.9);
      if (ak === 'zone') { V.decal(gp, { tex: 'stShield', size: [it.active.radius * 1.2, it.active.radius * 1.2], life: it.active.duration, color: PAL.red, alpha: 0.5, fadeIn: 0.2, pulse: 1 });
        V.decal(gp, { tex: 'ring', size: [it.active.radius * 2, it.active.radius * 2], life: it.active.duration, color: PAL.red, alpha: 0.6, pulse: 1.5 }); }
    }); return;
  }
  // self actives: glyph ring rises around the user + motif burst
  const up = { ...meP, y: meP.y + 1.2 };
  seal(pt(ctx, meP.x, meP.z), ak === 'hasteAura' || ak === 'dust' ? (it?.active?.radius ?? 8) : 2.2);
  pop({ ...meP, y: meP.y + 2.6 });
  L.flash(V, up, col, 2.6 * S, 0.18);
  V.burst({ ...meP, y: meP.y + 0.2 }, { tex: g, n: 6, radius: 1, shape: 'ring', life: [0.6, 0.9], size: [0.6 * S, 0.3], speed: 2, up: 1, color: col, upright: true, alpha: 0.9 });
  if (ak === 'haste' || ak === 'hasteAura') V.emit(me, { tex: 'streak', rate: 40, duration: it?.active?.duration ?? 4, radius: 0.5, y: 0.3, life: 0.3, size: [2.4 * S, 0.5], speed: 0.2, color: col, rotSpeed: 0 });
  if (ak === 'heal' || ak === 'lsBurst' || ak === 'hot') V.burst(up, { tex: 'stHeal', n: 6, radius: 0.8, life: [0.6, 1], size: [0.5, 0.2], speed: 2.2, up: 1, color: col });
  if (ak === 'mana') V.burst(up, { tex: 'droplet', n: 12, radius: 0.6, life: [0.5, 0.8], size: [0.45, 0.2], speed: 2.5, up: 1, color: PAL.blue });
  if (ak === 'dmgAmp' || ak === 'atkSpd') { L.column(V, { ...meP }, col, 5 * S, 0.5, 1.4); V.burst(up, { tex: 'bRays', n: 1, life: 0.3, size: [2, 6 * S], color: col, fadeIn: 0.01, rotSpeed: 0 }); }
  if (ak === 'invuln' || ak === 'immune' || ak === 'shield' || ak === 'reflect') L.shock(V, pt(ctx, meP.x, meP.z), PAL.white, 2.6 * S, 0.45, 'bRingThin');
  if (ak === 'invis') L.puff(V, pt(ctx, meP.x, meP.z), PAL.dark, 8, 1.8);
  if (ak === 'cleanse') V.burst(up, { tex: 'star6', n: 14, radius: 0.8, life: [0.5, 0.8], size: [0.7, 0.1], speed: [3, 5], up: 0.6, color: PAL.white });
  if (evo) { L.column(V, { ...meP }, PAL.white, 7, 0.6, 1.8); }
}
EVENT_FX['item-use'] = itemUse;

export function playFx(V, ctx, fx) {
  const kind = String(fx.kind || '');
  if (kind.includes(':')) {
    const heroId = kind.split(':')[0];
    const r = ABILITY_FX[`${heroId}:${fx.slot}`];
    if (r) { r(V, ctx, fx); return true; }
    // unknown slot: generic by kind
    const c = HERO_TINT[heroId]?.[0] ?? PAL.crimson;
    if (fx.x2 != null) L.slash(V, pt(ctx, fx.x, fx.z, 1.1), pt(ctx, fx.x2, fx.z2, 1.1), c);
    L.flash(V, pt(ctx, fx.x, fx.z, 1), c); L.shock(V, pt(ctx, fx.x, fx.z), c, 2.5);
    return true;
  }
  const e = EVENT_FX[kind];
  if (e) { e(V, ctx, fx); return true; }
  return false;
}
export { L as layers };
