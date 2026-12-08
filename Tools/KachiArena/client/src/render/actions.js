import * as THREE from 'three';
import { HEROES } from '@kachi/shared/src/heroes.js';
import { boneOf, glowTint } from './vfx/recipes.js';
import { Grand, tierOf } from './vfx/grand.js';
import { attachShuriken, stepShuriken, shurikenHit, boostProj, stepBoost, boostStreak, boostBlink } from './vfx/shuriken.js';
import { clipHitFrac } from './units.js';
import { fallingRack } from './vfx/drone.js';
import { assemble } from './parts.js';
import { getTex } from './vfx/system.js';
import { astraTex } from './astrafx.js';
import { assetUrl } from '../asset-url.js';
import * as SkeletonUtils from 'three/examples/jsm/utils/SkeletonUtils.js';

// Skill action sequencer (docs/SKILL-ACTIONS.md). Driven by the server 'windup' fx (heroId, slot, x/z, tx/tz,
// ms = impact delay, cast = lock time). Plays the clip + procedural motion on the caster, wind-up VFX, then at
// impact: VFX, camera shake, hit-stop and a pooled ENVIRONMENT effect (decal / crater / debris) that fades in 6-10 s.
// The VFX agent can override any named effect with registerVfx(name, (ctx, at, opts) => {...}).

const vfxLib = new Map();
export function registerVfx(name, fn) { vfxLib.set(name, fn); }

// motion: procedural layer on the model (leap | spin | lean | dash | recoil | crouch | float | throw | stomp)
// decal: crack | scorch | slash | burn | glyph | paste | petals | smoke  (life s)
const R = (o) => o;
export const RECIPES = {
  'kachi-feudal': {
    Q: R({ clip: 'attack', speed: 1.6, motion: 'dash', vfx: ['afterimage', 'slash-line'], color: 0xff3d45, shake: 0.15, stop: 40, decal: { type: 'slash', life: 6, line: true, w: 1.4 } }),
    W: R({ clip: 'idle', motion: 'crouch', vfx: ['guard-ring'], color: 0xffffff, shake: 0, stop: 0 }),
    E: R({ clip: 'attack', speed: 1.2, motion: 'throw', vfx: ['ribbon'], color: 0xd7262e, shake: 0.1, stop: 30 }),
    R: R({ clip: 'attack', speed: 2.2, motion: 'spin', vfx: ['petal-storm', 'spin-arcs', 'afterimage-ring'], color: 0xff5a7a, shake: 0.35, stop: 70, decal: { type: 'slash', r: 6, life: 9 }, decal2: { type: 'petals', r: 6, life: 8 } }),
  },
  'kachi-mage': {
    Q: R({ clip: 'cast', speed: 1.4, motion: 'lean', vfx: ['rune-charge', 'bolt-line'], color: 0x3fd6ff, shake: 0.08, stop: 0 }),
    W: R({ clip: 'cast', speed: 1.2, motion: 'float', vfx: ['shield-pillar'], color: 0x2f5bd6, shake: 0, stop: 0, decal: { type: 'glyph', r: 2, life: 6, at: 'target' } }),
    E: R({ clip: 'idle', motion: 'crouch', vfx: ['crystal-blink'], color: 0x9fe8ff, shake: 0.05, stop: 0, decal: { type: 'glyph', r: 1.5, life: 6 } }),
    R: R({ clip: 'cast', speed: 0.9, motion: 'float', vfx: ['rune-charge', 'lightning-storm'], color: 0x7fe3ff, shake: 0.45, stop: 60, decal: { type: 'scorch', r: 8, life: 10 }, strikes: 7 }),
  },
  'kachi-engineer': {
    Q: R({ clip: 'attack', speed: 1.1, motion: 'crouch', vfx: ['drop-box-small', 'fan-swirl'], color: 0x3fd6ff, shake: 0.12, stop: 0, decal: { type: 'crack', r: 2, life: 7 } }),
    W: R({ clip: 'attack', speed: 1.3, motion: 'throw', vfx: ['goo-splash'], color: 0x8a7f86, shake: 0.06, stop: 0, decal: { type: 'paste', r: 3.5, life: 8 } }),
    E: R({ clip: 'idle', motion: 'lean', vfx: ['shield-pillar'], color: 0x2f5bd6, shake: 0, stop: 0 }),
    R: R({ clip: 'attack', speed: 0.8, motion: 'stomp', vfx: ['rack-drop', 'sparks'], color: 0x3fd6ff, shake: 0.7, stop: 90, decal: { type: 'crack', r: 7, life: 10 }, crater: 4, debris: 0x6b7280 }),
  },
  'kachi-ranger': {
    Q: R({ clip: 'attack', speed: 1.3, motion: 'recoil', vfx: ['muzzle', 'bolt-line'], color: 0x3fd6ff, shake: 0.06, stop: 0 }),
    W: R({ clip: 'attack', speed: 1.5, motion: 'lean', vfx: ['arrow-rain'], color: 0x7fe3ff, shake: 0.15, stop: 0, decal: { type: 'crack', r: 3.5, life: 6 } }),
    E: R({ clip: 'move', motion: 'hop', vfx: ['dust-puff'], color: 0xffffff, shake: 0, stop: 0 }),
    R: R({ clip: 'attack', speed: 0.7, motion: 'recoil', vfx: ['charge-orb', 'lance-beam'], color: 0x9ff3ff, shake: 0.5, stop: 80, decal: { type: 'burn', life: 9, line: true, w: 1.6 } }),
  },
  'kachi-brawler': {
    Q: R({ clip: 'attack', speed: 1.3, motion: 'throw', vfx: ['cable-line'], color: 0xd7262e, shake: 0.12, stop: 50 }),
    W: R({ clip: 'idle', motion: 'crouch', vfx: ['panel-wall'], color: 0xc0c8d8, shake: 0.05, stop: 0 }),
    E: R({ clip: 'attack', speed: 1.0, motion: 'leap', vfx: ['shockwave', 'dust-ring'], color: 0xff7a3d, shake: 0.6, stop: 90, decal: { type: 'crack', r: 4, life: 8 }, crater: 2.6, debris: 0x7a6a5a }),
    R: R({ clip: 'attack', speed: 1.8, motion: 'stomp', vfx: ['volt-aura', 'sparks', 'shockwave'], color: 0xff3d45, shake: 0.45, stop: 50, decal: { type: 'scorch', r: 5, life: 8 }, debris: 0x3fd6ff }),
  },
  'kachi-shadow': {
    Q: R({ clip: 'attack', speed: 1.8, motion: 'dash', vfx: ['afterimage', 'glitch-line'], color: 0x9a5cff, shake: 0.1, stop: 40, decal: { type: 'slash', life: 6, line: true, w: 1.0 } }),
    W: R({ clip: 'idle', motion: 'crouch', vfx: ['smoke-puff'], color: 0x302040, shake: 0, stop: 0, decal: { type: 'smoke', r: 1.6, life: 6 } }),
    E: R({ clip: 'attack', speed: 1.5, motion: 'throw', vfx: ['glitch-line'], color: 0xb07cff, shake: 0.05, stop: 0 }),
    R: R({ clip: 'attack', speed: 1.4, motion: 'spin', vfx: ['blackout', 'smoke-dome', 'glitch-burst'], color: 0x6a2cff, shake: 0.4, stop: 80, decal: { type: 'smoke', r: 4.5, life: 10 }, decal2: { type: 'slash', r: 4.5, life: 8 } }),
  },
};
// Secret Super Ultimates (key F): biggest moments - camera punch, screen flash, map-scale environment marks.
const SUPER = {
  'kachi-feudal':   { clip: 'attack', speed: 2.4, motion: 'spin', vfx: ['petal-storm', 'afterimage-ring', 'spin-arcs', 'flash'], color: 0xff5a7a, shake: 0.9, stop: 120, punch: 9, decal: { type: 'slash', r: 10, life: 10 }, decal2: { type: 'petals', r: 12, life: 10 } },
  'kachi-mage':     { clip: 'cast', speed: 0.8, motion: 'float', vfx: ['rune-charge', 'flash'], color: 0xbfefff, shake: 0.5, stop: 80, punch: 5, decal: { type: 'glyph', r: 4.5, life: 3.2 } }, // Ctrl+Z Freeze: dome + clock ring come from vfx/android-fx.js 'timestop'
  'kachi-engineer': { clip: 'attack', speed: 0.8, motion: 'stomp', vfx: ['rack-drop', 'fortress', 'sparks', 'flash'], color: 0x3fd6ff, shake: 1.0, stop: 120, punch: 8, decal: { type: 'crack', r: 9, life: 10 }, crater: 5, debris: 0x6b7280 },
  'kachi-ranger':   { clip: 'attack', speed: 0.7, motion: 'recoil', vfx: ['charge-orb', 'orbital-beam'], color: 0x9ff3ff, shake: 0.2, stop: 0 }, // strike + scar on 'kachi-ranger:orbital-hit'
  'kachi-brawler':  { clip: 'attack', speed: 1.0, motion: 'leap', vfx: ['volt-aura', 'shockwave', 'sparks', 'flash'], color: 0xff3d45, shake: 1.2, stop: 140, punch: 9, decal: { type: 'crack', r: 8, life: 10 }, crater: 4.5, debris: 0x7a6a5a },
  'kachi-shadow':   { clip: 'attack', speed: 1.6, motion: 'spin', vfx: ['blackout', 'smoke-dome', 'glitch-burst'], color: 0x6a2cff, shake: 0.8, stop: 100, punch: 7, dim: 5, decal: { type: 'smoke', r: 9, life: 10 }, decal2: { type: 'slash', r: 8, life: 9 } },
};
for (const [h, rec] of Object.entries(SUPER)) RECIPES[h].F = rec;
for (const h of Object.keys(RECIPES)) RECIPES[h].R.punch ??= 4; // every R: camera punch, clearly bigger than Q/W/E

// Tripo preset clips per hero/slot (client/public/models/<id>.glb, exported 'stay in place'); first one present wins.
export const PRESET = {
  'kachi-shadow':   { Q: ['dive'], W: ['flip'], E: ['front_kick_02'], R: ['flip'], F: ['flip'] },
  'kachi-brawler':  { Q: ['box_02'], E: ['jump_down'], R: ['front_kick_01'], F: ['jump_down'] },
  'kachi-feudal':   { Q: ['chop'], E: ['pitch_baseball'], R: ['flip'], F: ['flip'] },
  'kachi-mage':     { Q: ['fire'], E: ['dive'], R: ['jump'], F: ['cheer'] },
  'kachi-engineer': { Q: ['dig'], W: ['pitch_baseball'], R: ['chop'], F: ['lift_heavy'] },
  'kachi-ranger':   { Q: ['fire'], E: ['flip'], R: ['fire'], F: ['jump'] },
};
export const CHAIN_PRESET = { 'kachi-brawler': ['box_01', 'box_02', 'front_kick_01'], 'kachi-shadow': ['slash', 'front_kick_02', 'slash', 'dive'], 'kachi-feudal': ['slash', 'chop', 'slash', 'chop'], 'kachi-mage': ['cast_a_spell', 'fire', 'cast_a_spell'], 'kachi-ranger': ['shoot', 'fire', 'shoot', 'fire'] };
// Basic-attack chains: one entry per hit (server fx 'atk' idx). Ranged = travelling projectile from the hand.
export const CHAINS = {
  'kachi-feudal':   [{ m: 'cut-h' }, { m: 'rise' }, { m: 'spin' }, { m: 'iai', fin: 1 }],
  'kachi-brawler':  [{ m: 'jab' }, { m: 'hook' }, { m: 'pound', fin: 1 }],
  'kachi-shadow':   [{ m: 'cut-h' }, { m: 'hook' }, { m: 'cross' }, { m: 'blinkstab', fin: 1 }],
  'kachi-ranger':   [{ m: 'recoil', p: 'arrow' }, { m: 'recoil', p: 'arrow', n: 2 }, { m: 'backstep', p: 'arrow' }, { m: 'recoil', p: 'lance', fin: 1 }],
  'kachi-mage':     [{ m: 'lean', p: 'bolt' }, { m: 'lean', p: 'bolt', n: 3 }, { m: 'float', p: 'rune', fin: 1 }],
  'kachi-engineer': [{ m: 'cut-h', p: 'nail' }, { m: 'lean', p: 'drone' }, { m: 'recoil', p: 'over', fin: 1 }],
};
// Hit/release frame of each attack clip as a fraction of its length (measured from the hand bone's max reach,
// see units.js clipHitFrac). Missing entries are measured at runtime.
const HIT_FRAC = {};
const PROJ = { arrow: [0xdffbff, 0.12, 0x3fd6ff], lance: [0x9ff3ff, 0.28, 0x3fd6ff], bolt: [0x7fe3ff, 0.2, 0x2f5bd6], rune: [0xbfe9ff, 0.4, 0x3fd6ff], nail: [0xdffbff, 0.12, 0x3fd6ff], drone: [0x7fffd0, 0.18, 0x3fd6ff], over: [0xffffff, 0.34, 0x3fd6ff], skill: [0xffffff, 0.3, 0xffffff] };
// Evolved Q/W/E (rank 4, fx.evo): stronger shake, extra beat (flash + shockwave), bigger environment mark.
function evolve(rec) {
  const big = (d) => d && { ...d, r: d.r ? d.r * 1.4 : d.r, w: d.w ? d.w * 1.5 : d.w, life: (d.life || 8) + 2 };
  return { ...rec, shake: (rec.shake || 0.1) * 1.6 + 0.1, stop: (rec.stop || 0) + 40, vfx: [...rec.vfx, 'shockwave', 'sparks'], decal: big(rec.decal) || { type: 'glyph', r: 2.5, life: 7 }, decal2: big(rec.decal2), crater: rec.crater && rec.crater * 1.3 };
}
const AWAKEN = { clip: 'cast', speed: 1, motion: 'float', vfx: ['awaken-pillar', 'shockwave'], shake: 0.35, stop: 60, decal: { type: 'glyph', r: 3, life: 8 } };

// ---------- decal textures (canvas, generated once) ----------
const TEX = {};
const ASTRA_DECALS = new Set(['crack', 'scorch', 'smoke', 'slash', 'burn', 'glyph', 'paste', 'petals']); // Astra RGBA decals (fx/astra/decal-*.webp); canvas below = fallback for unknown types
function tex(type) {
  if (TEX[type]) return TEX[type];
  if (ASTRA_DECALS.has(type)) return (TEX[type] = astraTex('decal-' + type));
  const c = document.createElement('canvas'); c.width = c.height = 256;
  const g = c.getContext('2d'), m = 128, rnd = mulberry(type.length * 97);
  g.lineCap = 'round';
  if (type === 'crack') {
    for (let i = 0; i < 14; i++) {
      let a = (i / 14) * Math.PI * 2 + rnd() * 0.3, x = m, y = m, w = 7;
      g.strokeStyle = 'rgba(20,16,14,0.95)';
      for (let s = 0; s < 7; s++) { const nx = x + Math.cos(a) * 16, ny = y + Math.sin(a) * 16; g.lineWidth = w; g.beginPath(); g.moveTo(x, y); g.lineTo(nx, ny); g.stroke(); x = nx; y = ny; a += (rnd() - 0.5) * 0.9; w *= 0.78; }
    }
    const rg = g.createRadialGradient(m, m, 0, m, m, 44); rg.addColorStop(0, 'rgba(10,8,8,0.9)'); rg.addColorStop(1, 'rgba(10,8,8,0)'); g.fillStyle = rg; g.fillRect(0, 0, 256, 256);
  } else if (type === 'scorch' || type === 'smoke') {
    const rg = g.createRadialGradient(m, m, 0, m, m, m);
    if (type === 'scorch') { rg.addColorStop(0, 'rgba(6,5,5,0.97)'); rg.addColorStop(0.65, 'rgba(18,10,10,0.85)'); rg.addColorStop(0.85, 'rgba(150,22,12,0.5)'); rg.addColorStop(1, 'rgba(0,0,0,0)'); }
    else { rg.addColorStop(0, 'rgba(25,10,45,0.85)'); rg.addColorStop(0.8, 'rgba(60,20,110,0.45)'); rg.addColorStop(1, 'rgba(0,0,0,0)'); }
    g.fillStyle = rg; g.fillRect(0, 0, 256, 256);
    for (let i = 0; i < 40; i++) { g.fillStyle = type === 'scorch' ? (rnd() > 0.85 ? 'rgba(200,30,15,0.55)' : 'rgba(0,0,0,0.4)') : 'rgba(120,60,220,0.25)'; g.beginPath(); g.arc(m + (rnd() - 0.5) * 180, m + (rnd() - 0.5) * 180, 4 + rnd() * 14, 0, 7); g.fill(); }
  } else if (type === 'slash') {
    for (let i = 0; i < 9; i++) {
      const a = rnd() * Math.PI, r = 40 + rnd() * 80;
      g.strokeStyle = 'rgba(30,10,12,0.9)'; g.lineWidth = 6; g.beginPath(); g.arc(m + (rnd() - 0.5) * 60, m + (rnd() - 0.5) * 60, r, a, a + 1 + rnd()); g.stroke();
      g.strokeStyle = 'rgba(255,70,90,0.8)'; g.lineWidth = 2; g.stroke();
    }
  } else if (type === 'burn') { // horizontal strip; stretched along the beam line
    const lg = g.createLinearGradient(0, 0, 0, 256); lg.addColorStop(0, 'rgba(0,0,0,0)'); lg.addColorStop(0.3, 'rgba(30,14,8,0.85)'); lg.addColorStop(0.45, 'rgba(170,25,12,0.95)'); lg.addColorStop(0.5, 'rgba(255,90,50,1)'); lg.addColorStop(0.55, 'rgba(170,25,12,0.95)'); lg.addColorStop(0.7, 'rgba(30,14,8,0.85)'); lg.addColorStop(1, 'rgba(0,0,0,0)');
    g.fillStyle = lg; g.fillRect(0, 0, 256, 256);
  } else if (type === 'glyph') {
    g.strokeStyle = 'rgba(90,200,255,0.95)'; g.lineWidth = 5; g.beginPath(); g.arc(m, m, 110, 0, 7); g.stroke(); g.lineWidth = 3; g.beginPath(); g.arc(m, m, 80, 0, 7); g.stroke();
    for (let i = 0; i < 12; i++) { const a = (i / 12) * Math.PI * 2; g.beginPath(); g.moveTo(m + Math.cos(a) * 80, m + Math.sin(a) * 80); g.lineTo(m + Math.cos(a) * 110, m + Math.sin(a) * 110); g.lineTo(m + Math.cos(a + 0.15) * 110, m + Math.sin(a + 0.15) * 110); g.stroke(); }
  } else if (type === 'paste') {
    g.fillStyle = 'rgba(200,190,200,0.85)';
    for (let i = 0; i < 18; i++) { g.beginPath(); g.arc(m + (rnd() - 0.5) * 150, m + (rnd() - 0.5) * 150, 18 + rnd() * 30, 0, 7); g.fill(); }
  } else if (type === 'petals') {
    for (let i = 0; i < 70; i++) { g.save(); g.translate(m + (rnd() - 0.5) * 230, m + (rnd() - 0.5) * 230); g.rotate(rnd() * 7); g.fillStyle = rnd() > 0.5 ? 'rgba(255,120,150,0.9)' : 'rgba(255,200,215,0.9)'; g.beginPath(); g.ellipse(0, 0, 7, 3.5, 0, 0, 7); g.fill(); g.restore(); }
  }
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace;
  return (TEX[type] = t);
}
function mulberry(a) { return () => { a |= 0; a = (a + 0x6d2b79f5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; }; }

const ADD = THREE.AdditiveBlending;
let pitTex = null;
function craterPit() { // Astra crater pit (fx/astra/crater-pit.webp)
  if (pitTex) return pitTex;
  return (pitTex = astraTex('crater-pit'));
  const c = document.createElement('canvas'); c.width = c.height = 128; const g = c.getContext('2d');
  const rg = g.createRadialGradient(64, 64, 0, 64, 64, 64); rg.addColorStop(0, 'rgba(4,3,3,1)'); rg.addColorStop(0.7, 'rgba(20,16,14,0.95)'); rg.addColorStop(1, 'rgba(60,52,46,0.6)');
  g.fillStyle = rg; g.fillRect(0, 0, 128, 128); g.strokeStyle = 'rgba(150,25,12,0.6)'; g.lineWidth = 2;
  for (let i = 0; i < 8; i++) { const a = i * 0.8; g.beginPath(); g.moveTo(64, 64); g.lineTo(64 + Math.cos(a) * 55, 64 + Math.sin(a) * 55); g.stroke(); }
  pitTex = new THREE.CanvasTexture(c); pitTex.colorSpace = THREE.SRGBColorSpace; return pitTex;
}
const tmpV = new THREE.Vector3(), tmpA = new THREE.Vector3(), tmpB = new THREE.Vector3();
const UP_Y = new THREE.Vector3(0, 1, 0);
const TRAIL_GEO = new THREE.CylinderGeometry(0.2, 1, 1, 8, 1, true); // tail thin -> head wide

export class Actions {
  constructor(scene, units, effects) {
    this.scene = scene; this.units = units; this.fx = effects;
    this.queue = []; this.motions = new Map(); this.live = []; this.projs = new Map(); this.swings = new Map(); this.creepSwings = new Map(); this.projState = new Map();
    this.shakeT = 0; this.shakeAmp = 0; this.stopT = 0; this.dimT = 0; this.time = 0;
    this.shakeOffset = new THREE.Vector3();
    this.grand = new Grand(effects.vfx, effects.ctx, scene); // vfx/grand.js: layered skill phases, textured basics, level auras
    { // textured stand-ins for the old plain point/ring primitives (owner: no generic shots)
      const g = this.grand, V = effects.vfx;
      this.E = {
        burst: (x, z, c, r = 1) => { const p = { x, y: 1, z }; g.flash(p, 1 + r * 0.5, 0xffffff); g.flip(p, 'bStarx', 1.4 + r * 0.8, c, 0.35); g.sparks(p, c, 4 + r * 3, 4 + r); },
        shock: (x, z, r, c) => g.ring({ x, z }, r, c, 0.6),
        pillar: (x, z, c, w = 1) => { V.beam({ x, y: 0, z }, { x, y: 7, z }, { tex: 'shaft', width: w * 1.8, life: 0.6, color: c, fadeIn: 0.05, fadeOut: 0.6 }); g.ring({ x, z }, 1.6 * w, c, 0.5, 'bRingThin'); g.flash({ x, y: 1.2, z }, 2 * w, c); },
        line: (fx, c) => { V.beam({ x: fx.x, y: 1.2, z: fx.z }, { x: fx.x2, y: 1.2, z: fx.z2 }, { tex: 'streak', width: 1.3, life: 0.26, color: c, fadeIn: 0.02, fadeOut: 0.8, shrink: true }); },
      };
    }
    const plane = new THREE.PlaneGeometry(1, 1); plane.rotateX(-Math.PI / 2);
    // pools
    this.decals = Array.from({ length: 40 }, (_, i) => {
      const m = new THREE.Mesh(plane, new THREE.MeshBasicMaterial({ transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2 - i * 0.01 }));
      m.visible = false; m.renderOrder = 1; m.position.y = 0.04 + i * 0.0006; scene.add(m); return { m, t: 0, life: 0, busy: false };
    });
    const cg = new THREE.RingGeometry(0.55, 1, 40, 3); cg.rotateX(-Math.PI / 2);
    const pos = cg.attributes.position; for (let i = 0; i < pos.count; i++) { const r = Math.hypot(pos.getX(i), pos.getZ(i)); pos.setY(i, Math.sin(((r - 0.55) / 0.45) * Math.PI) * 0.25); }
    cg.computeVertexNormals();
    const col = new Float32Array(pos.count * 3); // crest light -> inner slope dark (reads in 3D from top-down)
    for (let i = 0; i < pos.count; i++) { const r = (Math.hypot(pos.getX(i), pos.getZ(i)) - 0.55) / 0.45, c = r < 0.45 ? 0.12 + r * 0.9 : 0.55 + 0.35 * Math.sin(Math.min(1, (r - 0.45) / 0.3) * Math.PI / 2) - Math.max(0, r - 0.75) * 1.2; col.set([c, c * 0.93, c * 0.88], i * 3); }
    cg.setAttribute('color', new THREE.BufferAttribute(col, 3));
    this.craters = Array.from({ length: 8 }, () => {
      const g = new THREE.Group();
      const rim = new THREE.Mesh(cg, new THREE.MeshStandardMaterial({ color: 0x8a8078, vertexColors: true, roughness: 0.9, transparent: true }));
      const pit = new THREE.Mesh(new THREE.CircleGeometry(0.6, 32).rotateX(-Math.PI / 2), new THREE.MeshBasicMaterial({ map: craterPit(), transparent: true, depthWrite: false }));
      pit.position.y = 0.05; g.add(rim, pit); g.visible = false; scene.add(g); return { g, rim, pit, t: 0, life: 0, busy: false };
    });
    this.debris = Array.from({ length: 6 }, () => {
      const n = 48, geo = new THREE.BufferGeometry(); geo.setAttribute('position', new THREE.BufferAttribute(new Float32Array(n * 3), 3));
      const p = new THREE.Points(geo, new THREE.PointsMaterial({ size: 0.45, transparent: true })); p.visible = false; p.frustumCulled = false; scene.add(p);
      return { p, n, vel: new Float32Array(n * 3), t: 0, life: 1.4, busy: false };
    });
    this.dim = document.createElement('div');
    Object.assign(this.dim.style, { position: 'fixed', inset: 0, pointerEvents: 'none', background: 'radial-gradient(circle, rgba(20,0,40,0.35), rgba(5,0,12,0.85))', opacity: 0, transition: 'opacity .25s', zIndex: 5 });
    document.body.appendChild(this.dim);
  }

  // ---- entry: every snapshot fx ----
  onFx(f) {
    if (f.kind === 'windup') {
      let rec = f.slot === 'D' ? AWAKEN : RECIPES[f.heroId]?.[f.slot];
      if (!rec) return true;
      if (f.evo) rec = evolve(rec); // rank-4 evolved form: bigger version of the same action
      const ab = f.slot === 'F' ? HEROES[f.heroId]?.super : HEROES[f.heroId]?.abilities?.[f.slot];
      const at = this.impactPoint(f, ab, rec);
      this.startMotion(f.id, rec, f, at, (f.cast || 300) / 1000);
      this.vfx(rec.vfx[0], at, rec, f, 'windup');
      this.grand.anticipation(f, rec);
      this.queue.push({ t: this.time + (f.ms || 0) / 1000, f, rec, ab, at });
      return true;
    }
    if (f.kind === 'atk') { this.chainHit(f); return true; }
    if (f.kind === 'atkCancel') { const v = this.units.views.get(f.id); if (v?.release) v.release(0.15); this.motions.delete(f.id); return true; }
    if (f.kind === 'dash') { this.dashFx(f); return true; }
    if (f.kind === 'proj') { this.basicProj(f); return true; }
    if (f.kind === 'projEnd') { this.endProj(f.pid); return true; }
    if (f.kind === 'hit') { this.onHit(f); return false; }
    if (typeof f.kind === 'string' && /:(blink|backstab)$/.test(f.kind) && f.x2 != null) this.blinkFx(f); // recipes.js still adds the flash/sparks
    if (/evolv/i.test(f.kind)) { this.evolvedFlash(f); return false; }
    if (f.kind === 'super-unlock') { this.unlockBanner(f); return false; }
    if (typeof f.kind === 'string' && f.kind.endsWith(':orbital-hit')) {
      this.orbital(f.x, f.z, 5, 0x9ff3ff); this.shake(1.1); this.stopT = 0.13; this.punchT = 1.2; this.punchAmt = 10; this.flash();
      this.decalLine('burn', f.x - 6, f.z, f.x + 6, f.z, 2.5, 10); this.decal('scorch', f.x, f.z, 6, 10); this.crater(f.x, f.z, 4, 10); this.debrisBurst(f.x, f.z, 0x9ff3ff, 5);
      return false;
    }
    if (typeof f.kind === 'string' && f.kind.includes(':') && f.x2 != null) {
      const [hid, kind] = f.kind.split(':'), ab = HEROES[hid]?.abilities?.[f.slot];
      if (kind === 'skillshot' || kind === 'pull' || kind === 'projectile') {
        const rec = RECIPES[hid]?.[f.slot]; const big = f.slot === 'R';
        if (f.pid && kind !== 'pull') { this.followProj(f.pid, f.id, 'hand', rec?.color ?? 0xffffff, big ? 0.5 : 0.28, rec?.color ?? 0xffffff, big, true);
          if (hid === 'kachi-shadow' && f.slot === 'E' && !globalThis.__kaOldVfx) { const p = this.projs.get(f.pid); if (p) attachShuriken(p, f.evo ? 1.8 : 1.6); }
          else { const p = this.projs.get(f.pid); if (p) boostProj(p, rec?.color ?? 0xffffff); } } // Glitch Shuriken: big spinning star (vfx/shuriken.js)
        else this.projectile(f.x, f.z, f.x2, f.z2, ab?.speed || 35, rec?.color ?? 0xffffff, big ? 0.5 : 0.28, rec?.color ?? 0xffffff, big, kind === 'pull', f.id);
        return false; // vfx/recipes.js still adds its layers
      }
    }
    if (f.kind === 'awaken') { this.onFx({ ...f, kind: 'windup', slot: 'D', ms: 0, cast: (f.reveal || 0.8) * 1000, tx: f.x, tz: f.z }); return false; }
    if (f.kind === 'aw-reveal') { this.shake(0.6); this.stopT = 0.08; this.flash(); this.grand.speedLines(HEROES[f.heroId]?.color ? parseInt(HEROES[f.heroId].color.slice(1), 16) : 0xffffff, 0.6); return false; }
    if (f.kind === 'timestop') { this.shake(0.4); this.stopT = 0.12; this.grand.speedLines(0xbfefff, 0.5); return false; }
    if (f.kind === 'timestop-end') { this.shake(0.9); this.stopT = 0.1; this.flash(); return false; }
    return false; // ':'-kinds still drawn by Effects (hits/projectile lines)
  }
  impactPoint(f, ab, rec) {
    if (!ab || /self/.test(ab.targetType || '') || (!ab.range && !rec.decal?.line)) return { x: f.x, z: f.z, x0: f.x, z0: f.z };
    const dx = f.tx - f.x, dz = f.tz - f.z, d = Math.hypot(dx, dz) || 1e-6, reach = Math.min(d, ab.range || 8);
    const full = rec.decal?.line && ab.kind === 'skillshot' ? ab.range : reach; // beams run full length
    return { x: f.x + (dx / d) * full, z: f.z + (dz / d) * full, x0: f.x, z0: f.z };
  }
  impact({ f, rec, ab, at }) {
    if (rec.shake) this.shake(rec.shake);
    if (rec.punch) { this.punchT = 1.2; this.punchAmt = rec.punch; }
    if (rec.dim) this.dimT = rec.dim;
    if (rec.stop) this.stopT = Math.max(this.stopT, rec.stop / 1000);
    this.grand.release(f, rec, ab, at);
    for (const name of rec.vfx.slice(1)) this.vfx(name, at, rec, f, 'impact');
    if (rec.vfx.length === 1) this.vfx(rec.vfx[0], at, rec, f, 'impact');
    const r = rec.decal?.r ?? ab?.radius ?? 3;
    for (const d of [rec.decal, rec.decal2]) {
      if (!d) continue;
      if (d.line) this.decalLine(d.type, at.x0, at.z0, at.x, at.z, d.w || 1.2, d.life);
      else { const c = d.at === 'target' ? { x: f.tx, z: f.tz } : at; this.decal(d.type, c.x, c.z, d.r ?? r, d.life); }
    }
    if (rec.crater) { this.crater(at.x, at.z, rec.crater, 9); if (!rec.debris) this.debrisBurst(at.x, at.z, 0x6b6058, rec.crater); }
    if (rec.debris) this.debrisBurst(at.x, at.z, rec.debris, Math.min(6, r));
  }

  // ---- procedural layered motion on top of the clip ----
  startMotion(id, rec, f, at, dur) {
    const v = this.units.views.get(id); if (!v) return;
    const key = [...(PRESET[v.kind]?.[f.slot] || []), rec.clip, 'attack', 'cast'].find((k) => v.actions?.[k]); // Tripo preset clip first
    const a = key && v.actions[key], preset = key && key !== rec.clip && !['attack', 'cast'].includes(key);
    if (a && v.oneShot) v.oneShot(key, { timeScale: preset ? Math.max(1, (a.getClip().duration || 1) / Math.max(0.35, dur)) : rec.speed || 1, until: Math.max(0.35, dur), kind: 'skill', fade: 0.12 });
    this.motions.set(id, { rec, t: 0, dur: Math.max(0.3, dur), dir: Math.atan2((f.tx ?? f.x) - f.x, (f.tz ?? f.z) - f.z) });
  }
  applyMotion(dt) {
    for (const [id, m] of this.motions) {
      const v = this.units.views.get(id), o = v?.body;
      m.t += dt; const k = Math.min(1, m.t / m.dur), s = Math.sin(k * Math.PI);
      if (!o) { if (k >= 1) this.motions.delete(id); continue; }
      o.position.set(0, 0, 0); o.rotation.set(0, 0, 0);
      switch (m.rec.motion) {
        case 'leap': o.position.y = s * 3.2; o.rotation.x = -0.4 * s + (k > 0.7 ? 0.5 * (k - 0.7) / 0.3 : 0); break;
        case 'spin': o.rotation.y = k * Math.PI * 6; o.position.y = s * 0.4; break;
        case 'lean': o.rotation.x = 0.25 * s; break;
        case 'dash': o.rotation.x = 0.5 * s; o.position.y = 0.15 * s; break;
        case 'recoil': o.rotation.x = k < 0.7 ? -0.15 * (k / 0.7) : -0.15 + 0.6 * (k - 0.7); o.position.z = k > 0.7 ? -0.6 * (1 - k) / 0.3 : 0; break;
        case 'crouch': o.position.y = -0.25 * s; o.scale && (o.rotation.x = 0.15 * s); break;
        case 'float': o.position.y = 0.9 * s; o.rotation.y = Math.sin(m.t * 8) * 0.08; break;
        case 'throw': o.rotation.y = k < 0.5 ? -0.6 * (k / 0.5) : -0.6 + 1.2 * (k - 0.5); break;
        case 'cut-h': o.rotation.y = -0.9 + 1.8 * k; break;
        case 'rise': o.rotation.x = -0.4 * s; o.position.y = 0.4 * s; break;
        case 'iai': o.rotation.x = 0.15 * s; o.position.z = 1.2 * s; break;
        case 'jab': o.position.z = 0.6 * s; break;
        case 'hook': o.rotation.y = 1.0 * s; o.position.z = 0.3 * s; break;
        case 'pound': o.position.y = k < 0.5 ? 1.2 * k * 2 : 1.2 * (1 - (k - 0.5) * 2); o.rotation.x = 0.12 * s; break;
        case 'cross': o.rotation.z = 0.4 * Math.sin(k * Math.PI * 2); o.position.z = 0.4 * s; break;
        case 'blinkstab': o.visible = k < 0.25 || k > 0.55; o.position.z = k > 0.55 ? 0.8 * s : 0; break;
        case 'dashlean': o.rotation.x = 0.25 * s; o.position.y = 0.12 * s; break;
        case 'backflip': { const e = k * k * (3 - 2 * k); o.rotation.x = -Math.PI * 2 * e; o.position.y = 1.6 * s; break; }
        case 'hop': o.position.y = 0.7 * s; break; // small arc under a hips-pinned flip clip (units.js PIN_Y)
        case 'backstep': o.position.z = -1.0 * s; o.rotation.x = -0.2 * s; break;
        case 'stomp': o.position.y = k < 0.6 ? 0.8 * (k / 0.6) : 0.8 * (1 - (k - 0.6) / 0.4); o.rotation.x = k < 0.6 ? -0.2 : 0.3 * s; break;
      }
      if (k >= 1) { o.position.set(0, 0, 0); o.rotation.set(0, 0, 0); o.visible = true; this.motions.delete(id); }
    }
  }

  // ---- named VFX (fallbacks; VFX agent may register replacements) ----
  vfx(name, at, rec, f, phase) {
    const custom = vfxLib.get(name);
    if (custom) return custom({ scene: this.scene, effects: this.fx, actions: this }, at, { color: rec.color, phase, caster: f, recipe: rec });
    const c = rec.color ?? 0xffffff, E = this.E;
    const cx = f.x, cz = f.z;
    if (phase === 'windup') {
      if (/charge|rune|orb/.test(name)) this.orb(cx, cz, c, (f.ms || 300) / 1000);
      else if (name === 'rack-drop') this.fallingBox(at.x, at.z, (f.ms || 800) / 1000, 2.2, 0x2a3240, 0x3fd6ff);
      else if (name === 'drop-box-small') this.fallingBox(at.x, at.z, (f.ms || 250) / 1000, 0.9, 0x3a4250, 0x3fd6ff);
      else if (name === 'blackout') this.dimT = 3.2;
      else if (name === 'petal-storm' || name === 'volt-aura') E.shock(cx, cz, 2, c);
      return;
    }
    switch (name) {
      case 'slash-line': case 'glitch-line': case 'bolt-line': case 'cable-line': case 'ribbon': E.line({ x: at.x0 ?? cx, z: at.z0 ?? cz, x2: at.x, z2: at.z }, c); break;
      case 'afterimage': this.afterimages(at.x0 ?? cx, at.z0 ?? cz, at.x, at.z, c); break;
      case 'afterimage-ring': for (let i = 0; i < 6; i++) { const a = (i / 6) * Math.PI * 2; this.afterimages(cx + Math.cos(a) * 5, cz + Math.sin(a) * 5, cx - Math.cos(a) * 5, cz - Math.sin(a) * 5, c); } break;
      case 'petal-storm': this.swirl(cx, cz, 6, 0xff8fb0, 2.0); break;
      case 'spin-arcs': this.arcs(cx, cz, 4.5, c, 2.0); break;
      case 'lightning-storm': for (let i = 0; i < (rec.strikes || 5); i++) setTimeout(() => this.strike(at.x + (Math.random() - 0.5) * (rec.spread || 12), at.z + (Math.random() - 0.5) * (rec.spread || 12), c), i * 90); this.strike(at.x, at.z, c); break;
      case 'rack-drop': case 'shockwave': E.shock(at.x, at.z, (HEROES[f.heroId]?.abilities?.[f.slot]?.radius || 5), c); E.burst(at.x, at.z, c, 5); break;
      case 'sparks': this.grand.sparks({ x: at.x, y: 1, z: at.z }, c, 24, 10); break;
      case 'fan-swirl': this.arcs(at.x, at.z, 2.5, c, 1.2); break;
      case 'dust-puff': case 'dust-ring': this.grand.dust({ x: at.x, z: at.z }, 3, 6); break;
      case 'goo-splash': case 'muzzle': E.burst(at.x, at.z, c, 3); break;
      case 'arrow-rain': for (let i = 0; i < 8; i++) setTimeout(() => this.strike(at.x + (Math.random() - 0.5) * 6, at.z + (Math.random() - 0.5) * 6, c, 0.12), i * 50); break;
      case 'lance-beam': this.beam(at.x0, at.z0, at.x, at.z, c); break;
      case 'shield-pillar': case 'crystal-blink': case 'awaken-pillar': E.pillar(f.tx ?? cx, f.tz ?? cz, c, 1.4); break;
      case 'guard-ring': case 'panel-wall': E.shock(cx, cz, 2.5, c); break;
      case 'smoke-puff': this.grand.dust({ x: cx, z: cz }, 2.4, 6); break;
      case 'smoke-dome': this.dome(at.x, at.z, HEROES[f.heroId]?.abilities?.R?.radius || 4.5, 0x1a0c30, 3); break;
      case 'glitch-burst': E.burst(at.x, at.z, c, 6); break;
      case 'flash': this.flash(); break;
      case 'fortress': for (const [dx, dz] of [[-5, -5], [5, -5], [-5, 5], [5, 5]]) { this.fallingBox(at.x + dx, at.z + dz, 0.4, 1.4, 0x2a3240, 0x3fd6ff); this.decal('glyph', at.x + dx, at.z + dz, 1.8, 10); } this.decal('glyph', at.x, at.z, 7, 10); break;
      case 'orbital-beam': this.orbitalWarn(at.x, at.z, 5, c, 1.75); break; // beam itself on '<hero>:orbital-hit'
      default: E.burst(at.x, at.z, c, 3);
    }
  }

  // ---- primitives (short-lived, disposed) ----
  add(obj, life, step) { this.scene.add(obj); this.live.push({ obj, life, t: 0, step }); }
  // Skill primitives below use the pooled VfxSystem with the Astra masks (shared materials, no per-cast shader work).
  strike(x, z, color, w = 0.25) { // sky bolt: Astra lightning strip, flickering
    const V = this.fx.vfx; V.beam({ x: x + (Math.random() - 0.5) * 1.4, y: 22, z }, { x, y: 0, z }, { tex: 'lightning', width: w * 9, life: 0.3, color, flicker: true, fadeIn: 0.01 });
    V.beam({ x, y: 22, z }, { x, y: 0, z }, { tex: 'shaft', width: w * 6, life: 0.22, color: 0xffffff, fadeIn: 0.01 });
    this.E.burst(x, z, color, 2);
    if (w > 0.2) this.decal('scorch', x, z, 1.6, 8);
  }
  beam(x0, z0, x1, z1, color) { // ground-level energy beam: Astra shaft sheath + lightning core
    const V = this.fx.vfx, a = { x: x0, y: 1.2, z: z0 }, b = { x: x1, y: 1.2, z: z1 };
    V.beam(a, b, { tex: 'shaft', width: 1.6, life: 0.5, color, fadeIn: 0.02, fadeOut: 0.8 });
    V.beam(a, b, { tex: 'lightning', width: 1.4, life: 0.4, color: 0xffffff, flicker: true, fadeIn: 0.02 });
  }
  orb(x, z, color, life) { // charge orb: vortex flipbook + white core growing above the caster
    const V = this.fx.vfx, p = { x, y: 1.9, z }, t = Math.max(0.2, life);
    V.burst(p, { tex: 'bVortex', n: 1, life: t, size: [0.6, 3.2], color, fadeIn: 0.4, fadeOut: 0.2, rotSpeed: 0 });
    V.burst(p, { tex: 'bCore', n: 1, life: t, size: [0.5, 2.2], color: 0xffffff, fadeIn: 0.5, fadeOut: 0.2, rotSpeed: 0 });
  }
  fallingBox(x, z, life, s) { fallingRack(this, x, z, life, s); } // code-built server rack, shared materials (vfx/drone.js)
  afterimages(x0, z0, x1, z1, color) { // dash ghosts: Astra afterimage smears along the path + streak
    const V = this.fx.vfx;
    for (let i = 0; i < 4; i++) { const k = i / 3; V.burst({ x: x0 + (x1 - x0) * k, y: 1.3, z: z0 + (z1 - z0) * k }, { tex: 'ghost', n: 1, life: 0.35 + i * 0.07, size: [2.4, 2.4], color, upright: true, alpha: 0.6, fadeIn: 0.01, fadeOut: 0.9, rotSpeed: 0 }); }
    V.beam({ x: x0, y: 1.1, z: z0 }, { x: x1, y: 1.1, z: z1 }, { tex: 'streak', width: 1.2, life: 0.3, color, shrink: true });
  }
  arcs(x, z, r, color, life) { // spinning blade arcs: Astra swing masks as spinning ground-level decals
    const V = this.fx.vfx;
    for (let i = 0; i < 3; i++) V.decal({ x, y: 0.8 + i * 0.4, z }, { tex: i === 1 ? 'bTwirl2' : 'bTwirl', size: [r * (1.2 + i * 0.4), r * (1.3 + i * 0.4)], life, color, spin: 14 - i * 3, rot: i * 2, fadeIn: 0.02, fadeOut: 0.6 });
  }
  swirl(x, z, r, color, life) { // rising data-pixel vortex
    const V = this.fx.vfx;
    V.emit({ x, y: 0.4, z }, { tex: 'pixel', rate: 90, duration: life, radius: r, shape: 'ring', life: [0.6, 1], size: [0.35, 0.15], speed: 2, up: 1, color, rotSpeed: 4 });
    V.decal({ x, y: 0, z }, { tex: 'spiral', size: [r * 1.8, r * 2], life, color, spin: 6, alpha: 0.8 });
  }
  dome(x, z, r, color, life) {
    const map = getTex('hexShield'); map.wrapS = map.wrapT = THREE.RepeatWrapping; // Astra firewall hex mesh (same texture as the status bubbles)
    const m = new THREE.Mesh(new THREE.SphereGeometry(r, 24, 12, 0, Math.PI * 2, 0, Math.PI / 2), new THREE.MeshBasicMaterial({ map, color, transparent: true, opacity: 0.7, side: THREE.DoubleSide, depthWrite: false, blending: ADD }));
    m.position.set(x, 0, z); this.add(m, life, (o, k) => { o.scale.setScalar(Math.min(1, k * 6)); o.material.opacity = 0.7 * (k > 0.7 ? (1 - k) / 0.3 : 1); });
  }

  handPos(id, part = 'hand') { // world position of the casting hand (mixamorig RightHand/LeftHand), null if not loaded
    const v = this.units.views.get(id), bn = v && boneOf(v, part); if (!bn) return null;
    return bn.getWorldPosition(new THREE.Vector3());
  }
  projectile(x0, z0, x1, z1, speed, color, size, trailColor, big, ret, fromId, part) {
    const hp = fromId != null ? this.handPos(fromId, part) : null; let y0 = 1.5; if (hp) { x0 = hp.x; z0 = hp.z; y0 = hp.y; }
    const len = Math.hypot(x1 - x0, z1 - z0) || 0.01, life = Math.max(0.08, len / speed);
    const head = new THREE.Mesh(new THREE.SphereGeometry(size, 10, 8), new THREE.MeshBasicMaterial({ color, transparent: true, blending: ADD, depthWrite: false }));
    size = Math.max(size, 0.3) * 1.3; // readable from the RTS camera
    const trail = new THREE.Mesh(TRAIL_GEO, new THREE.MeshBasicMaterial({ map: astraTex('trail-streak'), color: trailColor, transparent: true, opacity: 0.7, blending: ADD, depthWrite: false })); trail.frustumCulled = false;
    const glow = new THREE.Mesh(new THREE.SphereGeometry(size * 2.2, 10, 8), new THREE.MeshBasicMaterial({ color: trailColor, transparent: true, opacity: 0.35, blending: ADD, depthWrite: false })); head.add(glow);
    const g = new THREE.Group(); g.add(head, trail);
    const y1 = 1.2, cv = fromId != null && this.units.views.get(fromId), tier = tierOf(cv?.lvl || 1);
    head.visible = false; let done = false; this.grand.projHead(cv?.kind, () => head.position, () => !done, tier, big);
    this.add(g, life, (o, k) => {
      const kk = ret ? (k < 0.5 ? k * 2 : 2 - k * 2) : k; // pull: out and back
      const x = x0 + (x1 - x0) * kk, z = z0 + (z1 - z0) * kk, y = y0 + (y1 - y0) * kk; head.position.set(x, y, z);
      const tk = Math.max(0, kk - (big ? 0.35 : 0.2)); tmpA.set(x0 + (x1 - x0) * tk, y0 + (y1 - y0) * tk, z0 + (z1 - z0) * tk); tmpB.set(x, y, z);
      const L = tmpA.distanceTo(tmpB) || 0.01; trail.position.copy(tmpA).lerp(tmpB, 0.5); trail.scale.set(size * 0.8, L, size * 0.8); trail.lookAt(tmpB); trail.rotateX(Math.PI / 2);
      if (k > 0.97 && !o.userData.hit) { o.userData.hit = 1; done = true; this.grand.projImpact(cv?.kind, { x: x1, y: 1.2, z: z1 }, tier, big); }
    });
  }
  // Basic attack (server 'atk' at swing start, pointMs = time to the hit/release frame). The clip is time-scaled so
  // its measured hit frame (HIT_FRAC / clipHitFrac) lands exactly at pointMs. No damage visuals here: impact,
  // hit-stop and the number play on the server 'hit' fx; ranged shots appear on 'proj' and follow the server.
  chainHit(f) {
    const v = this.units.views.get(f.id);
    if (v?.creep) { v.creep.attack((f.pointMs || 300) / 1000); this.creepSwings.set(f.id, { x2: f.x2, z2: f.z2 }); return; }
    const ch = v && CHAINS[v.kind]; if (!ch) return;
    const step = ch[Math.min(f.idx || 0, ch.length - 1)], fin = !!step.fin, p = Math.max(0.05, (f.pointMs || 300) / 1000);
    this.motions.set(f.id, { rec: { motion: step.m }, t: 0, dur: p * 1.6, dir: 0 });
    const ck = [CHAIN_PRESET[v.kind]?.[f.idx || 0], 'attack'].find((k) => k && v.actions?.[k]), a = ck && v.actions[ck];
    this.swings.set(f.id, { fin, color: RECIPES[v.kind]?.R?.color ?? 0xffffff, step, kind: v.kind, t: this.time });
    if (!step.p) this.grand.swing(f.id, step, p); // melee: textured swing arc on the hit frame (bigger per level tier)
    if (!a || !v.oneShot) return;
    const D = a.getClip().duration, hf = HIT_FRAC[v.kind]?.[ck] ?? clipHitFrac(v, ck) ?? 0.45;
    let s = (hf * D) / p, start = 0;
    if (s > 3) { s = 3; start = hf * D - 3 * p; } // long wind-up in the clip: skip into it so the hit frame still lands on time
    else if (s < 0.6) s = 0.6; // (never hit: every clip's hit frame is > 0.6 * pointMs)
    v.oneShot(ck, { time: start, timeScale: s, until: p + Math.min((D - hf * D) / s, 0.35), kind: 'swing', hitAt: p, fade: Math.min(0.15, p * 0.6) }); // crossfade from run/stance; hit frame still on the server attack point
  }
  basicProj(f) { // release frame: projectile leaves the hand and follows the server projectile
    const v = this.units.views.get(f.id), step = v && CHAINS[v.kind]?.[Math.min(f.idx || 0, CHAINS[v.kind].length - 1)];
    const [c, sz, tc] = PROJ[step?.p || 'bolt'];
    this.followProj(f.pid, f.id, (f.idx || 0) % 2 ? 'lhand' : 'hand', c, sz, tc, !!step?.fin, false, f.target);
    const hp = this.handPos(f.id), sg = this.grand, tr = tierOf(v?.lvl || 1); // release flash at the hand
    if (hp) { sg.flash(hp, 1.3 + 0.3 * tr); sg.glint(hp, 1.6 + 0.4 * tr, RECIPES[v.kind]?.Q?.color ?? tc, 0.14); }
  }
  followProj(pid, fromId, part, color, size, trailColor, big, skill, targetId) {
    const hp = this.handPos(fromId, part), v = this.units.views.get(fromId);
    const pos = hp ? hp.clone() : new THREE.Vector3(v?.root.position.x ?? 0, 1.4, v?.root.position.z ?? 0);
    const head = new THREE.Mesh(new THREE.SphereGeometry(size, 10, 8), new THREE.MeshBasicMaterial({ color, transparent: true, blending: ADD, depthWrite: false }));
    const gs = Math.max(size, 0.3) * 1.3;
    head.add(new THREE.Mesh(new THREE.SphereGeometry(gs * 2.2, 10, 8), new THREE.MeshBasicMaterial({ color: trailColor, transparent: true, opacity: 0.35, blending: ADD, depthWrite: false })));
    const trail = new THREE.Mesh(TRAIL_GEO, new THREE.MeshBasicMaterial({ map: astraTex('trail-streak'), color: trailColor, transparent: true, opacity: 0.7, blending: ADD, depthWrite: false })); trail.frustumCulled = false;
    const g = new THREE.Group(); g.add(head, trail); head.position.copy(pos); this.scene.add(g);
    const body = assemble('vfx-data-projectile'); body.scale.setScalar(gs); body.position.copy(pos); g.add(body); // Astra/Tripo data packet (parts; empty until the GLBs land)
    head.visible = false; // the textured head (grand.projHead) replaces the plain spheres; the ribbon trail stays
    const tier = tierOf(v?.lvl || 1);
    this.projs.set(pid, { g, head, trail, body, pos, prev: pos.clone(), seen: false, age: 0, skill, targetId, big, color: trailColor, gs, kind: v?.kind, tier });
    this.grand.projHead(v?.kind, () => pos, () => this.projs.has(pid), tier, big);
  }
  endProj(pid, impact) {
    const p = this.projs.get(pid); if (!p) return;
    this.projs.delete(pid); this.scene.remove(p.g); if (p.body) p.g.remove(p.body); /* shared GLB parts: never disposed */ p.g.traverse((o) => { if (o.geometry !== TRAIL_GEO) o.geometry?.dispose(); o.material?.dispose(); });
    if (impact) this.grand.projImpact(p.kind, p.pos, p.tier, p.big);
  }
  updateProjs(dt) {
    const st = this.projState || new Map();
    for (const [pid, p] of this.projs) {
      p.age += dt; const s = st.get(pid);
      if (s) p.seen = true;
      let tx, ty, tz;
      if (s) { tx = s.x; tz = s.z; ty = 1.3; }
      else if (p.seen || p.age > 0.5) { // server projectile is gone: a basic shot heads into the target until its 'hit'; a skillshot ends
        const tv = p.targetId != null && this.units.views.get(p.targetId);
        if (p.skill || !tv || p.age > 3) { this.endProj(pid, p.skill); continue; }
        tx = tv.root.position.x; tz = tv.root.position.z; ty = 1.3;
      } else continue; // not on the render timeline yet: wait in the hand
      p.prev.copy(p.pos);
      p.pos.lerp(tmpV.set(tx, ty, tz), Math.min(1, dt * 30)); // ease onto server truth (lerp never overshoots it)
      p.head.position.copy(p.pos);
      if (p.body) { p.body.position.copy(p.pos); tmpV.subVectors(p.pos, p.prev); if (tmpV.lengthSq() > 1e-6) p.body.quaternion.setFromUnitVectors(UP_Y, tmpV.normalize()); p.body.tick(dt); glowTint(p.body, p.color); } // fly along Y so the fins spin round the flight axis
      if (p.shuriken) stepShuriken(p, dt, this.grand.V); else if (p.boost) stepBoost(p, dt, this.grand.V);
      tmpA.copy(p.prev).lerp(p.pos, -2); const L = tmpA.distanceTo(p.pos) || 0.01;
      p.trail.position.copy(tmpA).lerp(p.pos, 0.5); p.trail.scale.set(p.gs * 0.8, L, p.gs * 0.8); p.trail.lookAt(p.pos); p.trail.rotateX(Math.PI / 2);
    }
  }
  // Server says damage landed: impact VFX, hit-stop and the floating number, all on the same frame.
  onHit(f) {
    { // every damage instance has a visible swing: a basic hit without a recent 'atk' (late join, dropped fx) plays a short one
      const sv = f.basic && this.units.views.get(f.id), sw = this.swings.get(f.id);
      if (sv?.creep) { if (!this.creepSwings.has(f.id) && !sv.creep.atk) sv.creep.attack(0.06); }
      else if (sv && !f.pid && (!sw || this.time - sw.t > 0.9)) this.chainHit({ id: f.id, idx: 0, pointMs: 60 });
      if (sv) sv.combatT = sv.clock;
    }
    { const tv0 = this.units.views.get(f.target); if (tv0?.creep) tv0.creep.flinch(); }
    const cv = this.creepSwings.has(f.id) && this.units.views.get(f.id);
    if (cv?.creep) { // creep blow lands: bosses slam the ground
      this.creepSwings.delete(f.id);
      const tv = this.units.views.get(f.target), x = tv?.root.position.x ?? f.x, z = tv?.root.position.z ?? f.z;
      if (cv.creep.big) { this.shake(0.35); this.stopT = Math.max(this.stopT, 0.06); this.E.shock(x, z, 3.5, 0xff3d45); this.crater(x, z, 2.2, 7); this.debrisBurst(x, z, 0x3a3f55, 2); }
      else this.E.burst(x, z, 0xff4b5f, 1);
    }
    if (f.pid && (!f.pid.startsWith?.('s'))) this.endProj(f.pid, true); else if (f.pid) { const p = this.projs.get(f.pid); if (p) { this.grand.projImpact(p.kind, p.pos, p.tier, p.big); if (p.shuriken) { shurikenHit(this.grand.V, p.pos.x, p.pos.y, p.pos.z); this.shake(0.25); } } }
    const tv = this.units.views.get(f.target), x = tv?.root.position.x ?? f.x, z = tv?.root.position.z ?? f.z;
    if (f.basic) {
      const sw = this.swings.get(f.id);
      if (sw && !f.pid) { // melee: blade/fist connects now (textured impact, scaled by level tier)
        const tr = this.grand.basicImpact(f.id, { x, z }, f.fin, f.crit);
        if (f.crit && tr >= 2) { this.shake(0.2 + 0.1 * tr); this.stopT = Math.max(this.stopT, 0.05 + 0.02 * tr); if (tr >= 3) { this.punchT = 0.6; this.punchAmt = 3; } } // crit screen impact
        if (f.fin) { this.shake(0.25); this.stopT = 0.07; this.E.shock(x, z, 2.2, sw.color); this.decal(sw.kind === 'kachi-brawler' ? 'crack' : 'slash', x, z, 1.4, 6); }
        else this.stopT = Math.max(this.stopT, 0.035);
      } else if (f.fin) { this.shake(0.2); this.stopT = 0.05; this.E.shock(x, z, 2, 0x3fd6ff); }
      if (f.pid && f.crit) { const tr = tierOf(this.units.views.get(f.id)?.lvl || 1); if (tr >= 2) { this.shake(0.2 + 0.1 * tr); this.stopT = Math.max(this.stopT, 0.05); } }
    }
    this.dmgNumber(x, z, f);
  }
  dmgNumber(x, z, f) { // white = physical, crimson = crit, cyan = magic (no yellow)
    if (!(f.dmg > 0)) return;
    const crit = !!f.crit, col = crit ? '#ff2346' : f.type === 'magic' ? '#3fe0ff' : '#ffffff';
    const c = document.createElement('canvas'); c.width = 256; c.height = 96; const g = c.getContext('2d');
    g.font = `900 ${crit ? 72 : 56}px Montserrat, Arial, sans-serif`; g.textAlign = 'center'; g.textBaseline = 'middle';
    g.lineWidth = 10; g.strokeStyle = 'rgba(8,12,30,0.95)'; g.strokeText(String(f.dmg) + (crit ? '!' : ''), 128, 50);
    g.fillStyle = col; g.fillText(String(f.dmg) + (crit ? '!' : ''), 128, 50);
    const tex = new THREE.CanvasTexture(c); tex.colorSpace = THREE.SRGBColorSpace; tex.userData.own = true; // per-hit texture: freed with the sprite
    const sp = new THREE.Sprite(new THREE.SpriteMaterial({ map: tex, transparent: true, depthTest: false, depthWrite: false })); sp.renderOrder = 20;
    const w = crit ? 3.6 : 2.6, dx = (Math.random() - 0.5) * 0.8; sp.scale.set(w, w * 0.375, 1); sp.position.set(x + dx, 3, z);
    this.add(sp, crit ? 1.1 : 0.85, (o, k) => { o.position.y = 3 + k * 1.6; const pop = k < 0.12 ? 1 + (1 - k / 0.12) * (crit ? 0.8 : 0.4) : 1; o.scale.set(w * pop, w * 0.375 * pop, 1); o.material.opacity = k > 0.6 ? (1 - k) / 0.4 : 1; });
  }
  orbitalWarn(x, z, r, color, life) { // build-up: thin targeting column + shrinking ground ring until the strike
    const V = this.fx.vfx;
    V.beam({ x, y: 60, z }, { x, y: 0, z }, { tex: 'shaft', width: 0.5, life, color, grow: life, fadeIn: 0.1, fadeOut: 0.05 });
    V.decal({ x, y: 0.1, z }, { tex: 'bRingThin', size: [r * 4, r * 2], life, color, pulse: 6, fadeIn: 0.1, fadeOut: 0.05 });
    V.decal({ x, y: 0.1, z }, { tex: 'runeOuter', size: [r * 2, r * 2], life, color, spin: 1.5, alpha: 0.7, fadeIn: 0.2, fadeOut: 0.05 });
  }
  orbital(x, z, r, color) { // 1.4 s satellite beam: Astra shaft sheath + white lightning core
    const V = this.fx.vfx, a = { x, y: 60, z }, b = { x, y: 0, z };
    V.beam(a, b, { tex: 'shaft', width: r * 1.5, life: 1.4, color, fadeIn: 0.1, fadeOut: 0.3 });
    V.beam(a, b, { tex: 'shaft', width: r * 0.6, life: 1.4, color: 0xffffff, fadeIn: 0.1, fadeOut: 0.3 });
    V.beam(a, b, { tex: 'lightning', width: r * 0.8, life: 1.3, color: 0xffffff, flicker: true, fadeIn: 0.1 });
    this.E.shock(x, z, r * 1.6, color); this.E.burst(x, z, color, 8);
  }
  flash() {
    const d = document.createElement('div'); Object.assign(d.style, { position: 'fixed', inset: 0, background: '#fff', opacity: 0.85, pointerEvents: 'none', zIndex: 6, transition: 'opacity .6s' });
    document.body.appendChild(d); requestAnimationFrame(() => requestAnimationFrame(() => { d.style.opacity = 0; })); setTimeout(() => d.remove(), 700);
  }
  evolvedFlash(f) { // short 'SKILL EVOLVED' beat on the hero
    this.E.pillar(f.x, f.z, 0xffffff, 1.6); this.E.shock(f.x, f.z, 4, 0x3fd6ff); this.shake(0.15);
    // the 'SKILL EVOLVED' text card is drawn by the HUD (skill-evolved fx); this adds the in-world beat only
  }
  unlockBanner(f) {
    const v = this.units.views.get(f.id); const short = (v?.kind || '').replace('kachi-', ''); if (!short) return;
    const d = document.createElement('div');
    d.className = 'ka-super-unlock';
    Object.assign(d.style, { position: 'fixed', inset: 0, zIndex: 20, pointerEvents: 'none', display: 'flex', alignItems: 'center', justifyContent: 'center', background: 'linear-gradient(90deg, rgba(10,14,40,.0), rgba(10,14,40,.85) 30%, rgba(10,14,40,.85) 70%, rgba(10,14,40,0))', opacity: 0, transition: 'opacity .35s' });
    d.innerHTML = `<img src="${assetUrl(`brand/splash/${short}.png`)}" style="height:80vh;filter:drop-shadow(0 0 30px #d7262e)"><div style="font:900 italic 64px Montserrat,sans-serif;color:#fff;text-shadow:0 0 24px #d7262e;margin-left:-6vw"><div style="font-size:22px;letter-spacing:.3em;color:#3fd6ff">SECRET SUPER ULTIMATE UNLOCKED</div>${String(f.name || '').toUpperCase()}<div style="font-size:24px;color:#ffd27a">PRESS F</div></div>`;
    document.body.appendChild(d); requestAnimationFrame(() => requestAnimationFrame(() => { d.style.opacity = 1; }));
    setTimeout(() => { d.style.opacity = 0; }, 3200); setTimeout(() => d.remove(), 3700);
  }

  // ---- dashes / leaps / backflips / pulls (server 'dash' fx): clip + lean, motion trail, afterimages, dust ----
  dashFx(f) {
    const v = this.units.views.get(f.id); if (!v) return;
    const dur = Math.max(0.08, f.dur || 0.25), st = f.style || 'dash', col = RECIPES[v.kind]?.Q?.color ?? 0xbfe9ff;
    this.grand.dust({ x: f.x, z: f.z }, 1.4, 3); // dust kick-off
    if (f.x2 != null && (f.style || 'dash') === 'dash') boostStreak(this.grand.V, f.x, f.z, f.x2, f.z2, col); // audit: readable dash path
    const self = st === 'dash' || st === 'flip';
    v.dash = { lean: st === 'dash' ? 0.42 : st === 'flip' ? 0 : -0.3, t: 0, dur };
    if (v.oneShot && self && !(v.forceKind === 'skill' && v.clock < v.forceUntil - 0.05)) { // skill clip still playing (wind-up preset) keeps the body
      const key = (st === 'flip' ? ['flip', 'jump'] : ['dive', 'run']).find((k) => v.actions?.[k] && k !== 'run');
      if (key) v.oneShot(key, { timeScale: Math.max(1, v.actions[key].getClip().duration / (dur + 0.15)), until: dur + 0.1, kind: 'skill', fade: 0.08 });
    }
    if (st === 'flip' && !v.actions?.flip) this.motions.set(f.id, { rec: { motion: 'backflip' }, t: 0, dur: dur + 0.1, dir: 0 });
    else if (st === 'flip') this.motions.set(f.id, { rec: { motion: 'hop' }, t: 0, dur: dur + 0.1, dir: 0 });
    else if (self && !this.motions.has(f.id)) this.motions.set(f.id, { rec: { motion: 'dashlean' }, t: 0, dur: dur + 0.12, dir: 0 });
    // trail: additive ribbon from the start point to the unit, fades after arrival
    const len = Math.hypot(f.x2 - f.x, f.z2 - f.z) || 0.01;
    const trail = new THREE.Mesh(new THREE.PlaneGeometry(1, 1).rotateX(-Math.PI / 2), new THREE.MeshBasicMaterial({ color: col, transparent: true, opacity: 0.55, blending: ADD, depthWrite: false, side: THREE.DoubleSide }));
    trail.rotation.y = -Math.atan2(f.z2 - f.z, f.x2 - f.x); trail.position.y = 0.9; trail.frustumCulled = false;
    const life = dur + 0.35, ghosts = self ? 4 : 2;
    this.add(trail, life, (o, k, dt, t) => {
      const p = Math.min(1, t / dur), tail = Math.max(0, (t - dur * 0.35) / (life - dur * 0.35)), a = tail * p, b = p;
      const L = Math.max(0.01, (b - a) * len); o.scale.set(L, 1, self ? 1.1 : 0.7);
      o.position.x = f.x + (f.x2 - f.x) * (a + b) / 2; o.position.z = f.z + (f.z2 - f.z) * (a + b) / 2;
      o.material.opacity = 0.55 * (1 - tail);
    });
    v.dashGhosts = { left: ghosts, every: dur / ghosts, next: 0, col };
    setTimeout(() => this.grand.dust({ x: f.x2, z: f.z2 }, self ? 1.8 : 1.3, 4), dur * 1000); // dust on landing
  }
  updateDashes(dt) {
    for (const [, v] of this.units.views) {
      const d = v.dash; if (!d) continue;
      d.t += dt; if (d.t >= d.dur + 0.08) v.dash = null;
      const g = v.dashGhosts;
      if (g && g.left > 0 && d.t >= g.next) { g.left--; g.next += g.every; this.ghost(v, g.col); }
    }
  }
  ghost(v, color, warm) { // frozen translucent copy of the current pose, left behind on the path
    if (!v.model) { this.afterimages(v.root.position.x, v.root.position.z, v.root.position.x, v.root.position.z, color); return; }
    const mat = new THREE.MeshBasicMaterial({ color, transparent: true, opacity: 0.45, blending: ADD, depthWrite: false }); // same program for every ghost (compiled once)
    v.root.updateMatrixWorld(true);
    const c = SkeletonUtils.clone(v.model); c.matrixAutoUpdate = false;
    c.traverse((o) => { if (o.isMesh) { if (o.userData.kaOutline) o.visible = false; else { o.material = mat; o.castShadow = false; } } });
    c.matrix.copy(v.model.matrixWorld); if (warm) c.matrix.elements[13] -= 200; c.updateMatrixWorld(true);
    const g = new THREE.Group(); g.add(c); this.scene.add(g);
    (this.ghostList ??= []).push({ g, mat, t: 0, life: 0.32 });
  }
  blinkFx(f) { // true blink: flash + implosion at the start, burst at the arrival, nothing in between
    const c = RECIPES[f.kind.split(':')[0]]?.E?.color ?? 0x9fe8ff;
    for (const [x, z, k] of [[f.x, f.z, 1], [f.x2, f.z2, 1.4]]) { this.E.burst(x, z, c, 2 * k); this.E.shock(x, z, 1.6 * k, c); this.E.pillar(x, z, c, 0.6); boostBlink(this.grand.V, x, z, c, k); }
  }

  // ---- environment (pooled) ----
  takePool(pool) { let it = pool.find((p) => !p.busy); if (!it) it = pool.reduce((a, b) => (a.t / a.life > b.t / b.life ? a : b)); it.busy = true; it.t = 0; return it; }
  decal(type, x, z, r, life = 8) {
    const d = this.takePool(this.decals); d.life = life; d.m.material.map = tex(type); d.m.material.needsUpdate = true;
    d.m.position.x = x; d.m.position.z = z; d.m.rotation.set(0, Math.random() * 7, 0); d.m.scale.set(r * 2, 1, r * 2); d.m.visible = true; d.a0 = type === 'paste' ? 0.5 : 1; d.m.material.opacity = d.a0; // paste art is near-white and 7 m wide: full opacity hid units on it
  }
  decalLine(type, x0, z0, x1, z1, w, life = 8) {
    const d = this.takePool(this.decals); d.life = life; d.m.material.map = tex(type); d.m.material.needsUpdate = true;
    const len = Math.hypot(x1 - x0, z1 - z0) || 1;
    d.m.position.x = (x0 + x1) / 2; d.m.position.z = (z0 + z1) / 2; d.m.rotation.set(0, -Math.atan2(z1 - z0, x1 - x0), 0); d.m.scale.set(len, 1, w); d.m.visible = true; d.m.material.opacity = 1;
  }
  crater(x, z, r, life) { const c = this.takePool(this.craters); c.life = life; c.g.position.set(x, 0, z); c.g.scale.set(r, 1, r); c.g.visible = true; }
  debrisBurst(x, z, color, r) {
    const d = this.takePool(this.debris), a = d.p.geometry.attributes.position.array; d.life = 1.4;
    for (let i = 0; i < d.n; i++) { a[i * 3] = x; a[i * 3 + 1] = 0.3; a[i * 3 + 2] = z; const an = Math.random() * 7, s = r * (0.5 + Math.random()); d.vel.set([Math.cos(an) * s, 5 + Math.random() * 6, Math.sin(an) * s], i * 3); }
    d.p.material.color.setHex(color); d.p.visible = true;
  }
  // owner: screen was constantly shaking â€” only meaningful hits shake, softer, rate-limited, optional (localStorage kaShake='0' disables)
  shake(a, x, z) {
    let off = false; try { off = localStorage.getItem('kaShake') === '0'; } catch {}
    if (off || a < 0.25) return;
    const me = globalThis.__kaMe; if (me && x != null && Math.hypot(x - me.x, z - me.z) > 14) return;
    const now = performance.now(); if (now - (this.lastShake || 0) < 700 && a < 1) return; this.lastShake = now;
    this.shakeAmp = Math.max(this.shakeAmp, Math.min(a * 0.45, 0.6)); this.shakeT = 0.25;
  }

  // returns the time scale for this frame (hit-stop) â€” call before units.sync
  update(rawDt) {
    this.time += rawDt;
    let scale = 1; if (this.stopT > 0) { this.stopT -= rawDt; scale = 0.08; }
    const dt = rawDt * scale;
    this.queue = this.queue.filter((q) => { if (q.t > this.time) return true; this.impact(q); return false; });
    this.applyMotion(dt);
    this.updateProjs(rawDt);
    this.grand.update(rawDt);
    this.updateDashes(rawDt);
    if (!this.ghostWarm) for (const [, v] of this.units.views) if (v.model) { this.ghostWarm = true; this.ghost(v, 0xffffff, true); break; } // compile the ghost shader once, off-screen
    if (this.ghostList?.length) this.ghostList = this.ghostList.filter((e) => { e.t += rawDt; if (e.t >= e.life) { this.scene.remove(e.g); e.mat.dispose(); return false; } e.mat.opacity = 0.45 * (1 - e.t / e.life); return true; });
    this.live = this.live.filter((e) => {
      e.t += dt; const k = e.t / e.life;
      if (k >= 1) { this.scene.remove(e.obj); e.obj.traverse((o) => { if (o.geometry !== TRAIL_GEO && !o.geometry?.userData.shared) o.geometry?.dispose(); if (o.material?.userData?.shared) return; if (o.material?.map?.userData?.own) o.material.map.dispose(); o.material?.dispose(); }); return false; }
      e.step(e.obj, k, dt, e.t); return true;
    });
    for (const d of this.decals) if (d.busy) { d.t += rawDt; const k = d.t / d.life; if (k >= 1) { d.busy = false; d.m.visible = false; } else d.m.material.opacity = (d.a0 ?? 1) * (k > 0.6 ? (1 - k) / 0.4 : 1); }
    for (const c of this.craters) if (c.busy) { c.t += rawDt; const k = c.t / c.life; if (k >= 1) { c.busy = false; c.g.visible = false; } else { const o = k > 0.6 ? (1 - k) / 0.4 : 1; c.rim.material.opacity = o; c.pit.material.opacity = 0.85 * o; c.g.position.y = -0.1 * k; } }
    for (const d of this.debris) if (d.busy) {
      d.t += dt; const a = d.p.geometry.attributes.position.array;
      for (let i = 0; i < d.n; i++) { d.vel[i * 3 + 1] -= 18 * dt; a[i * 3] += d.vel[i * 3] * dt; a[i * 3 + 1] = Math.max(0.1, a[i * 3 + 1] + d.vel[i * 3 + 1] * dt); a[i * 3 + 2] += d.vel[i * 3 + 2] * dt; if (a[i * 3 + 1] <= 0.1) { d.vel[i * 3] *= 0.8; d.vel[i * 3 + 2] *= 0.8; } }
      d.p.geometry.attributes.position.needsUpdate = true; d.p.material.opacity = Math.max(0, 1 - d.t / d.life);
      if (d.t >= d.life) { d.busy = false; d.p.visible = false; }
    }
    if (this.punchT > 0) this.punchT -= rawDt;
    if (this.dimT > 0) this.dimT -= rawDt;
    this.dim.style.opacity = this.dimT > 0 ? 1 : 0;
    if (this.shakeT > 0) { this.shakeT -= rawDt; const a = this.shakeAmp * Math.max(0, this.shakeT / 0.25); this.shakeOffset.set((Math.random() - 0.5) * a, (Math.random() - 0.5) * a, (Math.random() - 0.5) * a); }
    else { this.shakeOffset.set(0, 0, 0); this.shakeAmp = 0; }
    return scale;
  }
  applyShake(camera) {
    camera.position.add(this.shakeOffset);
    if (this.punchT > 0) { const k = this.punchT / 1.2, amt = this.punchAmt * Math.sin(Math.min(1, (1 - k) * 4) * Math.PI / 2) * k; const t = camera.userData.target; if (t) { tmpV.copy(t).sub(camera.position).normalize(); camera.position.addScaledVector(tmpV, amt); } }
  }
  dispose() { this.dim.remove(); this.grand.dispose(); }
}
