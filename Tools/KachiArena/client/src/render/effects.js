import * as THREE from 'three';
import { astraDecal, astraTex } from './astrafx.js';
import { VfxSystem, preloadVfx } from './vfx/system.js';
import { playFx } from './vfx/recipes.js';
import './vfx/android-fx.js';
import './vfx/newheroes.js'; // 10 new heroes: recipes, fx, status motifs // Android awakening / time-stop / form-swap events
import { StatusAuras } from './vfx/statuses.js';

// Simple short-lived effects keyed by fx.kind. Unknown kinds get a generic burst.
const COLORS = { hit: 0xffffff, dash: 0xd7262e, slash: 0xff3d45, bolt: 0x3fd6ff, blink: 0x3fd6ff, shield: 0x2f5bd6, storm: 0x3fd6ff, petal: 0xff3d45, pull: 0xd7262e, death: 0xffffff, aoe: 0xd7262e, skillshot: 0x3fd6ff, stance: 0xffffff, ally: 0x2f5bd6 };

export class Effects {
  constructor(scene, units) {
    this.scene = scene; this.live = []; this.units = units;
    this.vfx = new VfxSystem(scene); preloadVfx();
    this.ctx = { get units() { return self.units; }, ground: () => 0 }; const self = this;
    this.auras = new StatusAuras(this.vfx, this.ctx);
  }
  statuses(units, wards, myTeam) { this.auras.sync(units, wards, myTeam); }
  // Mapping table lives in ./vfx/recipes.js (docs/VFX-MAP.md); the old generic burst is the fallback.
  spawn(fx) {
    // anti-stacking: the same fx kind within 1.5 m inside 0.35 s is dropped (per-tick DoT/zap fx stacked additive glow into white blobs over heroes)
    const now = performance.now(), sk = String(fx.kind), rec = (this._recent ??= []);
    while (rec.length && now - rec[0].t > 350) rec.shift();
    if (Number.isFinite(fx.x) && rec.some((r) => r.k === sk && Math.abs(r.x - fx.x) < 1.5 && Math.abs(r.z - fx.z) < 1.5)) return;
    if (Number.isFinite(fx.x)) rec.push({ t: now, k: sk, x: fx.x, z: fx.z });
    try { if (playFx(this.vfx, this.ctx, fx)) return; } catch (e) { console.warn('vfx', fx.kind, e); }
    const key = Object.keys(COLORS).find((k) => String(fx.kind).toLowerCase().includes(k));
    const color = COLORS[key] ?? 0xff4b5f;
    if (fx.kind === 'aoe' && fx.r) this.shock(fx.x2 ?? fx.x, fx.z2 ?? fx.z, fx.r, 0xff3d45);
    else if (fx.kind === 'heal') { this.pillar(fx.x, fx.z, 0x3fd6ff, 1.2); return; }
    else if (fx.kind === 'teleport') { this.pillar(fx.x, fx.z, 0xffffff, 1.6); this.burst(fx.x, fx.z, 0x3fd6ff, 4); return; }
    else if (fx.kind === 'boss-evolve' || fx.kind === 'boss-kill' || fx.kind === 'milestone') { this.pillar(fx.x, fx.z, fx.kind === 'boss-evolve' ? 0x9a5cff : 0xffffff, 3); this.shock(fx.x, fx.z, 6, 0x3fd6ff); return; }
    if (fx.x2 != null && fx.z2 != null) this.line(fx, color);
    this.burst(fx.x, fx.z, color, /storm|petal|aoe|r$/i.test(fx.kind) ? 6 : 2);
  }
  line(fx, color) {
    const g = new THREE.BufferGeometry().setFromPoints([new THREE.Vector3(fx.x, 1.2, fx.z), new THREE.Vector3(fx.x2, 1.2, fx.z2)]);
    const m = new THREE.Line(g, new THREE.LineBasicMaterial({ color, transparent: true }));
    this.add(m, 0.35, (o, k) => { o.material.opacity = 1 - k; });
  }
  burst(x, z, color, radius) {
    if (!Number.isFinite(x) || !Number.isFinite(z)) return; // fx without a position (e.g. unit-only fx) -> NaN geometry warnings
    radius = Number.isFinite(radius) ? radius : 1;
    const n = 40, pos = new Float32Array(n * 3), vel = [];
    for (let i = 0; i < n; i++) {
      pos.set([x, 1, z], i * 3);
      const a = Math.random() * Math.PI * 2, s = radius * (0.5 + Math.random());
      vel.push([Math.cos(a) * s, 2 + Math.random() * 3, Math.sin(a) * s]);
    }
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.BufferAttribute(pos, 3));
    const p = new THREE.Points(g, new THREE.PointsMaterial({ color, size: 0.35, transparent: true }));
    this.add(p, 0.6, (o, k, dt) => {
      const arr = o.geometry.attributes.position.array;
      for (let i = 0; i < n; i++) { arr[i * 3] += vel[i][0] * dt; arr[i * 3 + 1] += vel[i][1] * dt; arr[i * 3 + 2] += vel[i][2] * dt; vel[i][1] -= 9 * dt; }
      o.geometry.attributes.position.needsUpdate = true;
      o.material.opacity = 1 - k;
    });
    const ring = astraDecal('shockwave', 1, color); // Astra circuit shockwave ring
    ring.position.set(x, 0.1, z);
    this.add(ring, 0.5, (o, k) => { o.scale.setScalar(1 + k * radius * 2); o.material.opacity = 1 - k; });
  }
  shock(x, z, r, color) { // ground ring that expands to the AoE radius
    const ring = astraDecal('shockwave', 2, color); ring.position.set(x, 0.12, z);
    this.add(ring, 0.7, (o, k) => { o.scale.setScalar(0.3 + k * r); o.material.opacity = 0.9 * (1 - k); });
  }
  pillar(x, z, color, w) { // vertical light column (heal / teleport / boss events)
    const m = new THREE.Mesh(new THREE.CylinderGeometry(w * 0.5, w * 0.7, 8, 16, 1, true), new THREE.MeshBasicMaterial({ map: astraTex('beam-column'), color, transparent: true, side: THREE.DoubleSide, depthWrite: false, blending: THREE.AdditiveBlending }));
    m.position.set(x, 4, z);
    this.add(m, 0.8, (o, k) => { o.material.opacity = 0.4 * (1 - k); o.scale.x = o.scale.z = 1 - k * 0.6; });
  }
  marker(x, z) {
    const ring = astraDecal('click-marker', 1.8, 0x3fd6ff); // Astra cursor-crosshair marker (render/astrafx.js)
    ring.position.set(x, 0.08, z);
    this.add(ring, 0.5, (o, k) => { o.scale.setScalar(1 - k * 0.6); o.material.opacity = 1 - k; });
  }
  add(obj, life, step) { this.scene.add(obj); this.live.push({ obj, life, t: 0, step }); }
  update(dt) {
    this.vfx.update(dt);
    this.live = this.live.filter((e) => {
      e.t += dt;
      const k = e.t / e.life;
      if (k >= 1) { this.scene.remove(e.obj); e.obj.geometry.dispose(); e.obj.material.dispose(); return false; }
      e.step(e.obj, k, dt);
      return true;
    });
  }
}
