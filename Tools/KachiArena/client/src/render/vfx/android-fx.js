// Android Kachi awakening + Ctrl+Z Freeze time-stop + form-swap event VFX (docs/VFX-MAP.md "Android awakening",
// "Time-stop dome", "Form swap"). Registers into EVENT_FX; brand palette only (no yellow/gold). Textures: owner libraries.
import * as THREE from 'three';
import { HEROES } from '@kachi/shared/src/heroes.js';
import { EVENT_FX, PAL, HERO_TINT, follow, layers as L } from './recipes.js';
import { getTex } from './system.js';

const pt = (ctx, x, z, y = 0) => ({ x, y: ctx.ground(x, z) + y, z });
const tint = (ctx, id, heroId) => HERO_TINT[heroId || ctx.units?.views.get(id)?.kind] ?? [PAL.crimson, PAL.white];
// Voice hooks (docs/VOICE-LINES.md "Hook names"): no audio yet; the audio layer can set globalThis.kaVoice(heroId, key).
const voice = (ctx, fx) => { if (!fx.voice) return; const h = fx.heroId || ctx.units?.views.get(fx.id)?.kind; try { globalThis.kaVoice?.(h, fx.voice, fx); } catch {} };

// ---------- Android Kachi ----------
Object.assign(EVENT_FX, {
  // reveal (0.8 s): energy column + plates converging from a ring onto the body + rune sigil spinning up; flash comes with 'aw-reveal'
  awaken: (V, ctx, fx) => {
    voice(ctx, fx);
    const [c1, c2] = tint(ctx, fx.id, fx.heroId), f = follow(ctx, fx.id, 'feet'), p = f() || pt(ctx, fx.x, fx.z), T = fx.reveal ?? 0.8;
    L.column(V, { ...p }, c1, 10, T + 0.2, 2.4); L.column(V, { ...p }, PAL.white, 9, T, 0.9);
    V.decal(f, { tex: 'runeOuter', size: [1.5, 5.5], life: T + 0.3, color: c1, spin: 4, alpha: 0.95, ease: 'out', fadeIn: 0.05 });
    V.decal(f, { tex: 'runeMiddle', size: [1, 3.6], life: T + 0.3, color: PAL.white, spin: -6, alpha: 0.9, ease: 'out', fadeIn: 0.05 });
    // armor plates: hex shards spiral inward from a 3 m ring to the body
    V.burst({ ...p, y: p.y + 1.2 }, { tex: 'shard', n: 22, radius: 3, shape: 'ring', life: [T * 0.8, T], size: [0.55, 0.25], speed: -3.6, up: 0.15, color: PAL.ice, rotSpeed: 3 });
    V.burst({ ...p, y: p.y + 0.4 }, { tex: 'glyph', n: 14, radius: 2.4, shape: 'ring', life: [T * 0.7, T], size: [0.5, 0.2], speed: -2.6, up: 1, color: c2, upright: true });
    V.emit(follow(ctx, fx.id, 'chest'), { tex: 'bCore', rate: 30, duration: T, life: 0.18, size: [0.4, 1.6], color: PAL.cyan, fadeIn: 0.3, rotSpeed: 0 });
  },
  'aw-reveal': (V, ctx, fx) => { // flash + ground shockwave (server knocks enemies back)
    const [c1] = tint(ctx, fx.id, fx.heroId), p = pt(ctx, fx.x, fx.z);
    L.flash(V, { ...p, y: p.y + 1.6 }, PAL.white, 7, 0.3); L.shock(V, p, c1, (fx.r || 3.5) * 1.3, 0.6); L.shock(V, p, PAL.cyan, fx.r || 3.5, 0.45, 'ripple');
    V.burst({ ...p, y: p.y + 0.3 }, { tex: 'star6', n: 24, life: [0.5, 0.8], size: [0.8, 0.1], speed: [6, 11], up: 0.3, acc: [0, -10, 0], color: PAL.white });
    L.puff(V, p, PAL.smoke, 8, 2.2);
  },
  'aw-pulse': (V, ctx, fx) => { // Core Pulse: synced to the server tick (fx arrives the tick it deals damage)
    const [c1] = tint(ctx, fx.id, fx.heroId), f = follow(ctx, fx.id, 'feet', pt(ctx, fx.x, fx.z)), p = f() || pt(ctx, fx.x, fx.z), r = fx.r || 4;
    V.decal(p, { tex: 'bRing', size: [0.6, r * 2], life: 0.42, color: c1, ease: 'out', fadeIn: 0.02, fadeOut: 0.6 });
    V.decal(p, { tex: 'ring', size: [r * 1.7, r * 2.05], life: 0.32, color: PAL.cyan, ease: 'out', fadeOut: 0.8, alpha: 0.8 });
    V.burst({ ...p, y: p.y + 1.4 }, { tex: 'bCore', n: 1, life: 0.16, size: [0.6, 1.8], color: PAL.cyan, fadeIn: 0.02, fadeOut: 0.7, rotSpeed: 0 });
    if (fx.n) V.burst({ ...p, y: p.y + 0.3 }, { tex: 'ember', n: 10, radius: r * 0.8, shape: 'ring', life: [0.25, 0.4], size: [0.4, 0.05], speed: 2, up: 1, color: PAL.white });
  },
  'aw-end': (V, ctx, fx) => { // plates disassemble: shards burst outward and fall, smoke vent
    voice(ctx, fx);
    const [c1] = tint(ctx, fx.id, fx.heroId), p = pt(ctx, fx.x, fx.z);
    V.burst({ ...p, y: p.y + 1.4 }, { tex: 'shard', n: 18, life: [0.6, 0.9], size: [0.5, 0.2], speed: [3, 6], up: 0.5, acc: [0, -14, 0], color: PAL.ice, rotSpeed: 4 });
    L.puff(V, { ...p, y: p.y + 0.8 }, PAL.smoke, 6, 1.6); L.shock(V, p, c1, 2.2, 0.4, 'ripple');
  },
  'aw-cleave': (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z, 1.1), r = fx.r || 3, a = fx.rot || 0;
    V.burst({ x: p.x + Math.sin(a) * r * 0.55, y: p.y, z: p.z + Math.cos(a) * r * 0.55 }, { tex: 'bSlashCres', n: 1, life: 0.22, size: [r * 1.2, r * 1.5], color: PAL.crimson, fadeIn: 0.01, fadeOut: 0.6, rotSpeed: 0, rot: -a }); },
  'aw-chain': (V, ctx, fx) => L.bolt(V, pt(ctx, fx.x, fx.z, 1.3), pt(ctx, fx.x2, fx.z2, 1.3), PAL.cyan, 0.7, 0.22),
  'aw-rocket': (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z); L.flash(V, { ...p, y: p.y + 0.8 }, PAL.white, 2.4, 0.16); L.shock(V, p, PAL.cyan, fx.r || 2.2, 0.35); L.sparks(V, { ...p, y: p.y + 0.6 }, PAL.cyan, 10, 6); },
  'aw-pierce': (V, ctx, fx) => L.slash(V, pt(ctx, fx.x, fx.z, 1.2), pt(ctx, fx.x2, fx.z2, 1.2), PAL.ice, 0.8, 0.2),
  'aw-slam': (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z); L.shock(V, p, PAL.red, (fx.r || 2.6) * 1.2, 0.45); L.flash(V, { ...p, y: p.y + 0.5 }, PAL.white, 3, 0.18); L.puff(V, p, PAL.smoke, 6, 1.8); },
  'aw-backstab': (V, ctx, fx) => { const p = pt(ctx, fx.x, fx.z, 1.3); L.star(V, p, PAL.violet, 2.6); L.flash(V, p, PAL.royal, 2.4, 0.18); },
});

// ---------- Ctrl+Z Freeze: desaturated time dome ----------
const DOME_VS = `varying vec3 vN; varying vec3 vV; varying vec3 vP; varying vec2 vU; void main(){ vU = uv; vec4 mv = modelViewMatrix * vec4(position,1.); vN = normalize(normalMatrix*normal); vV = normalize(-mv.xyz); vP = position; gl_Position = projectionMatrix*mv; }`;
// Astra frozen-time panel (fx/astra/timestop: scan bands, stopped-clock ticks, hairline cracks) wrapped 3x round the dome
const DOME_FS = `uniform float uA; uniform float uT; uniform float uG; uniform sampler2D uMap; varying vec3 vN; varying vec3 vV; varying vec3 vP; varying vec2 vU;
void main(){ float f = pow(1. - abs(dot(vN, vV)), 2.0);
  vec4 tx = texture2D(uMap, fract(vU * vec2(3., 2.) + vec2(0., -uT * 0.02)));
  float band = tx.a * max(tx.r, max(tx.g, tx.b)) * 0.9;                            // Astra panel lines (barely moving)
  float glitch = step(0.985, fract(sin(floor(vP.y * 18.0) * 91.7 + floor(uT * 9.0)) * 4375.5)) * uG * tx.a; // glitch flicker on the panel
  vec3 grey = vec3(0.62, 0.68, 0.78);
  vec3 col = mix(grey, vec3(0.75, 0.93, 1.0), f) + glitch * vec3(0.3, 0.9, 1.0);
  gl_FragColor = vec4(col, (0.22 + f * 0.6 + band + glitch * 0.6) * uA); }`;
let domeGeo = null, tickRing = null;
const DOME_TEX = () => { const t = getTex('timestop'); t.wrapS = t.wrapT = THREE.RepeatWrapping; return t; };
EVENT_FX.timestop = (V, ctx, fx) => {
  voice(ctx, { ...fx, heroId: 'kachi-mage' });
  const p = pt(ctx, fx.x, fx.z), r = fx.r || 4.5, dur = fx.dur || 3;
  domeGeo ??= new THREE.SphereGeometry(1, 40, 20, 0, Math.PI * 2, 0, Math.PI / 2);
  const mat = new THREE.ShaderMaterial({ vertexShader: DOME_VS, fragmentShader: DOME_FS, transparent: true, depthWrite: false, side: THREE.DoubleSide,
    uniforms: { uMap: { value: DOME_TEX() }, uA: { value: 0 }, uT: { value: 0 }, uG: { value: 1 } } });
  const dome = new THREE.Mesh(domeGeo, mat); dome.renderOrder = 14; dome.position.set(p.x, p.y, p.z);
  V.custom(dome, { life: dur, place: (f) => { const t = f.t, grow = Math.min(1, t / 0.25); dome.scale.set(r * grow, r * 0.8 * grow, r * grow);
    mat.uniforms.uA.value = Math.min(1, t / 0.2) * Math.min(1, (dur - t) / 0.2); mat.uniforms.uT.value = t; mat.uniforms.uG.value = t < 0.4 || dur - t < 0.4 ? 1.5 : 0.35; } });
  // ticking clock-rune ring: rotates in 12 discrete ticks (one per 0.25 s), plus a counter-ring
  tickRing ??= new THREE.RingGeometry(0.82, 1, 64);
  const rm = new THREE.MeshBasicMaterial({ map: getTex('runeOuter'), color: PAL.ice, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, side: THREE.DoubleSide });
  const ring = new THREE.Mesh(new THREE.PlaneGeometry(2, 2), rm); ring.rotation.x = -Math.PI / 2; ring.position.set(p.x, p.y + 0.06, p.z); ring.scale.setScalar(r * 1.05);
  V.custom(ring, { life: dur, place: (f) => { ring.rotation.z = -Math.floor(f.t / 0.25) * (Math.PI / 6); rm.opacity = Math.min(1, f.t / 0.15) * (0.8 + 0.2 * ((f.t % 0.25) < 0.05 ? 1 : 0)); } });
  V.decal(p, { tex: 'runeMiddle', size: [r * 1.2, r * 1.2], life: dur, color: PAL.cyan, spin: -0.15, alpha: 0.6, fadeIn: 0.15 });
  L.flash(V, { ...p, y: p.y + 2 }, PAL.ice, r * 1.6, 0.25); L.shock(V, p, PAL.white, r, 0.35, 'ripple');
  V.burst({ ...p, y: p.y + 1.5 }, { tex: 'glyph', n: 18, radius: r * 0.8, life: [dur * 0.8, dur], size: [0.5, 0.45], speed: 0.05, up: 0, color: PAL.ice, upright: true, rotSpeed: 0 }); // frozen motes hanging in the air
};
EVENT_FX['ts-bank'] = (V, ctx, fx) => { // banked hit: a hairline crack spark, no number
  const b = pt(ctx, fx.x, fx.z, 1.3); V.burst(b, { tex: 'star4', n: 1, life: 0.3, size: [0.9, 0.5], color: PAL.ice, fadeIn: 0.01, fadeOut: 0.3, rotSpeed: 0 });
};
EVENT_FX['timestop-end'] = (V, ctx, fx) => { // time resumes: shatter + all banked damage lands at once
  const p = pt(ctx, fx.x, fx.z), r = fx.r || 4.5;
  L.flash(V, { ...p, y: p.y + 2 }, PAL.white, r * 2, 0.3); L.shock(V, p, PAL.cyan, r * 1.4, 0.55); L.shock(V, p, PAL.white, r, 0.4, 'ripple');
  V.burst({ ...p, y: p.y + 2 }, { tex: 'shard', n: 34, radius: r * 0.6, life: [0.6, 1], size: [0.6, 0.2], speed: [5, 10], up: 0.4, acc: [0, -12, 0], color: PAL.ice, rotSpeed: 5 });
};

// ---------- Form swap (generic dual-form heroes) ----------
EVENT_FX['form-swap'] = (V, ctx, fx) => { voice(ctx, fx);
  const p = follow(ctx, fx.id, 'chest', pt(ctx, fx.x, fx.z, 1.3))() || pt(ctx, fx.x, fx.z, 1.3);
  V.burst({ ...p }, { tex: 'flame', n: 10, radius: 0.6, life: [0.25, 0.35], size: [0.9, 0.3], speed: 3, up: 0.5, color: PAL.crimson, upright: true, fps: 24 });
  V.burst({ ...p }, { tex: 'star4', n: 12, radius: 0.7, life: [0.25, 0.4], size: [0.4, 0.1], speed: 4, color: PAL.white });
  L.puff(V, p, PAL.smoke, 4, 1.2); };
EVENT_FX['form-empowered'] = (V, ctx, fx) => { const b = pt(ctx, fx.x, fx.z, 1.3); L.star(V, b, PAL.crimson, 2.2); L.sparks(V, b, PAL.white, 10, 6); };

// Quality.prewarm: a dome mesh so the time-stop shader compiles at load, not on the first cast.
export function timeDomePrewarm() { domeGeo ??= new THREE.SphereGeometry(1, 40, 20, 0, Math.PI * 2, 0, Math.PI / 2);
  return new THREE.Mesh(domeGeo, new THREE.ShaderMaterial({ vertexShader: DOME_VS, fragmentShader: DOME_FS, transparent: true, depthWrite: false, side: THREE.DoubleSide, uniforms: { uMap: { value: DOME_TEX() }, uA: { value: 1 }, uT: { value: 0 }, uG: { value: 1 } } })); }
export const ANDROID_FX = true;
export { HEROES };
