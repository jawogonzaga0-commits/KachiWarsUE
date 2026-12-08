# Kachi Arena: Heroes

Generated from shared/src/heroes.js (source of truth). Original Kachi designs using FoC/WC3-style mechanics.

## Rules
- **Mana + cooldowns (WC3-style).** Skills cost MP and have cooldowns; MP regenerates (faster in base); items add MP/regen.
- **Damage types:** physical (armor), magic (magic resist fraction, max 60%), true (ignores both). Auto-attacks are physical.
- **Skill points:** 1 at start, +1 per level (Ctrl+Q/W/E/R or the '+' badge). Q/W/E max rank 4, rank <= ceil(level/2). R rank 1/2/3 at level 6/12/18. Unlearned skills cannot be cast ("Not learned").
  Rank scaling: damage x0.75/0.9/1.05/1.2 (R x0.85/1.05/1.25), cooldown x1/0.95/0.9/0.85, mana x1/1.05/1.1/1.15, radius/duration/shield x1/1.05/1.1/1.15.
- **+STATS (Ctrl+G):** any time, max 10 picks; each gives **+2 STR, +2 AGI, +2 INT** (replaces the old flat bonuses).
- **Evolved forms:** a Q/W/E at rank 4 transforms (new name + new function).
- **Awakening (D):** level 10, 25 s form, 90 s cooldown, no MP. Ends on death. Client: 1.2x size + glow.
- **Secret Super Ultimate (F):** level 18 (max level, also in -rpg). Shown as "???" until unlocked, then a banner.
- **Basic-attack chains:** 3-4 hit chain, last hit +60% plus knockback or slow; resets after 2 s or on target change. Ranged heroes fire projectiles (blink dodges).
- **Combos:** each skill sets up a state (mark, slow, stun, silence) or cashes in. Any skill on an enemy stunned near a teammate = TEAM COMBO (+15%).

## Attributes (Dota 1 model, `ATTRS` / `ATTR_RULES` in shared/src/heroes.js)
- **STR:** +19 HP and +0.03 HP regen/s per point. **AGI:** +1 armor per 7 points and +1% attack speed (IAS) per point. **INT:** +13 MP and +0.04 MP regen/s per point. **Primary attribute:** +1 attack damage per point.
- Each hero has base STR/AGI/INT + growth per level; items and +STATS add bonus points (HUD: white base, green bonus, primary outlined in red).
- The hero tables keep their old level-1 totals: `stats`/`growth` now hold only the non-attribute remainder, so balance carried over; regen now grows a little per level as in Dota.
- Primary split for the first six (16-hero target ~5 STR / 6 AGI / 5 INT, so the next ten are 3 / 4 / 3):

| Hero | Primary | Why | STR | AGI | INT |
|---|---|---|---|---|---|
| Kachi Feudal | STR | duelist frontliner who counters and trades blows up close | 22 +2.5 | 18 +2.0 | 14 +1.3 |
| Kachi Brawler | STR | PSU-fisted tank and initiator | 25 +3.0 | 14 +1.4 | 15 +1.3 |
| Kachi Ranger | AGI | fibre-bow carry, lives on attack speed | 17 +1.7 | 24 +2.8 | 16 +1.5 |
| Kachi Shadow | AGI | crit assassin, evasive | 18 +2.0 | 24 +3.0 | 14 +1.2 |
| Kachi Mage | INT | spell burst caster | 16 +1.6 | 15 +1.3 | 25 +3.0 |
| Kachi Engineer | INT | turret / zone controller, mana-hungry | 18 +1.9 | 14 +1.2 | 23 +2.6 |

## Statuses that touch heroes (full rules in ITEMS.md "Combat statuses")
- Evasion dodges basic attacks only; True Strike ignores it. Armor uses the WC3 formula, negative armor amplifies.
- Invisible heroes (e.g. Shadow's vanish) are untargetable without detection but still take AoE; casting fades them in after 0.5 s, attacking breaks it at once.
- Detection skills: **Ranger Piercing Fibre (Q)** reveals the target for 4 s; **Engineer** skill hits reveal for 3 s (drone telemetry). Monsters have true sight.
- Invulnerable (no damage, untargetable): 2 s after respawning at the fountain and during the Super Ultimate (F) wind-up.

## Notes from FoC research (research/FOC-MECHANICS.md)
- FoC's normal level cap was not found in the sources; -rpg raises it to 5,000. We use 18 (one R rank per 6 levels, WC3-style); -rpg keeps its own cap.
- No FoC source describes per-skill ranks; the skill-point rules above follow WC3 hero conventions.

## Kachi Feudal (strength primary)
Swordswoman with a crimson ribbon. Dives in, counters, finishes.

HP 700, MP 260 (+1.2/s), armor 4, magic resist 15%, speed 7.5, range 2.2, attack 54 every 0.9s (BAT). Chain: 4 hits, finisher knockback 1.5.
 Level 1 with attributes STR 22 / AGI 18 / INT 14 (primary STR).

| Key | Skill | Type | MP / CD | Dmg (L1 +/lvl) | Effect | Status | Evolved (rank 4) |
|---|---|---|---|---|---|---|---|
| Q | Dash Slash | physical | 50 / 8s | 100 +13 | Dash in a line, cutting every enemy passed. +50% on a target pulled by Crimson Ribbon. | - | **Crimson Flash**: Dash Slash cooldown resets on a hero kill. |
| W | Counter Stance | physical | 60 / 15s | 120 +15 | Block all damage briefly; the first attacker in range takes a riposte. | CC immune while in stance | **Mirror Stance**: Riposte also stuns the attacker for 1s. |
| E | Crimson Ribbon | physical | 70 / 13s | 60 +8 | Throw a ribbon; the first enemy hit is pulled to Kachi. | - | **Crimson Binding**: Ribbon pierces and pulls every enemy in its line. |
| R | Thousand Petal Cut | physical | 150 / 70s | 52 +7 | Flurry of blades around Kachi, hitting all enemies each tick. | unstoppable, 15% spell vamp | - |
| D | **Crimson Shogun** (Awakening) | - | 0 / 90s | - | 25s. Ribbon blazes red: faster blades, Dash Slash cuts as true damage. Stats: attackDmg x1.25, speed x1.12, attackCd x0.85. Dash Slash deals true damage in a wider line. | - | - |
| F | **Thousand Sakura Requiem** (secret, lvl 18) | physical | 250 / 170s | 240 | Petal-dash chain to every enemy hero she marked in the last 6s within 30 units, cutting each one. No marks, no chain. | - | - |

**Passive, Ribbon Mark:** Auto-attacks on an enemy hit by her skills in the last 3s deal +20% bonus true damage.

**Combos:**
- **CRIMSON CHAIN** (Q, E then this within 3s): E pull, then Q: +50% and Q resets
- **RIPOSTE RUSH** (Q, after casting W (3s)): W stance, then Q within 3s: +30%
- **PETAL REQUIEM** (R, on a target hit by her other skills): R on an enemy hit by her Q/E in the last 4s: +30%
- **TEAM COMBO**: any skill on an enemy stunned while a teammate is within 12: +15%

## Kachi Mage (intelligence primary)
Circuit-rune caster. Pokes from range, shields allies, storms zones.

HP 650, MP 320 (+3/s), armor 3.5, magic resist 30%, speed 7.2, range 9, attack 46 every 1.2s (BAT). Chain: 3 hits, finisher slow 25%.
 Level 1 with attributes STR 16 / AGI 15 / INT 25 (primary INT).

| Key | Skill | Type | MP / CD | Dmg (L1 +/lvl) | Effect | Status | Evolved (rank 4) |
|---|---|---|---|---|---|---|---|
| Q | Circuit Bolt | magic | 45 / 5.5s | 105 +14 | Fire a bolt in a line; hits the first enemy. | burns 30 mana | **Chain Circuit**: Bolt bounces to 2 more enemies (3 targets). |
| W | Rune Shield | - | 70 / 14s | - | Shield an ally (or self) that absorbs damage. | - | **Rune Aegis**: Shields every ally within 6 units of the target. |
| E | Crystal Blink | - | 60 / 11s | - | Teleport to a target point. | blink cleanses CC | **Prism Blink**: Arrival burst deals magic damage around her. |
| R | Overclock Storm | magic | 200 / 70s | 40 +6 | Storm zone that damages and slows. Cast while Rune-Shielded: Overclock (+30% skill damage for 5s). | - | - |
| D | **Archmage Overdrive** (Awakening) | - | 0 / 90s | - | 25s. Runes overclock: empowered Circuit Bolt. Stats: attackDmg x1.15, speed x1.1. Circuit Bolt is bigger, faster and hits harder. | - | - |
| F | **Ctrl+Z Freeze** (secret, lvl 18; replaced Kernel Overclock 5 Dec) | magic | 300 / 170s | 220 shatter | Time-stop dome r4.5 for 3s at a point (range 14): enemies inside freeze (no move/cast/attack, cooldowns + regen paused), their projectiles hang mid-air. Damage dealt to frozen enemies is banked and released x1.15 in one burst when time resumes, plus 220 magic. Guardians and invulnerable units are not frozen. | - | - |

**Passive, Circuit Charge:** Every 4th skill cast is charged for +40% damage.

**Combos:**
- **STATIC LOCK** (Q, on slowed): Q on an enemy slowed by R storm: +35%
- **BLINK BOLT** (Q, after casting E (2s)): E blink, then Q within 2s: +30%
- **OVERCLOCK** (R, while shielded): W shield on self, then R: Overclock (+30% skill dmg 5s)
- **TEAM COMBO**: any skill on an enemy stunned while a teammate is within 12: +15%

## Kachi Engineer (intelligence primary)
Field technician. Drops cooling-fan turrets and power zones to hold ground.

HP 610, MP 360 (+2/s), armor 2, magic resist 20%, speed 7, range 8.5, attack 42 every 1.4s (BAT). Chain: 3 hits, finisher slow 30%.
 Level 1 with attributes STR 18 / AGI 14 / INT 23 (primary INT).

| Key | Skill | Type | MP / CD | Dmg (L1 +/lvl) | Effect | Status | Evolved (rank 4) |
|---|---|---|---|---|---|---|---|
| Q | Fan Turret | magic | 60 / 11s | 18 +3.5 | Deploy a cooling-fan turret that zaps enemies each tick. +25% vs targets slowed by Thermal Paste. | - | **Twin Turret Array**: Deploys 2 turrets side by side that also slow. |
| W | Thermal Paste | magic | 55 / 12s | 15 +3 | Spread a sticky patch that slows and burns enemies standing in it. | - | **Superglue Paste**: First tick roots enemies for 0.8s. |
| E | Surge Protector | - | 70 / 15s | - | Shield an ally (or self) with a surge barrier. | shield + 10 HP/s for 4s | **Surge Restore**: Also heals the target for half the shield value. |
| R | Server Rack Drop | magic | 180 / 75s | 32 +5 | Drop a humming server rack that pulses damage in a wide area. | -3 armor for 4s | - |
| D | **Data Centre Mode** (Awakening) | - | 0 / 90s | - | 25s. Full rack deployment: bigger turrets, stickier paste. Stats: attackDmg x1.2, speed x1.1, armor x1.3. Fan Turret covers a wider area. Thermal Paste slows harder. | - | - |
| F | **Data Center Deploy** (secret, lvl 18) | magic | 280 / 165s | 14 | Builds a temporary fortress: 4 turret zones in a square that zap enemies for 8s. | - | - |

**Passive, Surge Rating:** Her shields are 25% stronger on allies below half HP.

**Combos:**
- **OVERHEAT** (Q, on slowed): W paste slow, then Q turret: +25%
- **THERMAL LOCK** (W, Q then this within 2s): Q turret zap, then W paste: +30%
- **MELTDOWN RACK** (R, on slowed): R on slowed enemies: +25%
- **TEAM COMBO**: any skill on an enemy stunned while a teammate is within 12: +15%

## Kachi Ranger (agility primary)
Fibre-optic archer. Long-range shots and quick repositioning.

HP 590, MP 300 (+1.7/s), armor 2.5, magic resist 15%, speed 7.3, range 11.5, attack 45 every 1.2s (BAT). Chain: 4 hits, finisher knockback 1.
 Level 1 with attributes STR 17 / AGI 24 / INT 16 (primary AGI).

| Key | Skill | Type | MP / CD | Dmg (L1 +/lvl) | Effect | Status | Evolved (rank 4) |
|---|---|---|---|---|---|---|---|
| Q | Fibre Arrow | physical | 40 / 5.5s | 125 +13 | Loose a light-speed arrow; hits the first enemy. +40% if fired within 2s of Packet Hop. | -2 armor for 4s | **Piercing Fibre**: Arrow pierces every enemy in its line. |
| W | Ping Volley | physical | 60 / 11s | 85 +11 | Rain arrows on a target area. | - | **Ping Storm**: Arrows keep raining for 2s and slow. |
| E | Packet Hop | physical | 45 / 10s | 30 +5 | Backflip away from the cursor, nicking enemies in the way (retreat). | 50% evasion for 2s after the backflip | **Packet Reroute**: Hopping refreshes Fibre Arrow. |
| R | Gigabit Lance | physical | 160 / 65s | 320 +35 | Charge a map-crossing beam arrow that hits the first enemy for huge damage. | - | - |
| D | **Fibre Sniper** (Awakening) | - | 0 / 90s | - | 25s. Longer range, faster shots. Stats: attackDmg x1.2, attackRange x1.25, attackCd x0.85. Fibre Arrow flies further and hits harder. | - | - |
| F | **Orbital Uplink** (secret, lvl 18) | magic | 260 / 160s | 420 | Marks any spot on the map; 1.75s later a satellite beam hits everything there. Visible warning, dodgeable. | - | - |

**Passive, Packet Burst:** Every 4th auto-attack deals +80% damage.

**Combos:**
- **BACKSTEP SHOT** (Q, after casting E (2s)): E hop, then Q within 2s: +40%
- **PING FOLLOW-UP** (W, Q then this within 3s): Q arrow, then W volley on the same target: +25%
- **LANCE SNIPE** (R, on stunned): R on a stunned enemy (any ally stun counts): +50%
- **TEAM COMBO**: any skill on an enemy stunned while a teammate is within 12: +15%

## Kachi Brawler (strength primary)
Armoured case-modder with power-supply gauntlets. Grabs, blocks, holds the line.

HP 760, MP 280 (+1.4/s), armor 5, magic resist 20%, speed 7, range 2, attack 50 every 1.1s (BAT). Chain: 3 hits, finisher knockback 2.5.
 Level 1 with attributes STR 25 / AGI 14 / INT 15 (primary STR).

| Key | Skill | Type | MP / CD | Dmg (L1 +/lvl) | Effect | Status | Evolved (rank 4) |
|---|---|---|---|---|---|---|---|
| Q | Cable Hook | physical | 60 / 12s | 70 +9 | Fling a braided power cable; the first enemy hit is yanked in and stunned. | - | **Grapple Line**: Longer cable that drags every enemy in its line. |
| W | Steel Panel Guard | physical | 50 / 14s | 100 +12 | Raise a side panel: block most damage and punch back the first attacker. | reflects 30% of skill damage while guarding | **Steel Fortress**: Blocks more and the counter-punch stuns 1s. |
| E | PSU Slam | physical | 55 / 9s | 80 +10 | Smash the ground. On a Cable-Hooked target: +50% damage and a 0.5s stun. | knock-up when evolved (Shockwave Slam) | **Shockwave Slam**: Slam stuns everyone it hits for 0.6s. |
| R | Overvolt Rampage | magic | 140 / 70s | 35 +5 | Crackle with overvoltage, shocking and slowing nearby enemies. | unstoppable rampage | - |
| D | **Overvolt Titan** (Awakening) | - | 0 / 90s | - | 25s. Grows bigger and tougher; wider slams. Stats: armor x1.4, attackDmg x1.2, speed x1.08. PSU Slam hits a wider ring. | - | - |
| F | **Meltdown Titan** (secret, lvl 18) | magic | 240 / 165s | 32 | Grows giant: 450 shield and quake shockwaves around her for 6s. | - | - |

**Passive, Backup PSU:** Below 40% HP, HP regen is tripled.

**Combos:**
- **HOOK SLAM** (E, Q then this within 3s): Q hook, then E slam: +50% and 0.5s stun
- **GUARD HOOK** (Q, after casting W (3s)): W guard, then Q: +25%
- **OVERVOLT CRUSH** (R, on stunned): R ticks on stunned enemies: +30%
- **TEAM COMBO**: any skill on an enemy stunned while a teammate is within 12: +15%

## Kachi Shadow (agility primary)
Stealth-black ninja of the dark mode. Blinks in, bursts, slips away.

HP 790, MP 280 (+1.3/s), armor 4, magic resist 20%, speed 7.8, range 2, attack 68 every 0.8s (BAT). Chain: 4 hits, finisher slow 30%.
 Level 1 with attributes STR 18 / AGI 24 / INT 14 (primary AGI).

| Key | Skill | Type | MP / CD | Dmg (L1 +/lvl) | Effect | Status | Evolved (rank 4) |
|---|---|---|---|---|---|---|---|
| Q | Backstab Blink | physical | 50 / 6s | 105 +14 | Blink behind the nearest enemy near the target point and strike everyone around. +50% on a target tagged by Glitch Shuriken. | 15% spell vamp | **Phantom Strike**: Latency Strike resets on a hero kill. |
| W | Dark Mode | - | 55 / 11s | - | Vanish and reappear at a target point. | vanish 1.5s after the blink | **Null Step**: Arrival strike that silences enemies hit for 1s. |
| E | Glitch Shuriken | magic | 40 / 6s | 85 +10 | Throw a pixel shuriken that hits the first enemy. | - | **Ricochet Glitch**: Shuriken ricochets once; the second hit silences 1.5s. |
| R | Blackout | true | 150 / 70s | 200 +26 | Cut the lights at a nearby spot and strike every enemy in the dark (true damage). | - | - |
| D | **Null Pointer** (Awakening) | - | 0 / 90s | - | 25s. Fully dark: longer blinks, sharper strikes. Stats: attackDmg x1.25, speed x1.15, attackCd x0.85. Dark Mode reaches further. Latency Strike hits harder. | - | - |
| F | **Total Blackout** (secret, lvl 18) | - | 220 / 170s | - | All enemy heroes are blinded for 4s (60% of their auto-attacks miss); her autos crit for 1.8x for 5s. | - | - |

**Passive, Backdoor:** The first hit within 2s after Dark Mode deals +50% bonus true damage.

**Combos:**
- **GLITCH CUT** (Q, E then this within 3s): E shuriken, then Q dash through: +50%
- **BACKSTAB** (Q, after casting W (2s)): W blink behind, then Q within 2s: +40%
- **LIGHTS OUT** (R, on a target hit by her other skills): R on an enemy hit by her Q/E in the last 4s: +30%
- **TEAM COMBO**: any skill on an enemy stunned while a teammate is within 12: +15%


## Attack speed (WC3/DotA model)

Attacks per second = (1 + IAS) / BAT, capped at 3.5/s (`MAX_APS`, shared/src/heroes.js). BAT is `stats.attackCd`;
IAS (`stats.ias`) grows per level and adds item `atkSpdPct` (Case Fan, Overclocked Rig...), the atkSpd status, and
awaken (BAT x0.85). Attack point (wind-up to the hit/release frame) and backswing scale down with attack speed.
Snapshot sends `aps` / `ias`; the HUD AS stat shows `aps`.

| Hero | BAT (s) | IAS / level | Attack point | Backswing |
|---|---|---|---|---|
| Feudal | 0.90 | +2.5% | 300 ms | 250 ms |
| Mage | 1.20 | +1% | 350 ms | 300 ms |
| Engineer | 1.40 | +1% | 350 ms | 250 ms |
| Ranger | 1.20 | +2.5% | 300 ms | 250 ms |
| Brawler | 1.10 | +1.5% | 300 ms | 250 ms |
| Shadow | 0.95 | +3% | 250 ms | 200 ms |

Melee damage lands at the attack point; ranged heroes release a server-side homing projectile at the attack point
and damage lands on arrival. A move/cast order, a stun, or the target dying/leaving range cancels the wind-up.

## Balance pass 5 Dec (VFX agent; `node server/balance-sim.js`, 3v3, aggregated over 400-600 matches per round)
Start of pass (200 matches): feudal 30.0%, mage 62.8%, engineer 58.0%, ranger 42.6%, brawler 46.0%, shadow 51.7%. Target 44-56%.
| Hero | Change |
|---|---|
| Feudal | hp 700->770, hpRegen 2.8->3.2, armor 4->5, attackDmg 54->64, attackCd 0.9->0.87; growth hp 70->88, dmg 4->4.6, armor 0.4->0.55; Q 100/13->108/14, cd 8->7; R 52/7->62/8 |
| Mage | mpRegen 3->2.6, attackDmg 46->43, growth hp 68->52; Q dmgPerLvl 14->11 (level-1 105 kept, shared/test.js pins it); R 40/6->35/5.5, radius 8->7 |
| Engineer | Q 18/3.5->16/3; R 32/5->29/4.5 |
| Ranger | hp 590->620, attackDmg 45->49, attackCd 1.2->1.12, growth hp 55->60 |
| Brawler | hp 730->770, hpRegen 3.5->3.8, attackDmg 50->54; E 80/10->86/11 |
| Shadow | armor 4->5, attackDmg 68->71, growth hp 72->82, dmg 6->6.5, armor 0.4->0.45; Q 105/14->115/15 (hp kept: level-1 hp must stay <= 800) |

## Awakening (D) = Android Kachi (5 Dec, docs/STUDY-TRANSFORM-ULTIMATES.md, SPEC 3f4)
Data: `ANDROID` + per-hero `awaken.twist` in shared/src/heroes.js; server: server/src/sim/android.js.
- Unlock lvl 10, **150 mana, 110 s cd**, duration **20 s + 2 s per R rank**.
- **Reveal 0.8 s**: invulnerable (no damage, no CC, no casting), fx `awaken` (column, plates converge, sigil); at the end fx `aw-reveal` = flash + shockwave that knocks enemies within 3.5 u back 1.5 u (not bosses/guardians).
- **Shared buffs**: +20% max HP and armor, +25% IAS, CC duration -40% (tenacity stacks multiplicatively, not immune), client 1.3x scale.
- **Core Pulse** every 1 s (server-ticked, fx `aw-pulse` {id,x,z,r,n}): r4, magic 30 + 4/lvl + 0.3 INT, 15% slow 1 s. R rank 2+: pulse x1.35.
- **Form twist** (basic attacks, `androidOnBasic`) and R rank 3 extra:

| Hero | Weapon | Twist | Skill changes | R3 extra |
|---|---|---|---|---|
| Feudal | plasma katana | basics cleave 55% in a 120 deg arc r3.2 | Q true dmg, wider, resets on hero kill | cleave r4.2 |
| Mage | holo-staff | basics chain to 2 more (50% magic, r6) | Q bigger/faster; R instant (channel-free) | chain 3 |
| Engineer | mech arms | basics = mini-rockets, 45% magic splash r2.2 | Fan Turret deploys twice (twin) | splash r3.2 |
| Ranger | rail-bow | +2 range, basics pierce 7 u line at 60% | Q range 22 | pierce 85% |
| Brawler | hydraulic gauntlets | every 3rd hit ground slam r2.6, stun 0.4 s, 60% splash | PSU Slam wider | slam r3.6 |
| Shadow | phase blades | invisible after 1.5 s without attacking; backstab basics x1.5 | Dark Mode range 12 | backstab x1.8 |

- **End**: fx `aw-end` (plates disassemble), then **3 s exhaust** (-15% move speed, status `exhaust`). Dying ends it with no exhaust.
- Bots awaken when an enemy hero is within 10 u.

## Form-swap system (generic dual-form heroes, server/src/sim/forms.js)
Prototype for the future Kitsune Kachi (owner idea B). No current hero uses it. Opt in with hero data:
```js
forms: { swapSlot: 'R', swapCd: 5, firstHit: { bonus: 0.5, window: 3 }, slots: ['Q', 'W', 'E'],
  alt: { name: 'Kitsune Kachi', stats: { speed: 1.15 }, abilities: { Q: { name: 'Pounce', kind: 'dash', cd: 4, ... }, W: {...}, E: {...} } } }
```
- Casting `swapSlot` toggles `u.form` 'base' <-> 'alt' (no invulnerability), swap cooldown `swapCd`, fx `form-swap` {form, name, voice:'swap'}.
- `u.formCds[form][slot]`: each form keeps its own cooldowns; the inactive set keeps ticking (`stepForms`), so you weave.
- `formAbility(u, slot)` merges the alt ability over the base slot in `cmdCast`; `formStats` applies alt stat multipliers in `recalc`.
- First hit (basic or skill) within `firstHit.window` s after a swap deals +`bonus` (fx `form-empowered`).
- Snapshot: `form`. Client: show alt skill names/icons when `form === 'alt'` (todo with the hero art).
- Tested in server/test-bot.js (swap cd, alt cd independence, inactive cd ticking, empowered hit).

## PC-themed ultimate ideas (study C): placement
Not swapped into the current six (their R/F already have distinct signatures; the study does not call for replacing them). Proposed for the 10 new heroes:
Blue Screen of Doom (silence zone + reboot burst: a Sysadmin/IT hero R), Cloud Sync (support F), Overclock Gamble (Brawler-like bruiser R), Firewall Wall (zone tank R), Ctrl+C/Ctrl+V (trickster F), Latency Rewind (duelist R), Botnet Swarm (summoner R), Defrag (grouping CC R), Dual Monitor (illusionist R), RGB Overdrive (alternative awaken twist). Ctrl+Z Freeze went to Mage F (replaced Kernel Overclock, which overlapped her R storm).

## The 10 new heroes (phase 2, 6 Dec) — engine `server/src/sim/newheroes.js`
Data: `shared/src/heroes-new.js` (merged into `HEROES` / `ATTRS` (before the attribute-subtraction loop) / `SUPERS` / `CAST_TIMING` / `COMBOS` / `ATTACK_TIMING` in heroes.js); design + voice lines: docs/HEROES-NEW.md. 16 heroes = 5 STR / 6 AGI / 5 INT.
Hooks: `castNew` (abilities.js, before the kind switch), `nhRecast` (cmdCast, before the cooldown check: recast-to-trigger), `nhOnCast`, `nhStats` (recalc), `nhDamageMul` / `nhOnHit` (damage), `nhBasicMul` / `nhOnBasic` (landBasic, incl. new Android twists), `nhLinkSplit` / `nhOnDamaged` (damageRaw), `nhTick` (stepUnit), `nhStatuses` / `nhSnap` (snapshot `sts` + `nh: {heat, copy, save, phase}`). Effects: `{ type: 'nh', step() }`.
- **formswap** (Kitsune D): converted to `forms` (forms.js) at load: alt = fox (melee stats, `foxAbilities`), firstHit = passive Foxfire Weave. Fox Pounce is free on a Charm-Tagged target; client swaps to `kitsune-fox` model when `client/public/models/kachi-kitsune-fox.glb` exists.
- **cone** targetType: generic wedge hit (length = max(range, radius), arc 1.6, evolved `arc`); client wedge aim guide (controls.js).
- **twin** projectiles fan out (65% each); **taunt** (`tauntUntil`: forced attack, no move/cast except F).
- Supers: bluescreen (silence + HUD glitch fx, burst after 2s), cloudsync (`nhLink`: damage split evenly), gamble (+IAS, 3%/s self-burn, recast or expiry vents 60 + burn taken), firewall (wall segment, `g.nhWalls`: ally skills crossing it +25%), copyult (copies last enemy R/F within 18 in 15s; recast F pastes at 70%; 'nothing to copy' error otherwise), rewind (mark; 4s or recast returns with old HP/MP + 150 true), botnet (drones dive lowest-HP enemy every 0.6s, +1 drone per hero kill), defrag (3x3 grid pull, slam after 0.8s), clones (Dual Monitor: illusion in the other form, mirrors skills at 60%), rgbphase (red/blue/cyan every 1.5s, recast locks).
- Basic kinds: Save State (W recast snaps back), Upload Link tether, Seek Pull point pull, Head Crash leap, Vent (Heat), Thermal slide trail, Ring Throw (out and back), Spotlight (0.6s delay), Permission Denied, Forced Restart (1s), Cut and Paste, Undo (heals % of damage taken in last 2s + small base), Layer Swap, Drone Strike (homing), Recon Drone (sentry ward + reveal), Shield Swarm (zap on expiry), Carpet Bomb (0.8s line).
- Passives: frontBlock, stackHit (Fragmented, R +12%/stack), allyRegen, swapEmpower, heat, momentum, rhythm (3rd hit +35%, next skill -20% mana), silenceAmp, echoCast (20%: Q/W repeat at 40%), drones (Wingmates).
- Android twists: bash, quake, tetherAll, flurry, afterimage, bounce, silenceHit, ink, drones.
- Bots: unit-ally / ally-or-self skills target the lowest-HP ally, unit-target blink (Layer Swap) on heroes, recasts (snap back when hurt, vent gamble, paste copy, lock red phase).
- Client: units.js borrows the closest existing body (`PROXY_MODEL`) tinted with the hero colour + name plate until `kachi-<id>.glb` exists; VFX/recipes/status motifs in `client/src/render/vfx/newheroes.js`; showcase titles in showcase/meta.js.
- Tests: `server/test-newheroes.js` (in `npm test`).

## Balance changes, 5 Dec (runes pass, rune system ON)
- Mage: base hp 650 -> 690, base armor 3.5 -> 4.5; growth hp 52 -> 58, attackDmg 3.5 -> 3.7, armor 0.3 -> 0.35.
- Engineer: base hp 630 -> 680, hpRegen 2.0 -> 2.4, attackDmg 42 -> 44, armor 2 -> 3; growth hp 60 -> 68, attackDmg 3 -> 3.4, armor 0.3 -> 0.4.
- Ranger: base attackDmg 49 -> 47; growth attackDmg 4 -> 3.8.
- Feudal: growth attackDmg 4.6 -> 4.4.

## Final balance tune (TUNE_NEW, 5 Dec)
Multipliers in shared/src/heroes-new.js (hp = base+growth hp; dmg = attack + ability/super damage). Brawler and Engineer untuned (Engineer/Mage/Ranger/Feudal base stats also changed by the runes pass above).

| Hero | hp | dmg | Run A | Run B |
|---|---|---|---|---|
| kachi-feudal | 0.91 | 0.87 | 55.9% | 51.4% |
| kachi-mage | 0.96 | 0.95 | 48.4% | 44.8% |
| kachi-engineer | 1.00 | 1.00 | 45.7% | 48.5% |
| kachi-ranger | 0.93 | 0.89 | 50.7% | 52.7% |
| kachi-brawler | 1.00 | 1.00 | 52.2% | 54.5% |
| kachi-shadow | 0.78 | 0.73 | 45.1% | 44.7% |
| kachi-firewall | 1.09 | 1.17 | 49.3% | 50.7% |
| kachi-defrag | 1.36 | 1.55 | 52.6% | 45.3% |
| kachi-cloud | 1.40 | 1.70 | 45.1% | 50.9% |
| kachi-kitsune | 1.07 | 1.14 | 48.3% | 51.3% |
| kachi-overclocker | 1.16 | 1.30 | 50.2% | 49.8% |
| kachi-rewind | 1.07 | 1.13 | 51.5% | 54.3% |
| kachi-rgb | 0.98 | 0.96 | 54.7% | 46.2% |
| kachi-sysadmin | 1.22 | 1.36 | 48.7% | 55.8% |
| kachi-clipboard | 1.16 | 1.27 | 55.6% | 51.6% |
| kachi-dronemaster | 1.09 | 1.14 | 45.8% | 46.3% |

Two consecutive 600-match runs (node server/balance-sim.js, 6x100 in parallel): all 16 heroes 44-56%. Sim noise is about +/-3.4% per hero per run; a 1800-match check gave every hero 43.7-54.5% before the last nudge.
