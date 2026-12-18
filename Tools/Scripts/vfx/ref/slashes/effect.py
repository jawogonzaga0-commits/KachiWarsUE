"""NS_VioletSlashes: three tilted arc cuts with star contacts -> flat finisher crescent -> delayed echo of straight needle cuts."""
import math, os, sys
from refkit import *
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import master, yaw_mul, qmul

KEY = "slashes"
NAME = "NS_VioletSlashes"
MOMENTS = [0.07, 0.14, 0.45, 0.80, 1.13, 1.19, 1.42, 1.84, 1.98]
SPACING = 1600
G = "T_KW_Glow"
MM = f"{KEY}/M_VS_FX"
T1, T2, T3, TF, TE = 0.0, 0.35, 0.70, 1.08, 1.78      # three hits, finisher, echo


def assets():
    import_private(KEY)
    master(KEY, "M_VS_FX")
    def mi(n, tex=None, **k):
        mi_private(KEY, n, MM, k, {"Tex": tex} if tex else None)
    t = lambda n: f"{KEY}/T_VS_{n}"
    B = -0.38     # violet -> blue undertone
    mi("MI_Arc", t("Slash"), Mode=1, SweepT=0.30, HeadEnd=1.0, Tail=0.85, Catch=0.75, CatchStart=0.25, Intensity=2.0, HotCore=1.3, HotPower=3,
       HueShift=B, RampLo=0.05, RampHi=0.5, Opac=0.8, ErStart=0.35, ErSoft=0.2, ErU=5, ErV=0.4, DepthFade=5)
    mi("MI_Wash", t("Wash"), Mode=1, SweepT=0.34, HeadEnd=0.98, Tail=0.8, Catch=0.5, CatchStart=0.3, Intensity=1.15, HotCore=0.0, HotPower=4,
       HueShift=B, RampLo=0.1, RampHi=0.9, Opac=0.95, ErStart=0.2, ErSoft=0.2, ErU=6, ErV=0.6, DepthFade=5)
    mi("MI_Crescent", t("Crescent"), Mode=1, SweepT=0.20, HeadEnd=1.0, Tail=0.95, Catch=0.8, CatchStart=0.3, Intensity=2.0, HotCore=1.4, HotPower=3.5,
       HueShift=B, RampLo=0.1, RampHi=0.75, Opac=0.9, ErStart=0.38, ErSoft=0.2, ErU=6, ErV=0.6, DepthFade=5)
    mi("MI_Smoke", t("SmokeArc"), Mode=1, SweepT=0.30, HeadEnd=1.0, Tail=0.95, Catch=0.4, CatchStart=0.35, Intensity=1.0, HotCore=0, Opac=1.0,
       RampLo=-1, RampHi=-0.5, ErStart=0.12, ErSoft=0.35, ErU=5, ErV=0.9, Warp=0.10, DepthFade=15)
    mi("MI_Star", t("Star"), Intensity=2.0, HotCore=2.2, HotPower=3, HueShift=-0.2, RampHi=0.5, Opac=0.5, DepthFade=40)
    mi("MI_StarB", t("StarB"), Intensity=0.9, HotCore=0.0, HueShift=-0.45, SecGain=1.1, RampLo=0.9, RampHi=1.1, Opac=0.5, ErStart=0.3, ErU=1.5, ErV=1.5, DepthFade=40)
    mi("MI_Glow", G, Intensity=0.8, HotCore=0.0, HueShift=B, RampHi=0.9, Opac=0.1, DepthFade=40)
    mi("MI_Comet", t("Comet"), Intensity=3.0, HotCore=1.4, HotPower=3, HueShift=B * 0.6, RampHi=0.8, Opac=0.5, DepthFade=5)
    mi("MI_Needle", None, Mode=2, SweepT=0.22, HeadEnd=1.0, Tail=1.0, Catch=0.45, CatchStart=0.45, HeadSoft=0.12, TailPow=0.3, FacePow=3.0,
       Intensity=2.2, HotCore=2.6, HotPower=3, HueShift=-0.25, RampHi=0.6, Opac=0.45, ErStart=0.5, ErSoft=0.3, ErU=0, ErV=1.2, DepthFade=25)


# Arc planes: (tilt about X, tilt about Y, start yaw) in degrees. Arc runs counter-clockwise from its start.
def q_axis(ax, deg):
    h = math.radians(deg) / 2
    v = [0, 0, 0, math.cos(h)]
    v["xyz".index(ax)] = math.sin(h)
    return tuple(v)


def plane(rx, ry, start):
    return qmul(q_axis("y", ry), qmul(q_axis("x", rx), q_axis("z", start)))


def head_pos(q, r, u=1.0, span=320, sx=1.0, sy=1.0):
    """Where the arc ends (contact point), in the owner's frame."""
    a = math.radians(span * u)
    x, y, z, w = qmul(qmul(q, (r * sx * math.cos(a), r * sy * math.sin(a), 0, 0)), (-q[0], -q[1], -q[2], q[3]))
    return x, y, z


Q1, Q2, Q3 = plane(-20, -16, -130), plane(-54, 18, 60), plane(-8, 27, 170)
QF = plane(4, -3, -75)
YAW = "atan2(Engine.Owner.SystemXAxis.y, Engine.Owner.SystemXAxis.x)"
IDX = [("Particles.KWI", "float", f"step({(T1 + T2) / 2}, @EA) + step({(T2 + T3) / 2}, @EA)")]
R, RF = 250.0, 440.0
H = 115.0


def pick3(a, b, c, i="Particles.KWI"):
    return f"lerp(lerp({a}, {b}, saturate({i})), {c}, saturate({i} - 1.0))"


def rot_yaw(p):
    x, y, z = p
    return f"(float3(cos({YAW}) * {x:.1f} - sin({YAW}) * {y:.1f}, sin({YAW}) * {x:.1f} + cos({YAW}) * {y:.1f}, {z:.1f}) * @S)"


EI = f"(step({(T1 + T2) / 2}, @EA) + step({(T2 + T3) / 2}, @EA))"
HIT = pick3(*[rot_yaw(head_pos(q, R * 0.95, sx=1.2, sy=0.82)) for q in (Q1, Q2, Q3)], i=EI)
HITF = rot_yaw(head_pos(QF, RF * 0.95))
SPH = "normalize(float3(@M - 0.5, @R - 0.5, @Q - 0.5) + float3(0.001, 0, 0))"


@system(NAME, 2.6, color=(0.42, 0.10, 1.0), bounds=(900, 900, 800))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    m = lambda n: f"{KEY}/{n}"
    CEN = f"(@O + float3(0, 0, {H}) * @S)"
    OQ = pick3(*[yaw_mul(YAW, q) for q in (Q1, Q2, Q3)])
    hits = lambda n, d=0.0: [(n, T1 + d), (n, T2 + d), (n, T3 + d)]
    # ------------------------------------------------ three arcs
    E(s, "Arc", r="mesh", mesh=m("SM_VS_Arc"), mat=m("MI_Arc"), bursts=hits(1), life=0.36, size=2 * R, spawn=IDX, pos=CEN, orient=OQ, axes="float3(1.2, 0.82, 1.0)",
      grow="(0.94 + 0.08 * @A)", color=col(1.0, "1.0"), sort=6, **k)
    E(s, "ArcWash", r="mesh", mesh=m("SM_VS_Arc"), mat=m("MI_Wash"), bursts=hits(1, 0.015), life=0.42, size=2 * R * 1.04, spawn=IDX, axes="float3(1.2, 0.82, 1.0)",
      pos=f"{CEN} - float3(0, 0, 8)", orient=OQ, grow="(0.96 + 0.08 * @A)", color=col(0.9, "0.9"), sort=4, **k)
    E(s, "ArcInner", r="mesh", mesh=m("SM_VS_Arc"), mat=m("MI_Arc"), bursts=hits(1, 0.02), life=0.32, size=2 * R * 0.88, spawn=IDX, pos=CEN, orient=OQ,
      axes="float3(1.2, 0.82, 1.0)", grow="(0.95 + 0.06 * @A)", color=col(0.8, "0.85"), sort=5, **k)
    OQ2 = pick3(*[yaw_mul(YAW, q) for q in (plane(34, 22, -40), plane(-12, -34, 150), plane(-48, 12, 20))])
    E(s, "ArcThin", r="mesh", mesh=m("SM_VS_Arc"), mat=m("MI_Arc"), bursts=hits(1, 0.05), life=0.30, size=1.35 * R, spawn=IDX, pos=CEN, orient=OQ2,
      grow="(0.9 + 0.25 * @A)", color=col(0.85, "0.9"), sort=5, **k)
    # ------------------------------------------------ contacts (arc reaches its end about 0.07 s after birth)
    D = 0.06
    E(s, "StarBlue", mat=m("MI_StarB"), bursts=hits(1, D), life=0.18, size=(330, 400), rot=True, pos=f"{CEN} + {HIT}",
      color=col(1.0, "1.0 - @A * @A"), grow=f"(0.45 + 0.6 * {EASE})", update=[("Particles.CameraOffset", "float", "70.0 * @S")], sort=5, **k)
    E(s, "Star", mat=m("MI_Star"), bursts=hits(1, D), life=0.13, size=(300, 350), rot=True, pos=f"{CEN} + {HIT}",
      color=col(1.0, "1.0 - @A * @A"), grow=f"(0.5 + 0.5 * {EASE})", update=[("Particles.CameraOffset", "float", "80.0 * @S")], sort=8, **k)
    E(s, "Spikes", mat=m("MI_Comet"), bursts=hits(6, D), life=(0.14, 0.26), size=(12, 20), aspect=7.0, align="vel", pos=f"{CEN} + {HIT} + {SPH} * 30.0 * @S",
      vel=f"{SPH} * {E_rng((500, 1100))} * @S", drag=4.0, color=col(1.0, FADE), sort=7, **k)
    E(s, "Sparks", mat=m("MI_Comet"), bursts=hits(14, D), life=(0.25, 0.6), size=(7, 13), aspect=2.8, align="vel", pos=f"{CEN} + {HIT}",
      vel=f"{SPH} * {E_rng((150, 700))} * @S", drag=3.0, gravity=500, color=col(1.1, "saturate((1.0 - @A) * 2.0)"), sort=7, **k)
    # ------------------------------------------------ finisher
    LOW = f"(@O + float3(0, 0, 55) * @S)"
    QFX = yaw_mul(YAW, QF)
    E(s, "SmokeLow", r="mesh", mesh=m("SM_VS_Arc"), mat=m("MI_Smoke"), t0=TF + 0.03, life=0.75, size=2 * RF * 1.10, pos=f"@O + float3(0, 0, 25) * @S",
      orient=QFX, grow=f"(0.95 + 0.12 * {EASE})", color="float4(0.21, 0.185, 0.165, 0.6)", sort=1, **k)
    E(s, "SmokeHigh", r="mesh", mesh=m("SM_VS_Arc"), mat=m("MI_Smoke"), t0=TF + 0.02, life=0.65, size=520, pos=f"@O + float3(0, 0, 150) * @S",
      orient=yaw_mul(YAW, plane(80, 10, -80)), grow=f"(0.9 + 0.2 * {EASE})", color="float4(0.26, 0.25, 0.25, 0.38)", sort=1, **k)
    E(s, "CrescentWash", r="mesh", mesh=m("SM_VS_Crescent"), mat=m("MI_Wash"), t0=TF + 0.015, life=0.55, size=2 * RF * 1.0, pos=f"{LOW} - float3(0, 0, 10)",
      orient=QFX, color=col(0.9, "0.9"), sort=3, **k)
    E(s, "Crescent", r="mesh", mesh=m("SM_VS_Crescent"), mat=m("MI_Crescent"), t0=TF, life=0.50, size=2 * RF, pos=LOW, orient=QFX,
      grow="(0.96 + 0.05 * @A)", color=col(1.0, "1.0"), sort=6, **k)
    DF_ = rot_yaw((0.80, -0.60, 0.05))
    E(s, "SpeedLines", mat=m("MI_Comet"), bursts=[(8, TF + 0.02), (6, TF + 0.06)], life=(0.10, 0.2), size=(9, 18), aspect=16.0, align="vel",
      pos=f"@O + float3((@R - 0.5) * 420.0, (@Q - 0.5) * 420.0, 40.0 + 140.0 * @M) * @S", vel=f"{DF_} * 1500.0", color=colmix(1.0, 0.35, FADE), sort=5, **k)
    E(s, "BigStarBlue", mat=m("MI_StarB"), t0=TF + 0.05, count=2, life=(0.22, 0.30), size=(820, 1000), rot=True, pos=f"{LOW} + {HITF}",
      color=col(1.0, "1.0 - @A * @A"), grow=f"(0.45 + 0.6 * {EASE})", update=[("Particles.CameraOffset", "float", "320.0 * @S")], sort=7, **k)
    E(s, "BigStar", mat=m("MI_Star"), t0=TF + 0.05, count=2, life=(0.13, 0.18), size=(700, 880), rot=True, pos=f"{LOW} + {HITF}",
      color=col(0.75, "1.0 - @A * @A"), grow=f"(0.5 + 0.5 * {EASE})", update=[("Particles.CameraOffset", "float", "330.0 * @S")], sort=9, **k)
    E(s, "BigSpikes", mat=m("MI_Comet"), t0=TF + 0.05, count=20, life=(0.18, 0.34), size=(14, 24), aspect=12.0, align="vel",
      pos=f"{LOW} + {HITF} + {SPH} * 60.0 * @S", vel=f"{SPH} * {E_rng((1100, 2400))} * @S", drag=4.5, color=col(1.0, FADE), sort=8, **k)
    E(s, "BigSparks", mat=m("MI_Comet"), t0=TF + 0.06, count=36, life=(0.35, 0.9), size=(8, 15), aspect=2.8, align="vel",
      pos=f"{LOW} + {HITF}", vel=f"({SPH} + float3(0, 0, 0.35)) * {E_rng((200, 1200))} * @S", drag=2.5, gravity=600, color=col(1.1, "saturate((1.0 - @A) * 2.0)"), sort=7, **k)
    E(s, "GroundGlow", r="mesh", mesh=PLANE, mat=m("MI_Glow"), t0=TF + 0.04, life=0.4, size=820, pos=f"@O + float3(0, 0, 4) + {HITF} * 0.7",
      color=col(0.6, FADE2), sort=0, **k)
    # ------------------------------------------------ echo: straight cuts all round at once
    EPOS = f"@O + float3(cos(@M * @TAU) * (90.0 + 430.0 * @Q), sin(@M * @TAU) * (90.0 + 430.0 * @Q), 60.0 + 190.0 * @R) * @S"
    # long diagonals: random yaw, pitch within +-35 degrees (mesh axis X), so from the game camera they cross the frame
    EY, EP = "(frac(@R * 7.31 + @Q * 3.17) * 3.14159)", "((frac(@M * 5.73 + @R * 2.11) - 0.5) * 0.6)"
    PQ = f"float4(-sin({EY}) * sin({EP}), cos({EY}) * sin({EP}), sin({EY}) * cos({EP}), cos({EY}) * cos({EP}))"
    E(s, "Echo", r="mesh", mesh=m("SM_VS_Needle"), mat=m("MI_Needle"), bursts=[(6, TE), (5, TE + 0.035)], life=(0.20, 0.30), size=(650, 1200), pos=EPOS,
      orient=PQ, axes="float3(1, 0.03 * (1.0 - 0.8 * @A), 0.03 * (1.0 - 0.8 * @A))", grow="1.0", color=col(1.0, "1.0"), sort=6, **k)
    E(s, "EchoShards", mat=m("MI_Comet"), t0=TE + 0.14, count=22, life=(0.25, 0.5), size=(7, 13), aspect=4.0, align="vel", pos=EPOS,
      vel=f"{SPH} * {E_rng((60, 320))} * @S", drag=2.0, gravity=250, color=col(1.0, FADE), sort=6, **k)
    # ------------------------------------------------ lights
    E(s, "HitLight", r="light", bursts=hits(1, D), life=0.16, size=420, pos=f"{CEN} + {HIT}", hq=True, color=f"float4(@C.rgb * 10.0 * {FADE2}, 1.0)", **k)
    E(s, "FinLight", r="light", t0=TF + 0.04, life=0.3, size=950, pos=f"{LOW} + {HITF} * 0.7 + float3(0, 0, 80)", hq=True,
      color=f"float4(@C.rgb * 16.0 * {FADE2}, 1.0)", **k)
