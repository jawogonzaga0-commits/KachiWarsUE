# Kachi Arena — shared build spec (all agents read this first)

Owner goal: an ORIGINAL online hero-arena game (MOBA-lite, hero brawl) playable in the BROWSER, up to 10 players (5v5 or free-for-all), later wrapped as a desktop app (Electron) that joins the same servers.
Gameplay reference: the Warcraft III custom map genre "Fight of Characters" (hero arena). Copy MECHANICS/GENRE only. Never copy its heroes, names, art, icons, sounds or any anime/Dota/Inuyasha character. All heroes are original "Kachi" variants (PC Worth mascot, red long ponytail) and original NPCs.

## Stack (fixed)
- Node 20+, npm workspaces. No framework beyond what is listed.
- server/: Node + `ws` WebSocket, authoritative simulation at 20 ticks/s, rooms of up to 10 players, lobby (create/join room by code, pick hero, pick team A/B), bots fill empty slots optional.
- client/: Vite + Three.js. RTS/MOBA camera (angled top-down), right-click to move, Q/W/E/R abilities, A/S/D hotkeys optional, HP/mana bars, minimap, scoreboard. Loads hero models as GLB from client/public/models/ (fallback: capsule placeholder with team colour).
- shared/: plain JS (ESM) used by both: protocol message types, hero + ability data, constants, math.
- desktop/: (later) Electron shell loading the client URL.

## Folder layout
kachi-arena/
  package.json (workspaces: shared, server, client)
  shared/src/protocol.js   message types + encode/decode (JSON)
  shared/src/heroes.js     hero + ability definitions (data only)
  shared/src/constants.js  TICK_RATE=20, MAP_SIZE, etc.
  server/src/index.js      ws server, port 7350, env PORT
  server/src/room.js       room/lobby state, tick loop
  server/src/sim/*.js      movement, combat, abilities, respawn, win condition
  client/src/main.js       boot, lobby UI, game scene
  client/src/net.js        ws client, interpolation of snapshots
  client/src/render/*.js   scene, map, units, effects, UI
  client/public/models/    GLB hero models (kachi-feudal.glb, kachi-mage.glb ...)
  docs/GAME-DESIGN.md      design doc (research agent)
  docs/ASSETS.md           asset pipeline notes

## Protocol (JSON over ws) — contract, do not rename
C->S: {t:'hello',name} | {t:'createRoom'} | {t:'joinRoom',code} | {t:'pickHero',heroId} | {t:'pickTeam',team:'A'|'B'} | {t:'ready'} | {t:'move',x,z} | {t:'cast',slot:'Q'|'W'|'E'|'R',x,z,targetId?} | {t:'stop'}
S->C: {t:'welcome',playerId} | {t:'room',code,players:[{id,name,heroId,team,ready}],state:'lobby'|'game'|'end'} | {t:'start',map,you} | {t:'snap',tick,units:[{id,owner,heroId,team,x,z,rot,hp,maxHp,mp,maxMp,state,cds:{Q,W,E,R},lvl}],fx:[{kind,x,z,x2?,z2?,id?}],score:{A,B}} | {t:'end',winner} | {t:'error',msg}
Units move on the XZ plane. Map is a square arena MAP_SIZE=120 units, team bases at opposite corners, kill target score 30 (or 20 min timer).

## Heroes (first two; data in shared/src/heroes.js)
- kachi-feudal: agility swordswoman. Q dash-slash (line), W counter stance (block + riposte), E crimson ribbon pull, R "Thousand Petal Cut" (AoE flurry).
- kachi-mage: intelligence mage. Q circuit bolt (skillshot), W rune shield (ally), E crystal blink, R overclock storm (big AoE zone).
Stats: hp, mp, speed, attackRange, attackDmg, attackCd, ability {mp, cd, range, radius, dmg, durations}.

## Rules for agents
- Stay inside your own folder(s). Shared files: only the owning agent edits; others read.
- Owners: shared/ = gameplay agent. server/ = server agent. client/ = client agent. docs/GAME-DESIGN.md = research agent. client/public/models + docs/ASSETS.md = asset agent.
- Plain readable code, small files, no overengineering. Each agent leaves a short NOTES section at the end of its report: what's done, how to run, open issues.
