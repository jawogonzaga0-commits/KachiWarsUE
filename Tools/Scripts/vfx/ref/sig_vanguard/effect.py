"""NS_ReactorMeltdown (vanguard F, Core Meltdown): mech reactor overload.

Anticipation: two rings of hexagonal armour plates snap up around the hero like an opening reactor housing, hexagonal
containment rings contract onto a white-blue core at chest height that pulses twice; each pulse flashes the plate edges and
vents steam from the plate slots. Overload (TD): the core implodes, then detonates: the plates blow outward and erode,
a flat heat shockwave disc (razor rim, dark rippled heat band) races out to User.Radius, the floor under the hero lights
up as a hexagonal reactor grid with molten cells, molten sparks / droplets (complementary hue of User.Color) and dark
plate shards fly, steam jets blast sideways and dark smoke rolls. Anchor: Caster, Radius 720.
"""
import math, os, sys
from refkit import *
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import master, arena_floor, yaw_quat

KEY = "sig_vanguard"
NAME = "NS_ReactorMeltdown"
P1, P2, TD = 0.14, 0.36, 0.60          # core pulses, detonation
MOMENTS = [0.08, 0.15, 0.37, 0.55, 2.6, 0.63, 0.72, 0.95, 0.66]   # pad 5 parked (harness pawn); pad 9 = alt colour
SPACING = 2000
MM = f"{KEY}/M_SG_FX"
SKY = (0.04, 0.52, 0.94)               # 38BDF8 linear


def assets():
    import_private(KEY)
    master(KEY, "M_SG_FX")
    arena_floor(KEY)
    t = lambda n: f"{KEY}/T_VG_{n}"

    def mi(n, tex, **k):
        mi_private(KEY, n, MM, k, {"Tex": tex})
    mi("MI_Plate", t("Plate"), Intensity=1.5, HotCore=0.7, HotPower=3, BodyK=0.10, BodyOpac=0.92, Opac=0.7, Erode=1,
       ErU=2.5, ErV=2.5, DepthFade=5)
    mi("MI_PlateHeat", t("Plate"), Intensity=0, HotCore=0, BodyOpac=0, SecK=2.4, SecHot=0.7, HotPower=3, SecOpac=0.5, Erode=1,
       ErU=2.5, ErV=2.5, DepthFade=5)
    mi("MI_HexRing", t("HexRing"), Intensity=1.7, HotCore=0.6, HotPower=3, Opac=0.6, BodyK=0.05, BodyOpac=0.45, DepthFade=5)
    mi("MI_Core", t("Core"), Intensity=1.5, HotCore=1.4, HotPower=3, BodyK=0.06, BodyOpac=0.75, Opac=0.6, DepthFade=30)
    mi("MI_Flash", "T_KW_Glow", Intensity=1.3, HotCore=0.9, HotPower=4, Opac=0.15, DepthFade=40)
    mi("MI_Ground", "T_KW_Glow", Intensity=1.0, HotCore=0.0, Opac=0.2, DepthFade=3)
    mi("MI_Shock", t("Shock"), Intensity=1.7, HotCore=0.6, HotPower=3, BodyK=0.14, BodyOpac=0.85, SecK=1.8, SecOpac=0.25, Opac=0.7,
       Erode=1, ErU=3, ErV=3, DepthFade=3)
    mi("MI_HexGrid", t("HexGrid"), Intensity=1.5, HotCore=0.5, HotPower=3, BodyK=0.06, BodyOpac=0.8, SecK=2.0, SecHot=0.35,
       SecOpac=0.55, Opac=0.65, Erode=1, ErU=2, ErV=2, DepthFade=3)
    mi("MI_Spark", t("Spark"), Intensity=0, HotCore=0, SecK=3.0, SecHot=1.0, HotPower=3, SecOpac=0.35, DepthFade=5)
    mi("MI_Drop", t("Drop"), Intensity=0, HotCore=0, SecK=2.6, SecHot=0.8, HotPower=3, SecOpac=0.6, DepthFade=5)
    mi("MI_Shard", t("Plate"), Intensity=1.5, HotCore=0.4, HotPower=3, BodyK=0.12, BodyOpac=0.95, SecK=1.6, SecOpac=0.3, Opac=0.7,
       Erode=1, DepthFade=5)
    mi("MI_Steam", "T_KW_Smoke_4x4", Grid=4, Chan=1, RimA=0, Intensity=0, HotCore=0, BodyK=1.0, BodyOpac=0.8, Erode=1,
       ErNoise=0.6, RandRot=1, DepthFade=40)


EXPO = lambda x, k=3: f"(1.0 - pow(1.0 - saturate({x}), {k}.0))"
G = lambda t, w, x="@EA": f"exp(-(({x} - {t}) / {w}) * (({x} - {t}) / {w}))"
PULSE = f"(1.0 + 1.3 * {G(P1, 0.035)} + 1.3 * {G(P2, 0.035)} + 2.2 * {G(TD + 0.01, 0.04)})"
BLOW = EXPO(f"(@EA - {TD}) * 2.6")
POP = f"(saturate(@EA * 9.0) * (1.0 + 0.18 * sin(saturate(@EA * 9.0) * 3.14159)))"
SHAKE = f"(0.035 * sin(@EA * 85.0) * saturate(@EA * 3.0) * (1.0 - step({TD}, @EA)) + 0.55 * {BLOW})"
PLATE_A = f"(1.0 - saturate((@EA - {TD + 0.08}) / 0.55))"
SLOT = "float3(cos(floor(@M * 6.0) / 6.0 * 6.2831853 + 0.5236), sin(floor(@M * 6.0) / 6.0 * 6.2831853 + 0.5236), 0.0)"
CORE = "(@O + float3(0, 0, 120) * @S)"
STEAM = "float4(lerp(float3(0.55, 0.6, 0.66), @C.rgb * 0.6, 0.25), 0.62 * saturate(@A * 5.0) * (1.0 - @A))"
COMP = "max(float3(1, 1, 1) * dot(@C.rgb, float3(0.6667, 0.6667, 0.6667)) - @C.rgb, 0.0)"


@system(NAME, 2.4, user=("Color", "Scale", "Radius"), color=SKY, radius=720.0, bounds=(1000, 1000, 600))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    m = lambda n: f"{KEY}/{n}"
    # ------------------------------------------------ armour plates (two rings), heat seams, shake, blow outward
    for n, msh, t0, kk in (("Plates", "SM_VG_Plates", 0.0, 1.0), ("PlatesIn", "SM_VG_PlatesIn", 0.04, 0.9)):
        grow = f"({POP} * (1.0 + 0.75 * {BLOW}))"
        axes = f"float3(1.0, 1.0, 1.0 - 0.45 * {BLOW})"
        E(s, n, r="mesh", mesh=m(msh), mat=m("MI_Plate"), t0=t0, life=TD + 0.75, size=100, pos="@O", axes=axes, grow=grow,
          orient=yaw_quat(SHAKE + (" * -1.3" if n == "PlatesIn" else "")), color=col(f"{kk} * {PULSE}", PLATE_A), sort=4, **k)
        E(s, n + "Heat", r="mesh", mesh=m(msh), mat=m("MI_PlateHeat"), t0=TD - 0.16, life=0.9, size=100, pos="@O + float3(0, 0, 0.5)",
          axes=axes, grow=grow, orient=yaw_quat(SHAKE + (" * -1.3" if n == "PlatesIn" else "")),
          color=col(1.0, f"saturate((@EA - {TD - 0.16}) * 5.0) * {PLATE_A}"), sort=5, **k)
    # ------------------------------------------------ anticipation: containment hex rings contract onto the core
    E(s, "HexRings", r="mesh", mesh=PLANE, mat=m("MI_HexRing"), bursts=[(1, 0.0), (1, 0.2), (1, 0.4)], life=0.24, size=330,
      pos="@O + float3(0, 0, 95) * @S", grow="(3.0 - 2.6 * @A * @A)", orient=yaw_quat("@M * 1.0472 + @A * 1.2"),
      color=col(1.2, "saturate(@A * 6.0) * (1.0 - @A * @A)"), sort=6, **k)
    E(s, "Core", mat=m("MI_Core"), t0=0.0, life=TD + 0.1, size=210, pos=CORE,
      grow=f"((0.55 + 0.55 * {G(P1, 0.04, '@AGE')} + 0.7 * {G(P2, 0.04, '@AGE')}) * (0.94 + 0.06 * sin(@AGE * 70.0)) * (1.0 - 0.65 * saturate((@AGE - {TD - 0.12}) / 0.1)) + 2.4 * saturate((@AGE - {TD}) / 0.07))",
      color=colmix(1.2, 0.25, f"saturate(@AGE * 10.0) * (1.0 - saturate((@AGE - {TD + 0.02}) / 0.08))"),
      update=[("Particles.CameraOffset", "float", "90.0 * @S")], sort=8, **k)
    E(s, "CoreGround", r="mesh", mesh=PLANE, mat=m("MI_Ground"), t0=0.0, life=TD + 0.05, size=560, pos="@O + float3(0, 0, 4)",
      grow=f"(0.6 + 0.25 * {G(P1, 0.05, '@AGE')} + 0.35 * {G(P2, 0.05, '@AGE')})", color=col(1.0, "saturate(@AGE * 6.0) * (1.0 - @A)"), sort=1, **k)
    E(s, "PulseLight", r="light", bursts=[(1, P1 - 0.02), (1, P2 - 0.02)], life=0.14, size=520, pos=CORE, hq=True,
      color=f"float4(@C.rgb * 9.0 * {FADE2}, 1.0)", **k)
    E(s, "SteamPre", mat=m("MI_Steam"), bursts=[(10, P1), (12, P2)], life=(0.4, 0.65), size=(55, 95), aspect=1.8, align="vel",
      pos=f"@O + {SLOT} * 215.0 * @S + float3(0, 0, 100) * @S", vel=f"({SLOT} * {E_rng((260, 520))} + float3(0, 0, 140)) * @S", drag=3.0,
      color=STEAM, grow="(0.6 + 0.9 * sqrt(@A))", sort=3, **k)
    # ------------------------------------------------ detonation
    E(s, "Flash", mat=m("MI_Flash"), t0=TD, life=0.12, size=440, pos=CORE, color=colmix(1.0, 0.2, FADE2), grow="(0.6 + 0.6 * @A)",
      update=[("Particles.CameraOffset", "float", "120.0 * @S")], sort=9, **k)
    E(s, "Shock", r="mesh", mesh=PLANE, mat=m("MI_Shock"), t0=TD, life=0.8, size="2.0 * @RAD / @S", pos="@O + float3(0, 0, 6)",
      grow=f"(0.06 + 0.94 * {EXPO('@A * 2.2')})", orient=yaw_quat("@M * 6.283"), color=col(1.0, "1.0 - @A"), sort=2, **k)
    E(s, "ShockEcho", r="mesh", mesh=PLANE, mat=m("MI_Shock"), t0=TD + 0.09, life=0.6, size="1.35 * @RAD / @S", pos="@O + float3(0, 0, 5)",
      grow=f"(0.05 + 0.95 * {EXPO('@A * 2.0')})", orient=yaw_quat("@M * 6.283"), color=col(0.8, "0.7 * (1.0 - @A)"), sort=2, **k)
    E(s, "HexGrid", r="mesh", mesh=PLANE, mat=m("MI_HexGrid"), t0=TD - 0.01, life=1.5, size="1.05 * @RAD / @S", pos="@O + float3(0, 0, 3)",
      grow=f"(0.55 + 0.45 * {EXPO('@AGE * 9.0')})", orient=yaw_quat("0.0"), color=col(1.0, "pow(1.0 - @A, 0.8)"), sort=1, **k)
    E(s, "Sparks", mat=m("MI_Spark"), t0=TD, count=70, life=(0.45, 0.9), size=(9, 16), aspect=5.0, align="vel",
      pos=CORE, vel=f"(normalize({RANDDIR} * float3(1, 1, 0.55) + float3(0, 0, 0.25))) * {E_rng((900, 2300))} * @S", gravity=1300, drag=1.6,
      color=col(1.0, "saturate((1.0 - @A) * 2.0)"), grow="(1.0 - 0.5 * @A)", sort=7, **k)
    E(s, "Droplets", mat=m("MI_Drop"), t0=TD + 0.02, count=18, life=(0.6, 1.0), size=(16, 30),
      pos=CORE, vel=f"({RINGDIR} * {E_rng((300, 800))} + float3(0, 0, {E_rng((500, 1000))})) * @S", gravity=1900, drag=0.6,
      color=col(1.0, "saturate((1.0 - @A) * 3.0)"), grow="(1.0 - 0.6 * @A)", sort=7, **k)
    E(s, "Shards", mat=m("MI_Shard"), t0=TD + 0.01, count=22, life=(0.7, 1.1), size=(26, 52), rot=True, spin=520.0,
      pos=f"@O + {RINGDIR} * 130.0 * @S + float3(0, 0, 80) * @S", vel=f"({RINGDIR} * {E_rng((700, 1500))} + float3(0, 0, {E_rng((250, 750))})) * @S",
      gravity=1600, drag=1.0, color=col(1.0, "1.0 - @A * @A"), sort=6, **k)
    E(s, "SteamJet", mat=m("MI_Steam"), t0=TD + 0.01, count=26, life=(0.6, 1.0), size=(110, 190), aspect=1.9, align="vel",
      pos=f"@O + {SLOT} * 230.0 * @S + float3(0, 0, 80) * @S", vel=f"({SLOT} * {E_rng((1100, 1900))} + float3(0, 0, 90)) * @S", drag=3.5,
      color=STEAM, grow="(0.5 + 1.0 * sqrt(@A))", sort=3, **k)
    E(s, "Smoke", mat=m("MI_Steam"), t0=TD + 0.06, count=12, life=(1.0, 1.5), size=(160, 260), rot=True, spin=20.0,
      pos=f"@O + {RINGDIR} * 90.0 * @S + float3(0, 0, 60) * @S", vel=f"({RINGDIR} * {E_rng((200, 420))} + float3(0, 0, 120)) * @S", drag=1.8,
      color="float4(lerp(float3(0.05, 0.055, 0.07), @C.rgb * 0.06, 0.4), 0.75 * saturate(@A * 6.0) * (1.0 - @A))",
      grow="(0.5 + 0.8 * sqrt(@A))", sort=2, **k)
    E(s, "DetLight", r="light", t0=TD, life=0.4, size=1200, pos=CORE, hq=True,
      color=f"float4(lerp(@C.rgb, {COMP}, 0.5) * 16.0 * {FADE2}, 1.0)", **k)
