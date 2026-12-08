// Android Kachi form on the client (docs/VFX-MAP.md "Android awakening").
// - Tech shell: an additive skinned overlay (fresnel rim + panel seams + scan bands, hero tint) hugging every hero mesh.
//   uCut = world height the shell is revealed up to: the reveal sweeps it feet -> head ("armor plates assemble"),
//   the de-transform sweeps it back down ("plates disassemble").
// - Model swap: if /models/<hero>-android.glb exists it replaces the base rig at the reveal flash and swaps back at the end
//   (units.js buildRig/useRig). Missing GLB = the base model wears the shell (no error spam: one HEAD probe per hero).
// - Scale ramps 1 -> ANDROID.scale over the reveal, back to 1 on the end.
import * as THREE from 'three';
import { ANDROID } from '@kachi/shared/src/heroes.js';
import { HERO_TINT, PAL } from './vfx/recipes.js';
import { assetUrl } from '../asset-url.js';

const VS = `#include <common>
#include <skinning_pars_vertex>
varying vec3 vN; varying vec3 vV; varying float vWy; varying vec3 vL;
void main(){
  #include <beginnormal_vertex>
  #include <skinbase_vertex>
  #include <skinnormal_vertex>
  #include <defaultnormal_vertex>
  #include <begin_vertex>
  #include <skinning_vertex>
  transformed += normalize(objectNormal) * uInf;
  #include <project_vertex>
  vN = normalize(transformedNormal); vV = -mvPosition.xyz; vWy = (modelMatrix * vec4(transformed, 1.0)).y; vL = transformed;
}`;
const FS = `uniform vec3 uC; uniform vec3 uC2; uniform float uA; uniform float uT; uniform float uCut; uniform float uInfF;
varying vec3 vN; varying vec3 vV; varying float vWy; varying vec3 vL;
void main(){
  if (vWy > uCut) discard;
  float f = pow(1.0 - abs(dot(normalize(vN), normalize(vV))), 2.0);
  vec3 q = vL * 38.0;
  float seam = step(0.93, max(abs(fract(q.x + q.y * 0.5) - 0.5), abs(fract(q.y - q.z * 0.5) - 0.5)) * 2.0);
  float scan = smoothstep(0.0, 0.08, fract(vWy * 0.9 - uT * 0.8)) * (1.0 - smoothstep(0.08, 0.16, fract(vWy * 0.9 - uT * 0.8)));
  float edge = 1.0 - smoothstep(0.0, 0.35, uCut - vWy);
  vec3 col = mix(uC, uC2, f) + vec3(1.0) * edge * 1.5;
  float a = (f * 0.9 + seam * 0.35 + scan * 0.35 + edge * 1.2 + 0.05) * uA;
  gl_FragColor = vec4(col, a);
}`;
const shellMats = new Map(); // hero -> material (shared by every unit of that hero; uniforms driven per frame by the last updater)
export function shellMat(heroId) {
  if (shellMats.has(heroId)) return shellMats.get(heroId);
  const [c1, c2] = HERO_TINT[heroId] ?? [PAL.crimson, PAL.white];
  const m = new THREE.ShaderMaterial({ vertexShader: VS.replace('void main(){', 'uniform float uInf;\nvoid main(){'), fragmentShader: FS, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending,
    uniforms: { uC: { value: new THREE.Color(c1) }, uC2: { value: new THREE.Color(PAL.cyan).lerp(new THREE.Color(c2), 0.3) }, uA: { value: 0.9 }, uT: { value: 0 }, uCut: { value: 99 }, uInf: { value: 0.01 }, uInfF: { value: 0 } } });
  m.customProgramCacheKey = () => 'ka-android-shell';
  shellMats.set(heroId, m);
  return m;
}
// Per-unit material clones so two androids of the same hero sweep independently (clone shares the compiled program).
function unitMat(heroId) { const m = shellMat(heroId).clone(); m.uniforms = THREE.UniformsUtils.clone(shellMat(heroId).uniforms); return m; }

export function addShell(model, heroId, scale) {
  const mat = unitMat(heroId); mat.uniforms.uInf.value = 0.02 / (scale || 1);
  const meshes = []; model.traverse((o) => { if (o.isMesh && !o.userData.kaOutline && !o.userData.kaShell) meshes.push(o); });
  for (const o of meshes) {
    const s = o.isSkinnedMesh ? new THREE.SkinnedMesh(o.geometry, mat) : new THREE.Mesh(o.geometry, mat);
    if (o.isSkinnedMesh) s.bind(o.skeleton, o.bindMatrix);
    s.userData.kaShell = true; s.castShadow = false; s.frustumCulled = false; s.renderOrder = 12; s.visible = false;
    o.add(s);
  }
  return { mat, meshes: meshes.map((o) => o.children.find((c) => c.userData.kaShell)).filter(Boolean) };
}

// Shipped android GLBs (avoids 404 HEAD probes for heroes that use the base rig + tech shell).
const SHIPPED_ANDROID = new Set(['kachi-brawler', 'kachi-engineer', 'kachi-feudal', 'kachi-mage', 'kachi-ranger', 'kachi-shadow']);
const probe = new Map();
export function androidUrl(heroId) {
  if (!SHIPPED_ANDROID.has(heroId)) return Promise.resolve(null);
  const url = assetUrl(`models/${heroId}-android.glb`);
  if (!probe.has(heroId)) probe.set(heroId, fetch(url, { method: 'HEAD' }).then((r) => (r.ok && /model|octet|gltf/i.test(r.headers.get('content-type') || 'model') ? url : null)).catch(() => null));
  return probe.get(heroId);
}

// Drives the android state for one UnitView. Called every frame from units.js.
// phase: off -> reveal (0.8 s sweep up, scale ramp, rig swap at 55%) -> on -> end (0.5 s sweep down, swap back) -> off
export function updateAndroid(view, u, dt, hooks) {
  const want = !!u?.awakened && !view.dead;
  const A = (view.android ??= { phase: 'off', t: 0, k: 0 });
  if (want && (A.phase === 'off' || A.phase === 'end')) { A.phase = 'reveal'; A.t = 0; A.swapped = false; }
  if (!want && (A.phase === 'reveal' || A.phase === 'on')) { A.phase = 'end'; A.t = 0; A.swapped = false; }
  A.t += dt;
  const R = ANDROID.reveal, END = 0.5, topY = view.root.position.y + 3.6 * ANDROID.scale;
  let k = A.k, cut = 99, shellOn = false;
  if (A.phase === 'reveal') {
    const p = Math.min(1, A.t / R); k = p * p * (3 - 2 * p); cut = view.root.position.y - 0.2 + p * (topY + 0.4); shellOn = true;
    if (!A.swapped && p >= 0.55) { A.swapped = true; hooks.swap(true); }
    if (p >= 1) A.phase = 'on';
  } else if (A.phase === 'on') { k = 1; shellOn = true; }
  else if (A.phase === 'end') {
    const p = Math.min(1, A.t / END); k = 1 - p; cut = topY - p * (topY + 0.4); shellOn = p < 1;
    if (!A.swapped && p >= 0.5) { A.swapped = true; hooks.swap(false); }
    if (p >= 1) A.phase = 'off';
  } else k = 0;
  A.k = k;
  view.root.scale.setScalar(1 + (ANDROID.scale - 1) * k);
  const sh = hooks.shell(); if (!sh) return;
  for (const m of sh.meshes) m.visible = shellOn && !view.dead;
  const U = sh.mat.uniforms; U.uT.value += dt; U.uCut.value = A.phase === 'on' ? 99 : cut;
  U.uA.value = A.phase === 'on' ? 0.55 + 0.1 * Math.sin(U.uT.value * 5) : 0.95;
}
