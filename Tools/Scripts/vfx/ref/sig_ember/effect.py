"""NS_InfernoCrown (ember, F Inferno Crown; anchor Impact, User.Radius 300).

A crown of 8 fire pillars rises one after another around the target edge, each leaning inward like the point of a
crown, with dark smoke capping the tips; a burning ring with flickering flame tongues joins their feet. After a short
hold the pillars fold inward and slide to the centre, the ring contracts with them, and everything collapses into one
flash: a hot core, a spurt of flame tongues, a dark smoke column, sparks, and a crown-shaped burn scar with glowing cracks.

Pillars are velocity-aligned flame sprites (Particles.Velocity = pillar axis, no solver), so they always face the
camera round their own axis and never show a mesh edge.
"""
import math, os, sys
sys.modules.pop("fxmat", None)
from refkit import *
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import master, mk_mi, floor_material

KEY = "sig_ember"
NAME = "NS_InfernoCrown"
MM = "M_EM_FX"
EMBER = (0.965, 0.288, 0.045)          # FB923C linear
ALT = (0.1, 0.35, 1.0)
COLOR = ALT if "--althue" in sys.argv else EMBER
RADIUS = 300.0
MOMENTS = [0.12, 0.26, 0.45, 0.70, 0.95, 1.08, 1.19, 1.32, 1.65]
SPACING = 1300

T0, DT, TR = 0.04, 0.045, 0.2           # first pillar, spacing, rise time
H, W = 400.0, 125.0                     # pillar height / width
TC, TFL = 1.0, 1.17                     # collapse start, flash
TEND = 1.95


def assets():
    import_private(KEY)
    master(KEY, MM)
    floor_material(KEY, "M_EM_TestFloor")
    mi = mk_mi(KEY, MM)
    soot = (0.3, 0.1, 0.06)
    mi("MI_EM_Flame", "T_EM_Flame", pat="T_EM_FirePat", tint=soot, Intensity=1.3, HotCore=0.7, HotPower=3, HotSat=0.2,
       HueShift=-0.3, SecGain=0.9, RampLo=0.0, RampHi=0.55, Opac=0.85, BodyK=0.35, BodyMix=1.0, BodyOpac=0.85,
       PatAmt=0.7, PatBody=0.35, PatGain=1.5, TU=1.0, TV=0.6, PanV=1.6, RandPat=1, NU=1.5, NV=0.6, NP=1.2, Warp=0.05, WarpU=0.08,
       ErByA=1, ErSoft=0.3, ErU=2, ErV=1, DepthFade=30)
    mi("MI_EM_Core", "T_EM_Flame", pat="T_EM_FirePat", Intensity=1.5, HotCore=1.0, HotPower=2.5, HotSat=0.15, HueShift=0.12,
       RampLo=0.0, RampHi=0.5, Opac=0.5, PatAmt=0.6, PatGain=1.5, TV=0.8, PanV=2.4, NU=1.5, NV=0.6, NP=1.6, Warp=0.06, WarpU=0.1,
       ErByA=1, ErSoft=0.3, DepthFade=30)
    mi("MI_EM_Ring", "T_EM_Ring", pat="T_EM_FirePat", tint=soot, Intensity=1.4, HotCore=0.6, HotPower=3, HotSat=0.25,
       HueShift=-0.3, Opac=0.8, BodyK=0.3, BodyMix=1.0, BodyOpac=0.75, PatAmt=0.6, TU=4, TV=4, PanU=0.3, PanV=0.5,
       ErByA=1, ErSoft=0.3, ErU=3, ErV=3, DepthFade=3)
    mi("MI_EM_Smoke", "T_EM_Smoke", tint=soot, Intensity=1.2, HotCore=0.0, HueShift=-0.2, Opac=0.3, BodyK=0.22, BodyMix=1.0,
       BodyOpac=0.85, NU=1.3, NV=1.3, NP=0.3, Warp=0.12, WarpU=0.12, ErStart=0.25, ErSoft=0.35, DepthFade=40)
    mi("MI_EM_Scorch", "T_EM_Scorch", tint=(0.12, 0.05, 0.035), Intensity=1.5, HotCore=0.5, HotPower=3, HotSat=0.3,
       HueShift=-0.35, Opac=0.8, BodyK=0.25, BodyMix=1.0, BodyOpac=0.8, ErByA=1, ErSoft=0.35, ErU=3, ErV=3, DepthFade=3)
    mi("MI_EM_Flash", "T_EM_Flash", Intensity=1.5, HotCore=1.3, HotPower=2.5, HotSat=0.25, Opac=0.45, DepthFade=40)
    mi("MI_EM_Dot", "T_EM_Dot", Intensity=1.6, HotCore=0.7, HotSat=0.3, HueShift=-0.2, Opac=0.5, DepthFade=5)


YAW = "atan2(Engine.Owner.SystemXAxis.y, Engine.Owner.SystemXAxis.x)"


def idx(t0):
    return f"floor((@EA - {t0}) / {DT} + 0.15)"


def gauss(x, c, w):
    return f"exp(-(({x} - {c}) / {w}) * (({x} - {c}) / {w}))"


CF = f"saturate((@EA - {TC}) / {TFL - TC})"            # collapse 0..1
CF2 = f"({CF} * {CF})"
LEAN = f"(0.42 + 0.95 * {CF2})"                          # rad from vertical
RB = f"(@RAD * (1.0 - 0.72 * {CF2}))"                     # base radius


def ang(k):
    return f"({YAW} + ({k}) * 0.7853982 + 0.3927)"


def radial(k):
    a = ang(k)
    return f"float3(cos({a}), sin({a}), 0.0)"


def axis(k, lean=LEAN):
    a = ang(k)
    return f"float3(-cos({a}) * sin({lean}), -sin({a}) * sin({lean}), cos({lean}))"


KP = "Particles.KWI"
RISE = f"((1.0 - pow(1.0 - saturate(@AGE / {TR}), 3.0)) * (1.0 + 0.12 * sin(saturate(@AGE / {TR}) * 3.14159)))"
HC = f"({H} * {RISE} * (1.0 - 0.5 * {CF}) * (1.0 + 0.05 * sin(@AGE * 29.0 + @M * 6.0)) * @S)"
END_A = f"saturate(({TFL + 0.03} - @EA) / 0.06)"


@system(NAME, 2.1, user=("Color", "Scale", "Radius"), color=COLOR, radius=RADIUS, bounds=(700, 700, 800))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    m = lambda n: f"{KEY}/{n}"
    IDX = [("Particles.KWI", "float", idx(T0))]
    bursts = lambda d=0.0, n=1: [(n, T0 + i * DT + d) for i in range(8)]
    BASE = f"(@O + {radial(KP)} * {RB})"
    pill = lambda w, hk, z: [
        ("Particles.Position", "pos", f"{BASE} + {axis(KP)} * ({HC} * {hk} * 0.5 - 15.0 * @S) + float3(0, 0, {z})"),
        ("Particles.Velocity", "vec3", f"{axis(KP)} * 100.0"),
        ("Particles.SpriteSize", "vec2", f"float2({w} * (0.55 + 0.45 * {RISE}) * @S, {HC} * {hk})")]
    # ------------------------------------------------ the crown: 8 leaning fire pillars (outer flame + hot core)
    E(s, "Pillars", mat=m("MI_EM_Flame"), bursts=bursts(), life=f"{TFL + 0.1} - @EA", size=W, align="vel", spawn=IDX,
      pos=f"@O + {radial(idx(T0))} * @RAD", update=pill(W, 1.0, 0.0),
      color=f"float4(@C.rgb * (1.0 + 0.8 * {CF2}), saturate(@AGE * 10.0) * {END_A})", sort=5, **k)
    E(s, "Cores", mat=m("MI_EM_Core"), bursts=bursts(0.02), life=f"{TFL + 0.08} - @EA", size=W * 0.5, align="vel",
      spawn=[("Particles.KWI", "float", idx(T0 + 0.02))], pos=f"@O + {radial(idx(T0 + 0.02))} * @RAD",
      update=pill(W * 0.5, 0.72, 0.0), color=f"float4(@C.rgb * (1.0 + 1.0 * {CF2}), saturate(@AGE * 10.0) * {END_A})", sort=6, **k)
    # ------------------------------------------------ smoke caps on the tips
    KC = idx(T0 + TR)
    TIP_C = f"(@O + {radial(KC)} * @RAD + {axis(KC, '0.42')} * {H * 0.95} * @S)"
    E(s, "SmokeCaps", mat=m("MI_EM_Smoke"), bursts=bursts(TR, 2), life=(0.8, 1.1), size=(120, 170), rot=True, spin=25.0,
      pos=f"{TIP_C} + {RANDDIR} * 20.0 * @S", vel=f"({RANDDIR_UP} * 50.0 + float3(0, 0, 70.0)) * @S", drag=1.0,
      color="float4(@C.rgb, 0.9 * saturate(@A * 6.0) * (1.0 - @A))", grow="(0.45 + 0.7 * sqrt(@A))", sort=4, **k)
    HK = "floor(@M * 8.0)"
    TIP_H = f"(@O + {radial(HK)} * {RB} + {axis(HK)} * {H * 0.92} * @S)"
    E(s, "SmokeHold", mat=m("MI_EM_Smoke"), rate=22, t0=T0 + TR + 0.1, t1=TC + 0.05, life=(0.7, 1.0), size=(100, 150), rot=True,
      spin=30.0, pos=f"{TIP_H} + {RANDDIR} * 25.0 * @S", vel=f"float3(0, 0, {E_rng((60, 120))}) * @S", curl=(60, 0.01), drag=0.8,
      color="float4(@C.rgb, 0.85 * saturate(@A * 6.0) * (1.0 - @A))", grow="(0.45 + 0.7 * sqrt(@A))", sort=4, **k)
    # ------------------------------------------------ burning ring joining the feet + flame tongues on it
    E(s, "Ring", r="mesh", mesh=m("SM_EM_Strip"), mat=m("MI_EM_Ring"), t0=0.06, life=TFL + 0.06 - 0.06, size="2.5 * @RAD / @S",
      pos="@O + float3(0, 0, 4)", rot=True, grow=f"(0.85 + 0.15 * saturate(@AGE * 5.0)) * (1.0 - 0.72 * {CF2})",
      color=f"float4(@C.rgb * (1.0 + 0.8 * {CF2}), saturate(@AGE * 5.0) * {END_A})", sort=2, **k)
    E(s, "Tongues", mat=m("MI_EM_Flame"), rate=70, t0=0.1, t1=TFL - 0.03, life=(0.25, 0.45), size=(45, 60), align="vel",
      keep_pos=True, pos=f"@O + {RINGDIR} * @RAD",
      spawn=[("Particles.Velocity", "vec3", "float3(0, 0, 100.0)")],
      update=[("Particles.Position", "pos", f"@O + {RINGDIR} * {RB} + float3(0, 0, Particles.SpriteSize.y * 0.45)"),
              ("Particles.SpriteSize", "vec2", f"float2(Particles.KWSize, Particles.KWSize * (1.4 + 1.4 * sin(@A * 3.14159)))")],
      color=f"float4(@C.rgb, {END_A})", sort=3, **k)
    E(s, "Embers", mat=m("MI_EM_Dot"), rate=45, t0=0.2, t1=TFL, life=(0.5, 0.9), size=(8, 14), aspect=2.0, align="vel",
      pos=f"@O + {RINGDIR} * @RAD * (0.8 + 0.3 * @R) + float3(0, 0, {E_rng((40, 260))}) * @S",
      vel=f"({RANDDIR} * 60.0 + float3(0, 0, {E_rng((120, 260))})) * @S", curl=(150, 0.02), drag=0.8,
      color="float4(@C.rgb, saturate(@A * 6.0) * (1.0 - @A))", sort=6, **k)
    E(s, "CrownLight", r="light", t0=0.05, life=TFL, size="2.6 * @RAD / @S", pos="@O + float3(0, 0, 180) * @S", hq=True,
      color=f"float4(@C.rgb * (5.0 + 1.0 * sin(@AGE * 37.0)) * saturate(@AGE * 4.0) * (1.0 - {CF2} * 0.5), 1.0)", **k)
    # ------------------------------------------------ collapse into one flash
    E(s, "FlashCore", mat=m("MI_EM_Flash"), t0=TFL, life=0.18, size=520, rot=True, pos="@O + float3(0, 0, 130) * @S",
      color=f"float4(@C.rgb, {FADE2})", grow=f"(0.5 + 0.7 * {EASE})", update=[("Particles.CameraOffset", "float", "80.0 * @S")],
      sort=8, **k)
    E(s, "Spurt", mat=m("MI_EM_Core"), t0=TFL, count=12, life=(0.28, 0.4), size=(70, 100), aspect=3.2, align="vel",
      pos="@O + float3(0, 0, 60) * @S", vel=f"normalize({RANDDIR} * float3(0.55, 0.55, 0.0) + float3(0, 0, 1.0)) * {E_rng((600, 1100))} * @S",
      drag=4.0, color=f"float4(@C.rgb, saturate((1.0 - @A) * 2.0))", grow="(1.0 - 0.4 * @A)", sort=7, **k)
    E(s, "FlashSmoke", mat=m("MI_EM_Smoke"), t0=TFL + 0.04, count=9, life=(0.7, 1.0), size=(170, 260), rot=True, spin=25.0,
      pos=f"@O + {RANDDIR} * 50.0 * @S + float3(0, 0, 140) * @S", vel=f"({RANDDIR} * 120.0 + float3(0, 0, {E_rng((150, 320))})) * @S",
      drag=1.5, color="float4(@C.rgb, 0.9 * saturate(@A * 7.0) * (1.0 - @A))", grow="(0.4 + 0.8 * sqrt(@A))", sort=4, **k)
    E(s, "FlashSparks", mat=m("MI_EM_Dot"), t0=TFL, count=34, life=(0.35, 0.8), size=(9, 15), aspect=3.0, align="vel",
      pos="@O + float3(0, 0, 80) * @S", vel=f"({RANDDIR_UP} + float3(0, 0, 0.3)) * {E_rng((500, 1300))} * @S", drag=2.5, gravity=800,
      color="float4(@C.rgb, saturate((1.0 - @A) * 2.0))", sort=7, **k)
    E(s, "Scorch", r="mesh", mesh=m("SM_EM_Strip"), mat=m("MI_EM_Scorch"), t0=TFL - 0.02, life=TEND - TFL, size="2.5 * @RAD / @S",
      pos="@O + float3(0, 0, 3)", orient=f"float4(0, 0, sin(0.5 * ({YAW} + 0.3927)), cos(0.5 * ({YAW} + 0.3927)))",
      color="float4(@C.rgb, saturate(@AGE * 20.0) * (1.0 - @A * @A))", sort=1, **k)
    E(s, "FlashLight", r="light", t0=TFL, life=0.35, size="3.2 * @RAD / @S", pos="@O + float3(0, 0, 150) * @S", hq=True,
      color=f"float4(@C.rgb * 18.0 * {FADE2}, 1.0)", **k)
