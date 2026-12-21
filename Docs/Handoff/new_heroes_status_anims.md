# New heroes - animation status (worker: animations)

All names of the spec exist in Unreal on SK_Kachi and were read back from the saved assets (sections, notifies, lengths). The first 12 heroes' clips, montages and ABPs were not opened for writing.
Motion is our own (hand-authored poses); no Ran Online key data was copied, sampled or retargeted.

- Montages: `/Game/KachiWars/Characters/Kachi/Montages/AM_Kachi_<name>` (slot and notify type as the current ones: PlayMontageNotify)
- Clips and idles: `/Game/KachiWars/Characters/Kachi/Anims/Authored/Kachi_<name>`, `Kachi_Idle_<id>`
- Anim classes: `/Game/KachiWars/Characters/Kachi/Classes/ABP_Kachi_<id>` for all 15

## ACTION for the gameplay worker
1. **raven: `TwoHandSpacing` must stay 0** (already done in KWNewHeroes.cpp). The engine can only put the off hand BEHIND the main hand; the spear clips hold the left hand in FRONT, so a value above 0 would tear the left hand off its grip. Keep `bCloseLeft = true`.
2. reaper 28 and shogun 16 are right: the clips use exactly these.
3. havoc and pulsar: use their own `ABP_Kachi_havoc` / `ABP_Kachi_pulsar` (copies of ABP_Kachi_Gun with their own idle and a two-hand carry walk/run). `GetAnimClassPath` already picks them.
4. `AM_Kachi_MechSlam` and `AM_Kachi_OdachiDragon` are leaps: **Hit = take-off**, as SkyStrike expects (leap starts on Hit). The weapon lands on the extra notify `Impact`, 0.43 s later in the clip = 0.36 s at play rate 1.2.
5. Extra notifies (`Impact`, `Finish`) mark a later big moment for a second effect or sound. They may be ignored.
6. Two extra montages, not in the spec: `AM_Kachi_MechMelt` (vanguard, self circle) and `AM_Kachi_OdachiCuts` (shogun, self circle). Suggested for their F skill; optional.

## Montages
Times in seconds at play rate 1. Sections A1/A2/A3 do not chain by themselves (Next = None), like the current basics.

| Hero | Montage | Length | Sections (start) | Hit notify | Extra |
|---|---|---|---|---|---|
| reaper | AM_Kachi_ScytheBasic | 2.30 | A1 0.00, A2 0.77, A3 1.50 | 0.27, 1.03, 1.83 | - |
| reaper | AM_Kachi_ScytheSpin | 1.03 | - | 0.27 | - |
| reaper | AM_Kachi_ScytheReap | 1.43 | - | 0.67 | - |
| vanguard | AM_Kachi_MechBasic | 2.23 | A1 0.00, A2 0.70, A3 1.43 | 0.23, 0.93, 1.77 | - |
| vanguard | AM_Kachi_MechRush | 0.93 | - | 0.30 | - |
| vanguard | AM_Kachi_MechSlam | 1.37 | - | 0.30 | Impact 0.73 |
| vanguard | AM_Kachi_MechMelt | 1.30 | - | 0.47 | - |
| havoc | AM_Kachi_CannonBasic | 2.13 | A1 0.00, A2 0.67, A3 1.33 | 0.20, 0.87, 1.60 | - |
| havoc | AM_Kachi_CannonSkill | 1.03 | - | 0.33 | - |
| havoc | AM_Kachi_CannonUlt | 1.47 | - | 0.47 | - |
| azure | AM_Kachi_KnightBasic | 2.20 | A1 0.00, A2 0.70, A3 1.40 | 0.27, 0.93, 1.70 | - |
| azure | AM_Kachi_KnightThrust | 0.97 | - | 0.30 | - |
| azure | AM_Kachi_KnightJudgement | 1.33 | - | 0.53 | - |
| shogun | AM_Kachi_OdachiBasic | 2.23 | A1 0.00, A2 0.73, A3 1.43 | 0.27, 0.97, 1.77 | - |
| shogun | AM_Kachi_OdachiDraw | 1.00 | - | 0.33 | - |
| shogun | AM_Kachi_OdachiDragon | 1.40 | - | 0.30 | Impact 0.73 |
| shogun | AM_Kachi_OdachiCuts | 1.23 | - | 0.20 | - |
| sylvan, glacia | AM_Kachi_BowBasic | 2.10 | A1 0.00, A2 0.67, A3 1.33 | 0.33, 0.97, 1.73 | - |
| sylvan, glacia | AM_Kachi_BowSkill | 1.03 | - | 0.47 | - |
| sylvan, glacia | AM_Kachi_BowUlt | 1.50 | - | 0.80 | - |
| nightshade | AM_Kachi_TwinBasic | 1.93 | A1 0.00, A2 0.60, A3 1.20 | 0.17, 0.80, 1.47 | - |
| nightshade | AM_Kachi_TwinDash | 0.83 | - | 0.23 | - |
| nightshade | AM_Kachi_TwinUlt | 1.37 | - | 0.27 | Finish 0.87 |
| tigra | AM_Kachi_TigerBasic | 1.90 | A1 0.00, A2 0.60, A3 1.20 | 0.17, 0.77, 1.43 | - |
| tigra | AM_Kachi_TigerPounce | 0.93 | - | 0.27 | - |
| tigra | AM_Kachi_TigerUlt | 1.43 | - | 0.27 | Finish 0.97 |
| maverick | AM_Kachi_PistolBasic | 1.90 | A1 0.00, A2 0.60, A3 1.20 | 0.17, 0.77, 1.40 | - |
| maverick | AM_Kachi_PistolFan | 0.87 | - | 0.20 | - |
| maverick | AM_Kachi_PistolUlt | 1.33 | - | 0.27 | Finish 0.77 |
| pulsar | AM_Kachi_RifleBasic | 1.90 | A1 0.00, A2 0.60, A3 1.20 | 0.17, 0.77, 1.43 | - |
| pulsar | AM_Kachi_RifleSkill | 0.93 | - | 0.30 | - |
| pulsar | AM_Kachi_RifleUlt | 1.43 | - | 0.43 | - |
| stella, ember | AM_Kachi_WandBasic | 2.10 | A1 0.00, A2 0.67, A3 1.33 | 0.23, 0.90, 1.63 | - |
| stella, ember | AM_Kachi_WandSkill | 0.93 | - | 0.33 | - |
| stella, ember | AM_Kachi_WandUlt | 1.33 | - | 0.60 | - |
| jade | AM_Kachi_SpiritBasic | 2.17 | A1 0.00, A2 0.70, A3 1.37 | 0.23, 0.93, 1.63 | - |
| jade | AM_Kachi_SpiritSkill | 0.97 | - | 0.33 | - |
| jade | AM_Kachi_SpiritUlt | 1.43 | - | 0.63 | - |
| raven | AM_Kachi_SpearBasic | 2.10 | A1 0.00, A2 0.63, A3 1.33 | 0.20, 0.87, 1.63 | - |
| raven | AM_Kachi_SpearSweep | 1.07 | - | 0.27 | Finish 0.67 |
| raven | AM_Kachi_SpearUlt | 1.43 | - | 0.67 | - |

## Grip

| Hero | Hands | TwoHandSpacing |
|---|---|---|
| reaper | both, left 28 cm behind the right | 28 |
| vanguard | worn fists | 0 |
| havoc | both: right on the grip, left under the barrel (in the clips) | 0 |
| azure | right hand; left free (Judgement: left joins, in the clip) | 0 |
| shogun | both, left 16 cm behind the right | 16 |
| sylvan, glacia | left holds the bow, right draws | 0 |
| nightshade | one blade each | 0 |
| tigra | worn claws | 0 |
| maverick | one revolver each, barrel along the fingers | 0 |
| pulsar | both, rifle convention (in the clips) | 0 |
| stella, ember | right hand; left casts (Ult: left joins, in the clip) | 0 |
| jade | right hand; left casts | 0 |
| raven | both, left 40 cm AHEAD of the right (in the clips) | **0** |

Worn weapons (vanguard, tigra): no finger closing needed.

## Locomotion with the weapons (checked in Blender on the shared forward jog)
The shared jog is used by everyone except havoc and pulsar. Weapon in the hand as the jog leaves it, without the engine's two-hand solver:
- No weapon goes through the ground. The long ones (scythe, odachi, spear, staffs, azure's sword) are carried upright in front of the right shoulder.
- Bows: the lower limb passes close to the left thigh and can touch skirt parts.
- Scythe, odachi, spear: the shaft passes close to the face and chest. The engine's `bTrailingStance` (used by ignis) moves a two-hand blade back and down at speed; worth trying for reaper and shogun. It needs TwoHandSpacing > 0, so not for raven, who runs one-handed.
- Not tested: backward and sideways jogs with weapons, and any of this in the running game.

## Arm quality (second pass)
Every clip was solved again by `kb_relax.py`: both arms over the whole clip at once, inside joint limits, with the hands on the weapon. Names, sections, notifies and lengths did not change. Worst value in each clip, before > after, in degrees (30 fps; measured on the exported files by `k56_audit_clips.py`, larger of both arms). Limits: upper arm twist 90, hand twist 75, wrist bend 70, turn per frame 60. **No clip is over a limit.**

| Clip | Upper arm twist | Hand twist | Wrist bend | Turn per frame, arm against chest | Turn per frame, world |
|---|---|---|---|---|---|
| BowBasic | 51 > 51 | 63 > 44 | 83 > 58 | 61 > 44 | 64 > 44 |
| BowSkill | 51 > 50 | 56 > 44 | 72 > 60 | 56 > 44 | 59 > 43 |
| BowUlt | 59 > 57 | 44 > 44 | 84 > 60 | 43 > 37 | 45 > 40 |
| CannonBasic | 97 > 71 | 60 > 46 | 93 > 52 | 60 > 26 | 68 > 32 |
| CannonSkill | 93 > 70 | 57 > 45 | 85 > 53 | 54 > 26 | 66 > 34 |
| CannonUlt | 82 > 70 | 51 > 45 | 89 > 55 | 32 > 12 | 14 > 11 |
| Idle_azure | 31 > 32 | 44 > 42 | 73 > 60 | 0 > 0 | 0 > 0 |
| Idle_ember | 15 > 14 | 21 > 20 | 23 > 23 | 0 > 0 | 0 > 0 |
| Idle_glacia | 26 > 26 | 35 > 34 | 35 > 35 | 0 > 0 | 0 > 0 |
| Idle_havoc | 53 > 55 | 46 > 44 | 53 > 51 | 0 > 1 | 0 > 1 |
| Idle_jade | 15 > 16 | 17 > 17 | 30 > 30 | 0 > 0 | 0 > 0 |
| Idle_maverick | 26 > 25 | 29 > 28 | 12 > 12 | 0 > 0 | 0 > 0 |
| Idle_nightshade | 75 > 62 | 56 > 43 | 95 > 61 | 3 > 0 | 3 > 0 |
| Idle_pulsar | 76 > 67 | 59 > 45 | 84 > 48 | 0 > 0 | 0 > 0 |
| Idle_raven | 18 > 37 | 52 > 43 | 38 > 52 | 0 > 0 | 0 > 0 |
| Idle_reaper | 15 > 43 | 55 > 43 | 49 > 56 | 0 > 0 | 0 > 0 |
| Idle_shogun | 81 > 24 | 49 > 42 | 79 > 60 | 2 > 0 | 2 > 0 |
| Idle_stella | 17 > 18 | 22 > 16 | 33 > 38 | 0 > 0 | 0 > 0 |
| Idle_sylvan | 52 > 52 | 41 > 43 | 39 > 39 | 0 > 0 | 0 > 0 |
| Idle_tigra | 39 > 39 | 0 > 0 | 6 > 6 | 1 > 1 | 1 > 1 |
| Idle_vanguard | 55 > 60 | 0 > 0 | 6 > 6 | 0 > 0 | 0 > 0 |
| KnightBasic | 100 > 71 | 155 > 48 | 97 > 64 | 145 > 47 | 170 > 53 |
| KnightJudgement | 66 > 67 | 75 > 45 | 105 > 61 | 140 > 45 | 142 > 51 |
| KnightThrust | 88 > 70 | 59 > 45 | 98 > 64 | 118 > 45 | 95 > 51 |
| LongGun_Run | 35 > 38 | 53 > 42 | 58 > 48 | 4 > 3 | 4 > 2 |
| LongGun_Walk | 66 > 69 | 54 > 44 | 59 > 47 | 2 > 2 | 2 > 2 |
| MechBasic | 66 > 61 | 22 > 8 | 6 > 6 | 86 > 40 | 80 > 48 |
| MechMelt | 70 > 59 | 7 > 10 | 6 > 6 | 141 > 42 | 104 > 27 |
| MechRush | 79 > 59 | 8 > 10 | 6 > 6 | 96 > 51 | 135 > 51 |
| MechSlam | 105 > 59 | 35 > 22 | 6 > 6 | 143 > 43 | 142 > 48 |
| OdachiBasic | 164 > 80 | 69 > 49 | 105 > 66 | 120 > 42 | 120 > 49 |
| OdachiCuts | 70 > 75 | 86 > 47 | 101 > 66 | 132 > 40 | 155 > 49 |
| OdachiDragon | 146 > 75 | 83 > 48 | 110 > 62 | 147 > 42 | 169 > 55 |
| OdachiDraw | 158 > 72 | 161 > 48 | 102 > 66 | 177 > 53 | 170 > 52 |
| PistolBasic | 55 > 53 | 39 > 45 | 51 > 54 | 86 > 41 | 61 > 47 |
| PistolFan | 57 > 71 | 45 > 44 | 62 > 59 | 122 > 52 | 112 > 49 |
| PistolUlt | 55 > 73 | 46 > 43 | 61 > 59 | 142 > 51 | 144 > 54 |
| RifleBasic | 100 > 70 | 161 > 47 | 109 > 49 | 74 > 23 | 83 > 21 |
| RifleSkill | 103 > 70 | 88 > 47 | 101 > 50 | 45 > 24 | 44 > 22 |
| RifleUlt | 104 > 70 | 92 > 47 | 109 > 49 | 27 > 20 | 30 > 21 |
| ScytheBasic | 97 > 76 | 73 > 46 | 97 > 64 | 92 > 45 | 125 > 56 |
| ScytheReap | 94 > 78 | 66 > 47 | 96 > 60 | 110 > 45 | 148 > 55 |
| ScytheSpin | 72 > 68 | 62 > 44 | 88 > 57 | 70 > 42 | 120 > 52 |
| SpearBasic | 133 > 75 | 156 > 46 | 115 > 56 | 143 > 41 | 147 > 39 |
| SpearSweep | 166 > 73 | 63 > 45 | 112 > 54 | 162 > 24 | 178 > 48 |
| SpearUlt | 101 > 81 | 171 > 49 | 78 > 54 | 127 > 35 | 164 > 48 |
| SpiritBasic | 85 > 70 | 52 > 43 | 89 > 64 | 63 > 33 | 67 > 43 |
| SpiritSkill | 37 > 35 | 42 > 40 | 45 > 50 | 23 > 16 | 29 > 29 |
| SpiritUlt | 74 > 74 | 52 > 43 | 80 > 60 | 62 > 43 | 105 > 54 |
| TigerBasic | 103 > 70 | 0 > 0 | 6 > 6 | 109 > 41 | 118 > 49 |
| TigerPounce | 45 > 40 | 0 > 0 | 6 > 6 | 43 > 23 | 45 > 30 |
| TigerUlt | 90 > 70 | 0 > 0 | 6 > 6 | 144 > 42 | 112 > 48 |
| TwinBasic | 87 > 67 | 180 > 52 | 98 > 67 | 150 > 44 | 150 > 54 |
| TwinDash | 136 > 70 | 171 > 57 | 97 > 62 | 166 > 50 | 131 > 50 |
| TwinUlt | 93 > 76 | 68 > 48 | 106 > 64 | 177 > 45 | 166 > 53 |
| WandBasic | 78 > 69 | 57 > 44 | 89 > 64 | 103 > 46 | 93 > 48 |
| WandSkill | 61 > 67 | 54 > 45 | 89 > 66 | 45 > 31 | 59 > 47 |
| WandUlt | 76 > 70 | 59 > 44 | 86 > 62 | 89 > 44 | 90 > 46 |

Changed on purpose: raven's sweep and ultimate are simpler (one turn instead of two, the fists never turn over on the shaft); nightshade's ultimate is one turn instead of two; OdachiDragon crouches with the sword upright at the shoulder; KnightThrust is lower. Strikes start one or two frames earlier; the hit frames stayed.

Fists: vanguard's hands are 15 cm further apart in the idle and at both ends of every attack (gap between the fists 4 > 25 cm). MechBasic, MechSlam, MechMelt, TigerBasic, TigerPounce and TigerUlt were opened up so that fists and claws no longer pass through each other or the body (was up to 5 cm deep; now at most 2 cm for two frames, MechSlam left fist at the knee). Test: `k55_author_new_hero_clips.py -- <clips> --from=<anims folder> --touch`.

raven: TwoHandSpacing stays 0. Measured on the game spear, her left palm is at most 2 cm from the shaft surface in every frame of the idle and the three spear clips.

## Checked in the engine (second pass)
k63 check over everything: ALL_DONE bad 0. Film strips in Unreal with the real gear of every basic, skill and ultimate (glacia and ember: basic only, they share sylvan's and stella's clips), in `UnrealRig/Kachi/renders/clips_new/unreal`: `_overview_STR.png`, `_overview_AGI.png`, `_overview_INT.png`, single clips `<hero>_<clip>.png`, close views `close_*.png`. Nothing left to fix was seen. Not checked: play in a match, blending into locomotion.

## Known imperfections
- At some hits the blade is 10-20 degrees off the drawn line (OdachiDraw 22, TwinBasic up to 27 on the off-hand blade): that is the price of a wrist that does not break.
- Bow strings do not bend and no arrow is in the hand: that needs a mesh or effect.
- reaper and shogun: in the game the engine's two-hand solver (TwoHandSpacing > 0) places the LEFT arm itself, so the numbers above hold for their right arm only.

## Files
- Poses: `Tools/Scripts/characters/kachi/blender/kb_clips_new.py`, weapon layer `kb_weapons.py`, arm solver `kb_relax.py`, driver `k55_author_new_hero_clips.py`, audit `k56_audit_clips.py`
- Unreal import: `Tools/Scripts/characters/kachi/k63_build_new_hero_anims.py` (`-ScriptArgs "check"` only verifies; clip names or hero ids limit the run)
- Frame strips (yellow = hit frame): `C:/Users/My PC/Documents/Kachi Wars/UnrealRig/Kachi/renders/clips_new/`

## Tigra: mocap attacks (2026-12-21)
`Kachi_TigerBasic`, `Kachi_TigerPounce` and `Kachi_TigerUlt` now use the owner's mocap (`Documents\RGB Mocap\Kachi_tigra_Animations.blend`), cut by `blender/k57_tigra_mocap_clips.py` and imported by `k63_build_new_hero_anims.py`. Lengths, sections and notifies are unchanged. The hand-made clips are kept in `UnrealRig\Kachi\anims\handmade\`; running k55 for the Tiger clips writes the hand-made versions back. The idle and the shared jog are unchanged (the mocap has no loops).

## Shogun: Meshy jump attack (2026-12-21)
Section A3 (combo finisher) of `Kachi_OdachiBasic` is now the owner's Meshy "Jump Attack" (`UnrealRig\Kachi\Mocap\Shogun_Meshy_JumpAttack.fbx`), cut by `blender/k59_shogun_meshy_clips.py` and imported by `k63_build_new_hero_anims.py -ScriptArgs "OdachiBasic"`. A1 and A2 stay hand-made. Length, sections and Hit times are unchanged. The leap is lowered to 42 % (`LIFT`) and the forward travel is taken out, because the game moves the hero. The fully hand-made clip is kept in `UnrealRig\Kachi\anims\handmade\`; running k55 for OdachiBasic writes it back.

The Dragon Odachi was turned half a turn about its handle (`roll` 90 > 270 in `newhero_defs.py`): its spine led every swing. The cutting edge is now on the finger side, as `kb_weapons.py` expects. The source GLB is no longer at `SRC`, so the finished mesh in `new_DragonOdachi.blend` was turned and re-exported instead of running n30.

## Tigra: Meshy animation set (2026-12-21, replaces the RGB mocap above)
All ten clips of the owner's Meshy file (`UnrealRig\Kachi\Mocap\Tigra_Meshy_AllAnims.fbx`) are used: basic attack, Q W E D R F, victory flip, walk and run. Cut by `blender/k58_tigra_meshy_clips.py` (retargeter `kb_meshy.py`), imported by `k63_build_new_hero_anims.py`; `BS_Kachi_Tigra` has her own walk and run forward and the shared clips sideways and backward. The RGB mocap JSONs are kept in `UnrealRig\Kachi\anims\mocap_rgb\`. Foot slide at 660 cm/s is about 40 % of the speed, the same as the shared jog (`L_KachiLocomotion` in `Characters/Test`, `-KWStripClass=tigra`).

## Kurogane: mocap katana set (2026-12-21)
The owner's mocap (`UnrealRig\Kachi\Mocap\Kurogane_RGBMocap_Katana.fbx`, UE Manny, 204 frames) gives `Kachi_KatanaBasic` (A1 draw cut, A2 turning cut, A3 two-handed cut from above) and the new `Kachi_KatanaVictory` / `AM_Kachi_KatanaVictory` (rising cut, cut from above, blade put away), played for `ryuji` in `AKWGameMode::EndMatch`. Cut by `blender/k64_kurogane_mocap_clips.py`; import with `k62_build_str_melee_anims.py -ScriptArgs "keys Kachi_KatanaBasic"` and `k63_build_new_hero_anims.py -ScriptArgs "KatanaVictory"`. Length, sections and Hit times of the basic attack are unchanged. The mocap hands are open, so the fingers come from the hand-made clip, and the blade is dipped 25 degrees at the end of A3. The hand-made clip is kept in `UnrealRig\Kachi\anims\handmade\`. Idle and jog are unchanged.

His six skills use the owner's second mocap, a 953-frame kata (`Mocap\Kurogane_RGBMocap_Kata.fbx`), cut by `blender/k65_kurogane_kata_clips.py` and imported by `k63_build_new_hero_anims.py -ScriptArgs "KatanaGround KatanaDance KatanaCleave KatanaPhase KatanaCutter KatanaBoundary"`: Q low running cut, W two leaping turns, E cleave, D two cuts in one pass, R leaping cut, F ground cut into a backflip. Hit times equal the shared Q..F montages used before; montages are set in `KWHeroData.cpp`.

## Ignis and Raven: mocap sets (2026-12-21)
The owner's mocaps (`UnrealRig\Kachi\Mocap\Ignis_RGBMocap_HugeSword.fbx`, 100 frames; `Raven_RGBMocap_Spear.fbx`, 1958 frames; UE Manny) are cut by `blender/k66_ignis_raven_mocap_clips.py`. Lengths, sections and Hit times equal the hand-made clips they replace (kept in `UnrealRig\Kachi\anims\handmade\`).
- Ignis: `GreatswordBasic` (overhead chop, turning cut, full spin into a lunge), `GreatswordSlam` (W D R F), `GreatswordSpin` (Q E). Same assets, new keys: `k62_build_str_melee_anims.py -ScriptArgs "keys Kachi_GreatswordBasic Kachi_GreatswordSlam Kachi_GreatswordSpin"`.
- Raven: `SpearBasic` (keys, same way) and one clip per skill: Q `SpearTalon`, W `SpearStorm`, E `SpearWing` (somersault), D `SpearHex`, R `SpearMurder` (leap), F `SpearKing`, plus `SpearVictory` (EndMatch): `k63_build_new_hero_anims.py -ScriptArgs "SpearTalon SpearStorm SpearWing SpearHex SpearMurder SpearKing SpearVictory"`. Montages are set in `KWNewHeroKits.cpp`; the old `SpearSweep` / `SpearUlt` are the fallbacks.
- The spear mocap has no usable shaft direction (hands not on one line), so the spear follows the right hand and the left hand is a free fist.

## Titan: magnet ultimate with music (2026-12-22)
F Overclocked Juggernaut is a magnet: `FKWSkillDef::MagnetSeconds` (1.5) drags every enemy hero, minion and neutral within `Radius` (14 m) to the caster at 11 m/s, then the damage and 1.3 s stun land within `MagnetBurstRadius` (7.2 m). Bosses, structures and unstoppable units are not moved. Titan is stun immune during the pull. Code: `UKWAbility_Skill::BeginMagnet / TickMagnet`; any self-circle skill can use the two fields. The heal, shield and Awakening are unchanged; the old 4.2 m knockback is gone.
The owner's "PC Worth Master" song plays for the 14 s Awakening on every player's machine (`UKWAudioSubsystem::StartUltTheme`), with the match music kept nearly silent underneath; it follows the music volume. The whole song (`SW_BGM_PCWorthMaster`) also replaced the old rock track as looping match music. Import both with `Tools/Scripts/audio/import_pcworth_master.py`.
Test: `kw.TestNewHeroes shots far=12 titan` (`far` = start distance of the enemies in metres; other skills miss at 12 m).

## Items: "sometimes not working" (2026-12-21)
Online the server's reason for refusing an item never reached the player. `TryUseItemSlotAt` now returns the message and the server sends it with `ClientToast`. Potions and energy drinks are refused on a full bar instead of being used up, a Recall Service Ticket is spent only on arrival and replaces a running B recall, and a blink next to a wall or off the navmesh edge slides along it. Tests: `kw.TestItemUse` (every item on every hero) and `kw.TestItemUseOnline` (client side, `-ExecCmds`).

## Cursor (v1.3.35)
- `AKWPlayerController::InputKey` keeps the mouse position of each press; `GetAimScreen` returns it to `GetCursorGround`, `PickUnitAtCursor` and attack-move until the end of that `PlayerTick`. Hover and hold-to-move use the live mouse.
- `PickAttackTargetAtScreen` builds the view matrix once per call instead of four or more times per unit.
- A click on something 3 m or more above the hero's floor (a roof) uses the floor under the cursor, even when the roof has navigation.
- Web arrow (`wasm-play.js`): canvas rectangle cached until resize/scroll/lock/press, no CSS filter, whole device pixels, speed ratio snapped to 1, 1/dpr or dpr.
- Check: `-KWNoMenu -KWHero=titan -KWExecAt=9:kw.TestCursor`, then look for `KWCursorTest` in the log.
