// Small GPU-friendly VFX system: pooled flipbook point-sprites (one draw call per texture+blend),
// ground decals, crossed-plane beams/columns, bone-attached emitters. Textures come from the owner's
// MonsterOrchard VFX library (white/grey masks, tinted here) -> client/public/vfx/*.webp. See docs/VFX-MAP.md.
import * as THREE from 'three';

const BASE = ((typeof import.meta !== 'undefined' && import.meta.env?.BASE_URL) || './') + 'vfx/';
// key -> file + flipbook grid. loop: flipbook is seamless (checked first/last frame continuity).
export const TEX = {
  flame: { file: 'flame_4x4', grid: [4, 4], loop: true },   // seamless 16f loop (wrap diff == adjacent diff)
  smoke: { file: 'smoke_4x4', grid: [4, 4] },               // one-shot over life (wrap pops)
  wisp: { file: 'wisp_4x4', grid: [4, 4] },                 // one-shot over life (fades out)
  glyph: { file: 'glyph_4x4', grid: [4, 4], random: true }, // atlas: random cell
  petal: { file: 'leaf_2x2', grid: [2, 2], random: true },
  pebble: { file: 'pebble_2x2', grid: [2, 2], random: true },
  ember: { file: 'ember' }, star4: { file: 'star4' }, star6: { file: 'star6' }, burst: { file: 'starburst8' },
  shard: { file: 'ice_shard' }, feather: { file: 'feather' }, droplet: { file: 'droplet' }, sun: { file: 'sun_disc' },
  ring: { file: 'ring_wave' }, ripple: { file: 'ripple_rings' }, spiral: { file: 'wind_spiral' }, whirl: { file: 'whirlpool' },
  scorch: { file: 'scorch' }, sunburst: { file: 'sunburst_cracks' }, rupture: { file: 'rupture_cracks' }, lava: { file: 'lava_cracks' },
  rift: { file: 'rift_fissures' }, frost: { file: 'frost_cracks' }, eclipse: { file: 'eclipse_ring' },
  runeOuter: { file: 'rune_outer' }, runeMiddle: { file: 'rune_middle' }, halo: { file: 'rune_halo2' },
  emVolt: { file: 'emblem_volt' }, emLight: { file: 'emblem_light' }, emUmbra: { file: 'emblem_umbra' },
  emAir: { file: 'emblem_air' }, emEmber: { file: 'emblem_ember' }, emRock: { file: 'emblem_rock' },
  lightning: { file: 'lightning_strip' }, shaft: { file: 'light_shaft' }, streak: { file: 'wind_streak' }, tendril: { file: 'tendril_strip' },
  // CC0 Brackeys VFX bundle (Picster / Kenney particles, CodeManu pre-drawn sheets, Thomas Iche flipbooks), grey masks: docs/ASSETS.md
  bSlashArc: { file: 'b_slash_arc' }, bSlashCres: { file: 'b_slash_cres' }, bSlashWide: { file: 'b_slash_wide' },
  bTwirl: { file: 'b_twirl' }, bTwirl2: { file: 'b_twirl2' }, bTrace: { file: 'b_trace' }, bTrace2: { file: 'b_trace2' },
  bGlint: { file: 'b_glint' }, bGlint6: { file: 'b_glint6' }, bCore: { file: 'b_core' }, bBolt: { file: 'b_bolt' }, bZap: { file: 'b_zap' },
  bImpact: { file: 'b_impact' }, bMuzzle: { file: 'b_muzzle' }, bRing: { file: 'b_ring' }, bRingThin: { file: 'b_ring_thin' },
  bRays: { file: 'b_rays' }, bMagic: { file: 'b_magic' }, bSmokeRing: { file: 'b_smokering' }, bDirt: { file: 'b_dirt' },
  bHit: { file: 'b_hit_6x4', grid: [6, 4] }, bElec: { file: 'b_elec_6x5', grid: [6, 5] }, bStarx: { file: 'b_starx_6x5', grid: [6, 5] },
  pixel: { file: 'pixel_square' }, // procedural 64px square (glitch pixels)
  bVortex: { file: 'b_vortex_6x5', grid: [6, 5] }, bSmoke8: { file: 'b_smoke_8x8', grid: [8, 8] },
  // 3f8 identity: hero signature inscriptions (Astra flat glyphs, white masks) + status motifs + extra MonsterOrchard masks
  sigFeudal: { file: 'sig_feudal' }, sigMage: { file: 'sig_mage' }, sigEngineer: { file: 'sig_engineer' },
  sigRanger: { file: 'sig_ranger' }, sigBrawler: { file: 'sig_brawler' }, sigShadow: { file: 'sig_shadow' },
  stStun: { file: 'st_stun' }, stSlow: { file: 'st_slow' }, stRoot: { file: 'st_root' }, stSilence: { file: 'st_silence' },
  stArmor: { file: 'st_armorbreak' }, stDmg: { file: 'st_dmgup' }, stShield: { file: 'st_shield' }, stHaste: { file: 'st_haste' },
  stHeal: { file: 'st_heal' }, stInvis: { file: 'st_invis' },
  snow: { file: 'snowflake' }, vineCracks: { file: 'vine_cracks' }, emFrost: { file: 'emblem_frost' }, emVoid: { file: 'emblem_void' },
};
// Owner rule (no generic assets): Astra-designed white RGBA masks in /fx/astra/ replace the library masks key by key
// (same tinting, single frame unless a grid is given; rot: texture rotation in rad so strips/arcs match the library facing).
const ASTRA_BASE = ((typeof import.meta !== 'undefined' && import.meta.env?.BASE_URL) || './') + 'fx/astra/';
export const ASTRA_TEX = {
  bCore: 'core', bGlint6: 'glint6', bHit: 'hit', bImpact: 'impact', bZap: 'zap', bElec: 'elec', bStarx: 'starx',
  bTrace: 'trace', bTrace2: 'trace2', bMagic: 'magic', bGlint: 'glint', bMuzzle: 'muzzle',
  ring: 'ring', bRing: 'ring-wide', bRingThin: 'ring-thin', ember: 'ember', star4: 'star4', burst: 'burst',
  bSlashArc: 'slash-arc', bSlashCres: ['slash-cres', null, Math.PI], bSlashWide: 'slash-wide', bTwirl: 'twirl', bTwirl2: 'twirl2', bRays: 'rays',
  runeOuter: 'rune-outer', runeMiddle: 'rune-middle', glyph: ['glyph_2x2', [2, 2]], streak: 'streak', shaft: ['shaft', null, Math.PI / 2],
  lightning: 'lightning', scorch: 'scorch', smoke: ['smoke', null, 0, 0.5], wisp: 'wisp',
  petal: 'petal', tendril: 'tendril', shard: 'shard', emVolt: 'volt', spiral: 'spiral', whirl: 'whirl', ripple: 'ripple',
  ghost: 'ghost', hexShield: 'hex-shield', bubble: 'bubble', timestop: 'timestop',
  droplet: 'droplet', snow: 'snow', pixel: 'pixel', bSmokeRing: 'smokering', flame: 'flame',
  pebble: 'pebble', star6: 'star6', feather: 'feather', sun: 'sun', sunburst: 'sunburst-cracks', rupture: 'rupture-cracks',
  lava: 'lava-cracks', rift: 'rift-fissures', frost: 'frost-cracks', eclipse: 'eclipse-ring', halo: 'halo', vineCracks: 'vine-cracks',
  emLight: 'em-light', emUmbra: 'em-umbra', emAir: 'em-air', emEmber: 'em-ember', emRock: 'em-rock', emFrost: 'em-frost', emVoid: 'em-void',
  bDirt: 'dirt', bVortex: 'vortex', bSmoke8: ['smoke-big', null, 0, 0.45],
};
const VFXLIB = !!(import.meta.env?.DEV && globalThis.location?.search?.includes('vfxlib'));
for (const [k, v] of Object.entries(ASTRA_TEX)) { if (VFXLIB && TEX[k]) continue; // dev only: ?vfxlib = old library masks (before/after captures)
  const [file, grid, rot, alpha] = Array.isArray(v) ? v : [v]; // alpha: opacity scale (the Astra smoke masks are denser than the library ones)
  TEX[k] = { url: ASTRA_BASE + file + '.webp', ...(grid ? { grid, random: true } : {}), ...(rot ? { rot } : {}), ...(alpha ? { alpha } : {}) };
}
const loader = new THREE.TextureLoader();
const texCache = new Map();
export function getTex(key) {
  if (!texCache.has(key)) {
    const d = TEX[key], t = loader.load(d.url || BASE + d.file + '.webp');
    if (d.rot) { t.center.set(0.5, 0.5); t.rotation = d.rot; } // mesh UVs only (point sprites never use rotated keys)
    t.colorSpace = THREE.SRGBColorSpace;
    texCache.set(key, t);
  }
  return texCache.get(key);
}
export function preloadVfx() { for (const k of Object.keys(TEX)) getTex(k); }

const VS = /* glsl */`
attribute float aSize; attribute float aAlpha; attribute float aFrame; attribute float aRot; attribute vec3 aColor;
varying float vA; varying float vF; varying float vR; varying vec3 vC;
uniform float uScale;
void main(){
  vec4 mv = modelViewMatrix * vec4(position, 1.0);
  gl_Position = projectionMatrix * mv;
  gl_PointSize = aSize * uScale / max(0.1, -mv.z);
  vA = aAlpha; vF = aFrame; vR = aRot; vC = aColor;
}`;
const FS = /* glsl */`
uniform sampler2D map; uniform vec2 uGrid;
varying float vA; varying float vF; varying float vR; varying vec3 vC;
void main(){
  vec2 p = gl_PointCoord - 0.5; float c = cos(vR), s = sin(vR);
  p = vec2(c * p.x - s * p.y, s * p.x + c * p.y) * 1.414 + 0.5;
  if (p.x < 0.0 || p.y < 0.0 || p.x > 1.0 || p.y > 1.0) discard;
  float f = floor(vF);
  vec2 cell = vec2(mod(f, uGrid.x), uGrid.y - 1.0 - floor(f / uGrid.x));
  vec4 t = texture2D(map, (cell + vec2(p.x, 1.0 - p.y)) / uGrid);
  float a = t.a * vA;
  if (a < 0.004) discard;
  gl_FragColor = vec4(vC * t.rgb, a);
}`;

const CAP = 768;
class Batch { // all particles sharing one texture + blend mode: a single THREE.Points draw call
  constructor(scene, key, additive) {
    this.key = key; this.add_k = additive ? 0.7 : 1; /* additive particles stack fast over heroes: global 0.7 cap */ this.spec = TEX[key]; this.n = 0; this.p = [];
    const g = new THREE.BufferGeometry();
    this.pos = new Float32Array(CAP * 3); this.col = new Float32Array(CAP * 3);
    this.size = new Float32Array(CAP); this.alpha = new Float32Array(CAP); this.frame = new Float32Array(CAP); this.rot = new Float32Array(CAP);
    const A = (n, arr, k) => g.setAttribute(n, new THREE.BufferAttribute(arr, k).setUsage(THREE.DynamicDrawUsage));
    A('position', this.pos, 3); A('aColor', this.col, 3); A('aSize', this.size, 1); A('aAlpha', this.alpha, 1); A('aFrame', this.frame, 1); A('aRot', this.rot, 1);
    const grid = this.spec.grid || [1, 1];
    this.frames = grid[0] * grid[1];
    const mat = new THREE.ShaderMaterial({
      vertexShader: VS, fragmentShader: FS, transparent: true, depthWrite: false,
      blending: additive ? THREE.AdditiveBlending : THREE.NormalBlending,
      uniforms: { map: { value: getTex(key) }, uGrid: { value: new THREE.Vector2(grid[0], grid[1]) }, uScale: { value: 500 } },
    });
    this.points = new THREE.Points(g, mat);
    this.points.frustumCulled = false; this.points.renderOrder = additive ? 12 : 11;
    this.points.onBeforeRender = (r, s, cam) => { mat.uniforms.uScale.value = r.getDrawingBufferSize(_v2).y * 0.5 * cam.projectionMatrix.elements[5]; };
    scene.add(this.points);
  }
  add(o) { if (this.p.length < CAP * (globalThis.__kaFxCap ?? 1)) this.p.push(o); } // __kaFxCap: render/quality.js governor
  update(dt) {
    const P = this.p; let w = 0;
    for (let i = 0; i < P.length; i++) {
      const o = P[i]; o.age += dt;
      if (o.age >= o.life) continue;
      const k = o.age / o.life;
      o.vx += o.ax * dt; o.vy += o.ay * dt; o.vz += o.az * dt;
      const dr = Math.max(0, 1 - o.drag * dt); o.vx *= dr; o.vy *= dr; o.vz *= dr;
      o.x += o.vx * dt; o.y += o.vy * dt; o.z += o.vz * dt;
      let bx = o.x, by = o.y, bz = o.z;
      if (o.follow) { const a = o.follow(); if (a) { bx += a.x; by += a.y; bz += a.z; } }
      this.pos[w * 3] = bx; this.pos[w * 3 + 1] = by; this.pos[w * 3 + 2] = bz;
      this.col[w * 3] = o.r; this.col[w * 3 + 1] = o.g; this.col[w * 3 + 2] = o.b;
      this.size[w] = o.s0 + (o.s1 - o.s0) * k;
      // alpha envelope: quick fade-in (fi), fade-out over the last (fo) part of life, optional flicker
      const fi = o.fi ? Math.min(1, k / o.fi) : 1, fo = Math.min(1, (1 - k) / o.fo);
      this.alpha[w] = this.add_k * o.a * fi * fo * (o.flick ? 0.65 + 0.35 * Math.sin(o.age * 40 + o.seed * 9) : 1);
      this.frame[w] = this.spec.random ? o.cell : this.spec.loop || o.fps ? Math.floor(o.f0 + o.age * (o.fps || 24)) % this.frames : Math.min(this.frames - 1, Math.floor(k * this.frames));
      o.rz += o.rs * dt; this.rot[w] = o.rz;
      P[w++] = o;
    }
    P.length = w;
    const g = this.points.geometry;
    g.setDrawRange(0, w);
    for (const n of ['position', 'aColor', 'aSize', 'aAlpha', 'aFrame', 'aRot']) g.attributes[n].needsUpdate = true;
  }
}
const _v2 = new THREE.Vector2();
const _v = new THREE.Vector3();
const rnd = (a, b) => (b == null ? a : a + Math.random() * (b - a));
const C = new THREE.Color();
const PLANE = new THREE.PlaneGeometry(1, 1);

export class VfxSystem {
  constructor(scene) {
    this.scene = scene; this.batches = new Map(); this.meshes = []; this.emitters = []; this.timers = []; this.time = 0;
    this.matPool = [];
  }
  batch(key, additive = true) {
    const id = key + (additive ? '+' : '');
    if (!this.batches.has(id)) this.batches.set(id, new Batch(this.scene, key, additive));
    return this.batches.get(id);
  }
  // Loading-time warm-up (main.js -> Quality.prewarm): one textured mesh per blend mode, compiled before the first cast.
  warmObjs() {
    return [new THREE.Mesh(PLANE, this.mat('bCore', true, 0xffffff)), new THREE.Mesh(PLANE, this.mat('ring', false, 0xffffff))];
  }
  later(t, fn) { if (t <= 0) fn(); else this.timers.push({ t: this.time + t, fn }); }

  // --- particles ---
  // at: Vector3-like origin (or getter for follow); o: { tex, n, life, size:[s0,s1], speed, up, spread, acc, drag, color, alpha, shape, radius, normal, fps, rotSpeed, follow }
  burst(at, o) {
    const b = this.batch(o.tex, o.additive !== false);
    const col = C.set(o.color ?? 0xffffff); const n = o.n ?? 10;
    const base = typeof at === 'function' ? null : at;
    for (let i = 0; i < n; i++) {
      const ang = Math.random() * Math.PI * 2, r = (o.radius ?? 0) * (o.shape === 'ring' ? 1 : Math.sqrt(Math.random()));
      const sp = rnd(...(Array.isArray(o.speed) ? o.speed : [o.speed ?? 0]));
      const dirY = o.up ?? 0.5;
      const ox = Math.cos(ang) * r, oz = Math.sin(ang) * r;
      const hx = o.radial === false ? (Math.random() - 0.5) : Math.cos(ang), hz = o.radial === false ? (Math.random() - 0.5) : Math.sin(ang);
      const life = rnd(...(Array.isArray(o.life) ? o.life : [o.life ?? 0.6]));
      const sz = o.size ?? [0.5, 0.1], jit = rnd(0.75, 1.25);
      b.add({
        x: (base ? base.x : 0) + ox + (o.dir ? o.dir.x * Math.random() * (o.len ?? 0) : 0),
        y: (base ? base.y : 0) + (o.y ?? 0) + rnd(0, o.height ?? 0),
        z: (base ? base.z : 0) + oz + (o.dir ? o.dir.z * Math.random() * (o.len ?? 0) : 0),
        vx: hx * sp * (1 - dirY) + (o.vel?.x ?? 0), vy: sp * dirY * rnd(0.6, 1.2) + (o.vel?.y ?? 0), vz: hz * sp * (1 - dirY) + (o.vel?.z ?? 0),
        ax: o.acc?.[0] ?? 0, ay: o.acc?.[1] ?? 0, az: o.acc?.[2] ?? 0, drag: o.drag ?? 0,
        age: 0, life, s0: sz[0] * jit, s1: sz[1] * jit, a: (o.alpha ?? 1) * (TEX[o.tex]?.alpha ?? 1), fi: o.fadeIn ?? 0.08, fo: o.fadeOut ?? 0.4, flick: o.flicker,
        r: col.r, g: col.g, b: col.b, rz: o.rot ?? (o.upright ? 0 : Math.random() * 6.28), rs: o.upright ? 0 : rnd(-(o.rotSpeed ?? 1), o.rotSpeed ?? 1),
        f0: Math.floor(Math.random() * 16), fps: o.fps, cell: Math.floor(Math.random() * (b.frames)) % b.frames, seed: Math.random(),
        follow: typeof at === 'function' ? at : null,
      });
    }
  }
  // emitter: spawns o.rate particles/s for o.duration seconds at the (possibly moving) anchor getter
  emit(anchor, o) {
    const e = { anchor, o, left: o.duration ?? 1, acc: 0, alive: o.alive };
    this.emitters.push(e); return e;
  }

  // --- meshes: ground decals, upright billboards-free planes, beams ---
  mat(key, additive, color, opacity = 1) {
    const m = new THREE.MeshBasicMaterial({ map: getTex(key), color, transparent: true, depthWrite: false, opacity, side: THREE.DoubleSide, blending: additive === false ? THREE.NormalBlending : THREE.AdditiveBlending });
    return m;
  }
  // ground decal: o { tex, size:[s0,s1], life, color, alpha, spin, fadeIn, fadeOut, follow(getter), loopPulse, y }
  decal(at, o) {
    const m = new THREE.Mesh(PLANE, this.mat(o.tex, o.additive, o.color ?? 0xffffff));
    m.rotation.x = -Math.PI / 2; m.renderOrder = 10;
    const g = new THREE.Group(); g.add(m); this.scene.add(g);
    const fx = { obj: g, mesh: m, t: 0, life: o.life ?? 1, o, at, kind: 'decal' };
    this.place(fx, 0); this.meshes.push(fx); return fx;
  }
  // beam: crossed planes from a to b (getters or vectors). o { tex, width, life, color, flicker, scroll }
  beam(a, b, o) {
    const g = new THREE.Group();
    const mat = this.mat(o.tex, o.additive, o.color ?? 0xffffff);
    for (let i = 0; i < 2; i++) { const m = new THREE.Mesh(PLANE, mat); m.rotation.x = i * Math.PI / 2; m.renderOrder = 12; g.add(m); }
    this.scene.add(g);
    const fx = { obj: g, mat, t: 0, life: o.life ?? 0.3, o, a, b, kind: 'beam' };
    if (o.flicker || o.scroll) { mat.map = getTex(o.tex).clone(); mat.map.wrapS = THREE.RepeatWrapping; mat.map.needsUpdate = true; }
    this.place(fx, 0); this.meshes.push(fx); return fx;
  }
  // custom mesh with the same lifetime/fade handling: o { life, alive, fadeIn, place(fx, env) }
  custom(obj, o) { this.scene.add(obj); const fx = { obj, mat: obj.material, t: 0, life: o.life ?? 1, o, kind: 'custom' }; this.meshes.push(fx); return fx; }
  place(fx, k) {
    const o = fx.o;
    const env = Math.min(1, fx.t / (o.fadeIn ?? 0.06)) * Math.min(1, (1 - k) / (o.fadeOut ?? 0.35)) * (fx.dying != null ? Math.max(0, 1 - (fx.t - fx.dying) / (o.fadeOutS ?? 0.3)) : 1);
    if (fx.kind === 'custom') { o.place(fx, env); return; }
    if (fx.kind === 'decal') {
      const p = typeof fx.at === 'function' ? fx.at() : fx.at;
      if (p) fx.obj.position.set(p.x, (p.y ?? 0) + (o.y ?? 0.06), p.z);
      const sz = o.size ?? [1, 1];
      let s = o.ease === 'out' ? sz[0] + (sz[1] - sz[0]) * (1 - (1 - k) ** 3) : sz[0] + (sz[1] - sz[0]) * k;
      if (o.pulse) s *= 1 + 0.06 * Math.sin(fx.t * Math.PI * 2 * o.pulse);
      fx.obj.scale.setScalar(s);
      fx.mesh.rotation.z = (o.rot ?? 0) + fx.t * (o.spin ?? 0);
      fx.mesh.material.opacity = (o.alpha ?? 1) * env;
    } else {
      const a = typeof fx.a === 'function' ? fx.a() : fx.a, b = typeof fx.b === 'function' ? fx.b() : fx.b;
      if (!a || !b) return;
      _v.set(b.x - a.x, b.y - a.y, b.z - a.z);
      const len = _v.length() || 0.001;
      fx.obj.position.set((a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2);
      fx.obj.quaternion.setFromUnitVectors(X_AXIS, _v.normalize());
      const w = (o.width ?? 0.6) * (o.grow ? Math.min(1, fx.t / o.grow) : 1) * (o.shrink ? 1 - k * 0.8 : 1);
      fx.obj.scale.set(len, w, w);
      fx.mat.opacity = (o.additive === false ? 1 : 0.6) * (o.alpha ?? 1) * env * (o.flicker ? 0.6 + 0.4 * Math.random() : 1);
      if (o.flicker && Math.random() < 0.3) { const m = fx.mat.map, f = Math.random() < 0.5 ? -1 : 1; m.repeat.set(f, Math.random() < 0.5 ? -1 : 1); m.offset.set(f < 0 ? 1 : 0, m.repeat.y < 0 ? 1 : 0); } // mirror, never offset: Astra strips fade at both ends (an offset would cut a gap)
      if (o.scroll) fx.mat.map.offset.x -= o.scroll * 0.016;
    }
  }
  update(dt) {
    this.time += dt;
    if (this.timers.length) { const due = this.timers.filter((t) => t.t <= this.time); this.timers = this.timers.filter((t) => t.t > this.time); for (const t of due) t.fn(); }
    this.emitters = this.emitters.filter((e) => {
      e.left -= dt;
      if (e.left <= 0 || (e.alive && !e.alive())) return false;
      const p = e.anchor(); if (!p) return true;
      e.acc += e.o.rate * dt;
      const n = Math.floor(e.acc); e.acc -= n;
      if (n > 0) this.burst(e.o.local ? e.anchor : { x: p.x, y: p.y, z: p.z }, { ...e.o, n });
      return true;
    });
    this.meshes = this.meshes.filter((fx) => {
      fx.t += dt;
      const k = fx.t / fx.life;
      if (fx.o.alive && fx.dying == null && !fx.o.alive()) fx.dying = fx.t; // fade out 0.3s instead of popping
      if (k >= 1 || (fx.dying != null && fx.t - fx.dying > (fx.o.fadeOutS ?? 0.3))) {
        this.scene.remove(fx.obj); (fx.mesh?.material || fx.mat).dispose(); if (fx.mat?.map && (fx.o.flicker || fx.o.scroll)) fx.mat.map.dispose();
        return false;
      }
      this.place(fx, k); return true;
    });
    for (const b of this.batches.values()) b.update(dt);
  }
  dispose() {
    for (const fx of this.meshes) this.scene.remove(fx.obj);
    for (const b of this.batches.values()) { this.scene.remove(b.points); b.points.geometry.dispose(); b.points.material.dispose(); }
    this.batches.clear(); this.meshes = []; this.emitters = [];
  }
}
const X_AXIS = new THREE.Vector3(1, 0, 0);
