# Reference-study effects: brief and breakdown

Nine effects studied from ArtStation clips the owner picked, rebuilt as ORIGINAL Niagara systems. Copy the *technique*
(layers, timing, value structure, shape language), never the files: no downloaded textures, meshes or frames in the project.
All textures come from our own Python (numpy/Pillow), all meshes from our own OBJ writers.

## Workflow
1. `ref/<key>/gen.py` (system Python) writes `ref/<key>/textures/T_*.png` and `ref/<key>/meshes/SM_*.obj`
   (borrow helpers from ../gen_textures.py and ../gen_meshes.py; both guard their main).
2. `ref/<key>/effect.py` (editor Python): `from refkit import *`, then NAME, MOMENTS (9), SPACING, TARGET, `assets()`, and the
   `@system(NAME, cycle, ...)` recipe made of `E(...)` calls. Contract in build_ref.py's docstring, kit in refkit.py,
   recipe engine in ../kwfx_emit.py (read it all), examples in ../build_systems_common.py and ../systems_more.py.
3. Build (about 1-3 min), always through the project lock, forward slashes in the path:
   `& "$p\Tools\kw_run.ps1" py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/vfx/ref/build_ref.py" -ScriptArgs "<key>"`
   with `$p = "C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE"`. `--no-assets` skips textures/materials, `--map-only` only remakes the map.
   Filter the output on `kwref|kwvfx|Traceback|Exception|Error:|KW_RESULT`.
4. Look: `& "$p\Tools\Scripts\vfx\ref\shot.ps1" -Key <key> -Tag v1 -Spacing <SPACING> [-Pad 1..9]` (about 35 s) -> Saved\KWShots\ref_<key>_<tag>_p<pad>.png, then Read the PNG.
   Pad 0 = contact sheet of all nine MOMENTS, 1-9 = close view. Compare with the reference sheet and iterate.
The lock is shared: calls may queue for minutes. Use a 600000 ms timeout, and never delete Saved\kw.lock or kill processes you did not start.

## Rules
* Write only in `ref/<key>/` and assets under `/Game/KachiWars/VFX/{Materials,Textures,Meshes}/<key>/`, `/Game/KachiWars/VFX/<NAME>`,
  `Test/Ref/L_Ref_<key>`. Do not edit shared files (refkit, build_ref, kwfx*, build_assets, M_KW_FX_* masters); if one is broken, report it.
  No git commands that change state, no C++ changes.
* CPU sim only (GPU scripts do not compile in this commandlet). Budget per system: <= 25 emitters, <= 400 live particles, <= 3 lights (hq=True).
* Contract: User.Color, User.Scale, plus Target/Radius/Duration where useful. Origin at ground level. One-shots must end; `_Loop` = local=True.
  Never use a loop duration of exactly 1.0. Keep HLSL expressions within what existing recipes use.
* Colour must come from User.Color (secondary hues derived from it or from a material parameter), so heroes can recolour the effect.
* Must read from the game camera (about 25 m away, looking down 55 degrees) and not hide the fight: short bright peak, quick clear-out.

## What makes the references look good (apply to every effect)
1. VALUE STRUCTURE. White only in a small core for 2-5 frames; the body is saturated mid-tone; and there is a DARK layer (translucent
   smoke, dark silhouettes, shadow streaks) so the glow has contrast. Our old systems fail here: Intensity 4-6 x colour k 3-5 x HotCore
   clips everything to flat white (see Saved/KWShots/ref_selftest_v_p4.png). Make private instances with Intensity 1-2, HotCore 0-0.6 and use k 0.5-1.5.
2. TIMING. Anticipation (gather, converge, shrink) -> 1-3 frame peak -> fast ease-out expansion -> long thin secondary tail. Never linear.
3. EROSION. Shapes dissolve through noise threshold (Erode=1 with alpha), they do not just fade.
4. SHAPE. Tapered, directional, hand-drawn-looking streaks. No visible cylinder/plane edges: fade V at both ends (VFade) and break silhouettes with noise.
5. LAYERS at three scales: one big readable shape, medium breakup, small sparks/debris. Offset start times by 0.02-0.1 s.
6. SECONDARY. Ground contact (glow, cracks, frost, dust), light, embers that outlive the hit.

## Breakdown per key (times from each clip; sheets are named per effect)
**spear -> NS_SpearLance** (gold-orange; Target). Charge 0-0.5: orange energy strands orbit and contract to the spear tip, white bead grows, then a
one-frame anamorphic CROSS flare (horizontal arm about 3x vertical). Beat of near-darkness 0.15 s. Thrust: a needle-shaped white-hot LANCE (long tapered body,
orange fringe) shoots along the path in 0.1 s, 3-4 thin SPIRAL RINGS wrap around its axis and expand outward, pale grey wind ribbon/smoke ring beside it.
Then the body vanishes at once and leaves 5-7 separate red-orange tapered streaks still flying forward plus broken ring arcs, and embers for 0.5 s.
**slashes -> NS_VioletSlashes** (violet, blue secondary). 3-hit combo 0.35 s apart, each a thin ELLIPTICAL arc sweeping round the target on a different tilted plane
(bright leading head, long eroding tail), each with a star-burst of needle spikes at the contact point with blue undertone and fine violet sparks.
Finisher: large flat ground-level crescent about 4x size, huge spiky burst, parallel white speed-lines inside it, grey-beige smoke arcs that linger 0.4 s. Then a
delayed echo: 8-12 long straight violet needle cuts appear all round in random directions at once, and vanish as thin shards.
**blizzard -> NS_BlizzardBurst** (ice blue-white; Radius). Crystal shard forms in the air while a frost disc (streaky, cloudy, painted ice texture) spreads
on the ground 0-0.8; shard rises slightly, then drops as a vertical needle flash at 1.2; at 1.4 a cluster of 14-20 faceted CRYSTALS erupts from the ground in
0.1 s: tall centre, shorter and more tilted outward, translucent with bright edges and inner gradient, blue-violet tints. Hold 0.6, then shatter: crystals vanish, low
mist rolls outward, frost disc erodes over 1 s, tiny snow glints.
**lightning -> NS_ThunderSurge** (electric blue, violet/pink secondary). Arcs gather; ORB charge overhead 0.3-0.9 (white bead, dark blue sphere shell, concentric thin rings,
orbiting comet streaks) lighting the ground blue; at 1.0 it detonates: jagged flat shards and forked bolts burst up and out with white-blue core and pink-red slivers, vertical light
streaks rain down, and a detailed glowing glyph ring lights on the ground. Remains: dark smoke puff above, ring erodes over 0.5, small crawling sparks.
Bolts: jagged ribbon/mesh textures that change shape 2-3 times (flipbook or random UV per particle), not smooth lines.
**meteor -> NS_MeteorCataclysm** (orange-red, yellow core, black smoke; Radius). Fire telegraph ring at the target; meteor falls with a wide red-orange smoke-fire trail; impact: yellow
SPLASH CROWN of tapered flame tongues radiating low and outward (a bowl, not a ball), followed by a billowing dark-red lava-veined cloud front with a glowing thin rim, second pop, then black
smoke with glowing crack lines and drifting embers that cool yellow -> red -> dark over 1.5 s. Dark smoke is at least half of the area after 0.3 s.
**hammer -> NS_HammerQuake** (gold, near-black brown; Radius). Impact: narrow blinding gold PILLAR (0.15 s), radial ground FLOWER: overlapping petal/scorch shapes pointing outward with thin gold
rims and dark interiors, motion-blurred outer fringe, white-gold polygonal CRACK web in the centre, rock chunks hop up and fall. Cracks cool from the outside in over 0.8 s, brown dust rises, dark
scorch remains and fades.
**airbending -> NS_AirTornado** (teal-green white with warm cream accents; Radius, about 3 s). See airbending_tornado_layers.jpg for the artist's own layer list: small base
twist mesh (diagonal dark bands) + large base mesh (wide soft diagonal strokes panning up) + large soft halo + a DARK contrast layer in deep teal + target silhouette + ground light + sparks +
dark half-cylinder sweeps at the foot + flat rock slabs pushed up in a ring. The column is brushy diagonal strokes, nearly vertical, not a smooth funnel. Thin crescent wisps orbit it. Opening: paper-like squares and wisps orbit in.
Dissolve: strokes thin out to a couple of warm spiral lines.
**knockback -> NS_KnockbackStrike** (red-orange, yellow core, black; Target). Thin slash arc -> jagged hit burst -> 3 quick piercing line slashes crossing in an X (long tapered core, ragged flame edges) -> X star burst -> final heavy
hit: white four-point star with ring at the contact, long beam along the path -> ONE IMPACT FRAME (0.05 s: large black jagged splash silhouette with white rim, keep it local, no full-screen white) -> red comet streaks along the launch direction, dotted
round smoke puffs along the flight path, fan-shaped ground scorch pointing in the launch direction (bright rim, dark inside; see knockback_textures.jpg: streaks sweep back from the tip) that erodes over 1 s.
**aura -> NS_AuraShield_Loop** (loop, local, any colour; recolour must look right in orange, blue, green). Stacked energy OUTLINE shapes around a character: a thin crackling electric line loop (hexagon) that rises from
the ground to about body height while eroding, a new one born every 0.8 s; a static softer outline and inner filled glow on the ground with a small bright inner hexagon; faint noisy vertical curtain between the loops; a few soft wing-like wisps at the
base; tiny motes rising above. Line = white-ish core, saturated glow, noise-displaced in places, small bright knots travelling along it. The body must stay visible: centre nearly empty.
**swordcombo -> NS_CrimsonSlashCombo** (magenta rim, crimson body, purple ground light; Target optional). Source: a 4.7 s UE4 sword-combo demo, studied frame by frame.
Six crescent slashes 0.3-0.4 s apart around the hero, each on a different plane (diagonal, vertical, near-horizontal), then a jump and a big vertical finisher crescent.
How each slash is made (the classic slash-mesh technique): a partial TORUS/arc mesh (about 200-260 degrees, thick in the middle, thin at the tips, UV U along the arc,
V across it). Its material reveals the arc along U over 0.05-0.08 s (gradient mask panned by a per-particle value), so the slash is DRAWN, not popped, then the tail
erodes through noise over 0.25 s. Colour across V: thin hot pink-white leading rim, saturated magenta, then a DARK crimson/black-red inner body. That dark body is the
contrast layer; it must not be additive-only (use a translucent dark pass or an alpha-blended mesh under the additive rim).
Per hit at the ground: short purple-white flash disc, tiny spark spray, and a low purple dust puff. Finisher: about 1.6x size, vertical, blood-red body, plus a low
grey-purple dust wave rolling out along the ground, then everything erodes from the tips inward by 0.4 s. Expose User.Count (hits, default 6) only if it stays simple.

## Second batch (YouTube showcase clips, silent, studied frame by frame)
**archer -> NS_VerdantArrowShot** (lime-green, white core; Target). Each shot: green sparkle gather at the bow hand, then a thin bright bolt flies to the target in about 0.2 s
with a long tapering light streak and shed glitter; impact = small white-green star + spark spray + glitter cloud at chest height. Second shot charges a vertical energy
RING (thin bright rim, faint filled disc) in front of the bow; the arrow passes through it and the ring expands and fades; thin green crescent wisps whip around the archer. Lots of tiny
green glints that hang and drift for 0.5 s (that glitter is the identity of this effect).
**tribal -> NS_TribalArrowRain** (teal-cyan with warm gold accents; Radius). From the 24 s clip, rebuild its finisher (17.2-23.8): aiming flare on the bow, a faint teal glyph RING
marks the area on the ground, then a burst of vertical light beams shoots up/down through the ring (gold-white core, teal fringe, staggered), small arrow streaks rain in, and a final
radial blast of long light rays with dust; the ground is left with a teal CRACK pattern that fades. Also see its arrow trail (0.6-1.3): gold core streak with a teal ribbon.
**bolter -> NS_BolterBurst** (hot orange-yellow; Target; one burst = 6 rounds over 0.5 s). Per round: flat star-shaped muzzle flash (2 frames), a long thin bright tracer line,
grey-white streak lines fanning slightly; at the target each round makes several small HOLLOW orange RINGS (thin glowing circles that pop in and grow), a tiny star and sparks, so the impact
point shows a cluster of rings. Heavy, chunky, cartoon-ballistic; no smoke cloud, short life.
**ember -> NS_EmberMissile** (red-orange flame head, BLACK soot; Target, Duration). Launch: small red flash and spark ring at the muzzle; the missile is a vertical-ish flame teardrop (white-yellow core, red
body) that leaves a trail of dark soot flakes and red embers which fall and linger behind it. Impact: a red CROWN/ring of sparks and embers that bursts outward as a half-ring, with a small
red flash, then embers drift down over 0.5 s. The black soot trail is the contrast layer.
**pack (study only, no build)**: a 21-minute showcase of a paid Unity asset pack. Never recreate any of its effects one-to-one. Use it only to extract general techniques.

## Lessons from finished runs
- Material builds need `kw_run.ps1 ... -AllowRender`, else recompile fails with "this editor has no renderer".
- Check for `KW_RESULT: OK` before trusting shots: a lock-timeout build silently leaves the previous asset in place.
- The harness pawn sphere hides pad 5; put a throwaway moment there.
- Saturated red emissive above about 1.0 tonemaps to orange; keep crimson near Intensity 1.1-1.2.
- A dark body needs real value (0.3 at the rim fading to 0.05 inside), not near-black, or the slash reads as two thin lines.
- The CPU VectorVM has no smoothstep(): it compiles in the editor but fails the VM compile. Use saturate((x-a)/(b-a)).
- Pass `-LockWaitMinutes 240` to kw_run under contention; build several keys in one launch where possible.
- Burst emitters can be skipped when pad activation hitches: reshoot once before chasing a missing layer.
