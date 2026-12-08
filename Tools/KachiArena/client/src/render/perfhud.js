// F3 FPS / ping counter + FPS limit (0 = unlimited, i.e. monitor refresh via requestAnimationFrame).
const get = (k, d) => { try { return localStorage.getItem(k) ?? d; } catch { return d; } };
const put = (k, v) => { try { localStorage.setItem(k, v); } catch {} };

export class PerfHud {
  constructor(net) {
    this.net = net; this.limit = +get('ka-fpslimit', 0); this.on = get('ka-f3', '0') === '1';
    this.el = document.createElement('div');
    this.el.style.cssText = 'position:fixed;top:104px;right:8px;z-index:60;font:700 12px/1.3 monospace;color:#fff;background:#0009;padding:3px 7px;border-radius:4px;pointer-events:none';
    this.el.hidden = !this.on; document.body.append(this.el);
    this.frames = 0; this.acc = 0; this.worst = 0; this.ping = null; this.last = 0;
    net.on('pong', (m) => { this.ping = Math.round(performance.now() - m.c); });
    addEventListener('keydown', (e) => { if (e.key === 'F3') { e.preventDefault(); this.toggle(); } });
  }
  toggle() { this.on = !this.on; this.el.hidden = !this.on; put('ka-f3', this.on ? '1' : '0'); }
  setLimit(v) { this.limit = +v || 0; put('ka-fpslimit', this.limit); }
  // true = render this rAF tick. Small tolerance so a 60 cap on a 60 Hz screen never drops frames.
  shouldRender(now) {
    if (!this.limit) return true;
    if (now - this.last < 1000 / this.limit - 1.5) return false;
    this.last = now; return true;
  }
  frame(dtMs) {
    if (!this.on) return;
    this.frames++; this.acc += dtMs; this.worst = Math.max(this.worst, dtMs);
    if (this.acc < 500) return;
    if (this.net.ws?.readyState === 1) this.net.send({ t: 'ping', c: performance.now() });
    this.el.textContent = `${Math.round(this.frames * 1000 / this.acc)} FPS  max ${this.worst.toFixed(0)} ms  ping ${this.ping ?? '-'} ms`;
    this.frames = 0; this.acc = 0; this.worst = 0;
  }
}
