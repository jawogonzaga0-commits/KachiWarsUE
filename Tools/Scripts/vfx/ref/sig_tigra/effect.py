"""NS_PredatorClaws (tigra R, Predator Rush dash). Anchor: DashStart (origin = dash start on the ground, User.Target = dash end).

0.00       pounce glint and a puff of dust at the start
0.02/0.06/0.10  three huge parallel claw rakes, slanted across the path, each a hot hooked streak that dives from about 1.5 m
           into the ground and drags along it in 0.13 s, tearing a trench behind it (drawn start -> end)
0.05-0.35  orange fur-like strands whip forward off the rakes, clods of earth hop out, dust rolls up, sparks fly sideways
0.16       a flash where the last rake leaves the ground
0.3-1.8    the trench lips cool from orange-hot to dark, the trenches erode, embers drift, dust settles
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.modules.pop("sigkit", None)      # several sig_* keys may build in one launch: always take this folder's copy
from sigkit import *

KEY, NAME = "sig_tigra", "NS_PredatorClaws"
TR = [0.02, 0.06, 0.10]                  # rake starts (staggered 0.04 s)
DRAW = 0.13                              # time for a rake to run the length of the path
MOMENTS = [0.06, 0.12, 0.18, 0.28, 3.5, 0.45, 0.70, 1.05, 1.50]
SPACING, TARGET = 1600, (700.0, -260.0, 0.0)
M = lambda n: f"{KEY}/MI_Tg_{n}"
ORANGE = (0.947, 0.168, 0.008)         # F97316 linear
GAP = 115.0                              # cm between rakes
SLANT = 0.26
RD = f"normalize({DIR} + {SIDE} * {SLANT})"
MID = f"(Engine.Owner.Position + {DIR} * {LEN} * 0.5)"
SGN = "(step(0.5, @Q) * 2.0 - 1.0)"


def assets():
    import_private(KEY); bc7(KEY); build_master(KEY, "M_Tg_FX")
    mk = MK(KEY, "Tg", "M_Tg_FX")
    mk("Gouge", "Gouge", Bright=1.45, White=.3, Soft=.25, NoiseErode=.3, DepthFade=3, RevOn=1, RevAxis=0, RevFlip=1, RevSoft=.08, RevNoise=.05,
       HeadHeat=1.0, HeatNoise=.35, NoiseScale=1.6, Opacity=.97, TintHue=.15, Shade=.45, tint=(.045, .022, .010, 1))
    mk("Rake", "Rake", Bright=1.6, White=.55, Soft=.25, NoiseErode=.2, DepthFade=10, NoiseScale=1.2, PanV=-1.5, TintHue=.3, tint=(.05, .012, .004, 1))
    mk("Fur", "Fur", Cols=2, Rows=2, Bright=1.45, White=.15, Soft=.3, NoiseErode=.3, DepthFade=10, TintHue=.3, tint=(.05, .015, .004, 1))
    mk("Dust", "Puff", Cols=2, Rows=2, Bright=1.0, White=0., Soft=.35, NoiseScale=.8, Warp=.07, PanV=.12, NoiseErode=.45, DepthFade=50,
       Shade=.45, Opacity=.75, TintHue=.12, tint=(.20, .14, .09, 1))
    mk("Star", "Star", Bright=1.6, White=.8, Soft=.3, DepthFade=10)
    mk("Spark", "Spark", Bright=1.9, White=.5, DepthFade=8)
    mk("Ember", "Ember", Bright=2.0, White=.3, DepthFade=8)
    mi_private(KEY, "MI_Tg_Chunk", "M_KW_FX_Debris", {"EmberAmt": .9, "CoolRate": 1.2})


def rake_mid(i):
    o = (i - 1) * GAP
    return f"({MID} + {SIDE} * {o:.1f} * @S)"


@system(NAME, 1.9, user=("Color", "Scale", "Target"), color=ORANGE, bounds=(1600, 1600, 700))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    for i, t in enumerate(TR):
        ln = f"{LEN} * {1.0 if i == 1 else 0.9}"
        mid = rake_mid(i)
        # hot hooked streak: dives from ~150 cm into the ground and runs the length of the rake
        pr = f"(1.0 - pow(1.0 - saturate(@AGE / {DRAW}), 2.0))"
        head = f"{mid} + {RD} * {ln} * ({pr} - 0.5) + float3(0,0,(150.0 * (1.0 - saturate(@AGE / 0.06)) + 25.0)) * @S"
        P(s, f"Slash{i}", mat=M("Rake"), t0=t, life=0.22, size=95, align="vel", pos=head, vel=f"{RD} * 5.0 - float3(0,0,1.2)",
          update=[("Particles.Position", "pos", f"{head} - {RD} * 150.0 * @S"),
                  ("Particles.SpriteSize", "vec2", f"float2(@Z * (1.0 - 0.5 * @A), 330.0 * @S * (0.5 + 0.5 * saturate(@AGE / 0.05)))")],
          color=C_(1.0), heat="1.25 - 0.5 * @A", erode=ramp(.45, 1.), sort=12 + i, **k)
        P(s, f"Gouge{i}", r="mesh", mesh=f"{KEY}/SM_Tg_Strip", mat=M("Gouge"), t0=t + 0.01, life=1.55, size=100,
          pos=f"{mid} + float3(0,0,{3 + i})", axes=f"float3({ln} * 0.01 / @S, {0.95 if i == 1 else 0.85}, 1.0)", orient=flat_q(RD), color=C_(1.0),
          heat=f"1.2 * (1.0 - {ramp(.08, .55)}) + 0.12", erode=ramp(.5, 1.), reveal=f"saturate(@AGE / {DRAW})", sort=1 + i, **k)
    # random point on a random rake that has already been torn
    IDX = "(floor(@Q * 2.999) - 1.0)"
    ON = (f"({MID} + {SIDE} * {IDX} * {GAP} * @S + {RD} * {LEN} * (@R * saturate((Emitter.LoopedAge - 0.02) / 0.2) - 0.5))")
    P(s, "Pounce", mat=M("Star"), t0=0.0, life=0.12, size=260, pos="@O + float3(0,0,60) * @S", color=C_(1.0, FADE),
      update=[("Particles.CameraOffset", "float", "40.0 * @S")], heat="1.2", grow="(0.6 + 0.5 * @A)", sort=20, **k)
    P(s, "Fur", mat=M("Fur"), rate=140, t0=0.02, t1=0.26, life=(0.25, 0.45), size=(30, 50), aspect=3.0, align="vel",
      pos=f"{ON} + float3(0,0,{E_rng((20, 90))}) * @S",
      vel=f"({RD} * {E_rng((600, 1300))} + {SIDE} * (@M - 0.5) * 500.0 + float3(0,0,{E_rng((100, 300))})) * @S", drag=3.5,
      color=C_(1.0), heat="0.9 - 0.5 * @A", erode=ramp(.4, 1.), sort=10, **k)
    P(s, "Dust", mat=M("Dust"), rate=60, t0=0.04, t1=0.36, life=(0.7, 1.2), size=(110, 200), rot=True, spin=25.0, pos=f"{ON} + float3(0,0,30) * @S",
      vel=f"({SIDE} * (@M - 0.5) * 220.0 + {RD} * {E_rng((60, 200))} + float3(0,0,{E_rng((40, 120))})) * @S", drag=2.0,
      color=C_(1.0, "0.85"), heat="0.15 * (1.0 - @A * 3.0)", erode=ramp(.2, 1.), grow="(0.5 + 0.7 * sqrt(@A))", sort=5, **k)
    E(s, "Clods", r="mesh", mesh="SM_KW_Rock1", mat=f"{KEY}/MI_Tg_Chunk", rate=70, t0=0.04, t1=0.26, life=(0.6, 1.0), size=(8, 18),
      pos=f"{ON} + float3(0,0,10) * @S", vel=f"({SIDE} * {SGN} * {E_rng((120, 380))} + {RD} * {E_rng((100, 400))} + float3(0,0,{E_rng((350, 750))})) * @S",
      gravity=1800, drag=0.4, color="float4(0.07, 0.05, 0.045, 1.0)", grow="saturate((1.0 - @A) * 6.0)",
      update=[("Particles.MeshOrientation", "quat", "float4(normalize(float3(@M - 0.5, @R - 0.5, 0.3)) * sin(0.5 * (@M * 6.28 + 9.0 * @AGE)), cos(0.5 * (@M * 6.28 + 9.0 * @AGE)))")],
      sort=6, **k)
    P(s, "Sparks", mat=M("Spark"), rate=140, t0=0.03, t1=0.25, life=(0.2, 0.45), size=(7, 13), aspect=8.0, align="vel", pos=f"{ON} + float3(0,0,15) * @S",
      vel=f"({SIDE} * {SGN} * {E_rng((300, 900))} + {RD} * {E_rng((200, 700))} + float3(0,0,{E_rng((150, 600))})) * @S", gravity=900, drag=2.0,
      color=C_(1.2, FADE), heat="1.15 - 0.6 * @A", sort=14, **k)
    P(s, "Embers", mat=M("Ember"), t0=0.2, count=22, life=(0.8, 1.4), size=(10, 18), pos=f"{MID} + {SIDE} * (@Q - 0.5) * 2.4 * {GAP} * @S + {RD} * {LEN} * (@R - 0.5) + float3(0,0,{E_rng((15, 90))}) * @S",
      vel=f"float3(0,0,{E_rng((30, 120))}) * @S", curl=(200, .01), drag=1.2, color=C_(1.0, "(1.0 - @A) * (0.6 + 0.4 * sin(@AGE * 25.0 + @M * 40.0))"),
      heat="1.0 - 0.7 * @A", sort=15, **k)
    END = f"({MID} + {RD} * {LEN} * 0.5 + float3(0,0,50) * @S)"
    P(s, "EndFlash", mat=M("Star"), t0=TR[2] + DRAW, life=0.14, size=360, pos=END, color=C_(1.0, "1.0"),
      update=[("Particles.CameraOffset", "float", "40.0 * @S")], heat="1.25", erode=ramp(.5, 1.), grow="(0.5 + 0.7 * sqrt(@A))", sort=21, **k)
    E(s, "RakeLight", r="light", t0=0.02, life=0.4, size=900, pos=f"{MID} + float3(0,0,140)", hq=True,
      color="float4(@C.rgb * 7.0 * pow(1.0 - @A, 2.0), 1.0)", **k)
    E(s, "EndLight", r="light", t0=TR[2] + DRAW, life=0.25, size=500, pos=END, hq=True,
      color="float4(@C.rgb * 7.0 * pow(1.0 - @A, 2.0), 1.0)", **k)
