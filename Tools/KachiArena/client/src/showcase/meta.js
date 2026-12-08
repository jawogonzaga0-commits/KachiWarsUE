// Showcase copy + stat normalisation. Titles/difficulty are presentation-only (not gameplay).
import { HEROES, HERO_IDS } from '@kachi/shared/src/heroes.js';

export const META = {
  'kachi-feudal': { title: 'The Crimson Blade', element: 'Blade', difficulty: 3, theme: 'feudal', act: 'slash', c1: 0xd7262e, c2: 0x3fd6ff },
  'kachi-mage': { title: 'Architect of Runes', element: 'Circuit', difficulty: 3, theme: 'mage', act: 'cast', c1: 0x3fd6ff, c2: 0x6f8dff },
  'kachi-engineer': { title: 'The Overclocker', element: 'Volt', difficulty: 2, theme: 'engineer', act: 'cast', c1: 0x20b8d0, c2: 0xff3d45 },
  'kachi-ranger': { title: 'Fibre-Optic Hunter', element: 'Light', difficulty: 2, theme: 'ranger', act: 'shoot', c1: 0xffffff, c2: 0x3fd6ff },
  'kachi-brawler': { title: 'The Overvolt Fist', element: 'Force', difficulty: 1, theme: 'brawler', act: 'cast', c1: 0xff3d45, c2: 0xd7262e },
  'kachi-shadow': { title: 'Ghost in the Wire', element: 'Void', difficulty: 4, theme: 'shadow', act: 'slash', c1: 0x3fd6ff, c2: 0x6a3cff },
  'kachi-firewall': { title: 'The Hex Barrier', element: 'Shield', difficulty: 2, theme: 'brawler', act: 'slash', c1: 0xc8323c, c2: 0x3fd6ff },
  'kachi-defrag': { title: 'Hammer of Sectors', element: 'Force', difficulty: 1, theme: 'brawler', act: 'slash', c1: 0x9c1c2c, c2: 0xffffff },
  'kachi-cloud': { title: 'Uplink Medic', element: 'Cloud', difficulty: 2, theme: 'engineer', act: 'cast', c1: 0x3cb4e6, c2: 0xffffff },
  'kachi-kitsune': { title: 'Foxfire Shrine', element: 'Foxfire', difficulty: 4, theme: 'shadow', act: 'cast', c1: 0xe04848, c2: 0x9a5cff },
  'kachi-overclocker': { title: 'Redline Rush', element: 'Heat', difficulty: 3, theme: 'feudal', act: 'slash', c1: 0xff4a3c, c2: 0x3fd6ff },
  'kachi-rewind': { title: 'Speedrun Skater', element: 'Time', difficulty: 4, theme: 'ranger', act: 'slash', c1: 0x3a64d8, c2: 0x3fd6ff },
  'kachi-rgb': { title: 'Stage Idol', element: 'Light', difficulty: 3, theme: 'ranger', act: 'shoot', c1: 0xff3c78, c2: 0x3fd6ff },
  'kachi-sysadmin': { title: 'Root Access', element: 'Command', difficulty: 2, theme: 'mage', act: 'cast', c1: 0x2878c8, c2: 0xffffff },
  'kachi-clipboard': { title: 'The Copy-Paste Artist', element: 'Ink', difficulty: 4, theme: 'mage', act: 'cast', c1: 0x7a5cff, c2: 0xffffff },
  'kachi-dronemaster': { title: 'Swarm Commander', element: 'Drone', difficulty: 2, theme: 'engineer', act: 'cast', c1: 0x28c8a0, c2: 0x3fd6ff },
};

const raw = (h) => {
  const ab = Object.values(h.abilities || {});
  return {
    hp: h.stats.hp,
    dmg: h.stats.attackDmg / h.stats.attackCd,
    mob: h.stats.speed + ab.filter((a) => a.kind === 'dash' || a.kind === 'blink').length * 0.45,
    diff: META[h.id]?.difficulty ?? 2,
  };
};
const all = HERO_IDS.map((id) => raw(HEROES[id]));
const span = (k) => [Math.min(...all.map((r) => r[k])), Math.max(...all.map((r) => r[k]))];
const S = { hp: span('hp'), dmg: span('dmg'), mob: span('mob') };
const norm = (v, [a, b]) => 0.3 + 0.7 * (b > a ? (v - a) / (b - a) : 1);

/** 0..1 bars: HP, Damage, Mobility, Difficulty */
export function heroBars(id) {
  const r = raw(HEROES[id]);
  return [
    ['HP', norm(r.hp, S.hp), Math.round(r.hp)],
    ['Damage', norm(r.dmg, S.dmg), Math.round(HEROES[id].stats.attackDmg)],
    ['Mobility', norm(r.mob, S.mob), HEROES[id].stats.speed.toFixed(1)],
    ['Difficulty', r.diff / 4, ['', 'Easy', 'Medium', 'Hard', 'Expert'][r.diff]],
  ];
}

