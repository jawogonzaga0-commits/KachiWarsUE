"""NS_AzureSanctum (azure, F Azure Sanctum; anchor Caster, User.Radius 720).

Eight tall translucent light-swords drop out of the sky and plunge into the ground one after another around the edge
(clockwise from the hero's facing), each landing with a holy star burst, a dark dust kick and a gold glint at the hilt.
Every landing draws a light line on the ground to the previous sword, so the swords end up chained into an octagon.
Then a faint dome of hexagonal light panels raises band by band from the ground, holds with a slow scan shimmer,
and switches off panel by panel while the swords erode.

Layers: Swords (crossed cards: bright edges, dark-blue translucent body, gold hilt) / FallTrail / ImpactStar /
ImpactDust / ImpactGold / HiltGlint / Lines / Dome / Floor (dark tint, hex lattice) / MotesGold / MotesBlue / lights.
"""
import math, os, sys
sys.modules.pop("fxmat", None)
from refkit import *
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import master, mk_mi, floor_material

KEY = "sig_azure"
NAME = "NS_AzureSanctum"
MM = "M_AZ_FX"
AZURE = (0.0452, 0.223, 0.922)        # 3B82F6 linear
ALT = (0.03, 0.85, 0.10)
COLOR = ALT if "--althue" in sys.argv else AZURE
RADIUS = 720.0
MOMENTS = [0.12, 0.24, 0.42, 0.64, 0.80, 0.98, 1.40, 1.86, 2.06]
SPACING = 2400

T0, DT, TF = 0.05, 0.07, 0.13          # first sword spawn, spacing, fall time
H = 460.0                              # sword height (cm, before Scale)
BURY = 0.17                            # fraction of the blade below ground after landing
TD = T0 + 7 * DT + TF + 0.02            # dome start (after the last landing)
TEND = 2.15


def assets():
    import_private(KEY)
    master(KEY, MM)
    floor_material(KEY, "M_AZ_TestFloor")
    mi = mk_mi(KEY, MM)
    gold = (1.0, 0.55, 0.12)
    mi("MI_AZ_Sword", "T_AZ_Sword", accent=gold, Intensity=1.25, HotCore=0.55, HotPower=3, HotSat=0.35, RampLo=0.0, RampHi=0.5,
       HueShift=-0.35, Opac=0.85, BodyK=0.3, BodyOpac=0.7, AccentK=1.3, AccOpac=0.9, ErByA=1, ErSoft=0.3, ErU=1, ErV=4,
       NU=1, NV=3, NP=0.6, Warp=0.0, WarpU=0.004, DepthFade=8)
    mi("MI_AZ_Trail", "T_AZ_Comet", Intensity=1.2, HotCore=0.5, HotSat=0.4, Opac=0.6, BodyK=0.25, BodyOpac=0.35, DepthFade=10)
    mi("MI_AZ_Impact", "T_AZ_Impact", accent=gold, Intensity=1.3, HotCore=0.6, HotPower=3, HotSat=0.3, Opac=0.7, BodyK=0.18,
       BodyOpac=0.5, AccentK=0.6, AccOpac=0.2, ErStart=0.35, ErSoft=0.3, ErU=3, ErV=3, DepthFade=3)
    mi("MI_AZ_Puff", "T_AZ_Puff", tint=(0.45, 0.5, 0.6), Intensity=0.6, HotCore=0, Opac=0.2, BodyK=0.22, BodyMix=0.7, BodyOpac=0.75,
       ErStart=0.2, ErSoft=0.35, ErU=2, ErV=2, NU=1.3, NV=1.3, Warp=0.12, WarpU=0.12, DepthFade=30)
    mi("MI_AZ_Gold", "T_AZ_Dot", accent=gold, Intensity=0.4, HotCore=0.3, Opac=0.3, AccentK=2.4, AccOpac=0.6, DepthFade=5)
    mi("MI_AZ_Glint", "T_AZ_Star", accent=gold, Intensity=0.7, HotCore=0.8, HotPower=3, HotSat=0.6, Opac=0.3, AccentK=2.2,
       AccOpac=0.5, DepthFade=20)
    mi("MI_AZ_Line", "T_AZ_Line", accent=gold, Intensity=1.3, HotCore=0.5, HotPower=3, HotSat=0.35, Opac=0.8, BodyK=0.2,
       BodyOpac=0.45, AccentK=0.8, AccOpac=0.3, RevealT=0.08, RevealHot=1.2, ErByA=1, ErSoft=0.3, ErU=6, ErV=1, DepthFade=3)
    mi("MI_AZ_Dome", "T_AZ_Hex", accent=gold, Intensity=1.15, HotCore=0.35, HotPower=3, HotSat=0.4, Opac=0.45, BodyK=0.3,
       BodyOpac=0.1, AccentK=1.5, AccOpac=0.3, BandMode=1, BandT0=0.0, BandDelay=0.034, BandJit=0.03, BandFade=0.03,
       BandFlash=0.05, BandBoost=1.8, DisT0=(1.78 - TD) / (TEND - TD), DisSpread=0.16, ScanRate=0.9, ScanK=0.5, BandCount=7,
       DepthFade=40)
    mi("MI_AZ_Floor", "T_AZ_Floor", Intensity=1.0, HotCore=0.2, Opac=0.5, BodyK=0.16, BodyOpac=0.32, ErByA=1, ErSoft=0.3,
       ErU=3, ErV=3, DepthFade=3)
    mi("MI_AZ_Mote", "T_AZ_Dot", Intensity=1.4, HotCore=0.6, HotSat=0.4, Opac=0.5, DepthFade=5)


YAW = "atan2(Engine.Owner.SystemXAxis.y, Engine.Owner.SystemXAxis.x)"
TAU8 = "0.7853982"


def idx(t0, dt):
    return f"floor((@EA - {t0}) / {dt} + 0.15)"


KS = idx(T0, DT)                              # sword index at spawn
ANG_S = f"({YAW} - {KS} * {TAU8})"             # clockwise from the facing
ANG_P = f"({YAW} - Particles.KWI * {TAU8})"
RS = f"(0.92 * @RAD)"
FOOT_S = f"(@O + float3(cos({ANG_S}), sin({ANG_S}), 0.0) * {RS})"
FOOT_P = f"(@O + float3(cos({ANG_P}), sin({ANG_P}), 0.0) * {RS})"
IDX = [("Particles.KWI", "float", KS)]
SFALL = f"saturate(@AGE / {TF})"
ZDROP = f"(1.0 - {SFALL} * {SFALL})"
FADE_END = f"saturate(({TEND - 0.05} - @EA) / 0.35)"


def gauss(x, c, w):
    return f"exp(-(({x} - {c}) / {w}) * (({x} - {c}) / {w}))"


@system(NAME, 2.3, user=("Color", "Scale", "Radius"), color=COLOR, radius=RADIUS, bounds=(1100, 1100, 1000))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    m = lambda n: f"{KEY}/{n}"
    hits = lambda n, d=0.0: [(n, T0 + i * DT + d) for i in range(8)]
    # ------------------------------------------------ swords
    E(s, "Swords", r="mesh", mesh=m("SM_AZ_SwordX"), mat=m("MI_AZ_Sword"), bursts=hits(1), life=f"{TEND} - @EA", size=H,
      spawn=IDX, pos=f"{FOOT_S} - float3(0, 0, {BURY * H}) * @S", keep_pos=True,
      update=[("Particles.Position", "pos", f"@P0 + float3(0, 0, 700.0 * {ZDROP} + 6.0 * sin(@AGE * 70.0) * exp(-max(@AGE - {TF}, 0.0) * 14.0) * step({TF}, @AGE)) * @S"),
              ("Particles.MeshOrientation", "quat", f"float4(0, 0, sin(0.5 * ({ANG_P} + 0.7853982)), cos(0.5 * ({ANG_P} + 0.7853982)))")],
      color=f"float4(@C.rgb * (1.0 + 1.4 * {gauss('@AGE', TF, 0.05)}), saturate(@AGE * 14.0) * {FADE_END})", sort=6, **k)
    E(s, "FallTrail", mat=m("MI_AZ_Trail"), bursts=hits(1), life=TF + 0.07, size=80, aspect=8.0, align="vel",
      spawn=IDX + [("Particles.Velocity", "vec3", "float3(0, 0, -1000.0)")], pos=f"{FOOT_S}", keep_pos=True,
      update=[("Particles.Position", "pos", f"@P0 + float3(0, 0, 700.0 * {ZDROP} + {H * (1 - BURY)} + 320.0) * @S")],
      color=f"float4(@C.rgb, saturate(@AGE * 20.0) * (1.0 - saturate((@AGE - {TF}) / 0.07)))", sort=5, **k)
    # ------------------------------------------------ landing
    E(s, "ImpactStar", r="mesh", mesh=m("SM_AZ_Strip"), mat=m("MI_AZ_Impact"), bursts=hits(1, TF), life=0.4, size=(300, 340),
      pos=f"{FOOT_S} + float3(0, 0, 4)", rot=True, color=f"float4(@C.rgb, {FADE2})", grow=f"(0.45 + 0.65 * {EASE})", sort=2, **k)
    E(s, "ImpactDust", mat=m("MI_AZ_Puff"), bursts=hits(3, TF), life=(0.5, 0.8), size=(110, 170), rot=True, spin=30.0,
      pos=f"{FOOT_S} + {RINGDIR} * 30.0 * @S + float3(0, 0, 30) * @S", vel=f"({RINGDIR} * {E_rng((150, 320))} + float3(0, 0, 60)) * @S",
      drag=3.0, color=f"float4(@C.rgb, 0.8 * saturate(@A * 8.0) * (1.0 - @A))", grow="(0.5 + 0.7 * sqrt(@A))", sort=1, **k)
    E(s, "ImpactGold", mat=m("MI_AZ_Gold"), bursts=hits(8, TF), life=(0.35, 0.7), size=(9, 15), aspect=2.5, align="vel",
      pos=f"{FOOT_S} + float3(0, 0, 20) * @S", vel=f"({RANDDIR_UP} + float3(0, 0, 0.4)) * {E_rng((300, 750))} * @S", drag=2.5,
      gravity=700, color="float4(@C.rgb, saturate((1.0 - @A) * 2.0))", sort=7, **k)
    E(s, "HiltGlint", mat=m("MI_AZ_Glint"), bursts=hits(1, TF + 0.04), life=0.45, size=(170, 200), rot=True, spin=40.0,
      pos=f"{FOOT_S} + float3(0, 0, {H * (0.968 - BURY)}) * @S", color=f"float4(@C.rgb, {FADE2})",
      grow=f"(0.3 + 0.9 * {EASE}) * (1.0 - 0.5 * @A)", update=[("Particles.CameraOffset", "float", "60.0 * @S")], sort=8, **k)
    E(s, "ImpactLight", r="light", bursts=hits(1, TF), life=0.16, size=520, pos=f"{FOOT_S} + float3(0, 0, 120) * @S", hq=True,
      color=f"float4(@C.rgb * 10.0 * {FADE2}, 1.0)", **k)
    # ------------------------------------------------ boundary lines (sword i -> i+1, drawn when i+1 lands)
    TL = T0 + DT + TF
    KL = idx(TL, DT)
    AM = f"({YAW} - ({KL} + 0.5) * {TAU8})"
    AMP = f"({YAW} - (Particles.KWI + 0.5) * {TAU8})"
    E(s, "Lines", r="mesh", mesh=m("SM_AZ_Strip"), mat=m("MI_AZ_Line"), bursts=[(1, TL + i * DT) for i in range(8)],
      life=f"{TEND} - @EA", size=f"0.7654 * {RS} / @S * 1.04", axes="float3(1.0, 130.0 * @S / Particles.KWSize, 1.0)",
      spawn=[("Particles.KWI", "float", KL)], pos=f"@O + float3(cos({AM}), sin({AM}), 0.0) * {RS} * 0.9239 + float3(0, 0, 5)",
      orient=f"float4(0, 0, sin(0.5 * ({AMP} - 1.5707963)), cos(0.5 * ({AMP} - 1.5707963)))",
      color=f"float4(@C.rgb, {FADE_END})", sort=3, **k)
    # ------------------------------------------------ sanctum: floor tint + hex dome
    E(s, "Floor", r="mesh", mesh=m("SM_AZ_Strip"), mat=m("MI_AZ_Floor"), t0=TD - 0.08, life=TEND - TD + 0.08,
      size=f"2.0 * {RS} / @S * 1.03", pos="@O + float3(0, 0, 3)", orient=f"float4(0, 0, sin(0.5 * {YAW}), cos(0.5 * {YAW}))",
      color=f"float4(@C.rgb, saturate(@AGE * 4.0) * {FADE_END})", sort=0, **k)
    E(s, "Dome", r="mesh", mesh=m("SM_AZ_Dome"), mat=m("MI_AZ_Dome"), t0=TD, life=TEND - TD, size=f"2.0 * {RS} / @S",
      pos="@O", orient=f"float4(0, 0, sin(0.5 * {YAW}), cos(0.5 * {YAW}))",
      axes=f"float3(1.0, 1.0, 0.25 + 0.75 * (1.0 - pow(1.0 - saturate(@AGE / 0.38), 3.0)))", color="float4(@C.rgb, 1.0)", sort=4, **k)
    E(s, "DomeLight", r="light", t0=TD, life=TEND - TD, size=f"1.6 * @RAD / @S", pos="@O + float3(0, 0, 250) * @S", hq=True,
      color=f"float4(@C.rgb * 5.0 * saturate(@AGE * 5.0) * (1.0 - @A), 1.0)", **k)
    # ------------------------------------------------ hold: gold motes from the hilts, blue motes inside
    HANG = f"({YAW} - floor(@M * 8.0) * {TAU8})"
    E(s, "MotesGold", mat=m("MI_AZ_Gold"), rate=40, t0=TD, t1=1.85, life=(0.6, 1.0), size=(8, 14), rot=True,
      pos=f"@O + float3(cos({HANG}), sin({HANG}), 0.0) * {RS} + float3((@R - 0.5) * 60.0, (@Q - 0.5) * 60.0, {H * (0.95 - BURY)}) * @S",
      vel=f"float3(0, 0, {E_rng((40, 110))}) * @S", curl=(80, 0.02), drag=0.5, color="float4(@C.rgb, saturate(@A * 6.0) * (1.0 - @A))",
      sort=7, **k)
    E(s, "MotesBlue", mat=m("MI_AZ_Mote"), rate=45, t0=TD, t1=1.9, life=(0.8, 1.3), size=(10, 20), rot=True,
      pos=f"@O + {RINGDIR} * {RS} * 0.85 * sqrt(@R) + float3(0, 0, 20) * @S", vel=f"float3(0, 0, {E_rng((60, 160))}) * @S",
      curl=(60, 0.015), color="float4(@C.rgb, saturate(@A * 5.0) * (1.0 - @A) * 0.8)", sort=5, **k)
