"""NS_AbsoluteZero (glacia, F Absolute Zero; Impact anchor, User.Radius = 300).

Shape to remember: a FROZEN CLOCK. A jagged frost ring races out and a dark 'stopped time' dial with 12 ticks settles on the
ground; frost-flowers (six-armed dendrites) grow across it; a frost clock-hand sweeps once clockwise from 12 and each hour
it passes snaps a hexagonal ice prism up out of the ground (tall ones at 12/3/6/9), until the hand STOPS back at 12
(0.58 s). Everything hangs frozen - the glitter in the air stops moving - then at 1.05 s all twelve prisms, the hand and the
flowers SHATTER in one beat: shards fly, a radial splash of ice streaks, glitter rains down, mist rolls out.
Value: dark navy alpha dial under everything, lit ice prisms (sun-shaded facets + bright edges), saturated ice-blue glow.
"""
import os, sys, importlib.util
from refkit import *
_s = importlib.util.spec_from_file_location("gla_fxmat", os.path.join(os.path.dirname(os.path.abspath(__file__)), "fxmat.py"))
FX = importlib.util.module_from_spec(_s); _s.loader.exec_module(FX)

NAME, K = "NS_AbsoluteZero", "sig_glacia"
MOMENTS = [0.07, 0.2, 0.36, 0.52, 0.66, 0.95, 1.08, 1.2, 1.5]
SPACING = 1300
GLACIA = (0.2, 0.65, 0.97)            # 7DD3FC in linear
T0, DT = 0.10, 0.04                   # hand starts at 12, one hour every DT
TSTOP = T0 + 12 * DT                  # 0.58: hand back at 12, time stops
TSH = 1.05                            # shatter


def assets():
    import_private(K, tiling=("T_GlIce",))
    FX.fx_master(K)
    FX.solid_master(K)
    fx = lambda n, tex, **k: mi_private(K, n, f"{K}/M_FX", k, {"Tex": f"{K}/{tex}"})
    fx("MI_Shade", "T_GlShade", Intensity=0.05, Opacity=0.62, HotAmt=0.9, HotWhite=0.3, Erode=1, Soft=0.35, DepthFade=2)
    fx("MI_Front", "T_GlFront", Intensity=0.7, Opacity=0.35, HotAmt=1.4, HotWhite=0.5, Erode=0, DepthFade=2)
    fx("MI_Flowers", "T_GlFlowers", Intensity=0.55, Opacity=0.5, HotAmt=1.1, HotWhite=0.35, Erode=1, Soft=0.12, EdgeGlow=0.6, DepthFade=2)
    fx("MI_Hand", "T_GlHand", Intensity=0.8, Opacity=0.35, HotAmt=1.6, HotWhite=0.6, Erode=0, DepthFade=2)
    fx("MI_Burst", "T_GlBurst", Intensity=0.8, Opacity=0.3, HotAmt=1.4, HotWhite=0.5, Erode=1, Soft=0.3, DepthFade=2)
    fx("MI_Mist", "T_GlMist", GX=2, GY=2, Intensity=0.45, Opacity=0.35, HotAmt=0.3, HotWhite=0.3, Erode=0.8, Soft=0.5, DepthFade=60)
    fx("MI_Glint", "T_GlGlint", Intensity=1.0, Opacity=0.0, HotAmt=1.6, HotWhite=0.6, Erode=0, DepthFade=5)
    mi_private(K, "MI_Ice", f"{K}/M_Solid",
               dict(TU=1, TV=1, NV=1.5, Dissolve=1, BaseLo=0.10, BaseHi=0.62, Sat=1.15, RimK=1.0, FresExp=2.5, GrooveK=0.9,
                    HotWhite=0.5, BurnK=3.0, FlashRate=7, FlashAmt=1.0, Roughness=0.12, Specular=0.9, Intensity=1.0),
               {"Tex": f"{K}/T_GlIce"})


EA_ON = f"saturate((@EA - {TSH}) / 0.06)"           # 0 before the shatter, 1 just after
YAW0 = "atan2(Engine.Owner.SystemXAxis.y, Engine.Owner.SystemXAxis.x)"        # 12 o'clock = cast facing
HAND_YAW = f"({YAW0} + 6.2831853 * saturate((@EA - {T0}) / {12 * DT}))"       # + yaw = clockwise seen from above


@system(NAME, 2.0, user=("Color", "Scale", "Radius"), color=GLACIA, radius=300.0, bounds=(900, 900, 700))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    P = lambda n: f"{K}/{n}"
    # ------------------------------------------------ stopped-time dial + racing frost front + frost flowers
    E(s, "Shade", r="mesh", mesh=PLANE, mat=P("MI_Shade"), life=1.75, size="2.2 * @RAD / @S", pos="@O + float3(0,0,2)",
      grow="(0.7 + 0.3 * (1.0 - pow(1.0 - saturate(@AGE * 5.0), 3.0)))",
      color=col(1.0, f"saturate(@AGE * 6.0) * (1.0 - saturate((@AGE - {TSH + 0.15}) / 0.5))"), sort=0, **k)
    E(s, "Front", r="mesh", mesh=PLANE, mat=P("MI_Front"), life=0.42, size="2.3 * @RAD / @S", pos="@O + float3(0,0,4)",
      grow="(0.06 + 0.94 * (1.0 - pow(1.0 - saturate(@AGE / 0.24), 3.0)))", color=col(1.0, "1.0 - pow(saturate((@AGE - 0.18) / 0.24), 1.5)"), sort=2, **k)
    E(s, "Flowers", r="mesh", mesh=PLANE, mat=P("MI_Flowers"), t0=0.08, life=1.65, size="2.15 * @RAD / @S", pos="@O + float3(0,0,3)",
      color=f"float4(@C.rgb * (1.0 + 1.6 * {EA_ON} * (1.0 - saturate((@EA - {TSH}) / 0.25))), "
            f"(1.0 - pow(1.0 - saturate(@AGE / 0.6), 2.0)) * (1.0 - saturate((@EA - {TSH + 0.05}) / 0.5)))", sort=1, **k)
    # ------------------------------------------------ the clock hand (pivot at the centre, sweeps once, stops at 12)
    E(s, "Hand", r="mesh", mesh=PLANE, mat=P("MI_Hand"), t0=T0 - 0.02, life=TSH - T0 + 0.1, size="0.98 * @RAD / @S",
      pos="@O", update=[("Particles.Position", "pos", f"@O + float3(cos({HAND_YAW}), sin({HAND_YAW}), 0.0) * @RAD * 0.49 + float3(0,0,7)")],
      orient=FX.qz(HAND_YAW),
      color=f"float4(@C.rgb * (1.0 + 1.5 * saturate(1.0 - abs(@EA - {TSTOP}) * 12.0)), saturate(@AGE * 12.0) * (1.0 - {EA_ON}))", sort=4, **k)
    E(s, "StopGlint", mat=P("MI_Glint"), t0=TSTOP, life=0.22, size=220, pos="@O + float3(0,0,30)", rot=True,
      color=colmix(1.0, 0.3, FADE2), grow="(0.6 + 0.6 * @A)", sort=8, **k)
    # ------------------------------------------------ twelve hour prisms, snapped up by the passing hand
    idx = "Particles.KWI"
    hgt = (f"(lerp(0.42 + 0.08 * ({idx} - 2.0 * floor({idx} * 0.5)), 0.6, step({idx} - 3.0 * floor({idx} / 3.0), 0.1))"
           f" + 0.15 * step({idx}, 0.1))")
    snap = "((1.0 - pow(1.0 - saturate(@AGE / 0.07), 3.0)) + 0.14 * sin(saturate(@AGE / 0.2) * 3.14159))"
    E(s, "Dial", r="mesh", mesh=P("SM_GlDial"), mat=P("MI_Ice"), bursts=[(1, T0 + i * DT) for i in range(12)], life=2.0,
      size="@RAD / @S", pos="@O", spawn=[(idx, "float", f"floor((@EA - {T0}) / {DT} + 0.03)")],
      orient=FX.qz(f"({YAW0} + 6.2831853 * {idx} / 12.0)"), axes=f"float3(0.9 + 0.1 * {snap}, 0.9 + 0.1 * {snap}, {hgt} * {snap})",
      color=f"float4(@C.rgb, 1.0 - {EA_ON})", sort=3, **k)
    FX.shadows_on(s, "Dial")
    E(s, "SnapGlints", mat=P("MI_Glint"), bursts=[(1, T0 + i * DT + 0.03) for i in range(12)], life=0.16, size=(110, 150), rot=True,
      pos="@O", spawn=[("Particles.Position", "pos",
                        f"@O + float3(cos({YAW0} + 6.2831853 * floor((@EA - {T0} - 0.03) / {DT} + 0.03) / 12.0), sin({YAW0} + 6.2831853 * floor((@EA - {T0} - 0.03) / {DT} + 0.03) / 12.0), 0.0) * @RAD + float3(0,0,90) * @S")],
      color=colmix(1.0, 0.3, FADE2), sort=8, **k)
    # ------------------------------------------------ frozen glitter: drifts up, STOPS dead at TSTOP, falls at the shatter
    E(s, "Frozen", mat=P("MI_Glint"), rate=110, t0=0.05, t1=TSTOP, life=TSH + 0.7, size=(9, 18), rot=True, keep_pos=True,
      pos=f"@O + {RINGDIR} * @RAD * sqrt(@R) * 0.95 + float3(0,0,10)",
      spawn=[("Particles.KWT", "float", "@EA")],
      update=[("Particles.Position", "pos",
               f"@P0 + float3((@Q - 0.5) * 60.0, (@M - 0.5) * 60.0, 260.0) * min(@AGE, max({TSTOP} - Particles.KWT, 0.0)) * @S"
               f" - float3(0, 0, 700.0) * pow(max(@EA - {TSH}, 0.0), 2.0)")],
      color=colmix(1.0, 0.3, f"saturate(@AGE * 8.0) * (1.0 - saturate((@EA - {TSH + 0.25}) / 0.4))"), sort=6, **k)
    # ------------------------------------------------ SHATTER
    E(s, "Shards", r="mesh", mesh=P("SM_GlShard1"), mat=P("MI_Ice"), t0=TSH, count=34, life=(0.45, 0.8), size=(18, 36),
      pos=f"@O + {RINGDIR} * @RAD * (0.95 + 0.1 * @R) + float3(0, 0, (20.0 + 170.0 * @Q) * @S)",
      vel=f"({RINGDIR} * {E_rng((150, 600))} + float3(0,0,{E_rng((150, 650))})) * @S", gravity=1600, drag=0.5,
      color="float4(@C.rgb, 1.0 - pow(@A, 3.0))",
      orient="float4(normalize(float3(@M - 0.5, @R - 0.5, @Q - 0.4)) * sin(0.5 * (@M * 6.28 + 10.0 * @AGE)), cos(0.5 * (@M * 6.28 + 10.0 * @AGE)))", sort=3, **k)
    E(s, "ShardsIn", r="mesh", mesh=P("SM_GlShard2"), mat=P("MI_Ice"), t0=TSH, count=12, life=(0.4, 0.6), size=(10, 20),
      pos=f"@O + {RINGDIR} * @RAD * 0.95 + float3(0, 0, (40.0 + 120.0 * @Q) * @S)",
      vel=f"(-{RINGDIR} * {E_rng((200, 500))} + float3(0,0,{E_rng((300, 700))})) * @S", gravity=1800, drag=0.4,
      color="float4(@C.rgb, 1.0 - pow(@A, 3.0))",
      orient="float4(normalize(float3(@R - 0.5, @M - 0.5, @Q - 0.4)) * sin(0.5 * (@R * 6.28 + 12.0 * @AGE)), cos(0.5 * (@R * 6.28 + 12.0 * @AGE)))", sort=3, **k)
    E(s, "Splash", r="mesh", mesh=PLANE, mat=P("MI_Burst"), t0=TSH, life=0.45, size="2.6 * @RAD / @S", pos="@O + float3(0,0,5)", rot=True,
      grow=f"(0.7 + 0.3 * {EASE})", color=col(1.0, "1.0 - @A * @A"), sort=2, **k)
    E(s, "ShatterRing", r="mesh", mesh=PLANE, mat=P("MI_Front"), t0=TSH - 0.01, life=0.28, size="2.3 * @RAD / @S", pos="@O + float3(0,0,8)",
      rot=True, grow=f"(0.88 + 0.22 * {EASE})", color=col(1.6, "1.0 - @A"), sort=3, **k)
    E(s, "Glitter", mat=P("MI_Glint"), t0=TSH, count=46, life=(0.5, 1.0), size=(12, 26), rot=True,
      pos=f"@O + {RINGDIR} * @RAD * (0.9 + 0.15 * @R) + float3(0, 0, (20.0 + 190.0 * @Q) * @S)",
      vel=f"({RANDDIR_UP} * {E_rng((150, 500))}) * @S", drag=2.0, gravity=500,
      color=colmix(1.0, 0.3, "(1.0 - @A) * (0.6 + 0.4 * sin(@AGE * 40.0 + @M * 30.0))"), sort=7, **k)
    E(s, "Mist", mat=P("MI_Mist"), t0=TSH + 0.02, count=12, life=(0.6, 0.9), size=(160, 240), rot=True, spin=20,
      pos=f"@O + {RINGDIR} * @RAD * 0.95 + float3(0,0,25)", vel=f"({RINGDIR} * {E_rng((180, 320))} + float3(0,0,30)) * @S", drag=2.5,
      color=col(1.0, "0.5 * saturate(@A * 8.0) * (1.0 - @A)"), grow="(0.6 + 0.7 * sqrt(@A))", sort=5, **k)
    light(s, "ColdLight", c, L, t0=0.05, radius=900, life=TSH, k=5.0, z=220, a="saturate(@A * 6.0)")
    light(s, "ShatterLight", c, L, t0=TSH, radius=1100, life=0.35, k=14.0, z=180)
