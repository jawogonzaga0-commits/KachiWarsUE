// Headless bot-vs-bot balance sim: node server/balance-sim.js [matches=200] [teamSize=3] [econ]
// econ: 24-min score-mode matches; prints per-minute net worth / XP / level and tier 2/3/4 item timings (docs/ECONOMY.md).
import { Game } from './src/sim/game.js';
import { HERO_IDS, TICK_RATE, ITEMS } from './src/shared.js';
import { netWorth } from './src/sim/economy.js';

const N = +(process.argv[2] || 200), SIZE = +(process.argv[3] || 3), ECON = process.argv[4] === 'econ';
const pick = () => HERO_IDS[Math.floor(Math.random() * HERO_IDS.length)];
const stat = Object.fromEntries(HERO_IDS.map(h => [h, { games: 0, wins: 0, kills: 0, deaths: 0 }]));
const MIN = 24, curve = Array.from({ length: MIN + 1 }, () => ({ n: 0, nw: 0, xp: 0, lvl: 0, earned: 0 }));
const tierAt = { 2: [], 3: [], 4: [] };
const tierOf = (id) => { const t = ITEMS[id]?.tier; return typeof t === 'number' ? t : t === 'L' ? 4 : 0; };
let len = 0, kills = 0, draws = 0, timeouts = 0;
const t0 = Date.now();
for (let m = 0; m < N; m++) {
  const players = [];
  for (const team of ['A', 'B']) for (let i = 0; i < SIZE; i++) players.push({ id: `${team}${i}`, heroId: pick(), team, bot: true });
  const g = new Game(players, ECON ? { mode: 'score' } : undefined);
  const heroes = [...g.units.values()].filter(u => !u.creep), seen = new Map(heroes.map(u => [u, {}]));
  const earned = new Map(heroes.map(u => [u, 600]));
  while (!g.winner) {
    g.step();
    if (ECON) {
      for (const f of g.fx) if (f.kind === 'gold' && f.amt > 0) { const u = g.units.get(f.id); if (earned.has(u)) earned.set(u, earned.get(u) + f.amt); }
      if (g.tick % TICK_RATE === 0) for (const u of heroes) { earned.set(u, earned.get(u) + 2); for (const id of u.items) { const t = tierOf(id); if (t >= 2 && !seen.get(u)[t]) { seen.get(u)[t] = 1; tierAt[t].push(g.time / 60); } } }
      if (g.tick % (60 * TICK_RATE) === 0) { const c = curve[Math.round(g.time / 60)]; if (c) for (const u of heroes) { c.n++; c.nw += netWorth(u); c.xp += u.xp; c.lvl += u.lvl; c.earned += earned.get(u); } }
    }
    g.fx.length = 0;
  }
  len += g.time; if (g.winner === 'draw') draws++;
  if (g.score.A < 30 && g.score.B < 30) timeouts++;
  kills += g.score.A + g.score.B;
  for (const u of heroes) {
    const s = stat[u.heroId]; s.games++; s.kills += u.kills; s.deaths += u.deaths;
    if (u.team === g.winner) s.wins++;
  }
}
console.log(`${N} matches ${SIZE}v${SIZE}${ECON ? ' (score mode, 24 min)' : ''} in ${((Date.now() - t0) / 1000).toFixed(1)}s (tick ${TICK_RATE}/s)`);
console.log(`avg length ${(len / N / 60).toFixed(1)} min, avg total kills ${(kills / N).toFixed(1)}, draws ${draws}, time-limit endings ${timeouts}`);
for (const [h, s] of Object.entries(stat)) {
  console.log(`${h.padEnd(16)} win ${(100 * s.wins / (s.games || 1)).toFixed(1)}%  K/D per game ${(s.kills / (s.games || 1)).toFixed(2)}/${(s.deaths / (s.games || 1)).toFixed(2)}  (${s.games} hero-games)`);
}
if (ECON) {
  console.log('\n| min | gold earned (avg) | GPM | net worth | XP | XPM | level |\n|---|---|---|---|---|---|---|');
  for (let i = 1; i <= MIN; i++) { const c = curve[i]; if (!c.n) continue; const e = c.earned / c.n, x = c.xp / c.n;
    console.log(`| ${i} | ${Math.round(e)} | ${Math.round(e / i)} | ${Math.round(c.nw / c.n)} | ${Math.round(x)} | ${Math.round(x / i)} | ${(c.lvl / c.n).toFixed(1)} ${'#'.repeat(Math.round(c.lvl / c.n))} |`); }
  const med = (a) => { const s = [...a].sort((p, q) => p - q); return s.length ? s[Math.floor(s.length / 2)].toFixed(1) : '-'; };
  console.log('\n| first item of tier | heroes reaching it | median minute |\n|---|---|---|');
  for (const t of [2, 3, 4]) console.log(`| ${t} | ${(100 * tierAt[t].length / (N * SIZE * 2)).toFixed(0)}% | ${med(tierAt[t])} |`);
}
