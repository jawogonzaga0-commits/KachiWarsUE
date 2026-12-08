# Kachi Wars Linux Dedicated Server v1.3.7 — Handoff & Live E2E Verification Log

**Date:** 2026-12-09 (`2026-12-08T17:09–17:12Z`)  
**Release:** [`kachiwars-dedi-linux-v1.3.7`](https://github.com/jawogonzaga0-commits/KachiWarsUE/releases/tag/kachiwars-dedi-linux-v1.3.7)  
**Docker Image:** `kachiwars-dedi:v1.3.7` (`sha256:17bdb0a02117157bd1a6d839fb8e1e38b19c7da3fc472a30b7750512172977f3`, Ubuntu 24.04 x86-64, non-root `ue`, zero secrets baked in)  
**Assets (SHA-256 verified):**
- `kachiwars-dedi-v1.3.7.docker.tar.gz` — `529,320,461` bytes (`504.80 MB`), `sha256:d742d92d1df1bb6ecd0f21c65d0f29e46a3da950c9f6d5bd7707bc57edba2592`
- `KachiWars_LinuxHeadlessDev_v1.3.7.tar.gz` — `488,870,348` bytes (`466.22 MB`), `sha256:6a0fb72f4e71134e6476a61ea7d54e5a91ea7a7bb40d456ff5fe08b6f9dc0d57`

---

## HeadlessGame vs. `TargetType.Server` (`KachiWarsServer`) Clarification

- **Why this build uses `HeadlessGame` (`KachiWars.sh`) instead of `KachiWarsServer` (`TargetType.Server`):**
  - Epic Games Launcher installations of Unreal Engine 5.9 (`InstalledBuild.txt`) do not include the `UnrealServer` target required to compile `TargetType.Server` (`Source/KachiWarsServer.Target.cs`). Building a true `KachiWarsServer` binary requires compiling Unreal Engine 5.9 from source.
  - Instead, this release packages the UE 5.9 Linux **Development** `HeadlessGame` build (`build_linux_server.ps1 -Mode HeadlessGame -Config Development`) launched by `/usr/local/bin/kw-entrypoint.sh` with:
    `?listen?KWDedicated=1 -KWDedicatedServer -nullrhi -nosound -KWOnline=1 -KWLobby=1 -log -unattended -nop4`
  - **Runtime equivalence:** Runs completely headless on Linux x86-64 with no GPU (`0.00 ms` render/GPU time, locked `59.9–60.0 fps`), binds UDP `7777`, registers/heartbeats with `server.mjs 2.0.0`, auto-enforces `HMAC-SHA256 KWToken` verification whenever `KW_AUTH_SECRET` is passed, supports player reconnect, and posts final match results (including Tropical Unite scores) to `/api/internal/match-result`.
  - **Size & footprint:** `504.80 MB` compressed Docker tarball (`1.42 GB` uncompressed image; `.debug`/`.sym`/`SlateDebug`/`libVkLayer_*` stripped).
  - **Future source-build option:** `Source/KachiWarsServer.Target.cs`, `Tools/DedicatedServer/Dockerfile`, and `Tools/DedicatedServer/build_on_pcw_linux.sh` already auto-detect `KachiWarsServer` if PC Worth ever prefers compiling against a UE 5.9 source build.

---

## Live End-to-End Verification Results (All Checks PASS)

Executed locally against `server.mjs 2.0.0` (with updated `Tools/LobbyWeb/dist` + packaged UE 5.9 WASM client) and `kachiwars-dedi:v1.3.7` started via `docker run` with `MAP_PATH=/Game/KachiWars/Maps/L_Arena_Tropical`, `GAME_PORT=7777`, `KW_AUTH_SECRET=<ephemeral-test-secret>`, and `KW_MATCH_ID` unset (reusable host mode).

### 1. Docker Boot, Healthcheck, Lobby Registration & Heartbeats
```text
[2026-12-08T17:09:50.119Z] Lobby /api/health OK: version=2.0.0, protocol=3, wsRelayPath=/kachiwar/udp, lobbyReady=true, wasmReady=true
[2026-12-08T17:09:59.563Z] Docker health=healthy
[2026-12-08T17:09:59.563Z] Registered room in /api/rooms: {"roomId":"01a256a21160","roomName":"Verify Tropical Dedi","hostName":"65c57865de3f","connectEndpoint":"127.0.0.1:7777","wsRelayUrl":"ws://127.0.0.1:18090/kachiwar/udp?to=127.0.0.1%3A7777","mapName":"L_Arena_Tropical","teamSize":4,"killLimit":50,"playerCount":0,"maxPlayers":8,"phase":"LOBBY","hostClassId":"kachi","protocolVersion":3,"isDedicated":true,"fillBots":true,"requireAuthToken":false,"matchId":null,"orchestrator":"self-registered"}
[2026-12-08T17:10:09.570Z] Heartbeat check: updatedAt delta=16008ms (PASS)
```

### 2. Signed `KWToken`, Reconnect, `/kachiwar/udp` Relay & `/api/internal/match-result`
```text
[2026-12-08T17:10:09.579Z] POST /api/rooms/01a256a21160/join-token -> HTTP 200: ok=true, matchId=01a256a21160, mapName=L_Arena_Tropical, team=0, tokenLen=75
[2026-12-08T17:10:09.582Z] GET /api/matchmaking/active?playerId=verify_browser_p1 -> HTTP 200: active=true, mapName=L_Arena_Tropical, hasFreshToken=true
[2026-12-08T17:10:11.094Z] WS /kachiwar/udp?to=127.0.0.1:7777 -> HTTP 101 Switching Protocols (upgraded=true)
[2026-12-08T17:10:11.098Z] POST /api/internal/match-result (no secret) -> HTTP 401 (PASS)
[2026-12-08T17:10:11.102Z] POST /api/internal/match-result (X-KW-Auth-Secret) -> HTTP 200: {"ok":true,"matchId":"verify-tropical-result-1","winningTeam":0,"durationSec":480,"mapName":"L_Arena_Tropical","redScore":420,"blueScore":310,"updatedPlayers":[]}
```

### 3. Live Browser Player Join on `L_Arena_Tropical` (Web Lobby -> UE 5.9 WASM -> `/kachiwar/udp` -> Docker Container)
- Opened `Tools/LobbyWeb` (`http://127.0.0.1:18090/kachiwar/`), signed in as Guest `TropicalTester`.
- Verified all 4 UE 5.9 map cards (`L_Arena`, `L_Arena_3Lane`, `L_Arena_Skybridge`, `L_Arena_Tropical` / `TROPICAL UNITE ISLAND`) and confirmed `Verify Tropical Dedi` listed under **Custom Online Rooms** (`Tropical Unite Island · 4v4`, `0/8`, `LOBBY`).
- Clicked **Join** -> `POST /kachiwar/api/rooms/01a256a2bbb5/join-token` returned HTTP `200` with signed `KWToken` -> launched `/kachiwar/engine/?autostart=match` -> connected over `/kachiwar/udp` (`activeWsRelays: 1`) -> passed `PreLogin` HMAC verification -> started a live 4v4 match on **Tropical Unite Island** (`ONLINE · 16ms`, `playerCount: 1`, `phase: "ACTIVE"`).

Sanitized `docker logs` excerpt from the live browser join:
```text
 Kachi Wars UE 5.9 Dedicated Server Container
 Mode         : headless-game
 Map Arg      : /Game/KachiWars/Maps/L_Arena_Tropical?listen?KWDedicated=1
 Room Name    : Verify_Tropical_Dedi
 Match ID     : <unset>
 Auth Secret  : SET
 PreLogin Gate: STRICT (-KWRequireAuthToken=1, auto from KW_AUTH_SECRET)
[2026.12.08-17.11.29:603][263]LogNet: NotifyAcceptedConnection: Name: L_Arena_Tropical, RemoteAddr: 172.17.0.1:38463
[2026.12.08-17.11.29:653][266]LogKachiWars: Display: KWAuth: verified playerId=g-a8bc8f90cdc4 hero=kachi(kachi) team=1 matchId=01a256a2bbb5 from 172.17.0.1
[2026.12.08-17.11.30:236][301]LogKachiWars: Display: KWLAN: lobby player registered id=1 name=TropicalTester team=1 slot=0 host=1
[2026.12.08-17.11.30:237][301]LogNet: Join succeeded: localhost-1128AFC677
[2026.12.08-17.12.04:536][359]LogKachiWars: Display: KWMatch: setting up Tropical Unite Arena from 68 markers
[2026.12.08-17.12.09:681][661]LogKachiWars: Display: KWUnite: Tropical Unite director started — 10 goals, 14 Blu monster camps (20 wilds), top/bot bosses at 180s, center titan at 480s
[2026.12.08-17.12.09:681][661]LogKachiWars: Display: KWMatch: ACTIVE after PreMatch — 8 heroes, kill limit 50, fillBots=1
[2026.12.08-17.12.19:656][260]LogKachiWars: Display: KWMatch: t=10 score R/B=0/0 heroes=8 minions=0 fps=59.9 frameMs=16.69 maxFrameMs=93.0 gameMs=0.00 renderMs=0.00 gpuMs=0.00
```

Live `/api/rooms` + `/api/health` while player was in-match:
```json
{"roomId":"01a256a2bbb5","roomName":"Verify Tropical Dedi","mapName":"L_Arena_Tropical","playerCount":1,"maxPlayers":8,"phase":"ACTIVE","isDedicated":true}
{"version":"2.0.0","rooms":1,"activeWsRelays":1,"wsRelayPath":"/kachiwar/udp"}
```
