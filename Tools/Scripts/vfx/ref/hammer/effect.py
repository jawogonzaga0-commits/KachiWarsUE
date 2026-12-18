"""NS_HammerQuake: gather -> gold pillar -> petal scorch flower with thin gold rims + crack web -> rocks, dust, dark scorch that erodes."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "meteor"))
from paintkit import *

KEY, NAME = "hammer", "NS_HammerQuake"
MOMENTS = [0.12, 0.21, 0.27, 0.36, 0.52, 0.75, 1.05, 1.45, 2.00]
SPACING, TARGET = 1900, None
T = 0.18
M = lambda n: f"{KEY}/MI_Ham_{n}"


def assets():
    import_private(KEY); bc7(KEY); build_master(KEY, "M_Ham_Paint")
    def mk(n, tex, **sc):
        tint = sc.pop("tint", None)
        mi_private(KEY, "MI_Ham_" + n, f"{KEY}/M_Ham_Paint", {"HotPow": .5, "DeepPow": 1.4, **sc}, {"Tex": f"{KEY}/T_Ham_{tex}"}, {"SmokeTint": tint} if tint else None)
    mk("Flower", "Flower", Bright=1.25, White=.25, Soft=.35, NoiseErode=.2, DepthFade=3, HeatNoise=.45, NoiseScale=2., Shade=.25, tint=(.020, .015, .010, 1))
    mk("Fringe", "Fringe", Bright=.95, White=.0, Soft=.4, NoiseErode=.2, DepthFade=3, HeatNoise=.6, NoiseScale=2., Opacity=.8, tint=(.016, .012, .008, 1))
    mk("Crack", "Crack", Bright=1.7, White=.9, Soft=.25, NoiseErode=.1, DepthFade=3, Opacity=.5, tint=(.02, .015, .01, 1))
    mk("Pillar", "Pillar", Bright=2.0, White=.9, Soft=.4, Warp=.05, NoiseScale=.8, PanV=1.2, DepthFade=20, Opacity=.4, Flip=1)
    mk("Needle", "Needle", Cols=4, Flip=1, Bright=1.4, White=.6, Soft=.3, DepthFade=10, Opacity=.5)
    mk("Dust", "Puff", Cols=2, Rows=2, Bright=1., White=.0, Soft=.6, NoiseScale=.8, Warp=.08, NoiseErode=.5, DepthFade=35, Shade=.45, Opacity=.9, TintHue=.25,
       tint=(.110, .078, .058, 1))
    mk("DarkDust", "Puff", Cols=2, Rows=2, Bright=1.1, White=.0, Soft=.6, NoiseScale=.8, Warp=.08, NoiseErode=.5, DepthFade=35, Shade=.4, Opacity=.75,
       tint=(.026, .019, .014, 1))
    mk("Scorch", "Puff", Cols=2, Rows=2, Bright=1., White=.0, Soft=.5, NoiseScale=1.2, Warp=.06, NoiseErode=.45, DepthFade=1, Shade=.3, Opacity=.8,
       tint=(.012, .009, .007, 1))
    mk("Ember", "Ember", Bright=2.0, White=.9, DepthFade=8)
    mk("Spark", "Spark", Bright=1.9, White=.9, DepthFade=8)
    mi_private(KEY, "MI_Ham_Rock", "M_KW_FX_Debris", {"EmberAmt": .12, "CoolRate": 2.5})


TUMBLE = ("float4(normalize(float3(@M - 0.5, @R - 0.5, 0.3)) * sin(0.5 * (@M * 6.28 + {w} * @AGE)), cos(0.5 * (@M * 6.28 + {w} * @AGE)))")


@system(NAME, 2.6, user=("Color", "Scale", "Radius"), color=(1.0, 0.56, 0.12), radius=600.0, bounds=(1400, 1400, 1600))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    RR = "(@RAD / 600.0)"
    # ---- gather: needles converge, the blow drops
    P(s, "Gather", mat=M("Spark"), t0=0.0, count=14, life=(.12, .18), size=(8, 14), aspect=11, align="vel", pos=f"@O + {RINGDIR} * @RAD * 0.75 + float3(0,0,{E_rng((20, 240))})",
      vel=f"({RINGDIR} * -1900.0 * {RR} + float3(0,0,-200))", color=C_(1.0, "saturate(@A * 4.0)"), heat="0.5 + 0.6 * @A", sort=4, **k)
    P(s, "Drop", mat=M("Needle"), t0=0.05, life=T - .05, size=95, aspect=7.5, align="vel", pos="@O + float3(0,0,900) * @S", vel="float3(0,0,-10)",
      update=[("Particles.Position", "pos", "@O + float3(0,0,1.0) * @S * lerp(1000.0, 330.0, @A)")], color=C_(1.1, "saturate(@A * 5.0)"), heat="1.0", sort=5, **k)
    # ---- pillar
    P(s, "Pillar", mat=M("Pillar"), t0=T, life=.20, size=480, aspect=3.3, align="vel", pos="@O + float3(0,0,515) * @S", vel="float3(0,0,1)",
      update=[("Particles.SpriteSize", "vec2", "float2(0.30 + 0.70 * pow(1.0 - @A, 1.6), 3.3) * @Z")], color=C_(1.3), heat="1.2 - 0.35 * @A", erode=ramp(.35, 1.), sort=12, **k)
    P(s, "PillarWide", mat=M("Pillar"), t0=T, life=.14, size=820, aspect=1.6, align="vel", pos="@O + float3(0,0,400) * @S", vel="float3(0,0,1)", color=C_(1.0, "1.0 - @A"),
      heat="0.9", erode=ramp(.1, 1.), sort=11, **k)
    P(s, "Core", mat=M("Ember"), t0=T, life=.14, size=440, pos="@O + float3(0,0,40) * @S", color=C_(1.0, "1.0 - @A"), grow="(0.7 + 0.5 * @A)", sort=15, **k)
    P(s, "PillarHalo", mat=M("Ember"), t0=T, life=.18, size=640, aspect=2.6, align="vel", pos="@O + float3(0,0,480) * @S", vel="float3(0,0,1)",
      color=C_(.8, "1.0 - @A"), heat="0.8", grow="(0.8 + 0.3 * @A)", sort=11, **k)
    P(s, "Shards", mat=M("Needle"), t0=T, count=16, life=(.22, .42), size=(26, 52), aspect=4.2, align="vel", pos=f"@O + {RINGDIR} * @RAD * {E_rng((.18, .62))} + float3(0,0,20)",
      vel=f"({RINGDIR} * {E_rng((160, 480))} + float3(0,0,{E_rng((520, 1250))})) * @S", drag=3.0, gravity=700, color=C_(1.1), heat="1.1 - 0.3 * @A", erode=ramp(.3, 1.), sort=10, **k)
    # ---- ground flower (two counter-rotated copies give depth), fringe, crack web
    P(s, "Fringe", r="mesh", mesh=PLANE, mat=M("Fringe"), t0=T, life=.95, size="2.55 * @RAD / @S", pos="@O + float3(0,0,3)", rot=True,
      grow=f"(0.45 + 0.50 * {OUT5} + 0.08 * @A)", color=C_(1.0, "1.0"), heat="1.15 * (1.0 - " + ramp(.15, .95) + ")", erode=ramp(.30, 1.), sort=0, **k)
    P(s, "FlowerOuter", r="mesh", mesh=PLANE, mat=M("Flower"), t0=T, life=1.15, size="2.15 * @RAD / @S", pos="@O + float3(0,0,4)", rot=True,
      grow=f"(0.40 + 0.60 * (1.0 - pow(1.0 - saturate(@AGE * 4.5), 4.0)))", color=C_(1.0, "1.0 - " + ramp(.3, .72)), heat="1.0 * (1.0 - " + ramp(.06, .45) + ")", erode=ramp(.25, 1.), sort=1, **k)
    P(s, "FlowerInner", r="mesh", mesh=PLANE, mat=M("Flower"), t0=T + .03, life=1.05, size="1.35 * @RAD / @S", pos="@O + float3(0,0,6)", rot=True,
      grow=f"(0.40 + 0.60 * (1.0 - pow(1.0 - saturate(@AGE * 4.5), 4.0)))", color=C_(1.0, "1.0 - " + ramp(.3, .72)), heat="0.95 * (1.0 - " + ramp(.08, .42) + ")", erode=ramp(.42, 1.), sort=2, **k)
    P(s, "Scorch", r="mesh", mesh=PLANE, mat=M("Scorch"), t0=T + .12, count=2, life=(1.7, 2.0), size="1.5 * @RAD / @S", pos="@O + float3(0,0,2)", rot=True,
      grow="(0.8 + 0.25 * @A)", color=C_(1.0, "0.75 * " + ramp(.0, .12)), heat="0.0", erode=ramp(.3, 1.), sort=0, **k)
    P(s, "Cracks", r="mesh", mesh=PLANE, mat=M("Crack"), t0=T, life=1.15, size="1.75 * @RAD / @S", pos="@O + float3(0,0,8)", rot=True,
      grow="(0.65 + 0.35 * saturate(@AGE * 12.0))", color=C_(1.15), heat="1.15 - 0.45 * @A", erode="pow(" + ramp(.22, 1.) + ", 0.8)", sort=3, **k)
    # ---- debris
    for i in (1, 2):
        E(s, f"Rocks{i}", r="mesh", mesh=f"{KEY}/SM_Ham_Chunk{i}", mat=M("Rock"), t0=T, count=9, life=(.7, 1.1), size=(36, 82), pos=f"@O + {RINGDIR} * @RAD * {E_rng((.15, .6))} + float3(0,0,10)",
          vel=f"({RINGDIR} * {E_rng((60, 320))} + float3(0,0,{E_rng((380, 900))})) * @S", gravity=1900, drag=.2, color="float4(0.085, 0.055, 0.028, 1.0)",
          grow="saturate((1.0 - @A) * 6.0)", update=[("Particles.MeshOrientation", "quat", TUMBLE.format(w="8.0"))], **k)
    # ---- dust
    P(s, "DustRing", mat=M("DarkDust"), t0=T + .04, count=16, life=(.8, 1.4), size=(240, 380), rot=True, pos=f"@O + {RINGDIR} * @RAD * {E_rng((.3, .75))} + float3(0,0,45)",
      vel=f"({RINGDIR} * {E_rng((120, 330))} + float3(0,0,{E_rng((20, 80))})) * @S", drag=2.6, color=C_(1.0, "0.75 * smoothstep(0.0, 0.2, @A)"), heat="0.0", erode=ramp(.2, 1.),
      grow="(0.6 + 0.7 * sqrt(@A))", sort=6, **k)
    P(s, "DustRise", mat=M("Dust"), t0=T + .08, count=16, life=(1.0, 1.7), size=(280, 460), rot=True, spin=10, pos=f"@O + {RINGDIR} * @RAD * 0.45 * sqrt(@R) + float3(0,0,{E_rng((110, 220))}) * @S",
      vel=f"({RINGDIR} * 60.0 + float3(0,0,{E_rng((130, 330))})) * @S", drag=1.5, color=C_(1.0, "0.85 * smoothstep(0.0, 0.15, @A)"), heat="0.0", erode=ramp(.15, 1.),
      grow="(0.6 + 0.8 * sqrt(@A))", sort=7, **k)
    # ---- sparks, motes
    P(s, "Sparks", mat=M("Spark"), t0=T, count=26, life=(.3, .6), size=(8, 16), aspect=9, align="vel", pos="@O + float3(0,0,40)", vel=f"{RANDDIR_UP} * {E_rng((900, 2200))} * @S",
      drag=2.2, gravity=1200, color=C_(1.2, FADE), heat="1.2 - 0.5 * @A", grow="(1.0 - 0.5 * @A)", sort=13, **k)
    P(s, "Motes", mat=M("Ember"), t0=T + .03, count=34, life=(.6, 1.5), size=(12, 26), pos=f"@O + {RINGDIR} * @RAD * 0.8 * sqrt(@R) + float3(0,0,{E_rng((20, 120))})",
      vel=f"float3(0,0,{E_rng((60, 320))}) * @S + {RANDDIR} * 60.0", drag=1.2, curl=(250, .006), color=C_(1.1, "(1.0 - @A) * (0.6 + 0.4 * sin(@AGE * 25.0 + @M * 40.0))"),
      heat="1.2 - 0.8 * @A", sort=14, **k)
    E(s, "Light", r="light", t0=T, life=.5, size="2.0 * @RAD / @S", pos="@O + float3(0,0,200)", hq=True, color="float4(@C.rgb * 9.0 * pow(1.0 - @A, 2.5), 1.0)", **k)
