// Room settings panel (lobby) + in-game chat box, duel banner, score-mode HUD. See docs/MODES.md.
const esc = (s) => String(s ?? '').replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
const PICK = { normal: 'Normal', random: 'Random (-r)', select: 'Select-only (-s)' };
export const chatLog = [];
let chatFocus = false;
const line = (m) => `<div class="${m.sys ? 'sys' : m.team ? 'tm' : ''}"><b>${esc(m.sys ? '*' : (m.team ? '[team] ' : '') + m.name)}</b> ${esc(m.text)}</div>`;

// ---------- lobby ----------
const MODE = { kills: 'First to N kills', score: 'Score (24 min)' };
export const KACHIWAR_BRAWL_PRESET = { mode: 'kills', killTarget: 30, duels: true, pick: 'normal', rpg: false, noCd: false };
const isKachiWarBrawl = (s) =>
  s?.mode === 'kills' && Number(s?.killTarget) === 30 && !!s?.duels &&
  (s?.pick || 'normal') === 'normal' && !s?.rpg && !s?.noCd;
export function settingsPanel(r, myId) {
  const s = r.settings || {}, host = r.hostId === myId;
  const brawlOn = isKachiWarBrawl(s);
  const sel = (k, vals, lab = (v) => v) => host
    ? `<span class="msel"><select data-k="${k}">${vals.map((v) => `<option value="${v}" ${s[k] === v ? 'selected' : ''}>${lab(v)}</option>`).join('')}</select></span>`
    : `<span class="mchip">${esc(lab(s[k]))}</span>`;
  const tog = (k, lab) => host
    ? `<label class="mtog"><span>${lab}</span><input type="checkbox" data-k="${k}" ${s[k] ? 'checked' : ''}><i></i></label>`
    : `<div class="mtog ro"><span>${lab}</span><span class="mchip ${s[k] ? 'on' : ''}">${s[k] ? 'ON' : 'OFF'}</span></div>`;
  const presetHtml = host
    ? `<div class="mpresets"><button type="button" class="mpreset-btn ${brawlOn ? 'on' : ''}" data-preset="kachiwar-brawl" title="Apply KachiWar Brawl ruleset: 30 Kills, 5-Min 1v1 Duels ON, Normal Pick"><span class="mp-badge">PRESET</span><strong>KachiWar Brawl</strong><em>30 Kills · Duels ON</em></button></div>`
    : (brawlOn ? `<div class="mpresets"><span class="mchip on">KachiWar Brawl Active</span></div>` : '');
  return `<div class="glass msettings"><div class="mhead"><span class="kicker">MATCH SETTINGS</span><em>${host ? 'You are host' : 'Host decides'}</em></div>
    ${presetHtml}
    <div class="mgrid">
      <div class="mfield"><span>Mode</span>${sel('mode', ['kills', 'score'], (v) => MODE[v])}</div>
      <div class="mfield"><span>${s.mode === 'kills' ? 'Kill target' : 'Score update'}</span>${s.mode === 'kills' ? sel('killTarget', [20, 30, 50, 100], (v) => v + ' kills') : '<span class="mchip">Every 5 min</span>'}</div>
      <div class="mfield"><span>Hero pick</span>${sel('pick', ['normal', 'random', 'select'], (v) => PICK[v])}</div>
      ${tog('duels', 'Duels')}
      ${tog('noCd', 'No cooldown <b>-nc</b>')}
      ${tog('rpg', 'Lv cap 100 <b>-rpg</b>')}
    </div>
    <div class="mchat">${chatLog.slice(-4).map(line).join('')}</div>
    <input class="mchat-in" maxlength="140" placeholder="Chat or -r -s -nc -rpg (Enter)" autocomplete="off"></div>`;
}
export function bindSettings(root, net) {
  root.querySelectorAll('.msettings [data-k]').forEach((el) => (el.onchange = () => {
    const k = el.dataset.k;
    const v = el.type === 'checkbox' ? el.checked : k === 'killTarget' ? +el.value : el.value;
    net.send({ t: 'setSettings', settings: { [k]: v } });
  }));
  const brawlBtn = root.querySelector('[data-preset="kachiwar-brawl"]');
  if (brawlBtn) {
    brawlBtn.onclick = () => net.send({ t: 'setSettings', settings: { ...KACHIWAR_BRAWL_PRESET } });
  }
  const inp = root.querySelector('.mchat-in');
  if (inp && chatFocus) inp.focus();
  if (inp) { inp.onfocus = () => (chatFocus = true); inp.onblur = () => (chatFocus = false); }
  if (inp) inp.onkeydown = (e) => { if (e.key === 'Enter' && inp.value.trim()) { net.send({ t: 'chat', text: inp.value.trim() }); inp.value = ''; } };
}

// ---------- in game ----------
export class ModesHud {
  constructor(root, net, onPerf) {
    this.net = net; this.onPerf = onPerf; this.perf = false;
    const el = document.createElement('div');
    el.innerHTML = `<div id="mstat" class="panel sport"></div><div id="duelban" class="hidden"></div>
      <div id="chatbox"><div class="log"></div><input class="hidden" maxlength="140" placeholder="Enter: all chat · Shift+Enter: team · -1 stats -2 respawn -d perf"></div>`;
    root.append(...el.children);
    this.stat = root.querySelector('#mstat'); this.ban = root.querySelector('#duelban');
    this.log = root.querySelector('#chatbox .log'); this.inp = root.querySelector('#chatbox input');
    this.inp.addEventListener('keydown', (e) => {
      e.stopPropagation(); // keep QWER/S/B hotkeys off while typing
      if (e.key === 'Escape') return this.close();
      if (e.key !== 'Enter') return;
      const text = this.inp.value.trim();
      if (text === '-d') { this.perf = !this.perf; this.onPerf?.(this.perf); document.body.classList.toggle('ka-perf', this.perf); this.add({ sys: true, name: '', text: `Performance mode ${this.perf ? 'ON' : 'OFF'}` }); }
      else if (text) this.net.send({ t: 'chat', text, team: this.team });
      this.close();
    });
    addEventListener('keydown', (e) => {
      if (e.key !== 'Enter' || document.activeElement === this.inp || !this.active) return;
      if (document.activeElement?.tagName === 'INPUT') return;
      this.team = e.shiftKey; this.inp.placeholder = this.team ? 'Team chat (Enter)' : 'All chat · -1 stats -2 respawn -d perf';
      this.inp.classList.remove('hidden'); this.inp.focus();
    });
  }
  close() { this.inp.value = ''; this.inp.classList.add('hidden'); this.inp.blur(); }
  add(m) {
    const d = document.createElement('div'); d.innerHTML = line(m); const n = d.firstChild;
    this.log.append(n); while (this.log.children.length > 6) this.log.firstChild.remove();
    setTimeout(() => n.remove(), 12000);
  }
  update(snap, myTeam) {
    if (!snap) return;
    const mo = snap.mode, mmss = (t) => `${Math.floor(t / 60)}:${String(t % 60).padStart(2, '0')}`;
    if (mo) this.stat.textContent = mo.mode === 'score'
      ? `SCORE ${mo.shown.A} : ${mo.shown.B} · update in ${mmss(mo.nextUpdate)} · ${mmss(mo.timeLeft)} left`
      : `FIRST TO ${mo.target} KILLS · ${mmss(mo.timeLeft)} left`;
    const d = snap.duel;
    if (d && d.phase !== 'off') {
      const names = (ids) => ids.map((id) => this.names?.[snap.units.find((u) => u.id === id)?.owner] || id).join(' + ');
      const head = d.phase === 'prep' ? `DUEL ${d.bout}/${d.of} starts in ${d.t}` : d.phase === 'fight' ? `DUEL ${d.bout}/${d.of} · ${d.t}s` : 'NEXT DUEL...';
      this.ban.innerHTML = `<div class="sport">${head}</div><div><span class="red">${esc(names(d.a))}</span> vs <span class="navy">${esc(names(d.b))}</span></div>`;
      this.ban.classList.remove('hidden');
    } else {
      this.ban.classList.toggle('hidden', !(d && d.next <= 10));
      if (d && d.next <= 10) this.ban.innerHTML = `<div class="sport">DUELS IN ${d.next}</div>`;
    }
  }
  onFx(snap) {
    for (const f of snap.fx || []) if (f.kind === 'duel-win') this.add({ sys: true, name: '', text: f.team === 'draw' ? 'Duel: draw' : `Duel won by ${f.team === 'A' ? 'TEAM RED' : 'TEAM NAVY'}` });
  }
}
