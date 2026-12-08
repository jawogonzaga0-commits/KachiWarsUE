// Perf bench: 10 bot heroes, measure Game.step()+snapshot() cost and snapshot size over 5 sim minutes.
import { Game } from './src/sim/game.js';
import { HERO_IDS, encode } from './src/shared.js';
const ps = Array.from({ length: 10 }, (_, i) => ({ id: 'bot' + i, heroId: HERO_IDS[i % HERO_IDS.length], team: i % 2 ? 'B' : 'A', bot: true }));
const g = new Game(ps, {});
const steps = [], snaps = [], sizes = [];
for (let i = 0; i < 20 * 300 && !g.winner; i++) {
  let t = performance.now(); g.step(); steps.push(performance.now() - t);
  t = performance.now(); const s = encode(g.snapshot()); snaps.push(performance.now() - t); sizes.push(s.length);
}
const q = (a, p) => [...a].sort((x, y) => x - y)[Math.floor(a.length * p)].toFixed(2);
const avg = a => (a.reduce((x, y) => x + y, 0) / a.length).toFixed(2);
console.log(JSON.stringify({ ticks: steps.length, units: g.units.size, stepAvgMs: +avg(steps), stepP99Ms: +q(steps, .99), stepMaxMs: +q(steps, .999),
  snapAvgMs: +avg(snaps), snapBytesAvg: Math.round(avg(sizes)), snapBytesMax: Math.max(...sizes), kbPerSecPerClient: Math.round(avg(sizes) * 20 / 1024) }));
