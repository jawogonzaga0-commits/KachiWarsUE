# New heroes - models status (worker: models)

Last update 18 Dec 00:05: all 15 in, final. READY in Unreal (body, weapons, gear row): azure, reaper, vanguard, havoc, shogun, sylvan, glacia, nightshade, tigra, maverick, pulsar, stella, ember, jade, raven.
Line-up map with every hero in idle: `/Game/KachiWars/Characters/Test/L_KachiNewHeroes` (x = 320 cm per hero in the order azure, reaper, vanguard, havoc, shogun, sylvan, glacia, nightshade, tigra, maverick, pulsar, stella, ember, jade, raven, nova).

## Facts for animation and gameplay code
- All bodies use SK_Kachi bone names and rest rotations (no ponytail bones), sockets weapon_r / weapon_l / shield_l / drone / back / hip_l as on SKM_Kachi. Two slots: `ClassBody`, `Kachi_ClassHead` (one shared face + hair material for all 15).
- Weapons are placed for the fist offset of `UKWGripMeshComponent` (bGripBody), like the current heroes. Reference pose: T-pose, palms down.

| id | weapon mesh(es) | socket | how it sits in the hand (reference pose) | two hands |
|---|---|---|---|---|
| azure | AzureSword | weapon_r | blade out of the thumb side (like NinjaBlade) | no |
| reaper | CrimsonScythe | weapon_r | shaft along the fist, head out of the thumb side, blade towards the fingers | off hand 28 cm behind: `TwoHandSpacing = 28` |
| shogun | DragonOdachi | weapon_r | blade out of the thumb side | `TwoHandSpacing = 16` |
| raven | RavenSpear | weapon_r | tip out of the thumb side | `TwoHandSpacing = 34` |
| stella, ember, jade | StarWand, EmberStaff, JadeStaff | weapon_r | head out of the thumb side | no |
| nightshade | NightBlade_R / _L | weapon_r / weapon_l | blades out of the thumb side (forward grip, not reversed) | one each |
| maverick | Revolver_R / _L | weapon_r / weapon_l | **barrel runs along the fingers / forearm direction** (a real pistol grip): arm straight = aims, arm hanging = points down. NOT the rifle convention | one each |
| pulsar, havoc | PlasmaRifle, HeavyCannon | weapon_r | same as nova's EnergyRifle: muzzle forward (+Y of the mesh), top up. Works with ABP_Kachi_Gun | left hand via the gun clips |
| sylvan, glacia | EmeraldBow, FrostBow | **weapon_l** | bow along the fist (vertical when the fist is upright), front points along the arm, string on the arm side. Right hand is free to draw | draw hand: right |
| vanguard | MechFist_R / _L | hand_r / hand_l (bones) | worn, the body has no bare hands | no finger grip needed |
| tigra | TigerClaw_R / _L | hand_r / hand_l (bones) | worn, the body has no bare hands | no finger grip needed |

Needed in `KWClassEquipmentComponent.cpp` (gameplay worker): set `Grip.TwoHandSpacing` (+ `bCloseLeft = true`) for reaper 28, shogun 16, raven 34; `GetAnimClassPath` gun class for pulsar and havoc. Never hide the weapons of vanguard / tigra (`SetWeaponsVisible(false)`): their hands are the weapon.

## Looks fixes after the first portraits (re-import finished 18 Dec 00:04)
All 15 bodies were rebuilt and re-imported (18 Dec 00:00 to 00:04): portraits of every new hero need to be shot again. ember: strips at the collar gone, flame headpiece raised; sylvan: wreath raised; ember, shogun, tigra, vanguard, glacia, sylvan: inner neckband closes the collar gap; all: holes in the neck skin under the jaw closed, cleaner cuffs. Bones, sockets, hands and weapon placement did not change.

Known: vanguard's mech fists are large; in the shared brawler idle they touch each other. A wider guard (hands about 15 cm further apart) would fix it in the animation.

## Cleanup of six heroes (re-import finished 18 Dec 01:20, portraits 01:21)
glacia, tigra, ember, shogun, raven, vanguard rebuilt; file times of SKM_, T_, MI_ and T_Portrait_ checked. New collar piece on all but raven (`GORGET` in `n10_build_bodies.py`), centre piece on the shogun and raven crests (`BOSS`), gold band under ember's flame (`diadem`), tigra headband narrower. `n20_import.py ... bodies` now leaves the shared head alone unless `head` is added to the arguments, and stops if a body or texture could not be saved. Give kw_run.ps1 the script path with forward slashes: Unreal reads `\n` in `\newheroes` as a line break.
Pictures: `Saved/Screenshots/NewHeroesUI/portraits_six_after_cleanup.png`, `portraits_all_27.png`.
