// First-visit intro cinematic (docs/INTRO-CINEMATIC.md).
// Plays /intro/intro.(webm|mp4) full page, muted autoplay + "tap for sound" + SKIP.
// If the video is missing it skips the film: logo pre-roll, then the slash logo reveal only.
// Ends on the official PC Worth logo (real file, never AI-drawn).
import { assetUrl } from './asset-url.js';
const SEEN = 'ka-intro-seen';
// Story order: calm -> threat -> rally -> spell -> rival clash -> cliffhanger -> slash at the lens.
const END_MS = 3200, PRE_MS = 2300;

export const introSeen = () => { try { return localStorage.getItem(SEEN) === '1'; } catch { return true; } };

const CSS = `
#ka-intro{position:fixed;inset:0;z-index:9999;background:#05070f;overflow:hidden;font-family:Montserrat,system-ui,sans-serif;opacity:1;transition:opacity .45s}
#ka-intro.out{opacity:0}
#ka-intro video,#ka-intro .kb{position:absolute;inset:0;width:100%;height:100%;object-fit:cover}
#ka-intro .kb{opacity:0;transition:opacity .7s ease;will-change:transform,opacity}
#ka-intro .kb.on{opacity:1}
#ka-intro .end{position:absolute;inset:0;display:flex;align-items:center;justify-content:center;background:radial-gradient(circle at 50% 50%,#13204a 0,#05070f 70%);opacity:0;transition:opacity .6s}
#ka-intro .end.on{opacity:1}
#ka-intro .end{flex-direction:column;gap:1.2vh}
#ka-intro .end img{width:min(40vw,560px);transform:scale(.94);transition:transform 2.4s ease-out}
#ka-intro .end h1{margin:0;font:900 italic clamp(34px,6vw,92px)/1 Montserrat,system-ui,sans-serif;letter-spacing:.04em;color:#fff;transform:scale(.94);transition:transform 2.4s ease-out}
#ka-intro .end h1 b{color:#e3243b}
#ka-intro .end .lch{display:inline-block;min-width:.55em;text-align:center;opacity:0;transform:translateY(.4em) skewX(-14deg) scale(1.4);filter:blur(6px)}
#ka-intro .end .lch.go{animation:kaIn .32s cubic-bezier(.2,.9,.3,1.25) forwards}
#ka-intro .end .lch.lock{opacity:1;transform:none;filter:none;animation:kaLock .55s ease-out}
@keyframes kaIn{to{opacity:1;transform:none;filter:none}}
@keyframes kaLock{0%{color:#fff;text-shadow:0 0 20px #4ff3ff,0 0 44px #4ff3ff;transform:scale(1.3)}100%{text-shadow:none;transform:none}}
#ka-intro .end.on h1{transform:scale(1)}
#ka-intro .half{position:absolute;inset:0;z-index:2;transition:transform .9s cubic-bezier(.2,.7,.2,1),opacity .45s .5s}
#ka-intro .half canvas{width:100%;height:100%;display:block}
#ka-intro .slash{position:absolute;z-index:3;left:-10%;top:50%;width:120%;height:6px;background:#fff;box-shadow:0 0 18px #fff,0 0 42px #ff3048,0 0 80px #29d3ff;transform-origin:0 50%;transform:rotate(29.36deg) translateY(-50%) scaleX(0);transition:transform .22s ease-in,opacity .5s .5s}
#ka-intro .end.on img{transform:scale(1)}
#ka-intro .pre,#ka-intro .lg{position:absolute;inset:0}
#ka-intro .pre{background:radial-gradient(circle at 50% 50%,#101a3c 0,#05070f 75%)}
#ka-intro .lg{display:flex;flex-direction:column;align-items:center;justify-content:center;gap:22px;opacity:0;transition:opacity .5s ease}
#ka-intro .lg.on{opacity:1}
#ka-intro .lg img{max-width:min(42vw,560px);max-height:30vh}
#ka-intro .lg small{font-size:13px;letter-spacing:.4em;color:#9fb0d8}
#ka-intro .lg .ph{font-size:clamp(28px,4vw,52px);letter-spacing:.12em;color:#fff}
#ka-intro button{position:absolute;bottom:28px;z-index:2;font:700 14px/1 Montserrat,system-ui,sans-serif;letter-spacing:.12em;color:#fff;background:rgba(10,16,40,.55);border:1px solid rgba(255,255,255,.35);border-radius:999px;padding:12px 20px;cursor:pointer;backdrop-filter:blur(6px)}
#ka-intro button:hover{background:rgba(220,30,50,.75);border-color:transparent}
#ka-intro .skip{right:28px}
#ka-intro .snd{left:28px}
`;

let open = false;
const spl = (w, o) => [...w].map((c, i) => `<span class="lch" style="--i:${i + o}" data-c="${c}">${c}</span>`).join('');
// Letter-by-letter KACHI ARENA reveal after the slash: each letter decodes through tech glyphs, slams in, flashes.
function revealTitle(root, delay) {
  const GL = '01<>/#$%&*+=?[]{}|';
  root.querySelectorAll('.end .lch').forEach((el) => {
    const start = performance.now() + delay + Number(el.style.getPropertyValue('--i')) * 110;
    el.textContent = ' ';
    const tick = (t) => {
      if (!el.isConnected) return;
      if (t < start) return requestAnimationFrame(tick);
      if (t - start < 320) { el.classList.add('go'); el.textContent = GL[(Math.random() * GL.length) | 0]; return requestAnimationFrame(tick); }
      el.textContent = el.dataset.c; el.classList.add('lock');
    };
    requestAnimationFrame(tick);
  });
}

export function playIntro({ force = false } = {}) {
  if (open || (!force && introSeen())) return Promise.resolve();
  open = true;
  try { localStorage.setItem(SEEN, '1'); } catch {}
  return new Promise((resolve) => {
    if (!document.getElementById('ka-intro-css')) {
      const st = document.createElement('style'); st.id = 'ka-intro-css'; st.textContent = CSS; document.head.appendChild(st);
    }
    const root = document.createElement('div');
    root.id = 'ka-intro';
    root.innerHTML = `<div class="end"><img src="${assetUrl('brand/logo_tagline_white.png')}" alt="PC Worth"><h1>${spl('KACHI',0)} <b>${spl('ARENA',6)}</b></h1></div>
      <button class="snd" hidden>TAP FOR SOUND</button><button class="skip">SKIP &#9654;&#9654;</button>`;
    document.body.appendChild(root);
    const end = root.querySelector('.end'), snd = root.querySelector('.snd');
    const timers = [];
    let done = false, video = null;
    const finish = () => {
      if (done) return; done = true;
      timers.forEach(clearTimeout); window.removeEventListener('keydown', onKey);
      if (video) video.pause();
      root.classList.add('out');
      setTimeout(() => { root.remove(); open = false; resolve(); }, 460);
    };
    const onKey = (e) => { if (e.key === 'Escape' || e.key === 'Enter' || e.key === ' ') finish(); };
    window.addEventListener('keydown', onKey);
    root.querySelector('.skip').onclick = finish;
    // Slash-and-crack reveal: freeze the last frame, a blade streak cuts it diagonally,
    // the two halves split apart and the official logo shows in the gap.
    let cut = false;
    const slashReveal = (src) => {
      if (cut || done) return; cut = true; snd.hidden = true;
      const W = root.clientWidth, H = root.clientHeight, dpr = Math.min(devicePixelRatio || 1, 2);
      const sw = src?.videoWidth || src?.naturalWidth || 0, sh = src?.videoHeight || src?.naturalHeight || 0;
      const halves = [['0 0,100% 0,100% 100%', -1], ['0 0,100% 100%,0 100%', 1]].map(([poly, dir]) => {
        const d = document.createElement('div'); d.className = 'half'; d.style.clipPath = `polygon(${poly})`;
        const c = document.createElement('canvas'); c.width = W * dpr; c.height = H * dpr; d.appendChild(c);
        const g = c.getContext('2d'); g.fillStyle = '#05070f'; g.fillRect(0, 0, c.width, c.height);
        if (sw && sh) { const k = Math.max(c.width / sw, c.height / sh); try { g.drawImage(src, (c.width - sw * k) / 2, (c.height - sh * k) / 2, sw * k, sh * k); } catch {} }
        root.insertBefore(d, snd); d._dir = dir; return d;
      });
      if (video) video.style.visibility = 'hidden';
      root.querySelectorAll('.kb').forEach((im) => { im.style.visibility = 'hidden'; });
      const line = document.createElement('div'); line.className = 'slash';
      line.style.transform = `rotate(${Math.atan2(H, W)}rad) translateY(-50%) scaleX(0)`;
      line.style.top = '0'; line.style.left = '0'; line.style.width = `${Math.hypot(W, H)}px`;
      root.insertBefore(line, snd);
      end.style.zIndex = 1; end.classList.add('on'); revealTitle(root, 520);
      requestAnimationFrame(() => requestAnimationFrame(() => {
        line.style.transform = `rotate(${Math.atan2(H, W)}rad) translateY(-50%) scaleX(1)`;
        timers.push(setTimeout(() => {
          root.animate([{ transform: 'translate(0,0)' }, { transform: 'translate(-8px,6px)' }, { transform: 'translate(6px,-4px)' }, { transform: 'translate(0,0)' }], { duration: 260 });
          const nx = H / Math.hypot(W, H) * 0.14 * W, ny = W / Math.hypot(W, H) * 0.14 * H; // push apart along the cut's normal
          halves.forEach((h) => { h.style.transform = `translate(${-h._dir * nx}px,${h._dir * ny}px) rotate(${h._dir * 1.5}deg)`; h.style.opacity = '0'; });
          line.style.opacity = '0';
        }, 240));
        timers.push(setTimeout(finish, 240 + END_MS));
      }));
    };

    // No video yet -> no stills (owner rule): go straight to the slash-and-crack logo reveal.
    let slides = false;
    const slideshow = () => {
      if (slides || done) return; slides = true;
      if (video) { video.remove(); video = null; }
      slashReveal(null);
    };

    // Logo pre-roll: official PC Worth logo, then "Powered by" + official SIMSO Tech logo file.
    const pre = document.createElement('div');
    pre.className = 'pre';
    pre.innerHTML = `<div class="lg"><img src="${assetUrl('brand/logo_tagline_white.png')}" alt="PC Worth"></div>
      <div class="lg"><small>POWERED BY</small><img class="simso" src="${assetUrl('brand/simsotech-logo.svg')}" alt="SIMSO Tech"><b class="ph" hidden>SIMSO TECH</b></div>`;
    root.insertBefore(pre, end);
    const simso = pre.querySelector('.simso');
    simso.onerror = () => { simso.remove(); pre.querySelector('.ph').hidden = false; }; // placeholder until the file lands
    const lgs = pre.querySelectorAll('.lg');
    timers.push(setTimeout(() => lgs[0].classList.add('on'), 50));
    timers.push(setTimeout(() => lgs[0].classList.remove('on'), PRE_MS - 500));
    timers.push(setTimeout(() => lgs[1].classList.add('on'), PRE_MS));
    timers.push(setTimeout(() => lgs[1].classList.remove('on'), 2 * PRE_MS - 500));
    timers.push(setTimeout(() => { pre.remove(); startFilm(); }, 2 * PRE_MS));

    const startFilm = () => {
    video = document.createElement('video');
    Object.assign(video, { muted: true, autoplay: true, playsInline: true, preload: 'auto' });
    video.setAttribute('playsinline', '');
    video.innerHTML = `<source src="${assetUrl('intro/intro.webm')}" type="video/webm"><source src="${assetUrl('intro/intro.mp4')}" type="video/mp4">`;
    root.insertBefore(video, end);
    let started = false;
    // The last <source> failing fires 'error' on that source element.
    video.querySelector('source:last-child').addEventListener('error', () => { if (!started) slideshow(); });
    video.addEventListener('playing', () => { started = true; snd.hidden = !video.muted; }, { once: true });
    video.addEventListener('ended', () => slashReveal(video));
    snd.onclick = () => { video.muted = false; video.volume = 0.8; snd.hidden = true; };
    video.play().catch(() => {});
    // Nothing playing after 4 s (blocked or very slow) -> logo reveal only.
    timers.push(setTimeout(() => { if (!started && !done) slideshow(); }, 4000));
    };
  });
}
