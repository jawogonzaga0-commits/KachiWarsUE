import { Units } from '../render/units.js';
// Classic WC3 / DotA controls: right-click move/attack, left-click select, A-move, S/H, Q-R aim guides,
// item actives 1-6, Tab scoreboard, F1 help, floating error text. Server orders: attack/attackMove/hold/useItem.
import * as THREE from 'three';
import { astraTex } from '../render/astrafx.js';
import { HEROES, SUPER_LEVEL } from '@kachi/shared/src/heroes.js';
import { ITEMS } from '@kachi/shared/src/items.js';
import { CREEPS } from '@kachi/shared/src/creeps.js';
import { keysHtml } from './keys.js';
import { detailHtml } from '../render/shopui.js';

const CYAN = 0x3fd6ff, RED = 0xff3d45, WHITE = 0xffffff;
const svgCur = (c) => `url("data:image/svg+xml;utf8,${encodeURIComponent(`<svg xmlns='http://www.w3.org/2000/svg' width='32' height='32'><g fill='none' stroke='${c}' stroke-width='3'><circle cx='16' cy='16' r='9'/><path d='M16 1v8M16 23v8M1 16h8M23 16h8'/></g><circle cx='16' cy='16' r='2.5' fill='${c}'/></svg>`)}") 16 16, crosshair`;
const CURSOR_ATK = svgCur('#ff2a40'), CURSOR_ALLY = svgCur('#3fd6ff');
const pref = (k, d) => { try { const v = localStorage.getItem(k); return v == null ? d : v === '1'; } catch { return d; } };
const setPref = (k, v) => { try { localStorage.setItem(k, v ? '1' : '0'); } catch {} };
const esc = (s) => String(s ?? '').replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
const UNIT_WANT = { 'unit-enemy': 'enemy', 'unit-ally': 'ally', 'unit-any': 'any', 'ally-or-self': 'ally' };
const ERR = [[/cooldown/i, 'On cooldown'], [/range/i, 'Out of range'], [/mana/i, 'Not enough mana'], [/stun|silenc/i, 'Silenced/Stunned'],
  [/target|enemy|ally|attack an/i, 'Invalid target'], [/locked|level/i, (m) => m]];
export const errText = (m) => { for (const [re, t] of ERR) if (re.test(m)) return typeof t === 'function' ? t(m) : t; return m; };

// ---------- ground decals (y just above ground, under units) ----------
function dashTex() {
  const c = document.createElement('canvas'); c.width = 64; c.height = 8;
  const x = c.getContext('2d'); x.fillStyle = '#fff'; x.fillRect(0, 0, 36, 8);
  const t = new THREE.CanvasTexture(c); t.wrapS = t.wrapT = THREE.RepeatWrapping; return t;
}
const mat = (color, opacity, map) => new THREE.MeshBasicMaterial({ color, transparent: true, opacity, depthWrite: false, side: THREE.DoubleSide, map: map || null });
function decal(geo, m, y = 0.06) { const o = new THREE.Mesh(geo, m); o.rotation.x = -Math.PI / 2; o.position.y = y; o.renderOrder = 1; o.visible = false; return o; }

class Guides {
  constructor(scene) {
    this.tex = dashTex();
    this.g = new THREE.Group(); scene.add(this.g);
    this.range = decal(new THREE.RingGeometry(0.97, 1, 96), mat(WHITE, 0.35));
    this.rangeDash = decal(new THREE.RingGeometry(0.985, 1.015, 96, 1), mat(CYAN, 0.8, this.tex), 0.065);
    this.rangeDash.material.map.repeat.set(24, 1);
    this.area = decal(new THREE.CircleGeometry(1, 64), mat(RED, 0.18), 0.07);
    this.areaEdge = decal(new THREE.RingGeometry(0.94, 1, 64), mat(RED, 0.85), 0.075);
    const lineTex = this.tex.clone(); lineTex.needsUpdate = true; lineTex.repeat.set(1, 6);
    const lg = new THREE.PlaneGeometry(1, 1); lg.translate(0, 0.5, 0); // pivot at hero end
    this.line = decal(lg, mat(RED, 0.55, lineTex), 0.07); this.line.material.map.rotation = Math.PI / 2;
    this.lineEdge = decal(lg.clone(), mat(RED, 0.15), 0.068);
    const hg = new THREE.ConeGeometry(0.6, 1.2, 3); hg.rotateX(Math.PI / 2);
    this.head = new THREE.Mesh(hg, mat(RED, 0.8)); this.head.position.y = 0.1; this.head.visible = false;
    this.hit = decal(new THREE.PlaneGeometry(2.2, 2.2), mat(WHITE, 0.95, astraTex('click-marker')), 0.08); // Astra click marker (render/astrafx.js)
    this.hover = decal(new THREE.PlaneGeometry(2.3, 2.3), mat(RED, 0.95, astraTex('ring-select')), 0.08);
    this.cone = decal(new THREE.CircleGeometry(1, 32, Math.PI / 2 - 0.8, 1.6), mat(RED, 0.22), 0.07); this.coneArc = 1.6; // wedge aim guide (targetType 'cone')
    this.g.add(this.range, this.rangeDash, this.area, this.areaEdge, this.line, this.lineEdge, this.head, this.hit, this.hover, this.cone);
  }
  hide() { for (const o of this.g.children) o.visible = false; }
  ring(o, x, z, r, color) { o.visible = true; o.position.x = x; o.position.z = z; o.scale.set(r, r, r); if (color != null) o.material.color.setHex(color); }
}

export function initControls({ net, state, gfx, groundAt, audio }) {
  const { camera, scene, rig, renderer } = gfx; void camera;
  const canvas = renderer.domElement, game = document.getElementById('game'), hud = gfx.hud;
  const guides = new Guides(scene);
  const S = { quick: pref('ka-quickcast', false), edge: pref('ka-edgecast', false), aim: null, sel: null, held: null };
  const snap = () => net.latest();
  const meU = () => snap()?.units.find((u) => u.owner === state.playerId);
  const unitById = (id) => snap()?.units.find((u) => u.id === id);
  const el = (html) => { const d = document.createElement('div'); d.innerHTML = html.trim(); return d.firstChild; };

  // ---------- DOM: help, ? button, aim hint, item tooltip, selection, scoreboard ----------
  const helpBtn = el('<button id="helpBtn" title="Controls (F10)">?</button>');
  const help = el(`<div id="helpOv" class="hidden"><div class="box"><button class="close ghost">Close</button>
    <h2>Controls <b>·</b> Kachi Arena</h2>${keysHtml()}
    <div class="opts"><label><input type="checkbox" id="optQuick"> Quick cast (cast on key release at the mouse)</label></div>
    <div class="opts"><label><input type="checkbox" id="optEdge"> Cast at range edge (no walking)</label></div>
    <div class="opts"><label>Graphics <select id="optGfx"><option value="auto">Auto</option><option value="high">High</option><option value="medium">Medium</option></select></label></div>
    <div class="opts"><label>FPS limit <select id="optFps"><option value="0">Unlimited (monitor)</option><option value="144">144</option><option value="120">120</option><option value="60">60</option></select></label> &nbsp; <label><input type="checkbox" id="optF3"> FPS / ping counter (F3)</label></div></div></div>`);
  const hint = el('<div id="aimHint" class="hidden"></div>');
  const tip = el('<div id="itemTip" class="hidden"></div>');
  const sel = el('<div id="selPanel" class="hidden"></div>');
  const board = el('<div id="scoreboard" class="hidden"></div>');
  game.append(helpBtn, help, hint, sel, board); document.body.append(tip);
  const qBox = help.querySelector('#optQuick'), eBox = help.querySelector('#optEdge');
  qBox.checked = S.quick; eBox.checked = S.edge;
  qBox.onchange = () => { S.quick = qBox.checked; setPref('ka-quickcast', S.quick); };
  eBox.onchange = () => { S.edge = eBox.checked; setPref('ka-edgecast', S.edge); };
  const gBox = help.querySelector('#optGfx');
  if (gfx.quality) { gBox.value = gfx.quality.mode; gBox.onchange = () => gfx.quality.setMode(gBox.value); }
  const fBox = help.querySelector('#optFps'), f3Box = help.querySelector('#optF3');
  try { fBox.value = localStorage.getItem('ka-fpslimit') || '0'; f3Box.checked = localStorage.getItem('ka-f3') === '1'; } catch {}
  fBox.onchange = () => gfx.perfHud?.setLimit(fBox.value);
  f3Box.onchange = () => { if (gfx.perfHud && gfx.perfHud.on !== f3Box.checked) gfx.perfHud.toggle(); };
  addEventListener('keydown', (e) => { if (e.key === 'F3') setTimeout(() => { f3Box.checked = !!gfx.perfHud?.on; }); });
  const toggleHelp = (on = help.classList.contains('hidden')) => help.classList.toggle('hidden', !on);
  helpBtn.onclick = () => toggleHelp(); help.querySelector('.close').onclick = () => toggleHelp(false);
  help.addEventListener('mousedown', (e) => { if (e.target === help) toggleHelp(false); });

  // ---------- floating error text + short error buzz ----------
  let actx = null;
  function buzz() {
    try {
      actx ??= new (window.AudioContext || window.webkitAudioContext)();
      const o = actx.createOscillator(), g = actx.createGain(), t = actx.currentTime;
      o.type = 'square'; o.frequency.setValueAtTime(220, t); o.frequency.linearRampToValueAtTime(140, t + 0.12);
      g.gain.setValueAtTime(0.06, t); g.gain.exponentialRampToValueAtTime(0.001, t + 0.14);
      o.connect(g).connect(actx.destination); o.start(t); o.stop(t + 0.15);
    } catch {}
  }
  function err(msg) {
    const f = el(`<div class="ka-err">${esc(errText(msg))}</div>`);
    f.style.left = rig.mouse.x + 'px'; f.style.top = (rig.mouse.y - 24) + 'px';
    document.body.append(f); setTimeout(() => f.remove(), 1100); buzz(); try { globalThis.kaErrVoice?.(msg); } catch {}
  }
  const prevErr = net.handlers.error;
  net.on('error', (m) => (state.inGame ? err(m.msg || 'error') : prevErr?.(m)));

  // ---------- picking ----------
  function pickAt(p, me) {
    let best = null, bd = 2.2;
    for (const u of snap()?.units || []) {
      if (u.hp <= 0 || u.state === 'dead') continue;
      const r = u.team === 'N' ? (CREEPS[u.heroId]?.radius || 0.8) + 1.2 : 1.6;
      const d = Math.hypot(u.x - p.x, u.z - p.z) - (r - 1.6);
      if (d < bd && (u !== me || bd === 2.2)) { bd = d; best = u; }
    }
    return best;
  }
  const relation = (u, me) => (!u || !me ? null : u.id === me.id ? 'self' : u.team === me.team ? 'ally' : 'enemy');
  const fits = (want, rel) => rel && (want === 'any' || (want === 'enemy' ? rel === 'enemy' : rel === 'ally' || rel === 'self'));

  // ---------- spells: ability / item definitions ----------
  function abilityOf(me, slot) {
    const h = HEROES[me.heroId]; if (!h) return null;
    const base = slot === 'F' ? h.super : h.abilities?.[slot]; if (!base) return null; // F = secret Super Ultimate
    const fox = me.form === 'alt' && h.forms?.alt?.abilities?.[slot]; // Kitsune fox form skills
    if (fox) return { ...base, ...fox };
    return me.awakened && h.awaken?.skills?.[slot] ? { ...base, ...h.awaken.skills[slot] } : base;
  }
  function spellFor(me, src) {
    if (src.item != null) {
      const id = me.items?.[src.item]?.id ?? me.items?.[src.item], a = ITEMS[id]?.active;
      if (!a) return null;
      return { ...src, id, name: a.name, tt: a.targetType || (a.target === 'enemy' ? 'unit-enemy' : a.target === 'point' ? 'aoe-point' : 'self'),
        range: a.range || 0, radius: a.kind === 'blink' ? 1 : 1.2, cd: me.icd?.[id] || 0, blink: a.kind === 'blink', harm: a.target === 'enemy' };
    }
    const ab = abilityOf(me, src.slot); if (!ab) return null;
    const harm = !['ally-or-self', 'unit-ally', 'self'].includes(ab.targetType) && ab.kind !== 'blink' && ab.kind !== 'stance';
    return { ...src, name: ab.name, tt: ab.targetType || 'aoe-point', range: ab.range || 0, radius: ab.radius || 1, arc: ab.arc || 1.6, cd: me.cds?.[src.slot] || 0, blink: ab.kind === 'blink', harm };
  }
  function send(sp, x, z, targetId) {
    const t = targetId ?? undefined;
    if (sp.item != null) net.send(t != null ? { t: 'useItem', slot: sp.item, x, z, targetId: t } : { t: 'useItem', slot: sp.item, x, z });
    else net.send(t != null ? { t: 'cast', slot: sp.slot, x, z, targetId: t } : { t: 'cast', slot: sp.slot, x, z });
  }
  function begin(src) {
    const me = meU(); if (!me || me.state === 'dead') return;
    const sp = spellFor(me, src); if (!sp) return src.item != null ? null : err('no ability');
    if (src.slot === 'F' && (me.lvl || 0) < SUPER_LEVEL) return err(`??? unlocks at level ${SUPER_LEVEL}`);
    if (sp.cd > 0) return err('on cooldown');
    if (sp.tt === 'self') return send(sp, me.x, me.z);
    if (S.aim && sameSrc(S.aim, sp)) { // second press: self-cast / instant
      if (sp.tt === 'aoe-self') { end(); return send(sp, me.x, me.z); }
      if (sp.tt === 'ally-or-self') { end(); return send(sp, me.x, me.z, me.id); }
    }
    if (sp.tt === 'aoe-self' && S.quick) return send(sp, me.x, me.z);
    S.aim = sp; S.held = S.quick ? (src.key || null) : null;
    document.body.classList.add('ka-aim'); document.body.classList.remove('ka-amove');
  }
  const sameSrc = (a, b) => a.item === b.item && a.slot === b.slot && a.kind === b.kind;
  function end() { S.aim = null; S.held = null; guides.hide(); hint.classList.add('hidden'); document.body.classList.remove('ka-aim', 'ka-amove'); }

  // aim state -> point/target to use; returns {x,z,targetId,bad}
  function resolve(sp, me, p) {
    if (sp.kind === 'amove') { const u = pickAt(p, me); return relation(u, me) === 'enemy' ? { attack: u.id } : { x: p.x, z: p.z }; }
    const want = UNIT_WANT[sp.tt] || (sp.tt.startsWith('unit') ? 'any' : null);
    if (want) {
      const u = pickAt(p, me), rel = relation(u, me);
      if (u && fits(want, rel)) return { x: u.x, z: u.z, targetId: u.id };
      if (sp.tt === 'ally-or-self' && !u) return { bad: 'Click an ally, or press the key again to self-cast' };
      return { bad: 'Invalid target' };
    }
    let { x, z } = p;
    if (sp.tt === 'aoe-self') return { x: me.x, z: me.z };
    const d = Math.hypot(x - me.x, z - me.z);
    if ((sp.tt === 'line' || sp.blink || S.edge) && sp.range && d > sp.range) { x = me.x + (x - me.x) * sp.range / d; z = me.z + (z - me.z) * sp.range / d; }
    return { x, z };
  }
  function confirm(p) {
    const sp = S.aim, me = meU(); if (!sp || !me || !p) return end();
    const r = resolve(sp, me, p);
    if (r.bad) { err(r.bad); return; } // stay aiming
    if (r.attack) { net.send({ t: 'attack', targetId: r.attack }); gfx.fx.marker?.(p.x, p.z); }
    else if (sp.kind === 'amove') { net.send({ t: 'attackMove', x: r.x, z: r.z }); gfx.fx.marker?.(r.x, r.z); }
    else send(sp, r.x, r.z, r.targetId);
    end();
  }

  // ---------- per-frame guide drawing ----------
  let tPrev = performance.now();
  function drawGuides() {
    const now = performance.now(), dt = (now - tPrev) / 1000; tPrev = now;
    guides.tex.offset.x -= dt * 0.8; guides.line.material.map.offset.y -= dt * 1.5;
    guides.hide();
    const sp = S.aim, me = meU(), p = groundAt(rig.mouse.x, rig.mouse.y);
    if (!sp && me && p && me.state !== 'dead') { // plain hover: red attack cursor + ring on enemies, cyan on allies
      const u = pickAt(p, me), rel = relation(u, me);
      if (u && rel !== 'self') guides.ring(guides.hover, u.x, u.z, 1.4, rel === 'enemy' ? RED : CYAN);
      const cur = !u || rel === 'self' ? '' : rel === 'enemy' ? CURSOR_ATK : CURSOR_ALLY;
      if (gfx.renderer.domElement.style.cursor !== cur) gfx.renderer.domElement.style.cursor = cur;
    }
    if (!sp || !me || !p || me.state === 'dead') { if (sp && me?.state === 'dead') end(); return; }
    const tint = sp.kind === 'amove' ? RED : sp.harm ? RED : CYAN;
    if (sp.range) { guides.ring(guides.range, me.x, me.z, sp.range); guides.ring(guides.rangeDash, me.x, me.z, sp.range, tint === RED ? CYAN : CYAN); }
    let msg = '';
    const want = UNIT_WANT[sp.tt];
    if (sp.kind === 'amove' || want) {
      const u = pickAt(p, me), rel = relation(u, me);
      const ok = sp.kind === 'amove' ? rel === 'enemy' : u && fits(want, rel);
      if (u) guides.ring(guides.hover, u.x, u.z, 1.4, ok ? (rel === 'enemy' ? RED : CYAN) : WHITE);
      if (u && !ok && sp.kind !== 'amove') msg = 'Invalid target';
      else if (u && ok && sp.range && Math.hypot(u.x - me.x, u.z - me.z) > sp.range + 1) msg = 'Out of range: will walk, then cast';
      else msg = sp.kind === 'amove' ? 'Attack-move: left-click ground or enemy' : sp.tt === 'ally-or-self' ? `${sp.name}: click an ally, or press again for self` : `${sp.name}: click a target`;
    } else if (sp.tt === 'aoe-self') {
      guides.ring(guides.area, me.x, me.z, sp.radius, tint); guides.ring(guides.areaEdge, me.x, me.z, sp.radius, tint);
      msg = `${sp.name}: click or press again`;
    } else if (sp.tt === 'cone') { // wedge from the hero toward the cursor (length = max(range, radius))
      const r = resolve(sp, me, p), ang = Math.atan2(r.x - me.x, r.z - me.z), R = Math.max(sp.range, sp.radius), arc = Math.min(6.28, sp.arc || 1.6), o = guides.cone;
      if (guides.coneArc !== arc) { o.geometry.dispose(); o.geometry = new THREE.CircleGeometry(1, 40, Math.PI / 2 - arc / 2, arc); guides.coneArc = arc; }
      o.visible = true; o.position.set(me.x, o.position.y, me.z); o.rotation.set(-Math.PI / 2, 0, Math.PI + ang); o.scale.set(R, R, 1); o.material.color.setHex(tint);
      guides.ring(guides.areaEdge, me.x, me.z, R, tint);
      msg = sp.name;
    } else if (sp.tt === 'line') {
      const r = resolve(sp, me, p), dx = r.x - me.x, dz = r.z - me.z, len = Math.max(0.5, Math.hypot(dx, dz)), w = Math.max(0.6, sp.radius * 2);
      const ang = Math.atan2(dx, dz);
      for (const o of [guides.line, guides.lineEdge]) { o.visible = true; o.position.set(me.x, o.position.y, me.z); o.rotation.set(-Math.PI / 2, 0, Math.PI + ang); o.scale.set(w, len, 1); o.material.color.setHex(tint); }
      guides.line.material.map.repeat.set(1, len / 2);
      guides.head.visible = true; guides.head.position.set(r.x, 0.12, r.z); guides.head.rotation.set(0, ang, 0); guides.head.material.color.setHex(tint);
      if (sp.harm) { // first-hit preview
        let first = null, bt = Infinity;
        for (const u of snap()?.units || []) {
          if (u.team === me.team || u.hp <= 0 || u.state === 'dead') continue;
          const t = ((u.x - me.x) * dx + (u.z - me.z) * dz) / (len * len); if (t < 0 || t > 1) continue;
          const px = me.x + dx * t, pz = me.z + dz * t;
          if (Math.hypot(u.x - px, u.z - pz) <= w / 2 + 0.8 && t < bt) { bt = t; first = u; }
        }
        if (first) guides.ring(guides.hit, first.x, first.z, 1.3, WHITE);
      }
      msg = sp.name;
    } else { // aoe-point (incl. blink / point items)
      const r = resolve(sp, me, p), out = sp.range && Math.hypot(r.x - me.x, r.z - me.z) > sp.range + 0.5;
      const c = out ? RED : tint;
      guides.ring(guides.area, r.x, r.z, sp.radius, c); guides.ring(guides.areaEdge, r.x, r.z, sp.radius, c);
      guides.area.material.opacity = out ? 0.32 : 0.18;
      msg = out ? `${sp.name}: out of range (hero walks in, then casts)` : sp.name;
    }
    hint.textContent = msg + (S.quick ? '' : '  ·  Left-click cast · Right-click / Esc cancel');
    hint.classList.remove('hidden');
  }

  // ---------- mouse ----------
  canvas.addEventListener('contextmenu', (e) => {
    e.preventDefault();
    if (!state.inGame) return;
    if (S.aim) return end(); // right-click cancels aiming
    const p = groundAt(e.clientX, e.clientY), me = meU(); if (!p || !me) return;
    const u = pickAt(p, me);
    hud.pendingShop = null; // owner 5 Dec: moving never opens the shop; only a left-click on a vendor does
    const gi = !u && gfx.shops?.itemAt(p, snap()?.ground); // right-click a dropped item: walk + pick up
    if (gi) { net.send({ t: 'pickup', gid: gi.gid }); gfx.fx.marker?.(gi.x, gi.z); return; }
    const rn = !u && (snap()?.runes?.active || []).find((r) => Math.hypot(r.x - p.x, r.z - p.z) < 2.2); // right-click a rune: walk onto it (picked on contact)
    if (rn) { net.send({ t: 'move', x: rn.x, z: rn.z }); gfx.fx.marker?.(rn.x, rn.z); return; }
    if (relation(u, me) === 'enemy') { net.send({ t: 'attack', targetId: u.id }); gfx.fx.marker?.(u.x, u.z); }
    else { net.send({ t: 'move', x: p.x, z: p.z }); gfx.fx.marker?.(p.x, p.z); }
  });
  canvas.addEventListener('mousedown', (e) => {
    if (!state.inGame || e.button !== 0) return;
    const p = groundAt(e.clientX, e.clientY);
    if (S.aim) return confirm(p);
    const u = p && pickAt(p, meU());
    const npc = !u && p && gfx.shops?.shopAt(p); // click a shop NPC: open its panel (walk there to buy)
    if (npc) { hud.openShop(npc); const me = meU(); if (me && Math.hypot(me.x - npc.x, me.z - npc.z) > 5.5) net.send({ t: 'move', x: npc.x, z: npc.z }); return; }
    S.sel = u ? u.id : null; drawSel();
  });

  // ---------- items: click, hotkey, cooldown sweep, tooltip ----------
  const itemsEl = document.getElementById('items');
  const slotEls = () => [...(itemsEl?.querySelectorAll('.islot') || [])];
  itemsEl?.addEventListener('mousedown', (e) => {
    const i = slotEls().indexOf(e.target.closest('.islot')); if (i < 0) return;
    e.stopPropagation();
    if (e.altKey) return net.send({ t: 'dropItem', slot: i }); // Alt+click = drop on the ground
    if (e.button === 2) return; // right-click: context menu (sell / drop)
    begin({ item: i });
  });
  itemsEl?.addEventListener('mousemove', (e) => {
    const s = e.target.closest('.islot'), i = slotEls().indexOf(s), me = meU();
    const id = me?.items?.[i]?.id ?? me?.items?.[i], it = ITEMS[id];
    if (!it) return tip.classList.add('hidden');
    const a = it.active, cd = me.icd?.[id];
    void a; tip.innerHTML = `<div class="dcard">${detailHtml(id, { owned: me.items, me, icon: hud.iconFn, compact: true })}${cd ? `<div class="meta">Ready in ${Math.ceil(cd)} s</div>` : ''}<div class="meta">Right-click: sell / drop</div></div>`;
    tip.style.left = Math.min(innerWidth - 340, e.clientX + 14) + 'px'; tip.style.top = Math.max(8, e.clientY - tip.offsetHeight - 12) + 'px';
    tip.classList.remove('hidden');
  });
  itemsEl?.addEventListener('mouseleave', () => tip.classList.add('hidden'));
  // right-click an item: Sell (needs a vendor within 6 m) / Drop
  const ctxMenu = el('<div id="itemCtx" class="hidden"></div>'); document.body.append(ctxMenu);
  itemsEl?.addEventListener('contextmenu', (e) => {
    e.preventDefault(); const i = slotEls().indexOf(e.target.closest('.islot')), me = meU(), id = me?.items?.[i]; if (!id) return;
    const near = !!hud.nearShop, it = ITEMS[id];
    ctxMenu.innerHTML = `<b>${esc(it.name)}</b><button data-a="sell" ${near && !it.legendary ? '' : 'disabled'}>${it.legendary ? 'Cannot sell' : near ? 'Sell' : 'Sell (walk to a vendor)'}</button><button data-a="drop">Drop on ground</button>`;
    ctxMenu.style.left = e.clientX + 'px'; ctxMenu.style.top = (e.clientY - 90) + 'px'; ctxMenu.classList.remove('hidden');
    ctxMenu.onclick = (ev) => { const a = ev.target.dataset.a; if (a === 'sell') net.send({ t: 'sell', slot: i, ...(hud.nearShop ? { shopId: hud.nearShop.id } : {}) }); else if (a === 'drop') net.send({ t: 'dropItem', slot: i }); ctxMenu.classList.add('hidden'); };
  });
  addEventListener('mousedown', (e) => { if (!ctxMenu.contains(e.target)) ctxMenu.classList.add('hidden'); });
  function drawItems(me) {
    slotEls().forEach((s, i) => {
      const id = me?.items?.[i]?.id ?? me?.items?.[i], a = ITEMS[id]?.active;
      if (s.title) s.title = ''; // custom tooltip instead
      s.classList.toggle('act', !!a); s.dataset.key = a ? String(i + 1) : '';
      let o = s.querySelector('.icd');
      const cd = a ? me.icd?.[id] || 0 : 0;
      if (!cd) { o?.remove(); return; }
      if (!o) { o = document.createElement('div'); o.className = 'icd'; s.append(o); }
      o.style.setProperty('--p', Math.min(100, (cd / a.cd) * 100) + '%');
      o.textContent = cd > 10 ? Math.ceil(cd) : cd.toFixed(1);
    });
  }

  // ---------- selection panel + scoreboard ----------
  const nameOf = (u) => u.team === 'N' || CREEPS[u.heroId] ? (CREEPS[u.heroId]?.name || u.heroId) : `${hud.names?.[u.owner] || 'Bot'} · ${HEROES[u.heroId]?.name?.replace(/^Kachi\s*/, '') || u.heroId}`;
  function drawSel() {
    const u = S.sel && unitById(S.sel), me = meU();
    if (!u) { sel.classList.add('hidden'); return; }
    const rel = relation(u, me);
    sel.className = rel === 'enemy' || u.team === 'N' ? '' : 'ally';
    const items = (u.items || []).map((x) => ITEMS[x?.id ?? x]?.name).filter(Boolean);
    sel.innerHTML = `<h4>${esc(nameOf(u))}</h4><div class="bar"><i style="width:${Math.max(0, 100 * u.hp / u.maxHp)}%"></i></div>
      <div class="row"><span>HP</span><b>${Math.round(u.hp)} / ${Math.round(u.maxHp)}</b></div>
      ${u.maxMp ? `<div class="row"><span>Mana</span><b>${Math.round(u.mp)} / ${Math.round(u.maxMp)}</b></div>` : ''}
      <div class="row"><span>Level</span><b>${u.lvl ?? '-'}</b></div>
      <div class="row"><span>Team</span><b>${u.team === 'A' ? 'Red' : u.team === 'B' ? 'Navy' : 'Neutral'}</b></div>
      <div class="row"><span>State</span><b>${esc(u.order || u.state)}</b></div>
      ${u.heroId === 'guardian' ? `<div class="row"><span>Status</span><b>${rel === 'enemy' ? 'Siege only: end-game items' : 'Invulnerable to your team'}</b></div>` : ''}
      ${u.team !== 'N' && !CREEPS[u.heroId] ? `<div class="row"><span>K / D</span><b>${u.k ?? 0} / ${u.d ?? 0}</b></div>` : ''}
      ${items.length ? `<div class="row"><span>Items</span><b>${items.length}</b></div><div style="color:var(--muted);margin-top:4px">${esc(items.join(', '))}</div>` : ''}`;
  }
  function drawBoard() {
    const us = (snap()?.units || []).filter((u) => u.team !== 'N');
    const row = (u) => `<tr class="t${u.team}${u.owner === state.playerId ? ' me' : ''}"><td>${esc(hud.names?.[u.owner] || 'Bot')}</td><td>${esc(HEROES[u.heroId]?.name?.replace(/^Kachi\s*/, '') || '')}</td><td>${u.lvl}</td><td>${u.k ?? 0} / ${u.d ?? 0}</td><td>${(u.items || []).length}</td><td>${u.nw != null ? u.nw.toLocaleString() : '-'}</td><td>${u.streak ? u.streak : ''}</td><td>${u.state === 'dead' ? 'dead' : Math.round(100 * u.hp / u.maxHp) + '%'}</td></tr>`;
    const sc = snap()?.score || {};
    board.innerHTML = `<table><tr><th>Player</th><th>Hero</th><th>Lv</th><th>K / D</th><th>Items</th><th>Net worth</th><th>Streak</th><th>HP</th></tr>
      <tr><th colspan="8" style="color:var(--red2)">TEAM RED · ${sc.A ?? 0}</th></tr>${us.filter((u) => u.team === 'A').map(row).join('')}
      <tr><th colspan="8" style="color:var(--cyan)">TEAM NAVY · ${sc.B ?? 0}</th></tr>${us.filter((u) => u.team === 'B').map(row).join('')}</table>`;
  }

  // ---------- keyboard ----------
  const typing = () => ['INPUT', 'TEXTAREA', 'SELECT'].includes(document.activeElement?.tagName);
  addEventListener('keydown', (e) => {
    if (!state.inGame) return;
    if (e.key === 'F10') { e.preventDefault(); return toggleHelp(); }
    if (typing()) return;
    if (e.key === 'Tab') { e.preventDefault(); board.classList.remove('hidden'); drawBoard(); return; }
    if (e.key === 'Escape') { if (S.aim) end(); else toggleHelp(false); return; }
    if (e.repeat) return;
    const k = e.key.toUpperCase();
    if (e.ctrlKey && (('QWER'.includes(k) && k.length === 1) || k === 'G')) { e.preventDefault(); return net.send({ t: 'levelSkill', slot: k === 'G' ? 'STATS' : k }); } // learn skill / stats
    if ('QWERF'.includes(k) && k.length === 1) return begin({ slot: k, key: k });
    if (k === 'D') { const me = meU(); return me && net.send({ t: 'cast', slot: 'D', x: me.x, z: me.z }); }
    if (/^[1-6]$/.test(k) && e.altKey) { e.preventDefault(); return net.send({ t: 'dropItem', slot: +k - 1 }); } // Alt+item key = drop
    if (/^[1-6]$/.test(k)) return begin({ item: +k - 1, key: k });
    if (k === 'A') { end(); S.aim = { kind: 'amove', name: 'Attack-move', tt: 'amove' }; document.body.classList.add('ka-amove'); return; }
    if (k === 'S') { end(); return net.send({ t: 'stop' }); }
    if (k === 'H') { end(); return net.send({ t: 'hold' }); }
    if (k === 'B') return hud.openNearest();
    if (k === 'T') return hud.onTeleport?.('base');
    if (k === 'L') { Units.showLeash = !Units.showLeash; try { localStorage.setItem('ka-leash', Units.showLeash ? '1' : '0'); } catch {} return; }
    if (k === '?' ) return toggleHelp();
  });
  addEventListener('keyup', (e) => {
    if (e.key === 'Tab') board.classList.add('hidden');
    if (!state.inGame || !S.aim || !S.held) return;
    if (e.key.toUpperCase() === S.held) confirm(groundAt(rig.mouse.x, rig.mouse.y)); // quick cast: release = cast at mouse
  });

  // ---------- frame ----------
  const frame = () => {
    if (state.inGame) {
      drawGuides(); const me = meU(); drawItems(me);
      if (S.sel) drawSel();
      if (!board.classList.contains('hidden')) drawBoard();
      helpBtn.style.display = '';
    }
    requestAnimationFrame(frame);
  };
  requestAnimationFrame(frame);
  return { toggleHelp, settings: S, err, begin, end };
}
