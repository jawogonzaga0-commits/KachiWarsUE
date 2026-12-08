// Original procedural Web Audio: SFX + a light looping synth battle track. No samples.
// Usage: audio.attach(container) once; audio.onSnap(snap, myUnitId); audio.stinger(win).
import { assetUrl } from '../asset-url.js';
const S = { ctx: null, master: null, sfx: null, music: null, voice: null, vol: 0.6, vvol: 0.9, muted: false, musicOn: false, last: {} };
try { S.vol = +(localStorage.getItem('ka-vol') ?? 0.6); S.vvol = +(localStorage.getItem('ka-vvol') ?? 0.9); S.muted = localStorage.getItem('ka-mute') === '1'; } catch {}

function init() {
  if (S.ctx) return S.ctx.state === 'suspended' && S.ctx.resume();
  const AC = window.AudioContext || window.webkitAudioContext; if (!AC) return;
  const c = S.ctx = new AC();
  S.master = c.createGain(); S.master.connect(c.destination);
  S.sfx = c.createGain(); S.sfx.gain.value = 0.8; S.sfx.connect(S.master);
  S.music = c.createGain(); S.music.gain.value = 0.22; S.music.connect(S.master);
  S.voice = c.createGain(); S.voice.gain.value = S.vvol; S.voice.connect(S.master);
  loadVoices();
  S.noise = c.createBuffer(1, c.sampleRate, c.sampleRate);
  const d = S.noise.getChannelData(0); for (let i = 0; i < d.length; i++) d[i] = Math.random() * 2 - 1;
  applyVol();
}
function applyVol() { if (S.master) S.master.gain.setTargetAtTime(S.muted ? 0 : S.vol, S.ctx.currentTime, 0.03); }

// --- primitives ---
function tone({ f = 440, f2, type = 'sine', t = 0, dur = 0.15, gain = 0.3, out = S.sfx, attack = 0.005 }) {
  const c = S.ctx, o = c.createOscillator(), g = c.createGain(), at = c.currentTime + t;
  o.type = type; o.frequency.setValueAtTime(f, at);
  if (f2) o.frequency.exponentialRampToValueAtTime(f2, at + dur);
  g.gain.setValueAtTime(0.0001, at); g.gain.exponentialRampToValueAtTime(gain, at + attack);
  g.gain.exponentialRampToValueAtTime(0.0001, at + dur);
  o.connect(g).connect(out); o.start(at); o.stop(at + dur + 0.02);
}
function noise({ t = 0, dur = 0.1, gain = 0.3, freq = 2000, q = 1, type = 'bandpass', f2, out = S.sfx }) {
  const c = S.ctx, s = c.createBufferSource(), fl = c.createBiquadFilter(), g = c.createGain(), at = c.currentTime + t;
  s.buffer = S.noise; fl.type = type; fl.Q.value = q; fl.frequency.setValueAtTime(freq, at);
  if (f2) fl.frequency.exponentialRampToValueAtTime(f2, at + dur);
  g.gain.setValueAtTime(gain, at); g.gain.exponentialRampToValueAtTime(0.0001, at + dur);
  s.connect(fl).connect(g).connect(out); s.start(at, Math.random() * 0.5); s.stop(at + dur + 0.02);
}

const SFX = {
  hit: () => { noise({ dur: 0.08, freq: 1200, gain: 0.25 }); tone({ f: 180, f2: 90, type: 'square', dur: 0.08, gain: 0.1 }); },
  attack: () => noise({ dur: 0.07, freq: 3000, f2: 1200, q: 2, gain: 0.08 }),
  slash: () => { noise({ dur: 0.18, freq: 5000, f2: 900, q: 3, gain: 0.3 }); tone({ f: 900, f2: 300, type: 'sawtooth', dur: 0.12, gain: 0.06 }); },
  cast: () => { tone({ f: 330, f2: 990, type: 'triangle', dur: 0.25, gain: 0.18 }); tone({ f: 495, f2: 1480, type: 'sine', t: 0.03, dur: 0.22, gain: 0.1 }); },
  blink: () => { tone({ f: 1800, f2: 300, type: 'sine', dur: 0.15, gain: 0.15 }); tone({ f: 300, f2: 2400, type: 'sine', t: 0.12, dur: 0.12, gain: 0.12 }); },
  shield: () => { tone({ f: 220, type: 'triangle', dur: 0.4, gain: 0.15, attack: 0.05 }); tone({ f: 330, type: 'triangle', dur: 0.4, gain: 0.1, attack: 0.05 }); },
  zone: () => noise({ dur: 0.25, freq: 400, gain: 0.08, type: 'lowpass' }),
  levelup: () => [523, 659, 784, 1047].forEach((f, i) => tone({ f, type: 'triangle', t: i * 0.07, dur: 0.25, gain: 0.16 })),
  buy: () => { tone({ f: 1318, type: 'square', dur: 0.07, gain: 0.08 }); tone({ f: 1760, type: 'square', t: 0.07, dur: 0.15, gain: 0.08 }); },
  death: () => { tone({ f: 300, f2: 60, type: 'sawtooth', dur: 0.7, gain: 0.2 }); noise({ dur: 0.5, freq: 600, f2: 100, gain: 0.2, type: 'lowpass' }); },
  creepDeath: () => { tone({ f: 600, f2: 120, type: 'square', dur: 0.2, gain: 0.08 }); noise({ dur: 0.15, freq: 2500, gain: 0.1 }); },
  glitchThrow: () => { noise({ dur: 0.35, freq: 6000, f2: 1500, q: 4, gain: 0.25 }); tone({ f: 1400, f2: 2600, type: 'square', dur: 0.06, gain: 0.07 }); tone({ f: 2100, f2: 700, type: 'square', t: 0.07, dur: 0.07, gain: 0.07 }); tone({ f: 900, f2: 1800, type: 'sawtooth', t: 0.14, dur: 0.1, gain: 0.05 }); },
  glitchHit: () => { noise({ dur: 0.12, freq: 3000, q: 1, gain: 0.35 }); tone({ f: 220, f2: 55, type: 'square', dur: 0.18, gain: 0.18 }); [0, 0.03, 0.06].forEach((t, i) => tone({ f: 1800 - i * 500, type: 'square', t, dur: 0.025, gain: 0.08 })); },
  respawn: () => tone({ f: 200, f2: 800, type: 'triangle', dur: 0.4, gain: 0.12 }),
};
export function play(name) {
  if (!S.ctx || S.muted || !SFX[name]) return;
  const now = performance.now(); if (now - (S.last[name] || 0) < 40) return; // de-spam
  S.last[name] = now; SFX[name]();
}

// --- music: 4-bar loop, 112 bpm, A minor-ish, scheduled ahead ---
const BPM = 112, STEP = 60 / BPM / 4; // 16th notes
const BASS = [45, 45, 57, 45, 41, 41, 53, 41, 43, 43, 55, 43, 40, 40, 52, 47];
const LEAD = [69, 0, 72, 0, 76, 0, 74, 72, 0, 69, 0, 67, 69, 0, 0, 0];
const mtof = m => 440 * 2 ** ((m - 69) / 12);
let step = 0, nextT = 0, timer = null;
function schedule() {
  const c = S.ctx;
  while (nextT < c.currentTime + 0.2) {
    const bar = Math.floor(step / 16) % 4, s = step % 16, t = nextT - c.currentTime;
    const root = BASS[bar * 4 + Math.floor(s / 4)];
    if (s % 2 === 0) tone({ f: mtof(root - 12), type: 'sawtooth', t, dur: STEP * 1.6, gain: 0.22, out: S.music });
    if (s % 4 === 0) tone({ f: 120, f2: 45, type: 'sine', t, dur: 0.18, gain: 0.5, out: S.music }); // kick
    if (s % 8 === 4) noise({ t, dur: 0.12, freq: 1800, gain: 0.25, out: S.music }); // snare
    if (s % 2 === 1) noise({ t, dur: 0.03, freq: 8000, type: 'highpass', gain: 0.08, out: S.music }); // hat
    const n = LEAD[s]; if (n && bar % 2 === 1) tone({ f: mtof(n + (bar === 3 ? -2 : 0)), type: 'triangle', t, dur: STEP * 1.8, gain: 0.12, out: S.music });
    nextT += STEP; step++;
  }
}
export function startMusic() {
  if (!S.ctx || timer) return;
  nextT = S.ctx.currentTime + 0.05; timer = setInterval(schedule, 50);
}
export function stopMusic() { clearInterval(timer); timer = null; }

export function stinger(win) {
  if (!S.ctx) return; stopMusic();
  const notes = win ? [60, 64, 67, 72, 76] : [64, 62, 59, 55, 52];
  notes.forEach((m, i) => tone({ f: mtof(m), type: win ? 'square' : 'triangle', t: i * 0.13, dur: i === notes.length - 1 ? 1.2 : 0.2, gain: 0.14 }));
  if (win) tone({ f: mtof(48), type: 'sawtooth', t: 0.52, dur: 1.3, gain: 0.15 });
}

// Map snapshot fx to sounds. Only plays fx near the local hero (or by/on it).
const KIND = { dash: 'slash', counter: 'shield', projectile: 'cast', pull: 'slash', blink: 'blink', shield: 'shield', zone: 'cast', aoe: 'cast' };
export function onSnap(snap, playerId) {
  if (!S.ctx || !snap?.fx?.length) return;
  const me = snap.units?.find(u => u.owner === playerId), myId = me?.id;
  V.me = me; V.units = snap.units;
  for (const f of snap.fx) { voiceFx(f, myId); if (f.kind === 'err' && f.owner === playerId) errVoice(f.msg); }
  for (const f of snap.fx) {
    const mine = f.id === myId;
    if (me && !mine && Math.hypot((f.x ?? me.x) - me.x, (f.z ?? me.z) - me.z) > 30) continue;
    if (f.kind === 'kachi-shadow:projectile' && f.slot === 'E') { play('glitchThrow'); (V.glitch ??= new Set()).add(f.pid); if (V.glitch.size > 64) V.glitch.clear(); }
    else if (f.kind === 'hit' && f.pid && V.glitch?.has(f.pid)) play('glitchHit');
    else if (f.kind.includes(':')) play(KIND[f.kind.split(':')[1]] || 'cast');
    else if (f.kind === 'death') play(String(f.id).startsWith('c') ? 'creepDeath' : 'death');
    else if (f.kind === 'levelup') { if (mine) play('levelup'); }
    else if (f.kind === 'buy') { if (mine) play('buy'); }
    else if (f.kind === 'attack') play(mine ? 'hit' : 'attack');
    else if (f.kind === 'riposte') play('slash');
    else if (f.kind in SFX) play(f.kind);
  }
}

// Volume + mute controls; audio starts on first click anywhere.
export function attach(container) {
  if (document.getElementById('ka-audio')) return;
  const el = document.createElement('div'); el.id = 'ka-audio';
  el.style.cssText = 'position:absolute;top:8px;right:8px;z-index:50;display:flex;gap:6px;align-items:center;background:rgba(0,0,0,.45);padding:4px 8px;border-radius:6px;font:12px sans-serif;color:#fff;pointer-events:auto';
  el.innerHTML = `<button id="ka-mute" style="padding:2px 8px">${S.muted ? 'Sound off' : 'Sound on'}</button><input id="ka-vol" title="Master" type="range" min="0" max="1" step="0.05" value="${S.vol}" style="width:80px"><span>Voice</span><input id="ka-vvol" title="Voice" type="range" min="0" max="1" step="0.05" value="${S.vvol}" style="width:60px">`;
  container.appendChild(el);
  for (const ev of ['mousedown', 'contextmenu', 'keydown']) el.addEventListener(ev, e => e.stopPropagation());
  el.querySelector('#ka-mute').onclick = () => {
    S.muted = !S.muted; el.querySelector('#ka-mute').textContent = S.muted ? 'Sound off' : 'Sound on';
    try { localStorage.setItem('ka-mute', S.muted ? '1' : '0'); } catch {} applyVol();
  };
  el.querySelector('#ka-vol').oninput = e => { S.vol = +e.target.value; try { localStorage.setItem('ka-vol', S.vol); } catch {} applyVol(); };
  el.querySelector('#ka-vvol').oninput = e => { S.vvol = +e.target.value; try { localStorage.setItem('ka-vvol', S.vvol); } catch {} if (S.voice) S.voice.gain.setTargetAtTime(S.vvol, S.ctx.currentTime, 0.03); };
  const kick = () => { init(); startMusic(); };
  window.addEventListener('pointerdown', kick, { once: true });
  window.addEventListener('keydown', kick, { once: true });
}

// ---- Voice lines (docs/VOICE-LINES.md). Files from /audio/voice/manifest.json (tools/voice-manifest.mjs);
// a key with no files falls back to speechSynthesis (placeholder). Hero lines: 3D falloff + pan from the local hero;
// announcer: global. Music ducks while a line plays. D (awaken) is delayed so the shout peaks on the reveal.
const V = { man: null, buf: {}, me: null, units: null, busy: {}, lastAnn: 0 };
const HEAR = 45; // world units: beyond this other heroes' lines are silent
async function loadVoices() {
  try { V.man = await (await fetch(assetUrl('audio/voice/manifest.json'))).json(); } catch { V.man = { heroes: {}, announcer: {} }; }
}
const pick = a => a[Math.floor(Math.random() * a.length)];
async function getBuf(url) {
  if (!(url in V.buf)) V.buf[url] = fetch(assetUrl('audio/voice/' + url)).then(r => r.arrayBuffer()).then(b => S.ctx.decodeAudioData(b)).catch(() => null);
  return V.buf[url];
}
function duck(sec) {
  if (!S.music) return; const t = S.ctx.currentTime;
  S.music.gain.cancelScheduledValues(t); S.music.gain.setTargetAtTime(0.07, t, 0.05); S.music.gain.setTargetAtTime(0.22, t + sec, 0.4);
}
// say() resolves when the line has finished playing (buffer 'ended' / utterance 'end'), so callers can sequence lines.
function say(entry, { x, z, global = false, delay = 0, rate = 1, mul = 1 } = {}) {
  return new Promise(async (done) => {
    if (!S.ctx || S.muted || !entry) return done();
    let gain = mul, pan = 0; const me = V.me;
    if (!global && me && x != null) {
      const dx = x - me.x, dz = z - me.z, d = Math.hypot(dx, dz);
      if (d > HEAR) return done(); gain *= Math.max(0.15, 1 - d / HEAR) ** 1.5; pan = Math.max(-0.8, Math.min(0.8, dx / 25));
    }
    if (entry.files?.length) {
      const b = await getBuf(pick(entry.files)); if (!b) return done();
      const c = S.ctx, src = c.createBufferSource(), g = c.createGain(), p = c.createStereoPanner(), at = c.currentTime + delay;
      src.buffer = b; g.gain.value = gain; p.pan.value = pan; src.onended = () => done();
      src.connect(g).connect(p).connect(S.voice); src.start(at); setTimeout(() => duck(b.duration), delay * 1000);
    } else if (window.speechSynthesis) { // placeholder when a key has no file
      const u = new SpeechSynthesisUtterance(pick(entry.text).replace(/[…]/g, ', '));
      u.volume = Math.min(1, gain * S.vol * S.vvol); u.rate = rate; u.pitch = global ? 0.4 : 1.6; u.onend = u.onerror = () => done();
      setTimeout(() => { duck(1.5); speechSynthesis.speak(u); }, delay * 1000);
    } else done();
  });
}
const heroOf = id => V.units?.find(u => u.id === id);
export function voice(heroId, key, fx = {}) {
  const e = V.man?.heroes?.[heroId]?.[key]; if (!e) return;
  const u = heroOf(fx.id), x = fx.x ?? u?.x, z = fx.z ?? u?.z;
  const tag = (fx.id ?? heroId) + key, now = performance.now();
  if (now - (V.busy[tag] || 0) < (key === 'attack' ? 600 : 1500)) return; V.busy[tag] = now; // de-dupe (e.g. Mage F: cast fx + timestop hook)
  const delay = key === 'D' && fx.reveal ? Math.max(0, fx.reveal - 0.35) : 0; // shout peak on the awaken reveal
  if ((key === 'kill' || key === 'taunt') && A.playing) { // never talk over the announcer
    if (u && u.id === V.me?.id) { A.after.push(() => say(e, { x, z })); return; } // own hero: wait for the announcer to finish
    return void say(e, { x, z, mul: 0.25 }); // other players: -12 dB under it
  }
  say(e, { x, z, delay });
}
// Shop NPC lines (render/shops.js): only the local player's own interactions call this; 3D falloff/pan from the NPC.
// Returns false when the line has no recorded take (bubble-only line), so the caller never triggers TTS for NPCs.
export function npcVoice(name, key, x, z) {
  const e = V.man?.npcs?.['npc-' + name]?.[key]; if (!e?.files?.length) return false;
  const now = performance.now(); if (now - (V.busy['npc'] || 0) < 900) return false; V.busy['npc'] = now;
  say(e, { x, z }); return true;
}
globalThis.kaNpcVoice = npcVoice;
// Announcer: strictly sequential (next starts 150 ms after the previous 'ended'); max 3 waiting, lowest priority dropped
// (shut-down and the highest streak / multi-kill survive) so it never lags far behind the fight.
const A = { q: [], playing: false, after: [], log: null };
const PRIO = { 'SHUT DOWN': 100, 'FIRST BLOOD': 20, 'DOUBLE KILL': 32, 'TRIPLE KILL': 33, 'ULTRA KILL': 34, RAMPAGE: 35, 'KILLING SPREE': 43, DOMINATING: 44, 'MEGA KILL': 45, UNSTOPPABLE: 46, 'WICKED SICK': 47, 'MONSTER KILL': 48, GODLIKE: 49, 'BEYOND GODLIKE': 50 };
export function announce(text) {
  const e = V.man?.announcer?.[text]; if (!e) return;
  A.q.push({ text, e, p: PRIO[text] ?? 10, t: performance.now() });
  while (A.q.length > 3) { let lo = 0; A.q.forEach((x, i) => { if (x.p < A.q[lo].p) lo = i; }); A.log?.('drop', A.q[lo].text); A.q.splice(lo, 1); }
  if (!A.playing) nextAnn();
}
async function nextAnn() {
  const it = A.q.shift();
  if (!it) { A.playing = false; const w = A.after.splice(0); w.forEach(f => f()); return; }
  A.playing = true; A.log?.('start', it.text);
  await say(it.e, { global: true, rate: 0.85 });
  A.log?.('end', it.text); setTimeout(nextAnn, 150);
}
export const _annTest = { A, V, S }; // headless test hook (tools/test-announcer.mjs)
globalThis.kaVoice = (heroId, key, fx) => voice(heroId, key, fx); // vfx/android-fx.js hooks: D, D-end, F (timestop), swap
const CAST_KEYS = { Q: 1, W: 1, E: 1, R: 1, F: 1 };
function voiceFx(f, myId) {
  if (!V.man) return;
  if (f.kind.includes(':') && CAST_KEYS[f.slot]) { const u = heroOf(f.id); if (u?.heroId) voice(u.heroId, f.evo && f.slot !== 'R' && f.slot !== 'F' ? f.slot + '-evo' : f.slot, f); }
  else if (f.kind === 'attack' && f.id === myId && Math.random() < 0.25) { const u = heroOf(f.id); if (u?.heroId) voice(u.heroId, 'attack', f); } // quiet efforts, own hero, 1 in 4 swings
  else if (f.kind === 'announce') {
    announce(f.text);
    if (f.by) voice(f.by, f.streak >= 5 || f.multi >= 3 ? 'taunt' : 'kill', { id: f.id });
  } else if (f.kind.startsWith('legend-') && /spawn|banner|soon|sale|revive|channel|bubble|fork|fake-death/.test(f.kind)) { // Legends of IT taunts (manifest heroes[<kind>].taunt), max one per 7 s
    const k = f.heroId || heroOf(f.id)?.heroId, now = performance.now();
    if (k && (f.kind === 'legend-spawn' || now - (V.busy.legend || 0) > 7000)) { V.busy.legend = now; voice(k, 'taunt', f); }
  } else if (f.kind === 'rune-spawn') announce(f.type === 'bounty' ? 'BOUNTY RUNE' : 'RUNE') // runes (3f6): announcer lines come from the voice manifest when recorded
  else if (f.kind === 'rune-pick') { announce(f.type === 'bounty' ? 'BOUNTY RUNE' : String(f.name || f.type).toUpperCase() + ' RUNE'); const u = heroOf(f.id); if (u?.heroId) voice(u.heroId, 'rune', f); }
  else if (f.kind === 'death' && !f.ill) { const u = heroOf(f.id); if (u?.heroId) voice(u.heroId, 'death', f); }
  else if (f.kind === 'respawn') { const u = heroOf(f.id); if (u?.heroId && f.id === myId) voice(u.heroId, 'respawn', f); }
}

// Error lines (own hero only; controls.js err() + server 'err' fx). 2.5 s cooldown per error type.
const ERRV = [[/mana/i, 'err-mana'], [/cooldown/i, 'err-cd'], [/range/i, 'err-range'], [/full/i, 'err-full'], [/gold|afford|budget/i, 'err-gold'], [/target|enemy|ally|attack an|cannot|can't|invalid/i, 'err-target']];
const errLast = {};
export function errVoice(msg) {
  const me = V.me; if (!me?.heroId || !msg) return;
  const k = ERRV.find(([re]) => re.test(msg))?.[1]; if (!k) return;
  const now = performance.now(); if (now - (errLast[k] || 0) < 2500) return; errLast[k] = now;
  const e = V.man?.heroes?.[me.heroId]?.[k]; if (e) say(e, { global: true });
}
globalThis.kaErrVoice = errVoice;
