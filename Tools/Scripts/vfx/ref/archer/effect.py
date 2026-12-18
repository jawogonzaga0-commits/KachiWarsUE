"""NS_VerdantArrowShot: two lime arrow shots at User.Target.

Shot 1: sparkle gather at the bow hand -> thin bolt (drawn streak tube, 0.15 s) shedding glitter -> star + sparks + glitter cloud.
Shot 2: a vertical energy ring charges in front of the bow, the bolt passes through it, the ring bursts outward and erodes,
crescent wisps whip round the archer, slivers fly off. Tiny glints hang and twinkle for ~1 s (identity of the effect).
Dark layer: alpha-blended dark-green body inside the ring and wisps, dark haze puffs at ring and impact.
"""
import math, os, sys
from refkit import *
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import master, yaw_mul, yaw_pitch, yaw_tilt, qa

KEY = "archer"
NAME = "NS_VerdantArrowShot"
TS1, F, TC2, TS2 = 0.22, 0.15, 0.62, 1.02           # shot 1, flight time, ring charge, shot 2
IT1, IT2 = TS1 + F, TS2 + F
MOMENTS = [0.12, 0.27, 0.40, 0.80, 1.00, 1.06, 1.19, 1.32, 1.80]
SPACING = 2000
TARGET = (450.0, -850.0, 120.0)
MM = f"{KEY}/M_VA_FX"
LIME = (0.30, 1.0, 0.04)


def assets():
    import_private(KEY)
    master(KEY, "M_VA_FX")

    def mi(n, tex=None, **k):
        mi_private(KEY, n, MM, k, {"Tex": f"{KEY}/{tex}"} if tex else None)
    Y = -0.30                                           # secondary hue: toward yellow
    mi("MI_Streak", None, Mode=2, SweepT=F / 0.40, HeadEnd=1.0, Tail=0.55, Catch=1.0, CatchStart=0.38, HeadSoft=0.03, TailPow=1.4,
       FacePow=1.2, Intensity=1.6, HotCore=1.1, HotPower=3, HotSat=0.35, HueShift=Y, RampHi=0.7, Opac=0.6, ErStart=0.6, ErU=0.0, ErV=1.5, DepthFade=5)
    mi("MI_StreakGlow", None, Mode=2, SweepT=F / 0.45, HeadEnd=1.0, Tail=0.45, Catch=1.0, CatchStart=0.3, HeadSoft=0.06, TailPow=1.8,
       FacePow=3.0, Intensity=0.9, HotCore=0.0, HueShift=Y * 0.5, RampHi=1.0, Opac=0.25, ErStart=0.5, ErU=0.0, ErV=1.0, DepthFade=5)
    mi("MI_Head", "T_VA_Comet", Intensity=1.6, HotCore=1.0, HotPower=3, HotSat=0.35, HueShift=Y, RampHi=0.8, Opac=0.5, DepthFade=5)
    mi("MI_Glint", "T_VA_Glint", Intensity=1.8, HotCore=1.0, HotPower=3, HotSat=0.4, HueShift=Y, RampHi=0.6, Opac=0.4, DepthFade=10)
    mi("MI_Spark", "T_VA_Comet", Intensity=1.8, HotCore=0.6, HotPower=3, HotSat=0.45, HueShift=Y, RampHi=0.7, Opac=0.4, DepthFade=5)
    mi("MI_Burst", "T_VA_Burst", Intensity=1.3, HotCore=1.0, HotPower=2.5, HotSat=0.4, HueShift=Y, RampHi=0.6, Opac=0.35, DepthFade=10)
    mi("MI_Soft", "T_VA_Soft", Intensity=0.7, HotCore=0.0, HueShift=Y * 0.5, RampHi=1.0, Opac=0.12, DepthFade=40)
    ring = dict(Intensity=1.4, HotCore=0.5, HotPower=3, HotSat=0.4, HueShift=Y, RampLo=0.05, RampHi=0.5, Opac=0.7,
                BodyHue=0.35, BodyK=0.05, BodyOpac=0.35, WashWhite=0.0, WashK=0.1, WashOpac=0.03, DepthFade=10)
    mi("MI_Ring", "T_VA_Ring", **ring)
    mi("MI_RingBurst", "T_VA_Ring", ErStart=0.15, ErSoft=0.3, ErU=3, ErV=3, **ring)
    mi("MI_Wisp", "T_VA_Wisp", Mode=1, SweepT=0.35, HeadEnd=1.0, Tail=0.8, Catch=0.9, CatchStart=0.3, Intensity=1.5, HotCore=0.6, HotPower=3,
       HueShift=-0.2, Opac=0.8, BodyHue=0.3, BodyK=0.1, BodyOpac=0.5, ErStart=0.35, ErTips=0.3, ErU=5, ErV=0.6, DepthFade=5)
    mi("MI_Haze", "T_VA_Puff", Intensity=0.6, HotCore=0.0, RampLo=-1, RampHi=-0.5, Opac=0.6, Warp=0.1, ErStart=0.15, ErSoft=0.35,
       ErU=2, ErV=2, DepthFade=30)
    mi("MI_Ground", "T_VA_Soft", Intensity=0.6, HotCore=0.0, HueShift=Y * 0.5, RampHi=1.0, Opac=0.08, DepthFade=2)


# ---------------------------------------------------------------- geometry (HLSL)
FWD = "normalize(float3((@TGT - @O).xy, 0.0) + float3(0.001, 0, 0))"
HAND = f"(@O + ({FWD} * 55.0 + float3(0, 0, 135.0)) * @S)"
DX = f"(@TGT - {HAND})"
LEN = f"length({DX})"
DIR = f"normalize({DX} + float3(0.001, 0, 0))"
YAW = f"atan2({DX}.y, {DX}.x)"
PITCH = f"atan2({DX}.z, length({DX}.xy) + 0.001)"
RINGC = f"({HAND} + {DIR} * 75.0 * @S)"
SPH = "normalize(float3(@M - 0.5, @R - 0.5, @Q - 0.5) + float3(0.001, 0, 0))"
TW = "(0.55 + 0.45 * sin(@AGE * 38.0 + @R * 40.0))"           # twinkle
KWI = "Particles.KWI"
IDX = lambda mid: [(KWI, "float", f"step({mid}, @EA)")]
FLY = f"(1.0 - pow(1.0 - saturate(@AGE / {F}), 2.2))"
DARK = "float3(0.025, 0.045, 0.02)"


@system(NAME, 2.5, user=("Color", "Scale", "Target"), color=LIME, bounds=(1600, 1600, 700))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    m = lambda n: f"{KEY}/{n}"
    msh = lambda n: f"{KEY}/{n}"
    shots = lambda n, d=0.0: [(n, TS1 + d), (n, TS2 + d)]
    hits = lambda n1, n2, d=0.0: [(n1, IT1 + d), (n2, IT2 + d)]
    BIG = f"(1.0 + 0.6 * {KWI})"
    # ------------------------------------------------ charge: glints converge on the hand (shot 1) / the ring (shot 2)
    CENTER = f"lerp({HAND}, {RINGC}, {KWI})"
    E(s, "Gather", mat=m("MI_Spark"), bursts=[(14, 0.0), (12, 0.07), (16, TC2), (16, TC2 + 0.1), (14, TC2 + 0.2)], life=(0.17, 0.24),
      size=(9, 15), aspect=4.0, align="vel", spawn=IDX((TS1 + TC2) / 2), keep_pos=True,
      pos=f"{HAND} + {DIR} * 75.0 * @S * step({(TS1 + TC2) / 2}, @EA) + {SPH} * (110.0 + 90.0 * @Q) * @S", vel=SPH,
      update=[("Particles.Position", "pos", f"lerp(@P0, {CENTER}, @A * @A)"), ("Particles.Velocity", "vec3", f"normalize({CENTER} - @P0 + 0.001)")],
      color=col(1.0, "saturate(@A * 4.0)"), sort=6, **k)
    E(s, "HandGlow", mat=m("MI_Soft"), bursts=[(1, 0.0), (1, TC2)], life=f"lerp({TS1 + 0.03}, {TS2 - TC2 + 0.03}, step({(TS1 + TC2) / 2}, @EA))", size=170, pos=HAND, spawn=IDX((TS1 + TC2) / 2),
      grow=f"(0.3 + 0.7 * @A) * {BIG}", color=col(1.0, "sqrt(@A) * (1.0 - saturate((@A - 0.85) / (1.0 - 0.85)))"), sort=3, **k)
    E(s, "HandFlash", mat=m("MI_Glint"), bursts=shots(1), life=0.10, size=150, pos=HAND, spawn=[("Particles.SpriteRotation", "float", "(@R - 0.5) * 20.0")],
      color=col(1.0, FADE2), grow=f"(0.7 + 0.5 * {EASE})", sort=8, **k)
    # ------------------------------------------------ ring (shot 2)
    RQ = yaw_mul(f"atan2({FWD}.y, {FWD}.x)", qa("y", 90))
    E(s, "ChargeRing", r="mesh", mesh=PLANE, mat=m("MI_Ring"), t0=TC2, life=TS2 - TC2 + 0.04, size=245, pos=RINGC, orient=RQ,
      grow="(0.3 + 0.7 * (1.0 - pow(1.0 - saturate(@A * 1.25), 3.0)))", color=col(1.0, "saturate(@A * 2.0) * (0.6 + 0.4 * step(0.9, @A))"), sort=5, **k)
    E(s, "RingBurst", r="mesh", mesh=PLANE, mat=m("MI_RingBurst"), t0=TS2, life=0.5, size=245, pos=f"{RINGC} + {FWD} * 60.0 * @S * {EASE}",
      orient=RQ, grow=f"(1.0 + 0.55 * {EASE})", color=col(1.0, "1.0 - @A * @A"), sort=5, **k)
    E(s, "RingFlash", mat=m("MI_Soft"), t0=TS2, life=0.14, size=300, pos=RINGC, color=col(1.2, FADE2), grow=f"(0.7 + 0.4 * {EASE})", sort=4, **k)
    # ------------------------------------------------ the bolt: drawn tube + head comet + glitter shed along the path
    for n, mat, w, sort in (("Streak", "MI_Streak", 0.07, 7), ("StreakGlow", "MI_StreakGlow", 0.45, 4)):
        E(s, n, r="mesh", mesh=msh("SM_VA_Streak"), mat=m(mat), bursts=shots(1), life=0.40 if n == "Streak" else 0.45, size=100, pos=HAND,
          spawn=IDX((TS1 + TS2) / 2), orient=yaw_pitch(YAW, PITCH),
          update=[("Particles.Scale", "vec3", f"float3({LEN} * 0.01, {w} * @S * {BIG}, {w} * @S * {BIG})")], color=col(1.0, "1.0"), sort=sort, **k)
    HEADP = f"lerp({HAND}, @TGT, {FLY})"
    E(s, "Head", mat=m("MI_Head"), bursts=shots(1), life=F + 0.02, size=34, aspect=7.0, align="vel", pos=HAND, vel=DIR, spawn=IDX((TS1 + TS2) / 2),
      update=[("Particles.Position", "pos", HEADP), ("Particles.Velocity", "vec3", DIR)], grow=BIG, color=col(1.0, "1.0"), sort=9, **k)
    E(s, "HeadGlow", mat=m("MI_Soft"), bursts=shots(1), life=F + 0.02, size=110, pos=HAND, spawn=IDX((TS1 + TS2) / 2),
      update=[("Particles.Position", "pos", HEADP)], grow=BIG, color=col(1.0, "1.0"), sort=3, **k)
    WIN = f"(step({TS1}, @EA) * step(@EA, {IT1}) + step({TS2}, @EA) * step(@EA, {IT2}))"
    TSI = f"lerp({TS1}, {TS2}, step({(TS1 + TS2) / 2}, @EA))"
    PATH = f"lerp({HAND}, @TGT, 1.0 - pow(1.0 - saturate((@EA - {TSI}) / {F}), 2.2))"
    E(s, "Glitter", mat=m("MI_Glint"), rate=f"620.0 * {WIN}", life=(0.6, 1.4), size=(20, 38), rot=True,
      pos=f"lerp({HAND}, {PATH}, sqrt(0.5 + 0.5 * sin(@R * 91.7 + @M * 13.0))) + {SPH} * 18.0 * @S",          # spread over the whole travelled path, not bunched at the target
      vel=f"({SPH} * {E_rng((30, 110))} + float3(0, 0, 25.0)) * @S", drag=1.6, color=col(1.0, f"saturate((1.0 - @A) * 1.6) * {TW}"), sort=7, **k)
    # ------------------------------------------------ shot 2 extras round the archer
    CEN = "(@O + float3(0, 0, 105) * @S)"
    E(s, "Wisps", r="mesh", mesh=msh("SM_VA_Arc"), mat=m("MI_Wisp"), bursts=[(3, TS2 - 0.03), (3, TS2 + 0.01)], life=(0.30, 0.38), size=(260, 330), pos=CEN,
      orient=yaw_tilt(f"atan2({FWD}.y, {FWD}.x) + @M * 6.2831", "(@R - 0.5) * 1.5"), grow=f"(0.9 + 0.15 * {EASE})", color=col(1.0, "1.0"), sort=6, **k)
    E(s, "Slivers", mat=m("MI_Spark"), t0=TS2, count=8, life=(0.18, 0.3), size=(9, 15), aspect=14.0, align="vel",
      pos=f"@O + float3(0, 0, 60.0 + 110.0 * @Q) * @S + {RINGDIR} * 60.0 * @S", vel=f"({RINGDIR} + float3(0, 0, (@R - 0.5) * 0.4)) * {E_rng((900, 1500))} * @S",
      drag=3.0, color=col(1.0, FADE), sort=6, **k)
    E(s, "HazeR", mat=m("MI_Haze"), t0=TS2, count=4, life=(0.5, 0.8), size=(150, 230), rot=True, spin=25.0, pos=f"{RINGC} + {SPH} * 40.0 * @S",
      vel=f"({SPH} * 60.0 + {FWD} * 80.0) * @S", drag=2.0, color=f"float4(lerp({DARK}, @C.rgb * 0.05, 0.4), 0.75 * saturate(@A * 6.0) * (1.0 - @A))",
      grow="(0.5 + 0.7 * sqrt(@A))", sort=1, **k)
    E(s, "GroundGlow", r="mesh", mesh=PLANE, mat=m("MI_Ground"), t0=TC2, life=0.75, size=420, pos=f"@O + {FWD} * 60.0 * @S + float3(0, 0, 3)",
      color=col(1.0, "saturate((@A - 0.0) / (0.5 - 0.0)) * (1.0 - saturate((@A - 0.6) / (1.0 - 0.6)))"), sort=0, **k)
    # ------------------------------------------------ impacts
    E(s, "ImpStar", mat=m("MI_Burst"), bursts=hits(1, 1), life=0.15, size=320, pos="@TGT", spawn=IDX((IT1 + IT2) / 2) + [("Particles.SpriteRotation", "float", "(@R - 0.5) * 30.0")],
      color=col(1.0, FADE2), grow=f"(0.6 + 0.5 * {EASE}) * {BIG}", update=[("Particles.CameraOffset", "float", "60.0 * @S")], sort=9, **k)
    E(s, "ImpGlow", mat=m("MI_Soft"), bursts=hits(1, 1), life=0.26, size=300, pos="@TGT", spawn=IDX((IT1 + IT2) / 2), color=col(1.0, FADE2),
      grow=f"(0.6 + 0.6 * {EASE}) * {BIG}", sort=3, **k)
    E(s, "ImpSparks", mat=m("MI_Spark"), bursts=hits(16, 28), life=(0.2, 0.5), size=(9, 15), aspect=3.5, align="vel", pos="@TGT",
      vel=f"({SPH} + {DIR} * 0.6) * {E_rng((300, 1000))} * @S", drag=3.0, gravity=400, color=col(1.0, "saturate((1.0 - @A) * 2.0)"), sort=8, **k)
    E(s, "ImpGlitter", mat=m("MI_Glint"), bursts=hits(24, 44, 0.01), life=(0.7, 1.4), size=(16, 30), rot=True, pos=f"@TGT + {SPH} * 30.0 * @S",
      vel=f"{SPH} * {E_rng((80, 260))} * @S", drag=3.0, color=col(1.0, f"saturate((1.0 - @A) * 1.6) * {TW}"), sort=7, **k)
    E(s, "ImpRing", mat=m("MI_RingBurst"), t0=IT2, life=0.36, size=240, pos="@TGT", color=col(1.0, "1.0 - @A"), grow=f"(0.5 + 0.8 * {EASE})", sort=5, **k)
    E(s, "HazeT", mat=m("MI_Haze"), bursts=hits(3, 5), life=(0.5, 0.8), size=(150, 230), rot=True, spin=25.0, pos=f"@TGT + {SPH} * 40.0 * @S",
      vel=f"({SPH} * 70.0 + {DIR} * 60.0) * @S", drag=2.0, color=f"float4(lerp({DARK}, @C.rgb * 0.05, 0.4), 0.75 * saturate(@A * 6.0) * (1.0 - @A))",
      grow="(0.5 + 0.7 * sqrt(@A))", sort=1, **k)
    # ------------------------------------------------ lights
    E(s, "HandLight", r="light", bursts=shots(1, -0.03), life=0.2, size=380, pos=HAND, hq=True, color=f"float4(@C.rgb * 6.0 * {FADE2}, 1.0)", **k)
    E(s, "ImpLight", r="light", bursts=hits(1, 1), life=0.22, size=450, pos="@TGT", hq=True, color=f"float4(@C.rgb * 7.0 * {FADE2}, 1.0)", **k)
