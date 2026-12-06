# Hand-off — ui (in-game HUD)

Owner area: `Source\KachiWars\UI\**`, `Content\KachiWars\UI\**`, scripts in `Tools\Scripts\ui\`.

## What exists

**AKWHUD** (`/Script/KachiWars.KWHUD`) — picked up automatically by `AKWGameMode::InitGame` (soft `FindObject`, no Moba edit needed;
log line `KWMatch: InitGame ... hud=KWHUD`). It adds ONE full-screen Slate leaf widget (`SKWHudWidget`) to the game viewport and
paints the whole HUD in a single immediate-mode pass per frame (`FKWDraw`, `KWHudDraw.h/.cpp`): all solid shapes of a layer are
batched into one custom-vertex element, text goes through `MakeText`, textures through `MakeCustomVerts`. No UMG assets, no
widget components, no per-unit widgets. Coordinates are authored in a 1080-unit-tall reference space and the widget geometry
carries the scale, so every glyph is rasterised at the final pixel size (verified crisp at 1600x900 and 2560x1440).
Fonts: engine Roboto (no licensed Chakra Petch / Inter in the project). Small labels get a readability floor in `KWUI::Font`.

| File | What |
|---|---|
| `KWHUD.h/.cpp` | actor: event bindings (`UKWEventsSubsystem` OnDamage / OnHeroKilled / OnAnnouncement / OnToast / OnMatchEnd / OnHeroLevelUp), texture loading, input (minimap, shop, hero card), banner queue, pooled popups (96), paint orchestration + paint-cost log |
| `SKWHudWidget.h/.cpp` | the leaf widget: reference-space geometry, mouse routing (unhandled clicks bubble to the game viewport) |
| `KWHudDraw.h/.cpp` | batched drawing: chamfered "tech panels", gradients, discs/rings, cooldown sweep, bars, textured chamfer/circle, text; brand palette (`KWUI::Navy #0C304A`, `Red #CF151A`, `DeepRed #AC171B`, `Slate #17222B`, `Steel #22618A`, `Blue #1D8FE1`, `Cyan #00E5FF`, white, gold...) |
| `KWHudPaint_Console.cpp` | bottom console (portrait w/ respawn overlay, level crest, stat strip, Q W E D R F slots, Flash/Parry/Recall chips, Limit Break gauge, HP (250-HP ticks, shield overlay, regen) / MP / XP bars, skill-point ribbon, recall ribbon, skill + chip tooltips), inventory (6 slots, charges, item CD sweep, item tooltip, gold, SHOP N button), top-left F1 hero card (buff chips; click centres camera) + LMB target drawer, dead overlay |
| `KWHudPaint_Top.cpp` | tactical minimap (deck/bases/dais from spec §2, Contracts §4 markers, live camps from `AKWArenaDirector` (tier colour / grey when respawning), active runes, boss, unit dots, hero portrait dots, camera frustum, click/drag moves camera, day/night badge), top broadcast bar (RED/BLUE kills, kill-limit progress, clock, mode, FIRST TO N, day/night orb, PC Worth mark, team portrait strips with respawn timers, objective chips WAVE / RUNES / BOSS), boss context bar, toast line, kill feed (portraits, gold, first-blood underline, gold outline when the player is involved), announcer banners (killer/victim portraits, text only, no audio) |
| `KWHudPaint_World.cpp` | overhead bars for every registered unit (heroes: plate, level badge, segmented HP, shield, MP, name, status chip — decluttered with leader lines; minions; cores; pillars; neutral creeps by tier; world boss plate) + floating combat text (spec §7 colours from `FKWDamageEvent::PopupColor`, crit/parry/dodge/wall-slam/heal/shield text, per-spot stacking, outline fades with the text) |
| `KWHudPaint_Panels.cpp` | Tab scoreboard (LV K D A LH HERO DMG NET WORTH STREAK STATUS), N shop "Armory" (tabs basic / consumables / tier2 from `UKWItemData`, auto-forge price, buy blockers, click to `BuyItem`), victory/defeat + MVP screen (spec §9 MVP score without boss/duel terms, awards, results table) |

Skill row, universal chips, skill/chip tooltips and the Limit Burst "READY" marker use the owner's icon pack
(`/Game/KachiWars/UI/SkillIcons/Kachi/T_Icon_Kachi_*`, Contracts §5): full-bleed in the slot, cooldown sweep on top, key label (+ rank pips)
below. Vector glyphs remain as a fallback if an icon asset is missing.

## Assets (Content\KachiWars\UI)
- `/Game/KachiWars/UI/Portraits/T_Kachi_{Normal,Angry,Happy,Laughing,PlayfulWink,Smiling,SmugGrin,StinkEye,Surprise}` (owner's portraits,
  UI group, 512 max, stretched to square POT + full mips + trilinear so 20-px kill-feed portraits do not alias). Class -> expression map in
  `AKWHUD::GetPortraitBrush` (dead heroes show "Surprise").
- `/Game/KachiWars/UI/Brand/T_UI_PCW_Mark`, `T_UI_PCW_Logo` (owner's brand art; the mark sits in the top bar).
- `/Game/KachiWars/UI/SkillIcons/**` — imported by `Tools\Scripts\ui_icons\import_skill_icons.py` (not mine); my
  `ui_texture_settings.py` only switches them to full mips + trilinear (they are drawn at 40-85 px from 256 px).

## How to re-run
```powershell
$P = "C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE"
& "$P\Tools\kw_run.ps1" py "$P\Tools\Scripts\ui\ui_import_textures.py"      # portraits + brand (idempotent, deletes/re-imports only UI assets)
& "$P\Tools\kw_run.ps1" py "$P\Tools\Scripts\ui\ui_texture_settings.py"     # after (re)importing the skill icons
& "$P\Tools\kw_run.ps1" py "$P\Tools\Scripts\ui\ui_check_textures.py"       # read-only report
& "$P\Tools\kw_run.ps1" build
& "$P\Tools\Scripts\ui\ui_shots.ps1" -Tag vX -Names match,early,shop,scoreboard,1440,end,endshow,dead,boss [-Map /Game/KachiWars/Maps/Dev/L_GameplayTest]
```
Test flags (command line, via `-GameArgs`): `-KWUIShow=scoreboard|shop|end|dead|boss` forces a panel / overlay / the boss bar for screenshots,
`-KWUINoHud` hides the HUD. Log lines: `KWHUD: ready (portraits=9, skillIcons=11, ...)`, `KWHUD: paint avg=..ms max=..ms` every 10 s.

## Verification (all through kw_run.ps1, Saved\KWShots\ui_*.png, Read and inspected)
- 1600x900: `ui_v11_match.png` (console with icons), `ui_v6_match.png`, `ui_v4_match.png` (dead overlay mid-match), `ui_v5_shop.png`,
  `ui_v7_scoreboard.png`, `ui_v5_end.png` (real DEFEAT at -KWKillLimit=4, MVP card + awards + table), `ui_v5_boss.png` (boss context bar +
  boss plate, fixed -Cam at the south pit), `ui_v3_dead.png`, `ui_v9dev_match.png` (dev map: decluttered plates + stacked magic numbers).
- Resume pass (17:25): rebuilt against the current Moba code (OK), fixed the scoreboard header (score overlapped "HOLD TAB"),
  re-shot `ui_v13_scoreboard.png`, `ui_v13_match.png` (SHUTDOWN banner, toasts, AWAKENED chips, damage numbers), `ui_v13_1440.png`
  (dead overlay, TRIPLE STRIKE banner, STUN chips, Limit READY) — all readable and correctly laid out.
- 2560x1440: `ui_v10_1440.png` (icons, banner, kill feed, STUN chips, low-HP bar, Limit READY), `ui_v9_1440.png`, `ui_v6_1440.png`.
- Paint cost (game thread, includes all text measuring): 0.38-0.45 ms avg at 1600x900 close camera, 0.8-0.9 ms avg at the default
  zoom with ~40 units on screen (`shot_20261205_163419_338.log`, `shot_20261205_163527_665.log`). Match fps unchanged (~60-78 fps).

## Known gaps / not verified
- **Interactive input is unverified** (no way to click in headless shots): minimap click/drag, shop tab/row clicks (BuyItem), SHOP button,
  hero-card click, N / Esc / Tab keys, hover tooltips. Code paths only. The HUD widget returns Unhandled outside its interactive rects so
  RMB move / LMB select should bubble to the game viewport — confirm in an interactive session.
  (One shop shot opened on the TIER 2 tab, which suggests the shared-desktop mouse can click into the game window during shots.)
- No UMG/menus: no main menu, pause/settings, skill tree, multiboard, chat, ping wheel, combat log, HUD-scale option (DPI scaling only).
- Inventory: 6 slots only (no 7th artifact slot, stash, quick-buy pin, lumber); items show their text symbol, not an icon
  (the 24 spare Arcane icons are unassigned on purpose — they do not depict the items).
- MVP score omits boss kills / duel wins (no gameplay API yet); kill feed uses icons, not the web build's "pwned" sentence.
- Spec fonts (Chakra Petch / Inter) are not in the project -> engine Roboto.
- L_Arena shots intermittently die with `GPU Crashed / DXGI_ERROR_DEVICE_HUNG` in `RenderVirtualShadowMaps(Nanite)` (frame 0 or mid-run,
  2560x1440 more often); other areas' arena shots hit it too. Not HUD related (breadcrumbs are scene rendering); retries succeed.
