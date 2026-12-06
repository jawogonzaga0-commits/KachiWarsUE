# Hand-off: characters — robots (MinionRobot, GpuMonster)

Owner area: `Content\KachiWars\Characters\MinionRobot\**`, `...\GpuMonster\**`, `...\Test\Robot*` + `L_RobotTest`,
`Tools\Scripts\characters\robots\**`, Blender prep in `C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Robots\**`.

## What exists

| Asset | Path | Notes |
|---|---|---|
| Mesh | `/Game/KachiWars/Characters/MinionRobot/SKM_MinionRobot` | 145 cm tall tripod mech, faces **+X**, pivot at feet, 1 material slot, 4 LODs (4387/2792/1761/1027 verts) |
| Skeleton | `.../MinionRobot/SKM_MinionRobot_Skeleton` | 22 deform bones built with **SkeletonModifier** (root, pelvis, spine_01, thigh/calf/foot _l/_r/_b, upperarm/lowerarm/hand/claw_upper/claw_lower _l/_r) + zero-weight attach bones `fx_core`, `fx_overhead` |
| Mesh | `/Game/KachiWars/Characters/GpuMonster/SKM_GpuMonster` | 159 cm high × 245 cm long quadruped (web ×2.45 scale baked in), faces **+X**, pivot at feet, 4 LODs (15009/8887/5286/2799 verts) |
| Skeleton | `.../GpuMonster/SKM_GpuMonster_Skeleton` | 24 deform bones (root, pelvis, spine_01/02, neck, head, jaw, arm ×3 ×2, leg ×3 ×2, tail_01..05) + `fx_core`, `fx_mouth`, `fx_overhead` |
| Anims | `<Robot>/Anims/A_<Robot>_{Idle,Walk,Run,Attack,HitReact,Death}` | keyed from Python (procedural curves → bone tracks), 30 fps |
| Blend space | `<Robot>/Anims/BS_<Robot>_Locomotion` | 1D "Speed" cm/s: Idle 0, Walk (200 minion / 180 GPU), Run (415 minion / 375 GPU = spec move speed) |
| Montages | `<Robot>/AM_<Robot>_Attack` (PlayMontageNotify **`Hit`**), `AM_<Robot>_Death` (notify **`Explode`**, no auto blend-out: holds the collapsed pose), `AM_<Robot>_HitReact` | slot `DefaultSlot`. Minion attack 0.80 s, GPU attack 0.73 s, deaths 1.6 / 1.8 s |
| Anim BP | `<Robot>/ABP_<Robot>` (class `ABP_<Robot>_C`) | velocity driven (`GroundSpeed` = Character velocity Size2D → blend space), `IsFalling` state, `DefaultSlot` for montages |
| Materials | `MinionRobot/Materials/M_KW_RobotMaster`, `MinionRobot/Materials/MI_MinionRobot`, `GpuMonster/Materials/MI_GpuMonster` | PBR + team glow (below) |
| LOD settings | `<Robot>/LODS_<Robot>` | SkeletalMeshLODSettings (screen sizes, reduction %, bones removed on far LODs) |
| Physics | `<Robot>/PHYS_<Robot>` | auto-generated physics asset (ragdoll fallback / traces) |
| Test map | `/Game/KachiWars/Characters/Test/L_RobotTest` | rows of both robots, red + blue, in different animation frames + an ABP row; sun/sky/fog |

Rigging policy: the original GLB armatures (POYAH 21-bone robot rig, the web build's runtime 11-bone quadruped) are
deleted in Blender (`robolib.load_clean`); the FBX carries only the mesh + a single fresh `root`. The skeleton is then
built in Unreal with `SkeletonModifier`, and the skin with `SkinWeightModifier`: one bone per rigid mechanical part
(mesh islands segmented in Blender, `seg_minion.py` / `seg_gpu.py`), blended bands only along the GPU monster's
organic spine/tail.

## Material parameters (for gameplay dynamic material instances)
Set on a `UMaterialInstanceDynamic` of slot 0 (gameplay already does `TeamColor` in `AKWUnitBase::ApplyTint`):
- **`TeamColor`** (vector, linear colour) — glow + rim + albedo tint of the glow panels. Default red `#CF151A` (0.62, 0.008, 0.01). Blue `#1D8FE1` = (0.012, 0.27, 0.75).
- **`GlowIntensity`** (scalar) — emissive strength of the glow panels (minion 16, GPU 10).
- `GlowBoost` (scalar 0..1) — attack/overclock surge; also driven automatically by the `GlowBoost` **material curve** in the Attack/Death anims (so no gameplay code needed).
- `HitFlash` (scalar 0..1) — white hit flash; gameplay can pulse it on damage.
- `RimIntensity` / `RimExponent` — team-coloured Fresnel rim (0.45 / 3) so robots read as red/blue in the dark arena.
- `TeamTintAlbedo`, `MaskLow`, `MaskHigh`, `BaseTint`, `Metallic`, `RoughnessScale`, `RoughnessMin/Max` — look tuning.

## Animation notes (improvements over the web build)
- Minion: servo-style idle (body sway/hover bob, claw micro-twitch bursts), tripod walk/run gait with 3 foot plants per
  cycle and stomp bob (blend-space sample speeds = authored stride speed; foot sliding not measured), right-claw punch
  with torso twist and braced legs (`Hit` at 0.30 s, `GlowBoost` surge), damped recoil hit react, death = jolt back with
  flickering glow, then collapse forward with splayed legs (`Explode` notify at 1.15 s for VFX).
- GPU monster: breathing idle with tail sway, quadruped walk/run with spine flex, stabilised head and tail wave,
  overclock lunge-slam attack (rear up, ~55 cm lunge, paw slam + bite, `Hit` at impact), hit recoil, death = stagger and
  roar, legs buckle, topples onto its side.

## Performance (crowds of 36+)
- 22–27 bones per robot, ≤4 influences (LOD2+ ≤2), single material/draw section each.
- LODs: screen size 1.0 / 0.45–0.5 / 0.22–0.25 / 0.1–0.12 at 100/50/25/12 % triangles; far LODs drop claws/jaw/tail
  tips/back-leg bones.
- Gameplay already sets `VisibilityBasedAnimTickOption = OnlyTickPoseWhenRendered` and `bEnableUpdateRateOptimizations` (URO).
  Recommended additionally: `bSkipKinematicUpdateWhenInterpolating = true`, `SetComponentTickInterval` ~0.033 for robots
  beyond ~25 m, and the `AnimationSharing` plugin (enabled in the editor plugin list) is an option if 60+ robots ever
  appear — the ABPs are small (one state machine + one blend space) so per-instance cost is already low.
- ABPs keep the template's fast-path/thread-safe update graph (no Blueprint logic in AnimGraph).

## How to re-run
```powershell
# Blender stage (strip original bones, segment parts, FBX + rig JSON + textures):
bash "C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Robots\build_all.sh"
# Unreal stage (all through kw_run.ps1; each step is idempotent):
powershell -ExecutionPolicy Bypass -File "C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\characters\robots\build_all.ps1" [-From mesh|materials|anims|abp|perf|testmap]
# shots
kw_run.ps1 shot /Game/KachiWars/Characters/Test/L_RobotTest <out.png> -Seconds 6 -Cam "800,-750,300,-12,140"
kw_run.ps1 shot /Game/KachiWars/Characters/Test/L_RobotTest <out.png> -Seconds 6 -Cam "-150,0,1900,-89,0"
```
Step order matters: `mesh` re-imports the mesh (drops LODs) so always run `perf` after it; `anims` must follow `mesh`;
`abp` must follow `anims`. The headless editor returns exit 1 because of unrelated GameFeatureData log errors —
success is the `KWROBOT DONE ...` line. Anim/procedural definitions live in `anim_minion.py` / `anim_gpu.py`
(pure Python, `animkit.py` helpers); edit those and re-run `-From anims`.

## Known gaps / issues
- **Facing mismatch with gameplay (needs a gameplay fix):** the robot meshes face **+X** as specified, but
  `AKWUnitBase::SetupVisual` (`Source/KachiWars/Moba/KWUnitBase.cpp`, `MeshRelRotation = FRotator(0, -90, 0)`) applies the
  mannequin's −90° yaw to every mesh, so in `L_Arena` the minions march **sideways** (verified in
  `Saved/KWShots/characters_robots_arena_front.png`). Fix on the gameplay side: use yaw 0 for robot meshes
  (e.g. a `MeshYawOffset` parameter, 0 for `AKWMinion` / GPU monster, −90 for mannequin-skeleton heroes).
- Gameplay scales the minion to 170 cm (`MinionHeight`), the asset is 145 cm; either is fine visually.
- GPU monster is not spawned by gameplay yet, so `ABP_GpuMonster` locomotion was only verified in the test map
  (idle through the full ABP); the minion ABP was verified walking in `L_Arena` autoplay.
- Velocity-driven ABP: the template's `ShouldMove` acceleration gate was removed (AI moves have zero input acceleration).
- Control Rig is not used: all motion is baked keyframes (procedural Python curves). Runtime procedural layers
  (foot IK on slopes, look-at) were not added — the arena floor is flat.
- Physics asset bodies are engine auto-generated and not hand-tuned (only used if a death montage is missing).
- `SkeletalMeshSocket`s can't be authored from Python in 5.8, so attach points are zero-weight bones (`fx_core`, `fx_overhead`, `fx_mouth`).
- `build_robot_mesh.py` (full re-import) was not re-run in this session. `build_all.ps1 -From perf` was verified end to end;
  materials/anims/ABP steps were run individually. If a re-import refuses to delete a referenced asset, use
  `kw_robots_common.hard_delete` (the editor delete in the commandlet sometimes leaves the .uasset on disk).
- Pass script paths to `kw_run.ps1 py` with forward slashes: `...\characters\robots\...` contains `\r`, which Unreal's
  `-script=` parsing turns into a carriage return.
- Probe scripts used during development live in `Tools\Scripts\characters\robots\probes\` (not part of the build).
