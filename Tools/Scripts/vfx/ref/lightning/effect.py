"""NS_ThunderSurge: arcs gather -> overhead storm orb -> detonation of forked bolts and glass shards -> seal on the ground, ink smoke."""
import os, sys, importlib.util
from refkit import *
_s = importlib.util.spec_from_file_location("thu_fxmat", os.path.join(os.path.dirname(os.path.abspath(__file__)), "fxmat.py"))
FX = importlib.util.module_from_spec(_s); _s.loader.exec_module(FX)

NAME, K = "NS_ThunderSurge", "lightning"
MOMENTS = [0.25, 0.6, 0.94, 1.03, 1.08, 1.16, 1.32, 1.7, 2.2]
SPACING = 1600
T = 1.0
OZ = 320.0      # orb height


def assets():
    import_private(K)
    FX.fx_master(K)
    FX.crystal_master(K)
    m = lambda n, tex, **k: mi_private(K, n, f"{K}/M_FX", k, {"Tex": f"{K}/{tex}"})
    m("MI_Bolt", "T_ThuBolts", GX=4, GY=2, FlipHz=22, Intensity=0.85, Opacity=0.15, HotAmt=1.8, HotWhite=0.8, Erode=1, Soft=0.25, NoiseAmt=0.02, NoiseScale=2, DepthFade=15)
    m("MI_Sliver", "T_ThuBolts", GX=4, GY=2, FlipHz=16, Intensity=1.0, Opacity=0.1, HotAmt=1.2, HotWhite=0.45, Erode=1, Soft=0.25, DepthFade=10)
    m("MI_Arc", "T_ThuArcs", GX=4, GY=4, FlipHz=20, Intensity=0.9, Opacity=0.1, HotAmt=1.6, HotWhite=0.8, Erode=1, Soft=0.3, DepthFade=8)
    m("MI_Shell", "T_ThuShell", Intensity=0.42, Opacity=0.72, HotAmt=0.8, HotWhite=0.35, RotSpeed=-3.5, RandRot=1, Erode=1, Soft=0.35, NoiseAmt=0.05, NoisePan=1, DepthFade=20)
    m("MI_Rings", "T_ThuRings", Intensity=0.8, Opacity=0.05, HotAmt=1.0, HotWhite=0.55, RotSpeed=2.6, RandRot=1, Erode=1, Soft=0.3, DepthFade=10)
    m("MI_Comet", "T_ThuComet", Intensity=0.9, Opacity=0.2, HotAmt=1.3, HotWhite=0.6, Erode=1, Soft=0.4, DepthFade=10)
    m("MI_Glyph", "T_ThuGlyph", Intensity=0.75, Opacity=0.35, HotAmt=0.85, HotWhite=0.6, Erode=1, Soft=0.3, EdgeGlow=0.5, RotSpeed=0.35, DepthFade=2)
    m("MI_Ink", "T_ThuInk", Intensity=0.16, Opacity=0.95, HotAmt=0.55, HotWhite=0.1, RandRot=1, Erode=1, Soft=0.3, EdgeGlow=0.5, DepthFade=40)
    m("MI_Streak", "T_ThuStreak", Intensity=0.9, Opacity=0.1, HotAmt=1.5, Erode=0, DepthFade=8)
    m("MI_Smoke", "T_ThuSmoke", GX=2, GY=2, Intensity=0.03, Opacity=0.85, HotAmt=0.10, HotWhite=0.4, Erode=0.9, Soft=0.5, DepthFade=60)
    mi_private(K, "MI_Glow", f"{K}/M_FX", dict(Intensity=0.8, Opacity=0, HotAmt=0, Erode=0, DepthFade=40), {"Tex": "T_KW_Glow"})
    mi_private(K, "MI_Bead", f"{K}/M_FX", dict(Intensity=1.6, Opacity=0.2, HotAmt=2.2, HotWhite=0.95, BodyPow=2.5, Erode=0, DepthFade=10), {"Tex": "T_KW_Glow"})
    mi_private(K, "MI_Shade", f"{K}/M_FX", dict(Intensity=0.03, Opacity=0.8, HotAmt=0, Erode=0, DepthFade=2), {"Tex": "T_KW_Glow"})
    mi_private(K, "MI_Shard", f"{K}/M_Crystal", dict(Intensity=1.5, BaseGlow=0.8, FlashRate=4, FlashAmt=1.0))


@system(NAME, 2.9, user=("Color", "Scale", "Radius"), color=(0.10, 0.26, 1.0), radius=260.0, bounds=(900, 900, 1200))
def _(s, c, L):
    P = lambda n: f"{K}/{n}"
    W = lambda k, a, w=0.0: colmix(k, w, a)
    PK = lambda k, a: f"float4(lerp(@C.brg, float3(1.0, 0.35, 0.45) * @C.b, 0.5) * {k}, {a})"     # rotated hue: pink-red for a blue hero
    ORB = f"@O + float3(0, 0, {OZ} * @S)"
    CH = "saturate(@AGE * 3.2)"                                  # charge in
    SQ = "saturate((0.80 - @AGE) * 11.0)"                         # collapse just before the hit (emitters born at 0.2)
    big = f"(0.35 + 0.65 * (1.0 - pow(1.0 - saturate(@AGE * 1.35), 2.0))) * (0.25 + 0.75 * {SQ})"
    # ---------------------------------------------------------------- charge
    E(s, "ChargeArcs", mat=P("MI_Arc"), cycle=c, loop=L, rate=40, t0=0.0, t1=0.95, life=(0.08, 0.16), size=(130, 250), rot=True,
      pos=f"@O + {RANDDIR} * 70.0 * @S + float3(0, 0, lerp(110.0, {OZ}, saturate(@EA * 2.2)) * @S)", color=W(1.0, "1.0 - @A"), sort=7)
    E(s, "Gather", mat=P("MI_Streak"), cycle=c, loop=L, rate=46, t0=0.05, t1=0.8, life=(0.25, 0.42), size=(9, 16), aspect=4.0, align="vel",
      pos=f"{ORB} + {RANDDIR} * 330.0 * @S", spawn=[("Particles.Velocity", "vec3", f"({ORB} - Particles.Position) * 2.4")], vel="float3(0,0,1)",
      color=W(1.3, "saturate(@A * 4.0) * saturate((1.0 - @A) * 5.0)", 0.15), sort=5)
    E(s, "OrbShell", mat=P("MI_Shell"), cycle=c, loop=L, t0=0.2, life=0.82, size=560, pos=ORB, grow=big, color=W(1.0, CH), sort=2)
    E(s, "OrbShell2", mat=P("MI_Shell"), cycle=c, loop=L, t0=0.32, life=0.70, size=380, pos=ORB, grow=f"(0.5 + 0.5 * saturate(@AGE * 2.0)) * (0.2 + 0.8 * saturate((0.68 - @AGE) * 11.0))",
      color=W(1.2, CH), sort=3)
    E(s, "OrbRings", mat=P("MI_Rings"), cycle=c, loop=L, t0=0.22, life=0.80, size=520, pos=ORB, grow=big, color=W(1.2, CH, 0.1), sort=4)
    E(s, "Bead", mat=P("MI_Bead"), cycle=c, loop=L, t0=0.15, life=0.88, size=120, pos=ORB, grow="(0.25 + 0.75 * saturate(@AGE * 1.6)) * (0.92 + 0.08 * sin(@AGE * 70.0))",
      color=W(1.0, "1.0", 0.25), sort=8)
    tilt = FX.qmul(FX.qz("@M * @TAU"), FX.qmul(FX.qx("0.5 + 0.9 * @R"), FX.qz("@Q * @TAU - 9.0 * @AGE")))
    E(s, "Comets", r="mesh", mesh=PLANE, mat=P("MI_Comet"), cycle=c, loop=L, bursts=[(2, 0.32), (2, 0.5)], life=(0.4, 0.5), size=(540, 720),
      pos=ORB, grow="(1.1 - 0.35 * @A)", orient=FX.q4(tilt), color=W(1.3, "saturate(@A * 6.0) * saturate((1.0 - @A) * 3.0)", 0.12), sort=6)
    E(s, "GroundGlow", r="mesh", mesh=PLANE, mat=P("MI_Glow"), cycle=c, loop=L, t0=0.2, life=0.9, size="4.6 * @RAD / @S", pos="@O + float3(0,0,4)",
      color=W(0.55, "saturate(@AGE * 2.0) * saturate((0.9 - @AGE) * 8.0)"), sort=1)
    # ---------------------------------------------------------------- detonation
    DIR = "normalize(float3(cos(@M * @TAU), sin(@M * @TAU), @R * 1.5 - 0.45))"
    E(s, "Ink", mat=P("MI_Ink"), cycle=c, loop=L, t0=T, count=2, life=(0.34, 0.46), size=(480, 620), pos=ORB, grow=f"(0.35 + 0.65 * {EASE})",
      color=W(1.0, "1.0 - @A * @A"), sort=3)
    E(s, "Flash", mat=P("MI_Bead"), cycle=c, loop=L, t0=T, life=0.13, size=320, pos=ORB, color=W(1.0, "1.0 - @A", 0.2), sort=12)
    E(s, "Bolts", mat=P("MI_Bolt"), cycle=c, loop=L, bursts=[(9, T), (6, T + 0.07), (4, T + 0.16)], life=(0.12, 0.24), size=(140, 200), aspect=2.1, align="vel",
      pos=f"{ORB} + {DIR} * @Z * 1.0", vel=f"{DIR} * 30.0", color=W(1.1, "1.0 - @A * @A"), sort=9)
    E(s, "SkyBolt", mat=P("MI_Bolt"), cycle=c, loop=L, bursts=[(1, T), (1, T + 0.06)], life=(0.14, 0.2), size=(170, 210), aspect=2.2, align="vel",
      pos=f"{ORB} + float3(0, 0, @Z * 1.15)", vel="float3(4.0 * @R - 2.0, 4.0 * @Q - 2.0, 20.0)", color=W(1.25, "1.0 - @A * @A", 0.1), sort=10)
    E(s, "GroundBolt", mat=P("MI_Bolt"), cycle=c, loop=L, bursts=[(1, T), (2, T + 0.05)], life=(0.12, 0.2), size=(190, 230), aspect=2.1, align="vel",
      pos=f"@O + {RINGDIR} * 40.0 * @S + float3(0, 0, {OZ * 0.5} * @S)", vel="float3(0, 0, -20.0)", color=W(1.2, "1.0 - @A * @A", 0.05), sort=10)
    E(s, "Slivers", mat=P("MI_Sliver"), cycle=c, loop=L, bursts=[(7, T + 0.01), (4, T + 0.12)], life=(0.2, 0.42), size=(45, 90), aspect=2.4, align="vel",
      pos=f"{ORB} + {DIR} * (40.0 * @S + @Z * 1.2)", vel=f"{DIR} * 260.0 * @S", drag=3.0, color=PK("1.1", "1.0 - @A"), sort=9)
    for k in (1, 2):
        E(s, f"Glass{k}", r="mesh", mesh=P(f"SM_ThuShard{k}"), mat=P("MI_Shard"), cycle=c, loop=L, t0=T, count=8, life=(0.22, 0.4), size=(55, 130 if k < 2 else 170),
          pos=f"{ORB} + {DIR} * 70.0 * @S", vel=f"{DIR} * {E_rng((500, 1000))} * @S", drag=4.5, gravity=500, facing_vel=False,
          orient=FX.q4(FX.qmul(FX.qz("@M * @TAU + 1.5707963"), FX.qx("-1.0 * acos(clamp((@R * 1.5 - 0.45) / length(float2(1.0, @R * 1.5 - 0.45)), -1.0, 1.0))"))),
          grow="saturate((1.0 - @A) * 4.0)", color=W(1.6, "saturate((1.0 - @A) * 3.0)"), sort=7)
    E(s, "Rain", mat=P("MI_Streak"), cycle=c, loop=L, rate=150, t0=T + 0.02, t1=T + 0.26, life=(0.16, 0.26), size=(14, 26), aspect=9.0, align="vel",
      pos=f"@O + {RINGDIR} * @RAD * (0.25 + 0.75 * @R) + float3(0, 0, 330.0 * @S)", vel=f"float3(0, 0, {E_rng((-1500, -1100))}) * @S",
      color=W(1.2, "saturate(@A * 6.0) * saturate((1.0 - @A) * 3.0)", 0.15), sort=8)
    # ---------------------------------------------------------------- seal on the ground
    E(s, "SealShade", r="mesh", mesh=PLANE, mat=P("MI_Shade"), cycle=c, loop=L, t0=T, life=0.85, size="2.9 * @RAD / @S", pos="@O + float3(0,0,2)",
      color=W(1.0, "saturate((1.0 - @A) * 1.6)"), sort=0)
    E(s, "Seal", r="mesh", mesh=PLANE, mat=P("MI_Glyph"), cycle=c, loop=L, t0=T + 0.02, life=0.8, size="2.1 * @RAD / @S", pos="@O + float3(0,0,5)",
      grow="(0.55 + 0.45 * (1.0 - pow(1.0 - saturate(@AGE * 8.0), 3.0)))",
      color=f"float4(@C.rgb * (1.0 + 2.2 * saturate(1.0 - @AGE * 5.0)), saturate((0.8 - @AGE) * 2.4))", sort=3)
    E(s, "SealGlow", r="mesh", mesh=PLANE, mat=P("MI_Glow"), cycle=c, loop=L, t0=T, life=0.9, size="3.6 * @RAD / @S", pos="@O + float3(0,0,4)",
      color=W(0.8, FADE2), sort=1)
    E(s, "Crawl", r="mesh", mesh=PLANE, mat=P("MI_Arc"), cycle=c, loop=L, rate=24, t0=T + 0.05, t1=T + 1.0, life=(0.09, 0.18), size=(110, 210), rot=True,
      pos=f"@O + {RINGDIR} * @RAD * (0.35 + 0.6 * @R) + float3(0,0,9)", color=W(1.0, "1.0 - @A"), sort=5)
    # ---------------------------------------------------------------- remains
    E(s, "Smoke", mat=P("MI_Smoke"), cycle=c, loop=L, t0=T + 0.06, count=12, life=(1.2, 1.8), size=(220, 380), rot=True, spin=18,
      pos=f"{ORB} + {RANDDIR} * 110.0 * @S", vel=f"({RANDDIR} * 110.0 + float3(0,0,60)) * @S", drag=1.6,
      color=W(1.0, "0.95 * saturate(@A * 7.0) * (1.0 - @A * @A)"), grow="(0.55 + 0.7 * sqrt(@A))", sort=4)
    E(s, "Sparks", mat=P("MI_Streak"), cycle=c, loop=L, t0=T, count=34, life=(0.4, 1.2), size=(8, 15), aspect=2.2, align="vel", pos=ORB,
      vel=f"{RANDDIR} * {E_rng((300, 1300))} * @S", drag=2.6, gravity=420, color=W(1.4, "(1.0 - @A) * (0.6 + 0.4 * sin(@AGE * 45.0 + @M * 30.0))", 0.15), sort=6)
    light(s, "LightCharge", c, L, t0=0.2, radius=800, life=0.8, k=12.0, z=OZ - 60, a="saturate(@A * 1.6)")
    light(s, "LightBoom", c, L, t0=T, radius=1100, life=0.45, k=36.0, z=250)
