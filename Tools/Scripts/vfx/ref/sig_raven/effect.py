"""NS_RavenKing (raven F, Spirit of the Raven King): huge spectral raven wings unfold behind the hero, beat once and
burst into hundreds of black feathers.

Gather: dark soul wisps rise from the ground into the hero's back, a violet spark at the shoulders. Unfold (0.05-0.4): two
big feathered wing cards (dark bodies, violet feather rims, faint spectral halo) open from folded-down to spread, a
crowned raven head with glowing eyes appears between them, and their dark shadow spreads on the floor. Beat (0.5-0.8):
one downstroke with a lagging ghost copy, a gust of dark dust rolls out. Burst (TB): the wings erode in 0.12 s while
~250 black feathers with violet edges scatter outward and flutter down. Anchor: Caster, Radius 600.
"""
import math, os, sys
from refkit import *
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import master, arena_floor, yaw_quat

KEY = "sig_raven"
NAME = "NS_RavenKing"
TB = 0.86
MOMENTS = [0.12, 0.3, 0.5, 0.64, 3.0, 0.8, 0.92, 1.2, 0.5]    # pad 5 parked; pad 9 = alt colour
SPACING = 2000
MM = f"{KEY}/M_SG_FX"
LAVENDER = (0.39, 0.26, 0.96)     # A78BFA linear
ROT_SIGN = 1.0                    # flips the sprite rotation convention if the wings fold the wrong way


def assets():
    import_private(KEY)
    master(KEY, "M_SG_FX")
    arena_floor(KEY)
    t = lambda n: f"{KEY}/T_RK_{n}"

    def mi(n, tex, **k):
        mi_private(KEY, n, MM, k, {"Tex": tex})
    wing = dict(Intensity=1.4, HotCore=0.25, HotPower=3, BodyK=0.035, BodyOpac=0.95, BodyTintAmt=0.6, SecHue=0, SecK=0.55,
                SecOpac=0.1, Opac=0.5, Erode=1, ErU=3, ErV=3, DepthFade=20)
    mi("MI_WingR", t("WingR"), **wing)
    mi("MI_WingL", t("WingL"), **wing)
    mi("MI_Head", t("Head"), Intensity=1.5, HotCore=0.3, HotPower=3, BodyK=0.06, BodyOpac=0.92, BodyTintAmt=0.4, SecHue=0, SecK=2.4,
       SecHot=1.2, SecOpac=0.4, Opac=0.5, Erode=1, ErU=2, ErV=2, DepthFade=20)
    mi("MI_Shadow", t("Shadow"), Intensity=1.0, HotCore=0, BodyK=0.04, BodyOpac=0.72, BodyTintAmt=0.6, Opac=0.2, Erode=1, ErU=2, ErV=2,
       DepthFade=3)
    mi("MI_Feather", t("Feather"), Intensity=1.3, HotCore=0.2, HotPower=3, BodyK=0.03, BodyOpac=0.95, BodyTintAmt=0.6, Opac=0.45,
       Erode=1, ErU=1, ErV=3, DepthFade=10)
    mi("MI_Flare", t("Flare"), Intensity=1.5, HotCore=0.8, HotPower=3, Opac=0.15, DepthFade=20)
    mi("MI_Wisp", t("Wisp"), Intensity=1.4, HotCore=0.2, BodyK=0.05, BodyOpac=0.8, BodyTintAmt=0.4, Opac=0.4, DepthFade=5)
    mi("MI_Smoke", "T_KW_Smoke_4x4", Grid=4, Chan=1, RimA=0.7, Intensity=1.1, HotCore=0, BodyK=0.05, BodyOpac=0.85, BodyTintAmt=0.5,
       Erode=1, ErNoise=0.8, RandRot=1, DepthFade=30)


X = "Engine.Owner.SystemXAxis"
HINGE = f"(@O + float3(0, 0, 165) * @S - {X} * 30.0 * @S)"
UNF = "(1.0 - pow(1.0 - saturate((AGE - 0.05) / 0.32), 3.0))"
DOWN = "pow(saturate((AGE - 0.5) / 0.14), 2.0)"
UPS = "(1.0 - pow(1.0 - saturate((AGE - 0.64) / 0.18), 2.0))"
RAISE = f"(-108.0 + 112.0 * {UNF} - 48.0 * {DOWN} + 54.0 * {UPS})"     # degrees, + = raise
WGROW = f"((0.72 + 0.28 * {UNF}) * (1.0 + 0.06 * {DOWN} - 0.06 * {UPS}))"
WING_A = f"(1.0 - saturate((@AGE - {TB}) / 0.13))"
SPH = "normalize(float3(@M - 0.5, @R - 0.5, @Q - 0.5) + float3(0.001, 0, 0))"
INK_A = "saturate(@A * 8.0) * (1.0 - @A)"


def wing_angle(side, lag=0.0):
    age = f"(@AGE - {lag})" if lag else "@AGE"
    return f"({-side * ROT_SIGN} * {RAISE.replace('AGE', age).replace('@@', '@')})"


@system(NAME, 2.6, user=("Color", "Scale", "Radius"), color=LAVENDER, radius=600.0, bounds=(1100, 1100, 900))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    m = lambda n: f"{KEY}/{n}"
    # ------------------------------------------------ gather
    E(s, "SoulRise", mat=m("MI_Wisp"), t0=0.0, count=18, life=(0.28, 0.42), size=(18, 30), aspect=8.0, align="vel",
      pos=f"@O + {RINGDIR} * {E_rng((120, 220))} * @S + float3(0, 0, 10) * @S",
      vel=f"(float3(0, 0, {E_rng((600, 900))}) - {RINGDIR} * {E_rng((200, 420))}) * @S", drag=0.8,
      color=col(1.0, "saturate(@A * 6.0) * (1.0 - @A)"), grow="(1.0 - 0.3 * @A)", sort=5, **k)
    E(s, "HingeFlare", mat=m("MI_Flare"), t0=0.05, life=0.22, size=320, pos=HINGE, color=colmix(1.2, 0.2, FADE2), grow="(0.5 + 0.7 * @A)",
      update=[("Particles.CameraOffset", "float", "40.0 * @S")], sort=8, **k)
    # ------------------------------------------------ wings (sprites rotate about their centre = the shoulder hinge)
    for side, n, mat in ((1, "WingR", "MI_WingR"), (-1, "WingL", "MI_WingL")):
        E(s, n, mat=m(mat), t0=0.0, life=TB + 0.14, size=900, pos=HINGE, grow=WGROW.replace("AGE", "@AGE"),
          update=[("Particles.SpriteRotation", "float", wing_angle(side)), ("Particles.CameraOffset", "float", "-90.0 * @S")],
          color=col(1.0, f"saturate(@AGE * 8.0) * {WING_A}"), sort=3, **k)
        E(s, n + "Ghost", mat=m(mat), t0=0.0, life=TB + 0.1, size=900, pos=HINGE, grow=WGROW.replace("AGE", "(@AGE - 0.06)"),
          update=[("Particles.SpriteRotation", "float", wing_angle(side, 0.06)), ("Particles.CameraOffset", "float", "-110.0 * @S")],
          color=col(0.9, f"0.4 * saturate((@AGE - 0.45) * 8.0) * {WING_A}"), sort=2, **k)
    E(s, "Head", mat=m("MI_Head"), t0=0.14, life=TB - 0.14 + 0.13, size=230, pos=f"{HINGE} + float3(0, 0, 150) * @S",
      grow="(0.55 + 0.45 * (1.0 - pow(1.0 - saturate((@AGE) / 0.2), 3.0)))",
      update=[("Particles.CameraOffset", "float", "-60.0 * @S")],
      color=col(f"(1.0 + 0.8 * exp(-((@AGE + 0.14 - 0.6) / 0.06) * ((@AGE + 0.14 - 0.6) / 0.06)))",
                f"saturate(@AGE * 8.0) * (1.0 - saturate((@AGE + 0.14 - {TB}) / 0.13))"), sort=4, **k)
    E(s, "Shadow", r="mesh", mesh=PLANE, mat=m("MI_Shadow"), t0=0.05, life=TB + 0.35, size=1000, pos=f"@O + float3(0, 0, 3) - {X} * 140.0 * @S",
      orient=yaw_quat(f"atan2({X}.y, {X}.x)"), axes="float3(0.7, 1.0, 1.0)",
      grow=f"((0.35 + 0.65 * {UNF.replace('AGE', '(@AGE + 0.05)')}) * (1.0 + 0.5 * saturate((@AGE + 0.05 - {TB}) / 0.3)))",
      color=col(1.0, f"saturate(@AGE * 5.0) * (1.0 - saturate((@AGE + 0.05 - {TB}) / 0.32))"), sort=1, **k)
    # ------------------------------------------------ the beat
    E(s, "BeatGust", mat=m("MI_Smoke"), t0=0.58, count=14, life=(0.5, 0.8), size=(120, 190), rot=True, spin=30.0,
      pos=f"@O + {RINGDIR} * 110.0 * @S + float3(0, 0, 25) * @S", vel=f"({RINGDIR} * {E_rng((500, 900))} + float3(0, 0, 30)) * @S", drag=3.0,
      color=col(1.0, INK_A), grow="(0.5 + 0.8 * sqrt(@A))", sort=2, **k)
    E(s, "BeatLight", r="light", t0=0.58, life=0.25, size=800, pos=HINGE, hq=True, color=f"float4(@C.rgb * 7.0 * {FADE2}, 1.0)", **k)
    # ------------------------------------------------ burst into feathers
    E(s, "BurstFlare", mat=m("MI_Flare"), t0=TB - 0.02, life=0.16, size=520, pos=f"{HINGE} + float3(0, 0, 80) * @S",
      color=colmix(1.2, 0.2, FADE2), grow="(0.6 + 0.6 * @A)", update=[("Particles.CameraOffset", "float", "60.0 * @S")], sort=8, **k)
    FPOS = f"{HINGE} + float3((@M - 0.5) * 760.0, (@R - 0.5) * 760.0, 300.0 * @Q - 60.0) * @S"
    FVEL = f"(normalize(float3(@M - 0.5, @R - 0.5, 0.0) + float3(0.001, 0, 0)) * {E_rng((400, 1300))} + float3(0, 0, {E_rng((120, 420))})) * @RAD / 600.0"
    E(s, "Feathers", mat=m("MI_Feather"), t0=TB, count=220, life=(1.0, 1.6), size=(32, 56), aspect=2.3, pos=FPOS, vel=FVEL,
      drag=2.0, gravity=240, curl=(170, 0.015),
      update=[("Particles.SpriteRotation", "float", "@M * 360.0 + (@R - 0.5) * 900.0 * @AGE")],
      color=col(1.0, "saturate(@AGE * 20.0) * (1.0 - pow(@A, 3.0))"), sort=6, **k)
    E(s, "BigFeathers", mat=m("MI_Feather"), t0=TB + 0.02, count=28, life=(1.4, 1.9), size=(70, 100), aspect=2.3, pos=FPOS,
      vel=f"({SPH} * {E_rng((150, 450))} + float3(0, 0, 150)) * @S", drag=1.6, gravity=160, curl=(140, 0.012),
      update=[("Particles.SpriteRotation", "float", "@M * 360.0 + 40.0 * sin(@AGE * 4.0 + @R * 6.0) + (@Q - 0.5) * 200.0 * @AGE")],
      color=col(1.0, "saturate(@AGE * 15.0) * (1.0 - pow(@A, 3.0))"), sort=6, **k)
    E(s, "Glints", mat=m("MI_Flare"), t0=TB, count=30, life=(0.5, 1.0), size=(16, 30), pos=FPOS,
      vel=f"({SPH} * {E_rng((200, 700))}) * @S", drag=2.5, gravity=100,
      color=col(1.0, "saturate(@A * 10.0) * (1.0 - @A) * (0.6 + 0.4 * sin(@AGE * 40.0 + @M * 30.0))"), sort=7, **k)
    E(s, "BurstLight", r="light", t0=TB, life=0.35, size=1100, pos=HINGE, hq=True, color=f"float4(@C.rgb * 9.0 * {FADE2}, 1.0)", **k)
