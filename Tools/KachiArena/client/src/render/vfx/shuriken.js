// Shadow E Glitch Shuriken (and evolved Ricochet Glitch): big spinning violet-cyan pixel shuriken riding the server projectile.
// Layers: 4-point star blade (2.4 m) + chromatic split copies (cyan / red offsets), pixel-glitch trail, afterimage copies,
// sparks; hit = bright burst + glitch shockwave + screen micro-glitch. Owner feedback 5 Dec: "almost invisible".
import * as THREE from 'three';
import { PAL } from './recipes.js';

let starGeo = null;
function star() {
  if (starGeo) return starGeo;
  const s = new THREE.Shape(), N = 4, R = 1, r = 0.28;
  for (let i = 0; i <= N * 2; i++) { const a = (i / (N * 2)) * Math.PI * 2, k = i % 2 ? r : R; const x = Math.cos(a) * k, y = Math.sin(a) * k; i ? s.lineTo(x, y) : s.moveTo(x, y); }
  const hole = new THREE.Path(); hole.absarc(0, 0, 0.12, 0, Math.PI * 2, true); s.holes.push(hole);
  starGeo = new THREE.ShapeGeometry(s); starGeo.rotateX(-Math.PI / 2);
  return starGeo;
}
const mat = (color, opacity) => new THREE.MeshBasicMaterial({ color, transparent: true, opacity, blending: THREE.AdditiveBlending, depthWrite: false, depthTest: false, side: THREE.DoubleSide });

// Attach to an actions.js projectile record p ({ g, pos }).
export function attachShuriken(p, size = 1.6) {
  const g = new THREE.Group();
  const core = new THREE.Mesh(star(), mat(0xffffff, 1)), body = new THREE.Mesh(star(), mat(PAL.violet, 1));
  const cy = new THREE.Mesh(star(), mat(PAL.cyan, 0.75)), rd = new THREE.Mesh(star(), mat(PAL.crimson, 0.55)); // chromatic split
  core.scale.setScalar(0.55); body.scale.setScalar(1); cy.position.x = 0.18; rd.position.x = -0.18;
  const glow = new THREE.Mesh(new THREE.CircleGeometry(1.4, 24).rotateX(-Math.PI / 2), mat(PAL.violet, 0.35));
  g.add(glow, rd, cy, body, core); g.scale.setScalar(size); g.renderOrder = 15;
  p.g.add(g); p.shuriken = { g, spin: 0, aiT: 0, glT: 0, parts: [cy, rd] };
}
// Per frame: spin, chromatic jitter, afterimages + pixel trail (V = vfx system).
export function stepShuriken(p, dt, V) {
  const s = p.shuriken; if (!s) return;
  s.spin += dt * 22; s.g.position.copy(p.pos); s.g.rotation.y = s.spin;
  const j = (Math.random() < 0.25 ? 0.35 : 0.15); s.parts[0].position.set(j, 0, 0); s.parts[1].position.set(-j, 0, Math.random() < 0.2 ? 0.2 : 0);
  if ((s.aiT -= dt) <= 0) { s.aiT = 0.035; // afterimage copy
    V.burst({ x: p.pos.x, y: p.pos.y, z: p.pos.z }, { tex: 'star4', n: 1, life: 0.22, size: [2.6, 1.6], color: PAL.violet, alpha: 0.7, fadeIn: 0.01, fadeOut: 0.9, rotSpeed: 0, rot: s.spin });
    V.burst({ x: p.pos.x, y: p.pos.y, z: p.pos.z }, { tex: 'pixel', n: 3, radius: 0.5, life: [0.2, 0.4], size: [0.35, 0.15], speed: 1.5, color: Math.random() < 0.5 ? PAL.cyan : PAL.violet, rotSpeed: 0 }); // pixel-glitch trail
  }
  if ((s.glT -= dt) <= 0) { s.glT = 0.08; V.burst({ x: p.pos.x, y: p.pos.y, z: p.pos.z }, { tex: 'ember', n: 3, life: [0.2, 0.35], size: [0.5, 0.05], speed: [3, 6], color: PAL.white }); }
}
// Hit: bright burst + glitch shockwave + screen micro-glitch.
export function shurikenHit(V, x, y, z) {
  V.burst({ x, y, z }, { tex: 'bCore', n: 1, life: 0.2, size: [1.5, 4.2], color: PAL.white, fadeIn: 0.01, fadeOut: 0.7, rotSpeed: 0 });
  V.burst({ x, y, z }, { tex: 'star4', n: 1, life: 0.3, size: [5, 1.5], color: PAL.violet, fadeIn: 0.01, fadeOut: 0.8, rotSpeed: 0, rot: 0.78 });
  V.burst({ x, y, z }, { tex: 'pixel', n: 18, radius: 0.6, life: [0.3, 0.55], size: [0.5, 0.2], speed: [4, 9], up: 0.3, color: PAL.cyan, rotSpeed: 0 });
  V.burst({ x, y, z }, { tex: 'ember', n: 16, life: [0.25, 0.5], size: [0.6, 0.06], speed: [6, 11], up: 0.4, acc: [0, -12, 0], color: PAL.white });
  V.decal({ x, y: 0, z }, { tex: 'ring', size: [0.6, 5], life: 0.4, color: PAL.violet, ease: 'out', fadeOut: 0.7 });
  V.decal({ x, y: 0, z }, { tex: 'ripple', size: [0.6, 3.6], life: 0.35, color: PAL.cyan, ease: 'out', fadeOut: 0.7 });
  microGlitch();
}
let glitchEl = null, glitchT = 0;
function microGlitch() { // 90 ms RGB-split flicker on the canvas (CSS only, no extra render pass: FPS-neutral)
  const cv = document.querySelector('#game canvas') || document.querySelector('canvas'); if (!cv) return;
  glitchEl = cv; const now = performance.now(); if (now - glitchT < 150) return; glitchT = now;
  cv.style.filter = 'drop-shadow(3px 0 0 rgba(63,214,255,.6)) drop-shadow(-3px 0 0 rgba(255,61,69,.5))'; cv.style.transform = 'translateX(2px)';
  setTimeout(() => { cv.style.transform = 'translateX(-2px)'; }, 40);
  setTimeout(() => { cv.style.filter = ''; cv.style.transform = ''; }, 90);
}

// ---- VFX audit (5 Dec): every effect readable at default zoom (>= ~1.5 m on screen, bright, outlined) ----
// Generic skill-projectile boost: a 2.2 m bright core + coloured glow halo riding the projectile, dense glow wake.
export function boostProj(p, color) { p.boost = { t: 0, color }; }
export function stepBoost(p, dt, V) {
  const b = p.boost; if (!b || globalThis.__kaOldVfx) return; b.t -= dt; if (b.t > 0) return; b.t = 0.03;
  const at = { x: p.pos.x, y: p.pos.y, z: p.pos.z };
  V.burst(at, { tex: 'bCore', n: 1, life: 0.09, size: [1.6, 2.2], color: 0xffffff, fadeIn: 0.01, fadeOut: 0.6, rotSpeed: 0 });
  V.burst(at, { tex: 'bCore', n: 1, life: 0.22, size: [2.6, 1.2], color: b.color, alpha: 0.8, fadeIn: 0.01, fadeOut: 0.8, rotSpeed: 0 });
}
// Dash / blink readability: a thick bright streak along the path + ground scorch line.
export function boostStreak(V, x1, z1, x2, z2, color) {
  if (globalThis.__kaOldVfx) return;
  V.beam({ x: x1, y: 1.1, z: z1 }, { x: x2, y: 1.1, z: z2 }, { tex: 'streak', width: 2.4, life: 0.35, color, fadeIn: 0.02, fadeOut: 0.7, shrink: true });
  V.beam({ x: x1, y: 1.1, z: z1 }, { x: x2, y: 1.1, z: z2 }, { tex: 'streak', width: 0.9, life: 0.25, color: 0xffffff, fadeIn: 0.02, fadeOut: 0.8, shrink: true });
}
export function boostBlink(V, x, z, color, k = 1) {
  if (globalThis.__kaOldVfx) return;
  V.burst({ x, y: 1.2, z }, { tex: 'bCore', n: 1, life: 0.25, size: [2.5 * k, 4 * k], color: 0xffffff, fadeIn: 0.01, fadeOut: 0.7, rotSpeed: 0 });
  V.burst({ x, y: 1.2, z }, { tex: 'star6', n: 12, life: [0.3, 0.5], size: [0.8, 0.1], speed: [4, 8], up: 0.4, color });
  V.decal({ x, y: 0, z }, { tex: 'ring', size: [0.6, 4.4 * k], life: 0.45, color, ease: 'out', fadeOut: 0.7 });
}
