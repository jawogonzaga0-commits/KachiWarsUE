// Status auras: looping visuals while a unit has a status (server snapshot u.sts). Fade in 0.2s / out 0.3s,
// max 3 visible per unit by priority. Mapping documented in docs/VFX-MAP.md "Status auras".
import * as THREE from 'three';
import { PAL, HERO_TINT, follow, glyphOf } from './recipes.js';
import { RUNE_POOL } from '@kachi/shared/src/runes.js';
import { getTex } from './system.js';
import { TEX } from './system.js';
import { assemble } from '../parts.js';
import { assetUrl } from '../../asset-url.js';
TEX.astraWardVision = { url: assetUrl('fx/astra/ward-vision.webp') }; TEX.astraWardEye = { url: assetUrl('fx/astra/ward-eye.webp') };
const RC = (t) => new THREE.Color(RUNE_POOL[t].color).getHex(); // rune buff colours (shared/src/runes.js)

export const PRIORITY = ['frozen', 'recall', 'stun', 'knockup', 'root', 'silence', 'immune', 'ccImmune', 'runeIllusion', 'runeInvis', 'runeShield', 'runeDouble', 'runeOverclock', 'runeHaste', 'runeArcane', 'runeRegen', 'invis', 'awaken', 'shield', 'reflect', 'spellShield', 'counter', 'slow', 'blind', 'armorBreak', 'armorShred', 'dmgAmp', 'banner', 'dmgUp', 'lsBurst', 'atkSpd', 'speed', 'haste', 'crit', 'evasion', 'hot', 'auraDmg', 'auraArmor', 'auraRegen', 'exhaust'];
const FOREVER = 1e9;
const orbit = (get, r, speed, V, phase = 0, dy = 0) => { const o = { x: 0, y: 0, z: 0 }; return () => { const p = get(); if (!p) return null; const a = V.time * speed + phase; o.x = p.x + Math.cos(a) * r; o.y = p.y + dy; o.z = p.z + Math.sin(a) * r; return o; }; };

const HEX = () => { const t = getTex('hexShield'); t.wrapS = t.wrapT = THREE.RepeatWrapping; return t; };
const BUBBLE_VS = `varying vec3 vN; varying vec3 vV; varying vec2 vU; void main(){ vU = uv; vec4 mv = modelViewMatrix * vec4(position,1.); vN = normalize(normalMatrix*normal); vV = normalize(-mv.xyz); gl_Position = projectionMatrix*mv; }`;
// Astra firewall hex-mesh texture (fx/astra/hex-shield) wrapped round the sphere, drifting slowly
const BUBBLE_FS = `uniform vec3 uC; uniform float uA; uniform float uT; uniform sampler2D uMap; varying vec3 vN; varying vec3 vV; varying vec2 vU;
void main(){ float f = pow(1. - abs(dot(vN, vV)), 2.2); vec4 h = texture2D(uMap, fract(vU * vec2(4., 2.) + vec2(uT * 0.03, 0.))); float hex = h.a * max(h.r, max(h.g, h.b)) * 1.6;
  gl_FragColor = vec4(uC, (f * 0.85 + hex * 0.18 + 0.04) * uA); }`;

const AURAS = {
  frozen: (V, ctx, id, alive) => { const c = follow(ctx, id, 'hips'), f = follow(ctx, id, 'feet');
    V.decal(f, { tex: 'frost', size: [2.6, 2.6], life: FOREVER, color: PAL.ice, alpha: 0.9, fadeIn: 0.1, alive });
    V.emit(c, { tex: 'glyph', rate: 5, duration: FOREVER, radius: 0.8, height: 1.6, life: [0.8, 1.2], size: [0.4, 0.35], speed: 0.02, color: PAL.ice, upright: true, alpha: 0.8, alive }); },
  exhaust: (V, ctx, id, alive) => V.emit(follow(ctx, id, 'chest'), { tex: 'smoke', additive: false, rate: 5, duration: FOREVER, radius: 0.3, life: [0.6, 0.9], size: [0.4, 0.9], speed: 0.8, up: 1, color: PAL.smoke, alpha: 0.4, alive }),
  stun: (V, ctx, id, alive) => { const h = follow(ctx, id, 'head');
    for (let i = 0; i < 3; i++) V.emit(orbit(h, 0.55, 5, V, i * 2.09, 0.45), { tex: 'star4', rate: 40, duration: FOREVER, life: 0.35, size: [1.3, 0.3], color: i ? PAL.white : PAL.cyan, alive, rotSpeed: 0 }); },
  slow: (V, ctx, id, alive) => { const f = follow(ctx, id, 'feet');
    V.decal(f, { tex: 'frost', size: [2.4, 2.4], life: FOREVER, color: PAL.ice, alpha: 0.8, fadeIn: 0.2, spin: 0.15, alive });
    V.emit(f, { tex: 'shard', rate: 6, duration: FOREVER, radius: 0.7, height: 1.8, life: [0.6, 0.9], size: [0.35, 0.15], speed: 0.4, up: 0.5, acc: [0, -2, 0], color: PAL.ice, alive }); },
  shield: (V, ctx, id, alive, tint) => { const c = follow(ctx, id, 'hips');
    const m = new THREE.Mesh(new THREE.SphereGeometry(1.35, 24, 16), new THREE.ShaderMaterial({ vertexShader: BUBBLE_VS, fragmentShader: BUBBLE_FS, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, uniforms: { uMap: { value: HEX() }, uC: { value: new THREE.Color(PAL.cyan) }, uA: { value: 0 }, uT: { value: 0 } } }));
    m.renderOrder = 13;
    V.custom(m, { life: FOREVER, alive, fadeIn: 0.2, place: (fx, env) => { const p = c(); if (p) m.position.set(p.x, p.y + 0.2, p.z); m.material.uniforms.uA.value = env * (0.85 + 0.15 * Math.sin(fx.t * 4)); m.material.uniforms.uT.value = fx.t; m.scale.setScalar(1 + 0.02 * Math.sin(fx.t * 3)); } }); },
  counter: (V, ctx, id, alive, tint) => { const c = follow(ctx, id, 'hips'), f = follow(ctx, id, 'feet');
    for (let i = 0; i < 3; i++) V.emit(orbit(c, 1.1, 7, V, i * 2.09, 0.2), { tex: 'burst', rate: 50, duration: FOREVER, life: 0.18, size: [0.7, 0.15], color: i ? PAL.white : tint, alive, rotSpeed: 6 });
    V.decal(f, { tex: 'runeMiddle', size: [2.6, 2.6], life: FOREVER, color: PAL.white, spin: 2, alpha: 0.8, fadeIn: 0.2, alive }); },
  awaken: (V, ctx, id, alive, tint, tint2, heroId) => { const f = follow(ctx, id, 'feet');
    V.decal(f, { tex: glyphOf(heroId), size: [3.4, 3.4], life: FOREVER, color: PAL.white, spin: 0.4, alpha: 0.7, fadeIn: 0.2, alive });
    // soft low energy glow + short licks of flame hugging the ground (long tall flames read as tentacles)
    V.decal(f, { tex: 'halo', size: [2.4, 2.4], life: FOREVER, color: tint2, alpha: 0.45, fadeIn: 0.2, alive });
    V.emit(f, { tex: 'flame', rate: 40, duration: FOREVER, radius: 0.55, shape: 'ring', life: [0.25, 0.4], size: [0.55, 0.2], speed: 0.6, up: 1, color: tint2, upright: true, fps: 24, alpha: 0.8, alive });
    V.emit(f, { tex: 'ember', rate: 14, duration: FOREVER, radius: 0.6, shape: 'ring', life: [0.6, 1.0], size: [0.18, 0.04], speed: 1.2, up: 1, color: PAL.white, alpha: 0.9, alive });
    V.emit(follow(ctx, id, 'head'), { tex: 'flame', rate: 8, duration: FOREVER, radius: 0.25, life: [0.4, 0.6], size: [0.6, 0.15], speed: 0.8, up: 1, color: tint2, upright: true, fps: 24, alpha: 0.6, alive });
    V.emit(follow(ctx, id, 'hand'), { tex: 'ember', rate: 12, duration: FOREVER, life: 0.3, size: [0.45, 0.05], speed: 0.6, color: tint2, alive });
    // Android grand layer: floating hex shards orbiting the core + white-cyan energy motes (owner libraries: ice_shard, glyph)
    for (let i = 0; i < 3; i++) V.emit(orbit(follow(ctx, id, 'chest'), 1.1, 1.6, V, i * 2.09, 0.2), { tex: 'shard', rate: 10, duration: FOREVER, life: 0.35, size: [0.35, 0.15], color: i ? PAL.ice : tint, alive, rotSpeed: 2 });
    V.emit(f, { tex: 'glyph', rate: 4, duration: FOREVER, radius: 1.3, shape: 'ring', life: [0.9, 1.3], size: [0.35, 0.2], speed: 1, up: 1, color: PAL.cyan, upright: true, alpha: 0.8, alive }); },
  banner: (V, ctx, id, alive) => { const f = follow(ctx, id, 'feet');
    V.decal(f, { tex: 'ring', size: [2.6, 2.6], life: FOREVER, color: PAL.white, pulse: 1, alpha: 0.8, fadeIn: 0.2, alive });
    V.emit(f, { tex: 'wisp', rate: 9, duration: FOREVER, radius: 0.6, life: [1, 1.4], size: [1.1, 1.5], speed: 1.4, up: 1, color: PAL.crimson, alpha: 0.9, upright: true, alive }); },
  dmgUp: (V, ctx, id, alive) => { const f = follow(ctx, id, 'feet');
    V.emit(f, { tex: 'ember', rate: 24, duration: FOREVER, radius: 0.6, life: [0.7, 1], size: [0.8, 0.1], speed: 1.8, up: 1, color: PAL.crimson, alive });
    V.emit(follow(ctx, id, 'hand'), { tex: 'burst', rate: 14, duration: FOREVER, life: 0.2, size: [0.8, 0.3], color: PAL.red, alive }); },
  auraDmg: (V, ctx, id, alive) => V.decal(follow(ctx, id, 'feet'), { tex: 'ring', size: [2, 2], life: FOREVER, color: PAL.red, alpha: 0.35, pulse: 0.5, fadeIn: 0.2, alive }),
  auraArmor: (V, ctx, id, alive) => V.decal(follow(ctx, id, 'feet'), { tex: 'runeMiddle', size: [2.1, 2.1], life: FOREVER, color: 0xc8d6ff, alpha: 0.4, spin: 0.3, fadeIn: 0.2, alive }),
  auraRegen: (V, ctx, id, alive) => { const f = follow(ctx, id, 'feet');
    V.decal(f, { tex: 'ring', size: [1.9, 1.9], life: FOREVER, color: PAL.cyan, alpha: 0.7, pulse: 0.5, fadeIn: 0.2, alive });
    V.emit(f, { tex: 'star4', rate: 6, duration: FOREVER, radius: 0.6, life: [0.9, 1.2], size: [0.6, 0.15], speed: 1, up: 1, color: PAL.white, rotSpeed: 0, alive }); },
};

const bubble = (V, get, color, radius, alive, strength = 1, dy = 0.2) => {
  const m = new THREE.Mesh(new THREE.SphereGeometry(radius, 24, 16), new THREE.ShaderMaterial({ vertexShader: BUBBLE_VS, fragmentShader: BUBBLE_FS, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, uniforms: { uMap: { value: HEX() }, uC: { value: new THREE.Color(color) }, uA: { value: 0 }, uT: { value: 0 } } }));
  m.renderOrder = 13;
  return V.custom(m, { life: FOREVER, alive, fadeIn: 0.2, place: (fx, env) => { const p = get(); if (p) m.position.set(p.x, p.y + dy, p.z); m.material.uniforms.uA.value = env * strength * (0.85 + 0.15 * Math.sin(fx.t * 4)); m.material.uniforms.uT.value = fx.t; } });
};
const overhead = (V, ctx, id, tex, color, alive, size = 0.9, spin = 0) => { const h = follow(ctx, id, 'head'); const o = { x: 0, y: 0, z: 0 };
  V.emit(() => { const p = h(); if (!p) return null; o.x = p.x; o.y = p.y + 0.9; o.z = p.z; return o; }, { tex, rate: 24, duration: FOREVER, life: 0.25, size: [size * 1.8, size * 1.8], color, alive, rotSpeed: spin, fadeIn: 0.3, fadeOut: 0.3, alpha: 1 }); };
Object.assign(AURAS, {
  atkSpd: (V, ctx, id, alive) => { for (const b of ['hand', 'lhand']) V.emit(follow(ctx, id, b), { tex: 'streak', rate: 18, duration: FOREVER, radius: 0.25, life: 0.25, size: [1.8, 0.6], speed: 2.5, up: 0.2, color: PAL.cyan, alive, rotSpeed: 0 }); },
  speed: (V, ctx, id, alive) => V.emit(follow(ctx, id, 'feet'), { tex: 'streak', rate: 30, duration: FOREVER, radius: 0.5, y: 0.2, life: 0.35, size: [2.2, 0.6], speed: 0.2, color: PAL.cyan, alpha: 1, alive, rotSpeed: 0 }),
  hot: (V, ctx, id, alive) => V.emit(follow(ctx, id, 'feet'), { tex: 'star4', rate: 14, duration: FOREVER, radius: 0.7, height: 1, life: [0.8, 1.1], size: [1.3, 0.35], color: PAL.cyan, speed: 1.1, up: 1, color: PAL.ice, rotSpeed: 0, alive }),
  root: (V, ctx, id, alive) => { const f = follow(ctx, id, 'feet');
    V.decal(f, { tex: 'frost', size: [1.8, 1.8], life: FOREVER, color: 0xa9c4e0, alpha: 0.9, fadeIn: 0.2, alive });
    V.decal(f, { tex: 'runeMiddle', size: [1.4, 1.4], life: FOREVER, color: PAL.cyan, alpha: 0.8, spin: 0.6, y: 0.08, alive });
    for (let i = 0; i < 3; i++) V.emit(orbit(f, 0.45, 1.2, V, i * 2.09, 0.35), { tex: 'shard', rate: 14, duration: FOREVER, life: 0.4, size: [0.6, 0.5], color: 0xa9c4e0, alpha: 0.8, alive, rotSpeed: 0 }); },
  immune: (V, ctx, id, alive) => { bubble(V, follow(ctx, id, 'hips'), PAL.white, 1.45, alive, 1.4); V.emit(follow(ctx, id, 'feet'), { tex: 'shaft', rate: 6, duration: FOREVER, radius: 0.9, shape: 'ring', life: 0.6, size: [1.4, 1.4], speed: 1.5, up: 1, color: PAL.cyan, rotSpeed: 0, rot: 1.57, alive }); },
  invis: (V, ctx, id, alive) => { bubble(V, follow(ctx, id, 'hips'), PAL.violet, 1.15, alive, 0.6); V.emit(follow(ctx, id, 'chest'), { tex: 'wisp', rate: 5, duration: FOREVER, radius: 0.5, life: [0.7, 1], size: [0.6, 0.9], speed: 0.6, up: 1, color: PAL.violet, alpha: 0.5, upright: true, alive }); },
  recall: (V, ctx, id, alive) => { const f = follow(ctx, id, 'feet'), ch = 3;
    V.decal(f, { tex: 'runeOuter', size: [2.6, 2.6], life: FOREVER, color: PAL.cyan, spin: 0.8, alpha: 0.8, fadeIn: 0.2, alive });
    V.decal(f, { tex: 'ring', size: [0.3, 2.6], life: ch, color: PAL.white, alpha: 0.9, alive }); // progress ring: grows to the outer rune over the 3s channel
    const col = { x: 0, y: 0, z: 0 }, top = { x: 0, y: 0, z: 0 };
    V.beam(() => { const p = f(); if (!p) return null; col.x = p.x; col.y = p.y; col.z = p.z; return col; }, () => { const p = f(); if (!p) return null; top.x = p.x; top.y = p.y + 6; top.z = p.z; return top; }, { tex: 'shaft', width: 1.6, life: FOREVER, color: PAL.cyan, alpha: 0.7, fadeIn: 0.2, alive });
    V.emit(f, { tex: 'glyph', rate: 8, duration: FOREVER, radius: 1.1, shape: 'ring', life: [0.8, 1.1], size: [0.45, 0.3], speed: 2, up: 1, color: PAL.cyan, upright: true, alive }); },
  spellShield: (V, ctx, id, alive) => V.emit(orbit(follow(ctx, id, 'chest'), 0.8, 2.2, V, 0, 0.2), { tex: 'emLight', rate: 30, duration: FOREVER, life: 0.2, size: [1.1, 1.1], color: PAL.cyan, rotSpeed: 0, alive }),
  reflect: (V, ctx, id, alive) => { bubble(V, follow(ctx, id, 'hips'), 0xc8d6ff, 1.3, alive, 1.1); V.emit(follow(ctx, id, 'hips'), { tex: 'burst', rate: 6, duration: FOREVER, radius: 1.2, shape: 'ring', height: 1, life: 0.18, size: [0.6, 0.1], color: PAL.white, alive }); },
  armorBreak: () => {}, // motif glyph (MOTIF) replaces the old generic overhead
  armorShred: () => {}, // motif glyph (MOTIF) replaces the old generic overhead
  dmgAmp: () => {}, // motif glyph (MOTIF) replaces the old generic overhead
  silence: () => {}, // motif glyph (MOTIF) replaces the old generic overhead
  blind: (V, ctx, id, alive) => overhead(V, ctx, id, 'eclipse', PAL.violet, alive, 0.9),
  knockup: (V, ctx, id, alive) => V.emit(follow(ctx, id, 'feet'), { tex: 'spiral', rate: 10, duration: FOREVER, life: 0.3, size: [1.5, 2.2], color: PAL.white, alpha: 0.6, alive }),
  ccImmune: (V, ctx, id, alive) => AURAS.immune(V, ctx, id, alive),
  lsBurst: (V, ctx, id, alive) => { const c = follow(ctx, id, 'chest'), o = { x: 0, y: 0, z: 0 };
    V.emit(() => { const p = c(); if (!p) return null; const a = Math.random() * 6.28; o.x = p.x + Math.cos(a) * 1.6; o.y = p.y; o.z = p.z + Math.sin(a) * 1.6; return o; }, { tex: 'ember', rate: 55, duration: FOREVER, life: 0.35, size: [0.9, 0.15], color: PAL.crimson, alive, vel: { x: 0, y: 0, z: 0 } });
    V.decal(follow(ctx, id, 'feet'), { tex: 'whirl', size: [2, 2], life: FOREVER, color: PAL.crimson, spin: -2, alpha: 0.9, fadeIn: 0.2, alive }); },
  crit: (V, ctx, id, alive) => V.emit(follow(ctx, id, 'hand'), { tex: 'star4', rate: 10, duration: FOREVER, life: 0.25, size: [0.9, 0.1], color: PAL.crimson, alive }),
  evasion: (V, ctx, id, alive) => V.emit(follow(ctx, id, 'chest'), { tex: 'feather', rate: 4, duration: FOREVER, radius: 0.7, life: [0.8, 1.1], size: [0.5, 0.3], speed: 0.6, up: 0.3, color: PAL.white, alive }),
});
AURAS.haste = AURAS.speed;
// 3f8 status motifs: one distinct white-mask glyph per status (Astra st_*.webp), floating over the head (bob) or stamped
// under the feet, layered on top of the aura above so each status reads at a glance (no generic circle).
const bobHead = (ctx, id, V, dy = 1.0) => { const h = follow(ctx, id, 'head'), o = { x: 0, y: 0, z: 0 }; return () => { const p = h(); if (!p) return null; o.x = p.x; o.y = p.y + dy + 0.08 * Math.sin(V.time * 4); o.z = p.z; return o; }; };
const icon = (tex, color, size = 1.1, spin = 0) => (V, ctx, id, alive) => V.emit(bobHead(ctx, id, V), { tex, local: true, rate: 22, duration: FOREVER, life: 0.2, size: [size, size], color, alive, rotSpeed: spin, alpha: 1 });
const floor = (tex, color, size = 2.2, spin = 0.5) => (V, ctx, id, alive) => V.decal(follow(ctx, id, 'feet'), { tex, size: [size, size], life: FOREVER, color, spin, alpha: 0.85, fadeIn: 0.15, y: 0.09, alive });
const both = (...fs) => (...a) => fs.forEach((f) => f(...a));
export const MOTIF = {
  stun: icon('stStun', PAL.white, 1.2, 4), frozen: icon('stSlow', PAL.ice, 1.1), slow: floor('stSlow', PAL.ice, 2.0, 0.4),
  root: both(floor('vineCracks', PAL.cyan, 2.4, 0), icon('stRoot', PAL.cyan, 1.0)), silence: icon('stSilence', PAL.violet, 1.1),
  armorBreak: icon('stArmor', PAL.red, 1.1), armorShred: icon('stArmor', PAL.crimson, 1.0), dmgAmp: icon('stDmg', PAL.red, 1.1), dmgUp: icon('stDmg', PAL.crimson, 1.0),
  shield: floor('stShield', PAL.cyan, 2.0, 0.3), immune: floor('stShield', PAL.white, 2.4, 0.6), spellShield: floor('stShield', PAL.cyan, 1.8, -0.4),
  speed: floor('stHaste', PAL.cyan, 1.8, 2), haste: floor('stHaste', PAL.cyan, 1.8, 2), hot: floor('stHeal', PAL.ice, 1.8, 0.4), auraRegen: floor('stHeal', PAL.cyan, 1.6, 0.2),
  invis: floor('stInvis', PAL.violet, 1.8, 0.3), blind: icon('stInvis', PAL.violet, 1.0), lsBurst: icon('stHeal', PAL.crimson, 1.0), atkSpd: icon('stDmg', PAL.cyan, 0.9),
};
// Rune buffs (3f6): each its own colour + motif.
Object.assign(AURAS, {
  runeHaste: (V, ctx, id, alive) => { const f = follow(ctx, id, 'feet');
    V.emit(f, { tex: 'streak', rate: 36, duration: FOREVER, radius: 0.5, y: 0.2, life: 0.3, size: [2.4, 0.5], speed: 0.2, color: RC('haste'), alpha: 1, alive, rotSpeed: 0 });
    V.decal(f, { tex: 'whirl', size: [1.8, 1.8], life: FOREVER, color: RC('haste'), spin: 4, alpha: 0.6, fadeIn: 0.2, alive }); },
  runeOverclock: (V, ctx, id, alive) => { for (const b of ['hand', 'lhand']) V.emit(follow(ctx, id, b), { tex: 'ember', rate: 22, duration: FOREVER, radius: 0.2, life: 0.3, size: [0.7, 0.1], speed: 2, up: 0.4, color: RC('overclock'), alive });
    V.decal(follow(ctx, id, 'feet'), { tex: 'runeOuter', size: [2.2, 2.2], life: FOREVER, color: RC('overclock'), spin: 2.5, alpha: 0.6, fadeIn: 0.2, alive }); },
  runeDouble: (V, ctx, id, alive) => { overhead(V, ctx, id, 'star4', RC('double'), alive, 0.8, 1.5);
    for (let i = 0; i < 2; i++) V.emit(orbit(follow(ctx, id, 'chest'), 0.9, 3, V, i * 3.14, 0.1), { tex: 'burst', rate: 30, duration: FOREVER, life: 0.2, size: [0.6, 0.1], color: RC('double'), alive }); },
  runeRegen: (V, ctx, id, alive) => { const f = follow(ctx, id, 'feet');
    V.decal(f, { tex: 'ring', size: [2.2, 2.2], life: FOREVER, color: RC('regen'), alpha: 0.7, pulse: 1, fadeIn: 0.2, alive });
    V.emit(f, { tex: 'star4', rate: 18, duration: FOREVER, radius: 0.8, height: 1.2, life: [0.8, 1.1], size: [0.9, 0.2], speed: 1.4, up: 1, color: RC('regen'), rotSpeed: 0, alive }); },
  runeInvis: (V, ctx, id, alive) => { bubble(V, follow(ctx, id, 'hips'), RC('invis'), 1.15, alive, 0.5);
    V.emit(follow(ctx, id, 'chest'), { tex: 'glyph', rate: 6, duration: FOREVER, radius: 0.6, life: [0.7, 1], size: [0.35, 0.2], speed: 0.6, up: 1, color: RC('invis'), alpha: 0.6, upright: true, alive }); },
  runeIllusion: (V, ctx, id, alive) => { bubble(V, follow(ctx, id, 'hips'), RC('illusion'), 1.2, alive, 0.45);
    V.emit(follow(ctx, id, 'feet'), { tex: 'shard', rate: 8, duration: FOREVER, radius: 0.7, shape: 'ring', life: [0.5, 0.8], size: [0.3, 0.1], speed: 1, up: 1, color: RC('illusion'), alpha: 0.7, alive }); },
  runeArcane: (V, ctx, id, alive) => { const f = follow(ctx, id, 'feet');
    V.decal(f, { tex: 'runeMiddle', size: [2.4, 2.4], life: FOREVER, color: RC('arcane'), spin: -1.2, alpha: 0.7, fadeIn: 0.2, alive });
    for (let i = 0; i < 3; i++) V.emit(orbit(follow(ctx, id, 'head'), 0.6, 2, V, i * 2.09, 0.3), { tex: 'glyph', rate: 14, duration: FOREVER, life: 0.3, size: [0.35, 0.2], color: RC('arcane'), upright: true, alive }); },
  runeShield: (V, ctx, id, alive) => { bubble(V, follow(ctx, id, 'hips'), RC('shield'), 1.4, alive, 1.1);
    V.decal(follow(ctx, id, 'feet'), { tex: 'runeOuter', size: [2.6, 2.6], life: FOREVER, color: RC('shield'), spin: 0.5, alpha: 0.6, fadeIn: 0.2, alive }); },
});

// texture keys whose particle batch (THREE.Points + material) is built when the VFX system starts, so the first cast or
// status that uses them never builds one mid-match (newheroes.js fills this with its Astra keys).
export const BATCH_WARM = [];
export class StatusAuras {
  constructor(V, ctx) { this.V = V; this.ctx = ctx; this.on = new Map(); for (const k of BATCH_WARM) V.batch?.(k); } // id -> Map(status -> {active})
  sync(units, wards, myTeam) {
    this.syncWards(wards, myTeam);
    const seen = new Set();
    for (const u of units || []) {
      seen.add(u.id);
      // invisible enemies: hidden unless inside one of my Ward Cam circles; own team sees the shimmer aura
      const v = this.ctx.units?.views.get(u.id);
      if (v) { const hid = myTeam != null && u.team !== myTeam && u.sts?.includes('invis') && !(wards || []).some((w) => w.team === myTeam && Math.hypot(u.x - w.x, u.z - w.z) <= w.r);
        if (hid !== !!v.vfxHidden) { v.vfxHidden = hid; v.root.visible = !hid; } if (hid) { const cur = this.on.get(u.id); if (cur) { for (const h of cur.values()) h.active = false; this.on.delete(u.id); } continue; } }
      const want = PRIORITY.filter((s) => u.sts?.includes(s)).slice(0, 3);
      let cur = this.on.get(u.id);
      if (!cur) { if (!want.length) continue; cur = new Map(); this.on.set(u.id, cur); }
      for (const [s, h] of cur) if (!want.includes(s)) { h.active = false; cur.delete(s); }
      for (const s of want) if (!cur.has(s) && (AURAS[s] || MOTIF[s])) {
        const h = { active: true }, alive = () => h.active && !!this.ctx.units?.views.get(u.id);
        const [t1, t2] = HERO_TINT[u.heroId] ?? [PAL.crimson, PAL.white];
        AURAS[s]?.(this.V, this.ctx, u.id, alive, t1, t2, u.heroId); if (MOTIF[s]) MOTIF[s](this.V, this.ctx, u.id, alive); cur.set(s, h);
      }
    }
    for (const [id, cur] of this.on) if (!seen.has(id)) { for (const h of cur.values()) h.active = false; this.on.delete(id); }
  }
  // Ward Cam vision circles (own team only): ring + slow rune + eye emblem, fade out when the ward expires
  syncWards(wards, myTeam) {
    this.wards ??= new Map(); const seen = new Set();
    for (const w of wards || []) {
      if (myTeam != null && w.team !== myTeam) continue;
      const k = `${Math.round(w.x * 10)}:${Math.round(w.z * 10)}`; seen.add(k);
      if (this.wards.has(k)) continue;
      const h = { active: true }, alive = () => h.active, p = { x: w.x, y: 0, z: w.z };
      // Astra ward art (fx/astra): scanning vision ring + lens-eye emblem; 3D Ward Cam (render/parts.js ward-cam: stake + floating camera eye)
      this.V.decal(p, { tex: 'astraWardVision', size: [w.r * 2, w.r * 2], life: FOREVER, color: PAL.cyan, alpha: 0.45, pulse: 0.25, fadeIn: 0.4, alive });
      this.V.decal(p, { tex: 'astraWardEye', size: [1.4, 1.4], life: FOREVER, color: PAL.cyan, alpha: 0.8, alive });
      h.cam = assemble('ward-cam', {}); h.cam.position.set(w.x, 0, w.z); this.V.scene.add(h.cam);
      this.wards.set(k, h);
    }
    for (const [k, h] of this.wards) if (!seen.has(k)) { h.active = false; h.cam?.removeFromParent(); this.wards.delete(k); }
    for (const h of this.wards.values()) h.cam?.tick(1 / 60);
  }
}

// Quality.prewarm: one hex-shield bubble so its shader compiles at load, not on the first shield.
export function bubblePrewarm() { return new THREE.Mesh(new THREE.SphereGeometry(1, 8, 6), new THREE.ShaderMaterial({ vertexShader: BUBBLE_VS, fragmentShader: BUBBLE_FS, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, uniforms: { uMap: { value: HEX() }, uC: { value: new THREE.Color(PAL.cyan) }, uA: { value: 1 }, uT: { value: 0 } } })); }
