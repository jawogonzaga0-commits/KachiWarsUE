import { NEW_HERO_PARTS, newHeroWarmObjs } from './render/vfx/newheroes.js';
import { bubblePrewarm } from './render/vfx/statuses.js';
import { CreepVisual } from './render/creeps.js';
import { warmUp as partsWarmUp } from './render/parts.js';
import { warmWorldParts, worldPartMaterials, WORLD_ASSETS } from './render/world/instparts.js';
import '@fontsource/montserrat/600.css';
import '@fontsource/montserrat/800-italic.css';
import '@fontsource/montserrat/900-italic.css';
import './style.css';
import hudSkinCss from './render/hud-skin.css?raw';
import { assetUrl } from './asset-url.js';
{
  const st = document.createElement('style');
  st.id = 'ka-hud-skin';
  st.textContent = hudSkinCss.replace(/url\(\s*(?:\.\/|\/)?ui\//g, `url(${assetUrl('ui/')}`);
  document.head.appendChild(st);
}
import * as THREE from 'three';
import { HEROES } from '@kachi/shared/src/heroes.js';
import { Net } from './net.js';
import { showResume, hideResume, saveSession, loadSession, clearSession } from './resume.js';
import { createScene, CameraRig, animateProps, safePixelRatio } from './render/scene.js';
import { Units, androidPrewarmObjs } from './render/units.js';
import { timeDomePrewarm } from './render/vfx/android-fx.js';
import { droneWarmObj, rackWarmObj } from './render/vfx/drone.js';
import { Effects } from './render/effects.js';
import { flushLive, disposeTree } from './render/dispose.js';
import { Actions } from './render/actions.js';
import { lifeFx, showEndPose, closeEndPose } from './render/life.js';
import { Hud } from './render/hud.js';
import { ModesHud, chatLog } from './modes-ui.js';
import * as audio from './audio/audio.js';
import { initControls } from './input/controls.js';
import { Quality } from './render/quality.js';
import { PerfHud } from './render/perfhud.js';
import { ShopWorld } from './render/shops.js';
import { RuneWorld } from './render/runes.js';
import { TeleportWorld } from './render/teleports.js';
import { preloadCreeps, proceduralCreep } from './render/creeps.js';
import { initLightPool, updateLightPool } from './render/lightpool.js';
import { CREEPS } from '@kachi/shared/src/creeps.js';
import { getTex, TEX } from './render/vfx/system.js';
import * as SkeletonUtils from 'three/examples/jsm/utils/SkeletonUtils.js';
const creepGlbs = preloadCreeps(); // fetch creep models while the player is in the lobby

// Kachi Wars launch params + subpath-safe WebSocket URL resolution.
const QP = new URLSearchParams(location.search);
function resolveWsUrl() {
  const override = window.KACHI_SERVER || QP.get('ws') || QP.get('server') || import.meta.env.VITE_WS_URL;
  if (override) return override;
  if (location.protocol.startsWith('http') && location.port !== '5180') {
    const baseHref = location.pathname.endsWith('/') || location.pathname.endsWith('.html')
      ? location.href
      : `${location.origin}${location.pathname}/${location.search}${location.hash}`;
    const u = new URL('ws', baseHref);
    u.protocol = u.protocol === 'https:' ? 'wss:' : 'ws:';
    return u.toString();
  }
  return `ws://${location.hostname || 'localhost'}:7350`;
}
function readKwStoredName() {
  try {
    const ignEl = document.querySelector('#kw-acct b');
    if (ignEl && ignEl.textContent && ignEl.textContent.trim()) return ignEl.textContent.trim();
  } catch {}
  for (const key of ['kw_lobby_user', 'kw_user', 'kw_auth_user', 'pcworth_user', 'pcworth_profile']) {
    try {
      const raw = localStorage.getItem(key);
      if (!raw) continue;
      const trimmed = raw.trim();
      if (!trimmed) continue;
      if (trimmed.startsWith('{')) {
        const obj = JSON.parse(trimmed);
        const u = obj?.ign || obj?.username || obj?.name || obj?.displayName;
        if (typeof u === 'string' && u.trim()) return u.trim();
      } else {
        return trimmed;
      }
    } catch {}
  }
  return '';
}
function parseQuerySettings(qp) {
  const out = {};
  const mode = qp.get('mode');
  if (mode === 'kills' || mode === 'score') out.mode = mode;
  const kt = Number(qp.get('killTarget'));
  if ([20, 30, 50, 100].includes(kt)) out.killTarget = kt;
  const pick = qp.get('pick');
  if (['normal', 'random', 'select'].includes(pick)) out.pick = pick;
  for (const [param, key] of [['duels', 'duels'], ['rpg', 'rpg'], ['noCd', 'noCd']]) {
    const v = qp.get(param);
    if (v === '1' || v === 'true') out[key] = true;
    else if (v === '0' || v === 'false') out[key] = false;
  }
  return Object.keys(out).length ? out : null;
}
function sanitizeReturnUrl(raw) {
  const fallback = '../';
  if (!raw || typeof raw !== 'string') return fallback;
  const trimmed = raw.trim();
  if (!trimmed || trimmed.startsWith('//') || /^[\s\u0000-\u001f]*(javascript|data|vbscript):/i.test(trimmed)) {
    return fallback;
  }
  try {
    const resolved = new URL(trimmed, location.href);
    if (resolved.origin !== location.origin) return fallback;
    if (resolved.protocol !== 'http:' && resolved.protocol !== 'https:') return fallback;
    return /^[a-zA-Z][a-zA-Z\d+\-.]*:/.test(trimmed)
      ? (resolved.pathname + resolved.search + resolved.hash)
      : trimmed;
  } catch {
    return fallback;
  }
}

const WS_URL = resolveWsUrl();
const RETURN_URL = sanitizeReturnUrl(QP.get('return'));
const qpName = (QP.get('name') || '').trim();
const kwName = qpName || readKwStoredName();
const savedKaName = (() => { try { return (localStorage.getItem('ka-name') || '').trim(); } catch { return ''; } })();
const initialName = (kwName || savedKaName).slice(0, 24);
if (kwName && initialName) { try { localStorage.setItem('ka-name', initialName); } catch {} }
let autoCreatePending = QP.get('autoCreate') === '1' || QP.get('autoCreate') === 'true';
let pendingSettings = parseQuerySettings(QP);
const launchedFromHub = autoCreatePending || QP.has('name') || QP.has('return') || QP.get('skipIntro') === '1';

const $ = (s) => document.querySelector(s);
const net = new Net(WS_URL);
const state = { playerId: null, room: null, name: initialName, named: !!initialName, inGame: false, players: [] };

import { renderLobby as drawLobby, TEAM_NAME } from './lobby.js';
const renderLobby = (err) => drawLobby(state, net, err);
const esc = (s) => String(s ?? '').replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

// ---------------- Game ----------------
let gfx = null;
function initGfx() {
  if (gfx) return gfx;
  const { renderer, scene, camera, post, composer, bloom, sun } = createScene($('#game'));
  const rig = new CameraRig(camera, renderer.domElement);
  camera.userData.target = rig.target;
  gfx = { renderer, scene, camera, rig, units: new Units(scene), fx: new Effects(scene), hud: new Hud($('#hud')) };
  gfx.fx.units = gfx.units;
  gfx.quality = new Quality({ renderer, composer, bloom, sun }); // auto graphics governor (F1: Auto/High/Medium)
  if (import.meta.env.DEV) window.__kaGfx = gfx; // dev-only hook for VFX screenshot QA
  gfx.actions = new Actions(scene, gfx.units, gfx.fx);
  CreepVisual.hooks = { burst: (x, z, c, r) => gfx.fx.burst(x, z, c, r), shake: (a) => gfx.actions.shake(a), loot: (x, z) => { gfx.fx.shock(x, z, 5, 0xffffff); gfx.fx.burst(x, z, 0xb06bff, 4); } };
  initLightPool(scene); // fixed point-light count (creep glow lights are pooled, render/lightpool.js)
  if (location.search.includes('kadebug')) window.__ka = { gfx, net, state, lifeFx, showEndPose, rig }; // capture/debug hook (skill frames)
  if (location.search.includes('kaold')) globalThis.__kaOldVfx = true; // audit captures: render the pre-boost VFX
  if (location.search.includes('kadebug')) globalThis.__kaLvl = +new URLSearchParams(location.search).get('kalvl') || 0; // VFX level-tier captures
  gfx.shops = new ShopWorld(scene); gfx.hud.shopWorld = gfx.shops; gfx.runes = new RuneWorld(scene); gfx.tps = new TeleportWorld(scene); // runes (render/runes.js)
  gfx.hud.onBuy = (itemId, shopId) => { gfx.shops.nod(shopId || gfx.shops.npcs.find((n) => n.wasNear)?.s.id); net.send(shopId ? { t: 'buy', itemId, shopId } : { t: 'buy', itemId }); };
  gfx.hud.onSell = (slot, shopId) => (gfx.shops.sold(shopId), net.send(shopId ? { t: 'sell', slot, shopId } : { t: 'sell', slot }));
  { const ui = gfx.hud.shopUI, open = ui.openFor.bind(ui); ui.openFor = (shop) => { if (ui.shop?.id !== shop?.id || ui.el.classList.contains('hidden')) gfx.shops.talk(shop?.id); open(shop); }; } // NPC talks when its shop opens
  gfx.hud.onBuyback = () => net.send({ t: 'buyback' });
  gfx.hud.onLevelSkill = (slot) => net.send({ t: 'levelSkill', slot });
  gfx.hud.onTeleport = (mode, targetId) => net.send(mode === 'ally' ? { t: 'teleport', mode, targetId } : { t: 'teleport', mode });
  gfx.modes = new ModesHud($('#hud'), net, (on) => { gfx.perf = on; renderer.setPixelRatio(on ? Math.min(0.75, safePixelRatio(1.5)) : safePixelRatio(1.5)); renderer.setSize(innerWidth, innerHeight, false); });
  const ray = new THREE.Raycaster(), plane = new THREE.Plane(new THREE.Vector3(0, 1, 0), 0), ndc = new THREE.Vector2(), hit = new THREE.Vector3();
  const groundAt = (cx, cy) => {
    ndc.set((cx / innerWidth) * 2 - 1, -(cy / innerHeight) * 2 + 1);
    ray.setFromCamera(ndc, camera);
    return ray.ray.intersectPlane(plane, hit) ? { x: hit.x, z: hit.z } : null;
  };
  $('#minimap').addEventListener('mousedown', (e) => {
    const k = 120 / e.target.width, x = e.offsetX * k, z = e.offsetY * k;
    if (e.button === 2) { net.send({ t: 'move', x, z }); gfx.fx.marker(x, z); }
    else { rig.follow = false; rig.target.set(x, 0, z); }
  });
  $('#minimap').addEventListener('contextmenu', (e) => e.preventDefault());
  gfx.controls = initControls({ net, state, gfx, groundAt, audio }); // input/controls.js: WC3 keys, aim guides, item actives, F1 help
  const _pm = new THREE.Matrix4(), _fr = new THREE.Frustum();
  gfx.perfHud = new PerfHud(net); // F3 FPS/ping counter + FPS limit (F1 settings)
  let last = performance.now();
  const loop = (now) => {
    if (!gfx.perfHud.shouldRender(now)) return requestAnimationFrame(loop);
    gfx.perfHud.frame(now - last);
    const dt = Math.min(0.1, (now - last) / 1000); last = now;
    if (state.inGame) {
      camera.updateMatrixWorld(); _pm.multiplyMatrices(camera.projectionMatrix, camera.matrixWorldInverse); _fr.setFromProjectionMatrix(_pm); globalThis.__kaFrustum = _fr; // creeps.js: off-screen anim throttle
      const units = net.interpolated();
      const me = units.find((u) => u.owner === state.playerId);
      for (const m of net.dueSnaps()) { audio.onSnap(m, state.playerId); for (const f of m.fx || []) { if (!gfx.actions.onFx(f)) gfx.fx.spawn(f); gfx.hud.onItemFx(f, state.playerId); lifeFx(f, gfx); if (f.kind === 'creep-roar') gfx.units.views.get(f.id)?.creep?.roar(); if (f.kind.startsWith('legend-')) gfx.units.views.get(f.id)?.creep?.legendFx?.(f); gfx.hud.onWorldFx(f, m.units?.find((u) => u.owner === state.playerId)); } } // fx + sounds on the snapshot timeline
      gfx.actions.projState = net.projectiles();
      const sdt = dt * gfx.actions.update(dt); // hit-stop slows the world briefly
      gfx.units.myId = state.playerId; gfx.units.sync(units, sdt); gfx.shops.update(sdt, net.latest()?.ground, units.find((u) => u.owner === state.playerId), units);
      gfx.fx.update(sdt);
      animateProps(dt);
      rig.update(dt, me);
      gfx.actions.applyShake(camera); updateLightPool(rig.target);
      gfx.runes.update(dt, net.latest()?.runes); gfx.tps.update(dt, units.find((u) => u.owner === state.playerId)); gfx.hud.runes = net.latest()?.runes;
      gfx.hud.ground = net.latest()?.ground; gfx.hud.update(units, camera, state.playerId, net.latest()?.score, net.latest()?.tick);
      gfx.modes.update(net.latest());
      if (gfx.perf) renderer.render(scene, camera); else post.render(); // -d: skip bloom
      gfx.quality.update(dt); gfx.quality.warm(scene, camera, dt);
    }
    requestAnimationFrame(loop);
  };
  requestAnimationFrame(loop);
  return gfx;
}
function nearestUnit(p) {
  let best = null, bd = 2.5;
  for (const u of net.latest()?.units || []) {
    const d = Math.hypot(u.x - p.x, u.z - p.z);
    if (u.hp > 0 && d < bd) { bd = d; best = u.id; }
  }
  return best;
}
function show(id) {
  for (const s of ['lobby', 'game', 'end']) $('#' + s).classList.toggle('hidden', s !== id);
  document.body.classList.toggle('kw-ingame', id === 'game');
}

function mountHubReturnBar() {
  if (document.getElementById('kw-hub-bar')) return;
  const bar = document.createElement('a');
  bar.id = 'kw-hub-bar';
  bar.href = RETURN_URL;
  bar.title = 'Return to Kachi Wars Hub';
  bar.setAttribute('aria-label', 'Return to Kachi Wars Hub');
  bar.innerHTML = '<span class="kw-hub-arrow" aria-hidden="true">&#8592;</span><span class="kw-hub-label">Kachi Wars Hub</span>';
  document.body.appendChild(bar);
}
mountHubReturnBar();

function startPrewarm(g) { if (g.prewarmed) return; g.prewarmed = true;
  // camp env-prop GLBs (render/world/camps.js) arrive after the warm-up: upload their textures the moment they load, not on first sight (50 ms hitch at camp-t3f-a)
  globalThis.__kaWarmMats = (mats) => { for (const m of mats) for (const k of ['map', 'normalMap', 'roughnessMap', 'metalnessMap', 'emissiveMap', 'aoMap']) if (m?.[k]) g.quality.renderer.initTexture(m[k]); }; // runs from the lobby (net 'room') so it is done before the match starts // compile creep + VFX materials now, not when the first creep walks on screen
    Promise.all([creepGlbs, androidPrewarmObjs().catch(() => []), partsWarmUp(['rune-crystal', 'holo-pylon', 'vfx-data-projectile', 'vfx-circuit-bolt', 'vfx-fibre-arrow', 'vfx-ribbon-hook', 'vfx-paste-syringe', 'vfx-wafer-shard', 'vfx-tower-drop', 'vfx-recon-drone', 'vfx-server-rack', 'tower-crane', ...NEW_HERO_PARTS]).catch(() => []), warmWorldParts(WORLD_ASSETS).catch(() => [])]).then(([list, android, partObjs]) => {
      partObjs = [...partObjs, ...worldPartMaterials().map((m) => new THREE.Mesh(new THREE.BoxGeometry(0.1, 0.1, 0.1), m))]; // city prop GLB materials (world/instparts.js)
      const objs = [...Object.keys(CREEPS).map((k) => proceduralCreep(k)), ...android, ...partObjs, timeDomePrewarm(), bubblePrewarm(), ...(g.fx.vfx?.warmObjs?.() || []), ...(g.actions.grand?.warmObjs?.() || []), droneWarmObj(), rackWarmObj(), ...newHeroWarmObjs(), ...g.shops.prewarmObjs()]; // + android shells / time dome (android.js, android-fx.js)
      for (const gl of list) if (gl) { const m = SkeletonUtils.clone(gl.scene); m.traverse((o) => { if (o.isMesh) o.castShadow = true; }); objs.push(m); }
      return g.quality.prewarm(g.scene, g.camera, objs, Object.keys(TEX).map(getTex));
    }).catch(() => {}).finally(() => { g.prewarmT = performance.now(); }); }
// Loading gate: if the effect warm-up (startPrewarm) is still running when the match starts, keep a "Preparing effects"
// cover with a progress bar over the game until it is done, so compile/upload hitches never land in visible play.
function prepGate(g) {
  if (g.prewarmT) return;
  const d = document.createElement('div'); d.className = 'prep-gate';
  Object.assign(d.style, { position: 'fixed', inset: 0, zIndex: 50, display: 'flex', flexDirection: 'column', alignItems: 'center', justifyContent: 'center', gap: '14px', background: '#070b18', color: '#e6ecf5', font: '700 15px Montserrat, sans-serif', letterSpacing: '0.12em' });
  d.innerHTML = '<div>PREPARING EFFECTS</div><div style="width:260px;height:6px;border-radius:3px;background:#1b2340;overflow:hidden"><i style="display:block;height:100%;width:0;background:#3fd6ff;transition:width .2s"></i></div>';
  document.body.appendChild(d); const bar = d.querySelector('i'), t0 = performance.now();
  const iv = setInterval(() => { bar.style.width = `${Math.round((g.quality?.warmP || 0) * 100)}%`;
    if (g.prewarmT || performance.now() - t0 > 30000) { clearInterval(iv); d.style.transition = 'opacity .3s'; d.style.opacity = 0; setTimeout(() => d.remove(), 320); } }, 100);
}
// ---------------- Net handlers ----------------
net.on('welcome', (m) => { state.playerId = m.playerId; if (m.token) state.token = m.token; });
net.on('room', (m) => {
  state.room = m;
  if (state.token && m.state !== 'end') saveSession({ token: state.token, code: m.code });
  if (pendingSettings && m.state === 'lobby' && m.hostId && m.hostId === state.playerId) {
    const s = pendingSettings;
    pendingSettings = null;
    net.send({ t: 'setSettings', settings: s });
  }
  if (m.state === 'lobby' && !state.inGame) { show('lobby'); renderLobby(); try { startPrewarm(initGfx()); } catch {} } // compile + upload everything while players pick heroes
  else if (m.state === 'end' && !state.inGame && !$('#lobby').classList.contains('hidden')) renderLobby(); // rematch vote: waiting for the others
});
net.on('start', (m) => {
  if (m.you) { state.playerId = m.you.playerId ?? m.you.id ?? state.playerId; state.myTeam = m.you.team; }
  net.resetSnaps();
  const g = initGfx();
  g.units.clear(); g.hud.clear();
  flushLive(g.fx, g.scene); flushLive(g.actions, g.scene); for (const p of g.actions.projs?.values() || []) { g.scene.remove(p.g); if (p.body) p.g.remove(p.body); disposeTree(p.g); } g.actions.projs?.clear(); // rematch: no effects/projectiles left from the last match
  startPrewarm(g);
  g.hud.names = Object.fromEntries((state.room?.players || []).map((p) => [p.id, p.name]));
  g.modes.names = g.hud.names; g.modes.active = true;
  const me = state.room?.players.find((p) => p.id === state.playerId);
  const hero = HEROES[me?.heroId];
  if (hero) for (const s of ['Q', 'W', 'E', 'R']) document.querySelector(`.slot[data-s=${s}]`).title = `${hero.abilities?.[s]?.name || hero[s]?.name || s}${hero.abilities?.[s]?.comboText ? " | " + hero.abilities[s].comboText : ""}`;
  if (hero?.awaken) document.querySelector('.slot[data-s=D]').title = `Awaken: ${hero.awaken.name} (level 10)`;
  state.inGame = true;
  audio.attach($('#game')); audio.startMusic();
  show('game'); prepGate(g);
});
net.on('chat', (m) => {
  chatLog.push(m); if (chatLog.length > 30) chatLog.shift();
  if (state.inGame && gfx) gfx.modes.add(m); else if (state.room?.state === 'lobby') renderLobby();
});
net.on('snap', (m) => { if (gfx) gfx.fx.statuses(m.units, m.wards, state.myTeam ?? m.units?.find((u) => u.owner === state.playerId)?.team); if (gfx) gfx.modes.onFx(m); if (!state.inGame) audio.onSnap(m, state.playerId); });
net.on('end', (m) => {
  state.inGame = false; clearSession(); if (gfx) { gfx.modes.active = false; gfx.actions.dimT = 0; gfx.actions.dim.style.opacity = 0; } // no Blackout dim left over the end screen / lobby (actions.update stops with the match)
  const me = state.room?.players.find((p) => p.id === state.playerId);
  const myTeam = state.myTeam || me?.team;
  const s = net.latest()?.score || {};
  const draw = !m.winner || m.winner === 'draw';
  const res = draw ? 'DRAW' : m.winner === myTeam ? 'VICTORY' : 'DEFEAT';
  audio.stinger(res === 'VICTORY');
  $('#end').innerHTML = `<div><img src="${assetUrl('brand/logo_pc_worth_v2.png')}" alt="PC Worth">
    <h1 class="sport ${res === 'DEFEAT' ? 'navy' : 'red'}">${res}</h1>
    <p class="sport" style="font-size:24px">${draw ? 'No winner' : TEAM_NAME[m.winner] + ' wins'} &nbsp; <span class="red">${s.A ?? 0}</span> : <span class="navy">${s.B ?? 0}</span></p>
    <button id="back">Back to lobby</button></div>`;
  show('end'); showEndPose($('#end'), me?.heroId || net.latest()?.units?.find((u) => u.owner === state.playerId)?.heroId, res); // hero model victory/defeat pose (render/life.js)
  $('#back').onclick = () => { closeEndPose(); net.send({ t: 'ready' }); show('lobby'); renderLobby(); }; // rematch vote: room returns to the lobby once every human is back
});
net.on('error', (m) => renderLobby(m.msg));
net.on('close', () => {
  state.connected = false;
  $('#reconnect').classList.remove('hidden');
  reconnect(1000);
});
// Seamless reconnect: retry with backoff, then resume the saved session (no screen).
function reconnect(wait) {
  setTimeout(() => net.connect().then(() => {
    state.connected = true;
    $('#reconnect').classList.add('hidden');
    const sess = loadSession();
    if (sess && state.room) net.send({ t: 'resume', token: sess.token });
    else backToLobby();
  }).catch(() => reconnect(Math.min(wait * 2, 10000))), wait);
}
function backToLobby(msg) {
  state.inGame = false; state.room = null;
  if (state.name) { net.send({ t: 'hello', name: state.name }); state.named = true; }
  show('lobby'); renderLobby(msg);
}
// Resume flow: session info -> full-page Continue/Surrender (in-match) or straight resume (lobby).
net.on('session', (m) => {
  const token = loadSession()?.token;
  if (m.state !== 'game') return net.send({ t: 'resume', token });
  showResume(m, {
    onContinue: () => net.send({ t: 'resume', token }),
    onSurrender: () => net.send({ t: 'surrender', token }),
  });
});
net.on('resumeFailed', () => { clearSession(); hideResume(); backToLobby(); });
net.on('surrendered', () => { clearSession(); backToLobby('You surrendered the match.'); });
function boot() {
  state.connected = true;
  const sess = loadSession();
  if (sess?.token && !autoCreatePending) {
    net.send({ t: 'session', token: sess.token });
    return;
  }
  if (autoCreatePending && sess?.token) clearSession();
  if (state.name) {
    net.send({ t: 'hello', name: state.name });
    state.named = true;
  }
  if (autoCreatePending && state.name) {
    autoCreatePending = false;
    net.send({ t: 'createRoom' });
  }
  renderLobby();
}

renderLobby();
const ov = document.createElement('div'); ov.id = 'reconnect'; ov.className = 'hidden'; ov.innerHTML = '<div class="glass"><div class="spinner"></div><b>Disconnected</b> — reconnecting…</div>'; document.body.appendChild(ov);
net.connect().then(boot).catch((e) => { renderLobby(e.message); reconnect(2000); });

// First-visit intro cinematic: lazy chunk, never blocks the game (docs/INTRO-CINEMATIC.md).
// Skip auto-playing when launched directly from Kachi Wars Hub so auto-login / autoCreate stays instant (Replay intro still works).
if (!launchedFromHub && localStorage.getItem('ka-intro-seen') !== '1') import('./intro.js').then((m) => m.playIntro()).catch(() => {});
