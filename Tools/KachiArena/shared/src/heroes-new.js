// 10 NEW Kachi heroes (SPEC-ATTRIBUTES-SHOPS 3d, phase 1 design). NOT imported yet.
// Same shape as shared/src/heroes.js: stats/growth are LEVEL-1 TOTALS (heroes.js subtracts the attribute share
// when ATTRS is merged), so merge HEROES_NEW + ATTRS_NEW before the attribute loop runs.
// Engine flags marked NEW below do not exist yet in server/src/sim (phase 2 integration):
//   NEW kinds: 'formswap' (Kitsune D), 'bluescreen', 'cloudsync', 'gamble', 'firewall', 'copyult', 'rewind',
//   'botnet', 'defrag', 'clones', 'rgbphase' (supers), 'summon' (drones), 'wall', 'mark-recall', 'tether'.
//   NEW flags: heat (Overclocker), drones (Dronemaster), phases (RGB), copySlot (Clipboard), recallMark (Rewind).
// Supers use each PC-themed idea once (docs/STUDY-TRANSFORM-ULTIMATES.md C1-C10); 'time' stays Mage's Ctrl+Z Freeze.

export const HEROES_NEW = {
  // ---------------- STR (3) ----------------
  'kachi-firewall': {
    id: 'kachi-firewall', name: 'Kachi Firewall', role: 'strength',
    desc: 'Network-security knight with a hex-barrier tower shield. Blocks lanes, protects carries, punishes divers.',
    color: '#c8323c', model: 'kachi-firewall.glb',
    chain: { n: 3, bonus: 0.6, knock: 1.2 },
    stats: { hp: 790, mp: 270, mpRegen: 1.3, hpRegen: 3.6, speed: 7.0, attackRange: 2.1, attackDmg: 55, attackCd: 1.15, ias: 0, armor: 6, magicResist: 0.2 },
    growth: { hp: 78, mp: 16, attackDmg: 3.4, ias: 0.012, armor: 0.55 },
    passive: { type: 'frontBlock', name: 'Packet Filter', arc: 1.6, blockPct: 0.18,
      desc: 'Damage from enemies in front of her shield (90-degree arc) is reduced by 18%.' },
    abilities: {
      Q: { name: 'Port Block', kind: 'dash', targetType: 'line', mp: 55, dmgType: 'physical', cd: 10, range: 7, radius: 1.4, dmg: 90, dmgPerLvl: 11, speed: 30,
           durations: { stun: 0.6 }, desc: 'Shield-charge in a line; the first enemy hero is stopped and stunned 0.6s.' },
      W: { name: 'Hex Barrier', kind: 'ally', targetType: 'ally-or-self', mp: 65, cd: 14, range: 9, radius: 0, dmg: 0, shield: 140, shieldPerLvl: 19,
           durations: { shield: 4 }, desc: 'Throw a hex barrier onto an ally (or self); it absorbs damage. Taunts the next attacker of that ally to her for 1s.' },
      E: { name: 'Packet Inspection', kind: 'aoe', targetType: 'cone', mp: 50, dmgType: 'magic', cd: 9, range: 5, radius: 3.5, dmg: 80, dmgPerLvl: 10,
           durations: { slow: 1.5 }, slowPct: 0.3, desc: 'Scan a cone in front: damage and 30% slow; revealed for 3s.' },
      R: { name: 'Lockdown Protocol', kind: 'aoe', targetType: 'aoe-self', mp: 150, dmgType: 'magic', cd: 75, range: 0, radius: 5.5, dmg: 40, dmgPerLvl: 6,
           durations: { channel: 3.0, tick: 0.5 }, desc: 'Plant the shield: a hex dome (5.5) for 3s. Enemies inside are taunted to her every 1s; allies inside take 20% less damage.' },
    },
    awaken: { name: 'Android Aegis', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.1, armor: 1.15 },
      twist: { weapon: 'plasma hex tower-shield', bash: { every: 4, stun: 0.5, radius: 2.2, pct: 0.5 }, r3: { bashRadius: 3.2 } },
      skills: { W: { shieldAoE: 4, desc: 'Hex Barrier also covers allies within 4 units of the target.' } },
      desc: 'Android Kachi with a plasma tower-shield: every 4th hit is a shield bash (stun 0.5s, splash), Hex Barrier covers nearby allies.' },
  },
  'kachi-defrag': {
    id: 'kachi-defrag', name: 'Kachi Defrag', role: 'strength',
    desc: 'Big-hearted hammer heavy with a spinning hard-drive hammer. Groups enemies up and slams them.',
    color: '#9c1c2c', model: 'kachi-defrag.glb',
    chain: { n: 3, bonus: 0.7, knock: 2.0 },
    stats: { hp: 800, mp: 260, mpRegen: 1.2, hpRegen: 3.4, speed: 6.9, attackRange: 2.3, attackDmg: 62, attackCd: 1.25, ias: 0, armor: 4.5, magicResist: 0.15 },
    growth: { hp: 84, mp: 15, attackDmg: 4.4, ias: 0.012, armor: 0.45 },
    passive: { type: 'stackHit', name: 'Fragmented', stacks: 4, perStack: 0.04, dur: 4,
      desc: 'Her hits fragment an enemy (max 4 stacks, 4s): each stack makes them take +4% damage from her skills.' },
    abilities: {
      Q: { name: 'Sector Swing', kind: 'aoe', targetType: 'cone', mp: 45, dmgType: 'physical', cd: 7, range: 4, radius: 3.5, dmg: 100, dmgPerLvl: 13,
           desc: 'Wide hammer swing in a cone; applies 2 Fragmented stacks.' },
      W: { name: 'Disk Spin-Up', kind: 'self', targetType: 'self', mp: 60, cd: 15, range: 0, radius: 0, dmg: 0,
           durations: { buff: 4 }, desc: 'The hammer spins up: +30% move speed and +25% attack speed for 4s; the next hit slows 40%.' },
      E: { name: 'Seek Pull', kind: 'pull', targetType: 'aoe-point', mp: 70, dmgType: 'magic', cd: 13, range: 9, radius: 3, dmg: 60, dmgPerLvl: 8,
           pullTo: 1.5, desc: 'Magnetise a point: enemies within 3 are dragged to its centre.' },
      R: { name: 'Head Crash', kind: 'aoe', targetType: 'aoe-point', mp: 160, dmgType: 'physical', cd: 70, range: 8, radius: 4, dmg: 260, dmgPerLvl: 30,
           durations: { stun: 1.2 }, desc: 'Leap and crash the hammer down: damage and 1.2s stun; +12% per Fragmented stack.' },
    },
    awaken: { name: 'Android Defragmenter', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.15 },
      twist: { weapon: 'piston drive-hammer', quake: { every: 3, radius: 2.8, pct: 0.55, slow: 0.25 }, r3: { quakeRadius: 3.8 } },
      skills: { E: { radius: 4, desc: 'Seek Pull grabs from a wider area.' } },
      desc: 'Android Kachi with a piston drive-hammer: every 3rd hit is a slowing quake, wider Seek Pull.' },
  },
  'kachi-cloud': {
    id: 'kachi-cloud', name: 'Kachi Cloud', role: 'strength',
    desc: 'Cheerful field-medic with a cloud-server backpack and a tether-cable. Front-line support who links the team.',
    color: '#3cb4e6', model: 'kachi-cloud.glb',
    chain: { n: 3, bonus: 0.6, slow: 0.2 },
    stats: { hp: 760, mp: 300, mpRegen: 1.8, hpRegen: 3.4, speed: 7.2, attackRange: 2.2, attackDmg: 50, attackCd: 1.2, ias: 0, armor: 4.5, magicResist: 0.2 },
    growth: { hp: 74, mp: 22, attackDmg: 3.0, ias: 0.012, armor: 0.45 },
    passive: { type: 'allyRegen', name: 'Auto-Backup', radius: 6, regen: 2.5,
      desc: 'Allied heroes within 6 units regenerate +2.5 HP/s; doubled for allies below 30% HP.' },
    abilities: {
      Q: { name: 'Upload Link', kind: 'skillshot', targetType: 'unit-any', mp: 55, dmgType: 'magic', cd: 9, range: 9, radius: 0, dmg: 80, dmgPerLvl: 10,
           durations: { tether: 3 }, desc: 'Tether a unit for 3s. Ally: heals 25 HP/s. Enemy: damage over time and 20% slow; breaks beyond 11 range.' },
      W: { name: 'Data Burst', kind: 'aoe', targetType: 'aoe-self', mp: 60, dmgType: 'magic', cd: 11, range: 0, radius: 4, dmg: 85, dmgPerLvl: 11,
           desc: 'Burst of data around her: damages enemies, heals allies for 60% of it.' },
      E: { name: 'Sync Dash', kind: 'dash', targetType: 'unit-ally', mp: 50, cd: 12, range: 9, radius: 1, dmg: 0, speed: 35,
           desc: 'Dash to an ally; both gain +20% move speed for 2s.' },
      R: { name: 'Server Mirror', kind: 'ally', targetType: 'unit-ally', mp: 160, cd: 80, range: 10, radius: 0, dmg: 0, shield: 300, shieldPerLvl: 30,
           durations: { shield: 5 }, desc: 'Mirror an ally to the cloud: a big shield for 5s; if it breaks, the ally is healed for 30% of the shield.' },
    },
    awaken: { name: 'Android Datacenter Medic', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.05, armor: 1.1 },
      twist: { weapon: 'twin uplink cables', tetherAll: { n: 2, heal: 15 }, r3: { tetherN: 3 } },
      skills: { Q: { bounce: 1, desc: 'Upload Link forks to a second unit.' } },
      desc: 'Android Kachi with twin uplink cables: keeps 2 extra healing tethers on nearby allies, Upload Link forks.' },
  },

  // ---------------- AGI (4) ----------------
  'kachi-kitsune': {
    id: 'kachi-kitsune', name: 'Kachi Kitsune', role: 'agility',
    desc: 'Shrine-maiden techie who swaps between Kachi (charm-tag skirmisher) and a circuit-fur fox (pouncing assassin).',
    color: '#e04848', model: 'kachi-kitsune.glb', foxModel: 'kachi-kitsune-fox.glb',
    chain: { n: 4, bonus: 0.6, slow: 0.2, projSpeed: 30 },
    stats: { hp: 690, mp: 290, mpRegen: 1.6, hpRegen: 2.6, speed: 7.6, attackRange: 6, attackDmg: 52, attackCd: 1.05, ias: 0, armor: 3.5, magicResist: 0.2 },
    growth: { hp: 70, mp: 20, attackDmg: 4.4, ias: 0.025, armor: 0.35 },
    passive: { type: 'swapEmpower', name: 'Foxfire Weave', window: 3, bonus: 0.5,
      desc: 'The first attack or skill hit within 3s after a form swap deals +50% magic damage.' },
    abilities: { // HUMAN form (ranged, charm tags)
      Q: { name: 'Charm Tag', kind: 'skillshot', targetType: 'line', mp: 40, dmgType: 'magic', cd: 6, range: 13, radius: 0.9, dmg: 95, dmgPerLvl: 11, speed: 38,
           desc: 'Throw a circuit charm tag; the first enemy hit is marked 4s (fox Pounce on a marked target is free).' },
      W: { name: 'Shrine Ward', kind: 'aoe', targetType: 'aoe-point', mp: 55, dmgType: 'magic', cd: 12, range: 10, radius: 3, dmg: 60, dmgPerLvl: 8,
           durations: { zone: 3, tick: 0.5, slow: 1 }, slowPct: 0.25, desc: 'Plant a ward circle that slows and burns enemies for 3s.' },
      E: { name: 'Leaf Step', kind: 'blink', targetType: 'aoe-point', mp: 50, cd: 11, range: 7, radius: 0, dmg: 0,
           desc: 'Short blink in a swirl of leaves; leaves a decoy that lasts 1.5s.' },
      R: { name: 'Nine-Tail Cache', kind: 'aoe', targetType: 'aoe-self', mp: 150, dmgType: 'magic', cd: 70, range: 0, radius: 6, dmg: 45, dmgPerLvl: 6,
           durations: { zone: 4.5, tick: 0.5 }, desc: 'Nine foxfire tails orbit her for 4.5s, hitting enemies they pass; usable in both forms.' },
    },
    // D: FORM SWAP instead of Android. Short cd, no duration, cooldowns keep running in both forms (NEW kind 'formswap').
    awaken: { name: 'Kitsune Form', kind: 'formswap', swapCd: 5, cd: 5, mp: 0, unlockLevel: 1, invulnerable: false, swapFx: 'foxfire-puff',
      stats: { speed: 1.12, attackRange: 0.35, attackDmg: 1.1, attackCd: 0.9 }, // fox = melee (range x0.35 ~2.1)
      foxAbilities: {
        Q: { name: 'Foxfire Pounce', kind: 'dash', targetType: 'unit-enemy', mp: 40, dmgType: 'magic', cd: 7, range: 7, radius: 1.2, dmg: 105, dmgPerLvl: 13, speed: 45,
             desc: 'Pounce on an enemy. Free and +30% on a Charm-Tagged target.' },
        W: { name: 'Mirage Tails', kind: 'self', targetType: 'self', mp: 50, cd: 13, range: 0, radius: 0, dmg: 0, durations: { evade: 2 },
             desc: 'Tails split into illusions: 40% evasion for 2s and a burst of speed.' },
        E: { name: 'Fang Rend', kind: 'aoe', targetType: 'cone', mp: 45, dmgType: 'physical', cd: 8, range: 3, radius: 2.8, dmg: 90, dmgPerLvl: 12,
             desc: 'Claw swipe in a short cone; heals 20% of damage.' },
      },
      desc: 'Swap between human Kachi (ranged charm tags) and the fox (melee pounce assassin). 5s swap cooldown; each skill keeps its own cooldown so you weave sets.' },
  },
  'kachi-overclocker': {
    id: 'kachi-overclocker', name: 'Kachi Overclocker', role: 'agility',
    desc: 'Reckless speed-demon with twin heat-sink tonfas. Builds heat to hit faster; vents it as explosions.',
    color: '#ff4a3c', model: 'kachi-overclocker.glb',
    chain: { n: 5, bonus: 0.5, knock: 0.8 },
    stats: { hp: 700, mp: 260, mpRegen: 1.3, hpRegen: 2.8, speed: 7.7, attackRange: 2.0, attackDmg: 50, attackCd: 0.95, ias: 0, armor: 4, magicResist: 0.15 },
    growth: { hp: 72, mp: 16, attackDmg: 4.2, ias: 0.03, armor: 0.4 },
    passive: { type: 'heat', name: 'Thermal Throttle', perHit: 8, max: 100, iasAtMax: 0.4, decay: 10,
      desc: 'Each hit adds 8 Heat (max 100, -10/s out of combat). +0.4% attack speed per Heat; at 100 Heat she burns 1% max HP/s.' },
    abilities: {
      Q: { name: 'Turbo Jab', kind: 'dash', targetType: 'line', mp: 40, dmgType: 'physical', cd: 6, range: 6, radius: 1.1, dmg: 85, dmgPerLvl: 11, speed: 42,
           desc: 'Dash-jab through a line; +20 Heat.' },
      W: { name: 'Vent', kind: 'aoe', targetType: 'aoe-self', mp: 50, dmgType: 'magic', cd: 10, range: 0, radius: 3.5, dmg: 50, dmgPerLvl: 6,
           desc: 'Dump all Heat as a burst: +1.5 damage per Heat. Resets Heat to 0.' },
      E: { name: 'Thermal Paste Slide', kind: 'dash', targetType: 'line', mp: 45, cd: 11, range: 8, radius: 1, dmg: 0, speed: 38,
           durations: { slow: 1.5 }, slowPct: 0.3, desc: 'Slide along a line leaving a slick trail that slows enemies.' },
      R: { name: 'Liquid Nitrogen', kind: 'self', targetType: 'self', mp: 120, cd: 60, range: 0, radius: 0, dmg: 0,
           durations: { buff: 6 }, desc: 'For 6s Heat never burns her and is locked at max; her hits splash 40% around the target.' },
    },
    awaken: { name: 'Android Overclock', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.05 },
      twist: { weapon: 'turbine tonfas', flurry: { every: 5, hits: 3, pct: 0.35 }, r3: { flurryHits: 5 } },
      skills: { W: { dmgMult: 1.3, radius: 4.5, desc: 'Vent explodes wider and harder.' } },
      desc: 'Android Kachi with turbine tonfas: every 5th hit becomes a 3-hit flurry, bigger Vent.' },
  },
  'kachi-rewind': {
    id: 'kachi-rewind', name: 'Kachi Rewind', role: 'agility',
    desc: 'Cocky streamer-skater on hover inline skates with a fibre-cable whip. Dives, rewinds out, does it again.',
    color: '#3a64d8', model: 'kachi-rewind.glb',
    chain: { n: 4, bonus: 0.6, slow: 0.25 },
    stats: { hp: 680, mp: 270, mpRegen: 1.5, hpRegen: 2.5, speed: 8.0, attackRange: 3.0, attackDmg: 54, attackCd: 1.0, ias: 0, armor: 3.5, magicResist: 0.15 },
    growth: { hp: 68, mp: 18, attackDmg: 4.6, ias: 0.028, armor: 0.35 },
    passive: { type: 'momentum', name: 'Frame Skip', perUnit: 0.012, max: 0.3,
      desc: 'Her next attack deals +1.2% damage per unit she moved in the last 2s (max +30%).' },
    abilities: {
      Q: { name: 'Cable Lash', kind: 'skillshot', targetType: 'line', mp: 40, dmgType: 'physical', cd: 5, range: 8, radius: 1.0, dmg: 90, dmgPerLvl: 12, speed: 50,
           desc: 'Whip-crack in a line; hits every enemy in it.' },
      W: { name: 'Save State', kind: 'self', targetType: 'self', mp: 55, cd: 14, range: 0, radius: 0, dmg: 0, recallMark: 3,
           desc: 'Drop a save point; recast within 3s to snap back to it, cleansing slows.' },
      E: { name: 'Grind Rail', kind: 'dash', targetType: 'line', mp: 45, dmgType: 'physical', cd: 10, range: 9, radius: 1.2, dmg: 60, dmgPerLvl: 8, speed: 45,
           desc: 'Skate along a light rail, knocking enemies aside.' },
      R: { name: 'Speedrun', kind: 'dash', targetType: 'unit-enemy', mp: 140, dmgType: 'physical', cd: 65, range: 10, radius: 1.5, dmg: 70, dmgPerLvl: 9,
           durations: { channel: 1.8 }, desc: 'Skate-dash through the target 5 times in 1.8s (other enemies near take 50%).' },
    },
    awaken: { name: 'Android Speedrunner', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.05, speed: 1.1 },
      twist: { weapon: 'mag-lev skates + plasma whip', afterimage: { every: 3, pct: 0.4 }, r3: { afterimagePct: 0.6 } },
      skills: { W: { recallMark: 5, desc: 'Save State lasts 5s.' } },
      desc: 'Android Kachi on mag-lev skates: every 3rd hit leaves an afterimage that repeats it, longer Save State.' },
  },
  'kachi-rgb': {
    id: 'kachi-rgb', name: 'Kachi RGB', role: 'agility',
    desc: 'Stage-idol dancer with twin light-chakram rings that cycle colours. Rhythm fighter who changes stance mid-fight.',
    color: '#ff3c78', model: 'kachi-rgb.glb',
    chain: { n: 4, bonus: 0.6, slow: 0.25, projSpeed: 32 },
    stats: { hp: 670, mp: 290, mpRegen: 1.7, hpRegen: 2.4, speed: 7.5, attackRange: 7.5, attackDmg: 50, attackCd: 1.1, ias: 0, armor: 3, magicResist: 0.2 },
    growth: { hp: 66, mp: 20, attackDmg: 4.2, ias: 0.026, armor: 0.3 },
    passive: { type: 'rhythm', name: 'On Beat', every: 3, bonus: 0.35,
      desc: 'Every 3rd hit lands on the beat: +35% damage and the next skill costs 20% less mana.' },
    abilities: {
      Q: { name: 'Ring Throw', kind: 'skillshot', targetType: 'line', mp: 40, dmgType: 'physical', cd: 6, range: 12, radius: 1.0, dmg: 90, dmgPerLvl: 11, speed: 34,
           desc: 'Throw a chakram that flies out and returns, hitting enemies both ways.' },
      W: { name: 'Spotlight', kind: 'aoe', targetType: 'aoe-point', mp: 60, dmgType: 'magic', cd: 12, range: 11, radius: 3, dmg: 70, dmgPerLvl: 9,
           durations: { stun: 0.8 }, desc: 'A spotlight lands after 0.6s; enemies inside are dazzled (stun 0.8s).' },
      E: { name: 'Stage Dive', kind: 'dash', targetType: 'line', mp: 50, cd: 10, range: 8, radius: 1.2, dmg: 55, dmgPerLvl: 7, speed: 40,
           desc: 'Cartwheel dash; the next Ring Throw within 2s throws two rings.' },
      R: { name: 'Encore', kind: 'aoe', targetType: 'aoe-self', mp: 150, dmgType: 'magic', cd: 70, range: 0, radius: 5.5, dmg: 50, dmgPerLvl: 7,
           durations: { channel: 2.5, tick: 0.5, slow: 1 }, slowPct: 0.3, desc: 'Dance routine: rings orbit wide for 2.5s, hitting and slowing everything; she can move at half speed.' },
    },
    awaken: { name: 'Android Idol', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.05 },
      twist: { weapon: 'holo light-chakrams', bounce: { n: 1, radius: 5, pct: 0.5 }, r3: { bounceN: 2 } },
      skills: { Q: { dmgMult: 1.2, desc: 'Ring Throw is bigger and harder.' } },
      desc: 'Android Kachi with holo light-chakrams: basics bounce to a second enemy, bigger Ring Throw.' },
  },

  // ---------------- INT (3) ----------------
  'kachi-sysadmin': {
    id: 'kachi-sysadmin', name: 'Kachi Sysadmin', role: 'intelligence',
    desc: 'Strict, no-nonsense system admin with a keycap command-rod. Locks down enemies with permissions and crashes.',
    color: '#2878c8', model: 'kachi-sysadmin.glb',
    chain: { n: 3, bonus: 0.6, slow: 0.25, projSpeed: 26 },
    stats: { hp: 640, mp: 340, mpRegen: 2.4, hpRegen: 2.2, speed: 7.1, attackRange: 9, attackDmg: 44, attackCd: 1.25, ias: 0, armor: 3, magicResist: 0.3 },
    growth: { hp: 56, mp: 32, attackDmg: 3.3, ias: 0.01, armor: 0.3 },
    passive: { type: 'silenceAmp', name: 'Admin Rights', bonus: 0.2,
      desc: 'Enemies that are silenced or stunned take +20% magic damage from her.' },
    abilities: {
      Q: { name: 'Ping Flood', kind: 'skillshot', targetType: 'line', mp: 45, dmgType: 'magic', cd: 6, range: 14, radius: 1.1, dmg: 100, dmgPerLvl: 11, speed: 36,
           desc: 'A stream of packets in a line; hits the first enemy and burns 20 mana.' },
      W: { name: 'Permission Denied', kind: 'skillshot', targetType: 'unit-enemy', mp: 70, dmgType: 'magic', cd: 13, range: 10, radius: 0, dmg: 60, dmgPerLvl: 8,
           durations: { silence: 2 }, desc: 'Revoke an enemy\'s rights: silence 2s.' },
      E: { name: 'Patch Deploy', kind: 'ally', targetType: 'ally-or-self', mp: 60, cd: 12, range: 10, radius: 0, dmg: 0, shield: 110, shieldPerLvl: 15,
           durations: { shield: 3 }, desc: 'Patch an ally: shield and removes one slow/silence.' },
      R: { name: 'Forced Restart', kind: 'aoe', targetType: 'aoe-point', mp: 180, dmgType: 'magic', cd: 75, range: 13, radius: 4.5, dmg: 240, dmgPerLvl: 28,
           durations: { stun: 1.5 }, desc: 'A 1s countdown ring, then everything inside is restarted: damage and 1.5s stun.' },
    },
    awaken: { name: 'Android Root Access', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.05 },
      twist: { weapon: 'holo command-rod', silenceHit: { every: 4, dur: 0.8 }, r3: { silenceDur: 1.2 } },
      skills: { W: { radius: 3, desc: 'Permission Denied silences everyone within 3 of the target.' } },
      desc: 'Android Kachi with a holo command-rod: every 4th basic silences 0.8s, Permission Denied becomes an area silence.' },
  },
  'kachi-clipboard': {
    id: 'kachi-clipboard', name: 'Kachi Clipboard', role: 'intelligence',
    desc: 'Mischievous prankster artist with a holo-tablet and giant stylus. Copies, pastes and rearranges the fight.',
    color: '#7a5cff', model: 'kachi-clipboard.glb',
    chain: { n: 3, bonus: 0.6, slow: 0.2, projSpeed: 28 },
    stats: { hp: 630, mp: 330, mpRegen: 2.3, hpRegen: 2.2, speed: 7.2, attackRange: 8.5, attackDmg: 43, attackCd: 1.25, ias: 0, armor: 3, magicResist: 0.25 },
    growth: { hp: 54, mp: 30, attackDmg: 3.2, ias: 0.012, armor: 0.3 },
    passive: { type: 'echoCast', name: 'Clipboard History', chance: 0.2, pct: 0.4,
      desc: '20% chance that her Q or W is pasted again 0.5s later for 40% damage.' },
    abilities: {
      Q: { name: 'Sketch Bolt', kind: 'skillshot', targetType: 'line', mp: 45, dmgType: 'magic', cd: 5.5, range: 14, radius: 1.0, dmg: 100, dmgPerLvl: 11, speed: 36,
           desc: 'Draw a stylus stroke that flies in a line; hits the first enemy.' },
      W: { name: 'Cut and Paste', kind: 'pull', targetType: 'unit-enemy', mp: 75, dmgType: 'magic', cd: 15, range: 9, radius: 0, dmg: 70, dmgPerLvl: 9,
           durations: { stun: 0.4 }, desc: 'Cut an enemy out of place and paste them 4 units toward her.' },
      E: { name: 'Undo Shape', kind: 'ally', targetType: 'ally-or-self', mp: 60, cd: 13, range: 10, radius: 0, dmg: 0, healPct: 0.6,
           desc: 'Restore an ally (or self) by 60% of the damage they took in the last 2s.' },
      R: { name: 'Layer Swap', kind: 'blink', targetType: 'unit-any', mp: 150, dmgType: 'magic', cd: 60, range: 12, radius: 3, dmg: 150, dmgPerLvl: 18,
           desc: 'Swap places with any hero; enemies near both spots take damage.' },
    },
    awaken: { name: 'Android Artist', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.05 },
      twist: { weapon: 'holo drawing-tablet', ink: { chain: 2, pct: 0.45 }, r3: { inkChain: 3 } },
      skills: { Q: { twin: 2, desc: 'Sketch Bolt draws two strokes.' } },
      desc: 'Android Kachi with a holo drawing-tablet: basics leave ink that chains to 2 enemies, double Sketch Bolt.' },
  },
  'kachi-dronemaster': {
    id: 'kachi-dronemaster', name: 'Kachi Dronemaster', role: 'intelligence',
    desc: 'Proud little commander with a drone-controller gauntlet and three mini drone-Kachis. Summoner and pusher.',
    color: '#28c8a0', model: 'kachi-dronemaster.glb',
    chain: { n: 3, bonus: 0.6, slow: 0.2, projSpeed: 25 },
    stats: { hp: 650, mp: 330, mpRegen: 2.2, hpRegen: 2.3, speed: 7.1, attackRange: 8, attackDmg: 42, attackCd: 1.3, ias: 0, armor: 3, magicResist: 0.25 },
    growth: { hp: 58, mp: 28, attackDmg: 3.1, ias: 0.01, armor: 0.3 },
    passive: { type: 'drones', name: 'Wingmates', n: 2, dmg: 10, perLvl: 1.5,
      desc: '2 mini drones orbit her and shoot whatever she attacks for 10 (+1.5/level) magic damage.' },
    abilities: {
      Q: { name: 'Drone Strike', kind: 'skillshot', targetType: 'unit-enemy', mp: 45, dmgType: 'magic', cd: 6, range: 11, radius: 1.5, dmg: 95, dmgPerLvl: 11, speed: 30,
           desc: 'Send a drone to dive an enemy, exploding on impact.' },
      W: { name: 'Recon Drone', kind: 'summon', targetType: 'aoe-point', mp: 50, cd: 16, range: 14, radius: 8, dmg: 0,
           durations: { zone: 8 }, desc: 'Park a scout drone that gives vision (radius 8) for 8s and reveals invisible enemies.' },
      E: { name: 'Shield Swarm', kind: 'ally', targetType: 'ally-or-self', mp: 60, cd: 13, range: 9, radius: 0, dmg: 0, shield: 120, shieldPerLvl: 16,
           durations: { shield: 4 }, desc: 'Drones circle an ally forming a shield; when it ends they zap nearby enemies.' },
      R: { name: 'Carpet Bomb', kind: 'aoe', targetType: 'line', mp: 170, dmgType: 'magic', cd: 70, range: 16, radius: 2.5, dmg: 220, dmgPerLvl: 25,
           desc: 'Drone squadron bombs a long line after 0.8s.' },
    },
    awaken: { name: 'Android Command Core', duration: 20, cd: 110, mp: 150, stats: { attackDmg: 1.05 },
      twist: { weapon: 'drone carrier pack', drones: { n: 4 }, r3: { droneN: 6 } },
      skills: { Q: { bounce: 1, desc: 'Drone Strike splits into a second dive.' } },
      desc: 'Android Kachi with a drone-carrier pack: 4 Wingmates instead of 2, Drone Strike splits.' },
  },
};

// SECRET SUPER ULTIMATES (F, level 18). One PC-themed idea each.
export const SUPERS_NEW = {
  'kachi-sysadmin': { name: 'Blue Screen of Doom', kind: 'bluescreen', targetType: 'aoe-point', dmgType: 'magic', mp: 280, cd: 170, range: 14, radius: 5, dmg: 320, dmgPerLvl: 0,
    durations: { silence: 2 }, hudGlitch: true, desc: 'The area crashes: enemies inside are silenced and their HUD glitches for 2s, then the reboot burst deals 320 magic damage.' },
  'kachi-cloud': { name: 'Cloud Sync', kind: 'cloudsync', targetType: 'self', dmgType: 'magic', mp: 250, cd: 160, range: 14, radius: 14, dmg: 0, dmgPerLvl: 0,
    links: 3, durations: { link: 6 }, desc: 'Links her and up to 3 allies within 14: damage taken is shared evenly and every heal is copied to all of them for 6s.' },
  'kachi-overclocker': { name: 'Overclock Gamble', kind: 'gamble', targetType: 'self', dmgType: 'magic', mp: 220, cd: 150, range: 0, radius: 5, dmg: 60, dmgPerLvl: 0,
    durations: { buff: 8 }, ias: 0.6, heatDps: 0.03, desc: '+60% attack speed for 8s but she takes 3% max HP/s heat; recast to vent early: AoE explosion of 60 + all heat damage taken.' },
  'kachi-firewall': { name: 'Firewall Wall', kind: 'firewall', targetType: 'line', dmgType: 'magic', mp: 260, cd: 165, range: 14, radius: 1.2, dmg: 90, dmgPerLvl: 0,
    length: 12, durations: { zone: 7, slow: 2 }, slowPct: 0.5, allyProjBonus: 0.25,
    desc: 'Draws a 12-unit burning wall for 7s: enemies crossing take 90 magic and are slowed 50%; ally projectiles through it deal +25%.' },
  'kachi-clipboard': { name: 'Ctrl+C / Ctrl+V', kind: 'copyult', targetType: 'self', dmgType: 'magic', mp: 230, cd: 150, range: 18, radius: 0, dmg: 0, dmgPerLvl: 0,
    copyWindow: 15, copyPower: 0.7, desc: 'Copies the last R or F cast by an enemy hero within 18; for 15s she can paste it once at 70% power.' },
  'kachi-rewind': { name: 'Latency Rewind', kind: 'rewind', targetType: 'self', dmgType: 'true', mp: 200, cd: 140, range: 0, radius: 3, dmg: 150, dmgPerLvl: 0,
    durations: { mark: 4 }, desc: 'Marks herself; after 4s (or on recast) she rewinds to the mark with the HP and mana she had then, dealing 150 true damage where she lands.' },
  'kachi-dronemaster': { name: 'Botnet Swarm', kind: 'botnet', targetType: 'self', dmgType: 'magic', mp: 280, cd: 170, range: 16, radius: 16, dmg: 45, dmgPerLvl: 0,
    drones: 6, durations: { swarm: 8 }, spawnOnKill: 1, desc: 'Launches 6 mini drone-Kachis for 8s that dive the lowest-HP enemy in 16; each kill spawns another drone.' },
  'kachi-defrag': { name: 'Defrag', kind: 'defrag', targetType: 'aoe-point', dmgType: 'physical', mp: 260, cd: 165, range: 10, radius: 7, dmg: 340, dmgPerLvl: 0,
    durations: { stun: 1.0 }, gridDelay: 0.8, desc: 'Pulls every enemy within 7 into a tight grid (0.8s), then slams it: 340 damage and a 1s stun.' },
  'kachi-kitsune': { name: 'Dual Monitor', kind: 'clones', targetType: 'self', dmgType: 'magic', mp: 240, cd: 160, range: 0, radius: 0, dmg: 0, dmgPerLvl: 0,
    durations: { clone: 6 }, cloneDmg: 0.6, desc: 'Splits into two Kachis (one in each form) for 6s; both cast skills at 60% damage; the real one is revealed when hit.' },
  'kachi-rgb': { name: 'RGB Overdrive', kind: 'rgbphase', targetType: 'self', dmgType: 'magic', mp: 230, cd: 150, range: 0, radius: 6, dmg: 0, dmgPerLvl: 0,
    durations: { buff: 10, phase: 1.5 }, phases: { red: { dmg: 0.35 }, blue: { armor: 12 }, cyan: { heal: 40, radius: 6 } },
    desc: '10s of cycling phases every 1.5s: Red +35% damage, Blue +12 armor, Cyan heals allies within 6 for 40/s. Recast to lock the current phase.' },
};
for (const [id, sp] of Object.entries(SUPERS_NEW)) HEROES_NEW[id].super = sp;

// primary + base [str, agi, int] + gain per level. New 10 = 3 STR / 4 AGI / 3 INT (16 total = 5 / 6 / 5).
export const ATTRS_NEW = {
  'kachi-firewall':    { primary: 'str', base: [24, 15, 16], gain: [2.9, 1.4, 1.5] },
  'kachi-defrag':      { primary: 'str', base: [25, 14, 14], gain: [3.0, 1.3, 1.3] },
  'kachi-cloud':       { primary: 'str', base: [22, 14, 19], gain: [2.6, 1.3, 2.0] },
  'kachi-kitsune':     { primary: 'agi', base: [17, 23, 18], gain: [1.7, 2.7, 1.8] },
  'kachi-overclocker': { primary: 'agi', base: [19, 23, 14], gain: [2.1, 3.0, 1.1] },
  'kachi-rewind':      { primary: 'agi', base: [17, 25, 15], gain: [1.8, 2.9, 1.4] },
  'kachi-rgb':         { primary: 'agi', base: [16, 22, 18], gain: [1.6, 2.6, 1.9] },
  'kachi-sysadmin':    { primary: 'int', base: [16, 14, 25], gain: [1.6, 1.2, 3.0] },
  'kachi-clipboard':   { primary: 'int', base: [16, 16, 24], gain: [1.5, 1.5, 2.8] },
  'kachi-dronemaster': { primary: 'int', base: [17, 15, 23], gain: [1.8, 1.3, 2.7] },
};

// [castTime ms, impactMs] per slot (docs/SKILL-ACTIONS.md).
export const CAST_TIMING_NEW = {
  'kachi-firewall':    { F: [1100, 600], Q: [200, 100], W: [250, 150], E: [350, 200], R: [700, 400] },
  'kachi-defrag':      { F: [1400, 800], Q: [450, 300], W: [0, 0],     E: [400, 300], R: [900, 650] },
  'kachi-cloud':       { F: [900, 500],  Q: [250, 150], W: [350, 200], E: [120, 60],  R: [500, 300] },
  'kachi-kitsune':     { F: [800, 400],  Q: [250, 150], W: [300, 200], E: [100, 50],  R: [500, 300] },
  'kachi-overclocker': { F: [600, 300],  Q: [120, 60],  W: [300, 150], E: [100, 50],  R: [400, 200] },
  'kachi-rewind':      { F: [500, 200],  Q: [250, 150], W: [0, 0],     E: [120, 60],  R: [300, 150] },
  'kachi-rgb':         { F: [800, 400],  Q: [300, 200], W: [400, 600], E: [150, 80],  R: [500, 300] },
  'kachi-sysadmin':    { F: [1300, 900], Q: [300, 200], W: [250, 150], E: [250, 150], R: [800, 1000] },
  'kachi-clipboard':   { F: [700, 300],  Q: [300, 200], W: [400, 250], E: [250, 150], R: [600, 400] },
  'kachi-dronemaster': { F: [1200, 700], Q: [300, 200], W: [350, 250], E: [250, 150], R: [700, 800] },
};

// Evolved forms (rank 4). Existing engine flags where possible; NEW ones listed at top.
export const EVOS_NEW = {
  'kachi-firewall':    { Q: { name: 'Port Slam', pierce: true, desc: 'Charge stuns every enemy hero in the line.' },
                         W: { name: 'Hex Mesh', shieldAoE: 5, desc: 'Barrier also shields allies within 5 of the target.' },
                         E: { name: 'Deep Inspection', rootOnce: 0.8, desc: 'Scan roots the first enemy hero for 0.8s.' } },
  'kachi-defrag':      { Q: { name: 'Full Sector Sweep', radius: 4.5, arc: 6.28, desc: 'Swing becomes a full 360 spin.' },
                         W: { name: 'RAID Spin', durations: { buff: 6 }, desc: 'Spin-up lasts 6s and every 3rd hit slows.' },
                         E: { name: 'Magnet Seek', stunAll: 0.5, desc: 'Pulled enemies are stunned 0.5s.' } },
  'kachi-cloud':       { Q: { name: 'Multi-Upload', bounce: 1, desc: 'Link forks to a second unit.' },
                         W: { name: 'Data Fountain', healPct: 0.8, desc: 'Heals allies for 80% of damage dealt.' },
                         E: { name: 'Sync Shield', shield: 120, desc: 'Both she and the ally get a 120 shield.' } },
  'kachi-kitsune':     { Q: { name: 'Twin Charm', twin: 2, desc: 'Throws two charm tags in a narrow fan.' },
                         W: { name: 'Shrine Seal', rootOnce: 1.0, desc: 'Ward roots enemies on its first tick.' },
                         E: { name: 'Leaf Trick', resetSlot: 'Q', desc: 'Leaf Step refreshes Charm Tag.' },
                         foxQ: { name: 'Foxfire Frenzy', resetOnKill: true, desc: 'Pounce resets on a hero kill.' } },
  'kachi-overclocker': { Q: { name: 'Turbo Combo', resetOnKill: true, desc: 'Turbo Jab resets on a kill.' },
                         W: { name: 'Thermal Runaway', stunAll: 0.5, desc: 'Vent at 60+ Heat stuns 0.5s.' },
                         E: { name: 'Coolant Trail', durations: { slow: 2.5 }, slowPct: 0.45, desc: 'Trail slows harder and longer.' } },
  'kachi-rewind':      { Q: { name: 'Double Lash', twin: 2, desc: 'Lash cracks twice.' },
                         W: { name: 'Quick Save', healPct: 0.5, desc: 'Snapping back heals 50% of the HP lost since the save.' },
                         E: { name: 'Rail Loop', resetSlot: 'Q', desc: 'Grind Rail refreshes Cable Lash.' } },
  'kachi-rgb':         { Q: { name: 'Prism Rings', bounce: 2, desc: 'Ring bounces to 2 more enemies.' },
                         W: { name: 'Stage Lights', twin: 3, desc: 'Three spotlights in a row.' },
                         E: { name: 'Crowd Surf', blinkStrike: { dmg: 90, radius: 2.5, dmgType: 'magic' }, desc: 'Landing bursts magic damage.' } },
  'kachi-sysadmin':    { Q: { name: 'DDoS', pierce: true, desc: 'Packets pierce every enemy in the line.' },
                         W: { name: 'Account Locked', silence: 3, desc: 'Silence lasts 3s and also disarms 1s.' },
                         E: { name: 'Hotfix', shieldAoE: 5, desc: 'Patch also shields allies within 5.' } },
  'kachi-clipboard':   { Q: { name: 'Brush Storm', bounce: 2, desc: 'Stroke bounces to 2 more enemies.' },
                         W: { name: 'Cut and Drop', stunRiposte: 1.0, desc: 'Pasted enemy is stunned 1s.' },
                         E: { name: 'Version History', healPct: 0.9, desc: 'Restores 90% of recent damage.' } },
  'kachi-dronemaster': { Q: { name: 'Drone Barrage', twin: 3, desc: 'Three drones dive.' },
                         W: { name: 'Sentry Drone', dmg: 25, desc: 'Scout drone also shoots enemies in vision.' },
                         E: { name: 'Repair Swarm', healPct: 0.5, desc: 'Also heals for half the shield.' } },
};
for (const [id, ev] of Object.entries(EVOS_NEW)) for (const [sl, e] of Object.entries(ev)) {
  if (sl.startsWith('fox')) { const fa = HEROES_NEW[id].awaken.foxAbilities?.[sl.slice(3)]; if (fa) fa.evo = e; }
  else HEROES_NEW[id].abilities[sl].evo = e;
}

// Combo web (same rules as heroes.js COMBOS; TEAM combo is added on merge).
export const COMBOS_NEW = {
  'kachi-firewall':    { E: [{ name: 'SHIELD SCAN', after: 'Q', window: 3, bonus: 0.4, desc: 'Q charge stun, then E scan: +40%' }],
                         R: [{ name: 'LOCKDOWN', vsSlowed: true, bonus: 0.25, desc: 'R ticks on slowed enemies: +25%' }] },
  'kachi-defrag':      { R: [{ name: 'FULL DEFRAG', after: 'E', window: 3, bonus: 0.4, desc: 'E pull, then R crash: +40%' }],
                         Q: [{ name: 'SPUN SWING', afterSelf: 'W', window: 4, bonus: 0.3, desc: 'W spin-up, then Q: +30%' }] },
  'kachi-cloud':       { W: [{ name: 'LINKED BURST', after: 'Q', window: 3, bonus: 0.35, desc: 'Q tether an enemy, then W: +35%' }],
                         R: [{ name: 'HOT SWAP', afterSelf: 'E', window: 2, bonus: 0.3, desc: 'E dash to an ally, then R on them: +30% shield' }] },
  'kachi-kitsune':     { foxQ: [{ name: 'TAG POUNCE', after: 'Q', window: 4, bonus: 0.3, desc: 'Q tag, swap, fox Q pounce: free and +30%' }],
                         W: [{ name: 'SEALED', vsSlowed: true, bonus: 0.25, desc: 'W ward on slowed enemies: +25%' }],
                         R: [{ name: 'NINE-TAIL WEAVE', afterSelf: 'D', window: 2, bonus: 0.3, desc: 'Swap form, then R within 2s: +30%' }] },
  'kachi-overclocker': { W: [{ name: 'REDLINE VENT', afterSelf: 'Q', window: 2, bonus: 0.35, desc: 'Q jab, then W vent within 2s: +35%' }],
                         Q: [{ name: 'SLIP JAB', vsSlowed: true, bonus: 0.3, desc: 'Q on an enemy slowed by E trail: +30%' }] },
  'kachi-rewind':      { Q: [{ name: 'RAIL LASH', afterSelf: 'E', window: 2, bonus: 0.4, desc: 'E grind, then Q lash: +40%' }],
                         R: [{ name: 'ANY% RUN', marked: true, window: 4, bonus: 0.3, desc: 'R on an enemy hit by her Q/E in 4s: +30%' }] },
  'kachi-rgb':         { Q: [{ name: 'DOUBLE RING', afterSelf: 'E', window: 2, bonus: 0.3, desc: 'E dive, then Q: two rings, +30%' }],
                         R: [{ name: 'SPOTLIGHT ENCORE', vsStunned: true, bonus: 0.4, desc: 'R on spotlight-stunned enemies: +40%' }] },
  'kachi-sysadmin':    { Q: [{ name: 'LOCKED PING', vsSilenced: true, bonus: 0.35, desc: 'W silence, then Q: +35%' }],
                         R: [{ name: 'HARD REBOOT', after: 'W', window: 3, bonus: 0.3, desc: 'W silence, then R: +30%' }] },
  'kachi-clipboard':   { Q: [{ name: 'PASTE SHOT', after: 'W', window: 2, bonus: 0.4, desc: 'W paste, then Q: +40%' }],
                         R: [{ name: 'LAYER BURST', marked: true, window: 4, bonus: 0.3, desc: 'R swap onto an enemy hit by her Q/W in 4s: +30%' }] },
  'kachi-dronemaster': { Q: [{ name: 'SPOTTED', after: 'W', window: 8, bonus: 0.25, desc: 'Q on an enemy revealed by W drone: +25%' }],
                         R: [{ name: 'TARGET LOCK', after: 'Q', window: 3, bonus: 0.35, desc: 'Q dive, then R carpet bomb: +35%' }] },
};

// Status effects per skill (shared status engine).
export const SKILL_STATUS_NEW = {
  'kachi-firewall':    { R: { ccImmune: true, note: 'unstoppable while planted' }, E: { note: 'reveals 3s' } },
  'kachi-defrag':      { W: { note: '+30% MS, +25% AS' }, R: { shred: { amt: 3, dur: 4 }, note: '-3 armor for 4s' } },
  'kachi-cloud':       { W: { hot: { rate: 8, dur: 3 }, note: 'allies +8 HP/s for 3s' }, E: { cleanse: true, note: 'cleanses the ally' } },
  'kachi-kitsune':     { E: { invis: 0.5, note: 'invisible 0.5s while the decoy lives' }, foxW: { evade: { pct: 0.4, dur: 2 }, note: '40% evasion 2s' } },
  'kachi-overclocker': { Q: { spellVamp: 0.12, note: '12% spell vamp' }, R: { ccImmune: true, note: 'CC immune 6s' } },
  'kachi-rewind':      { W: { cleanse: true, note: 'snapback cleanses slows' }, R: { ccImmune: true, note: 'unstoppable during Speedrun' } },
  'kachi-rgb':         { E: { evade: { pct: 0.4, dur: 1.5 }, note: '40% evasion 1.5s' }, Q: { shred: { amt: 2, dur: 3 }, note: '-2 armor 3s' } },
  'kachi-sysadmin':    { Q: { manaBurn: 20, note: 'burns 20 mana' }, E: { cleanse: true, note: 'removes one slow/silence' } },
  'kachi-clipboard':   { E: { cleanse: true, note: 'removes stuns too' }, R: { note: 'swap breaks channels' } },
  'kachi-dronemaster': { W: { note: 'reveals invisible 8s' }, R: { shred: { amt: 2, dur: 4 }, note: '-2 armor for 4s' } },
};
for (const [id, m] of Object.entries(SKILL_STATUS_NEW)) for (const [sl, st] of Object.entries(m)) {
  const { note, ...v } = st;
  const ab = sl.startsWith('fox') ? HEROES_NEW[id].awaken.foxAbilities?.[sl.slice(3)] : HEROES_NEW[id].abilities[sl];
  if (ab) Object.assign(ab, v, { statusNote: note });
}

// Basic-attack timing (WC3 point/backswing ms).
export const ATTACK_TIMING_NEW = {
  'kachi-firewall':    { point: 350, back: 300 },
  'kachi-defrag':      { point: 420, back: 330 },
  'kachi-cloud':       { point: 330, back: 270 },
  'kachi-kitsune':     { point: 280, back: 220, fox: { point: 200, back: 180 } },
  'kachi-overclocker': { point: 220, back: 180 },
  'kachi-rewind':      { point: 260, back: 220 },
  'kachi-rgb':         { point: 300, back: 240 },
  'kachi-sysadmin':    { point: 360, back: 300 },
  'kachi-clipboard':   { point: 340, back: 290 },
  'kachi-dronemaster': { point: 360, back: 300 },
};
for (const [hid, t] of Object.entries(ATTACK_TIMING_NEW)) HEROES_NEW[hid].attackTiming = t;

// Balance tuning (phase 2, node server/balance-sim.js 600 3, all 16 heroes): hp = level-1 HP + HP growth multiplier,
// dmg = basic attack + ability/super damage multiplier. Applied once in heroes.js after the merge (old heroes included).
export const TUNE_NEW = {
  'kachi-feudal':      { hp: 0.91, dmg: 0.87 },
  'kachi-mage':        { hp: 0.96, dmg: 0.95 },
  'kachi-ranger':      { hp: 0.93, dmg: 0.89 },
  'kachi-shadow':      { hp: 0.78, dmg: 0.73 },
  'kachi-firewall':    { hp: 1.09, dmg: 1.17 },
  'kachi-defrag':      { hp: 1.36, dmg: 1.55 },
  'kachi-cloud':       { hp: 1.40, dmg: 1.70 },
  'kachi-kitsune':     { hp: 1.07, dmg: 1.14 },
  'kachi-overclocker': { hp: 1.16, dmg: 1.30 },
  'kachi-rewind':      { hp: 1.07, dmg: 1.13 },
  'kachi-rgb':         { hp: 0.98, dmg: 0.96 },
  'kachi-sysadmin':    { hp: 1.22, dmg: 1.36 },
  'kachi-clipboard':   { hp: 1.16, dmg: 1.27 },
  'kachi-dronemaster': { hp: 1.09, dmg: 1.14 },
};
export function applyTune(HEROES) {
  for (const [id, t] of Object.entries(TUNE_NEW)) {
    const h = HEROES[id], r = (v) => Math.round(v * 10) / 10; if (!h) continue;
    h.stats.hp = Math.round(h.stats.hp * t.hp); h.growth.hp = r(h.growth.hp * t.hp);
    h.stats.attackDmg = r(h.stats.attackDmg * t.dmg); h.growth.attackDmg = r(h.growth.attackDmg * t.dmg);
    for (const ab of [...Object.values(h.abilities), ...Object.values(h.awaken?.foxAbilities || {}), h.super].filter(Boolean)) if (ab.dmg) { ab.dmg = r(ab.dmg * t.dmg); if (ab.dmgPerLvl) ab.dmgPerLvl = r(ab.dmgPerLvl * t.dmg); }
  }
}
export const HERO_IDS_NEW = Object.keys(HEROES_NEW);
