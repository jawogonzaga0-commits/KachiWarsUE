// Kachi Dronemaster W (Recon Drone): a small quadcopter built from separate meshes (body, 4 arms, PC-fan rotors,
// glowing eye) that flies from the hero to the target point, then hovers and bobs over a soft ground shadow.
// Geometry + materials are created once and shared (no per-cast shader compile); droneWarmObj() goes into the
// loading-time Quality.prewarm list so the first cast never stalls the frame.
import * as THREE from 'three';
import { assemble } from '../parts.js';

let K = null;
function kit() {
  if (K) return K;
  const c = document.createElement('canvas'); c.width = c.height = 64;
  const g = c.getContext('2d'), gr = g.createRadialGradient(32, 32, 2, 32, 32, 32);
  gr.addColorStop(0, 'rgba(0,0,0,0.55)'); gr.addColorStop(1, 'rgba(0,0,0,0)'); g.fillStyle = gr; g.fillRect(0, 0, 64, 64);
  const shadowTex = new THREE.CanvasTexture(c);
  K = {
    body: new THREE.MeshStandardMaterial({ color: 0x2a3240, metalness: 0.6, roughness: 0.4 }),
    trim: new THREE.MeshStandardMaterial({ color: 0x28c8a0, metalness: 0.3, roughness: 0.5, emissive: 0x0c5a48, emissiveIntensity: 0.6 }),
    blade: new THREE.MeshStandardMaterial({ color: 0x9fb4c8, metalness: 0.2, roughness: 0.6 }),
    eye: new THREE.MeshBasicMaterial({ color: 0x3fd6ff }),
    glow: new THREE.MeshBasicMaterial({ color: 0x3fd6ff, transparent: true, opacity: 0.35, blending: THREE.AdditiveBlending, depthWrite: false }),
    shadow: new THREE.MeshBasicMaterial({ map: shadowTex, transparent: true, depthWrite: false }),
    gBody: new THREE.BoxGeometry(0.9, 0.32, 0.9), gTop: new THREE.CylinderGeometry(0.3, 0.38, 0.16, 12),
    gArm: new THREE.BoxGeometry(0.85, 0.08, 0.12), gRing: new THREE.TorusGeometry(0.36, 0.05, 6, 20),
    gBlade: new THREE.BoxGeometry(0.62, 0.02, 0.1), gHub: new THREE.CylinderGeometry(0.07, 0.07, 0.08, 8),
    gEye: new THREE.SphereGeometry(0.13, 12, 8), gGlow: new THREE.SphereGeometry(0.24, 12, 8), gShadow: new THREE.PlaneGeometry(1, 1),
  };
  for (const v of Object.values(K)) if (v?.userData) v.userData.shared = true; // dispose.js skips shared
  return K;
}

// Parts (Astra -> Tripo, recipe models/props/parts/vfx-recon-drone.json, V35-V37): body, rotor-0..3 (spin), eye (blink).
// Each part uses its GLB once the recipe says "ready": true; until then the shared-kit code shapes below are the fallback.
const ROTOR_AT = [0, 1, 2, 3].map((i) => { const a = Math.PI / 4 + i * Math.PI / 2; return [Math.cos(a), Math.sin(a), a]; });
export function buildDrone() {
  const k = kit(), fb = {};
  const mesh = (geo, mat) => { const m = new THREE.Mesh(geo, mat); m.castShadow = false; return m; };
  fb.body = () => { const g = new THREE.Group(); g.add(mesh(k.gBody, k.body));
    const top = mesh(k.gTop, k.trim); top.position.y = 0.23; g.add(top);
    for (const [ax, az, a] of ROTOR_AT) { const arm = mesh(k.gArm, k.body); arm.position.set(ax * 0.55, 0.06, az * 0.55); arm.rotation.y = -a; g.add(arm); }
    return g; };
  const rotor = () => { const fan = new THREE.Group(); const ring = mesh(k.gRing, k.trim); ring.rotation.x = Math.PI / 2; fan.add(ring); // PC case-fan frame
    fan.add(mesh(k.gHub, k.body));
    for (let b = 0; b < 3; b++) { const bl = mesh(k.gBlade, k.blade); bl.position.y = 0.02; bl.rotation.y = b * Math.PI / 3; bl.rotation.x = 0.25; fan.add(bl); }
    return fan; };
  ROTOR_AT.forEach((_, i) => { fb['rotor-' + i] = rotor; });
  fb.eye = () => mesh(k.gEye, k.eye);
  const d = assemble('vfx-recon-drone', fb);
  const glow = mesh(k.gGlow, k.glow); glow.position.set(0, -0.06, 0.46); d.add(glow); // code VFX glow stays
  d.userData = { glow };
  return d;
}

// one drone + shadow for Quality.prewarm (compiles the shared materials at load time)
export function droneWarmObj() { const g = new THREE.Group(), d = buildDrone(), s = new THREE.Mesh(kit().gShadow, kit().shadow); s.rotation.x = -Math.PI / 2; g.add(d, s); return g; }

// V: vfx system; from/to: {x,y,z} ground points; dur: seconds of hover after arrival
export function reconDrone(V, from, to, dur = 8) {
  const k = kit(), root = new THREE.Group(), d = buildDrone(), sh = new THREE.Mesh(k.gShadow, k.shadow);
  sh.rotation.x = -Math.PI / 2; sh.renderOrder = 9; root.add(d, sh);
  root.material = { dispose() {} }; // V.custom disposes obj.material; shared materials must survive
  const fly = Math.min(0.7, 0.25 + Math.hypot(to.x - from.x, to.z - from.z) / 30), H = 3.2, life = fly + dur, yaw = Math.atan2(to.x - from.x, to.z - from.z);
  let last = 0;
  V.custom(root, { life, place(fx) {
    const t = fx.t, dt = Math.max(0, t - last); last = t;
    d.tick(dt); // rotor spin + eye blink (parts.js motion)
    let x, z, y, gy;
    if (t < fly) { const e = t / fly, s = e * e * (3 - 2 * e); x = from.x + (to.x - from.x) * s; z = from.z + (to.z - from.z) * s; gy = from.y + (to.y - from.y) * s; y = gy + 1.8 + (H - 1.8) * s + Math.sin(e * Math.PI) * 1.2; d.rotation.set(0.35 * (1 - s), yaw, 0); }
    else { const h = t - fly; x = to.x + Math.sin(h * 0.9) * 0.25; z = to.z + Math.cos(h * 0.7) * 0.25; gy = to.y; y = gy + H + Math.sin(h * 2.4) * 0.22; d.rotation.set(Math.sin(h * 1.7) * 0.06, yaw + h * 0.4, Math.cos(h * 1.3) * 0.06); }
    const out = Math.min(1, (life - t) / 0.35), inn = Math.min(1, t / 0.12), sc = Math.max(0.01, Math.min(out, inn));
    d.position.set(x, y + (1 - out) * 1.5, z); d.scale.setScalar(sc);
    d.userData.glow.scale.setScalar(1 + 0.25 * Math.sin(t * 6));
    const hgt = y - gy, ss = 1.6 - Math.min(0.6, hgt * 0.12);
    sh.position.set(x, gy + 0.05, z); sh.scale.set(ss * sc, ss * sc, 1);
  } });
}

// Falling server rack (rack-drop / fortress / drop-box-small): shared parts, lands, then sheds drive sleds + panel.
let RK = null;
function rkit() {
  if (RK) return RK;
  const k = kit();
  RK = { frame: k.body, trim: k.trim, led: k.eye, sled: k.blade,
    gFrame: new THREE.BoxGeometry(1, 2.2, 1), gBezel: new THREE.BoxGeometry(0.9, 2.0, 0.06), gSled: new THREE.BoxGeometry(0.78, 0.16, 0.5), gLed: new THREE.BoxGeometry(0.08, 0.05, 0.03), gRail: new THREE.BoxGeometry(0.06, 2.2, 0.06) };
  for (const v of Object.values(RK)) if (v?.userData) v.userData.shared = true;
  return RK;
}
// Parts (recipe models/props/parts/vfx-server-rack.json, V38-V39): frame (bottom pivot at y -1.1) + sled-0..5 (centre pivot).
export function buildRack() {
  const k = rkit(), sleds = []; let bezel = null;
  const fb = { frame: () => { const f = new THREE.Group(), g = new THREE.Group(); g.position.y = 1.1; f.add(g); // holder sits at y -1.1
    g.add(new THREE.Mesh(k.gFrame, k.frame));
    for (const sx of [-0.47, 0.47]) { const r = new THREE.Mesh(k.gRail, k.trim); r.position.set(sx, 0, 0.5); g.add(r); }
    bezel = new THREE.Mesh(k.gBezel, k.frame); bezel.position.z = 0.52; g.add(bezel); return f; } };
  const sled = () => { const s = new THREE.Group(); s.add(new THREE.Mesh(k.gSled, k.sled)); const l = new THREE.Mesh(k.gLed, k.led); l.position.set(0.3, 0, 0.27); s.add(l); return s; };
  for (let i = 0; i < 6; i++) fb['sled-' + i] = sled;
  const g = assemble('vfx-server-rack', fb);
  g.userData = { sleds, get bezel() { return bezel; } };
  g.addEventListener('assembled', () => { for (let i = 0; i < 6; i++) if (g.parts['sled-' + i]) sleds.push(g.parts['sled-' + i]); });
  return g;
}
export function rackWarmObj() { return buildRack(); }
// actions: Actions instance (uses its add(obj, life, step)); s = rack width
export function fallingRack(actions, x, z, life, s) {
  const g = buildRack(), fall = Math.max(0.25, life), total = fall + 2, { sleds } = g.userData;
  const vel = [0, 1, 2, 3, 4, 5].map(() => [(Math.random() - 0.5) * 3, 2 + Math.random() * 2, 1.5 + Math.random() * 2, (Math.random() - 0.5) * 8]);
  g.scale.setScalar(s); g.rotation.y = Math.random() * 6.28;
  actions.add(g, total, (o, k, dt, t) => {
    const f = Math.min(1, t / fall); o.position.set(x, s * 1.1 + 24 * (1 - f * f), z);
    if (t > fall) { const h = t - fall; // break apart: bezel swings open, sleds fly out and drop
      const bezel = g.userData.bezel; if (bezel) { bezel.rotation.y = Math.min(1.6, h * 5); bezel.position.x = Math.min(0.4, h * 1.2); }
      sleds.forEach((sl, i) => { const v = vel[i]; sl.position.x = v[0] * h; sl.position.z = 0.33 + v[2] * h; sl.position.y = Math.max(-1.1 + i * 0.02, -0.8 + i * 0.32 + v[1] * h - 6 * h * h); sl.rotation.z = v[3] * Math.min(h, 0.6); }); }
    if (t > total - 0.5) o.scale.setScalar(s * Math.max(0.01, (total - t) / 0.5));
  });
}
