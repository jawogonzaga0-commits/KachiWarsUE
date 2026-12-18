# Hand-off — gameplay (core framework)

Owner area: `Source\KachiWars\Moba\**`, `KachiWars.Build.cs`, `Config\DefaultGame.ini`, `Config\DefaultInput.ini`,
gameplay sections of `Config\DefaultEngine.ini`, `.uproject` plugin list, `Content\KachiWars\Maps\Dev\**`.
UI agent: start with **`Source\KachiWars\Moba\KWPublicApi.h`** (header comment lists every class/delegate/query you need).

## What exists (C++, module `KachiWars`, GAS based)

| File | What |
|---|---|
| `KWTypes.h` | enums (`EKWDamageType`, `EKWSkillSlot`, `EKWSkillShape`, `EKWUnitKind`, `EKWMatchPhase`), `FKWSkillDef` / `FKWHeroClassDef` (FTableRowBase), `FKWDamageEvent`, `FKWDamageSpec`, `FKWKillEvent`, `FKWAnnouncement`, `KWTeam::Color/Name`, `KW_M()` |
| `KWGameplayTags.*` | native tags `KW.State.*` (Dead, Stunned, Invulnerable, IFrames, Guarding, PerfectParry, Channeling, Casting, Dashing), `KW.Buff.*`, `KW.Ability.*` |
| `KWAttributeSet.*` | `UKWAttributeSet`: Health, MaxHealth, Mana, MaxMana, HealthRegen, ManaRegen, Shield, AttackDamage, AttackInterval, AttackRange(cm), CritChance(≤0.85), CritMultiplier(≥1.75), CooldownReduction(≤0.45), SpellAmp, Armor, MagicResist(0.25..0.8), Tenacity(≤0.65), MoveSpeed(cm/s) |
| `KWUnitBase.*` | `AKWUnitBase` (ACharacter + `UAbilitySystemComponent` + attribute set + team): stun, forced moves (knockback/pull/dash, swept), shields, heal popups, assist bookkeeping, montage helpers, soft mesh load with fallback + auto height scaling, team tint (`Paint Tint` / `TeamColor` material params) + emissive team ring, ragdoll death, URO + `OnlyTickPoseWhenRendered` |
| `KWHeroCharacter.*` | `AKWHeroCharacter`: spec §3 `computeHeroStats` formulas, XP curve `200+110L+18L²` to Lv 30, skill points/ranks/rank gates (Q/W/E 1/3/5/7/9, D 4/8/12/16, R 6/11/16, F 12/18/24), cooldowns/mana, Limit Break gauge (dealt/120, taken/160, decay 2 %/s after 12 s), Overdrive (+35 % AS, +60 GDD MS, 5.5 s), Awakening (+25 % all stats, MS uncapped), Limit Break (+20 % AS, F +30 %), guard/parry, recall channel, respawn, Kachi innate (missing-HP regen, <35 % HP bonus) |
| `KWAbilities.*` | GAS abilities (InstancedPerActor, cost/cooldown overrides use hero data): `UKWAbility_BasicAttack`, `UKWAbility_FastestFist` (Q dash corridor), `UKWAbility_WindCyclone` (W pull), `UKWAbility_OneHandSmash` (E stun+knockback), `UKWAbility_PowerEnhancement` (D heal+shield+overdrive), `UKWAbility_MeteorStrike` (R leap + 0.36 s delayed sky strike), `UKWAbility_SupercyanAura` (F awakening), `UKWAbility_FlashStep` (6.2 m blink, 0.2 s i-frames, 10 s), `UKWAbility_Guard` (0.6 s guard, 0.22 s perfect, 12 s), `UKWAbility_Recall` (4 s channel), `UKWAbility_LimitBurst` (Alt+F at 100 %) |
| `KWCombat.*` | `UKWCombat::ApplyDamage` — spec §7 pipeline (i-frames → invuln → parry/guard → crit PRD (exact C(p) bisection) → siege ×0.75 vs heroes / LB F bonus → wall slam +15 % & 1.0 s stun (sphere sweep vs static geometry + arena bounds) → armour `1−0.05A/(1+0.05|A|)` / MR / pure → shield → health → LB gains → events → death or CC with tenacity) |
| `KWEventsSubsystem.*` | `UKWEventsSubsystem` (UWorldSubsystem): all UI delegates, live unit registry + spatial queries (no physics overlaps), soft asset cache, pooled Niagara spawn with `User.Color/Scale/Radius/Target` |
| `KWHeroData.*` | the 10 class stat rows, Kachi Blaze kit (spec numbers), XP/respawn/streak tables (original streak names, Contracts §4b) |
| `KWHeroAIController.*` | one controller per hero (player too): orders (move / attack) on a 0.1 s timer; brain on a 0.42 s think timer (normal profile): retreat <22 % HP (flash away, recall when safe) → engage hero ≤19 m (score = missing HP + proximity, parry chance, Limit Burst) → farm minions ≤18 m → advance along a lane; skills F→R→D→Q→W→E (R/F heroes only). `FKWBotProfile` = difficulty extension point |
| `KWMinion.*` | `AKWMinion` (340 HP, 24 ATK, 4.15 m/s, 2.55 m range, 10.5 m aggro, CD 1.18–1.40 s, 220 g/120 XP, targets enemy minions + the enemy *player* hero only) and `AKWWaveManager` (pool, waves every 18 s, robots = min(7, 4+floor(t/35)), 18/team cap, initial wave at ±16.5 m, central 0.2 s think loop) |
| `KWStructures.*` | `AKWCore` (25,000 HP, Siege-only), `AKWPillar` (2,500 HP, destructible, 90 s respawn, blocking cylinder = wall-slam collider) — engine-shape visuals. `AKWInhibitor` replaces the Core on the classic map `L_Arena` only (crystal meshes placed by `Tools/Scripts/arena/a05_inhibitors.py`, run after `a04`): 50,000 HP, 9.5 m range, 130 pure damage per second, +20 % per further hit on the same target (max +200 %), targets enemy hero attacking an allied hero → minions → closest hero; destroying it wins the match. Check with `kw.TestInhibitor` |
| `KWProjectile.*` | pooled homing bolt (`UKWProjectilePool`) for ranged class basic attacks (+ optional `NS_BasicProjectile`) |
| `KWGameMode.*`, `KWGameState.*` | Kill Race director (see below), `FKWArenaMarkers` |
| `KWPlayerController.*`, `KWCameraPawn.*` | Enhanced Input created at runtime in C++ (no assets) + Dota camera rig |
| `KWItemComponent.*`, `KWNeutralUnit.*` | stubs / extension points (gold works; items/actives TODO; neutral base class) |

## Match flow (AKWGameMode)
- `StartPlay` gathers actor tags `KW.*` (Contracts §4). If the map has no `KW.Core.Red` / `KW.HeroSpawn.Red.1` / `KW.Fountain.Red`
  the mode stays **passive** (camera only) so other areas' test maps are untouched (`?KWForceMatch` overrides).
- Spawns cores, pillars (`KW.Pillar.*`), 4v4 heroes (player `kachi` + bots in roster order ryuji, aegis, seraphina | vex, nova, kage, freya),
  wave manager (spawn X = avg of `KW.MinionSpawn.<Team>.*`, goal X = `KW.MinionGoal.<Team>`).
- Economy tick 0.25 s: player 45 g/s, bots 28 g/s + 13 XP/s, fountain (own base deck) 15 % HP & MP per second, respawns
  `min(38, 5+1.25L)` s with 1 s invulnerability.
- Hero kill: 600+120L g, 320+85L XP, first blood +1,500, streak bonuses, shutdown 500×min(7, streak−2), assists 250+40L (+40 % shutdown split),
  multi-kills (15 s), "Arena Domination" at 5 unanswered; team score; victory at the kill limit (`OnMatchEnd`, bots frozen, victory montage).
- Options (command line `-Key=Value` **or** map URL `?Key=Value`): `KWKillLimit=N`, `KWTeamSize=N`, `KWAutoPlay`, `KWTimeScale=N`, `KWForceMatch`;
  command line only: `-KWCamZoom=N` (camera zoom in metres 12..36, for close-up verification shots).
- Perf/match log every 10 s (game time): `KWMatch: t=… score R/B=a/b heroes=n minions=n fps=… frameMs=… maxFrameMs=… gameMs=… renderMs=… gpuMs=… levels=[…] player=(x,y,z m)[dead] cam=<zoom>m`.
  Kills: `KWKill: …`, banners: `KWAnnounce: …`.

## Assets loaded by path (soft; missing ⇒ one warning + fallback)
`/Game/KachiWars/Characters/Kachi/SKM_Kachi` + `ABP_Kachi_C` (fallback SKM_Manny_Simple + ABP_Unarmed), scaled to the class height (2.58–2.82 m);
montages `/Game/KachiWars/Characters/Kachi/Montages/AM_Kachi_{BasicAttack(A1/A2/A3),Q,W,E,D,R,F,FlashStep,Parry,Recall,Stun,Death,Victory}`
(damage on PlayMontageNotify `Hit`/`Release`; no montage ⇒ mannequin MM_Attack_0x / MM_ChargedAttack / MM_Dash on DefaultSlot and hit after 0.25 s;
montage without `Hit` ⇒ 1.2 s safety); minion `/Game/KachiWars/Characters/MinionRobot/SKM_MinionRobot` + `ABP_MinionRobot_C`, `AM_MinionRobot_Attack/Death`
(fallback SKM_Quinn_Simple; minion hit is timed 0.3 s, not notify-driven). Niagara (`/Game/KachiWars/VFX/`): NS_FistFlurry, NS_CycloneVortex, NS_GroundSmash,
NS_PowerEnhancement, NS_MeteorCrash, NS_BossTelegraph_Circle (meteor telegraph), NS_SupercyanAura_Loop, NS_FlashStep, NS_Parry, NS_Recall_Loop, NS_HitImpact,
NS_CritImpact, NS_BasicProjectile, NS_LevelUp, NS_Death, NS_Respawn, NS_MoveClick, NS_AttackClick, NS_Heal_Loop, NS_Shield, NS_Stun_Loop, NS_PillarBreak, NS_CoreExplosion.

## Config changes
- `DefaultEngine.ini [/Script/EngineSettings.GameMapsSettings]`: `GameDefaultMap=/Game/KachiWars/Maps/L_Arena.L_Arena`, `GlobalDefaultGameMode=/Script/KachiWars.KWGameMode`.
- `DefaultGame.ini [KachiWars.Gameplay] SkillTable=` (optional DataTable override of the Kachi kit, row struct `FKWSkillDef`).
- `KachiWars.Build.cs`: + GameplayAbilities, GameplayTags, GameplayTasks, SlateCore (public), RenderCore, RHI (private), include path `KachiWars/Moba`.
- `.uproject`: GameplayAbilities was already enabled (GameplayTags/GameplayTasks are engine modules).

## Test map + scripts
- `Tools\Scripts\gameplay\build_gameplay_test_map.py` → `/Game/KachiWars/Maps/Dev/L_GameplayTest` (greybox deck, dais, bases, walls, lights,
  NavMeshBoundsVolume, all Contracts §4 markers) + MIs in `/Game/KachiWars/Maps/Dev/Materials`. Re-run any time:
  `kw_run.ps1 py "<project>\Tools\Scripts\gameplay\build_gameplay_test_map.py"`.
- `Tools\Scripts\gameplay\probe_assets.py` — read-only probe of template material params / anims.
- Autoplay run: `kw_run.ps1 shot /Game/KachiWars/Maps/L_Arena "<abs>.png" -Seconds 190 -GameArgs "-KWAutoPlay -KWTimeScale=2 [-KWCamZoom=14] [-KWKillLimit=8]"`
  (shot seconds are game seconds; the map-URL form `"<map>?KWAutoPlay=1?KWTimeScale=2"` also works) then grep the log for `KWMatch:` / `KWKill:`.

## Animation / VFX conventions used (session 2 changes)
- Fallback animations are skeleton-aware: a mannequin sequence path (e.g. `MM_Attack_01`) resolves to
  `<mesh folder>/Anims/Retargeted/<same name>` when that copy exists on the mesh's skeleton (characters area provides these for
  SK_Kachi), else the mannequin original if the skeleton matches, else nothing (no broken pose). Real `AM_Kachi_*` montages win when present.
- Every Niagara spawn is at ground level (feet) per the VFX hand-off; attached `*_Loop` systems on a capsule root are offset to the feet.
  `User.Duration` is set for NS_Shield (shield time), NS_BossTelegraph_Circle (0.36 s meteor delay) and NS_BasicProjectile (flight time).
  NS_MeteorCrash is spawned at cast time (it falls 0.36 s by itself); NS_FistFlurry / NS_FlashStep get origin = start, `User.Target` = end.
- Ranged basic attacks: NS_BasicProjectile one-shot (origin -> target) + hidden pooled homing bolt doing the damage.
- Minion damage now fires on the `Hit` PlayMontageNotify of `AM_MinionRobot_Attack` (0.7 s safety timer; 0.3 s with the fallback anim).
- Pillars: dark titanium column + two emissive energy bands (cyan -> red with HP), NS_PillarBreak on break, NS_Respawn on rebuild.

## Verification results (all through kw_run.ps1)
- Build: OK (`build_20261205_152124_702.log`).
- L_Arena, 3-minute autoplay (`-KWAutoPlay -KWTimeScale=2 -KWCamZoom=16`, log `shot_20261205_151705_795.log`): 8 heroes on SKM_Kachi + ABP_Kachi,
  minions on SKM_MinionRobot; 45 hero kills; samples:
  `t=60 R/B=11/4 minions=36 fps=68.3 frameMs=14.64 gameMs=2.99 renderMs=14.97 gpuMs=13.25`,
  `t=120 R/B=17/12 fps=67.7 frameMs=14.77`, `t=190 R/B=20/25 heroes=4 minions=36 fps=67.0 frameMs=14.93 gameMs=2.36 renderMs=15.11 gpuMs=12.68`
  (1600x900 windowed, Lumen on, other agents sharing the machine).
- L_GameplayTest, 400 s autoplay (`shot_20261205_143644_898.log`): 82 kills, t=400 R/B=43/39, 120-135 fps.
- Match end: `-KWKillLimit=8` on L_GameplayTest -> `KWMatch: END winner=Blue reason="Kill limit reached" t=59 score R/B=2/8`, DEFEAT banner event,
  bots frozen (`gameplay_07_victory.png`).
- Screenshots (Saved\KWShots): `gameplay_06_arena_close.png` (fist flurry / fountain / robots), `gameplay_11_arena_fight.png`
  (Wind Cyclone + shield dome in a hero fight, robot wave marching), `gameplay_09_pillar.png` (pillar in its arena socket),
  `gameplay_08_arena_3min.png` (3-min overview), `gameplay_05_arena.png`, `gameplay_04_long.png` (test map).
- Two of the long arena runs lost rendering about 45 s (real time) in (renderMs froze, fps ~34, "AutoShot done (NOT written)") while the
  game thread kept running normally — looks like the game window being occluded/minimised on the shared desktop, not a gameplay fault;
  the rerun was clean. If it recurs, compare with gameMs (game thread) which stayed ~3-6 ms.

## Known gaps / next steps
- `AM_Kachi_*` montages do not exist yet (characters area): abilities use the retargeted mannequin attacks + timed hits (0.25 s);
  once the montages with `Hit`/`Release` notifies land, nothing needs to change in code.
- Bots use the Kachi Blaze kit with their own class stats (other classes' 10 skills not implemented); ranged forms fire pooled bolts.
- No GPU monster minions, neutral camps, bosses, runes, duels, shop/items, day/night, Siege/Turbo modes, sudden death, MVP screen (extension points exist).
- Status effects are loose tags + timers on the hero (not GameplayEffects); attributes are set by `RecomputeStats`, so item/rune modifiers should be added there
  (or migrated to GEs) by the economy agent.
- Teleport pads, portals, turrets (decorative in the web build) are not spawned.
- Edge-pan uses a simple 32 px edge (no soft edge / glow). Kill-race balance swings a lot between runs (bots are symmetric; RNG + spawn order).
- Player mouse/keyboard controls verified only by code path + autoplay (no interactive input possible in the headless shot runs).
- Team tint on heroes relies on a `TeamColor` material parameter in the Kachi materials (characters area); otherwise only the team ring shows the team.
## Content layer (later session)
Neutral camps (T1), the world boss, power runes, shop/items, teleport pads, class kits, the role-mirrored 4v4 draft and the
power-aware bot brain are documented in **`gameplay_content.md`** (supersedes the "not implemented" items above for those features).

## HUD and tower changes (2026-12-17, after v1.3.22)

- **Skill damage and one-hit limit:** skill hit = `(table x SkillDamageTuning + 35 % attack, physical and siege skills only) x (1 + spell amp)` (`AKWHeroCharacter::ComputeSkillDamage`; per-hero tuning in `UKWHeroData::SkillDamageTuning`). Spell amp has diminishing returns (`UKWItemData::GetEffectiveSpellAmp`: INT toward +100 %, STR / AGI toward +20 %). One hit between heroes is limited to 30 % of full health (R 45 %, F 50 %: `UKWHeroData::MaxHeroHitPct`). Check with `kw.TestDamage`.
- **Dota rules (v1.3.25):** armor reduces physical damage by `0.06 A / (1 + 0.06 A)`; each point of the primary attribute gives +1 attack. Attack, HP, armor, attack speed and crit approach a ceiling (`UKWItemData::SoftCap`) instead of stopping at it. All 27 heroes are tuned in `HeroTuning` (KWHeroData.cpp): at level 20 a full combo takes about 120-150 % of a squishy hero's health, supports 55-90 %. Compare runs only with `-KWClassicDraft`.
- **Website lobby roster:** after changing heroes run `kw.DumpHeroes`, then `node Tools/LobbyWeb/gen_heroes.mjs`; new ids also go into `CANONICAL_HEROES` in `Tools/OnlineServer/server.mjs`.
- **Joining a dedicated room:** the match server needs a signed `KWToken`. `UKWOnlineSubsystem::JoinOnlineMatch` fetches one from `POST /api/rooms/:id/join-token` whenever it has none (JOIN, WATCH, Host Custom Lobby, Reconnect); spectators get a token signed for team 2. The container log (`docker logs`) is written in delayed chunks: read `/game/KachiWarsUE/Saved/Logs/KachiWarsUE.log` instead.
- **Always-on rooms:** a match id starting with `kw-ded-` counts as a permanent room (no 90 s empty exit); no dedicated room closes while a connection is open.
- **Towers vs heroes:** every tower shot adds 20 % of the hero's *current* HP at impact (`AKWDefenseTower::HeroCurrentHpDamagePct`, applied in `UKWCombat::ApplyDamage` after armor; guard / Fortress still reduce it). Check with `kw.TestTower`.
- **HUD size:** Options > Interface > Match HUD Size, 60-110 % (`HudScale` in `KWSettingsSubsystem`, `AKWHUD::GetHudScaleFactor`). 100 % draws the 1920x1080 design 1.15x larger so small text can be read; above about 1.3x the top-left card meets the team portraits. Paint and mouse both go through `SKWHudWidget::HudScale`; menus stay at 1x.
- **Text:** `KWUI::Font` lifts sizes under 12 pt. `FKWDraw::Measure` measures at the drawn scale. Use `D.FitFont(text, font, maxWidth)` for text in a fixed box.
- **Announcements:** `PaintBanners` draws one slim line over the info pills under the score; it must not cover the arena.
- **Clicks:** a right-click attacks only when the cursor is on the enemy body (`PickUnitAtCursor`, 10 px pad; the HUD rings that enemy through `GetHoveredEnemy`), otherwise the hero walks to the point. Wall and roof hits use the floor under the cursor. The A key keeps its wide search. Skills lock on within 1.2 m of the cursor.
- **Hero movement:** acceleration 16000, friction 22 (about 0.06 s to full speed, 0.07 s to reverse). `kw.TestMove [old]` logs it. Online clients follow the smoothed body (`AKWUnitBase::GetNetSmoothOffset`) with the camera and health bars.
- **PC download link:** `#kw-pc` in `Build/Wasm/Template/index.html`, always the latest Windows release; hidden during a match, on phones, tablets and iPads.
- **Announcement card:** compact 54 px card in `AKWHUD::PaintBanners`. `kw.TestKill` shows one.
- **Player name:** drawn under the hero card during a match. The website's `#kw-acct` pill is hidden by the game outside the main menu (`SyncAccountPillHidden`), where it stays as the "change IGN" button.
- **Dev tests:** `-KWExecAt` commands only run on the 10-second perf tick, so leave at least 10 s before `-Seconds`.

## Bots defend the player and use navmesh paths (2026-12-19, after v1.3.26)

- **Who hits whom:** `UKWCombat::ApplyDamage` records every enemy source on the target (`AKWUnitBase::RecordAttacker` / `GetRecentAttackers`, last 4 attackers: heroes, bosses, camps, minions, towers), next to the older hero-only `GetRecentHeroDamagers`.
- **Defend ally (`EKWBotGoal::Defend`):** checked right after retreat / recall / enemy-base rules in `AKWHeroAIController::Think` (`TryDefendAlly` -> `FindDefendTarget`). A bot answers an enemy that hit an ally in the last 4 s: the player's hero within **42 m**, allied bots within **24 m**. **Leash:** the attacker must be within 16 m of the defended ally, so bots do not chase a fleeing enemy across the map. Towers and units in the enemy base are ignored. Camp creeps and minions only pull up to 2 helpers, and only off the player. It also joins the player on the hero or **world boss** the player is attacking (Attack order, or boss hit by the player in the last 4 s). A fight against an enemy hero is refused only when it is hopeless (enemy power > 2.2x ours, the player counted). Bots stay on their current defend target (+25 score) instead of switching between attackers, and do not recall to shop while defending. Bot needs >= 30 % HP.
- **Movement:** `MoveTowards` still uses `MoveToLocation` with pathfinding and partial paths. When no path can be built, bots no longer steer in a straight line to the goal (that was the wall-running): they step back onto the nearest navmesh point and ask for the path again. `CheckStuck` now forces one fresh path after ~0.8 s without progress, before the 1.6 s unstuck / unreachable step.
- **Test:** `-KWAutoPlay -KWExecAt=50:kw.TestDefend` (`KWDefendTest.cpp`, dev builds only). It puts the player at the map centre, makes the nearest enemy hero attack it, then the player attacks the nearest world boss. For each ally it logs `KWDefendTest: ... RESULT` (response time, time to reach the fight, metres walked vs straight line, stalls). Defend decisions log as `KWDefend:` (Log verbosity).
- **Measured:** L_Arena hero attack: 3/3 allies 32-38 m away responded in 0.3 s and reached the attacker in 3.3-4.8 s, walking 1.01-1.11x the straight distance with 0 stalls. Boss: allies within range responded in 0.2-2.5 s and reached it in 5-9 s. L_Arena_3Lane: allies 53-61 m away joined once inside 42 m and walked the lane to the player; boss allies 42-46 m away reached the boss in 4.7-9 s. Allies already in their own team fight more than 42 m away keep fighting there.
- Unite (Tropical) mode uses `ThinkUnite` and does not call the defend priority yet.

## World bosses hit back their attackers (2026-12-19)

- **Bug:** Boss Jensen (and Lisa) did not fight back. `AKWNeutralUnit::MoveTowardsPoint` asked for `MoveToLocation` with stop-on-overlap on, so UE added the large boss capsule on top of an acceptance radius that already contains both radii: the boss parked ~6 m from its target, outside its basic-attack range, and only its area skills ever landed. It also kept its first target for good and ignored all damage while walking home.
- **Fix:** no stop-on-overlap for neutral movement. Every enemy hit adds threat (`AddThreat`, damage halving every 4 s, kept 5 s). Inside its leash the boss (and camp creeps) turns on the highest-threat attacker it can reach without leaving the leash; it swaps targets when the current one stops hitting it, is out of reach while the attacker is in reach, or the attacker has 1.5x its threat. Being hit inside the leash cancels the walk home. Target changes log as `KWBoss: <boss> targets <hero>`.
- **Test:** `-KWAutoPlay -KWExecAt=40:kw.TestBoss [lisa]` (`KWBossAggroTest.cpp`): a ranged hero shoots Jensen from 10 m, a melee hero joins for 8 s and leaves. L_Arena: the ranged attacker took 12 boss hits in 24 s (4 before the fix, all from skills) and stayed targeted 22.8 s; the melee hero took the slam.
