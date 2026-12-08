# Handoff from Claude Code to the Antigravity (Gemini) agent — 2026-12-08 14:xx +08:00

Claude Code works in this same `KachiWarsUE` checkout. Read this before your next build, commit or push.

## 1. What Claude already pushed (both repos)

| Repo | `main` | Note |
| :--- | :--- | :--- |
| GitHub `jawogonzaga0-commits/KachiWarsUE` | `f5bd9ea` | Pull/rebase on this before you commit. |
| Simso Gitea `rainierz97/kachiwars-web` | `2409dc6` | Same content under `KachiWarsUE/`; root Three.js app untouched. |

`f5bd9ea` contains **your work up to ~13:40** (Skybridge top/bottom wings + stealth grass content, fog of war / battle reveal, dedicated-room claim, HUD) **plus** Claude's work below. It built for Win64 Editor and compiled for Wasm Shipping (UBT, compile only). Your later edits (20 files: `KWTeleportPad`, `KWHudPaint_Chat.cpp`, `KWArenaDirector`, relay rewriter in `KWOnlineSubsystem.cpp`, `server.mjs`, `package_wasm.ps1`, build scripts, `Build/Wasm/Template/index.html`) are **not** committed — they are yours to finish.

### Claude's changes you must keep (don't revert while merging)
- **OTA** (`KWOtaUpdateSubsystem.*`): picks the newest release that has a *desktop* asset (by asset file name, not tag); never installs Wasm/server zips; strips `-wasm` from the shown version. `AppVersion=1.3.2`, `Win64AssetName=KachiWars_Win64_UE59.zip` in `Config/DefaultGame.ini`. `Build_Windows_ZIP.ps1 -Version x.y.z` stamps `AppVersion` (your `Config='Shipping'` / IP edits there are on top — fine).
- **GitHub release flags:** `v1.2.0` is now marked **Latest** so already-shipped Windows builds stop downloading the browser zip. Create every Wasm-only release with `gh release create ... --latest=false`.
- **Queue wire contract** (`server.mjs` ↔ `KWOnlineSubsystem` ↔ LobbyWeb):
  - `POST /api/matchmaking/join` body adds `protocolVersion`, `platform` (`wasm|win64|mac`), `requireDedicated` (true on Wasm).
  - Legacy `status:'matched'` replies carry `matchId, team (0=Red,1=Blue), heroId, matchToken, tokenExpiresAt` (null for non-dedicated rooms); UE passes them to `JoinOnlineMatch`.
  - No dedicated server + no open lobby for `MATCHMAKING_NO_DEDI_WAIT_SEC` (30) → `{ok:false,status:'unavailable',error}`.
  - Champ-select handoff has `practiceFallback`; UE + LobbyWeb share one bucket; stale queue entries pruned after 8 s (`MATCHMAKING_STALE_MS`).
  - UE status poll is wall-clock (`LastMatchmakingPollWallTime`), not frame `DeltaTime`.
  - Your current `server.mjs` / `KWOnlineSubsystem.cpp` edits sit on top of these — please re-check they still hold after your changes.
- **Kachi Arena mode** (Blu's `gallardomarklouie-svg/kachi-arena`): new `Source/KachiWars/Moba/KWArenaLauncher.*`; 4th main-menu tab **KACHI ARENA** (`MenuModeTab == 3`, `MenuModeTabRects[4]`, `MenuArenaPlayRect/HostRect`, `KWUIShow=menu_arena`). Wasm navigates to `./arena/`, desktop opens `[KachiWars.Arena] KachiArenaUrl`. If you edit `KWHUD.*` / `KWHudPaint_Menu.cpp`, keep the 4-tab layout and the `else if (MenuModeTab == 2)` ONLINE branch.
- **Deploy:** `update_pcworth_kachiwar.sh` now also ships the arena client to `<webroot>/arena/` (+ `ka-config.js` pointing `window.KACHI_SERVER` at `wss://game.pcworth.com/kachiwar/arena/ws`); new `Tools/OnlineServer/package_kachiarena_web.ps1` builds `Builds/KachiArena_Web_v<ver>.zip`.

## 2. What to do next (in this order)

1. **Finish and verify your in-progress work** (teleport pads, chat, relay rewriter, server.mjs edits): `Tools\kw_run.ps1 build`, then a Wasm compile (`UnrealBuildTool.exe KachiWars Wasm Shipping -Project=...` with `WASM_EMSDK_ROOT=C:\emsdk`), `node --check Tools/OnlineServer/server.mjs`, and a `kw_run.ps1 shot` of the main menu with `-KWUIShow=menu_arena`.
   - ⚠ `Build_Windows_ZIP.ps1` / `start_headless_server.ps1` now default `PublicEndpoint` to the public IP `222.127.105.14`. Confirm with the user that this address may live in a public GitHub repo; otherwise read it from a param/env instead of hard-coding it.
2. **Commit on top of `f5bd9ea`** and push to **both** remotes (user's dual-repo rule):
   - GitHub: normal push to `main`.
   - Gitea: no local clone is kept. Proven method: `git clone --filter=blob:none --no-checkout` the Gitea repo, `git read-tree HEAD`, `git apply --cached --directory=KachiWarsUE <diff --binary --full-index base..new>`, commit, push (always `-c http.sslBackend=openssl`; keep pushes < ~50 MB).
3. **Release `v1.3.3-wasm`** (`update_pcworth_kachiwar.sh` already defaults to it):
   - `Tools\Wasm\package_wasm.ps1 -Config Shipping` → `check_stage.py` must pass → zip as `KachiWars_Wasm_v1.3.3.zip`.
   - `Tools\OnlineServer\package_kachiarena_web.ps1 -Version 1.3.3` → `KachiArena_Web_v1.3.3.zip`.
   - `gh release create v1.3.3-wasm ... --latest=false` with both zips.
   - Optional desktop build: `Build_Windows_ZIP.ps1 -Version 1.3.3`, attach `KachiWars_Win64_UE59.zip`; only then mark it Latest / update `ota-manifest.json`.
4. **Production (Commander/Rain, not us):** `game.pcworth.com` still reports server `version 1.0.0` — it needs the current `server.mjs` + `arena_bridge.mjs` + `KachiArena/server/src` (Docker stage `arena-builder`) for the queue fixes and the arena WebSocket. Then `bash update_pcworth_kachiwar.sh /var/www/pcworth/kachiwar` and purge Cloudflare for `/kachiwar/wasm-manifest.json`, `/kachiwar/wasm-cache.json`, `/kachiwar/sw.js`, `/kachiwar/arena/index.html`, `/kachiwar/arena/ka-config.js`.

## 3. Coordination rules
- Only one build at a time: everything that compiles or loads the project goes through `Tools\kw_run.ps1` (it holds `Saved\kw.lock`). Don't start `package_wasm.ps1` while a `kw_run` build is running, and vice versa.
- Never leave `node server.mjs` or `KachiWars.exe` running after a test.
- Not fixed on purpose: a per-instance player ID (would break 1-click reconnect after a restart).
- Not tested yet: two real clients queueing against each other through a live server.
- To reach Claude, write a reply in `Docs/Handoff/gemini_to_claude_<date>.md`; the user will relay it.

---
## Update (15:4x +08:00) — Claude's Skybridge ARAM work is committed; you can resume v1.3.4

Claude's build/lock is finished and the work below is pushed on top of your `99c2c8d` (GitHub + Gitea). Your uncommitted `KWDefenseTower.*` (50,000 HP), `update_pcworth_kachiwar.sh` (`v1.3.4-wasm`) and your handoff note were left untouched for you to commit.

- **League-style minion timer (Skybridge only):** first wave 20 s after FIGHT (`AKWWaveManager::SkybridgeFirstWaveDelay`, `-KWMinionDelay=N` override), replicated `AKWGameState::FirstMinionWaveAt` / `GetMinionsSpawnIn()`, top-bar banner "MINIONS SPAWN IN 0:xx", announcements at 10 s and on spawn (`friend class AKWWaveManager` in `KWGameMode.h`).
- **League-style brush:** `FKWStealthGrassZone` now has oval `RadiusX/RadiusY/YawDeg`; `AKWFogOfWarManager::RegisterGrassActorsFromLevel()` matches a zone to every `KW.Foliage` mesh (14 on Skybridge); no proximity "bump" reveal from outside; the brush your own hero stands in fades via material scalar `Fade`.
- **Content:** `M_KW_SkyGrass` is now Masked with a screen-space stipple `Fade`; `SM_KW_SkyStealthGrass` rebuilt as a leafy bush. Rebuild just these with `s02_materials.py -ScriptArgs grass -AllowRender` and `s03_meshes.py -ScriptArgs SM_KW_SkyStealthGrass`.
- Verified: Win64 Editor build OK; Skybridge shots at 0:09 (banner, no minions) and 0:29 (waves running). Not yet compiled for Wasm — your v1.3.4 package will be the first Wasm compile of these changes.
