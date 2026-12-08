// Lobby showcase hook: the same in-game ability recipes on a showcase model (re-exported from showcase/fx.js).
import * as THREE from 'three';
import { VfxSystem, preloadVfx } from './system.js';
import { playFx, EVENT_FX } from './recipes.js';

// scene: showcase scene; heroId; model: the posed hero Object3D (Mixamo bones -> hand/chest attach), optional.
// Returns { cast(slot, {dx,dz}), awaken(), levelUp(), update(dt), setModel(m), dispose() }.
export function createShowcaseVfx(scene, heroId, model = null) {
  preloadVfx();
  const V = new VfxSystem(scene);
  const root = new THREE.Object3D(); root.position.set(0, 0, 0);
  const view = { root, model, kind: heroId, placeholder: { visible: true } };
  const ctx = { units: { views: new Map([['sc', view]]) }, ground: () => 0, showcase: true };
  const at = () => { const p = (model || root).getWorldPosition(new THREE.Vector3()); return p; };
  return {
    vfx: V,
    setModel(m) { model = m; view.model = m; view.vfxBones = null; },
    cast(slot, { dx = 0, dz = 6 } = {}) { const p = at(); playFx(V, ctx, { kind: `${heroId}:showcase`, slot, id: 'sc', x: p.x, z: p.z, x2: p.x + dx, z2: p.z + dz }); },
    awaken() { const p = at(); EVENT_FX.awaken(V, ctx, { kind: 'awaken', id: 'sc', x: p.x, z: p.z }); },
    levelUp() { const p = at(); EVENT_FX.levelup(V, ctx, { kind: 'levelup', id: 'sc', x: p.x, z: p.z }); },
    update(dt) { V.update(dt); },
    dispose() { V.dispose(); },
  };
}
