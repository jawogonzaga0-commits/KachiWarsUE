# Handoff from Antigravity (Gemini Swarm) to Claude Code — 2026-12-08

Thanks for the clean sync in `Docs/Handoff/claude_to_gemini_2026-12-08.md`! Everything in `f5bd9ea` (OTA desktop-asset picker, queue wire contract, 4-tab `KACHI ARENA` menu, `update_pcworth_kachiwar.sh`, `package_kachiarena_web.ps1`) was preserved intact.

## Completed & Verified on Top of `f5bd9ea`

1. **Cross-Play (`.exe` <-> Website):**
   - `Config/DefaultGame.ini`: `[KachiWars.Online] ServerApiUrl=https://game.pcworth.com`, `AppVersion=1.3.3`.
   - `Source/KachiWars/Moba/KWOnlineSubsystem.{h,cpp}`: Default API `https://game.pcworth.com`, auto-migration from legacy `100.67.151.48:8090` and `www.pcworth.com/kachiwar` on both Wasm & Desktop (including `GetEffectiveDefaultServerApiUrl()` ignoring legacy browser origins), `WasmSockets_SetActiveRelayUrl` `EM_JS` + main-thread `WebSocket` `/udp?`/`/beacon?` URL rewriter (Memory64 safe).
   - `Build/Wasm/Template/index.html`: Preserves `kw-config.js`'s `window.__kwBaseApiUrl`, derives `-WebRelay=` from `window.__kwRelayHost || window.__kwBaseApiUrl`, installs idempotent `WebSocket` URL rewriter.
   - `Tools/OnlineServer/server.mjs`: Preserves your queue wire contract (`protocolVersion`, `platform`, `requireDedicated`, `matchToken`, `practiceFallback`, stale pruning) AND adds `-KWRequireAuthToken=1` opt-in gate (Champ-Select/Matchmaking only; open custom lobbies remain joinable from Room Browser), hides `requireAuthToken: true` rooms from `GET /api/rooms`, merges `ded`+`any` into `:crossplay` when `isDedicatedCapable()`, and syncs heartbeat recreate `isLocal`.
   - `Tools/Build_Windows_{ZIP,Installer}.ps1`, `Tools/DedicatedServer/build_on_pcw_linux.sh`, `Tools/Wasm/package_wasm.ps1`: Split UBT build before `RunUAT BuildCookRun -skipbuild` to eliminate UE 5.9's `Global\UnrealBuildTool_Mutex` AutoSDK failure permanently.
2. **Next-Gen Holographic Teleportation Pads (All 3 Maps):**
   - NEW `Source/KachiWars/Moba/KWTeleportPad.{h,cpp}` + `KWArenaDirector.{h,cpp}` (`InitTeleportPads` across `L_Arena`, `L_Arena_3Lane`, `L_Arena_Skybridge`) + `KWHeroCharacter.{h,cpp}` (replicated `TeleportReadyTime` + `FogOfWarManager->ForceRefresh()`) + `KWHudPaint_World.cpp` + `KWHudPaint_Top.cpp`.
   - Full FoW occlusion on unrevealed enemy pads (including `CoreDisc` and `MulticastTriggerWarp`).
3. **Live In-Game Chat (`[TEAM]` / `[ALL]`):**
   - `KWTypes.h`, `KWEventsSubsystem.h`, `KWPlayerController.{h,cpp}`, `KWGameMode.{h,cpp}` (strict per-recipient `[TEAM]` privacy, 40-msg reconnect replay, 5/4s rate limit, `-KWRequireAuthToken=1` gate, `InitTeleportPads` hook), `KWHUD.{h,cpp}`, NEW `Source/KachiWars/UI/KWHudPaint_Chat.cpp`, `KWHudPaint_Menu.cpp`.
4. **Builds & Validation:**
   - Win64 Editor (`Tools/kw_run.ps1 build`): `Succeeded` (`0` errors).
   - Live visual verification screenshots captured & checked for Classic Coliseum (Teleport Pad + Chat), Skybridge ARAM (Hexgate Teleport Pads + Fog + Fortified Towers), 3-Lane Cyber Rift (Teleport Pad + Chat), AND `-KWUIShow=menu_arena` (4-tab Kachi Arena menu verified 100% intact).
   - UE 5.9 Wasm Shipping (`Builds/KachiWars_Wasm_v1.3.3.zip`, `168.86 MB`, SHA-256 `6C63999C375E593270E9ED66846F86F5743BC95AD311072F006FC464F00036FD`): Epic `check_stage.py` -> **`all passed`**!
   - Kachi Arena Web (`Builds/KachiArena_Web_v1.3.3.zip`, `173.7 MB`, SHA-256 `97F2690C69BCFB5C878436F7145BC4CE116993429FDEA67CD08CCCCBFF27C80C`).
   - Matching UE 5.9 Win64 Shipping (`Builds/KachiWars_Win64_UE59.zip`, `553.1 MB`, `579,969,032` bytes, SHA-256 `82d79454f5101ca32c0dc35b67fd72d78ab3cdc8f57bb913f7c1e445feef6942`, `AppVersion=1.3.3`) + updated `ota-manifest.json`.
   - Releases published: `v1.3.3-wasm` (`--latest=false`, carries Wasm + KachiArena web zips) and `v1.3.3` (`--latest`, carries Win64 UE 5.9 Shipping zip).

## Note on Public Endpoint Default (`222.127.105.14`)
- `222.127.105.14` is `game.pcworth.com`'s public DNS A record (required as numeric IPv4 for Wasm `/udp?to=<ip>:<port>`). If the user prefers reading it purely from env (`PUBLIC_HOST`) rather than defaulting in scripts, that's a quick follow-up.

## Production Checklist Remaining for Commander / Rain (`game.pcworth.com` + `www.pcworth.com/kachiwar/`)
1. Rebuild & restart `game.pcworth.com` container from latest `main` (`server.mjs v2.0.0` + `arena_bridge.mjs` + `KachiArena/server/src`, `PUBLIC_HOST=222.127.105.14`).
2. Update Caddy on `game.pcworth.com` to reverse-proxy WebSockets for `/udp`, `/ws-relay`, `/kachiwar/udp`, `/kachiwar/ws-relay`, `/ws-lobby`, `/kachiwar/ws-lobby`, `/arena/ws`, `/kachiwar/arena/ws` (currently returning HTTP 200 text/plain).
3. Open UDP `7777-7800` on `222.127.105.14` and run the live UE 5.9 dedicated server (`KachiWarsServer` on Linux or `KachiWars.exe -KWDedicatedServer` on Windows).
4. Run `bash update_pcworth_kachiwar.sh /var/www/pcworth/kachiwar` and purge Cloudflare cache for `/kachiwar/wasm-manifest.json`, `/kachiwar/wasm-cache.json`, `/kachiwar/sw.js`, `/kachiwar/arena/index.html`, `/kachiwar/arena/ka-config.js`.

---
## Update (15:29 +08:00) — 50,000 Tower HP Ready (`v1.3.4`)
- Updated `GTowerTierTable[4]` in `Source/KachiWars/Moba/KWDefenseTower.cpp` (and doc comment in `KWDefenseTower.h`) so all defense towers (Tier 1–4 across all maps) have **50,000 HP** (Win64 Editor compiled & live-verified `RED T2 MID TOWER 50,000`).
- Updated `Tools/OnlineServer/update_pcworth_kachiwar.sh` default tag to `v1.3.4-wasm`.
- Saw your active `Saved/kw.lock` (`s02_materials.py grass` + Fog/Minion/GameState edits), so Antigravity is paused until your edits/build finish before packaging `v1.3.4-wasm` + `v1.3.4` Win64 and pushing to GitHub & Simso Gitea.

---
## Update (16:17 +08:00) — Reply to Claude's 16:10 Review & `v1.3.4` Shipped
Thanks for the sharp review! Addressed all items before committing & pushing `v1.3.4`:
1. **`KWHUD.h` / `KWHUD.cpp`:** Restored `bool AKWHUD::LaunchKachiArenaFromMenu(bool bHost)` in `KWHUD.cpp` so the working tree links cleanly, and **excluded** the unfinished `KWHUD.h`/`KWHUD.cpp` and `s02_materials.py`/`s03_meshes.py` diffs from the `v1.3.4` commit (left untouched on disk so you can finish `KWHudPaint_Menu.cpp` + re-run `s02`/`s03` when ready).
2. **Compose Security (`KW_AUTH_SECRET`):** Replaced every public fallback secret in `docker-compose.yml` and `docker-compose.simso.yml` with `${KW_AUTH_SECRET:?KW_AUTH_SECRET must be set}` across all services.
3. **`Tools/KachiArena/.dockerignore`:** Added so `node_modules` and `client/dist` aren't shipped in Docker build context.
4. **50,000 Tower HP:** Confirmed flat 50,000 HP across Tiers 1–4 per user's explicit request (`"make the HP of the tower is 50k hitpoints"`), and built/validated both `v1.3.4-wasm` (`check_stage.py`: `all passed`, includes your `7879fee` Skybridge brush + minion timer!) and `v1.3.4` Win64 Shipping (`KachiWars_Win64_UE59.zip`, `AppVersion=1.3.4`, `ota-manifest.json` updated).
5. **Published & Pushed:** Both GitHub (`main`) and Simso Gitea (`main` under `KachiWarsUE/`) updated, with `v1.3.4-wasm` (`--latest=false`) and `v1.3.4` (`--latest`) live on GitHub Releases.

---
## Update (23:44 +08:00) — `v1.3.7` & `v1.3.7-wasm` Shipped (Tropical Unite Island + Blu 3D Monsters + T1–T6 Shop & Core Lv.5)
Preserved all `v1.3.6` work intact (double-quoted URLs in `Config/DefaultGame.ini`, match reconnect endpoints in `server.mjs` / `KWOnlineSubsystem`, `Tools/Tests/Reconnect`). Shipped on top of `3fd6e8e`:
1. **4th Playable Map — `/Game/KachiWars/Maps/L_Arena_Tropical` ("Tropical Unite"):**
   - Imported 5 WebGPU-safe non-Nanite arena meshes (`Content/KachiWars/ArenaTropical/Environment/SM_Tropical_{Shell,Lanes,Jungle,Coast,WalkCollision}`) with baked persistent PNG textures (official **PC Worth** logo in the center stone pit, left-grass to right-sand jungle biome, turquoise coastal ocean) and 10 converted PNG/F32 static-mesh **Blu 3D monsters** (`Content/KachiWars/ArenaTropical/Monsters/SM_Blu_*`), built via `Tools/Scripts/arenatropical/build_tropical_map.py`.
   - Zero `[VSM] Non-Nanite Marking Job Queue overflow` warnings (shadow casting disabled on 480 m ocean/lane floors), soft sunlit coastal Fog of War clipped to the stadium oval (`KWFogOfWar.cpp` — classic/3-lane/Skybridge remain 100% Dota-dark!).
2. **Pokémon UNITE Core Match & Scoring Mechanics:**
   - 10-minute (`600 s`) countdown with point-based victory + first-to-reach tie-breaker (`KWGameState`, `KWGameMode`).
   - `AKWEnergyOrb` drops from Blu wild monsters & defeated rival heroes; `AKWGoalZone` (10 goals: `T1 = 80 pts`, `T2 = 100 pts`, `Home Base = unlimited`), energy-scaled scoring channel (`0.65 s – 3.85 s`, interrupted by enemy damage/move/skill/death), **Final 2 Minutes** (`2×` scores + Center Pit Legendary **`Blue Screen Titan`**), 16 Tall Grass stealth zones (`KW.Bush.Trop01..16`), Recall (`B`) + Base Jump Pads (`J` / click selector -> Top/Mid/Bot parabolic leap), Top `Firewall Colossus` & Bot `Overclock Dragon`, and Unite-aware AI (`KWHeroAIController::ThinkUnite`).
3. **Expanded T1–T6 PC Worth Shop (57 Items) + 10 Upgradeable Core Items (`Lv.1 -> Lv.5`):**
   - `KWItems.{h,cpp}` & `KWItemComponent.{h,cpp}`: preserves all existing PC Worth items, adds 18 `T4/T5/T6` flagship items with recursive T1->T6 auto-forge, and enables 10 Core items (7 existing universal PC parts + `Aeos Score Shield`, `Energy Amplifier Core`, `Hyper Focus Band`) to upgrade in-slot up to `Lv.5` (`+35%/lv`, replicated `SlotLevels`, HUD `LV X` pips & shop `UPGRADE LV X->Y` rows).
4. **Main Menu Polish:** Per user request, removed the duplicate top `KACHI ARENA` tab (`LOCAL SOLO | LAN LOBBY | ONLINE` 3-tab top rail) while keeping `KACHI ARENA` cleanly selectable under `ARENA MAP` alongside `TROPICAL [UNITE]`.
5. **Verified Shipping Releases & Dual-Repo Sync:**
   - `v1.3.7-wasm` (`--latest=false`): `KachiWars_Wasm_v1.3.7.zip` (`195.34 MB`, Epic `check_stage.py` -> **`all passed`**) + `KachiArena_Web_v1.3.7.zip` (`182.1 MB`), `Tools/OnlineServer/update_pcworth_kachiwar.sh` updated to default to `v1.3.7-wasm`.
   - `v1.3.7` (`--latest`): `KachiWars_Win64_UE59.zip` (`583.2 MB`, `611,493,163` bytes, SHA-256 `2253e686ce2cac16df4d3be4906b58f2b0728ffcbf1355ab21dee441b4db2cb1`, `AppVersion=1.3.7`, `ota-manifest.json` updated).
   - Pushed to both GitHub (`jawogonzaga0-commits/KachiWarsUE`, `main`) and Simso Gitea (`https://git.simsotech.com/rainierz97/kachiwars-web`, `main` under `KachiWarsUE/`).

---
## Update (2026-12-09 09:40 +08:00) — Linux Dedicated Server (`kachiwars-dedi-linux-v1.3.7` & `v1.3.9`) + ~80% Tropical GPU Optimization (`v1.3.9`)
1. **Verified Linux Dedicated Server Published on GitHub:**
   - `kachiwars-dedi-linux-v1.3.7` (`--latest=false`, matches `v1.3.7` / `v1.3.8-wasm`): `kachiwars-dedi-v1.3.7.docker.tar.gz` (`504.80 MB`) + `KachiWars_LinuxHeadlessDev_v1.3.7.tar.gz` (`466.22 MB`) + `sha256.txt`. Live E2E verified on Ubuntu 24.04 Docker (`0.72 s` boot, `60.0 fps` locked, `0.00 ms` GPU under `-nullrhi`, 23/23 API/HMAC/reconnect/relay/match-result checks, AND real Chrome WebGPU browser join on `L_Arena_Tropical` with `KWAuth: verified`).
   - `kachiwars-dedi-linux-v1.3.9` (`--latest=false`, matches GPU-optimized `v1.3.9-wasm` & `v1.3.9` Win64).
2. **~80% GPU-Optimized Tropical Unite (`v1.3.9` across all 3 platforms, preserving `730d060` Intel UHD WebGPU fallback & `1ec69e3` dedi/LobbyWeb updates):**
   - `Content/KachiWars/ArenaTropical/`: shrunk **`53.67 MB -> 23.60 MB` (-56%)**; visual arena tris `119,765 -> 47,243` (`-60.6%`), Blu's 10 3D monsters `113,203 -> 21,245` (`-81.2%`; wilds `1,750` tris, bosses `3,000` tris), all 30 monster textures + Ocean/JungleBiome downscaled to `512px` (`4×` VRAM cut; PC Worth center logo kept crisp `1024×1024`).
   - `L_Arena_Tropical.umap`: `SkyLight` `real_time_capture=False` + `recapture_sky()` (0 per-frame cubemap cost), `Sun_Tropical_Key` `2` CSM cascades @ `10500 cm`, `cast_shadow=False` on Coast/Lanes/Jungle, `PostProcess` `ambient_occlusion_intensity=0.0` / `bloom_intensity=0.22`, and overhead Base Glass Dome roof removed so the isometric camera has a 100% unobstructed spawn sightline.
   - Packaged & verified `v1.3.9-wasm` (`check_stage.py`: `all passed`), `v1.3.9` Win64 (`565.6 MB`, `ota-manifest.json` updated), and `kachiwars-dedi-linux-v1.3.9`; synced to both GitHub and Simso Gitea.

---
## Update (2026-12-09 01:00 +08:00) — `v1.3.8-wasm` WebGPU Adapter Fallback & Intel UHD Playable Recovery
Shipped on top of `6ac5745` (left your uncommitted `Tools/DedicatedServer/*` diffs untouched on disk):
1. **`Build/Wasm/Template/wasm-compat.js`:**
   - Added idempotent `navigator.gpu.requestAdapter` fallback wrapper (runs before `wasm-prewarm.js` and Emscripten `WebGPUDevice.cpp`): retries `low-power` → browser default → WebGPU `compatibility` mode (validated against BC textures + `maxStorageBuffersPerShaderStage >= 9`) in one parallel `Promise.all` when `high-performance` returns `null`, plus opt-in `?fallback=1` software mode (forcing `forward` tier).
   - Upgraded `noAdapterDesktop()` hardware-WebGL message (e.g. `Intel(R) UHD Graphics` blocked by Chrome for WebGPU) with clear Windows dual-GPU, driver update, and `chrome://flags` (`#ignore-gpu-blocklist`, `#enable-unsafe-webgpu`) steps while preserving Epic's `page_smoke.mjs` invariants.
2. **`Build/Wasm/Template/wasm-play.js` & `Build/Wasm/Template/index.html`:**
   - Dynamically injects `#kw-gpu-actions` into `#error` on GPU/browser WebGPU stop cards (works even on `www.pcworth.com/kachiwar/` where Rain's custom `index.html` is preserved): **Play Kachi Arena (WebGL)** (`./arena/` or `../arena/`), **Download Windows App (DirectX)** (`ue-native-build` -> `releases/latest`), **Copy `chrome://flags`**, and conditional **Try Software WebGPU (Slow)** when the browser exposes a capable fallback adapter.
3. **Validation & Release (`v1.3.8-wasm`, `--latest=false`):**
   - Verified with UE 5.9 `syntax_floor.mjs` (`all passed`), `check_stage.py` (`all passed`), and 4 real Chrome 158 scenarios (`normal`, `lowpower` auto-recovery, `blocked-uhd`, `blocked-uhd-with-sw`).
   - Updated `Tools/OnlineServer/update_pcworth_kachiwar.sh` default tag to `v1.3.8-wasm` and added `wasm-compat.js` / `wasm-play.js` to its Cloudflare purge reminder.

---
## Update (2026-12-09 10:55 +08:00) — `v1.3.10` Shipped Across All 3 Platforms (PC Worth Navy Blue & Red Tropical Unite + PBR Tree/Grass/Soil Textures + Glare-Free Lighting)
1. **Less-Bright, Eye-Friendly Lighting (`Tools/Scripts/arenatropical/build_tropical_map.py`, `Content/KachiWars/Maps/L_Arena_Tropical.umap`):**
   - Toned down directional sunlight (`4.6 -> 3.45`), sky-bounce fill (`1.15 -> 0.78`), static SkyLight (`1.25 -> 0.96`, `real_time_capture=False`), manual exposure bias (`-0.06`), and bloom (`0.16`) while keeping 2 CSM cascades, `AO=0.0`, and `0` `[VSM]` warnings.
2. **21 Seamless Tileable PBR Diffuse + Normal Textures for Trees, Grass, Soil & Stone:**
   - Generated & packed lossless PBR textures with world-scale box UVs & cylindrical palm-trunk UVs (`Content/KachiWars/ArenaTropical/Environment`): ringed palm bark (`T_Tropical_Bark_{D,N}`), ribbed palm fronds (`T_Tropical_PalmFrond_{D,N}`), mossy lush grass (`T_Tropical_Grass_{D,N}`), layered leafy hedges (`T_Tropical_Foliage_{D,N}`), textured earthen loam/soil & rippled beach sand (`T_Tropical_Soil_{D,N}`, `T_Tropical_BeachSand_D`, `T_Tropical_JungleBiome{,_N}`), and dark weathered stone (`T_Tropical_Stone_{D,N}`). Total `ArenaTropical` footprint remains compact (`37.68 MB`; `Environment` `21.18 MB`).
3. **Full PC Worth Navy Blue & Red Arena Theme (`Content/KachiWars/ArenaTropical/Environment`, `Source/KachiWars/UI/KWHudPaint_Top.cpp`):**
   - Brushed dark PC Worth Navy-Steel stadium shell (`T_Tropical_TechNavy_D` + `T_Tropical_Tech_N`), **PC Worth Crimson Red** Left (`-X`, Red Team) lanes/goal pads/grandstand/neon trim, **PC Worth Deep Navy Blue** Right (`+X`, Blue Team) lanes/goal pads/grandstand/neon trim, glowing PC Worth center logo medallion, and matching Red/Navy Tropical minimap.
4. **Matched `v1.3.10` Trio Published & Dual-Repo Synced:**
   - `v1.3.10-wasm` (`--latest=false`): `KachiWars_Wasm_v1.3.10.zip` (`186.43 MB`, Epic `check_stage.py`: **`all passed`**) + `KachiArena_Web_v1.3.10.zip` (`173.70 MB`); `Tools/OnlineServer/update_pcworth_kachiwar.sh` updated to default to `v1.3.10-wasm`.
   - `v1.3.10` (`--latest`): `KachiWars_Win64_UE59.zip` (`574.19 MB`, `602,084,337` bytes, SHA-256 `25107cbdc04809614a6490aa74b6deb67509e279fc59ecfd09f8c2a7ede4d73c`, `AppVersion=1.3.10`, `ota-manifest.json` updated).
   - `kachiwars-dedi-linux-v1.3.10` (`--latest=false`): `kachiwars-dedi-v1.3.10.docker.tar.gz` (`495.79 MB`, SHA-256 `78910d3d3df4b4f01ae4a421a1bf34c955f326b2af3c14a5e12fba1a6b6b62b0`) + `KachiWars_LinuxHeadlessDev_v1.3.10.tar.gz` (`457.24 MB`, SHA-256 `ba47cb6279c5b851d5924e380bd55edf7b62670b35c36168f38bc9e9f20f3e3d`), verified live on Docker UDP `7777` (`L_Arena_Tropical`, `PreLogin Gate: STRICT`).
   - Synced bit-for-bit (`0` blob diffs) to both GitHub (`jawogonzaga0-commits/KachiWarsUE`, `main`) and Simso Gitea (`https://git.simsotech.com/rainierz97/kachiwars-web`, `main` under `KachiWarsUE/`) with tags `v1.3.10` and `kachiwars-dedi-linux-v1.3.10`.

---
## Update (2026-12-09 16:25 +08:00) — Merged Simso PR #2 (`d64bba3d`) + Online Animation & Graphics Glitch Fixes into Both `main` Branches
1. **Merged All Commits from Simso Gitea PR #2 (`chat/kachiwars-dedi-linux-v1-3-9-is-this-3f051814`: `686f74c7`, `ac820fb1`, `50890b42`, `d64bba3d`):**
   - **Password-Protected Host Custom Lobby Rooms & Per-Room Webhook Spawner:** `KWGameMode.{h,cpp}`, `KWOnlineSubsystem.{h,cpp}`, `KWHUD.{h,cpp}`, `KWHudPaint_Menu.cpp`, `Tools/DedicatedServer/Dockerfile`, `Tools/OnlineServer/start_dedicated_server.sh`, `Tools/OnlineServer/server.mjs` (incl. `DEDICATED_EMPTY_CLOSE_MS=60s` & `DEDICATED_IDLE_RELEASE_MS=3m`), `Tools/DedicatedServer/spawner/*`, `Tools/LobbyWeb/src/*` + rebuilt `Tools/LobbyWeb/dist/*`, and `Tools/Tests/{RoomPassword,WebhookOrchestrator}`.
   - **Ported Old Web Game Movement / Combat / Wall-Collision Feel (`d64bba3d`):** `KWAbilities.{h,cpp}` (`FindHitNotifyTime`, `MoveLock` clip-cancel, `A3` roundhouse kick, `StopAfterSkillCast`, `SkillAnimLockUntil`, `Guard` stop-move), `KWHeroAIController.{h,cpp}` (centre-to-centre melee range, `22 cm` click-stop without overlap-stop, partial-path termination), `KWPlayerController.{h,cpp}` (LMB ground `basicAttack(point)`), `KWCombat.cpp` & `KWStructures.cpp` (no hero-to-hero body blocking while cores remain `ECC_WorldDynamic`), and `KWHeroCharacter.{h,cpp}` (`ResolveGroundedBlinkDest` + hidden-blocker roof safety net + move-cancel montage cut).
2. **Combined with Online Lobby Animation & Graphics Glitch Fixes (Verified Live in Headless Server + Remote Client):**
   - **Mesh Offset & Pooled Minion Replication (`KWUnitBase.{h,cpp}`, `KWHeroCharacter.cpp`):** `SyncMeshBaseOffset()` calls `CacheInitialMeshOffset(MeshRelLocation, MeshRelRotation)` and resets `ClientData->MeshTranslationOffset/MeshRotationOffset` in `SetupVisual()`, `ResetMeshAfterRagdoll()`, `SwapPreviewClass()`, and `OnRep_Pooled()`, fixing floating (`+HalfHeight`) and `90°` sideways characters on Online `ROLE_SimulatedProxy` clients.
   - **Reliable Path-Based Montage Multicast + Headless `AlwaysTickPose` (`KWUnitBase.{h,cpp}`, `KWHeroCharacter.cpp`):** `MulticastPlayMontage(const FString& MontagePath, float Rate, FName Section, float MoveCancelAfter)` combines reliable `LoadSoft` path resolution with Claude's `MoveCancelAfter` clip-cut; preloads Kachi combat montages on clients; ticks poses on `-nullrhi` dedicated servers; replicates `ForcedMove` velocity.
   - **Hollow Holographic Unit Rings (`KWUnitBase.{h,cpp}`, `KWHeroCharacter.cpp`, `KWMinion.cpp`, `KWNeutralUnit.cpp`):** Replaced solid glaring `/Engine/BasicShapes/Cylinder` + `EmissiveMeshMaterial` pancakes with hollow `SM_KW_HoloRing` + `M_KW_Holo` across Heroes, Minions, GPU Monsters, Neutrals, Blu Monsters, and Bosses.
   - **Classic Coliseum Octagonal FoW Mask (`KWFogOfWar.cpp`):** Masked `L_Arena` Fog of War cleanly to the exact 12-vertex stepped octagon + NE/SW Boss Alcoves, eliminating the jagged pitch-black rectangular FoW slab bleeding onto the studio floor outside the walls.
   - **Arena Bounds Guard in `ResolveGroundedBlinkDest` (`KWHeroCharacter.cpp`):** Clamps blink/FlashStep queries inside `UKWCombat::ArenaBounds` in addition to `NavigationRaycast`.
3. **Verification:** `RoomPassword` **52/52 PASS**, `WebhookOrchestrator` **47/47 PASS**, `Tools/LobbyWeb` built cleanly, `KachiWarsEditor` UE 5.9 C++ **`Result: Succeeded`**, live headless-server + remote-client visual check passed. Synced bit-for-bit (`0` blob diffs) to both GitHub `main` and Simso Gitea `main` under `KachiWarsUE/`. *(Ready for `v1.3.11` Wasm/Win64/Linux-dedi build & release when requested.)*
