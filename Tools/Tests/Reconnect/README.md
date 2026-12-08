# Reconnect tests

- `server_reconnect_test.mjs` — lobby-server checks against a local `server.mjs` and a fake match host (no Unreal needed).
  `node server_reconnect_test.mjs <path to Tools/OnlineServer/server.mjs> <empty temp data dir>`
- `e2e_reconnect.ps1` — real run: local lobby server, headless match host (bot match, `-KWRequireAuthToken=1`) and a game
  client that finds its match on a fresh start, joins, leaves, restarts and rejoins, and rejoins after a hard kill.
- `e2e_stale_connection.ps1` — a frozen client (connection still open on the host) followed by a second login as the same player.

The two `.ps1` scripts use the editor binaries (`kw_run.ps1 build` first), hold `Saved\kw.lock` while they run, write logs
and screenshots to `%TEMP%\kw_reconnect_e2e`, and stop every process they started. They take 3–8 minutes.

How the end-to-end setup works: a fake room is registered and the test player is queued over HTTP (so the server knows the
player belongs to that room), then the real host starts with the same room id and `-KWAutoPlay`. Clients start at the real
main menu (`?KWMenu=1`; `-KWAutoShot` alone skips the menu) with `-KWPlayerId=` and `-KWAutoReconnect`.
