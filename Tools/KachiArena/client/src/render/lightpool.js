import * as THREE from 'three';

// Fixed pool of point lights. Creeps used to add their own PointLight, so every new creep changed the scene's
// light count and three.js recompiled EVERY lit material (0.3-0.7 s hitch when creeps first appeared).
// Creeps now add a marker (rimLight); each frame the pool lights the markers nearest the camera target.
// The pool size never changes, so shader programs are compiled once (render/quality.js warms them at load).
const markers = new Set();
const POOL = 6;
let pool = null;

export function rimLight(color, intensity, distance) {
  const m = new THREE.Object3D();
  m.userData.kaLight = { color: new THREE.Color(color), intensity, distance };
  markers.add(m);
  return m;
}

export function initLightPool(scene) {
  if (pool) return pool;
  pool = Array.from({ length: POOL }, () => { const l = new THREE.PointLight(0xffffff, 0, 10); l.position.set(0, -50, 0); scene.add(l); return l; });
  return pool;
}

const _p = new THREE.Vector3();
function inScene(o) { let n = o; for (let i = 0; i < 12 && n; i++) { if (n.isScene) return true; if (n.visible === false) return false; n = n.parent; } return false; }

export function updateLightPool(target) {
  if (!pool) return;
  const live = [];
  for (const m of markers) {
    if (!inScene(m)) { if ((m.userData.kaOrphan = (m.userData.kaOrphan || 0) + 1) > 600) markers.delete(m); continue; } // removed creeps drop out after ~10 s
    m.userData.kaOrphan = 0;
    m.getWorldPosition(_p);
    live.push({ m, x: _p.x, y: _p.y, z: _p.z, d: target ? (_p.x - target.x) ** 2 + (_p.z - target.z) ** 2 : 0 });
  }
  live.sort((a, b) => a.d - b.d);
  for (let i = 0; i < POOL; i++) {
    const l = pool[i], e = live[i];
    if (!e) { l.intensity = 0; continue; }
    const d = e.m.userData.kaLight;
    l.position.set(e.x, e.y, e.z); l.color.copy(d.color); l.intensity = d.intensity; l.distance = d.distance;
  }
}
