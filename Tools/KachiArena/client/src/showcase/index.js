// Lobby hero showcase: one small Three.js renderer (the only extra WebGL context) + gacha-style card overlay.
// The DOM node persists across lobby re-renders; it disposes itself when the lobby hides or the node is dropped.
import * as THREE from 'three';
import { HEROES } from '@kachi/shared/src/heroes.js';
import { META, heroBars } from './meta.js';
import { buildFx, buildAction } from './fx.js';
import { buildSplash } from './splash.js';
import './showcase.css';

const esc = (s) => String(s ?? '').replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

let S = null;

function create() {
  const el = document.createElement('div');
  el.className = 'showcase';
  el.innerHTML = `<div class="sc-bg"></div><div class="sc-rays"></div><div class="sc-motif"></div><div class="sc-water"></div>
    <canvas class="sc-gl"></canvas><div class="sc-vignette"></div><div class="sc-card"></div>
    <svg class="sc-frame" viewBox="0 0 100 100" preserveAspectRatio="none"><path d="M0 9 V0 H9 M91 0 H100 V9 M100 91 V100 H91 M9 100 H0 V91" /></svg>
    <div class="sc-taken"></div><div class="sc-ghost"><svg viewBox="0 0 100 200" preserveAspectRatio="xMidYMax meet"><path d="M50 18c11 0 18 9 18 21s-7 22-18 22-18-10-18-22 7-21 18-21zm-30 60c4-9 16-13 30-13s26 4 30 13l8 50-12 3-6-34-4 40 4 63H58l-8-58-8 58H30l4-63-4-40-6 34-12-3z"/></svg><span>Loading art</span></div>`;
  const canvas = el.querySelector('.sc-gl');
  const renderer = new THREE.WebGLRenderer({ canvas, alpha: true, antialias: true, powerPreference: 'high-performance' });
  renderer.setPixelRatio(Math.min(devicePixelRatio, 1.5));
  renderer.outputColorSpace = THREE.SRGBColorSpace;
  renderer.toneMapping = THREE.ACESFilmicToneMapping; renderer.toneMappingExposure = 1.15;
  const scene = new THREE.Scene();
  const camera = new THREE.PerspectiveCamera(30, 1, 0.1, 50);
  camera.position.set(0, 1.7, 7.8); camera.lookAt(0, 1.6, 0);
  scene.add(new THREE.HemisphereLight(0xcfe0ff, 0x0d1b3d, 1.4));
  const key = new THREE.DirectionalLight(0xffffff, 2.4); key.position.set(2.5, 4, 4); scene.add(key);
  const rimR = new THREE.DirectionalLight(0xff3d45, 3.2); rimR.position.set(-3, 2.5, -3); scene.add(rimR);
  const rimC = new THREE.DirectionalLight(0x3fd6ff, 2.6); rimC.position.set(3, 1.5, -3); scene.add(rimC);
  const pivot = new THREE.Group(); scene.add(pivot);
  const s = { el, canvas, renderer, scene, camera, pivot, rimR, rimC, clock: new THREE.Clock(), heroId: null, model: null, fx: null,
    st: [0, 0], actT: 9, action: null, boost: 0, tilt: [0, 0], w: 0, h: 0, token: 0 };
  // mouse parallax tilt
  el.addEventListener('pointermove', (e) => {
    const r = el.getBoundingClientRect();
    s.tilt = [(e.clientX - r.left) / r.width - 0.5, (e.clientY - r.top) / r.height - 0.5];
  });
  el.addEventListener('pointerleave', () => { s.tilt = [0, 0]; });
  s.ro = new ResizeObserver(() => resize(s)); s.ro.observe(el);
  s.raf = requestAnimationFrame(() => loop(s));
  return s;
}

function resize(s) {
  const w = s.el.clientWidth, h = s.el.clientHeight; if (!w || !h) return;
  s.w = w; s.h = h;
  s.renderer.setSize(w, h, false);
  s.camera.aspect = w / h;
  const wide = w / h > 1.15;
  s.el.classList.toggle('narrow', !wide);
  // push the hero right of the card on wide stages
  if (wide) s.camera.setViewOffset(w, h, -w * 0.17, 0, w, h); else s.camera.clearViewOffset();
  s.camera.updateProjectionMatrix();
}

function loop(s) {
  if (S !== s) return;
  const lobby = document.getElementById('lobby');
  if (!s.el.isConnected || !lobby || lobby.classList.contains('hidden')) { disposeShowcase(); return; }
  s.raf = requestAnimationFrame(() => loop(s));
  const dt = Math.min(s.clock.getDelta(), 0.05), t = s.clock.elapsedTime;
  s.boost = Math.max(0, s.boost - dt * 0.8);
  // smoothed tilt, action envelope: fast attack, eased release
  s.st[0] += (s.tilt[0] - s.st[0]) * Math.min(1, dt * 4); s.st[1] += (s.tilt[1] - s.st[1]) * Math.min(1, dt * 4);
  s.actT += dt; const at = s.actT, act = at < 0.12 ? at / 0.12 : Math.exp(-(at - 0.12) * 3.2);
  const punch = at < 1.6 ? act : 0;
  s.pivot.rotation.y = s.st[0] * 0.22; s.pivot.rotation.x = s.st[1] * 0.06;
  s.pivot.scale.setScalar(1 + punch * 0.07); s.pivot.position.y = -punch * 0.12;
  const slide = Math.min(1, at / 0.5), e = 1 - Math.pow(1 - slide, 4);   // reveal: slide in from the side
  s.pivot.position.x = (1 - e) * 2.6;
  if (s.model) s.model.material.uniforms.uSlide.value = 1 - e;
  if (s.model) { const u = s.model.material.uniforms; u.uTime.value = t; u.uAct.value = punch; u.uTilt.value.set(s.st[0], -s.st[1]); }
  s.action?.update(at, punch);
  s.fx?.update(t, s.h * s.renderer.getPixelRatio() * 0.012, s.boost);
  s.rimR.intensity = 3.2 + Math.sin(t * 1.3) * 0.5;
  const [tx, ty] = s.st;
  s.el.style.setProperty('--tx', tx.toFixed(3)); s.el.style.setProperty('--ty', ty.toFixed(3));
  s.renderer.render(s.scene, s.camera);
}

function clearModel(s) {
  if (!s.model) return;
  s.pivot.remove(s.model); disposeTree(s.model); s.model = null;
}

async function setHero(s, id) {
  s.heroId = id; const token = ++s.token;
  const m = META[id] || META['kachi-feudal'];
  s.el.dataset.theme = m.theme;
  s.el.style.setProperty('--c1', '#' + m.c1.toString(16).padStart(6, '0'));
  s.el.style.setProperty('--c2', '#' + m.c2.toString(16).padStart(6, '0'));
  // fx
  if (s.fx) { s.scene.remove(s.fx.group); disposeTree(s.fx.group); }
  s.fx = buildFx(m.theme, m.c1, m.c2); s.scene.add(s.fx.group); s.boost = 1.2;
  s.rimC.color.set(m.c2);
  if (s.action) { s.scene.remove(s.action.group); disposeTree(s.action.group); }
  s.action = buildAction(m.act || 'slash', m.c1, m.c2); s.scene.add(s.action.group);
  s.el.classList.add('loading');
  const mesh = await buildSplash(id, m.c1, m.c2);
  if (token !== s.token || S !== s) { if (mesh) disposeTree(mesh); return; }
  clearModel(s); s.el.classList.remove('loading');
  s.el.classList.toggle('no-art', !mesh);
  if (mesh) { s.pivot.add(mesh); s.model = mesh; }
  else { clearTimeout(s.retry); s.retry = setTimeout(() => { if (S === s && s.heroId === id && !s.model) setHero(s, id); }, 8000); return; } // never show turnaround art; wait for splash
  s.actT = 0;
}

function disposeTree(o) {
  o.traverse((n) => {
    n.geometry?.dispose();
    const ms = Array.isArray(n.material) ? n.material : n.material ? [n.material] : [];
    for (const mt of ms) { for (const v of Object.values(mt)) if (v?.isTexture) v.dispose(); mt.dispose(); }
  });
}

function cardHtml(id, roleIcon) {
  const h = HEROES[id], m = META[id] || {}, ab = h.abilities || {};
  const [pre, ...rest] = h.name.split(' '); const nm = rest.join(' ') || pre;
  const bars = heroBars(id).map(([k, v, txt], i) => `<div class="sc-stat" style="--v:${v.toFixed(3)};--i:${i}"><span>${k}</span><i><b></b></i><em>${esc(txt)}</em></div>`).join('');
  const chips = ['Q', 'W', 'E', 'R'].map((k, i) => { const a = ab[k] || {};
    return `<div class="sc-skill ${k === 'R' ? 'ult' : ''}" tabindex="0" style="--i:${i}"><kbd>${k}</kbd><span>${esc(a.name || '')}</span>
      <div class="sc-tip"><b>${esc(a.name || '')}</b><small>${k === 'R' ? 'ULTIMATE · ' : ''}${a.mp ?? 0} MP · ${a.cd ?? 0}s</small><p>${esc(a.desc || '')}</p></div></div>`; }).join('');
  return `<div class="sc-emblem"><span class="sc-role">${roleIcon ? roleIcon(h.role) : ''}</span><span>${esc(h.role)}<b>${esc(m.element || '')}</b></span></div>
    <div class="sc-pre">${esc(pre)}</div><h2 class="sc-name" style="font-size:calc(clamp(54px, 9.5vh, 112px) * ${Math.min(1, 7 / Math.max(1, nm.length)).toFixed(3)})">${esc(nm)}</h2>
    <div class="sc-title"><i></i>${esc(m.title || '')}</div>
    <p class="sc-desc">${esc(h.desc || '')}</p>
    <div class="sc-stats">${bars}</div>
    <div class="sc-skills">${chips}</div><div class="sc-sweep"></div>`;
}

/** Mount (or move) the persistent showcase into `slot` and show `heroId`. */
export function mountShowcase(slot, heroId, { roleIcon, takenBy } = {}) {
  if (!S) S = create();
  if (S.el.parentNode !== slot) slot.appendChild(S.el);
  resize(S);
  S.el.querySelector('.sc-taken').textContent = takenBy ? `Picked by ${takenBy}` : '';
  S.el.classList.toggle('taken', !!takenBy);
  if (heroId !== S.heroId) {
    const card = S.el.querySelector('.sc-card');
    card.innerHTML = cardHtml(heroId, roleIcon);
    S.el.querySelector('.sc-motif').innerHTML = `<div>${roleIcon ? roleIcon(HEROES[heroId].role) : ''}</div>`;
    S.el.querySelector('.sc-water').textContent = HEROES[heroId].name.replace(/^Kachi\s*/, '');
    S.el.classList.remove('enter'); void S.el.offsetWidth; S.el.classList.add('enter');
    setHero(S, heroId);
  }
}

export function disposeShowcase() {
  const s = S; if (!s) return; S = null;
  cancelAnimationFrame(s.raf); clearTimeout(s.retry); s.ro.disconnect();
  clearModel(s);
  disposeTree(s.scene);
  s.renderer.dispose(); s.renderer.forceContextLoss();
  s.el.remove();
}
