"""NS_ShadowStep (nightshade E, Night Step blink): smoke-shadow teleport. Mostly dark ink, violet only as rims.

Start: the hero bursts into ink smoke (dark puffs with violet rims), an ink splat stains the floor and dark tendrils
whip toward the destination. A black dry-brush ink stroke is painted along the whole dash path. Three dark afterimage
silhouettes (hooded assassin cards with a violet rim) stand along the path and dissolve into smoke one after another.
End: ink converges onto the destination, splashes, and a pair of violet eye-glints opens at head height, then narrows.
Anchor: DashStart (origin at the dash start), User.Target = dash end.
"""
import math, os, sys
from refkit import *
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import master, arena_floor, yaw_quat

KEY = "sig_nightshade"
NAME = "NS_ShadowStep"
MOMENTS = [0.03, 0.09, 0.18, 0.3, 2.0, 0.45, 0.62, 0.85, 0.3]   # pad 5 parked; pad 9 = alt colour
SPACING = 1700
TARGET = (520, -300, 0)           # 6 m dash, diagonal on the sheet
MM = f"{KEY}/M_SG_FX"
VIOLET = (0.26, 0.10, 0.92)       # 8B5CF6 linear


def assets():
    import_private(KEY)
    master(KEY, "M_SG_FX")
    arena_floor(KEY)
    t = lambda n: f"{KEY}/T_SH_{n}"

    def mi(n, tex, **k):
        mi_private(KEY, n, MM, k, {"Tex": tex})
    mi("MI_Ink", "T_KW_Smoke_4x4", Grid=4, Chan=1, RimA=0.35, RimLit=0.0, Intensity=1.2, HotCore=0, BodyK=0.05, BodyOpac=0.92,
       BodyTintAmt=0.5, Erode=1, ErNoise=0.8, RandRot=1, DepthFade=30)
    mi("MI_Ghost", t("Ghost"), Intensity=1.7, HotCore=0.35, HotPower=3, BodyK=0.03, BodyOpac=0.96, BodyTintAmt=0.6, SecHue=0, SecK=2.0,
       SecHot=1.0, SecOpac=0.3, Opac=0.5, Erode=1, ErU=2, ErV=4, ErNoise=1, DepthFade=10)
    mi("MI_Stroke", t("Stroke"), Intensity=1.6, HotCore=0.2, HotPower=3, BodyK=0.04, BodyOpac=0.92, BodyTintAmt=0.5, Opac=0.4,
       Erode=1, ErU=6, ErV=1.5, DepthFade=3)
    mi("MI_Splat", t("Splat"), Intensity=1.3, HotCore=0.2, HotPower=3, BodyK=0.05, BodyOpac=0.9, BodyTintAmt=0.5, Opac=0.4,
       Erode=1, ErU=2, ErV=2, DepthFade=3)
    mi("MI_Wisp", t("Wisp"), Intensity=1.5, HotCore=0.3, BodyK=0.06, BodyOpac=0.8, BodyTintAmt=0.4, Opac=0.4, DepthFade=5)
    mi("MI_Eyes", t("Eyes"), Intensity=1.6, HotCore=1.1, HotPower=2.5, HotSat=0.35, BodyK=0.0, BodyOpac=0.45, SecHue=0, Opac=0.4, DepthFade=5)
    mi("MI_Mote", t("Mote"), Intensity=1.8, HotCore=0.6, HotPower=3, Opac=0.3, DepthFade=5)


DX = "float3(@TGT.xy - @O.xy, 0.0)"
LEN = f"length({DX})"
DIR = f"normalize({DX} + float3(0.001, 0, 0))"
YAW = f"atan2({DX}.y, {DX}.x)"
END = f"(@O + {DX})"
P = lambda f: f"(@O + {DX} * {f})"
SPH = "normalize(float3(@M - 0.5, @R - 0.5, @Q - 0.5) + float3(0.001, 0, 0))"
INK_A = "saturate(@A * 8.0) * (1.0 - @A)"


@system(NAME, 1.8, user=("Color", "Scale", "Target"), color=VIOLET, bounds=(1400, 1400, 500))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    m = lambda n: f"{KEY}/{n}"
    # ------------------------------------------------ start: dissolve into ink
    E(s, "StartInk", mat=m("MI_Ink"), t0=0.0, count=16, life=(0.5, 0.85), size=(120, 200), rot=True, spin=40.0,
      pos=f"@O + {SPH} * 45.0 * @S + float3(0, 0, 30.0 + 140.0 * @Q) * @S",
      vel=f"({SPH} * {E_rng((90, 220))} + {DIR} * {E_rng((80, 380))} + float3(0, 0, 50)) * @S", drag=2.6,
      color=col(1.0, INK_A), grow="(0.45 + 0.85 * sqrt(@A))", sort=4, **k)
    E(s, "StartSplat", r="mesh", mesh=PLANE, mat=m("MI_Splat"), t0=0.0, life=1.1, size=300, pos="@O + float3(0, 0, 4)",
      orient=yaw_quat("@M * 6.283"), grow="(0.3 + 0.7 * (1.0 - pow(1.0 - saturate(@AGE * 10.0), 3.0)))", color=col(1.0, "1.0 - @A"), sort=1, **k)
    E(s, "Tendrils", mat=m("MI_Wisp"), t0=0.01, count=14, life=(0.22, 0.38), size=(16, 28), aspect=9.0, align="vel",
      pos=f"@O + float3(0, 0, 40.0 + 120.0 * @Q) * @S", vel=f"(normalize({DIR} * 1.6 + {SPH}) * {E_rng((1200, 2300))}) * @S", drag=4.0,
      color=col(1.0, "1.0 - @A"), grow="(1.0 - 0.4 * @A)", sort=5, **k)
    # ------------------------------------------------ ink stroke painted along the path
    E(s, "Stroke", r="mesh", mesh=m("SM_SH_Strip"), mat=m("MI_Stroke"), t0=0.0, life=1.2, size=100, pos="@O + float3(0, 0, 3)",
      orient=yaw_quat(YAW), update=[("Particles.Scale", "vec3", f"float3({LEN} * 0.0102 * (1.0 - pow(1.0 - saturate(@AGE * 9.0), 2.0)), 2.4 * @S, 1.0)")],
      color=col(1.0, "1.0 - @A"), sort=1, **k)
    # ------------------------------------------------ three afterimages, dissolving in order
    for i, (f, t0, life) in enumerate(((0.26, 0.03, 0.5), (0.52, 0.06, 0.6), (0.78, 0.09, 0.7))):
        E(s, f"Ghost{i + 1}", mat=m("MI_Ghost"), t0=t0, life=life, size=125, aspect=2.0, pos=f"{P(f)} + float3(0, 0, 122) * @S",
          vel=f"-{DIR} * 35.0 * @S", color=col(1.0, f"saturate(@AGE * 25.0) * (1.0 - saturate((@A - 0.3) / 0.7))"),
          grow="(1.0 + 0.06 * @A)", sort=6, **k)
    E(s, "GhostSmoke", mat=m("MI_Ink"), rate=46, t0=0.14, t1=0.62, life=(0.45, 0.75), size=(50, 95), rot=True, spin=50.0,
      pos=f"{P('(0.26 + 0.26 * floor(@R * 2.999))')} + float3((@M - 0.5) * 80.0, (@Q - 0.5) * 80.0, 30.0 + 170.0 * @Q) * @S",
      vel="float3(0, 0, 90) * @S", curl=(90, 0.02), drag=1.5, color=col(1.0, INK_A), grow="(0.5 + 0.8 * sqrt(@A))", sort=5, **k)
    E(s, "Motes", mat=m("MI_Mote"), t0=0.02, count=26, life=(0.3, 0.75), size=(14, 26), rot=True,
      pos=f"{P('@R')} + float3((@M - 0.5) * 120.0, (@Q - 0.5) * 120.0, 20.0 + 170.0 * @Q) * @S", vel=f"({SPH} * 30.0 + float3(0, 0, 40)) * @S",
      drag=1.0, color=col(1.0, "saturate(@A * 10.0) * (1.0 - @A) * (0.6 + 0.4 * sin(@AGE * 45.0 + @M * 20.0))"), sort=7, **k)
    # ------------------------------------------------ end: ink re-forms, splash, eye-glints
    E(s, "EndConverge", mat=m("MI_Ink"), t0=0.05, count=16, life=(0.26, 0.36), size=(80, 140), rot=True, spin=-60.0, keep_pos=True,
      pos=f"{END} + float3(0, 0, 100) * @S + {SPH} * float3(1, 1, 0.7) * {E_rng((170, 240))} * @S",
      update=[("Particles.Position", "pos", f"lerp(@P0, {END} + float3(0, 0, 100) * @S, pow(@A, 1.6))")],
      color=col(1.0, "saturate(@A * 6.0) * (1.0 - @A * @A)"), grow="(1.0 - 0.6 * @A)", sort=5, **k)
    E(s, "EndSplat", r="mesh", mesh=PLANE, mat=m("MI_Splat"), t0=0.3, life=0.9, size=240, pos=f"{END} + float3(0, 0, 5)",
      orient=yaw_quat("@M * 6.283 + 1.0"), grow="(0.25 + 0.75 * (1.0 - pow(1.0 - saturate(@AGE * 12.0), 3.0)))", color=col(1.0, "1.0 - @A"), sort=1, **k)
    E(s, "EndDrops", mat=m("MI_Wisp"), t0=0.3, count=14, life=(0.3, 0.45), size=(12, 22), aspect=5.0, align="vel",
      pos=f"{END} + float3(0, 0, 25) * @S", vel=f"({RINGDIR} * {E_rng((350, 750))} + float3(0, 0, {E_rng((250, 550))})) * @S", gravity=1600, drag=1.0,
      color=col(1.0, "1.0 - @A"), sort=5, **k)
    E(s, "EndPuff", mat=m("MI_Ink"), t0=0.3, count=8, life=(0.45, 0.7), size=(90, 140), rot=True, spin=30.0,
      pos=f"{END} + {RINGDIR} * 50.0 * @S + float3(0, 0, 25) * @S", vel=f"({RINGDIR} * {E_rng((200, 380))} + float3(0, 0, 40)) * @S", drag=3.0,
      color=col(1.0, INK_A), grow="(0.5 + 0.7 * sqrt(@A))", sort=4, **k)
    E(s, "Eyes", mat=m("MI_Eyes"), t0=0.3, life=0.5, size=100, pos=f"{END} + float3(0, 0, 165) * @S",
      update=[("Particles.SpriteSize", "vec2", "float2(150.0 * (1.0 + 0.35 * @A), 75.0 * (0.25 + 0.75 * saturate(@AGE * 14.0)) * (1.0 - 0.8 * saturate((@A - 0.65) / 0.35))) * @S"),
              ("Particles.CameraOffset", "float", "120.0 * @S")],
      color=colmix(1.1, 0.15, "saturate(@AGE * 20.0) * (1.0 - saturate((@A - 0.8) / 0.2))"), sort=9, **k)
    E(s, "Light", r="light", t0=0.3, life=0.4, size=420, pos=f"{END} + float3(0, 0, 120) * @S", hq=True,
      color=f"float4(@C.rgb * 6.0 * {FADE2}, 1.0)", **k)
