// Economy & XP (docs/ECONOMY.md): hero bounties, assists, first blood, streaks + shutdown, multi-kills,
// comeback bonus, death gold loss, buyback, catch-up XP, net worth. game.js calls these hooks.
import { ITEMS, fullCost } from '@kachi/shared/src/items.js';
import { xpForKill, ASSIST_RADIUS, BASES } from '../shared.js';

export const ECON = {
  startGold: 600, goldPerS: 2,
  heroBase: 200, heroPerLvl: 16,                 // Dota 1: 200 + 9 x level (ours scaled for 12-20 min matches)
  streakStep: 60, streakCap: 480,               // Dota 1: +60 per kill above 2 in the victim's streak, cap 480 (10 streak)
  assistShare: 0.5,                             // allies within ASSIST_RADIUS split 50% of the base bounty
  firstBlood: 150,
  multi: { window: 12, bonus: [0, 0, 50, 100, 150, 200] }, // double/triple/ultra/rampage
  comebackPct: 0.05, comebackCap: 500,          // 5% of the net-worth gap, split among killer + assisters
  deathLossPerLvl: 15,                          // Dota 1: 30 x level unreliable gold
  buyback: { base: 100, lvlSq: 1.5, perMin: 15, cd: 240 }, // Dota 1: 100 + lvl^2 x 1.5 + minutes x 15, 7 min cd (ours 4)
  catchupXpPerLvl: 0.1, catchupXpCap: 1.5, passiveCatchup: 0.25, passiveCatchupCap: 2,
};
export const STREAK_NAMES = { 3: 'KILLING SPREE', 4: 'DOMINATING', 5: 'MEGA KILL', 6: 'UNSTOPPABLE', 7: 'WICKED SICK', 8: 'MONSTER KILL', 9: 'GODLIKE', 10: 'BEYOND GODLIKE' };
export const MULTI_NAMES = { 2: 'DOUBLE KILL', 3: 'TRIPLE KILL', 4: 'ULTRA KILL', 5: 'RAMPAGE' };

export const streakBounty = (s) => (s >= 3 ? Math.min(ECON.streakCap, ECON.streakStep * (s - 2)) : 0);
export const heroBounty = (victim, streak = victim.streak || 0) => ECON.heroBase + ECON.heroPerLvl * victim.lvl + streakBounty(streak);
export const buybackCost = (u, time) => Math.round(ECON.buyback.base + u.lvl * u.lvl * ECON.buyback.lvlSq + (time / 60) * ECON.buyback.perMin);
export const netWorth = (u) => Math.floor(u.gold + [...u.items, ...(u.stash || [])].reduce((s, id) => s + (ITEMS[id]?.parts ? fullCost(id) : ITEMS[id]?.cost || 0) * (ITEMS[id]?.consumable ? 0.5 : 1), 0));
const teamNW = (g, team) => [...g.units.values()].filter((u) => !u.creep && u.team === team).reduce((s, u) => s + netWorth(u), 0);

export function giveGold(g, u, amt, why) {
  if (!amt) return;
  amt = Math.round(amt); u.gold += amt;
  g.fx.push({ kind: 'gold', id: u.id, owner: u.owner, amt, why, x: u.x, z: u.z });
}

// Hero killed by a hero. near = assisting allied heroes (excludes killer).
export function heroKillEconomy(g, killer, victim, near) {
  const T = g.time, vStreak = victim.deathStreak || 0;
  const base = heroBounty(victim, vStreak);
  // comeback: the poorer team earns extra
  const gap = teamNW(g, victim.team) - teamNW(g, killer.team);
  const comeback = gap > 0 ? Math.min(ECON.comebackCap, gap * ECON.comebackPct) : 0;
  giveGold(g, killer, base, 'kill');
  const pool = base * ECON.assistShare;
  for (const a of near) giveGold(g, a, pool / near.length, 'assist');
  if (comeback) for (const a of [killer, ...near]) giveGold(g, a, comeback / (1 + near.length), 'comeback');
  // XP: base by victim level, catch-up for lower-level receivers, comeback bonus, shared in radius
  const xp = xpForKill(victim.lvl) * (1 + Math.min(0.5, gap > 0 ? gap / 20000 : 0)) / (1 + near.length);
  for (const a of [killer, ...near]) g.giveXp(a, xp * Math.min(ECON.catchupXpCap, 1 + ECON.catchupXpPerLvl * Math.max(0, victim.lvl - a.lvl)));
  // first blood
  if (!g.firstBlood) { g.firstBlood = true; giveGold(g, killer, ECON.firstBlood, 'first blood'); g.fx.push({ kind: 'announce', text: 'FIRST BLOOD', team: killer.team, id: killer.id, by: killer.heroId, victim: victim.heroId }); }
  // shutdown
  if (vStreak >= 3) g.fx.push({ kind: 'announce', text: 'SHUT DOWN', sub: `ended a ${vStreak}-kill streak (+${streakBounty(vStreak)})`, team: killer.team, id: killer.id, by: killer.heroId, victim: victim.heroId });
  // streak
  killer.streak = (killer.streak || 0) + 1;
  if (killer.streak >= 3) g.fx.push({ kind: 'announce', text: STREAK_NAMES[Math.min(10, killer.streak)], sub: killer.streak > 10 ? `${killer.streak} kills` : '', team: killer.team, id: killer.id, by: killer.heroId, streak: killer.streak });
  // multi-kill
  const m = killer.multi && T - killer.multi.t <= ECON.multi.window ? killer.multi.n + 1 : 1;
  killer.multi = { n: m, t: T };
  if (m >= 2) { giveGold(g, killer, ECON.multi.bonus[Math.min(5, m)], 'multi'); g.fx.push({ kind: 'announce', text: MULTI_NAMES[Math.min(5, m)], team: killer.team, id: killer.id, by: killer.heroId, multi: m }); }
}

// Any hero death (also to creeps): lose gold, streak resets.
export function deathPenalty(g, victim) {
  if (victim.creep) return;
  const loss = Math.min(Math.floor(victim.gold), ECON.deathLossPerLvl * victim.lvl);
  victim.gold -= loss; victim.deathStreak = victim.streak || 0; victim.streak = 0; victim.lastLoss = loss;
  if (loss) g.fx.push({ kind: 'gold', id: victim.id, owner: victim.owner, amt: -loss, why: 'death', x: victim.x, z: victim.z });
}

export function buyback(g, u) {
  if (u.state !== 'dead' || u.creep) return 'you are alive';
  if ((u.bbReadyAt || 0) > g.time) return `buyback on cooldown (${Math.ceil(u.bbReadyAt - g.time)}s)`;
  const cost = buybackCost(u, g.time);
  if (u.gold < cost) return 'not enough gold';
  u.gold -= cost; u.bbReadyAt = g.time + ECON.buyback.cd; u.respawn = 0;
  g.fx.push({ kind: 'announce', text: 'BUYBACK', team: u.team, id: u.id, by: u.heroId, quiet: 1 });
  return null;
}

// Passive XP catch-up: heroes below the enemy team's average level get more trickle XP.
export function passiveXpMul(g, u) {
  if (g.tick % 20 === 0 || u._xpMul == null) {
    const foes = [...g.units.values()].filter((o) => !o.creep && o.team !== u.team);
    const avg = foes.length ? foes.reduce((s, o) => s + o.lvl, 0) / foes.length : u.lvl;
    u._xpMul = Math.min(ECON.passiveCatchupCap, 1 + ECON.passiveCatchup * Math.max(0, avg - u.lvl));
  }
  return u._xpMul;
}

export const econSnap = (g, u) => ({ nw: netWorth(u), ...(u.streak >= 3 ? { streak: u.streak } : {}), ...(u.state === 'dead' ? { bb: buybackCost(u, g.time), ...(u.bbReadyAt > g.time ? { bbCd: Math.ceil(u.bbReadyAt - g.time) } : {}), rs: Math.max(0, Math.ceil(u.respawn)) } : {}) });
export { ASSIST_RADIUS, BASES };
