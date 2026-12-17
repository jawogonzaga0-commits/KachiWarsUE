# New heroes - code status (worker: gameplay)

Last update 18 Dec 2026. All 15 heroes are playable: 90 skills, 15 passives, 27-hero menus, bots. Local only, nothing committed.

## Where things are (Source/KachiWars)
| What | File |
|---|---|
| Class rows, passive texts, skill builder | Moba/KWNewHeroes.{h,cpp} |
| The 90 skills, one line each (numbers, effects, montage) | Moba/KWNewHeroKits.cpp |
| Passives and timed buffs (numbers in `KWPassive`, KWNewHeroes.h) | Moba/KWHeroPassives.cpp |
| Slow, Burn / Bleed / Poison, Mark, magic resistance loss | Moba/KWUnitStatus.cpp |
| `kw.TestNewHeroes` | Moba/KWNewHeroTest.cpp |
| Damage tuning of all 27 (skill, ultimate, attack) | `HeroTuning` in Moba/KWHeroData.cpp |

Skill and passive texts are built from the same numbers the code uses, so they change with the balance.
Suggested items, bot builds and bot drafts follow `BuildRole` of the class row. Montages fall back to an existing one when an asset is missing.

## Commands
- `kw.TestNewHeroes [shots] [id ...]`: casts every skill on dummies, logs damage, damage over time, heal, shield, movement, stun, status and cooldown, then the passives and the damage rules. `shots` also saves one picture per cast in Saved/KWNewHeroShots.
- `kw.TestDamage`: reads GetClasses(), 27 heroes, same line format. **Start the game with `-KWClassicDraft` to compare runs**: normal bot drafts are random now, and team synergy changes the numbers.
- Player hero on the command line: `-KWPlayerClass=<id>`.

## Verified
All on this PC through `Tools\kw_run.ps1`; last build 18 Dec 00:46, Result: Succeeded.
- **Skills and passives**: `kw.TestNewHeroes` on that build: 90 of 90 skills and 15 of 15 passives do what their text says. The long run ended before raven, so raven ran separately. Use `-Seconds 330` for all 15.
- **Matches with bots**: reaper, shogun and tigra as auto-play player, 4 to 7 minutes of game time, all 15 new heroes as player or bot. Every one dealt damage, bought items and had a kill or assist in the two 7-minute matches. In the 4-minute tigra run the auto-play tigra did nothing (0 damage, see the last point under Missing). No errors or ensures from the game.
- **Random bot drafts** pick new heroes (tigra run: vanguard, raven, maverick).
- **Host side of online**: `?listen?KWDedicated=1 -KWDedicatedServer -KWAutoPlay=1`, listening on port 7777, 200 s match with new heroes, no errors. Without auto-play it waits in the room lobby. No client was connected.
- **Menus**: hero select and main menu looked at in 1280x720 and 1920x1080: 27 heroes in rows STR / AGI / INT, no overlap. With the real portraits: hero select 1280x720 and main menu 1920x1080; the other two were seen with the colour-tile fallback, same layout.
- **Body switch**: `kw.TestSwap`, 54 switches, 0 wrong materials.
- **Effects and animation**: one picture per cast for all 90 skills looked at. Taken before the animation worker's last clip update (00:23); hit times did not change.
- **Recall bar** now sits above the effect pills (it covered one in the shogun match). Built, not seen again in a picture.

## For the balance pass
- Attack speed buffs do little late: Hunter's Rhythm (sylvan) goes from 0.322 s to 0.318 s per attack at about level 18, because the attack speed soft cap is almost reached.
- Level 10 combo on nova, % of her health: ember 127 and tigra 119 are highest; jade 36 is lowest (healer). Level 30: ember 177, raven 141, tigra 122.
- Old heroes compared with a run from before 22:08: AGI and INT differ only because of the balance edit made at 22:08 (attack and spell amp ceilings, vex / freya / kage). STR heroes are identical.

## Missing
- Online was not tested with a real client. New status and buffs are replicated in code; only the host side was run.
- Web build was not built or run.
- No voices for the new heroes; they stay silent. Skill sounds reuse existing ones.
- Not new: the auto-play player hero often stands at a wall near its base (older builds show the same).
