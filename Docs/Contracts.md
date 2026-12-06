# Kachi Wars UE — Team Contracts (read before touching anything)

Project: `C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\KachiWarsUE.uproject` (UE 5.8, C++ module `KachiWars`).
Source game being recreated: `C:\Users\My PC\Documents\Simso Project\PCWorthMobaArena` (three.js, read-only).
Game spec distilled from it: `Docs\ThreeJS_Game_Spec.md` (numbers, layout, skills, UI) — the source of truth for *what* to build.

Goal: the same game in Unreal with **high-end graphics** (Lumen GI + reflections, Nanite static geometry, Virtual Shadow Maps,
TSR, physically based materials, Niagara VFX) and **better performance** than the web version (target 60+ fps at 1440p on a
modern GPU; pooled VFX/projectiles, no per-frame allocations, significance/LOD for crowds).

## 1. Running anything — ALWAYS through the lock helper

Several agents share this project. Anything that compiles it or loads it MUST go through:

```powershell
& "C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\kw_run.ps1" build
& "C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\kw_run.ps1" py   "C:\abs\path\script.py" [-ScriptArgs "a b"]
& "C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\kw_run.ps1" shot /Game/KachiWars/Maps/L_Arena "C:\abs\out.png" [-Seconds 8] [-Cam "X,Y,Z,Pitch,Yaw"] [-Res 1600x900]
```
- Last line is `KW_RESULT: OK|FAIL ... (log <path>)`. Full logs in `Saved\KWLogs\`.
- `py` runs your script inside the headless editor (`import unreal`, no rendering). `print()` shows as `LogPython:`.
  Save every asset you create (`unreal.EditorAssetLibrary.save_asset(path)` / `save_directory`). Levels:
  `unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).new_level(...)/save_current_level()`.
- `shot` launches the real game on a map and saves a screenshot after N seconds (rendered, Lumen on). Use it to SEE your work
  (Read the PNG). Put shots in `Saved\KWShots\<yourarea>_*.png`. A `-Cam` override views from a fixed camera (cm, degrees).
- Never launch UnrealEditor / UBT directly, never leave the lock held. Each call may wait for others — that is normal.
- Ignore harmless log noise: `GameFeatureData` asset-manager errors and Toolset `init_unreal.py` AttributeErrors in `-game`.
- Keep your Python scripts in `Tools\Scripts\<area>\` (they are part of the deliverable: re-runnable, idempotent — delete/recreate
  your own assets, never other areas' assets).

## 2. Ownership — only write inside your area

| Area | Owns (write) | Notes |
|---|---|---|
| gameplay | `Source\KachiWars\Moba\**`, `Source\KachiWars\KachiWars.Build.cs`, `Config\DefaultGame.ini`, `Config\DefaultInput.ini`, `[...GameMapsSettings]` + `[...Engine.Engine]`-unrelated gameplay sections of `Config\DefaultEngine.ini`, `KachiWarsUE.uproject` plugin list | C++ game rules, GAS, units, AI, match flow |
| ui | `Source\KachiWars\UI\**`, `Content\KachiWars\UI\**` | HUD + menus (C++ / UMG). Starts after gameplay. |
| characters | `Content\KachiWars\Characters\**`, `Tools\Scripts\characters\**`, Blender work in `C:\Users\My PC\Documents\Kachi Wars\UnrealRig\**` | meshes, Unreal skeleton binding, IK Rig/Retargeter, Anim BPs, montages, physics assets |
| arena | `Content\KachiWars\Maps\**`, `Content\KachiWars\Environment\**`, `[/Script/Engine.RendererSettings]` section of `Config\DefaultEngine.ini` | level, materials, lighting, post-process, nav mesh bounds |
| kachi classes (added 2026-12-05) | `Content\KachiWars\Characters\Kachi\Gear\**`, `Source\KachiWars\Moba\Equipment\**` (new files only), ABP_Kachi locomotion | Kachi walk-cycle fix, 10 class armour sets/weapons + variation; integration applies its hook into hero spawning |
| vfx | `Content\KachiWars\VFX\**` | Niagara systems + their materials/textures |
| audio | `Content\KachiWars\Audio\**` | sound waves, attenuation, sound classes |
Each area may keep its own test maps inside its own folder (e.g. `Content\KachiWars\Characters\Test\`, `Content\KachiWars\VFX\Test\`);
gameplay owns `Content\KachiWars\Maps\Dev\**` for its test maps.
Do not edit the template folders (`Content\TopDown`, `Content\Characters`, `Content\Variant_*`, `Source\KachiWars\Variant_*`) — copy what you need into your own area.
`Source\KachiWars\Tools\**` (auto-screenshot) is shared infrastructure: do not modify.
Editing a shared ini: re-read the file right before a small targeted edit; never rewrite the whole file.

## 3. Units & axes
- 1 three.js unit = **1 m = 100 Unreal units (cm)**. Mapping: Unreal X = three.x·100, Unreal Y = three.z·100, Unreal Z = three.y·100.
  (three.js north = −Z ⇒ Unreal −Y.) Keep this exact mapping everywhere so spec coordinates convert mechanically.
- Teams: `0 = Red` (player team, WEST base, x = −42 m), `1 = Blue` (enemy, EAST base, x = +42 m), `2 = Neutral`.
  Colours: Red `#CF151A`, Blue `#1D8FE1`, brand navy `#0C304A`, cyan accent `#00E5FF`, emerald `#00FF9D`, gold `#FFC83D`.
- The map is ONE 110 × 80 m coliseum (spec §2), not a three-lane MOBA: centre dais, two mirrored bases, perimeter walls,
  camps, boss pits, rune shrines. Minions march in a straight line toward the enemy base (spec §5).

## 4. Level markers (arena places them; gameplay reads them — no hard references between the two)
The arena level contains `TargetPoint` actors with these **Actor Tags** (exact strings), at the spec §2 coordinates:
- `KW.HeroSpawn.Red.<N>`, `KW.HeroSpawn.Blue.<N>` (N = 1..5; near the fountains)
- `KW.Core.Red` (−46,0), `KW.Core.Blue` (+46,0); `KW.Fountain.Red` (−39,0), `KW.Fountain.Blue` (+39,0)
- `KW.Turret.<Team>.<N>` at (±31.8, ±9.4); `KW.Portal.<Team>`; `KW.Teleport.<Team>.Base` / `KW.Teleport.<Team>.Mid`
- `KW.MinionSpawn.<Team>.<N>` (a few points in front of each base) and `KW.MinionGoal.<Team>` (the enemy-side march target, x = ±37)
- `KW.Pillar.<N>` (±9.5, ±9.5) — the destructible wall-slam pillars are spawned by gameplay at these points
- `KW.Camp.<CampId>` (ids from spec §6), `KW.Boss.<BossId>` (pits at (0,∓33) and centre), `KW.Rune.North` (0,−24), `KW.Rune.South` (0,+24)
- `KW.Shop.<Team>`, `KW.SecretShop.West` (−24,−30), `KW.SecretShop.East` (24,30)
- `KW.CameraBounds.Min` / `KW.CameraBounds.Max` (two points bounding the RTS camera focus, spec: X ±52, Z ±38)
The arena also places a `NavMeshBoundsVolume` covering all walkable ground, an unbound `PostProcessVolume`, lights, sky/fog,
and static blocking geometry (walls, dais edges) so the nav mesh is correct. Gameplay spawns every gameplay actor at runtime
from these markers (the level never references C++ classes).

## 4b. Names
The web build borrows names from other franchises (e.g. Mogul Khan, Menos Grande, Nine-Tails, Divine Rapier, Infinity Gauntlet,
"Fight of Characters"). In Unreal use ORIGINAL names: keep the mechanic and numbers, rename the thing (e.g. `KW.Boss.NorthTitan`,
`KW.Boss.SouthWarlord`, `KW.Boss.Calamity`). Kachi's own class/skill names that are original may stay.

## 5. Asset names gameplay/ui will load by path (soft references; missing asset ⇒ log a warning and continue)
Characters: Kachi gets her own skeleton `/Game/KachiWars/Characters/Kachi/SK_Kachi` that uses the **UE5 mannequin bone names and
hierarchy** (pelvis, spine_01..05, neck_01/02, head, clavicle/upperarm/lowerarm/hand + full fingers, thigh/calf/foot/ball, `_l`/`_r`)
plus extra hair bones `ponytail_01`..`ponytail_NN` under `head`. Epic (and Mixamo) animations reach her through an IK Retargeter
(`/Game/KachiWars/Characters/Kachi/Rig/RTG_Manny_to_Kachi`). If the mesh has a `ponytail_01` bone, gameplay enables simulated physics on
the bodies below it (`SetAllBodiesBelowSimulatePhysics` + blend weight ≈ 0.8) unless the AnimBP already drives the ponytail.
- `/Game/KachiWars/Characters/Kachi/SKM_Kachi` (SkeletalMesh), `/Game/KachiWars/Characters/Kachi/ABP_Kachi` (AnimBlueprint, class `ABP_Kachi_C`)
- Montages in `/Game/KachiWars/Characters/Kachi/Montages/`: `AM_Kachi_BasicAttack` (combo, sections `A1`,`A2`,`A3`), one per skill slot `AM_Kachi_Q` (Fastest Fist dash punch), `AM_Kachi_W` (Wind Cyclone spin), `AM_Kachi_E` (One-Hand Smash ground slam), `AM_Kachi_D` (Power Enhancement power-up), `AM_Kachi_R` (Meteor Strike leap/call-down), `AM_Kachi_F` (Supercyan Aura awakening), plus `AM_Kachi_FlashStep`, `AM_Kachi_Parry`, `AM_Kachi_Recall` (looping channel), `AM_Kachi_HitReact`, `AM_Kachi_Stun` (loop), `AM_Kachi_Death`, `AM_Kachi_Victory`.
- All heroes (player and AI bots) use SKM_Kachi + ABP_Kachi (bots are other Kachi class forms, tinted by team) — same as the web build.
- Until character assets exist, gameplay must fall back to `/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple` with the template's mannequin AnimBP so everything stays testable.
- Every attack/skill montage has a **PlayMontageNotify named `Hit`** at the damage frame (and `Release` for projectile launches). Gameplay applies damage/spawns projectiles on these names.
- Minion robot: `/Game/KachiWars/Characters/MinionRobot/SKM_MinionRobot`, `ABP_MinionRobot`, `AM_MinionRobot_Attack` (notify `Hit`), `AM_MinionRobot_Death`
- GPU monster: `/Game/KachiWars/Characters/GpuMonster/SKM_GpuMonster`, `ABP_GpuMonster`, `AM_GpuMonster_Attack` (notify `Hit`), `AM_GpuMonster_Death`
- Anim BPs drive locomotion from the owning Character's velocity (`GetVelocity().Size2D()`) and `IsFalling` — no gameplay variables required.
- Robots are not humanoid: they get their own Unreal-authored skeleton (created with SkeletonModifier / Skeletal Editor), and procedural motion via Control Rig where useful.
VFX (Niagara, `/Game/KachiWars/VFX/`). Slice set (spec §11 archetypes, original look, no Unity-pack textures): `NS_FistFlurry`, `NS_CycloneVortex`, `NS_MeteorCrash`, `NS_SupercyanAura_Loop` (awakening aura), `NS_PowerEnhancement`, `NS_GroundSmash`, `NS_FlashStep`, `NS_Parry`, `NS_Recall_Loop`, `NS_HitImpact`, `NS_CritImpact`, `NS_BasicProjectile`, `NS_MinionShot`, `NS_LevelUp`, `NS_Death`, `NS_Respawn`, `NS_MoveClick` (cyan), `NS_AttackClick` (red), `NS_Heal_Loop` (fountain), `NS_Shield`, `NS_Stun_Loop`, `NS_RuneHaste_Loop`, `NS_RuneDoubleDamage_Loop`, `NS_BossTelegraph_Circle`, `NS_PillarBreak`, `NS_CoreExplosion`.
Every system exposes User parameters `User.Color` (LinearColor), `User.Scale` (float, 1 = default size), and, where it has a direction or length, `User.Target` (Vector, world) and `User.Radius` (float, cm). Systems must auto-complete (no infinite loops) unless named `*_Loop`.
Audio: `/Game/KachiWars/Audio/SFX/SW_<name>` mirroring the web SFX file names (`attack_1` → `SW_Attack_1`).
UI: HUD class `/Script/KachiWars.KWHUD` (C++), portraits imported to `/Game/KachiWars/UI/Portraits/T_Kachi_<Expression>`.
Skill icons (owner-supplied "Cosmic & Arcane RPG Spell Icons Pack", added 2026-12-05) — the HUD skill bar, chips and tooltips MUST use these
(textures, UI group, 256 px; importer `Tools\Scripts\ui_icons\import_skill_icons.py`, sources in `SourceArt\SkillIcons\`):
`/Game/KachiWars/UI/SkillIcons/Kachi/T_Icon_Kachi_BasicAttack`, `T_Icon_Kachi_Q_FastestFist`, `T_Icon_Kachi_W_WindCyclone`,
`T_Icon_Kachi_E_OneHandSmash`, `T_Icon_Kachi_D_PowerEnhancement`, `T_Icon_Kachi_R_MeteorStrike`, `T_Icon_Kachi_F_SupercyanAura`,
`T_Icon_Kachi_FlashStep`, `T_Icon_Kachi_Parry`, `T_Icon_Kachi_Recall`, `T_Icon_Kachi_LimitBurst`.
24 spare icons from the same pack for bot classes/items/runes: `/Game/KachiWars/UI/SkillIcons/Arcane/T_Icon_Arcane_01`..`_24`.
The square icons have their own ornate frame: draw them full-bleed in the slot, cooldown sweep on top, key label below.
Do NOT use the numbered icons in `Kachi Wars\skillIcon\skillIcon\5000000xx_*.png` — owner says they were downloaded from elsewhere
(no licence; they look extracted from another game's client). Excluded unless the owner later supplies a licence.
Maps: `/Game/KachiWars/Maps/L_Arena` (main match), `/Game/KachiWars/Maps/L_MainMenu` (optional).

## 6. Rigging policy (user direction)
Do NOT reuse the custom bones from the web build (VRM 54-bone rig, POYAH 21-bone robot rig) or from `Kachi Wars\Prepped`.
Strip skeletons and re-rig with Unreal's rigging: humanoids bound to the UE5 mannequin skeleton, animated by Epic's animation
library (`/Game/Characters/Mannequins/Anims`, `/Game/Variant_Combat/Anims`) through IK Rig / IK Retargeter, physics-driven
secondary motion (ponytail) and Control Rig for procedural parts. Animation and skill effects must look better than the web build.

## 7. Content policy
Use `Kachi_Final.vrm` (owner confirmed it is theirs) as the source mesh for Kachi.
Do not import the web build's announcer MP3s (`public/assets/audio/announcer/*`) — they are described as ripped DotA clips.
Unity-pack VFX textures may be used only as reference for look; author new Niagara/materials.
The web build's Mixamo animation FBX files (walk/run/punch/block) may be retargeted. Brand art (portraits, PC Worth logos, tech textures) is the owner's.
Web SFX MP3s have unknown provenance — do not ship them; if sound is needed, synthesize or leave hooks.

## 8. Tooling notes
- The Unreal editor UI is closed during this work; do not rely on the Unreal MCP connection. Everything goes through `kw_run.ps1`.
- Graph editing from Python (Anim Blueprints, Control Rig, Niagara, UMG) is limited in the stock API. Epic's experimental toolsets ship
  Python helpers that do it — read them for working patterns: `C:\Program Files\Epic Games\UE_5.8\Engine\Plugins\Experimental\Toolsets\*\Content\Python\`
  (AnimationAssistantToolset, NiagaraToolsets, UMGToolSet, EditorToolset ...). They load in the headless editor; import their packages in your script.
- Blender 5.2 for mesh work (headless): `"C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" -b --factory-startup --python-exit-code 1 -P script.py`.
- Web-build source assets: `C:\Users\My PC\Documents\Simso Project\PCWorthMobaArena\public\assets\` (copy, never modify).
- C++ compiles with VS 2026 (MSVC 14.51, newer than Epic's preferred version — that warning is expected).
- If a build fails because of errors in files OUTSIDE your area, do not touch them: wait a few minutes and rebuild (their owner is mid-edit).
  Keep your own code compiling after every step.
- Write a hand-off note when you finish: `Docs\Handoff\<area>.md` (what exists, how to re-run your scripts, known gaps).
