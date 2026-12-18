# General techniques from the "pack" study reel (study only)

Source: the 21-minute showcase of a paid Unity pack (BRIEF.md, key `pack`). Nothing here describes a single effect
of that pack. These are the shape and build patterns that recur across dozens of its effects and that explain why they
read from a distance. Each one maps onto our toolchain: `E()` in ../kwfx_emit.py, the masters in ../build_assets.py
(`M_KW_FX_Add` Mode 0 sprite / 1 streak / 2 mesh, `M_KW_FX_Trans`, `M_KW_FX_Debris`, `M_KW_FX_DecalScorch`), the helpers
in ../build_systems_common.py (`col`, `colmix`, `RINGDIR`, `RANDDIR`, `EASE`, `flash`, `sparks`, `light`, ...) and the
private masters in ref/aura and ref/lightning.

**One warning before the list.** The reel is shot against a black void with a grid floor, so nearly every effect is pure
additive and clips to white. That works in an empty demo scene and fails in our lit arena at 25 m. Take the shapes and the
timing from it; keep the value structure in BRIEF.md (small white core, saturated body, a dark layer).

---

## 1. Point-cloud shapes: many tiny particles that outline a big form
The most common trick in the reel. Domes, spheres, columns, rings and ground discs are made of hundreds of 3-10 cm additive
dots or short streaks placed on a surface, not of a textured mesh. The form reads from the density, and it sparkles because each
dot flickers.
* Spawn on a surface with `pos`: sphere shell `@O + RANDDIR * R * @S`, dome `RANDDIR_UP`, ring `RINGDIR * R`,
  disc `RINGDIR * R * sqrt(@R)` (sqrt keeps the density even), column `RINGDIR * R + float3(0,0,H * @Q)`.
* Flicker: multiply alpha by `(0.6 + 0.4 * sin(@AGE * 40.0 + @M * 30.0))` (see lightning Sparks).
* Budget: 400 live particles per system. A shell needs about 120-180 dots with size (4, 9); spend the rest on one solid
  layer underneath (a soft `MI_KW_Glow` or Fresnel mesh) so the shape still reads when dots are sparse at Low quality.
* Draw the dots with an `M_KW_FX_Add` instance at Intensity 1-1.5, HotCore 0.3, k 1.0-1.3 in `colmix` with white 0.2.

## 2. Energy columns and beams: core + fringe + base splash + cap
Vertical pillars, sky beams and horizontal lasers all use the same four layers:
1. **Core**: a thin bright cylinder (`SM_KW_Tube`, axes `float3(0.15, 0.15, H)`) on a Mode-2 instance with `PanV` -2..-4
   and `VFade`=1 so both ends taper. White in the middle only: HotCore 0.5-0.8, Intensity 1.5.
2. **Fringe**: a wider tube or several camera-facing streaks (`align="vel"`, aspect 6-12, `MI_KW_Trail`) that travel
   along the beam axis with a `rate` spawn. This gives the "made of light strands" look and hides the cylinder silhouette.
3. **Base splash**: a ground ring (`ground_ring`) plus a short spray of velocity-aligned streaks pointing outward and up
   (`RANDDIR_UP`, high drag 3-5). Without the splash the beam looks pasted on.
4. **Cap or source**: a small flare or bead at the far end (`flare`, `MI_Bead` style).
Timing: core width grows from 0.3 to 1 in 0.05 s (`grow="(0.3 + 0.7 * saturate(@AGE * 20.0))"`), holds, then the width
collapses to 0 (do not fade alpha only). Stagger multiple pillars 0.05-0.12 s apart. For a sweeping laser use `@TGT` and
`Particles.MeshOrientation` from the direction, as spear/effect.py does.

## 3. Orbs and spheres: Fresnel shell + inner swirl + bead
Big energy spheres read as three nested layers: a sphere mesh with a strong Fresnel rim (`MI_KW_Fresnel`, `FresnelExp` 2-3,
centre almost empty), a rotating textured sprite or second shell inside (`RotSpeed`, `NoiseAmt` 0.05, `NoisePan`), and a
small hot bead in the centre. Add a thin ring in the equatorial plane or a ground glow to anchor it.
* `/Engine/BasicShapes/Sphere` with `r="mesh"`, or a sprite with a ring texture when the camera angle is fixed.
* Charge-up: grow 0.3 to 1 with an ease-out, wobble `(0.92 + 0.08 * sin(@AGE * 70.0))`, then squash just before the release
  (lightning/effect.py `big` and `SQ` expressions are the template).
* Keep the rim colour saturated and let only the bead go white.

## 4. Ground circles and rune seals
Nearly every area spell sits on a flat ring: concentric thin circles, a glyph band, or a solid glow disc, often 2-3 of them
counter-rotating.
* Flat plane mesh (`PLANE`) 2-5 cm above the ground, `DepthFade` 2-5, sizes driven by `@RAD` (`size="2.1 * @RAD / @S"`).
* Layers: soft glow disc (`MI_KW_GroundGlow`, k 0.5) under, glyph ring (`MI_KW_Rune` / `MI_KW_RuneRev`, opposite `RotSpeed`),
  then one thin bright outer circle (`MI_KW_Ring`) that pops in with an overshoot: `grow` 0.55 -> 1 in 0.1 s.
* Generate glyphs procedurally in `gen.py` (see `rune_circle()` in ../gen_textures.py): polar coordinates, random tick marks
  and arc segments, never letters copied from anything.
* A crisp outline that stays sharp at any size is best done as a distance field in a private master (aura/effect.py `HEX`):
  `exp(-d*d/(w*w))` for the line, `exp(-abs(d)/Glow)` for the halo, and noise displacement for crackle.
* Under the ring add a dark translucent disc (`MI_KW_DarkDisc` or `MI_AU_Dark`) so the ring has contrast on a bright floor.

## 5. Holographic panels and boxes
Glowing rectangles, rune panels and wireframe cubes that frame a target.
* Edges only: a private master that draws `max(abs(p.x), abs(p.y))` as a distance field (same pattern as `HEX`), so the box is
  a set of thin lines with a soft halo and an empty middle. A cube is 4-6 such planes with `orient` quaternions, or one OBJ box
  with UVs per face from `gen.py`.
* Life signs: scrolling scan line (`PanV`), flicker at a stepped rate (`floor(T * Fps)` like `CrackleFps`), a few sparks
  crawling along the edges, and short glitch drops in alpha.
* Build-in: edges draw on along their length (mask on UV.x driven by `@A`), then the inner fill fades to 0.1-0.2.
* Translate the look into our setting as a ward or sigil wall, not sci-fi UI.

## 6. Swarm lines: particles that travel together along a path
Snake-like streams, radial line bursts and spark fans are groups of velocity-aligned streaks that share a direction.
* Radial burst of lines: `count` 30-60, `align="vel"`, aspect 8-20, `vel=RANDDIR * speed`, `drag` 2-4 so they stop and hang
  for a moment, then shrink length with `grow="(1.0 - @A)"`. Use a narrow cone (`normalize(dir + RANDDIR * 0.3)`) for fans.
* Travelling swarm: spawn along a moving head `pos="lerp(@O, @TGT, saturate(@EA * speed)) + RANDDIR * 30 * @S"` with a `rate`,
  small `curl` (40-80, 0.02) and short lives, so the trail is the swarm itself.
* Converging gather (charge-up): `spawn=[("Particles.Velocity", "vec3", "(TARGET - Particles.Position) * 2.4")]` as in the
  lightning Gather emitter.
* Ribbons (`r="ribbon"`, `MI_KW_Trail`) work for one or two smooth lines; for crowds of lines streak sprites are cheaper.

## 7. Domes and shockwave caps
Hemispheres of light or sparks over an impact: `SM_KW_Dome` with a Mode-2 instance (`VFade`, `PanV`, `Erode` 0.5-0.75),
growing with `EASE` from 0.2 to 1 in 0.15-0.3 s while the alpha erodes. Add an inner point-cloud dome (technique 1) to give
it texture, and a ground ring of the same radius born 0.02 s later. A low flat ring wave
(`SM_KW_Band` or `ground_ring`) running outward sells the push.

## 8. Explosions with a mushroom or crown
Fire bursts that look volumetric stack: a white-yellow flash (2-3 frames), a flipbook fireball (`MI_KW_FireAdd`, Grid 4)
of 6-10 sprites, an outward ground ring, a rising column of smoke with ember glow (`MI_KW_FireSmoke`, `GlowAmt`), and fast
sparks. The mushroom is just the smoke spawn biased up (`RANDDIR_UP`, velocity z 2-3x the horizontal) with a ring of
sprites at the stem base. Darken: half the area must be dark smoke after 0.3 s (BRIEF value rule).

## 9. Lightning trees and arcs
Branching bolts from a point on the ground upward or from the sky down. Our approach: flipbook bolt textures from `gen.py`
(midpoint displacement + branches, 4x2 frames), velocity-aligned sprites with `FlipHz` 16-22 so each bolt changes shape 2-3
times in its life (lightning/fxmat.py `M_FX`). Add ground crawl arcs on planes and one strong light flicker
(`light`, `k` high, life 0.1-0.2, repeated 2-3 times).

## 10. Ground pools and decals
Lava pools, glowing ground plates and dust discs: a flat plane with an eroding noise texture (Mode 0, `Erode`=1, `NoiseMul`
0.6-0.8) plus a few hot cracks (`crack_glow`), then the dark `scorch()` decal (`r="decal"`, `M_KW_FX_DecalScorch`) that outlives
it. Bright edges and dark inside, eroding from the edges in.

---

## Cross-cutting rules that the reel does well
* **Layer by scale**: in almost every frame one big shape, a medium breakup layer and a dust of tiny dots. If one scale is
  missing the effect looks either flat (no dots) or noisy (no big shape).
* **Direction**: streaks always point along velocity (`align="vel"`). Round dots are kept for hanging glitter only.
* **Overshoot pop**: rings and shells reach 100-110 percent size in 0.05-0.1 s, then settle (`EASE` or
  `1.0 - pow(1.0 - saturate(@AGE * 8.0), 3.0)`).
* **Rotation on everything flat**: ground rings, orbs and portals turn slowly (`RotSpeed` 0.3-1.0), inner layers faster
  and in the opposite direction.
* **Persistent glints**: small sparks with drag 2-4 and gravity 200-500 that outlive the main body by 0.5 s.
* **Light**: one `light()` per beat (charge, hit), `hq=True`, never more than 3.

## What to avoid copying
* White-out bloom over the whole effect (pure additive at high intensity). Use Intensity 1-2, HotCore 0-0.8, k 0.5-1.5.
* Black-void staging: test every effect in our arena map from the 25 m game camera, not against black.
* GPU-only sims and particle counts in the thousands: we are CPU, 400 live particles, 25 emitters.
* Any asset, texture, mesh or exact layout of one pack effect. Textures and meshes come from our own `gen.py`.
