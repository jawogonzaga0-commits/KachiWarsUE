// Shop NPCs (shared/src/shops.js) + dropped items on the ground (snapshot `ground`). Simple low-poly vendors with
// name tags and a floating shop sign; ground items glow (legendary = larger pulsing crimson/violet beacon). No yellow/gold.
import * as THREE from 'three';
import { astraTex } from './astrafx.js';
import { assemble, loadSpec, partReady } from './parts.js';
import { blobShadow } from './legends.js';
import { SHOPS } from '@kachi/shared/src/shops.js';
import { ITEMS } from '@kachi/shared/src/items.js';
import { makeChest, animChest, chestTier, chestWarmObjs } from './lootchest.js';
import { GLTFLoader } from 'three/examples/jsm/loaders/GLTFLoader.js';
import { NPC_LINES, NPC_VOICE } from './npclines.js';
import { assetUrl } from '../asset-url.js';

// NPC art (Astra concept -> Tripo, client/public/models/npcs/<file>.glb); capsule placeholder until/unless it loads.
const NPC_FILE = { consumables: 'npc-mika', parts: 'npc-jun', recipes: 'npc-ate', tier3: 'npc-rico', tier4: 'npc-lola', outside: 'npc-paco' };
const loader = new GLTFLoader(), npcCache = {};
const loadNpc = (f) => (npcCache[f] ??= new Promise((res) => loader.load(assetUrl(`models/npcs/${f}.glb`), res, undefined, () => res(null))));
let logoMat = null; // official PC Worth logo, applied as a chest decal (never AI-drawn)
const logo = () => (logoMat ??= new THREE.MeshBasicMaterial({ map: new THREE.TextureLoader().load(assetUrl('brand/logo_pc_worth_v2.png')), transparent: true, depthWrite: false }));

const TEAM = { A: 0xd7262e, B: 0x2f5bd6, null: 0x8a4dff };
const PLATE = Object.assign(new Image(), { src: assetUrl('fx/astra/tag-plate.webp') });
function tag(lines, w = 512, h = 128) {
  const c = document.createElement('canvas'); c.width = w; c.height = h; const g = c.getContext('2d');
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace;
  const draw = () => { g.clearRect(0, 0, w, h);
    if (PLATE.complete && PLATE.naturalWidth) g.drawImage(PLATE, 0, 0, w, h); // Astra nameplate frame (fx/astra/tag-plate.webp)
    else { g.fillStyle = 'rgba(8,14,34,0.82)'; g.beginPath(); g.roundRect(4, 4, w - 8, h - 8, 22); g.fill(); g.strokeStyle = '#3fd6ff'; g.lineWidth = 4; g.stroke(); }
  g.textAlign = 'center'; g.fillStyle = '#ffffff'; g.font = '900 44px Montserrat, Arial, sans-serif'; g.fillText(lines[0], w / 2, 56);
  g.fillStyle = '#9fdcff'; g.font = '700 32px Montserrat, Arial, sans-serif'; g.fillText(lines[1] || '', w / 2, 100); t.needsUpdate = true; };
  draw(); if (!PLATE.complete) PLATE.addEventListener('load', draw, { once: true });
  const sp = new THREE.Sprite(new THREE.SpriteMaterial({ map: t, transparent: true, depthWrite: false })); sp.scale.set(3.2, 0.8, 1); return sp;
}
function cartIcon() {
  const c = document.createElement('canvas'); c.width = c.height = 128; const g = c.getContext('2d');
  g.fillStyle = '#d7262e'; g.beginPath(); g.arc(64, 64, 58, 0, 7); g.fill(); g.strokeStyle = '#fff'; g.lineWidth = 8; g.stroke();
  g.strokeStyle = '#fff'; g.lineWidth = 9; g.lineJoin = 'round'; g.beginPath(); g.moveTo(28, 40); g.lineTo(40, 40); g.lineTo(50, 80); g.lineTo(92, 80); g.lineTo(100, 50); g.lineTo(44, 50); g.stroke();
  g.fillStyle = '#fff'; g.beginPath(); g.arc(54, 96, 7, 0, 7); g.arc(88, 96, 7, 0, 7); g.fill();
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace;
  const sp = new THREE.Sprite(new THREE.SpriteMaterial({ map: t, transparent: true, depthWrite: false })); sp.scale.set(1.1, 1.1, 1); return sp;
}

// ---- NPC life (code-driven on static GLBs until Tripo rigs land): shared low-poly prop/FX materials (Quality.prewarm).
const PM = {};
const pm = () => (PM.skin ??= (Object.assign(PM, {
  skin: new THREE.MeshStandardMaterial({ color: 0xf1d2c0, roughness: 0.7 }), dark: new THREE.MeshStandardMaterial({ color: 0x1b1f2b, roughness: 0.45, metalness: 0.4 }),
  cyan: new THREE.MeshBasicMaterial({ color: 0x3fd6ff }), white: new THREE.MeshStandardMaterial({ color: 0xf2f4f8, roughness: 0.8 }), red: new THREE.MeshStandardMaterial({ color: 0xd7262e, roughness: 0.6 }),
  kraft: new THREE.MeshStandardMaterial({ color: 0x9a7b5a, roughness: 0.9 }), screen: new THREE.MeshBasicMaterial({ color: 0x2f6bff }),
  spark: new THREE.MeshBasicMaterial({ color: 0x9fefff, transparent: true, blending: THREE.AdditiveBlending, depthWrite: false }),
})).skin, PM);
const box = (w, h, d, m) => new THREE.Mesh(new THREE.BoxGeometry(w, h, d), m);
// Per-NPC idle props (front = +z of the figure, hand height ~1.05 m).
function swapProp(o, asset) {
  loadSpec(asset).then((spec) => { const p = spec?.parts?.[0]; if (!p?.ready) return;
    partReady(`${asset}-${p.name}`).then((ok) => { if (!ok) return;
      o.traverse((m) => { if (m.isMesh) { m.material = m.material.clone(); m.material.visible = false; } }); // hide the code shape, keep its node (animated by name)
      const a = assemble(asset); a.position.y = -(p.height || 0.1) / 2; o.add(a); }); });
}
function makeProp(name) {
  const M = pm(), g = new THREE.Group();
  if (name === 'mika') { const cup = new THREE.Mesh(new THREE.CylinderGeometry(0.06, 0.05, 0.16, 10), M.red); cup.name = 'cup'; const rag = box(0.22, 0.03, 0.14, M.white); rag.name = 'rag'; g.add(cup, rag); }
  if (name === 'jun') { const gpu = box(0.42, 0.1, 0.18, M.dark), fan = new THREE.Mesh(new THREE.CylinderGeometry(0.06, 0.06, 0.02, 12), M.cyan); fan.rotation.x = Math.PI / 2; fan.position.set(-0.1, 0, 0.1); const f2 = fan.clone(); f2.position.x = 0.1; gpu.add(fan, f2); gpu.name = 'gpu'; g.add(gpu); }
  if (name === 'ate') { const mon = box(0.5, 0.32, 0.04, M.dark), scr = new THREE.Mesh(new THREE.PlaneGeometry(0.44, 0.26), M.screen); scr.position.z = 0.025; scr.rotation.y = Math.PI; scr.position.z = -0.025; mon.add(scr); const st = box(0.06, 0.2, 0.06, M.dark); st.position.y = -0.24; mon.add(st); mon.name = 'mon'; const kb = box(0.36, 0.03, 0.12, M.dark); kb.name = 'kb'; g.add(mon, kb); }
  if (name === 'lola') { const c = box(0.18, 0.03, 0.18, M.cyan); c.name = 'cloth'; g.add(c); }
  if (name === 'rico') { const sd = new THREE.Group(), h = new THREE.Mesh(new THREE.CylinderGeometry(0.035, 0.035, 0.12, 8), M.red), sh = new THREE.Mesh(new THREE.CylinderGeometry(0.01, 0.01, 0.14, 6), M.white); sh.position.y = 0.13; sd.add(h, sh); sd.name = 'sd'; g.add(sd); }
  if (name === 'paco') { for (let i = 0; i < 3; i++) { const b = box(0.2, 0.14, 0.2, M.kraft); b.position.set(0.32, 0.07 + i * 0.145, 0.1); b.rotation.y = i * 0.3; b.name = 'crate' + i; g.add(b); } }
  const hand = new THREE.Group(), palm = new THREE.Mesh(new THREE.SphereGeometry(0.085, 10, 8), M.skin), thumb = new THREE.Mesh(new THREE.CapsuleGeometry(0.025, 0.07, 3, 6), M.skin);
  thumb.position.set(0, 0.1, 0); hand.add(palm, thumb); hand.name = 'hand'; hand.visible = false; g.add(hand);
  // Astra -> Tripo idle props (docs/TRIPO-QUEUE.md npc-*): swap in once the GLB is marked ready, code shapes until then
  for (const [obj, asset] of [['cup', 'npc-snack-cup'], ['rag', 'npc-rag'], ['cloth', 'npc-rag'], ['gpu', 'npc-gpu'], ['mon', 'npc-monitor'], ['sd', 'npc-screwdriver'], ['kb', 'npc-keyboard'], ['crate0', 'npc-crate'], ['crate1', 'npc-crate'], ['crate2', 'npc-crate'], ['hand', 'npc-hand']]) { const o = g.getObjectByName(obj); if (o) swapProp(o, asset); }
  return g;
}
const IDLE = { mika: ['wipe', 'sip'], jun: ['inspect'], ate: ['type'], lola: ['polish'], rico: ['screw'], paco: ['count'] };
const REACT = { mika: 'clap', jun: 'thumbs', ate: 'nod', lola: 'clap', rico: 'thumbs', paco: 'hop' };
function bubble() {
  const c = document.createElement('canvas'); c.width = 640; c.height = 170; const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace;
  const sp = new THREE.Sprite(new THREE.SpriteMaterial({ map: t, transparent: true, depthWrite: false, depthTest: false })); sp.scale.set(3.6, 0.96, 1); sp.renderOrder = 20; sp.visible = false;
  sp.userData.draw = (text) => {
    const g = c.getContext('2d'); g.clearRect(0, 0, 640, 170); g.font = '800 38px Montserrat, Arial, sans-serif';
    const words = text.split(' '), lines = ['']; for (const w of words) { const tl = (lines.at(-1) + ' ' + w).trim(); if (g.measureText(tl).width > 560 && lines.at(-1)) lines.push(w); else lines[lines.length - 1] = tl; }
    const h = lines.length > 1 ? 128 : 84, y0 = (150 - h) / 2;
    g.fillStyle = 'rgba(10,22,58,0.94)'; g.beginPath(); g.roundRect(8, y0, 624, h, 30); g.fill(); g.strokeStyle = '#3fd6ff'; g.lineWidth = 5; g.stroke();
    g.fillStyle = 'rgba(10,22,58,0.94)'; g.beginPath(); g.moveTo(300, y0 + h - 2); g.lineTo(320, 166); g.lineTo(344, y0 + h - 2); g.fill(); g.beginPath(); g.moveTo(300, y0 + h); g.lineTo(320, 166); g.lineTo(344, y0 + h); g.stroke();
    g.fillStyle = '#ffffff'; g.textAlign = 'center'; g.textBaseline = 'middle'; lines.slice(0, 2).forEach((l, i) => g.fillText(l, 320, y0 + h / 2 + (lines.length > 1 ? (i - 0.5) * 46 : 0)));
    t.needsUpdate = true;
  };
  return sp;
}
const rnd = (a) => a[Math.floor(Math.random() * a.length)];
const ease = (p) => Math.sin(Math.min(1, Math.max(0, p)) * Math.PI); // 0 -> 1 -> 0

export class ShopWorld {
  constructor(scene) {
    this.scene = scene; this.npcs = []; this.items = new Map(); this.t = 0; this.needMat = [new THREE.MeshBasicMaterial({ color: 0x3fd6ff }), new THREE.MeshBasicMaterial({ color: 0xb06bff })];
    for (const s of SHOPS) {
      const g = new THREE.Group(), col = TEAM[s.team];
      const body = new THREE.Mesh(new THREE.CapsuleGeometry(0.42, 0.8, 4, 10), new THREE.MeshStandardMaterial({ color: col, roughness: 0.6 }));
      body.position.y = 0.85; body.castShadow = true;
      const head = new THREE.Mesh(new THREE.SphereGeometry(0.34, 14, 10), new THREE.MeshStandardMaterial({ color: 0xf1d2c0, roughness: 0.7 }));
      head.position.y = 1.75;
      const cap = new THREE.Mesh(new THREE.CylinderGeometry(0.36, 0.36, 0.14, 14), new THREE.MeshStandardMaterial({ color: 0x0d1b3d }));
      cap.position.y = 2.02;
      // Astra -> Tripo counter (render/parts.js, models/props/parts/shop-counter.json); box + team-colour strip = fallback
      const counter = assemble('shop-counter', { counter: () => { const f = new THREE.Group(), b = new THREE.Mesh(new THREE.BoxGeometry(1.9, 0.9, 0.7), new THREE.MeshStandardMaterial({ color: 0x1b1f2b, roughness: 0.4, metalness: 0.3 })); b.position.y = 0.45;
        const st = new THREE.Mesh(new THREE.BoxGeometry(1.92, 0.08, 0.72), new THREE.MeshBasicMaterial({ color: new THREE.Color(s.color) })); st.position.y = 0.92; f.add(b, st); return f; } });
      const ang = Math.atan2(60 - s.x, 60 - s.z); counter.position.set(Math.sin(ang) * 0.9, 0, Math.cos(ang) * 0.9); counter.rotation.y = ang;
      const strip = new THREE.Group();
      const name = tag([s.npc, s.name]); name.position.y = 2.7;
      const icon = cartIcon(); icon.position.y = 3.6; icon.scale.set(0.8, 0.8, 1);
      g.add(body, head, cap, counter, strip, name, icon); g.position.set(s.x, 0, s.z); g.rotation.y = 0;
      const need = [0, 1].map((i) => { const m = assemble('need-marker', { marker: () => { const c = new THREE.Mesh(new THREE.ConeGeometry(0.35, 0.7, 4), this.needMat[i]); c.rotation.x = Math.PI; return c; } }, { tint: this.needMat[i].color }); m.visible = false; g.add(m); return m; }); // Astra cursor marker (spins + bobs via parts.js)
      const who = NPC_VOICE[s.kind] || 'mika', prop = makeProp(who), bub = bubble(); bub.position.y = 4.0; g.add(bub); // bubble sits above the name plate (2.7) with a gap
      const sparks = Array.from({ length: 8 }, () => { const m = new THREE.Mesh(new THREE.OctahedronGeometry(0.07), pm().spark); m.visible = false; g.add(m); return m; });
      const npc = { s, g, icon, need, figure: null, base: [body, head, cap], face: Math.atan2(60 - s.x, 60 - s.z), wave: 0, nod: 0, who, prop, bub, bubT: 0, sparks, sparkT: 0,
        act: null, actT: 0, actNext: 3 + Math.random() * 5, talkT: 0, react: null, reactT: 0, engaged: false, ph: Math.random() * 6 };
      scene.add(g); this.npcs.push(npc);
      const f = NPC_FILE[s.kind];
      if (f) loadNpc(f).then((gltf) => {
        if (!gltf) return;
        const m = gltf.scene.clone(true), box = new THREE.Box3().setFromObject(m), h = box.max.y - box.min.y || 1, k = 2.1 / h;
        m.scale.setScalar(k); m.position.y = -box.min.y * k; m.traverse((o) => { if (o.isMesh) o.castShadow = true; });
        const fig = new THREE.Group(), pose = new THREE.Group(); pose.add(m); fig.add(pose);
        const d = new THREE.Mesh(new THREE.PlaneGeometry(0.34, 0.12), logo()); d.position.set(0, 1.42, 0.27); pose.add(d); // logo decal on the uniform
        for (const o of npc.base) g.remove(o);
        fig.add(prop); g.add(fig); npc.figure = fig; npc.pose = pose;
      });
    }
  }
  // Cyan marker over vendors that sell something the pinned goal needs (own team / neutral only).
  markNeeded(kinds, team) { for (const n of this.npcs) { let set = ((!n.s.team || n.s.team === team) && kinds?.get?.(n.s.kind)) || null; if (set && typeof set.has !== 'function') set = new Set(Array.isArray(set) ? set : [set]); const both = set && set.size > 1; n.need.forEach((m, i) => { m.visible = !!set?.has(i); m.position.x = both ? (i ? 0.45 : -0.45) : 0; }); } }
  // Ground-plane point -> shop within 2.2 m (click / right-click).
  shopAt(p) { let best = null, bd = 2.2; for (const { s } of this.npcs) { const d = Math.hypot(s.x - p.x, s.z - p.z); if (d < bd) { bd = d; best = s; } } return best; }
  itemAt(p, ground) { let best = null, bd = 1.6; for (const it of ground || []) { const d = Math.hypot(it.x - p.x, it.z - p.z); if (d < bd) { bd = d; best = it; } } return best; }
  // ---- NPC life hooks (main.js): open shop -> talk; buy -> approval; sell -> "bibilhin ko"; walk away -> "balik ka".
  find(shopId) { return this.npcs.find((n) => n.s.id === shopId) || this.npcs.find((n) => n.wasNear); }
  say(n, pool, voice = true) {
    const l = rnd(NPC_LINES[n.who]?.[pool] || [{ t: '...' }]);
    n.bub.userData.draw(l.t); n.bub.visible = true; n.bubT = Math.min(3, 1.6 + l.t.length * 0.035);
    if (voice && l.v) globalThis.kaNpcVoice?.(n.who, l.v, n.s.x, n.s.z);
  }
  talk(shopId) { const n = this.find(shopId); if (!n) return; n.engaged = true; n.talkT = 2.2; n.act = null; this.say(n, 'hi'); }
  nod(shopId) { const n = this.find(shopId); if (!n) return; n.engaged = true; n.react = REACT[n.who]; n.reactT = 1.4; n.act = null; n.nod = 0.6; this.say(n, 'buy'); this.sparkle(n); }
  sold(shopId) { const n = this.find(shopId); if (!n) return; n.engaged = true; n.react = 'nod'; n.reactT = 1.0; n.talkT = 1.2; n.act = null; this.say(n, 'sell'); }
  sparkle(n) { n.sparkT = 0.9; n.sparks.forEach((m, i) => { const a = (i / n.sparks.length) * Math.PI * 2; m.userData.v = [Math.sin(a) * 1.2, 2 + Math.random() * 1.2, Math.cos(a) * 1.2]; m.position.set(0, 1.6, 0); m.visible = true; }); }
  prewarmObjs() { return [...chestWarmObjs(), ...this.npcPrewarm()]; }
  npcPrewarm() { return Object.values(NPC_VOICE).map((w) => { const p = makeProp(w); p.traverse((o) => { o.visible = true; }); const sp = new THREE.Mesh(new THREE.OctahedronGeometry(0.07), pm().spark); p.add(sp); return p; }); }
  animate(n, T, dy) {
    const fig = n.figure, pose = n.pose, P = n.prop, hand = P.getObjectByName('hand'), ph = n.ph;
    fig.rotation.set(0, n.yaw, 0); fig.position.set(0, 0, 0);
    // base life: breathing, weight shift, look-lag lean into the turn
    let px = Math.sin(T * 0.55 + ph) * 0.035, py = 0, rx = 0, rz = Math.sin(T * 0.55 + ph) * 0.03 - dy * 0.15, ry = 0, sy = 1 + Math.sin(T * 1.8 + ph) * 0.018;
    hand.visible = false;
    for (const o of P.children) if (o.name !== 'hand' && !/^crate|^mon|^kb/.test(o.name)) o.visible = false;
    const show = (nm) => { const o = P.getObjectByName(nm); if (o) o.visible = true; return o; };
    if (n.who === 'ate') { const mon = show('mon'), kb = show('kb'); mon.position.set(0.35, 1.15, 0.55); mon.rotation.y = -0.4; kb.position.set(0, 0.93, 0.45); } // desk monitor stays out
    const a = n.act, p = n.actT / 2.6, e = ease(p);
    if (a === 'wipe') { rx += 0.18 * e; const r = show('rag'); r.position.set(Math.sin(n.actT * 9) * 0.3, 0.93, 0.5); }
    if (a === 'sip') { const c = show('cup'), k = ease(p * 1.2); c.position.set(0.12, 1.05 + k * 0.55, 0.3 - k * 0.05); c.rotation.x = -k * 0.9; rx -= 0.12 * k; }
    if (a === 'inspect') { rx += 0.12 * e; const gp = show('gpu'); gp.position.set(0, 1.15 + e * 0.15, 0.42); gp.rotation.set(e * 0.6, Math.sin(n.actT * 2) * 0.8, Math.sin(n.actT * 3) * 0.2); ry += Math.sin(n.actT * 2) * 0.12; }
    if (a === 'type') { rx += 0.1 * e; py += Math.abs(Math.sin(n.actT * 22)) * 0.012 * e; ry += 0.25 * e; }
    if (a === 'polish') { rx += 0.2 * e; const c = show('cloth'); c.position.set(Math.cos(n.actT * 7) * 0.2, 0.95 + Math.sin(n.actT * 7) * 0.04, 0.5 + Math.sin(n.actT * 7) * 0.12); rz += Math.cos(n.actT * 7) * 0.04; }
    if (a === 'screw') { rx += 0.16 * e; const sd = show('sd'); sd.position.set(0.05, 1.0, 0.48); sd.rotation.set(Math.PI / 2, n.actT * 14, 0); ry += Math.sin(n.actT * 14) * 0.04; }
    if (a === 'count') { const i = Math.min(2, Math.floor(p * 4)); rx += 0.14 * Math.abs(Math.sin(n.actT * 4.8)); ry -= 0.5 * e; px += 0.06 * e; const cr = P.getObjectByName('crate' + i); if (cr) cr.position.y = 0.07 + i * 0.145 + Math.abs(Math.sin(n.actT * 4.8)) * 0.05; }
    if (n.wave > 0) { const w = n.wave / 1.3; hand.visible = true; hand.position.set(0.42, 1.95 + Math.sin(w * Math.PI) * 0.05, 0.15); hand.rotation.set(0, 0, Math.sin(T * 14) * 0.6); rz += Math.sin(T * 14) * 0.03 - 0.06; py += Math.abs(Math.sin(n.wave * 6)) * 0.06; }
    if (n.talkT > 0) { const k = Math.min(1, n.talkT * 2); py += Math.abs(Math.sin(T * 9)) * 0.04 * k; rx += Math.sin(T * 9) * 0.04 * k; ry += Math.sin(T * 3.3) * 0.12 * k; hand.visible = true; hand.position.set(0.32 + Math.sin(T * 5) * 0.08, 1.25 + Math.abs(Math.sin(T * 4.5)) * 0.18, 0.42); hand.rotation.set(0, 0, 1.2); }
    if (n.reactT > 0) {
      const r = n.react, q = 1 - n.reactT / 1.4;
      if (r === 'thumbs') { hand.visible = true; hand.position.set(0.3, 1.45 + ease(q) * 0.2, 0.45); hand.rotation.set(0, 0, 0); rx -= 0.08 * ease(q); py += ease(q) * 0.05; }
      if (r === 'clap') { hand.visible = true; hand.position.set(Math.abs(Math.sin(T * 16)) * 0.14, 1.35, 0.45); hand.rotation.set(0, 0, 1.4); py += Math.abs(Math.sin(T * 8)) * 0.07; }
      if (r === 'hop') { py += Math.abs(Math.sin(q * Math.PI * 3)) * 0.22; rz += Math.sin(q * Math.PI * 6) * 0.08; hand.visible = true; hand.position.set(0.42, 2.0, 0.15); }
      if (r === 'nod') rx += Math.sin(q * Math.PI * 4) * 0.16;
    }
    pose.position.set(px, py, 0); pose.rotation.set(rx, ry, rz); pose.scale.set(1, sy, 1);
  }
  update(dt, ground, me, units) {
    this.t += dt; const T = this.t;
    for (const n of this.npcs) {
      n.icon.position.y = 3.6 + Math.sin(T * 2 + n.s.x) * 0.12;
      const f = n.figure || n.base[0]; if (!f) continue;
      const dMe = me ? Math.hypot(me.x - n.s.x, me.z - n.s.z) : 99;
      const near = me && me.hp > 0 && (!n.s.team || n.s.team === me.team) && dMe < 8;
      if (near && !n.wasNear) { n.wave = 1.3; if (!n.bub.visible) this.say(n, 'hi', false); } // greet (bubble only) when the local player walks up
      if (!near && n.wasNear && n.engaged) { this.say(n, 'bye'); n.wave = 1.0; n.engaged = false; } // walked away after shopping
      n.wasNear = near;
      for (const k of ['wave', 'nod', 'talkT', 'reactT', 'bubT', 'sparkT']) n[k] = Math.max(0, n[k] - dt);
      if (n.bubT <= 0) n.bub.visible = false;
      n.bub.position.y = 4.0 + (n.bubT > 0 ? Math.min(0.15, (3 - n.bubT) * 0.6) : 0); n.icon.visible = !n.bub.visible;
      if (n.sparkT > 0) for (const m of n.sparks) { const v = m.userData.v; if (!v) continue; m.position.x += v[0] * dt; m.position.y += v[1] * dt; m.position.z += v[2] * dt; v[1] -= 3 * dt; m.rotation.y += dt * 8; m.scale.setScalar(n.sparkT / 0.9 + 0.2); }
      else if (n.sparks[0].visible) n.sparks.forEach((m) => (m.visible = false));
      // track the nearest hero within 10 m (local player first when engaged)
      let tgt = near ? me : null;
      if (!tgt && units) { let bd = 10; for (const u of units) { if (!u.heroId || u.hp <= 0) continue; const d = Math.hypot(u.x - n.s.x, u.z - n.s.z); if (d < bd) { bd = d; tgt = u; } } }
      const want = tgt ? Math.atan2(tgt.x - n.s.x, tgt.z - n.s.z) : n.face + Math.sin(T * 0.23 + n.ph) * 0.35; // idle: look around the shop
      let dy = want - (n.yaw ?? n.face); dy = Math.atan2(Math.sin(dy), Math.cos(dy)); n.yaw = (n.yaw ?? n.face) + dy * Math.min(1, dt * (tgt ? 4 : 1.2));
      if (!n.figure) continue;
      // idle actions (personality) when nobody is being served
      if (!n.act && !n.talkT && !n.reactT && !n.wave && (n.actNext -= dt) <= 0) { n.act = rnd(IDLE[n.who] || ['look']); n.actT = 0; }
      if (n.act) { n.actT += dt; if (n.actT > 2.6) { n.act = null; n.actNext = 5 + Math.random() * 6; } }
      this.animate(n, T, dy);
      for (const m of n.need) if (m.visible) m.tick(dt);
    }
    const seen = new Set();
    for (const it of ground || []) {
      seen.add(it.gid);
      let o = this.items.get(it.gid);
      if (!o) {
        const legend = !!it.legend, c = makeChest(chestTier(it)), g = c.g;
        if (legend) { const beam = new THREE.Mesh(new THREE.CylinderGeometry(0.2, 0.35, 8, 12, 1, true), new THREE.MeshBasicMaterial({ map: astraTex('beam-column'), color: 0xff2346, transparent: true, opacity: 0.45, side: THREE.DoubleSide, blending: THREE.AdditiveBlending, depthWrite: false })); beam.position.y = 4; g.add(beam); }
        const label = tag([ITEMS[it.item]?.name || it.item, legend ? 'LEGENDARY · right-click to pick up' : it.rarity ? `${it.rarity.toUpperCase()} BOSS COMPONENT · right-click` : 'right-click to pick up'], 512, 128); label.scale.set(3, 0.75, 1); label.position.y = 1.9 / g.scale.x; c.label = label; g.add(label);
        this.scene.add(g); o = c; this.items.set(it.gid, o);
      }
      o.g.position.set(it.x, 0, it.z); animChest(o, this.t, dt);
    }
    for (const [gid, o] of this.items) if (!seen.has(gid)) { // picked up: pop the lid, fly the item to the nearest hero, then fade
      this.items.delete(gid); o.open = 0; o.label.visible = false; let bd = 6; o.to = null;
      for (const u of units || []) { if (!u.heroId || u.hp <= 0) continue; const d = Math.hypot(u.x - o.g.position.x, u.z - o.g.position.z); if (d < bd) { bd = d; o.to = u; } }
      (this.opening ??= []).push(o);
    }
    if (this.opening?.length) this.opening = this.opening.filter((o) => animChest(o, this.t, dt, o.to) || (this.scene.remove(o.g), false));
  }
}
