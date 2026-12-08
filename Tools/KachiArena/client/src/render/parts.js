// Generic part assembler (docs/ASSET-AUDIT.md, docs/TRIPO-QUEUE.md). Every visible asset is Astra-designed and Tripo-modelled
// PART BY PART; this file puts the parts back together and animates them separately (float / spin / bob / sway / blink).
// Spec per asset: /models/props/parts/<asset>.json  { asset, parts: [{ name, glb, offset:[x,y,z], height, motion }] }
//   motion: { spin: rad/s (Y), spinZ: rad/s (Z, front-facing fans), bob: [amp m, Hz], sway: [rad, Hz], blink: Hz }
// Each part loads its GLB only when its spec says "ready": true (set by the Tripo agent when the file lands: no 404 probes); otherwise the caller's fallback (code primitives) is used for that part.
// GLB materials are shared/cached by name+colour across every instance, and warmUp() returns them for Quality.prewarm.
import * as THREE from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { assetUrl } from '../asset-url.js';

const specs = new Map(), glbs = new Map(), mats = new Map();
const loader = new GLTFLoader();

export function loadSpec(asset) {
  if (!specs.has(asset)) specs.set(asset, fetch(assetUrl(`models/props/parts/${asset}.json`)).then((r) => (r.ok ? r.json() : null)).catch(() => null));
  return specs.get(asset);
}
function shareMat(m) { // one material per (name, colour, map) across all parts and instances
  const key = `${m.name}|${m.color?.getHexString?.()}|${m.map?.uuid || ''}|${m.emissive?.getHexString?.() || ''}`;
  if (!mats.has(key)) mats.set(key, m);
  return mats.get(key);
}
function loadPart(url, height, center = false, rot = null) { // rot: [x,y,z] radians, re-orients a part Tripo modelled facing the wrong way (e.g. a front-facing rotor that spins flat)
  const key = url + (center ? '#c' : '') + (rot ? '#r' + rot.join(',') : '');
  if (!glbs.has(key)) glbs.set(key, Promise.resolve(true).then(() => (new Promise((res) => loader.load(assetUrl(url), (g) => {
    const s = g.scene; if (rot) { s.rotation.set(rot[0], rot[1], rot[2]); s.updateMatrixWorld(true); }
    const b = new THREE.Box3().setFromObject(s), k = height / ((b.max.y - b.min.y) || 1);
    s.scale.setScalar(k); s.position.set(-(b.min.x + b.max.x) / 2 * k, (center ? -(b.min.y + b.max.y) / 2 : -b.min.y) * k, -(b.min.z + b.max.z) / 2 * k); // bottom-centre pivot (centre for spinZ / bobbing parts)
    s.traverse((o) => { if (o.isMesh) { o.material = Array.isArray(o.material) ? o.material.map(shareMat) : shareMat(o.material); o.castShadow = true; o.geometry.userData.shared = true; for (const m of [].concat(o.material)) m.userData.shared = true; } }); // cached + cloned across instances: disposeTree must skip
    const w = new THREE.Group(); w.add(s); res(w);
  }, undefined, () => res(null))))));
  return glbs.get(key);
}

const tinted = new Map();
function tintTree(o, tint) {
  const hex = new THREE.Color(tint).getHex();
  o.traverse((m) => { if (!m.isMesh || Array.isArray(m.material)) return; const k = m.material.uuid + hex;
    if (!tinted.has(k)) { const c = m.material.clone(); c.color?.setHex(hex); tinted.set(k, c); } m.material = tinted.get(k); });
}
const isCenter = (p) => p.pivot === 'center' || !!(p.motion?.spinZ || p.motion?.bob);

// Build an assembled asset. fallback: { <partName>: () => Object3D } used until/unless that part's GLB exists.
// Returns a Group with .parts { name: Group } and .tick(dt) for the motion. Synchronous: fallbacks show at once, GLBs swap in.
export function assemble(asset, fallback = {}, { tint } = {}) { // tint: per-instance colour for GLB parts (materials cloned once per tint)
  const root = new THREE.Group(); root.name = asset; root.parts = {}; let t = Math.random() * 10;
  const anim = [];
  loadSpec(asset).then((spec) => {
    const list = spec?.parts || Object.keys(fallback).map((name) => ({ name, offset: [0, 0, 0], motion: {} }));
    for (const p of list) {
      const holder = new THREE.Group(); holder.name = p.name; holder.position.fromArray(p.offset || [0, 0, 0]);
      holder.userData.base = holder.position.y; root.add(holder); root.parts[p.name] = holder;
      const fb = fallback[p.name]?.(); if (fb) holder.add(fb);
      if (p.glb && p.ready) loadPart(p.glb, p.height || 1, isCenter(p), p.rot).then((src) => { if (src) { if (fb) holder.remove(fb); const c = src.clone(true); if (tint) tintTree(c, tint); holder.add(c); } });
      if (p.motion && Object.keys(p.motion).length) anim.push([holder, p.motion]);
    }
    root.dispatchEvent?.({ type: 'assembled' });
  });
  root.tick = (dt) => {
    t += dt;
    for (const [h, m] of anim) {
      if (m.spin) h.rotation.y += m.spin * dt;
      if (m.spinZ) h.rotation.z += m.spinZ * dt;
      if (m.bob) h.position.y = h.userData.base + Math.sin(t * Math.PI * 2 * m.bob[1]) * m.bob[0];
      if (m.sway) h.rotation.z = Math.sin(t * Math.PI * 2 * m.sway[1]) * m.sway[0];
      if (m.blink) h.visible = Math.sin(t * Math.PI * 2 * m.blink) > -0.6;
    }
  };
  return root;
}

// Loading-time warm-up: fetch specs + part GLBs for the given assets, return one assembled instance each (for
// Quality.prewarm to compile, colour + shadow passes) so the first real spawn never hitches.
export async function warmUp(assets) {
  const out = [];
  for (const a of assets) {
    const spec = await loadSpec(a);
    await Promise.all((spec?.parts || []).map((p) => (p.glb && p.ready ? loadPart(p.glb, p.height || 1, isCenter(p), p.rot) : null)));
    out.push(assemble(a));
  }
  return out;
}
export const sharedMaterials = () => [...mats.values()];

// '<asset>-<part>' -> true when that part's GLB is marked ready in its spec (legends.js propInto uses this: no 404 probes).
export function partReady(name) {
  const i = name.lastIndexOf('-'), asset = name.slice(0, i), part = name.slice(i + 1);
  return loadSpec(asset).then((spec) => !!spec?.parts?.find((p) => p.name === part && p.ready));
}

// Plain prop GLBs without a parts spec (loot chest, camp env props): requested only when listed in /models/props/ready.json
// (file names without .glb). The Tripo agent appends a name when the file lands. No 404 probes.
let readyList = null;
export function glbReady(name) {
  readyList ??= fetch(assetUrl('models/props/ready.json')).then((r) => (r.ok ? r.json() : [])).catch(() => []).then((l) => new Set(l));
  return readyList.then((set) => set.has(name));
}
