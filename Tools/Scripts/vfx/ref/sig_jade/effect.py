"""NS_SpiritTotem (jade, R Spirit Totem; Impact anchor, User.Radius = 300, about 2 s).

Shape to remember: a CARVED JADE TOTEM POLE. A dark jade seal opens on the ground, the 2.5 m pole (two stacked spirit
faces, winged crest, glowing eyes and glyph bands) shoulders up out of the floor with a shudder and a ring of soil,
six paper talismans unfurl and slowly orbit it at chest height, pale healing petals drift up around it, and every 0.6 s a
soft green pulse ring with trigram dashes rolls out over the area. At the end the talismans burn away from the bottom up
and the totem sinks back into the ground.
Value: the totem is a LIT solid (saturated mid-dark jade, glossy, emissive carving), talismans are opaque cream paper with
jade ink, the seal is a dark alpha disc: all read on the bright arena floor.
"""
import os, sys, importlib.util
from refkit import *
_s = importlib.util.spec_from_file_location("jade_fxmat", os.path.join(os.path.dirname(os.path.abspath(__file__)), "fxmat.py"))
FX = importlib.util.module_from_spec(_s); _s.loader.exec_module(FX)

NAME, K = "NS_SpiritTotem", "sig_jade"
MOMENTS = [0.06, 0.16, 0.3, 0.5, 0.75, 1.05, 1.4, 1.85, 2.02]
SPACING = 1200
JADE = (0.033, 0.69, 0.32)            # 34D399 in linear
HT = 280.0                            # totem height cm
TSINK = 1.8
PULSES = [0.36, 0.96, 1.56]


def assets():
    import_private(K)
    FX.fx_master(K)
    FX.solid_master(K)
    fx = lambda n, tex, **k: mi_private(K, n, f"{K}/M_FX", k, {"Tex": f"{K}/{tex}"})
    fx("MI_Seal", "T_JdSeal", Intensity=0.12, Opacity=0.7, HotAmt=1.0, HotWhite=0.25, Erode=1, Soft=0.3, DepthFade=2)
    fx("MI_Pulse", "T_JdPulse", Intensity=0.7, Opacity=0.3, HotAmt=1.0, HotWhite=0.3, Erode=1, Soft=0.35, DepthFade=2)
    fx("MI_Talisman", "T_JdTalisman", Intensity=1.0, Opacity=1.0, HotAmt=0.0, PaperAmt=1.0, PaperR=0.86, PaperG=0.74, PaperB=0.5,
       InkAmt=1.0, InkK=0.55, Erode=1, Soft=0.12, EdgeGlow=2.5, HotWhite=0.4, DepthFade=5)
    fx("MI_Petal", "T_JdPetal", Intensity=0.9, Opacity=0.85, HotAmt=0.6, HotWhite=0.6, Erode=1, Soft=0.3, DepthFade=5)
    fx("MI_Puff", "T_JdPuff", GX=2, GY=2, Intensity=1.0, Opacity=0.75, HotAmt=0.2, HotWhite=0.0, Erode=1, Soft=0.4, DepthFade=40)
    fx("MI_Mote", "T_JdMote", Intensity=1.0, Opacity=0.0, HotAmt=1.0, HotWhite=0.5, Erode=0, DepthFade=10)
    mi_private(K, "MI_Jade", f"{K}/M_Solid",
               dict(TU=1, TV=1, NV=1, BaseLo=0.08, BaseHi=0.5, Sat=1.15, ThornId=3, ThornK=0.45, ThornGlow=0.06,
                    RimK=0.22, FresExp=3.0, GrooveK=1.5, TipK=0.0, HotWhite=0.45, Roughness=0.22, Specular=0.7, Intensity=1.0),
               {"Tex": f"{K}/T_JdTotem"})


RISE = "(1.0 - pow(1.0 - saturate(@AGE / 0.34), 3.0) + 0.06 * sin(saturate(@AGE / 0.5) * 3.14159) * saturate(@AGE / 0.34))"
SINK = f"pow(saturate((@EA - {TSINK}) / 0.26), 2.0)"
ZT = f"(({RISE}) - 1.0 - {SINK}) * {HT * 1.04} * @S"          # totem z offset


@system(NAME, 2.3, user=("Color", "Scale", "Radius"), color=JADE, radius=300.0, bounds=(800, 800, 700))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    P = lambda n: f"{K}/{n}"
    # ------------------------------------------------ ground seal (dark jade disc with carved glowing rings)
    E(s, "Seal", r="mesh", mesh=PLANE, mat=P("MI_Seal"), life=2.2, size=260, pos="@O + float3(0,0,2)", rot=True, spin=0.25,
      grow="(0.5 + 0.5 * (1.0 - pow(1.0 - saturate(@AGE * 6.0), 3.0)))",
      color=col(1.0, f"saturate(@AGE * 6.0) * (1.0 - saturate((@EA - {TSINK + 0.05}) / 0.3))"), sort=0, **k)
    # ------------------------------------------------ the totem
    E(s, "Totem", r="mesh", mesh=P("SM_JdTotem"), mat=P("MI_Jade"), t0=0.02, life=2.2, size=HT, pos="@O",
      update=[("Particles.Position", "pos", f"@O + float3(sin(@AGE * 95.0) * 3.0 * (1.0 - saturate(@AGE / 0.36)), 0.0, {ZT})")],
      orient=FX.qz("(atan2(Engine.Owner.SystemXAxis.y, Engine.Owner.SystemXAxis.x) + 0.25)"),
      color="float4(@C.rgb, 1.0)", sort=3, **k)
    FX.shadows_on(s, "Totem")
    # ------------------------------------------------ eruption: soil ring and clods round the base
    E(s, "Soil", mat=P("MI_Puff"), t0=0.02, count=12, life=(0.5, 0.9), size=(80, 130), rot=True, spin=30,
      pos=f"@O + {RINGDIR} * 55.0 * @S + float3(0,0,20)", vel=f"({RINGDIR} * {E_rng((150, 380))} + float3(0,0,{E_rng((60, 200))})) * @S", drag=3.0,
      color="float4(lerp(float3(0.11, 0.09, 0.07), @C.rgb * 0.14, 0.3), 0.8 * saturate(@A * 8.0) * (1.0 - @A))",
      grow="(0.5 + 0.7 * sqrt(@A))", sort=2, **k)
    E(s, "Clods", r="mesh", mesh="SM_KW_Rock1", mat="MI_KW_Rock", t0=0.03, count=9, life=(0.5, 0.8), size=(9, 18),
      pos=f"@O + {RINGDIR} * 45.0 * @S + float3(0,0,10)",
      vel=f"({RINGDIR} * {E_rng((150, 350))} + float3(0,0,{E_rng((350, 650))})) * @S", gravity=1800, drag=0.5,
      color="float4(0.22, 0.2, 0.16, 1.0)", grow="saturate((1.0 - @A) * 6.0)",
      update=[("Particles.MeshOrientation", "quat", "float4(normalize(float3(@M - 0.5, @R - 0.5, 0.3)) * sin(0.5 * (@M * 6.28 + 9.0 * @AGE)), cos(0.5 * (@M * 6.28 + 9.0 * @AGE)))")], **k)
    # ------------------------------------------------ paper talismans orbiting slowly at chest height
    T0, DT = 0.3, 0.04
    ang = "(Particles.KWI * 1.0471976 + @EA * 0.9)"
    E(s, "Talismans", mat=P("MI_Talisman"), bursts=[(1, T0 + i * DT) for i in range(6)], life=2.0, size=36, aspect=2.6,
      pos="@O", spawn=[("Particles.KWI", "float", f"floor((@EA - {T0}) / {DT} + 0.03)")],
      update=[("Particles.Position", "pos",
               f"@O + float3(cos({ang}), sin({ang}), 0.0) * 120.0 * @S + float3(0, 0, 125.0 + 18.0 * sin(Particles.KWI * 2.1 + @EA * 2.4)) * @S"),
              ("Particles.SpriteRotation", "float", "8.0 * sin(@EA * 3.0 + Particles.KWI * 1.7)")],
      grow="saturate(@AGE * 5.0)",
      color=f"float4(@C.rgb, 1.0 - saturate((@EA - {TSINK - 0.12}) / 0.3))", sort=6, **k)
    # ------------------------------------------------ healing petals and motes drifting up
    E(s, "Petals", mat=P("MI_Petal"), rate=34, t0=0.35, t1=TSINK, life=(0.9, 1.4), size=(14, 22), rot=True, spin=160,
      pos=f"@O + {RINGDIR} * (70.0 + 170.0 * @R) * @S + float3(0, 0, 20.0 + 60.0 * @Q) * @S",
      vel=f"(float3(0, 0, {E_rng((60, 130))}) + {RINGDIR} * 25.0) * @S", curl=(90, 0.015), drag=0.8,
      color=colmix(1.0, 0.45, "saturate(@A * 6.0) * (1.0 - @A)"), sort=5, **k)
    E(s, "Motes", mat=P("MI_Mote"), rate=40, t0=0.3, t1=TSINK, life=(0.6, 1.0), size=(8, 14),
      pos=f"@O + {RINGDIR} * (20.0 + 140.0 * @R) * @S + float3(0, 0, 10.0) * @S",
      vel=f"float3(0, 0, {E_rng((90, 200))}) * @S", curl=(60, 0.02), drag=0.6,
      color=colmix(1.0, 0.3, "saturate(@A * 6.0) * (1.0 - @A)"), sort=5, **k)
    # ------------------------------------------------ pulse rings every 0.6 s
    E(s, "Pulse", r="mesh", mesh=PLANE, mat=P("MI_Pulse"), bursts=[(1, t) for t in PULSES], life=0.62, size="2.05 * @RAD / @S",
      pos="@O + float3(0,0,4)", rot=True, grow=f"(0.2 + 0.8 * {EASE})", color=col(1.0, "saturate(@A * 10.0) * (1.0 - @A)"), sort=1, **k)
    E(s, "PulseGlow", r="mesh", mesh=PLANE, mat=P("MI_Mote"), bursts=[(1, t) for t in PULSES], life=0.4, size=320,
      pos="@O + float3(0,0,5)", color=col(0.6, FADE2), grow=f"(0.6 + 0.6 * {EASE})", sort=1, **k)
    # ------------------------------------------------ sink
    E(s, "SinkSoil", mat=P("MI_Puff"), t0=TSINK, count=8, life=(0.4, 0.6), size=(70, 110), rot=True, spin=30,
      pos=f"@O + {RINGDIR} * 50.0 * @S + float3(0,0,15)", vel=f"({RINGDIR} * {E_rng((80, 200))} + float3(0,0,{E_rng((40, 120))})) * @S", drag=3.0,
      color="float4(lerp(float3(0.11, 0.09, 0.07), @C.rgb * 0.14, 0.3), 0.6 * saturate(@A * 8.0) * (1.0 - @A))",
      grow="(0.5 + 0.7 * sqrt(@A))", sort=2, **k)
    light(s, "Light", c, L, t0=0.05, radius=700, life=2.0, k=5.0, z=200, a="saturate(@A * 10.0) * saturate((1.0 - @A) * 6.0)")
    light(s, "PulseLight", c, L, t0=PULSES[0], radius=600, life=0.3, k=6.0, z=60)
