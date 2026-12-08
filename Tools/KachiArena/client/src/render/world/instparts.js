// Instanced version of render/parts.js for city props that appear many times (cones, barriers, lamps, benches ...).
// Spec: /models/props/parts/<asset>.json (same file parts.js uses). Every part draws its code fallback at once as an
// InstancedMesh; when that part's Tripo GLB exists it is loaded once, scaled to the spec height (bottom-centre pivot),
// moved to the spec offset, and each of its meshes becomes one InstancedMesh sharing the same instance matrices.
// Fallback parts are tagged with `part: '<spec part name>'`. Gameplay/collision never reads these meshes.
import * as THREE from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { loadSpec } from '../parts.js'; // GLBs load only when the spec part has "ready": true (no 404 probes)
import { assetUrl } from '../../asset-url.js';

const loader = new GLTFLoader(), glbs = new Map(), mats = new Map();
const shareMat = (m) => { const k = `${m.name}|${m.color?.getHexString?.()}|${m.map?.uuid || ''}`; if (!mats.has(k)) mats.set(k, m); return mats.get(k); };

// Quantized GLBs (KHR_mesh_quantization: normalized int16 positions + node scale) clamp to [-1, 1] when a matrix is
// baked into the attribute, so a 4 m car collapsed into a 2 m cube half under the road. Bake into float copies instead.
const floatGeo = (g0) => { const g = g0.clone(); for (const n of ['position', 'normal']) { const a = g.attributes[n]; if (a && (a.normalized || !(a.array instanceof Float32Array))) { const f = new Float32Array(a.count * a.itemSize); for (let i = 0; i < a.count; i++) for (let j = 0; j < a.itemSize; j++) f[i * a.itemSize + j] = a.getComponent(i, j); g.setAttribute(n, new THREE.BufferAttribute(f, a.itemSize)); } } return g; };

// -> [{ geo, mat }] with the part's normalise + offset transform baked in, or null when the GLB is missing.
function partMeshes(p) {
  const url = assetUrl(p.glb);
  if (!glbs.has(url)) glbs.set(url, Promise.resolve(!!p.ready).then((ok) => ok && new Promise((res) => loader.load(url, (g) => {
    const s = g.scene; s.updateMatrixWorld(true);
    const b = new THREE.Box3().setFromObject(s), k = (p.height || 1) / ((b.max.y - b.min.y) || 1), [ox, oy, oz] = p.offset || [0, 0, 0];
    const fit = new THREE.Matrix4().makeTranslation(ox - (b.min.x + b.max.x) / 2 * k, oy - b.min.y * k, oz - (b.min.z + b.max.z) / 2 * k)
      .multiply(new THREE.Matrix4().makeScale(k, k, k));
    const out = [];
    s.traverse((o) => { if (o.isMesh) out.push({ geo: floatGeo(o.geometry).applyMatrix4(new THREE.Matrix4().multiplyMatrices(fit, o.matrixWorld)), mat: shareMat(Array.isArray(o.material) ? o.material[0] : o.material) }); });
    res(out);
  }, undefined, () => res(null)))));
  return glbs.get(url);
}

// Per-instance motion on the GPU (one shared time uniform, phase from the instance position): no per-frame CPU work.
//   sway: [rad, Hz] bends the part around its base height (spec offset y); blink: Hz dims the part (LED panels).
const uT = { value: 0 }, patched = new Map();
export const tickWorldParts = (t) => { uT.value = t; };
function motionMat(mat, motion, baseY) {
  if (!motion || !(motion.sway || motion.blink || motion.spin)) return mat;
  const key = `${mat.uuid}|${JSON.stringify(motion)}|${baseY}`;
  if (patched.has(key)) return patched.get(key);
  const m = mat.clone(), [sa, sh] = motion.sway || [0, 0], bh = motion.blink || 0, sp = motion.spin || 0;
  m.onBeforeCompile = (sh2) => {
    sh2.uniforms.uT = uT;
    sh2.vertexShader = 'uniform float uT; varying float vBlink;\n' + sh2.vertexShader.replace('#include <begin_vertex>', `#include <begin_vertex>
      float ph = instanceMatrix[3].x * 0.37 + instanceMatrix[3].z * 0.71;
      ${sp ? `float sa_ = uT * ${sp.toFixed(4)} + ph, cs_ = cos(sa_), sn_ = sin(sa_); transformed.xz = mat2(cs_, -sn_, sn_, cs_) * transformed.xz;` : ''}
      transformed.x += sin(uT * ${(6.2832 * sh).toFixed(4)} + ph) * ${sa.toFixed(4)} * max(transformed.y - ${baseY.toFixed(3)}, 0.0);
      vBlink = ${bh ? `sin(uT * ${(6.2832 * bh).toFixed(4)} + ph * 3.0) > -0.6 ? 1.0 : 0.15` : '1.0'};`);
    sh2.fragmentShader = 'varying float vBlink;\n' + sh2.fragmentShader.replace(/}\s*$/, '  gl_FragColor.rgb *= vBlink;\n}');
  };
  m.customProgramCacheKey = () => key; patched.set(key, m); return m;
}

function inst(scene, geo, mat, matrices, { shadow, tintCols }) {
  const im = new THREE.InstancedMesh(geo, mat, matrices.length);
  matrices.forEach((m, i) => { im.setMatrixAt(i, m); if (tintCols) im.setColorAt(i, tintCols[i % tintCols.length]); });
  im.castShadow = shadow; im.receiveShadow = true; scene.add(im); return im;
}

// fallback: [{ part, geo, mat, tint?, noShadow? }]; list: [{ x, y?, z, ry?, s? }]; colors: tint palette for tint parts.
export function placeAsset(scene, asset, fallback, list, { shadow = true, colors } = {}) {
  if (!list.length) return;
  ((globalThis.__kaAssets ??= {})[asset] ??= []).push({ list, root: scene }); // root may be an offset group: use root.localToWorld // QA hook: placement list per asset (D:\kachi-tmp\qa\rolling\roll.mjs camera views)
  const o = new THREE.Object3D();
  const matrices = list.map((it) => { o.position.set(it.x, it.y || 0, it.z); o.rotation.set(0, it.ry || 0, 0); o.scale.setScalar(it.s || 1); o.updateMatrix(); return o.matrix.clone(); });
  const byPart = new Map(), specP = loadSpec(asset);
  for (const f of fallback) {
    const im = inst(scene, f.geo, f.mat, matrices, { shadow: shadow && !f.noShadow, tintCols: f.tint && colors });
    if (!byPart.has(f.part)) byPart.set(f.part, { ims: [], tint: false });
    const e = byPart.get(f.part); e.ims.push(im); e.tint ||= !!f.tint;
  }
  loadSpec(asset).then((spec) => {
    for (const p of spec?.parts || []) if (p.glb) partMeshes(p).then((meshes) => {
      if (!meshes) return;
      const e = byPart.get(p.name);
      for (const im of e?.ims || []) { scene.remove(im); im.dispose(); }
      for (const m of meshes) inst(scene, m.geo, motionMat(m.mat, p.motion, (p.offset || [0, 0, 0])[1]), matrices, { shadow, tintCols: e?.tint && colors });
    });
  });
}

// Loading-time warm-up: fetch every spec + existing part GLB so the swap happens before the first frame of play.
export const warmWorldParts = (assets) => Promise.all(assets.map((a) => loadSpec(a).then((s) => Promise.all((s?.parts || []).filter((p) => p.glb).map(partMeshes)))));
export const worldPartMaterials = () => [...mats.values(), ...patched.values()];
export const WORLD_ASSETS = ['traffic-cone', 'road-barrier', 'cargo-container', 'street-lamp', 'data-tree', 'bench', 'planter', 'parked-car', 'dumpster', 'yard-rack', 'world-rooftop-fan', 'world-rooftop-antenna', 'world-rooftop-crown', 'world-cable-tray'];
