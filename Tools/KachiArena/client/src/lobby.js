// Lobby: AAA-style login flow. Step 1 name -> step 2 create/join -> room (hero select + teams).
import { howToPlayHtml } from './input/keys.js';
import { HEROES, HERO_IDS } from '@kachi/shared/src/heroes.js';
import { mountShowcase, disposeShowcase } from './showcase/index.js';
import { heroThumb } from './thumbs.js';
import { settingsPanel, bindSettings } from './modes-ui.js';
import { assetUrl } from './asset-url.js';

const B = assetUrl('brand/');
export const TEAM_NAME = { A: 'TEAM RED', B: 'TEAM NAVY' };
const $ = (s) => document.querySelector(s);
const esc = (s) => String(s ?? '').replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

const ROLE_ICON = {
  agility: '<path d="M4 20 L18 6 M15 4 L20 9 M6 15 L9 18" stroke="currentColor" stroke-width="2.4" fill="none" stroke-linecap="round"/>',
  intelligence: '<path d="M12 3 L19 12 L12 21 L5 12 Z" fill="none" stroke="currentColor" stroke-width="2.2"/><circle cx="12" cy="12" r="2.5" fill="currentColor"/>',
  strength: '<path d="M5 9 h14 v8 a3 3 0 0 1 -3 3 h-8 a3 3 0 0 1 -3 -3 z M8 9 V5 M12 9 V4 M16 9 V5" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linejoin="round"/>',
};
const roleIcon = (r) => `<svg viewBox="0 0 24 24" class="role-ic">${ROLE_ICON[r] || ROLE_ICON.agility}</svg>`;
const SILHOUETTE = `<svg class="silhouette" viewBox="0 0 100 200" preserveAspectRatio="xMidYMax meet"><path d="M50 18c11 0 18 9 18 21s-7 22-18 22-18-10-18-22 7-21 18-21zm-30 60c4-9 16-13 30-13s26 4 30 13l8 50-12 3-6-34-4 40 4 63H58l-8-58-8 58H30l4-63-4-40-6 34-12-3z"/></svg>`;

// ---------- animated circuit background (until key art exists) ----------
let bgStarted = false;
function startBackground() {
  if (bgStarted) return; bgStarted = true;
  const art = new Image();
  art.onload = () => { const el = $('#lobby-art'); if (el) { el.style.backgroundImage = `url(${art.src})`; el.classList.add('on'); } };
  art.src = B + 'lobby-keyart.png';
  const c = $('#lobby-bg'), g = c.getContext('2d');
  let W, H; const traces = [];
  const resize = () => { W = c.width = innerWidth; H = c.height = innerHeight; };
  resize(); addEventListener('resize', resize);
  const spawn = () => {
    const step = 28, x = Math.round(Math.random() * W / step) * step, y = Math.round(Math.random() * H / step) * step;
    const pts = [[x, y]]; let cx = x, cy = y;
    for (let i = 0; i < 5; i++) { const d = step * (2 + (Math.random() * 6 | 0)); const dir = Math.random() * 3 | 0; if (dir === 0) cx += d; else if (dir === 1) cy += d; else { cx += d; cy += d; } pts.push([cx, cy]); }
    traces.push({ pts, t: 0, color: Math.random() < 0.55 ? '215,38,46' : '63,214,255' });
  };
  for (let i = 0; i < 26; i++) spawn();
  const loop = () => {
    if ($('#lobby').classList.contains('hidden')) { requestAnimationFrame(loop); return; }
    g.fillStyle = 'rgba(13,27,61,0.18)'; g.fillRect(0, 0, W, H);
    for (const tr of traces) {
      tr.t += 0.006;
      const n = tr.pts.length - 1, p = Math.min(n, tr.t * n);
      g.strokeStyle = `rgba(${tr.color},${Math.max(0, 0.75 - Math.max(0, tr.t - 1) * 1.5)})`; g.lineWidth = 2;
      g.shadowBlur = 12; g.shadowColor = `rgb(${tr.color})`;
      g.beginPath(); g.moveTo(...tr.pts[0]);
      for (let i = 1; i <= Math.floor(p); i++) g.lineTo(...tr.pts[i]);
      const i0 = Math.floor(p); if (i0 < n) { const f = p - i0, a = tr.pts[i0], b = tr.pts[i0 + 1]; g.lineTo(a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f); }
      g.stroke();
    }
    g.shadowBlur = 0;
    for (let i = traces.length - 1; i >= 0; i--) if (traces[i].t > 1.5) { traces.splice(i, 1); spawn(); }
    requestAnimationFrame(loop);
  };
  loop();
}

function heroCard(id, sel, takenBy, viewing) {
  const h = HEROES[id];
  return `<button class="hcard hero-card ${sel ? 'sel' : ''} ${viewing ? 'view' : ''} ${takenBy ? 'tkn' : ''}" data-h="${id}" title="${esc(h.name)}">
    <div class="hport">${SILHOUETTE}<img class="hthumb" src="${heroThumb(id)}" alt="" onerror="this.remove()"></div>
    <div class="hmeta"><span class="hrole">${roleIcon(h.role)}</span><span class="hname">${esc(h.name.replace(/^Kachi\s*/, ''))}</span>${takenBy ? `<span class="htaken">${esc(takenBy)}</span>` : ''}</div>
  </button>`;
}

const steps = (n) => `<div class="steps">${['Name', 'Play', 'Pick hero'].map((s, i) => `<span class="${i + 1 === n ? 'on' : i + 1 < n ? 'done' : ''}"><i>${i + 1}</i>${s}</span>`).join('')}</div>`;

export function renderLobby(state, net, err = '') {
  const root = $('#lobby');
  if (!root.querySelector('#lobby-bg')) {
    root.innerHTML = `<canvas id="lobby-bg"></canvas><div id="lobby-art"></div><div class="lobby-shade"></div>
      <header class="ltop"><img class="ltop-logo" src="${B}logo_tagline_white.png" alt="PC Worth"><a href="#" class="ltop-intro">Replay intro</a><span class="lstatus"></span></header>
      <main id="lobby-ui"></main>`;
    root.querySelector('.ltop-intro').onclick = (e) => { e.preventDefault(); import('./intro.js').then((m) => m.playIntro({ force: true })); };
    startBackground();
  }
  root.querySelector('.lstatus').textContent = state.connected ? 'ONLINE' : 'CONNECTING...';
  root.querySelector('.lstatus').classList.toggle('on', !!state.connected);
  const ui = $('#lobby-ui');
  const r = state.room;
  const errHtml = `<div class="err">${esc(err)}</div>`;
  const title = `<div class="kicker">PC WORTH</div><h1 class="ltitle">KACHI <b>ARENA</b></h1>`;

  if (!r) disposeShowcase();
  if (!r && !state.named) {
    ui.className = 'side';
    ui.innerHTML = `<section class="glass">${title}${steps(1)}
      <label class="lbl" for="nm">Player name</label>
      <input id="nm" placeholder="Enter your name" maxlength="16" value="${esc(state.name)}" autocomplete="off">
      <button id="go" class="btn primary wide">Continue</button>${errHtml}</section>`;
    const go = () => { state.name = $('#nm').value.trim(); if (!state.name) return renderLobby(state, net, 'Please enter a name.'); localStorage.setItem('ka-name', state.name); net.send({ t: 'hello', name: state.name }); state.named = true; renderLobby(state, net); };
    $('#go').onclick = go;
    $('#nm').onkeydown = (e) => { if (e.key === 'Enter') go(); };
    $('#nm').focus();
    return;
  }
  if (!r) {
    ui.className = 'side';
    ui.innerHTML = `<section class="glass">${title}${steps(2)}
      <div class="hello">Welcome, <b>${esc(state.name)}</b> <a href="#" id="rename">change</a></div>
      <button id="create" class="btn primary wide">Create room</button>
      <div class="or"><span>or join a friend</span></div>
      <div class="joinrow"><input id="code" placeholder="ROOM CODE" maxlength="6" autocomplete="off"><button id="join" class="btn">Join</button></div>
      ${errHtml}${howToPlayHtml()}</section>`;
    $('#rename').onclick = (e) => { e.preventDefault(); state.named = false; renderLobby(state, net); };
    $('#create').onclick = () => net.send({ t: 'createRoom' });
    const join = () => { const code = $('#code').value.trim().toUpperCase(); if (code) net.send({ t: 'joinRoom', code }); };
    $('#join').onclick = join;
    $('#code').onkeydown = (e) => { if (e.key === 'Enter') join(); };
    return;
  }

  const me = r.players.find((p) => p.id === state.playerId);
  const taken = Object.fromEntries(r.players.filter((p) => p.heroId && p.id !== state.playerId && !p.bot && !/^bot/.test(p.id)).map((p) => [p.heroId, p.name]));
  const col = (t) => `<div class="tcol ${t}"><h3>${TEAM_NAME[t]}<em>${r.players.filter((p) => p.team === t).length}/5</em></h3><ul>${r.players.filter((p) => p.team === t).map((p) =>
    `<li class="${p.id === state.playerId ? 'me' : ''}"><span>${p.heroId ? `<img class="lthumb" src="${heroThumb(p.heroId)}" alt="" onerror="this.remove()">` : ''}${esc(p.name)}</span><span class="ph">${esc(HEROES[p.heroId]?.name.replace(/^Kachi\s*/, '') || '—')}</span><span class="rd ${p.ready ? 'ok' : ''}">${p.ready ? 'READY' : 'WAIT'}</span></li>`).join('')}</ul>
    <button class="btn team ${t === 'A' ? 'primary' : ''} ${me?.team === t ? 'sel' : ''}" data-t="${t}">${me?.team === t ? 'Your team' : 'Join ' + TEAM_NAME[t].split(' ')[1]}</button></div>`;
  if (state.scSeen !== me?.heroId) { state.scSeen = me?.heroId; if (me?.heroId) state.preview = me.heroId; }
  const view = state.preview || me?.heroId || HERO_IDS[0];
  const hostPlayer = r.players.find((p) => p.id === r.hostId) || r.players.find((p) => !p.bot && !/^bot/.test(p.id)) || me;
  const lobbyTitle = (hostPlayer?.name || state.name || 'Kachi Arena').trim();
  ui.className = 'room';
  ui.innerHTML = `
    <section class="picker"><div class="phead"><div><div class="kicker">${esc(lobbyTitle.toUpperCase())} · LOBBY</div><h2>Choose your hero</h2></div>${steps(3)}</div>
      <div id="sc-slot"></div>
      <div class="hstrip">${HERO_IDS.map((id) => heroCard(id, me?.heroId === id, taken[id], view === id)).join('')}</div></section>
    <aside class="rside">
      <div class="glass codebox"><div class="kicker">${esc(lobbyTitle.toUpperCase())} · ROOM CODE</div><div class="code">${esc(r.code)}</div><button class="btn small" id="copy">Copy</button></div>
      <div class="glass teams">${col('A')}${col('B')}</div>
      ${settingsPanel(r, state.playerId)}
      ${r.state === 'end' ? '<button id="ready" class="btn primary wide big" disabled>Waiting for other players…</button>' : `<button id="ready" class="btn primary wide big ${me?.ready ? 'sel' : ''}" ${me?.heroId && me?.team ? '' : 'disabled'}>${me?.ready ? 'READY ✓' : me?.heroId && me?.team ? 'READY' : 'Pick hero + team'}</button>`}
      ${errHtml}
    </aside>`;
  mountShowcase($('#sc-slot'), view, { roleIcon, takenBy: taken[view] });
  ui.querySelectorAll('.hcard').forEach((b) => (b.onclick = () => {
    state.preview = b.dataset.h; mountShowcase($('#sc-slot'), b.dataset.h, { roleIcon, takenBy: taken[b.dataset.h] });
    ui.querySelectorAll('.hcard').forEach((x) => x.classList.toggle('view', x === b));
    if (!taken[b.dataset.h]) net.send({ t: 'pickHero', heroId: b.dataset.h });
  }));
  ui.querySelectorAll('.team').forEach((b) => (b.onclick = () => net.send({ t: 'pickTeam', team: b.dataset.t })));
  $('#ready').onclick = () => net.send({ t: 'ready' });
  bindSettings(ui, net);
  $('#copy').onclick = () => navigator.clipboard?.writeText(r.code);
}

