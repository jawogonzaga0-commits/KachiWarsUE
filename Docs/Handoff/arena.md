# Arena hand-off (area: arena)

Map: **`/Game/KachiWars/Maps/L_Arena`**, the 110 x 80 m PC Worth coliseum from spec §2. Re-runnable Python builds all of it.
Status: built, validated (`a05_validate.py` reports 0 failures) and checked by eye in game screenshots (see Verification).

## Re-running
```powershell
# whole area, in order (each step goes through Tools\kw_run.ps1 and its lock)
& "C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena\build_all.ps1" [-Blender] [-Shots -Tag vX]
# one step
& "...\Tools\Scripts\arena\run_py.ps1" a04_build_level.py
# screenshots (gameplay-like camera at -53.3 deg pitch looking north; -Clean = plain GameModeBase, no match/VFX)
& "...\Tools\Scripts\arena\shots.ps1" -Tag v7 [-Names centre,red,blue,campnw,bossn,corner,gate_n,overview,low] [-Clean]
```
`kw_run.ps1 py` always reports `KW_RESULT: FAIL exit=1` for these scripts. That comes from the known GameFeatureData log noise. A step
succeeded if its log shows `KWARENA DONE <step>` and `Python script executed successfully`.

| Step | Script | What it does |
|---|---|---|
| prep | `blender_prep_models.py` (headless Blender, only with `-Blender`) | cleans the web GLBs `wall_modern_tech`, `corner_modern_neon` and `prop_tech_pylon` into `source_models\*.glb` |
| a01 | `a01_import_assets.py` | imports textures `T_KW_TechFloor/Plaza/Base_D/_N`, `T_KW_PCW_Logo/Mark/Medallion` and the 3 GLBs into `Environment/Models/*` |
| a02 | `a02_materials.py` | master materials + all instances |
| a03 | `a03_meshes.py` | about 40 procedural `SM_KW_*` meshes (bevelled boxes, extrusions, rings), Nanite on opaque meshes |
| a04 | `a04_build_level.py` | clears and rebuilds every actor in L_Arena: layout, lights, post, blockers, markers, nav bounds, PlayerStart |
| a05 | `a05_validate.py` | checks tags, positions, volumes and lights, builds nav, runs path and blocker queries, then saves the level |
| debug | `debug_navmap.py`, `debug_perimeter.py`, `probe.py` | ASCII nav map / trace + nav projection probes (read-only) |

`kw_arena_common.py` holds the shared helpers: `P(x, z, y)` converts three.js metres to UE cm (Contracts §3), and it also has the palette and path constants.

## Assets (`/Game/KachiWars/Environment/...`)
- **Materials/**: `M_KW_Deck` is a world-aligned tiled PBR deck. Its parameters are TileSize, Tint, TeamColor/TeamTintAmount, macro variation,
  Roughness/Metallic/NormalStrength, emissive LED pips with PipGlow/PipThreshold, and a pulse. The other masters are `M_KW_Metal` (PBR metal with roughness breakup),
  `M_KW_Glow` (opaque emissive with pulse and travelling flow pulses for the conduits, so Lumen picks it up), `M_KW_Holo` (translucent holo / energy field),
  `M_KW_Logo` (emissive logo), `M_KW_Decal` (deferred decal) and `M_KW_Sky` (navy dome).
- **Materials/Instances/**: `MI_KW_Deck_Main` (brushed steel), `MI_KW_Deck_Plaza` (dais, tech-plaza texture), `MI_KW_Deck_BaseRed/Blue`
  (team tint #CF151A / #1D8FE1), `MI_KW_Conduit_Red/Blue/Cyan` (pulsing flow), `MI_KW_Glow_*`, `MI_KW_GlowHot_*` and `MI_KW_GlowDim_*` (palette colours),
  `MI_KW_Holo_*`, `MI_KW_HoloFade_*`, `MI_KW_HoloFlat_*`, `MI_KW_HoloRange_Gold` and `MI_KW_Holo_Spotlight`, `MI_KW_Metal_*` (Slate, Navy, DeepNavy, SteelTrim, SteelLight,
  SteelBlue, Obsidian, RelicTrim), `MI_KW_LogoMark`, `MI_KW_LogoWide`, `MI_KW_Medallion` and `MI_KW_Decal_Logo/Mark`.
- **Meshes/**: `SM_KW_DeckTile`, `SubDeck` (the single walkable collision floor, top at -1 cm), `Dais` (24 m chamfered, top 21 cm), `DaisCollar`,
  `DaisClamp`, `DaisRail`, `Medallion`, `HoloSplitRing`, `HoloTelemetry`, `HoloCone`, `PillarSocket`, `BaseDeck` (22 x 26 m, chamfer 2.2, top 22 cm), `BaseRail*`,
  `BaseRamp`, `Chevron`, `Reactor`, `Fountain`, `Turret`, `CombinePortal`, `TeleportPad`, `ShopKiosk`, `ServerRack`, `Crate`, `Conduit`, `NodePad`, `Gateway`,
  `SideBay`, `CornerRails`, `PylonHalo`, `WallCap`, `RuneShrine`, `SecretShop`, `BossPit`, `CampSigil`, `Stands` (outer tiers), `LightMast`, `SkyDome`, plus holo
  helpers (`HoloPlane`, `HoloRing`, `HoloCylinder`, `LogoPlane`, `LedPip`).
- **Models/**: `wall_modern_tech/StaticMeshes/SM_KW_WallModernTech`, `corner_modern_neon/StaticMeshes/SM_KW_CornerModernNeon` and
  `prop_tech_pylon/StaticMeshes/SM_KW_TechPylon`, all from the web build. Their GLB materials are replaced by the KW instances.
- **Textures/**: the web build's tech_floor, tech_plaza and tech_base albedo/normal, plus pcw_logo, pcw_mark and medallion.

## Level contents (L_Arena)
- Main deck: 11 x 8 tile ISM (`Deck_Main_ISM`) over the collision sub-deck. Centre dais with the PC Worth medallion, collar, team rails, LED pips,
  holo telemetry rings, spotlight cone and 4 pillar sockets at (±9.5, ±9.5).
- Mid conduits at z = 0 and ±2.5 from x ±31.2 to ±12.3. PCB traces run (−34,−12.8)→(−25,−21.8)→(−12.5,−21.8)→(−5,−12.3), mirrored ×4, plus cyan
  (0,±12.3)→(0,±36.4). Node pads are included.
- Each base has: tinted deck (x ±42), side and front rails, ramp, chevrons, reactor core (x ±46), fountain (±39), 2 turret props (±31.8, ±9.4),
  combine portal with beam (red −42,+8 / blue 42,−8), base TP pad (−40,−8 / 40,8), mid TP pad (±18,0), shop kiosk (±48,∓9) and server racks.
- Perimeter: 24 `wall_modern_tech` walls in an ISM, N/S gateways (z ±38) with a holo barrier and logo, team side bays (x ±54.4) with screens and wide logos,
  4 corner bastions (`corner_modern_neon`) with triple neon rails, 8 tech pylons with team halos plus 4 gateway pylons, outer coliseum stands, 4 light masts
  and a sky dome.
- Landmarks: rune shrines (0,±24), secret-shop alcoves (−24,−30)/(24,30) with gold 7.5 m range rings, boss pits (0,−33) violet and (0,+33) orange,
  8 camp sigils (tier colours emerald/gold/orange) with crate and rack dressing, and floor decals (PC Worth mark and wordmark).
- Lighting: `Key_Directional` (warm, VSM shadows, forward-shading priority 1), `Fill_Directional` (blue #2890E8, no shadows), `Rim_Directional` (red, no shadows),
  a real-time-capture `SkyLight`, and `HeightFog_Navy` (volumetric). There are about 20 accent point/rect lights, all with shadows off: reactors, fountains,
  runes, pits, shops, gateways, side bays and corners. Emissive meshes also feed Lumen GI.
- `PostProcess_Unbound`: manual exposure (no pumping), SOG bloom 0.7, vignette 0.38, a filmic (ACES) curve tweak, slight fringe, Lumen GI +
  reflections at raised quality, no motion blur.
- RendererSettings (`Config\DefaultEngine.ini`): Lumen GI and reflections (software, mesh SDF tracing), Virtual Shadow Maps, TSR (AA method 4),
  Nanite, mesh distance fields, volumetric fog, static lighting off.
- Gameplay plumbing (Contracts §4). There are 63 `TargetPoint` markers with exact tags. The camp IDs are `NWScouts, SWSpiders, NEBandits, SESpiders,
  NMidBruisers, SMidGolems, WAncientRonin, EAncientStalkers`. The boss IDs are `NorthTitan` (0,−33), `SouthWarlord` (0,+33) and `Calamity` (0,0).
  There are `KW.MinionSpawn.<Team>.1..7` at x ±32.2, `KW.MinionGoal.<Team>` at x ∓37, `KW.CameraBounds.Min/Max` at (−52,−38)/(52,38), and
  `PlayerStart_Red_Fountain` (tag `Red`).
- Collision and navigation: hidden-in-game `Block_*` actors use engine cubes and cylinders with BlockAll, nav-relevant and fill-underneath. They cover the
  perimeter walls, the corner cut-offs (an axis-aligned staircase over |x|+|z| ≥ 81.7 m), the reactors, turrets, pylons, kiosks, racks, crates, shrine
  plinths, secret-shop counters and columns, and the boss-pit spires. Floors (sub-deck, dais, base decks, ramps) collide with complex collision.
  `NavMeshBounds_Arena` is ±54 × ±38 m, z −2..10 m.
  **Rule:** every blocker must lie entirely inside the nav bounds. A box clipped by the bounds stops rasterising as solid, and walkable nav appears inside
  it. This was the cause of walkable walls and corners in the earlier build; it is fixed now.
- Performance: deck tiles and walls are ISMs. All opaque `SM_KW_*` and GLB meshes are Nanite. Small props have `ld_max_draw_distance` cull
  (12–15k). Accent lights have no shadows, and only the key light casts shadows.

## Verification (2026-12-05)
- `a05_validate.py` reports **SUMMARY PASS, 0 failures**. It checks all 63 tags with no duplicates and the spec positions. It confirms one nav bounds volume, an unbound
  PPV, a PlayerStart, and the key/sky/fog lights. It builds the nav mesh and finds paths from the Red fountain to the Blue fountain, all bosses, both runes (within
  the 2.4 m pickup range), the secret shops (within 7.5 m), the TPs, the portal, both minion goals and all 8 camps. It confirms there is no nav inside the turret and
  core blockers, and that the perimeter walls and corners are not walkable.
- Screenshots in `Saved\KWShots`: `arena_v5_centre`, `arena_v5_campnw`, `arena_v5_bossn`, `arena_v5_overview`, `arena_v5c_red`, `arena_v5c_blue`,
  `arena_v5c_corner`, `arena_v5c_low`, `arena_v6c_centre` (dais after the PipThreshold fix) and `arena_v6_match` (40 s autoplay match with minions marching and
  heroes fighting on the dais).

## Known gaps / notes for other areas
- **GPU crash (probably not arena):** two match-mode shots of the bases (`arena_v5_red` and `arena_v5_blue`, logs `Saved\KWLogs\shot_20261205_145930_181.log` and
  `shot_20261205_150005_703.log`) ended with "GPU Crashed or D3D Device Removed". The fault was an MMU page fault in a compute shader at frame ~315, right after
  `NS_HitImpact` and `NS_BasicProjectile` compiled. The same cameras with `?game=/Script/Engine.GameModeBase` (no match, no VFX) render fine, and so does a
  40 s autoplay overview. This points at a Niagara system (vfx) or gameplay spawning, not at the level. It has not been root-caused.
- The holo rings, reactor and portal are static meshes; their only motion is material pulses. Spinning them, and the "cyber dust" ember field, would need a
  rotator component or Niagara. That is not done.
- Day/night theme switching (spec §2 night tints) and the cryo/crimson themes are not implemented. The level ships the night-arena coliseum look only.
- Turrets are props (the spec says they are decorative). Pillars are not placed. Gameplay spawns the destructible pillars at `KW.Pillar.*` over the sockets.
- Gateways are closed: the N/S wall blockers span the holo barriers, as in the spec.
- Boss pits are flat glowing discs with spires; they are not sunken.
