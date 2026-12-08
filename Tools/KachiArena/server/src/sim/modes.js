// Match modes + fun toggles (see docs/MODES.md).
// kills: first team to settings.killTarget hero kills. score: 24-min match, points, board published every 5 min.
import { MATCH_TIME_LIMIT_S, MAX_LEVEL, DEFAULT_SETTINGS } from '../shared.js';
import { xpAt } from '@kachi/shared/src/xp.js';

export const SCORE_MATCH_S = 24 * 60;
export const SCORE_UPDATE_S = 5 * 60;
export const PTS = {
  hero: (victimLvl) => 100 + victimLvl,
  boss: (lvl) => 600 + 2 * lvl,
  topBoss: (lvl, stack) => 1500 + 2 * lvl + 300 * (stack || 0), // evolving top-arena boss = final boss bonus
  duel: 200,
};
export const RPG_CAP = 100;

export const withDefaults = (s) => ({ ...DEFAULT_SETTINGS, ...(s || {}) });

// Same curve as shared/xp.js, extended to any cap (rpg mode).
const XP = Array.from({ length: RPG_CAP + 1 }, (_, l) => xpAt(l));
export function levelFor(xp, cap) {
  let lvl = 1;
  while (lvl < cap && xp >= XP[lvl + 1]) lvl++;
  return lvl;
}
export const levelCap = (s) => (s.rpg ? RPG_CAP : MAX_LEVEL);

export function timeLimit(s) {
  if (s.mode === 'score') return SCORE_MATCH_S;
  return Math.max(MATCH_TIME_LIMIT_S, MATCH_TIME_LIMIT_S * s.killTarget / 30); // more kills, more time
}

// Mode state lives on the Game as g.mode.
export function initMode(g) {
  g.mode = { pts: { A: 0, B: 0 }, shown: { A: 0, B: 0 }, nextUpdate: SCORE_UPDATE_S };
}

// Hero kill already counted in g.score (kill count). Score mode adds points.
export function onHeroKill(g, killer, victim) {
  if (g.settings.mode === 'score') g.mode.pts[killer.team] += PTS.hero(victim.lvl);
  else if (g.score[killer.team] >= g.settings.killTarget) g.winner = killer.team;
}
export function onBossKill(g, killer, victim) {
  if (g.settings.mode !== 'score') return;
  const lvl = victim.lvl || killer.lvl || 1;
  g.mode.pts[killer.team] += victim.def.evolving ? PTS.topBoss(lvl, victim.stack) : PTS.boss(lvl);
}
// Duel win: +1 kill in kills mode, +PTS.duel in score mode.
export function onDuelWin(g, team) {
  if (g.settings.mode === 'score') g.mode.pts[team] += PTS.duel;
  else { g.score[team]++; if (g.score[team] >= g.settings.killTarget) g.winner = team; }
}

export function stepMode(g) {
  const m = g.mode;
  if (g.settings.mode === 'score' && g.time >= m.nextUpdate) {
    m.shown = { ...m.pts }; m.nextUpdate += SCORE_UPDATE_S;
    g.fx.push({ kind: 'score-update', A: m.shown.A, B: m.shown.B });
  }
  if (!g.winner && g.time >= timeLimit(g.settings)) {
    const s = g.settings.mode === 'score' ? (m.shown = { ...m.pts }) : g.score;
    g.winner = s.A === s.B ? 'draw' : s.A > s.B ? 'A' : 'B';
  }
}

export function modeSnap(g) {
  const s = g.settings, m = g.mode;
  return s.mode === 'score'
    ? { mode: 'score', shown: m.shown, nextUpdate: Math.max(0, Math.ceil(m.nextUpdate - g.time)), timeLeft: Math.max(0, Math.ceil(SCORE_MATCH_S - g.time)) }
    : { mode: 'kills', target: s.killTarget, timeLeft: Math.max(0, Math.ceil(timeLimit(s) - g.time)) };
}
