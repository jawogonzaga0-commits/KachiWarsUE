// Painted city ground: one albedo canvas (streets, sidewalks, parks, plazas) + one emissive
// "light" canvas (street-lamp pools, neon spill). Also feeds the minimap.
import * as THREE from 'three';
import { STREETS, RING, BLOCKS, LAMPS, M, rng, SCREEN, streetDist } from './layout.js';
import { BASES, BASE_RADIUS } from '@kachi/shared/src/constants.js';
import { CAMPS, LEGENDS } from '@kachi/shared/src/creeps.js';
import { assetUrl } from '../../asset-url.js';

export const G0 = -10, GSPAN = 140;           // ground canvas covers world -10..130
const S = 4096, K = S / GSPAN;
const P = (v) => (v - G0) * K;
export let minimapCanvas = null;

function tile(size, draw) {
  const c = document.createElement('canvas'); c.width = c.height = size;
  draw(c.getContext('2d'), size); return c;
}
function speckle(g, n, size, cols, r, a = 1) {
  const R = rng(n);
  for (let i = 0; i < n; i++) { g.globalAlpha = a * (0.3 + R() * 0.7); g.fillStyle = cols[(R() * cols.length) | 0]; g.fillRect(R() * size, R() * size, r * (0.5 + R()), r * (0.5 + R())); }
  g.globalAlpha = 1;
}
const U = Math.round(K); // ~29px per world unit
const PAT = {
  asphalt: tile(U * 8, (g, s) => { g.fillStyle = '#2b2e35'; g.fillRect(0, 0, s, s); speckle(g, 5000, s, ['#3a3e47', '#1f2127', '#454a54'], 2); }),
  worn: tile(U * 8, (g, s) => { g.fillStyle = '#33343a'; g.fillRect(0, 0, s, s); speckle(g, 4000, s, ['#40424a', '#26272c', '#4c4a48'], 2.5); }),
  walk: tile(U * 4, (g, s) => {
    g.fillStyle = '#6f727a'; g.fillRect(0, 0, s, s); const R = rng(5);
    for (let y = 0; y < 2; y++) for (let x = 0; x < 2; x++) { g.fillStyle = `rgba(${R() < 0.5 ? '255,255,255' : '0,0,0'},${R() * 0.06})`; g.fillRect(x * s / 2, y * s / 2, s / 2, s / 2); }
    speckle(g, 900, s, ['#7d8088', '#62656c'], 1.5);
    g.strokeStyle = '#4f5259'; g.lineWidth = 2; g.strokeRect(1, 1, s / 2 - 2, s / 2 - 2); g.strokeRect(s / 2 + 1, 1, s / 2 - 2, s / 2 - 2); g.strokeRect(1, s / 2 + 1, s - 2, s / 2 - 2);
  }),
  pavers: tile(U * 8, (g, s) => {
    const R = rng(11), t = s / 16;
    for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) {
      const l = 47 + R() * 6; g.fillStyle = `hsl(${215 + R() * 15},7%,${l}%)`;
      g.fillRect(x * t + 0.8, y * t + 0.8, t - 1.6, t - 1.6);
    }
    g.globalCompositeOperation = 'destination-over'; g.fillStyle = '#5a5d64'; g.fillRect(0, 0, s, s); g.globalCompositeOperation = 'source-over';
    speckle(g, 1500, s, ['#00000020', '#ffffff18'], 2);
  }),
  warmPavers: tile(U * 8, (g, s) => {
    const R = rng(21), t = s / 8;
    for (let y = 0; y < 16; y++) for (let x = -1; x < 8; x++) {
      g.fillStyle = `hsl(${18 + R() * 14},10%,${44 + R() * 10}%)`;
      g.fillRect(x * t + (y % 2) * t / 2 + 1.5, y * t / 2 + 1.5, t - 3, t / 2 - 3);
    }
    g.globalCompositeOperation = 'destination-over'; g.fillStyle = '#35302e'; g.fillRect(0, 0, s, s); g.globalCompositeOperation = 'source-over';
  }),
  grass: tile(U * 8, (g, s) => { g.fillStyle = '#35602f'; g.fillRect(0, 0, s, s); speckle(g, 9000, s, ['#2a5126', '#427538', '#3b6a33', '#4f7f3e'], 3); }),
  dirt: tile(U * 8, (g, s) => { g.fillStyle = '#5e5044'; g.fillRect(0, 0, s, s); speckle(g, 7000, s, ['#6e5f50', '#4b4037', '#7b7065', '#3e352e'], 3.5); }),
  slab: tile(U * 6, (g, s) => {
    g.fillStyle = '#7b7f86'; g.fillRect(0, 0, s, s); speckle(g, 1500, s, ['#888c93', '#6a6e75'], 2);
    g.strokeStyle = '#55585e'; g.lineWidth = 3; g.strokeRect(0, 0, s, s);
  }),
};
const pat = (g, name) => g.createPattern(PAT[name], 'repeat');

function rect(g, fill, x0, z0, x1, z1) { g.fillStyle = fill; g.fillRect(P(x0), P(z0), (x1 - x0) * K, (z1 - z0) * K); }
function circle(g, x, z, r) { g.beginPath(); g.arc(P(x), P(z), r * K, 0, Math.PI * 2); }
function line(g, s, w) { g.lineWidth = w * K; g.beginPath(); g.moveTo(P(s.a[0]), P(s.a[1])); g.lineTo(P(s.b[0]), P(s.b[1])); g.stroke(); }

function paint(c) {
  const g = c.getContext('2d');
  rect(g, pat(g, 'walk'), G0, G0, G0 + GSPAN, G0 + GSPAN);

  // block interiors
  for (const b of BLOCKS) {
    const fill = { baseA: 'pavers', baseB: 'pavers', shops: 'warmPavers', plaza: 'pavers', park: 'grass', build: 'dirt', data: 'slab', alley: 'worn' }[b.type];
    rect(g, pat(g, fill), b.x0, b.z0, b.x1, b.z1);
    // curb shading along block edge
    g.strokeStyle = 'rgba(0,0,0,.35)'; g.lineWidth = 0.35 * K;
    g.strokeRect(P(b.x0), P(b.z0), (b.x1 - b.x0) * K, (b.z1 - b.z0) * K);
  }
  parks(g); construction(g); alley(g); dataYard(g); plaza(g); shops(g);

  // streets (+ curb lines)
  g.lineCap = 'butt';
  for (const s of STREETS) { g.strokeStyle = 'rgba(20,22,26,1)'; line(g, s, s.w + 0.5); }
  for (const s of STREETS) { g.strokeStyle = pat(g, 'asphalt'); line(g, s, s.w); }
  // lane markings (white only)
  g.strokeStyle = 'rgba(235,238,245,.85)';
  for (const s of STREETS) {
    g.setLineDash(s.diag ? [2 * K, 2 * K] : [3 * K, 3 * K]); line(g, s, 0.22);
    g.setLineDash([]);
    if (!s.diag) for (const side of [-1, 1]) {
      const h = s.a[1] === s.b[1], o = side * (s.w / 2 - 0.6);
      line(g, h ? { a: [s.a[0], s.a[1] + o], b: [s.b[0], s.b[1] + o] } : { a: [s.a[0] + o, s.a[1]], b: [s.b[0] + o, s.b[1]] }, 0.16);
    }
  }
  g.setLineDash([]);
  // intersections: clean asphalt box + zebra crossings
  for (const x of RING) for (const z of RING) {
    rect(g, pat(g, 'asphalt'), x - 4.5, z - 4.5, x + 4.5, z + 4.5);
    g.fillStyle = 'rgba(235,238,245,.8)';
    for (let k = -3.6; k <= 3.6; k += 1.2) {
      for (const d of [-1, 1]) {
        g.fillRect(P(x + k - 0.35), P(z + d * 5.5 - 1), 0.7 * K, 2 * K);
        g.fillRect(P(x + d * 5.5 - 1), P(z + k - 0.35), 2 * K, 0.7 * K);
      }
    }
  }
  // base pads
  for (const [t, b] of Object.entries(BASES)) {
    circle(g, b.x, b.z, BASE_RADIUS + 1.2); g.fillStyle = '#23272f'; g.fill();
    circle(g, b.x, b.z, BASE_RADIUS + 0.6); g.fillStyle = pat(g, 'slab'); g.fill();
    g.strokeStyle = t === 'A' ? '#c42a33' : '#3159c9'; g.lineWidth = 0.5 * K; circle(g, b.x, b.z, BASE_RADIUS); g.stroke();
    g.lineWidth = 0.15 * K; circle(g, b.x, b.z, BASE_RADIUS - 1.2); g.stroke();
    for (let a = 0; a < 8; a++) { const r = a * Math.PI / 4; g.beginPath(); g.moveTo(P(b.x + Math.cos(r) * 2.5), P(b.z + Math.sin(r) * 2.5)); g.lineTo(P(b.x + Math.cos(r) * (BASE_RADIUS - 1.2)), P(b.z + Math.sin(r) * (BASE_RADIUS - 1.2))); g.stroke(); }
  }
  grime(g); wear(g); puddles(g);
  minimap(c);
}

// CC0 Poly Haven photo textures (client/public/env, see docs/ASSETS.md) replace the procedural tiles once loaded.
const PHOTO = { asphalt: ['asphalt_02', 7, 0.55], worn: ['rough_concrete', 6, 0.55], walk: ['concrete_floor_02', 4, 0.95], pavers: ['patterned_paving', 3.5, 0.95, 'saturate(.5) hue-rotate(180deg) saturate(.35)'],
  warmPavers: ['patterned_paving', 3.5, 0.62, 'sepia(.35) saturate(1.2)'], grass: ['aerial_grass_rock', 8, 0.7], dirt: ['gravel_concrete', 6, 0.6], slab: ['concrete_floor_02', 5, 0.75] };
function upgrade(onDone) {
  const imgs = {};
  const need = [...new Set(Object.values(PHOTO).map((p) => p[0]))];
  let left = need.length;
  for (const id of need) {
    const im = new Image(); imgs[id] = im;
    im.onload = im.onerror = () => {
      if (--left) return;
      for (const [name, [pid, units, bright, filter]] of Object.entries(PHOTO)) {
        const src = imgs[pid]; if (!src.naturalWidth) continue;
        PAT[name] = tile(Math.round(K * units), (q, s) => { q.filter = `brightness(${bright}) ${filter || ''}`; q.drawImage(src, 0, 0, s, s); q.filter = 'none'; });
      }
      onDone();
    };
    im.src = assetUrl(`env/${id}.jpg`);
  }
}

export let roughCanvas = null;
export function buildGround() {
  const c = document.createElement('canvas'); c.width = c.height = S;
  paint(c);
  const tex = new THREE.CanvasTexture(c);
  tex.colorSpace = THREE.SRGBColorSpace; tex.anisotropy = 8;
  upgrade(() => { paint(c); tex.needsUpdate = true; });
  const rough = new THREE.CanvasTexture(roughCanvas);
  return { map: tex, emissive: buildGlow(), roughness: rough };
}

// Wet patches: dark in albedo, near-mirror in the roughness map so they pick up neon from the environment.
const PUDDLES = (() => { const R = rng(808), out = [];
  for (let i = 0; i < 70; i++) { const x = R() * 130 - 5, z = R() * 130 - 5; if (streetDist(x, z) < 2 || (Math.hypot(x - 60, z - 60) < 18) || R() < 0.25) out.push({ x, z, r: 0.8 + R() * 2.2, sx: 0.6 + R() * 0.8, a: R() * 3 }); }
  return out; })();
function blob(g, p, kk, off, grow = 1) {
  g.save(); g.translate((p.x - G0) * kk, (p.z - G0) * kk); g.rotate(p.a); g.scale(1, p.sx);
  g.beginPath(); for (let i = 0; i <= 12; i++) { const t = i / 12 * Math.PI * 2, rr = p.r * grow * (0.75 + 0.25 * Math.sin(t * 3 + p.a * 5)); g.lineTo(Math.cos(t) * rr * kk, Math.sin(t) * rr * kk); }
  g.fill(); g.restore();
}
function puddles(g) {
  g.fillStyle = 'rgba(8,10,16,.35)'; for (const p of PUDDLES) blob(g, p, K, 0, 1.1);
  const rc = document.createElement('canvas'); rc.width = rc.height = 1024; const q = rc.getContext('2d'), kk = 1024 / GSPAN;
  q.fillStyle = 'rgb(225,225,225)'; q.fillRect(0, 0, 1024, 1024);
  q.filter = 'blur(2px)'; q.fillStyle = 'rgb(25,25,25)'; for (const p of PUDDLES) blob(q, p, kk, 0); q.filter = 'none';
  roughCanvas = rc;
}
// Wear: oil stains on lanes, tyre darkening, cracks and patch repairs.
function wear(g) {
  const R = rng(4242);
  for (let i = 0; i < 160; i++) {
    const x = R() * 140 - 10, z = R() * 140 - 10, onRoad = streetDist(x, z) < 0;
    const r = (onRoad ? 0.5 : 0.8) + R() * 2.5, gr = g.createRadialGradient(P(x), P(z), 0, P(x), P(z), r * K);
    gr.addColorStop(0, onRoad ? 'rgba(5,5,8,.35)' : `rgba(${R() < 0.5 ? '0,0,0,.16' : '255,255,255,.06'})`); gr.addColorStop(1, 'rgba(0,0,0,0)');
    g.fillStyle = gr; g.fillRect(P(x - r), P(z - r), 2 * r * K, 2 * r * K);
  }
  g.strokeStyle = 'rgba(10,10,14,.45)'; g.lineWidth = 0.07 * K;
  for (let i = 0; i < 60; i++) { let x = R() * 130 - 5, z = R() * 130 - 5; g.beginPath(); g.moveTo(P(x), P(z)); for (let k = 0; k < 6; k++) { x += R() * 2.4 - 1.2; z += R() * 2.4 - 1.2; g.lineTo(P(x), P(z)); } g.stroke(); }
  for (let i = 0; i < 14; i++) { const x = R() * 130 - 5, z = R() * 130 - 5; if (streetDist(x, z) < 0) rect(g, 'rgba(20,22,28,.35)', x, z, x + 1.5 + R() * 2.5, z + 1 + R() * 1.5); }
}

function parks(g) {
  for (const b of BLOCKS.filter((b) => b.type === 'park')) {
    const x0 = Math.max(b.x0, -8), x1 = Math.min(b.x1, 128), z1 = Math.min(b.z1, 128);
    g.strokeStyle = '#8b8478'; g.lineWidth = 2.2 * K; g.lineCap = 'round';
    const cx = (x0 + x1) / 2;
    g.beginPath(); g.moveTo(P(x0), P(b.z0 + 6)); g.bezierCurveTo(P(cx - 6), P(b.z0 + 2), P(cx + 4), P(z1 - 8), P(x1), P(z1 - 14)); g.stroke();
    g.beginPath(); g.moveTo(P(cx - 3), P(b.z0)); g.bezierCurveTo(P(cx - 2), P(b.z0 + 10), P(cx + 8), P(b.z0 + 14), P(cx + 6), P(z1)); g.stroke();
    g.strokeStyle = 'rgba(0,0,0,.18)'; g.lineWidth = 2.6 * K; g.globalCompositeOperation = 'destination-over'; g.stroke(); g.globalCompositeOperation = 'source-over';
  }
  // dark mowing stripes
  for (const b of BLOCKS.filter((b) => b.type === 'park')) for (let x = b.x0; x < Math.min(b.x1, 128); x += 6) rect(g, 'rgba(0,0,0,.06)', x, b.z0, x + 3, Math.min(b.z1, 128));
}
function construction(g) {
  const b = BLOCKS.find((b) => b.type === 'build'), R = rng(41);
  g.strokeStyle = 'rgba(40,32,26,.55)'; g.lineWidth = 0.6 * K;
  for (let i = 0; i < 9; i++) { g.beginPath(); const z = b.z0 + 4 + R() * 26; g.moveTo(P(b.x0), P(z)); g.bezierCurveTo(P(100), P(z + R() * 10 - 5), P(108), P(z + R() * 10), P(126), P(z + R() * 8)); g.stroke(); }
  for (let i = 0; i < 30; i++) { circle(g, b.x0 + R() * 40, R() * 32, 0.6 + R() * 1.8); g.fillStyle = `rgba(${R() < 0.5 ? '120,110,98' : '60,52,44'},.6)`; g.fill(); }
  // concrete foundation slab
  rect(g, pat(g, 'slab'), 104, -6, 126, 12);
}
function alley(g) {
  const R = rng(9);
  g.strokeStyle = 'rgba(235,238,245,.7)'; g.lineWidth = 0.15 * K;
  for (let z = 50; z <= 70; z += 3) { g.beginPath(); g.moveTo(P(1), P(z)); g.lineTo(P(7), P(z)); g.stroke(); }
  for (let i = 0; i < 14; i++) { circle(g, R() * 32, 47 + R() * 28, 0.4 + R() * 1.4); g.fillStyle = 'rgba(10,10,14,.35)'; g.fill(); }
  g.strokeStyle = 'rgba(15,15,18,.5)'; g.lineWidth = 0.08 * K;
  for (let i = 0; i < 12; i++) { let x = R() * 32, z = 47 + R() * 28; g.beginPath(); g.moveTo(P(x), P(z)); for (let k = 0; k < 5; k++) { x += R() * 3 - 1.5; z += R() * 3 - 1.5; g.lineTo(P(x), P(z)); } g.stroke(); }
}
function dataYard(g) {
  const b = BLOCKS.find((b) => b.type === 'data');
  g.strokeStyle = 'rgba(230,235,245,.55)'; g.lineWidth = 0.18 * K;
  g.strokeRect(P(110), P(49), 10 * K, 22 * K);
  g.save(); g.beginPath(); g.rect(P(110), P(49), 10 * K, 22 * K); g.clip();
  for (let z = 40; z < 90; z += 1.6) { g.beginPath(); g.moveTo(P(110), P(z)); g.lineTo(P(120), P(z + 10)); g.stroke(); }
  g.restore();
  g.strokeStyle = 'rgba(63,214,255,.35)'; g.lineWidth = 0.25 * K; g.strokeRect(P(b.x0 + 1), P(b.z0 + 1), (125 - b.x0) * K, (b.z1 - b.z0 - 2) * K);
}
function plaza(g) {
  const cx = 60, cz = 60;
  for (let r = 18; r > 0; r -= 2) { circle(g, cx, cz, r); g.fillStyle = r % 4 ? '#5e636d' : '#535862'; g.fill(); }
  g.strokeStyle = 'rgba(30,32,38,.35)'; g.lineWidth = 0.08 * K;
  for (let r = 1; r <= 18; r += 1) { circle(g, cx, cz, r); g.stroke(); }
  for (let a = 0; a < 24; a++) { const t = a * Math.PI / 12; g.beginPath(); g.moveTo(P(cx + Math.cos(t) * 4), P(cz + Math.sin(t) * 4)); g.lineTo(P(cx + Math.cos(t) * 18), P(cz + Math.sin(t) * 18)); g.stroke(); }
  g.lineWidth = 0.35 * K; g.strokeStyle = '#2b3a66'; circle(g, cx, cz, 14.5); g.stroke();
  g.strokeStyle = '#8a2a33'; g.lineWidth = 0.2 * K; circle(g, cx, cz, 5); g.stroke();
}
function shops(g) {
  // café terrace mosaic
  rect(g, 'rgba(0,0,0,.12)', 52, 4, 68, 26);
}
function grime(g) {
  const n = tile(512, (q, s) => { const R = rng(77); for (let i = 0; i < 260; i++) { const x = R() * s, y = R() * s, r = 10 + R() * 60; const gr = q.createRadialGradient(x, y, 0, x, y, r); gr.addColorStop(0, `rgba(0,0,0,${R() * 0.12})`); gr.addColorStop(1, 'rgba(0,0,0,0)'); q.fillStyle = gr; q.fillRect(x - r, y - r, r * 2, r * 2); } });
  g.fillStyle = g.createPattern(n, 'repeat'); g.fillRect(0, 0, S, S);
}
function minimap(src) {
  const m = document.createElement('canvas'); m.width = m.height = 360;
  const q = m.getContext('2d');
  q.drawImage(src, P(0), P(0), M * K, M * K, 0, 0, 360, 360);
  q.fillStyle = 'rgba(13,27,61,.35)'; q.fillRect(0, 0, 360, 360);
  // FoC-like zone map (docs/CREEPS.md): tinted zone blobs + short labels from the camp table
  const k = 360 / M, ZC = { safe: '63,214,255', centre: '120,255,200', exp: '178,140,255', gold: '255,140,60', vault: '255,61,69', arena: '255,77,210' };
  const zkey = (z) => z.startsWith('safe') ? 'safe' : z.startsWith('exp') ? 'exp' : z.startsWith('gold') ? 'gold' : z;
  for (const c of CAMPS) { const col = ZC[zkey(c.zone)] || '200,200,200', gr = q.createRadialGradient(c.x * k, c.z * k, 0, c.x * k, c.z * k, 14 * k); gr.addColorStop(0, `rgba(${col},.38)`); gr.addColorStop(1, `rgba(${col},0)`); q.fillStyle = gr; q.fillRect(c.x * k - 14 * k, c.z * k - 14 * k, 28 * k, 28 * k); }
  const lab = (t, x, z, col) => { q.font = '800 13px Montserrat, Arial, sans-serif'; q.textAlign = 'center'; q.lineWidth = 3; q.strokeStyle = 'rgba(0,0,0,.8)'; q.strokeText(t, x * k, z * k); q.fillStyle = `rgb(${col})`; q.fillText(t, x * k, z * k); };
  lab('EXP', 12, 68, ZC.exp); lab('EXP', 108, 52, ZC.exp); lab('GOLD', 60, 22, ZC.gold); lab('GOLD', 60, 104, ZC.gold);
  lab('SPRING', 60, 52, ZC.centre); lab('DUEL', 60, 64, '255,255,255'); lab('VAULT', 16, 98, ZC.vault); lab('ARENA', 104, 24, ZC.arena);
  for (const sp of LEGENDS.spots) { q.strokeStyle = 'rgba(255,61,69,.8)'; q.lineWidth = 2; q.beginPath(); q.arc(sp.x * k, sp.z * k, 7 * k, 0, 7); q.stroke(); }  minimapCanvas = m;
}

// Emissive light pools (1024 canvas over the same extents).
function buildGlow() {
  const s = 1024, k = s / GSPAN, p = (v) => (v - G0) * k;
  const c = document.createElement('canvas'); c.width = c.height = s;
  const g = c.getContext('2d'); g.fillStyle = '#000'; g.fillRect(0, 0, s, s);
  g.globalCompositeOperation = 'lighter';
  const pool = (x, z, r, col, a) => { const gr = g.createRadialGradient(p(x), p(z), 0, p(x), p(z), r * k); gr.addColorStop(0, `rgba(${col},${a})`); gr.addColorStop(1, `rgba(${col},0)`); g.fillStyle = gr; g.fillRect(p(x) - r * k, p(z) - r * k, r * k * 2, r * k * 2); };
  for (const l of LAMPS) pool(l.x - Math.sin(l.ry) * 1.6, l.z - Math.cos(l.ry) * 1.6, 7, '255,196,140', 0.32);
  pool(BASES.A.x, BASES.A.z, 13, '215,38,46', 0.35);
  pool(BASES.B.x, BASES.B.z, 13, '47,91,214', 0.4);
  pool(60, 60, 22, '63,214,255', 0.12);
  pool(SCREEN.x, SCREEN.z + 4, 12, '63,214,255', 0.22);
  pool(112, 60, 10, '63,214,255', 0.25);  // data yard
  pool(0, 0, 16, '215,38,46', 0.3); pool(124, 108, 16, '47,91,214', 0.3); // store fronts
  // neon rings
  g.lineWidth = 0.35 * k;
  for (const [t, b] of Object.entries(BASES)) { g.strokeStyle = t === 'A' ? 'rgba(255,60,70,.9)' : 'rgba(80,130,255,.9)'; g.beginPath(); g.arc(p(b.x), p(b.z), BASE_RADIUS * k, 0, 7); g.stroke(); }
  g.strokeStyle = 'rgba(63,214,255,.55)'; g.lineWidth = 0.25 * k; g.beginPath(); g.arc(p(60), p(60), 14.5 * k, 0, 7); g.stroke();
  for (const cp of CAMPS.filter((c) => c.id !== 'boss')) pool(cp.x, cp.z, 7, '150,170,255', 0.07);
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; return t;
}
