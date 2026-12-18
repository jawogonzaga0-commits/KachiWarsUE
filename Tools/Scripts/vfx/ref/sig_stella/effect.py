"""NS_Starfall (stella, R Starfall; anchor Impact, User.Radius 615).

Night falls over the area (a soft dark-navy disc with faint twinkling dust), then 24 small stars streak down diagonally
along the hero's facing over 1.2 s: 4-point star heads with long thin trails. Each lands as a tiny sparkle and stays as a
twinkling node; every landing draws a hairline to an earlier star of the same group, so four constellations build up
across the area. At 1.6 s the constellations shine once, then the stars lift back into the sky and the night clears.

The landing point of star k is a hash of k (k = burst index from Emitter.LoopedAge), so heads, trails, sparkles and
lines all agree without sharing particles.
"""
import math, os, sys
sys.modules.pop("fxmat", None)
from refkit import *
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import master, mk_mi, floor_material

KEY = "sig_stella"
NAME = "NS_Starfall"
MM = "M_ST_FX"
STELLA = (0.117, 0.376, 0.955)        # 60A5FA linear
ALT = (1.0, 0.25, 0.04)
COLOR = ALT if "--althue" in sys.argv else STELLA
RADIUS = 615.0
MOMENTS = [0.22, 0.45, 0.70, 0.95, 1.22, 1.45, 1.62, 1.78, 1.98]
SPACING = 2100

N, T0, DT, TF = 24, 0.08, 0.05, 0.24      # stars, first spawn, spacing, fall time
LF = 1100.0                                # fall path length (cm)
TS = 1.6                                   # constellation shine
TEND = 2.1


def assets():
    import_private(KEY)
    master(KEY, MM)
    floor_material(KEY, "M_ST_TestFloor")
    mi = mk_mi(KEY, MM)
    mi("MI_ST_Star", "T_ST_Star", Intensity=1.5, HotCore=0.9, HotPower=3, HotSat=0.3, Opac=0.6, BodyK=0.12, BodyOpac=0.45, DepthFade=10)
    mi("MI_ST_Trail", "T_ST_Trail", Intensity=1.4, HotCore=0.6, HotPower=3, HotSat=0.35, Opac=0.6, BodyK=0.3, BodyOpac=0.3, DepthFade=10)
    mi("MI_ST_Flash", "T_ST_Flash", Intensity=1.4, HotCore=1.0, HotPower=3, HotSat=0.35, Opac=0.5, DepthFade=10)
    mi("MI_ST_Land", "T_ST_Land", Intensity=1.2, HotCore=0.5, HotSat=0.4, Opac=0.5, BodyK=0.15, BodyOpac=0.3, ErStart=0.3,
       ErSoft=0.3, DepthFade=3)
    mi("MI_ST_Line", "T_ST_Line", Intensity=1.5, HotCore=0.5, HotPower=3, HotSat=0.4, Opac=0.75, BodyK=0.12, BodyOpac=0.35,
       RevealT=0.12, RevealHot=1.5, ErByA=1, ErSoft=0.3, ErU=5, ErV=1, DepthFade=3)
    mi("MI_ST_Night", "T_ST_Night", pat="T_ST_Twinkle", tint=(0.35, 0.3, 0.75), Intensity=1.6, HotCore=0.6, HotPower=2,
       HotSat=0.5, Opac=0.5, BodyK=0.10, BodyMix=0.6, BodyOpac=0.5, PatAmt=1.0, PatGain=1.8, TU=2, TV=2, PanU=0.05, PanV=0.03,
       ErByA=1, ErSoft=0.35, ErU=2, ErV=2, DepthFade=3)
    mi("MI_ST_Dot", "T_ST_Dot", Intensity=1.6, HotCore=0.8, HotSat=0.4, Opac=0.5, DepthFade=5)


YAW = "atan2(Engine.Owner.SystemXAxis.y, Engine.Owner.SystemXAxis.x)"
XA, YA = "Engine.Owner.SystemXAxis", "Engine.Owner.SystemYAxis"
DIR = f"normalize({XA} * 0.55 + {YA} * 0.22 - float3(0, 0, 1.0))"


def hsh(k, a, b):
    return f"frac(sin(({k}) * {a} + {b}) * 43758.5453)"


def land(k):
    """Landing point (world, z = 0) of star k: group g = k mod 4 around the area, member j walks round the group centre."""
    g = f"(({k}) - 4.0 * floor(({k}) / 4.0))"
    j = f"floor(({k}) / 4.0)"
    ag = f"({YAW} + {g} * 1.5707963 + 0.6)"
    bj = f"({ag} + {j} * 1.15 + {hsh(k, 12.9898, 1.3)} * 0.7)"
    rj = f"(0.35 + 0.65 * {hsh(k, 78.233, 4.1)})"
    return (f"(@O + (float3(cos({ag}), sin({ag}), 0.0) * 0.5 + float3(cos({bj}), sin({bj}), 0.0) * 0.42 * {rj}) * @RAD)")


def idx(t0):
    return f"floor((@EA - {t0}) / {DT} + 0.15)"


KS = idx(T0)
KP = "Particles.KWI"
PL = land(KP)
START = f"({PL} - {DIR} * {LF} * @S)"
SF = f"saturate(@AGE / {TF})"
HEAD = f"lerp({START}, {PL}, {SF} * (0.75 + 0.25 * {SF}))"
NIGHT_A = f"saturate(@EA * 4.0) * saturate(({TEND} - @EA) / 0.4)"


def gauss(x, c, w):
    return f"exp(-(({x} - {c}) / {w}) * (({x} - {c}) / {w}))"


SHINE = gauss("@EA", TS, 0.06)
LIFT = f"max(@EA - {TS + 0.05}, 0.0)"


@system(NAME, 2.3, user=("Color", "Scale", "Radius"), color=COLOR, radius=RADIUS, bounds=(1300, 1300, 1300))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    m = lambda n: f"{KEY}/{n}"
    stars = lambda d=0.0, n=1, first=0: [(n, T0 + i * DT + d) for i in range(first, N)]
    IDX = [("Particles.KWI", "float", KS)]
    # ------------------------------------------------ night over the area
    E(s, "Night", r="mesh", mesh=m("SM_ST_Strip"), mat=m("MI_ST_Night"), t0=0.0, life=TEND, size="2.5 * @RAD / @S",
      pos="@O + float3(0, 0, 3)", rot=True, color=f"float4(@C.rgb, {NIGHT_A})", sort=0, **k)
    E(s, "NightLight", r="light", t0=0.05, life=TEND - 0.1, size="1.5 * @RAD / @S", pos="@O + float3(0, 0, 300) * @S", hq=True,
      color=f"float4(@C.rgb * (2.0 + 6.0 * {SHINE}) * saturate(@AGE * 3.0) * (1.0 - @A), 1.0)", **k)
    # ------------------------------------------------ falling stars: head (becomes the constellation node) + trail
    E(s, "Stars", mat=m("MI_ST_Star"), bursts=stars(), life=f"{TEND} - @EA", size=95, spin=90.0, rot=True, spawn=IDX,
      pos=f"{land(KS)} - {DIR} * {LF} * @S",
      update=[("Particles.Position", "pos", f"{HEAD} + float3(0, 0, 22.0 + 700.0 * {LIFT} * {LIFT} * 3.0) * @S")],
      grow=(f"(lerp(1.0, 0.5 + 0.12 * sin(@AGE * 24.0 + @M * 6.0), step({TF}, @AGE)) + 1.2 * {gauss('@AGE', TF + 0.02, 0.04)}"
            f" + 0.6 * {SHINE})"),
      color=f"float4(@C.rgb * (1.0 + 1.2 * {SHINE}), saturate(@AGE * 15.0) * saturate(({TEND} - 0.05 - @EA) / 0.3))", sort=7, **k)
    E(s, "Trails", mat=m("MI_ST_Trail"), bursts=stars(), life=TF + 0.06, size=30, aspect=20.0, align="vel",
      spawn=IDX + [("Particles.Velocity", "vec3", f"{DIR} * 1000.0")], pos=f"{land(KS)} - {DIR} * {LF} * @S",
      update=[("Particles.Position", "pos", f"{HEAD} - {DIR} * 300.0 * @S * (1.0 - saturate((@AGE - {TF}) / 0.06))"),
              ("Particles.SpriteSize", "vec2", f"float2(30.0, 600.0 * (1.0 - saturate((@AGE - {TF}) / 0.06))) * @S")],
      color=f"float4(@C.rgb, saturate(@AGE * 12.0))", sort=6, **k)
    # ------------------------------------------------ landing sparkle
    LAND = f"({land(idx(T0 + TF))})"
    E(s, "LandFlash", mat=m("MI_ST_Flash"), bursts=stars(TF), life=0.2, size=(190, 230), rot=True,
      pos=f"{LAND} + float3(0, 0, 30) * @S", color=f"float4(@C.rgb, {FADE2})", grow=f"(0.4 + 0.8 * {EASE})",
      update=[("Particles.CameraOffset", "float", "40.0 * @S")], sort=8, **k)
    E(s, "LandGlow", r="mesh", mesh=m("SM_ST_Strip"), mat=m("MI_ST_Land"), bursts=stars(TF), life=0.55, size=(170, 210), rot=True,
      pos=f"{LAND} + float3(0, 0, 5)", color=f"float4(@C.rgb, {FADE})", grow=f"(0.5 + 0.6 * {EASE})", sort=2, **k)
    E(s, "Glitter", mat=m("MI_ST_Dot"), bursts=stars(TF, 5), life=(0.4, 0.8), size=(9, 15), rot=True,
      pos=f"{LAND} + float3(0, 0, 20) * @S", vel=f"({RANDDIR_UP} + float3(0, 0, 0.3)) * {E_rng((150, 420))} * @S", drag=3.0,
      gravity=150, color="float4(@C.rgb, (1.0 - @A) * (0.6 + 0.4 * sin(@AGE * 40.0 + @M * 30.0)))", sort=7, **k)
    # ------------------------------------------------ constellation lines: star k -> star k-4 (same group)
    TL = T0 + TF
    KL = idx(TL)
    PA_, PB_ = land(f"(Particles.KWI - 4.0)"), land("Particles.KWI")
    SA, SB = land(f"({KL} - 4.0)"), land(KL)
    E(s, "Lines", r="mesh", mesh=m("SM_ST_Strip"), mat=m("MI_ST_Line"), bursts=[(1, TL + i * DT) for i in range(4, N)],
      life=f"{TEND} - @EA", size=f"length({SB} - {SA}) / @S", axes="float3(1.0, 46.0 * @S / Particles.KWSize, 1.0)",
      spawn=[("Particles.KWI", "float", KL)], pos=f"({SA} + {SB}) * 0.5 + float3(0, 0, 6)",
      orient=(f"float4(0, 0, sin(0.5 * atan2(({PB_}).y - ({PA_}).y, ({PB_}).x - ({PA_}).x)), "
              f"cos(0.5 * atan2(({PB_}).y - ({PA_}).y, ({PB_}).x - ({PA_}).x)))"),
      color=f"float4(@C.rgb * (1.0 + 1.5 * {SHINE}), saturate(({TS + 0.25} - @EA) / 0.2))", sort=3, **k)
    # ------------------------------------------------ fine drizzle of tiny shooting stars (no landing link)
    E(s, "Drizzle", mat=m("MI_ST_Trail"), rate=40, t0=0.05, t1=1.25, life=(0.22, 0.32), size=(10, 14), aspect=16.0, align="vel",
      pos=f"@O + {RINGDIR} * @RAD * 1.05 * sqrt(@R) - {DIR} * {LF} * 0.8 * @S", vel=f"{DIR} * {LF} * 0.8 / 0.27 * @S",
      color="float4(@C.rgb * 0.8, saturate(@A * 6.0) * (1.0 - @A))", sort=5, **k)
    # ------------------------------------------------ ascension: nodes release motes upward after the shine
    E(s, "Ascend", mat=m("MI_ST_Dot"), bursts=[(3, TS + 0.04 + i * 0.008) for i in range(8)], life=(0.4, 0.7), size=(10, 18),
      pos=f"{land('floor(@R * 24.0)')} + float3(0, 0, 30) * @S", vel=f"float3(0, 0, {E_rng((500, 900))}) * @S", drag=1.5,
      color="float4(@C.rgb, 1.0 - @A)", sort=7, **k)
