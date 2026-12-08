// Single import point for @kachi/shared.
export * from '@kachi/shared/src/constants.js';
export { HEROES, HERO_IDS, ATTACK_TIMING, MAX_APS, getHero, statsAtLevel, abilityDmg, mitigate, AWAKEN_LEVEL, ANDROID, androidDuration, SUPER_LEVEL, rankAbility, cannotLearn, STATS_PICK, RANKS } from '@kachi/shared/src/heroes.js';
export { encode, decode, validateClientMsg, DEFAULT_SETTINGS, PICK_MODES } from '@kachi/shared/src/protocol.js';
export { levelForXp, xpForKill, ASSIST_RADIUS, PASSIVE_XP_PER_S, ULT_LEVELS } from '@kachi/shared/src/xp.js';
export { CREEPS, CAMPS, ZONES, LEVEL_UP_PCT, BOSS_MILESTONE, isBossDef, creepScale, EVOLVE_CHAIN, EVOLVE, LEGENDS, LEGEND_IDS } from '@kachi/shared/src/creeps.js';
export { ITEMS, MAX_ITEMS, MAX_CDR } from '@kachi/shared/src/items.js';
