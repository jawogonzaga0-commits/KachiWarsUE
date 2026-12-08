// VFX for the 10 new heroes (shared/src/heroes-new.js). Kept in its own file so the inscription work in grand.js /
// statuses.js stays untouched: this module only ADDS entries to the exported tables (RECIPES, SIG, ABILITY_FX,
// EVENT_FX, HERO_TINT, HERO_GLYPH, MOTIF, PRIORITY) when it is imported (render/effects.js).
// Every skill follows the grand 4-phase shape: anticipation (hand charge + hero sigil) -> release (beam / line / throw)
// -> impact (flash, shock ring, sparks) -> aftermath (ground mark that fades). PC-part theme + one motif per hero.
import { ABILITY_FX, EVENT_FX, HERO_TINT, HERO_GLYPH, PAL, follow, layers as L } from './recipes.js';
import { SIG } from './grand.js';
import { MOTIF, PRIORITY, BATCH_WARM } from './statuses.js';
import { RECIPES, CHAINS, CHAIN_PRESET, PRESET } from '../actions.js';
import { PROXY_MODEL } from '../units.js';
import { reconDrone } from './drone.js';
import { assemble } from '../parts.js';
import * as THREE from 'three';
import { TEX } from './system.js';
import ASTRA from './newheroes-astra.json'; // written by tools/install-hero-fx.py (only files that passed the transparency check)

// Owner rule (no generic assets): every new-hero skill visual is an Astra mask in /fx/astra/heroes/<hero>/<name>.webp,
// registered here as TEX 'nh_<hero>_<name>' (system.js untouched; preloadVfx + Quality.prewarm upload every TEX key at load).
const ABASE = ((typeof import.meta !== 'undefined' && import.meta.env?.BASE_URL) || './') + 'fx/astra/heroes/';
for (const [h, list] of Object.entries(ASTRA)) for (const n of list) TEX[`nh_${h}_${n}`] = { url: `${ABASE}${h}/${n}.webp` };
const short = (id) => String(id || '').replace('kachi-', '');
const T = (id, n, fb) => (TEX[`nh_${short(id)}_${n}`] ? `nh_${short(id)}_${n}` : fb);

const pt = (ctx, x, z, y = 0) => ({ x, y: ctx.ground(x, z) + y, z });
const hex = (s) => parseInt(String(s).slice(1), 16);
// hero colour pair + motif texture (the inscriptions agent may register real sig_* glyphs: those win)
const LOOK = {
  'kachi-firewall':    { c: 0xc8323c, c2: PAL.cyan, motif: 'emRock', proj: 'bZap', arc: 'bSlashWide' },
  'kachi-defrag':      { c: 0x9c1c2c, c2: PAL.white, motif: 'whirl', proj: 'bImpact', arc: 'bSlashWide' },
  'kachi-cloud':       { c: 0x3cb4e6, c2: PAL.white, motif: 'emAir', proj: 'bMagic', arc: 'bSlashArc' },
  'kachi-kitsune':     { c: 0xe04848, c2: 0x9a5cff, motif: 'emEmber', proj: 'bGlint6', arc: 'bTwirl2' },
  'kachi-overclocker': { c: 0xff4a3c, c2: PAL.cyan, motif: 'emVolt', proj: 'bZap', arc: 'bSlashCres' },
  'kachi-rewind':      { c: 0x3a64d8, c2: PAL.cyan, motif: 'spiral', proj: 'bTrace2', arc: 'bSlashArc' },
  'kachi-rgb':         { c: 0xff3c78, c2: PAL.cyan, motif: 'eclipse', proj: 'bRing', arc: 'bTwirl' },
  'kachi-sysadmin':    { c: 0x2878c8, c2: PAL.white, motif: 'emLight', proj: 'bMagic', arc: 'bTwirl' },
  'kachi-clipboard':   { c: 0x7a5cff, c2: PAL.white, motif: 'glyph', proj: 'bTrace', arc: 'bTwirl2' },
  'kachi-dronemaster': { c: 0x28c8a0, c2: PAL.cyan, motif: 'emVolt', proj: 'bGlint', arc: 'bSlashWide' },
};
// proxy body -> chain/preset clips of the borrowed model
const CHAIN_STYLE = {
  'kachi-firewall': [{ m: 'jab' }, { m: 'hook' }, { m: 'pound', fin: 1 }], 'kachi-defrag': [{ m: 'cut-h' }, { m: 'rise' }, { m: 'pound', fin: 1 }],
  'kachi-cloud': [{ m: 'jab' }, { m: 'cut-h' }, { m: 'pound', fin: 1 }], 'kachi-kitsune': [{ m: 'lean', p: 'bolt' }, { m: 'lean', p: 'bolt' }, { m: 'lean', p: 'bolt', n: 2 }, { m: 'float', p: 'rune', fin: 1 }],
  'kachi-overclocker': [{ m: 'jab' }, { m: 'hook' }, { m: 'jab' }, { m: 'cross' }, { m: 'pound', fin: 1 }], 'kachi-rewind': [{ m: 'cut-h' }, { m: 'cross' }, { m: 'hook' }, { m: 'spin', fin: 1 }],
  'kachi-rgb': [{ m: 'recoil', p: 'bolt' }, { m: 'recoil', p: 'bolt' }, { m: 'backstep', p: 'bolt', n: 2 }, { m: 'recoil', p: 'rune', fin: 1 }],
  'kachi-sysadmin': [{ m: 'lean', p: 'bolt' }, { m: 'lean', p: 'bolt', n: 2 }, { m: 'float', p: 'rune', fin: 1 }], 'kachi-clipboard': [{ m: 'lean', p: 'bolt' }, { m: 'lean', p: 'nail', n: 2 }, { m: 'float', p: 'rune', fin: 1 }],
  'kachi-dronemaster': [{ m: 'lean', p: 'drone' }, { m: 'lean', p: 'drone', n: 2 }, { m: 'recoil', p: 'over', fin: 1 }],
};
const R = (vfx, o = {}) => ({ clip: 'attack', speed: 1.2, motion: 'lean', vfx, shake: 0.1, stop: 0, ...o });
// action recipes (caster motion + named VFX handled by actions.js) - the ABILITY_FX below add the themed layers
const REC = {
  'kachi-firewall': { Q: R(['afterimage', 'slash-line'], { motion: 'dash', speed: 1.4, shake: 0.2, stop: 50, decal: { type: 'slash', life: 6, line: true, w: 1.6 } }), W: R(['shield-pillar'], { clip: 'cast', motion: 'throw' }),
    E: R(['muzzle'], { motion: 'lean', decal: { type: 'glyph', r: 3, life: 5 } }), R: R(['volt-aura', 'shockwave'], { motion: 'stomp', speed: 0.9, shake: 0.5, stop: 80, decal: { type: 'glyph', r: 5.5, life: 9 } }),
    F: R(['charge-orb', 'flash'], { motion: 'stomp', speed: 0.8, shake: 0.9, stop: 110, punch: 8, decal: { type: 'burn', life: 10, line: true, w: 2 } }) },
  'kachi-defrag': { Q: R(['spin-arcs'], { motion: 'spin', speed: 1.3, shake: 0.25, stop: 60, decal: { type: 'slash', r: 3.5, life: 6 } }), W: R(['volt-aura'], { clip: 'idle', motion: 'crouch' }),
    E: R(['rune-charge'], { clip: 'cast', motion: 'throw', decal: { type: 'glyph', r: 3, life: 6, at: 'target' } }), R: R(['shockwave', 'dust-ring'], { motion: 'leap', speed: 1.0, shake: 0.7, stop: 100, decal: { type: 'crack', r: 4, life: 9 }, crater: 3, debris: 0x6b7280 }),
    F: R(['rune-charge', 'shockwave', 'flash'], { motion: 'leap', speed: 0.8, shake: 1.2, stop: 140, punch: 9, decal: { type: 'crack', r: 7, life: 10 }, crater: 5, debris: 0x6b7280 }) },
  'kachi-cloud': { Q: R(['cable-line'], { motion: 'throw' }), W: R(['shockwave'], { clip: 'cast', motion: 'float', decal: { type: 'glyph', r: 4, life: 5 } }), E: R(['afterimage'], { motion: 'dash', speed: 1.5 }),
    R: R(['shield-pillar'], { clip: 'cast', motion: 'float', shake: 0.2 }), F: R(['rune-charge', 'flash'], { clip: 'cast', motion: 'float', shake: 0.5, stop: 60, punch: 6, decal: { type: 'glyph', r: 6, life: 7 } }) },
  'kachi-kitsune': { Q: R(['bolt-line'], { motion: 'throw', speed: 1.4 }), W: R(['rune-charge'], { clip: 'cast', motion: 'throw', decal: { type: 'glyph', r: 3, life: 4, at: 'target' } }),
    E: R(['smoke-puff'], { clip: 'idle', motion: 'crouch', decal: { type: 'petals', r: 1.6, life: 5 } }), R: R(['petal-storm', 'spin-arcs'], { motion: 'spin', speed: 1.6, shake: 0.4, stop: 60, decal: { type: 'petals', r: 6, life: 8 } }),
    F: R(['afterimage-ring', 'flash'], { motion: 'spin', speed: 1.8, shake: 0.6, stop: 90, punch: 7, decal: { type: 'petals', r: 6, life: 9 } }) },
  'kachi-overclocker': { Q: R(['afterimage', 'slash-line'], { motion: 'dash', speed: 1.8, shake: 0.15, stop: 40 }), W: R(['shockwave', 'sparks'], { motion: 'stomp', speed: 1.4, shake: 0.4, stop: 60, decal: { type: 'scorch', r: 3.5, life: 7 } }),
    E: R(['afterimage'], { motion: 'dash', speed: 1.5, decal: { type: 'paste', life: 4, line: true, w: 1.4 } }), R: R(['volt-aura'], { clip: 'idle', motion: 'crouch', shake: 0.2 }),
    F: R(['volt-aura', 'sparks', 'flash'], { motion: 'stomp', speed: 1.4, shake: 0.7, stop: 90, punch: 7, decal: { type: 'scorch', r: 5, life: 9 } }) },
  'kachi-rewind': { Q: R(['cable-line'], { motion: 'throw', speed: 1.6 }), W: R(['rune-charge'], { clip: 'idle', motion: 'crouch', decal: { type: 'glyph', r: 1.6, life: 4 } }),
    E: R(['afterimage', 'slash-line'], { motion: 'dash', speed: 1.6, decal: { type: 'burn', life: 5, line: true, w: 1.2 } }), R: R(['afterimage', 'spin-arcs'], { motion: 'dash', speed: 2.2, shake: 0.4, stop: 60 }),
    F: R(['afterimage-ring', 'flash'], { clip: 'cast', motion: 'float', shake: 0.6, stop: 80, punch: 6, decal: { type: 'glyph', r: 3, life: 6 } }) },
  'kachi-rgb': { Q: R(['muzzle'], { motion: 'throw', speed: 1.4 }), W: R(['rune-charge'], { clip: 'cast', motion: 'float', decal: { type: 'glyph', r: 3, life: 4, at: 'target' } }),
    E: R(['afterimage'], { motion: 'dash', speed: 1.6 }), R: R(['spin-arcs', 'shockwave'], { motion: 'spin', speed: 1.4, shake: 0.35, stop: 50, decal: { type: 'glyph', r: 5.5, life: 7 } }),
    F: R(['spin-arcs', 'flash'], { motion: 'spin', speed: 1.6, shake: 0.6, stop: 80, punch: 7, decal: { type: 'glyph', r: 6, life: 9 } }) },
  'kachi-sysadmin': { Q: R(['rune-charge', 'bolt-line'], { clip: 'cast', speed: 1.4 }), W: R(['rune-charge'], { clip: 'cast', motion: 'lean' }), E: R(['shield-pillar'], { clip: 'cast', motion: 'float' }),
    R: R(['rune-charge', 'lightning-storm'], { clip: 'cast', motion: 'float', speed: 0.9, shake: 0.6, stop: 80, strikes: 5, decal: { type: 'glyph', r: 4.5, life: 9 } }),
    F: R(['rune-charge', 'flash'], { clip: 'cast', motion: 'float', speed: 0.8, shake: 1.0, stop: 120, punch: 9, dim: 2.5, decal: { type: 'glyph', r: 5, life: 10 } }) },
  'kachi-clipboard': { Q: R(['bolt-line'], { clip: 'cast', motion: 'throw', speed: 1.4 }), W: R(['ribbon'], { clip: 'cast', motion: 'throw', shake: 0.15, stop: 40 }), E: R(['shield-pillar'], { clip: 'cast', motion: 'float' }),
    R: R(['afterimage', 'flash'], { clip: 'cast', motion: 'float', shake: 0.4, stop: 60, decal: { type: 'glyph', r: 3, life: 7 } }), F: R(['rune-charge', 'flash'], { clip: 'cast', motion: 'float', shake: 0.6, stop: 80, punch: 6, decal: { type: 'paste', r: 4, life: 8 } }) },
  'kachi-dronemaster': { Q: R(['muzzle'], { motion: 'recoil' }), W: R([], { motion: 'throw', decal: { type: 'glyph', r: 2, life: 8, at: 'target' } }), E: R(['shield-pillar'], { clip: 'cast', motion: 'float' }),
    R: R(['charge-orb'], { motion: 'recoil', speed: 0.9, shake: 0.6, stop: 80, decal: { type: 'scorch', life: 10, line: true, w: 2.4 } }), F: R(['charge-orb', 'sparks', 'flash'], { clip: 'cast', motion: 'float', shake: 0.6, stop: 80, punch: 7 }) },
};
for (const [id, r] of Object.entries(REC)) {
  RECIPES[id] = r; r.R.punch ??= 4;
  for (const s of Object.values(r)) s.color ??= LOOK[id].c;
  CHAINS[id] ??= CHAIN_STYLE[id]; const p = PROXY_MODEL[id];
  if (p) { CHAIN_PRESET[id] ??= CHAIN_PRESET[p]; PRESET[id] ??= PRESET[p]; }
  const lk = LOOK[id];
  SIG[id] ??= { c: lk.c, c2: lk.c2, arc: lk.arc, hit: 'bHit', burst: 'bStarx', wake: 'ember', aura: 'ember', proj: lk.proj };
  HERO_TINT[id] ??= [lk.c, lk.c2];
  HERO_GLYPH[id] = T(id, 'sig', HERO_GLYPH[id] ?? lk.motif); // Astra signature inscription replaces the stand-in motif
}

// ---- themed layers ----
const lk = (id) => LOOK[id] || LOOK['kachi-firewall'];
const sigil = (V, at, id, r, life = 1.2) => { const g = T(id, 'sig', HERO_GLYPH[id] || lk(id).motif); V.decal(at, { tex: g, size: [r * 2, r * 2], life, color: lk(id).c, spin: 0.6, fadeIn: 0.1, fadeOut: 0.6 }); };
const charge = (V, ctx, fx, id) => { V.emit(follow(ctx, fx.id, 'hand'), { tex: 'star4', rate: 40, duration: 0.25, life: 0.18, size: [0.9, 0.1], color: lk(id).c2, rotSpeed: 3 });
  const a = T(id, 'aura'); if (a && fx.id != null) V.decal(follow(ctx, fx.id, 'feet'), { tex: a, size: [2.8, 2.8], life: 0.7, color: lk(id).c, spin: 1.6, fadeIn: 0.05, fadeOut: 0.45, alpha: 0.85 }); };
// one upright Astra sprite (impact / special) at p: a single-particle burst, no new material
const pop = (V, p, tex, color, s0, s1, life = 0.35) => tex && V.burst({ ...p }, { tex, n: 1, life, size: [s0, s1], speed: 0, color });

// ---- 3D skill objects (Astra concept per part -> Tripo; parts.js assemble, code fallback until the GLB is ready) ----
// Fallback meshes use module-level geometries/materials (one per hero colour, built once at import) so a cast never
// creates a material; V.custom gets NOMAT so the VFX system never fades/disposes the shared ones (fade = scale).
const GEO = { box: new THREE.BoxGeometry(1, 1, 1), sph: new THREE.SphereGeometry(0.5, 16, 10), tor: new THREE.TorusGeometry(0.5, 0.12, 8, 24), cone: new THREE.ConeGeometry(0.4, 1, 8), plane: new THREE.PlaneGeometry(1, 1) };
const MATS = new Map();
const glow = (c) => { if (!MATS.has(c)) MATS.set(c, new THREE.MeshBasicMaterial({ color: c, transparent: true, opacity: 0.85, depthWrite: false, blending: THREE.AdditiveBlending, side: THREE.DoubleSide })); return MATS.get(c); };
const solid = (c) => { const k = 's' + c; if (!MATS.has(k)) MATS.set(k, new THREE.MeshStandardMaterial({ color: c, roughness: 0.5, metalness: 0.4, emissive: c, emissiveIntensity: 0.35 })); return MATS.get(k); };
const M = (geo, mat, sx = 1, sy = sx, sz = sx, y = 0, flat = false) => () => { const m = new THREE.Mesh(GEO[geo], mat); m.scale.set(sx, sy, sz); m.position.y = y; if (flat) m.rotation.x = -Math.PI / 2; return m; };
for (const l of Object.values(LOOK)) { glow(l.c); glow(l.c2); solid(l.c); }
const FB = { // asset -> part fallbacks (names match client/public/models/props/parts/<asset>.json)
  'vfx-firewall-wall': { brick: M('box', solid(0xc8323c), 1.1, 0.7, 0.5, 0.35), flame: M('cone', glow(0xc8323c), 0.9, 1.4, 0.9, 0.7) },
  'vfx-defrag-block': { block: M('box', solid(0x9c1c2c), 0.8, 0.8, 0.8, 0.4), platter: M('tor', glow(PAL.white), 1.4, 1.4, 0.3, 0.05, true) },
  'vfx-cloud-orb': { core: M('sph', glow(PAL.white), 0.7), ring: M('tor', glow(0x3cb4e6), 1.6, 1.6, 1, 0, true) },
  'vfx-overclocker-vent': { heatsink: M('box', solid(0x4a4f5a), 1.2, 0.6, 0.8, 0.3), fan: M('tor', glow(0xff4a3c), 1, 1, 0.5, 0.75, true) },
  'vfx-rewind-clock': { dial: M('tor', glow(0x3a64d8), 2, 2, 0.6), 'hour-hand': M('box', glow(PAL.cyan), 0.12, 0.5, 0.05, 0.25), 'minute-hand': M('box', glow(PAL.cyan), 0.08, 0.8, 0.05, 0.4) },
  'vfx-clipboard-frame': { frame: M('tor', glow(0x7a5cff), 1.6, 1.6, 0.4), clip: M('box', solid(0x7a5cff), 0.5, 0.25, 0.15, 0.85) },
  'vfx-kitsune-foxfire': { lantern: M('sph', glow(0xe04848), 0.45), flame: M('cone', glow(0x9a5cff), 0.5, 0.8, 0.5, 0.3) },
};
export const NEW_HERO_PARTS = Object.keys(FB); // for main.js partsWarmUp (see report)
const obj3 = (V, asset, { life, place, scale = 1 }) => { if (!V.scene || !V.custom) return null;
  const g = assemble(asset, FB[asset]); g.material = NOMAT; let t0 = 0;
  V.custom(g, { life, fadeIn: 0, fadeOut: 0, place: (fx, env) => { const dt = fx.t - t0; t0 = fx.t; g.tick(dt); const k = Math.min(1, fx.t / 0.15, (life - fx.t) / 0.25); g.scale.setScalar(scale * Math.max(0.001, k)); place(g, fx, dt); } });
  return g; };
// Defrag: n data blocks drop from the sky onto a grid round p and slot into place (fall s), then sink away
function defragBlocks(V, p, r, n, fall = 0.35) {
  for (let i = 0; i < n; i++) { const a = (i / n) * 6.28, d = r * 0.45 * (i % 2 ? 1 : 0.6), x = p.x + Math.round(Math.cos(a) * d), z = p.z + Math.round(Math.sin(a) * d), dl = i * 0.05;
    V.later(dl, () => obj3(V, 'vfx-defrag-block', { life: fall + 1.1, scale: 0.9, place: (g, fx) => { if (g.parts.platter) g.parts.platter.visible = false;
      const k = Math.min(1, fx.t / fall); g.position.set(x, p.y + 6 * (1 - k * k) - Math.max(0, fx.t - fall - 0.6) * 1.6, z); g.rotation.y = (1 - k) * 3; } })); }
}
// Overclocker: heatsink + fan rise from the ground, the fan spins up and the Astra vent blast jets out of it
function heatVent(V, p, id, s) {
  obj3(V, 'vfx-overclocker-vent', { life: 1.4, scale: s, place: (g, fx) => { g.position.set(p.x, p.y - Math.max(0, 0.6 - fx.t * 3), p.z); if (g.parts.fan) g.parts.fan.rotation.y += 30 * Math.min(1, fx.t * 2) / 60; } });
  V.later(0.12, () => pop(V, { ...p, y: p.y + 1.6 * s }, T(id, 'vent'), lk(id).c, 1.4 * s, 3.2 * s, 0.55));
}
// Rewind: floating clock (dial + two hands spinning BACKWARDS) over p for life s
function rewindClock(V, at, life, scale = 1) {
  obj3(V, 'vfx-rewind-clock', { life, scale, place: (g, fx) => { const p = typeof at === 'function' ? at() : at; if (!p) return; g.position.set(p.x, p.y + 2.2, p.z);
    if (g.parts['hour-hand']) g.parts['hour-hand'].rotation.z = fx.t * 1.5; if (g.parts['minute-hand']) g.parts['minute-hand'].rotation.z = fx.t * 9; } });
}
// Clipboard: paste frame + clip snap down onto p
function pasteFrame(V, p, life = 0.9, scale = 1) {
  obj3(V, 'vfx-clipboard-frame', { life, scale, place: (g, fx) => { const k = Math.min(1, fx.t / 0.18); g.position.set(p.x, p.y + 1.4 + (1 - k) * 2, p.z); g.rotation.y = fx.t * 0.6; } });
}
// shared prewarm objects: one of each part kit + one mesh per fallback material (compile at load, never on a cast)
export function newHeroWarmObjs() { return [...NEW_HERO_PARTS.map((a) => assemble(a, FB[a])), ...[...MATS.values()].map((m) => new THREE.Mesh(GEO.box, m))]; }

// Sysadmin R: PC tower (Astra/Tripo parts, vfx-tower-drop) falls for `fall` s, lands on p, then shatters: every part flies
// out and tumbles down. Shared GLB materials (never disposed). Empty until the GLBs land; the textured impact carries it.
const NOMAT = { dispose() {} };
function towerDrop(V, p, fall) {
  if (!V.scene || !V.custom) return;
  const g = assemble('vfx-tower-drop'); g.material = NOMAT; g.rotation.y = Math.random() * 6.28; const vel = new Map(); let t0 = 0;
  V.custom(g, { life: fall + 1.6, fadeIn: 0, fadeOut: 0, place: (fx) => {
    const dt = fx.t - t0; t0 = fx.t; g.tick(dt);
    if (fx.t < fall) { const k = fx.t / fall; g.position.set(p.x, p.y + 14 * (1 - k * k), p.z); g.rotation.z = 0.25 * (1 - k); return; }
    g.position.set(p.x, p.y, p.z); g.rotation.z = 0;
    for (const [n, h] of Object.entries(g.parts || {})) {
      if (n === 'shell') continue;
      if (!vel.has(n)) { const a = Math.random() * 6.28, s = 3 + Math.random() * 4; vel.set(n, [Math.cos(a) * s, 5 + Math.random() * 4, Math.sin(a) * s, (Math.random() - 0.5) * 12]); }
      const v = vel.get(n); v[1] -= 22 * dt;
      h.position.x += v[0] * dt; h.position.z += v[2] * dt; h.position.y = Math.max(0.1, h.position.y + v[1] * dt); if (h.position.y <= 0.1) { v[0] *= 0.8; v[2] *= 0.8; v[1] = Math.abs(v[1]) * 0.3; }
      h.rotation.x += v[3] * dt; h.rotation.z += v[3] * 0.7 * dt;
    }
  } });
}
const impact = (V, at, id, r = 2.5, n = 14) => { L.flash(V, { ...at, y: at.y + 1 }, lk(id).c, r); L.shock(V, at, lk(id).c, r, 0.5); L.sparks(V, { ...at, y: at.y + 0.8 }, lk(id).c2, n, 6);
  pop(V, { ...at, y: at.y + 1.2 }, T(id, 'impact'), lk(id).c, r * 0.9, r * 1.6, 0.3); };
// aftermath ground mark: the hero's Astra mark wins over the old library texture
const after = (V, at, id, r, life = 4, tex = 'scorch') => V.decal(at, { tex: T(id, 'mark', tex), size: [r * 2, r * 2], life, color: lk(id).c, fadeIn: 0.05, fadeOut: 0.5, alpha: 0.7 });
const trail = (V, a, b, id, w, life = 0.4) => { const t = T(id, 'trail'); if (t) V.beam(a, b, { tex: t, width: w, life, color: lk(id).c, fadeIn: 0.03, fadeOut: 0.3 }); };
const line = (V, ctx, fx, id, w = 1.4) => { const a = pt(ctx, fx.x, fx.z, 1.1), b = pt(ctx, fx.x2 ?? fx.x, fx.z2 ?? fx.z, 1.1); L.slash(V, a, b, lk(id).c, w * 2, 0.35); L.slash(V, a, b, PAL.white, w * 0.6, 0.22); trail(V, a, b, id, w * 1.6); return [a, b]; };
const hexWall = (V, a, b, id, life) => { L.slash(V, a, b, lk(id).c, 3.4, life); V.beam({ ...a, y: a.y + 1.2 }, { ...b, y: b.y + 1.2 }, { tex: T(id, 'wall', 'shaft'), width: 2.4, life, color: lk(id).c, fadeIn: 0.2, fadeOut: 0.2, alpha: 0.8 });
  const n = Math.min(10, Math.max(2, Math.round(Math.hypot(b.x - a.x, b.z - a.z) / 1.3))), rot = Math.atan2(b.x - a.x, b.z - a.z);
  for (let i = 0; i < n; i++) { const k = (i + 0.5) / n, p = { x: a.x + (b.x - a.x) * k, y: a.y - 0.2, z: a.z + (b.z - a.z) * k }; // brick segments rise out of the ground one by one
    V.later(i * 0.04, () => obj3(V, 'vfx-firewall-wall', { life: life - i * 0.04, place: (g, fx) => { g.position.set(p.x, p.y - Math.max(0, 0.8 - fx.t * 4), p.z); g.rotation.y = rot + Math.PI / 2; } })); } };
const dome = (V, at, id, r, life) => { V.decal(at, { tex: T(id, 'sig', 'runeOuter'), size: [r * 2, r * 2], life, color: lk(id).c, spin: 0.4, fadeIn: 0.2 }); V.decal(at, { tex: T(id, 'aura', 'halo'), size: [r * 1.6, r * 1.6], life, color: lk(id).c2, spin: -0.6, fadeIn: 0.25, alpha: 0.6 }); L.column(V, at, lk(id).c, 4, Math.min(life, 1.2), r * 0.8); };

const fxFor = {
  'kachi-firewall': {
    Q: (V, ctx, fx, id) => { const [, b] = line(V, ctx, fx, id, 1.6); V.later(0.06, () => impact(V, b, id, 2.4)); },
    W: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); sigil(V, p, id, 1.4, 1.2); V.burst({ ...p, y: p.y + 1.2 }, { tex: 'bRingThin', n: 3, life: 0.6, size: [1.2, 2.6], color: lk(id).c2 }); },
    E: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z, 1); for (let i = -2; i <= 2; i++) { const a = (fx.rot || 0) + i * 0.18; L.bolt(V, p, { x: p.x + Math.sin(a) * (fx.r || 5), y: p.y, z: p.z + Math.cos(a) * (fx.r || 5) }, lk(id).c2, 0.4, 0.3); } },
    R: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); dome(V, p, id, fx.r || 5.5, fx.dur || 3); impact(V, p, id, 3.5, 20); },
    F: (V, ctx, fx, id) => { const a = pt(ctx, fx.x, fx.z, 0.2), b = pt(ctx, fx.x2, fx.z2, 0.2); hexWall(V, a, b, id, fx.dur || 7); V.emit(() => ({ x: a.x + (b.x - a.x) * Math.random(), y: a.y + 0.4, z: a.z + (b.z - a.z) * Math.random() }), { tex: 'flame', rate: 40, duration: fx.dur || 7, life: [0.5, 0.9], size: [1.2, 0.4], speed: 1, up: 1, color: lk(id).c }); },
  },
  'kachi-defrag': {
    W: (V, ctx, fx, id) => { const f = follow(ctx, fx.id, 'feet'); V.decal(f, { tex: T(id, 'aura', 'whirl'), size: [2.6, 2.6], life: fx.dur || 4, color: lk(id).c, spin: 6, fadeIn: 0.1 });
      obj3(V, 'vfx-defrag-block', { life: fx.dur || 4, place: (g, f2) => { const q = f(); if (q) g.position.set(q.x, q.y + 0.1, q.z); g.rotation.y = f2.t * 5; if (g.parts.block) g.parts.block.visible = false; } }); }, // spinning platter under the feet
    E: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); V.decal(p, { tex: T(id, 'aura', 'whirl'), size: [fx.r * 2.4, fx.r * 2.4], life: 0.8, color: lk(id).c, spin: -5, fadeIn: 0.05, ease: 'in' }); impact(V, p, id, 2); },
    R: (V, ctx, fx, id) => { sigil(V, pt(ctx, fx.x2 ?? fx.x, fx.z2 ?? fx.z), id, 3, 1); },
    F: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); V.decal(p, { tex: T(id, 'blocks', 'pixel'), size: [fx.r * 1.8, fx.r * 1.8], life: fx.delay || 0.8, color: lk(id).c, fadeIn: 0.1 }); V.decal(p, { tex: T(id, 'aura', 'whirl'), size: [fx.r * 2, fx.r * 2], life: fx.delay || 0.8, color: lk(id).c2, spin: -6, ease: 'in' }); defragBlocks(V, p, fx.r || 3, 6, fx.delay || 0.8); },
    crash: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); impact(V, p, id, fx.r || 4, 24); after(V, p, id, fx.r || 4, 6, 'rupture'); defragBlocks(V, p, fx.r || 4, 4); },
    slam: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); impact(V, p, id, 5, 30); L.column(V, p, lk(id).c, 6, 0.6, 3); after(V, p, id, 4, 8, 'sunburst'); },
  },
  'kachi-cloud': {
    W: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); impact(V, p, id, fx.r || 4); pop(V, { ...p, y: p.y + 1.4 }, T(id, 'orb'), PAL.white, 1, (fx.r || 4) * 1.4, 0.4); V.burst({ ...p, y: p.y + 1 }, { tex: 'star4', n: 16, radius: 1, life: [0.5, 0.9], size: [0.6, 0.1], speed: 4, up: 0.6, color: PAL.white }); },
    E: (V, ctx, fx, id) => { line(V, ctx, fx, id, 0.8); },
    R: (V, ctx, fx, id) => { const f = follow(ctx, fx.id, 'feet'); V.decal(f, { tex: T(id, 'aura', 'runeMiddle'), size: [3, 3], life: 5, color: lk(id).c, spin: 0.8, fadeIn: 0.2 });
      obj3(V, 'vfx-cloud-orb', { life: 5, place: (g, f2) => { const q = f(); if (q) g.position.set(q.x, q.y + 2.6 + 0.15 * Math.sin(f2.t * 3), q.z); if (g.parts.ring) g.parts.ring.rotation.y = f2.t * 2; } }); }, // server mirror orb over the ally
    F: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z, 1.4); for (const t of fx.ids || []) { const q = follow(ctx, t, 'chest')(); if (q) L.bolt(V, p, { ...q }, lk(id).c, 0.5, 0.8); } dome(V, pt(ctx, fx.x, fx.z), id, 4, 1.4); },
    tether: (V, ctx, fx, id) => { const a = follow(ctx, fx.id, 'hand'), b = follow(ctx, fx.target, 'chest'); const t0 = V.time; V.emit(() => { const p = a(), q = b(); if (!p || !q) return null; const k = Math.random(); return { x: p.x + (q.x - p.x) * k, y: p.y + (q.y - p.y) * k, z: p.z + (q.z - p.z) * k }; }, { tex: 'star4', rate: 50, duration: fx.dur || 3, life: 0.25, size: [0.4, 0.1], color: fx.ally ? PAL.white : lk(id).c }); void t0;
      const tt = T(id, 'trail'), pa = { x: 0, y: 0, z: 0 }, pb = { x: 0, y: 0, z: 0 }; if (tt) V.beam(() => { const p = a(); return p ? Object.assign(pa, p) : null; }, () => { const q = b(); return q ? Object.assign(pb, q) : null; }, { tex: tt, width: 0.9, life: fx.dur || 3, color: fx.ally ? PAL.white : lk(id).c, fadeIn: 0.1, fadeOut: 0.2, alpha: 0.8 }); },
    'tether-break': () => {}, 'mirror-break': (V, ctx, fx, id) => impact(V, pt(ctx, fx.x, fx.z), id, 2),
  },
  'kachi-kitsune': {
    Q: (V, ctx, fx, id) => { charge(V, ctx, fx, id); if (fx.x2 != null) trail(V, pt(ctx, fx.x, fx.z, 1.1), pt(ctx, fx.x2, fx.z2, 1.1), id, 1.2, 0.35); },
    W: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); sigil(V, p, id, 3, 3); V.decal(p, { tex: T(id, 'mark', 'ring'), size: [6, 6], life: 3, color: lk(id).c2, spin: -0.4, fadeIn: 0.2, alpha: 0.6 }); },
    E: (V, ctx, fx, id) => { const a = pt(ctx, fx.x, fx.z, 0.6); L.puff(V, a, lk(id).c, 8, 1.4); V.burst(a, { tex: T(id, 'foxfire', 'petal'), n: 10, life: [0.4, 0.7], size: [0.7, 0.2], speed: 2.5, up: 0.6, color: lk(id).c }); },
    R: (V, ctx, fx, id) => { const f = follow(ctx, fx.id, 'chest'), ff = T(id, 'foxfire', 'flame'); // nine foxfire tails orbit her (3D lantern + flame shell, Astra foxfire trail)
      for (let i = 0; i < 9; i++) { const ph = i * 0.698, q = { x: 0, y: 0, z: 0 };
        const g = obj3(V, 'vfx-kitsune-foxfire', { life: 4.5, scale: 0.9, place: (g, f2) => { const c = f(); if (!c) return; const a = ph + f2.t * 2.2; g.position.set(c.x + Math.cos(a) * 2.5, c.y + 0.2 * Math.sin(f2.t * 4 + i), c.z + Math.sin(a) * 2.5); g.rotation.y = -a; } });
        V.emit(() => (g ? Object.assign(q, g.position) : null), { tex: ff, rate: 14, duration: 4.5, life: 0.35, size: [0.8, 0.2], color: i % 2 ? lk(id).c : lk(id).c2 }); } },
    F: (V, ctx, fx, id) => { impact(V, pt(ctx, fx.x, fx.z), id, 3, 20); },
    'free-pounce': () => {},
  },
  'kachi-overclocker': {
    W: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); const k = 1 + (fx.heat || 0) / 100; impact(V, p, id, (fx.r || 3.5) * k, 20 + (fx.heat || 0) / 4); after(V, p, id, fx.r || 3.5, 5); heatVent(V, p, id, 1.2 * k); },
    E: (V, ctx, fx, id) => { const a = pt(ctx, fx.x, fx.z, 0.05), b = pt(ctx, fx.x2, fx.z2, 0.05); V.beam(a, b, { tex: T(id, 'trail', 'streak'), width: 1.6, life: fx.dur || 3, color: PAL.ice, fadeIn: 0.05, fadeOut: 0.3, alpha: 0.6 }); },
    R: (V, ctx, fx, id) => { V.decal(follow(ctx, fx.id, 'feet'), { tex: T(id, 'aura', 'ring'), size: [2.6, 2.6], life: fx.dur || 6, color: PAL.ice, spin: 1, alpha: 0.6, fadeIn: 0.2 }); V.emit(follow(ctx, fx.id, 'chest'), { tex: 'snow', rate: 20, duration: fx.dur || 6, radius: 0.8, life: 0.6, size: [0.5, 0.1], speed: 1, up: 0.5, color: PAL.ice }); },
    F: (V, ctx, fx, id) => { for (const b of ['hand', 'lhand']) V.emit(follow(ctx, fx.id, b), { tex: 'ember', rate: 30, duration: fx.dur || 8, life: 0.3, size: [0.7, 0.1], speed: 2, up: 0.5, color: lk(id).c }); },
    'vent-gamble': (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); impact(V, p, id, fx.r || 5, 34); L.column(V, p, lk(id).c, 7, 0.6, 3); after(V, p, id, fx.r || 5, 8, 'lava'); heatVent(V, p, id, 2); },
  },
  'kachi-rewind': {
    W: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); sigil(V, p, id, 1.2, fx.dur || 3); rewindClock(V, p, fx.dur || 3, 0.6); }, // save point
    R: (V, ctx, fx, id) => { V.emit(follow(ctx, fx.id, 'feet'), { tex: T(id, 'trail', 'streak'), rate: 30, duration: fx.dur || 1.8, life: 0.3, size: [2, 0.6], color: lk(id).c2 }); },
    F: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); sigil(V, p, id, 2, fx.dur || 4); rewindClock(V, follow(ctx, fx.id, 'head'), fx.dur || 4, 0.8); },
    snap: (V, ctx, fx, id) => { L.slash(V, pt(ctx, fx.x, fx.z, 1), pt(ctx, fx.x2, fx.z2, 1), lk(id).c2, 1.2, 0.35); trail(V, pt(ctx, fx.x, fx.z, 1), pt(ctx, fx.x2, fx.z2, 1), id, 1.4); impact(V, pt(ctx, fx.x2, fx.z2), id, 1.8); },
    rewind: (V, ctx, fx, id) => { const b = pt(ctx, fx.x2, fx.z2); L.bolt(V, pt(ctx, fx.x, fx.z, 1), { ...b, y: b.y + 1 }, lk(id).c, 1, 0.5); impact(V, b, id, 3, 24); V.decal(b, { tex: T(id, 'mark', 'spiral'), size: [6, 6], life: 1, color: lk(id).c2, spin: -8 }); pop(V, { ...b, y: b.y + 2 }, T(id, 'clock'), lk(id).c2, 3, 1, 0.6); },
  },
  'kachi-rgb': {
    Q: (V, ctx, fx, id) => { const a = pt(ctx, fx.x, fx.z, 1.1), b = pt(ctx, fx.x2, fx.z2, 1.1), d = Math.hypot(b.x - a.x, b.z - a.z), t = d / (fx.speed || 34);
      L.slash(V, a, b, lk(id).c, 1.2, t); trail(V, a, b, id, 1.3, t + 0.1); V.later(t, () => { L.slash(V, b, a, PAL.cyan, 1.2, t); pop(V, b, T(id, 'prism'), PAL.white, 1.2, 2.4, 0.3); }); },
    W: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); V.decal(p, { tex: T(id, 'mark', 'ring'), size: [fx.r * 2, fx.r * 2], life: fx.delay || 0.6, color: PAL.white, fadeIn: 0.05 }); L.column(V, p, PAL.white, 9, (fx.delay || 0.6) + 0.3, fx.r * 1.2); },
    R: (V, ctx, fx, id) => { const f = follow(ctx, fx.id, 'chest'); for (const c of [0xff3c3c, 0x3c78ff, 0x3fd6ff]) V.emit(f, { tex: T(id, 'aura', 'bRing'), rate: 8, duration: 2.5, radius: 4, shape: 'ring', life: 0.4, size: [1.2, 0.6], color: c }); },
    F: (V, ctx, fx, id) => { V.decal(follow(ctx, fx.id, 'feet'), { tex: T(id, 'aura', 'eclipse'), size: [4, 4], life: fx.dur || 10, color: lk(id).c, spin: 1.2, fadeIn: 0.2 }); },
    'spot-hit': (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); impact(V, p, id, fx.r || 3); pop(V, { ...p, y: p.y + 2 }, T(id, 'prism', 'star4'), PAL.white, 1.5, 3.4, 0.35); },
    'dive-burst': (V, ctx, fx, id) => impact(V, pt(ctx, fx.x, fx.z), id, 2.5),
    prism: (V, ctx, fx, id) => { L.bolt(V, pt(ctx, fx.x, fx.z, 1), pt(ctx, fx.x2, fx.z2, 1), PAL.white, 0.5, 0.25); trail(V, pt(ctx, fx.x, fx.z, 1), pt(ctx, fx.x2, fx.z2, 1), id, 0.8, 0.25); },
    phase: (V, ctx, fx) => { const c = { red: 0xff3c3c, blue: 0x3c78ff, cyan: 0x3fd6ff }[fx.phase] || PAL.white; const p = pt(ctx, fx.x, fx.z); L.shock(V, p, c, 3, 0.5); L.flash(V, { ...p, y: p.y + 1.2 }, c, 2.4); },
    'phase-lock': (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); L.star(V, { ...p, y: p.y + 2.4 }, PAL.white, 2.4); L.shock(V, p, lk(id).c, 4, 0.6); },
    beat: (V, ctx, fx, id) => L.star(V, pt(ctx, fx.x, fx.z, 1.4), lk(id).c2, 1.4),
  },
  'kachi-sysadmin': {
    W: (V, ctx, fx, id) => { if (fx.x2 == null) return; L.bolt(V, pt(ctx, fx.x, fx.z, 1.2), pt(ctx, fx.x2, fx.z2, 1.2), lk(id).c, 0.8, 0.3); L.star(V, pt(ctx, fx.x2, fx.z2, 2.4), PAL.violet, 1.6); trail(V, pt(ctx, fx.x, fx.z, 1.2), pt(ctx, fx.x2, fx.z2, 1.2), id, 1); },
    R: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); towerDrop(V, p, fx.delay || 1); V.decal(p, { tex: T(id, 'sig', 'runeOuter'), size: [fx.r * 2, fx.r * 2], life: fx.delay || 1, color: lk(id).c, spin: -2, fadeIn: 0.05 }); V.decal(p, { tex: 'ring', size: [fx.r * 2, 0.3], life: fx.delay || 1, color: PAL.white, ease: 'in' }); },
    F: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); V.decal(p, { tex: T(id, 'aura', 'pixel'), size: [fx.r * 2, fx.r * 2], life: fx.delay || 2, color: 0x1e5adc, alpha: 0.75, fadeIn: 0.05 }); L.column(V, p, 0x1e5adc, 6, fx.delay || 2, fx.r * 1.4); },
    restart: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); impact(V, p, id, fx.r || 4.5, 24); after(V, p, id, fx.r || 4.5, 6, 'rift'); pop(V, { ...p, y: p.y + 2.2 }, T(id, 'restart'), lk(id).c, 2, 4, 0.5); },
    reboot: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); impact(V, p, id, fx.r || 5, 34); L.flash(V, { ...p, y: p.y + 2 }, PAL.white, 6, 0.3); after(V, p, id, fx.r || 5, 8, 'rift'); pop(V, { ...p, y: p.y + 2.4 }, T(id, 'restart'), PAL.white, 2.4, 5, 0.6); },
  },
  'kachi-clipboard': {
    W: (V, ctx, fx, id) => { const a = pt(ctx, fx.x, fx.z, 0.1); V.decal(a, { tex: T(id, 'mark', 'pixel'), size: [1.8, 1.8], life: 0.6, color: lk(id).c, fadeIn: 0.02 }); L.slash(V, pt(ctx, fx.x, fx.z, 1), pt(ctx, fx.x2, fx.z2, 1), lk(id).c, 0.8, 0.3); trail(V, pt(ctx, fx.x, fx.z, 1), pt(ctx, fx.x2, fx.z2, 1), id, 1.2); },
    E: (V, ctx, fx, id) => { const f = follow(ctx, fx.id, 'feet'); V.decal(f, { tex: T(id, 'aura', 'spiral'), size: [2.4, 2.4], life: 0.9, color: lk(id).c2, spin: -4 }); EVENT_FX.heal?.(V, ctx, fx); },
    R: (V, ctx, fx, id) => { for (const [x, z] of [[fx.x, fx.z], [fx.x2, fx.z2]]) if (x != null) { const p = pt(ctx, x, z); impact(V, p, id, 3, 16); V.decal(p, { tex: T(id, 'mark', 'pixel'), size: [3, 3], life: 0.5, color: lk(id).c }); pasteFrame(V, p); } },
    F: (V, ctx, fx, id) => { V.emit(follow(ctx, fx.id, 'hand'), { tex: T(id, 'frame', 'glyph'), rate: 12, duration: 1.2, life: 0.5, size: [0.6, 0.3], speed: 1, up: 1, color: lk(id).c }); },
    paste: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); L.flash(V, { ...p, y: p.y + 1.4 }, lk(id).c, 4, 0.3); L.shock(V, p, lk(id).c2, 4, 0.6); pasteFrame(V, p, 1.1, 1.2); },
  },
  'kachi-dronemaster': {
    Q: (V, ctx, fx, id) => { if (fx.x2 != null) { L.slash(V, pt(ctx, fx.x, fx.z, 2.4), pt(ctx, fx.x2, fx.z2, 1), lk(id).c, 0.5, 0.4); trail(V, pt(ctx, fx.x, fx.z, 2.4), pt(ctx, fx.x2, fx.z2, 1), id, 0.7, 0.3); } },
    W: (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z); V.decal(p, { tex: T(id, 'aura', 'ring'), size: [fx.r * 2, fx.r * 2], life: fx.dur || 8, color: lk(id).c, alpha: 0.35, spin: 0.8, fadeIn: 0.3 }); const c = follow(ctx, fx.id, 'feet')(), from = c ? pt(ctx, c.x, c.z) : p; reconDrone(V, from, p, fx.dur || 8); },
    R: (V, ctx, fx, id) => { const a = pt(ctx, fx.x, fx.z, 0.1), b = pt(ctx, fx.x2, fx.z2, 0.1); V.beam(a, b, { tex: T(id, 'trail', 'streak'), width: 4, life: fx.delay || 0.8, color: lk(id).c, fadeIn: 0.05, alpha: 0.5 }); for (const q of [a, b]) V.decal(q, { tex: T(id, 'reticle', 'ring'), size: [3, 3], life: fx.delay || 0.8, color: lk(id).c, spin: 2, fadeIn: 0.05 }); },
    F: (V, ctx, fx, id) => { const f = follow(ctx, fx.id, 'chest'); V.emit(f, { tex: T(id, 'reticle', 'bGlint'), rate: 10, duration: fx.dur || 8, radius: 3, shape: 'ring', life: 0.4, size: [0.6, 0.2], color: lk(id).c2 }); },
    'dive-hit': (V, ctx, fx, id) => impact(V, pt(ctx, fx.x, fx.z), id, fx.r || 1.5, 12),
    bombs: (V, ctx, fx, id) => { const a = pt(ctx, fx.x, fx.z), b = pt(ctx, fx.x2, fx.z2); for (let i = 0; i <= 8; i++) { const k = i / 8, p = { x: a.x + (b.x - a.x) * k, y: a.y, z: a.z + (b.z - a.z) * k }; V.later(i * 0.04, () => impact(V, p, id, 2.2, 8)); } },
    'botnet-dive': (V, ctx, fx, id) => { const p = pt(ctx, fx.x, fx.z, 1); for (let i = 0; i < Math.min(8, fx.n || 6); i++) V.later(i * 0.05, () => L.sparks(V, { ...p }, lk(id).c, 6, 5)); },
    'swarm-zap': (V, ctx, fx, id) => impact(V, pt(ctx, fx.x, fx.z), id, 3),
    wingmates: (V, ctx, fx, id) => { const a = follow(ctx, fx.id, 'head')(), b = follow(ctx, fx.target, 'chest')(); if (a && b) L.bolt(V, { ...a, y: a.y + 0.6 }, { ...b }, lk(id).c2, 0.3, 0.15); },
  },
};
// register: cast fx carry fx.slot; follow-up fx ('<hero>:<name>') come without a slot
for (const [id, m] of Object.entries(fxFor)) {
  for (const s of ['Q', 'W', 'E', 'R', 'F']) {
    const own = m[s];
    ABILITY_FX[`${id}:${s}`] = (V, ctx, fx) => {
      const p = pt(ctx, fx.x, fx.z);
      if (s === 'R' || s === 'F') sigil(V, p, id, s === 'F' ? 3.5 : 2.4, 1.4); // inscription motif under the caster
      charge(V, ctx, fx, id);
      if (own) own(V, ctx, fx, id);
      else if (fx.x2 != null) { const [, b] = line(V, ctx, fx, id); V.later(0.08, () => impact(V, b, id, 2)); }
      else { impact(V, pt(ctx, fx.x, fx.z), id, fx.r || 2.5); }
    };
  }
  ABILITY_FX[`${id}:undefined`] = (V, ctx, fx) => { const sub = String(fx.kind).split(':')[1]; (m[sub] || ((V2, c2, f2) => impact(V2, pt(c2, f2.x ?? 0, f2.z ?? 0), id, 2)))(V, ctx, fx, id); };
}
// Android twists of the new heroes
const twistFx = { 'aw-bash': 2.2, 'aw-quake': 2.8, 'aw-flurry': 1.2, 'aw-afterimage': 1.2, 'aw-bounce': 0, 'aw-silence': 1, 'aw-ink': 0 };
for (const [k, r] of Object.entries(twistFx)) EVENT_FX[k] ??= (V, ctx, fx) => {
  const id = ctx.units?.views.get(fx.id)?.kind, c = lk(id).c;
  if (fx.x2 != null) return L.bolt(V, pt(ctx, fx.x, fx.z, 1), pt(ctx, fx.x2, fx.z2, 1), c, 0.5, 0.2);
  const q = fx.x != null ? pt(ctx, fx.x, fx.z) : follow(ctx, fx.target ?? fx.id, 'feet')(); if (!q) return;
  L.shock(V, q, c, r || 1.5, 0.4); L.sparks(V, { ...q, y: q.y + 1 }, c, 10, 5);
  if (LOOK[id]) { pop(V, { ...q, y: q.y + 1.2 }, T(id, 'impact'), c, (r || 1.5) * 0.8, (r || 1.5) * 1.5, 0.3); if (r >= 2) V.decal(q, { tex: T(id, 'sig', 'ring'), size: [r * 2, r * 2], life: 0.6, color: c, spin: 2, fadeIn: 0.03, fadeOut: 0.4 }); }
};
// Kitsune fox form: Astra fox-spirit + foxfire burst layered on the generic form-swap event (android-fx.js)
const baseSwap = EVENT_FX['form-swap'];
EVENT_FX['form-swap'] = (V, ctx, fx) => { baseSwap?.(V, ctx, fx);
  const id = ctx.units?.views.get(fx.id)?.kind; if (id !== 'kachi-kitsune') return;
  const p = follow(ctx, fx.id, 'chest')() || pt(ctx, fx.x, fx.z, 1.2);
  if (fx.form === 'alt') pop(V, { ...p }, T(id, 'fox'), lk(id).c, 1.2, 3.4, 0.55);
  V.burst({ ...p }, { tex: T(id, 'foxfire', 'flame'), n: 9, radius: 0.9, shape: 'ring', life: [0.35, 0.5], size: [0.9, 0.3], speed: 2.5, up: 0.7, color: lk(id).c2 });
  V.decal(pt(ctx, fx.x, fx.z), { tex: T(id, 'sig', 'ring'), size: [3.2, 3.2], life: 0.7, color: lk(id).c, spin: -2, fadeIn: 0.03, fadeOut: 0.4 });
};
EVENT_FX['hud-glitch'] ??= () => {}; // HUD side (hud.js) shows the glitch for the local player

// statuses: motif per new status (floating icon / ground stamp)
const FOREVER = 1e9;
const ico = (tex, color, size = 1.1) => (V, ctx, id, alive) => { const h = follow(ctx, id, 'head'), o = { x: 0, y: 0, z: 0 };
  V.emit(() => { const p = h(); if (!p) return null; o.x = p.x; o.y = p.y + 1 + 0.08 * Math.sin(V.time * 4); o.z = p.z; return o; }, { tex, local: true, rate: 22, duration: FOREVER, life: 0.2, size: [size, size], color, alive, alpha: 1 }); };
const flr = (tex, color, size = 2.2, spin = 0.5) => (V, ctx, id, alive) => V.decal(follow(ctx, id, 'feet'), { tex, size: [size, size], life: FOREVER, color, spin, alpha: 0.85, fadeIn: 0.15, y: 0.09, alive });
const S = (n, fb) => T('statuses', n, fb); // Astra status motifs (fx/astra/heroes/statuses/)
Object.assign(MOTIF, {
  taunt: ico(S('taunt', 'stDmg'), 0xc8323c, 1.2), tether: flr(S('tether', 'ring'), 0x3cb4e6, 1.8, 0), link: flr(S('link', 'runeMiddle'), 0x3cb4e6, 2.2, 0.6),
  glitch: ico(S('glitch', 'pixel'), 0x1e5adc, 1.0), overheat: flr(S('overheat', 'lava'), 0xff4a3c, 2.2, 0.8), savepoint: ico(S('savepoint', 'spiral'), 0x3a64d8, 0.9),
  fragmented: ico(S('fragmented', 'stArmor'), 0x9c1c2c, 0.9),
  'phase-red': flr(S('phase', 'eclipse'), 0xff3c3c, 2.4, 1.5), 'phase-blue': flr(S('phase', 'eclipse'), 0x3c78ff, 2.4, 1.5), 'phase-cyan': flr(S('phase', 'eclipse'), 0x3fd6ff, 2.4, 1.5),
});
// particle batches for every Astra key used as a sprite: created when StatusAuras starts (load time), not on the first cast
BATCH_WARM.push(...Object.keys(TEX).filter((k) => k.startsWith('nh_')));
for (const s of ['taunt', 'glitch', 'link', 'tether', 'overheat', 'phase-red', 'phase-blue', 'phase-cyan', 'savepoint', 'fragmented']) if (!PRIORITY.includes(s)) PRIORITY.splice(PRIORITY.indexOf('slow') + 1 || PRIORITY.length, 0, s);
export const NEW_LOOK = LOOK;
void hex;
