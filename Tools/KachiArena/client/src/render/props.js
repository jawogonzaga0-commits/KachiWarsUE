// Deployable 3D props (Engineer Fan Turret). GLB from Tripo (models/props/fan-turret.glb, from the approved splash)
// plus a procedural spinning fan disc + cyan emitters on top; self-animating, removed after `life` seconds.
import * as THREE from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { assemble } from './parts.js';
import { assetUrl } from '../asset-url.js';

let turretP = null;
const loadTurret = () => (turretP ??= new Promise((res) => new GLTFLoader().load(assetUrl('models/props/fan-turret.glb'), (g) => res(g.scene), undefined, () => res(null))));
const fanMat = new THREE.MeshBasicMaterial({ color: 0x3fd6ff, transparent: true, opacity: 0.55, side: THREE.DoubleSide, depthWrite: false, blending: THREE.AdditiveBlending });
const fanGeo = (() => { const s = new THREE.Shape(); for (let i = 0; i < 4; i++) { const a = i * Math.PI / 2; s.moveTo(0, 0); s.absarc(0, 0, 0.62, a, a + 0.9, false); s.lineTo(0, 0); } return new THREE.ShapeGeometry(s); })();

export function spawnTurret(scene, x, y, z, life = 4, yaw = 0) {
  const g = new THREE.Group(); g.position.set(x, y, z); g.rotation.y = yaw; scene.add(g);
  const H = 2.2;
  loadTurret().then((src) => {
    if (!g.parent) return;
    if (src) { const m = src.clone(true), b = new THREE.Box3().setFromObject(m), k = H / ((b.max.y - b.min.y) || 1); m.scale.setScalar(k); m.position.y = -b.min.y * k; g.add(m); }
    else { // fallback: tripod + fan housing
      const navy = new THREE.MeshStandardMaterial({ color: 0x1b2a55, flatShading: true });
      for (let i = 0; i < 3; i++) { const l = new THREE.Mesh(new THREE.BoxGeometry(0.12, 1, 0.12), navy); const a = i * 2.09; l.position.set(Math.sin(a) * 0.3, 0.45, Math.cos(a) * 0.3); l.rotation.set(Math.cos(a) * 0.4, 0, -Math.sin(a) * 0.4); g.add(l); }
      const h = new THREE.Mesh(new THREE.CylinderGeometry(0.8, 0.8, 0.35, 16), navy); h.rotation.x = Math.PI / 2; h.position.y = 1.5; g.add(h);
    }
  });
  // Astra -> Tripo part set (render/parts.js, models/props/parts/turret-fan.json): spinning fan + blinking lamp; code shapes = fallback
  const asm = assemble('turret-fan', { fan: () => new THREE.Mesh(fanGeo, fanMat), lamp: () => new THREE.Mesh(new THREE.SphereGeometry(0.09, 8, 6), new THREE.MeshBasicMaterial({ color: 0x9ff3ff })) });
  g.add(asm);
  let t = 0, last = performance.now();
  const tick = (now) => {
    const dt = Math.min(0.1, (now - last) / 1000); last = now; t += dt;
    const rise = Math.min(1, t / 0.25), fall = Math.max(0, Math.min(1, (life - t) / 0.3));
    g.scale.setScalar(Math.max(0.01, rise * fall)); // pop in, shrink out
    asm.tick(dt);
    if (t < life) requestAnimationFrame(tick); else scene.remove(g);
  };
  requestAnimationFrame(tick);
  return g;
}
