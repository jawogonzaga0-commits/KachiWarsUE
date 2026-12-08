// Full-page "match in progress" screen shown after a refresh/reopen: CONTINUE or SURRENDER.
import { heroThumb } from './thumbs.js';
import { HEROES } from '@kachi/shared/src/heroes.js';
import { TEAM_NAME } from './lobby.js';
import { assetUrl } from './asset-url.js';

const KEY = 'ka-session';
export const saveSession = (s) => { try { localStorage.setItem(KEY, JSON.stringify(s)); } catch {} };
export const loadSession = () => { try { return JSON.parse(localStorage.getItem(KEY)); } catch { return null; } };
export const clearSession = () => { try { localStorage.removeItem(KEY); } catch {} };

const esc = (s) => String(s ?? '').replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
const mmss = (t) => `${Math.floor(t / 60)}:${String(t % 60).padStart(2, '0')}`;

let css = false;
function style() {
  if (css) return; css = true;
  const s = document.createElement('style');
  s.textContent = `
#resume { position:fixed; inset:0; z-index:60; display:flex; align-items:center; justify-content:center; padding:16px;
  background:linear-gradient(rgba(13,27,61,.55), rgba(13,27,61,.85)), url(${assetUrl('brand/lobby-keyart.png')}) center/cover no-repeat; }
#resume .glass { width:min(520px,100%); padding:28px; display:flex; flex-direction:column; gap:16px; text-align:center; }
#resume .row { display:flex; gap:18px; align-items:center; text-align:left; }
#resume img.portrait { width:120px; height:120px; object-fit:cover; border-radius:8px; border:2px solid var(--red); background:var(--navy2); }
#resume h1 { margin:0; font-style:italic; font-weight:900; text-transform:uppercase; }
#resume .muted { color:var(--muted); }
#resume .score { font-size:28px; font-weight:900; font-style:italic; }
#resume .btns { display:flex; gap:12px; justify-content:center; flex-wrap:wrap; }
#resume button.ghost { background:transparent; border:2px solid var(--muted); }`;
  document.head.appendChild(s);
}

export function hideResume() { document.getElementById('resume')?.remove(); }

// info = server {t:'session', code, heroId, team, score, time}
export function showResume(info, { onContinue, onSurrender }) {
  style(); hideResume();
  const hero = HEROES[info.heroId];
  const el = document.createElement('div'); el.id = 'resume';
  const main = () => `
    <div class="glass">
      <h1>Match in progress</h1>
      <div class="row">
        <img class="portrait" src="${heroThumb(info.heroId)}" alt="" onerror="this.style.visibility='hidden'">
        <div>
          <div style="font-size:20px;font-weight:900">${esc(hero?.name || info.heroId)}</div>
          <div class="muted">${esc(TEAM_NAME[info.team] || info.team)} &middot; Room ${esc(info.code)} &middot; ${mmss(info.time || 0)}</div>
          <div class="score"><span style="color:var(--red2)">${info.score?.A ?? 0}</span> : <span style="color:var(--cyan)">${info.score?.B ?? 0}</span></div>
          <div class="muted">Your hero is AFK until you choose.</div>
        </div>
      </div>
      <div class="btns"><button id="rs-cont">Continue</button><button id="rs-surr" class="ghost">Surrender</button></div>
    </div>`;
  const confirm = () => `
    <div class="glass">
      <h1>Surrender?</h1>
      <p class="muted">You leave this match for good and your hero is removed. Your team keeps playing.</p>
      <div class="btns"><button id="rs-yes">Yes, surrender</button><button id="rs-no" class="ghost">Back</button></div>
    </div>`;
  const render = (html) => {
    el.innerHTML = html;
    el.querySelector('#rs-cont')?.addEventListener('click', () => { hideResume(); onContinue(); });
    el.querySelector('#rs-surr')?.addEventListener('click', () => render(confirm()));
    el.querySelector('#rs-no')?.addEventListener('click', () => render(main()));
    el.querySelector('#rs-yes')?.addEventListener('click', () => { hideResume(); onSurrender(); });
  };
  render(main());
  document.body.appendChild(el);
}
