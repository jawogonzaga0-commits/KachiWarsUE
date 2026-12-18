# Hero signature effects (one per hero)

Goal: every hero has one effect nobody else uses, so a player can tell heroes apart by their VFX alone.
Read BRIEF.md (workflow, rules, budget, lessons) and TECHNIQUES.md first. Same harness: `ref/<key>/effect.py`,
`build_ref.py <key>`, `shot.ps1 -Key <key>`. There are no reference clips: design an original, readable effect from the
description, the hero's theme colour and the skill's gameplay, using the techniques the earlier effects proved.

Rules on top of BRIEF.md:
- Colour comes from User.Color (the game passes the hero's theme colour, listed below). Build the shot map in that colour,
  and also confirm it still reads in one other hue.
- The anchor contract below is how the game spawns it (`KWAbilities.cpp` SpawnLayers): origin, rotation (X = the hero's facing
  or the cast direction), User.Radius (skill radius in cm), User.Target (world point, DashStart only), User.Scale.
  Test with TARGET / Radius values like the listed ones.
- It must not look like any existing NS_* system (open `Content/KachiWars/VFX` names and the ref/ keys): no plain ground rings,
  no generic swirl or tornado, no sphere flash. Give it one shape a player will remember.
- Length 0.8-2.0 s unless stated. One-shot, local space where it follows the caster.
- System name = the NS_ name given. Key = the folder name under ref/.

| key | System | Hero (colour) | Skill it replaces the main layer of | Anchor | Design |
|---|---|---|---|---|---|
| sig_reaper | NS_ReaperVerdict | reaper (DC2626) | F Reaper's Verdict, execute | Impact, Radius 300 | A giant spectral scythe blade drops from above and cuts down through the target in one vertical crescent; red-black soul wisps get pulled up out of the ground into the blade; a dark crimson cut-line scar is left on the ground and fades. |
| sig_vanguard | NS_ReactorMeltdown | vanguard (38BDF8) | F Core Meltdown | Caster, Radius 720 | Mech reactor overload: armour-plate hexagon segments flash and vent steam jets outward, a white-blue core pulses twice (anticipation), then a flat heat-distortion shockwave disc and molten orange sparks against cold blue plates. |
| sig_havoc | NS_CarpetBombing | havoc (A3C93A) | R Carpet Bombing | Impact, Radius 575 | A line of 6-7 shells streaks down in sequence across the area along the facing (X), each a short sharp dirt-and-fire blast with a dark smoke column; the explosions walk forward like a drumroll. Military olive smoke, orange fire. |
| sig_azure | NS_AzureSanctum | azure (3B82F6) | F Azure Sanctum | Caster, Radius 720 | Holy sanctuary: a ring of tall translucent blue light-swords plunge into the ground around the edge one after another, then a faint dome of hexagonal light panels raises and holds, gold glints at the sword hilts. |
| sig_shogun | NS_IaidoFlash | shogun (EF4444) | Q Iaido Draw (dash) | DashStart, Target = dash end | Quick-draw: an ultra-thin white-hot horizontal line appears along the whole dash path in a single frame, holds 0.1 s, then the world "splits" along it: a red slash wake opens, cherry-blossom-like petals scatter, a sheathing click-flash at the end point. |
| sig_sylvan | NS_ThornSnare | sylvan (22C55E) | W Thorn Snare (root) | Impact, Radius 185 | Thorny vines burst from the ground in a ring and coil inward over the target, then tighten (dark green body, bright green tips, small leaves shed); vines retract into the ground at the end. |
| sig_glacia | NS_AbsoluteZero | glacia (7DD3FC) | F Absolute Zero | Impact, Radius 300 | Time stops: a frost ring races outward and frost-flowers (branching crystal patterns) grow on the ground, tall ice crystals snap up in a ring, then everything shatters into glittering shards in one beat. |
| sig_nightshade | NS_ShadowStep | nightshade (8B5CF6) | E Night Step (dash) | DashStart, Target = dash end | Smoke-shadow teleport: the hero dissolves into ink smoke at the start, 3 fading dark afterimage silhouettes (flat dark card shapes in a line) along the path, ink re-forms at the end with violet eye-glints. Mostly dark; violet only as rims. |
| sig_tigra | NS_PredatorClaws | tigra (F97316) | R Predator Rush (dash) | DashStart, Target = dash end | Three huge parallel claw rakes tear along the dash path (diagonal, staggered 0.04 s), torn-earth gouges with orange-hot edges, fur-like orange streaks and dust. |
| sig_maverick | NS_HighNoon | maverick (FACC15) | F High Noon | Impact, Radius 300 | Gunslinger: a rotating crosshair reticle locks on (shrinks and snaps), a brief sepia-gold glint, then 6 rapid muzzle-flash star bursts and bullet holes punch into the ground in a revolver-cylinder pattern, smoke wisps. |
| sig_pulsar | NS_FusionCannon | pulsar (22D3EE) | R Fusion Cannon | Impact, Radius 575 | Orbital plasma cannon: 3 stacked charge rings hover high above the target and contract, then a thick plasma column slams down (white core, cyan sheath, purple edge), a molten splash crown and a glowing glass crater that cools. |
| sig_stella | NS_Starfall | stella (60A5FA) | R Starfall | Impact, Radius 615 | Dozens of small stars fall diagonally across the whole area over 1.2 s (long thin trails, 4-point star heads), each lands as a tiny sparkle; a constellation of glowing lines briefly connects the impact points. |
| sig_ember | NS_InfernoCrown | ember (FB923C) | F Inferno Crown | Impact, Radius 300 | A crown of 8 fire pillars rises around the target edge, leaning inward like the points of a crown, joined by a burning ring; then they collapse inward into one flash. Dark smoke caps the tips. |
| sig_jade | NS_SpiritTotem | jade (34D399) | R Spirit Totem | Impact, Radius 300 | A jade totem pole (simple carved mesh) rises out of the ground, paper talismans orbit it slowly, healing petals drift up, soft green pulse rings on the ground every 0.6 s. Duration 2 s. |
| sig_raven | NS_RavenKing | raven (A78BFA) | F Spirit of the Raven King | Caster, Radius 600 | Huge spectral raven wings unfold behind the hero (two big feathered wing cards, violet rim, dark body), beat once, and burst into hundreds of black feathers that scatter outward. |

## Slash sync (weapon swing match)
Slash effects must line up with the weapon swing of the skill's montage: appear at the frame the blade passes, in the
plane the blade travels, at the height the blade is. `FSkill::Swing(Delay, Pitch, Yaw, Roll, HeightCm)` (KWNewHeroes.h) sets
that for the last `.Fx(...)` layer; `UKWAbility_Skill::SpawnLayers` applies it (rotation local to the hero facing).
Clips per skill slot: the `AddKit(..., { {clip, fallback} x6 }, ...)` list in KWNewHeroKits.cpp -> montage `AM_Kachi_<clip>`.
