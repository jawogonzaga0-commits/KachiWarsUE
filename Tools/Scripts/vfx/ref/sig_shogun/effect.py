"""NS_IaidoFlash (shogun Q, Iaido Draw dash). Anchor: DashStart (origin = dash start on the ground, User.Target = dash end).

0.00       an ultra-thin white-hot line appears along the whole dash path at chest height in ONE frame (+ speed lines)
0.00-0.10  it holds
0.10       the world splits along it: the line flares and opens into a crimson-black rift (torn hot lips), a sumi brush cut is
           drawn on the ground start -> end, crimson tongues peel off sideways and blossom petals burst out of the cut
0.14       sheathing click: a crisp horizontal flare + a few sparks at the end point
0.2-1.6    the rift erodes shut from its edges, the brush cut cools and fades, petals flutter down (flip, spin, drift)
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.modules.pop("sigkit", None)      # several sig_* keys may build in one launch: always take this folder's copy
from sigkit import *

KEY, NAME = "sig_shogun", "NS_IaidoFlash"
TS, TC = 0.10, 0.14          # split, click
MOMENTS = [0.03, 0.105, 0.15, 0.22, 3.5, 0.32, 0.50, 0.85, 1.30]
SPACING, TARGET = 1600, (700.0, -260.0, 0.0)
M = lambda n: f"{KEY}/MI_Sh_{n}"
RED = (0.863, 0.058, 0.058)      # EF4444 linear
HZ = "float3(0,0,100) * @S"     # chest height
MID = f"(Engine.Owner.Position + {DIR} * {LEN} * 0.5)"
SGN = "(step(0.5, @Q) * 2.0 - 1.0)"


def assets():
    import_private(KEY); bc7(KEY); build_master(KEY, "M_Sh_FX")
    mk = MK(KEY, "Sh", "M_Sh_FX")
    dark = (.030, .004, .006, 1)
    mk("Line", "Line", Bright=1.6, White=1.0, Soft=.2, NoiseErode=.0, DepthFade=10)
    mk("LineGlow", "Line", Bright=1.1, White=.2, Soft=.2, NoiseErode=.0, DepthFade=20, Opacity=.0)
    mk("Rift", "Rift", Bright=1.5, White=.35, Soft=.25, NoiseErode=.25, DepthFade=20, HeatNoise=.3, NoiseScale=1.3, PanV=-1.0, TintHue=.3, tint=dark)
    mk("Brush", "Brush", Bright=1.45, White=.25, Soft=.25, NoiseErode=.3, DepthFade=3, RevOn=1, RevAxis=0, RevFlip=1, RevSoft=.10, RevNoise=.05,
       HeadHeat=.9, Opacity=.95, TintHue=.25, tint=(.022, .004, .006, 1))
    mk("Tongue", "Tongue", Cols=2, Rows=2, Bright=1.4, White=.3, Soft=.3, NoiseScale=1.2, PanV=.8, Warp=.04, DepthFade=10, TintHue=.3, tint=dark)
    mk("Petal", "Petal", Cols=2, Rows=2, Bright=1.3, White=.0, Soft=.3, NoiseErode=.4, DepthFade=5, HotPow=.7, DeepPow=1.2, TintHue=.6, Shade=.55,
       tint=(.55, .22, .26, 1))
    mk("Flash", "Flash", Bright=1.7, White=1.0, Soft=.3, DepthFade=10)
    mk("Spark", "Spark", Bright=1.9, White=.6, DepthFade=8)


@system(NAME, 1.7, user=("Color", "Scale", "Target"), color=RED, bounds=(1600, 1600, 600))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    ALONG = f"Engine.Owner.Position + {DIR} * {LEN} * @R"
    # ---------------- the razor line (one frame on, holds 0.1 s, flares at the split)
    FL = f"exp(-pow((@AGE - {TS}) * 28.0, 2.0))"
    P(s, "Line", mat=M("Line"), t0=0.0, life=0.2, size=12, align="vel", pos=f"{MID} + {HZ}", vel=f"{DIR} * 5.0",
      update=[("Particles.SpriteSize", "vec2", f"float2(@Z * (1.0 + 2.5 * {FL}), {LEN} * 1.03)")],
      color=C_(1.0, f"1.0 - saturate((@AGE - 0.11) / 0.09)"), heat="1.4", sort=20, **k)
    P(s, "LineGlow", mat=M("LineGlow"), t0=0.0, life=0.26, size=70, align="vel", pos=f"{MID} + {HZ}", vel=f"{DIR} * 5.0",
      update=[("Particles.SpriteSize", "vec2", f"float2(@Z * (1.0 + 1.5 * {FL}), {LEN} * 1.1)")],
      color=C_(1.0, f"0.8 * (1.0 - saturate((@AGE - 0.12) / 0.14))"), heat="0.7", sort=19, **k)
    P(s, "GlintStart", mat=M("Flash"), t0=0.0, life=0.1, size=170, pos=f"Engine.Owner.Position + {HZ}", color=C_(1.0, FADE),
      update=[("Particles.CameraOffset", "float", "40.0 * @S")], heat="1.2", grow="(0.6 + 0.5 * @A)", sort=21, **k)
    P(s, "SpeedLines", mat=M("Spark"), t0=0.0, count=12, life=(0.12, 0.22), size=(6, 10), aspect=30.0, align="vel",
      pos=f"Engine.Owner.Position + {DIR} * {LEN} * 0.8 * @R + {SIDE} * (@Q - 0.5) * 140.0 * @S + float3(0,0,{E_rng((40, 170))}) * @S",
      vel=f"{DIR} * {E_rng((2500, 4000))} * @S", drag=3.0, color=CW_(1.0, .5, FADE), heat="1.0", sort=18, **k)
    # ---------------- the split
    OPEN = f"(1.0 - pow(1.0 - saturate(@AGE / 0.08), 3.0)) * (1.0 - 0.5 * {ramp(.4, 1.)})"
    P(s, "Rift", mat=M("Rift"), t0=TS, life=0.55, size=190, align="vel", pos=f"{MID} + {HZ}", vel=f"{DIR} * 5.0",
      update=[("Particles.SpriteSize", "vec2", f"float2(@Z * {OPEN}, {LEN} * 1.0)")],
      color=C_(1.0), heat="1.15 - 0.6 * @A", fill="0.08", erode=ramp(.3, 1.), sort=16, **k)
    P(s, "BrushCut", r="mesh", mesh=f"{KEY}/SM_Sh_Strip", mat=M("Brush"), t0=TS - 0.01, life=1.25, size=100, pos=f"{MID} + float3(0,0,3)",
      axes=f"float3({LEN} * 1.06 * 0.01 / @S, 1.15, 1.0)", orient=flat_q(DIR), color=C_(1.0),
      heat=f"1.15 * (1.0 - {ramp(.04, .45)}) + 0.15", erode=ramp(.5, 1.), reveal="saturate(@AGE / 0.06)", sort=1, **k)
    P(s, "Wake", mat=M("Tongue"), t0=TS, count=26, life=(0.22, 0.4), size=(40, 70), aspect=3.5, align="vel",
      pos=f"{ALONG} + float3(0,0,{E_rng((80, 120))}) * @S",
      vel=f"({SIDE} * {SGN} * {E_rng((500, 1000))} + {DIR} * {E_rng((200, 500))} + float3(0,0,{E_rng((-100, 150))})) * @S", drag=5.0,
      color=C_(1.0), heat="1.0 - 0.6 * @A", erode=ramp(.3, 1.), sort=14, **k)
    FLIP = "abs(cos(@AGE * 7.0 + @M * 30.0))"
    P(s, "Petals", mat=M("Petal"), t0=TS + 0.01, count=70, life=(1.0, 1.6), size=(26, 40),
      pos=f"{ALONG} + {SIDE} * (@Q - 0.5) * 40.0 * @S + float3(0,0,{E_rng((80, 120))}) * @S",
      vel=f"({SIDE} * {SGN} * {E_rng((150, 520))} + {DIR} * {E_rng((50, 300))} + float3(0,0,{E_rng((100, 350))})) * @S",
      gravity=160, drag=1.6, curl=(180, .015),
      update=[("Particles.SpriteRotation", "float", "@M * 360.0 + 140.0 * sin(@AGE * 5.0 + @M * 20.0)"),
              ("Particles.SpriteSize", "vec2", f"float2(@Z * (0.25 + 0.75 * {FLIP}), @Z * 1.3)")],
      color=CW_(1.0, .35, f"saturate(@A * 10.0) * (1.0 - {ramp(.7, 1.)})"), heat="0.8 - 0.25 * @A", erode=ramp(.75, 1.), sort=12, **k)
    # ---------------- sheathing click at the end point
    END = f"{P1} + {HZ}"
    P(s, "Click", mat=M("Flash"), t0=TC, life=0.14, size=440, pos=END, color=C_(1.0, "1.0"),
      update=[("Particles.CameraOffset", "float", "50.0 * @S")], heat="1.3", erode=ramp(.5, 1.), grow="(0.5 + 0.7 * sqrt(@A))", sort=22, **k)
    P(s, "ClickSparks", mat=M("Spark"), t0=TC, count=12, life=(0.2, 0.4), size=(7, 12), aspect=8.0, align="vel", pos=END,
      vel=f"{RANDDIR} * {E_rng((400, 900))} * @S", drag=3.0, gravity=600, color=C_(1.2, FADE), heat="1.15 - 0.5 * @A", sort=21, **k)
    E(s, "LineLight", r="light", t0=0.0, life=0.25, size=700, pos=f"{MID} + float3(0,0,120)", hq=True,
      color="float4(lerp(@C.rgb, float3(1,1,1), 0.4) * 8.0 * pow(1.0 - @A, 2.0), 1.0)", **k)
    E(s, "ClickLight", r="light", t0=TC, life=0.25, size=500, pos=f"{P1} + float3(0,0,130)", hq=True,
      color="float4(@C.rgb * 8.0 * pow(1.0 - @A, 2.0), 1.0)", **k)
