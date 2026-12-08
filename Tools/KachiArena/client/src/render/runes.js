// Runes in the world (docs/SPEC-ATTRIBUTES-SHOPS.md 3f6): floating glowing crystal per live rune ("?" mystery for power runes,
// bounty crystal), spinning + bobbing + point light; countdown rings at every possible spot of a kind in the last 10 s.
// Tripo models load from /models/runes/<type>.glb when present; the procedural crystal is the fallback.
import * as THREE from 'three';
import { blobShadow } from './legends.js';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { assemble } from './parts.js';
import { astraTex, astraDecal } from './astrafx.js';
import { RUNE_SPOTS, RUNE_WARN_S } from '@kachi/shared/src/runes.js';
import { assetUrl } from '../asset-url.js';

export const RUNE_LOOK = { mystery: { color: 0xb38cff, glyph: '?' }, bounty: { color: 0x3fffb0, glyph: '$' } }; // no yellow/gold
const glb = {};
// Only types listed in /models/runes/ready.json are requested (no 404 probes); the Tripo agent appends a type when its GLB lands.
let ready = null;
const readyP = fetch(assetUrl('models/runes/ready.json')).then((r) => (r.ok ? r.json() : [])).catch(() => []).then((l) => { ready = new Set(l); });
function loadGlb(type) {
  if (type in glb) return glb[type];
  if (!ready) { readyP.then(() => loadGlb(type)); return null; }
  glb[type] = null;
  if (ready.has(type)) new GLTFLoader().load(assetUrl(`models/runes/${type}.glb`), (g) => { glb[type] = g.scene; }, undefined, () => {});
  return null;
}
function glyphSprite(ch, color) { // Astra circuit glyphs (fx/astra/rune-glyph-*.webp), tinted with the rune colour
  const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: astraTex(ch === '$' ? 'rune-glyph-bounty' : 'rune-glyph-mystery'), color, transparent: true, depthWrite: false }));
  s.scale.set(1.1, 1.1, 1); return s;
}
function ringMesh(color) { // Astra RAM-chip countdown ring
  const m = astraDecal('rune-countdown', 2.8, color, 0.5); m.material.blending = THREE.AdditiveBlending; m.position.y = 0.06; return m;
}

function makeRune(type) {
  const look = RUNE_LOOK[type] || RUNE_LOOK.mystery, root = new THREE.Group(), spin = new THREE.Group();
  root.add(spin);
  const model = glb[type] ?? loadGlb(type); let asm = null;
  if (model) { const m = model.clone(); m.scale.setScalar(0.8); spin.add(m); }
  else { // Astra -> Tripo part set (render/parts.js, models/props/parts/rune-crystal.json): base + floating core + counter-spinning cage
    asm = assemble('rune-crystal', {
      core: () => { const c = new THREE.Mesh(new THREE.OctahedronGeometry(0.55, 0), new THREE.MeshStandardMaterial({ color: look.color, emissive: look.color, emissiveIntensity: 1.6, metalness: 0.3, roughness: 0.2, transparent: true, opacity: 0.9 })); c.scale.y = 1.5; return c; },
      cage: () => { const c = new THREE.Mesh(new THREE.OctahedronGeometry(0.75, 0), new THREE.MeshBasicMaterial({ color: look.color, wireframe: true, transparent: true, opacity: 0.45 })); c.scale.y = 1.5; return c; },
    });
    root.add(asm);
  }
  const g = glyphSprite(look.glyph, look.color); g.position.y = 2.2; root.add(g);
  const ring = ringMesh(look.color); root.add(ring);
  const shadow = blobShadow(0.7, 0.45); root.add(shadow); // soft ground shadow under the floating crystal
  const light = new THREE.PointLight(look.color, 6, 7, 2); light.position.y = 1.2; root.add(light);
  return { root, spin, asm, ring, shadow, glyph: g, t: Math.random() * 6 };
}

export class RuneWorld {
  constructor(scene) { this.scene = scene; this.live = new Map(); this.warn = new Map(); }
  update(dt, runes) {
    const seen = new Set();
    for (const r of runes?.active || []) {
      seen.add(r.rid);
      let v = this.live.get(r.rid);
      if (!v) { v = makeRune(r.type); v.root.position.set(r.x, 0, r.z); v.born = 0; this.scene.add(v.root); this.live.set(r.rid, v); }
      v.t += dt; v.born = Math.min(1, v.born + dt * 2);
      v.spin.position.y = 1.3 + Math.sin(v.t * 4.5) * 0.28; v.shadow.scale.setScalar(1.1 - 0.15 * Math.sin(v.t * 4.5)); // bob 0.28 m @ 0.7 Hz v.spin.rotation.y += dt * 1.6;
      v.asm?.tick(dt); v.root.scale.setScalar(0.2 + 0.8 * v.born); v.ring.material.opacity = 0.35 + 0.2 * Math.sin(v.t * 4);
    }
    for (const [id, v] of this.live) if (!seen.has(id)) { this.scene.remove(v.root); this.live.delete(id); }
    // last-10-s countdown rings at every possible spot (exact spot revealed only at the drop)
    const wseen = new Set();
    for (const [kind, left] of Object.entries(runes?.next || {})) {
      if (!(left > 0 && left <= RUNE_WARN_S)) continue;
      const col = kind === 'bounty' ? RUNE_LOOK.bounty.color : RUNE_LOOK.mystery.color;
      for (const s of RUNE_SPOTS[kind] || []) {
        const k = kind + s.id; wseen.add(k);
        let m = this.warn.get(k);
        if (!m) { m = ringMesh(col); m.position.set(s.x, 0.05, s.z); this.scene.add(m); this.warn.set(k, m); }
        const f = left / RUNE_WARN_S; m.scale.setScalar(0.6 + 1.4 * f); m.material.opacity = 0.25 + 0.35 * (1 - f) * (0.6 + 0.4 * Math.sin(performance.now() / 120));
      }
    }
    for (const [k, m] of this.warn) if (!wseen.has(k)) { this.scene.remove(m); this.warn.delete(k); }
  }
}
