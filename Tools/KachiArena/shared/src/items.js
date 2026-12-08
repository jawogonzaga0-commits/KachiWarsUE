// PC Worth item system: basic parts -> crafted builds (2-3 tiers), one exclusive per hero, secret items.
// bonus keys: hp, mp, speed, attackDmg, hpRegen, mpRegen, armor (flat stats),
//   cdrPct (cooldown reduction 0..1), atkSpdPct (attack speed), lifesteal (0..1 of auto-attack dmg),
//   critChance (0..1), critMult (crit damage multiplier, default 1.75), aura {radius, hpRegen, armor, attackDmg} (allied heroes).
// tier 1 = part, 2-3 = crafted (parts + recipeCost), 'x' = hero exclusive, 's' = secret drop part.
// active (optional): { kind: blink|heal|shield|slow|nuke|haste, name, target: none|point|enemy, range?, cd, ... } used via C2S useItem.
// skill (exclusives): { slot, dmgMul, cdMul } upgrades one of that hero's abilities.
const P = (id, name, cost, bonus, desc) => ({ id, name, tier: 1, cost, bonus, desc });
const C = (id, name, tier, parts, recipeCost, bonus, role, extra = {}) => ({ id, name, tier, parts, recipeCost, bonus, role, ...extra });

const LIST = [
  // ---- tier 1: PC parts ----
  P('ddr5-ram', 'DDR5 RAM', 400, { mp: 150 }),
  P('nvme-ssd', 'NVMe SSD', 450, { speed: 1.0 }),
  P('rtx-gpu', 'RTX GPU', 900, { attackDmg: 25 }),
  P('liquid-cooler', 'Liquid Cooler', 500, { hpRegen: 4 }),
  P('gold-psu', 'Gold PSU', 600, { hp: 250 }),
  P('ryzen-cpu', 'Ryzen CPU', 800, { cdrPct: 0.15 }),
  P('case-fan', 'Case Fan', 450, { atkSpdPct: 0.15 }),
  P('m2-heatsink', 'M.2 Heatsink', 450, { armor: 3 }),
  P('rgb-strip', 'RGB Strip', 350, { mpRegen: 2 }),
  P('mech-keyboard', 'Mech Keyboard', 500, { critChance: 0.1 }),
  // ---- tier 2 builds ----
  C('overclocked-rig', 'Overclocked Rig', 2, ['rtx-gpu', 'liquid-cooler'], 300, { attackDmg: 45, hpRegen: 5, atkSpdPct: 0.1 }, 'damage', { active: { kind: 'haste', name: 'Turbo Boost', target: 'none', targetType: 'self', pct: 0.4, duration: 4, cd: 22, desc: '+40% move speed for 4s.' } }),
  C('fortress-tower', 'Fortress Tower Case', 2, ['gold-psu', 'm2-heatsink'], 300, { hp: 500, armor: 5 }, 'tank', { active: { kind: 'shield', name: 'Tempered Glass', target: 'none', targetType: 'self', amount: 300, duration: 4, cd: 22, desc: 'Gain a 300 HP shield.' } }),
  C('render-station', 'Render Station', 2, ['ryzen-cpu', 'ddr5-ram'], 250, { cdrPct: 0.2, mp: 250, mpRegen: 2 }, 'caster', { active: { kind: 'nuke', name: 'Render Blast', target: 'enemy', targetType: 'unit-enemy', range: 9, dmg: 200, cd: 20, desc: 'Deal 200 magic damage to an enemy.' } }),
  C('raid-turbo', 'RAID Turbo', 2, ['nvme-ssd', 'case-fan'], 250, { speed: 1.8, atkSpdPct: 0.2 }, 'speed', { active: { kind: 'blink', name: 'SSD Blink', target: 'point', targetType: 'aoe-point', range: 10, cd: 15, desc: 'Blink up to 10m toward the target point.' } }),
  C('siphon-psu', 'Siphon PSU', 2, ['gold-psu', 'rtx-gpu'], 300, { hp: 250, attackDmg: 20, lifesteal: 0.15 }, 'lifesteal', { active: { kind: 'heal', name: 'Power Siphon', target: 'none', targetType: 'self', amount: 250, cd: 25, desc: 'Heal yourself for 250 HP.' } }),
  C('macro-keyboard', 'Macro Keyboard', 2, ['mech-keyboard', 'rtx-gpu'], 300, { attackDmg: 25, critChance: 0.2, critMult: 2.0 }, 'crit'),
  C('hyperthread-core', 'Hyperthread Core', 2, ['ryzen-cpu', 'case-fan'], 300, { cdrPct: 0.25, atkSpdPct: 0.1 }, 'cooldown'),
  C('mesh-router', 'Mesh Router', 2, ['rgb-strip', 'liquid-cooler'], 300, { mpRegen: 2, aura: { radius: 8, hpRegen: 3, armor: 2 } }, 'aura', { active: { kind: 'slow', name: 'Packet Loss', target: 'enemy', targetType: 'unit-enemy', range: 9, slowPct: 0.4, duration: 3, cd: 18, desc: 'Slow an enemy 40% for 3s and purge its shield/stance.' } }),
  // ---- tier 3 builds ----
  C('kachi-battlestation', 'Kachi Battlestation', 3, ['overclocked-rig', 'macro-keyboard'], 500, { attackDmg: 80, hpRegen: 5, atkSpdPct: 0.15, critChance: 0.25, critMult: 2.2 }, 'damage'),
  C('datacenter-bulwark', 'Data Center Bulwark', 3, ['fortress-tower', 'mesh-router'], 500, { hp: 800, armor: 8, mpRegen: 2, aura: { radius: 10, hpRegen: 4, armor: 4 } }, 'tank'),
  C('quantum-workstation', 'Quantum Workstation', 3, ['render-station', 'hyperthread-core'], 500, { cdrPct: 0.35, mp: 500, mpRegen: 5, atkSpdPct: 0.1 }, 'caster'),
  C('esports-rig', 'Esports Rig', 3, ['siphon-psu', 'raid-turbo'], 500, { hp: 300, attackDmg: 40, lifesteal: 0.25, speed: 2, atkSpdPct: 0.25 }, 'lifesteal'),
  // ---- hero exclusives (flat price, only that hero) ----
  { id: 'feudal-katana-case', name: 'Crimson Katana Case', tier: 'x', cost: 3000, heroOnly: 'kachi-feudal', bonus: { attackDmg: 30, hp: 200 }, skill: { slot: 'Q', dmgMul: 1.5, cdMul: 0.7 }, desc: 'Dash Slash +50% dmg, -30% cd' },
  { id: 'mage-arcane-crystal', name: 'Arcane GPU Crystal', tier: 'x', cost: 3000, heroOnly: 'kachi-mage', bonus: { mp: 300, mpRegen: 3 }, skill: { slot: 'R', dmgMul: 1.5, cdMul: 0.8 }, desc: 'Overclock Storm +50% dmg, -20% cd' },
  { id: 'engineer-smart-firmware', name: 'Smart Turret Firmware', tier: 'x', cost: 3000, heroOnly: 'kachi-engineer', bonus: { hp: 250, armor: 2 }, skill: { slot: 'Q', dmgMul: 1.6, cdMul: 0.75 }, desc: 'Fan Turret +60% dmg, -25% cd' },
  { id: 'ranger-fibre-longbow', name: 'Fibre Optic Longbow', tier: 'x', cost: 3000, heroOnly: 'kachi-ranger', bonus: { atkSpdPct: 0.15, attackDmg: 15 }, skill: { slot: 'Q', dmgMul: 1.4, cdMul: 0.75 }, desc: 'Fibre Arrow +40% dmg, -25% cd' },
  { id: 'brawler-titan-gauntlets', name: 'Titanium PSU Gauntlets', tier: 'x', cost: 3000, heroOnly: 'kachi-brawler', bonus: { hp: 350, armor: 3 }, skill: { slot: 'E', dmgMul: 1.6, cdMul: 0.7 }, desc: 'PSU Slam +60% dmg, -30% cd' },
  { id: 'shadow-zero-ping-blade', name: 'Zero-Ping Blade', tier: 'x', cost: 3000, heroOnly: 'kachi-shadow', bonus: { critChance: 0.15, attackDmg: 15 }, skill: { slot: 'R', dmgMul: 1.4, cdMul: 0.7 }, desc: 'Blackout +40% dmg, -30% cd' },
  // ---- secrets (hidden until discovered) ----
  { id: 'quantum-core', name: 'Quantum Core', tier: 's', cost: 1500, secret: true, drop: 'evolving top boss kill', bonus: { attackDmg: 15, mp: 200 } },
  { id: 'golden-motherboard', name: 'Platinum Motherboard', tier: 's', cost: 1500, secret: true, drop: "team's 8th boss kill", bonus: { hp: 300, mp: 200, cdrPct: 0.05 } },
  C('singularity-rig', 'Singularity Rig', 3, ['quantum-core', 'kachi-battlestation'], 0, { attackDmg: 120, atkSpdPct: 0.2, critChance: 0.3, critMult: 2.5, lifesteal: 0.15 }, 'damage', { secret: true }),
  C('founders-board', 'Founders Edition Board', 3, ['golden-motherboard', 'gold-psu', 'ryzen-cpu'], 300, { hp: 700, mp: 400, cdrPct: 0.2, aura: { radius: 10, attackDmg: 10, hpRegen: 3 } }, 'aura', { secret: true }),
  C('dual-gpu-bridge', 'Dual GPU Bridge', 2, ['rtx-gpu', 'rtx-gpu', 'case-fan'], 400, { attackDmg: 70, atkSpdPct: 0.25 }, 'damage', { secret: true }),
];

// ---- extra parts, a spell-shield build and consumables ----
LIST.push(
  P('ups-battery', 'UPS Battery', 500, { magicResist: 0.15 }),
  P('shielded-cable', 'Shielded Cable', 450, { tenacity: 0.2 }),
  P('ergo-mouse', 'Ergo Mouse', 450, { evasion: 0.1 }),
  C('firewall-appliance', 'Firewall Appliance', 2, ['ups-battery', 'shielded-cable'], 300, { magicResist: 0.25, tenacity: 0.3, spellShield: 30 }, 'anti-magic',
    { active: { kind: 'immune', name: 'BIOS Lock', target: 'none', targetType: 'self', duration: 3, cd: 35, desc: 'Immune to stun, silence, root and slow for 3s.' } }),
);
const K = (id, name, cost, charges, active) => ({ id, name, tier: 'c', cost, bonus: {}, consumable: { charges, max: 9 }, active: { cd: 1, target: 'none', targetType: 'self', ...active } });
LIST.push(
  K('thermal-paste-tube', 'Thermal Paste Tube', 100, 3, { kind: 'hot', name: 'Apply Paste', amount: 240, duration: 8, desc: 'Heal 240 HP over 8s.' }),
  K('energy-drink', 'Energy Drink', 90, 2, { kind: 'mana', name: 'Chug', amount: 150, desc: 'Restore 150 MP.' }),
  K('antivirus-scan', 'Antivirus Scan', 150, 1, { kind: 'cleanse', name: 'Full Scan', cd: 5, desc: 'Remove stun, slow, silence, root and debuffs.' }),
  K('ward-cam', 'Ward Cam', 120, 2, { kind: 'ward', name: 'Place Cam', target: 'point', targetType: 'aoe-point', range: 8, radius: 12, duration: 90, desc: 'Reveal a 12m circle (incl. invisible) for 90s.' }),
  K('overclock-chip', 'Overclock Chip', 200, 1, { kind: 'atkSpd', name: 'Overclock', pct: 0.25, duration: 15, trueStrike: true, desc: '+25% attack speed and True Strike (attacks cannot miss) for 15s.' }),
  K('smoke-cache', 'Smoke Cache', 200, 1, { kind: 'invis', name: 'Clear Cache', duration: 4, desc: 'Invisible for 4s (breaks when you attack).' }),
  K('recall-ticket', 'Recall Ticket', 100, 1, { kind: 'recall', name: 'Recall', channel: 3, desc: 'Teleport to base after a 3s channel (cancelled by moving or damage).' }),
  K('sentry-scanner', 'Sentry Scanner', 100, 2, { kind: 'ward', sentry: true, name: 'Plant Scanner', target: 'point', targetType: 'aoe-point', range: 8, radius: 9, duration: 180, desc: 'True-sight ward: reveals invisible enemies in 9m for 180s.' }),
  K('debug-dust', 'Debug Dust', 150, 1, { kind: 'dust', name: 'Sprinkle', radius: 10, duration: 10, slowPct: 0.15, cd: 2, desc: 'Reveal enemy heroes within 10m for 10s (even invisible) and slow them 15%.' }),
  K('safe-mode-boot', 'Safe Mode Boot', 250, 1, { kind: 'invuln', name: 'Boot Safe Mode', duration: 2, cd: 30, desc: 'Invulnerable for 2s: no damage, cannot be targeted.' }),
  K('firewall-grenade', 'Firewall Grenade', 175, 2, { kind: 'zone', name: 'Throw', target: 'point', targetType: 'aoe-point', range: 10, radius: 4, slowPct: 0.35, duration: 4, desc: 'Slow enemies in a 4m zone by 35% for 4s.' }),
);
// Extra passives / clickable buff-debuff actives on existing builds.
const ADD = {
  'render-station': { spellVamp: 0.1 },
  'fortress-tower': { thorns: 0.15 },
  'raid-turbo': { evasion: 0.1 },
  'mesh-router': { magicResist: 0.1 },
  'macro-keyboard': [{ armorPen: 4 }, { kind: 'armorBreak', name: 'Keybind: Break', target: 'enemy', targetType: 'unit-enemy', range: 8, amount: 6, duration: 5, cd: 18, desc: '-6 armor on an enemy for 5s.' }],
  'hyperthread-core': [{ manaBurnOnHit: 20 }, { kind: 'silence', name: 'Thread Lock', target: 'enemy', targetType: 'unit-enemy', range: 9, duration: 2.5, cd: 22, desc: 'Silence an enemy for 2.5s.' }],
  'kachi-battlestation': [{ armorPen: 8, vsBossPct: 0.15 }, { kind: 'dmgAmp', name: 'Max Settings', pct: 0.3, duration: 6, cd: 30, target: 'none', targetType: 'self', desc: '+30% damage dealt for 6s.' }],
  'datacenter-bulwark': [{ thorns: 0.25, magicResist: 0.2, tenacity: 0.25 }, { kind: 'reflect', name: 'Mirror Firewall', pct: 0.4, duration: 4, cd: 25, target: 'none', targetType: 'self', desc: 'Reflect 40% of damage taken for 4s.' }],
  'quantum-workstation': [{ spellVamp: 0.2, magicPen: 0.1 }, { kind: 'manaBurn', name: 'Memory Leak', target: 'enemy', targetType: 'unit-enemy', range: 9, amount: 200, cd: 20, desc: 'Burn 200 MP and deal that much magic damage.' }],
  'esports-rig': [{ evasion: 0.15, slowOnHit: 0.2 }, { kind: 'lsBurst', name: 'Clutch Mode', pct: 0.4, duration: 5, cd: 28, target: 'none', targetType: 'self', desc: '+40% lifesteal and spell vamp for 5s.' }],
  'dual-gpu-bridge': [{ vsCreepPct: 0.25 }, { kind: 'root', name: 'SLI Lock', target: 'enemy', targetType: 'unit-enemy', range: 8, duration: 1.5, cd: 20, desc: 'Root an enemy for 1.5s.' }],
  'founders-board': [{ spellShield: 30, tenacity: 0.3 }, { kind: 'hasteAura', name: 'Launch Day', radius: 10, pct: 0.35, duration: 4, cd: 30, target: 'none', targetType: 'self', desc: 'Allies within 10m +35% speed for 4s.' }],
  'singularity-rig': [{ armorPen: 10 }, { kind: 'dmgAmp', name: 'Event Horizon', pct: 0.4, duration: 6, cd: 30, target: 'none', targetType: 'self', desc: '+40% damage dealt for 6s.' }],
};
for (const [id, v] of Object.entries(ADD)) {
  const it = LIST.find((i) => i.id === id), [b, a] = Array.isArray(v) ? v : [v];
  Object.assign(it.bonus, b); if (a && !it.active) it.active = a;
}


// ================= Items v3 (docs/SPEC-ATTRIBUTES-SHOPS.md s2, docs/ITEMS.md) =================
// Attribute keys: str / agi / int (Dota 1 rules, see heroes.js ATTR_RULES). Proc keys (non-stacking, see docs/ITEMS.md):
//   bash {chance, stun, dmg} (ranged heroes half chance, 2 s cooldown), maim {chance, slow, dur}, cleave (0..1, melee only),
//   chain {chance, dmg, bounces} (magic chain lightning), lifesteal, critChance/critMult, manaBurnOnHit, evasion, spellShield.
// tier: 1 part, 'r' rare outside component, 2/3/4 builds, 'L' legendary (drops on death), 'c' consumable, 'scroll' recipe.
const ATTR_ADD = {
  'ddr5-ram': { int: 3 }, 'nvme-ssd': { agi: 2 }, 'rtx-gpu': { agi: 3 }, 'liquid-cooler': { str: 2 }, 'gold-psu': { str: 3 },
  'ryzen-cpu': { int: 4 }, 'case-fan': { agi: 3 }, 'm2-heatsink': { str: 2 }, 'rgb-strip': { int: 2 }, 'mech-keyboard': { agi: 2 },
  'ups-battery': { int: 2 }, 'shielded-cable': { str: 2 }, 'ergo-mouse': { agi: 2 },
  'overclocked-rig': { agi: 5, str: 3 }, 'fortress-tower': { str: 7 }, 'render-station': { int: 8 }, 'raid-turbo': { agi: 7 },
  'siphon-psu': { str: 5, agi: 3 }, 'macro-keyboard': { agi: 7 }, 'hyperthread-core': { int: 6, agi: 3 }, 'mesh-router': { int: 5, str: 3 },
  'firewall-appliance': { str: 4, int: 4 },
  'kachi-battlestation': { agi: 14, str: 5 }, 'datacenter-bulwark': { str: 15, int: 5 }, 'quantum-workstation': { int: 16, agi: 4 }, 'esports-rig': { agi: 12, str: 7 },
  'feudal-katana-case': { str: 8 }, 'mage-arcane-crystal': { int: 10 }, 'engineer-smart-firmware': { int: 8 }, 'ranger-fibre-longbow': { agi: 8 },
  'brawler-titan-gauntlets': { str: 10 }, 'shadow-zero-ping-blade': { agi: 10 },
  'quantum-core': { agi: 4, int: 4 }, 'golden-motherboard': { str: 4, int: 4 },
  'singularity-rig': { agi: 20, str: 8 }, 'founders-board': { str: 10, int: 10 }, 'dual-gpu-bridge': { agi: 10 },
};
for (const [id, a] of Object.entries(ATTR_ADD)) Object.assign(LIST.find((i) => i.id === id).bonus, a);
// Parts that combine without a recipe scroll (WC3 "parts only"): their recipeCost is 0.
for (const id of ['raid-turbo', 'macro-keyboard', 'esports-rig']) LIST.find((i) => i.id === id).recipeCost = 0;
const R = (id, name, cost, bonus) => ({ id, name, tier: 'r', cost, bonus, rare: true });
const B = (id, name, rarity, cost, bonus, boss, zone, chance) => ({ id, name, tier: 'b', cost, bonus, component: true, rarity, bossDrop: { boss, zone, chance } });
LIST.push(
  // cheap attribute parts
  P('steel-chassis', 'Steel Chassis', 150, { str: 3 }), P('pro-mousepad', 'Pro Mousepad', 150, { agi: 3 }), P('cache-chip', 'Cache Chip', 150, { int: 3 }),
  P('tower-frame', 'Tower Frame', 450, { str: 6 }), P('speed-switches', 'Speed Switches', 450, { agi: 6 }), P('neural-chip', 'Neural Chip', 450, { int: 6 }),
  // rare components: only at the neutral outside shop
  R('titan-alloy', 'Titan Alloy', 1100, { str: 8, hp: 200 }), R('fiber-core', 'Fiber Core', 1100, { agi: 8, attackDmg: 12 }),
  R('quantum-cache', 'Quantum Cache', 1100, { int: 8, mp: 200 }), R('tesla-capacitor', 'Tesla Capacitor', 900, { agi: 3, attackDmg: 15, atkSpdPct: 0.1 }),
  // tier 2
  C('surge-hammer', 'Surge Hammer', 2, ['tower-frame', 'rtx-gpu'], 350, { str: 10, attackDmg: 30, bash: { chance: 0.2, stun: 1, dmg: 40 } }, 'bash'),
  C('cable-cleaver', 'Cable Cleaver', 2, ['steel-chassis', 'tower-frame', 'rtx-gpu'], 0, { str: 9, attackDmg: 30, cleave: 0.35 }, 'cleave'),
  C('lag-switch', 'Lag Switch', 2, ['speed-switches', 'nvme-ssd'], 300, { agi: 10, speed: 0.8, maim: { chance: 0.2, slow: 0.3, dur: 2 } }, 'maim'),
  C('kachi-wristband', 'Kachi Wristband', 2, ['steel-chassis', 'pro-mousepad', 'cache-chip'], 150, { str: 5, agi: 5, int: 5 }, 'stats'),
  C('packet-sniffer', 'Packet Sniffer', 2, ['cache-chip', 'rgb-strip'], 200, { int: 6, mpRegen: 2, trueSight: 9 }, 'detection'),
  C('mana-leech-drive', 'Mana Leech Drive', 2, ['neural-chip', 'ddr5-ram'], 300, { int: 10, mp: 200, manaBurnOnHit: 30 }, 'mana burn'),
  // tier 3
  C('ddos-hammer', 'DDoS Hammer', 3, ['surge-hammer', 'fortress-tower'], 500, { str: 18, hp: 400, attackDmg: 45, armor: 4, bash: { chance: 0.25, stun: 1.3, dmg: 60 } }, 'bash'),
  C('tesla-coil-array', 'Tesla Coil Array', 3, ['tesla-capacitor', 'macro-keyboard'], 400, { agi: 12, attackDmg: 30, atkSpdPct: 0.25, chain: { chance: 0.25, dmg: 140, bounces: 4 } }, 'chain lightning'),
  // tier 4
  C('titan-mainframe', 'Titan Mainframe', 4, ['datacenter-bulwark', 'titan-alloy'], 700, { str: 28, hp: 700, armor: 10, hpRegen: 10, thorns: 0.25, aura: { radius: 10, hpRegen: 5, armor: 5 } }, 'tank'),
  C('ray-traced-reaper', 'Ray-Traced Reaper', 4, ['kachi-battlestation', 'fiber-core'], 0, { agi: 28, attackDmg: 100, atkSpdPct: 0.3, critChance: 0.3, critMult: 2.4, evasion: 0.15, trueStrike: true }, 'damage'),
  C('neural-supercomputer', 'Neural Supercomputer', 4, ['quantum-workstation', 'quantum-cache'], 700, { int: 32, mp: 600, mpRegen: 6, cdrPct: 0.3, spellShield: 15, spellVamp: 0.2 }, 'caster'),
  C('storm-cluster', 'Storm Cluster', 4, ['tesla-coil-array', 'lag-switch'], 600, { agi: 24, attackDmg: 50, atkSpdPct: 0.35, chain: { chance: 0.3, dmg: 200, bounces: 6 }, maim: { chance: 0.25, slow: 0.35, dur: 2 } }, 'chain lightning'),
  // boss components (tier 'b'): never sold in shops; drop on the ground at the boss (docs/CREEPS.md drop table)
  B('adware-core', 'Adware Core', 'rare', 600, { str: 4, hp: 150 }, 'Adware Overlord', 'Home Safe Zones', 0.5),
  B('spyware-lens', 'Spyware Lens', 'rare', 600, { agi: 5, evasion: 0.05 }, 'Spyware Stalker', 'Server Vaults (gold zones)', 0.5),
  B('rootkit-shard', 'Rootkit Shard', 'rare', 700, { int: 5, armorPen: 3 }, 'Rootkit Behemoth', 'Debug Wastes W/E', 0.6),
  B('bios-fragment', 'BIOS Fragment', 'epic', 1000, { str: 4, agi: 4, int: 4, mp: 150 }, 'BIOS Wraith', 'Server Vaults (gold zones)', 1),
  B('overclock-heart', 'Overclock Heart', 'epic', 1200, { str: 6, hp: 250 }, 'Overclock Dragon', 'Boss Arena (6 o\'clock)', 1),
  B('firewall-plate', 'Firewall Plate', 'epic', 1200, { str: 5, armor: 4 }, 'Firewall Colossus', 'Boss Arena (6 o\'clock)', 1),
  B('hydra-lock-key', 'Hydra Lock Key', 'epic', 1200, { int: 5, magicResist: 0.1 }, 'Ransomware Hydra', 'Boss Arena (6 o\'clock)', 1),
  B('kernel-spark', 'Kernel Spark', 'epic', 1200, { agi: 6, attackDmg: 12 }, 'Kernel Panic Avatar', 'Boss Arena (6 o\'clock)', 1),
  B('botnet-silk', 'Botnet Silk', 'epic', 1200, { int: 6, mp: 200 }, 'Botnet Queen', 'Boss Arena (6 o\'clock)', 1),
  B('zero-day-edge', 'Zero-Day Edge', 'epic', 1300, { agi: 7, critChance: 0.1 }, 'Zero-Day Phantom', 'Boss Arena (6 o\'clock)', 1),
  B('leviathan-memory', 'Leviathan Memory', 'epic', 1300, { int: 7, mpRegen: 3 }, 'Memory Leak Leviathan', 'Boss Arena (6 o\'clock)', 1),
  B('blue-screen-core', 'Blue Screen Core', 'legendary', 2000, { str: 8, agi: 8, int: 8 }, 'Blue Screen Titan', 'Kernel Vault (12 o\'clock)', 1),
  // Legends of IT components (spec 3f10): one per legendary boss, 100% drop
  B('founders-silicon', 'Founders Silicon', 'legendary', 1800, { agi: 8, attackDmg: 20 }, 'Leather Jacket GPU King', 'Legend Spot', 1),
  B('one-more-chip', 'One-More-Thing Chip', 'legendary', 1800, { int: 8, cdrPct: 0.08 }, 'Turtleneck Visionary', 'Legend Spot', 1),
  B('eternal-sale-coupon', 'Eternal Sale Coupon', 'legendary', 1800, { int: 6, mp: 250 }, 'Steam Overlord', 'Legend Spot', 1),
  B('restart-orb', 'Restart Orb', 'legendary', 1800, { str: 8, hp: 300 }, 'Window Emperor', 'Legend Spot', 1),
  B('rocket-fuel-cell', 'Rocket Fuel Cell', 'legendary', 1800, { agi: 8, speed: 0.6 }, 'Rocket Baron', 'Legend Spot', 1),
  B('penguin-kernel', 'Penguin Kernel', 'legendary', 1800, { str: 6, armor: 4, magicResist: 0.08 }, 'Penguin Sage', 'Legend Spot', 1),
  // fusion builds (shop parts + boss component, some + recipe scroll)
  C('spyglass-visor', 'Spyglass Visor', 3, ['spyware-lens', 'packet-sniffer'], 300, { agi: 10, int: 8, trueSight: 11, evasion: 0.15 }, 'detection'),
  C('adware-bulwark', 'Adware Bulwark', 3, ['adware-core', 'fortress-tower'], 400, { str: 16, hp: 500, armor: 6, thorns: 0.2 }, 'tank'),
  C('rootkit-dagger', 'Rootkit Dagger', 3, ['rootkit-shard', 'macro-keyboard'], 0, { agi: 14, attackDmg: 40, armorPen: 8, critChance: 0.2, critMult: 2.0 }, 'damage'),
  C('bios-codex', 'BIOS Codex', 4, ['bios-fragment', 'quantum-workstation'], 600, { int: 30, mp: 500, cdrPct: 0.25, spellShield: 20, spellVamp: 0.15 }, 'caster'),
  C('dragon-heart-psu', 'Dragon Heart PSU', 4, ['overclock-heart', 'siphon-psu'], 600, { str: 26, hp: 800, hpRegen: 20, lifesteal: 0.2, attackDmg: 30 }, 'tank'),
  C('zero-day-reaper', 'Zero-Day Reaper', 4, ['zero-day-edge', 'kachi-battlestation'], 0, { agi: 26, attackDmg: 90, critChance: 0.35, critMult: 2.5, trueStrike: true }, 'damage'),
  C('hydra-firewall', 'Hydra Firewall', 4, ['hydra-lock-key', 'firewall-plate', 'firewall-appliance'], 500, { str: 20, int: 10, magicResist: 0.35, spellShield: 12, tenacity: 0.4 }, 'anti-magic'),
  C('kernel-storm-core', 'Kernel Storm Core', 4, ['kernel-spark', 'tesla-coil-array'], 500, { agi: 20, attackDmg: 40, atkSpdPct: 0.3, chain: { chance: 0.35, dmg: 260, bounces: 6 } }, 'chain lightning'),
  C('botnet-swarm-rig', 'Botnet Swarm Rig', 4, ['botnet-silk', 'leviathan-memory', 'render-station'], 500, { int: 24, mp: 600, cdrPct: 0.2, spellVamp: 0.25, maim: { chance: 0.2, slow: 0.3, dur: 2 } }, 'caster'),
  // Legends of IT fusions: legend component + a tier-3 build + recipe
  C('founders-edition-cannon', 'Founders Edition Cannon', 4, ['founders-silicon', 'kachi-battlestation'], 600, { agi: 26, attackDmg: 80, atkSpdPct: 0.3, critChance: 0.2, critMult: 2.2 }, 'damage'),
  C('keynote-codex', 'Keynote Codex', 4, ['one-more-chip', 'quantum-workstation'], 600, { int: 30, mp: 500, cdrPct: 0.25, spellVamp: 0.15 }, 'caster'),
  C('summer-sale-vault', 'Summer Sale Vault', 4, ['eternal-sale-coupon', 'render-station'], 600, { int: 26, mp: 600, mpRegen: 6, spellShield: 15 }, 'caster'),
  C('restart-bulwark', 'Restart Bulwark', 4, ['restart-orb', 'datacenter-bulwark'], 600, { str: 28, hp: 800, armor: 8, tenacity: 0.3 }, 'tank'),
  C('rocket-thrusters', 'Rocket Thrusters', 4, ['rocket-fuel-cell', 'raid-turbo'], 500, { agi: 24, attackDmg: 40, speed: 1.2, atkSpdPct: 0.25 }, 'speed'),
  C('open-source-aegis', 'Open Source Aegis', 4, ['penguin-kernel', 'firewall-appliance'], 500, { str: 18, int: 12, armor: 8, magicResist: 0.25, thorns: 0.2 }, 'tank'),
  // legendary: drop on death, anyone may pick up, unsellable, one copy each in the world
  { id: 'quantum-core-blade', name: 'Quantum Core Blade', tier: 'L', parts: ['blue-screen-core', 'fiber-core', 'rtx-gpu'], recipeCost: 1200, cost: 5200, legendary: true, bonus: { attackDmg: 120, agi: 15, str: 10, critChance: 0.3, critMult: 2.6, lifesteal: 0.2, trueStrike: true }, desc: 'Legendary. Drops where its holder dies.' },
  { id: 'overclocked-divine-rig', name: 'Overclocked Divine Rig', tier: 'L', parts: ['blue-screen-core', 'overclock-heart', 'kachi-wristband'], recipeCost: 1500, cost: 6000, legendary: true, bonus: { str: 25, agi: 25, int: 25, attackDmg: 60, hp: 300, mp: 300 }, desc: 'Legendary. Drops where its holder dies.' },
);

export const ITEMS = Object.fromEntries(LIST.map((i) => [i.id, i]));
// Full price of a crafted item from scratch (parts + recipes).
export function fullCost(id) {
  const it = ITEMS[id];
  return it.parts ? it.parts.reduce((s, p) => s + fullCost(p), it.recipeCost) : it.cost;
}
for (const it of LIST) if (it.parts) it.cost = fullCost(it.id);
// Recipe scrolls: every non-secret build with recipeCost > 0 needs 'recipe-<id>' in the bag to auto-combine.
for (const it of [...LIST]) if (it.parts && it.recipeCost > 0 && !it.secret) {
  const sc = { id: 'recipe-' + it.id, name: 'Recipe: ' + it.name, tier: 'scroll', cost: it.recipeCost, bonus: {}, recipeFor: it.id };
  LIST.push(sc); ITEMS[sc.id] = sc;
}
// Archetype fit: dominant attribute (anyone can buy anything).
for (const it of LIST) { const b = it.bonus || {}, m = Math.max(b.str || 0, b.agi || 0, b.int || 0); it.fit = !m || [b.str, b.agi, b.int].filter((v) => v === m).length > 1 ? 'ANY' : m === (b.str || 0) ? 'STR' : m === (b.agi || 0) ? 'AGI' : 'INT'; }
export const RARE_IDS = LIST.filter((i) => i.rare).map((i) => i.id);
export const COMPONENT_IDS = LIST.filter((i) => i.component).map((i) => i.id);
// creep kind -> component id (by boss name)
export const BOSS_DROPS = {};
export const LEGENDARY_IDS = LIST.filter((i) => i.legendary).map((i) => i.id);
export const SCROLL_IDS = LIST.filter((i) => i.recipeFor).map((i) => i.id);
export const TIER_IDS = (t) => LIST.filter((i) => i.tier === t && i.parts && !i.secret).map((i) => i.id);
export const SELL_FULL_S = 10;     // WC3: full refund within 10 s of buying
export const SELL_PCT = 0.5;
// Sell value of an owned item (charges for consumables). Legendary = unsellable (0).
export function sellValue(id, charges, boughtAgo = Infinity) {
  const it = ITEMS[id]; if (!it || it.legendary) return 0;
  if (it.recipeFor) return it.cost;
  if (it.component) return Math.floor(it.cost * 0.25); // boss components sell for a little
  let v = it.cost * (it.consumable ? Math.min(1, (charges || 0) / it.consumable.charges) : 1);
  return Math.floor(boughtAgo <= SELL_FULL_S ? v : v * SELL_PCT);
}
// Leaf items still missing to build `id` from `owned` (for the build-tree view and bots). Scrolls included.
export function missingLeaves(id, owned = []) {
  const pool = [...owned], out = [];
  const walk = (x, top) => {
    const k = top ? -1 : pool.indexOf(x);
    if (k >= 0) { pool.splice(k, 1); return; }
    const it = ITEMS[x];
    if (!it.parts) { out.push(x); return; }
    for (const p of it.parts) walk(p, false);
    if (it.recipeCost > 0 && !it.secret) { const s = pool.indexOf('recipe-' + x); if (s >= 0) pool.splice(s, 1); else out.push('recipe-' + x); }
  };
  walk(id, true);
  return out;
}
// Direct buy (one click) is allowed when the build has a purchasable recipe and needs no rare/secret/legendary part.
export const directBuy = (id, owned = []) => { const it = ITEMS[id]; return !it.parts || (it.recipeCost > 0 && !it.secret && missingLeaves(id, owned).every((l) => !ITEMS[l].rare && ITEMS[l].tier !== 's' && !ITEMS[l].component)); };
export const ITEM_IDS = Object.keys(ITEMS);
export const PART_IDS = LIST.filter((i) => i.tier === 1).map((i) => i.id);
export const BUILD_IDS = LIST.filter((i) => i.parts && !i.secret).map((i) => i.id);
export const EXCLUSIVE_IDS = LIST.filter((i) => i.heroOnly).map((i) => i.id);
export const CONSUMABLE_IDS = LIST.filter((i) => i.consumable).map((i) => i.id);
export const SECRET_IDS = LIST.filter((i) => i.secret).map((i) => i.id);
export const BUY_FINISHED_TAX = 500; // buying a build while owning none of its parts
export const MAX_ITEMS = 6;
export const ACTIVE_IDS = LIST.filter((i) => i.active).map((i) => i.id);
export const MAX_CDR = 0.4;
export const DEFAULT_CRIT_MULT = 1.75;
export const SECRET_DROPS = { evolvingBoss: 'quantum-core', bossMilestone: 'golden-motherboard', bossMilestoneKills: 8 };

// Price for `u` to buy `id` now given owned items (pure; used by server and shop UI).
// Returns { cost, consumed: [owned item indices used], taxed } or { error }.
export function quote(id, owned, heroId, discovered = []) {
  const it = ITEMS[id];
  if (!it) return { error: 'unknown item' };
  if (it.heroOnly && it.heroOnly !== heroId) return { error: 'exclusive to another hero' };
  if (it.heroOnly && owned.includes(id)) return { error: 'already owned' };
  if (it.tier === 's' || it.component) return { error: 'drop only' };
  if (it.legendary && owned.includes(id)) return { error: 'already owned' };
  if (it.secret && !discovered.includes(id)) return { error: 'unknown item' };
  if (!it.parts) return { cost: it.cost, consumed: [], taxed: false };
  const pool = owned.map((x, i) => ({ x, i, used: false }));
  const resolve = (pid) => {
    const hit = pool.find((p) => !p.used && p.x === pid);
    if (hit) { hit.used = true; return 0; }
    const p = ITEMS[pid];
    if (p.tier === 's' || p.rare || p.legendary || p.component) return Infinity; // drop / outside-shop part must be owned
    return p.parts ? p.parts.reduce((s, q) => s + resolve(q), recipe(p)) : p.cost;
  };
  const recipe = (p) => { if (!p.recipeCost || p.secret) return p.recipeCost; const sc = pool.find((q) => !q.used && q.x === 'recipe-' + p.id); if (sc) { sc.used = true; return 0; } return p.recipeCost; };
  let cost = it.parts.reduce((s, q) => s + resolve(q), recipe(it));
  if (!Number.isFinite(cost)) return { error: 'needs a rare part (outside shop / drop)' };
  const consumed = pool.filter((p) => p.used).map((p) => p.i);
  const taxed = consumed.length === 0;
  if (taxed) cost += BUY_FINISHED_TAX;
  return { cost, consumed, taxed };
}
