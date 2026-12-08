// Neutral creeps: PC threats, placed in tiered ZONES (see docs/CREEPS.md).
// Stats are base values; the server scales hp/dmg with match time (CREEP_SCALING).
// ability: { kind: 'stun'|'slow'|'aoe'|'heal', cd, ... } used while in combat.
// aura (camp leaders only): bonus for living camp-mates while the leader lives.
const C = (id, name, size, s) => ({ id, name, size, attackCd: 1.0, armor: 0, radius: 0.8, ...s });
export const CREEPS = {
  // Tier 1 - safe camps by each base
  'glitch-bug':        C('glitch-bug', 'Glitch Bug', 'small', { hp: 160, dmg: 8, attackRange: 1.5, speed: 6, radius: 0.5, xp: 25, gold: 15, respawnS: 40 }),
  'popup-swarm':       C('popup-swarm', 'Popup Swarm', 'small', { hp: 260, dmg: 12, attackRange: 1.6, speed: 6, radius: 0.6, xp: 40, gold: 25, respawnS: 40, mesh: 'glitch-bug' }),
  // Tier 2 - Core Spring ring. Owner 5 Dec denser camps (4 per pack, ~78 creeps): tier 2/3 pack xp/gold x0.85 keeps docs/ECONOMY.md's curve
  'malware-mite':      C('malware-mite', 'Malware Mite', 'medium', { hp: 360, dmg: 15, attackCd: 1.2, attackRange: 1.8, speed: 5.5, armor: 1, xp: 47, gold: 30, respawnS: 60 }),
  'trojan-knight':     C('trojan-knight', 'Trojan Knight', 'medium', { hp: 700, dmg: 26, attackCd: 1.2, attackRange: 2, speed: 5.5, armor: 3, radius: 0.9, xp: 94, gold: 60, respawnS: 60, mesh: 'malware-mite',
                         ability: { kind: 'stun', cd: 8, dur: 0.8, dmg: 30 } }),
  // Tier 3 - dangerous corners/edges
  'overheat-golem':    C('overheat-golem', 'Overheat Golem', 'big', { hp: 950, dmg: 40, attackCd: 1.5, attackRange: 2.2, speed: 4.5, armor: 3, radius: 1.3, xp: 119, gold: 77, respawnS: 90 }),
  'kernel-panic-elemental': C('kernel-panic-elemental', 'Kernel Panic Elemental', 'medium', { hp: 750, dmg: 36, attackCd: 1.4, attackRange: 7, speed: 5, armor: 1, radius: 0.9, xp: 111, gold: 72, respawnS: 90, mesh: 'malware-mite',
                         ability: { kind: 'slow', cd: 6, dur: 2.5, pct: 0.35 } }),
  'ransomware-brute':  C('ransomware-brute', 'Ransomware Brute', 'big', { hp: 1600, dmg: 58, attackCd: 1.5, attackRange: 2.4, speed: 4.5, armor: 5, radius: 1.4, xp: 221, gold: 153, respawnS: 120, elite: true, mesh: 'overheat-golem',
                         ability: { kind: 'aoe', cd: 7, r: 3.5, dmg: 90 }, aura: { dmg: 0.2, armor: 2 } }),
  'firewall-sentinel': C('firewall-sentinel', 'Firewall Sentinel', 'big', { hp: 1450, dmg: 48, attackCd: 1.4, attackRange: 2.4, speed: 4.5, armor: 8, radius: 1.3, xp: 213, gold: 145, respawnS: 120, elite: true, mesh: 'overheat-golem',
                         ability: { kind: 'heal', cd: 5, pct: 0.08 }, aura: { dmg: 0.15, armor: 3 } }),
  // Tier 4 - lane mini-bosses and the centre boss
  'bios-wraith':       C('bios-wraith', 'BIOS Wraith', 'boss', { hp: 3200, dmg: 85, attackCd: 1.5, attackRange: 2.8, speed: 4.5, armor: 6, radius: 1.8, xp: 420, gold: 700, respawnS: 180, miniBoss: true, mesh: 'overheat-golem',
                         ability: { kind: 'aoe', cd: 9, r: 4, dmg: 110, stun: 0.8 }, aura: { dmg: 0.1, armor: 1 } }),
  'blue-screen-titan': C('blue-screen-titan', 'Blue Screen Titan', 'boss', { hp: 7000, dmg: 125, attackCd: 1.8, attackRange: 3, speed: 4, armor: 8, radius: 2.2, xp: 800, gold: 800, respawnS: 300, boss: true,
                         ability: { kind: 'aoe', cd: 10, r: 4.5, dmg: 160, stun: 1 },
                         teamReward: { gold: 150, buffDmg: 0.15, buffS: 90 } }),
  // Area bosses (one per zone; solo, longer respawn; reward = small buff to killer + nearby allies)
  'adware-overlord':   C('adware-overlord', 'Adware Overlord', 'big', { hp: 700, dmg: 24, attackCd: 1.2, attackRange: 2.2, speed: 5, armor: 2, radius: 1.1, xp: 120, gold: 250, respawnS: 120, areaBoss: true, mesh: 'malware-mite',
                         ability: { kind: 'slow', cd: 7, dur: 2, pct: 0.3 }, reward: { buffDmg: 0.08, buffS: 45 } }),
  'spyware-stalker':   C('spyware-stalker', 'Spyware Stalker', 'big', { hp: 1400, dmg: 38, attackCd: 1.2, attackRange: 2.4, speed: 5.5, armor: 3, radius: 1.2, xp: 240, gold: 400, respawnS: 150, areaBoss: true, mesh: 'overheat-golem',
                         ability: { kind: 'stun', cd: 8, dur: 1, dmg: 50 }, reward: { buffDmg: 0.1, buffS: 60 } }),
  'rootkit-behemoth':  C('rootkit-behemoth', 'Rootkit Behemoth', 'boss', { hp: 3200, dmg: 85, attackCd: 1.5, attackRange: 2.8, speed: 4.5, armor: 7, radius: 1.8, xp: 420, gold: 600, respawnS: 180, areaBoss: true, mesh: 'overheat-golem',
                         ability: { kind: 'aoe', cd: 8, r: 4, dmg: 120 }, reward: { buffDmg: 0.12, buffS: 60 } }),
  // Top arena evolution chain (base stats; server multiplies by 1.25^stack)
  ...Object.fromEntries([
    ['overclock-dragon', 'Overclock Dragon', { kind: 'aoe', cd: 8, r: 4, dmg: 120 }, 7, 'blue-screen-titan'],
    ['firewall-colossus', 'Firewall Colossus', { kind: 'heal', cd: 6, pct: 0.06 }, 12, 'overheat-golem'],
    ['ransomware-hydra', 'Ransomware Hydra', { kind: 'aoe', cd: 7, r: 3.5, dmg: 90, slowPct: 0.3, slowS: 2 }, 8, 'overheat-golem'],
    ['kernel-panic-avatar', 'Kernel Panic Avatar', { kind: 'aoe', cd: 10, r: 4.5, dmg: 140, stun: 1.2 }, 8, 'blue-screen-titan'],
    ['botnet-queen', 'Botnet Queen', { kind: 'slow', cd: 4, dur: 2, pct: 0.4 }, 7, 'malware-mite'],
    ['zero-day-phantom', 'Zero-Day Phantom', { kind: 'stun', cd: 6, dur: 1.2, dmg: 160 }, 6, 'malware-mite'],
    ['memory-leak-leviathan', 'Memory Leak Leviathan', { kind: 'aoe', cd: 6, r: 5, dmg: 80, slowPct: 0.4, slowS: 3 }, 9, 'blue-screen-titan'],
  ].map(([id, name, ability, armor, mesh]) => [id, C(id, name, 'boss', { hp: 4200, dmg: 95, attackCd: 1.6, attackRange: 3, speed: 4.5, armor, radius: 2, xp: 500, gold: 600, respawnS: 120, evolving: true, mesh, ability, reward: { buffDmg: 0.12, buffS: 60 } })])),
  // Legends of IT (spec 3f10): original parody bosses, one at a time at a legend spot after 12:00 (server/src/sim/legends.js).
  // legend.kind picks the mechanic; seq3 = 3-move attack sequence (3rd hit heavier + splash); ranged ones fire visible projectiles.
  ...Object.fromEntries([
    ['legend-leather-jacket-gpu-king', 'Leather Jacket GPU King', { hp: 7500, dmg: 105, armor: 6, attackRange: 6, color: '#76d13a', legend: { kind: 'gpu', armorPerHit: 1.2, maxStacks: 10, decayS: 1.5, droneCd: 14, drones: 2, maxDrones: 4 } }],
    ['legend-turtleneck-visionary', 'Turtleneck Visionary', { hp: 6000, dmg: 115, armor: 6, attackRange: 3, color: '#e8e8e8', ability: { kind: 'slow', cd: 7, dur: 2, pct: 0.3 }, legend: { kind: 'turtleneck', fakeS: 3, reviveHpPct: 0.6, form2Dmg: 1.35, form2Speed: 1.2, distortCd: 9, distortR: 5, distortDmg: 140, distortSilence: 1.5 } }],
    ['legend-steam-overlord', 'Steam Overlord', { hp: 8000, dmg: 110, armor: 7, attackRange: 3, color: '#3fa0ff', legend: { kind: 'steam', soonCd: 11, saleCd: 16, saleS: 4, saleR: 7, saleGoldPerS: 20 } }],
    ['legend-window-emperor', 'Window Emperor', { hp: 6500, dmg: 95, armor: 6, attackRange: 7, color: '#2f7bff', legend: { kind: 'window', popupCd: 12, popups: 3, maxPopups: 6, updateCd: 15, updateS: 2, updateR: 8, updateStun: 1.6, interruptPct: 0.06 } }],
    ['legend-rocket-baron', 'Rocket Baron', { hp: 6500, dmg: 110, armor: 5, attackRange: 3, color: '#e0283c', legend: { kind: 'rocket', hover: 2.2, diveCd: 7, diveWarnS: 0.9, diveR: 3, diveRange: 10, diveMul: 1.3, bubbleS: 8 } }],
    ['legend-penguin-sage', 'Penguin Sage', { hp: 7000, dmg: 100, armor: 7, attackRange: 6, color: '#5fe0ff', legend: { kind: 'penguin', forkAt: 0.5, forks: 2, forkHpPct: 0.25, forkDmgPct: 0.5, featureCd: 10, featureS: 3, reflectPct: 0.35 } }],
  ].map(([id, name, s]) => [id, C(id, name, 'boss', { attackCd: 1.6, speed: 4.5, radius: 2, xp: 600, gold: 500, respawnS: 1e6, legendary: true, seq3: true, mesh: 'blue-screen-titan', ...s })])),
  // legend summons (no respawn; removed with their legend)
  'legend-founders-drone': C('legend-founders-drone', 'Founders Edition Drone', 'small', { hp: 450, dmg: 28, attackRange: 6, speed: 6, radius: 0.6, xp: 40, gold: 30, respawnS: 1e6, summon: true, mesh: 'kernel-panic-elemental' }),
  'legend-popup': C('legend-popup', 'Pop-up Window', 'small', { hp: 380, dmg: 24, attackRange: 1.6, speed: 6, radius: 0.6, xp: 35, gold: 25, respawnS: 1e6, summon: true, mesh: 'popup-swarm' }),
  'legend-penguin-fork': C('legend-penguin-fork', 'Penguin Sage (forked copy)', 'big', { hp: 8500, dmg: 100, attackCd: 1.6, attackRange: 6, speed: 4.8, armor: 4, radius: 1.4, xp: 150, gold: 120, respawnS: 1e6, summon: true, seq3: true, mesh: 'blue-screen-titan' }),
};
// Top arena: each slot walks the chain; on every kill: stack+1 (+25% hp/dmg, +1.5 armor, +25% xp/gold), next kind.
export const EVOLVE_CHAIN = ['overclock-dragon', 'firewall-colossus', 'ransomware-hydra', 'kernel-panic-avatar', 'botnet-queen', 'zero-day-phantom', 'memory-leak-leviathan'];
export const EVOLVE = { hpDmgPct: 0.25, armor: 1.5, rewardPct: 0.25, respawnMinS: 90, respawnMaxS: 150 };
export const CREEP_IDS = Object.keys(CREEPS);

// Time scaling: +8% hp/dmg every 4 min, capped at +40% (5 steps).
export const CREEP_SCALING = { stepS: 240, pct: 0.08, maxSteps: 5 };
export const creepScale = (timeS) => 1 + CREEP_SCALING.pct * Math.min(CREEP_SCALING.maxSteps, Math.floor(timeS / CREEP_SCALING.stepS));

// Zones (FoC-like layout, docs/CREEPS.md): read the map with base A at 9 o'clock and base B at 3 o'clock (the A-B diagonal is
// horizontal); the NW corner is 12 and the SE corner is 6. Each team owns one high-EXP zone (11 / 5) and one high-gold zone
// (7 / 1) on its side, point-mirrored; the centre Core Spring levels up; the two neutral corners hold the final boss vault (12)
// and the evolving boss arena (6), both equally far from both bases.
// tier sets danger; xpMul/goldMul set the reward profile; levelUps (centre only): +LEVEL_UP_PCT hp/dmg/xp/gold at these times.
export const ZONES = {
  'safe-a':  { tier: 1, name: 'Home Safe Zone A', xpMul: 1, goldMul: 1, minLvl: 1 },
  'safe-b':  { tier: 1, name: 'Home Safe Zone B', xpMul: 1, goldMul: 1, minLvl: 1 },
  'centre':  { tier: 2, name: 'Core Spring (centre, levels up 3x)', xpMul: 0.8, goldMul: 1, minLvl: 3, levelUps: [300, 600, 900] },
  'exp-w':   { tier: 3, name: 'Debug Wastes (11 o\'clock, A side: high EXP, low gold)', xpMul: 1.5, goldMul: 0.6, minLvl: 6 },
  'exp-e':   { tier: 3, name: 'Debug Wastes (5 o\'clock, B side: high EXP, low gold)', xpMul: 1.5, goldMul: 0.6, minLvl: 6 },
  'gold-s':  { tier: 3, name: 'Server Vault (7 o\'clock, A side: high gold)', xpMul: 0.8, goldMul: 1.6, minLvl: 6 },
  'gold-n':  { tier: 3, name: 'Server Vault (1 o\'clock, B side: high gold)', xpMul: 0.8, goldMul: 1.6, minLvl: 6 },
  'vault':   { tier: 4, name: 'Kernel Vault (12 o\'clock: final boss)', xpMul: 1, goldMul: 1.3, minLvl: 9 },
  'arena':   { tier: 5, name: 'Boss Arena (6 o\'clock: evolving bosses)', xpMul: 1, goldMul: 1.3, minLvl: 10 },
  'legend':  { tier: 5, name: 'Legend Spot', xpMul: 1, goldMul: 1, minLvl: 10 },
};
// Legends of IT rotation: first at 12:00, next ~4 min after the last one fell (or left); one at a time.
// Spots sit on the anti-diagonal x+z=120 (same distance from both bases) and are point-mirrors of each other.
export const LEGEND_IDS = Object.keys(CREEPS).filter((k) => CREEPS[k].legendary);
export const LEGENDS = { firstS: 720, everyS: 240, stayS: 300, cleanupS: 6,
  spots: [{ id: 'legend-n', x: 40, z: 80 }, { id: 'legend-s', x: 80, z: 40 }],
  teamReward: { gold: 250, xp: 400 } };
export const LEVEL_UP_PCT = 0.2;
export const TIER_MIN_LVL = { 1: 1, 2: 3, 3: 6, 4: 9, 5: 10 };
// Team milestone: after this many boss kills, every hero on the team gets the title + teleport.
export const BOSS_MILESTONE = { kills: 8, title: 'Root Admin', teleportCdS: 60 };
export const isBossDef = (d) => !!(d.boss || d.miniBoss || d.areaBoss || d.evolving || d.legendary);

// Camps: point-symmetric around (60,60) via (x,z) -> (120-x,120-z), except camps on the anti-diagonal (x+z=120: centre
// boss, final vault, boss arena), which are equally far from both bases. First spawn = leader. ~78 creeps total.
const camp = (id, zone, tier, x, z, leash, spawns, extra) => ({ id, zone, tier, x, z, leash, spawns, ...extra });
const T1 = ['popup-swarm', 'glitch-bug', 'glitch-bug', 'glitch-bug'];
const T2 = ['trojan-knight', 'malware-mite', 'malware-mite', 'malware-mite'];
const T3X = ['kernel-panic-elemental', 'malware-mite', 'kernel-panic-elemental', 'malware-mite']; // EXP pack
const T3B = ['ransomware-brute', 'overheat-golem', 'kernel-panic-elemental', 'overheat-golem'];  // gold pack
const T3F = ['firewall-sentinel', 'overheat-golem', 'overheat-golem', 'kernel-panic-elemental'];
const mirror = (c) => ({ ...c, id: c.id.replace(/-a(\d?)$/, '-b$1'), zone: { 'safe-a': 'safe-b', 'exp-w': 'exp-e', 'gold-s': 'gold-n' }[c.zone] || c.zone, x: 120 - c.x, z: 120 - c.z });
const SIDE_A = [
  // home safe zone (beside base A)
  camp('t1-a1', 'safe-a', 1, 30, 14, 9, T1), camp('t1-a2', 'safe-a', 1, 14, 30, 9, T1),
  camp('ab-safe-a', 'safe-a', 1, 26, 26, 9, ['adware-overlord']),
  // Core Spring: four camps ring the centre plaza (two per side); the plaza itself is the duel arena
  camp('t2-a1', 'centre', 2, 60, 45, 10, T2), camp('t2-a2', 'centre', 2, 45, 60, 10, T2),
  // Debug Wastes, 11 o'clock: high EXP / low gold
  camp('t3f-a', 'exp-w', 3, 6, 62, 11, T3F), camp('t3x-a', 'exp-w', 3, 16, 76, 11, T3X),
  camp('ab-edge-a1', 'exp-w', 3, 4, 44, 11, ['rootkit-behemoth']), camp('ab-edge-a2', 'exp-w', 3, 6, 86, 11, ['rootkit-behemoth']),
  // Server Vault, 7 o'clock: high gold
  camp('t3b-a', 'gold-s', 3, 58, 8, 11, T3B), camp('mini-a', 'gold-s', 4, 74, 16, 12, ['bios-wraith', 'malware-mite', 'malware-mite']),
  camp('ab-gold-a', 'gold-s', 3, 44, 20, 10, ['spyware-stalker']),
];
export const CAMPS = [
  ...SIDE_A, ...SIDE_A.map(mirror),
  // Kernel Vault (12 o'clock, NW corner): the final boss at the deepest point, behind its guard pack
  camp('boss', 'vault', 4, 14, 106, 14, ['blue-screen-titan']), camp('vault-guard', 'vault', 3, 28, 92, 11, T3B),
  // Boss Arena (6 o'clock, SE corner): evolving bosses
  camp('top-1', 'arena', 5, 106, 14, 10, ['overclock-dragon'], { evolve: 0 }),
  camp('top-2', 'arena', 5, 92, 28, 10, ['kernel-panic-avatar'], { evolve: 3 }),
];