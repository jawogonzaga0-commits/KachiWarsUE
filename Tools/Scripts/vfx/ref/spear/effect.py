"""NS_SpearLance: charge at the spear tip -> cross flare -> dark beat -> needle lance with coils -> flying streaks and embers."""
import math, os, sys
from refkit import *
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import master, yaw_mul, qmul

KEY = "spear"
NAME = "NS_SpearLance"
MOMENTS = [0.15, 0.38, 0.54, 0.64, 0.76, 0.80, 0.92, 1.02, 1.20]
SPACING = 1600
TARGET = (560, 480, 110)
G = "T_KW_Glow"
MM = f"{KEY}/M_SP_FX"


def assets():
    import_private(KEY)
    master(KEY, "M_SP_FX")
    def mi(n, tex=None, **k):
        mi_private(KEY, n, MM, k, {"Tex": tex} if tex else None)
    t = lambda n: f"{KEY}/T_SP_{n}"
    # charge
    mi("MI_Energy", t("Energy"), Mode=1, SweepT=0.75, HeadEnd=1.0, Tail=0.75, Catch=0.7, CatchStart=0.5, Intensity=2.4, HotCore=0.7,
       HotPower=4, HueShift=-0.32, RampHi=0.7, Opac=0.5, ErStart=0.55, Warp=0.12, NU=2, NV=0.6, Pan=0.5)
    mi("MI_Glow", G, Intensity=1.2, HotCore=0.0, HueShift=-0.35, RampHi=0.9, Opac=0.15, DepthFade=60)
    mi("MI_Bead", G, Intensity=1.2, HotCore=2.4, HotPower=3, HueShift=-0.3, RampHi=0.6, Opac=0.5, DepthFade=30)
    mi("MI_Cross", t("Cross"), Intensity=1.3, HotCore=2.6, HotPower=2, HueShift=-0.3, RampHi=0.5, Opac=0.3, DepthFade=10)
    mi("MI_Star", t("Star"), Intensity=1.1, HotCore=1.2, HotPower=3, HueShift=-0.3, Opac=0.3, DepthFade=10)
    # lance
    mi("MI_LanceCore", None, Mode=2, SweepT=0.001, HeadEnd=1.0, Tail=1.0, Catch=0.9, CatchStart=0.72, HeadSoft=0.02, TailPow=0.35, FacePow=1.6,
       Intensity=1.7, HotCore=2.2, HotPower=3.2, HueShift=-0.2, RampHi=0.7, Opac=1.0, NoiseMul=0.3, NU=4, NV=0.5, Pan=3,
       ErStart=0.7, ErU=3, ErV=0.7, DepthFade=5)
    mi("MI_LanceFlame", None, Mode=2, SweepT=0.001, HeadEnd=1.0, Tail=1.0, Catch=0.85, CatchStart=0.5, HeadSoft=0.1, TailPow=0.5, FacePow=3.2,
       Intensity=2.2, HotCore=0.0, HueShift=-0.28, RampLo=0.1, RampHi=0.7, Opac=0.5, NoiseMul=1.0, NU=8, NV=0.5, Pan=3.5,
       ErStart=0.35, ErU=4, ErV=0.6, DepthFade=15)
    mi("MI_Coil", None, Mode=2, SweepT=0.17, HeadEnd=1.0, Tail=1.0, Catch=0.35, CatchStart=0.4, HeadSoft=0.08, TailPow=0.5, FacePow=1.0,
       Intensity=2.4, HotCore=0.9, HotPower=3, HueShift=-0.22, RampHi=0.8, Opac=0.8, ErStart=0.22, ErSoft=0.12, ErU=0.0, ErV=1.6, DepthFade=5)
    mi("MI_Ground", t("Ground"), Intensity=0.55, HotCore=0.0, HueShift=-0.3, RampHi=0.9, Opac=0.1, ErStart=0.3, ErU=1, ErV=3, DepthFade=2)
    mi("MI_Comet", t("Comet"), Intensity=2.4, HotCore=0.9, HotPower=3.5, HotSat=0.55, HueShift=-0.30, RampHi=0.95, Opac=0.5, DepthFade=10)
    mi("MI_Ember", t("Comet"), Intensity=4.0, HotCore=0.8, HotPower=3, HueShift=-0.3, RampHi=0.9, Opac=0.3, DepthFade=5)
    # pale / dark
    mi("MI_Wind", t("Wind"), Mode=1, SweepT=0.4, HeadEnd=1.0, Tail=1.0, Catch=0.5, CatchStart=0.4, Intensity=1.0, HotCore=0, Opac=1.0,
       RampLo=-1, RampHi=-0.5, ErStart=0.12, ErSoft=0.45, ErU=4, ErV=0.9, Warp=0.12, DepthFade=30)
    mi_private(KEY, "MI_Smoke", "M_KW_FX_Trans", {"Intensity": 1, "Shade": 0.4, "Opacity": 0.75, "UseA": 1, "Grid": 4, "DepthFade": 60,
               "RandRot": 1, "Erode": 0.6, "UVScale": 1.15}, {"Tex": "T_KW_Smoke_4x4"})


# ---- expressions (HLSL). The lance lies horizontally at hand height from the system origin toward User.Target.
DX = "(@TGT - @O)"
YAW = f"atan2({DX}.y, {DX}.x)"
DIR = f"normalize(float3({DX}.xy, 0.0) + float3(0.001, 0, 0))"
SIDE = f"normalize(float3(-{DX}.y, {DX}.x, 0.0) + float3(0, 0.001, 0))"
LEN = f"length({DX}.xy)"
ORG = "(@O + float3(0, 0, 110.0) * @S)"
TIP = f"({ORG} + {DIR} * 75.0 * @S)"
SPH = "normalize(float3(@M - 0.5, @R - 0.5, @Q - 0.5) + float3(0.001, 0, 0))"
GREY = "float3(0.30, 0.285, 0.28)"
T = 0.70            # thrust


def along_quat(roll="0.0"):
    y, r = f"(0.5 * {YAW})", f"(0.5 * ({roll}))"
    return f"float4(sin({r}) * cos({y}), sin({r}) * sin({y}), cos({r}) * sin({y}), cos({r}) * cos({y}))"



def tilted(dyaw, roll):
    y, r = f"(0.5 * ({YAW} + {dyaw}))", f"(0.5 * ({roll}))"
    return f"float4(sin({r}) * cos({y}), sin({r}) * sin({y}), cos({r}) * sin({y}), cos({r}) * cos({y}))"


def qa(ax, deg):
    h = math.radians(deg) / 2
    v = [0, 0, 0, math.cos(h)]
    v["xyz".index(ax)] = math.sin(h)
    return tuple(v)


@system(NAME, 1.9, user=("Color", "Scale", "Target"), color=(1.0, 0.42, 0.08), bounds=(1700, 1700, 700))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    m = lambda n: f"{KEY}/{n}"
    msh = lambda n: f"{KEY}/{n}"
    RQ = "normalize(float4(@M - 0.5, @R - 0.5, @Q - 0.5, 0.3))"
    # ------------------------------------------------ charge 0 - 0.5
    E(s, "Strands", r="mesh", mesh=msh("SM_SP_Arc"), mat=m("MI_Energy"), bursts=[(3, 0.0), (3, 0.08), (3, 0.17), (3, 0.26)], life=(0.24, 0.30),
      size=(520, 720), pos=f"{ORG} + {DIR} * 35.0 * @S", orient=RQ, grow="(1.0 - 0.78 * @A * @A)", color=colmix(1.0, 0.0, "saturate(@A * 5.0)"), sort=4, **k)
    E(s, "Gather", mat=m("MI_Comet"), rate=46, t1=0.36, life=(0.14, 0.24), size=(9, 16), aspect=4.5, align="vel",
      pos=f"{TIP} + {SPH} * (130.0 + 110.0 * @Q) * @S", vel=f"{RANDDIR}", keep_pos=True,
      update=[("Particles.Position", "pos", f"lerp(@P0, {TIP}, @A * @A)"), ("Particles.Velocity", "vec3", f"normalize({TIP} - @P0) * 2.0")],
      color=col(1.0, "saturate(@A * 4.0)"), sort=4, **k)
    E(s, "Bead", mat=m("MI_Bead"), t0=0.04, life=0.50, size=300, pos=TIP, grow="(0.22 + 0.78 * @A) * (0.93 + 0.07 * sin(@AGE * 90.0))",
      color=col(1.0, "saturate(@A * 4.0)"), sort=7, **k)
    E(s, "Halo", mat=m("MI_Glow"), t0=0.0, life=0.54, size=720, pos=TIP, color=col(1.7, "sqrt(@A)"), sort=1, **k)
    E(s, "Cross", mat=m("MI_Cross"), t0=0.50, life=0.11, size=820, pos=TIP, grow="(0.65 + 0.35 * saturate(@A * 4.0))",
      color=col(1.0, "1.0 - @A * @A"), sort=9, **k)
    # ------------------------------------------------ dark beat: only a dying spark and a pale puff
    E(s, "Residue", mat=m("MI_Glow"), t0=0.57, life=0.16, size=70, pos=TIP, color=col(1.4, "1.0 - @A"), sort=3, **k)
    E(s, "Puff", mat=m("MI_Smoke"), t0=0.55, count=4, life=(0.5, 0.8), size=(90, 150), rot=True, pos=f"{TIP} + {SPH} * 35.0 * @S",
      vel=f"({SPH} * 90.0 - {DIR} * 60.0) * @S", drag=2.5, color="float4(0.08, 0.075, 0.07, 0.7 * saturate(@A * 6.0) * (1.0 - @A))",
      grow="(0.5 + 0.7 * sqrt(@A))", sort=0, **k)
    # ------------------------------------------------ thrust
    def body(n, mesh, mat, w, life, t0, rgb, sort, g="1.0", ln="1.0"):
        E(s, n, r="mesh", mesh=msh(mesh), mat=m(mat), t0=t0, life=life, size=100, pos=f"{ORG} + {DIR} * 45.0 * @S", orient=along_quat("@AGE * 14.0"),
          update=[("Particles.Scale", "vec3", f"float3({LEN} * 0.01 * {ln}, {w} * @S * ({g}), {w} * @S * ({g}))")], color=rgb, sort=sort, **k)
    SHOOT = "(0.22 + 0.78 * sin(1.5708 * saturate(@AGE / 0.075)))"
    body("LanceCore", "SM_SP_Needle", "MI_LanceCore", 1.3, 0.21, T, colmix(1.0, 0.0, "1.0"), 8, g="0.45 + 0.75 * sin(@A * 3.1) - 0.4 * @A", ln=SHOOT)
    body("LanceFlame", "SM_SP_Flame", "MI_LanceFlame", 2.5, 0.27, T, colmix(1.1, 0.0, "1.0"), 6, g="0.5 + 0.6 * sqrt(@A)", ln=f"1.04 * {SHOOT}")
    E(s, "Sleeve", mat=m("MI_Glow"), t0=T, life=0.24, size=230, align="vel", pos=f"{ORG} + {DIR} * (45.0 * @S + 0.5 * {LEN})", vel=f"{DIR} * 3.0",
      update=[("Particles.SpriteSize", "vec2", f"float2(440.0 * @S, {LEN} * 1.4 * {SHOOT})")], color=col(1.1, "1.0 - @A * @A"), sort=5, **k)
    # spiral rings born as the head passes: position follows the emitter clock
    fr = f"saturate((@EA - {T}) / 0.10)"
    for i, (me, w) in enumerate([("SM_SP_Coil", 2.1), ("SM_SP_CoilB", 2.7)]):
        E(s, f"Coils{i}", r="mesh", mesh=msh(me), mat=m("MI_Coil"), bursts=[(1, T + 0.0 + 0.02 * i), (1, T + 0.04 + 0.02 * i)],
          life=(0.36, 0.48), size=100, pos=f"{ORG} + {DIR} * (40.0 * @S + {LEN} * (0.12 + 0.62 * {fr}))", vel=f"{DIR} * 160.0 * @S",
          drag=3.0, orient=tilted("(@Q - 0.5) * 1.1", "@M * 6.2831 + @AGE * 5.0"),
          update=[("Particles.Scale", "vec3", f"float3(1.0 + 0.6 * @A, 0.55 + 0.9 * {EASE}, 0.55 + 0.9 * {EASE}) * {w} * @S * (0.85 + 0.45 * @R)")],
          color=colmix(1.0, 0.0, "1.0"), sort=7, **k)
    E(s, "Lines", mat=m("MI_Comet"), t0=T + 0.02, count=12, life=(0.10, 0.17), size=(8, 15), aspect=22.0, align="vel",
      pos=f"{ORG} + {DIR} * {LEN} * (0.1 + 0.45 * @R) + ({SIDE} * (@Q - 0.5) + float3(0, 0, @M - 0.5)) * 130.0 * @S", vel=f"{DIR} * 2400.0 * @S",
      color=colmix(1.0, 0.1, "1.0 - @A"), sort=5, **k)
    E(s, "GroundLight", r="mesh", mesh=PLANE, mat=m("MI_Ground"), t0=T + 0.02, life=0.42, size=100, pos=f"@O + float3(0, 0, 5) + {DIR} * (40.0 + 0.5 * {LEN})",
      orient=along_quat(), update=[("Particles.Scale", "vec3", f"float3({LEN} * 0.0135, 4.0 * @S, 1.0)")], color=col(2.2, "1.0 - @A"), sort=1, **k)
    # pale wind: one big ring round the axis behind the thrust, one ribbon sweeping beside the body
    E(s, "WindRing", r="mesh", mesh=msh("SM_SP_Arc"), mat=m("MI_Wind"), t0=T + 0.01, life=0.62, size=640, pos=f"{ORG} + {DIR} * 170.0 * @S",
      vel=f"{DIR} * 120.0 * @S", orient=yaw_mul(YAW, qmul(qa("z", 38), qmul(qa("y", 78), qa("z", 100)))), grow=f"(0.55 + 0.55 * {EASE})",
      color=f"float4({GREY}, 0.45)", sort=2, **k)
    E(s, "WindSide", r="mesh", mesh=msh("SM_SP_Arc"), mat=m("MI_Wind"), t0=T + 0.05, life=0.5, size=360, pos=f"{ORG} + {DIR} * 430.0 * @S",
      orient=yaw_mul(YAW, qmul(qa("z", -42), qmul(qa("y", 70), qa("z", 250)))), grow=f"(0.5 + 0.6 * {EASE})", color=f"float4({GREY}, 0.4)", sort=2, **k)
    # ------------------------------------------------ after: separate streaks, embers, tip burst
    E(s, "Streaks", mat=m("MI_Comet"), t0=T + 0.15, count=10, life=(0.34, 0.6), size=(22, 40), aspect=16.0, align="vel",
      pos=f"{ORG} + {DIR} * {LEN} * (0.3 + 0.85 * @R) + ({SIDE} * (@Q - 0.5) * 330.0 + float3(0, 0, (@M - 0.5) * 150.0)) * @S",
      vel=f"({DIR} * {E_rng((1300, 2300))} + {SIDE} * (@Q - 0.5) * 200.0) * @S", drag=1.2,
      color=col(1.0, "saturate((1.0 - @A) * 2.5)"), grow="(1.0 - 0.6 * @A)", sort=6, **k)
    E(s, "Embers", mat=m("MI_Ember"), t0=T + 0.12, count=26, life=(0.4, 0.95), size=(8, 15), aspect=2.6, align="vel",
      pos=f"{ORG} + {DIR} * {LEN} * @R + {SPH} * 40.0 * @S", vel=f"({DIR} * {E_rng((100, 700))} + {SPH} * {E_rng((120, 420))}) * @S", drag=2.5, gravity=220,
      color=col(1.0, "saturate((1.0 - @A) * 1.8)"), grow="(1.0 - 0.6 * @A)", sort=5, **k)
    E(s, "TipStar", mat=m("MI_Star"), t0=T + 0.08, life=0.12, size=260, rot=True, pos=f"{ORG} + {DIR} * ({LEN} + 25.0 * @S)", color=col(1.0, "1.0 - @A"),
      grow="(0.5 + 0.6 * @A)", sort=8, **k)
    E(s, "Trail", mat=m("MI_Smoke"), t0=T + 0.16, count=12, life=(0.45, 0.8), size=(120, 200), rot=True,
      pos=f"{ORG} + {DIR} * {LEN} * (0.1 + 0.85 * @R) + {SPH} * 30.0 * @S", vel=f"({DIR} * 220.0 + {SPH} * 60.0) * @S", drag=2.5,
      color="float4(lerp(float3(0.045, 0.04, 0.04), @C.rgb * 0.08, 0.4), 0.8 * saturate(@A * 8.0) * (1.0 - @A))", grow="(0.5 + 0.8 * sqrt(@A))", sort=0, **k)
    # lights
    E(s, "ChargeLight", r="light", t0=0.0, life=0.56, size=420, pos=TIP, hq=True, color="float4(@C.rgb * @C.rgb * 5.0 * @A * @A, 1.0)", **k)
    E(s, "ThrustLight", r="light", t0=T, life=0.26, size=750, pos=f"{ORG} + {DIR} * 0.5 * {LEN}", hq=True,
      color="float4(@C.rgb * @C.rgb * 14.0 * (1.0 - @A), 1.0)", **k)
