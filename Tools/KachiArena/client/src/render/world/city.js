// Modern night-city arena: skyline walls, PC WORTH flagship stores, boss holo-screen, instanced props.
import * as THREE from 'three';
import { assemble } from '../parts.js';
import { placeAsset, tickWorldParts } from './instparts.js';
import { mergeGeometries } from 'three/examples/jsm/utils/BufferGeometryUtils.js';
import { clear, rng, LAMPS, STORES, SCREEN, BLOCKS, STREETS } from './layout.js';
import { buildGround, G0, GSPAN } from './ground.js';
import { buildCamps } from './camps.js';
import { CAMPS } from '@kachi/shared/src/creeps.js';
import { assetUrl } from '../../asset-url.js';

const TEAM = { A: 0xd7262e, B: 0x2f5bd6 };
const neon = (hex, k = 3) => new THREE.MeshBasicMaterial({ color: new THREE.Color(hex).multiplyScalar(k), toneMapped: false, fog: false });
const std = (color, o = {}) => new THREE.MeshStandardMaterial({ color, roughness: 0.75, ...o });
const loader = new THREE.TextureLoader();
const logoTex = (file) => { const t = loader.load(assetUrl(file)); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 8; return t; };

export function buildCity(scene) {
  const anim = [];
  // ---- ground ----
  const gt = buildGround();
  const ground = new THREE.Mesh(new THREE.PlaneGeometry(GSPAN, GSPAN),
    new THREE.MeshStandardMaterial({ map: gt.map, emissiveMap: gt.emissive, emissive: 0xffffff, emissiveIntensity: 1, roughnessMap: gt.roughness, roughness: 1, metalness: 0.0, envMapIntensity: 1.6 }));
  ground.rotation.x = -Math.PI / 2; ground.position.set(G0 + GSPAN / 2, 0, G0 + GSPAN / 2); ground.receiveShadow = true;
  scene.add(ground);
  const outer = new THREE.Mesh(new THREE.PlaneGeometry(700, 700), std(0x1d2027, { roughness: 0.95 }));
  outer.rotation.x = -Math.PI / 2; outer.position.set(60, -0.03, 60); outer.receiveShadow = true; scene.add(outer);
  // streets continuing into the outer city
  const asph = std(0x24262c, { roughness: 0.9 });
  for (const s of STREETS.filter((s) => !s.diag)) {
    const h = s.a[1] === s.b[1], m = new THREE.Mesh(new THREE.PlaneGeometry(h ? 700 : s.w, h ? s.w : 700), asph);
    m.rotation.x = -Math.PI / 2; m.position.set(h ? 60 : s.a[0], -0.02, h ? s.a[1] : 60); m.receiveShadow = true; scene.add(m);
  }

  curbs(scene);
  skyline(scene, anim);
  for (const t of ['A', 'B']) store(scene, t);
  holoScreen(scene, anim);
  floorLogo(scene);
  props(scene, anim);
  anim.push((dt, t) => tickWorldParts(t)); // GPU sway/blink on instanced world props
  const camps = buildCamps(scene); anim.push((dt, t) => camps.update(dt, t));
  return { update: (dt, t) => anim.forEach((f) => f(dt, t)), camps };
}

// Raised 0.15 curbs along every non-diagonal street edge (split at intersections).
function curbs(scene) {
  const list = [];
  for (const s of STREETS.filter((s) => !s.diag)) {
    const h = s.a[1] === s.b[1], c = h ? s.a[1] : s.a[0];
    const cuts = [-20, 40, 80, 140];
    for (let i = 0; i < cuts.length - 1; i++) {
      const a = cuts[i] + (i ? 4.5 : 0), b = cuts[i + 1] - (i < cuts.length - 2 ? 4.5 : 0);
      for (const side of [-1, 1]) {
        const mid = (a + b) / 2, len = b - a, o = c + side * (s.w / 2 + 0.12);
        list.push(h ? { x: mid, z: o, sx: len, sz: 0.25 } : { x: o, z: mid, sx: 0.25, sz: len });
      }
    }
  }
  // one merged mesh; UVs run along each curb (4u per tile) for the Astra PCB-edge curb texture (art/tripo-src/world/curb)
  const geos = list.map((c) => {
    const g = new THREE.BoxGeometry(c.sx, 0.15, c.sz), pos = g.attributes.position, uv = g.attributes.uv, long = c.sx > c.sz;
    for (let i = 0; i < pos.count; i++) uv.setXY(i, (long ? pos.getX(i) : pos.getZ(i)) / 4, ((long ? pos.getZ(i) : pos.getX(i)) / 0.25 + 0.5) * 0.25 + (pos.getY(i) > 0 ? 0.375 : 0.3));
    return g.translate(c.x, 0.075, c.z);
  });
  const mat = std(0x8d9099);
  const m = new THREE.Mesh(mergeGeometries(geos), mat); m.receiveShadow = true; scene.add(m);
  loader.load(assetUrl('env/world-curb.jpg'), (t) => { t.wrapS = t.wrapT = THREE.RepeatWrapping; t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 8; Object.assign(mat, { map: t, color: new THREE.Color(0xffffff) }); mat.needsUpdate = true; });
}

// ---------- buildings ----------
function windowTextures() {
  const s = 512, mk = () => { const c = document.createElement('canvas'); c.width = c.height = s; return c; };
  const a = mk(), e = mk(), ga = a.getContext('2d'), ge = e.getContext('2d'), R = rng(99);
  ga.fillStyle = '#b8bcc6'; ga.fillRect(0, 0, s, s); ge.fillStyle = '#000'; ge.fillRect(0, 0, s, s);
  const fh = s / 5, cw = s / 8;
  for (let fy = 0; fy < 5; fy++) for (let cx = 0; cx < 8; cx++) {
    const x = cx * cw + 6, y = fy * fh + 12, w = cw - 10, h = fh - 26;
    ga.fillStyle = '#1a2538'; ga.fillRect(x, y, w, h);
    const r = R();
    if (r < 0.38) {
      const col = r < 0.24 ? `hsl(35,${60 + R() * 30}%,${62 + R() * 18}%)` : `hsl(${195 + R() * 20},70%,${65 + R() * 15}%)`;
      ge.fillStyle = col; ge.globalAlpha = 0.45 + R() * 0.55; ge.fillRect(x, y, w, h); ge.globalAlpha = 1;
      ga.fillStyle = col; ga.fillRect(x, y, w, h);
    } else { ga.fillStyle = `rgba(90,120,170,${R() * 0.25})`; ga.fillRect(x, y, w, h * 0.5); }
  }
  const t = (c) => { const x = new THREE.CanvasTexture(c); x.wrapS = x.wrapT = THREE.RepeatWrapping; x.colorSpace = THREE.SRGBColorSpace; x.anisotropy = 4; return x; };
  return { map: t(a), emissive: t(e) };
}

function boxGeo(cx, cz, w, d, h, col, y0 = 0) {
  const g = new THREE.BoxGeometry(w, h, d);
  g.translate(cx, y0 + h / 2, cz);
  const uv = g.attributes.uv, pos = g.attributes.position, nor = g.attributes.normal;
  const colors = new Float32Array(pos.count * 3);
  for (let i = 0; i < pos.count; i++) {
    const nx = nor.getX(i), ny = nor.getY(i);
    if (Math.abs(ny) > 0.5) uv.setXY(i, 0.004, 0.996); // roof/floor -> blank wall texel
    else {
      const along = Math.abs(nx) > 0.5 ? pos.getZ(i) : pos.getX(i);
      uv.setXY(i, along / 16, pos.getY(i) / 16);
    }
    const shade = ny > 0.5 ? 0.35 : 1;
    colors[i * 3] = col.r * shade; colors[i * 3 + 1] = col.g * shade; colors[i * 3 + 2] = col.b * shade;
  }
  g.setAttribute('color', new THREE.BufferAttribute(colors, 3));
  return g;
}

function skyline(scene, anim) {
  const R = rng(1234), K = rng(4321), geos = []; let crowns = []; const beacons = [], fans = []; // K: rooftop-kit picks (own stream: building layout unchanged)
  const tints = [0x55617e, 0x7d8595, 0x3d4c6e, 0x8a8580, 0x465a80, 0x6c7387].map((h) => new THREE.Color(h));
  const gap = (v) => [40, 80].some((s) => Math.abs(v - s) < 7.5);
  const add = (cx, cz, w, d, h) => {
    const col = tints[(R() * tints.length) | 0].clone();
    geos.push(boxGeo(cx, cz, w, d, h, col));
    if (h > 18 && R() < 0.65) { // setback tower on top
      const h2 = h * (0.25 + R() * 0.4), w2 = w * (0.55 + R() * 0.25), d2 = d * (0.55 + R() * 0.25);
      geos.push(boxGeo(cx, cz, w2, d2, h2, col, h));
      if (R() < 0.5) crowns.push({ x: cx, z: cz, y: h + h2, w: w2, d: d2 });
      if (h + h2 > 55) beacons.push([cx, h + h2 + 0.6, cz]);
    } else if (R() < 0.45) crowns.push({ x: cx, z: cz, y: h, w, d });
    else if (h > 8 && w > 7 && d > 7 && K() < 0.5) fans.push({ x: cx + (K() - 0.5) * (w - 4), z: cz + (K() - 0.5) * (d - 4), y: h, ry: Math.round(K() * 4) * 1.57 });
  };
  // north wall (far side, tallest), with a second deeper row
  for (const row of [{ f: -7, dmin: 10, dmax: 16, hmin: 16, hmax: 52 }, { f: -26, dmin: 14, dmax: 22, hmin: 40, hmax: 95 }]) {
    for (let x = -70; x < 190;) {
      const w = 10 + R() * 12, cx = x + w / 2;
      if (!gap(cx) && !(row.f === -7 && cx < 16)) { const d = row.dmin + R() * (row.dmax - row.dmin); add(cx, row.f - d / 2, w - 1, d, row.hmin + R() * (row.hmax - row.hmin)); }
      x += w;
    }
  }
  // west / east walls
  for (const [side, f] of [[-1, -7], [1, 127]]) for (const row of [0, 1]) {
    for (let z = -10; z < 160;) {
      const w = 9 + R() * 11, cz = z + w / 2; z += w;
      if (gap(cz)) continue;
      if (side < 0 && row === 0 && cz < 16) continue;
      if (side > 0 && row === 0 && cz > 86 && cz < 124) continue;
      const southLow = cz > 120; // keep the camera side low
      const d = 10 + R() * 8, h = southLow ? 5 + R() * 6 : (row ? 30 : 12) + R() * (row ? 50 : 30);
      const x = side < 0 ? f - row * 20 - d / 2 : f + row * 20 + d / 2;
      add(x, cz, d, w - 1, h);
    }
  }
  // south (camera side): low shops only
  for (let x = -30; x < 150;) {
    const w = 8 + R() * 8, cx = x + w / 2; x += w;
    if (!gap(cx)) add(cx, 133 + R() * 3, w - 1, 9, 4 + R() * 4);
  }
  const tex = windowTextures();
  const mesh = new THREE.Mesh(mergeGeometries(geos), std(0xffffff, { map: tex.map, emissiveMap: tex.emissive, emissive: 0xffffff, emissiveIntensity: 1.25, vertexColors: true, roughness: 0.45, metalness: 0.35 }));
  mesh.castShadow = true; mesh.receiveShadow = true; scene.add(mesh);
  // Astra PC-case facade tile (art/tripo-src/world/skyline-facade): swaps in over the canvas windows once loaded
  loader.load(assetUrl('env/world-facade.jpg'), (ft) => {
    ft.wrapS = ft.wrapT = THREE.RepeatWrapping; ft.colorSpace = THREE.SRGBColorSpace; ft.anisotropy = 8;
    Object.assign(mesh.material, { map: ft, emissiveMap: ft, emissiveIntensity: 0.85 }); mesh.material.needsUpdate = true;
  });
  // neon crowns
  // crown-ring part (Astra art/tripo-src/world/rooftop-kit/crown-ring.png) where the roof is near-square; stretched neon elsewhere
  const fitsRing = (c) => Math.abs(c.w - c.d) < 2.5 && Math.min(c.w, c.d) > 5;
  const rings = crowns.filter(fitsRing); crowns = crowns.filter((c) => !fitsRing(c));
  placeAsset(scene, 'world-rooftop-crown', [
    { part: 'crown-ring', geo: at(new THREE.TorusGeometry(0.5, 0.035, 4, 8).rotateX(Math.PI / 2).rotateY(Math.PI / 8), 0, 0.05, 0), mat: std(0x2b303a, { metalness: 0.8, roughness: 0.4 }) },
    { part: 'crown-ring', geo: at(new THREE.TorusGeometry(0.5, 0.012, 4, 8).rotateX(Math.PI / 2).rotateY(Math.PI / 8), 0, 0.1, 0), mat: neon(0x3fd6ff, 2.4), noShadow: true },
  ], rings.map((c) => ({ x: c.x, y: c.y, z: c.z, s: Math.min(c.w, c.d) * 1.05 })), { shadow: false });
  const cols = [0xd7262e, 0x3fd6ff, 0x2f5bd6];
  for (let ci = 0; ci < 3; ci++) {
    const list = crowns.filter((_, i) => i % 3 === ci);
    const im = new THREE.InstancedMesh(new THREE.BoxGeometry(1, 0.35, 1), neon(cols[ci], 2.2), list.length), o = new THREE.Object3D();
    list.forEach((c, i) => { o.position.set(c.x, c.y - 0.6, c.z); o.scale.set(c.w + 0.1, 1, c.d + 0.1); o.updateMatrix(); im.setMatrixAt(i, o.matrix); });
    scene.add(im);
  }
  // rooftop kit (Astra art/tripo-src/world/rooftop-kit): cooling-fan units on plain roofs, heatsink antenna masts under the beacons
  const steel = std(0x2b303a, { metalness: 0.8, roughness: 0.4 });
  placeAsset(scene, 'world-rooftop-fan', [
    { part: 'housing', geo: at(new THREE.BoxGeometry(3, 0.9, 3), 0, 0.45, 0), mat: std(0x1c2438, { metalness: 0.6, roughness: 0.45 }) },
    { part: 'blades', geo: at(new THREE.BoxGeometry(2.3, 0.06, 0.4), 0, 0.92, 0).rotateY(0.3), mat: std(0x4a505c, { metalness: 0.7 }) }, // spins (spec motion.spin, GPU)
    { part: 'blades', geo: at(new THREE.BoxGeometry(0.4, 0.06, 2.3), 0, 0.92, 0).rotateY(0.3), mat: std(0x4a505c, { metalness: 0.7 }) },
    { part: 'housing', geo: at(new THREE.TorusGeometry(1.25, 0.06, 4, 24).rotateX(Math.PI / 2), 0, 0.95, 0), mat: neon(0x3fd6ff, 2.2), noShadow: true },
  ], fans);
  placeAsset(scene, 'world-rooftop-antenna', [
    { part: 'antenna-mast', geo: at(new THREE.BoxGeometry(2.2, 0.8, 2.2), 0, 0.4, 0), mat: std(0x1c2438, { metalness: 0.6 }) },
    { part: 'antenna-mast', geo: at(new THREE.BoxGeometry(1.1, 2.4, 1.1), 0, 2, 0), mat: steel },
    { part: 'antenna-mast', geo: at(new THREE.BoxGeometry(0.6, 2, 0.6), 0, 4.2, 0), mat: steel },
    { part: 'antenna-mast', geo: at(new THREE.BoxGeometry(1.15, 0.08, 1.15), 0, 3.1, 0), mat: neon(0x3fd6ff, 2.2), noShadow: true },
    { part: 'antenna-mast', geo: at(new THREE.CylinderGeometry(0.06, 0.06, 0.9, 4), 0, 5.6, 0), mat: steel },
  ], beacons.map(([x, y, z]) => ({ x, y: y - 0.6, z })));
  for (const b of beacons) b[1] += 5.6; // beacon now sits on the mast tip
  const bm = new THREE.InstancedMesh(new THREE.SphereGeometry(0.45, 8, 6), neon(0xff2030, 4), beacons.length), o = new THREE.Object3D();
  beacons.forEach((b, i) => { o.position.set(...b); o.updateMatrix(); bm.setMatrixAt(i, o.matrix); });
  scene.add(bm);
  anim.push((dt, t) => { bm.material.color.setRGB(Math.sin(t * 2) > 0.4 ? 4 : 0.6, 0.3, 0.35); });
}

// ---------- PC WORTH flagship stores ----------
// Store shell (Astra art/tripo-src/world/store-shell): body / canopy / rooftop pylon / podium PCs as Tripo parts.
// The logo planes stay outside the parts: official files, never redrawn or baked into a model.
function store(scene, team) {
  const { x, z, ry } = STORES[team], col = TEAM[team];
  const g = new THREE.Group(); g.position.set(x, 0, z); g.rotation.y = ry;
  const W = 22, D = 10, H = 7.3, // matches the Tripo body fitted to the 22 m footprint (store-shell.json body height 7.3)
    nm = neon(col, 3.5);
  const box = (f, w, h, d, px, py, pz, mat, shadow) => { const m = new THREE.Mesh(new THREE.BoxGeometry(w, h, d), mat); m.position.set(px, py, pz); if (shadow) m.castShadow = m.receiveShadow = true; f.add(m); return m; };
  const shell = assemble('store-shell', {
    body: () => { const f = new THREE.Group();
      box(f, W, H, D, 0, H / 2, 0, std(0x1a2236, { roughness: 0.4, metalness: 0.6 }), true);
      const glass = new THREE.Mesh(new THREE.PlaneGeometry(W - 3, 5.2), new THREE.MeshStandardMaterial({ color: 0x050c18, emissive: new THREE.Color(0x1d5a86), emissiveIntensity: 0.6, roughness: 0.08, metalness: 0.85 }));
      glass.position.set(0, 3, D / 2 + 0.02); f.add(glass);
      for (let i = -4; i <= 4; i++) box(f, 0.18, 5.4, 0.2, i * (W - 3) / 8, 3, D / 2 + 0.1, std(0x0c111c));
      for (const [w, h, d, px, py, pz] of [[W + 0.2, 0.18, 0.18, 0, H + 0.05, D / 2 + 0.05], [0.18, H, 0.18, -W / 2 - 0.05, H / 2, D / 2 + 0.05], [0.18, H, 0.18, W / 2 + 0.05, H / 2, D / 2 + 0.05]]) box(f, w, h, d, px, py, pz, nm);
      return f; },
    canopy: () => { const f = new THREE.Group(); box(f, W + 1, 0.4, 3, 0, 0.2, 0, std(0x10151f, { metalness: 0.7, roughness: 0.3 }), true); box(f, W + 1, 0.14, 0.14, 0, 0, 1.5, nm); return f; },
    pylon: () => { const f = new THREE.Group();
      for (const sx of [-5, 5]) box(f, 0.4, 4, 0.4, sx, 2, 0, std(0x222a3a, { metalness: 0.8 }), true);
      box(f, 14, 3.6, 0.3, 0, 4.6, 0, std(0x070b14), true); box(f, 14.3, 3.9, 0.1, 0, 4.6, 0.08, nm); return f; },
  });
  g.add(shell);
  // facade logo sign (official logo file, not redrawn)
  const back = new THREE.Mesh(new THREE.PlaneGeometry(17, 4.2), new THREE.MeshBasicMaterial({ color: 0x070b14 }));
  back.position.set(0, H - 1.7, D / 2 + 0.03); g.add(back);
  const sign = new THREE.Mesh(new THREE.PlaneGeometry(15.5, 15.5 * 721 / 2341), new THREE.MeshBasicMaterial({ map: logoTex('brand/logo_tagline_white.png'), transparent: true, toneMapped: false, color: new THREE.Color(1.6, 1.6, 1.6) }));
  sign.position.set(0, H - 1.7, D / 2 + 0.06); g.add(sign);
  const logo2 = new THREE.Mesh(new THREE.PlaneGeometry(12.6, 12.6 * 317 / 1388), new THREE.MeshBasicMaterial({ map: logoTex('brand/logo_pc_worth_v2.png'), transparent: true, toneMapped: false, color: new THREE.Color(1.5, 1.5, 1.5) }));
  logo2.position.set(0, H + 4.6, 1.3); g.add(logo2);
  // display podiums with glowing PCs in the window
  for (const sx of [-6, 0, 6]) {
    const pod = assemble('store-podium', { 'podium-pc': () => { const f = new THREE.Group();
      box(f, 1.2, 2.2, 2, 0, 1.3, 0, std(0x111827, { metalness: 0.5 })); box(f, 1.25, 0.08, 2.05, 0, 2.3, 0, nm); return f; } });
    pod.position.set(sx, 0, D / 2 - 1.5); g.add(pod);
  }
  scene.add(g);
  const light = new THREE.PointLight(col, 60, 34, 1.6);
  const f = new THREE.Vector3(0, 5, D / 2 + 5).applyAxisAngle(new THREE.Vector3(0, 1, 0), ry);
  light.position.set(x + f.x, f.y, z + f.z); scene.add(light);
}

// ---------- Centre-plaza floor paint: official PC WORTH logo (owner 5 Dec) ----------
// Official logo file only (never redrawn). The 'PINAKAMURANG PC STORE SA UNIVERSE' lockup goes here too once its official file is in /brand/slogan_lockup.png.
function floorLogo(scene) {
  const add = (src, w, z, op) => new THREE.TextureLoader().load(assetUrl(src), (tex) => {
    tex.colorSpace = THREE.SRGBColorSpace; tex.anisotropy = 8;
    const h = w * tex.image.height / tex.image.width;
    const m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), new THREE.MeshBasicMaterial({ map: tex, transparent: true, opacity: op, depthWrite: false, toneMapped: false }));
    m.rotation.x = -Math.PI / 2; m.position.set(60, 0.06, z); m.renderOrder = 1; scene.add(m);
  }, undefined, () => {});
  add('brand/logo_tagline_white.png', 22, 60, 0.55);
  // slogan_lockup.png is not shipped yet; skip to avoid a guaranteed 404 on load.
}

// ---------- Boss plaza holo-screen ----------
function holoScreen(scene, anim) {
  const c = document.createElement('canvas'); c.width = 1024; c.height = 420;
  const q = c.getContext('2d'), tex = new THREE.CanvasTexture(c); tex.colorSpace = THREE.SRGBColorSpace;
  const logo = new Image();
  const draw = () => {
    q.clearRect(0, 0, 1024, 420);
    const gr = q.createLinearGradient(0, 0, 0, 420); gr.addColorStop(0, 'rgba(20,70,140,.55)'); gr.addColorStop(1, 'rgba(10,30,80,.35)');
    q.fillStyle = gr; q.fillRect(0, 0, 1024, 420);
    q.strokeStyle = 'rgba(120,230,255,.95)'; q.lineWidth = 6; q.strokeRect(6, 6, 1012, 408);
    q.fillStyle = 'rgba(120,230,255,.08)'; for (let y = 0; y < 420; y += 6) q.fillRect(0, y, 1024, 2);
    if (logo.complete && logo.naturalWidth) { const w = 520, h = w * logo.naturalHeight / logo.naturalWidth; q.drawImage(logo, 512 - w * 0.75, 210 - h * 0.75, w * 1.5, h * 1.5); }
    if (false) {
    q.font = 'italic 900 78px Montserrat, Arial Black, sans-serif'; q.fillText('BOSS ARENA', 512, 280);
    q.font = '600 34px Montserrat, Arial, sans-serif'; q.fillStyle = 'rgba(160,225,255,.9)'; }
    tex.needsUpdate = true;
  };
  logo.onload = draw; logo.src = assetUrl('brand/logo_tagline_white.png'); draw();
  const g = new THREE.Group(); g.position.set(SCREEN.x, 0, SCREEN.z); g.rotation.y = SCREEN.ry || 0;
  const scr = new THREE.Mesh(new THREE.PlaneGeometry(19, 19 * 420 / 1024), new THREE.MeshBasicMaterial({ map: tex, transparent: true, side: THREE.DoubleSide, blending: THREE.AdditiveBlending, depthWrite: false, toneMapped: false, color: new THREE.Color(1.4, 1.4, 1.4) }));
  scr.position.y = SCREEN.y; scr.rotation.x = -0.45; g.add(scr);
  for (const sx of [-10, 10]) {
    // Astra -> Tripo part set (render/parts.js, models/props/parts/holo-pylon.json): pillar + floating emitter; primitives = fallback
    const py = assemble('holo-pylon', { pillar: () => {
      const f = new THREE.Group(), p = new THREE.Mesh(new THREE.CylinderGeometry(0.35, 0.5, SCREEN.y + 4.5, 10), std(0x2a3346, { metalness: 0.8, roughness: 0.3 }));
      p.position.set(0, (SCREEN.y + 4.5) / 2, 0); p.castShadow = true; f.add(p);
      const strip = new THREE.Mesh(new THREE.BoxGeometry(0.12, SCREEN.y + 4, 0.12), neon(0x3fd6ff, 2.5)); strip.position.set(0, (SCREEN.y + 4) / 2, 0.45); f.add(strip); return f; } });
    py.position.set(sx, 0, -1); g.add(py); anim.push((dt) => py.tick(dt));
  }
  scene.add(g);
  const pl = new THREE.PointLight(0x3fd6ff, 40, 30, 1.6); pl.position.set(SCREEN.x, 8, SCREEN.z + 4); scene.add(pl);
  anim.push((dt, t) => { scr.material.opacity = 0.88 + Math.sin(t * 1.3) * 0.04; });
}

// ---------- instanced props ----------
const at = (geo, x, y, z) => { geo.translate(x, y, z); return geo; };

function scatter(zoneTest, n, seed, r, step = 4) {
  const R = rng(seed), out = [];
  for (let x = -6; x <= 126; x += step) for (let z = -6; z <= 126; z += step) {
    const px = x + (R() - 0.5) * step * 0.8, pz = z + (R() - 0.5) * step * 0.8;
    if (zoneTest(px, pz) && clear(px, pz, r) && R() < n) out.push({ x: px, z: pz, ry: R() * 6.28, s: 0.7 + R() * 0.4 });
  }
  return out;
}
const inBlock = (type, pad = 1.5) => (x, z) => BLOCKS.some((b) => b.type === type && x > b.x0 + pad && x < b.x1 - pad && z > b.z0 + pad && z < b.z1 - pad);

function props(scene, anim) {
  const R = rng(5);
  // trees: parks, base corners, outer south edge
  const treeZone = (x, z) => inBlock('park')(x, z) || inBlock('baseA')(x, z) || inBlock('baseB')(x, z) || (z > 123 && z < 129 && x > -5 && x < 125);
  const trees = scatter(treeZone, 0.75, 17, 2);
  placeAsset(scene, 'data-tree', [
    { part: 'trunk', geo: at(new THREE.CylinderGeometry(0.18, 0.28, 2.2, 6), 0, 1.1, 0), mat: std(0x4a3a2e) },
    { part: 'canopy', geo: at(new THREE.IcosahedronGeometry(1.7, 1), 0, 3.2, 0), mat: std(0xffffff, { flatShading: true, roughness: 0.9 }), tint: true },
    { part: 'canopy', geo: at(new THREE.IcosahedronGeometry(1.1, 1), 0.5, 4.4, 0.2), mat: std(0xffffff, { flatShading: true, roughness: 0.9 }), tint: true },
  ], trees, { colors: [0x2e6b34, 0x3d7a3a, 0x285a32, 0x4a8040, 0x346e48].map((c) => new THREE.Color(c)) });

  // street lamps (warm white)
  placeAsset(scene, 'street-lamp', [
    { part: 'pole', geo: at(new THREE.CylinderGeometry(0.09, 0.14, 6.2, 6), 0, 3.1, 0), mat: std(0x2b303a, { metalness: 0.8, roughness: 0.4 }) },
    { part: 'pole', geo: at(new THREE.BoxGeometry(0.12, 0.12, 1.8), 0, 6.1, -0.85), mat: std(0x2b303a, { metalness: 0.8 }) },
    { part: 'head', geo: at(new THREE.BoxGeometry(0.5, 0.14, 0.9), 0, 6.0, -1.6), mat: neon(0xffd8a8, 2.6), noShadow: true },
  ], LAMPS.map((l) => ({ ...l })));

  // benches in parks & shop plaza
  const benches = scatter((x, z) => inBlock('park', 3)(x, z) || inBlock('shops', 3)(x, z), 0.18, 23, 1, 5);
  placeAsset(scene, 'bench', [
    { part: 'seat', geo: at(new THREE.BoxGeometry(2, 0.12, 0.6), 0, 0.5, 0), mat: std(0x6b4a34) },
    { part: 'seat', geo: at(new THREE.BoxGeometry(2, 0.5, 0.1), 0, 0.85, -0.28), mat: std(0x6b4a34) },
    { part: 'frame', geo: at(new THREE.BoxGeometry(1.8, 0.45, 0.5), 0, 0.22, 0), mat: std(0x2a2e36, { metalness: 0.6 }) },
  ], benches);

  // planters with hedges in the shop plaza + base corners
  const planters = scatter((x, z) => inBlock('shops', 2)(x, z) || inBlock('baseA', 2)(x, z) || inBlock('baseB', 2)(x, z), 0.22, 31, 1.5, 6).map((p) => ({ ...p, ry: Math.round(p.ry / 1.57) * 1.57 }));
  placeAsset(scene, 'planter', [
    { part: 'box', geo: at(new THREE.BoxGeometry(3, 0.6, 1.2), 0, 0.3, 0), mat: std(0x5a5e66) },
    { part: 'hedge', geo: at(new THREE.BoxGeometry(2.7, 0.6, 0.95), 0, 0.85, 0), mat: std(0x2f6a35, { flatShading: true }) },
  ], planters);

  // cars: parked on the outer streets and in the alley lot
  const cars = [];
  for (const c of [40, 80]) for (const v of [-22, -14, 134, 142, 150]) for (const side of [-1, 1]) {
    if (R() < 0.3) continue;
    cars.push({ x: c + side * 3, z: v + R() * 2, ry: side > 0 ? 0 : Math.PI });
    if (R() < 0.8) cars.push({ x: v + R() * 2, z: c + side * 3, ry: Math.PI / 2 + (side > 0 ? 0 : Math.PI) });
  }
  for (const z of [51.5, 54.5, 57.5, 63.5, 66.5]) if (R() < 0.85) cars.push({ x: 4, z, ry: Math.PI / 2 + (R() < 0.5 ? 0 : Math.PI) });
  const clearOfCamps = (p) => CAMPS.every((c) => Math.hypot(p.x - c.x, p.z - c.z) > (c.leash || 10) + 3);
  const parked = cars.filter(clearOfCamps);
  const carParts = [
    { part: 'body', geo: at(new THREE.BoxGeometry(1.9, 0.75, 4.3), 0, 0.6, 0), mat: std(0xffffff, { metalness: 0.6, roughness: 0.35 }), tint: true },
    { part: 'body', geo: at(new THREE.BoxGeometry(1.7, 0.65, 2.3), 0, 1.25, -0.2), mat: std(0x0e131d, { metalness: 0.9, roughness: 0.15 }) },
    { part: 'lights', geo: at(new THREE.BoxGeometry(1.6, 0.14, 0.06), 0, 0.75, 2.16), mat: neon(0xfff1dd, 2.2), noShadow: true },
    { part: 'lights', geo: at(new THREE.BoxGeometry(1.6, 0.12, 0.06), 0, 0.8, -2.16), mat: neon(0xff1a28, 2.5), noShadow: true },
  ];
  placeAsset(scene, 'parked-car', carParts, parked, { colors: [0xe8eaee, 0x9aa0aa, 0x1a1d24, 0xb3222b, 0x23407e, 0x3f8f9a, 0x5c6270].map((c) => new THREE.Color(c)) });

  // dumpsters in the alley (west of the camp)
  placeAsset(scene, 'dumpster', [{ part: 'bin', geo: at(new THREE.BoxGeometry(2.6, 1.4, 1.5), 0, 0.7, 0), mat: std(0x2f5a46) }, { part: 'lid', geo: at(new THREE.BoxGeometry(2.7, 0.12, 1.6), 0, 1.45, 0), mat: std(0x1b1f25) }],
    [{ x: 1.8, z: 70, ry: Math.PI / 2 }, { x: 30, z: 72.5, ry: 0 }].filter((p) => clear(p.x, p.z, 1, 2)));

  // construction site: crane, containers, pipes, barriers, cones
  crane(scene, anim);
  const containers = [{ x: 104, z: 4, ry: 0 }, { x: 104, z: 4, y: 2.6, ry: 0 }, { x: 117, z: 18, ry: Math.PI / 2 }, { x: 110, z: 9, ry: 0.15 }];
  placeAsset(scene, 'cargo-container', [ // GPU/PSU shipping crates: ribbed shell + cyan status strip until the Tripo GLB lands
    { part: 'container', geo: at(new THREE.BoxGeometry(6, 2.6, 2.4), 0, 1.3, 0), mat: std(0xffffff, { roughness: 0.6 }), tint: true },
    { part: 'container', geo: at(new THREE.BoxGeometry(6.1, 0.18, 2.5), 0, 2.5, 0), mat: std(0x1b1f27, { metalness: 0.7, roughness: 0.4 }) },
    { part: 'container', geo: at(new THREE.BoxGeometry(5.2, 0.08, 2.42), 0, 1.9, 0), mat: neon(0x3fd6ff, 2), noShadow: true },
  ], containers,
    { colors: [0xa8323a, 0x2f5bd6, 0x6c7480, 0x2a8a8f].map((c) => new THREE.Color(c)) });
  const barriers = [];
  for (let z = 3; z < 31; z += 2.2) barriers.push({ x: 120.5, z, ry: Math.PI / 2 });
  for (let x = 100; x < 120; x += 2.2) if (clear(x, 28, 1)) barriers.push({ x, z: 28, ry: 0 });
  placeAsset(scene, 'road-barrier', [{ part: 'barrier', geo: at(new THREE.BoxGeometry(2, 0.9, 0.6), 0, 0.45, 0), mat: std(0xc9ccd2) }, { part: 'barrier', geo: at(new THREE.BoxGeometry(2, 0.14, 0.62), 0, 0.72, 0), mat: std(0xb3222b) }], barriers);
  const cones = scatter(inBlock('build', 2), 0.25, 61, 0.5, 3);
  // PC-part safety beacon (Astra concept art/tripo-src/traffic-cone): red shell, white bands, black vented base, cyan ring
  placeAsset(scene, 'traffic-cone', [
    { part: 'cone', geo: at(new THREE.BoxGeometry(0.62, 0.1, 0.62), 0, 0.05, 0), mat: std(0x1c1f25, { roughness: 0.6 }) },
    { part: 'cone', geo: at(new THREE.ConeGeometry(0.25, 0.72, 12), 0, 0.46, 0), mat: std(0xb3222b, { roughness: 0.4, metalness: 0.2 }) },
    { part: 'cone', geo: at(new THREE.CylinderGeometry(0.105, 0.135, 0.09, 12), 0, 0.6, 0), mat: std(0xe8eaee, { roughness: 0.3 }) },
    { part: 'cone', geo: at(new THREE.CylinderGeometry(0.17, 0.2, 0.08, 12), 0, 0.33, 0), mat: std(0xe8eaee, { roughness: 0.3 }) },
    { part: 'cone', geo: at(new THREE.CylinderGeometry(0.155, 0.155, 0.025, 12), 0, 0.46, 0), mat: neon(0x3fd6ff, 2.5), noShadow: true },
  ], cones);

  // data-center yard: server rack rows with blinking LEDs
  const racks = [];
  for (const x of [113, 117]) for (let z = 51; z <= 69.5; z += 1.3) if (clear(x, z, 0.6)) racks.push({ x, z, ry: x < 115 ? -Math.PI / 2 : Math.PI / 2 });
  const led = document.createElement('canvas'); led.width = 64; led.height = 128; const lq = led.getContext('2d'); const LR = rng(3);
  lq.fillStyle = '#000'; lq.fillRect(0, 0, 64, 128);
  for (let y = 6; y < 124; y += 8) { lq.fillStyle = '#0a0f18'; lq.fillRect(4, y, 56, 6); for (let k = 0; k < 4; k++) if (LR() < 0.6) { lq.fillStyle = LR() < 0.75 ? '#3fd6ff' : '#ff2a3a'; lq.fillRect(8 + k * 6, y + 2, 3, 2); } }
  const ledTex = new THREE.CanvasTexture(led); ledTex.colorSpace = THREE.SRGBColorSpace;
  const front = new THREE.PlaneGeometry(0.85, 2.3); front.rotateY(0); at(front, 0, 1.2, 0.61);
  placeAsset(scene, 'yard-rack', [
    { part: 'cabinet', geo: at(new THREE.BoxGeometry(0.95, 2.4, 1.2), 0, 1.2, 0), mat: std(0x161b26, { metalness: 0.7, roughness: 0.35 }) },
    { part: 'ledpanel', geo: front, mat: new THREE.MeshBasicMaterial({ map: ledTex, color: new THREE.Color(2, 2, 2), toneMapped: false }), noShadow: true },
  ], racks);
  // overhead cable tray above the racks
  // overhead cable tray (Astra art/tripo-src/world/cable-tray): 4u ladder segments with black/crimson cable bundles
  const traySeg = []; for (let z = 52.7; z < 69; z += 3.8) traySeg.push({ x: 115, y: 3.0, z });
  placeAsset(scene, 'world-cable-tray', [
    { part: 'tray', geo: at(new THREE.BoxGeometry(0.06, 0.22, 3.8), -0.27, 0.11, 0), mat: std(0x3a4252, { metalness: 0.8 }) },
    { part: 'tray', geo: at(new THREE.BoxGeometry(0.06, 0.22, 3.8), 0.27, 0.11, 0), mat: std(0x3a4252, { metalness: 0.8 }) },
    { part: 'tray', geo: at(new THREE.BoxGeometry(0.46, 0.1, 3.8), 0, 0.07, 0), mat: std(0x15181e, { roughness: 0.6 }) },
    { part: 'tray', geo: at(new THREE.BoxGeometry(0.16, 0.08, 3.8), 0.05, 0.14, 0), mat: std(0x8e1d26, { roughness: 0.5 }) },
    { part: 'tray', geo: at(new THREE.BoxGeometry(0.5, 0.05, 0.12), 0, 0.2, 0.9), mat: neon(0x3fd6ff, 1.8), noShadow: true },
  ], traySeg, { shadow: false });

  // billboards in the shop plaza (logo file / plain colour)
  billboard(scene, 60, 3, 0, 'brand/logo_pc_worth_v2.png');
  billboard(scene, 4, 92, Math.PI / 2, 'brand/logo_tagline_white.png', null, 721 / 2341); // official file as-is (no slogan_lockup.png yet)
}

// Server-rack lifter crane (Astra concept art/tripo-src/tower-crane): mast + slowly slewing jib + swaying cable-spool hook.
function crane(scene, anim) {
  const m = std(0x2a3550, { metalness: 0.6, roughness: 0.45 }), red = std(0xb3222b, { metalness: 0.5 });
  const mesh = (geo, mat, x, y, z, g) => { const o = new THREE.Mesh(geo, mat); o.position.set(x, y, z); o.castShadow = true; g.add(o); return o; };
  const c = assemble('tower-crane', {
    mast: () => { const g = new THREE.Group(); mesh(new THREE.BoxGeometry(3, 0.6, 3), std(0x3a3f4a), 0, 0.3, 0, g); mesh(new THREE.BoxGeometry(1.2, 29.5, 1.2), m, 0, 14.75, 0, g);
      for (const [x, z] of [[0.62, 0], [-0.62, 0]]) mesh(new THREE.BoxGeometry(0.06, 28, 0.12), neon(0x3fd6ff, 2.2), x, 14.5, z, g); return g; },
    jib: () => { const g = new THREE.Group(); mesh(new THREE.BoxGeometry(1, 1, 30), m, 0, 0.5, -8, g); mesh(new THREE.BoxGeometry(1.1, 0.3, 30.2), red, 0, 1.1, -8, g);
      for (let k = 0; k < 3; k++) mesh(new THREE.BoxGeometry(2, 0.5, 3), std(0x2b2f38, { metalness: 0.7 }), 0, 0.1 + k * 0.55, 6, g); // server-blade counterweight
      mesh(new THREE.BoxGeometry(1.6, 1.6, 1.6), std(0x1c3a6e, { metalness: 0.5, roughness: 0.2 }), 0, -0.9, 0.8, g);
      mesh(new THREE.SphereGeometry(0.3, 8, 6), neon(0xff2030, 4), 0, 1.2, -23, g); return g; },
    hook: () => { const g = new THREE.Group(); mesh(new THREE.CylinderGeometry(0.04, 0.04, 7, 4), std(0x15181e), 0, 3.5, 0, g);
      const spool = mesh(new THREE.TorusGeometry(0.8, 0.3, 8, 16), std(0x1a1c22, { roughness: 0.8 }), 0, -0.6, 0, g); spool.rotation.y = Math.PI / 2; return g; },
  });
  c.position.set(113, 0, 0);
  c.addEventListener('assembled', () => { const j = c.parts.jib, h = c.parts.hook; if (j && h) { j.add(h); h.position.y -= j.position.y; h.userData.base = h.position.y; } });
  scene.add(c); anim.push((dt) => c.tick(dt));
}

// Billboard (Astra art/tripo-src/billboard): frame + LED lip as Tripo parts; the face stays the official logo file / plain colour.
function billboard(scene, x, z, ry, file, color, aspect = 317 / 1388) {
  const g = new THREE.Group(); g.position.set(x, 0, z); g.rotation.y = ry;
  const fr = assemble('billboard', {
    frame: () => { const f = new THREE.Group();
      for (const sx of [-4, 4]) { const p = new THREE.Mesh(new THREE.BoxGeometry(0.35, 7, 0.35), std(0x2a303c, { metalness: 0.8 })); p.position.set(sx, 3.5, -0.3); p.castShadow = true; f.add(p); }
      const back = new THREE.Mesh(new THREE.BoxGeometry(12, 4.4, 0.4), std(0x0b1020)); back.position.y = 8.4; back.castShadow = true; f.add(back); return f; },
    lip: () => new THREE.Mesh(new THREE.BoxGeometry(12.2, 0.12, 0.6), neon(0x3fd6ff, 2)),
  });
  g.add(fr);
  const face = file
    ? new THREE.MeshBasicMaterial({ map: logoTex(file), transparent: true, toneMapped: false, color: new THREE.Color(1.4, 1.4, 1.4) })
    : new THREE.MeshBasicMaterial({ color: new THREE.Color(color).multiplyScalar(1.3), toneMapped: false });
  const fw = file ? 10.5 : 11.6, fh = file ? 10.5 * aspect : 4;
  const f = new THREE.Mesh(new THREE.PlaneGeometry(fw, fh), face); f.position.set(0, 8.4, 0.21); g.add(f);
  scene.add(g);
}
