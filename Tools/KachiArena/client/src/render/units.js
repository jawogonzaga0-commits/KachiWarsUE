import { attachHair, updateHair } from './hair.js';
import * as THREE from 'three';
import { astraDecal } from './astrafx.js';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import * as SkeletonUtils from 'three/examples/jsm/utils/SkeletonUtils.js';
import { TEAM_COLOR } from './scene.js';
import { CREEPS } from '@kachi/shared/src/creeps.js';
import { HERO_IDS, HEROES } from '@kachi/shared/src/heroes.js';
import { CreepVisual } from './creeps.js';
import { addShell, androidUrl, updateAndroid } from './android.js';
import { lifeTick } from './life.js';
import { markShared, disposeTree } from './dispose.js'; // spec 3e life animations (idle fidgets, kill cheer, death collapse)
import { assetUrl } from '../asset-url.js';


const loader = new GLTFLoader();
const cache = {}; // heroId -> Promise<gltf|null>
export function loadModel(heroId, url = assetUrl(`models/${heroId}.glb`)) {
  if (!(heroId in cache)) {
    cache[heroId] = new Promise((res) => loader.load(url, (g) => { markShared(g.scene); res(g); }, undefined, (e) => {
      console.warn('hero model failed', heroId, e); delete cache[heroId]; res(null); // retry on the next spawn instead of a permanent capsule
    }));
  }
  return cache[heroId];
}

// New heroes (shared/src/heroes-new.js): until their own Tripo GLB exists, borrow the closest existing body,
// tinted with the hero colour and labelled with a name plate (never a capsule).
export const PROXY_MODEL = { 'kachi-firewall': 'kachi-brawler', 'kachi-defrag': 'kachi-brawler', 'kachi-cloud': 'kachi-engineer', 'kachi-kitsune': 'kachi-shadow',
  'kachi-overclocker': 'kachi-feudal', 'kachi-rewind': 'kachi-ranger', 'kachi-rgb': 'kachi-ranger', 'kachi-sysadmin': 'kachi-mage', 'kachi-clipboard': 'kachi-mage', 'kachi-dronemaster': 'kachi-engineer' };
const heroCache = {};
export function loadHero(heroId) { return (heroCache[heroId] ??= loadHero0(heroId)); }
async function loadHero0(heroId) {
  const g = await loadModel(heroId); if (g) return { gltf: g, rigId: heroId, proxy: false };
  const p = PROXY_MODEL[heroId]; const gp = p && await loadModel(p);
  return gp ? { gltf: gp, rigId: p, proxy: true } : null;
}
function tintModel(model, hex, k = 0.45) {
  const c = new THREE.Color(hex);
  model.traverse((o) => { if (!o.isMesh || !o.material) return; const tint = (m) => { if (!m.color || m.side === THREE.BackSide) return m; const n = m.clone(); n.color = m.color.clone().lerp(c, k); return n; };
    o.material = Array.isArray(o.material) ? o.material.map(tint) : tint(o.material); });
}
function namePlate(text, hex) {
  const cv = document.createElement('canvas'); cv.width = 256; cv.height = 48; const x = cv.getContext('2d');
  x.fillStyle = 'rgba(8,14,40,0.72)'; x.fillRect(0, 6, 256, 36); x.fillStyle = hex; x.fillRect(0, 6, 6, 36);
  x.font = 'bold 22px sans-serif'; x.fillStyle = '#fff'; x.textAlign = 'center'; x.textBaseline = 'middle'; x.fillText(text, 131, 25);
  const sp = new THREE.Sprite(new THREE.SpriteMaterial({ map: new THREE.CanvasTexture(cv), depthTest: false, transparent: true }));
  sp.scale.set(2.4, 0.45, 1); sp.position.y = 3.6; sp.renderOrder = 10; return sp;
}

// GLB clips are named like idle.001 / run.001 / slash.001 / cast_a_spell.001: match by prefix.
const CLIP_PREFIX = { idle: ['idle'], move: ['run', 'walk'], attack: ['slash', 'attack', 'cast', 'shoot', 'box'], cast: ['cast', 'slash', 'attack', 'shoot', 'box'] };
const STATE_ALIAS = { run: 'move', moving: 'move' };
function pickClips(animations) {
  const out = {};
  for (const [st, prefixes] of Object.entries(CLIP_PREFIX)) {
    for (const pre of prefixes) {
      const c = animations.find((a) => a.name.toLowerCase().startsWith(pre));
      if (c) { out[st] = c; break; }
    }
  }
  return out;
}
// Zero root-motion X/Z on the hips so in-place clips don't drift (server owns position).
function stripRootMotion(clip, rest, pinY = false) { // pin X/Z to the rest pose (some Tripo clips sit ~2 m off the bind spot, so the hero ran outside the ring)
  for (const t of clip.tracks) {
    if (!/hips\.position$/i.test(t.name)) continue;
    const v = t.values, x0 = rest ? rest.x : v[0], z0 = rest ? rest.z : v[2];
    for (let i = 0; i < v.length; i += 3) { v[i] = x0; v[i + 2] = z0; }
    if (pinY) { const y0 = v[1]; for (let i = 1; i < v.length; i += 3) v[i] = y0; } // first frame = standing height; the hop arc is added in code (actions.js 'hop')
  }
  return clip;
}
// Clips whose hips climb off the ring (Ranger 'flip' rises ~1.5 m and lands high): pin hips Y, hop arc comes from actions.js.
const PIN_Y = { 'kachi-ranger': /^flip/i };

// ---- anime cel look: 3-step toon ramp + soft rim + thin navy inverted-hull outline (materials cached/shared) ----
let toonRamp = null;
const toonCache = new Map(), outlineCache = new Map();
function toonMat(src) {
  if (toonCache.has(src)) return toonCache.get(src);
  if (!toonRamp) {
    toonRamp = new THREE.DataTexture(new Uint8Array([90, 90, 90, 255, 175, 175, 175, 255, 255, 255, 255, 255]), 3, 1);
    toonRamp.minFilter = toonRamp.magFilter = THREE.NearestFilter; toonRamp.needsUpdate = true;
  }
  const m = new THREE.MeshToonMaterial({ map: src.map || null, color: src.color ? src.color.clone() : 0xffffff, gradientMap: toonRamp,
    transparent: src.transparent, alphaTest: src.alphaTest, side: src.side });
  m.onBeforeCompile = (sh) => {   // soft rim light (view-space fresnel)
    sh.fragmentShader = sh.fragmentShader.replace('#include <opaque_fragment>',
      'float kaRim = pow(1.0 - clamp(dot(normalize(vNormal), normalize(vViewPosition)), 0.0, 1.0), 3.0);\n outgoingLight += vec3(0.55, 0.75, 1.0) * kaRim * 0.35;\n#include <opaque_fragment>');
  };
  m.userData.shared = true; toonCache.set(src, m);
  return m;
}
function outlineMat(thick, color = 0x0b1430) {
  const k = thick.toFixed(4) + '|' + color;
  if (outlineCache.has(k)) return outlineCache.get(k);
  const m = new THREE.MeshBasicMaterial({ color, side: THREE.BackSide });
  m.onBeforeCompile = (sh) => { sh.vertexShader = sh.vertexShader.replace('#include <project_vertex>', `transformed += normalize(objectNormal) * ${thick.toFixed(4)};\n#include <project_vertex>`); };
  m.customProgramCacheKey = () => 'ka-outline-' + thick.toFixed(4);
  m.userData.shared = true; outlineCache.set(k, m);
  return m;
}
function applyToonLook(model, thick) {
  const meshes = [];
  model.traverse((o) => { if (o.isMesh && !o.userData.kaOutline) meshes.push(o); });
  for (const o of meshes) {
    o.material = Array.isArray(o.material) ? o.material.map(toonMat) : toonMat(o.material);
    const hull = o.isSkinnedMesh ? new THREE.SkinnedMesh(o.geometry, outlineMat(thick)) : new THREE.Mesh(o.geometry, outlineMat(thick));
    if (o.isSkinnedMesh) hull.bind(o.skeleton, o.bindMatrix);
    hull.userData.kaOutline = true; hull.castShadow = false; hull.frustumCulled = o.frustumCulled;
    o.add(hull);
  }
}

// Hit/release frame of a clip: sample it on an off-screen clone and take the moment the right (or left) hand is
// furthest out in front of the hips (weapon/arm fully extended). Cached per hero+clip. Returns a 0..1 fraction.
const hitFracCache = new Map();
export function clipHitFrac(view, name) {
  const key = view.kind + '|' + name; if (hitFracCache.has(key)) return hitFracCache.get(key);
  const clip = view.actions?.[name]?.getClip(); if (!clip || !view.model) return null;
  const clone = SkeletonUtils.clone(view.model); clone.position.set(0, 0, 0); clone.rotation.set(0, 0, 0);
  const find = (n) => clone.getObjectByName('mixamorig' + n) || clone.getObjectByName('mixamorig:' + n) || clone.getObjectByName('mixamorig_' + n);
  const hips = find('Hips'), hands = [find('RightHand'), find('LeftHand')].filter(Boolean);
  let best = 0.45;
  if (hips && hands.length) {
    const mx = new THREE.AnimationMixer(clone), act = mx.clipAction(clip); act.play();
    const N = 40, a = new THREE.Vector3(), h = new THREE.Vector3(); let top = -Infinity;
    for (let i = 1; i < N; i++) {
      mx.setTime((i / N) * clip.duration); clone.updateMatrixWorld(true); hips.getWorldPosition(h);
      for (const b of hands) { b.getWorldPosition(a); const reach = (a.z - h.z) + 0.25 * Math.hypot(a.x - h.x, a.z - h.z); if (reach > top) { top = reach; best = i / N; } } // model faces +Z
    }
    mx.stopAllAction(); mx.uncacheRoot(clone);
  }
  hitFracCache.set(key, best);
  return best;
}

// Model + mixer + actions for one hero GLB (base or android form). units swap rigs on awaken (useRig).
export function buildRig(gltf, heroId) {
  const model = SkeletonUtils.clone(gltf.scene);
  const box = new THREE.Box3().setFromObject(model);
  const h = box.max.y - box.min.y || 1;
  model.scale.setScalar(2.6 * 1.15 / h);
  // face +Z (server rot = atan2(dx,dz)): some Tripo exports face -Z and looked like running backwards
  { model.updateMatrixWorld(true); const bn = (n) => { let f = null; model.traverse((o) => { if (!f && o.isBone && o.name.replace(/[:_]/g, '').toLowerCase().endsWith(n)) f = o; }); return f; };
    const foot = bn('leftfoot'), toe = bn('lefttoebase');
    if (foot && toe) { const a = foot.getWorldPosition(new THREE.Vector3()), b = toe.getWorldPosition(new THREE.Vector3()); if (b.z - a.z < 0) model.rotation.y = Math.PI; } }
  // centre the model's feet on the unit position (Tripo pivots are off-centre, so the ring sat beside the hero)
  { const b = new THREE.Box3().setFromObject(model), c = b.getCenter(new THREE.Vector3());
    model.position.set(-c.x, -b.min.y, -c.z); }
  model.traverse((o) => { if (o.isMesh) o.castShadow = true; });
  const rig = { gltf, model, mixer: new THREE.AnimationMixer(model), actions: {}, lane: new Map(), weights: new Map(), thick: 0.014 / model.scale.x };
  applyToonLook(model, rig.thick);
  rig.hair = attachHair(model); // hair.js: ponytail spring sway (per-rig uniforms)
  if (!gltf.userData.kaClips) {
    let rest = null; gltf.scene.traverse((o) => { if (!rest && o.isBone && /hips$/i.test(o.name)) rest = o.position.clone(); });
    gltf.animations.forEach((c) => stripRootMotion(c, rest, !!PIN_Y[heroId]?.test(c.name)));
    gltf.userData.kaClips = pickClips(gltf.animations);
  }
  for (const [st, clip] of Object.entries(gltf.userData.kaClips)) rig.actions[st] = rig.mixer.clipAction(clip);
  for (const clip of gltf.animations) { const n = clip.name.toLowerCase().replace(/\.\d+$/, ''); rig.actions[n] ??= rig.mixer.clipAction(clip); } // named preset clips (flip, front_kick_01...) for skill actions
  rig.shell = addShell(model, heroId, model.scale.x); // Android tech shell (android.js), hidden until awaken
  return rig;
}

// Quality.prewarm: one rig per hero with the android shell visible (compiles the skinned shell shader at load time),
// plus the android GLB rigs that exist on the server.
export async function androidPrewarmObjs() {
  const out = [];
  for (const id of HERO_IDS) {
    const lh = await loadHero(id), g = lh?.gltf; if (g) { const r = buildRig(g, lh.rigId); r.shell.meshes.forEach((m) => { m.visible = true; }); out.push(r.model); }
    const url = await androidUrl(id); const ga = url && await loadModel(id + '-android', url); if (ga) { const r = buildRig(ga, id); r.shell.meshes.forEach((m) => { m.visible = true; }); out.push(r.model); }
  }
  return out;
}

export const REL_COLOR = { self: 0x3fe6ff, ally: 0x2ec4b6, enemy: 0xe0283c };
class UnitView {
  constructor(scene, u) {
    this.id = u.id;
    this.root = new THREE.Group();
    scene.add(this.root);
    const color = TEAM_COLOR[u.team] ?? 0x888888;
    this.placeholder = new THREE.Mesh(
      new THREE.CapsuleGeometry(0.7, 1.4, 4, 12),
      new THREE.MeshStandardMaterial({ color, roughness: 0.5 })
    );
    this.placeholder.position.y = 1.4;
    this.placeholder.castShadow = true;
    const nose = new THREE.Mesh(new THREE.ConeGeometry(0.3, 0.6, 8), new THREE.MeshStandardMaterial({ color: 0xffffff }));
    nose.rotation.x = Math.PI / 2;
    nose.position.set(0, 0.3, 0.8);
    this.placeholder.add(nose);
    this.root.add(this.placeholder);
    const ring = astraDecal('ring-select', 2.4, color); // Astra circuit-socket ring (render/astrafx.js)
    ring.position.y = 0.05;
    this.root.add(ring); this.ring = ring;
    this.mixer = null;
    this.actions = {};
    this.current = null;
    this.kind = u.heroId;
    if (CREEPS[u.heroId]) { this.root.remove(this.placeholder); ring.visible = false; this.creep = new CreepVisual(u.heroId); this.placeholder = this.creep.obj; this.root.add(this.placeholder); return; }
    loadHero(u.heroId).then((lh) => {
      if (!lh || this.disposed) return;
      const gltf = lh.gltf, rig = buildRig(gltf, lh.rigId);
      if (lh.proxy) { const H = HEROES[u.heroId]; tintModel(rig.model, H?.color || '#ffffff'); this.root.add(this.plate = namePlate(H?.name?.replace('Kachi ', '') || u.heroId, H?.color || '#fff')); }
      this.root.remove(this.placeholder);
      // root (position, smoothed facing) -> lean (accel/stop/stance tilt) -> body (skill/chain motion layer) -> model (centred)
      this.lean = new THREE.Group(); this.body = new THREE.Group();
      this.root.add(this.lean); this.lean.add(this.body);
      this.runRef = HEROES[u.heroId]?.stats?.speed || 7.3; // run clip authored for base move speed: timeScale = real speed / base
      this.baseRig = rig; this.useRig(rig);
    }).catch((e) => console.error('hero model setup failed', u.heroId, e));
  }
  // ---- animation state machine: weights blended by hand (no snaps / T-poses), loops keep their phase ----
  setTarget(a, fade) {
    if (!a) return;
    if (this.target !== a) { this.target = a; this.fade = fade; }
    if (!this.weights.has(a)) { this.weights.set(a, 0); a.setEffectiveWeight(0); a.play(); }
  }
  // One-shot clip (basic-attack swing or skill clip): crossfades in over `fade` s, holds its last frame, blends out on release.
  oneShot(key, { time = 0, timeScale = 1, until = 0.4, kind = 'skill', fade = 0.15, hitAt = 0 } = {}) {
    let a = this.actions[key]; if (!a) return false;
    if (this.target === a || this.weights.get(a) > 0.01) { // same clip still blending: use its second lane so the new swing crossfades too
      let b = this.lane.get(key);
      if (!b) { const c = a.getClip(); b = this.mixer.clipAction(new THREE.AnimationClip(c.name + '#b', c.duration, c.tracks)); this.lane.set(key, b); }
      if (this.target === b || this.weights.get(b) > 0.01) { /* both lanes busy: restart a */ } else a = b;
    }
    a.setLoop(THREE.LoopOnce, 1); a.clampWhenFinished = true;
    a.reset(); a.time = time; a.timeScale = timeScale; a.setEffectiveWeight(this.weights.get(a) || 0); a.play();
    if (!this.weights.has(a)) this.weights.set(a, 0);
    this.target = a; this.fade = fade; this.forceState = key; this.forceAct = a; this.forceKind = kind;
    this.forceUntil = this.clock + until; this.hitAt = this.clock + hitAt; this.lastSwingT = this.clock;
    return true;
  }
  release(fade = 0.15) { this.forceState = null; this.forceAct = null; this.forceKind = null; this.fade = fade; }
  blend(dt) {
    let sum = 0;
    for (const [a, w] of this.weights) {
      const goal = a === this.target ? 1 : 0, nw = goal > w ? Math.min(1, w + dt / Math.max(0.01, this.fade)) : Math.max(0, w - dt / Math.max(0.01, this.fade));
      this.weights.set(a, nw); sum += nw;
    }
    for (const [a, w] of this.weights) {
      const k = sum > 0 ? w / sum : (a === this.target ? 1 : 0);
      a.setEffectiveWeight(k);
      if (k <= 0 && a !== this.target && a.loop === THREE.LoopOnce) { a.stop(); this.weights.delete(a); } // finished one-shots leave; loops stay (phase preserved)
    }
  }
  // Colours relative to the local player: self bright cyan, allies teal, enemies crimson (ring + toon outline).
  setRel(rel) {
    this.rel = rel;
    if (this.creep || this.relSet === rel) return;
    this.ring.material.color.setHex(REL_COLOR[rel] ?? 0x888888);
    if (!this.model) return;
    this.relSet = rel;
    const om = outlineMat(this.thick, rel === 'enemy' ? 0xb0102a : 0x0b1430);
    this.model.traverse((o) => { if (o.userData.kaOutline) o.material = o.parent?.material?.userData?.kaHairOf ? this.rig.hair.outlineFor(om) : om; });
  }
  update(u, dt) {
    this.clock = (this.clock || 0) + dt;
    this.root.position.set(u.x, 0, u.z);
    const dead = u.hp <= 0 || u.state === 'dead';
    // measured speed (server keeps state 'attack' while chasing, so use real position change)
    const px = this.px ?? u.x, pz = this.pz ?? u.z, raw = Math.hypot(u.x - px, u.z - pz) / Math.max(dt, 1e-3);
    this.px = u.x; this.pz = u.z;
    const jump = raw > 60; // blink / respawn / teleport: no speed spike
    const prev = this.spd || 0; this.spd = jump ? prev : prev + (raw - prev) * Math.min(1, dt * 12);
    // facing: shortest-arc damp toward the server angle (~0.12 s), snap on blink
    const tr = u.rot ?? 0; let r = this.rot ?? tr, d = tr - r;
    while (d > Math.PI) d -= Math.PI * 2; while (d < -Math.PI) d += Math.PI * 2;
    r = jump || this.rot == null ? tr : r + d * (1 - Math.exp(-dt * 24)); this.rot = r; this.root.rotation.y = r;
    this.lvl = globalThis.__kaLvl || u.lvl || 1; this.dead = dead; // __kaLvl: ?kadebug&kalvl=N capture override // vfx/grand.js: level-scaled attack + aura visuals
    if (this.creep) { this.creep.update(u, dt, dead); return; } // creep anim: walk/attack/flinch/death in creeps.js
    this.placeholder.visible = !dead;
    const frozen = !!u.sts?.includes('frozen'); // Ctrl+Z Freeze: the pose holds mid-frame
    if (this.mixer && !frozen) this.animate(u, dt, dead, prev);
    this.updateAwaken(u, dt);
    this.updateForm(u);
    if (this.plate) this.plate.visible = !dead;
    if (this.mixer) lifeTick(this, u, dt, dead, frozen);
    if (this.mixer) updateHair(this, dt, frozen);
  }
  animate(u, dt, dead, prevSpd) {
    const A = this.actions, moving = this.spd > 1.2 && !this.dash;
    if (this.forceState && this.clock > this.forceUntil) this.release(0.15);
    // backswing cancel: unit starts moving after the hit frame -> blend straight into run
    if (this.forceKind === 'swing' && moving && this.clock > this.hitAt) this.release(0.15);
    if (u.state === 'attack' || u.state === 'cast') this.combatT = this.clock;
    const combat = !dead && this.clock - (this.combatT ?? -9) < 2.5;
    let fade = 0.2;
    if (dead) this.setTarget(A.dead || A.idle, 0.2);
    else if (this.forceAct) { /* one-shot owns the body */ }
    else if (moving && A.move) { fade = this.target && this.target.loop === THREE.LoopOnce ? 0.15 : 0.2; this.setTarget(A.move, fade); }
    else this.setTarget(A.idle, this.target && this.target.loop === THREE.LoopOnce ? 0.15 : 0.2);
    if (A.move) A.move.timeScale = Math.min(2, Math.max(0.55, this.spd / this.runRef)); // feet match ground speed
    if (A.idle) A.idle.timeScale = combat ? 1.5 : 1; // combat-ready bounce
    this.blend(dt);
    this.mixer.update(dt);
    { // melee swings read upright: counter the clips' forward hunch on the spine (weight eases in/out with the swing)
      const melee = (HEROES[this.kind]?.stats?.attackRange || 9) < 4, on = melee && this.forceKind === 'swing' && this.clock < this.forceUntil;
      this.upW = (this.upW || 0) + ((on ? 1 : 0) - (this.upW || 0)) * Math.min(1, dt * 14);
      if (this.upW > 0.01) { this.spineB ??= ['Spine', 'Spine1', 'Spine2'].map((n) => this.model.getObjectByName('mixamorig' + n) || this.model.getObjectByName('mixamorig:' + n)).filter(Boolean);
        for (const b of this.spineB) b.rotation.x -= 0.14 * this.upW; }
    }
    // lean layer: accel/brake tilt, run lean, combat stance crouch, dash lean (actions.js sets this.dash)
    const acc = (this.spd - prevSpd) / Math.max(dt, 1e-3);
    this.accL = (this.accL || 0) + (Math.max(-60, Math.min(60, acc)) - (this.accL || 0)) * Math.min(1, dt * 10);
    const stance = combat && !moving && !this.forceAct ? 1 : 0;
    this.stK = (this.stK || 0) + (stance - (this.stK || 0)) * Math.min(1, dt * 8);
    let lx = Math.max(-0.2, Math.min(0.2, this.accL * 0.004)) + Math.min(1, this.spd / this.runRef) * 0.07 + this.stK * 0.03, ly = 0; // upright combat stance (owner: crouch looked awkward)
    if (this.dash) lx += this.dash.lean;
    this.lean.rotation.x += (lx - this.lean.rotation.x) * Math.min(1, dt * 14);
    this.lean.position.y += (ly - this.lean.position.y) * Math.min(1, dt * 14);
  }
  // Swap the visible rig (base <-> android). Keeps the facing/lean groups; the state machine restarts on the new mixer.
  useRig(rig) {
    if (this.model === rig.model) return;
    if (this.model) this.body.remove(this.model);
    this.body.add(rig.model);
    Object.assign(this, { model: rig.model, placeholder: rig.model, mixer: rig.mixer, actions: rig.actions, lane: rig.lane, weights: rig.weights, thick: rig.thick, rig });
    this.relSet = null; this.vfxBones = null; this.spineB = null; this.current = null; this.target = null; this.forceState = null; this.forceAct = null; this.forceKind = null;
    for (const a of rig.weights.keys()) a.stop(); rig.weights.clear();
    if (this.rel) this.setRel(this.rel);
  }
  // Android Kachi form (android.js): shell sweep + 1.3x scale + rig swap to kachi-<hero>-android.glb when it exists.
  updateAwaken(u, dt) {
    if (!this.baseRig) return;
    const on = !this.dead && !!u.awakened;
    if (on && this.andRig === undefined) { this.andRig = null; androidUrl(this.kind).then((url) => url && loadModel(this.kind + '-android', url)).then((g) => { if (g && !this.disposed) this.andRig = buildRig(g, this.kind); }).catch(() => {}); }
    updateAndroid(this, u, dt, {
      swap: (toAndroid) => { if (toAndroid && this.andRig) this.useRig(this.andRig); else if (!toAndroid) this.useRig(this.baseRig); },
      shell: () => this.rig?.shell,
    });
  }
  // Kitsune fox form (forms.js): swap to kachi-kitsune-fox.glb when present, else a smaller orange-tinted body.
  updateForm(u) {
    const F = HEROES[this.kind]?.forms; if (!F || !this.baseRig || u.awakened) return;
    const alt = u.form === 'alt';
    if (alt && this.foxRig === undefined) { this.foxRig = null; loadModel(this.kind + '-fox', assetUrl('models/' + (F.alt.model || this.kind + '-fox.glb'))).then((g) => { if (g && !this.disposed) this.foxRig = buildRig(g, this.kind); }); }
    if (alt && this.foxRig && this.model !== this.foxRig.model) this.useRig(this.foxRig);
    else if (!alt && this.foxRig && this.model === this.foxRig.model) this.useRig(this.baseRig);
    if (this.body) { const sc = alt && !this.foxRig ? 0.82 : 1; this.body.scale.setScalar(sc); }
  }
  dispose(scene) { this.disposed = true; this.creep?.dispose(); scene.remove(this.root); disposeTree(this.root); } // frees per-unit GPU data (dispose.js)
}

export class Units {
  static showLeash = (() => { try { return localStorage.getItem('ka-leash') !== '0'; } catch { return true; } })();
  constructor(scene) { this.scene = scene; this.views = new Map(); HERO_IDS.forEach((id) => loadHero(id)); } // start hero GLBs before the ~20 creep GLBs queue up
  sync(units, dt) {
    const seen = new Set(), me = units.find((x) => x.owner === this.myId);
    for (const u of units) {
      seen.add(u.id);
      let v = this.views.get(u.id);
      if (v && v.kind !== u.heroId) { v.dispose(this.scene); v = null; } // evolving boss changed kind
      if (!v) { v = new UnitView(this.scene, u); this.views.set(u.id, v); }
      if (me) v.setRel(u.id === me.id ? 'self' : u.team === me.team ? 'ally' : 'enemy');
      v.update(u, dt);
    }
    for (const [id, v] of this.views) if (!seen.has(id)) { v.dispose(this.scene); this.views.delete(id); }
    this.syncLeash(units, dt);
  }
  // Faint leash circle around an aggroed camp (server snapshot cp/cx/cz/lr). Toggle: L key.
  syncLeash(units, dt) {
    this.gRings ??= new Map(); // guardian attack range: shows while it is targeting someone
    for (const u of units) if (u.heroId === 'guardian') {
      let r = this.gRings.get(u.id);
      if (!r) { r = astraDecal('ring-leash', 26.4, u.team === 'A' ? 0xff3d45 : 0x3f7bff, 0); r.position.set(u.x, 0.08, u.z); this.scene.add(r); this.gRings.set(u.id, r); }
      const want = u.hp > 0 && u.state === 'attack' ? 0.45 : 0;
      r.material.opacity += (want - r.material.opacity) * Math.min(1, dt * 5);
    }
    this.leash ??= new Map();
    const on = Units.showLeash, live = new Set();
    if (on) for (const u of units) if (u.cp && u.hp > 0 && !live.has(u.cp)) {
      live.add(u.cp);
      let r = this.leash.get(u.cp);
      if (!r) {
        r = astraDecal('ring-leash', u.lr * 2.04, 0xff3d45, 0);
        r.position.set(u.cx, 0.07, u.cz); this.scene.add(r); this.leash.set(u.cp, r);
      }
      r.userData.ret = u.ret;
    }
    for (const [id, r] of this.leash) {
      const want = live.has(id) ? (r.userData.ret ? 0.12 : 0.35) : 0;
      r.material.opacity += (want - r.material.opacity) * Math.min(1, dt * 4);
      if (!live.has(id) && r.material.opacity < 0.01) { this.scene.remove(r); r.geometry.dispose(); this.leash.delete(id); }
    }
  }
  clear() { for (const v of this.views.values()) v.dispose(this.scene); this.views.clear(); this.clearRings(); }
  clearRings() { for (const m of [this.gRings, this.leash]) { for (const r of m?.values() || []) { this.scene.remove(r); disposeTree(r); } m?.clear(); } } // guardian + leash rings between matches
}
