// Regression (owner 5 Dec "my character runs back and forth"): allied bots near base must not flip-flop between two
// destinations (lead=idle human <-> prey, home <-> far NPC, NPC <-> farm after a refused buy). Counts direction
// reversals while moving with no enemy hero within 14 m, inside 14 m of the bot's own base, over 8 game minutes.
import assert from 'node:assert';
import { Game } from './src/sim/game.js';
import { HERO_IDS } from '@kachi/shared/src/heroes.js';
import { BASES } from '@kachi/shared/src/constants.js';
const ps = [{ id: 'p', name: 'p', heroId: HERO_IDS[0], team: 'A' }]; // idle human at base
for (let i = 0; i < 9; i++) ps.push({ id: 'b' + i, name: 'b', heroId: HERO_IDS[i % HERO_IDS.length], team: i < 4 ? 'A' : 'B', bot: true });
const g = new Game(ps, { mode: 'kills', killTarget: 999 });
const bots = [...g.units.values()].filter((u) => u.bot), S = new Map(bots.map((b) => [b.id, { prev: null, ld: null, rev: 0 }]));
for (let i = 0; i < 20 * 480; i++) {
  g.step();
  for (const b of bots) {
    const s = S.get(b.id), home = BASES[b.team], near = Math.hypot(b.x - home.x, b.z - home.z) < 14;
    if (s.prev && near) {
      const dx = b.x - s.prev[0], dz = b.z - s.prev[1];
      if (Math.hypot(dx, dz) > 0.02) {
        const d = Math.atan2(dx, dz), calm = b.state === 'move' && ![...g.units.values()].some((e) => !e.creep && e.team !== b.team && e.state !== 'dead' && Math.hypot(e.x - b.x, e.z - b.z) < 14);
        if (calm && s.ld != null && Math.abs(Math.atan2(Math.sin(d - s.ld), Math.cos(d - s.ld))) > 2.5) s.rev++;
        s.ld = d;
      }
    } else if (!near) s.ld = null;
    s.prev = [b.x, b.z];
  }
}
const worst = Math.max(...[...S.values()].map((s) => s.rev));
console.log('bot base reversals', Object.fromEntries([...S].map(([k, s]) => [k, s.rev])));
assert.ok(worst < 120, `a bot flip-flops near base (${worst} reversals in 8 min)`);
console.log('bot jitter OK');
