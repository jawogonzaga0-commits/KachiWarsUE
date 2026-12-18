"""NS_CarpetBombing (havoc R Carpet Bombing). Impact anchor, X = facing, User.Radius = skill radius (575).
A chevron bombing lane lights along X, then 7 shells streak down in sequence and walk forward like a drumroll:
each = white-hot pop, ragged dirt-and-fire burst, flame tongues, dark dirt clods, an olive smoke column and a small
glowing crater. The lane erodes behind the walking blasts; the smoke columns stand in a row and drift up."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "meteor"))
from paintkit import *

KEY, NAME = "sig_havoc", "NS_CarpetBombing"
MOMENTS = [0.14, 0.27, 0.36, 0.52, 0.60, 0.74, 0.96, 1.30, 1.95]
SPACING, TARGET = 2300, None
M = lambda n: f"{KEY}/MI_Hv_{n}"
N, T0, DT, FALL = 7, 0.30, 0.10, 0.15
XA, YA = "Engine.Owner.SystemXAxis", "Engine.Owner.SystemYAxis"
YAW = f"atan2({XA}.y, {XA}.x)"
FIRE = "lerp(@C.rgb, float3(1.0, 0.30, 0.03), 0.70)"


def CF(k, a="1.0"):
    return f"float4({FIRE} * {k}, {a})"


def IDX(off=0.0):
    """Which shell a particle belongs to, from the emitter age at its burst (bursts at T0 + off + i * DT)."""
    return f"clamp(floor((Emitter.LoopedAge - {T0 + off:.3f}) / {DT} + 0.5), 0.0, {N - 1:.1f})"


def SP(off=0.0, z=0.0):
    i = IDX(off)
    return (f"(@O + {XA} * (lerp(-0.80, 0.80, {i} / {N - 1:.1f}) * @RAD) + {YA} * ((fmod({i}, 2.0) * 2.0 - 1.0) * 0.13 * @RAD)"
            f" + float3(0,0,{z}) * @S)")


def B(n, off=0.0):
    return [(n, round(T0 + off + i * DT, 3)) for i in range(N)]


def assets():
    import_private(KEY); bc7(KEY); build_master(KEY, "M_Hv_Paint")
    def mk(n, tex, **sc):
        tint = sc.pop("tint", None)
        mi_private(KEY, "MI_Hv_" + n, f"{KEY}/M_Hv_Paint", sc, {"Tex": f"{KEY}/T_Hv_{tex}"}, {"SmokeTint": tint} if tint else None)
    black = (.014, .012, .010, 1)
    olive = (.040, .046, .022, 1)
    mk("Lane", "Lane", Bright=1.3, White=.15, Soft=.18, DepthFade=3, NoiseErode=.12, NoiseScale=1.5, Opacity=.55, Shade=.6, tint=(.010, .012, .006, 1))
    mk("Shell", "Shell", Bright=1.6, White=.5, Soft=.2, DepthFade=10, tint=black)
    mk("Core", "Ember", Bright=1.5, White=.6, DepthFade=20)
    mk("Blast", "Blast", Bright=1.4, White=.35, Soft=.3, NoiseScale=1.5, Warp=.04, DepthFade=20, Opacity=.95, Shade=.4, tint=(.022, .017, .012, 1))
    mk("Tongue", "Tongue", Cols=4, Flip=1, Bright=1.35, White=.1, HotPow=.7, Soft=.25, NoiseScale=1.2, PanV=.6, Warp=.05, DepthFade=20, tint=black)
    mk("Clod", "Clod", Bright=1.2, White=0., Soft=.3, DepthFade=5, Shade=.45, tint=(.030, .024, .017, 1))
    mk("Smoke", "Puff", Cols=2, Rows=2, Bright=1.3, White=.05, Soft=.35, NoiseScale=.8, Warp=.07, PanV=.12, HeatNoise=.7, EdgeHeat=.3, NoiseErode=.45,
       DepthFade=60, Shade=.35, Opacity=.92, TintHue=0., tint=olive)
    mk("Dust", "Puff", Cols=2, Rows=2, Bright=1., White=0., Soft=.45, NoiseScale=.8, Warp=.08, NoiseErode=.5, DepthFade=30, Shade=.45, Opacity=.75,
       TintHue=0., tint=(.085, .080, .055, 1))
    mk("Crater", "Crater", Bright=1.4, White=.3, Soft=.3, DepthFade=3, HeatNoise=.5, NoiseScale=1.5, Opacity=.92, Shade=.35, tint=(.013, .012, .009, 1))
    mk("Ember", "Ember", Bright=2.0, White=.4, DepthFade=8)
    mk("Spark", "Spark", Bright=1.9, White=.5, DepthFade=8)
    mi_private(KEY, "MI_Hv_Rock", "M_KW_FX_Debris", {"EmberAmt": .9, "CoolRate": 1.2})


TUMBLE = ("float4(normalize(float3(@M - 0.5, @R - 0.5, 0.3)) * sin(0.5 * (@M * 6.28 + {w} * @AGE)), cos(0.5 * (@M * 6.28 + {w} * @AGE)))")
RING = "float3(cos(@M * @TAU), sin(@M * @TAU), 0.0)"


@system(NAME, 2.6, user=("Color", "Scale", "Radius"), color=(0.366, 0.584, 0.042), radius=575.0, bounds=(1600, 1600, 1400))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    LAST = T0 + (N - 1) * DT
    # ---- bombing lane: chevrons in the hero colour along X, eroding from the back as the blasts walk forward
    P(s, "Lane", r="mesh", mesh=PLANE, mat=M("Lane"), t0=0.0, life=LAST + .35, size="@RAD / @S", axes="float3(1.95, 0.50, 1.0)", pos="@O + float3(0,0,3)",
      orient=f"float4(0, 0, sin(0.5 * {YAW}), cos(0.5 * {YAW}))", grow="(0.85 + 0.15 * " + ramp(0, .12) + ")",
      color=C_(1.0, ramp(0, .1)), heat="(0.65 + 0.45 * " + ramp(0, .2) + ")", erode=f"saturate((@AGE - {T0 - .02}) / {LAST + .05 - T0 + .1:.3f})", sort=0, **k)
    # ---- shells streak down from behind and above
    off = f"(({XA}) * -380.0 + float3(0,0,1250.0)) * @S"
    P(s, "Shell", mat=M("Shell"), bursts=B(1, -FALL), life=FALL, size=95, aspect=8.0, align="vel", keep_pos=True, pos=SP(-FALL, 40),
      vel=f"-{off} / {FALL}", update=[("Particles.Position", "pos", f"@P0 + {off} * (1.0 - @A)")], color=C_(1.2, ramp(0, .25)), heat="1.0", sort=9, **k)
    # ---- the pop
    P(s, "Core", mat=M("Core"), bursts=B(1), life=.10, size=440, pos=SP(0, 80), color=CF(1.1, FADE), grow="(0.7 + 0.5 * @A)", sort=15, **k)
    P(s, "Blast", mat=M("Blast"), bursts=B(2), life=(.24, .32), size=(480, 640), rot=True, pos=SP(0, 70), color=CF(1.0), heat="1.15 - 1.05 * " + OUT3,
      grow=f"(0.40 + 0.75 * {OUT5})", erode=ramp(.3, 1.), sort=13, **k)
    P(s, "Tongues", mat=M("Tongue"), bursts=B(7), life=(.22, .36), size=(170, 260), aspect=2.2, align="vel", pos=SP(0, 40),
      vel=f"({RING} * {E_rng((180, 520))} + float3(0,0,{E_rng((800, 1500))})) * @S", drag=4.0, color=CF(1.0), heat="0.95 - 0.5 * @A",
      erode=ramp(.2, 1.), grow="(0.6 + 0.6 * @A)", sort=14, **k)
    P(s, "Clods", mat=M("Clod"), bursts=B(9), life=(.5, .8), size=(24, 44), aspect=2.4, align="vel", pos=SP(0, 30),
      vel=f"({RING} * {E_rng((180, 620))} + float3(0,0,{E_rng((650, 1350))})) * @S", gravity=2300, drag=.4, color=CF(1.0),
      heat="0.6 * (1.0 - " + ramp(0, .35) + ")", erode=ramp(.75, 1.), sort=12, **k)
    E(s, "Chunks", r="mesh", mesh=f"{KEY}/SM_Hv_Chunk", mat=M("Rock"), bursts=B(3), life=(.6, .9), size=(14, 30), pos=SP(0, 20),
      vel=f"({RING} * {E_rng((150, 450))} + float3(0,0,{E_rng((500, 1000))})) * @S", gravity=2100, drag=.2, color="float4(0.07, 0.065, 0.045, 1.0)",
      grow="saturate((1.0 - @A) * 6.0)", update=[("Particles.MeshOrientation", "quat", TUMBLE.format(w="9.0"))], **k)
    # ---- olive smoke columns (the row that stays) + low dust skirt
    P(s, "Column", mat=M("Smoke"), bursts=B(6, .02), life=(1.2, 1.8), size=(260, 400), rot=True, spin=8,
      pos=SP(.02, 0) + f" + {RING} * 45.0 * @S + float3(0,0,{E_rng((60, 420))}) * @S", vel=f"({RING} * 50.0 + float3(0,0,{E_rng((260, 560))})) * @S", drag=1.1,
      color=CF(1.0, "0.92 * " + ramp(0, .08)), heat="0.0", fill="0.7 * (1.0 - " + ramp(0, .22) + ")", erode=ramp(.35, 1.),
      grow="(0.45 + 0.85 * sqrt(@A))", sort=7, **k)
    P(s, "Skirt", mat=M("Dust"), bursts=B(4, .03), life=(.7, 1.1), size=(160, 240), rot=True, pos=SP(.03, 35) + f" + {RING} * 60.0 * @S",
      vel=f"({RING} * {E_rng((260, 480))} + float3(0,0,40.0)) * @S", drag=3.0, color=CF(1.0, "0.8 * " + ramp(0, .1)), heat="0.0",
      erode=ramp(.25, 1.), grow="(0.5 + 0.7 * sqrt(@A))", sort=6, **k)
    # ---- ground: crater per shell
    P(s, "Crater", r="mesh", mesh=PLANE, mat=M("Crater"), bursts=B(1), life=1.5, size="0.62 * @RAD / @S", pos=SP(0, 4), rot=True,
      grow="(0.55 + 0.45 * saturate(@AGE * 14.0))", color=CF(1.0), heat="1.15 * (1.0 - " + ramp(.08, .65) + ")", erode=ramp(.5, 1.), sort=1, **k)
    # ---- sparks and lingering embers
    P(s, "Sparks", mat=M("Spark"), bursts=B(7), life=(.25, .5), size=(9, 16), aspect=9, align="vel", pos=SP(0, 50),
      vel=f"{RANDDIR_UP} * {E_rng((900, 2000))} * @S", gravity=1400, drag=2.2, color=CF(1.2, FADE), heat="1.15 - 0.6 * @A", sort=16, **k)
    P(s, "Embers", mat=M("Ember"), bursts=B(6, .02), life=(.8, 1.6), size=(14, 26), pos=SP(.02, 80) + f" + {RANDDIR} * 60.0 * @S",
      vel=f"({RING} * {E_rng((60, 260))} + float3(0,0,{E_rng((120, 380))})) * @S", drag=1.4, curl=(300, .006),
      color=CF(1.1, "(1.0 - @A) * (0.55 + 0.45 * sin(@AGE * 23.0 + @M * 40.0))"), heat="1.15 - 0.9 * @A", sort=17, **k)
    E(s, "Light", r="light", bursts=B(1), life=.16, size=750, pos=SP(0, 160), hq=True, color=f"float4({FIRE} * 9.0 * pow(1.0 - @A, 2.0), 1.0)", **k)
