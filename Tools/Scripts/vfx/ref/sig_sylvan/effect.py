"""NS_ThornSnare (sylvan, W Thorn Snare root; Impact anchor, User.Radius = snare radius, default 185).

Shape to remember: a CAGE OF THORNED VINES. The ground tears open in a ring, 5 thick arching vines burst out of it one
after another and hook over the target's head, 3 thinner vines creep in and coil round its legs, short tendrils curl at
the rim. At 0.40 s the cage SNAPS tighter (squeeze + thorn glints + leaves shed), holds, then the vines withdraw tip-first
into the ground and the torn earth erodes.
Value: vines are LIT solid meshes (dark saturated green bark, bright green sap veins / thorn tips / growing front), ground is
a dark alpha-blended soil ring with green glowing cracks, so it reads on the bright arena floor.
"""
import os, sys, importlib.util
from refkit import *
_s = importlib.util.spec_from_file_location("syl_fxmat", os.path.join(os.path.dirname(os.path.abspath(__file__)), "fxmat.py"))
FX = importlib.util.module_from_spec(_s); _s.loader.exec_module(FX)

NAME, K = "NS_ThornSnare", "sig_sylvan"
MOMENTS = [0.06, 0.13, 0.22, 0.34, 0.44, 0.7, 1.1, 1.32, 1.52]
SPACING = 1000
SYLVAN = (0.016, 0.57, 0.11)          # 22C55E in linear
TS = 0.40                              # tighten (snap)
TR = 1.18                              # retract starts


def assets():
    import_private(K, tiling=("T_SnBark",))
    FX.fx_master(K)
    FX.solid_master(K)
    fx = lambda n, tex, **k: mi_private(K, n, f"{K}/M_FX", k, {"Tex": f"{K}/{tex}"})
    fx("MI_Ground", "T_SnGround", Intensity=0.1, Opacity=0.92, HotAmt=0.8, HotWhite=0.15, Erode=1, Soft=0.3, EdgeGlow=0.3, DepthFade=2)
    fx("MI_Band", "T_SnBand", Intensity=0.7, Opacity=0.45, HotAmt=1.4, HotWhite=0.3, Erode=1, Soft=0.3, DepthFade=2)
    fx("MI_Leaf", "T_SnLeaf", Intensity=0.55, Opacity=1.0, HotAmt=0.5, HotWhite=0.3, Erode=1, Soft=0.3, DepthFade=5)
    fx("MI_Puff", "T_SnPuff", GX=2, GY=2, Intensity=1.0, Opacity=0.8, HotAmt=0.25, HotWhite=0.0, Erode=1, Soft=0.4, DepthFade=40)
    fx("MI_Glint", "T_SnGlint", Intensity=1.1, Opacity=0.0, HotAmt=1.4, HotWhite=0.5, Erode=0, DepthFade=5)
    fx("MI_Glow", "T_SnGlow", Intensity=0.6, Opacity=0.0, HotAmt=0.4, HotWhite=0.3, Erode=0, DepthFade=40)
    mi_private(K, "MI_Vine", f"{K}/M_Solid",
               dict(TU=3, TV=5, NV=3, BaseLo=0.05, BaseHi=0.26, Sat=1.25, ThornId=3, ThornK=0.55, ThornGlow=0.35,
                    RimK=0.35, FresExp=3, GrooveK=0.9, TipK=3.0, TipW=0.035, TipLen=0.07, FrontNoise=0.03, HotWhite=0.35,
                    Roughness=0.75, Specular=0.35, Intensity=1.0),
               {"Tex": f"{K}/T_SnBark"})
    mi_private(K, "MI_Clod", f"{K}/M_Solid", dict(TU=2, TV=2, Dissolve=1, BaseLo=0.06, BaseHi=0.16, Sat=0.3, RimK=0.0, GrooveK=0.0,
                                                  TipK=0.0, BurnK=0.0, Roughness=0.9, Specular=0.2), {"Tex": f"{K}/T_SnBark"})


GROW = lambda d: f"(1.0 - pow(1.0 - saturate(@AGE / {d}), 3.0))"
RET = f"(1.0 - saturate((@EA - {TR}) / 0.3))"
TIGHT = f"saturate((@EA - {TS}) / 0.06)"
WOB = f"(1.0 + 0.35 * sin(saturate((@EA - {TS}) * 3.0) * 14.0) * (1.0 - saturate((@EA - {TS}) * 3.0)))"
ARCH = "(sin(@R * 2.5) * 1.12 * @RAD)"            # rough height of the arch at fraction @R of its length


@system(NAME, 1.9, user=("Color", "Scale", "Radius"), color=SYLVAN, radius=185.0, bounds=(700, 700, 600))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    P = lambda n: f"{K}/{n}"
    # ------------------------------------------------ torn ground ring with glowing root cracks
    E(s, "Ground", r="mesh", mesh=PLANE, mat=P("MI_Ground"), life=1.85, size="2.3 * @RAD / @S", pos="@O + float3(0,0,2)", rot=True,
      grow="(0.55 + 0.45 * (1.0 - pow(1.0 - saturate(@AGE * 8.0), 3.0)))",
      color=col(1.0, "saturate(@AGE * 10.0) * saturate((1.85 - @AGE) / 0.5)"), sort=0, **k)
    E(s, "GroundSheen", r="mesh", mesh=PLANE, mat=P("MI_Glow"), t0=0.02, life=0.5, size="2.0 * @RAD / @S", pos="@O + float3(0,0,4)",
      color=col(0.8, FADE2), grow=f"(0.6 + 0.4 * {EASE})", sort=1, **k)
    # ------------------------------------------------ vines (lit solids): arches, leg coils, rim tendrils
    def vines(n, mesh, cnt, t0, dt, life, gd, off, tight=True):
        yaw = f"(Particles.KWI * 6.2831853 / {cnt} + {off})"
        ax = f"float3(1.0 - 0.17 * {TIGHT} * {WOB}, 1.0 - 0.17 * {TIGHT} * {WOB}, 1.0 + 0.05 * {TIGHT})" if tight else "float3(1,1,1)"
        E(s, n, r="mesh", mesh=P(mesh), mat=P("MI_Vine"), bursts=[(1, t0 + i * dt) for i in range(cnt)], life=life,
          size="@RAD / @S", pos="@O", spawn=[("Particles.KWI", "float", f"floor((@EA - {t0}) / {dt} + 0.03)")], orient=FX.qz(yaw), axes=ax,
          color=f"float4(@C.rgb, {GROW(gd)} * {RET})", sort=3, **k)
        FX.shadows_on(s, n)
    vines("VineArch", "SM_SnArch", 5, 0.03, 0.035, 1.6, 0.26, 0.0)
    vines("VineCoil", "SM_SnCoil", 3, 0.10, 0.06, 1.55, 0.34, 0.5)
    vines("Tendril", "SM_SnTendril", 7, 0.02, 0.034, 1.6, 0.16, 0.45, tight=False)
    # ------------------------------------------------ eruption: soil puffs and clods at the rim
    rim = f"@O + {RINGDIR} * @RAD * (0.92 + 0.16 * @R)"
    E(s, "Dirt", mat=P("MI_Puff"), bursts=[(8, 0.03), (6, 0.1)], life=(0.45, 0.8), size=(70, 120), rot=True, spin=40,
      pos=f"{rim} + float3(0,0,15)", vel=f"({RINGDIR} * {E_rng((60, 200))} + float3(0,0,{E_rng((120, 300))})) * @S", drag=3.0,
      color="float4(lerp(float3(0.10, 0.075, 0.05), @C.rgb * 0.12, 0.3), 0.85 * saturate(@A * 8.0) * (1.0 - @A))",
      grow="(0.5 + 0.7 * sqrt(@A))", sort=2, **k)
    E(s, "Clods", r="mesh", mesh=P("SM_SnClod"), mat=P("MI_Clod"), t0=0.04, count=10, life=(0.5, 0.8), size=(8, 16), pos=f"{rim} + float3(0,0,10)",
      vel=f"({RINGDIR} * {E_rng((80, 260))} + float3(0,0,{E_rng((300, 600))})) * @S", gravity=1800, drag=0.5,
      color="float4(@C.rgb, 1.0)", grow="saturate((1.0 - @A) * 6.0)",
      update=[("Particles.MeshOrientation", "quat", "float4(normalize(float3(@M - 0.5, @R - 0.5, 0.3)) * sin(0.5 * (@M * 6.28 + 9.0 * @AGE)), cos(0.5 * (@M * 6.28 + 9.0 * @AGE)))")], **k)
    # ------------------------------------------------ the snap: constricting thorn band, thorn glints, leaves shed
    E(s, "Squeeze", r="mesh", mesh=PLANE, mat=P("MI_Band"), t0=TS - 0.01, life=0.24, size="2.25 * @RAD / @S", pos="@O + float3(0,0,6)", rot=True,
      grow=f"(1.0 - 0.6 * {EASE})", color=col(1.0, "1.0 - @A * @A"), sort=2, **k)
    E(s, "SqueezeHalo", mat=P("MI_Glow"), t0=TS, life=0.22, size="1.6 * @RAD", pos="@O + float3(0,0,110) * @S", color=col(0.7, FADE2),
      grow="(1.2 - 0.5 * @A)", sort=4, **k)
    E(s, "ThornGlints", mat=P("MI_Glint"), t0=TS + 0.01, count=18, life=(0.12, 0.22), size=(28, 46), rot=True,
      pos=f"@O + {RINGDIR} * @RAD * (0.8 - 0.65 * @R) + float3(0, 0, 1.0) * {ARCH} * 0.95",
      color=colmix(1.0, 0.3, FADE), sort=7, **k)
    LEAFPOS = f"@O + {RINGDIR} * @RAD * (0.95 - 0.8 * @R) + float3(0, 0, 1.0) * {ARCH}"
    E(s, "Leaves", mat=P("MI_Leaf"), bursts=[(8, 0.22), (20, TS + 0.02)], life=(0.9, 1.4), size=(24, 36), rot=True, spin=220,
      pos=LEAFPOS, vel=f"({RINGDIR} * {E_rng((60, 220))} + float3(0,0,{E_rng((40, 160))})) * @S", gravity=160, drag=2.2, curl=(160, 0.02),
      color=col(1.0, "saturate((1.0 - @A) * 3.0)"), sort=5, **k)
    E(s, "Spores", mat=P("MI_Glint"), rate=36, t0=0.1, t1=1.15, life=(0.6, 1.0), size=(7, 13), rot=True,
      pos=LEAFPOS, vel=f"float3(0, 0, {E_rng((20, 70))}) * @S", curl=(90, 0.02), drag=1.0,
      color=colmix(1.0, 0.25, "saturate(@A * 6.0) * (1.0 - @A)"), sort=6, **k)
    # ------------------------------------------------ withdrawal
    E(s, "SinkDust", mat=P("MI_Puff"), t0=TR + 0.04, count=9, life=(0.5, 0.8), size=(80, 130), rot=True, spin=30,
      pos=f"{rim} + float3(0,0,20)", vel=f"({RINGDIR} * {E_rng((40, 140))} + float3(0,0,{E_rng((40, 120))})) * @S", drag=2.5,
      color="float4(lerp(float3(0.10, 0.075, 0.05), @C.rgb * 0.12, 0.3), 0.6 * saturate(@A * 8.0) * (1.0 - @A))",
      grow="(0.5 + 0.7 * sqrt(@A))", sort=2, **k)
    light(s, "Light", c, L, t0=0.05, radius=650, life=1.3, k=6.0, z=150, a="saturate(@A * 8.0) * (1.0 - @A)")
    light(s, "SnapLight", c, L, t0=TS, radius=500, life=0.25, k=10.0, z=120)
