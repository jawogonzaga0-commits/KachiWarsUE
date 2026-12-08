import * as THREE from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import * as SkeletonUtils from 'three/examples/jsm/utils/SkeletonUtils.js';
import { CREEPS } from '@kachi/shared/src/creeps.js';
import { rimLight } from './lightpool.js';
import { assetUrl } from '../asset-url.js';
const _s = new THREE.Sphere(new THREE.Vector3(), 3); // off-screen animation check (render/quality.js sets __kaFrustum)

// Creep visuals: GLB models for bosses (client/public/models/creeps/<kind>.glb) with a
// procedural low-poly fallback; procedural meshes for the small/common creeps.
import { GUARDIAN } from '@kachi/shared/src/guardians.js';
import { markShared, disposeTree } from './dispose.js';
import { LegendDecor, legendPlaceholder } from './legends.js';
import { assemble } from './parts.js';
const SUMMON_PARTS = { 'legend-founders-drone': 'body', 'legend-popup': 'window' }; // kind -> part that replaces the procedural body
const isLegend = (k) => !!CREEPS[k]?.legendary || k === 'legend-penguin-fork';
// Base Guardians render through the creep path (client-only entry; server units carry heroId 'guardian').
CREEPS.guardian ??= { id: 'guardian', name: GUARDIAN.name, size: 'boss', attackCd: GUARDIAN.attackCd, mesh: 'guardian' };
export const GLB_KINDS = new Set(['guardian', 'overclock-dragon', 'firewall-colossus', 'ransomware-hydra', 'kernel-panic-avatar', 'botnet-queen',
  'zero-day-phantom', 'memory-leak-leviathan', 'blue-screen-titan', 'adware-overlord', 'spyware-stalker', 'rootkit-behemoth', 'bios-wraith',
  'malware-mite', 'kernel-panic-elemental', 'trojan-knight', 'glitch-bug', 'popup-swarm', 'ransomware-brute', 'overheat-golem', 'firewall-sentinel']); // small/common Tripo GLBs (owner 5 Dec: no procedural stand-ins)
// Legends of IT bodies (TRIPO-QUEUE L1-L6): models/creeps/legends-<boss>-body.glb, loaded ONLY when listed in
// models/creeps/ready-legends.json (Tripo agent appends the GLB base name, e.g. "legends-penguin-sage-body"; no 404 probing).
// Placeholder (legends.js) until then; floating decor parts stay attached to obj either way. Forked penguins reuse the sage body.
const legendGlb = (k) => `legends-${(k === 'legend-penguin-fork' ? 'legend-penguin-sage' : k).slice(7)}-body`;
let readyLegends = null;
const legendReady = () => (readyLegends ??= fetch(assetUrl('models/creeps/ready-legends.json')).then((r) => (r.ok ? r.json() : [])).then((a) => new Set(Array.isArray(a) ? a : [])).catch(() => new Set()));
const LEGEND_H = 4.0;
const HEIGHT = { small: 0.9, medium: 1.5, big: 3.2, boss: 4.8 }; // owner 5 Dec: minions/mites stay small
const KIND_H = { 'malware-mite': 0.55, 'glitch-bug': 1.1, 'popup-swarm': 1.6 }; // mite is a flat model: height 0.55 ~ 1.2 m footprint
const FALLBACK_SCALE = { small: 1, medium: 1, big: 1.15, boss: 1.4 };

const fm = (color, emissive = 0, ei = 1) => new THREE.MeshStandardMaterial({ color, emissive, emissiveIntensity: ei, flatShading: true, roughness: 0.6 });
const glow = (r, g, b) => new THREE.MeshBasicMaterial({ color: new THREE.Color(r, g, b), toneMapped: false });
const NAVY = 0x0d1b3d, RED = 0xd7262e, WHITE = 0xe6ecf5;
function add(g, geo, m, x = 0, y = 0, z = 0) { const o = new THREE.Mesh(geo, m); o.position.set(x, y, z); o.castShadow = true; g.add(o); return o; }
const B = (w, h, d) => new THREE.BoxGeometry(w, h, d);

const BUILD = {
  guardian(g) { // server-tower golem with a turret arm (fallback until the GLB loads)
    const navy = fm(0x1f3a78), red = fm(RED, 0x400000), white = fm(WHITE);
    add(g, B(1.8, 2.4, 1.3), navy, 0, 2.4, 0);
    for (let i = 0; i < 4; i++) add(g, B(1.4, 0.12, 0.05), glow(0.4, 1.8, 2.6), 0, 1.6 + i * 0.45, 0.67);
    add(g, B(1.0, 0.7, 0.9), white, 0, 4.0, 0); add(g, B(0.7, 0.14, 0.05), glow(0.4, 1.8, 2.6), 0, 4.05, 0.46);
    for (const s of [-1, 1]) { add(g, B(0.7, 1.2, 0.7), navy, s * 0.55, 0.6, 0).userData.leg = s; add(g, B(0.6, 0.6, 0.6), red, s * 1.25, 3.3, 0); }
    const gun = add(g, new THREE.CylinderGeometry(0.35, 0.45, 1.8, 8), white, 1.35, 2.5, 0.5); gun.rotation.x = Math.PI / 2;
    add(g, new THREE.CylinderGeometry(0.25, 0.25, 0.1, 12), glow(0.5, 2, 2.6), 1.35, 2.5, 1.42).rotation.x = Math.PI / 2;
    add(g, B(0.6, 1.4, 0.6), navy, -1.3, 2.6, 0);
  },
  'glitch-bug'(g) {
    const body = add(g, new THREE.SphereGeometry(0.45, 6, 4), fm(RED, 0x400000), 0, 0.4); body.scale.set(1, 0.6, 1.4);
    add(g, new THREE.SphereGeometry(0.22, 5, 4), fm(NAVY), 0, 0.45, 0.6);
    for (const s of [-1, 1]) { add(g, B(0.08, 0.08, 0.08), glow(0.5, 2, 2.4), s * 0.1, 0.52, 0.8); for (const z of [-0.3, 0, 0.3]) add(g, B(0.5, 0.05, 0.05), fm(NAVY), s * 0.45, 0.25, z).userData.leg = s * (z ? Math.sign(z) : -1); }
    add(g, B(0.04, 0.4, 0.04), fm(WHITE), 0.1, 0.75, 0.6).rotation.z = -0.4;
  },
  'popup-swarm'(g) { // three angry popup windows orbiting a core
    const core = add(g, new THREE.OctahedronGeometry(0.25), glow(2, 0.3, 0.4), 0, 1, 0); core.userData.spin = 3;
    const ring = new THREE.Group(); ring.position.y = 1; ring.userData.spin = 1.6; g.add(ring);
    for (let i = 0; i < 3; i++) {
      const w = new THREE.Group(), a = (i / 3) * Math.PI * 2;
      w.position.set(Math.cos(a) * 0.65, (i - 1) * 0.15, Math.sin(a) * 0.65); w.rotation.y = -a + Math.PI / 2;
      add(w, B(0.7, 0.5, 0.06), fm(WHITE));
      add(w, B(0.7, 0.1, 0.07), fm(RED, 0x500000), 0, 0.22, 0.01);
      add(w, B(0.58, 0.32, 0.02), glow(0.3, 1.2, 1.8), 0, -0.04, 0.04);
      add(w, B(0.08, 0.08, 0.02), glow(2.2, 0.2, 0.2), 0.27, 0.22, 0.05);
      ring.add(w);
    }
  },
  'malware-mite'(g) {
    add(g, new THREE.IcosahedronGeometry(0.7, 0), fm(0x7a2fd0, 0x2a0a50), 0, 0.6).scale.y = 0.7;
    for (const s of [-1, 1]) add(g, B(0.12, 0.12, 0.5), fm(0xffffff, 0x666666), s * 0.25, 0.8, 0.65);
    for (const s of [-1, 1]) add(g, B(0.1, 0.1, 0.06), glow(2.2, 0.3, 0.3), s * 0.2, 0.75, 0.62);
    for (const s of [-1, 1]) for (const z of [-0.35, 0.35]) { const l = add(g, B(0.9, 0.08, 0.08), fm(0x3a1670), s * 0.6, 0.35, z); l.rotation.z = s * 0.5; l.userData.leg = s * Math.sign(z); }
    add(g, new THREE.ConeGeometry(0.15, 0.4, 4), glow(0.4, 1.6, 2.2), 0, 1.15, -0.1);
  },
  'trojan-knight'(g) { // horse-headed armoured knight, lance + shield
    const navy = fm(0x1f3a78), white = fm(WHITE), red = fm(RED, 0x300000);
    add(g, B(0.9, 1.0, 0.6), navy, 0, 1.3, 0);
    for (const s of [-1, 1]) add(g, B(0.3, 0.8, 0.3), fm(NAVY), s * 0.25, 0.4, 0).userData.leg = s;
    const head = add(g, B(0.4, 0.7, 0.45), white, 0, 2.05, 0.1); head.rotation.x = 0.35;
    add(g, B(0.3, 0.3, 0.55), white, 0, 2.2, 0.4);
    add(g, B(0.1, 0.5, 0.5), red, 0, 2.35, -0.1); // mane
    add(g, B(0.3, 0.06, 0.04), glow(0.4, 1.8, 2.4), 0, 2.25, 0.68);
    const sh = add(g, B(0.1, 0.9, 0.7), red, -0.6, 1.3, 0.2); add(sh, B(0.04, 0.4, 0.3), glow(0.4, 1.6, 2.2), -0.06, 0, 0);
    const lance = add(g, new THREE.ConeGeometry(0.1, 2.2, 6), white, 0.6, 1.3, 0.7); lance.rotation.x = Math.PI / 2;
  },
  'kernel-panic-elemental'(g) { // floating crystal with orbiting shards
    const c = add(g, new THREE.OctahedronGeometry(0.55), fm(0x7a2fd0, 0x5a20c0, 1.4), 0, 1.5, 0); c.scale.y = 1.5; c.userData.spin = 1;
    add(g, new THREE.OctahedronGeometry(0.22), glow(0.6, 2, 2.6), 0, 1.5, 0);
    const orb = new THREE.Group(); orb.position.y = 1.5; orb.userData.spin = -2.2; g.add(orb);
    for (let i = 0; i < 5; i++) { const a = (i / 5) * Math.PI * 2; add(orb, new THREE.TetrahedronGeometry(0.16), i % 2 ? glow(2.2, 0.3, 0.4) : glow(0.4, 1.6, 2.4), Math.cos(a) * 0.9, Math.sin(a * 2) * 0.25, Math.sin(a) * 0.9); }
    const l = rimLight(0x9a5cff, 5, 6); l.position.y = 1.5; g.add(l);
  },
  'overheat-golem'(g) {
    const hot = fm(RED, 0x8a1a00), dark = fm(0x2a1a1a, 0x300800);
    add(g, B(1.6, 1.5, 1.1), hot, 0, 1.6, 0); add(g, B(0.9, 0.7, 0.8), dark, 0, 2.7, 0);
    for (const s of [-1, 1]) { add(g, B(0.5, 1.3, 0.5), dark, s * 1.1, 1.5, 0); add(g, B(0.55, 0.9, 0.55), dark, s * 0.45, 0.45, 0).userData.leg = s; }
    add(g, B(0.5, 0.12, 0.05), new THREE.MeshBasicMaterial({ color: 0xff5a2a }), 0, 2.75, 0.42);
    for (const x of [-0.5, 0, 0.5]) add(g, B(0.12, 0.6, 0.3), dark, x, 2.2, -0.6); // heatsink fins
    const l = rimLight(0xff3d1a, 8, 8); l.position.y = 2; g.add(l);
  },
  'ransomware-brute'(g) { // hulking navy brute with a padlock chest and chain fists
    const navy = fm(0x1f3a78), dark = fm(NAVY), red = fm(RED, 0x500000);
    add(g, B(2.0, 1.6, 1.2), navy, 0, 2.0, 0); add(g, B(0.8, 0.6, 0.7), dark, 0, 3.0, 0.15);
    add(g, B(0.5, 0.1, 0.05), glow(2.4, 0.2, 0.2), 0, 3.05, 0.52);
    add(g, B(0.8, 0.7, 0.2), red, 0, 1.9, 0.65); // padlock body
    add(g, new THREE.TorusGeometry(0.28, 0.07, 6, 12, Math.PI), fm(WHITE), 0, 2.25, 0.65);
    add(g, B(0.12, 0.25, 0.05), glow(0.4, 1.8, 2.4), 0, 1.85, 0.77);
    for (const s of [-1, 1]) { add(g, B(0.55, 1.4, 0.55), dark, s * 1.35, 1.8, 0); add(g, B(0.8, 0.8, 0.8), red, s * 1.4, 0.9, 0.15); add(g, B(0.6, 1.1, 0.6), dark, s * 0.55, 0.55, 0).userData.leg = s; }
  },
  'firewall-sentinel'(g) { // brick-wall guardian with a white shield and cyan visor
    const brick = fm(0xa8202a, 0x300000), mortar = glow(1.6, 0.25, 0.15), white = fm(WHITE);
    for (let r = 0; r < 4; r++) for (let c = 0; c < 3; c++) add(g, B(0.56, 0.36, 0.9), brick, (c - 1) * 0.6 + (r % 2 ? 0.15 : -0.15), 1.0 + r * 0.4, 0);
    add(g, B(1.7, 1.6, 0.8), mortar, 0, 1.6, 0);
    add(g, B(1.0, 0.6, 0.8), fm(NAVY), 0, 2.9, 0); add(g, B(0.8, 0.12, 0.05), glow(0.4, 1.8, 2.6), 0, 2.95, 0.42);
    for (const s of [-1, 1]) add(g, B(0.5, 0.8, 0.5), fm(NAVY), s * 0.45, 0.4, 0).userData.leg = s;
    const sh = add(g, new THREE.CylinderGeometry(0.75, 0.75, 0.12, 6), white, -1.2, 1.8, 0.3); sh.rotation.z = Math.PI / 2;
    add(g, B(0.05, 0.5, 0.5), glow(0.4, 1.6, 2.2), -1.28, 1.8, 0.3);
  },
  'blue-screen-titan'(g) {
    const frame = fm(0x111522);
    add(g, B(4.6, 3.2, 0.5), frame, 0, 4.2, 0);
    const scr = add(g, B(4.2, 2.8, 0.05), new THREE.MeshBasicMaterial({ color: 0x1f5bff }), 0, 4.2, 0.28);
    const back = scr.clone(); back.position.z = -0.28; g.add(back);
    add(g, B(4.75, 0.08, 0.6), glow(0.4, 1.6, 2.4), 0, 5.84, 0);
    const w = new THREE.MeshBasicMaterial({ color: 0xffffff });
    add(g, B(1.0, 0.25, 0.06), w, -1.2, 5.0, 0.31); add(g, B(2.6, 0.12, 0.06), w, -0.2, 4.4, 0.31); add(g, B(2.2, 0.12, 0.06), w, -0.4, 4.1, 0.31);
    add(g, B(0.5, 1.8, 0.5), frame, 0, 1.9, -0.1); add(g, B(2.4, 0.3, 1.4), frame, 0, 0.9, 0);
    for (const s of [-1, 1]) add(g, B(0.5, 0.9, 0.5), frame, s * 0.8, 0.45, 0).userData.leg = s;
    const l = rimLight(0x1f5bff, 20, 14); l.position.set(0, 4, 2); g.add(l);
  },
};

export function proceduralCreep(kind) {
  const def = CREEPS[kind] || {};
  const g = new THREE.Group();
  const build = BUILD[kind] || BUILD[def.mesh] || BUILD['overheat-golem'];
  build(g);
  if (!BUILD[kind]) g.scale.setScalar(FALLBACK_SCALE[def.size] || 1);
  return g;
}

const loader = new GLTFLoader();
const forkMats = new Map();
const forkMat = (m) => { if (!forkMats.has(m)) { const c = m.clone(); c.transparent = true; c.opacity = 0.65; c.userData.shared = true; forkMats.set(m, c); } return forkMats.get(m); };
const cache = {};
function loadCreep(kind) {
  if (isLegend(kind)) { const n = legendGlb(kind); return (cache[n] ??= legendReady().then((r) => (r.has(n) || r.has(n + '.glb') ? new Promise((res) => loader.load(assetUrl(`models/creeps/${n}.glb`), (g) => { markShared(g.scene); res(g); }, undefined, () => res(null))) : null))); }
  if (!GLB_KINDS.has(kind)) return Promise.resolve(null);
  return (cache[kind] ??= new Promise((res) => loader.load(assetUrl(`models/creeps/${kind}.glb`), (g) => { markShared(g.scene); res(g); }, undefined, () => res(null))));
}

// Loading-time warm-up (render/quality.js prewarm): fetch every creep GLB before creeps spawn.
export const preloadCreeps = () => Promise.all([...GLB_KINDS, ...Object.keys(CREEPS).filter((k) => CREEPS[k].legendary)].map(loadCreep)); // legends resolve null until ready

// Builds the visual for one creep kind. Returns { obj, swap(promise) } where obj is a group
// that later receives the GLB model (replacing the fallback) if one exists.
export class CreepVisual {
  static hooks = null; // { burst(x,z,color,r), shake(a), loot(x,z) } set by main.js
  constructor(kind) {
    this.kind = kind;
    this.def = CREEPS[kind] || {};
    this.obj = new THREE.Group();
    const sp = SUMMON_PARTS[kind]; // legend summons: Astra -> Tripo part set (render/parts.js), procedural body = fallback
    this.body = isLegend(kind) ? legendPlaceholder(kind) : sp ? (this.parts = assemble(kind, { [sp]: () => proceduralCreep(kind) })) : proceduralCreep(kind);
    this.obj.add(this.body);
    if (isLegend(kind)) this.decor = new LegendDecor(kind, this.obj); // name plate + floating parts + joke banners (render/legends.js)
    this.mixer = null; this.t = Math.random() * 10; this.lunge = 0;
    loadCreep(kind).then((gltf) => {
      if (!gltf || this.disposed) return;
      const model = SkeletonUtils.clone(gltf.scene);
      const box = new THREE.Box3().setFromObject(model);
      const h = box.max.y - box.min.y || 1;
      const H = kind === 'blue-screen-titan' ? 6.5 : isLegend(kind) ? (kind === 'legend-penguin-fork' ? LEGEND_H * 0.7 : LEGEND_H) : (KIND_H[this.def.id] ?? HEIGHT[this.def.size] ?? 3);
      model.scale.setScalar(H / h);
      model.position.y = -box.min.y * (H / h);
      if (kind === 'popup-swarm') model.rotation.x = -Math.PI / 6; // tilt the window back ~30 deg so the top-down camera sees its face
      model.traverse((o) => { if (o.isMesh) { o.castShadow = true; if (o.material) o.material.envMapIntensity = 1.2; } });
      if (kind === 'legend-penguin-fork') model.traverse((o) => { if (o.isMesh && o.material && !Array.isArray(o.material)) o.material = forkMat(o.material); }); // ghostly copy, cached (no per-spawn compile)
      const holder = new THREE.Group(); holder.add(model);
      const rim = rimLight(kind === 'overclock-dragon' || kind === 'ransomware-hydra' ? 0xff3d45 : 0x3fd6ff, 6, H * 2.5); // pooled (render/lightpool.js): no light-count shader recompiles
      rim.position.set(0, H * 0.6, H * 0.6); holder.add(rim);
      this.obj.remove(this.body); disposeTree(this.body); this.body = holder; this.obj.add(holder);
      if (gltf.animations?.length) {
        this.mixer = new THREE.AnimationMixer(model);
        const pick = (re) => gltf.animations.find((a) => re.test(a.name));
        for (const t of gltf.animations) for (const tr of t.tracks) if (/(hips|root|pelvis)\.position$/i.test(tr.name)) { const v = tr.values, x0 = v[0], z0 = v[2]; for (let i = 0; i < v.length; i += 3) { v[i] = x0; v[i + 2] = z0; } } // in place
        const c = { idle: pick(/idle|breath|stand/i), walk: pick(/walk|run|move/i), attack: pick(/attack|punch|slash|bite|swing|smash|box|kick|strike/i), hurt: pick(/hit_to|hurt|react|damage/i), die: pick(/fall|die|death|dead|defeat/i) };
        this.acts = {}; for (const [k, v] of Object.entries(c)) if (v) this.acts[k] = this.mixer.clipAction(v);
        if (this.acts.die) { this.acts.die.setLoop(THREE.LoopOnce); this.acts.die.clampWhenFinished = true; }
        if (this.acts.attack) this.acts.attack.setLoop(THREE.LoopOnce);
        this.clipState(this.acts.idle ? 'idle' : null);
      }
    });
  }
  // body type -> attack/death style (spec 3e): bite (beasts/serpents), slam (golems/humanoids), beam (floaters), claw (bugs)
  get bodyType() { return this._bodyType ??= /popup|elemental|phantom|wraith|adware|avatar/.test(this.kind) ? 'float' : /dragon|stalker|hydra|leviathan|queen/.test(this.kind) ? 'beast' : /golem|brute|sentinel|colossus|titan|behemoth|knight|guardian/.test(this.kind) ? 'golem' : 'bug'; }
  roar() { this.roarT = 1.1; }
  get big() { return this.def.size === 'boss' || !!this.def.evolving || !!this.def.areaBoss || !!this.def.boss; }
  // server 'atk': wind-up, blow lands exactly at pointS (server attack point), then recover
  attack(pointS) {
    this.atk = { t: 0, p: Math.max(0.08, pointS), rec: this.big ? 0.45 : 0.25 };
    const a = this.acts?.attack; if (a) { const D = a.getClip().duration; a.reset(); a.timeScale = Math.min(3, Math.max(0.5, (D * 0.45) / this.atk.p)); this.clipState('attack', true, 0.15); } // clip hit frame ~45%
  }
  // Crossfade rules (spec 3g): idle<->walk 0.2 s, walk<->attack 0.15 s; loops keep their phase (no reset).
  clipState(k, force, fade = 0.2) {
    const a = k && this.acts?.[k]; if (!a || (this.cur === a && !force)) return;
    if (a.loop === THREE.LoopOnce || !a.isRunning()) { if (!force) a.reset(); } a.enabled = true; a.setEffectiveTimeScale(a.timeScale || 1);
    if (this.cur && this.cur !== a) a.crossFadeFrom(this.cur, fade, false); else a.fadeIn(fade);
    a.play(); this.cur = a; this.curK = k;
  }
  flinch() { this.hitT = 0.18; }
  legendFx(f) { this.decor?.onFx(f); }
  update(u, dt, dead) { this._update(u, dt, dead); this.decor?.update(u, dt, dead, this.body); if (!dead) this.parts?.tick(dt); }
  _update(u, dt, dead) {
    this.t += dt;
    if (this.mixer) { // perf: off-screen creeps animate at ~8 Hz (invisible), on-screen every frame
      const fr = globalThis.__kaFrustum; this.mdt = (this.mdt || 0) + dt;
      if (!fr || this.mdt > 0.12 || fr.intersectsSphere((_s.center.set(u.x, 1, u.z), _s))) { this.mixer.update(this.mdt); this.mdt = 0; }
    }
    const b = this.body, big = this.big, float = /popup|kernel-panic-elemental|phantom|wraith|avatar|adware/.test(this.kind);
    if (dead && this.acts?.die && !this.deadT) this.clipState('die');
    if (dead) { // take-down per body type; bosses: shudder -> blow apart (shake + loot burst)
      const first = !this.deadT; this.deadT = (this.deadT || 0) + dt;
      const H = CreepVisual.hooks, x = u.x, z = u.z, body = this.bodyType, dur = big ? 1.8 : body === 'float' ? 0.7 : 1.0, k = Math.min(1, this.deadT / dur);
      if (first) H?.burst?.(x, z, body === 'float' ? 0xb06bff : 0x3fd6ff, big ? 3 : 1.5);
      if (big) {
        if (k < 0.45) { b.position.x = Math.sin(this.deadT * 60) * 0.12; b.rotation.z = Math.sin(this.deadT * 40) * 0.05; } // stage 1: shudder
        else { if (!this.boom) { this.boom = 1; H?.shake?.(0.8); H?.burst?.(x, z, 0xff3d45, 5); H?.burst?.(x, z, 0xffffff, 3); H?.loot?.(x, z); } // stage 2: explode
          const e = (k - 0.45) / 0.55; b.position.y = -e * e * 2.5; b.rotation.z = e * 1.2; b.scale.setScalar(1 - 0.7 * e); }
      } else if (body === 'float') { b.scale.set(1 + k * 0.5, 1 - k, 1 + k * 0.5); b.position.y = 0.3 + k; if (k > 0.3 && !this.boom) { this.boom = 1; H?.burst?.(x, z, 0xb06bff, 2); } } // dissolve into glitch pixels
      else if (body === 'golem') { b.position.y = -k * k * 1.5; b.rotation.x = k * 0.6; b.scale.set(1 + k * 0.2, 1 - 0.7 * k, 1 + k * 0.2); if (k > 0.5 && !this.boom) { this.boom = 1; H?.burst?.(x, z, 0x6b7280, 2); } } // crumble
      else { b.rotation.z = k * Math.PI * (this.kind.length % 2 ? 1 : -1); b.position.y = Math.sin(k * Math.PI) * 0.4 - k * 0.5; b.scale.setScalar(1 - 0.5 * k); } // flip over
      this.obj.visible = k < 1; return;
    }
    this.boom = 0;
    if (this.deadT) { this.deadT = 0; b.rotation.set(0, 0, 0); b.scale.setScalar(1); this.obj.visible = true; }
    if (u.ret) { this.atk = null; if (this.curK === 'attack') this.curK = null; } // leashing home: no attack anim, just walk
    // moving? (server keeps state 'attack' while chasing, so use the real position change)
    const px = this.px ?? u.x, pz = this.pz ?? u.z, sp = Math.hypot(u.x - px, u.z - pz) / Math.max(dt, 1e-3);
    this.px = u.x; this.pz = u.z; this.spd = (this.spd || 0) * 0.8 + sp * 0.2;
    const moving = this.spd > 0.8;
    this.walk = (this.walk || 0) + dt * (moving ? Math.min(14, 3 + this.spd * 1.6) / (big ? 1.6 : 1) : 0);
    const w = this.walk, mv = moving ? 1 : 0;
    if (this.acts) {
      const busy = this.curK === 'attack' && this.cur.isRunning() && !(moving && (!this.atk || this.atk.t > this.atk.p)); // moving after the blow: backswing cancel into walk
      if (!busy) this.clipState(moving && this.acts.walk ? 'walk' : 'idle', false, this.curK === 'attack' ? 0.15 : 0.2);
      if (this.acts.walk) this.acts.walk.timeScale = Math.min(2, Math.max(0.6, this.spd / (big ? 4.5 : 5.5)));
    }
    if (moving && this.atk && this.atk.t > this.atk.p) this.atk = null; // procedural recover also cancels
    let y = float ? 0.3 + Math.sin(this.t * 2.4) * 0.15 : (Math.sin(this.t * 2.2) * 0.5 + 0.5) * (big ? 0.06 : 0.08);
    y += mv * Math.abs(Math.sin(w)) * (float ? 0.05 : big ? 0.22 : 0.14);
    let z = 0, rx = mv * 0.12, rz = mv * Math.sin(w) * (big ? 0.05 : 0.09), sy = 1;
    if (this.atk) { // wind back (pull up), snap forward on the attack point, recover
      const a = this.atk; a.t += dt; const k = a.t / a.p;
      const S = { bite: [0.35, 0.3, 0.05, 1.3, 0.55, 0.04], slam: [0.25, -0.15, 0.7, 0.6, 0.3, 0.2], beam: [0.5, -0.4, 0.25, -0.35, -0.3, 0.02], claw: [0.3, 0.2, 0.15, 0.7, 0.3, 0.06] }[{ beast: 'bite', golem: 'slam', float: 'beam', bug: 'claw' }[this.bodyType]];
      const m = big ? 1.6 : 1; // anticipation (pull back / rear up) -> strike exactly at the attack point -> recovery
      if (k < 1) { const e = k * k; z = -e * S[0] * m; rx = -e * Math.abs(S[1]) * m; y += e * S[2] * m; }
      else { const r = (a.t - a.p) / a.rec; if (r >= 1) this.atk = null; else { const e = 1 - r; z = e * S[3] * m; rx = e * S[4] * m; sy = 1 - e * S[5] * m; } }
    }
    let ry = 0;
    if (!mv && !this.atk) { // idle fidgets: look around / sniff / twitch / roar, every 3-6 s
      this.fid ??= { t: 2 + Math.random() * 3, k: null, d: 0 };
      const F = this.fid; F.t -= dt;
      if (F.t <= 0 && !F.k) { F.k = ['look', 'sniff', 'twitch', big ? 'roar' : 'look'][Math.floor(Math.random() * 4)]; F.d = 0; }
      if (F.k) { F.d += dt; const L = F.k === 'look' ? 1.6 : F.k === 'roar' ? 1.2 : 0.6, e = Math.sin(Math.min(1, F.d / L) * Math.PI);
        if (F.k === 'look') ry = Math.sin(F.d * 4) * 0.5 * e; else if (F.k === 'sniff') { rx += 0.15 * e; z += 0.1 * e; } else if (F.k === 'twitch') rz += Math.sin(F.d * 50) * 0.06 * e; else { rx -= 0.3 * e; y += 0.2 * e; sy *= 1 + 0.06 * e; }
        if (F.d >= L) { F.k = null; F.t = 3 + Math.random() * 3; } }
    }
    if (this.roarT > 0) { this.roarT -= dt; const e = Math.sin((1.1 - this.roarT) / 1.1 * Math.PI); rx -= 0.4 * e; y += 0.3 * e; sy *= 1 + 0.08 * e; } // victory roar (killed a hero)
    if (this.hitT > 0) { this.hitT -= dt; const e = this.hitT / 0.18; z -= e * 0.25; rx -= e * 0.18; sy *= 1 - e * 0.08; }
    if (this.acts?.walk) { const k = 0.3; y *= k; z *= k; rx *= k; rz *= k; } // real clips do the motion; keep a little punch
    b.position.set(0, y, z); b.rotation.set(rx, ry, rz); b.scale.set(1 / Math.sqrt(sy), sy, 1 / Math.sqrt(sy));
    b.traverse((o) => { if (o.userData.spin) o.rotation.y += o.userData.spin * dt * (this.atk ? 3 : 1); if (o.userData.leg) o.rotation.x = mv * Math.sin(w + (o.userData.leg > 0 ? 0 : Math.PI)) * 0.7; });
  }
  dispose() { this.disposed = true; }
}
