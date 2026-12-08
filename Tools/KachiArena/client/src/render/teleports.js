// Teleport pads (shared/src/teleports.js): data-stream portal rings with the official PC Worth logo glyph and a
// destination label. Placeholder ring art; loads models/props/teleport-pad.glb (Tripo) when it exists.
// Own-team pads glow in the team colour; enemy pads are dimmed. Your channel shows as a filling arc (snapshot tpCh).
import * as THREE from 'three';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { TELEPORTS, TP } from '@kachi/shared/src/teleports.js';
import { glbReady } from './parts.js';
import { assetUrl } from '../asset-url.js';

const COL = { A: 0xff3d45, B: 0x4d7bff };
function label(text, col) {
  const c = document.createElement('canvas'); c.width = 512; c.height = 96; const g = c.getContext('2d');
  g.fillStyle = 'rgba(8,14,34,0.8)'; g.beginPath(); g.roundRect(4, 4, 504, 88, 20); g.fill();
  g.strokeStyle = col; g.lineWidth = 4; g.stroke();
  g.fillStyle = '#ffffff'; g.font = '800 36px Montserrat, Arial, sans-serif'; g.textAlign = 'center'; g.textBaseline = 'middle'; g.fillText(text, 256, 50);
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace;
  const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: t, transparent: true, depthWrite: false })); s.scale.set(3.4, 0.64, 1); return s;
}
let glbP = null;
const loadGlb = () => (glbP ??= glbReady('teleport-pad')
  .then((ok) => (ok ? new Promise((res) => new GLTFLoader().load(assetUrl('models/props/teleport-pad.glb'), (g) => res(g.scene), undefined, () => res(null))) : null))
  .catch(() => null));

export class TeleportWorld {
  constructor(scene) {
    this.group = new THREE.Group(); scene.add(this.group); this.pads = [];
    const logo = new THREE.TextureLoader().load(assetUrl('brand/logo_pc_worth_v2.png')); logo.colorSpace = THREE.SRGBColorSpace;
    const ringG = new THREE.TorusGeometry(TP.padR, 0.08, 6, 40), discG = new THREE.CircleGeometry(TP.padR * 0.92, 32), beamG = new THREE.BoxGeometry(0.05, 1.6, 0.05), logoG = new THREE.PlaneGeometry(1.3, 0.55);
    const logoM = new THREE.MeshBasicMaterial({ map: logo, transparent: true, depthWrite: false });
    for (const p of TELEPORTS) {
      const col = COL[p.team], root = new THREE.Group(); root.position.set(p.x, 0.04, p.z);
      const ring = new THREE.Mesh(ringG, new THREE.MeshBasicMaterial({ color: col })); ring.rotation.x = -Math.PI / 2;
      const disc = new THREE.Mesh(discG, new THREE.MeshBasicMaterial({ color: col, transparent: true, opacity: 0.22, blending: THREE.AdditiveBlending, depthWrite: false })); disc.rotation.x = -Math.PI / 2;
      const glyph = new THREE.Mesh(logoG, logoM); glyph.rotation.x = -Math.PI / 2; glyph.position.y = 0.02;
      const beams = new THREE.Group(), bm = new THREE.MeshBasicMaterial({ color: 0x9fefff, transparent: true, opacity: 0.55, blending: THREE.AdditiveBlending, depthWrite: false });
      for (let i = 0; i < 6; i++) { const b = new THREE.Mesh(beamG, bm); const a = i / 6 * Math.PI * 2; b.position.set(Math.cos(a) * TP.padR * 0.8, 0.8, Math.sin(a) * TP.padR * 0.8); beams.add(b); }
      const lab = label((p.kind === 'base' ? '> ' : '< ') + p.name, p.team === 'A' ? '#ff3d45' : '#4d7bff'); lab.position.y = 2.3;
      root.add(ring, disc, glyph, beams, lab); this.group.add(root);
      this.pads.push({ p, root, ring, disc, beams, lab, arc: null });
    }
    loadGlb().then((m) => { if (m) for (const d of this.pads) { const c = m.clone(); d.root.add(c); d.ring.visible = false; } });
    this.t = 0;
  }
  update(dt, me) {
    this.t += dt;
    for (const d of this.pads) {
      const own = me && me.team === d.p.team;
      d.beams.rotation.y = this.t * (own ? 1.2 : 0.4);
      d.beams.children.forEach((b, i) => { b.position.y = 0.3 + ((this.t * 1.5 + i / 6) % 1) * 1.4; });
      d.disc.material.opacity = own ? 0.2 + 0.08 * Math.sin(this.t * 3) : 0.06;
      d.lab.visible = !me || own; // enemies' pads are useless to you: no label clutter
      const ch = own && me.tpCh != null && Math.hypot(me.x - d.p.x, me.z - d.p.z) <= TP.padR + 0.3 ? me.tpCh : null;
      if (ch != null) {
        if (d.arc) { d.root.remove(d.arc); d.arc.geometry.dispose(); d.arc.material.dispose(); }
        d.arc = new THREE.Mesh(new THREE.RingGeometry(TP.padR + 0.15, TP.padR + 0.35, 40, 1, Math.PI / 2, Math.max(0.01, ch) * Math.PI * 2), new THREE.MeshBasicMaterial({ color: 0xffffff, side: THREE.DoubleSide }));
        d.arc.rotation.x = -Math.PI / 2; d.arc.position.y = 0.03; d.root.add(d.arc);
      } else if (d.arc) { d.root.remove(d.arc); d.arc.geometry.dispose(); d.arc.material.dispose(); d.arc = null; }
    }
  }
}
