"""NS_TribalArrowRain: aiming flare -> arrow shot up -> teal glyph ring on the ground -> staggered light beams and
arrow streaks rain into the ring with gold ground sparks -> radial blast of long light rays with dark dust ->
teal crack web left on the ground that erodes away.

Origin = centre of the area (User.Radius). The archer is assumed to stand behind it along -SystemXAxis.
Gold accents are User.Color hue-rotated in the material (HueShift), so the whole effect recolours.
"""
import math, os, sys
from refkit import *
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from fxmat import master, yaw_mul, yaw_pitch, qa

KEY = "tribal"
NAME = "NS_TribalArrowRain"
TA, TU, TG, TB0, TB1, TX = 0.0, 0.28, 0.12, 0.55, 1.05, 1.32     # aim, shot up, glyph, beams start/end, blast
MOMENTS = [0.20, 0.33, 0.55, 0.72, 0.92, 1.12, 1.36, 1.50, 2.20]
SPACING = 2000
MM = f"{KEY}/M_TR_FX"
TEAL = (0.0, 0.62, 0.55)
GOLD = -2.27                       # hue rotation teal -> gold (rad)


def assets():
    import_private(KEY)
    master(KEY, "M_TR_FX")

    def mi(n, tex=None, **k):
        mi_private(KEY, n, MM, k, {"Tex": f"{KEY}/{tex}"} if tex else None)
    gold = dict(HueShift=GOLD, RampLo=2.0, RampHi=3.0, SecGain=1.0)          # always the gold secondary
    mi("MI_Flare", "T_TR_Flare", Intensity=1.3, HotCore=1.0, HotPower=2.5, HotSat=0.3, Opac=0.3, DepthFade=10, **gold)
    mi("MI_Soft", "T_TR_Soft", Intensity=0.7, HotCore=0.0, HueShift=0.0, RampHi=1.0, Opac=0.12, DepthFade=40)
    mi("MI_SoftGold", "T_TR_Soft", Intensity=0.8, HotCore=0.0, Opac=0.12, DepthFade=40, **gold)
    mi("MI_Glint", "T_TR_Glint", Intensity=1.4, HotCore=0.7, HotPower=3, HotSat=0.4, Opac=0.4, DepthFade=10, **gold)
    mi("MI_GlintTeal", "T_TR_Glint", Intensity=1.4, HotCore=0.4, HotPower=3, HotSat=0.5, RampHi=0.6, Opac=0.4, DepthFade=10)
    mi("MI_SparkGold", "T_TR_Comet", Intensity=1.6, HotCore=0.8, HotPower=3, HotSat=0.4, Opac=0.4, DepthFade=5, **gold)
    mi("MI_SparkTeal", "T_TR_Comet", Intensity=1.6, HotCore=0.4, HotPower=3, HotSat=0.5, RampHi=0.7, Opac=0.4, DepthFade=5)
    mi("MI_StreakCore", None, Mode=2, SweepT=0.5, HeadEnd=1.0, Tail=0.6, Catch=1.0, CatchStart=0.45, HeadSoft=0.03, TailPow=1.3, FacePow=1.2,
       Intensity=1.6, HotCore=1.0, HotPower=3, HotSat=0.35, Opac=0.6, ErStart=0.6, ErU=0.0, ErV=1.5, DepthFade=5, **gold)
    mi("MI_StreakTeal", None, Mode=2, SweepT=0.55, HeadEnd=1.0, Tail=0.7, Catch=1.0, CatchStart=0.4, HeadSoft=0.08, TailPow=1.6, FacePow=2.6,
       Intensity=1.2, HotCore=0.0, HueShift=0.0, RampHi=1.0, Opac=0.35, NoiseMul=0.6, NU=3, NV=1, Pan=2, ErStart=0.45, ErU=0.0, ErV=1.0, DepthFade=5)
    mi("MI_Glyph", "T_TR_Glyph", Intensity=0.9, HotCore=0.25, HotPower=3, HotSat=0.5, RampLo=0.05, RampHi=0.6, Opac=0.5,
       WashWhite=0.0, WashK=0.06, WashOpac=0.02, ErStart=0.75, ErSoft=0.3, ErU=3, ErV=3, DepthFade=2)
    mi("MI_BeamTeal", "T_TR_Beam", Intensity=1.1, HotCore=0.0, HueShift=0.0, RampHi=0.8, Opac=0.3, NoiseMul=0.4, NU=1, NV=0.4,
       ErStart=0.4, ErSoft=0.3, ErU=1, ErV=0.3, DepthFade=20)
    mi("MI_BeamCore", "T_TR_Beam", Intensity=1.8, HotCore=1.1, HotPower=3, HotSat=0.35, Opac=0.35, ErStart=0.5, ErSoft=0.3, ErU=1, ErV=0.3, DepthFade=20, **gold)
    mi("MI_Crack", "T_TR_Crack", Intensity=1.1, HotCore=0.25, HotPower=3, HotSat=0.5, RampLo=0.05, RampHi=0.5, Opac=0.6,
       BodyHue=0.0, BodyK=0.02, BodyOpac=0.7, WashWhite=0.0, WashK=0.04, WashOpac=0.0, ErStart=0.25, ErSoft=0.3, ErU=2.5, ErV=2.5, DepthFade=2)
    mi("MI_Dust", "T_TR_Puff", Intensity=0.6, HotCore=0.0, RampLo=-1, RampHi=-0.5, Opac=0.6, Warp=0.12, ErStart=0.15, ErSoft=0.35,
       ErU=2, ErV=2, DepthFade=30)
    mi("MI_DustRing", "T_TR_DustRing", Intensity=0.6, HotCore=0.0, RampLo=-1, RampHi=-0.5, Opac=0.55, Warp=0.06, NU=2, NV=2,
       ErStart=0.2, ErSoft=0.35, ErU=3, ErV=3, DepthFade=8)
    mi("MI_Ground", "T_TR_Soft", Intensity=0.3, HotCore=0.0, RampHi=1.0, Opac=0.04, DepthFade=2)


# ---------------------------------------------------------------- geometry (HLSL)
XA = "normalize(float3(Engine.Owner.SystemXAxis.xy, 0.0) + float3(0.001, 0, 0))"
ARCHER = f"(@O - {XA} * (@RAD + 300.0 * @S))"
BOW = f"({ARCHER} + ({XA} * 50.0 + float3(0, 0, 150.0)) * @S)"
SKY = f"({ARCHER} + ({XA} * 260.0 + float3(0, 0, 1300.0)) * @S)"
UDX = f"({SKY} - {BOW})"
SPH = "normalize(float3(@M - 0.5, @R - 0.5, @Q - 0.5) + float3(0.001, 0, 0))"
DISC = "(float3(cos(@M * @TAU), sin(@M * @TAU), 0.0) * sqrt(@R))"           # uniform point in the unit disc
# beams: position is a function of the spawn time, so the teal fringe, the gold core and the ground hit share it
BXY = "(float3(sin(@EA * 37.31 + 1.7), sin(@EA * 53.17 + 0.4), 0.0) * 0.62 * @RAD)"
BEAMS = [TB0 + i * (TB1 - TB0) / 11 + (0.013 * ((i * 7) % 3) - 0.013) for i in range(12)]
TW = "(0.55 + 0.45 * sin(@AGE * 41.0 + @R * 40.0))"
DUSTC = "float3(0.10, 0.115, 0.12)"


@system(NAME, 3.0, user=("Color", "Scale", "Radius"), color=TEAL, radius=350.0, bounds=(1300, 1300, 1600))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    m = lambda n: f"{KEY}/{n}"
    msh = lambda n: f"{KEY}/{n}"
    # ------------------------------------------------ aim: motes gather, flare swells and pops, arrow goes up
    E(s, "AimGather", mat=m("MI_SparkTeal"), bursts=[(8, 0.0), (8, 0.08), (6, 0.15)], life=(0.14, 0.2), size=(6, 10), aspect=4.0, align="vel",
      keep_pos=True, pos=f"{BOW} + {SPH} * (90.0 + 70.0 * @Q) * @S", vel=SPH,
      update=[("Particles.Position", "pos", f"lerp(@P0, {BOW}, @A * @A)"), ("Particles.Velocity", "vec3", f"normalize({BOW} - @P0 + 0.001)")],
      color=col(1.0, "saturate(@A * 4.0)"), sort=6, **k)
    E(s, "AimFlare", mat=m("MI_Flare"), t0=TA, life=TU + 0.1, size=340, pos=BOW,
      grow="(0.25 + 0.75 * @A * @A + 0.6 * saturate((@A - 0.7) / (0.75 - 0.7)) * (1.0 - saturate((@A - 0.75) / (1.0 - 0.75))))",
      color=col(1.0, "saturate(@A * 3.0) * (1.0 - saturate((@A - 0.8) / (1.0 - 0.8)))"), sort=9, **k)
    E(s, "AimHalo", mat=m("MI_Soft"), t0=TA, life=TU + 0.12, size=260, pos=BOW, grow="(0.4 + 0.6 * @A)", color=col(1.0, "sqrt(@A) * (1.0 - saturate((@A - 0.75) / (1.0 - 0.75)))"), sort=3, **k)
    LEN = f"length({UDX})"
    for n, mat, w, life, sort in (("UpCore", "MI_StreakCore", 0.06, 0.3, 7), ("UpTeal", "MI_StreakTeal", 0.22, 0.36, 5)):
        E(s, n, r="mesh", mesh=msh("SM_TR_Streak"), mat=m(mat), t0=TU, life=life, size=100, pos=BOW,
          orient=yaw_pitch(f"atan2({UDX}.y, {UDX}.x)", f"atan2({UDX}.z, length({UDX}.xy))"),
          update=[("Particles.Scale", "vec3", f"float3({LEN} * 0.01, {w} * @S, {w} * @S)")], color=col(1.0, "1.0"), sort=sort, **k)
    # ------------------------------------------------ glyph ring marks the area
    E(s, "Glyph", r="mesh", mesh=PLANE, mat=m("MI_Glyph"), t0=TG, life=1.55, size="2.25 * @RAD / @S", pos="@O + float3(0, 0, 4)",
      rot=True, spin=0.25, grow="(1.06 - 0.06 * saturate((@A - 0.0) / (0.3 - 0.0)))",
      color=col(1.0, "saturate((@A - 0.0) / (0.22 - 0.0)) * (0.75 + 0.25 * saturate((@A - 0.25) / (0.32 - 0.25)))"), sort=1, **k)
    E(s, "AreaGlow", r="mesh", mesh=PLANE, mat=m("MI_Ground"), t0=TG + 0.1, life=1.3, size="2.6 * @RAD / @S", pos="@O + float3(0, 0, 3)",
      color=col(1.0, "saturate((@A - 0.0) / (0.4 - 0.0)) * (1.0 - saturate((@A - 0.75) / (1.0 - 0.75)))"), sort=0, **k)
    # ------------------------------------------------ rain: staggered beams, falling arrow streaks, gold ground sparks
    bb = [(1, t) for t in BEAMS]
    BP = f"(@O + {BXY})"
    BEAM_UP = [("Particles.SpriteSize", "vec2", "float2(Particles.KWSize * (1.0 - 0.7 * @A), Particles.KWSize * 18.0 * (0.25 + 0.75 * saturate(@A * 5.0)))")]
    E(s, "BeamTeal", mat=m("MI_BeamTeal"), bursts=bb, life=0.34, size=70, align="vel", vel="float3(0, 0, -1)",
      pos=f"{BP} + float3(0, 0, 420.0) * @S", update=BEAM_UP, color=col(1.0, "1.0 - @A * @A"), sort=4, **k)
    E(s, "BeamCore", mat=m("MI_BeamCore"), bursts=bb, life=0.24, size=30, align="vel", vel="float3(0, 0, -1)",
      pos=f"{BP} + float3(0, 0, 420.0) * @S", update=[("Particles.SpriteSize", "vec2", "float2(Particles.KWSize * (1.0 - 0.6 * @A), Particles.KWSize * 60.0 * (0.25 + 0.75 * saturate(@A * 5.0)))")],
      color=col(1.0, "1.0 - @A"), sort=6, **k)
    E(s, "BeamHit", mat=m("MI_Glint"), bursts=bb, life=0.18, size=200, pos=f"{BP} + float3(0, 0, 20) * @S",
      spawn=[("Particles.SpriteRotation", "float", "(@R - 0.5) * 20.0")], color=col(1.0, FADE2), grow=f"(0.5 + 0.6 * {EASE})", sort=8, **k)
    E(s, "Rain", mat=m("MI_SparkGold"), rate=f"55.0 * step({TB0}, @EA) * step(@EA, {TB1 + 0.1})", life=0.24, size=(10, 16), aspect=14.0, align="vel",
      pos=f"@O + {DISC} * @RAD * 0.85 + float3(-0.25, 0.1, 1.0) * 840.0 * @S", vel="float3(0.25, -0.1, -1.0) * 3500.0 * @S",
      color=col(1.0, "1.0"), sort=6, **k)
    E(s, "Crackle", mat=m("MI_SparkGold"), rate=f"90.0 * step({TB0 + 0.1}, @EA) * step(@EA, {TX})", life=(0.08, 0.2), size=(14, 26), aspect=2.5, rot=True,
      pos=f"@O + {DISC} * @RAD * 0.85 + float3(0, 0, 8) * @S", color=col(1.0, f"{TW}"), sort=5, **k)
    E(s, "RainGlints", mat=m("MI_GlintTeal"), rate=f"40.0 * step({TB0}, @EA) * step(@EA, {TX})", life=(0.4, 0.8), size=(8, 15), rot=True,
      pos=f"@O + {DISC} * @RAD * 0.9 + float3(0, 0, 20.0 + 160.0 * @Q) * @S", vel="float3(0, 0, 40.0) * @S", drag=1.0,
      color=col(1.0, f"saturate((1.0 - @A) * 2.0) * {TW}"), sort=5, **k)
    # ------------------------------------------------ blast: flash, long radial rays, dark dust ring + puffs
    C0 = "(@O + float3(0, 0, 40) * @S)"
    E(s, "BlastFlash", mat=m("MI_Flare"), t0=TX, life=0.16, size=700, pos=f"{C0} + float3(0, 0, 40) * @S", color=col(1.0, FADE2),
      grow=f"(0.6 + 0.6 * {EASE})", update=[("Particles.CameraOffset", "float", "100.0 * @S")], sort=9, **k)
    E(s, "BlastGlow", mat=m("MI_SoftGold"), t0=TX, life=0.3, size="1.9 * @RAD / @S", pos=C0, color=col(1.0, FADE2), grow=f"(0.5 + 0.6 * {EASE})", sort=3, **k)
    RAY = "(float3(cos(@M * @TAU) * cos(0.25 + 0.95 * @R), sin(@M * @TAU) * cos(0.25 + 0.95 * @R), sin(0.25 + 0.95 * @R)))"
    for n, mat, cnt, sz in (("RaysGold", "MI_SparkGold", 14, (22, 34)), ("RaysTeal", "MI_SparkTeal", 16, (26, 40))):
        E(s, n, mat=m(mat), bursts=[(cnt // 2, TX), (cnt - cnt // 2, TX + 0.03)], life=(0.22, 0.38), size=sz, aspect=24.0, align="vel",
          pos=f"{C0} + {RAY} * 60.0 * @S", vel=f"{RAY} * {E_rng((2600, 4200))} * @S", drag=2.5,
          color=col(1.0, "saturate((1.0 - @A) * 1.6)"), grow="(1.0 - 0.5 * @A)", sort=7, **k)
    E(s, "DustRing", r="mesh", mesh=PLANE, mat=m("MI_DustRing"), t0=TX + 0.03, life=0.9, size="3.2 * @RAD / @S", pos="@O + float3(0, 0, 6)", rot=True,
      color=f"float4(lerp({DUSTC}, @C.rgb * 0.12, 0.3), 0.9 * (1.0 - @A))", grow=f"(0.2 + 0.8 * {EASE})", sort=2, **k)
    E(s, "Dust", mat=m("MI_Dust"), t0=TX + 0.03, count=18, life=(0.8, 1.3), size=(200, 320), rot=True, spin=25.0,
      pos=f"@O + {RINGDIR} * 0.3 * @RAD + float3(0, 0, 40) * @S", vel=f"({RINGDIR} * {E_rng((380, 700))} + float3(0, 0, 60)) * @S", drag=2.2,
      color=f"float4(lerp({DUSTC}, @C.rgb * 0.1, 0.3), 0.85 * saturate(@A * 6.0) * (1.0 - @A))", grow="(0.5 + 0.8 * sqrt(@A))", sort=1, **k)
    # ------------------------------------------------ after: crack web erodes, motes rise
    E(s, "Cracks", r="mesh", mesh=PLANE, mat=m("MI_Crack"), t0=TX + 0.02, life=1.45, size="2.3 * @RAD / @S", pos="@O + float3(0, 0, 5)", rot=True,
      color="float4(@C.rgb * (0.08 + 1.3 * (1.0 - @A) * (1.0 - 0.6 * @A)), saturate(@A / 0.03))", sort=1, **k)
    E(s, "Motes", mat=m("MI_GlintTeal"), t0=TX + 0.08, count=26, life=(0.8, 1.4), size=(8, 15), rot=True,
      pos=f"@O + {DISC} * @RAD + float3(0, 0, 10.0 + 60.0 * @Q) * @S", vel=f"float3(0, 0, {E_rng((30, 110))}) * @S", curl=(120, 0.02), drag=1.0,
      color=col(1.0, f"saturate(@A * 8.0) * (1.0 - @A) * {TW}"), sort=5, **k)
    # ------------------------------------------------ lights
    E(s, "AimLight", r="light", t0=TU - 0.1, life=0.25, size=400, pos=BOW, hq=True, color=f"float4(@C.rgb * 6.0 * sin(@A * 3.1416), 1.0)", **k)
    E(s, "RainLight", r="light", t0=TB0, life=TX - TB0 + 0.05, size="1.8 * @RAD / @S", pos="@O + float3(0, 0, 150) * @S", hq=True,
      color=f"float4(@C.rgb * 4.0 * (0.6 + 0.4 * sin(@AGE * 47.0)) * (1.0 - @A * @A), 1.0)", **k)
    E(s, "BlastLight", r="light", t0=TX, life=0.4, size="3.0 * @RAD / @S", pos="@O + float3(0, 0, 160) * @S", hq=True,
      color=f"float4(@C.rgb * 10.0 * {FADE2}, 1.0)", **k)
