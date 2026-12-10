import * as THREE from 'three';
import { safePixelRatio } from './scene.js';
// Quality governor: Auto steps down only rarely-noticed settings (pixel ratio, shadow map, bloom resolution, VFX cap)
// when FPS stays low, and steps back up when there is headroom. High = full quality, Medium = fixed level 2.
const LEVELS = [
  { pr: 1.5, shadow: 2048, bloom: 0.5, fx: 1 },    // 0: full quality (default on capable PCs)
  { pr: 1.25, shadow: 2048, bloom: 0.5, fx: 1 },
  { pr: 1.0, shadow: 1024, bloom: 0.35, fx: 0.75 },
  { pr: 1.0, shadow: 1024, bloom: 0.25, fx: 0.5 },
];
const KEY = 'ka-gfx';
export const getGfxMode = () => { try { return localStorage.getItem(KEY) || 'auto'; } catch { return 'auto'; } };
export const setGfxMode = (m) => { try { localStorage.setItem(KEY, m); } catch {} };

export class Quality {
  constructor({ renderer, composer, bloom, sun }) {
    Object.assign(this, { renderer, composer, bloom, sun });
    this.level = -1; this.t = 0; this.frames = 0; this.cool = 0;
    this.setMode(getGfxMode());
  }
  get fxCap() { return LEVELS[this.level].fx; }
  setMode(m) { this.mode = m; setGfxMode(m); this.apply(m === 'medium' ? 2 : 0); }
  apply(i) {
    if (i === this.level) return;
    this.level = i; const L = LEVELS[i], r = this.renderer;
    globalThis.__kaFxCap = L.fx;
    r.setPixelRatio(safePixelRatio(L.pr));
    r.setSize(innerWidth, innerHeight, false);
    this.composer?.setSize(innerWidth, innerHeight);
    this.bloom?.setSize(innerWidth * L.bloom * 2, innerHeight * L.bloom * 2);
    if (this.sun && this.sun.shadow.mapSize.x !== L.shadow) {
      this.sun.shadow.mapSize.set(L.shadow, L.shadow); this.sun.shadow.map?.dispose(); this.sun.shadow.map = null;
    }
  }
  // Shader warm-up: compile materials of newly added objects (heroes, creeps, VFX) in the background via
  // KHR_parallel_shader_compile, before they are first drawn. Without it the first draw blocked 0.2-2.9 s on iGPUs.
  warm(scene, camera, dt) {
    this.wt = (this.wt || 0) + dt;
    if (this.warming || this.wt < 0.5) return;
    this.wt = 0;
    let n = 0; scene.traverse(() => n++);
    if (n === this.warmN) return;
    this.warmN = n; this.warming = true;
    this.renderer.compileAsync(scene, camera).catch(() => {}).finally(() => { this.warming = false; });
  }
  // Loading-time warm-up: compile (colour + shadow passes) and upload textures for things that only appear later in a
  // match (creep GLBs + procedural creeps, VFX textures), so their first appearance doesn't stall the frame.
  // objs are placed in front of the camera and drawn once into a tiny off-screen target, then removed.
  async prewarm(scene, camera, objs, textures = []) {
    const r = this.renderer, g = new THREE.Group(), dir = new THREE.Vector3();
    // spread texture uploads over frames (a few per frame, only once each image has loaded): one big batch froze the
    // first match for ~0.9 s once every skill mask became a 512px Astra texture
    const frame = () => new Promise((res) => requestAnimationFrame(() => res()));
    const loaded = (t) => t.image && (t.image.complete !== false) && (t.image.width || t.image.naturalWidth);
    for (let i = 0, wait = 0; i < textures.length; ) {
      let n = 0;
      this.warmP = 0.15 + 0.6 * (i / Math.max(1, textures.length));
      while (i < textures.length && n < 4) { const t = textures[i]; if (!loaded(t) && wait < 120) break; r.initTexture(t); i++; n++; wait = 0; }
      if (i < textures.length && n === 0) wait++;
      await frame();
    }
    camera.updateMatrixWorld(); camera.getWorldDirection(dir);
    objs.forEach((o, i) => { o.position.set((i % 6 - 2.5) * 1.5, 0, Math.floor(i / 6) * 1.5); o.scale.multiplyScalar(0.25); g.add(o); });
    g.position.copy(camera.position).addScaledVector(dir, 18); g.lookAt(camera.position);
    scene.add(g); g.updateMatrixWorld(true);
    // compile BOTH output variants: the game renders through the post composer into a linear (srgb-linear) target,
    // so programs compiled only for the canvas (srgb) were rebuilt on first use (first basic attack froze 250-900 ms)
    const rt = new THREE.WebGLRenderTarget(64, 64, { type: THREE.HalfFloatType }), prev = r.getRenderTarget();
    this.warmP = 0.8; try { await r.compileAsync(scene, camera); } catch {}
    this.warmP = 0.9; r.setRenderTarget(rt); const linear = r.compileAsync(scene, camera); r.setRenderTarget(prev); // compile() reads the target synchronously
    try { await linear; } catch {}
    r.setRenderTarget(rt); r.render(scene, camera); r.setRenderTarget(prev);
    scene.remove(g); rt.dispose(); this.warmP = 1;
  }
  // Call once per rendered frame. Measures 2 s windows; drops one level under 50 fps, raises one above 58 after 10 s.
  update(dt) {
    if (this.mode !== 'auto' || document.hidden) return;
    this.t += dt; this.frames++; this.cool -= dt;
    if (this.t < 2) return;
    const fps = this.frames / this.t; this.t = 0; this.frames = 0;
    if (fps < 50 && this.level < LEVELS.length - 1) { this.apply(this.level + 1); this.cool = 10; }
    else if (fps > 58 && this.level > 0 && this.cool <= 0) { this.apply(this.level - 1); this.cool = 10; }
  }
}
