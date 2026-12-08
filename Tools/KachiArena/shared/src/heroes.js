// Hero + ability data. Times in seconds, distances in world units.
// WC3-style: abilities cost mana (mp) AND have cooldowns.
// kind: 'dash'|'skillshot'|'self'|'ally'|'blink'|'aoe'|'pull'|'stance'
// dmgType: 'physical' (armor) | 'magic' (magicResist, a 0..1 fraction) | 'true' (ignores both). Auto-attacks are physical.
// combo: bonus when this ability lands in the right order:
//   { after: slot, window } -> target was hit by caster's <slot> within window s
//   { afterSelf: slot, window } -> caster used <slot> within window s
//   { vsSlowed: true } -> target is slowed;  { needShield: true, overclock: s } -> caster is shielded, gains Overclock (+ability dmg)
// passive: always-on trait (see server/src/sim/game.js applyPassive*).
// awaken: slot D, unlocks at AWAKEN_LEVEL; temporary form with stat multipliers and skill overrides (dmgMult etc.).
// targetType (client aim guide + server validation): line | aoe-point | aoe-self | cone | unit-enemy | unit-ally | unit-any | self | ally-or-self
import { HEROES_NEW, SUPERS_NEW, ATTRS_NEW, CAST_TIMING_NEW, COMBOS_NEW, ATTACK_TIMING_NEW, applyTune } from './heroes-new.js';
export const TARGET_TYPES = ['line', 'aoe-point', 'aoe-self', 'cone', 'unit-enemy', 'unit-ally', 'unit-any', 'self', 'ally-or-self'];
export const ABILITY_KINDS = ['dash', 'skillshot', 'self', 'ally', 'blink', 'aoe', 'pull', 'stance', 'backstab', 'summon'];
export const DMG_TYPES = ['physical', 'magic', 'true'];
export const AWAKEN_LEVEL = 10;
// Android Kachi awakening (docs/STUDY-TRANSFORM-ULTIMATES.md, SPEC 3f4). Shared by every hero; per-hero twist in awaken.twist.
// duration = base + perRank * R rank; reveal = invulnerable transform; pulse = server-ticked Core Pulse (fx 'aw-pulse').
export const ANDROID = { duration: 20, perRank: 2, cd: 110, mp: 150, reveal: 0.8, scale: 1.3, hpMul: 1.2, armorMul: 1.2, ias: 0.25, tenacity: 0.4,
  knock: { radius: 3.5, dist: 1.5 },
  pulse: { every: 1, radius: 4, dmg: 30, perLvl: 4, intK: 0.3, slow: 0.15, slowDur: 1, rank2Mul: 1.35 },
  exhaust: { dur: 3, slow: 0.15 } };
export const androidDuration = (rankR = 0) => ANDROID.duration + ANDROID.perRank * Math.max(0, rankR);
export const MAX_MAGIC_RESIST = 0.6;
export const ABILITY_SLOTS = ['Q', 'W', 'E', 'R'];

export const HEROES = {
  'kachi-feudal': {
    id: 'kachi-feudal',
    name: 'Kachi Feudal',
    role: 'strength',
    desc: 'Swordswoman with a crimson ribbon. Dives in, counters, finishes.',
    color: '#d2283c',
    model: 'kachi-feudal.glb',
    chain: { n: 4, bonus: 0.6, knock: 1.5 }, // basic-attack chain: last hit +60% and flavour (knockback units / slow pct)
    stats: { hp: 770, mp: 260, mpRegen: 1.2, hpRegen: 3.2, speed: 7.5, attackRange: 2.2, attackDmg: 64, attackCd: 0.87, ias: 0, armor: 5, magicResist: 0.15 }, // balance 5 Dec (vfx pass): +70 hp, +1 armor, +4 dmg
    growth: { hp: 88, mp: 18, attackDmg: 4.4, ias: 0.025, armor: 0.55 },
    passive: { type: 'markAuto', name: 'Ribbon Mark', window: 3, bonus: 0.2,
      desc: 'Auto-attacks on an enemy hit by her skills in the last 3s deal +20% bonus true damage.' },
    abilities: {
      Q: { name: 'Dash Slash', kind: 'dash', targetType: 'line', mp: 50, dmgType: 'physical', cd: 7, range: 10, radius: 1.2, dmg: 108, dmgPerLvl: 14, speed: 40,
           combo: { after: 'E', window: 3, bonus: 0.5 },
           desc: 'Dash in a line, cutting every enemy passed. +50% on a target pulled by Crimson Ribbon.' },
      W: { name: 'Counter Stance', kind: 'stance', targetType: 'self', mp: 60, dmgType: 'physical', cd: 15, range: 0, radius: 2.5, dmg: 120, dmgPerLvl: 15,
           durations: { stance: 1.5 }, blockPct: 1.0,
           desc: 'Block all damage briefly; the first attacker in range takes a riposte.' },
      E: { name: 'Crimson Ribbon', kind: 'pull', targetType: 'line', mp: 70, dmgType: 'physical', cd: 13, range: 11, radius: 1.0, dmg: 60, dmgPerLvl: 8, speed: 30,
           durations: { stun: 0.5 }, pullTo: 2,
           desc: 'Throw a ribbon; the first enemy hit is pulled to Kachi.' },
      R: { name: 'Thousand Petal Cut', kind: 'aoe', targetType: 'aoe-self', mp: 150, dmgType: 'physical', cd: 70, range: 0, radius: 6, dmg: 62, dmgPerLvl: 8,
           durations: { channel: 2.0, tick: 0.25 }, untargetable: true,
           desc: 'Flurry of blades around Kachi, hitting all enemies each tick.' },
    },
    awaken: { name: 'Crimson Shogun', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.1 },
      twist: { weapon: 'plasma katana', cleave: { arc: 2.1, radius: 3.2, pct: 0.55 }, r3: { cleaveRadius: 4.2 } },
      skills: { Q: { dmgType: 'true', radius: 2, resetOnKill: true, desc: 'Dash Slash cuts as true damage in a wider line and resets on a hero kill.' } },
      desc: 'Android Kachi with a plasma katana: basics cleave in an arc, Dash Slash deals true damage and resets on kill.' },
  },
  'kachi-mage': {
    id: 'kachi-mage',
    name: 'Kachi Mage',
    role: 'intelligence',
    desc: 'Circuit-rune caster. Pokes from range, shields allies, storms zones.',
    color: '#3c78ff',
    model: 'kachi-mage.glb',
    chain: { n: 3, bonus: 0.6, slow: 0.25, projSpeed: 26 }, // basic-attack chain: last hit +60% and flavour (knockback units / slow pct)
    stats: { hp: 690, mp: 320, mpRegen: 2.6, hpRegen: 2.4, speed: 7.2, attackRange: 9, attackDmg: 43, attackCd: 1.2, ias: 0, armor: 4.5, magicResist: 0.3 },
    growth: { hp: 58, mp: 35, attackDmg: 3.7, ias: 0.01, armor: 0.35 }, // balance 5 Dec runes pass: hp 52->58, dmg 3.5->3.7, armor 0.3->0.35 // balance 5 Dec (items v3; vfx pass hp 68->62)
    passive: { type: 'nthCast', name: 'Circuit Charge', n: 4, bonus: 0.4,
      desc: 'Every 4th skill cast is charged for +40% damage.' },
    abilities: {
      Q: { name: 'Circuit Bolt', kind: 'skillshot', targetType: 'line', mp: 45, dmgType: 'magic', cd: 5.5, range: 16, radius: 1.0, dmg: 105, dmgPerLvl: 11, speed: 35,
           desc: 'Fire a bolt in a line; hits the first enemy.' },
      W: { name: 'Rune Shield', kind: 'ally', targetType: 'ally-or-self', mp: 70, cd: 14, range: 10, radius: 0, dmg: 0, shield: 150, shieldPerLvl: 20,
           durations: { shield: 4 },
           desc: 'Shield an ally (or self) that absorbs damage.' },
      E: { name: 'Crystal Blink', kind: 'blink', targetType: 'aoe-point', mp: 60, cd: 11, range: 9, radius: 0, dmg: 0,
           desc: 'Teleport to a target point.' },
      R: { name: 'Overclock Storm', kind: 'aoe', targetType: 'aoe-point', mp: 200, dmgType: 'magic', cd: 70, range: 14, radius: 7, dmg: 35, dmgPerLvl: 5.5,
           durations: { zone: 4.0, tick: 0.5, slow: 1.0 }, slowPct: 0.3,
           combo: { needShield: true, overclock: 5, bonus: 0.3 },
           desc: 'Storm zone that damages and slows. Cast while Rune-Shielded: Overclock (+30% skill damage for 5s).' },
    },
    awaken: { name: 'Archmage Overdrive', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.05 },
      twist: { weapon: 'holo-staff', chain: { n: 2, radius: 6, pct: 0.5 }, r3: { chainN: 3 } },
      skills: { Q: { dmgMult: 1.25, radius: 1.4, speed: 45, desc: 'Circuit Bolt is bigger, faster and hits harder.' },
                R: { impactMs: 0, castTime: 0, desc: 'Overclock Storm casts instantly (channel-free).' } },
      desc: 'Android Kachi with a holo-staff: basics chain to 2 more targets, bigger Circuit Bolt, instant Overclock Storm.' },
  },
  'kachi-engineer': {
    id: 'kachi-engineer',
    name: 'Kachi Engineer',
    role: 'intelligence',
    desc: 'Field technician. Drops cooling-fan turrets and power zones to hold ground.',
    color: '#20b8d0',
    model: 'kachi-engineer.glb',
    chain: { n: 3, bonus: 0.6, slow: 0.3, projSpeed: 24 }, // basic-attack chain: last hit +60% and flavour (knockback units / slow pct)
    stats: { hp: 680, mp: 360, mpRegen: 2, hpRegen: 2.4, speed: 7.0, attackRange: 8.5, attackDmg: 44, attackCd: 1.4, ias: 0, armor: 3, magicResist: 0.2 },
    growth: { hp: 68, mp: 28, attackDmg: 3.4, ias: 0.01, armor: 0.4 }, // balance 5 Dec runes pass: hp 60->68, dmg 3->3.4, armor 0.3->0.4
    passive: { type: 'shieldBoost', name: 'Surge Rating', bonus: 0.25,
      desc: 'Her shields are 25% stronger on allies below half HP.' },
    abilities: {
      Q: { name: 'Fan Turret', kind: 'aoe', targetType: 'aoe-point', mp: 60, dmgType: 'magic', cd: 11, range: 12, radius: 5, dmg: 16, dmgPerLvl: 3,
           durations: { zone: 4.0, tick: 0.5 }, combo: { vsSlowed: true, bonus: 0.25 },
           desc: 'Deploy a cooling-fan turret that zaps enemies each tick. +25% vs targets slowed by Thermal Paste.' },
      W: { name: 'Thermal Paste', kind: 'aoe', targetType: 'aoe-point', mp: 55, dmgType: 'magic', cd: 12, range: 10, radius: 3.5, dmg: 15, dmgPerLvl: 3,
           durations: { zone: 3.0, tick: 0.5, slow: 1.0 }, slowPct: 0.4,
           desc: 'Spread a sticky patch that slows and burns enemies standing in it.' },
      E: { name: 'Surge Protector', kind: 'ally', targetType: 'ally-or-self', mp: 70, cd: 15, range: 10, radius: 0, dmg: 0, shield: 130, shieldPerLvl: 18,
           durations: { shield: 4 },
           desc: 'Shield an ally (or self) with a surge barrier.' },
      R: { name: 'Server Rack Drop', kind: 'aoe', targetType: 'aoe-point', mp: 180, dmgType: 'magic', cd: 75, range: 14, radius: 7, dmg: 29, dmgPerLvl: 4.5,
           durations: { zone: 5.0, tick: 0.5, slow: 1.0 }, slowPct: 0.25,
           desc: 'Drop a humming server rack that pulses damage in a wide area.' },
    },
    awaken: { name: 'Data Centre Mode', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.1 },
      twist: { weapon: 'mech arms', rockets: { radius: 2.2, pct: 0.45 }, r3: { rocketRadius: 3.2 } },
      skills: { Q: { dmgMult: 1.15, radius: 6, twin: 5, desc: 'Fan Turret deploys twice (twin turrets side by side).' },
                W: { slowPct: 0.55, desc: 'Thermal Paste slows harder.' } },
      desc: 'Android Kachi with mech arms: basics are splash mini-rockets, Fan Turret deploys twice, stickier paste.' },
  },
  'kachi-ranger': {
    id: 'kachi-ranger',
    name: 'Kachi Ranger',
    role: 'agility',
    desc: 'Fibre-optic archer. Long-range shots and quick repositioning.',
    color: '#2a4a9c',
    model: 'kachi-ranger.glb',
    chain: { n: 4, bonus: 0.6, knock: 1, projSpeed: 34 }, // basic-attack chain: last hit +60% and flavour (knockback units / slow pct)
    stats: { hp: 680, mp: 300, mpRegen: 1.7, hpRegen: 2.2, speed: 7.3, attackRange: 11.5, attackDmg: 47, attackCd: 1.12, ias: 0, armor: 3.5, magicResist: 0.15 },
    growth: { hp: 68, mp: 22, attackDmg: 3.8, ias: 0.025, armor: 0.3 }, // balance 5 Dec runes pass: dmg 4->3.8
    passive: { type: 'nthAuto', name: 'Packet Burst', n: 4, bonus: 0.8,
      desc: 'Every 4th auto-attack deals +80% damage.' },
    abilities: {
      Q: { name: 'Fibre Arrow', kind: 'skillshot', targetType: 'line', mp: 40, dmgType: 'physical', cd: 5.5, range: 18, radius: 0.8, dmg: 125, dmgPerLvl: 13, speed: 42,
           combo: { afterSelf: 'E', window: 2, bonus: 0.4 },
           desc: 'Loose a light-speed arrow; hits the first enemy. +40% if fired within 2s of Packet Hop.' },
      W: { name: 'Ping Volley', kind: 'aoe', targetType: 'aoe-point', mp: 60, dmgType: 'physical', cd: 11, range: 15, radius: 3.5, dmg: 85, dmgPerLvl: 11,
           desc: 'Rain arrows on a target area.' },
      E: { name: 'Packet Hop', kind: 'dash', reverse: true, targetType: 'line', mp: 45, dmgType: 'physical', cd: 10, range: 7, radius: 1.0, dmg: 30, dmgPerLvl: 5, speed: 40,
           desc: 'Backflip away from the cursor, nicking enemies in the way (retreat).' },
      R: { name: 'Gigabit Lance', kind: 'skillshot', targetType: 'line', mp: 160, dmgType: 'physical', cd: 65, range: 30, radius: 1.4, dmg: 320, dmgPerLvl: 35, speed: 55,
           desc: 'Charge a map-crossing beam arrow that hits the first enemy for huge damage.' },
    },
    awaken: { name: 'Fibre Sniper', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.05 },
      twist: { weapon: 'rail-bow', range: 2, pierce: { len: 7, width: 1.1, pct: 0.6 }, r3: { piercePct: 0.85 } },
      skills: { Q: { dmgMult: 1.3, range: 22, desc: 'Fibre Arrow flies further and hits harder.' } },
      desc: 'Android Kachi with a rail-bow: +2 range, basics pierce in a line.' },
  },
  'kachi-brawler': {
    id: 'kachi-brawler',
    name: 'Kachi Brawler',
    role: 'strength',
    desc: 'Armoured case-modder with power-supply gauntlets. Grabs, blocks, holds the line.',
    color: '#b01e30',
    model: 'kachi-brawler.glb',
    chain: { n: 3, bonus: 0.6, knock: 2.5 }, // basic-attack chain: last hit +60% and flavour (knockback units / slow pct)
    stats: { hp: 770, mp: 280, mpRegen: 1.4, hpRegen: 3.8, speed: 7.0, attackRange: 2.0, attackDmg: 54, attackCd: 1.1, ias: 0, armor: 5, magicResist: 0.2 },
    growth: { hp: 72, mp: 15, attackDmg: 3.3, ias: 0.015, armor: 0.45 }, // balance 5 Dec (items v3)
    passive: { type: 'lowHpRegen', name: 'Backup PSU', below: 0.4, mult: 3,
      desc: 'Below 40% HP, HP regen is tripled.' },
    abilities: {
      Q: { name: 'Cable Hook', kind: 'pull', targetType: 'line', mp: 60, dmgType: 'physical', cd: 12, range: 10, radius: 1.1, dmg: 70, dmgPerLvl: 9, speed: 30,
           durations: { stun: 0.75 }, pullTo: 2,
           desc: 'Fling a braided power cable; the first enemy hit is yanked in and stunned.' },
      W: { name: 'Steel Panel Guard', kind: 'stance', targetType: 'self', mp: 50, dmgType: 'physical', cd: 14, range: 0, radius: 2.5, dmg: 100, dmgPerLvl: 12,
           durations: { stance: 2.0 }, blockPct: 0.7,
           desc: 'Raise a side panel: block most damage and punch back the first attacker.' },
      E: { name: 'PSU Slam', kind: 'aoe', targetType: 'aoe-self', mp: 55, dmgType: 'physical', cd: 9, range: 0, radius: 4, dmg: 86, dmgPerLvl: 11,
           combo: { after: 'Q', window: 3, bonus: 0.5, stun: 0.5 },
           desc: 'Smash the ground. On a Cable-Hooked target: +50% damage and a 0.5s stun.' },
      R: { name: 'Overvolt Rampage', kind: 'aoe', targetType: 'aoe-self', mp: 140, dmgType: 'magic', cd: 70, range: 0, radius: 5, dmg: 35, dmgPerLvl: 5,
           durations: { channel: 3.0, tick: 0.5, slow: 1.0 }, slowPct: 0.3,
           desc: 'Crackle with overvoltage, shocking and slowing nearby enemies.' },
    },
    awaken: { name: 'Overvolt Titan', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.2, armor: 1.1 },
      twist: { weapon: 'hydraulic gauntlets', slam: { every: 3, radius: 2.6, stun: 0.4, pct: 0.6 }, r3: { slamRadius: 3.6 } },
      skills: { E: { dmgMult: 1.3, radius: 5.5, desc: 'PSU Slam hits a wider ring.' } },
      desc: 'Android Kachi with hydraulic gauntlets: every 3rd hit is a ground slam (stun), wider PSU Slam.' },
  },
  'kachi-shadow': {
    id: 'kachi-shadow',
    name: 'Kachi Shadow',
    role: 'agility',
    desc: 'Stealth-black ninja of the dark mode. Blinks in, bursts, slips away.',
    color: '#14204a',
    model: 'kachi-shadow.glb',
    chain: { n: 4, bonus: 0.6, slow: 0.3 }, // basic-attack chain: last hit +60% and flavour (knockback units / slow pct)
    stats: { hp: 790, mp: 280, mpRegen: 1.3, hpRegen: 3.0, speed: 7.8, attackRange: 2.0, attackDmg: 71, attackCd: 0.8, ias: 0, armor: 5, magicResist: 0.2 },
    growth: { hp: 82, mp: 20, attackDmg: 6.5, ias: 0.03, armor: 0.45 }, // balance 5 Dec (items v3)
    passive: { type: 'blinkOpener', name: 'Backdoor', window: 2, bonus: 0.5,
      desc: 'The first hit within 2s after Dark Mode deals +50% bonus true damage.' },
    abilities: {
      Q: { name: 'Backstab Blink', kind: 'backstab', targetType: 'line', mp: 50, dmgType: 'physical', cd: 6, range: 9, radius: 1.1, dmg: 115, dmgPerLvl: 15, speed: 45,
           combo: { after: 'E', window: 3, bonus: 0.5 },
           radius: 2.2, desc: 'Blink behind the nearest enemy near the target point and strike everyone around. +50% on a target tagged by Glitch Shuriken.' },
      W: { name: 'Dark Mode', kind: 'blink', targetType: 'aoe-point', mp: 55, cd: 11, range: 9, radius: 0, dmg: 0,
           desc: 'Vanish and reappear at a target point.' },
      E: { name: 'Glitch Shuriken', kind: 'skillshot', targetType: 'line', mp: 40, dmgType: 'magic', cd: 6, range: 12, radius: 0.8, dmg: 85, dmgPerLvl: 10, speed: 40,
           desc: 'Throw a pixel shuriken that hits the first enemy.' },
      R: { name: 'Blackout', kind: 'aoe', targetType: 'aoe-point', mp: 150, dmgType: 'true', cd: 70, range: 8, radius: 4.5, dmg: 200, dmgPerLvl: 26,
           desc: 'Cut the lights at a nearby spot and strike every enemy in the dark (true damage).' },
    },
    awaken: { name: 'Null Pointer', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.05 },
      twist: { weapon: 'phase blades', fade: 1.5, backstab: { arc: 2.1, mult: 1.5 }, r3: { backstabMult: 1.8 } },
      skills: { W: { range: 12, desc: 'Dark Mode reaches further.' }, Q: { dmgMult: 1.25, desc: 'Latency Strike hits harder.' } },
      desc: 'Android Kachi with phase blades: invisible while not attacking, backstab crits, longer Dark Mode.' },
  },
};
Object.assign(HEROES, HEROES_NEW); applyTune(HEROES); // balance TUNE_NEW (before supers/attrs). 10 new heroes (shared/src/heroes-new.js, docs/HEROES-NEW.md)
// Kitsune: slot D is a FORM SWAP (server/src/sim/forms.js) instead of Android.
for (const h of Object.values(HEROES)) if (h.awaken?.kind === 'formswap') {
  const A = h.awaken, P = h.passive?.type === 'swapEmpower' ? h.passive : {};
  h.forms = { swapSlot: 'D', swapCd: A.swapCd ?? 5, firstHit: { bonus: P.bonus ?? 0.5, window: P.window ?? 3 }, slots: ['Q', 'W', 'E'],
    alt: { name: 'Kitsune Fox', model: h.foxModel, stats: A.stats, abilities: A.foxAbilities } };
}

// SECRET SUPER ULTIMATES (key F). Hidden until MAX_LEVEL (18). Long cd, high mana, counterable.
// kind: requiem | aoe(zone) | fortress | orbital | blackout (custom kinds handled in server/src/sim/abilities.js)
export const SUPER_LEVEL = 18; // = MAX_LEVEL
export const SUPERS = {
  'kachi-feudal': { name: 'Thousand Sakura Requiem', kind: 'requiem', targetType: 'self', dmgType: 'physical', mp: 250, cd: 170, range: 30, radius: 1, dmg: 240, dmgPerLvl: 0,
    markWindow: 6, desc: 'Petal-dash chain to every enemy hero she marked in the last 6s within 30 units, cutting each one. No marks, no chain.' },
  'kachi-mage': { name: 'Ctrl+Z Freeze', kind: 'timestop', targetType: 'aoe-point', dmgType: 'magic', mp: 300, cd: 170, range: 14, radius: 4.5, dmg: 220, dmgPerLvl: 0,
    durations: { freeze: 3 }, bankMult: 1.15, castTime: 450, impactMs: 450,
    desc: 'Stops time in a dome for 3s: enemies, their projectiles, cooldowns and regen freeze. Damage dealt to frozen enemies is banked and released (+15%) in one burst when time resumes, plus a 220 magic shatter.' },
  'kachi-engineer': { name: 'Data Center Deploy', kind: 'fortress', targetType: 'aoe-point', dmgType: 'magic', mp: 280, cd: 165, range: 12, radius: 5, dmg: 14, dmgPerLvl: 0,
    durations: { zone: 8, tick: 0.5 }, turrets: 4, spread: 5, desc: 'Builds a temporary fortress: 4 turret zones in a square that zap enemies for 8s.' },
  'kachi-ranger': { name: 'Orbital Uplink', kind: 'orbital', targetType: 'aoe-point', dmgType: 'magic', mp: 260, cd: 160, range: 200, radius: 5, dmg: 420, dmgPerLvl: 0,
    delay: 1.75, desc: 'Marks any spot on the map; 1.75s later a satellite beam hits everything there. Visible warning, dodgeable.' },
  'kachi-brawler': { name: 'Meltdown Titan', kind: 'aoe', targetType: 'aoe-self', dmgType: 'magic', mp: 240, cd: 165, range: 0, radius: 7, dmg: 32, dmgPerLvl: 0,
    durations: { channel: 6, tick: 0.5, slow: 1.0 }, slowPct: 0.35, selfShield: 450, desc: 'Grows giant: 450 shield and quake shockwaves around her for 6s.' },
  'kachi-shadow': { name: 'Total Blackout', kind: 'blackout', targetType: 'self', dmgType: 'true', mp: 220, cd: 170, range: 0, radius: 0, dmg: 0, dmgPerLvl: 0,
    durations: { blind: 4, crit: 5 }, missPct: 0.6, critMult: 1.8, desc: 'All enemy heroes are blinded for 4s (60% of their auto-attacks miss); her autos crit for 1.8x for 5s.' },
};
Object.assign(SUPERS, SUPERS_NEW);
for (const [id, sp] of Object.entries(SUPERS)) HEROES[id].super = sp;

export const HERO_IDS = Object.keys(HEROES);
export const getHero = (id) => HEROES[id] || null;
// Stats at a given level (1-based).
// ---- Attributes (Dota 1 model, docs/HEROES.md "Attributes") ----
// STR: +19 HP, +0.03 HP regen/s. AGI: +1 armor per 7, +1% attack speed (IAS). INT: +13 MP, +0.04 MP regen/s. Primary: +1 damage per point.
export const ATTR_RULES = { hp: 19, hpRegen: 0.03, armorPer: 7, ias: 0.01, mp: 13, mpRegen: 0.04, primaryDmg: 1 };
// primary + base [str, agi, int] + gain per level. Two STR, two AGI, two INT among the first six (16-hero split ~5/6/5).
export const ATTRS = {
  'kachi-feudal':   { primary: 'str', base: [22, 18, 14], gain: [2.5, 2.0, 1.3] }, // duelist frontliner who trades blows
  'kachi-mage':     { primary: 'int', base: [16, 15, 25], gain: [1.6, 1.3, 3.0] },
  'kachi-engineer': { primary: 'int', base: [18, 14, 23], gain: [1.9, 1.2, 2.6] },
  'kachi-ranger':   { primary: 'agi', base: [17, 24, 16], gain: [1.7, 2.8, 1.5] },
  'kachi-brawler':  { primary: 'str', base: [25, 14, 15], gain: [3.0, 1.4, 1.3] },
  'kachi-shadow':   { primary: 'agi', base: [18, 24, 14], gain: [2.0, 3.0, 1.2] },
};
Object.assign(ATTRS, ATTRS_NEW); // merged BEFORE the attribute-subtraction loop below
// Stats granted by attribute points {str, agi, int} for a hero with `primary`.
export function attrDerived(a, primary) {
  const R = ATTR_RULES, s = a.str || 0, g = a.agi || 0, i = a.int || 0;
  return { hp: s * R.hp, hpRegen: s * R.hpRegen, armor: g / R.armorPer, ias: g * R.ias, mp: i * R.mp, mpRegen: i * R.mpRegen, attackDmg: (a[primary] || 0) * R.primaryDmg };
}
export const attrsAtLevel = (heroId, level) => { const A = ATTRS[heroId]; return A && { str: A.base[0] + A.gain[0] * (level - 1), agi: A.base[1] + A.gain[1] * (level - 1), int: A.base[2] + A.gain[2] * (level - 1) }; };
// Hero tables keep the old level-1 totals: h.stats/h.growth become the non-attribute remainder (balance preserved).
for (const [id, A] of Object.entries(ATTRS)) {
  const h = HEROES[id], d1 = attrDerived({ str: A.base[0], agi: A.base[1], int: A.base[2] }, A.primary), dg = attrDerived({ str: A.gain[0], agi: A.gain[1], int: A.gain[2] }, A.primary);
  h.primary = A.primary; h.attrs = A;
  for (const k of ['hp', 'mp', 'armor', 'attackDmg', 'ias']) { h.stats[k] = (h.stats[k] || 0) - d1[k]; h.growth[k] = (h.growth[k] || 0) - dg[k]; }
  h.stats.hpRegen -= d1.hpRegen; h.stats.mpRegen -= d1.mpRegen; // regen grows a little per level (Dota)
}
export function statsAtLevel(heroId, level) {
  const h = HEROES[heroId];
  if (!h) return null;
  const s = { ...h.stats };
  for (const [k, v] of Object.entries(h.growth)) s[k] += v * (level - 1);
  const a = attrsAtLevel(heroId, level);
  if (a) { for (const [k, v] of Object.entries(attrDerived(a, h.primary))) s[k] = (s[k] || 0) + v; s.str = a.str; s.agi = a.agi; s.int = a.int; }
  return s;
}
export function abilityDmg(ab, level) {
  return (ab.dmg + (ab.dmgPerLvl || 0) * (level - 1)) * (ab.dmgMult || 1);
}
// Damage after armor / magic resist. Shields are applied before this.
export function mitigate(amount, type, st) {
  if (type === 'true') return amount;
  if (type === 'magic') return amount * (1 - Math.min(MAX_MAGIC_RESIST, st?.magicResist || 0));
  const ar = st?.armor || 0; // WC3-style armor reduction
  return amount * (ar >= 0 ? 1 - (0.06 * ar) / (1 + 0.06 * ar) : 2 - Math.pow(0.94, -ar)); // WC3: negative armor amplifies
}

// ---- Cast timing (skill-choreography; see docs/SKILL-ACTIONS.md). New fields only, no balance numbers:
// castTime = ms the caster is locked in the cast animation; impactMs = ms after the cast command when the
// ability actually fires (damage/movement/projectile spawn). 0 = instant. Awaken overrides inherit these.
export const CAST_TIMING = {
  'kachi-feudal':   { F: [1200, 500], Q: [150, 80],  W: [0, 0],    E: [250, 150], R: [600, 350] },
  'kachi-mage':     { F: [1500, 900], Q: [300, 200], W: [250, 150], E: [120, 60], R: [900, 600] },
  'kachi-engineer': { F: [1600, 1000], Q: [400, 250], W: [350, 250], E: [250, 150], R: [1100, 800] },
  'kachi-ranger':   { F: [1000, 400], Q: [350, 250], W: [450, 300], E: [120, 0],  R: [900, 650] },
  'kachi-brawler':  { F: [900, 500], Q: [300, 200], W: [0, 0],    E: [650, 450], R: [500, 300] },
  'kachi-shadow':   { F: [900, 400], Q: [120, 60],  W: [120, 0],  E: [250, 150], R: [700, 450] },
};
Object.assign(CAST_TIMING, CAST_TIMING_NEW);
for (const [hid, slots] of Object.entries(CAST_TIMING)) for (const [s, [castTime, impactMs]] of Object.entries(slots)) {
  const ab = s === 'F' ? HEROES[hid]?.super : HEROES[hid]?.abilities?.[s]; if (ab && ab.castTime == null) Object.assign(ab, { castTime, impactMs });
}

// ---- Skill points (WC3/FoC style) ----
// 1 point at start + 1 per level-up. Basic Q/W/E max rank 4 and rank <= ceil(level/2).
// R: rank 1/2/3 at level 6/12/18. 'STATS' = Attribute Bonus, any time, max 10 picks.
export const RANKS = {
  basicMax: 4, ultMax: 3, ultLevels: [6, 12, 18],
  dmg: { basic: [0, 0.75, 0.9, 1.05, 1.2], ult: [0, 0.85, 1.05, 1.25] },
  cd: [0, 1, 0.95, 0.9, 0.85],      // cooldown multiplier by rank
  mp: [0, 1, 1.05, 1.1, 1.15],      // mana cost multiplier by rank
  size: [0, 1, 1.05, 1.1, 1.15],    // radius / duration / shield multiplier by rank
};
export const STATS_PICK = { max: 10, bonus: { str: 2, agi: 2, int: 2 } }; // +STATS = +2 all attributes
export const LEARN_SLOTS = ['Q', 'W', 'E', 'R', 'STATS'];
// Why a slot cannot be ranked up now (null = ok).
export function cannotLearn(slot, ranks, level, pts) {
  if (!LEARN_SLOTS.includes(slot)) return 'bad slot';
  if (!(pts > 0)) return 'no skill points';
  const r = ranks[slot] || 0;
  if (slot === 'STATS') return r >= STATS_PICK.max ? 'stats maxed' : null;
  if (slot === 'R') return r >= RANKS.ultMax ? 'maxed' : level < RANKS.ultLevels[r] ? 'ultimate rank ' + (r + 1) + ' at level ' + RANKS.ultLevels[r] : null;
  return r >= RANKS.basicMax ? 'maxed' : r + 1 > Math.ceil(level / 2) ? 'needs level ' + (2 * r + 1) : null;
}
// Ability data scaled for a rank (rank >= 1).
export function rankAbility(ab, slot, rank) {
  if (slot !== 'R' && rank >= RANKS.basicMax && ab.evo) { const { name, desc, ...ov } = ab.evo; ab = { ...ab, ...ov, evolved: true, evoName: name, baseName: ab.name, name, evoDesc: desc }; }
  const ult = slot === 'R', k = RANKS.size[rank] || 1, d = ab.durations;
  return { ...ab, rank,
    dmgMult: (ab.dmgMult || 1) * ((ult ? RANKS.dmg.ult : RANKS.dmg.basic)[rank] || 1),
    cd: ab.cd * (ult ? 1 - 0.1 * (rank - 1) : RANKS.cd[rank]),
    mp: Math.round((ab.mp || 0) * (ult ? 1 + 0.1 * (rank - 1) : RANKS.mp[rank])),
    radius: ab.radius * (ab.radius > 1.5 ? k : 1),
    ...(ab.shield ? { shield: ab.shield * k } : {}),
    ...(d ? { durations: Object.fromEntries(Object.entries(d).map(([n, v]) => [n, n === 'tick' ? v : v * k])) } : {}),
  };
}

// ---- Evolved forms: a basic skill (Q/W/E) at rank 4 transforms (new name + special function) ----
// Engine flags (server/src/sim/abilities.js): pierce, bounce, silence, resetOnKill, twin, stunRiposte,
// blinkStrike, healPct, shieldAoE, rootOnce, resetSlot, stunAll. Other keys override the ability data.
export const EVOS = {
  'kachi-feudal': {
    Q: { name: 'Crimson Flash', resetOnKill: true, desc: 'Dash Slash cooldown resets on a hero kill.' },
    W: { name: 'Mirror Stance', stunRiposte: 1.0, desc: 'Riposte also stuns the attacker for 1s.' },
    E: { name: 'Crimson Binding', pierce: true, desc: 'Ribbon pierces and pulls every enemy in its line.' },
  },
  'kachi-mage': {
    Q: { name: 'Chain Circuit', bounce: 2, desc: 'Bolt bounces to 2 more enemies (3 targets).' },
    W: { name: 'Rune Aegis', shieldAoE: 6, desc: 'Shields every ally within 6 units of the target.' },
    E: { name: 'Prism Blink', blinkStrike: { dmg: 110, radius: 3, dmgType: 'magic' }, desc: 'Arrival burst deals magic damage around her.' },
  },
  'kachi-engineer': {
    Q: { name: 'Twin Turret Array', twin: 3, slowPct: 0.25, durations: { zone: 4.0, tick: 0.5, slow: 1.0 }, desc: 'Deploys 2 turrets side by side that also slow.' },
    W: { name: 'Superglue Paste', rootOnce: 0.8, desc: 'First tick roots enemies for 0.8s.' },
    E: { name: 'Surge Restore', healPct: 0.5, desc: 'Also heals the target for half the shield value.' },
  },
  'kachi-ranger': {
    Q: { name: 'Piercing Fibre', pierce: true, desc: 'Arrow pierces every enemy in its line.' },
    W: { name: 'Ping Storm', durations: { zone: 2.0, tick: 0.5, slow: 1.0 }, dmgMult: 0.4, slowPct: 0.3, desc: 'Arrows keep raining for 2s and slow.' },
    E: { name: 'Packet Reroute', resetSlot: 'Q', desc: 'Hopping refreshes Fibre Arrow.' },
  },
  'kachi-brawler': {
    Q: { name: 'Grapple Line', pierce: true, range: 13, desc: 'Longer cable that drags every enemy in its line.' },
    W: { name: 'Steel Fortress', stunRiposte: 1.0, blockPct: 0.85, desc: 'Blocks more and the counter-punch stuns 1s.' },
    E: { name: 'Shockwave Slam', stunAll: 0.6, desc: 'Slam stuns everyone it hits for 0.6s.' },
  },
  'kachi-shadow': {
    Q: { name: 'Phantom Strike', resetOnKill: true, desc: 'Latency Strike resets on a hero kill.' },
    W: { name: 'Null Step', blinkStrike: { dmg: 90, radius: 2.5, dmgType: 'physical' }, silence: 1.0, desc: 'Arrival strike that silences enemies hit for 1s.' },
    E: { name: 'Ricochet Glitch', bounce: 1, silence: 1.5, desc: 'Shuriken ricochets once; the second hit silences 1.5s.' },
  },
};
for (const [id, ev] of Object.entries(EVOS)) for (const [sl, e] of Object.entries(ev)) HEROES[id].abilities[sl].evo = e;

// ---- Combo web: each skill SETS UP a state (mark = hit by that skill, slow, stun, silence) or CASHES IN ----
// Conditions: after (target hit by caster's slot within window), afterSelf (caster cast slot within window),
// vsSlowed / vsStunned / vsSilenced, marked (hit by any other of her skills), team (stunned + a teammate within 12).
// Effects: bonus (dmg mult), stun, reset (skill cooldown), consume (clears the setup mark). Server fx: {kind:'combo', name, step}.
const TEAM = { name: 'TEAM COMBO', team: true, bonus: 0.15, desc: 'any skill on an enemy stunned while a teammate is near' };
export const COMBOS = {
  'kachi-feudal': {
    Q: [{ name: 'CRIMSON CHAIN', after: 'E', window: 3, bonus: 0.5, reset: true, consume: true, desc: 'E pull, then Q: +50% and Q resets' },
        { name: 'RIPOSTE RUSH', afterSelf: 'W', window: 3, bonus: 0.3, desc: 'W stance, then Q within 3s: +30%' }],
    R: [{ name: 'PETAL REQUIEM', marked: true, window: 4, bonus: 0.3, desc: 'R on an enemy hit by her Q/E in the last 4s: +30%' }],
  },
  'kachi-mage': {
    Q: [{ name: 'STATIC LOCK', vsSlowed: true, bonus: 0.35, desc: 'Q on an enemy slowed by R storm: +35%' },
        { name: 'BLINK BOLT', afterSelf: 'E', window: 2, bonus: 0.3, desc: 'E blink, then Q within 2s: +30%' }],
    R: [{ name: 'OVERCLOCK', bonus: 0, needShield: true, desc: 'W shield on self, then R: Overclock (+30% skill dmg 5s)' }],
  },
  'kachi-engineer': {
    Q: [{ name: 'OVERHEAT', vsSlowed: true, bonus: 0.25, desc: 'W paste slow, then Q turret: +25%' }],
    W: [{ name: 'THERMAL LOCK', after: 'Q', window: 2, bonus: 0.3, desc: 'Q turret zap, then W paste: +30%' }],
    R: [{ name: 'MELTDOWN RACK', vsSlowed: true, bonus: 0.25, desc: 'R on slowed enemies: +25%' }],
  },
  'kachi-ranger': {
    Q: [{ name: 'BACKSTEP SHOT', afterSelf: 'E', window: 2, bonus: 0.4, desc: 'E hop, then Q within 2s: +40%' }],
    W: [{ name: 'PING FOLLOW-UP', after: 'Q', window: 3, bonus: 0.25, desc: 'Q arrow, then W volley on the same target: +25%' }],
    R: [{ name: 'LANCE SNIPE', vsStunned: true, bonus: 0.5, desc: 'R on a stunned enemy (any ally stun counts): +50%' }],
  },
  'kachi-brawler': {
    E: [{ name: 'HOOK SLAM', after: 'Q', window: 3, bonus: 0.5, stun: 0.5, desc: 'Q hook, then E slam: +50% and 0.5s stun' }],
    Q: [{ name: 'GUARD HOOK', afterSelf: 'W', window: 3, bonus: 0.25, desc: 'W guard, then Q: +25%' }],
    R: [{ name: 'OVERVOLT CRUSH', vsStunned: true, bonus: 0.3, desc: 'R ticks on stunned enemies: +30%' }],
  },
  'kachi-shadow': {
    Q: [{ name: 'GLITCH CUT', after: 'E', window: 3, bonus: 0.5, desc: 'E shuriken, then Q dash through: +50%' },
        { name: 'BACKSTAB', afterSelf: 'W', window: 2, bonus: 0.4, desc: 'W blink behind, then Q within 2s: +40%' }],
    R: [{ name: 'LIGHTS OUT', marked: true, window: 4, bonus: 0.3, desc: 'R on an enemy hit by her Q/E in the last 4s: +30%' }],
  },
};
Object.assign(COMBOS, COMBOS_NEW);
for (const [id, m] of Object.entries(COMBOS)) for (const sl of ['Q', 'W', 'E', 'R']) {
  const ab = HEROES[id].abilities[sl];
  ab.combos = [...(m[sl] || []).filter(c => !c.needShield), TEAM];
  ab.comboText = [...(m[sl] || []), TEAM].map(c => `Combo ${c.name}: ${c.desc}`).join(' | ');
}
for (const h of Object.values(HEROES)) for (const [sl, ab] of Object.entries(h.forms?.alt.abilities || {})) { // fox-form skills: foxQ/foxW/foxE combos
  const list = COMBOS[h.id]?.['fox' + sl] || [];
  ab.combos = [...list, TEAM]; ab.comboText = [...list, TEAM].map(c => `Combo ${c.name}: ${c.desc}`).join(' | ');
}

// ---- Status effects per skill (shared status engine: server/src/sim/status.js) ----
// ccImmune (true = for the skill's duration), spellVamp (heal % of skill dmg), manaBurn, cleanse, hot {rate,dur},
// shred {amt,dur} armor shred, evade {pct,dur}, invis (s), reflect (% of skill dmg back as magic).
export const SKILL_STATUS = {
  'kachi-feudal': { W: { ccImmune: true, note: 'CC immune while in stance' }, R: { ccImmune: true, spellVamp: 0.15, note: 'unstoppable, 15% spell vamp' } },
  'kachi-mage': { Q: { manaBurn: 30, note: 'burns 30 mana' }, E: { cleanse: true, note: 'blink cleanses CC' } },
  'kachi-engineer': { E: { hot: { rate: 10, dur: 4 }, note: 'shield + 10 HP/s for 4s' }, R: { shred: { amt: 3, dur: 4 }, note: '-3 armor for 4s' } },
  'kachi-ranger': { Q: { shred: { amt: 2, dur: 4 }, note: '-2 armor for 4s' }, E: { evade: { pct: 0.5, dur: 2 }, note: '50% evasion for 2s after the backflip' } },
  'kachi-brawler': { W: { reflect: 0.3, note: 'reflects 30% of skill damage while guarding' }, R: { ccImmune: true, note: 'unstoppable rampage' }, E: { note: 'knock-up when evolved (Shockwave Slam)' } },
  'kachi-shadow': { W: { invis: 1.5, note: 'vanish 1.5s after the blink' }, Q: { spellVamp: 0.15, note: '15% spell vamp' } },
};
for (const [id, m] of Object.entries(SKILL_STATUS)) for (const [sl, st] of Object.entries(m)) { const { note, ...v } = st; Object.assign(HEROES[id].abilities[sl], v, { statusNote: note }); }

// attackCd in stats = Base Attack Time (BAT, s). ias = increased attack speed (0.2 = +20%), grows per level (agility heroes more).
// Attacks/s = (1 + IAS) / BAT, capped at MAX_APS. IAS sources: level growth, items (atkSpdPct), atkSpd status, awaken.
export const MAX_APS = 3.5;
// ---- Basic-attack timing (WC3 model). point = ms from swing start to the hit/release frame (damage for melee,
// projectile release for ranged); back = backswing ms after it. Both scale down with attack speed (see game.js).
export const ATTACK_TIMING = {
  'kachi-feudal':   { point: 300, back: 250 },
  'kachi-mage':     { point: 350, back: 300 },
  'kachi-engineer': { point: 350, back: 250 },
  'kachi-ranger':   { point: 300, back: 250 },
  'kachi-brawler':  { point: 300, back: 250 },
  'kachi-shadow':   { point: 250, back: 200 },
};
Object.assign(ATTACK_TIMING, ATTACK_TIMING_NEW);
for (const [hid, t] of Object.entries(ATTACK_TIMING)) if (HEROES[hid]) HEROES[hid].attackTiming = t;
