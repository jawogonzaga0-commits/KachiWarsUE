# Kachi Wars — PC Worth MOBA Arena (Unreal Engine 5.8)

Cyberpunk sci-fi MOBA built in **Unreal Engine 5.8 (C++ & Blueprints)** featuring 10 Kachi classes, Classic 1-Lane Coliseum & 3-Lane Cyber Rift maps, PC hardware recipe crafting, dynamic high-ground Fog of War, upgrading plasma defense towers, scaling stackable jungle camps, evolving world bosses (North Boss Lisa & South Boss Jensen), AI difficulty tiers (`Easy`, `Normal`, `Hard`, `Extreme`), team-shared XP & gold, and LAN multiplayer support.

## Maps
- **`L_Arena`** — Classic Kill Race Coliseum (fast 1-lane arena with runes, camps, and dual world boss pits)
- **`L_Arena_3Lane`** — 3-Lane Cyber Rift (symmetrical Dota-inspired 3-lane cyberpunk arena with sunken diagonal plasma river, high-ground jungle plateaus, dynamic Fog of War, 22 upgrading defense towers, 2 hidden Secret Shop alcoves, 8 scaling stackable jungle camps, and fortified river Boss Containment Pits)

## Core Gameplay Architecture (`Source/KachiWars/Moba/` & `Content/KachiWars/Blueprints/3Lane/`)
- **Dynamic Fog of War** (`KWFogOfWar.*` / `BP_FogOfWarManager`): 128×128 terrain-height grid with allied unit/tower/`AKWVisionWard` sight, high-ground LOS blocking, containment pit blocking, live `UTexture2D` Deferred Decal overlay, and minimap fog.
- **Upgrading Defense Towers** (`KWDefenseTower.*` / `BP_DefenseTower`): Tiers 1–3 + Core Guardians with scaling stats, creep-first / hero-aggro-switch priority, true-sight radius, and holographic range rings.
- **Proximity Secret Shops** (`KWSecretShopVolume.*` / `BP_SecretShop`): Hidden jungle black-market alcoves unlocking the `Secret Tier` shop tab on entry.
- **Scaling Stackable Jungle Camps** (`KWNeutralCampSpawner.*` / `BP_NeutralCamp`): 60s empty-spawn-box camp stacking + 5-minute global stat/bounty escalation.
- **Evolving World Bosses** (`KWNeutralUnit.*`, `KWBossDropItem.*` / `BP_WorldBoss`): Independent North Boss Lisa & South Boss Jensen with escalating resurrection tiers, evolving abilities, and progressive pit drops (Aegis Backup Core revive token, Liquid Nitrogen Cheese, Overclock Refresher Core).
- **PC Worth Store & HUD** (`Source/KachiWars/UI/`): STR/AGI/INT parts-to-flagship-rig recipe progression, start-of-game 1-click Recommended PC Build guide, shopping while dead, direct `[+]` skill point leveling at every level (1–30), and `Tab` toggleable Game Status & 6-Slot Player Item Builds overlay with hover tooltips.

## Building

### Windows (Unreal Engine 5.8 + Visual Studio)
1. Right-click `KachiWarsUE.uproject` → **Generate Visual Studio project files**, or run:
   ```powershell
   .\Tools\kw_run.ps1 build
   ```
2. Open `KachiWarsUE.uproject` in Unreal Engine 5.8 (or launch via `Play_KachiWars.bat`).

### macOS `.dmg` (Unreal Engine 5.8 + Xcode on Mac)
```bash
chmod +x Tools/Build_macOS_DMG.sh
./Tools/Build_macOS_DMG.sh Shipping
```
Produces `Builds/KachiWars_macOS.dmg` with the bundled `Build/Mac/Application.icns` app icon.

### Play in a Web Browser (Unreal Engine 5.8 Pixel Streaming 2)
Requires **Node.js** + a GPU host running UE 5.8.
1. Double-click **`Start_PixelStreaming.bat`** (or run `.\Tools\PixelStreaming\start_pixel_streaming.ps1`).
   - On first run it automatically downloads and builds Epic's official `UE5.8` `PixelStreamingInfrastructure` Signaling Server & MOBA-tuned Web Frontend (`HoveringMouse`, right-click menu suppression, `Tab`/`Space` key capture, H.264 ultra-low-latency streaming).
2. Open **`http://localhost:8080`** (or **`http://<host-lan-ip>:8080`** from another device on the same network) to play Kachi Wars directly in the browser.
