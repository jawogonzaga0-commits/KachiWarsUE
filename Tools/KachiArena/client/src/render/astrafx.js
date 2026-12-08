// Astra-designed 2D effect textures (client/public/fx/astra/*.webp, native RGBA, white masks tinted by material colour).
// Replaces flat-colour RingGeometry / canvas glyphs (docs/ASSET-AUDIT.md rows 46-49). Cached + shared.
import * as THREE from 'three';
import { assetUrl } from '../asset-url.js';
const cache = new Map(), loader = new THREE.TextureLoader();
export function astraTex(name) {
  if (!cache.has(name)) { const t = loader.load(assetUrl(`fx/astra/${name}.webp`)); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4; cache.set(name, t); }
  return cache.get(name);
}
// Flat ground decal: square plane of side `size` (= ring outer diameter), lying on the ground.
export function astraDecal(name, size, color = 0xffffff, opacity = 1) {
  const m = new THREE.Mesh(new THREE.PlaneGeometry(size, size), new THREE.MeshBasicMaterial({ map: astraTex(name), color, transparent: true, opacity, depthWrite: false, side: THREE.DoubleSide }));
  m.rotation.x = -Math.PI / 2; return m;
}
export const ASTRA_FX = ['ring-select', 'ring-leash', 'click-marker', 'rune-countdown', 'rune-glyph-mystery', 'rune-glyph-bounty'];
