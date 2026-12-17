# 15 new heroes - shared contract (2026-12-17)

Source bodies (user's own models): `C:\Users\My PC\Documents\RanOnline_Ref\Episode 11\Kachi_15_Rigged_Characters\Kachi_GLB_Characters\Kachi_<file>.glb`
(T-pose rest, 1.84 m, separate Armor / Headgear / Head / Hair / Gloves / Fingers / Body / Weapon / Weapon_L / Bowstring meshes, Bip01_* bones. Previews in the same folder.)
Roster grows 12 -> 27: 9 STR, 9 AGI, 9 INT. Every attribute has melee and ranged heroes.

| id | Display name | glb file | Attr | Range | Weapon | Role | Colour |
|---|---|---|---|---|---|---|---|
| reaper | Kachi Reaper | Assassin_Crimson_Reaper | STR | melee 4.4 | Crimson Scythe (two hands) | Blood Harvester, lifesteal bruiser | B91C1C |
| vanguard | Kachi Vanguard | Brawler_Titan_Mech | STR | melee 3.6 | Mech Fists (worn) | Reactor Brawler, shield bruiser | F1F5F9 |
| havoc | Kachi Havoc | Gunner_POW_Heavy_Cannon | STR | ranged 9.5 | Heavy Cannon | Siege Cannoneer, zone damage | 84A332 |
| azure | Kachi Azure | Swordsman_Azure_Knight | STR | melee 3.9 | Azure Knight Sword (right hand) | Royal Guardian, team tank | 2563EB |
| shogun | Kachi Shogun | Swordsman_Dragon_Samurai | STR | melee 4.2 | Dragon Odachi (two hands) | Dragon Warlord, execution | DC2626 |
| sylvan | Kachi Sylvan | Archer_Emerald_Ranger | AGI | ranged 11.5 | Emerald Longbow | Forest Ranger, attack-speed carry | 22C55E |
| glacia | Kachi Glacia | Archer_Frost_Hunter | AGI | ranged 11.0 | Frost Bow | Frost Hunter, slowing carry | 7DD3FC |
| nightshade | Kachi Nightshade | Assassin_Nightshade | AGI | melee 3.4 | Twin Night Blades | Shadow Assassin, burst + stealth-like dash | 7C3AED |
| tigra | Kachi Tigra | Brawler_Tiger_Claw | AGI | melee 3.3 | Tiger Claws (worn) | Feral Striker, bleeding combo | F97316 |
| maverick | Kachi Maverick | Gunner_DEX_Dual_Pistols | AGI | ranged 9.0 | Twin Revolvers | Gunslinger, mobile crits | D4A017 |
| pulsar | Kachi Pulsar | Gunner_INT_Plasma_Rifle | INT | ranged 11.0 | Plasma Rifle | Plasma Scientist, poke | 22D3EE |
| stella | Kachi Stella | Magician_Arcane_Star | INT | ranged 10.5 | Star Wand | Star Mage, area control | 3B82F6 |
| ember | Kachi Ember | Magician_Ember_Flame | INT | ranged 10.0 | Ember Staff | Flame Witch, burning burst | FB923C |
| jade | Kachi Jade | Shaman_Jade_Spirit | INT | ranged 9.5 | Jade Orb Staff | Spirit Healer, support | 10B981 |
| raven | Kachi Raven | Shaman_Raven_Spirit | INT | melee 4.6 | Raven Spear (two hands) | Raven Shaman, melee magic | A78BFA |

## Asset names
- Body `/Game/KachiWars/Characters/Kachi/Classes/SKM_Kachi_<id>`, texture `T_KachiClass_<id>_D`, `MI_KachiClass_<id>`, anim class `ABP_Kachi_<id>` (falls back to ABP_Kachi; gun stance heroes use ABP_Kachi_Gun).
- Weapon `.../Gear/Weapons/SM_KachiWeapon_<Name>` with Name: CrimsonScythe, MechFist, HeavyCannon, AzureSword, DragonOdachi, EmeraldBow, FrostBow, NightBlade, TigerClaw, Revolver, PlasmaRifle, StarWand, EmberStaff, JadeStaff, RavenSpear. Row `<id>` in DT_KachiClassGear.
- Montages (sections A1 A2 A3 for basics) in `.../Montages`: ScytheBasic/ScytheSpin/ScytheReap (reaper), MechBasic/MechRush/MechSlam (vanguard), CannonBasic/CannonSkill/CannonUlt (havoc), KnightBasic/KnightThrust/KnightJudgement (azure), OdachiBasic/OdachiDraw/OdachiDragon (shogun), BowBasic/BowSkill/BowUlt (sylvan, glacia), TwinBasic/TwinDash/TwinUlt (nightshade), TigerBasic/TigerPounce/TigerUlt (tigra), PistolBasic/PistolFan/PistolUlt (maverick), RifleBasic/RifleSkill/RifleUlt (pulsar), WandBasic/WandSkill/WandUlt (stella, ember), SpiritBasic/SpiritSkill/SpiritUlt (jade), SpearBasic/SpearSweep/SpearUlt (raven). Asset = `AM_Kachi_<name>`, clip = `Anims/Authored/Kachi_<name>`. Idle clip `Kachi_Idle_<id>`.
- Portrait `/Game/KachiWars/UI/Portraits/T_Portrait_<id>`, skill icons `/Game/KachiWars/UI/SkillIcons/HeroSkills/T_Skill_<id>_<q|w|e|d|r|f>`.

## Rules for everyone
- FREEZE: local only. No commit, no push, no release, no package, no deploy. Never run `git add/commit/stash/checkout/reset`.
- Only touch the files your task owns. Another worker may be editing the others.
- Unreal goes through `Tools\kw_run.ps1 build|py|shot` (one at a time, it has a lock: wait and retry when busy). Only the gameplay worker runs `build`.
- In Git Bash `export MSYS_NO_PATHCONV=1`. Use `git grep`, not recursive grep. Stop only programs you started.
- Web budget: body <= 22k triangles, body texture 1024, weapon <= 6k triangles and texture 512, skill icons 256 px.
- Ran Online files are motion REFERENCE only. Never copy their meshes, textures, sounds or key data into the project.
- The existing 12 heroes must look and play as before.
