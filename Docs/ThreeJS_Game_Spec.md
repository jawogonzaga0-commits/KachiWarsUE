# Kachi Wars / "PC Worth MOBA Arena" — Three.js Game Specification (for UE 5.8 rebuild)

Source documented (read-only): `C:\Users\My PC\Documents\Simso Project\PCWorthMobaArena` (Vite + three 0.174 + @pixiv/three-vrm 3.6.1; `src/*.js` ≈ 75k lines incl. `style.css`).
All numbers below are copied from the code. File/function names are given so values can be re-checked.

**Unit conventions (important for UE):**
- three.js world units = **metres**, Y-up. UE = centimetres, Z-up → multiply positions by 100 and map (x, y, z)₃ → (X = x, Y = z, Z = y) (or flip as you prefer; west = −X, "north" = −Z in three.js).
- The design doc ("GDD") values in code use Dota-like units. Conversions found in code: move speed `ARENA_MS_PER_GDD = 1/50` (320 GDD MS = 6.40 m/s); distances ≈ 56 GDD units/m (Flash Step 350 → 6.2 m, wildfire spread 350 → 6.2 m, assist 1,200 → 22 m, parry reflect 500 → 8.8 m).
- Teams: **team 0 = RED = West = player's team**, **team 1 = BLUE = East = enemy**, team 2 = neutral.

---

## 1. Game overview & core loop

**Genre:** single-player arena MOBA vs AI (no networking). The player controls "Kachi", one VRM anime character who can take **10 class forms** (each with its own stats, weapon, armour and 10 skills). Allies and enemies are AI bots using the other class forms. There are **no lanes/towers in the Dota sense**: the map is a single 110 × 80 m coliseum deck with a central dais, two bases, neutral camps, world bosses, runes and timed arena events. Robot minion waves march across the middle.

**App modes / screens** (`main.js applyMode`): `menu` (main menu with orbiting camera on Kachi), `showcase` (character viewer: OrbitControls, class/skill/animation preview, Mixamo toggle), `overview` (orbit camera tour of arena hotspots), `arena` (the match). FoC lobby/hero-select/settings live in `focMenus.js`.

**Match modes** (`matchDirector.js MATCH_MODES`, chat flags in brackets):

| Mode | id / flag | Win condition | Special |
|---|---|---|---|
| Classic Kill Race | `kill_race` `-k50`/`-killrace` | First team to kill limit (default **50**; options 25/30/50/100/unlimited) | Tied at limit−1 or simultaneous → **Sudden Death 1v1 Duel** decides match |
| Nexus Siege Hybrid | `siege` `-siege` | Kill limit **or** destroy enemy Ancient Core (**25,000 HP**) | Bots in push stance walk to enemy core and hit it for ATK×1.15; player LMB on core within 5.5 m deals ATK |
| Turbo Arena | `turbo` `-turbo` | Kill limit | Gold ×2, XP ×2, respawn ×0.5 (bots ×0.65), events/runes at half interval, shop anywhere, starting gold 8,000 |
| Deathmatch | `deathmatch` `-dm` | Kill limit | On death swap to random class keeping level/items/tree |
| Boss Rush Co-op | `bossrush` `-br` | Clear **10 waves** | Defend Center Sanctuary (**20,000 HP**); kill limit 0 |

Other lobby options (`focMenus.js`): draft `-ap` All Pick / `-ar` All Random (+1,500 g) / `-cm` Captain's Draft / `-rd` Random Draft; duels every 3 min `-duel3`, 5 min `-duel5` (default 300 s) or off `-nd`; arena theme `-coliseum` / `-cryo` / `-crimson`; team size 1v1–5v5 (default **4v4**: player + 3 allied bots vs 4 enemy bots); AI difficulty easy/normal/hard/nightmare; `-secret` unlocks secret classes (vex, kage; default config `secretUnlocked: true`). Default host command `-ap -k50 -duel5`.

**Match length:** no hard timer. Pace is driven by kill limit (50 kills), day/night every 4:00, events every 3:30, runes every 2:00, duels every 5:00, Calamity Beast at 10:00. Duel max 75 s.

**Core loop:** right-click move/attack → farm robot minions (220 g/120 XP), neutral camps and bosses + passive 45 g/s → level up (max 30; Q/W/E at 1, D at 4, R at 6, F at 12) → buy/auto-forge items at base or secret shop → fight enemy heroes for kill score, streak/shutdown bounties → contest runes, center events, duels and world bosses → first team to kill limit wins → post-match MVP screen + match history (localStorage `foc_match_history_v2`, 30 entries).

**Camera:** perspective, FOV **45°**, near 0.15, far 320. Arena mode = Dota-style fixed-angle top-down: camera at `focus + (0, zoom×0.94, zoom×0.70)` looking at focus (≈53° pitch). Zoom default **22**, range **12–36**, wheel step 1.65; settings "camera height" 1400–2600 GDD maps linearly to zoom 14–34 (default 1900). Damping: zoom λ 9.5, focus λ 12, position λ 14. Camera focus clamped to X ±52, Z ±38. Free camera by default (edge-pan + arrow keys); **Y** toggles lock-to-Kachi; **F1** / double-tap 1 centres. Edge pan: hard edge 24–38 px, soft edge 42–64 px, corner radius 88–132 px, speed `(24 + zoom×0.96)`/s × setting (default 65 %); a cyan radial glow shows pan direction. Middle-mouse drag pans (scale zoom×0.0024). Camera shake scaled by setting (default 70 %). Menu cam orbits Kachi at radius 5.55, y+2.02. Overview hotspot e.g. full deck cam (0,46,52) dist 64.

**Controls (all bindings, `main.js` keydown/pointerdown + `engine.js`; rebindable defaults from `DEFAULT_FOC_SETTINGS.keybinds`):**

| Input | Action |
|---|---|
| RMB on ground | Move (cyan ripple `#00E5FF`) |
| RMB on/near enemy (≤2.3 m) | Attack-target (red ripple `#CF151A`), sets inspected target |
| LMB on unit | Select/inspect any unit (HUD shows its stats & build); LMB on Kachi = select self |
| LMB on ground | Basic attack toward point (siege: hits enemy core if ≤5.5 m from it and in range) |
| Alt + LMB drag | 4-way Smart Ping wheel: N "DANGER!" `#CF151A`, E "ON MY WAY" `#1D8FE1`, S "ASSIST ME" `#22C55E`, W "CONTEST BOSS / RUNE" `#FACC15` |
| Q W E D R F | Skills 1–6 (quick-cast at cursor). In menu/showcase they preview the skill |
| Alt + F | Limit Burst (needs 100 % Limit Break gauge) |
| Space | Flash Step (blink 6.2 m toward cursor, 0.20 s i-frames, 10 s CD) |
| G | Guard / Perfect Parry |
| B | Recall to fountain (4.0 s channel; 2.5 s with fast-recall item); cancelled by moving or damage |
| 1–6 | Use inventory slot 1–6; **7** = Signature Artifact slot |
| Ctrl+1 | Bind control group 1 to Kachi; then 1 = select, double-tap 1 (≤380 ms) = centre camera, Alt+1 = item slot 1 |
| N | Shop & recipe tree |
| T | Skill tree |
| M | Toggle multiboard |
| Tab (hold) | Full scoreboard |
| Y | Camera lock toggle |
| F1 | Select hero + centre camera |
| F9 / F10 / F11 / F12 | Controls help / Pause / Allies (bot stance orders) / Combat log |
| Esc | Close chat/modal → stop inspecting → open pause; in non-arena modes return to menu |
| Enter | Open chat/command box. Commands: `-stats`, `-ms`, `-cam`, `-unstuck`, plus lobby flags |
| Arrow keys | Pan camera (WASD pan exists but is **off** by default because W/E/D are skills) |
| Mouse wheel | Zoom 12–36 |
| MMB drag | Pan camera |
| Teleport pads | Walk onto own-team pad (trigger radius pad.radius 2.4 × 0.85) → teleport to paired pad, 45 s CD |

---

## 2. Map / arena layout (`arena.js buildArena`)

**Dimensions:** main deck plane **110 × 80 m** centred on origin (Y=0.02). Gameplay bounds `ARENA_BOUNDS` X −48..48, Z −35.5..35.5 (combat engine default ±48 × ±34; minions ±46 × ±32). Raised surfaces (`getSurfaceY`): centre dais Y 0.21 (24 × 24 m chamfered: |x|,|z| ≤ 12.15 and |x|+|z| ≤ 21.6); base decks Y 0.22 (22 × 26 m at x = ±42, |x| 30.8–53.2, |z| ≤ 13.15).

**ASCII top-down (1 char = 2 m in X, 1 row = 2.5 m in Z; north = −Z at top):**

```
        x=-56                      x=0                       x=+56
z-40.0  |------------------------------------------------------|
z-37.5  |                      GGGGGGGGG                       |
z-35.0  |                                                      |
z-32.5  |                          M                           |
z-30.0  |              $                                       |
z-27.5  |                                                      |
z-25.0  |                   2      U               3           |
z-22.5  |                                                      |
z-20.0  |                                                      |
z-17.5  |              1                       1               |
z-15.0  |                                                      |
z-12.5  |...........:        ~~~~~~~~~~~~~         :...........|
z-10.0  |          t:        ~o         o~         t           |
 z-7.5  |      T    :        ~           ~         :    P      |
 z-5.0  |           :        ~           ~         :           |
 z-2.5  |           :        ~           ~         :           |
 z+0.0  |   R   f   ======T==~     X     ~==T======:   f  B    |
 z+2.5  |           :        ~           ~         :           |
 z+5.0  |           :        ~           ~         :           |
 z+7.5  |     P     :        ~           ~         :   T       |
z+10.0  |          t:        ~o         o~         t           |
z+12.5  |...........:        ~~~~~~~~~~~~~         :...........|
z+15.0  |                                                      |
z+17.5  |              1                       1               |
z+20.0  |                                                      |
z+22.5  |                                                      |
z+25.0  |          3               U      2                    |
z+27.5  |                                                      |
z+30.0  |                                      $               |
z+32.5  |                          K                           |
z+35.0  |                                                      |
z+37.5  |                      GGGGGGGGG                       |
z+40.0  |------------------------------------------------------|
```
Legend: `R`/`B` red/blue Ancient Core (±46, 0); `f` fountain (±39, 0); `t` turrets (±31.8, ±9.4); `P` combine portal (red −42,+8; blue +42,−8); `T` teleport pads (base ±40,∓8 ↔ mid ±18,0); `~` centre dais; `o` wall-slam pillars (±9.5, ±9.5); `X` Calamity Beast spawn (0,0); `U` rune shrines (0, ±24); `M` Menos Grande pit (0,−33); `K` Mogul Khan pit (0,+33); `$` secret shops (−24,−30) & (24,30); `1/2/3` neutral camps by tier; `=` mid conduit "lane" (x ±12.3..±31.2); `G` north/south gateways (z ±38); `.`/`:` base deck edges.

**"Lanes":** there is a single visual mid lane (glowing conduit rails at z = 0 and ±2.5 from x ±31.2 to ±12.3) plus diagonal PCB circuit traces as decoration: (−34,−12.8)→(−25,−21.8)→(−12.5,−21.8)→(−5,−12.3) (mirrored in all four quadrants) and cyan traces (0,±12.3)→(0,±36.4). Node pads at (±25,±21.8), (±21.5,0), (0,±24.5). Minions do **not** follow waypoints: they spawn in z-rows and walk straight toward x = +37 (red) / −37 (blue), deviating to chase targets in aggro range.

**Bases (mirrored, `buildTeamBase`):** deck 22 × 26 m chamfer 2.2 at x ±42; Reactor Nexus / Ancient Core at x ±46 (zone radius 4.0, 25,000 HP, only damageable in Siege); Healing Fountain pad at x ±39 (zone radius 4.5): inside it hero regenerates **15 % max HP & MP per second** and is cleansed (player test: x < −34 and |z| < 13); base shop range: x ≤ −24 (red) / ≥ 24 (blue) and |z| ≤ 20; two laser turrets at (±31.8, ±9.4) — **decorative only** (no attack code exists; drawn on minimap); entry ramp at x ±30.6; chevrons; combine portal (radius 3.2); Mid-Outpost teleport pad pair (radius 2.4, 45 s CD). Team colours red `#CF151A` (accent `#FF5A5F`), blue `#1D8FE1` (accent `#00E5FF`).

**Centre:** chamfered titanium dais 24 × 24 m with PC Worth crest medallion (`tex_pcw_medallion.png`), counter-rotating red/blue holo telemetry rings, upward spotlight. Coliseum zone radius 12.0. **4 pillars** at (±9.5, ±9.5), radius 1.15, height 5.2, **2,500 HP**, destructible, respawn 90 s; act as wall-slam colliders (knockback into them = +15 % damage + 1.0 s stun). Duel fire ring centred here (radius 12.5 → 3.0).

**Perimeter:** armoured bulkhead walls (`wall_modern_tech.glb`), triple-rail neon corners (`corner_modern_neon.glb`, rails at r 5.55/6.45/7.35), tech pylons (`prop_tech_pylon.glb`) at dais corners, mid choke points and gateways; North/South gateways at z = ±38 (15.4 × 4.55 m holographic barrier, pillars at x ±9.1, 5.4 m tall); team side bays at x = ±54.4 with 33.2 × 5.1 m screens.

**Neutral camps** (`arena.zones.camps` + `NEUTRAL_CAMP_DEFS`) — see §6. **World bosses:** Menos Grande (0,0,−33) pit radius 5.8, Mogul Khan (0,0,33), Nine-Tails Calamity Beast (0,0.2,0) radius 7.5. **Power rune shrines:** North River Shrine (0,−24), South River Shrine (0,24). **Secret shops:** West Secret Relic Alcove (−24,−30), East (24,30), purchase radius 7.5. **Combine portals** (auto-forge) red (−42,0.21,8), blue (42,0.21,−8). **Teleport pads:** red_base_tp (−40,0.21,−8) ↔ red_mid_tp (−18,0.02,0); blue_base_tp (40,0.21,8) ↔ blue_mid_tp (18,0.02,0); radius 2.4, CD 45 s (only own-team pads work).

**Arena themes** (`ARENA_THEMES`): 

| Theme | deck | dais | sub-deck | primary / secondary accent | west / east accent | night deck tint |
|---|---|---|---|---|---|---|
| coliseum (default) "Classic PC Worth Coliseum" | `#D8EAF6` | `#E6F2FA` | `#08131D` | `#00E5FF` / `#00FF9D` | `#CF151A` / `#1D8FE1` | `#8EA8C6` |
| cryo "Cryo Citadel" | `#C8ECFF` | `#E6F9FF` | `#071A2B` | `#7EF4FF` / `#D8F8FF` | `#38BDF8` / `#E0F2FE` | `#79B2D8` |
| crimson "Crimson Reactor Dojo" | `#8B6764` | `#A87C74` | `#12090B` | `#FF5A1F` / `#FFC83D` | `#FF2A1F` / `#FF7A1A` | `#5C3C3C` |

Arena palette (`COLORS`): navy `#0C304A`, deep navy `#08131D`, red `#CF151A`, deep red `#AC171B`, slate `#17222B`, steel trim `#3B5163`, steel light `#5C768A`, steel blue `#22618A`, accent blue `#1D8FE1`, cyan `#00E5FF`, emerald `#00FF9D`, gold `#FFC83D`, violet `#A855F7`, lava orange `#FF5A1F`.

**Materials:** brushed-steel PBR deck (`tex_tech_floor_albedo/normal`), plaza (`tex_tech_plaza_*`), base decks (`tex_tech_base_*`); emissive conduit strips pulse (base emissive 1.35–2.0, amp 0.3–0.45, speed 1.8–2.4 Hz); energy-field shader materials for barriers/portals; floating "cyber dust" ember particle field (theme colours dustCenter/West/East). Click ripple + ping pulse rings on ground.

**Lighting & post (`engine.js`):** renderer ACES Filmic tone mapping, exposure **0.88** (night 0.84), sRGB output, PCF soft shadows. Background & linear fog `#08131D`, fog near **68** far **185** (night colour `#040A16`, bg `#040914`). PMREM RoomEnvironment, environment intensity 0.38 (night 0.28). Lights: Hemisphere sky `#8EC8F5` / ground `#0B1F30` 0.38 (night `#3A6494`/`#050D1A` 0.28); Key directional `#FFF7EF` 1.1 at (24,42,24), shadows 2048², ortho ±56 × ±46, near 2 far 145, bias −0.0004, normalBias 0.025 (night `#9FC2F0` 0.78); Fill directional `#2890E8` 0.38 at (−32,20,−24) (night `#1F5BB5` 0.44); Rim directional `#CF151A` 0.32 at (−14,11,26); hero point lights `#FFF5EC` 0.25 r13, `#CF151A` 0.35 r10, `#00E5FF` 0.22 r10. Post: **UnrealBloom strength 0.24, radius 0.34, threshold 1.22** (only emissive/VFX bloom) → OutputPass. Colour-blind CSS filters (deuteranopia/protanopia/tritanopia). VFX pool of 4 dynamic flash lights.

**Day/Night (`matchDirector.updateRunesAndDayNight`):** cycle **240 s** (0–120 s Day, 120–240 s Night), 6 s twilight blends (blend01 0→0.5→1). Night: hero vision reduced (text), Tier 2–3 neutrals **enraged +15 % damage, +25 % gold**, Kage innate ambush bonus, music switches to night theme, minimap badge "☀ DAY"/night. Announcer banner "NIGHTFALL"/"DAYBREAK".

---

## 3. Player hero — Kachi (`kachi.js`, `heroesCatalog.js`, `combatEngine.computeHeroStats`)

**Model:** `Kachi_Final.vrm` (VRM 0.0, rest height 1.643 m, scaled per class to `heightMeters` 2.58–2.82 m), 54 humanoid bones, 14 spring-bone chains (ponytail), facial expressions (happy/angry/smug/surprise…) triggered by gameplay. Class armour & weapons are **procedural three.js meshes attached to VRM bones** (`heroModels.js createKachiClassEquipment`). Selection ring under feet; parry dome; recall ring.

**Base stats per class & per-level growth** (level gain = +STR/AGI/INT growth per level; all derived stats recomputed):

| # | id | Class name | Role / Attr | Range | HP | MP | ATK | Armor | MS (m/s) | Atk CD (s) | Crit | STR/AGI/INT (+gain) | HP/MP regen | Height | Weapon | Color |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | kachi | Kachi Blaze — Martial Striker | Fighter / AGI | melee 3.4 | 1280 | 540 | 82 (77-88) | 8 | 6.6 | 0.62 | 14% | 26/34/20 (+2.8/+3.9/+2) | 6.8/4.4 | 2.66 m | Blazing Strike Gauntlets | #CF151A |
| 2 | ryuji | Kachi Kurogane — Cyber Blade Duelist | Swordsman / AGI | melee 3.9 | 1180 | 520 | 92 (86-98) | 7 | 6.75 | 0.58 | 22% | 23/38/19 (+2.4/+4.3/+1.8) | 5.8/4.2 | 2.66 m | Plasma Cyber Katana & Hip Scabbard | #E11D48 |
| 3 | aegis | Kachi Aegis — Iron Vanguard | Tank / STR | melee 3.6 | 1860 | 560 | 74 (70-80) | 16 | 5.75 | 0.78 | 8% | 40/17/21 (+4.8/+1.7/+2.1) | 11.5/4.5 | 2.82 m | Hexagonal Energy Riot Shield & Gravity Warhammer | #0C304A |
| 4 | seraphina | Kachi Seraphina — Prism Radiant Cleric | Support / INT | ranged 9.5 | 1120 | 860 | 64 (60-69) | 6 | 6.25 | 0.72 | 8% | 18/21/41 (+2/+2/+4.8) | 6.4/8.8 | 2.58 m | Floating Crystal Prism Staff | #FBBF24 |
| 5 | vex | Kachi Chronos — Astral Archmage | Mage / INT (secret) | ranged 10.5 | 1050 | 920 | 68 (63-74) | 5 | 6.2 | 0.7 | 10% | 16/22/44 (+1.8/+2.1/+5.2) | 5.2/9.2 | 2.64 m | Star-Core Staff & Orbiting Grimoire | #8B5CF6 |
| 6 | nova | Kachi Nova — Orbital Rail Sniper | Marksman / AGI | ranged 11.5 | 1020 | 540 | 96 (91-103) | 5 | 6.55 | 0.56 | 25% | 18/42/20 (+1.9/+4.8/+2) | 5/4.6 | 2.62 m | Twin-Rail Cyber Sniper Rifle | #1D8FE1 |
| 7 | kage | Kachi Viper — Abyssal Phantom | Assassin / AGI (secret) | melee 3.5 | 1080 | 510 | 98 (92-106) | 6 | 7.05 | 0.54 | 28% | 20/44/20 (+2.1/+5/+1.9) | 5.5/4.5 | 2.58 m | Dual Curved Abyssal Void Daggers | #9333EA |
| 8 | freya | Kachi Frost — Glacier Warden | Cryomancer / INT | ranged 9 | 1180 | 840 | 70 (65-76) | 8 | 6.25 | 0.68 | 10% | 20/22/40 (+2.3/+2.2/+4.6) | 6.2/8.2 | 2.64 m | Crystalline Frost Halberd | #06B6D4 |
| 9 | ignis | Kachi Ignis — Inferno Warlord | Pyromancer / STR | melee 4.2 | 1580 | 620 | 88 (82-95) | 12 | 6.1 | 0.72 | 14% | 37/20/26 (+4.4/+2/+2.8) | 9.2/5.4 | 2.82 m | Volcanic Magma Greatsword | #F97316 |
| 10 | volt | Kachi Volt — Cyber Orbital Tactician | Technomancer / INT | ranged 10 | 1150 | 880 | 72 (67-78) | 7 | 6.35 | 0.66 | 12% | 19/25/42 (+2.1/+2.5/+4.9) | 6/8.6 | 2.66 m | Pulse Drone Cannon & Hovering Micro-Drone | #00E5FF |

Note: HP/MP/ATK/Armor columns are *base* values before attribute contributions. Worked example (no items), Kachi Blaze Lv 1: STR 26/AGI 34/INT 20 → max HP 1,852, MP 840, ATK 133, armour 16.5, attack interval 0.44 s, MS 6.6 m/s (330 GDD). Lv 30: STR 107.2/AGI 147.1/INT 78 → HP 3,638, MP 1,710, ATK 303, armour 44.8, interval 0.224 s.

**Derived stat formulas (`computeHeroStats`):**
- STR/AGI/INT = base + (lvl−1)×gain + 6×'+'-rank (max 10 ranks) + tomes + items + tree + buffs; × (1 + allStats%).
- ATK = (baseATK + primaryAttr×1.5 [UNIVERSAL: (S+A+I)×0.7] + tomeATK) × (1 + baseAtkMult) + item + tree + buff.
- Max HP = (baseHP + STR×22 + item + tree + tome + buff) × (1 + tree maxHp%).
- HP regen/s = base + STR×0.18 + … (+ out-of-combat bonuses). Mana = baseMP + INT×15 + …; MP regen = base + INT×0.14 + ….
- Armor = base + AGI×0.25 + item + tree + tome + buff − shred.
- Attack speed bonus = AGI×1.2 % + items/tree/buffs (cap **+500 %**); attack interval = baseAttackCD / (1 + bonus), min **0.20 s**.
- Spell amp = INT×0.15 % + …. Crit chance = base + … (cap 85 %); crit multiplier = max(1.75, item critMult) + tree/buff critDmg. Evasion cap 60 %.
- Move speed: base m/s ×50 → GDD; (base + flat) × (1 + %) × slow factor (min 0.25), clamped **180–650 GDD** (900 when dashing/uncapped), × 1/50 → m/s.
- Lifesteal cap 200 %, spell vamp cap 100 %, cleave cap 100 %, mana-cost reduction cap 75 %, damage reduction cap 60 %.

**Leveling:** max level **30**. XP to next level = `200 + 110·L + 18·L²` (L1→2: 328; L5→6: 1,200; L10→11: 3,100; L20→21: 9,600; L29→30: 18,528; total to 30 = 207,640). Each level: +1 skill point, +1 tree mastery point (until 32 total), heal 25 % max HP and 30 % max MP, level-up VFX/sound. Start: level 1, 1 skill point, 1 tree point, 4,500 g (Turbo 8,000; All Random +1,500).

**Skill slots:** P (innate passive, scales at Lv 1/10/20), Q, W, E (unlock Lv 1, max rank 5, rank gates 1/3/5/7/9), D (Lv 4, max 4, gates 4/8/12/16), R (Lv 6, max 3, gates 6/11/16), F Awakening (Lv 12, max 3, gates 12/18/24), '+' attribute bonus (max 10 ranks, +6 all stats each). Each class has **10 skills**: 6 equipped (Q/W/E/D/R/F) + 4 reserve that can be swapped into any slot (Pack Skills modal / showcase). Casting an unlearned skill with a spare point auto-learns it.

**Skill resolution (`castSkill`, `applyRoleSkillEffects`):**
- Mana = skill.mana × (1 − manaCostReduction). CD = skill.cd × max(0.25, (1 − CDR) × (1 − ultCdr for R/F)).
- Damage = `baseDmg + (rank−1)×scaleDmg + ATK×0.45`, then passed through the damage pipeline (§7) as the skill's dmgType/element. Heal = (healAmount + (rank−1)×round(healAmount×0.22)) × (1 + spellAmp); allies within max(radius, 6.5 m) get 72 %. Shield = same scaling, lasts 6.5 s.
- **AoE shapes:** (a) default = circle of `radius` (min 3.0 m) at the cursor point clamped to `range` ("ground-target") or around self (`type: self`, range 0); (b) **dash corridor** = fist_flurry/blade_slash skills with `dashDist`: hero dashes, hits enemies along the path within perpendicular radius×0.78 (from −0.8 m to len+3.2 m) or within radius of the end point; (c) **delayed sky strike** = meteor/planet/airstrike/satellite/orbital prefabs (and meteor_crash/orbital_beam with PowerSmash anim): impact after **0.36 s** at target with stun (default 1.2 s) and knockback (default 7.5); (d) portal/blink skills teleport the hero.
- CC fields: `stun` seconds, `knockback` m (wall-slam check), `pullStrength` (pull toward centre). Overdrive buff skills (Power Enhancement, Supercyan Aura, Muscle Arts, One-Hand Smash) grant 5.5 s attack/move overdrive.
- **F Awakening** skills (`isAwakening`): 14 s awakening form, +30 % Limit Break bonus.

**Innate passives (P):**

- **kachi — P: Overdrive Chakra** — Regenerates +1.5/2.0/2.5% missing HP/s (Lv 1/10/20); below 35% HP gains +25% Attack Speed & +20% Limit Break charge rate.
- **ryuji — P: Plasma Iaido Focus** — Every 3rd attack against an enemy triggers an Iaido mark granting +20/30/40% Crit Damage (Lv 1/10/20) and copying 10% Move Speed.
- **aegis — P: PC Worth Reactive Bulkhead** — Every 10s generates a 200/380/600 (+8*STR) Kinetic Shield (Lv 1/10/20) and reduces incoming ranged projectile damage by 15%.
- **seraphina — P: Prism Grace** — Healing allies grants +15/25/35 Armor for 4s (Lv 1/10/20); casting spells near allies restores +15/25/35 Mana.
- **vex — P: Six Eyes Astral Sight** — All ability Mana costs are reduced by 25/30/35% (Lv 1/10/20) and spells deal +10/15/20% bonus damage to stunned/pulled foes.
- **nova — P: Hyper-Rail Telemetry** — Long-range strikes (>7m) deal +12/18/25% bonus Physical damage (Lv 1/10/20) and boost Move Speed by +10% for 1.5s.
- **kage — P: Abyssal Phantom Veil** — Consecutive hits stack up to 10x (+3% AS & +2% MS per stack); Nighttime strikes deal +20/30/40% ambush damage (Lv 1/10/20).
- **freya — P: Sub-Zero Permafrost** — Abilities apply Chilled (-20% MS for 2.5s); hitting Chilled foes with Ice or Lightning deals +12/18/25% shatter damage (Lv 1/10/20).
- **ignis — P: Volcanic Warlord Core** — Basic attacks cleave 25% and apply 3s Burn; every 3rd strike erupts for +30/40/50% bonus Fire damage (Lv 1/10/20).
- **volt — P: Quantum Overclock Bus** — Every 3rd ability cast overcharges Volt’s Micro-Drone, adding +18/24/30% Lightning damage (Lv 1/10/20) and a 0.8s Silence.

**Skills per class** (all 100; damage = base + per-rank, plus ATK×0.45; ranges/radii in metres; "reserve" = swappable extra):


**Kachi Blaze (kachi)** — active loadout Q/W/E/D/R/F = Fastest Fist / Wind Cyclone / One-Hand Smash / Power Enhancement / Meteor Strike / Supercyan Aura

| Slot | Skill | Unity prefab | VFX archetype | Anim | Type/Elem | Mana | CD s | Range m | Radius m | Dmg base+per rank | Extras |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Q | Fastest Fist | Effect_02_FastestFist | fist_flurry | PunchCombo | physical/kinetic | 75 | 6 | 9.5 | 4.4 | 225+92 | ground-target, dashDist=5 |
| W | Wind Cyclone | Effect_22_WindCyclone | cyclone_vortex | SpinKick | physical/wind | 85 | 7.8 | 10.5 | 5.2 | 235+96 | ground-target, dashDist=4.5, knockback=3, pullStrength=2.2 |
| E | One-Hand Smash | Effect_07_OneHandSmash | meteor_crash | Uppercut | physical/kinetic | 95 | 10.5 | 6.5 | 5.4 | 260+105 | ground-target, knockback=2.6, stun=1.5 |
| D | Power Enhancement | Effect_35_PowerEnhancement | fist_flurry | Idle | physical/kinetic | 80 | 12.5 | 0 | 5 | 165+65 | self-centred, healAmount=190, shieldAmount=220 |
| R | Meteor Strike | Effect_10_MeteorStrike | meteor_crash | PowerSmash | magical/fire | 195 | 24 | 13.5 | 7.4 | 615+255 | ground-target, dashDist=11.5, knockback=4.2, stun=1.8 |
| F | Supercyan Aura | Effect_38_SupercyanAura | fist_flurry | Uppercut | pure/lightning | 260 | 58 | 0 | 5.8 | 720+310 | self-centred, knockback=2.8, healAmount=360, shieldAmount=650, awakeningDuration=14, limitBreakBonusPct=0.3 |
| RESERVE | Muscle Arts | Effect_29_MuscleArts | fist_flurry | PunchCombo | physical/kinetic | 80 | 8.5 | 7.5 | 4.8 | 245+95 | ground-target, knockback=2.2, shieldAmount=170 |
| RESERVE | Rising Attack | Effect_36_RisingAttack | fist_flurry | Uppercut | physical/kinetic | 85 | 9 | 8 | 4.6 | 250+98 | ground-target, dashDist=4.8, stun=1.3 |
| RESERVE | Energy Strike | Effect_01_EnergyStrike | fist_flurry | PowerSmash | magical/arcane | 95 | 11 | 10.5 | 5.5 | 300+115 | ground-target, knockback=3.2 |
| RESERVE | Spiral Wheels | Effect_25_SpiralWheels | fist_flurry | SpinKick | physical/wind | 90 | 9.5 | 11 | 4.9 | 270+105 | ground-target, dashDist=6.2, knockback=2.5 |

**Kachi Kurogane (ryuji)** — active loadout Q/W/E/D/R/F = Ground Slash / Shining Slash Dance / Massive Slash / Intangible Slash / Dimension Cutter / Sword Boundary

| Slot | Skill | Unity prefab | VFX archetype | Anim | Type/Elem | Mana | CD s | Range m | Radius m | Dmg base+per rank | Extras |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Q | Ground Slash | Effect_08_GroundSlash | blade_slash | PunchCombo | physical/kinetic | 70 | 5.8 | 10.5 | 4.5 | 240+96 | ground-target, dashDist=4.2 |
| W | Shining Slash Dance | Effect_11_ShiningSlashDance | blade_slash | SpinKick | physical/kinetic | 85 | 7.5 | 10 | 5.2 | 265+104 | ground-target, dashDist=5.5 |
| E | Massive Slash | Effect_06_MassiveSlash | blade_slash | Uppercut | physical/kinetic | 95 | 10 | 9.5 | 5.8 | 315+118 | ground-target, knockback=3.2 |
| D | Intangible Slash | Effect_11_IntagibleSlash | blade_slash | PunchCombo | physical/shadow | 80 | 7.2 | 11 | 4.6 | 255+100 | ground-target, dashDist=6.5 |
| R | Dimension Cutter | Effect_07_DimentionCutter | blade_slash | PowerSmash | pure/arcane | 200 | 25 | 14 | 7.2 | 660+270 | ground-target, dashDist=9.5, stun=1.4 |
| F | Sword Boundary | Effect_34_SwordBoundary | blade_slash | Uppercut | pure/arcane | 280 | 62 | 0 | 6.4 | 780+340 | self-centred, stun=1.8, shieldAmount=480, awakeningDuration=14, limitBreakBonusPct=0.3 |
| RESERVE | Wind Blade | Effect_18_WindBlade | blade_slash | KickHigh | physical/wind | 75 | 6.5 | 12.5 | 4.4 | 235+95 | ground-target, knockback=2.6 |
| RESERVE | Steel Storm | Effect_18_SteelStorm | blade_slash | SpinKick | physical/wind | 100 | 11.5 | 9 | 6 | 325+120 | ground-target, pullStrength=2.6 |
| RESERVE | Sword Force | Effect_30_SwordForce | blade_slash | PunchCombo | physical/kinetic | 85 | 8 | 11.5 | 4.8 | 275+108 | ground-target, knockback=2.4 |
| RESERVE | Sword Dance | Effect_34_SwordDance | blade_slash | SpinKick | physical/kinetic | 95 | 10.5 | 10 | 5.5 | 305+115 | ground-target, dashDist=5.2 |

**Kachi Aegis (aegis)** — active loadout Q/W/E/D/R/F = Ground Scatter / Guardian Shield / Lion Roar / Inner Core Release / Planet Crash / Planet Disaster

| Slot | Skill | Unity prefab | VFX archetype | Anim | Type/Elem | Mana | CD s | Range m | Radius m | Dmg base+per rank | Extras |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Q | Ground Scatter | Effect_21_GroundScatter | meteor_crash | PunchCombo | physical/kinetic | 75 | 6.8 | 8.5 | 5.2 | 215+82 | ground-target, knockback=2.4, stun=1.2 |
| W | Guardian Shield | Effect_09_GuardianShield | guardian_shield | Idle | magical/holy | 80 | 10.5 | 0 | 5 | 135+55 | self-centred, shieldAmount=440 |
| E | Lion Roar | Effect_13_LionRoar | lightning_emp | Uppercut | magical/kinetic | 95 | 11.5 | 0 | 6.4 | 230+88 | self-centred, pullStrength=3.6, stun=1.9 |
| D | Inner Core Release | Effect_21_InnertcoreRelease | meteor_crash | Uppercut | magical/lightning | 95 | 12 | 0 | 6.2 | 270+100 | self-centred, knockback=3.8, shieldAmount=260 |
| R | Planet Crash | Effect_44_PlanetCrash | meteor_crash | PowerSmash | physical/kinetic | 210 | 28 | 12.5 | 8.2 | 560+230 | ground-target, dashDist=10, knockback=4.2, stun=2.2 |
| F | Planet Disaster | Effect_42_PlanetDesaster | meteor_crash | PowerSmash | pure/fire | 290 | 64 | 12 | 7.5 | 740+320 | ground-target, knockback=4.8, stun=2.3, shieldAmount=600, awakeningDuration=14, limitBreakBonusPct=0.3 |
| RESERVE | Glory Shield | Effect_09_GloryShield | guardian_shield | Idle | magical/holy | 95 | 13 | 0 | 5.5 | 160+60 | self-centred, healAmount=130, shieldAmount=540 |
| RESERVE | Glory Boundary | Effect_38_GloryBoundary | guardian_shield | Uppercut | magical/holy | 105 | 14 | 0 | 6.8 | 210+80 | self-centred, stun=1.4, shieldAmount=380 |
| RESERVE | Planet Stone | Effect_37_PlanetStone | meteor_crash | PunchCombo | physical/kinetic | 85 | 9 | 10 | 5.4 | 265+95 | ground-target, knockback=2.8, stun=1.5 |
| RESERVE | Spear Attack | Effect_31_SpearAttack | blade_slash | KickHigh | physical/holy | 80 | 8 | 10 | 4.5 | 245+90 | ground-target, dashDist=5.5, knockback=2.4 |

**Kachi Seraphina (seraphina)** — active loadout Q/W/E/D/R/F = Holy Emission / Recovery Field / Holy Shield / Purifier Beam / Light In Full Bloom / Holy Redemption

| Slot | Skill | Unity prefab | VFX archetype | Anim | Type/Elem | Mana | CD s | Range m | Radius m | Dmg base+per rank | Extras |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Q | Holy Emission | Effect_05_HolyEmission | recovery_field | PunchCombo | magical/holy | 75 | 6.2 | 12 | 5.2 | 195+78 | ground-target, healAmount=215 |
| W | Recovery Field | Effect_21_RecoveryField | recovery_field | Uppercut | magical/holy | 90 | 10.5 | 0 | 6.8 | 140+55 | self-centred, healAmount=430 |
| E | Holy Shield | Effect_09_HolyShield(IncludeHit) | guardian_shield | Idle | magical/holy | 85 | 11 | 0 | 5.4 | 150+60 | self-centred, healAmount=140, shieldAmount=400 |
| D | Purifier Beam | Effect_28_PurifierBeam | orbital_beam | KickHigh | magical/holy | 105 | 11.5 | 14 | 4.8 | 325+122 | ground-target, healAmount=185 |
| R | Light In Full Bloom | Effect_11_LightInFullBloom | recovery_field | PowerSmash | magical/holy | 195 | 26 | 13 | 8.5 | 480+195 | ground-target, stun=1.5, healAmount=640 |
| F | Holy Redemption | Effect_43_HolyRedemption | recovery_field | PowerSmash | pure/holy | 290 | 62 | 0 | 7.5 | 660+280 | self-centred, healAmount=950, shieldAmount=680, awakeningDuration=14, limitBreakBonusPct=0.3 |
| RESERVE | Lumen Crash | Effect_29_LumenCrash | meteor_crash | PowerSmash | magical/holy | 100 | 11 | 12.5 | 5.8 | 295+112 | ground-target, stun=1.4, healAmount=160 |
| RESERVE | Lumen Judgement | Effect_31_LumenJudgement | recovery_field | Uppercut | magical/holy | 115 | 13.5 | 13 | 6.4 | 330+125 | ground-target, stun=1.7, healAmount=260 |
| RESERVE | Genesis Origin | Effect_27_GenesisOrigin | recovery_field | Uppercut | magical/holy | 125 | 15 | 12 | 6.8 | 300+118 | ground-target, knockback=3, healAmount=460 |
| RESERVE | Power Of Mystic | Effect_11_PowerOfMystic | recovery_field | SpinKick | magical/arcane | 95 | 11 | 11.5 | 5.6 | 245+95 | ground-target, healAmount=280, shieldAmount=220 |

**Kachi Chronos (vex)** — active loadout Q/W/E/D/R/F = Storm Tornado / Time Field / Space Warp Portal / Phantom Show / Black Hole / Universe Eater

| Slot | Skill | Unity prefab | VFX archetype | Anim | Type/Elem | Mana | CD s | Range m | Radius m | Dmg base+per rank | Extras |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Q | Storm Tornado | Effect_01_StormTornado | cyclone_vortex | PunchCombo | magical/wind | 85 | 6.5 | 13 | 5.4 | 245+98 | ground-target, pullStrength=3.6 |
| W | Time Field | Effect_18_TimeField | time_warp | Uppercut | magical/arcane | 95 | 10.5 | 13 | 6 | 220+90 | ground-target, stun=2 |
| E | Space Warp Portal | Effect_16_SpaceWarpPortal | time_warp | SpinKick | magical/arcane | 90 | 11 | 13.5 | 5 | 255+98 | ground-target, dashDist=11.5 |
| D | Phantom Show | Effect_15_PhantomShow | time_warp | SpinKick | magical/arcane | 95 | 10 | 12.5 | 5.6 | 290+112 | ground-target, dashDist=7.5, stun=1.2 |
| R | Black Hole | Effect_02_BlackHole | cyclone_vortex | PowerSmash | pure/arcane | 220 | 27 | 14.5 | 8.2 | 640+265 | ground-target, pullStrength=7.4, stun=1.8 |
| F | Universe Eater | Effect_12_UniverseEater | cyclone_vortex | PowerSmash | pure/arcane | 320 | 66 | 14.5 | 7.8 | 840+360 | ground-target, pullStrength=7.5, stun=2.4, awakeningDuration=14, limitBreakBonusPct=0.3 |
| RESERVE | Power Of Gravity | Effect_15_PowerOfGravity | time_warp | Uppercut | magical/arcane | 105 | 12 | 13.5 | 6.4 | 315+120 | ground-target, pullStrength=5.8, stun=1.5 |
| RESERVE | Cosmic Horror | Effect_12_CosmicHorror | cyclone_vortex | PowerSmash | magical/shadow | 120 | 14 | 14 | 6.8 | 365+140 | ground-target, pullStrength=4.6, stun=1.6 |
| RESERVE | Star Planet | Effect_55_StarPlanet | cyclone_vortex | Uppercut | magical/arcane | 115 | 13 | 13.5 | 6.2 | 340+130 | ground-target, knockback=3.5, stun=1.4 |
| RESERVE | Massive Card Release | Effect_15_MassiveCardRelease | time_warp | PunchCombo | magical/arcane | 85 | 7.5 | 13 | 5.5 | 270+105 | ground-target, knockback=2 |

**Kachi Nova (nova)** — active loadout Q/W/E/D/R/F = Rapid Fire / Rain Of Arrow / Precise Shot / Brandishing Gun Fire / Orbital Annihilation Beam / Charge Shot

| Slot | Skill | Unity prefab | VFX archetype | Anim | Type/Elem | Mana | CD s | Range m | Radius m | Dmg base+per rank | Extras |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Q | Rapid Fire | Effect_20_RapidFire | projectile_barrage | PunchCombo | physical/kinetic | 70 | 5.5 | 14.5 | 4.2 | 235+95 | ground-target |
| W | Rain Of Arrow | Effect_17_RainofArrow | projectile_barrage | Uppercut | physical/kinetic | 90 | 9 | 15 | 6.4 | 285+112 | ground-target |
| E | Precise Shot | Effect_47_PreciseShot | orbital_beam | KickHigh | physical/kinetic | 95 | 10 | 16.5 | 4 | 345+132 | ground-target, knockback=2.8 |
| D | Brandishing Gun Fire | Effect_23_BrandishingGunFire | projectile_barrage | SpinKick | physical/fire | 90 | 9.2 | 13.5 | 5.6 | 295+115 | ground-target, dashDist=4.5 |
| R | Orbital Annihilation Beam | Effect_03_OrbitalAnnihilationBeam | orbital_beam | PowerSmash | magical/lightning | 210 | 26 | 17.5 | 7.4 | 680+275 | ground-target, stun=1.4 |
| F | Charge Shot | Effect_04_ChargeShot | projectile_barrage | PowerSmash | pure/lightning | 270 | 60 | 16 | 5.4 | 820+350 | ground-target, knockback=4.5, stun=1.5, awakeningDuration=14, limitBreakBonusPct=0.3 |
| RESERVE | Multiple Shot | Effect_15_MultipleShot | projectile_barrage | PunchCombo | physical/kinetic | 75 | 6.8 | 14 | 5.2 | 255+98 | ground-target |
| RESERVE | Big Shot | Effect_22_BigShot | projectile_barrage | KickHigh | physical/fire | 95 | 10.5 | 15.5 | 5 | 355+135 | ground-target, knockback=4.2 |
| RESERVE | Floating Arrow | Effect_32_FloatingArrow | projectile_barrage | SpinKick | physical/arcane | 85 | 8.5 | 14.5 | 4.8 | 270+106 | ground-target |
| RESERVE | Multiple Arrow | Effect_41_MultipleArrow | projectile_barrage | Uppercut | physical/kinetic | 95 | 9.8 | 15.5 | 6.2 | 305+118 | ground-target |

**Kachi Viper (kage)** — active loadout Q/W/E/D/R/F = Critical Slash / Dark Chain Swamp / Fearness Of Abyss / Dark Draw / Death Wave / Madness Blood Boom

| Slot | Skill | Unity prefab | VFX archetype | Anim | Type/Elem | Mana | CD s | Range m | Radius m | Dmg base+per rank | Extras |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Q | Critical Slash | Effect_25_CriticalSlash | blade_slash | PunchCombo | physical/kinetic | 65 | 5.2 | 9.5 | 4.2 | 265+108 | ground-target, dashDist=5.8 |
| W | Dark Chain Swamp | Effect_43_DarkChainSwamp | dark_chain | SpinKick | magical/shadow | 85 | 9.5 | 11 | 5.6 | 240+96 | ground-target, pullStrength=3.2, stun=1.7 |
| E | Fearness Of Abyss | Effect_17_FearnessOfAbyss | dark_chain | Uppercut | magical/shadow | 90 | 10.5 | 10.5 | 5.4 | 275+108 | ground-target, dashDist=6, stun=1.5 |
| D | Dark Draw | Effect_43_DarkDraw | dark_chain | SpinKick | magical/shadow | 90 | 10.5 | 12 | 5.8 | 270+106 | ground-target, pullStrength=5, stun=1.3 |
| R | Death Wave | Effect_50_DeathWave | dark_chain | PowerSmash | pure/shadow | 190 | 24 | 13 | 7.4 | 690+280 | ground-target, dashDist=8.5, knockback=3.6 |
| F | Madness Blood Boom | Effect_14_MadnessBloodBoom | dark_chain | PowerSmash | pure/shadow | 275 | 62 | 11 | 6.4 | 830+355 | ground-target, knockback=3.8, healAmount=420, awakeningDuration=14, limitBreakBonusPct=0.3 |
| RESERVE | Blood Flood | Effect_06_BloodFlood | dark_chain | Uppercut | magical/shadow | 90 | 10 | 10 | 5.8 | 280+110 | ground-target, healAmount=220 |
| RESERVE | Devil Eye | Effect_32_DevilEye | dark_chain | Idle | magical/shadow | 85 | 11.5 | 12.5 | 5.5 | 255+100 | ground-target, stun=1.9 |
| RESERVE | Expose Of Darkness | Effect_27_ExposeOfDarkness | dark_chain | Uppercut | magical/shadow | 95 | 11 | 11.5 | 6 | 310+122 | ground-target, dashDist=7, stun=1.4 |
| RESERVE | Madness Slash | Effect_36_MadnessSlash | blade_slash | PunchCombo | physical/shadow | 80 | 7.5 | 10 | 4.8 | 295+118 | ground-target, dashDist=6.2 |

**Kachi Frost (freya)** — active loadout Q/W/E/D/R/F = Ice Fatal Wheel / Ice Field / Ice Block Crash / Ice Ring / Purifier Water / Lightning Tornado

| Slot | Skill | Unity prefab | VFX archetype | Anim | Type/Elem | Mana | CD s | Range m | Radius m | Dmg base+per rank | Extras |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Q | Ice Fatal Wheel | Effect_26_IceFatalWheel | ice_shatter | SpinKick | magical/ice | 75 | 6.2 | 12.5 | 4.8 | 235+94 | ground-target, knockback=2.4 |
| W | Ice Field | Effect_25_IceField | ice_shatter | PunchCombo | magical/ice | 90 | 10 | 13 | 6.2 | 245+96 | ground-target, stun=1.8 |
| E | Ice Block Crash | Effect_49_IceBlockCrash | ice_shatter | Uppercut | magical/ice | 95 | 10.5 | 12.5 | 5.6 | 295+114 | ground-target, knockback=2.8, stun=1.6 |
| D | Ice Ring | Effect_26_IceRing | ice_shatter | Idle | magical/ice | 85 | 11 | 0 | 5.8 | 215+85 | self-centred, stun=1.4, shieldAmount=290 |
| R | Purifier Water | Effect_44_PurifierWater | recovery_field | PowerSmash | magical/ice | 205 | 26 | 13.5 | 8 | 560+230 | ground-target, knockback=4, stun=1.5, healAmount=380 |
| F | Lightning Tornado | Effect_01_LightningTornado | lightning_emp | PowerSmash | pure/lightning | 295 | 62 | 13.5 | 6.6 | 790+340 | ground-target, pullStrength=5, stun=2, awakeningDuration=14, limitBreakBonusPct=0.3 |
| RESERVE | Ice Block Fissure | Effect_49_IceBlockFissure | ice_shatter | PowerSmash | magical/ice | 105 | 12 | 13 | 6.2 | 335+128 | ground-target, stun=1.8 |
| RESERVE | Wind Turbulence | Effect_34_WindTurbulance | ice_shatter | SpinKick | magical/wind | 90 | 9.5 | 12.5 | 5.8 | 260+102 | ground-target, pullStrength=3.4 |
| RESERVE | Wind Blast | Effect_39_WindBlast | ice_shatter | KickHigh | magical/wind | 80 | 8.2 | 13 | 5.2 | 250+98 | ground-target, knockback=4.6 |
| RESERVE | Floating Wind Storm | Effect_18_FloatingWindStorm | cyclone_vortex | Uppercut | magical/wind | 105 | 11.8 | 13 | 6.4 | 310+120 | ground-target, pullStrength=4 |

**Kachi Ignis (ignis)** — active loadout Q/W/E/D/R/F = Fire Ball / Flame Prison / Flame Breath / Flame Wall / Flame Tsunami / Blast Flame

| Slot | Skill | Unity prefab | VFX archetype | Anim | Type/Elem | Mana | CD s | Range m | Radius m | Dmg base+per rank | Extras |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Q | Fire Ball | Effect_24_FireBall | projectile_barrage | PunchCombo | magical/fire | 75 | 5.8 | 12.5 | 4.6 | 245+96 | ground-target, knockback=2.2 |
| W | Flame Prison | Effect_04_FlamePrison | flame_wave | Uppercut | magical/fire | 90 | 10.5 | 11 | 5.8 | 270+105 | ground-target, stun=1.7 |
| E | Flame Breath | Effect_19_FlameBreath | flame_wave | KickHigh | magical/fire | 95 | 9.5 | 10.5 | 5.5 | 300+115 | ground-target, knockback=3 |
| D | Flame Wall | Effect_28_FlameWall | flame_wave | Idle | magical/fire | 85 | 10.5 | 11 | 5.8 | 255+98 | ground-target, knockback=2.6, shieldAmount=240 |
| R | Flame Tsunami | Effect_51_FlameTsunami | flame_wave | PowerSmash | magical/fire | 210 | 26 | 14 | 8.2 | 670+275 | ground-target, knockback=5, stun=1.4 |
| F | Blast Flame | Effect_45_BlastFlame | flame_wave | PowerSmash | pure/fire | 290 | 64 | 12 | 6.6 | 810+350 | ground-target, knockback=4.8, stun=1.5, awakeningDuration=14, limitBreakBonusPct=0.3 |
| RESERVE | Fire Cross | Effect_03_FireCross | flame_wave | PunchCombo | physical/fire | 80 | 7.2 | 10.5 | 5 | 265+104 | ground-target, dashDist=4 |
| RESERVE | Flame Eruption | Effect_08_FlameEruption | flame_wave | Uppercut | magical/fire | 100 | 11 | 11.5 | 6 | 335+128 | ground-target, knockback=3.2, stun=1.5 |
| RESERVE | Flame Burst | Effect_19_FlameBust | flame_wave | SpinKick | magical/fire | 90 | 9.8 | 0 | 6 | 290+112 | self-centred, knockback=3.5 |
| RESERVE | Magma Strike | Effect_30_MagmaStrike | flame_wave | PowerSmash | physical/fire | 110 | 12.5 | 10.5 | 6.2 | 365+138 | ground-target, dashDist=5.5, stun=1.6 |

**Kachi Volt (volt)** — active loadout Q/W/E/D/R/F = Electric Field / EMP Attack / Cyber Storm / Holo Shield / Satellite Cannon / Space Fleet Call

| Slot | Skill | Unity prefab | VFX archetype | Anim | Type/Elem | Mana | CD s | Range m | Radius m | Dmg base+per rank | Extras |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Q | Electric Field | Effect_16_ElectricField | lightning_emp | PunchCombo | magical/lightning | 75 | 6.2 | 12.5 | 5.4 | 235+94 | ground-target, stun=1.3 |
| W | EMP Attack | Effect_40_EMPAttack | lightning_emp | SpinKick | magical/lightning | 95 | 10.5 | 12.5 | 6.5 | 265+104 | ground-target, stun=1.9 |
| E | Cyber Storm | Effect_42_CyberStorm | cyclone_vortex | Uppercut | magical/arcane | 100 | 11.2 | 13.5 | 6.2 | 295+116 | ground-target, pullStrength=3.8 |
| D | Holo Shield | Effect_09_HoloShield(IncludeHit) | guardian_shield | Idle | magical/arcane | 85 | 11.5 | 0 | 5.2 | 155+62 | self-centred, shieldAmount=450 |
| R | Satellite Cannon | Effect_54_SateliteCannon | orbital_beam | PowerSmash | magical/lightning | 215 | 27 | 16.5 | 8 | 675+275 | ground-target, stun=1.6 |
| F | Space Fleet Call | Effect_10_SpaceFleetCall | meteor_crash | PowerSmash | pure/lightning | 300 | 64 | 15.5 | 7.6 | 815+355 | ground-target, knockback=3.8, stun=1.9, awakeningDuration=14, limitBreakBonusPct=0.3 |
| RESERVE | Holo Scan | Effect_12_HoloScan | orbital_beam | Idle | magical/arcane | 75 | 8.5 | 14 | 6.4 | 205+82 | ground-target, shieldAmount=210 |
| RESERVE | Core Beam | Effect_38_CoreBeam | orbital_beam | KickHigh | magical/lightning | 105 | 11 | 15 | 4.8 | 350+134 | ground-target, knockback=3 |
| RESERVE | Danger Close | Effect_13_DangerClose | meteor_crash | Uppercut | magical/fire | 115 | 13 | 13.5 | 6.5 | 360+138 | ground-target, knockback=3.6 |
| RESERVE | Airstrike | Effect_41_Airstrike | meteor_crash | PowerSmash | physical/fire | 135 | 16 | 16 | 7.4 | 430+168 | ground-target, knockback=3.8, stun=1.4 |

**Basic attack (`executeBasicStrike`):** melee classes alternate PunchCombo / KickHigh (kick ×1.08 dmg); ranged classes (attackRange ≥ 6 m) fire a coloured bolt (PunchCombo anim). Raw dmg = ATK × U(0.95, 1.05) (+ queued bonuses), goes through crit/evasion PRD. Cooldown = attack interval; anim lock min(0.42, 0.34/(1+AS)). Default range 3.4 m, default CD 0.64 s. RMB target search radius 2.8 m around click then effRange+0.8. Per-class basic VFX style in `BASIC_ATTACK_PACK_STYLES` (e.g. kachi ShockWave_1/ShockWave_3 sheets, ryuji Slash sheets + Sword_1 mesh, seraphina Crystal projectile).

**Universal abilities (`combatEngine` constants):**
- Flash Step (Space): 6.2 m blink, 0.14 s dash, 0.20 s i-frames, CD **10 s**, 1 charge (2 with Mirage Assassin keystone); −8 %/rank CD from Quick-Draw.
- Guard/Parry (G): guard 0.60 s, **perfect window 0.22 s** → 100 % block, attacker stunned 0.8 s, 50 % CD refund, +25 Limit Break; normal guard reduces 60 %; CD **12 s**.
- Recall (B): 4.0 s (2.5 s fast); destination red fountain (−36, 0.16, 0).
- **Limit Break gauge** 0–100: gain finalDamage/120 when dealing, finalDamage/160 when taking (× (1+lbRate)); decays 2 %/s after 12 s out of combat. At 100: Alt+F Limit Burst → 10 s Limit Break + ≥14 s Awakening (+25 % value), cleanse, 0.5 s unstoppable, and fires F skill if learned & off CD.
- Passive gold **45 g/s** (Turbo 90).

**Death/respawn:** respawn = min(**38 s**, 5 + 1.25 × level) (Turbo: `MATCH_MODES.turbo.respawnScale` 0.5; bots apply ×0.65 in Turbo); 1.0 s invulnerability after respawn; buyback cost 500 + 200 × level, CD 180 s; Aegis of the Immortal reincarnates in place after 3 s; Divine Rapier drops on death. Respawn at own fountain.

---

## 4. AI heroes (`aiHeroes.js`)

**Roster:** bots are the other Kachi class forms (no duplicates while possible): pool order = `HEROES` array order excluding the player's class (`kachi, ryuji, aegis, seraphina, vex, nova, kage, freya, ignis, volt`; vex & kage only if secret unlocked). Default 4v4 → 3 allies + 4 enemies. Bots share the player's combat engine (`computeHeroStats`, `resolveDamage`, inventory/crafting), use a 22-bone procedural VRM-compatible rig driven by the same IK animator, and fire the same pack VFX. Names = class names (e.g. "Kachi Kurogane").

**Difficulty profiles (`AI_DIFFICULTY_PROFILES`):**

| | think s | skill cast chance | flash-dodge | parry | retreat HP | aggression | passive g/s | passive XP/s | shop interval s |
|---|---|---|---|---|---|---|---|---|---|
| easy | 0.72 | 0.42 | 0.18 | 0.06 | 26 % | 0.72 | 18 | 8 | 8.5 |
| normal | 0.42 | 0.72 | 0.48 | 0.22 | 22 % | 1.0 | 28 | 13 | 5.5 |
| hard | 0.26 | 0.90 | 0.76 | 0.46 | 22 % | 1.2 | 42 | 20 | 3.5 |
| nightmare | 0.16 | 0.98 | 0.92 | 0.68 | 20 % | 1.4 | 60 | 28 | 2.2 |

**Decision logic (`thinkForBot`, priority order, re-evaluated every think interval):**
1. **Duel**: if in duel, chase opponent; if outside shrinking ring (ring − 1.2 m) run to centre and maybe Flash Step.
2. **Retreat**: HP < retreatHpPct → go to own fountain (Flash Step if enemy hero < 9.5 m); stay until HP ≥ 82 %.
3. **Boss Rush**: attack nearest boss/rush/event unit, else hold centre.
4. **Player stance orders (F11, allies only)**: `follow_me` (escort player, attack threats within 13.5 m of player), `defend_base` (attack non-neutral invaders within 24 m of fountain), `push_center` (enemy hero ≤22 m → minion ≤18 m → walk to centre / enemy core in Siege), `farm_boss` (Lv ≥5 boss, else camps). Default `balanced`.
5. **Balanced utility scorer:** (a) power rune within 22 m → pick up; (b) active centre event: event unit ≤32 m, or King of Coliseum hold centre ≤28 m; (c) engage enemy hero within 19 × aggression m, score = (1 − targetHP%) × 35 + (22 − dist) × 1.4; (d) Lv ≥10 and HP ≥65 % → world boss within 34 m; (e) farm camps by tier (Lv 1–4 T1, 5–9 T2, 10+ T3; after Lv 12 only even slot indices farm); (f) Siege → `siege_core`; (g) `skirmish`; (h) `patrol_center`.
- **Skill use:** roll skillCastChance; try slots in order **F → R → D → Q → W → E**; R/F reserved for heroes, bosses or duels; needs mana and target within range+1.2 m (self skills: radius). CD = max(1.2, cd × max(0.25, (1−CDR)(1−ultCdr))).
- Auto level skills/tree, auto-shop from class recommended build every shopInterval; Flash Step/parry by profile chances.
- Kill bounty & respawn go through `matchDirector.recordHeroKill`; respawn = computeRespawnTime × (Turbo 0.65). Bot fountain points (±42.5, 0.16, 0).

---

## 5. Minions & waves (`minions.js`)

| | AI Robot Minion (`minion_robot.glb`) | GPU Monster (`gpu_monster.glb`) |
|---|---|---|
| HP | 340 | 760 on wave 2, +55 per wave after wave 2 |
| ATK (flat, per hit) | 24 | 48 |
| Move speed | 4.15 m/s | 3.75 m/s |
| Attack range / aggro | 2.55 m / 10.5 m | 3.0 m / 11.5 m |
| Attack CD | 1.18–1.40 s (anim lock 0.72) | 1.32–1.54 s (anim lock 0.56, procedural lunge-slam) |
| Reward (to killer hero) | 220 g, 120 XP | 420 g, 240 XP |
| Rig/anim | 21-bone rig, clips Idle/Run/PunchCombo/Hit | static mesh auto-skinned to 11-bone quadruped, procedural gait; scale 2.45; knockback ×0.65 |
| Team tint | red `#CF151A` / blue `#1D8FE1` (GPU HP bar `#FF5A1F` / `#00E5FF`) | |

**Timing & composition:** initial wave on match reset (robots anchored at x ±16.5), then every **18 s** (`WAVE_INTERVAL`). Escalation level = floor(matchTime / **35 s**). Per team per wave: robots = min(7, 4 + esc); GPU monsters = 0 on wave 1, else min(4, wave + floor(esc/2)); wave total ≤ 10. Caps: **36 active total (18/team)**, **6 active GPU per team**. Spawn rows: robots at z offsets −3.6, −1.2, 1.2, 3.6, −5.6, 5.6, 0 and x = ±(32.2 + stagger); GPUs at z ±2.6, ±5.2, x = ±(29.2 + rank×2.8).
**Pathing/behaviour:** acquire nearest enemy minion in aggro range; **blue minions also target the player (Kachi) if in aggro**; otherwise march toward x = +37 (red) / −37 (blue) at their row (laneZ ×0.85) with soft neighbour separation; melee when in range. Minions only ever target other minions and (blue side) Kachi — they ignore AI bots; bots can still attack minions. Minions are paused during duels. Kachi earns 60 % of the XP when an allied minion kills a blue minion within 13.5 m of her. Minion deaths do not change team kill score.

---

## 6. Neutral ecosystem & bosses (`neutralEcosystem.js`)

**Camps** (team 2; camp escalation every **60 s** adds +1 creep up to maxCount; global cap **32** creeps; Night: T2–T3 enraged +15 % dmg, +25 % gold):

| Camp | Pos (x,z) | Tier | Archetype | Count→max | HP | ATK | Armor | MS | Range | Gold | XP | Lumber | Respawn |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| NW Hollow Scouts | (−24,−18) | 1 | hollow_scout | 3→5 | 600 | 36 | 6 | 3.8 | 2.3 | 280 | 160 | 0 | 30 s |
| SW Forest Spiders | (−24,18) | 1 | forest_spider | 3→5 | 650 | 38 | 5 | 4.1 | 2.2 | 300 | 175 | 0 | 30 s |
| NE Rogue Bandits | (24,−18) | 1 | rogue_bandit | 3→5 | 760 | 44 | 8 | 4.2 | 2.3 | 380 | 210 | 0 | 30 s |
| SE Forest Spiders | (24,18) | 1 | forest_spider | 3→5 | 650 | 38 | 5 | 4.1 | 2.2 | 300 | 175 | 0 | 30 s |
| N-Mid Ogre Bruisers | (−14,−25) | 2 | ogre_bruiser | 2→4 | 2,400 | 82 | 14 | 3.4 | 2.8 | 1,350 | 580 | 0 | 60 s |
| S-Mid Lava Golems | (14,25) | 2 | lava_golem | 2→4 | 2,950 | 92 | 18 | 3.1 | 2.9 | 1,650 | 680 | 0 | 60 s |
| W-Ancient Cursed Samurai | (−32,24) | 3 | cursed_samurai | 2→3 | 7,400 | 142 | 24 | 3.7 | 3.1 | 4,200 | 1,400 | 30 % | 90 s |
| E-Ancient Shadow Anbu | (32,−24) | 3 | shadow_anbu | 2→3 | 6,800 | 150 | 20 | 4.2 | 3.0 | 4,000 | 1,400 | 30 % | 90 s |

T3 creeps cast telegraphed slashes ("Cursed Iaido Slash" `#CF151A`, "Shadow Crescent Slash" `#A855F7`). Creep models are procedural (`buildCreepModel`), tier-coloured overhead bars (T1 green / T2 yellow / T3 orange on minimap).

**World bosses** (`WORLD_BOSS_DEFS`; knockback resistance ×0.25; leash → walk home and regen 5 % max HP/s):

| Boss | Pos | HP | ATK | Armor | MS | Range | Aggro / leash | Respawn | Spawn | Skill (CD) | Rewards |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Menos Grande "Gillian Lord" (T4) | (0,−33) | 18,000 | 195 | 18 | 3.1 | 4.5 | 9.5 / 13.5 | 120 s | 0:00 | Cero Laser — line 14 × 3.4 m, 1.2 s charge, 420 magical (7.5 s) | 10,000 g, 2,500 XP, 1 lumber, boss_soul + hollow_core |
| Mogul Khan "Axe Warlord" (T4) | (0,33) | 20,000 | 220 | 26 | 3.5 | 3.8 | 9.5 / 13.5 | 120 s | 0:00 | Counter Helix Spin — circle r 6.8, 1.0 s, 480 physical (6.5 s) | 12,000 g, 2,800 XP, 1 lumber, boss_soul + titan_heart |
| Nine-Tails Calamity Beast (T5) | (0,0.2,0) | 45,000 | 310 | 32 | 3.9 | 4.8 | 12.5 / 16.5 | 180 s | **10:00** (600 s) | P1: Tailed Beast Shockwave circle r 9.5, 1.2 s, 560 magical; **P2 at ≤50 % HP**: 3 × Tailed Beast Meteor r 4.0, 1.3 s, 650 magical (6.8 s) | 20,000 g split across team, 5,000 XP, 2 lumber, celestial_essence + boss_soul, team **Calamity Blessing +20 % all stats 120 s** |

First boss kill per match gives +1 bonus tree point. Telegraphs are ground decals filling over chargeTime (UI context bar shows telegraph progress).

**Power runes** (every **120 s**, Turbo 60 s; spawn at both shrines):

| Rune | Colour | Effect |
|---|---|---|
| Haste | `#EF4444` | +240 flat MS, +45 %, max MS for 20 s |
| Double Damage | `#3B82F6` | +80 % base ATK 25 s |
| Arcane Surge | `#A855F7` | +30 % CDR, −40 % mana cost 25 s |
| Regeneration | `#22C55E` | 10 % max HP & MP per s for 12 s |
| Illusion | `#F59E0B` | 2 decoys, +35 % phantom strike dmg 20 s |
| Bounty Orb | `#FACC15` | instant +1,200 g, +150 XP to picker & team |

**Centre arena events** (every **210 s** = 3:30, Turbo 105 s; rotation King → Caravan → Rift; suspended during duels and Boss Rush):
- **King of the Coliseum** (45 s): team with more live heroes within 10.5 m of (0,0) earns **80 g/s** per hero.
- **Golden Spirit Caravan** (45 s): 4 fleeing gold spirits, 2,600 HP, 0 ATK, 1,800 g + 350 XP each.
- **Hollow Rift Incursion** (60 s): Hollow Rift Commander (0,0) 9,500 HP, 165 ATK, 5,000 g, 1,500 XP, 1 lumber (boss) + 2 Reapers (±4.2, ±2.8) 3,200 HP, 88 ATK, 1,200 g, 450 XP.

**Boss Rush waves** (8 s between waves; sanctuary takes ATK×0.45/s from rush units within 5.5 m of centre; wave clear: +2,500 + 600×wave gold and +650 + 180×wave XP per ally): 1 Cursed Samurai Warlord 5,500/120; 2 Shadow Anbu Captain 6,500/140; 3 Hollow Rift Sovereign 9,000/165; 4 Menos Grande Vanguard 14,000/195; 5 Mogul Khan Berserker 16,500/220; 6 Gillian Overlord 20,000/240; 7 Twin Raid Vanguard ×2 18,500/250; 8 Abyssal Executioners ×2 22,500/275; 9 Crimson War Council ×2 26,000/300; 10 Nine-Tails Calamity Emperor 52,000/360 (HP/ATK).

**Wards:** observer (vision 16 m, 180 s) and sentry (12 m, 150 s), placed from items.

---

## 7. Combat & stats math (`combatEngine.js resolveDamage`)

**Pipeline order:** 1 Flash-Step i-frames (dodge) → 2 invulnerable/stasis → 3 perfect parry (block + 0.8 s stun on attacker; Fortress Sovereign reflects AoE 8.8 m) / normal guard (−60 %) → 4 magic immunity (Avatar / Dragon Bastion; ult pierce items/keystone deal 50 %) → 5 crit roll (**PRD**, basic attacks; forced crits from Asura's Wrath/Voidwalk) → 6 evasion (PRD, basic attacks only; bypassed by True Strike/Phantom Executioner) → 7 pre-mitigation: spell amp on magical, Ragnarok Cleaver +4 % target max HP, ambush bonus, offensive % (Giant Slayer, boss dmg, execute +20 % vs <35 % HP), siege type ×0.75 vs heroes → 8 Thorns reflect → 9 flat block (Unbreakable Stance, not vs pure) → 10 elemental reactions → 11 mitigation → post-mitigation DR (guard 60 %, Infinity Gauntlet 20 %, Duelist Pride, ranged DR) → 12 shield absorb (Guard Break shatters shields) → 13 survival triggers (Immortal Colossus lethal save → 1 HP + 2 s invuln + 35 % heal; Second Wind at <30 % HP) → 14 lifesteal (basic attacks), spell vamp (skills), Limit Break gains → 15 popup colour.

- **Armor:** multiplier = `1 − (0.05·A) / (1 + 0.05·|A|)` with A = max(−20, armor×(1−pen%) − flatPen) (Warcraft-style; armour 10 → −33 %, 100 → −83 %).
- **Magic resist:** base **25 %**, multiplicative stacking `1 − Π(1 − src)`, cap **80 %**; multiplier = 1 − MR×(1 − magicPen%).
- **Pure:** no mitigation. **Siege:** 75 % to heroes.
- **Crit:** base chance per class (8–28 %), cap 85 %, multiplier ≥ **1.75** (items up to 2.6). Uses Warcraft/Dota **PRD** (`computePrdC`).
- **CDR:** multiplicative, soft cap **45 %**, **60 %** with Transcendent Sage keystone. Skill CD floor factor 0.25.
- **Tenacity:** multiplicative cap **65 %**, reduces hard CC (stun, silence, root, taunt, blind, banish, fear) and slows; min CC 0.2 s.
- **Attack speed** cap +500 %, min interval 0.20 s. Evasion cap 60 %. MS clamp 180–650 GDD (3.6–13 m/s).
- **Elemental reactions:** lightning on Chilled/Wet/Frost-burn → **ELECTROCUTED** (+25 % magical bonus, 0.6 s micro-stun, consumes chilled/wet); wind on Burn → **WILDFIRE** (+20 % magical, −15 armour 4 s, spreads 6.2 m).
- **Wall slam:** knockback into pillar/arena edge → +15 % damage + 1.0 s stun (`checkWallSlam`).
- **Status / buff types in code:** stun, silence, root, taunt, blind, banish, fear, slow, chilled, wet, frost_burn, burn, pure_burn, electrocuted, wildfire, armor_shred, heal reduction; buffs: unstoppable, invulnerable, stasis, phase, vanish, invis, limit_break, awakening, perfect_parry, second_wind, duel_champion (+15 % all stats 90 s), calamity_blessing (+20 % 120 s), avatar, dragon_bastion, satanic_surge, elixir_fury/arcana, heal_potion_hot, chakra_elixir_hot, prism_grace_armor, phantom_crit_ms, kiting_ms, rune_haste / rune_double_damage / rune_arcane_surge / rune_regeneration / rune_illusion, creep-archetype debuffs.
- **Damage popup colours:** physical `#FFFFFF`, crit `#FFC83D`, magical `#00E5FF`, pure `#E879F9`, siege `#F59E0B`, heal `#34D399`, parry `#FACC15`, blocked `#94A3B8`.

---

## 8. Economy

**Gold sources:** passive 45 g/s (Turbo 90; bots 18/28/42/60 by difficulty); robot 220 g / GPU 420 g; camps 280–4,200 g; bosses 10k/12k/20k (team split); hero kill **600 + 120 × victim level**; first blood +1,500 g (+1 tree point); streak bonus on reaching tier (3 kills 500, 4: 750, 5: 1,000, 6: 1,300, 7: 1,650, 8: 2,000, 9: 2,500, 10: 3,000, 11: 3,500, 12+: 3,000 each); **shutdown** = 500 × min(7, victim streak tier) (+1 lumber if victim streak ≥ 6); assist = 250 + 40 × victim level + 40 % of shutdown split; duel win 5,000 g (+250 g "cheer" to allies who cheered); King of Coliseum 80 g/s; Caravan 1,800 g per spirit; Bounty rune 1,200 g; Boss Rush wave clear. All × 2 in Turbo.
**XP sources:** kill **320 + 85 × victim level** (×1.25 underdog if ≥3 levels below enemy average); minions/camps/bosses as tables; bots passive XP/s; Tome of Experience +1 level.
**Lumber** (secondary currency): T3 camps 30 %, bosses 1–2, duel win +1, shutdown of 6+ streak; buy 15,000 g / sell 10,000 g. **Boss materials:** boss_soul, hollow_core, titan_heart, celestial_essence (also buyable in Mythic shop 10k–18k).

**Inventory:** 6 main slots + 1 Signature Artifact slot (7) + 3 stash slots (auto-transfer in base shop). Sell refund 70 %; undo purchase within 10 s if unused. Shops usable in base range or secret shop (r 7.5); Turbo = anywhere. Auto-forge: buying a recipe item buys missing components + fee in one click; combine portals in bases.

**Item catalog:** **64 items** — basic 14, consumables 9, tier2 fusions 12, mythic 12 (incl. 4 boss materials), tomes 7, signature artifacts 10 (one per class, 25,000 g + 1 lumber + boss_soul). Shops tabs: Recommended, Basic Gear, Consumables & Utility, Tier 2 Fusions, Tier 3 Mythics, Permanent Tomes, Signature Artifacts. Note item stats are large (e.g. +100 armour) relative to hero base armour 5–16.

Representative items:

| id | Name | Shop | Tier | Cost g | Lumber | Recipe | Stats | Active / Passive |
|---|---|---|---|---|---|---|---|---|
| boots_of_speed | Boots of Speed | basic | 1 | 4000 | 0 | — | moveSpeed 140 | — |
| warriors_axe | Warrior's Axe | basic | 1 | 7500 | 0 | — | atk 150, atkSpd 0.25 | — |
| mithril_shield | Mithril Shield | basic | 1 | 7500 | 0 | — | armor 100 | — |
| crimson_claws | Crimson Claws | basic | 1 | 5000 | 0 | — | atk 60, crit 0.2, critMult 1.8 | — |
| chrono_gem | Chrono Gem | basic | 1 | 5500 | 0 | — | cdr 0.12, spellAmp 0.12 | — |
| blink_charm | Blink Charm | basic | 1 | 6000 | 0 | — | — | Blink (14s CD) |
| greater_healing_potion | Greater Healing Potion | consumables | 0 | 500 | 0 | — | — | Drink Healing Potion (3s CD) |
| town_portal_scroll | Town Portal Scroll | consumables | 0 | 400 | 0 | — | — | Town Portal (30s CD) |
| imperial_sword | Imperial Sword | tier2 | 2 | 17000 | 0 | warriors_axe+mithril_shield +2000g fee | atk 240, armor 200 | Imperial Sundering |
| phantom_demon_edge | Phantom Demon Edge | tier2 | 2 | 12500 | 0 | crimson_claws+gloves_of_haste +3000g fee | atk 190, atkSpd 0.6, crit 0.35, critMult 2.4 | True Strike |
| spellbreaker_mantle | Spellbreaker Mantle | tier2 | 2 | 12000 | 0 | spellweaver_cloak+champion_belt +3500g fee | mr 0.4, str 60, hp 2200 | Avatar (Magic Immunity) (40s CD) |
| chrono_hourglass | Chrono Hourglass | tier2 | 2 | 19000 | 0 | chrono_gem+mana_crystal+mithril_shield +3000g fee | armor 120, mp 1200, cdr 0.18 | Golden Stasis (45s CD) |
| dragonheart_cuirass | Dragonheart Cuirass | mythic | 3 | 26000 | 0 | golden_aegis_shield+spellbreaker_mantle +titan_heart | armor 420, mr 0.5, hp 5500, str 120 | Dragon Bastion (45s CD) |
| aegis_of_immortal | Aegis of the Immortal | mythic | 3 | 18500 | 0 | stone_of_health+mithril_shield +8000g fee +boss_soul | hp 3500, armor 250 | Reincarnate |
| divine_rapier_calamity | Divine Rapier of Calamity | mythic | 3 | 29500 | 0 | imperial_sword+phantom_demon_edge +celestial_essence | atk 900, spellAmp 0.5, lifesteal 0.3 | Calamity Wager |
| omniscience_grimoire | Omniscience Grimoire | mythic | 3 | 38500 | 1 | arcane_sovereign_staff+chrono_hourglass +5000g fee +1 lumber | int 160, spellAmp 0.45, cdr 0.25, hp 3000, mp 3000 | Omniscient Refresher (120s CD) |
| tome_omni | Tome of Omni-Mastery | tomes | 0 | 12000 | 0 | — | — | Tome: {"str":15,"agi":15,"int":15} |
| tome_xp | Tome of Experience | tomes | 0 | 10000 | 0 | — | — | Tome: {"levelGain":1} |
| art_kachi | Crimson Overdrive Gauntlets | artifacts | 4 | 25000 | 1 |  +25000g fee +1 lumber +boss_soul | agi 100, atk 250, armor 150 | Blaze Overdrive Evolution |

Other actives: Healing Potion (2 charges, 500 HP instant + 1,500 over 3 s), Chakra Elixir (1,000 MP + 20 MP/s 10 s), Observer Ward (2 charges, 180 s), Sentry Ward, Dust of Appearance (15 s CD), Town Portal (2.5 s channel, 30 s CD), Elixir of Fury/Arcana (180 s: +120 ATK & 15 % LS or +25 % amp & 10 % CDR), Scroll of Reawakening (respec at fountain), Lumber Voucher (15,000 g).

**Skill tree (`skillTreeData.js`, the one used by kachi.js):** 4 branches — **Warpath** (physical offense/crit/execution, `#CF151A`), **Spiritpath** (spell power, CDR), **Ironpath** (tank/sustain), **Shadowpath** (mobility/economy). **36 nodes** = 4 branches × (2 T1 + 2 T2 + 2 T3 + 1 T4 + 2 T5 keystones). Tier gating: T1 Lv 1 / 0 branch pts; T2 Lv 5 / 2 pts; T3 Lv 10 / 5 pts; T4 Lv 15 / 8 pts; T5 keystone Lv 20 / 11 pts, max rank 1, the two keystones in a branch are mutually exclusive. Max ranks: T1 5, T2 4, T3 3, T4 3. **32 mastery points max** (1 per level + bonus points for First Blood, first boss, first duel). **8 keystones** (Asura's Wrath, Blade Saint, Transcendent Sage, Cataclysm Weaver, Immortal Colossus, Fortress Sovereign, King of the Arena, Mirage Assassin). **6 Hybrid Crests** unlock at **8 points in each of two branches**: Spellblade (War+Spirit), Berserker Juggernaut (War+Iron), Phantom Executioner (War+Shadow), Arcane Bastion (Spirit+Iron), Chrono Trickster (Spirit+Shadow), Wandering Ronin (Iron+Shadow). 4 presets (Burst Striker, Spell Weaver, Iron Vanguard, Shadow Duelist). Respec must be done in the base/fountain (Turbo: anywhere); free before 5:00 match time, otherwise via Scroll of Reawakening. (A second, per-class 3-branch × 4-tier, 12-node tree is also defined in `heroesCatalog.js buildSkillTree` — e.g. Kachi WARPATH/SPIRITPATH/IRONPATH — used for UI flavour; treat the 36-node tree as authoritative.)

---

## 9. Match director (`matchDirector.js`)

**State machine:** phase `lobby` → `active` → `ended`. Update order per frame: duel machine, centre events, runes + day/night, boss rush, telemetry (every 15 s: gold diff series), win check.

**1v1 Coliseum Duels:** every `duelIntervalSec` (default 300 s; 180 or off). Warning at T−**15 s** ("1v1 COLISEUM DUEL IN Ns"). Champions: round-robin per team (player rotates in), or highest net worth at match point (either team ≥ killLimit − 3) / sudden death. All other heroes, bots and minions paused; positions saved; champions refreshed and teleported to (−7, 0.2, 0) and (+7, 0.2, 0). After **30 s** a fire ring shrinks from **12.5 m → 3.0 m over 25 s**, outside burns **6 % → 12 % max HP/s pure**. Timeout **75 s** → higher HP % wins. Winner: +5,000 g, +1 lumber, +1 team kill, 90 s Duel Champion aura (+15 % all stats), first duel win +1 tree point; allies who "cheered" +250 g. Music switches to intense; duel_horn SFX.

**Kill streaks (`STREAK_TIERS`):** 3 Killing Spree (500 g), 4 Dominating (750), 5 Mega Kill (1,000), 6 Unstoppable (1,300), 7 Wicked Sick (1,650), 8 Monster Kill (2,000), 9 Godlike (2,500), 10 Beyond Godlike (3,000), 11 Blood Lust (3,500), 12+ repeats 3,000. **Multi-kills** within **15 s**: Double, Triple, Quadra, Ultra, Rampage (6+). **Ownage** on 5 unanswered team kills (then every odd count). First Blood. Shutdown when ending ≥3 streak.

**Scoring:** team kill score red/blue (duel kills awarded via duel resolution); per hero K/D/A, CS, hero damage, damage tanked, healing, boss kills, duel wins, net worth. **MVP score** = kills×3.5 + assists×1.6 − deaths×1.4 + heroDamage/2500 + bossKills×4 + duelWins×5 + 4 if on winning team. Post-match awards: Match MVP, top kills, top damage, top duelist, top boss slayer; timelines (kill timeline, events), gold diff graph; saved to local history. Surrender supported (Pause menu).

**Announcer callouts (`voiceAnnouncer.js ANNOUNCER_CALLOUTS`, 24 ids):** first_blood, double_kill, triple_kill, quadra_kill, ultra_kill, rampage, killing_spree, dominating, mega_kill, unstoppable, wicked_sick, monster_kill, blood_lust, godlike, beyond_godlike, holy_shit, ownage, transcendent, shutdown, boss_spawn ("WORLD BOSS AWAKENED!"), boss_slain, duel_start ("COLISEUM DUEL!"), victory, defeat. Each has banner text, colour (e.g. first_blood `#FF243C`), duration 3.4–5 s, priority 6–10, music duck −4.5 to −6 dB. Queue max 4, FIFO by priority. Text-only announcements (banner, no voice clip) for: match start "<MODE> — FIGHT!", POWER RUNES SPAWNED, event names, NIGHTFALL/DAYBREAK, FIRE RING CLOSING, duel warnings, Boss Rush waves. Kill feed text uses "X pwned Y's head for Ng!" style, keeps 18 entries.

---

## 10. UI / HUD (`ui.js`, `focMenus.js`, `style.css`)

DOM overlay over the WebGL canvas. Scalable wrapper `#foc-hud-root` (HUD scale 75–125 %). Chamfered "tech panel" frames (clip-path chamfer 8/12/14/18 px) on navy glass `rgba(12,48,74,0.86)` with circuit-trace SVG background.

**Arena HUD layout:**
- **Top-left stack:** F1 hero quick card (38 px portrait, F1 tag, control-group "1" tag, level, name, K/D/A, mini HP/MP bars; click centres camera); buff (green/gold) & debuff (red) strip; **target inspection drawer** (portrait, name, level, HP/MP bars, stats row, statuses, live item build, "focus" button) for any LMB-selected unit.
- **Top-centre:** red team mini-portrait strip | **broadcast scoreboard** (RED kills – clock – BLUE kills, mode tag, kill-limit progress bars, day/night orb, sub-bar: next duel chip, boss pips N/S/C, next rune chip; Siege core HP row) | blue strip. Below: **context bar** for boss / duel / arena event (title, HP bar, meta text, telegraph progress, duel "cheer" button).
- **Top-centre ribbon:** global announcer banner (killer & victim portraits, player name, team pill, streak pill, kicker, title, subtitle).
- **Top-right stack:** wallet (gold, lumber, boss souls), quick buttons (shop, tree, multiboard, mute, music), collapsible multiboard (M), animated kill feed, chat/command drawer (Enter).
- **Bottom dock (3 columns):** **Left:** tactical minimap canvas 224 × 162 px (CSS ≈212–222 × 154–158) with day/night badge and camera button; draws team base tints, dais & pillars, secret shops (gold diamonds), turrets, camps (T1 green `#22C55E`, T2 yellow `#FACC15`, T3 orange `#F97316`, grey when dead), bosses, runes, units and pings; click to move camera. **Centre:** hero console — inspect banner, level-up/skill-point ribbon, recall channel bar, portrait with class badge & respawn/buyback overlay when dead, stat strip (ATK, ARM, MR, SPD, STR/AGI/INT), universal chips (Flash Step [Space], Parry [G], Recall [B], Tree points [T] with CD values), **Limit Break gauge 0–100 %**, 8-slot skill row **P Q W E D R F +** (icon, rank pips, CD overlay, mana cost, tooltip with prefab/tags), level crest + segmented HP bar (with shield overlay and regen text), MP bar, XP bar. **Right:** 2 × 3 inventory grid + ornate 7th artifact slot (CD overlay) + 3-dot stash strip + pinned quick-buy (next recommended component, cost) + SHOP (N) button.
- **World-space:** diegetic overhead HP/MP/name bars for player, AI heroes, bosses (DOM projected at 60 fps); 3D HP bars on minions/creeps; floating combat text (§7 colours); move/attack click ripples; telegraph decals; selection ring.
- Toast line at top (fixed, top 78 px, centred); dead overlay with respawn timer & buyback button; loading overlay with progress bar.

**Screens & modals:** Loading overlay; **Main menu** (Kachi on dais, hero dock with portrait/role/weapon, roster strip, music/mute buttons); **Showcase** (10-class roster, class spec sheet: portrait, attr/style/height pills, stat bars, weapon/armour, innate, 6 active + 4 reserve skills, 8 animation clip buttons, skeleton toggle, Mixamo toggle/upload FBX); **Overview** (hotspot callout cards: fullDeck, center, redBase, blueBase, northGate); FoC **Lobby** (mode, draft, kill limit, duel frequency, theme, team size, difficulty, host command line); **Hero select**; **Shop / Item encyclopedia** (7 tabs, stat category filters: ATK, ARM, HP, Spell Amp, CDR, Lifesteal, Speed…, recipe tree view, quick-buy pin); **Skill tree** (4 branches, crests, presets, respec); **Match history**; **Pause** (resume, settings, surrender); **Allies** (F11 bot stance orders: Balanced, Group & Push Center, Defend Base, Farm Jungle/Boss, Follow Me); **Controls help** (F9); **Combat log** (F12); **Settings** (video: resolution, display mode, FPS cap 120, vsync, shadow quality, VFX density, camera shake 70, colour-blind mode, camera height 1900; audio: master 80, SFX 85, music 55, announcer 90, ping 80, mute when minimised; controls: quick-cast per slot, edge-pan 65, MMB drag, minimap misclick 120 ms, full key rebinding; gameplay: HUD scale 100, damage numbers, auto-attack after skill, auto-combine, range indicators); **Scoreboard** (Tab); **Ping wheel**; **Post-match** (winner, reason, MVP, awards, graphs); Hero switcher modal (10 classes), Pack Skills matrix modal (100 skills, role filter), Brand guide modal.

**Brand palette (`brand.js`, CSS vars):** PC Worth Navy `#0C304A` (deep `#071A29`), Red `#CF151A`, Deep Red `#AC171B`, Dark Slate `#17222B`, Steel Blue `#22618A`, Accent Tech Blue `#1D8FE1`, Cyber Cyan `#00E5FF`, Silver `#D8E0E6`, Light `#F4F7F9`, White `#FFFFFF`, Gold `#FFC845`, HP green `#28D17C`, HP low `#FF3B4E`. Colour balance white 55 / navy 28 / red 14 / accent 3. **Fonts:** display **Chakra Petch** (500/600/700, Google Fonts), UI **Inter** (400–800), mono JetBrains Mono/Consolas. Tagline "We Make IT WORTH!". Logos `pcw_logo.png`, `pcw_mark.png` (favicon), `tex_pcw_medallion.png`.

---

## 11. VFX (`vfx.js`, `packPrefabData.js`)

Every skill has a `vfxType` (13 archetypes) plus a Unity prefab recipe (`PACK_PREFAB_RECIPES`, 117 recipes = 100 skills + 17 system/boss/item) that selects meshes (FBX), flipbook sheets (4×4, 16 frames, 512 px) and colour palette (skill `color`/`secondaryColor`). Effects are additive, HDR-coloured (emissive 1.6–1.65×, bloomed), max **48 active effects**, plus spark bursts, camera shake and pooled flash lights. Ground decals sit at `getSurfaceY`.

| # | Archetype | Look (one sentence) | Main assets |
|---|---|---|---|
| 1 | fist_flurry | Rapid cones of shockwave rings punched forward with glowing fist orbs and spark bursts along a dash path. | Donut_Mesh, Circle, Cylinder_01, Sword_1 FBX; ShockWave/Slash/Ring sheets |
| 2 | cyclone_vortex | A spinning tornado/black-hole funnel with spiral debris and pull rings. | Tornado, BlackHole, Donut_Mesh, LongSlide FBX; Slash/Ring/ShockWave/Explosion/Smoke sheets |
| 3 | blade_slash | Big crescent slash arcs with orbiting/plunging energy swords, ground fissure cracks and metallic sparks. | Slash_1–6 sheets, Sword_1, Donut_Mesh FBX, Crack textures |
| 4 | guardian_shield | Translucent geodesic half-sphere barrier dome with crystal wards and ring halos. | Halfsphare, Halfsphere_2, Crystal FBX; Ring_1 sheet |
| 5 | recovery_field | Expanding holy ground circle with radiant light pillars, rising motes and bloom rings. | HolyTexture, Mark_*, Ring.fbx, Donut_Mesh; Ring_1 sheet |
| 6 | orbital_beam | A vertical sky/rail cannon beam slamming a ground reticle, with shockwave and smoke. | Beam, Cylinder_01 FBX; ShockWave/Explosion/Smoke sheets |
| 7 | meteor_crash | Air-strike: gunship/drone flyover drops warheads into a mushroom-cloud explosion with shock dome. | Chopper_01, UAV_01, Bullet, MushroomCloud_01, Halfsphare FBX; Explosion_1–10, Fire, Smoke, ShockWave sheets |
| 8 | projectile_barrage | Volleys of arrows/bullets raining or fired horizontally, each ending in a flipbook explosion. | Arrow_1, Bullet FBX; Explosion & ShockWave sheets |
| 9 | flame_wave | A rolling wall/tsunami of fire or a breath cone, with fire flipbooks and smoke. | Wave, Halfsphere_2 FBX; Fire, Fire_2, Explosion_1–7, Smoke sheets |
| 10 | ice_shatter | Crystal ice spires erupting (or a falling glacier) with frost turbulence and shatter shards. | Crystal, Tornado FBX; Ring_2, Slash_3, Smoke_3 sheets |
| 11 | dark_chain | Abyssal void pool with chains/spiderweb snares and dark waves/blood domes. | Chain, Spiderweb textures; Wave, Halfsphare FBX |
| 12 | lightning_emp | Jagged multi-bolt 3D lightning arcs and EMP rings, lightning tornado/columns; Piloto lightning overlay. | Tornado, Cylinder_01 FBX; ShockWave/Ring sheets; Piloto bolt/nova/arcs flipbooks |
| 13 | time_warp | Rotating rune portals/rings and a time-field dome with floating card shards. | Ring, Ring_2, Circle, Halfsphare FBX; Ring_2/Ring_3/ShockWave_3/Smoke_1 sheets |

**Archetype usage by skill:**

- `fist_flurry` (7): kachi:Fastest Fist, kachi:Muscle Arts, kachi:Rising Attack, kachi:Energy Strike, kachi:Power Enhancement, kachi:Supercyan Aura, kachi:Spiral Wheels
- `cyclone_vortex` (8): kachi:Wind Cyclone, vex:Storm Tornado, vex:Black Hole, vex:Cosmic Horror, vex:Universe Eater, vex:Star Planet, freya:Floating Wind Storm, volt:Cyber Storm
- `blade_slash` (13): ryuji:Ground Slash, ryuji:Shining Slash Dance, ryuji:Massive Slash, ryuji:Dimension Cutter, ryuji:Intangible Slash, ryuji:Wind Blade, ryuji:Steel Storm, ryuji:Sword Force, ryuji:Sword Dance, ryuji:Sword Boundary, aegis:Spear Attack, kage:Critical Slash, kage:Madness Slash
- `guardian_shield` (5): aegis:Guardian Shield, aegis:Glory Shield, aegis:Glory Boundary, seraphina:Holy Shield, volt:Holo Shield
- `recovery_field` (8): seraphina:Holy Emission, seraphina:Recovery Field, seraphina:Light In Full Bloom, seraphina:Lumen Judgement, seraphina:Holy Redemption, seraphina:Genesis Origin, seraphina:Power Of Mystic, freya:Purifier Water
- `orbital_beam` (6): seraphina:Purifier Beam, nova:Precise Shot, nova:Orbital Annihilation Beam, volt:Satellite Cannon, volt:Holo Scan, volt:Core Beam
- `meteor_crash` (11): kachi:One-Hand Smash, kachi:Meteor Strike, aegis:Ground Scatter, aegis:Planet Crash, aegis:Planet Stone, aegis:Planet Disaster, aegis:Inner Core Release, seraphina:Lumen Crash, volt:Space Fleet Call, volt:Danger Close, volt:Airstrike
- `projectile_barrage` (9): nova:Rapid Fire, nova:Rain Of Arrow, nova:Multiple Shot, nova:Big Shot, nova:Floating Arrow, nova:Multiple Arrow, nova:Charge Shot, nova:Brandishing Gun Fire, ignis:Fire Ball
- `flame_wave` (9): ignis:Flame Prison, ignis:Flame Breath, ignis:Flame Tsunami, ignis:Fire Cross, ignis:Flame Eruption, ignis:Flame Burst, ignis:Flame Wall, ignis:Magma Strike, ignis:Blast Flame
- `ice_shatter` (7): freya:Ice Fatal Wheel, freya:Ice Field, freya:Ice Block Crash, freya:Ice Ring, freya:Ice Block Fissure, freya:Wind Turbulence, freya:Wind Blast
- `dark_chain` (8): kage:Dark Chain Swamp, kage:Fearness Of Abyss, kage:Death Wave, kage:Blood Flood, kage:Madness Blood Boom, kage:Dark Draw, kage:Devil Eye, kage:Expose Of Darkness
- `lightning_emp` (4): aegis:Lion Roar, freya:Lightning Tornado, volt:Electric Field, volt:EMP Attack
- `time_warp` (5): vex:Time Field, vex:Space Warp Portal, vex:Power Of Gravity, vex:Massive Card Release, vex:Phantom Show

**System FX (`SYSTEM_PACK_FX_MAP`, 42 keys → archetype):** flash_step, recall, teleport_pad, event_spawn, item_blink, item_stasis, item_refresher, item_infinity_snap, item_tp_scroll → time_warp; guard, perfect_parry, duel_start, item_avatar, item_dragon_bastion → guardian_shield; limit_burst, electrocuted, item_quantum_surge, item_dust, item_ward → lightning_emp; level_up, rune_pickup, item_heal_potion, item_chakra_elixir, item_reawakening, item_aegis_reincarnate → recovery_field; siege_hit, guard_break, wall_slam, boss_calamity_shockwave, boss_calamity_meteor, boss_spawn, item_quake → meteor_crash; wildfire → flame_wave; boss_cero → orbital_beam; boss_helix, item_phase → cyclone_vortex; creep_slash, item_voidwalk → blade_slash; item_shadow_blink, item_satanic, item_vanish → dark_chain; item_elixir → fist_flurry. Also: ranged bolts, minion lasers, basic hit sparks, minion death bursts, level-up, damage popups.

---

## 12. Audio (`soundEngine.js`, `cinematicMusic.js`, `voiceAnnouncer.js`)

All Web Audio; buses master/SFX/music/announcer/ambience with reverb sends; voices max 38 normal / 56 high-priority; per-cue cooldowns (hit 45 ms, skill 60 ms, explosion 85 ms, shop_forge 120 ms…). Defaults: master 80, SFX 85, music 55, announcer 90, ping 80.

**SFX:** hybrid of **21 MP3 samples** + procedural synthesis (noise bursts, FM, sub drops, distortion). Samples: assassin_skill, attack_1, energy_beam, explosion_1, ice_beam, ice_cracking, ice_freezing, knife_blade_hit, large_explosion, laser_gun, machine_gun, magi_sound, metal_hit, punch_2, punch_sound, robot_sound, shattering_ice, slash_hit, sword_clash, sword_hit, thud_impact.
- Per-class basic-attack profiles (`HERO_WEAPON_PROFILES`): kachi martial_punch, ryuji katana_slice (slash_hit / sword_hit on crit), nova sniper_crack (laser_gun / machine_gun), volt plasma_pulse (laser_gun), kage twin_dagger (knife_blade_hit), aegis warhammer_slam (metal_hit / thud_impact), ignis flame_cleave (explosion_1), freya frost_halberd (ice_beam / shattering_ice), seraphina & vex holy/arcane bolt (magi_sound), fallback attack_1.
- Skills: `playSkillFx(skillDef)` layers archetype profile (13 `SKILL_AUDIO_PROFILES`) + element layer (fire, ice, lightning, wind, shadow, holy, kinetic, arcane) + mapped samples; ultimates use large_explosion + energy_beam.
- Cue ids: hit, hero_hit, skill, skill_cast, skill_blast, ultimate, awakening, limit_break, explosion, meteor_explosion, wind, wind_gust, cyclone, guard (metal_hit), parry (sword_clash), wall_slam (thud_impact + metal_hit), flash_step, blink, recall, level_up, kill, first_blood, streak, buyback, rune, ping, electrocuted, wildfire, item_use (+ item-specific: heal_potion, chakra_elixir, place_observer_ward, place_sentry_ward, dust_reveal, town_portal, satanic_surge, stasis, avatar, dragon_bastion, phase, vanish, shadow_blink, voidwalk_strike, quake, refresher, infinity_snap, quantum_surge, battle_elixir, respec_tree, convert_lumber), shop_coin, shop_buy, shop_sell, shop_forge, duel_horn, warhorn, boss_roar, match_start, victory, defeat, ui_click, ui_hover, ui_confirm. Ambience bed: menu vs arena, day vs night.

**Music (fully procedural orchestral synthesis, no audio files):** themes `menu` "Citadel of the Frozen Crown" 74 BPM D minor; `showcase` "Hall of Champions" 84 BPM D Dorian; `arena_day` "March of the Coliseum" 108 BPM D minor (spiccato cello ostinato, war drums, horns, harp); `arena_night` "Eclipse of the Frozen Wastes" 98 BPM C# minor (choir pads, celesta tritones); `arena_intense` "Clash of Legends" 128 BPM D minor/Phrygian (taiko, brass, choir) — chosen when duel, boss bar, awakening or limit break active. Battle intensity 0–1 from nearby enemy heroes within 18 m (+0.18 each, max 0.45) and HP < 40 %. Stingers: match_start, boss, duel, victory, defeat, first_blood. Music ducks under announcer.

**Announcer:** plays MP3 clip per callout (17 files; `beyond_godlike.mp3` reused for holy_shit and transcendent) through a reverb bus with sub-impact on mega callouts; fallback = browser speechSynthesis deep voice + synthesized brass/gong/drum "impact bed". Queue max 4.

---

## 13. Animation (`vrmAnimator.js`, `classAnimations.js`, `vrmIK.js`, `mixamoRetarget.js`)

- **8 procedural clips per class** (`CLASS_CLIP_ORDER`), generated in code with analytical 2-bone IK (feet pinned, weapon two-hand foregrip lock) on the VRM humanoid: **Idle** "Combat Stance" 2.2 s loop, **Walk** "Athletic Walk" 0.92 s loop, **Run** "Striker Sprint" 0.60 s loop, **PunchCombo** "Mach Jab-Cross" 0.80 s, **KickHigh** "Rising High Kick" 0.82 s, **SpinKick** "Cyclone Heel Kick" 0.90 s, **Uppercut** "Dragon Uppercut" 0.86 s, **PowerSmash** "Crimson Meteor" 1.08 s. Each of the 10 classes has its own weapon-specific choreography for these 8 actions (10 × 8 = 80), e.g. katana slashes, rifle aims, halberd thrusts.
- **Selection:** locomotion = Idle if not moving; Walk if path < 3.8 m or speed ratio < 0.65; else Run. Basic attack: melee alternates PunchCombo/KickHigh, ranged uses PunchCombo; time-scaled by attack speed. Skills play their `anim` field (see skill tables). Hit reactions/expressions via VRM blendshapes; spring-bone ponytail simulated.
- **Mixamo (optional):** 4 bundled FBX clips retargeted at runtime (mixamorig → VRM bone map): Walk, Run, PunchCombo (punch), Idle (block). Off by default; toggled in Showcase; user can also import any Mixamo FBX into a clip slot.
- AI bots use the same animator on a 22-bone procedural rig. Minion robots use GLB clips Idle/Run/PunchCombo/Hit; GPU monsters and creeps/bosses are procedurally animated (gait, tail, lunge).
- `hero_kachi.glb` (unreferenced) contains baked clips Idle, Run, PunchCombo, KickHigh, SpinKick, Uppercut, PowerSmash.

**UE mapping suggestion:** one skeletal mesh (Kachi, UE mannequin bone names per existing pipeline memory) + one AnimBP with locomotion blendspace (Idle/Walk/Run) + 5 attack montages per class (PunchCombo, KickHigh, SpinKick, Uppercut, PowerSmash) with weapon sockets; montage selected by skill data `anim`.

---

## 14. Asset inventory (`public/assets`, 232 files, 54.05 MB)


**public/assets/animations/mixamo/** — 4 files, 5.87 MB. Optional Mixamo retarget clips (Walk/Run/PunchCombo; block used as Idle) — mixamoRetarget.js BUNDLED_MIXAMO_CLIPS, toggled in Showcase.

mixamo_block.fbx (2.03 MB); mixamo_punch.fbx (1.76 MB); mixamo_run.fbx (1.72 MB); mixamo_walk.fbx (371.6 KB)

**public/assets/audio/announcer/** — 17 files, 238.2 KB. Kill/streak announcer voice clips — voiceAnnouncer.js ANNOUNCER_CALLOUTS (beyond_godlike also reused for holy_shit & transcendent).

beyond_godlike.mp3 (9.2 KB); blood_lust.mp3 (37.4 KB); dominating.mp3 (7.2 KB); double_kill.mp3 (8.3 KB); first_blood.mp3 (6.9 KB); godlike.mp3 (7.3 KB); killing_spree.mp3 (9.6 KB); mega_kill.mp3 (10.5 KB); monster_kill.mp3 (13.5 KB); ownage.mp3 (10.5 KB); quadra_kill.mp3 (36.5 KB); rampage.mp3 (8.1 KB); shutdown.mp3 (35.8 KB); triple_kill.mp3 (7.9 KB); ultra_kill.mp3 (10.5 KB); unstoppable.mp3 (8.3 KB); wicked_sick.mp3 (10.5 KB)

**public/assets/audio/sfx/** — 21 files, 1.36 MB. Combat SFX samples layered with procedural synth — soundEngine.js SFX_SAMPLE_URLS.

assassin_skill.mp3 (94.5 KB); attack_1.mp3 (14.7 KB); energy_beam.mp3 (94.5 KB); explosion_1.mp3 (171.8 KB); ice_beam.mp3 (20.9 KB); ice_cracking.mp3 (121.4 KB); ice_freezing.mp3 (53.4 KB); knife_blade_hit.mp3 (39.0 KB); large_explosion.mp3 (90.8 KB); laser_gun.mp3 (41.7 KB); machine_gun.mp3 (126.5 KB); magi_sound.mp3 (20.4 KB); metal_hit.mp3 (45.7 KB); punch_2.mp3 (30.2 KB); punch_sound.mp3 (44.3 KB); robot_sound.mp3 (94.5 KB); shattering_ice.mp3 (122.3 KB); slash_hit.mp3 (21.6 KB); sword_clash.mp3 (34.3 KB); sword_hit.mp3 (45.9 KB); thud_impact.mp3 (66.8 KB)

**public/assets/models/** — 7 files, 17.05 MB. 

- corner_modern_neon.glb (39.0 KB) — Perimeter corner neon module (arena.js).
- gpu_monster.glb (684.3 KB) — GPU Monster elite minion, static Tripo mesh auto-skinned at runtime to an 11-bone quadruped rig, scale 2.45 (minions.js).
- hero_kachi.glb (1.44 MB) — NOT referenced by any src file (legacy rigged Kachi GLB with Idle/Run/PunchCombo/KickHigh/SpinKick/Uppercut/PowerSmash clips).
- Kachi_Final.vrm (13.99 MB) — Player + all 10 class forms (VRM 0.0, 54 humanoid bones, 14 spring chains, 16 mats). kachi.js/heroesCatalog modelPath.
- minion_robot.glb (788.9 KB) — AI Robot minion, rigged, clips Idle/Run/PunchCombo/Hit (minions.js).
- prop_tech_pylon.glb (63.3 KB) — Energy pylon prop (arena.js).
- wall_modern_tech.glb (84.5 KB) — Perimeter bulkhead wall module (arena.js).

**public/assets/portraits/** — 9 files, 10.17 MB. Kachi expression portraits (HUD/menus/class portraits) — brand.js, heroModels.js KACHI_PORTRAIT_FILES, heroesCatalog portrait.

kachi-angry.png (1.25 MB); kachi-happy.png (1.07 MB); kachi-laughing.png (1.08 MB); kachi-normal.png (1.32 MB); kachi-playful-wink.png (1.09 MB); kachi-smiling.png (1.07 MB); kachi-smug-grin.png (1.12 MB); kachi-stink-eye.png (1.07 MB); kachi-surprise.png (1.09 MB)

**public/assets/textures/** — 9 files, 4.26 MB. Arena PBR deck/plaza/base albedo+normal, PC Worth logo/mark/medallion (arena.js, brand.js, favicon).

pcw_logo.png (105.4 KB); pcw_mark.png (22.4 KB); tex_pcw_medallion.png (57.7 KB); tex_tech_base_albedo.png (635.4 KB); tex_tech_base_normal.png (717.0 KB); tex_tech_floor_albedo.png (693.5 KB); tex_tech_floor_normal.png (710.8 KB); tex_tech_plaza_albedo.png (521.7 KB); tex_tech_plaza_normal.png (895.5 KB)

**public/assets/vfx/** — 75 files, 6.67 MB. Static VFX PNGs (VFX_TEXTURES in heroesCatalog.js) used by vfx.js archetypes as sprite/plane textures.

card_mask.png (25.5 KB); Chain.png (11.9 KB); Crack.png (208.9 KB); Crack_02.png (201.5 KB); Crack_03.png (273.5 KB); Crack_04.png (21.1 KB); Explosion_1.png (105.3 KB); Explosion_10.png (204.4 KB); Explosion_2.png (100.5 KB); Explosion_3.png (175.8 KB); Explosion_4.png (215.6 KB); Explosion_5.png (137.3 KB); Explosion_6.png (221.1 KB); Explosion_7.png (221.2 KB); Explosion_8.png (226.9 KB); Explosion_9.png (185.1 KB); Fire.png (126.5 KB); Fire_2.png (169.6 KB); Fire_Single.png (94.6 KB); Fire_Single_2.png (99.4 KB); HolyTexture.png (9.7 KB); Mark_1.png (16.6 KB); Mark_2.png (20.8 KB); Mark_3.png (13.7 KB); Mark_4.png (6.9 KB); Mark_5.png (75.0 KB); Mark_6.png (7.4 KB); Mark_7.png (5.6 KB); mask_1.png (1.9 KB); mask_10.png (23.7 KB); mask_11.png (13.9 KB); mask_12.png (7.5 KB); mask_2.png (1.9 KB); mask_3.png (0.4 KB); mask_4.png (1.9 KB); mask_5.png (1.9 KB); mask_6.png (29.1 KB); mask_7.png (71.8 KB); mask_8.png (53.0 KB); mask_9.png (69.9 KB); Particle_01.png (8.6 KB); PerlinNoise_10.png (154.8 KB); PerlinNoise_11.png (122.8 KB); PerlinNoise_5.png (116.0 KB); PerlinNoise_6.png (137.1 KB); PerlinNoise_7.png (134.5 KB); PerlinNoise_8.png (85.6 KB); PerlinNoise_9.png (117.3 KB); Ring_1.png (109.4 KB); Ring_2.png (265.4 KB); Ring_3.png (112.9 KB); Ring_Simple_1.png (35.2 KB); Ring_Simple_2.png (24.5 KB); ShockWave_1.png (176.0 KB); ShockWave_2.png (219.3 KB); ShockWave_3.png (226.9 KB); ShockWave_4.png (219.3 KB); ShockWave_5.png (221.1 KB); ShockWave_6.png (150.8 KB); Slash_1.png (70.9 KB); Slash_2.png (63.4 KB); Slash_3.png (75.7 KB); Slash_4.png (34.5 KB); Slash_5.png (46.4 KB); Slash_6.png (66.2 KB); Smoke_1.png (64.8 KB); Smoke_2.png (55.7 KB); Smoke_3.png (72.3 KB); Smoke_4.png (72.0 KB); spark.png (0.5 KB); spark_2.png (73.3 KB); spark_3.png (1.2 KB); spark_4.png (1.3 KB); Sphere.png (13.6 KB); Spiderweb.png (23.8 KB)

**public/assets/vfx/models/** — 23 files, 679.2 KB. Unity-pack VFX meshes (FBX) — packPrefabData.js PACK_MODELS, spawned by vfx.js archetypes.

Arrow_1.fbx (62.2 KB); Beam.fbx (34.4 KB); BlackHole.fbx (16.4 KB); Bullet.fbx (20.6 KB); Chopper_01.fbx (121.0 KB); Circle.fbx (23.0 KB); Circle_2.fbx (19.8 KB); Crystal.fbx (11.6 KB); Cylinder_01.fbx (12.5 KB); Donut_Mesh.fbx (18.5 KB); Halfsphare.fbx (23.7 KB); Halfsphere_2.fbx (28.2 KB); Line_01.fbx (17.9 KB); Line_02.fbx (18.1 KB); Line_03.fbx (18.1 KB); LongSlide.fbx (11.6 KB); MushroomCloud_01.fbx (70.5 KB); Ring.fbx (12.6 KB); Ring_2.fbx (12.7 KB); Sword_1.fbx (31.1 KB); Tornado.fbx (23.5 KB); UAV_01.fbx (33.6 KB); Wave.fbx (37.6 KB)

**public/assets/vfx/piloto/** — 29 files, 3.45 MB. Piloto Studio ARPG Lightning textures/flipbooks — packPrefabData.js PILOTO_ARPG_TEXTURES / PACK_SHEETS (lightning_emp overlay).

arpg_3phase_1.png (20.5 KB); arpg_3phase_2.png (55.1 KB); arpg_3phase_3.png (101.6 KB); arpg_aoe_telegraph.png (242.6 KB); arpg_caustic_noise.png (292.0 KB); arpg_decal_big_circle.png (64.4 KB); arpg_decal_central.png (18.4 KB); arpg_decal_cracks.png (87.2 KB); arpg_decal_frontal_slam.png (110.5 KB); arpg_decal_slam_inner.png (65.8 KB); arpg_decal_slam_outer.png (111.3 KB); arpg_fire_nova.png (100.4 KB); arpg_flare_cross.png (37.3 KB); arpg_hex_ring.png (81.6 KB); arpg_impact_rays.png (53.7 KB); arpg_jagged_halo.png (48.9 KB); arpg_lightning_arcs_fb.png (429.7 KB); arpg_lightning_bolt_v1.png (110.8 KB); arpg_lightning_bolt_v2.png (73.3 KB); arpg_lightning_nova_fb.png (388.7 KB); arpg_lightning_trails_fb.png (265.6 KB); arpg_lightning_trail_h.png (29.4 KB); arpg_lightning_twin_v.png (56.6 KB); arpg_light_flash.png (32.0 KB); arpg_ribbon_wind.png (55.4 KB); arpg_rune_aura.png (231.1 KB); arpg_rune_nova.png (185.9 KB); arpg_slash_wave.png (90.0 KB); arpg_sparks_atlas.png (88.2 KB)

**public/assets/vfx/piloto/models/** — 7 files, 243.0 KB. Piloto Studio ARPG VFX meshes — packPrefabData.js PACK_MODELS (Piloto*).

ConeTapered.fbx (14.9 KB); SimpleSphere_VFX_UV.fbx (27.8 KB); Slash_Complete_Circle_64_.fbx (15.9 KB); SM_KingSwordMagic_ColorA.fbx (104.8 KB); Stomp_Volumetric.fbx (38.8 KB); TwistyRing_Inner.fbx (21.8 KB); UV_Distorted_PolarCord_InOut.fbx (18.9 KB)

**public/assets/vfx/sheets/** — 31 files, 4.09 MB. 4x4 (16-frame) 512px flipbook sheets — packPrefabData.js PACK_SHEETS.

Explosion_1.png (98.1 KB); Explosion_10.png (148.7 KB); Explosion_2.png (116.7 KB); Explosion_3.png (168.1 KB); Explosion_4.png (193.9 KB); Explosion_5.png (168.7 KB); Explosion_6.png (242.7 KB); Explosion_7.png (212.1 KB); Explosion_8.png (152.0 KB); Explosion_9.png (163.7 KB); Fire.png (143.6 KB); Fire_2.png (178.6 KB); Ring_1.png (151.1 KB); Ring_2.png (171.4 KB); Ring_3.png (101.8 KB); ShockWave_1.png (159.8 KB); ShockWave_2.png (180.9 KB); ShockWave_3.png (244.4 KB); ShockWave_4.png (180.4 KB); ShockWave_5.png (140.5 KB); ShockWave_6.png (140.0 KB); Slash_1.png (71.1 KB); Slash_2.png (37.7 KB); Slash_3.png (49.2 KB); Slash_4.png (23.6 KB); Slash_5.png (39.9 KB); Slash_6.png (75.5 KB); Smoke_1.png (120.8 KB); Smoke_2.png (89.7 KB); Smoke_3.png (109.5 KB); Smoke_4.png (110.9 KB)

Unreferenced/legacy: `hero_kachi.glb`; many PNGs in `vfx/` duplicate the `vfx/sheets/` flipbooks as static textures.

### ⚠ Third-party / possibly-ripped content — review before shipping

| Asset(s) | Evidence in code / file | Risk |
|---|---|---|
| `audio/announcer/*.mp3` (17 files: first_blood, double_kill, triple_kill, quadra_kill, ultra_kill, rampage, killing_spree, dominating, mega_kill, unstoppable, wicked_sick, monster_kill, godlike, beyond_godlike, blood_lust, ownage, shutdown) | `voiceAnnouncer.js` header: "Authentic DotA 1 / Warcraft III: The Frozen Throne Voice Announcer … Authentic DotA Kill Announcement MP3 Clips"; `matchDirector.js`: "Authentic DotA 1 Kill Streak progression" | Very likely ripped DotA/Warcraft III announcer voice (Valve/Blizzard/third-party voice actor). **Do not ship; re-record.** |
| `vfx/*.png` (75 textures), `vfx/sheets/*.png` (31 sheets), `vfx/models/*.fbx` (23 meshes) and all 100 skill names/prefab ids (`Effect_02_FastestFist` … `Effect_55_StarPlanet`) | `heroesCatalog.js`: "100 Special Skills Effects Pack v21.7.unitypackage … 75 HD VFX PNG textures extracted"; `packPrefabData.js`: "Extracted directly from `100 Special Skills Effects Pack v21.7.unitypackage` … 117 parsed real Unity `.prefab` + `.mat` recipes"; UI strings "UNITY PACK SKILLS" | Unity Asset Store pack contents extracted from a .unitypackage. Verify the purchase/licence (and whether the EULA permits use outside Unity); skill names copy the pack's effect names. |
| `vfx/piloto/*.png` (26) and `vfx/piloto/models/*.fbx` (7, incl. `SM_KingSwordMagic_ColorA.fbx`) | `packPrefabData.js`: "Piloto Studio Realistic ARPG Lightning Starter Pack 3D VFX Meshes / Animated Flipbooks" | Commercial third-party VFX pack (Piloto Studio). Verify licence. |
| `animations/mixamo/*.fbx` | `mixamoRetarget.js` "Bundled real Mixamo .fbx clips" (FBX SDK 2020.2) | Adobe Mixamo — generally free for use in projects, but raw-file redistribution is restricted; re-download for UE. |
| `models/Kachi_Final.vrm` | VRM meta: author **"Kumaneko"**, title "Normal Kachi", `commercialUssageName: "Disallow"`, `licenseName: "Other"` with VRoid Hub URL stating corporate commercial use allow / personal commercial use nonprofit / redistribution allow | Contradictory licence flags; confirm Kumaneko is the commissioned artist and get written commercial rights. |
| `audio/sfx/*.mp3` (21) | `soundEngine.js`: "Authentic Kachi Wars MP3 sound effects library (21 studio samples copied from `Kachi Wars/sound effects/`)" | Provenance unknown (generic names like machine_gun, laser_gun). Verify source/licence. |
| IP-derived names (not files) | Bosses "Menos Grande (Gillian Lord)", "Cero Laser", "Hollow" (Bleach); "Nine-Tails", "Tailed Beast", "Anbu" (Naruto); "Mogul Khan (Axe Warlord)" + "Counter Helix" (Dota 2 hero Axe); "Six Eyes" (Jujutsu Kaisen); "Infinity Gauntlet" (Marvel); "Asura's Wrath" (Capcom); Dota item names (Divine Rapier, Aegis of the Immortal, Town Portal Scroll, Observer/Sentry Ward, Dust of Appearance, Tomes, Buyback, BKB); mode name "Fight of Characters (FoC)" (existing WC3 custom map); procedural music explicitly styled on "Warcraft III / DotA 1" | Rename for the UE build. |
| PC Worth brand (logos, palette, "DRJ Technologies Corporation") | `brand.js` "Extracted directly from PC-Worth-Brand-Guidelines-16x9.pptx" | Client brand — fine if this is the client's project; keep usage per brand guide. |

Model generators: `gpu_monster.glb` = Tripo (AI-generated); others exported from Blender 5.2; Kachi VRM via UniVRM 0.131.3.

---

## 15. Recommended vertical-slice scope (~20 % of features, ranked)

1. **Arena greybox + camera/controls:** 110 × 80 m deck, centre dais, two bases with fountain (15 %/s regen) and core, perimeter walls; Dota-style top-down camera (FOV 45, zoom 12–36, edge pan, Y lock, F1), RMB move/attack with ripples, Enhanced Input for Q/W/E/D/R/F, Space, G, B, 1–6.
2. **Kachi player (1 class: Kachi Blaze)** with the shared stat system (computeHeroStats formulas, level 1–30 XP curve, skill ranks/unlock levels), locomotion blendspace + PunchCombo/KickHigh/Uppercut/SpinKick/PowerSmash montages, basic attack, 6 skills (Fastest Fist dash corridor, Wind Cyclone pull, One-Hand Smash stun, Power Enhancement buff/shield, Meteor Strike delayed sky strike, Supercyan Aura awakening), Flash Step, Parry, Recall, Limit Break gauge. Implement as GAS abilities driven by a DataTable mirroring `PACK_SKILLS`.
3. **Damage pipeline (§7)** core: armour formula, MR 25 %/80 % cap, pure, crit PRD, CDR cap, stun/knockback/pull, shields, wall slam vs 4 pillars. Floating damage numbers with the colour table.
4. **Minion waves:** robot minions only (340 HP, 24 ATK, 18 s waves, 4–7 per team, straight-line march, aggro 10.5 m) + rewards 220 g / 120 XP.
5. **AI heroes:** 2v2 then 4v4 using 2–3 additional classes (e.g. Ryuji melee, Nova ranged, Seraphina support), normal-difficulty profile and the balanced utility brain (retreat → engage hero → farm camp → patrol), F→R→D→Q→W→E skill priority.
6. **Kill Race match director:** team score, kill limit 50 (configurable), hero kill gold/XP (600+120L / 320+85L), first blood, streak tiers + announcer *banners* (use placeholder/new VO, not the DotA clips), respawn formula, victory/defeat + simple post-match MVP screen.
7. **HUD core:** bottom console (portrait, HP/MP/XP, 6 skills + CD, Limit gauge, universal chips), top scoreboard (kills, clock), minimap, kill feed, overhead health bars, toast.
8. **Neutral camps T1 + one world boss** (Mogul Khan circle telegraph is simplest) for the farm/objective loop; 2 power runes (Haste, Double Damage) on a 120 s timer.
9. **Basic shop:** passive 45 g/s, ~10 items (basic tier + 2 fusions with auto-forge), 6 inventory slots, buy in base range.
10. **VFX/audio first pass:** Niagara versions of 4 archetypes needed by Kachi (fist_flurry, cyclone_vortex, meteor_crash, lightning_emp) using **new or properly licensed** textures; procedural/placeholder SFX; one MetaSound or licensed battle music loop with day/night variant later.

Deferred until after the slice: remaining 9 classes and reserve-skill swapping, 36-node skill tree + crests, mythic/artifact/tome items and lumber, duels and fire ring, centre events, Calamity Beast phases, day/night lighting cycle, Siege/Turbo/Deathmatch/Boss Rush modes, wards/vision, arena themes, settings/rebinding, match history, showcase/overview modes, Mixamo import.
