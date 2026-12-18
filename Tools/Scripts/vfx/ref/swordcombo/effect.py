"""NS_CrimsonSlashCombo: six drawn crescent sword slashes on different planes -> jump -> big vertical finisher crescent.

Each slash = one arc-strip mesh particle whose material draws the stroke along U (head runs out in ~0.07 s), then the
tail catches up and the shape erodes through noise from the tips inward. One texture carries three layers:
R hot magenta rim, G dark crimson body (alpha-blended contrast layer), B faint ghost wash.
"""
import math, os, sys
from refkit import *
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import master, qmul

KEY = "swordcombo"
NAME = "NS_CrimsonSlashCombo"
T = [0.05, 0.38, 0.70, 1.02, 1.34, 1.64]       # six slashes
TJ, TF = 1.86, 2.12                             # jump, finisher
MOMENTS = [0.09, 0.45, 0.80, 1.22, 3.30, 1.41, 1.72, 2.20, 2.45]   # pad 5 is hidden by the harness sphere: park a throwaway end time there
SPACING = 1600
MM = f"{KEY}/M_SC_FX"
CRIMSON = (1.0, 0.03, 0.42)                    # magenta rim; body / ground hues are rotated from it


def assets():
    import_private(KEY)
    master(KEY, "M_SC_FX")

    def mi(n, tex=None, **k):
        mi_private(KEY, n, MM, k, {"Tex": f"{KEY}/{tex}"} if tex else None)
    arc = dict(Mode=1, HeadEnd=1.0, ErSoft=0.2, ErU=5, ErV=0.6, HotPower=3, HotSat=0.45, RampLo=0.05, RampHi=0.55,
               WashWhite=0.7, DepthFade=5)
    mi("MI_Arc", "T_SC_Crescent", SweepT=0.17, Tail=0.84, Catch=0.75, CatchStart=0.25, Intensity=1.2, HotCore=0.9,
       HueShift=0.25, Opac=0.9, BodyHue=0.18, BodyK=0.32, BodyIn=0.06, BodyVS=2.8, BodyOpac=1.0, HeatHue=0.6, HeatK=0.75, WashK=0.4, WashOpac=0.13,
       ErStart=0.3, ErTips=0.35, **arc)
    mi("MI_ArcB", "T_SC_CrescentB", SweepT=0.2, Tail=0.7, Catch=0.8, CatchStart=0.2, Intensity=0.75, HotCore=0.3,
       HueShift=0.15, Opac=0.5, BodyHue=0.18, BodyK=0.22, BodyIn=0.15, BodyOpac=0.4, WashK=0.1, WashOpac=0.06, ErStart=0.25, ErTips=0.4, **arc)
    mi("MI_Fin", "T_SC_Finisher", SweepT=0.2, Tail=0.86, Catch=0.7, CatchStart=0.35, Intensity=1.1, HotCore=0.7,
       HueShift=0.3, Opac=0.9, BodyHue=0.26, BodyK=0.36, BodyIn=0.05, BodyVS=2.6, BodyOpac=1.0, HeatHue=0.6, HeatK=0.6, WashK=0.3, WashOpac=0.12,
       ErStart=0.2, ErTips=0.6, **arc)
    mi("MI_Flash", "T_SC_Flash", Intensity=1.1, HotCore=0.5, HotPower=2.5, HotSat=0.7, HueShift=-0.95, SecGain=1.0,
       RampLo=0.5, RampHi=1.4, Opac=0.25, ErStart=0.4, ErSoft=0.3, ErU=2, ErV=2, DepthFade=1)
    mi("MI_Glint", "T_SC_Glint", Intensity=1.6, HotCore=1.0, HotPower=3, HotSat=0.4, HueShift=-0.3, RampHi=0.6, Opac=0.4, DepthFade=20)
    mi("MI_Spark", "T_SC_Comet", Intensity=2.0, HotCore=0.8, HotPower=3, HotSat=0.5, HueShift=-0.3, RampHi=0.7, Opac=0.4, DepthFade=5)
    mi("MI_Dust", "T_SC_Puff", Intensity=0.6, HotCore=0.0, RampLo=-1, RampHi=-0.5, Opac=0.6, Warp=0.12, NU=1.3, NV=1.3,
       ErStart=0.15, ErSoft=0.35, ErU=2, ErV=2, DepthFade=30)
    mi("MI_Haze", "T_SC_Puff", Intensity=0.3, HotCore=0.0, HueShift=-0.6, SecGain=1.0, RampLo=0.6, RampHi=1.5, Opac=0.05,
       Warp=0.15, ErStart=0.3, ErSoft=0.4, ErU=1.5, ErV=1.5, DepthFade=40)
    mi("MI_DustRing", "T_SC_DustRing", Intensity=0.6, HotCore=0.0, RampLo=-1, RampHi=-0.5, Opac=0.55, Warp=0.06, NU=2, NV=2,
       ErStart=0.2, ErSoft=0.35, ErU=3, ErV=3, DepthFade=8)


# ------------------------------------------------------------------ slash planes
def qa(ax, deg):
    h = math.radians(deg) / 2
    v = [0, 0, 0, math.cos(h)]
    v["xyz".index(ax)] = math.sin(h)
    return tuple(v)


def plane(tilt, yaw, start):
    """Arc strip lies in XY and runs CCW from +X: turn it by `start` in its plane, tilt about X, then yaw."""
    return qmul(qa("z", yaw), qmul(qa("x", tilt), qa("z", start)))


def rot(q, p):
    r = qmul(qmul(q, (p[0], p[1], p[2], 0)), (-q[0], -q[1], -q[2], q[3]))
    return r[:3]


SPAN = 250.0


def arc_pt(q, u, r, my=1.0):
    a = math.radians(SPAN * u)
    return rot(q, (r * math.cos(a), my * r * math.sin(a), 0.0))


R, H = 180.0, 110.0
# (tilt, yaw, start, mirror, radius scale, centre z) -- found with a small search so each head ends where the reference does
SL = [(62, 25, 60, 1, 1.0, H), (10, 0, 225, -1, 1.12, 70.0), (-58, -20, 295, -1, 1.0, H),
      (90, 10, 175, 1, 0.95, H + 10), (48, 150, 20, 1, 1.08, H + 15), (-6, 0, 155, 1, 1.15, 85.0)]
QS = [plane(t, y, s) for (t, y, s, _, _, _) in SL]
HEADS = [tuple(c + (0, 0, z)[i] for i, c in enumerate(arc_pt(q, 1.0, R * k * 0.95, my))) for q, (_, _, _, my, k, z) in zip(QS, SL)]
RF = R * 1.6
QF = plane(90, 0, 225)
FX = 70.0                                       # finisher centre sits this far in front of the hero
YAW = "atan2(Engine.Owner.SystemXAxis.y, Engine.Owner.SystemXAxis.x)"
EI = "(" + " + ".join(f"step({(a + b) / 2:.3f}, @EA)" for a, b in zip(T, T[1:])) + ")"
IDX = [("Particles.KWI", "float", EI)]


def pk(vals, i="Particles.KWI"):
    s = f"{vals[0]:.5f}"
    for k in range(1, len(vals)):
        s += f" + {vals[k] - vals[k - 1]:.5f} * step({k - 0.5}, {i})"
    return f"({s})"


def rot_yaw_e(x, y, z):
    return f"(float3(cos({YAW}) * {x} - sin({YAW}) * {y}, sin({YAW}) * {x} + cos({YAW}) * {y}, {z}) * @S)"


def rot_yaw(p):
    return rot_yaw_e(f"{p[0]:.1f}", f"{p[1]:.1f}", f"{p[2]:.1f}")


def yaw_q(qx, qy, qz, qw, extra=0.0):
    c, s = f"cos(0.5 * ({YAW} + {extra}))", f"sin(0.5 * ({YAW} + {extra}))"
    return f"float4({c} * {qx} - {s} * {qy}, {c} * {qy} + {s} * {qx}, {c} * {qz} + {s} * {qw}, {c} * {qw} - {s} * {qz})"


def orient_pick(extra=0.0):
    return yaw_q(*[pk([q[j] for q in QS]) for j in range(4)], extra=extra)


MIRROR = pk([float(m) for (_, _, _, m, _, _) in SL])
RSCALE = pk([k for (_, _, _, _, k, _) in SL])
CEN_I = f"(@O + float3(0, 0, {pk([z for (*_, z) in SL], EI)}) * @S)"     # spawn-time centre of the current slash
HEAD_I = rot_yaw_e(*[pk([h[j] for h in HEADS], EI) for j in range(3)])
FOOT_I = rot_yaw_e(*[pk([h[j] * 0.45 for h in HEADS], EI) for j in range(2)], "3.0")
SPH = "normalize(float3(@M - 0.5, @R - 0.5, @Q - 0.5) + float3(0.001, 0, 0))"


@system(NAME, 2.9, color=CRIMSON, bounds=(900, 900, 800))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    m = lambda n: f"{KEY}/{n}"
    hits = lambda n, d=0.0: [(n, t + d) for t in T]
    D = 0.06                                     # head reaches the end of the arc ~0.07 s after birth
    # ------------------------------------------------ six crescents
    E(s, "Arc", r="mesh", mesh=m("SM_SC_Arc"), mat=m("MI_Arc"), bursts=hits(1), life=0.42, size=2 * R, spawn=IDX, pos=CEN_I,
      orient=orient_pick(), axes=f"float3({RSCALE}, {RSCALE} * {MIRROR}, {RSCALE})", grow=f"(0.94 + 0.08 * {EASE})",
      color=col(1.0, "1.0"), sort=6, **k)
    E(s, "ArcB", r="mesh", mesh=m("SM_SC_Arc"), mat=m("MI_ArcB"), bursts=hits(1, 0.03), life=0.36, size=2 * R * 0.84, spawn=IDX,
      pos=f"{CEN_I} + float3(0, 0, 12) * @S", orient=orient_pick(0.22), axes=f"float3({RSCALE}, {RSCALE} * {MIRROR}, {RSCALE})",
      grow=f"(0.92 + 0.1 * {EASE})", color=col(0.9, "1.0"), sort=5, **k)
    # ------------------------------------------------ per-hit contact: ground flash, glint, sparks, dust, haze
    E(s, "GroundFlash", r="mesh", mesh=PLANE, mat=m("MI_Flash"), bursts=hits(1, D - 0.01), life=0.24, size=(300, 360),
      pos=f"@O + {FOOT_I}", rot=True, color=col(1.0, FADE2), grow=f"(0.55 + 0.5 * {EASE})", sort=2, **k)
    E(s, "Glint", mat=m("MI_Glint"), bursts=hits(1, D), life=0.12, size=(130, 170), rot=True, pos=f"@O + {HEAD_I}",
      color=col(1.0, FADE2), grow=f"(0.6 + 0.5 * {EASE})", update=[("Particles.CameraOffset", "float", "40.0 * @S")], sort=8, **k)
    E(s, "Sparks", mat=m("MI_Spark"), bursts=hits(16, D), life=(0.22, 0.55), size=(6, 11), aspect=3.5, align="vel",
      pos=f"@O + {HEAD_I}", vel=f"({SPH} + float3(0, 0, 0.45)) * {E_rng((250, 900))} * @S", drag=3.0, gravity=500,
      color=col(1.0, "saturate((1.0 - @A) * 2.0)"), sort=7, **k)
    E(s, "Motes", mat=m("MI_Glint"), bursts=hits(10, D + 0.02), life=(0.7, 1.3), size=(8, 16), rot=True,
      pos=f"@O + {FOOT_I} + float3((@R - 0.5) * 160.0, (@Q - 0.5) * 160.0, 20.0 + 140.0 * @M) * @S",
      vel=f"float3(0, 0, {E_rng((20, 70))}) * @S", curl=(120, 0.02), drag=1.0, color=col(0.9, "saturate(@A * 8.0) * (1.0 - @A)"), sort=7, **k)
    E(s, "Dust", mat=m("MI_Dust"), bursts=hits(4, D), life=(0.6, 0.9), size=(140, 220), rot=True, spin=25.0,
      pos=f"@O + {FOOT_I} + {RINGDIR} * 60.0 * @S + float3(0, 0, 30) * @S",
      vel=f"({RINGDIR} * {E_rng((120, 260))} + float3(0, 0, 50)) * @S", drag=2.5,
      color="float4(lerp(float3(0.16, 0.14, 0.19), @C.rgb * 0.18, 0.35), 0.75 * saturate(@A * 6.0) * (1.0 - @A))",
      grow="(0.5 + 0.7 * sqrt(@A))", sort=1, **k)
    E(s, "Haze", mat=m("MI_Haze"), bursts=hits(1, D), life=0.7, size=(380, 460), rot=True, spin=15.0,
      pos=f"@O + float3(0, 0, 60) * @S + {HEAD_I} * 0.6", color=col(1.0, "saturate(@A * 5.0) * (1.0 - @A)"),
      grow="(0.7 + 0.4 * @A)", sort=0, **k)
    E(s, "HitLight", r="light", bursts=hits(1, D), life=0.2, size=520, pos=f"@O + {FOOT_I} + float3(0, 0, 90) * @S", hq=True,
      color=f"float4(@C.rgb * float3(0.55, 1.0, 1.3) * 7.0 * {FADE2}, 1.0)", **k)
    # ------------------------------------------------ jump: streaks rise from the ground, small pulse
    E(s, "JumpStreaks", mat=m("MI_Spark"), t0=TJ, count=10, life=(0.18, 0.3), size=(10, 18), aspect=9.0, align="vel",
      pos=f"@O + float3((@R - 0.5) * 90.0, (@Q - 0.5) * 90.0, 10.0) * @S", vel=f"float3(0, 0, {E_rng((900, 1500))}) * @S", drag=3.0,
      color=col(1.0, FADE), sort=6, **k)
    E(s, "JumpPulse", r="mesh", mesh=PLANE, mat=m("MI_Flash"), t0=TJ, life=0.2, size=260, pos="@O + float3(0, 0, 3)", rot=True,
      color=col(0.8, FADE2), grow=f"(0.4 + 0.6 * {EASE})", sort=2, **k)
    # ------------------------------------------------ finisher: big vertical crescent in front, dust wave
    CF = f"(@O + {rot_yaw((FX, 0, RF * 0.95))})"
    FB = f"(@O + {rot_yaw((FX, 0, 0))})"
    QFX = yaw_q(*[f"{v:.5f}" for v in QF])
    E(s, "FinArc", r="mesh", mesh=m("SM_SC_Arc"), mat=m("MI_Fin"), t0=TF, life=0.56, size=2 * RF, pos=CF, orient=QFX,
      grow=f"(0.95 + 0.06 * {EASE})", color=col(1.0, "1.0"), sort=6, **k)
    E(s, "FinArcB", r="mesh", mesh=m("SM_SC_Arc"), mat=m("MI_ArcB"), t0=TF + 0.035, life=0.45, size=2 * RF * 0.86, pos=f"{CF} - float3(0, 0, 20) * @S",
      orient=yaw_q(*[f"{v:.5f}" for v in plane(90, 14, 225)]), grow=f"(0.93 + 0.08 * {EASE})", color=col(0.9, "1.0"), sort=5, **k)
    E(s, "FinFlash", r="mesh", mesh=PLANE, mat=m("MI_Flash"), t0=TF + 0.02, life=0.32, size=720, pos=f"{FB} + float3(0, 0, 3)", rot=True,
      color=col(1.0, FADE2), grow=f"(0.5 + 0.55 * {EASE})", sort=2, **k)
    E(s, "FinGlint", mat=m("MI_Glint"), t0=TF + 0.02, count=1, life=0.16, size=300, rot=True, pos=f"{FB} + float3(0, 0, 30) * @S",
      color=col(1.0, FADE2), grow=f"(0.6 + 0.5 * {EASE})", update=[("Particles.CameraOffset", "float", "80.0 * @S")], sort=8, **k)
    E(s, "DustWave", r="mesh", mesh=PLANE, mat=m("MI_DustRing"), t0=TF + 0.04, life=0.9, size=1300, pos=f"{FB} + float3(0, 0, 6)", rot=True,
      color="float4(lerp(float3(0.07, 0.06, 0.08), @C.rgb * 0.08, 0.3), 0.7 * (1.0 - @A))", grow=f"(0.2 + 0.8 * {EASE})", sort=1, **k)
    E(s, "DustRoll", mat=m("MI_Dust"), t0=TF + 0.04, count=16, life=(0.7, 1.1), size=(160, 260), rot=True, spin=30.0,
      pos=f"{FB} + {RINGDIR} * 80.0 * @S + float3(0, 0, 35) * @S", vel=f"({RINGDIR} * {E_rng((380, 620))} + float3(0, 0, 40)) * @S", drag=2.2,
      color="float4(lerp(float3(0.16, 0.14, 0.19), @C.rgb * 0.18, 0.35), 0.7 * saturate(@A * 6.0) * (1.0 - @A))",
      grow="(0.5 + 0.8 * sqrt(@A))", sort=1, **k)
    E(s, "FinSparks", mat=m("MI_Spark"), t0=TF + 0.03, count=36, life=(0.3, 0.8), size=(7, 13), aspect=3.5, align="vel",
      pos=f"{FB} + float3(0, 0, 20) * @S", vel=f"({SPH} * float3(1, 1, 0.4) + float3(0, 0, 0.55)) * {E_rng((300, 1300))} * @S", drag=2.5, gravity=600,
      color=col(1.0, "saturate((1.0 - @A) * 2.0)"), sort=7, **k)
    E(s, "FinEmbers", mat=m("MI_Glint"), t0=TF + 0.1, count=18, life=(0.9, 1.5), size=(8, 15), rot=True,
      pos=f"{CF} + float3((@R - 0.5) * 120.0, (@Q - 0.5) * 120.0, (@M - 0.5) * 2.0 * {RF}) * @S",
      vel=f"float3(0, 0, {E_rng((15, 60))}) * @S", curl=(140, 0.02), drag=1.0, color=col(0.9, "saturate(@A * 8.0) * (1.0 - @A)"), sort=7, **k)
    E(s, "FinLight", r="light", t0=TF + 0.02, life=0.35, size=1000, pos=f"{FB} + float3(0, 0, 120) * @S", hq=True,
      color=f"float4(@C.rgb * float3(0.55, 1.0, 1.3) * 12.0 * {FADE2}, 1.0)", **k)
