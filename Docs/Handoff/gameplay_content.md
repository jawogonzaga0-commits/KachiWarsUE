# Hand-off — gameplay (content layer): AI heroes, camps, boss, runes, shop, pads

Owner: `Source\KachiWars\Moba\**` (shared with the core gameplay hand-off `gameplay.md`; UI lives in `Source\KachiWars\UI\**`).
Public API for UI: `Source\KachiWars\Moba\KWPublicApi.h` (header comment lists every query; nothing was renamed, only added).
Everything is spawned at runtime from the arena markers (Contracts §4); no content assets were created by this layer.

## What exists

| Feature | Where | Notes |
|---|---|---|
| Bot brain (normal profile) | `KWHeroAIController.*` | **Kill Race sanity rules (this session):** bots never chase / farm inside the enemy base deck (`IsInEnemyBase`: |x| > 27 m on the enemy side, |y| < 15 m) and walk out if they end up there; a bot already being hit within 7 m fights back instead of turning its back (unless outnumbered > 2.2x); a bot at its fountain waits while >= 2 allies respawn within 9 s, and holds in base when a stronger enemy group waits at the base exit; a lone bot rallies at its own side (x = -12 m) before patrolling the centre (x = +-2 m, spec patrol_center); skirmish hunting radius 26 m and never past x = 16 m into the enemy half unless the prey is < 35 % HP. Then: think 0.42 s; shop every 5.5 s in shop range (class build + auto-forge, sells the consumable for gear when rich), potion < 45 % HP; retreat < 22 % HP to fountain (Flash Step / Blink Charm away from heroes < 9.5 m, recall when safe, mid pad shortcut), heal to 82 %; recall-to-shop trips; rune within 22 m; engage hero within 19 m (spec score `missingHP x35 + (22-d) x1.4` = focus low targets) gated by a **local power check** (`TeamPowerNear`: level, HP, sqrt(maxHP), items of everyone in the fight) -> otherwise fall back to the nearest ally group; ranged forms kite melee targets between shots; support heals/shields; world boss at Lv >= 10 (or join allies on it) and steps out of the cleave telegraph; T1 camps within 26 m (max 2 bots per camp); skirmish (hunt a hero within 32 m when the group is stronger); minions; teleport pad out of base; advance. Skill priority F -> R -> D -> Q -> W -> E (R/F only on heroes / boss). |
| Class kits | `KWHeroData.cpp` `GetClassSkills` | all 10 class forms have their spec §3 loadouts (data-driven shapes in `UKWAbility_Skill`); same SKM_Kachi, scaled to class height (2.58–2.82 m), team tint + class-colour disc under the feet. |
| 4v4 roster | `AKWGameMode::SpawnHeroes` | cross draft, one STR bruiser / carry / healer / ranged caster per side: Red = player class (default Kachi Blaze) + Ignis (STR warlord), Seraphina (healer), Volt (ranged); Blue = Viper (blade assassin), Aegis (STR vanguard), Frost (mage + heal), Nova (ranged sniper). Draft skips the player's class; extra slots fall back to roster order. Test hook `-KWRoster=r1,r2,r3/b1,b2,b3,b4`. |
| Neutral camps T1 | `KWArenaDirector.*`, `KWNeutralUnit.*` | NW Husk Scouts, SW/SE Forest Spiders, NE Rogue Bandits at `KW.Camp.<Id>` with spec §6 numbers (HP/ATK/armour/MS/range/gold/XP, 30 s respawn), 3 creeps -> +1 per 60 s escalation up to 5, global cap 32, aggro 6.8 m / leash 11.2 m / regen 8 %/s home. GPU-monster mesh tinted per archetype. Dead creeps are **pooled per camp** (no spawn hitch on respawn). |
| World boss | `AKWWorldBoss` | "Ironclad Warlord" (original name for the spec T4 axe boss) at `KW.Boss.SouthWarlord` (0,+33): 20,000 HP, 220 ATK, 26 armour, aggro 9.5 / leash 13.5 m, knockback x0.25, regen 5 %/s while leashing; skill "Whirlwind Cleave" every 6.5 s: `NS_BossTelegraph_Circle` (r 6.8 m, User.Duration 1.0 s) then 480 physical + knockback + NS_GroundSmash; 12,000 g split + 2,800 XP each to the killing team; respawn 120 s; banners `boss_spawn` / `boss_slain`. |
| Power runes | `AKWPowerRune` | every 120 s at `KW.Rune.North/South`, one Haste and one Double Damage per spawn (sides random): Haste (`NS_RuneHaste_Loop`, +240 flat & +45 % MS for 20 s) / Double Damage (`NS_RuneDoubleDamage_Loop`, +80 % base ATK 25 s), pickup 2.4 m; hero keeps the loop VFX attached while buffed. Banner `runes`. |
| Shop / items | `KWItems.*`, `KWItemComponent.*` | 15 items: 11 basic (Boots of Speed, Stone of Health, Mana Crystal, Warrior's Axe, Mithril Shield, Champion Belt, Crimson Claws, Spellweaver Cloak, Chrono Gem, Gloves of Haste, Blink Charm), 2 consumables (Greater Healing Potion, Town Portal Scroll), 2 fusions with auto-forge (Imperial Sword, Phantom Demon Edge). 6 slots, buy only in base zone (x <= -24 / >= 24 m, abs(y) <= 20 m) or 7.5 m from a secret shop, sell 70 %, item stats summed into the GAS attributes by `RecomputeStats`. Actives on keys 1–6 (`UseItemSlot(At)`): Blink (14 m, disabled 3 s after hero damage), potion (500 + 1,500 over 3 s), Town Portal (2.5 s channel). 45 g/s player passive gold. Logs `KWShop: <hero> bought|used|sold ...`. |
| Teleport pads | `AKWArenaDirector::Think` | `KW.Teleport.<Team>.Base <-> .Mid`, own team only, 2.04 m trigger, 45 s CD per hero (`GetTeleportCooldownRemaining`), NS_FlashStep trail + NS_Respawn burst; bots use base -> mid to leave base and mid -> base only when retreating. |
| Respawn / recall VFX | `KWHeroCharacter.cpp` | NS_Respawn on hero respawn, recall arrival, creep (re)spawn, boss spawn, pillar rebuild, rune spawn; NS_Recall_Loop during recall/Town Portal channel. |
| Test hooks | `KWPlayerController.cpp`, `KWGameMode.cpp` | `-KWCamFollow=boss|camp|rune` (autoplay camera tracks that objective — creeps that are being fought / the boss / an active rune or a buffed hero); `-KWAutoPlay` now also gives the player hero the bot passive XP (13/s) so autoplay is a fair 4v4. |

Catch-up (bot-match tuning, not in the web build, `AKWGameMode`): kill XP is reduced 10 % per level the killer is above
the victim (min 40 %); a team whose average level trails by >= 1.5 gets passive XP x(1 + 0.5 x gap, max 3) and passive
gold x1.5. These, plus the sanity rules above, were added after 480 s autoplay runs ended 1/107, 0/47 (see Verification).

Earlier changes: underdog kill XP x1.25 (killer >= 3 levels below the victim team's average, spec §8);
bot builds have late-game filler so rich bots keep buying; content_check.ps1 fixed (named-parameter splatting).

## Logs (all in the game log, grep-able)
`KWObjectives:` every 10 s (escalation, creeps, each camp alive/target/respawn, boss HP / fighting / respawn, runes),
`KWHeroes:` every 10 s (class, level, gold, item symbols, dead/HASTE/DD), `KWCamp: ... spawned|cleared|escalation`,
`KWBoss: spawned|casts|hit|slain`, `KWRune: spawned|picked`, `KWShop: bought|used|sold`, `KWTeleport:`, plus the core `KWMatch:` / `KWKill:` lines.

## How to re-run / verify
```powershell
& "<project>\Tools\Scripts\gameplay\content_check.ps1" -Name content_long -Seconds 480 [-Extra "-KWCamFollow=boss -KWCamZoom=18"]
```
(runs `kw_run.ps1 shot /Game/KachiWars/Maps/L_Arena ... -GameArgs "-KWAutoPlay -KWTimeScale=2 -KWKillLimit=300 <Extra>"`, writes
`Saved\KWShots\gameplay_<Name>.png` and prints counts of purchases, item uses, camp clears, escalations, boss/rune/teleport lines, kills.)

## Verification results
All runs: `content_check.ps1` on L_Arena, `-KWAutoPlay -KWTimeScale=2 -KWKillLimit=300`, 1600x900, Lumen on (logs in `Saved\KWLogs`).

| Run (shot) | Setup | Score (R/B) | Purchases / item uses | Camp clears / escalations | Boss lines | Rune lines | Pads | fps |
|---|---|---|---|---|---|---|---|---|
| r4_boss (17:05, before this session's fixes) | old draft | 1/107 at 480 s | 52 / 19 | 35 / 8 | 18 | 5 picks | 27 | ~76 |
| r5_mirror (17:25) | same 4 classes both sides | 68/3 at 300 s (snowball either way) | 54 / 18 | 30 / 5 | 7 | 6 | 25 | ~70 |
| r8 (18:05) | + no-dive, regroup, fight-back | 0/47 | 70 / 44 | 38 / 8 | 26 | 10 | 42 | ~66 |
| r10 (18:21) | + rally, catch-up, kill-XP scaling | 9/35 | 77 / 47 | 48 / 8 | 14 | 10 | 44 | ~68 |
| r11_swap (18:25) | cross draft via -KWRoster | 14/23 (Red 11-3 in the 2nd half) | 75 / 32 | 49 / 8 | 25 | 10 | 50 | ~66 |
| final_rune (18:39) | cross draft default | 7/15 | 70 / 29 | 45 / 8 | 12 (2 kills of the boss) | 10 | 45 | ~82 |
| final_boss (18:43) | same | 13/6 at 390 s (Red took the boss) | 58 / 24 | 35 / 6 | 8 | 9 | 35 | ~82 |
| final2_full (18:56) | + rune / camera fixes | 18/22, lead changed hands 3 times | 77 / 45 | 42 / 8 | 18 | 10 | 39 | ~68 |
| final3_boss (19:01) | same | 2/26 at 342 s (snowball run) | 64 / 29 | 33 / 5 | 6 | 6 | 38 | ~70 |
| final4_full (19:04, last build) | + blink-home rule | 15/25 (3/2 at 60 s, gap ~3 levels at the end) | 88 / 56 | 45 / 8 | 18 | 10 | 45 | ~66-75 |

Evidence in the logs: auto-forge purchases (`Phantom Demon Edge ... auto-forge used crimson_claws+gloves_of_haste`,
`Imperial Sword ... warriors_axe+mithril_shield`), potions used, camps cleared and escalating 3 -> 5 creeps, boss
`Whirlwind Cleave hit N hero(es)` and `slain by ... -> 12000 g split, 2800 XP each`, one Haste + one Double Damage rune per
spawn picked within ~1 s of spawning, pads base -> mid and mid -> base when retreating.
Screenshots: `Saved\KWShots\gameplay_content_final2_full.png`, `gameplay_content_final_rune.png` (rune shrine fight),
`gameplay_content_final_camp.png`, `gameplay_content_r3_camp.png` (creeps + world-boss bar), `gameplay_content_final2_boss.png` (RTS camera
restored after the showcase-camera fix).

Bug fixes this session in shared Moba code: the menu showcase camera stayed on in autoplay / -KWNoMenu matches
(HandleStartingNewPlayer arms it while the phase is still Lobby) -> `SpawnHeroes` now clears it; both rune shrines always
rolled the same rune type -> one of each; bots never used Blink Charm (always disabled by recent damage when they tried) ->
retreating bots blink home once the chase breaks (in practice this still fires rarely: 0 Blink uses in final4_full, because
safe retreats prefer Recall and Blink is only bought late; Blink in TryEscape under fire stays blocked by the 3 s rule).

## Known gaps
- Only tier-1 camps (T2/T3 camps, north/centre bosses, Arcane/Regen/Illusion/Bounty runes, day/night enrage, wards, lumber, mythics/tomes/artifacts, combine portals, secret-shop UI) are not implemented.
- Creeps use the GPU-monster mesh for every archetype (tinted); T1 creeps have no special skills (spec gives skills only to T3).
- Boss melee/cleave use the GPU-monster attack montage; there is no dedicated boss mesh.
- Kill-race balance between bot teams still varies run to run (spec class numbers: Ignis / Viper are the strongest bot forms; the cross draft splits them). With the sanity rules + catch-up the last runs ended 14/23, 7/15 and 13/6 (at 390 s) instead of 1/107; the leading side still tends to keep its lead. The catch-up rules are not in the web build.
- No boss-fight screenshot (telegraph circle on screen) was captured this session: the boss dies at different times each run and
  the end-of-run shots landed after the kill; the boss fight is verified from the logs (cleave hits, slain lines) and the earlier
  `gameplay_content_r3_camp.png` boss HP bar only.
- Kill pace is modest (about 20-40 kills in 8 game-minutes); a 50-kill match takes 10-20 game-minutes.
- Concurrent edits by other areas inside Moba (menu showcase camera, a boss "GPU Hyper-Laser" skill, class gear) were not reviewed beyond the showcase-camera fix noted above.
- Player mouse/keyboard shop and item hotkeys are verified only by code path; bots exercise BuyItem / UseItemSlot(At) in every autoplay run.

## Lifesteal and tank cores (Lv.1-5, ×2.4 at Lv.5)

| Item id | Effect at Lv.1 → Lv.5 |
|---|---|
| `core_blood_loop_gpu` | physical lifesteal 10 % → 24 %, +35 ATK |
| `core_soul_drain_chip` | magical / pure lifesteal 10 % → 24 %, +10 % spell amp, +200 MP |
| `tank_core_arcane_firewall` | shield that absorbs 400 → 960 magical damage, refills 8 s after the last magical hit, +300 HP, +8 % MR |
| `tank_core_blast_plate` | 10 % → 24 % less physical damage after armour (all sources capped at 35 %), +300 HP, +10 ARM |

Lifesteal follows the damage **type** (attacks and skills alike); creep tax and off-spec dampening still apply. Measure with `kw.TestItems`.
