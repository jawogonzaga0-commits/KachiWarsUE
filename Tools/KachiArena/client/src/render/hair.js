// Secondary hair motion without hair bones (Tripo heroes: ponytail is part of the skinned body mesh).
// Load time (once per geometry): hair vertices = red base-colour texels above the shoulders / behind the head+back,
// weighted 0 at the scalp -> 1 at the tip (distance from the Head bone) -> float attribute `kaHair`.
// Per frame (per unit, CPU = a few vectors): spring-damper "tip offset" driven by head velocity, turning, swings;
// the toon + outline materials (per-rig clones, one shared program each) bend weighted vertices after skinning
// and push them out of a hips->head body capsule.
import * as THREE from 'three';

const DBG = typeof location !== 'undefined' && location.search.includes('kahairdbg'); // tint hair weights (QA)
const OFF = typeof location !== 'undefined' && location.search.includes('kanohair'); // A/B perf + look checks
const _v = new THREE.Vector3(), _a = new THREE.Vector3(), _b = new THREE.Vector3(), _m = new THREE.Matrix4(), _q = new THREE.Quaternion();

function texSampler(map) {
  const img = map?.image; if (!img || !img.width) return null;
  const w = Math.min(512, img.width), h = Math.min(512, img.height);
  const cv = typeof OffscreenCanvas !== 'undefined' ? new OffscreenCanvas(w, h) : Object.assign(document.createElement('canvas'), { width: w, height: h });
  const cx = cv.getContext('2d', { willReadFrequently: true }); cx.drawImage(img, 0, 0, w, h);
  const px = cx.getImageData(0, 0, w, h).data, fy = map.flipY;
  return (u, v) => { u -= Math.floor(u); v -= Math.floor(v); if (fy) v = 1 - v;
    const i = (Math.min(h - 1, (v * h) | 0) * w + Math.min(w - 1, (u * w) | 0)) * 4; return [px[i], px[i + 1], px[i + 2]]; };
}
const isHairRed = ([r, g, b]) => r > 95 && r > g * 1.7 && r > b * 1.45; // Kachi's red hair (not skin/orange)

const boneIdx = (sk, n) => sk.bones.findIndex((b) => b.name.replace(/[:_]/g, '').toLowerCase().endsWith(n));
const boneLocal = (mesh, i, out) => (i < 0 ? null : mesh.worldToLocal(mesh.skeleton.bones[i].getWorldPosition(out)));

// Build (or reuse) the kaHair attribute from the rest pose (skinned positions, mesh-local). Returns the hair vertex count.
function detect(mesh) {
  const g = mesh.geometry; if (g.userData.kaHairN !== undefined) return g.userData.kaHairN;
  const pos = g.attributes.position, uv = g.attributes.uv, sk = mesh.skeleton, n = pos.count;
  const w = new Float32Array(n); g.userData.kaHairN = 0;
  const sample = uv && texSampler(mesh.material?.map), B = (nm) => boneLocal(mesh, boneIdx(sk, nm), new THREE.Vector3());
  const head = B('head'), neck = B('neck'), hips = B('hips'), chest = B('spine2') || B('spine1'), foot = B('leftfoot'), toe = B('lefttoebase');
  if (sample && head && neck && hips && chest) {
    const up = head.clone().sub(hips).normalize(), unit = head.distanceTo(hips) * 0.2; // ~head-neck length on a human
    const fwd = foot && toe ? toe.clone().sub(foot) : new THREE.Vector3(0, 0, 1); fwd.addScaledVector(up, -fwd.dot(up)).normalize();
    const P = new Float32Array(n * 3), C = new Uint8Array(n * 3);
    for (let i = 0; i < n; i++) { mesh.applyBoneTransform(i, _v.fromBufferAttribute(pos, i)).toArray(P, i * 3); C.set(sample(uv.getX(i), uv.getY(i)), i * 3); }
    // hair colour = mean of red texels clearly on top of the head (seed), then accept verts near that colour
    const hy = head.dot(up); let sr = 0, sg = 0, sb = 0, sn = 0;
    for (let i = 0; i < n; i++) { _v.fromArray(P, i * 3); const c = [C[i * 3], C[i * 3 + 1], C[i * 3 + 2]];
      if (_v.dot(up) > hy + unit * 0.6 && isHairRed(c)) { sr += c[0]; sg += c[1]; sb += c[2]; sn++; } }
    if (sn > 20) {
      sr /= sn; sg /= sn; sb /= sn;
      const _side = new THREE.Vector3().crossVectors(up, fwd).normalize();
      const shoulderY = neck.dot(up) - unit * 0.5, scalp = unit * 1.3, cz = chest.dot(fwd);
      const d = new Float32Array(n); let dmax = 0, cnt = 0;
      for (let i = 0; i < n; i++) {
        _v.fromArray(P, i * 3); const y = _v.dot(up), r = C[i * 3], gg = C[i * 3 + 1], b = C[i * 3 + 2];
        const above = y > shoulderY, behind = _v.dot(fwd) < cz - unit * 0.7 && y > hips.dot(up) - unit * 3;
        // exclude red armour / shoulder pads: below the head AND off to the side of the body (hair hangs behind / centred)
        const lat = Math.abs(_v.dot(_side) - head.dot(_side)), shoulderPad = y < hy - unit * 0.2 && lat > unit * 0.9 && _v.dot(fwd) > cz - unit * 1.2;
        if (shoulderPad || !(above || behind) || !isHairRed([r, gg, b]) || Math.hypot(r - sr, gg - sg, b - sb) > 40) { d[i] = -1; continue; }
        d[i] = Math.max(0, _v.distanceTo(head) - scalp); dmax = Math.max(dmax, d[i]); cnt++;
      }
      if (cnt > 30 && dmax > 0) for (let i = 0; i < n; i++) if (d[i] >= 0) w[i] = Math.min(1, d[i] / dmax);
      if (DBG) g.userData.kaDbg = { seed: [sr, sg, sb, sn], unit, cnt, dmax, n };
      g.userData.kaHairN = cnt; g.userData.kaHairLen = dmax + scalp;
    }
  }
  g.setAttribute('kaHair', new THREE.BufferAttribute(w, 1));
  return g.userData.kaHairN;
}

const VERT_DECL = 'attribute float kaHair;\nuniform vec3 kaHOff;\nuniform vec3 kaHSide;\nuniform vec4 kaHWave;\nuniform vec3 kaCapA;\nuniform vec3 kaCapB;\nuniform float kaCapR;\n';
// bend: tip offset scaled by weight^1.6 + travelling sway wave; then keep out of the body capsule (hair only, w>0)
const VERT_BODY = `#include <skinning_vertex>
if (kaHair > 0.001) {
  float kw = pow(kaHair, 1.6);
  vec3 kd = kaHOff * kw + kaHSide * (sin(kaHWave.x - kaHair * kaHWave.y) * kaHWave.z * kaHair);
  vec3 kp = transformed + kd;
  vec3 ab = kaCapB - kaCapA; float kt = clamp(dot(kp - kaCapA, ab) / dot(ab, ab), 0.0, 1.0);
  vec3 kq = kp - (kaCapA + ab * kt); float kl = length(kq);
  if (kl < kaCapR && kl > 1e-5) kp += kq / kl * (kaCapR - kl) * smoothstep(0.0, 0.3, kaHair);
  transformed = mix(transformed, kp, 1.0);${DBG ? '\n  vKaHair = kaHair;' : ''}
}`;

function patch(mat, uniforms, key) {
  const m = mat.clone(), prev = mat.onBeforeCompile;
  m.onBeforeCompile = (sh, r) => {
    prev?.call(mat, sh, r); Object.assign(sh.uniforms, uniforms);
    sh.vertexShader = VERT_DECL + (DBG ? 'varying float vKaHair;\n' : '') + sh.vertexShader.replace('#include <skinning_vertex>', VERT_BODY);
    if (DBG) sh.fragmentShader = 'varying float vKaHair;\n' + sh.fragmentShader.replace('#include <opaque_fragment>', 'outgoingLight = mix(outgoingLight, vec3(vKaHair, 1.0 - vKaHair, 0.0), step(0.001, vKaHair));\n#include <opaque_fragment>');
  };
  const pk = mat.customProgramCacheKey?.bind(mat);
  m.customProgramCacheKey = () => key + (pk ? pk() : '') + (DBG ? 'dbg' : '');
  m.userData = { ...mat.userData, shared: false, kaHairOf: mat };
  return m;
}

// Called by buildRig after applyToonLook. Returns rig.hair (or null when the model has no detectable hair).
export function attachHair(model) {
  if (OFF) return null;
  const meshes = []; model.updateMatrixWorld(true);
  model.traverse((o) => { if (o.isSkinnedMesh && !o.userData.kaOutline && !Array.isArray(o.material)) meshes.push(o); });
  const hm = meshes.filter((o) => { try { return detect(o) > 0; } catch (e) { console.warn('hair detect', e); return false; } });
  if (!hm.length) return null;
  const U = { kaHOff: { value: new THREE.Vector3() }, kaHSide: { value: new THREE.Vector3() }, kaHWave: { value: new THREE.Vector4() },
    kaCapA: { value: new THREE.Vector3() }, kaCapB: { value: new THREE.Vector3() }, kaCapR: { value: 0 } };
  const outl = new Map();
  const outlineFor = (om) => { let c = outl.get(om); if (!c) { c = patch(om, U, 'ka-hair-ol'); outl.set(om, c); } return c; };
  for (const o of hm) {
    o.material = patch(o.material, U, 'ka-hair-toon');
    for (const c of o.children) if (c.userData.kaOutline) c.material = outlineFor(c.material);
  }
  const sk = hm[0].skeleton, find = (n) => { const i = boneIdx(sk, n); return i >= 0 ? sk.bones[i] : null; };
  return { U, mesh: hm[0], outlineFor, head: find('head'), hips: find('hips'), neck: find('neck'), len: hm[0].geometry.userData.kaHairLen,
    p: new THREE.Vector3(), v: new THREE.Vector3(), last: null, t: Math.random() * 10 };
}

// Per-frame spring (world space, metres). view: UnitView (rig, rot, spd, dash, forceKind/lastSwingT, root).
const _hp = new THREE.Vector3(), _vel = new THREE.Vector3(), _tg = new THREE.Vector3(), _fw = new THREE.Vector3(), _rt = new THREE.Vector3();
export function updateHair(view, dt, frozen) {
  const h = view.rig?.hair; if (!h || !h.head || dt <= 0 || frozen) return;
  dt = Math.min(dt, 1 / 30);
  h.head.getWorldPosition(_hp);
  if (!h.last || _hp.distanceTo(h.last) > 4) { h.last = _hp.clone(); h.vel = new THREE.Vector3(); h.rotL = view.rot || 0; }
  _vel.subVectors(_hp, h.last).divideScalar(dt); h.last.copy(_hp);
  h.vel.lerp(_vel, Math.min(1, dt * 9)); // smoothed head velocity (anim + run + hop + dash)
  let dr = (view.rot || 0) - h.rotL; while (dr > Math.PI) dr -= Math.PI * 2; while (dr < -Math.PI) dr += Math.PI * 2; h.rotL = view.rot || 0;
  const om = THREE.MathUtils.clamp(dr / dt, -12, 12); // turn rate rad/s
  const ry = view.root.rotation.y; _fw.set(Math.sin(ry), 0, Math.cos(ry)); _rt.set(_fw.z, 0, -_fw.x);
  // target: stream opposite the head velocity (lift a little with speed), swing outward when turning
  const sp = Math.hypot(h.vel.x, h.vel.z);
  _tg.set(-h.vel.x * 0.055, -h.vel.y * 0.05 + Math.min(0.3, sp * 0.02), -h.vel.z * 0.055).addScaledVector(_rt, om * 0.05);
  const L = 0.75; if (_tg.length() > L) _tg.setLength(L);
  // swing / dash kick (one-shot impulse on the spring velocity)
  if (view.lastSwingT !== h.swingSeen) { if (h.swingSeen !== undefined) h.v.addScaledVector(_fw, -1.6).y += 1.2; h.swingSeen = view.lastSwingT; }
  if (view.dash && !h.dashSeen) { h.v.addScaledVector(_fw, -2.2).y += 0.8; } h.dashSeen = !!view.dash;
  // underdamped spring ~3.2 Hz, zeta 0.32: lag, a visible overshoot, settles in ~0.6 s
  const w = 2 * Math.PI * 3.2, z = 0.32;
  h.t += dt;
  for (let s = 0, n = 2, d = dt / n; s < n; s++) { // 2 substeps (semi-implicit Euler)
    h.v.addScaledVector(_v.subVectors(_tg, h.p), w * w * d).addScaledVector(h.v, -2 * z * w * d);
    h.p.addScaledVector(h.v, d);
  }
  if (h.p.length() > 0.9) h.p.setLength(0.9);
  // to mesh-local (pre-scale) space; mesh matrixWorld already updated by the renderer last frame (1-frame lag is invisible)
  const mw = h.mesh.matrixWorld; _m.copy(mw).invert();
  const U = h.U;
  // swinging hair arcs upward instead of stretching: lift the tip by ~h^2 / 2L
  const Lw = (h.len || 0.5) * mw.getMaxScaleOnAxis(), ph = Math.hypot(h.p.x, h.p.z);
  _b.copy(h.p); _b.y += Math.min(ph, ph * ph / (2 * Math.max(0.3, Lw)));
  U.kaHOff.value.copy(_b).transformDirection(_m).multiplyScalar(_b.length() / Math.max(1e-6, mw.getMaxScaleOnAxis()));
  // idle breeze: gentle lateral sway travelling down the ponytail (stronger at rest)
  const calm = Math.max(0, 1 - sp / 4), amp = (0.035 + 0.03 * calm) / Math.max(1e-6, mw.getMaxScaleOnAxis());
  U.kaHSide.value.copy(_rt).add(_v.set(0, 0, 0).addScaledVector(_fw, -0.3)).transformDirection(_m);
  U.kaHWave.value.set(h.t * 2.4, 3.0, amp, 0);
  // body capsule hips -> neck (mesh-local)
  if (h.hips && h.neck) {
    U.kaCapA.value.copy(h.hips.getWorldPosition(_a)).applyMatrix4(_m);
    U.kaCapB.value.copy(h.neck.getWorldPosition(_b)).applyMatrix4(_m);
    U.kaCapR.value = 0.2 / Math.max(1e-6, mw.getMaxScaleOnAxis());
  }
}
