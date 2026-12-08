// Rooms: lobby (hero/team pick, ready) then a 20Hz authoritative game loop.
import { testLegends } from './sim/legends.js';
import { handleOrder, useItem } from './sim/actives.js';
import { TICK_RATE, MAX_PLAYERS, MAP_SIZE, BASES, ROOM_CODE_LENGTH, HERO_IDS, encode, DEFAULT_SETTINGS } from './shared.js';
import { chatCommand } from './chat.js';
import { Game } from './sim/game.js';

const rooms = new Map();
const GRACE_MS = Number(process.env.GRACE_MS || 60_000); // refresh/reconnect window
const sessions = new Map(); // token -> room
const BOT_FILL = Number(process.env.BOTS || 0); // fill up to N total players with bots at start

function newCode() {
  const A = 'ABCDEFGHJKLMNPQRSTUVWXYZ';
  let c;
  do { c = Array.from({ length: ROOM_CODE_LENGTH }, () => A[Math.floor(Math.random() * A.length)]).join(''); }
  while (rooms.has(c));
  return c;
}

export function resumeSession(client, token) {
  const r = sessions.get(token);
  const p = r && [...r.players.values()].find(q => q.token === token && !q.bot);
  if (!p || p.ws) return false;
  r.resume(client, p);
  return true;
}

function findSession(token) {
  const r = sessions.get(token);
  const p = r && [...r.players.values()].find(q => q.token === token && !q.bot);
  return p && { r, p };
}

export function sessionInfo(token) {
  const f = findSession(token); if (!f || f.p.ws) return null;
  const { r, p } = f;
  return { t: 'session', code: r.code, state: r.state, heroId: p.heroId, team: p.team, name: p.name,
    score: r.game ? { ...r.game.score } : { A: 0, B: 0 }, time: r.game ? Math.floor(r.game.time) : 0 };
}

export function surrenderSession(token) {
  const f = findSession(token); if (!f || f.p.ws) return false;
  f.r.surrender(f.p.id); return true;
}

export const getRoom = code => rooms.get(String(code || '').toUpperCase());

export function createRoom() {
  const r = new Room(newCode());
  rooms.set(r.code, r);
  return r;
}

export class Room {
  constructor(code) {
    this.code = code;
    this.players = new Map(); // id -> {id,name,heroId,team,ready,ws,bot,goneAt}
    this.state = 'lobby';
    this.game = null;
    this.timer = null;
    this.settings = { ...DEFAULT_SETTINGS };
    this.hostId = null;
  }

  send(p, msg) { if (p.ws && p.ws.readyState === 1) p.ws.send(encode(msg)); }
  broadcast(msg) { const s = encode(msg); for (const p of this.players.values()) if (p.ws?.readyState === 1) p.ws.send(s); }
  broadcastRoom() {
    this.broadcast({
      t: 'room', code: this.code, state: this.state, settings: this.settings, hostId: this.hostId,
      players: [...this.players.values()].map(({ id, name, heroId, team, ready, bot }) => ({ id, name, heroId, team, ready, ...(bot ? { bot: true } : {}) })),
    });
  }

  // Returns error string or null.
  join(client) {
    if (this.state !== 'lobby') return 'game already started';
    if (this.players.size >= MAX_PLAYERS) return 'room full';
    const count = t => [...this.players.values()].filter(p => p.team === t).length;
    const p = { id: client.id, name: client.name, heroId: HERO_IDS[this.players.size % HERO_IDS.length],
      team: count('A') <= count('B') ? 'A' : 'B', ready: false, ws: client.ws, token: client.token };
    this.players.set(p.id, p);
    if (!this.hostId) this.hostId = p.id;
    sessions.set(client.token, this);
    client.room = this;
    this.broadcastRoom();
    return null;
  }

  // disconnected=true keeps the slot for GRACE_MS so a refresh can resume it.
  leave(client, disconnected = false) {
    const p = this.players.get(client.id); if (!p) return;
    if (disconnected) {
      p.ws = null; p.ready = this.state === 'game' ? p.ready : false;
      p.dropTimer = setTimeout(() => this.drop(p), GRACE_MS);
      this.setAfk(p, true);
    } else this.remove(p);
    if (![...this.players.values()].some(q => q.ws || q.dropTimer)) return this.close();
    this.broadcastRoom();
  }

  // Grace over. In a match the hero stays AFK for the whole match (no bot, no drop);
  // in the lobby the slot is freed. Room closes once nobody is connected.
  drop(p) {
    p.dropTimer = null;
    if (this.state !== 'game') this.remove(p);
    if (![...this.players.values()].some(q => q.ws)) return this.close();
    this.broadcastRoom();
    this.maybeStart();
  }

  remove(p) {
    clearTimeout(p.dropTimer); sessions.delete(p.token);
    this.players.delete(p.id);
    if (this.hostId === p.id) this.hostId = [...this.players.values()].find(q => !q.bot)?.id || null;
    if (this.game && p.unitId) this.game.units.delete(p.unitId);
  }

  // Reattach a refreshed client to its old slot (same id, unit, gold, items, level).
  resume(client, p) {
    clearTimeout(p.dropTimer); p.dropTimer = null;
    p.ws = client.ws; this.setAfk(p, false); client.id = p.id; client.name = p.name; client.room = this;
    this.send(p, { t: 'welcome', playerId: p.id, token: p.token });
    this.broadcastRoom();
    if (this.state === 'game') this.send(p, this.startMsg(p));
  }

  // Leave the match for good: hero removed; a team with nobody left loses.
  surrender(pid) {
    const p = this.players.get(pid); if (!p) return;
    const team = p.team;
    this.remove(p);
    if (this.state === 'game' && this.game && !this.game.winner) {
      const left = [...this.players.values()].some(q => q.team === team);
      if (!left) this.game.winner = team === 'A' ? 'B' : 'A';
    }
    if (![...this.players.values()].some(q => q.ws)) return this.close();
    this.broadcastRoom();
  }

  setAfk(p, afk) { const u = this.game?.units.get(p.unitId); if (u) u.afk = afk; }

  maybeStart() {
    const ps = [...this.players.values()];
    if (this.state === 'lobby' && ps.length && ps.every(h => h.ready && h.ws)) this.start();
  }

  handle(client, m) {
    const p = this.players.get(client.id); if (!p) return;
    if (this.state === 'end' && m.t === 'ready') { // rematch vote
      p.ready = true;
      const humans = [...this.players.values()].filter(h => !h.bot && h.ws);
      if (humans.every(h => h.ready)) {
        for (const h of [...this.players.values()]) if (h.bot || !h.ws) this.remove(h);
        for (const h of this.players.values()) { h.ready = false; h.unitId = null; }
        this.state = 'lobby'; this.game = null;
      }
      this.broadcastRoom();
      return null;
    }
    if (m.t === 'chat') return chatCommand(this, p, m);
    if (m.t === 'setSettings') return this.setSettings(p, m.settings);
    if (this.state === 'lobby') {
      if (m.t === 'pickHero') {
        if (!HERO_IDS.includes(m.heroId)) return 'unknown hero';
        if (this.settings.pick === 'random') return 'random pick (-r): heroes are dealt at start';
        if (this.settings.pick === 'select' && [...this.players.values()].some(q => q !== p && !q.bot && q.heroId === m.heroId)) return 'hero already taken (-s)';
        p.heroId = m.heroId; p.ready = false;
        // bots never block a human pick: move any bot off this hero
        for (const q of this.players.values()) if (q.bot && q.heroId === m.heroId) q.heroId = HERO_IDS.find(h => ![...this.players.values()].some(o => o.heroId === h)) || q.heroId;
      }
      else if (m.t === 'pickTeam') { if (m.team !== 'A' && m.team !== 'B') return 'bad team'; p.team = m.team; p.ready = false; }
      else if (m.t === 'ready') { p.ready = true; }
      else return null;
      this.broadcastRoom();
      this.maybeStart();
      return null;
    }
    if (this.state !== 'game') return null;
    const g = this.game;
    if (m.t === 'move') g.cmdMove(p.id, m.x, m.z);
    else if (m.t === 'stop') g.cmdStop(p.id);
    else if (m.t === 'buy') return g.cmdBuy(p.id, m.itemId, m.shopId);
    else if (m.t === 'sell') return g.cmdSell(p.id, m.slot, m.shopId);
    else if (m.t === 'dropItem') return g.cmdDrop(p.id, m.slot);
    else if (m.t === 'pickup') return g.cmdPickup(p.id, m.gid);
    else if (m.t === 'buyback') return g.cmdBuyback(p.id);
    else if (m.t === 'teleport') return g.cmdTeleport(p.id, m.mode, m.targetId);
    else if (m.t === 'cast') return g.cmdCast(p.id, m.slot, m.x, m.z, m.targetId);
    else if (m.t === 'levelSkill') return g.cmdLevelSkill(p.id, m.slot);
    else if (m.t === 'attack' || m.t === 'attackMove' || m.t === 'hold') return handleOrder(g, p.id, m);
    else if (m.t === 'useItem') return useItem(g, p.id, m.slot, m.x, m.z, m.targetId);
    return null;
  }

  // Host only, lobby only. Partial settings merge; un-readies everyone so they see the change.
  setSettings(p, s) {
    if (p.id !== this.hostId) return 'only the host can change settings';
    if (this.state !== 'lobby') return 'settings are locked once the match starts';
    for (const k of Object.keys(DEFAULT_SETTINGS)) if (s[k] !== undefined) this.settings[k] = s[k];
    if (this.settings.pick === 'select') { // drop duplicate picks
      const seen = new Set();
      for (const q of this.players.values()) { if (seen.has(q.heroId)) q.heroId = HERO_IDS.find(h => ![...this.players.values()].some(o => o.heroId === h)) || q.heroId; seen.add(q.heroId); }
    }
    for (const q of this.players.values()) q.ready = false;
    this.broadcastRoom();
    return null;
  }

  // chat to everyone (or team only), or a system line to one player
  chat(from, text, team) {
    const msg = { t: 'chat', from: from?.id ?? null, name: from?.name ?? 'SYSTEM', team: !!team, text };
    const s = encode(msg);
    for (const q of this.players.values()) if (q.ws?.readyState === 1 && (!team || q.team === from.team)) q.ws.send(s);
  }
  sys(p, text) { this.send(p, { t: 'chat', from: null, name: 'SYSTEM', sys: true, text }); }
  sysAll(text) { this.broadcast({ t: 'chat', from: null, name: 'SYSTEM', sys: true, text }); }

  startMsg(p) {
    return { t: 'start', map: { size: MAP_SIZE, bases: BASES }, settings: this.settings, you: { id: p.id, playerId: p.id, unitId: p.unitId, team: p.team } };
  }

  start() {
    for (let i = 0; this.players.size < Math.min(BOT_FILL, MAX_PLAYERS); i++) {
      const count = t => [...this.players.values()].filter(p => p.team === t).length;
      const id = 'bot' + (i + 1);
      const used = new Set([...this.players.values()].map(q => q.heroId));
      this.players.set(id, { id, name: 'Bot ' + (i + 1), heroId: HERO_IDS.find(h => !used.has(h)) || HERO_IDS[i % HERO_IDS.length],
        team: count('A') <= count('B') ? 'A' : 'B', ready: true, bot: true, ws: null });
    }
    if (this.settings.pick === 'random') { // deal heroes: distinct while the pool lasts
      const pool = [...HERO_IDS].sort(() => Math.random() - 0.5);
      [...this.players.values()].forEach((q, i) => { q.heroId = pool[i % pool.length]; });
    }
    this.state = 'game';
    this.game = new Game([...this.players.values()], this.settings);
    for (const u of this.game.units.values()) if (u.owner) this.players.get(u.owner).unitId = u.id;
    if (process.env.KA_TEST_LVL) for (const u of this.game.units.values()) if (u.owner && this.players.has(u.owner)) this.game.giveXp(u, 1e7); // capture/test only (docs/SKILL-ACTIONS.md)
    if (process.env.KA_TEST_ARENA) { let i = 0; for (const u of this.game.units.values()) if (u.owner && !u.creep) { const humans = !this.players.get(u.owner)?.bot; Object.assign(u, humans ? { x: 30, z: 30 } : { x: 30 + (u.team === this.game.unitOf([...this.players.values()].find(q => !q.bot)?.id)?.team ? -6 : 3.5) + (i % 2) * 1.5, z: 28 + (i++ % 3) * 2 }); } } // capture only: enemies next to the human
    if (process.env.KA_TEST_LEGENDS) testLegends(this.game); // capture only: all 6 legends + a boss drop on the map at once
    this.broadcastRoom();
    for (const p of this.players.values()) this.send(p, this.startMsg(p));
    // Drift-free tick loop: setInterval(50) runs ~9% slow on Windows, which made game time lag real time and
    // the client's snapshot timeline jitter. Schedule each tick against start + n * 50 ms instead.
    const ms = 1000 / TICK_RATE; let t0 = performance.now(), n = 0;
    const loop = () => {
      if (this.timer !== timer) return;
      this.tick(); n++;
      if (this.timer !== timer) return; // match ended / room closed during the tick
      let wait = t0 + n * ms - performance.now();
      if (wait < -250) { t0 = performance.now(); n = 0; wait = ms; } // long stall: don't burst-catch-up
      this.timer = timer = setTimeout(loop, Math.max(0, wait));
    };
    let timer = this.timer = setTimeout(loop, ms);
  }

  tick() {
    const g = this.game;
    g.step();
    this.broadcast(g.snapshot());
    // drop players gone too long (unit stays but idles)
    if (g.winner) {
      this.state = 'end';
      for (const p of this.players.values()) p.ready = false;
      clearInterval(this.timer); this.timer = null;
      this.broadcast({ t: 'end', winner: g.winner });
      this.broadcastRoom();
    }
  }

  close() {
    clearInterval(this.timer); rooms.delete(this.code);
    for (const p of this.players.values()) { clearTimeout(p.dropTimer); sessions.delete(p.token); }
  }
}
