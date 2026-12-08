// Character life animations (docs/SPEC-ATTRIBUTES-SHOPS.md 3e) for heroes. Monsters: creeps.js (fidgets, roar, deaths).
// - personality idle (subtle per-hero pose) + fidgets every 6-12 s when standing still out of combat
// - kill cheer (<=1.2 s, cancelled by any order) + personal VFX, bigger on streaks/multi-kills
// - death collapse (knees drop, fall forward) then fade; nearby allies do a short dismay
// - end-screen victory/defeat pose (small Three.js view)
// All motion is code layered on the mixamo bones AFTER the mixer update (units.js calls lifeTick), using GLB clips where
// they exist (mage 'cheer', shadow 'defeat_02'). Own group 'lifeG' sits between root and lean so nothing else is touched.
import * as THREE from 'three';
import { astraTex } from './astrafx.js';
import { HEROES } from '@kachi/shared/src/heroes.js';
import { loadModel, buildRig } from './units.js';
import { idleShow } from './vfx/idle-show.js';

const X = new THREE.Vector3(1, 0, 0), Y = new THREE.Vector3(0, 1, 0), Z = new THREE.Vector3(0, 0, 1); // character space: X left, Y up, Z forward
const clamp = (x) => Math.min(1, Math.max(0, x));
const ss = (a, b, x) => { const k = clamp((x - a) / (b - a)); return k * k * (3 - 2 * k); };
const env = (t, L, i = 0.25, o = 0.3) => ss(0, i, t) * (1 - ss(L - o, L, t));
const bump = (t, at, w = 0.12) => Math.max(0, 1 - Math.abs(t - at) / w);
const hid = (id) => String(id || '').replace(/-android$/, '');
const heroColor = (id) => new THREE.Color(HEROES[id]?.color || '#3fd6ff').getHex();

const BN = ['Spine', 'Spine1', 'Spine2', 'Neck', 'Head', 'LeftArm', 'LeftForeArm', 'LeftHand', 'RightArm', 'RightForeArm', 'RightHand', 'LeftUpLeg', 'LeftLeg', 'RightUpLeg', 'RightLeg'];
function bonesOf(model) {
  return model.userData.kaLifeBones ??= Object.fromEntries(BN.map((n) => [n, model.getObjectByName('mixamorig' + n) || model.getObjectByName('mixamorig:' + n)]));
}
// rotate a bone about a character-space axis (premultiplied in the parent's frame), so recipes read the same on every rig
const _qa = new THREE.Quaternion(), _qp = new THREE.Quaternion(), _qi = new THREE.Quaternion(), _ax = new THREE.Vector3();
function rotator(B, qChar) {
  return (name, axis, ang) => {
    const b = B[name]; if (!b || !ang || !b.parent) return;
    b.parent.getWorldQuaternion(_qp);
    _qa.setFromAxisAngle(_ax.copy(axis).applyQuaternion(qChar), ang);
    _qi.copy(_qp).invert().multiply(_qa).multiply(_qp);
    b.quaternion.premultiply(_qi);
  };
}

// ---- per-hero personality idle (w = weight 0..1, T = clock) ----
const IDLE = {
  'kachi-feudal': (R, w) => { R('Spine1', X, -0.06 * w); R('Head', X, -0.06 * w); }, // proud, chin up
  'kachi-mage': (R, w, T) => { R('Spine', Z, 0.05 * Math.sin(T * 0.9) * w); R('Head', Z, 0.06 * Math.sin(T * 0.7 + 1) * w); }, // dreamy sway
  'kachi-engineer': (R, w, T) => { R('Head', Z, 0.12 * w); R('Spine', Y, 0.07 * Math.sin(T * 0.5) * w); }, // curious head tilt
  'kachi-ranger': (R, w, T) => { R('Spine', Z, -0.05 * w); R('Head', Y, 0.3 * Math.sin(T * 0.45) * w); }, // weight on one hip, scanning
  'kachi-brawler': (R, w, T, g) => { R('Spine2', X, 0.03 * w); R('LeftArm', X, -0.2 * w); R('RightArm', X, -0.2 * w); g.position.y += 0.035 * Math.abs(Math.sin(T * 3)) * w; }, // guard + bounce
  'kachi-shadow': (R, w) => { R('Spine1', X, 0.12 * w); R('Head', X, -0.1 * w); }, // hunched, eyes up
};
// ---- fidgets: [length s, recipe(R, t, e, g, v)] ----
const FIDGET = {
  'kachi-feudal': [1.9, (R, t, e) => { // adjusts the katana: right hand to the hilt, a little twist, a glance down
    R('Spine1', Y, -0.15 * e); R('RightArm', X, -0.75 * e); R('RightForeArm', X, -1.0 * e); R('RightHand', Z, 0.5 * Math.sin(t * 7) * e * ss(0.4, 0.6, t));
    R('Head', X, 0.3 * e); R('Head', Y, -0.35 * e); }],
  'kachi-mage': [1.7, (R, t, e) => { // twirls the staff: forearm up, one full wrist spin
    R('RightArm', X, -0.55 * e); R('RightForeArm', X, -0.9 * e); R('RightHand', Y, Math.PI * 2 * ss(0.25, 1.35, t));
    R('Head', Y, -0.2 * e); R('Spine', Z, 0.08 * Math.sin(t * 4) * e); }],
  'kachi-engineer': [1.6, (R, t, e) => { // spins the wrench twice and checks it
    R('RightArm', X, -0.6 * e); R('RightForeArm', X, -1.1 * e); R('RightHand', X, Math.PI * 4 * ss(0.2, 1.2, t));
    R('Head', X, 0.35 * e); R('Head', Y, -0.25 * e); }],
  'kachi-ranger': [2.0, (R, t, e) => { // bow (right hand) held out, left hand draws and plucks the string twice, listens
    R('RightArm', X, -1.1 * e); R('RightForeArm', X, -0.3 * e); R('LeftArm', X, -0.9 * e); R('LeftForeArm', X, -1.5 * e); R('LeftForeArm', Y, -0.6 * e);
    R('LeftHand', X, 0.45 * (bump(t, 0.85) + bump(t, 1.2))); R('Head', Y, -0.35 * e); R('Head', X, 0.18 * e); }],
  'kachi-brawler': [1.9, (R, t) => { // cracks the knuckles (two pops), then rolls the neck
    const a = env(t, 1.15, 0.25, 0.25), p = bump(t, 0.5, 0.08) + bump(t, 0.8, 0.08), n = env(t - 1.0, 0.9, 0.2, 0.25);
    R('LeftArm', X, -1.0 * a); R('RightArm', X, -1.0 * a); R('LeftForeArm', Y, -0.9 * a); R('RightForeArm', Y, 0.9 * a);
    R('Spine2', X, 0.1 * p); R('LeftHand', X, 0.35 * p); R('RightHand', X, 0.35 * p); R('Head', X, 0.12 * a);
    R('Head', Z, 0.35 * Math.sin((t - 1.0) * 7.5) * n); }],
  'kachi-shadow': [1.3, (R, t, e, g, v) => { // flickers out and back (visibility strobe + side slip)
    R('Spine1', X, 0.1 * e); const on = t > 0.2 && t < 1.05;
    g.position.x += on ? Math.sin(t * 37) * 0.18 : 0;
    v.model.visible = !(on && Math.sin(t * 46) > 0.2); }],
};
const FIDGET_DEF = [1.6, (R, t, e) => { R('Head', Z, 0.3 * Math.sin(t * 6) * e); R('Spine2', X, -0.1 * e); }]; // neck roll + stretch

// kill cheer, code layered (b = big: streak / multi-kill)
function cheerPose(R, t, b, g) {
  const L = b ? 1.15 : 0.95, a = env(t, L, 0.14, 0.3), pump = Math.sin(clamp((t - 0.12) / 0.6) * Math.PI * (b ? 3 : 2));
  R('Spine2', X, -0.18 * a); R('Head', X, -0.3 * a);
  R('RightArm', X, -2.5 * a); R('RightForeArm', X, (-0.5 + 0.45 * pump) * a);
  if (b) { R('LeftArm', X, -2.5 * a); R('LeftForeArm', X, (-0.5 - 0.45 * pump) * a); }
  else { R('LeftArm', Z, 0.25 * a); }
  g.position.y += Math.sin(clamp((t - 0.08) / 0.45) * Math.PI) * (b ? 0.55 : 0.22);
}
// death collapse: knees buckle (0-0.4 s), then the body tips forward and lands (0.35-0.95 s)
function collapsePose(R, t, g) {
  const k1 = ss(0, 0.42, t), k2 = clamp((t - 0.35) / 0.6) ** 2;
  R('LeftUpLeg', X, -1.35 * k1); R('RightUpLeg', X, -1.2 * k1); R('LeftLeg', X, 1.7 * k1); R('RightLeg', X, 1.55 * k1);
  R('Spine', X, 0.35 * k1); R('Spine1', X, 0.15 * k1); R('Head', X, 0.45 * k1 - 0.3 * k2);
  R('LeftArm', X, -0.35 * k1 - 0.9 * k2); R('RightArm', X, -0.25 * k1 - 0.9 * k2); R('LeftForeArm', X, -0.3 * k2); R('RightForeArm', X, -0.3 * k2);
  const th = 1.3 * k2 + (t > 0.95 ? 0.07 * Math.sin(Math.min(1, (t - 0.95) / 0.25) * Math.PI) : 0), cy = 0.8, cz = 0.6; // tip over the knees (pivot c), slide back a bit so the body lies on the spot
  g.rotation.x = th; g.position.y = -0.75 * k1 + cy - (cy * Math.cos(th) - cz * Math.sin(th)); g.position.z = -0.7 * k2 + cz - (cy * Math.sin(th) + cz * Math.cos(th));
}
function dismayPose(R, t, e) { R('Spine', X, 0.18 * e); R('Head', X, 0.35 * e); R('Head', Y, 0.25 * Math.sin(t * 9) * e * ss(0.2, 0.4, t)); }
function kneelPose(R, T) { // end-screen defeat (no clip): kneeling, head down, slow breathing
  R('LeftUpLeg', X, -1.4); R('RightUpLeg', X, -0.2); R('LeftLeg', X, 1.6); R('RightLeg', X, 1.55); // right knee down, left foot planted
  R('Spine', X, 0.3 + 0.03 * Math.sin(T * 1.6)); R('Head', X, 0.5); R('LeftArm', X, -0.5); R('LeftForeArm', X, -0.6); R('RightArm', X, -0.2);
}
function victoryPose(R, T, g) { // end-screen victory (no clip): fist pumps + little hops
  const p = Math.sin(T * 5), h = Math.max(0, Math.sin(T * 5));
  R('Spine2', X, -0.15); R('Head', X, -0.25); R('RightArm', X, -2.6); R('RightForeArm', X, -0.4 + 0.4 * p); R('LeftArm', Z, 0.35); R('LeftForeArm', X, -1.2);
  g.position.y = 0.18 * h;
}

// ---- fade (per-view material clones, restored on respawn) ----
function setFade(v, a) {
  const L = v.lf;
  if (a >= 1) { if (L.faded) { for (const [m, mat] of L.orig) m.material = mat; L.faded = false; } return; }
  if (!L.faded) {
    L.orig = new Map(); L.clones ??= new Map();
    v.model.traverse((o) => { if (!o.isMesh) return; L.orig.set(o, o.material);
      let c = L.clones.get(o.material); if (!c) { c = o.material.clone(); c.onBeforeCompile = o.material.onBeforeCompile; c.customProgramCacheKey = o.material.customProgramCacheKey; c.transparent = true; c.depthWrite = !o.userData.kaOutline; L.clones.set(o.material, c); }
      o.material = c; });
    L.faded = true;
  }
  for (const c of L.clones.values()) c.opacity = a;
}

let G = null; // gfx (vfx + units) from main.js
const _q = new THREE.Quaternion();
// Called by units.js after the mixer update for hero views.
export function lifeTick(v, u, dt, dead, frozen) {
  if (!v.model || !v.lean) return;
  const L = v.lf ??= { idleT: 0, next: 6 + Math.random() * 6, pw: 0 };
  if (!L.g) { L.g = new THREE.Group(); v.root.remove(v.lean); L.g.add(v.lean); v.root.add(L.g); }
  v._u = u;
  const g = L.g, T = v.clock, id = hid(v.kind);
  g.position.set(0, 0, 0); g.rotation.set(0, 0, 0);
  if (frozen) return;
  v.lean.getWorldQuaternion(_q);
  // owner 5 Dec: no code bone twisting (heads/arms/spine) — body motion only from real clips; R is a no-op except the death collapse
  const R0 = rotator(bonesOf(v.model), _q), R = (n, ax, ang) => { if (L.deadT != null) R0(n, ax, ang); };
  // ---- death: collapse -> hold -> fade; respawn restores ----
  if (dead) {
    if (L.deadT == null) { L.deadT = 0; L.fid = null; L.cheer = null; L.dis = null; L.landed = false; }
    L.deadT += dt; const t = L.deadT;
    collapsePose(R, t, g);
    if (t > 0.95 && !L.landed) { L.landed = true; const p = v.root.position, ga = G?.actions?.grand; ga?.ring({ x: p.x + Math.sin(v.rot) * 1.6, z: p.z + Math.cos(v.rot) * 1.6 }, 2.2, 0x8a8078, 0.5, 'bRingThin'); }
    const a = 1 - ss(2.2, 3.0, t);
    v.model.visible = a > 0.01; setFade(v, a);
    return;
  }
  if (L.deadT != null) { L.deadT = null; setFade(v, 1); v.model.visible = true; }
  const moving = v.spd > 1.2, combat = T - (v.combatT ?? -9) < 2.5, busy = !!v.forceAct && v.forceKind !== 'cheer';
  const order = moving || u.state === 'attack' || u.state === 'cast' || busy;
  // ---- kill cheer ----
  if (L.cheer) {
    const C = L.cheer; C.t += dt;
    if (order && C.t > 0.05) { if (v.forceKind === 'cheer') v.release(0.12); C.out = C.out ?? 1; } // any order cancels
    if (C.out != null) C.out -= dt / 0.15;
    if (!C.clip) { const k = C.out != null ? Math.max(0, C.out) : 1; cheerPose((n, ax, ang) => R(n, ax, ang * k), C.t, C.big, g); }
    if (C.t > (C.big ? 1.15 : 0.95) || (C.out != null && C.out <= 0)) L.cheer = null;
  }
  // ---- personality idle + fidgets (standing still, out of combat) ----
  const calm = !moving && !combat && !v.forceAct && !L.cheer && u.state !== 'attack' && u.state !== 'cast';
  L.pw += ((calm ? 1 : 0) - L.pw) * Math.min(1, dt * 3);
  // owner 5 Dec: code-posed idles looked unnatural — rely on the real (Tripo) idle clips; personality pose disabled
  // if (L.pw > 0.01) IDLE[id]?.(R, L.pw, T, g);
  if (calm) L.idleT += dt; else L.idleT = 0;
  // old code-posed fidgets retired (owner: no code bone twisting); idle showcase = real clip + signature VFX (vfx/idle-show.js)
  idleShow(G, v, u, dt, L, calm, order);
  if (L.fid) {
    const f = L.fid; f.t += dt; if (!calm) f.k -= dt / 0.2; // interrupted: blend out in 0.2 s
    const [len, fn] = f.F, e = env(f.t, len) * Math.max(0, f.k);
    v.model.visible = true;
    fn((n, ax, ang) => R(n, ax, ang * Math.max(0, f.k)), f.t, e, g, v);
    if (f.t >= len || f.k <= 0) { L.fid = null; L.idleT = 0; L.next = 6 + Math.random() * 6; v.model.visible = true; }
  }
  // ---- ally dismay ----
  if (L.dis) { L.dis.t += dt; const e = env(L.dis.t, 0.9, 0.15, 0.3) * (calm || !moving ? 1 : 0.3); dismayPose(R, L.dis.t, e); if (L.dis.t > 0.9) L.dis = null; }
}

function startCheer(v, big) {
  if (!v?.model || v.dead || !v.lf) return;
  const L = v.lf, again = L.cheer && L.cheer.t < 0.5;
  if (again && L.cheer.big >= big) return;
  L.fid = null; L.idleT = 0;
  const clip = v.actions?.cheer && v.oneShot && !v.forceAct ? v.oneShot('cheer', { timeScale: v.actions.cheer.getClip().duration / (big ? 1.15 : 0.95), until: big ? 1.1 : 0.9, kind: 'cheer', fade: 0.12 }) : false;
  L.cheer = { t: 0, big, clip };
  const p = v.root.position, c = heroColor(hid(v.kind)), ga = G?.actions?.grand;
  if (!ga) return;
  const top = { x: p.x, y: 3.3, z: p.z };
  ga.flash(top, big ? 2.4 : 1.4, c); ga.sparks(top, c, big ? 22 : 10, big ? 9 : 6);
  ga.flip(top, 'bStarx', big ? 2.6 : 1.5, c, 0.4);
  if (big) { ga.ring({ x: p.x, z: p.z }, 3.2, c, 0.6); G.actions.E?.pillar?.(p.x, p.z, c, 0.8); }
}

// Snapshot fx hook (main.js): kill -> cheer, streak/multi announce -> bigger cheer, hero death -> nearby allies' dismay.
export function lifeFx(f, gfx) {
  G = gfx; const views = gfx.units?.views; if (!views) return;
  if (f.kind === 'death') {
    const vv = views.get(f.id); if (!vv || vv.creep || !vv._u) return;
    const k = f.kid != null && views.get(f.kid);
    if (k && !k.creep && k._u && k._u.team !== vv._u.team) startCheer(k, (k._u.streak || 0) + 1 >= 3 ? 1 : 0);
    for (const a of views.values()) {
      if (a === vv || a.creep || !a._u || a.dead || a._u.team !== vv._u.team || !a.lf) continue;
      if (Math.hypot(a._u.x - f.x, a._u.z - f.z) < 10 && !a.lf.cheer) a.lf.dis = { t: -Math.random() * 0.25 };
    }
  } else if (f.kind === 'announce' && f.id != null && (f.streak || f.multi) && !f.quiet) {
    startCheer(views.get(f.id), 1);
  }
}

// ---- end screen: the player's hero in a small Three.js view, victory / defeat pose ----
let endView = null;
export function closeEndPose() {
  if (!endView) return;
  endView.dead = true; cancelAnimationFrame(endView.raf); endView.renderer.dispose(); endView.renderer.forceContextLoss?.(); endView.canvas.remove(); endView = null;
}
// dbg (QA only, ?kadebug): { pose: 'fidget'|'cheer'|'bigcheer'|'collapse'|'dismay', t, yaw } freezes one recipe at time t
export async function showEndPose(container, heroId, res, dbg = null) {
  closeEndPose();
  if (!container || !heroId) return;
  const W = dbg ? 420 : 300, H = dbg ? 480 : 340, canvas = document.createElement('canvas');
  canvas.className = 'end-hero'; canvas.width = W * Math.min(2, devicePixelRatio); canvas.height = H * Math.min(2, devicePixelRatio);
  Object.assign(canvas.style, { width: W + 'px', height: H + 'px', display: 'block', margin: '0 auto' });
  const box = container.querySelector('.end-hero-slot') || container.firstElementChild || container; box.prepend(canvas);
  const renderer = new THREE.WebGLRenderer({ canvas, alpha: true, antialias: true });
  renderer.setPixelRatio(Math.min(2, devicePixelRatio)); renderer.setSize(W, H, false); renderer.outputColorSpace = THREE.SRGBColorSpace;
  const scene = new THREE.Scene(), cam = new THREE.PerspectiveCamera(30, W / H, 0.1, 50);
  cam.position.set(0, 2.1, 8.6); cam.lookAt(0, 1.45, 0);
  scene.add(new THREE.HemisphereLight(0xdfe9ff, 0x1a2550, 1.6));
  const key = new THREE.DirectionalLight(0xffffff, 2.2); key.position.set(3, 6, 5); scene.add(key);
  const rim = new THREE.DirectionalLight(res === 'DEFEAT' ? 0x5070ff : 0xff6070, 2); rim.position.set(-4, 3, -4); scene.add(rim);
  const disc = new THREE.Mesh(new THREE.CircleGeometry(1.6, 40).rotateX(-Math.PI / 2), new THREE.MeshBasicMaterial({ map: astraTex('end-disc'), color: res === 'DEFEAT' ? 0x5a7aff : 0xff4a5c, transparent: true, opacity: 0.8, depthWrite: false }));
  scene.add(disc);
  const ev = endView = { canvas, renderer, raf: 0, dead: false };
  const gltf = await loadModel(heroId).catch(() => null);
  if (ev.dead || !gltf) { if (!gltf) closeEndPose(); return; }
  const rig = buildRig(gltf, heroId), root = new THREE.Group(), g = new THREE.Group();
  root.add(g); g.add(rig.model); scene.add(root); root.rotation.y = 0.35;
  const A = rig.actions, win = res === 'VICTORY', lose = res === 'DEFEAT';
  const clipName = win && A.cheer ? 'cheer' : lose && A.defeat_02 ? 'defeat_02' : null;
  const act = A[clipName] || A.idle;
  if (act) { if (clipName === 'defeat_02') { act.setLoop(THREE.LoopOnce, 1); act.clampWhenFinished = true; } act.play(); }
  globalThis.kaVoice?.(heroId, win ? 'victory' : lose ? 'defeat' : 'idle', {}); // voice hook (audio.js) if the line exists
  const B = bonesOf(rig.model), R = rotator(B, root.quaternion); // character axes follow the turntable yaw
  let last = performance.now(), T = 0;
  const loop = (now) => {
    if (ev.dead) return;
    const dt = Math.min(0.05, (now - last) / 1000); last = now; T += dt;
    rig.mixer.update(dt); g.position.set(0, 0, 0); g.rotation.set(0, 0, 0);
    if (dbg) { act?.stop(); A.idle?.play(); const t = dbg.t ?? 0.8, I = hid(heroId), F = FIDGET[I] || FIDGET_DEF;
      if (dbg.pose === 'fidget') F[1](R, t, env(t, F[0]), g, { model: rig.model }); else if (dbg.pose === 'cheer' || dbg.pose === 'bigcheer') cheerPose(R, t, dbg.pose === 'bigcheer', g);
      else if (dbg.pose === 'collapse') collapsePose(R, t, g); else if (dbg.pose === 'dismay') dismayPose(R, t, env(t, 0.9, 0.15, 0.3)); else if (dbg.pose === 'idle') IDLE[I]?.(R, 1, t, g); else if (dbg.pose === 'raw') for (const [n, a, v] of dbg.rot || []) R(n, { X, Y, Z }[a], v);
      root.rotation.y = dbg.yaw ?? 0; renderer.render(scene, cam); ev.raf = requestAnimationFrame(loop); return; }
    if (!clipName) { if (win) victoryPose(R, T, g); else if (lose) { kneelPose(R, T); g.position.y = -0.72; } }
    root.rotation.y = 0.35 + Math.sin(T * 0.4) * 0.12;
    renderer.render(scene, cam);
    ev.raf = requestAnimationFrame(loop);
  };
  ev.raf = requestAnimationFrame(loop);
}
