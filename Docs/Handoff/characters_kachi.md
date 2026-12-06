# Hand-off — characters / Kachi

Owner area: `Content\KachiWars\Characters\Kachi\**`, `Content\KachiWars\Characters\Test\Kachi*` (+ `L_KachiTest`, `PHYS_Kachi_HairTest`),
`Tools\Scripts\characters\kachi\**`, Blender work in `C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Kachi\**`.
(The robots are a separate hand-off.)

## What exists

| Asset | Path | Notes |
|---|---|---|
| Skeleton | `/Game/KachiWars/Characters/Kachi/SK_Kachi` | 72 bones, UE5 mannequin names/hierarchy (root, pelvis, spine_01..05, neck_01/02, head, clavicle/upperarm/lowerarm/hand + 15 finger bones per hand, thigh/calf/foot/ball) + `ponytail_01..08` under `head`. No ik_* / twist bones. The VRM armature was deleted; Kachi was re-skinned in Blender to this skeleton. |
| Mesh | `/Game/KachiWars/Characters/Kachi/SKM_Kachi` | from `Kachi_Final.vrm`, ~1.65 m, faces +Y in asset space like SKM_Manny (gameplay rotates the mesh -90 yaw like the template). 56 VRM facial morph targets kept (`Fcl_ALL_Angry`, `Fcl_ALL_Joy`, `Fcl_EYE_Close`, `Fcl_MTH_A` ...). |
| Materials | `.../Kachi/Materials/M_Kachi_Character` + 16 `MI_Kachi_*`, textures in `.../Kachi/Textures` | masked, base colour + normal; `TeamColor` / `TeamTintAmount` / `TeamTintMask` parameters (gameplay sets `TeamColor`). |
| Physics | `/Game/KachiWars/Characters/Kachi/PHYS_Kachi` | 16 body capsules (pelvis, spine_02, spine_04, head sphere, arms, hands, legs, feet) + 8-body ponytail chain (thick→thin, mass ×0.35, linear damping 0.6, angular damping 2.5, swing 18–26°, twist 8°). Constraint frames are set to the bones' reference pose (the PhysicsToolsets `AddConstraint` leaves them at the bone origins — fixed through `SET ... DefaultInstance`). |
| IK rigs / retargeter | `.../Kachi/Rig/IKRig_Manny`, `IKRig_Kachi`, `RTG_Manny_to_Kachi`, `IKRig_Mixamo`, `RTG_Mixamo_to_Kachi` | auto-generated chains + FBIK, chain-to-chain auto-align. |
| Retargeted anims | `.../Kachi/Anims/Retargeted/*` | Epic unarmed idle/walk/jog (8-way), jump/fall/land/dash, MM_Attack_01..03, MM_ChargedAttack, 6 deaths, AM_ComboAttack, AM_ChargedAttack, BS_Idle_Walk_Run. |
| Mixamo (web build) | `.../Kachi/Anims/Mixamo/Kachi_Mixamo_Walk/Punch/Block`, `SKM_MixamoSource_Anim` (= the run clip) | retargeted with RTG_Mixamo_to_Kachi. |
| Authored clips | `.../Kachi/Anims/Authored/Kachi_*` (13) | keyframed martial-arts animation on SK_Kachi (see below), with facial morph curves. |
| Anim BP | `/Game/KachiWars/Characters/Kachi/ABP_Kachi` | Epic's `ABP_Manny_Combat` duplicated + retargeted by `IKRetargetBatchOperation`: idle/walk/jog blendspace from velocity, jump/fall/land state machine, DefaultSlot for montages, CR_Mannequin_FootIK (Kachi has no ik_foot bones, so foot IK may be a no-op). Drives from the owning Character's movement component only. |
| Montages | `/Game/KachiWars/Characters/Kachi/Montages/AM_Kachi_*` | all Contracts §5 names; DefaultSlot; PlayMontageNotify `Hit` at impact; BasicAttack sections `A1/A2/A3` (each ends, no auto-chain); Recall + Stun sections loop on themselves; Death (Epic MM_Death_Front_01 retargeted) and Victory hold their last pose (auto blend-out off). |
| Test map | `/Game/KachiWars/Characters/Test/L_KachiTest` | line-up of every authored clip at its key frame, Manny for scale, a playing idle, and two actors with live ponytail physics (`PHYS_Kachi_HairTest` = PHYS_Kachi with non-hair bodies kinematic, so a level actor can simulate only the hair). |

### Authored clips (30 fps, in place — gameplay moves the capsule)
| Montage | Clip | Hit (s) | Content |
|---|---|---|---|
| AM_Kachi_BasicAttack | Kachi_BasicAttack | A1 0.19 / A2 0.78 / A3 1.42 | A1 lead jab (0–0.55), A2 rear cross with hip turn + heel pivot (0.55–1.15), A3 right roundhouse kick (1.15–1.95) |
| AM_Kachi_Q | Kachi_Q_FastestFist | 0.25 | coil → lunging long punch (dash starts on Hit) → 5-punch flurry → recover |
| AM_Kachi_W | Kachi_W_WindCyclone | 0.25 | wind-up → 720° spinning kick with arms out → land |
| AM_Kachi_E | Kachi_E_OneHandSmash | 0.40 | rise on toes, fist overhead → lunge, fist driven into the ground |
| AM_Kachi_D | Kachi_D_PowerEnhancement | 0.45 | horse stance, fists at hips, eyes closed → burst (chest up, arms flexed out, angry face) |
| AM_Kachi_R | Kachi_R_MeteorStrike | 0.32 (take-off) | crouch → jump (apex 0.58, knees tucked, fists overhead) → two-fist ground slam at 0.88 (= 0.36 s game time at rate 1.6, matching the gameplay impact timer) |
| AM_Kachi_F | Kachi_F_SupercyanAura | 0.55 | X-guard gather (eyes closed) → arms thrown up/out, shout |
| AM_Kachi_FlashStep | Kachi_FlashStep | 0.06 | low forward lean, arms swept back |
| AM_Kachi_Parry | Kachi_Parry | 0.19 | crossed-forearm block → outward deflect |
| AM_Kachi_Recall | Kachi_Recall_Loop (loop) | – | palms together, eyes closed, breathing |
| AM_Kachi_HitReact | Kachi_HitReact | – | head/torso snap back |
| AM_Kachi_Stun | Kachi_Stun_Loop (loop) | – | dazed sway, arms hanging |
| AM_Kachi_Death | MM_Death_Front_01 (retargeted) | – | holds last pose (gameplay also ragdolls) |
| AM_Kachi_Victory | Kachi_Victory | – | crouch → fist pump, hand on hip, happy face; holds |

## How to re-run (order)
All Unreal steps through `Tools\kw_run.ps1 py <script>`; Blender = `"C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" -b --factory-startup --python-exit-code 1 -P <script> [-- args]`.
1. `blender\k10_build_kachi.py` — VRM → Blender, Manny armature conformed to Kachi, VRM bones removed, re-skinned, ponytail chain → `Kachi_rig.blend` (+ `kachi_skeleton.json`).
2. `blender\k12_export_fbx.py` → `SKM_Kachi.fbx`.
3. `k20_import_kachi.py` — textures, materials, SKM_Kachi / SK_Kachi import.
4. `k30_retarget.py` — IK rigs, retargeters, batch-retarget Epic + combat + Mixamo anims, ABP_Kachi.
5. `k40_physics.py` — PHYS_Kachi.
6. `blender\k51_author_clips.py [-- clip names] [--preview --views=side,persp34,top]` — authors `kb_clips.py` on the IK animation rig (`kb_anim.py`) → `UnrealRig\Kachi\anims\*.json` (+ preview PNGs in `renders\clips`).
7. `k60_build_anims.py [-ScriptArgs anims|montages|all]` — JSON → AnimSequences (`AnimationDataController.set_bone_track_keys` + morph curves) → montages (notifies via `AnimationLibrary`, sections via the `SET <montage> CompositeSections (...)` console command because FCompositeSection is not exposed to Python).
8. `k90_test_map.py -ScriptArgs skills` (or `mesh`, `retarget`) → L_KachiTest; shoot with `kw_run.ps1 shot /Game/KachiWars/Characters/Test/L_KachiTest <png> -Cam "X,Y,Z,Pitch,Yaw"`.
To change an animation: edit `blender\kb_clips.py`, run step 6 then step 7 (all montages are recreated; gameplay references them by name only).

Authoring conventions (`kb_anim.py`): character space (r, f, u) metres; yaw + = turn left, pitch + = lean forward, roll + = tilt right;
hands/feet are IK targets in the root-yawed frame; `root_yaw` spins the whole body; `clav_<s>` = (up, forward) degrees.

Helper / probe scripts: `blender\k52_thumb_probe.py` (fist-thumb variants, close-up renders), `blender\k53_fist_check.py`
(both fists through the rig rules), `k06_probe_bounds.py` (mesh bounds vs Manny), `k0x_probe_*.py` (API probes from the first session).
Tiling preview renders needs only Pillow (system Python).

## Verification done (Saved\KWShots\characters_kachi_*)
- `characters_kachi_front2.png`, `_34.png`, `_top2.png`: whole line-up (front / 3/4 / top-down at about the game's camera pitch). Poses read clearly from above.
- `characters_kachi_face.png`, `_close_faura.png`, `_close_jab2.png`: face/eyes/materials correct (no black or purple), shoulders/elbows/hips
  deform cleanly, fingers curl; the fist thumb now tucks across the fingers (it stuck up in the first session's shots).
- `characters_kachi_hair_H3.png`: two actors with live ponytail physics (jog in place, spinning W) — hair swings out and stays attached.
- `characters_kachi_retarget_front.png`: retargeted Epic idle/jog/walk/attacks + Mixamo punch next to Manny.
- `characters_kachi_arena_auto.png`, `_arena_center.png`: the real match (`-KWAutoPlay -KWTimeScale=2`): 8 heroes use SKM_Kachi + ABP_Kachi,
  locomotion plays, montages play (a W spin is visible), ponytails trail behind running heroes (gameplay's
  `SetAllBodiesBelowSimulatePhysics(ponytail_01)` path). No Kachi-related warnings in the game log.

## Changes in the second session
- `kb_anim.py`: fist thumb rule (thumb_01/02/03 local X -55/-30/-40 deg × fist, same sign on both sides). All clips + montages were regenerated (steps 6+7).
- `k90_test_map.py`: `PHYS_Kachi_HairTest` is now made before the level loads (the old order made `duplicate_asset` fail and the
  "hair" actors fell over as full ragdolls); PlayerStart moved to y = +9000 so the default pawn sphere is out of every test camera.

## Known gaps / not verified
- **Foot IK**: SK_Kachi has no `ik_foot_*` / `ik_hand_*` virtual-chain bones and no twist bones. ABP_Kachi keeps Epic's foot-IK
  Control Rig node, which probably does nothing on Kachi (not verified). Adding the ik bones means re-exporting the FBX (k10/k12) and re-importing — every retargeted/authored anim would have to be regenerated.
- **Ponytail in authored clips** is keyed rigidly with the head. Without physics (single-node test actors) the tip can push through the shorts in
  head-back poses (F aura). In game, physics drives it (blend 0.8), so this only shows in the static test line-up.
- **Hair-test asset**: in the headless editor `delete_asset(PHYS_Kachi_HairTest)` sometimes reports failure even after it force-deletes;
  the script then updates the existing copy (body modes only). If PHYS_Kachi's bodies/constraints change, check the log line
  `KW warning: could not delete` and re-run k90 once more.
- **Hit notifies**: each `AM_Kachi_*` has a PlayMontageNotify whose `notify_name` is `Hit` (logged at creation). `get_animation_notify_event_names`
  prints `None` for class-based notifies — that is expected. I did not confirm from gameplay logs that the Hit callback (rather than gameplay's 0.25 s fallback) fires.
- No `Release` notifies: none of Kachi's montages throws a projectile in the spec. Add one in `kb_clips.py` (`notifies`) if gameplay wants one.
- Materials are masked PBR with per-slot roughness/specular, a little self-lighting and a rim term, two-sided on hair/clothes (see `k20_import_kachi.py` PARAMS).
  There is no true toon ramp or outline pass.
- The Mixamo run clip is still called `Anims/Mixamo/SKM_MixamoSource_Anim` (FBX import naming); walk/punch/block are `Kachi_Mixamo_*`.
- Two of the three `L_Arena` autoplay shots this session ended in a D3D12 GPU page fault in a compute shader (frame 1 and frame 62). The third run was fine,
  and the cause was not traced to an area. The Kachi test map never crashed.
- Gameplay scales heroes to the spec class heights (about 2.6 m, scale ~1.6). That is intentional on their side. The asset itself is 1.65 m.
