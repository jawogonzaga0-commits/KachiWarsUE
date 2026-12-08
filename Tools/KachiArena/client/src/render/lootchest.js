// Ground-drop loot chest: a mini PC-case chest (dark metal frame, smoked acrylic panels, circuit trim, fan grille) with a
// rarity glow and a floating item gem. Concept: D:\kachi-tmp\chestart (Astra). Built from shared meshes until Tripo part GLBs
// land at /models/props/loot-chest-<part>[-rare|-legendary].glb (each part swapped in when present). No yellow/gold anywhere.
import * as THREE from 'three';
import { glbReady } from './parts.js';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { assetUrl } from '../asset-url.js';

export const TIERS = { common: 0xdfe6ee, rare: 0x3fd6ff, legendary: 0xff2346 };
const TRIM2 = { common: 0x8a96a8, rare: 0x2f5bd6, legendary: 0xb06bff };
export const chestTier = (it) => (it.legend || it.rarity === 'legendary' ? 'legendary' : it.rarity ? 'rare' : 'common');

let G = null; const M = {}, glb = {};
function geo() {
  return (G ??= {
    base: new THREE.BoxGeometry(0.9, 0.5, 0.6), panel: new THREE.BoxGeometry(0.72, 0.34, 0.02), edge: new THREE.BoxGeometry(0.94, 0.05, 0.64),
    lid: new THREE.BoxGeometry(0.94, 0.16, 0.64).translate(0, 0.08, 0.32), trace: new THREE.BoxGeometry(0.6, 0.02, 0.02),
    fan: new THREE.RingGeometry(0.06, 0.11, 16), gem: new THREE.OctahedronGeometry(0.2), glow: new THREE.RingGeometry(0.55, 0.85, 40).rotateX(-Math.PI / 2),
    burst: new THREE.CylinderGeometry(0.3, 0.45, 1.6, 16, 1, true).translate(0, 0.8, 0), shadow: new THREE.CircleGeometry(0.7, 24).rotateX(-Math.PI / 2),
  });
}
function mats(tier) {
  if (M[tier]) return M[tier];
  const c = TIERS[tier], add = { transparent: true, blending: THREE.AdditiveBlending, depthWrite: false };
  M.metal ??= new THREE.MeshStandardMaterial({ color: 0x8d96a6, metalness: 0.3, roughness: 0.5 });
  M.acrylic ??= new THREE.MeshStandardMaterial({ color: 0x0c1424, metalness: 0.2, roughness: 0.1, transparent: true, opacity: 0.75 });
  M.shadow ??= new THREE.MeshBasicMaterial({ color: 0x000000, transparent: true, opacity: 0.35, depthWrite: false });
  return (M[tier] = {
    trim: new THREE.MeshBasicMaterial({ color: c }), trim2: new THREE.MeshBasicMaterial({ color: TRIM2[tier] }),
    glow: new THREE.MeshBasicMaterial({ color: c, opacity: 0.45, ...add }), burst: new THREE.MeshBasicMaterial({ color: c, opacity: 0.32, side: THREE.DoubleSide, ...add }),
  });
}
const loader = new GLTFLoader(), PARTS = ['base', 'lid', 'trim', 'core', 'holder'];
const ld = (f) => glbReady(f).then((ok) => ok && new Promise((res) => loader.load(assetUrl(`models/props/${f}.glb`), (g) => res(g.scene), undefined, () => res(null)))); // only files listed in models/props/ready.json
// Tripo parts: loot-chest-<part>.glb, with optional rarity overrides loot-chest-<part>-<tier>.glb. Missing parts keep the
// code-built temporary fallback for that slot; base/lid/trim go in the body, lid on the hinge, core + holder hover.
export function loadChestModels() {
  for (const t of Object.keys(TIERS)) glb[t] ??= Promise.all(PARTS.map(async (p) => [p, (t !== 'common' && (await ld(`loot-chest-${p}-${t}`))) || (await ld(`loot-chest-${p}`))]))
    .then((r) => (glb[t] = Object.fromEntries(r.filter((e) => e[1]))));
}
const part = (tier, p) => { const m = glb[tier]; return m && m[p] instanceof THREE.Object3D ? m[p].clone() : null; };

export function makeChest(tier) {
  const g = geo(), m = mats(tier), root = new THREE.Group(), body = new THREE.Group(); root.add(body);
  const base = new THREE.Mesh(g.base, M.metal); base.position.y = 0.25;
  const front = new THREE.Mesh(g.panel, M.acrylic); front.position.set(0, 0.25, 0.305);
  const back = front.clone(); back.position.z = -0.305;
  const sideL = new THREE.Mesh(g.panel, M.acrylic); sideL.scale.x = 0.75; sideL.rotation.y = Math.PI / 2; sideL.position.set(-0.455, 0.25, 0); const sideR = sideL.clone(); sideR.position.x = 0.455;
  const edge = new THREE.Mesh(g.edge, m.trim2); edge.position.y = 0.03;
  const t1 = new THREE.Mesh(g.trace, m.trim); t1.position.set(0, 0.12, 0.32); const t2 = t1.clone(); t2.position.y = 0.38; t2.scale.x = 0.5;
  const fan = new THREE.Mesh(g.fan, m.trim); fan.position.set(0.28, 0.25, 0.318);
  body.add(base, front, back, sideL, sideR, edge, t1, t2, fan);
  const lid = new THREE.Group(); lid.position.set(0, 0.5, -0.32); // hinge at the back edge
  const lidM = new THREE.Mesh(g.lid, M.metal), lidT = new THREE.Mesh(g.trace, m.trim); lidT.position.set(0, 0.165, 0.32); lidT.scale.x = 1.3;
  const strap = new THREE.Mesh(g.edge, M.metal); strap.scale.set(0.2, 3.6, 1.04); strap.position.set(0, 0.08, 0.32);
  const latch = new THREE.Mesh(g.trace, m.trim); latch.scale.set(0.2, 6, 2); latch.position.set(0, -0.02, 0.66);
  lid.add(lidM, lidT, strap, latch); body.add(lid);
  const pb = part(tier, 'base'), pl = part(tier, 'lid'), pt = part(tier, 'trim');
  if (pb) { body.children.filter((c) => c !== lid).forEach((c) => (c.visible = false)); body.add(pb); }
  if (pt) {
    [edge, t1, t2, fan].forEach((c) => (c.visible = false)); body.add(pt);
    if (tier !== 'common') { const d = new THREE.Box3().setFromObject(pt).getSize(new THREE.Vector3()).z; if (d > 0.01) { pt.scale.z *= 0.84 / d; pt.scale.x *= 1.03; } } // stretch the tier trim to the 0.8 m base depth so it shows on the closed chest's front/back faces
  }
  if (pl) { lidM.visible = lidT.visible = strap.visible = latch.visible = false; lid.position.z = -0.475; lid.add(pl); } // lid GLB pivoted (pivot.mjs) at its back edge, extends +Z, latch faces the camera
  const glow = new THREE.Mesh(g.glow, m.glow); glow.position.y = 0.03;
  const shadow = new THREE.Mesh(g.shadow, M.shadow); shadow.position.y = 0.02;
  const gem = new THREE.Group(); gem.position.y = 1.1; const pc = part(tier, 'core'), ph = part(tier, 'holder');
  if (pc) { pc.scale.setScalar(0.55); pc.position.y = -0.12; } gem.add(pc || new THREE.Mesh(g.gem, m.trim));
  const halo = new THREE.Group(); halo.position.y = 1.04; if (ph) { ph.scale.setScalar(0.62); halo.add(ph); } // holder ring floats on its own under the core
  const burst = new THREE.Mesh(g.burst, m.burst); burst.visible = false; burst.position.y = 0.45;
  root.add(glow, shadow, gem, halo, burst);
  root.scale.setScalar(tier === 'legendary' ? 1.6 : tier === 'rare' ? 1.45 : 1.3);
  return { g: root, body, lid, glow, shadow, gem, halo, burst, open: -1, ph: Math.random() * 6 };
}

// idle bob/shimmer; once o.open >= 0 the lid pops, light bursts, the gem flies to `to` (world pos) then the chest shrinks away.
// returns false when the pickup animation is finished.
export function animChest(o, t, dt, to) {
  if (o.open < 0) {
    o.body.position.y = Math.sin(t * 2.2 + o.ph) * 0.04; o.body.rotation.y = Math.sin(t * 0.7 + o.ph) * 0.15;
    o.gem.position.y = 1.1 + Math.sin(t * 3 + o.ph) * 0.12; o.gem.rotation.y += dt * 2;
    o.halo.position.y = 1.04 + Math.sin(t * 2.2 + o.ph + 1.2) * 0.06; o.halo.rotation.y -= dt * 0.9; o.halo.rotation.z = Math.sin(t * 1.4 + o.ph) * 0.08;
    const k = 1 + Math.sin(t * 3 + o.ph) * 0.08; o.glow.scale.set(k, 1, k); o.lid.rotation.x = -Math.max(0, Math.sin(t * 1.3 + o.ph) - 0.93) * 2; // tiny shimmer peek
    return true;
  }
  const p = (o.open += dt);
  o.lid.rotation.x = -1.9 * Math.min(1, p / 0.18);
  o.burst.visible = p < 0.7; o.burst.scale.set(0.8 + p, Math.min(1, p * 6) * (1.4 - p), 0.8 + p);
  const f = Math.min(1, p / 0.55);
  if (to) { const lx = (to.x - o.g.position.x) / o.g.scale.x, lz = (to.z - o.g.position.z) / o.g.scale.x; o.gem.position.set(lx * f * f, 1.1 + Math.sin(f * Math.PI) * 1.2 + f * 0.3, lz * f * f); }
  else o.gem.position.y = 1.1 + f * 2;
  o.gem.scale.setScalar(1 - f * 0.6); o.gem.visible = f < 1; o.halo.scale.setScalar(Math.max(0.01, 1 - f)); o.halo.rotation.y -= dt * 8;
  if (p > 0.6) o.g.scale.multiplyScalar(Math.max(0, 1 - dt * 6));
  return p < 1.0;
}

// loading-time warm-up: one chest per tier, lid open + burst visible so every material compiles before the first drop.
export function chestWarmObjs() { loadChestModels(); return Object.keys(TIERS).map((t) => { const o = makeChest(t); o.burst.visible = true; o.lid.rotation.x = -1.9; return o.g; }); }
