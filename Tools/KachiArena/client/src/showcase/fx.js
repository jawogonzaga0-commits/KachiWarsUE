// Per-hero theme effects: one GPU point system per layer (all motion in the vertex shader) + a few cheap accent meshes.
import * as THREE from 'three';

const VERT = /* glsl */`
attribute vec4 aSeed;
uniform float uTime, uMode, uSize, uPix, uSpeed, uBoost;
varying float vA; varying vec4 vS; varying float vRot;
#define TAU 6.2831853
void main(){
  vec4 s = aSeed; float t = uTime * uSpeed; vec3 p; float a = 1.0;
  if (uMode < 0.5) {            // fall + sway (petals)
    float l = fract(t * 0.09 + s.y);
    p = vec3((s.x - 0.5) * 5.0 + sin(t * 0.8 + s.z * TAU) * 0.5 - l * 1.2, 4.2 - l * 4.6, (s.z - 0.5) * 3.2);
    a = smoothstep(0.0, 0.12, l) * smoothstep(1.0, 0.8, l);
  } else if (uMode < 1.5) {     // rise around a cylinder
    float l = fract(t * 0.07 + s.y); float ang = s.x * TAU + t * 0.25;
    float r = 0.9 + s.z * 1.6;
    p = vec3(cos(ang) * r, l * 3.8, sin(ang) * r * 0.7);
    a = smoothstep(0.0, 0.15, l) * smoothstep(1.0, 0.6, l);
  } else if (uMode < 2.5) {     // sparks: ballistic bursts from the floor
    float l = fract(t * (0.35 + s.w * 0.3) + s.y); float ang = s.x * TAU;
    vec3 v = vec3(cos(ang) * (0.6 + s.z * 1.4), 2.2 + s.w * 2.6, sin(ang) * (0.6 + s.z));
    vec3 o = vec3(cos(ang) * 0.5, 0.05, sin(ang) * 0.4);
    p = o + v * l - vec3(0.0, 4.5 * l * l, 0.0);
    a = (1.0 - l) * step(0.0, p.y);
  } else if (uMode < 3.5) {     // light streaks across the frame
    float l = fract(t * (0.25 + s.w * 0.35) + s.y);
    p = vec3(-4.5 + l * 9.0, 0.2 + s.x * 3.6, -1.4 + s.z * 2.0);
    a = sin(l * 3.14159);
  } else if (uMode < 4.5) {     // orbit + bob (runes)
    float ang = s.x * TAU + t * (0.18 + s.w * 0.2);
    float r = 1.1 + s.z * 1.3;
    p = vec3(cos(ang) * r, 0.3 + s.y * 3.0 + sin(t + s.w * TAU) * 0.15, sin(ang) * r * 0.75);
    a = 0.55 + 0.45 * sin(t * 2.0 + s.w * 20.0);
  } else {                      // smoke: slow, big, rising
    float l = fract(t * 0.05 + s.y);
    p = vec3((s.x - 0.5) * 3.4 + sin(t * 0.3 + s.z * 9.0) * 0.4, l * 3.2, (s.z - 0.5) * 2.0 - 0.6);
    a = sin(l * 3.14159);
  }
  vA = a * (1.0 + uBoost); vS = s; vRot = s.w * TAU + uTime * (s.z - 0.5) * 2.0;
  vec4 mv = modelViewMatrix * vec4(p, 1.0);
  gl_Position = projectionMatrix * mv;
  gl_PointSize = uSize * (0.55 + s.w * 0.9) * uPix / -mv.z;
}`;
const FRAG = /* glsl */`
uniform vec3 uC1, uC2; uniform float uShape, uTime, uAlpha;
varying float vA; varying vec4 vS; varying float vRot;
void main(){
  vec2 q = gl_PointCoord - 0.5; float m;
  vec2 r = vec2(cos(vRot) * q.x - sin(vRot) * q.y, sin(vRot) * q.x + cos(vRot) * q.y);
  if (uShape < 0.5) m = smoothstep(0.5, 0.0, length(q));
  else if (uShape < 1.5) { vec2 e = r * vec2(2.2, 1.0); m = smoothstep(0.5, 0.36, length(e)) * (0.65 + 0.35 * smoothstep(0.3, -0.3, r.y)); }
  else if (uShape < 2.5) { vec2 a = abs(r); float box = step(max(a.x, a.y), 0.42) - step(max(a.x, a.y), 0.3);
    float cr = step(a.x, 0.04) * step(a.y, 0.28) + step(a.y, 0.04) * step(a.x, 0.28); float dot = step(length(r), 0.08);
    m = clamp(box + cr * step(0.5, vS.z) + dot, 0.0, 1.0); }
  else if (uShape < 3.5) { m = smoothstep(0.08, 0.0, abs(q.y)) * smoothstep(0.5, 0.0, abs(q.x)) ; }
  else if (uShape < 4.5) { m = smoothstep(0.5, 0.0, length(q)); m *= m * 0.55; }
  else { vec2 a = abs(q); m = step(max(a.x, a.y), 0.32) * step(0.6, fract(sin(floor(uTime * 12.0) + vS.x * 91.0) * 437.5)); }
  vec3 c = mix(uC1, uC2, step(0.5, vS.z));
  gl_FragColor = vec4(c, m * vA * uAlpha);
  if (gl_FragColor.a < 0.01) discard;
}`;

function points(cfg, c1, c2, count) {
  const g = new THREE.BufferGeometry();
  const n = count ?? cfg.n, seed = new Float32Array(n * 4);
  for (let i = 0; i < seed.length; i++) seed[i] = Math.random();
  g.setAttribute('aSeed', new THREE.BufferAttribute(seed, 4));
  g.setAttribute('position', new THREE.BufferAttribute(new Float32Array(n * 3), 3));
  const m = new THREE.ShaderMaterial({
    vertexShader: VERT, fragmentShader: FRAG, transparent: true, depthWrite: false,
    blending: cfg.normal ? THREE.NormalBlending : THREE.AdditiveBlending,
    uniforms: {
      uTime: { value: 0 }, uMode: { value: cfg.mode }, uShape: { value: cfg.shape }, uSize: { value: cfg.size },
      uPix: { value: 600 }, uSpeed: { value: cfg.speed ?? 1 }, uBoost: { value: 0 }, uAlpha: { value: cfg.alpha ?? 1 },
      uC1: { value: new THREE.Color(cfg.c1 ?? c1) }, uC2: { value: new THREE.Color(cfg.c2 ?? c2) },
    },
  });
  const p = new THREE.Points(g, m); p.frustumCulled = false;
  return p;
}

// mode: 0 fall 1 rise 2 sparks 3 streak 4 orbit 5 smoke | shape: 0 dot 1 petal 2 rune 3 streak 4 smoke 5 glitch
const THEMES = {
  feudal: [{ mode: 0, shape: 1, size: 22, n: 70, c1: 0xd7262e, c2: 0xff5a6a }, { mode: 1, shape: 0, size: 10, n: 60, c1: 0x3fd6ff, c2: 0xffffff, alpha: 0.7 }],
  mage: [{ mode: 4, shape: 2, size: 20, n: 46, c1: 0x3fd6ff, c2: 0x8fb0ff }, { mode: 1, shape: 0, size: 9, n: 80, c1: 0x3fd6ff, c2: 0xffffff, alpha: 0.7 }],
  engineer: [{ mode: 2, shape: 0, size: 9, n: 140, c1: 0xff8a3d, c2: 0xffffff, speed: 1.0 }, { mode: 1, shape: 2, size: 20, n: 26, c1: 0x20b8d0, c2: 0x3fd6ff, alpha: 0.6 }],
  ranger: [{ mode: 3, shape: 3, size: 110, n: 40, c1: 0xffffff, c2: 0x3fd6ff }, { mode: 1, shape: 0, size: 8, n: 60, c1: 0x3fd6ff, c2: 0xffffff, alpha: 0.6 }],
  brawler: [{ mode: 2, shape: 0, size: 10, n: 110, c1: 0xff3d45, c2: 0xffb0b0, speed: 0.7 }, { mode: 1, shape: 0, size: 14, n: 40, c1: 0xd7262e, c2: 0xff3d45, alpha: 0.6 }],
  shadow: [{ mode: 5, shape: 4, size: 260, n: 34, c1: 0x05070f, c2: 0x141a33, normal: true, alpha: 0.9 }, { mode: 4, shape: 5, size: 16, n: 50, c1: 0x3fd6ff, c2: 0xffffff }],
};

function floorRing(c1, c2) {
  const cv = document.createElement('canvas'); cv.width = cv.height = 512;
  const g = cv.getContext('2d'), C = 256;
  const col = (c, a) => `rgba(${(c >> 16) & 255},${(c >> 8) & 255},${c & 255},${a})`;
  const rg = g.createRadialGradient(C, C, 0, C, C, C); rg.addColorStop(0, col(c1, 0.35)); rg.addColorStop(0.55, col(c1, 0.08)); rg.addColorStop(1, col(c1, 0));
  g.fillStyle = rg; g.fillRect(0, 0, 512, 512);
  g.lineWidth = 3; g.strokeStyle = col(c2, 0.9); g.beginPath(); g.arc(C, C, 200, 0, 7); g.stroke();
  g.lineWidth = 1.5; g.strokeStyle = col(0xffffff, 0.5); g.beginPath(); g.arc(C, C, 170, 0, 7); g.stroke();
  g.strokeStyle = col(c2, 0.7); g.lineWidth = 2;
  for (let i = 0; i < 48; i++) { const a = (i / 48) * Math.PI * 2, r0 = i % 4 ? 206 : 200, r1 = i % 4 ? 214 : 232; g.beginPath(); g.moveTo(C + Math.cos(a) * r0, C + Math.sin(a) * r0); g.lineTo(C + Math.cos(a) * r1, C + Math.sin(a) * r1); g.stroke(); }
  g.lineWidth = 6; g.strokeStyle = col(c1, 0.9);
  for (let i = 0; i < 3; i++) { const a = (i / 3) * Math.PI * 2; g.beginPath(); g.arc(C, C, 186, a, a + 0.6); g.stroke(); }
  const tex = new THREE.CanvasTexture(cv); tex.colorSpace = THREE.SRGBColorSpace;
  const m = new THREE.Mesh(new THREE.PlaneGeometry(4.6, 4.6), new THREE.MeshBasicMaterial({ map: tex, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending }));
  m.rotation.x = -Math.PI / 2; m.position.y = 0.01;
  return m;
}

const GRID_FRAG = `varying vec2 vUv; uniform float uTime; uniform vec3 uC;
void main(){ vec2 g = abs(fract(vUv * 14.0 - 0.5) - 0.5) / fwidth(vUv * 14.0); float l = 1.0 - min(min(g.x, g.y), 1.0);
  float d = length(vUv - 0.5) * 2.0; float scan = smoothstep(0.06, 0.0, abs(fract(uTime * 0.25) - d));
  gl_FragColor = vec4(uC, (l * 0.55 + scan * 0.6) * smoothstep(1.0, 0.2, d)); }`;

export function buildFx(theme, c1, c2) {
  const group = new THREE.Group(), tick = [];
  const layers = (THEMES[theme] || THEMES.feudal).map((cfg) => points(cfg, c1, c2));
  layers.forEach((p) => group.add(p));
  const ring = floorRing(c1, c2); group.add(ring);
  tick.push((t) => { ring.rotation.z = t * 0.12; });
  const add = (m) => (group.add(m), m);
  if (theme === 'feudal') {           // cyan blade arcs sweeping around the hero
    for (let i = 0; i < 3; i++) {
      const arc = add(new THREE.Mesh(new THREE.TorusGeometry(1.35 + i * 0.25, 0.018, 4, 64, Math.PI * 0.75),
        new THREE.MeshBasicMaterial({ color: i === 1 ? 0xffffff : 0x3fd6ff, transparent: true, blending: THREE.AdditiveBlending, depthWrite: false })));
      arc.position.y = 1.1 + i * 0.35; arc.rotation.set(Math.PI / 2 + 0.35 * (i - 1), 0.25 * i, 0);
      tick.push((t) => { arc.rotation.z = t * (1.6 + i * 0.5) + i * 2; arc.material.opacity = 0.35 + 0.45 * Math.max(0, Math.sin(t * 1.3 + i * 2)); });
    }
  } else if (theme === 'mage') {      // floating crystal shards
    const geo = new THREE.OctahedronGeometry(0.16, 0); geo.scale(0.6, 1.8, 0.6);
    const mat = new THREE.MeshStandardMaterial({ color: 0x9fe8ff, emissive: 0x2aa8ff, emissiveIntensity: 1.4, metalness: 0.2, roughness: 0.15, transparent: true, opacity: 0.9 });
    for (let i = 0; i < 8; i++) {
      const s = add(new THREE.Mesh(geo, mat)), a0 = (i / 8) * Math.PI * 2, r = 1.4 + (i % 3) * 0.3, y0 = 0.6 + (i % 4) * 0.6;
      tick.push((t) => { const a = a0 + t * 0.3; s.position.set(Math.cos(a) * r, y0 + Math.sin(t * 1.4 + i) * 0.15, Math.sin(a) * r * 0.7); s.rotation.y = t * 1.5 + i; });
    }
  } else if (theme === 'engineer') {  // holo grid floor + backdrop
    const mk = () => new THREE.ShaderMaterial({ vertexShader: 'varying vec2 vUv; void main(){ vUv = uv; gl_Position = projectionMatrix * modelViewMatrix * vec4(position,1.0); }',
      fragmentShader: GRID_FRAG, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, extensions: { derivatives: true },
      uniforms: { uTime: { value: 0 }, uC: { value: new THREE.Color(0x20b8d0) } } });
    const floor = add(new THREE.Mesh(new THREE.PlaneGeometry(9, 9), mk())); floor.rotation.x = -Math.PI / 2;
    const wall = add(new THREE.Mesh(new THREE.PlaneGeometry(9, 5), mk())); wall.position.set(0, 2.2, -2.5); wall.material.uniforms.uC.value.set(0x1a6a90);
    tick.push((t) => { floor.material.uniforms.uTime.value = t; wall.material.uniforms.uTime.value = t + 1.3; });
  } else if (theme === 'brawler') {   // red energy shockwaves
    for (let i = 0; i < 3; i++) {
      const w = add(new THREE.Mesh(new THREE.RingGeometry(0.9, 1.0, 64), new THREE.MeshBasicMaterial({ color: 0xff3d45, transparent: true, blending: THREE.AdditiveBlending, depthWrite: false, side: THREE.DoubleSide })));
      w.rotation.x = -Math.PI / 2; w.position.y = 0.03;
      tick.push((t) => { const l = (t * 0.55 + i / 3) % 1; w.scale.setScalar(0.5 + l * 3.2); w.material.opacity = (1 - l) * 0.9; });
    }
  } else if (theme === 'ranger') {    // long light beams
    for (let i = 0; i < 4; i++) {
      const b = add(new THREE.Mesh(new THREE.PlaneGeometry(6, 0.025), new THREE.MeshBasicMaterial({ color: i % 2 ? 0x3fd6ff : 0xffffff, transparent: true, blending: THREE.AdditiveBlending, depthWrite: false })));
      b.position.set(0, 0.8 + i * 0.7, -1.2); b.rotation.z = 0.18;
      tick.push((t) => { const l = (t * 0.4 + i * 0.27) % 1; b.position.x = -7 + l * 14; b.material.opacity = Math.sin(l * Math.PI) * 0.8; });
    }
  } else if (theme === 'shadow') {    // dark aura disc
    ring.material.blending = THREE.NormalBlending; ring.material.opacity = 0.8;
  }
  return {
    group,
    update(t, pix, boost) {
      for (const p of layers) { p.material.uniforms.uTime.value = t; p.material.uniforms.uPix.value = pix; p.material.uniforms.uBoost.value = boost; }
      for (const f of tick) f(t);
    },
  };
}

// Select "action" punch-in: slash crescent / cast burst / shot line + screen-space speed streaks.
const ACT_FRAG = /* glsl */`
varying vec2 vUv; uniform float uP, uT, uKind; uniform vec3 uC1, uC2;
void main(){
  vec2 q = vUv - 0.5; float a = 0.0; vec3 col = uC2;
  if (uKind < 0.5) {            // slash: crescent sweeping diagonally
    vec2 r = vec2(q.x * 0.8 + q.y * 0.6, -q.x * 0.6 + q.y * 0.8);
    float d = length(r - vec2(-0.18, 0.0)); float ang = atan(r.y, r.x);
    float prog = clamp(uT / 0.25, 0.0, 1.0);
    a = smoothstep(0.03, 0.0, abs(d - 0.38)) * smoothstep(-1.3, -1.3 + prog * 2.6, -ang) * step(-1.3, ang);
    col = mix(vec3(1.0), uC1, smoothstep(0.0, 0.03, abs(d - 0.38)));
  } else if (uKind < 1.5) {     // cast: expanding rune ring + core flash
    float d = length(q); float r0 = 0.05 + uT * 0.9;
    a = smoothstep(0.025, 0.0, abs(d - r0)) + smoothstep(0.18, 0.0, d) * 0.8;
    float ticks = step(0.5, fract(atan(q.y, q.x) * 3.8197)); a += smoothstep(0.012, 0.0, abs(d - r0 * 0.75)) * ticks * 0.8;
    col = mix(vec3(1.0), uC1, smoothstep(0.0, 0.2, d));
  } else {                      // shot: bright horizontal line
    a = smoothstep(0.02, 0.0, abs(q.y)) * smoothstep(0.5, 0.2, abs(q.x - 0.5 + uT * 1.5));
    col = mix(vec3(1.0), uC2, abs(q.y) * 30.0);
  }
  gl_FragColor = vec4(col * a * uP, 0.0);
}`;
export function buildAction(kind, c1, c2) {
  const group = new THREE.Group();
  const mat = new THREE.ShaderMaterial({ vertexShader: 'varying vec2 vUv; void main(){ vUv = uv; gl_Position = projectionMatrix * modelViewMatrix * vec4(position,1.0); }',
    fragmentShader: ACT_FRAG, transparent: true, depthWrite: false, depthTest: false, blending: THREE.AdditiveBlending,
    uniforms: { uP: { value: 0 }, uT: { value: 0 }, uKind: { value: kind === 'slash' ? 0 : kind === 'shoot' ? 2 : 1 }, uC1: { value: new THREE.Color(c1) }, uC2: { value: new THREE.Color(c2) } } });
  const q = new THREE.Mesh(new THREE.PlaneGeometry(4.4, 4.4), mat); q.position.set(0, 1.8, 0.8); q.renderOrder = 5; group.add(q);
  const streaks = points({ mode: 3, shape: 3, size: 160, n: 36, c1: 0xffffff, c2: c2 }, c1, c2);
  streaks.renderOrder = 6; streaks.material.depthTest = false; group.add(streaks);
  return {
    group,
    update(t, p) {
      mat.uniforms.uP.value = p * 1.6; mat.uniforms.uT.value = t;
      const u = streaks.material.uniforms; u.uTime.value = t * 6 + 3; u.uAlpha.value = p; u.uPix.value = innerHeight * 0.012;
    },
  };
}

// VFX library hook for the lobby cards (in-game ability recipes): createShowcaseVfx(scene, heroId, model)
export { createShowcaseVfx } from '../render/vfx/showcase.js';
