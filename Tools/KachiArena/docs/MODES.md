# Game modes, chat commands, duels

Original versions of classic arena room options. Server code: `server/src/sim/modes.js`, `server/src/sim/duel.js`,
`server/src/chat.js`, wiring in `room.js` / `game.js`. Client: `client/src/modes-ui.js` (lobby panel + chat box,
duel banner, mode line), hooked from `lobby.js` and `main.js`.

## Room settings (host only, lobby only)
The first player in the room is host (passes to the next human if they leave). `room` messages carry
`settings` and `hostId`. Changing a setting un-readies everyone.

| key | values | default |
|---|---|---|
| `mode` | `kills` (first to N hero kills) / `score` (24-min match) | `kills` |
| `killTarget` | 20 / 30 / 50 / 100 | 30 |
| `duels` | on/off | off |
| `pick` | `normal` / `random` (-r) / `select` (-s, no duplicate heroes) | `normal` |
| `noCd` | no cooldowns (-nc) | off |
| `rpg` | level cap 100 instead of 16 (-rpg) | off |

- Kills mode time limit: 20 min for 30 kills or fewer, scaled up for more (50 = 33 min, 100 = 67 min); highest kills at the limit wins.
- Score mode: hero kill = 100 + victim level; boss = 600 + 2 x level; top-arena evolving (final) boss = 1500 + 2 x level + 300 x stack; duel win = 200.
  The scoreboard (`snap.mode.shown`) is published every 5 min and at the end; highest wins.
- Random pick deals heroes at start (distinct while the 6-hero pool lasts); picking in the lobby is refused.

## Chat (Enter in game, box in lobby)
Enter = all chat, Shift+Enter = team chat, Esc closes. Commands:
- `-r`, `-s`, `-nc`, `-rpg`: host toggles, lobby only (announced as SYSTEM lines).
- `-1`: your stats (level, K/D, gold, items, attack, armor, speed), private.
- `-2`: respawn timer (or what it would be now), private.
- `-d`: performance mode, client only (lower pixel ratio, no bloom).

## Duels (when on)
Every 5 min all heroes are revived and seated around the duel arena at (46, 74), radius 7: free ground between
the NW vault and the centre plaza, about 18 from the nearest camp. Bouts: team A[i] vs team B[i]; if teams are
uneven, a final team duel of the leftovers vs the whole other team. 3 s prep, 60 s max (then higher HP% wins),
2 s gap. Only the current bout's two sides can damage each other; a "killed" duelist stays at 1 HP and sits out.
Winners get 300 gold + 250 XP each and the team gets +1 kill (kills mode) or +200 points (score mode).
No buying during duels. Afterwards everyone returns to where they were (dead heroes to base) with full HP/MP.

## Protocol
- C2S `chat {text<=140, team?}`, `setSettings {settings:{...partial}}` (validators in `shared/src/protocol.js`).
- S2C `chat {from, name, team, sys?, text}`; `room.settings`, `room.hostId`; `start.settings`.
- `snap.mode`: `{mode:'kills', target, timeLeft}` or `{mode:'score', shown:{A,B}, nextUpdate, timeLeft}`.
- `snap.duel` (only when duels on): `{phase:'off', next}` or `{phase:'prep'|'fight'|'gap', a:[unitIds], b:[unitIds], team, bout, of, t, arena}`.
- fx kinds: `duel-start`, `duel-fight`, `duel-win {team}`, `duel-end`, `score-update {A,B}`.
