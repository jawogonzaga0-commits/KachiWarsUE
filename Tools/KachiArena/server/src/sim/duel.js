// Duels (room setting): every 5 min all heroes go to the duel arena. Bouts are 1v1, pairing team A[i] vs B[i];
// if the teams are uneven the last bout is a team duel of the leftovers vs the whole other team.
// Others watch from the ring (frozen, untouchable). 60 s max per bout (then higher HP% wins).
// Winner side: gold + XP each, team score. Afterwards everyone returns to where they were with full HP/MP.
import { dist } from './vec.js';
import { onDuelWin } from './modes.js';

export const DUEL = {
  everyS: 300, prepS: 3, maxS: 60, gapS: 2,
  arena: { x: 60, z: 60, r: 7 }, // centre plaza inside the Core Spring ring (FoC 'select zone'); keep in sync with client layout.js DUEL_ARENA
  reward: { gold: 300, xp: 250 },
};

export function initDuel(g) { g.duel = { phase: 'off', next: DUEL.everyS }; }

const heroes = g => [...g.units.values()].filter(u => !u.creep);
const A = DUEL.arena;

// Who may hurt whom while a duel is running: only the two sides of the current bout, against each other.
export function duelBlocks(g, src, tgt) {
  const d = g.duel; if (!d || d.phase === 'off') return false;
  if (d.phase !== 'fight') return !!(src && !src.creep) || !tgt.creep;
  const side = u => (d.a.includes(u.id) ? 'a' : d.b.includes(u.id) ? 'b' : null);
  if (tgt.duelOut || src?.duelOut) return true;
  if (tgt.creep) return !!(src && !src.creep); // heroes leave creeps alone
  const st = side(tgt), ss = src && side(src);
  return !st || !ss || st === ss;
}
export const inDuel = g => g.duel && g.duel.phase !== 'off';
export const isWatcher = (g, u) => inDuel(g) && !u.creep && !(g.duel.phase === 'fight' && (g.duel.a.includes(u.id) || g.duel.b.includes(u.id)));

function seat(g, u, i, n) { // spectator ring just outside the arena
  const ang = (i / Math.max(1, n)) * Math.PI * 2;
  Object.assign(u, { x: A.x + Math.cos(ang) * (A.r + 3), z: A.z + Math.sin(ang) * (A.r + 3), moveTo: null, attackTarget: null, state: 'idle' });
}
function revive(u) { Object.assign(u, { hp: u.maxHp, mp: u.maxMp, state: 'idle', respawn: 0, shield: 0, counter: 0, stun: 0, slowT: 0, slowPct: 0, moveTo: null, attackTarget: null }); }

function start(g) {
  const hs = heroes(g);
  const ta = hs.filter(u => u.team === 'A'), tb = hs.filter(u => u.team === 'B');
  if (!ta.length || !tb.length) { g.duel.next = g.time + DUEL.everyS; return; }
  const bouts = [];
  const n = Math.min(ta.length, tb.length);
  for (let i = 0; i < n; i++) bouts.push({ a: [ta[i].id], b: [tb[i].id] });
  if (ta.length !== tb.length) bouts.push({ a: (ta.length > n ? ta.slice(n) : ta).map(u => u.id), b: (tb.length > n ? tb.slice(n) : tb).map(u => u.id), team: true });
  const saved = {};
  for (const u of hs) { saved[u.id] = { x: u.x, z: u.z, dead: u.state === 'dead' }; revive(u); }
  hs.forEach((u, i) => seat(g, u, i, hs.length));
  Object.assign(g.duel, { phase: 'prep', bouts, bout: -1, saved, results: [], a: [], b: [] });
  g.fx.push({ kind: 'duel-start', x: A.x, z: A.z, bouts: bouts.length });
  nextBout(g);
}

function nextBout(g) {
  const d = g.duel;
  d.bout++;
  if (d.bout >= d.bouts.length) return finish(g);
  const b = d.bouts[d.bout];
  d.a = b.a; d.b = b.b; d.team = !!b.team; d.phase = 'prep'; d.until = g.time + DUEL.prepS;
  const hs = heroes(g);
  hs.forEach((u, i) => seat(g, u, i, hs.length));
  const place = (ids, sx) => ids.forEach((id, i) => { const u = g.units.get(id); if (!u) return; revive(u); Object.assign(u, { x: A.x + sx, z: A.z + (i - (ids.length - 1) / 2) * 2 }); });
  place(d.a, -4); place(d.b, 4);
}

function hpPct(g, ids) { let s = 0; for (const id of ids) { const u = g.units.get(id); if (u && u.state !== 'dead') s += u.hp / u.maxHp; } return s / ids.length; }

function endBout(g, side) {
  const d = g.duel;
  const ids = side === 'a' ? d.a : side === 'b' ? d.b : [];
  const team = ids.length ? g.units.get(ids[0])?.team : null;
  for (const id of ids) {
    const u = g.units.get(id); if (!u) continue;
    u.gold += DUEL.reward.gold; g.giveXp(u, DUEL.reward.xp);
  }
  if (team) onDuelWin(g, team);
  d.results.push({ a: d.a, b: d.b, winner: team || 'draw' });
  g.fx.push({ kind: 'duel-win', team: team || 'draw', ids, x: A.x, z: A.z });
  d.phase = 'gap'; d.until = g.time + DUEL.gapS;
}

function finish(g) {
  const d = g.duel;
  for (const u of heroes(g)) {
    const s = d.saved[u.id]; if (!s) continue;
    revive(u);
    if (s.dead) { const b = g.bases[u.team]; u.x = b.x; u.z = b.z; } else { u.x = s.x; u.z = s.z; }
  }
  g.fx.push({ kind: 'duel-end', x: A.x, z: A.z });
  g.duel = { phase: 'off', next: g.time + DUEL.everyS, last: d.results };
}

// Called from Game.kill: a duelist "dies" -> stays at 1 HP and the bout ends. Returns true if handled.
export function duelKill(g, killer, victim) {
  const d = g.duel; if (!inDuel(g) || victim.creep) return false;
  victim.hp = 1; victim.state = 'idle';
  if (d.phase !== 'fight') return true;
  victim.duelOut = true;
  const side = d.a.includes(victim.id) ? 'a' : 'b';
  const ids = side === 'a' ? d.a : d.b;
  if (ids.every(id => g.units.get(id)?.duelOut)) { for (const id of [...d.a, ...d.b]) { const u = g.units.get(id); if (u) u.duelOut = false; } endBout(g, side === 'a' ? 'b' : 'a'); }
  return true;
}

// Per tick, after units step.
export function stepDuel(g) {
  const d = g.duel;
  if (!g.settings.duels || g.winner) return;
  if (d.phase === 'off') { if (g.time >= d.next) start(g); return; }
  const fighters = d.phase === 'fight' ? [...d.a, ...d.b] : [];
  const hs = heroes(g);
  hs.forEach((u, i) => {
    if (fighters.includes(u.id) && !u.duelOut) { // keep inside the arena
      const k = dist(u, A); if (k > A.r) { u.x = A.x + (u.x - A.x) * A.r / k; u.z = A.z + (u.z - A.z) * A.r / k; }
    } else if (d.phase === 'fight' || d.phase === 'gap') seat(g, u, i, hs.length);
    else if (!d.a.includes(u.id) && !d.b.includes(u.id)) seat(g, u, i, hs.length);
    else { u.moveTo = null; u.attackTarget = null; u.state = 'idle'; } // prep: duelists hold their mark
  });
  if (d.phase === 'prep' && g.time >= d.until) { d.phase = 'fight'; d.until = g.time + DUEL.maxS; g.fx.push({ kind: 'duel-fight', a: d.a, b: d.b, x: A.x, z: A.z }); }
  else if (d.phase === 'fight' && g.time >= d.until) {
    for (const id of [...d.a, ...d.b]) { const u = g.units.get(id); if (u) u.duelOut = false; }
    const pa = hpPct(g, d.a), pb = hpPct(g, d.b);
    endBout(g, pa === pb ? null : pa > pb ? 'a' : 'b');
  } else if (d.phase === 'gap' && g.time >= d.until) nextBout(g);
}

export function duelSnap(g) {
  const d = g.duel;
  if (!g.settings.duels) return undefined;
  if (d.phase === 'off') return { phase: 'off', next: Math.max(0, Math.ceil(d.next - g.time)) };
  return { phase: d.phase, a: d.a, b: d.b, team: !!d.team, bout: d.bout + 1, of: d.bouts.length,
    t: Math.max(0, Math.ceil((d.until ?? g.time) - g.time)), arena: A };
}
