// Writes src/data/heroes.generated.ts from the game's own hero data.
// 1. Run the game with -KWExecAt=8:kw.DumpHeroes (writes Saved/heroes.json)   2. node gen_heroes.mjs
// The first 10 heroes are hand-written in src/data/heroes.ts; every other hero needs a line in META.
import { existsSync, readFileSync, writeFileSync } from 'node:fs';

const root = new URL('.', import.meta.url);
// Unreal also escapes ', which JSON does not allow.
const all = JSON.parse(readFileSync(new URL('../../Saved/heroes.json', root), 'utf8').replaceAll("\\'", "'"));
// id: [role badge, tagline, [offense, defense, control, mobility]]
const META = {
  titan: ['Tank · Brawler', 'Walking siege engine who wades into the fight and breaks formations with mecha fists.', [66, 94, 78, 52]],
  brutus: ['Bruiser · Executioner', 'Greataxe brute who charges in and grows more dangerous the longer the fight lasts.', [86, 80, 64, 60]],
  reaper: ['Bruiser · Drain', 'Scythe wielder who steals life with every cut and finishes the wounded.', [84, 80, 62, 64]],
  vanguard: ['Tank · Initiator', 'Armored mech pilot who opens fights with rocket fists and shields the front line.', [64, 94, 82, 56]],
  havoc: ['Artillery · Siege', 'Long-range cannoneer who burns the ground and tears down whatever stands on it.', [86, 70, 66, 42]],
  azure: ['Tank · Guardian', 'Oath-sworn knight whose banner and blade keep nearby allies standing.', [60, 92, 76, 54]],
  shogun: ['Bruiser · Duelist', 'Odachi master who turns patient stances into sweeping dragon strikes.', [88, 78, 60, 64]],
  sylvan: ['Marksman · Carry', 'Forest hunter whose arrows come faster the longer she keeps shooting.', [88, 44, 58, 78]],
  glacia: ['Marksman · Control', 'Ice archer who slows, chills and finally freezes the enemies she keeps hitting.', [82, 46, 80, 70]],
  nightshade: ['Assassin · Ambush', 'Silent blade dancer who strikes hardest out of nowhere.', [92, 42, 56, 92]],
  tigra: ['Fighter · Striker', 'Feral brawler who pounces in and shreds one target with claw combos.', [90, 60, 58, 88]],
  maverick: ['Marksman · Burst', 'Gunslinger who rolls through danger and saves guaranteed crits for the right moment.', [90, 42, 54, 82]],
  pulsar: ['Mage · Artillery', 'Plasma gunner who charges up and fires beams through whole teams.', [88, 44, 62, 60]],
  stella: ['Mage · Burst', 'Star caller who rains constellations on grouped enemies.', [88, 44, 68, 58]],
  ember: ['Mage · Burn', 'Fire mage who keeps enemies burning until nothing is left.', [92, 42, 56, 56]],
  jade: ['Support · Healer', 'Spirit healer who mends, shields and speeds up the whole team.', [38, 60, 70, 62]],
  raven: ['Battle Mage · Melee', 'Melee spell-spear who dives in on black wings and weakens magic resistance.', [86, 58, 60, 80]],
};
const num = (v) => Number(v.toFixed(2));
const cap = (s) => s.charAt(0).toUpperCase() + s.slice(1);

const heroes = all.filter((h) => META[h.id]).map((h) => {
  const [roleBadge, tagline, r] = META[h.id];
  if (!existsSync(new URL(`public/portraits/portrait_${h.id}.png`, root))) throw new Error(`no portrait for ${h.id}`);
  if (h.skills.length !== 6) throw new Error(`${h.id} has ${h.skills.length} skills`);
  const [cr, cg, cb] = [1, 3, 5].map((i) => parseInt(h.color.slice(i, i + 2), 16));
  const shortName = h.name.replace(/^Kachi /, '');
  return {
    id: h.id, aliases: [h.id, `kachi_${h.id}`], name: shortName, shortName, title: h.role, roleBadge, attr: h.attr,
    rangeType: h.range > 5 ? 'Ranged' : 'Melee', color: h.color, accentGlow: `rgba(${cr}, ${cg}, ${cb}, 0.45)`,
    portrait: `./portraits/portrait_${h.id}.png`, tagline,
    stats: {
      hp: num(h.hp), mp: num(h.mp), atk: num(h.atk), armor: num(h.armor), moveSpeed: num(h.move), attackRange: num(h.range), attackCd: num(h.cd),
      critPct: Math.round(h.crit * 100), str: num(h.str), agi: num(h.agi), int: num(h.int), strGain: num(h.strGain), agiGain: num(h.agiGain), intGain: num(h.intGain),
    },
    ratings: { offense: r[0], defense: r[1], control: r[2], mobility: r[3] },
    skills: h.skills.map((s) => {
      const tags = [];
      if (s.slot === 'R' || s.slot === 'F') tags.push('ULTIMATE');
      if (s.stun > 0) tags.push(`STUN ${num(s.stun)}s`);
      if (s.slow > 0) tags.push(`SLOW ${Math.round(s.slow * 100)}%`);
      if (s.heal > 0) tags.push('HEAL');
      if (s.shield > 0) tags.push('SHIELD');
      if (s.dash > 0) tags.push('DASH');
      return {
        slot: s.slot, id: s.id, name: s.name, damageType: s.damageType === 'Heal' ? 'Support' : s.damageType, element: cap(s.element), mana: num(s.mana), cooldown: num(s.cooldown), range: num(s.range),
        radius: num(s.radius), baseDamage: num(s.baseDamage), perRank: num(s.perRank), color: s.color,
        description: s.description + (s.slot === 'D' && h.passiveName ? ` Passive (${h.passiveName}): ${h.passiveText}` : ''), tags: tags.slice(0, 3),
      };
    }),
  };
});
const missing = Object.keys(META).filter((id) => !heroes.some((h) => h.id === id));
if (missing.length) throw new Error(`not in the game: ${missing}`);
writeFileSync(new URL('src/data/heroes.generated.ts', root),
  `// Generated by gen_heroes.mjs from the game's hero data. Do not edit by hand.\nimport type { HeroDef } from '../types';\n\nexport const GENERATED_HEROES: HeroDef[] = ${JSON.stringify(heroes, null, 2)};\n`);
console.log(`${heroes.length} heroes written`);
