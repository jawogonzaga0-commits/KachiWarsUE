import * as THREE from 'three';
import { partReady } from './parts.js';
import { astraDecal, astraTex } from './astrafx.js';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { CREEPS } from '@kachi/shared/src/creeps.js';
import { markShared } from './dispose.js';
import { assetUrl } from '../asset-url.js';

// Legends of IT (spec 3f10) client decor. Until the Tripo GLBs exist (models/creeps/<kind>.glb, props/<kind>-<part>.glb)
// the body is a tinted silhouette + name plate. Floating parts are separate meshes animated here (never baked in):
// GPU King's orbiting drones, Window Emperor's loading-ring crown, Rocket Baron's rocket + hover bob + ground shadow,
// Rocket Baron's orbiting speech bubbles, Steam Overlord's "coming soon" sign. Joke banners pop as text sprites.
const loader = new GLTFLoader(), cache = {};
const loadProp = (name) => (cache[name] ??= partReady(name).then((ok) => !ok ? null : new Promise((res) => loader.load(assetUrl(`models/props/${name}.glb`), (g) => { markShared(g.scene); res(g.scene); }, undefined, () => res(null)))));
// swap a placeholder group's content for a prop GLB when it exists (scaled to size s)
function propInto(group, name, s) {
  loadProp(name).then((sc) => { if (!sc) return; const m = sc.clone(true), b = new THREE.Box3().setFromObject(m), h = Math.max(b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z) || 1; m.scale.setScalar(s / h); group.clear(); group.add(m); });
}
const mat = (c, e = 0) => new THREE.MeshStandardMaterial({ color: c, emissive: e ? c : 0, emissiveIntensity: e, roughness: 0.55, flatShading: true });
const glow = (c) => new THREE.MeshBasicMaterial({ color: c, toneMapped: false });

// soft round blob shadow (radial gradient), shared texture
let _blobTex = null;
export function blobShadow(r = 1, op = 0.4) {
  if (!_blobTex) { const c = document.createElement('canvas'); c.width = c.height = 64; const x = c.getContext('2d'), gr = x.createRadialGradient(32, 32, 0, 32, 32, 32); gr.addColorStop(0, 'rgba(0,0,0,1)'); gr.addColorStop(0.5, 'rgba(0,0,0,0.6)'); gr.addColorStop(1, 'rgba(0,0,0,0)'); x.fillStyle = gr; x.fillRect(0, 0, 64, 64); _blobTex = new THREE.CanvasTexture(c); }
  const m = new THREE.Mesh(new THREE.PlaneGeometry(2 * r, 2 * r), new THREE.MeshBasicMaterial({ map: _blobTex, transparent: true, opacity: op, depthWrite: false }));
  m.rotation.x = -Math.PI / 2; m.position.y = 0.04; m.renderOrder = 1; m.userData.op = op; return m;
}
export function textSprite(text, { color = '#fff', bg = 'rgba(10,16,40,0.85)', size = 46, w = 0, bubble = false } = {}) {
  const c = document.createElement('canvas'), x = c.getContext('2d'); x.font = `900 ${size}px Montserrat, sans-serif`;
  const tw = Math.ceil(x.measureText(text).width) + 40; c.width = Math.max(tw, w); c.height = size + 34 + (bubble ? 18 : 0);
  x.font = `900 ${size}px Montserrat, sans-serif`; x.fillStyle = bg; x.beginPath(); x.roundRect(2, 2, c.width - 4, size + 30, 18); x.fill();
  if (bubble) { x.beginPath(); x.moveTo(c.width / 2 - 14, size + 30); x.lineTo(c.width / 2, c.height - 2); x.lineTo(c.width / 2 + 14, size + 30); x.fill(); }
  x.fillStyle = color; x.textAlign = 'center'; x.textBaseline = 'middle'; x.fillText(text, c.width / 2, (size + 34) / 2);
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace;
  const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: t, transparent: true, depthTest: false, toneMapped: false }));
  const k = 0.012; s.scale.set(c.width * k, c.height * k, 1); s.renderOrder = 20; return s;
}

// Placeholder body: tinted silhouette (legs, torso, head, arms) per legend + a few signature shapes.
export function legendPlaceholder(kind) {
  const d = CREEPS[kind] || {}, col = new THREE.Color(d.color || '#9aa4c0'), g = new THREE.Group(), lk = d.legend?.kind;
  const dark = mat(col.clone().multiplyScalar(0.35)), body = mat(col.clone().multiplyScalar(0.8), 0.15), skin = mat(0x8a93a8);
  const add = (geo, m, x, y, z) => { const o = new THREE.Mesh(geo, m); o.position.set(x, y, z); o.castShadow = true; g.add(o); return o; };
  const fork = kind === 'legend-penguin-fork';
  if (lk === 'penguin' || fork) { // round penguin sage with robe
    add(new THREE.SphereGeometry(1.3, 12, 10), dark, 0, 1.6, 0).scale.y = 1.25;
    add(new THREE.SphereGeometry(0.95, 12, 10), mat(0xf2f2f2), 0, 1.5, 0.45).scale.y = 1.2;
    add(new THREE.SphereGeometry(0.75, 12, 10), dark, 0, 3.3, 0);
    add(new THREE.ConeGeometry(0.22, 0.6, 6), mat(0xff5a6e, 0.3), 0, 3.25, 0.8).rotation.x = Math.PI / 2;
    for (const s of [-1, 1]) add(new THREE.BoxGeometry(0.5, 0.15, 0.7), mat(0xff5a6e), s * 0.5, 0.1, 0.3);
    if (fork) g.traverse((o) => { if (o.material) { o.material = o.material.clone(); o.material.transparent = true; o.material.opacity = 0.65; } });
  } else {
    for (const s of [-1, 1]) add(new THREE.BoxGeometry(0.55, 1.6, 0.55), dark, s * 0.45, 0.8, 0).userData.leg = s;
    add(new THREE.BoxGeometry(1.8, 2.0, 1.0), body, 0, 2.6, 0);
    add(new THREE.SphereGeometry(0.6, 10, 8), skin, 0, 4.1, 0);
    for (const s of [-1, 1]) add(new THREE.BoxGeometry(0.45, 1.7, 0.45), body, s * 1.15, 2.6, 0);
    for (const s of [-1, 1]) add(new THREE.BoxGeometry(0.16, 0.1, 0.05), glow(lk === 'steam' ? 0x3fa0ff : 0x7af0ff), s * 0.2, 4.15, 0.56);
    if (lk === 'gpu') add(new THREE.BoxGeometry(1.95, 1.2, 1.1), mat(0x111111), 0, 2.9, 0); // leather jacket
    if (lk === 'turtleneck') add(new THREE.CylinderGeometry(0.45, 0.55, 0.5, 10), mat(0x111111), 0, 3.7, 0);
    if (lk === 'steam') { const r = add(new THREE.TorusGeometry(0.4, 0.1, 6, 14), glow(0x3fa0ff), 0, 2.7, 0.52); r.userData.spin = 0; const w = new THREE.Group(); w.position.copy(r.position); r.position.set(0, 0, 0); r.parent.add(w); w.add(r); propInto(w, 'legend-steam-ring-ring', 0.8); } // Astra valve ring part
    if (lk === 'window') { add(new THREE.BoxGeometry(1.2, 0.9, 0.06), glow(0x9fd4ff), 0, 2.6, 0.53); add(new THREE.BoxGeometry(1.2, 0.2, 0.07), mat(0x1b2a4a), 0, 3.1, 0.54); } // generic app-window chest plate (no real logo)
    if (lk === 'rocket') add(new THREE.BoxGeometry(1.9, 0.5, 1.05), mat(0x222831), 0, 1.75, 0);
  }
  return g;
}

export class LegendDecor {
  constructor(kind, obj) {
    this.kind = kind; this.def = CREEPS[kind] || {}; this.lk = this.def.legend?.kind; this.obj = obj; this.t = 0; this.pops = [];
    const H = kind === 'legend-penguin-fork' ? 3.6 : 5.2;
    this.plate = textSprite(this.def.name || kind, { color: this.def.color || '#fff', size: 40 }); this.plate.position.y = H + 1.6; this.plate.visible = false; obj.add(this.plate); // the HUD already draws the name over the HP bar; sprite kept for GLB-less captures
    const shadow = blobShadow(2.2, 0.45); obj.add(shadow); this.shadow = shadow;
    this.blobs = []; // one soft ground shadow per floating part, follows it and fades/shrinks with height
    this.float = new THREE.Group(); obj.add(this.float); // independent floating parts (not children of the body)
    if (this.lk === 'gpu') {
      this.drones = [0, 1, 2].map((i) => { const d = new THREE.Group(); d.add(new THREE.Mesh(new THREE.BoxGeometry(0.9, 0.25, 0.5), mat(0x1b1f24))); const f = new THREE.Mesh(new THREE.TorusGeometry(0.16, 0.05, 6, 12), glow(0x76d13a)); f.position.z = 0.27; d.add(f); const body = new THREE.Group(); body.add(...d.children); d.add(body); propInto(body, 'legend-gpu-drones-drone', 0.9); const fan = new THREE.Group(); fan.position.set(0, -0.15, 0); d.add(fan); propInto(fan, 'legend-gpu-drones-fan', 0.35); this.float.add(d); return d; });
    }
    if (this.lk === 'window') { this.crown = new THREE.Group(); this.crown.add(new THREE.Mesh(new THREE.TorusGeometry(0.75, 0.09, 8, 28, Math.PI * 1.6), glow(0x3fd6ff))); this.crown.rotation.x = Math.PI / 2; this.crown.position.y = 4.95; propInto(this.crown, 'legend-loading-crown-crown', 1.6); this.float.add(this.crown); }
    if (this.lk === 'rocket') {
      this.rocket = new THREE.Group(); const hull = new THREE.Group(); this.rocket.add(hull); // separate parts: hull + flame (Astra -> Tripo, legend-rocket-*)
      const r = new THREE.Mesh(new THREE.CylinderGeometry(0.45, 0.55, 3.4, 10), mat(0xdfe3ea)); r.rotation.z = Math.PI / 2; hull.add(r);
      const nose = new THREE.Mesh(new THREE.ConeGeometry(0.45, 0.9, 10), mat(0xd7262e)); nose.rotation.z = -Math.PI / 2; nose.position.x = 2.1; hull.add(nose);
      this.flame = new THREE.Group(); this.flame.position.x = -2.3; const fl = new THREE.Mesh(new THREE.ConeGeometry(0.35, 1.2, 8), glow(0x7af0ff)); fl.rotation.z = Math.PI / 2; this.flame.add(fl); this.rocket.add(this.flame);
      propInto(hull, 'legend-rocket-rocket', 4); propInto(this.flame, 'legend-rocket-flame', 1.4); this.float.add(this.rocket);
      this.bubbles = ['TO THE MOON!', 'FUNDING SECURED!', 'BETA AUTOPILOT!'].map((t) => { const s = textSprite(t, { bubble: true, size: 30, color: '#ff8aa0' }); s.scale.multiplyScalar(0.7); this.float.add(s); return s; });
    }
    if (this.lk === 'steam') { this.sign = textSprite('PART THREE: COMING SOON™', { size: 30, color: '#9fd4ff' }); this.sign.position.y = 6.2; this.float.add(this.sign); }
    for (const p of [...(this.drones || []), this.rocket, ...(this.bubbles || []), this.sign].filter(Boolean)) { const b = blobShadow(p === this.rocket ? 2 : 0.6, 0.35); obj.add(b); this.blobs.push([p, b]); }
    this.ring = astraDecal('ring-legend', 2.1, 0xff2346, 0.75); this.ring.material.toneMapped = false; // Astra legend ring (radius 1, scaled by r)
    this.ring.position.y = 0.06; this.ring.visible = false; obj.add(this.ring);
    this.bar = null;
  }
  // pop a joke banner / speech bubble above the boss
  pop(text, color = '#fff', bubble = false) {
    const s = textSprite(text, { color, bubble, size: 44 }); s.position.y = 6.6 + this.pops.length * 0.9; s.userData.life = 2.8; this.obj.add(s); this.pops.push(s);
  }
  onFx(f) {
    const C = { 'legend-banner': '#ffffff', 'legend-soon': '#9fd4ff', 'legend-sale': '#ff8aa0', 'legend-revive': '#ffffff', 'legend-interrupt': '#ff6b6b', 'legend-update': '#3fd6ff', 'legend-channel': '#3fd6ff', 'legend-bubble': f.good ? '#7cff9a' : '#ff9a5c', 'legend-fork': '#ff8aa0' };
    if (f.text && C[f.kind]) this.pop(f.text, C[f.kind], f.kind === 'legend-bubble');
    if (f.kind === 'legend-fake-death') this.pop('…', '#aaa');
    if (f.kind === 'legend-dive') this.dive = { x: f.x, z: f.z, r: f.r, t: 0, ms: f.ms };
  }
  update(u, dt, dead, body) {
    this.t += dt; const t = this.t, lg = u.lg || {};
    const air = dead ? 0 : (lg.air || 0) * (lg.dive ? 0.35 : 1); // swoops low while diving
    if (air) { body.position.y += air + Math.sin(t * 4.4) * 0.3 + Math.sin(t * 0.9) * 0.35; body.rotation.z += Math.sin(t * 1.3) * 0.06; body.rotation.x += Math.cos(t * 0.9) * 0.08; } // bob 0.3 m @0.7 Hz + slow swoop
    if (lg.fake) { body.rotation.x = -Math.PI / 2 * 0.9; body.position.y = 0.6; } // lying "dead"
    this.shadow.material.opacity = air ? 0.25 + 0.06 * Math.sin(t * 2.2) : 0.45; this.shadow.scale.setScalar(air ? 0.85 - 0.05 * Math.sin(t * 2.2) : 1);
    this.plate.position.y = 6.8 + air; this.float.visible = !dead;
    if (this.drones) this.drones.forEach((d, i) => { const a = t * 1.4 + (i / 3) * Math.PI * 2; d.position.set(Math.cos(a) * 3.1, 3.8 + Math.sin(t * 4 + i * 2) * 0.3, Math.sin(a) * 3.1); d.rotation.z = Math.sin(t * 4 + i) * 0.15; d.rotation.y = -a; });
    if (this.crown) { this.crown.rotation.z = -t * 4; this.crown.position.y = 4.95 + Math.sin(t * 4) * 0.25 + (lg.chan ? 0.4 : 0); }
    if (this.rocket) { this.rocket.position.set(0, body.position.y + 0.3, 0); this.rocket.rotation.y = 0; this.flame.scale.set(1, 0.8 + Math.random() * 0.5, 1);
      this.bubbles.forEach((s, i) => { const a = t * 0.8 + (i / 3) * Math.PI * 2; s.position.set(Math.cos(a) * 3.2, 5.8 + air + Math.sin(t * 3.5 + i * 2) * 0.3, Math.sin(a) * 3.2); }); }
    if (this.sign) { this.sign.position.y = 5.7 + Math.sin(t * 3.8) * 0.25; this.sign.material.opacity = 0.6 + 0.4 * Math.abs(Math.sin(t * 2)); }
    if (this.kind === 'legend-penguin-fork') { body.position.x += Math.sin(t * 1.7) * 0.6; body.position.z += Math.cos(t * 1.3) * 0.4; body.position.y += 1.0 + Math.sin(t * 4.2) * 0.3; this.shadow.scale.setScalar(0.7 - 0.06 * Math.sin(t * 4.2)); this.shadow.position.set(body.position.x, 0.04, body.position.z); } // forked copies drift + hover (ghostly)
    // Summer Sale radius / Update & Restart progress bar
    const r = lg.sale ? this.def.legend.saleR : lg.chan != null ? this.def.legend.updateR : 0;
    for (const [p, b] of this.blobs) { const h = Math.max(0.3, p.position.y); b.visible = !dead; b.position.set(p.position.x, 0.04, p.position.z); b.scale.setScalar(1 / (1 + h * 0.08)); b.material.opacity = b.userData.op / (1 + h * 0.15); }
    this.ring.visible = !!r && !dead; if (r) this.ring.scale.setScalar(r);
    if (lg.chan != null && !dead) {
      if (!this.bar) { this.bar = new THREE.Group(); const bg = new THREE.Mesh(new THREE.PlaneGeometry(3, 0.3), new THREE.MeshBasicMaterial({ color: 0x0a1028, depthTest: false })); const fg = new THREE.Mesh(new THREE.PlaneGeometry(3, 0.22), new THREE.MeshBasicMaterial({ color: 0x3fd6ff, depthTest: false, toneMapped: false })); fg.position.z = 0.01; this.bar.add(bg, fg); this.bar.fg = fg; bg.renderOrder = fg.renderOrder = 21; this.obj.add(this.bar); }
        if (!this.bar.plate) { const pl = new THREE.Mesh(new THREE.PlaneGeometry(3.6, 0.9), new THREE.MeshBasicMaterial({ map: astraTex('hp-plate'), color: 0xcfe6ff, transparent: true, depthTest: false, toneMapped: false })); pl.renderOrder = 22; pl.position.z = 0.02; this.bar.add(pl); this.bar.plate = pl; } // Astra RAM-strip frame plate
      this.bar.visible = true; this.bar.position.y = 6.1; this.bar.fg.scale.x = Math.max(0.01, lg.chan); this.bar.fg.position.x = -1.5 * (1 - lg.chan);
      this.bar.quaternion.copy(globalThis.__kaCamQ || this.bar.quaternion);
    } else if (this.bar) this.bar.visible = false;
    if (this.dive) { // dive telegraph ring on the ground (world spot -> local)
      const d = this.dive; d.t += dt * 1000;
      if (!d.mesh) { d.mesh = astraDecal('ring-danger', 2, 0xff3040, 0.85); d.mesh.material.toneMapped = false; /* Astra hazard-chevron dive warning */ this.obj.add(d.mesh); }
      this.obj.updateWorldMatrix(true, false); d.mesh.position.copy(this.obj.worldToLocal(new THREE.Vector3(d.x, 0.07, d.z))); d.mesh.scale.setScalar(d.r * Math.min(1, d.t / d.ms));
      if (d.t > d.ms + 200) { this.obj.remove(d.mesh); d.mesh.geometry.dispose(); this.dive = null; }
    }
    this.pops = this.pops.filter((s) => { s.userData.life -= dt; s.position.y += dt * 0.35; s.material.opacity = Math.min(1, s.userData.life); if (s.userData.life > 0) return true; this.obj.remove(s); s.material.map.dispose(); s.material.dispose(); return false; });
  }
}
