// WebSocket client + snapshot interpolation (100 ms buffer).
import { TICK_MS } from '@kachi/shared/src/constants.js';
const INTERP_MS = 100;

export class Net {
  constructor(url) {
    this.url = url;
    this.handlers = {};
    this.snaps = []; // {time, snap}
    this.queue = [];
  }
  on(t, fn) { this.handlers[t] = fn; }
  connect() {
    return new Promise((resolve, reject) => {
      const ws = this.ws = new WebSocket(this.url);
      let opened = false;
      this.ws.onopen = () => { opened = true; this.queue.forEach((m) => this.ws.send(m)); this.queue = []; resolve(); };
      this.ws.onerror = () => reject(new Error('Cannot reach server at ' + this.url));
      this.ws.onclose = () => { if (opened && ws === this.ws && this.handlers.close) this.handlers.close(); };
      this.ws.onmessage = (e) => {
        let msg;
        try { msg = JSON.parse(e.data); } catch { return; }
        if (msg.t === 'snap') {
          // Timeline from server ticks (50 ms apart) instead of jittery arrival times: offset = earliest arrival seen,
          // relaxed slowly so clock drift / a lag spike can't freeze it. Keeps fx spacing exact (attack point -> hit).
          const now = performance.now(), base = msg.tick * TICK_MS;
          this.off = this.off == null || msg.tick < this.lastTick ? now - base : Math.min(this.off + 0.5, now - base); this.lastTick = msg.tick;
          this.snaps.push({ time: base + this.off, snap: msg });
          if (this.snaps.length > 30) this.snaps.shift();
        }
        const h = this.handlers[msg.t];
        if (h) h(msg);
      };
    });
  }
  send(obj) {
    const m = JSON.stringify(obj);
    if (this.ws && this.ws.readyState === 1) this.ws.send(m); else this.queue.push(m);
  }
  resetSnaps() { this.snaps = []; }
  // Snapshots whose moment has reached the render timeline (now - INTERP_MS): their fx play in sync with the
  // interpolated units instead of 100 ms early on wall-clock arrival.
  dueSnaps() {
    const rt = performance.now() - INTERP_MS, out = [];
    for (const e of this.snaps) if (!e.played && e.time <= rt) { e.played = true; out.push(e.snap); }
    return out;
  }
  // Server projectiles at the render time: Map id -> {x, z, o, t}. Lerped like units, never ahead of the server.
  projectiles() {
    const s = this.snaps, out = new Map(); if (!s.length) return out;
    const rt = performance.now() - INTERP_MS;
    let a = s[0], b = s[0];
    for (let i = s.length - 1; i >= 0; i--) if (s[i].time <= rt) { a = s[i]; b = s[i + 1] || s[i]; break; }
    const k = b.time > a.time ? Math.min(1, Math.max(0, (rt - a.time) / (b.time - a.time))) : 1;
    const prev = new Map((a.snap.prj || []).map((p) => [p.id, p]));
    for (const p of a.snap.prj || []) out.set(p.id, p); // still in flight at a
    for (const p of b.snap.prj || []) { const q = prev.get(p.id); if (q) out.set(p.id, { ...p, x: q.x + (p.x - q.x) * k, z: q.z + (p.z - q.z) * k }); }
    return out;
  }
  latest() { return this.snaps.length ? this.snaps[this.snaps.length - 1].snap : null; }

  // Returns interpolated unit list at (now - 100ms).
  interpolated() {
    const s = this.snaps;
    if (!s.length) return [];
    const rt = performance.now() - INTERP_MS;
    let a = s[0], b = s[0];
    for (let i = s.length - 1; i >= 0; i--) {
      if (s[i].time <= rt) { a = s[i]; b = s[i + 1] || s[i]; break; }
    }
    const span = b.time - a.time;
    const k = span > 0 ? Math.min(1, Math.max(0, (rt - a.time) / span)) : 1;
    const prev = new Map(a.snap.units.map((u) => [u.id, u]));
    return b.snap.units.map((u) => {
      const p = prev.get(u.id);
      if (!p) return u;
      if (Math.hypot(u.x - p.x, u.z - p.z) > 4) return k < 0.5 ? { ...u, x: p.x, z: p.z, rot: p.rot } : u; // blink/teleport: instant, never a 50 ms slide (dashes move <= 2 u per tick)
      return { ...u, x: p.x + (u.x - p.x) * k, z: p.z + (u.z - p.z) * k, rot: lerpAngle(p.rot, u.rot, k) };
    });
  }
}

function lerpAngle(a, b, k) {
  let d = b - a;
  while (d > Math.PI) d -= Math.PI * 2;
  while (d < -Math.PI) d += Math.PI * 2;
  return a + d * k;
}
