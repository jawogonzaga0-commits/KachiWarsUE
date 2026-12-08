// Themed camp floors (owner 5 Dec): every camp gets a zone-specific textured floor (Astra tileable texture + centre
// decal, client/public/env/camp-*.jpg|png) and a low border of PC-part props, each assembled from separate parts so
// fans spin, LEDs blink, shards float and cables sway on their own. Each part auto-loads its Tripo GLB
// (models/props/env-<prop>-<part>.glb, list in docs/ASSETS.md "Env props for Tripo") and falls back to the code-built
// shape below until the file exists. Parts are instanced across all camps (one draw call per part), materials are
// shared, and everything is in the scene from the first frame, so the start-of-match prewarm (quality.prewarm ->
// compileAsync(scene)) compiles them, including part GLBs, which start loading with the scene.
import * as THREE from 'three';
import { glbReady } from '../parts.js';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { mergeGeometries } from 'three/examples/jsm/utils/BufferGeometryUtils.js';
import { CAMPS, LEGENDS } from '@kachi/shared/src/creeps.js';
import { rng } from './layout.js';
import { getTex } from '../vfx/system.js';

// ---- zone themes (no yellow / gold anywhere) ----
// ground: fallback canvas colours until the Astra texture loads; accent: glow parts + particles; tile: world units per texture repeat
const THEMES = {
  safe:    { tex: 'safe',    base: '#1d3550', dots: ['#24425f', '#16293d', '#2c5274'], accent: 0x5fb8ff, tile: 5, props: ['cap', 'ram', 'cable', 'fan'], fx: ['mote'] },
  core:    { tex: 'core',    base: '#2b3a44', dots: ['#34505c', '#1f2c34', '#3f6670'], accent: 0x2fe6d0, tile: 6, props: ['pump', 'fan', 'heatsink', 'cable'], fx: ['bubble', 'steam'] },
  debug:   { tex: 'debug',   base: '#14251a', dots: ['#1d3a22', '#0d170f', '#3a1640'], accent: 0x4dff7a, tile: 5, props: ['ram', 'pcb', 'cap', 'cable'], fx: ['glitch', 'steam'] },
  vault:   { tex: 'vault',   base: '#1a1f2a', dots: ['#242b38', '#11151d', '#2d3646'], accent: 0x3fd6ff, tile: 4, props: ['rack', 'cable', 'fan', 'heatsink'], fx: ['mote'] },
  spyware: { tex: 'spyware', base: '#1c1626', dots: ['#2a2038', '#100c17', '#3a2242'], accent: 0xb06bff, tile: 5, props: ['webcam', 'cable', 'pcb', 'webcam'], fx: ['mote'] },
  kernel:  { tex: 'kernel',  base: '#1a1018', dots: ['#2a1420', '#0d080c', '#3d1222'], accent: 0xff2a48, tile: 6, props: ['wafer', 'pcb', 'heatsink', 'rack'], fx: ['ember', 'steam'] },
  arena:   { tex: 'arena',   base: '#1d1426', dots: ['#2b1c3a', '#120c18', '#3e1d44'], accent: 0xff4dd2, tile: 6, props: ['pylon', 'fan', 'heatsink', 'cap'], fx: ['spark'] },
  legend:  { tex: 'arena',   base: '#1d1426', dots: ['#2b1c3a', '#120c18', '#3e1d44'], accent: 0xb06bff, tile: 6, props: ['pylon', 'wafer'], fx: ['mote'] },
};
const themeOf = (c) => c.id === 'ab-gold-a' || c.id === 'ab-gold-b' ? 'spyware'
  : ({ 'safe-a': 'safe', 'safe-b': 'safe', centre: 'core', 'exp-w': 'debug', 'exp-e': 'debug', 'gold-s': 'vault', 'gold-n': 'vault', vault: 'kernel', arena: 'arena', legend: 'legend' })[c.zone] || 'safe';

// ---- shared materials ----
const std = (color, o = {}) => new THREE.MeshStandardMaterial({ color, roughness: 0.6, metalness: 0.4, ...o });
const MAT = {
  gun: std(0x3a404c, { metalness: 0.7, roughness: 0.45 }), dark: std(0x15181e, { roughness: 0.7 }), steel: std(0x8c95a3, { metalness: 0.85, roughness: 0.3 }),
  navy: std(0x1b2a55), pcb: std(0x173d2a, { roughness: 0.8, metalness: 0.2 }), white: std(0xd6dce6, { roughness: 0.5, metalness: 0.1 }),
  obsidian: std(0x4a3466, { roughness: 0.25, metalness: 0.5 }), smoke: std(0x1a1d24, { transparent: true, opacity: 0.85, roughness: 0.2 }),
  glow: new THREE.MeshBasicMaterial({ color: 0xffffff, toneMapped: false }), // tinted per instance (accent x brightness)
  glass: new THREE.MeshStandardMaterial({ color: 0xffffff, transparent: true, opacity: 0.55, roughness: 0.05, metalness: 0.1, emissive: 0x0a3a40 }),
};

// ---- props: each a list of separately animated parts. pos = pivot in prop space; size = GLB fit (max dimension) ----
const G = THREE;
const box = (w, h, d) => new G.BoxGeometry(w, h, d);
const cyl = (rt, rb, h, s = 12) => new G.CylinderGeometry(rt, rb, h, s);
const merged = (list) => mergeGeometries(list.map(([g, x = 0, y = 0, z = 0, rx = 0, ry = 0, rz = 0]) => { g.rotateX(rx); g.rotateY(ry); g.rotateZ(rz); g.translate(x, y, z); return g; }));
const bladeGeo = () => { const s = new G.Shape(); for (let i = 0; i < 7; i++) { const a = i * Math.PI * 2 / 7; s.moveTo(0, 0); s.absarc(0, 0, 0.42, a, a + 0.55, false); s.lineTo(0, 0); } const g = new G.ShapeGeometry(s); g.rotateX(-Math.PI / 2); return g; };
const PROPS = {
  fan: { tilt: 0.25, parts: {
    frame: { geo: () => merged([[box(1, 0.12, 0.1), 0, 0, 0.45], [box(1, 0.12, 0.1), 0, 0, -0.45], [box(0.1, 0.12, 1), 0.45, 0, 0], [box(0.1, 0.12, 1), -0.45, 0, 0]]), mat: 'gun', pos: [0, 0.1, 0], flat: 1, size: 1 },
    blades: { geo: bladeGeo, mat: 'smoke', pos: [0, 0.12, 0], flat: 1, size: 0.85, anim: { spin: 9 } },
    ledring: { geo: () => { const g = new G.TorusGeometry(0.44, 0.025, 4, 28); g.rotateX(Math.PI / 2); return g; }, mat: 'glow', pos: [0, 0.2, 0], flat: 1, size: 0.9, glow: 1, anim: { blink: 1.2 } } } },
  heatsink: { parts: {
    base: { geo: () => merged([[box(0.8, 0.12, 0.8)], [cyl(0.05, 0.05, 0.5, 6), -0.2, 0.3, 0], [cyl(0.05, 0.05, 0.5, 6), 0.2, 0.3, 0]]), mat: 'steel', pos: [0, 0.12, 0], size: 0.8 },
    fins: { geo: () => merged(Array.from({ length: 7 }, (_, i) => [box(0.75, 0.025, 0.6), 0, i * 0.08, 0])), mat: 'gun', pos: [0, 0.55, 0], size: 0.75 } } },
  ram: { tilt: 0.3, parts: { // DIMM stuck upright in the floor (Tripo parts are modelled standing)
    board: { geo: () => box(1.3, 0.32, 0.05), mat: 'pcb', pos: [0, 0.16, 0], size: 1.3 },
    heatspreader: { geo: () => merged([[box(1.2, 0.28, 0.04), 0, 0, 0.045], [box(1.2, 0.28, 0.04), 0, 0, -0.045]]), mat: 'navy', pos: [0, 0.2, 0], size: 1.2 },
    ledbar: { geo: () => box(1.15, 0.04, 0.08), mat: 'glow', pos: [0, 0.37, 0], size: 1.15, glow: 1, anim: { blink: 2.5, glitch: 1 } } } },
  cable: { parts: {
    coil: { geo: () => merged([0, 1, 2].map((i) => { const g = new G.TorusGeometry(0.42 - i * 0.03, 0.06, 6, 24); g.rotateX(Math.PI / 2); return [g, 0, i * 0.1, 0]; })), mat: 'dark', pos: [0, 0.14, 0], flat: 1, size: 0.95 },
    plug: { geo: () => merged([[box(0.16, 0.12, 0.28), 0, 0, 0.14], [cyl(0.035, 0.035, 0.35, 6), 0, 0, -0.15, Math.PI / 2]]), mat: 'gun', pos: [0.45, 0.1, 0.1], size: 0.6, anim: { sway: 0.35 } } } },
  pcb: { tilt: 0.3, parts: {
    board: { geo: () => merged([[box(1.1, 0.06, 0.8)], [box(0.35, 0.06, 0.3), 0.5, 0.01, 0.4, 0, 0.5, 0.15]]), mat: 'pcb', pos: [0, 0.05, 0], flat: 1, size: 1.2 },
    chip: { geo: () => box(0.34, 0.07, 0.34), mat: 'steel', pos: [0, 0.45, 0], flat: 1, size: 0.34, anim: { bob: 0.12, spin: 0.6 } },
    chipglow: { geo: () => box(0.38, 0.02, 0.38), mat: 'glow', pos: [0, 0.41, 0], flat: 1, size: 0.38, glow: 0.8, anim: { bob: 0.12, spin: 0.6, blink: 1.6 } } } },
  cap: { parts: {
    body: { geo: () => merged([[cyl(0.16, 0.16, 0.6, 12), 0, 0.3, 0], [cyl(0.17, 0.16, 0.06, 12), 0, 0.62, 0], [cyl(0.12, 0.12, 0.45, 10), 0.35, 0.22, 0.1]]), mat: 'navy', pos: [0, 0.34, 0], size: 0.75 },
    vent: { geo: () => cyl(0.12, 0.12, 0.02, 10), mat: 'glow', pos: [0, 0.72, 0], size: 0.24, glow: 0.6, anim: { blink: 0.8 } } } },
  webcam: { parts: {
    body: { geo: () => merged([[new G.SphereGeometry(0.3, 12, 8), 0, 0.42, 0], [box(0.5, 0.08, 0.3), 0, 0.05, 0], [box(0.08, 0.3, 0.08), 0, 0.2, 0]]), mat: 'dark', pos: [0, 0.37, 0], size: 0.75 },
    lens: { geo: () => cyl(0.13, 0.13, 0.06, 14, ).rotateX(Math.PI / 2), mat: 'glow', pos: [0, 0.54, 0.2], size: 0.27, glow: 1, anim: { blink: 0.7, look: 0.6 } } } },
  rack: { parts: {
    frame: { geo: () => merged([[box(0.9, 1.1, 0.7), 0, 0.55, 0], [box(0.92, 0.05, 0.72), 0, 1.12, 0]]), mat: 'gun', pos: [0, 0.575, 0], size: 1.15 },
    ledpanel: { geo: () => merged([0, 1, 2, 3].map((i) => [box(0.7, 0.04, 0.02), 0, 0.25 + i * 0.22, 0])), mat: 'glow', pos: [0, 0.75, 0.58], size: 0.8, glow: 1, anim: { blink: 3.3, glitch: 1 } } } },
  pump: { parts: {
    base: { geo: () => box(0.7, 0.25, 0.7), mat: 'white', pos: [0, 0.16, 0], size: 0.7 },
    reservoir: { geo: () => cyl(0.22, 0.22, 0.8, 16), mat: 'glass', pos: [0, 0.71, 0], size: 0.8 },
    coolant: { geo: () => cyl(0.18, 0.18, 0.6, 12), mat: 'glow', pos: [0, 0.71, 0], size: 0.38, glow: 0.55, anim: { blink: 0.9 } },
    impeller: { geo: () => merged([0, 1, 2, 3].map((i) => [box(0.38, 0.02, 0.06), 0, 0, 0, 0, i * Math.PI / 4])), mat: 'glow', pos: [0, 1.16, 0], flat: 1, size: 0.38, glow: 0.7, anim: { spin: 5 } } } },
  wafer: { parts: {
    base: { geo: () => cyl(0.75, 0.8, 0.1, 20), mat: 'obsidian', pos: [0, 0.05, 0], flat: 1, size: 1.6 },
    seams: { geo: () => merged([0, 1, 2].map((i) => [box(1.3, 0.02, 0.05), 0, 0, 0, 0, i * 1.05])), mat: 'glow', pos: [0, 0.11, 0], flat: 1, size: 1.3, glow: 0.8, anim: { blink: 0.6 } },
    shard: { geo: () => new G.OctahedronGeometry(0.28).scale(0.7, 1.6, 0.7), mat: 'glow', pos: [0, 1.0, 0], size: 0.9, glow: 1, keepMat: 1, anim: { bob: 0.2, spin: 0.9 } } } },
  pylon: { parts: {
    base: { geo: () => merged([[cyl(0.45, 0.55, 0.35, 6), 0, 0.17, 0], [cyl(0.2, 0.3, 0.6, 6), 0, 0.6, 0]]), mat: 'gun', pos: [0, 0.37, 0], size: 0.95 },
    ring: { geo: () => { const g = new G.TorusGeometry(0.5, 0.035, 4, 24); g.rotateX(Math.PI / 2); return g; }, mat: 'glow', pos: [0, 1.35, 0], flat: 1, size: 1.05, glow: 1, anim: { bob: 0.1, spin: 1.5, tiltSpin: 1 } },
    orb: { geo: () => new G.IcosahedronGeometry(0.2, 1), mat: 'glow', pos: [0, 1.35, 0], size: 0.4, glow: 1, anim: { bob: 0.14, blink: 1.4 } } } },
};
export const ENV_PROP_PARTS = Object.fromEntries(Object.entries(PROPS).map(([k, p]) => [k, Object.keys(p.parts)]));

// ---- textures ----
const BASE = ((typeof import.meta !== 'undefined' && import.meta.env?.BASE_URL) || './');
const texLoader = new THREE.TextureLoader();
function fallbackTex(th) {
  const c = document.createElement('canvas'); c.width = c.height = 256; const g = c.getContext('2d'), R = rng(th.base.length * 31 + th.dots.length);
  g.fillStyle = th.base; g.fillRect(0, 0, 256, 256);
  for (let i = 0; i < 1400; i++) { g.fillStyle = th.dots[(R() * th.dots.length) | 0]; g.fillRect(R() * 256, R() * 256, 1 + R() * 4, 1 + R() * 4); }
  return c;
}
const floorTex = new Map();
function floorMap(key, th) {
  if (floorTex.has(key)) return floorTex.get(key);
  const t = new THREE.CanvasTexture(fallbackTex(th)); t.wrapS = t.wrapT = THREE.RepeatWrapping; t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4;
  t.repeat.setScalar(13.6 / th.tile); // ~one repeat per th.tile world units on a typical r=6.8 floor
  texLoader.load(`${BASE}env/camp-${key}.jpg`, (img) => { t.image = img.image; t.needsUpdate = true; });
  floorTex.set(key, t); return t;
}
const edgeAlpha = (() => { // soft round edge for every floor (alphaMap reads green)
  const c = document.createElement('canvas'); c.width = c.height = 128; const g = c.getContext('2d');
  const gr = g.createRadialGradient(64, 64, 0, 64, 64, 64); gr.addColorStop(0, '#fff'); gr.addColorStop(0.82, '#fff'); gr.addColorStop(1, '#000');
  g.fillStyle = gr; g.fillRect(0, 0, 128, 128); return new THREE.CanvasTexture(c);
})();
const floorMats = new Map(), decalMats = new Map();
function floorMat(key, th) {
  if (!floorMats.has(key)) floorMats.set(key, new THREE.MeshStandardMaterial({ map: floorMap(key, th), emissiveMap: floorMap(key, th), emissive: 0xffffff, emissiveIntensity: 0.3, alphaMap: edgeAlpha, transparent: true, depthWrite: false, roughness: 0.75, metalness: 0.2, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }));
  return floorMats.get(key);
}
function decalMat(key, th) {
  if (decalMats.has(key)) return decalMats.get(key);
  const m = new THREE.MeshStandardMaterial({ transparent: true, opacity: 0, depthWrite: false, roughness: 0.6, emissive: 0xffffff, emissiveIntensity: 0.35, polygonOffset: true, polygonOffsetFactor: -3, polygonOffsetUnits: -3 });
  texLoader.load(`${BASE}env/camp-${key}-decal.png`, (t) => { t.colorSpace = THREE.SRGBColorSpace; m.map = m.emissiveMap = t; m.opacity = 0.9; m.needsUpdate = true; });
  decalMats.set(key, m); return m;
}

// ---- build ----
const floorGeo = new THREE.CircleGeometry(1, 48).rotateX(-Math.PI / 2);
const _o = new THREE.Object3D(), _m = new THREE.Matrix4(), _l = new THREE.Matrix4(), _c = new THREE.Color();

export function buildCamps(scene) {
  const root = new THREE.Group(); root.name = 'camps'; scene.add(root);
  const spots = [...CAMPS.map((c) => ({ id: c.id, x: c.x, z: c.z, r: c.id === 'boss' ? 8.5 : c.spawns.length === 1 ? 6 : 6.8, theme: themeOf(c) })),
    ...LEGENDS.spots.map((s) => ({ id: s.id, x: s.x, z: s.z, r: 6, theme: 'legend' }))];
  const inst = new Map(); // "prop/part" -> [{ M: placement matrix, anim, phase, color }]
  const fxPts = new Map(); // fx kind -> [{x,z,r,color}]
  for (const s of spots) {
    const th = THEMES[s.theme], R = rng([...s.id].reduce((a, ch) => a * 31 + ch.charCodeAt(0), 7) >>> 0);
    // floor + centre decal (tile scale + rotation vary per camp)
    const f = new THREE.Mesh(floorGeo, floorMat(th.tex, th)); f.position.set(s.x, 0.035, s.z); f.scale.setScalar(s.r + 1.4); f.rotation.y = R() * 6.28; f.renderOrder = -1; root.add(f);
    const d = new THREE.Mesh(floorGeo, decalMat(th.tex, th)); d.position.set(s.x, 0.045, s.z); d.scale.setScalar(s.r * (0.5 + R() * 0.12)); d.rotation.y = R() * 6.28; d.renderOrder = -1; root.add(d);
    // border props: 7-11 around the edge, kinds cycled from the theme list with a random start, small gaps for variety
    const n = Math.round(s.r * 1.5 + R() * 2), k0 = (R() * th.props.length) | 0, a0 = R() * 6.28;
    for (let i = 0; i < n; i++) {
      if (R() < 0.15) continue; // gaps
      const kind = th.props[(k0 + i) % th.props.length], P = PROPS[kind], a = a0 + (i / n) * Math.PI * 2 + (R() - 0.5) * 0.25, rr = s.r - 0.2 + R() * 0.6, sc = 1.25 + R() * 0.55;
      _o.position.set(s.x + Math.cos(a) * rr, 0, s.z + Math.sin(a) * rr); _o.rotation.set(P.tilt ? (R() - 0.5) * P.tilt : 0, R() * 6.28, P.tilt ? (R() - 0.5) * P.tilt : 0); _o.scale.setScalar(sc); _o.updateMatrix();
      const M = _o.matrix.clone(), phase = R() * 10;
      for (const [pn, part] of Object.entries(P.parts)) {
        const key = `${kind}/${pn}`; if (!inst.has(key)) inst.set(key, []);
        inst.get(key).push({ M, part, phase, color: part.glow ? new THREE.Color(th.accent).multiplyScalar(1.6 * part.glow) : new THREE.Color(1, 1, 1) });
      }
    }
    for (const fx of th.fx) { if (!fxPts.has(fx)) fxPts.set(fx, []); fxPts.get(fx).push({ x: s.x, z: s.z, r: s.r, color: new THREE.Color(th.accent) }); }
  }
  // one InstancedMesh per prop part
  const meshes = [];
  for (const [key, list] of inst) {
    const part = list[0].part, im = new THREE.InstancedMesh(part.geo(), MAT[part.mat], list.length);
    im.castShadow = !part.glow; im.receiveShadow = false; im.frustumCulled = false; im.userData = { key, list, anim: part.anim, part };
    list.forEach((it, i) => im.setColorAt(i, it.color));
    place(im, 0); root.add(im); meshes.push(im);
    tryGlb(im);
  }
  const particles = [...fxPts].map(([kind, list]) => makeFx(kind, list)); particles.forEach((p) => root.add(p));
  const animated = meshes.filter((m) => m.userData.anim);
  return {
    root,
    update(dt, t) {
      for (const im of animated) place(im, t);
      for (const p of particles) p.material.uniforms.uTime.value = t;
    },
  };
}

function place(im, t) {
  const { list, anim, part } = im.userData, [px, py, pz] = part.pos, fit = im.userData.fit;
  list.forEach((it, i) => {
    let y = py, ry = 0, rx = 0, rz = 0;
    if (anim) {
      const ph = it.phase + t;
      if (anim.bob) y += Math.sin(ph * 1.7) * anim.bob;
      if (anim.spin) ry = ph * anim.spin;
      if (anim.sway) rz = Math.sin(ph * 1.3) * anim.sway;
      if (anim.look) ry = Math.sin(ph * 0.5) * anim.look;
      if (anim.tiltSpin) { rx = Math.sin(ph * 0.8) * 0.3; }
      if (anim.blink) {
        const b = anim.glitch ? (Math.sin(ph * anim.blink * 7.1) > 0.2 ? 1 : 0.25) : 0.55 + 0.45 * Math.sin(ph * anim.blink * 2);
        _c.copy(it.color).multiplyScalar(b); im.setColorAt(i, _c);
      }
    }
    _o.position.set(px, y, pz); _o.rotation.set(rx, ry, rz); _o.scale.setScalar(1); _o.updateMatrix();
    _l.copy(_o.matrix); if (fit) _l.multiply(fit);
    _m.multiplyMatrices(it.M, _l); im.setMatrixAt(i, _m);
  });
  im.instanceMatrix.needsUpdate = true; if (im.instanceColor) im.instanceColor.needsUpdate = true;
}

// Tripo part GLB: models/props/env-<prop>-<part>.glb. Merged to one geometry (material groups kept), centred on its
// bounding box and scaled so its largest side = part.size. Missing file -> the server answers index.html -> parse error -> keep fallback.
const gltf = new GLTFLoader();
// Tripo GLBs are KHR_mesh_quantization (normalized Int16): convert to Float32 before baking transforms (no clamping past +-1).
const floatGeo = (g0) => { const g = g0.clone(); for (const n of ['position', 'normal']) { const a = g.attributes[n]; if (a && (a.normalized || !(a.array instanceof Float32Array))) { const f = new Float32Array(a.count * a.itemSize); for (let i = 0; i < a.count; i++) for (let j = 0; j < a.itemSize; j++) f[i * a.itemSize + j] = a.getComponent(i, j); g.setAttribute(n, new THREE.BufferAttribute(f, a.itemSize)); } } return g; };
function tryGlb(im) {
  const [kind, pn] = im.userData.key.split('/'), part = im.userData.part;
  glbReady(`env-${kind}-${pn}`).then((ok) => ok && gltf.load(`${BASE}models/props/env-${kind}-${pn}.glb`, (g) => { // only files listed in models/props/ready.json
    const geos = [], mats = [];
    g.scene.updateMatrixWorld(true);
    g.scene.traverse((o) => { if (o.isMesh) { const ge = floatGeo(o.geometry).applyMatrix4(o.matrixWorld); for (const a of Object.keys(ge.attributes)) if (!['position', 'normal', 'uv'].includes(a)) ge.deleteAttribute(a); geos.push(ge); mats.push(Array.isArray(o.material) ? o.material[0] : o.material); } });
    if (!geos.length) return;
    const geo = mergeGeometries(geos, true); if (!geo) return;
    if (part.flat) layFlat(geo); if (part.rot) geo.applyMatrix4(new THREE.Matrix4().makeRotationFromEuler(new THREE.Euler(...part.rot)));
    geo.computeBoundingBox(); const b = geo.boundingBox, sz = new THREE.Vector3(); b.getSize(sz); const c = new THREE.Vector3(); b.getCenter(c);
    geo.translate(-c.x, -c.y, -c.z); const k = part.size / (Math.max(sz.x, sz.y, sz.z) || 1);
    im.userData.fit = new THREE.Matrix4().makeScale(k, k, k);
    const own = !part.glow || part.keepMat; // keepMat: textured glow part (molten shard) keeps its Tripo material
    if (own) im.instanceColor = null; // keep the GLB's own colours on solid parts
    im.geometry.dispose(); im.geometry = geo; im.material = !own ? MAT.glow : mats.length > 1 ? mats : mats[0]; // glow parts: Tripo shape, zone accent colour, per-instance pulse/blink
    if (!own) geo.clearGroups();
    if (!part.glow) globalThis.__kaWarmMats?.(mats); // texture upload now (main.js), not on first view
    place(im, 0);
  }, undefined, () => {}));
}

// Tripo bakes the concept's 3/4 tilt into some parts: rotate (about X, then Z) so the thinnest side points up.
function layFlat(geo) {
  const p = geo.attributes.position, step = Math.max(1, (p.count / 400) | 0), v = [];
  for (let i = 0; i < p.count; i += step) v.push([p.getX(i), p.getY(i), p.getZ(i)]);
  const ext = (ax, az) => { const cx = Math.cos(ax), sx = Math.sin(ax), cz = Math.cos(az), sz = Math.sin(az); let lo = 1e9, hi = -1e9;
    for (const [x, y, z] of v) { const y1 = y * cx - z * sx, yy = x * sz + y1 * cz; if (yy < lo) lo = yy; if (yy > hi) hi = yy; } return hi - lo; };
  let best = [0, 0, ext(0, 0)];
  for (let ax = -90; ax <= 90; ax += 3) for (let az = -90; az <= 90; az += 3) { const e = ext(ax * Math.PI / 180, az * Math.PI / 180); if (e < best[2]) best = [ax, az, e]; }
  const [bx, bz] = best; for (let ax = bx - 3; ax <= bx + 3; ax += 0.5) for (let az = bz - 3; az <= bz + 3; az += 0.5) { const e = ext(ax * Math.PI / 180, az * Math.PI / 180); if (e < best[2]) best = [ax, az, e]; }
  geo.rotateX(best[0] * Math.PI / 180); geo.rotateZ(best[1] * Math.PI / 180);
}

// ---- ambient particles (one Points per kind, animated in the vertex shader) ----
const FX = {
  mote:   { tex: 'bGlint', n: 10, size: 0.35, rise: 0.5, h: 3, add: true },
  bubble: { tex: 'bGlint', n: 14, size: 0.3, rise: 0.9, h: 2.5, add: true },
  glitch: { tex: 'pixel', n: 14, size: 0.3, rise: 0.25, h: 1.6, add: true, flick: 1 },
  ember:  { tex: 'ember', n: 16, size: 0.4, rise: 1.1, h: 4, add: true },
  spark:  { tex: 'ember', n: 16, size: 0.28, rise: 2.4, h: 2.2, add: true, flick: 1 },
  steam:  { tex: 'bCore', n: 5, size: 1.6, rise: 0.6, h: 3, add: false, steam: 1 },
};
function makeFx(kind, list) {
  const F = FX[kind], N = F.n * list.length, pos = new Float32Array(N * 3), seed = new Float32Array(N), col = new Float32Array(N * 3);
  let i = 0;
  for (const s of list) { const R = rng(Math.round(s.x * 131 + s.z * 7 + kind.length)); for (let j = 0; j < F.n; j++, i++) {
    const a = R() * 6.28, r = Math.sqrt(R()) * s.r * 0.85; pos.set([s.x + Math.cos(a) * r, 0, s.z + Math.sin(a) * r], i * 3); seed[i] = R() * 100;
    const c = F.steam ? new THREE.Color(0.75, 0.8, 0.88) : s.color; col.set([c.r, c.g, c.b], i * 3); } }
  const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.BufferAttribute(pos, 3)); g.setAttribute('aSeed', new THREE.BufferAttribute(seed, 1)); g.setAttribute('aColor', new THREE.BufferAttribute(col, 3));
  const m = new THREE.ShaderMaterial({
    uniforms: { uTime: { value: 0 }, uMap: { value: getTex(F.tex) }, uSize: { value: F.size * 320 }, uRise: { value: F.rise }, uH: { value: F.h }, uFlick: { value: F.flick || 0 }, uSteam: { value: F.steam || 0 } },
    vertexShader: `attribute float aSeed; attribute vec3 aColor; uniform float uTime, uSize, uRise, uH, uFlick, uSteam; varying vec3 vC; varying float vA;
      void main(){ float t = uTime * uRise + aSeed; float y = mod(t, uH); float k = y / uH;
        vec3 p = position + vec3(sin(t * 1.3 + aSeed) * 0.25, y + 0.15, cos(t * 1.1 + aSeed) * 0.25);
        vA = sin(k * 3.14159) * (uFlick > 0.5 ? step(0.0, sin(uTime * 23.0 + aSeed * 7.0)) * 0.7 + 0.3 : 1.0) * (uSteam > 0.5 ? 0.18 * step(0.55, fract(aSeed * 0.37 + floor(uTime * 0.05 + aSeed) * 0.61)) : 0.9);
        vC = aColor; vec4 mv = modelViewMatrix * vec4(p, 1.0); gl_Position = projectionMatrix * mv; gl_PointSize = uSize * (uSteam > 0.5 ? 0.5 + k : 1.0) / -mv.z; }`,
    fragmentShader: `uniform sampler2D uMap; varying vec3 vC; varying float vA; void main(){ vec4 t = texture2D(uMap, gl_PointCoord); gl_FragColor = vec4(vC * (1.0 + t.r), t.a * t.r * vA); }`,
    transparent: true, depthWrite: false, blending: F.add ? THREE.AdditiveBlending : THREE.NormalBlending,
  });
  const p = new THREE.Points(g, m); p.frustumCulled = false; return p;
}
