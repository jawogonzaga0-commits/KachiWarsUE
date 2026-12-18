"""NS_ReaperVerdict (reaper F, execute). Anchor: Impact (origin = target on the ground, X = hero facing), User.Radius 300.

0.00-0.40  a dark soul pool spreads under the target; red-black soul wisps are pulled up out of it into a spectral
           scythe that materialises high above the target and winds back
0.40-0.47  the scythe swings: one tall vertical crescent is DRAWN top -> bottom through the target (razor rim, crimson-black body)
0.47       hit: tall vertical star, a cut-line scar opens on the ground along the facing (centre outwards), dark shards spray
           sideways, souls burst upward, dark smoke and sparks
0.5-2.0    crescent erodes from the top, the scar cools to a dark crimson line and fades, embers drift
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.modules.pop("sigkit", None)      # several sig_* keys may build in one launch: always take this folder's copy
from sigkit import *

KEY, NAME = "sig_reaper", "NS_ReaperVerdict"
TD, TH = 0.40, 0.47
MOMENTS = [0.18, 0.37, 0.43, 0.48, 3.5, 0.56, 0.75, 1.10, 1.60]   # pad 5 is hidden by the harness sphere
SPACING, TARGET = 1600, None
M = lambda n: f"{KEY}/MI_Rp_{n}"
RED = (0.716, 0.019, 0.019)      # DC2626 linear


def assets():
    import_private(KEY); bc7(KEY); build_master(KEY, "M_Rp_FX")
    mk = MK(KEY, "Rp", "M_Rp_FX")
    dark = (.035, .004, .006, 1)
    mk("Crescent", "Crescent", Bright=1.5, White=.35, Soft=.25, NoiseErode=.3, DepthFade=30, RevOn=1, RevAxis=0, RevSoft=.10, RevNoise=.06,
       HeadHeat=.8, HeatNoise=.25, NoiseScale=1.2, PanV=-.6, TintHue=.3, tint=dark)
    mk("Crescent2", "Crescent", Bright=1.2, White=.2, Soft=.3, NoiseErode=.4, DepthFade=30, RevOn=1, RevAxis=0, RevSoft=.12, RevNoise=.08,
       HeadHeat=.5, HeatNoise=.3, NoiseScale=1.4, PanV=-.8, Opacity=.55, TintHue=.3, tint=dark)
    mk("Blade", "Blade", Bright=1.8, White=.4, Soft=.3, NoiseErode=.5, DepthFade=20, HeatNoise=.2, NoiseScale=1.5, PanV=-.3, TintHue=.3, tint=dark)
    mk("Pool", "Pool", Bright=1.3, White=.1, Soft=.3, NoiseErode=.35, DepthFade=4, HeatNoise=.5, NoiseScale=1.5, PanU=.05, Opacity=.9, TintHue=.3, tint=dark)
    mk("Scar", "Scar", Bright=1.5, White=.3, Soft=.25, DepthFade=3, RevOn=1, RevAxis=2, RevSoft=.12, RevNoise=.1, HeadHeat=1.0, Opacity=.95,
       TintHue=.3, tint=(.025, .003, .005, 1))
    mk("Wisp", "Wisp", Cols=2, Rows=2, Bright=1.4, White=.2, Soft=.3, NoiseScale=1.2, PanV=.8, Warp=.05, DepthFade=15, HeatNoise=.3, TintHue=.3, tint=dark)
    mk("Puff", "Puff", Cols=2, Rows=2, Bright=1.3, White=0., Soft=.35, NoiseScale=.8, Warp=.07, PanV=.12, HeatNoise=.7, EdgeHeat=.3, NoiseErode=.45,
       DepthFade=60, Shade=.35, Opacity=.85, TintHue=.3, tint=(.025, .008, .010, 1))
    mk("Star", "Star", Bright=1.7, White=1., Soft=.3, DepthFade=10)
    mk("Spark", "Spark", Bright=1.9, White=.5, DepthFade=8)
    mk("Ember", "Ember", Bright=2.0, White=.3, DepthFade=8)


SIDEF = f"cross(float3(0,0,1), {FACE})"
SGN = "(step(0.5, @Q) * 2.0 - 1.0)"
ALONG = f"{FACE} * (@R - 0.5) * 1.7 * @RAD"          # random point on the cut line


@system(NAME, 2.2, user=("Color", "Scale", "Radius"), color=RED, radius=300.0, bounds=(1000, 1000, 1200))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    # ---------------- anticipation: pool, souls pulled up, ghost scythe winds back
    P(s, "Pool", r="mesh", mesh=PLANE, mat=M("Pool"), t0=0.0, life=1.9, size="1.9 * @RAD / @S", rot=True, spin=0.12, pos="@O + float3(0,0,3)",
      grow="(0.35 + 0.65 * (1.0 - pow(1.0 - saturate(@AGE * 3.0), 3.0)))", color=C_(1.0),
      heat=f"(0.45 + 0.75 * exp(-pow((@AGE - {TH}) * 7.0, 2.0))) * (1.0 - {ramp(.55, 1.)})", erode=ramp(.5, 1.), sort=0, **k)
    P(s, "Gather", mat=M("Wisp"), rate=85, t0=0.02, t1=TD + 0.02, life=(0.45, 0.7), size=(40, 70), aspect=4.0, align="vel",
      pos="@O + " + RINGDIR + " * @RAD * (0.3 + 0.6 * sqrt(@R)) + float3(0,0,10)",
      spawn=[("Particles.Velocity", "vec3", "(Engine.Owner.Position + float3(0,0,560) * @S - Particles.Position) * 1.6")],
      curl=(120, .01), color=C_(1.0, "saturate(@A * 6.0)"), heat="0.95 - 0.4 * @A", erode=ramp(.55, 1.), grow="(0.6 + 0.6 * @A)", sort=3, **k)
    S1 = f"saturate((@AGE - {TD - 0.06:.3f}) / 0.08)"
    P(s, "Blade", mat=M("Blade"), t0=0.04, life=TD + 0.06 - 0.04, size=780, pos=f"@O + float3(0, 0, 580.0 + 50.0 * saturate(@AGE / 0.3) - 360.0 * {S1} * {S1}) * @S",
      update=[("Particles.SpriteRotation", "float", f"25.0 * saturate(@AGE / 0.3) - 105.0 * {S1}")],
      color=C_(1.0), heat=f"0.8 + 0.6 * {S1}", erode=f"max(1.0 - saturate(@AGE / 0.18), 0.85 * {S1})", sort=6, **k)
    # ---------------- the cut: tall crescent drawn top -> bottom through the target
    P(s, "Crescent", mat=M("Crescent"), t0=TD, life=0.8, size=780, pos="@O + float3(0,0,300) * @S", color=C_(1.0),
      heat=f"1.15 - 0.55 * {ramp(0., .5)}", erode=ramp(.32, 1.), fill="0.12", reveal="saturate(@AGE / 0.085)", sort=8, **k)
    P(s, "CrescentEcho", mat=M("Crescent2"), t0=TD + 0.03, life=0.55, size=700, pos=f"@O + float3(0,0,290) * @S - {FACE} * 45.0 * @S", color=C_(1.0),
      heat="0.8 - 0.4 * @A", erode=ramp(.2, 1.), reveal="saturate(@AGE / 0.09)", sort=7, **k)
    # ---------------- hit
    P(s, "Star", mat=M("Star"), t0=TH, life=0.13, size=480, pos="@O + float3(0,0,70) * @S", color=C_(1.1),
      update=[("Particles.CameraOffset", "float", "60.0 * @S")], heat="1.3", erode=ramp(.5, 1.), grow="(0.6 + 0.6 * sqrt(@A))", sort=12, **k)
    P(s, "Scar", r="mesh", mesh=f"{KEY}/SM_Rp_Strip", mat=M("Scar"), t0=TH - 0.01, life=1.5, size=100, pos="@O + float3(0,0,4)",
      axes="float3(@RAD * 0.022 / @S, 1.9, 1.0)", orient=flat_q(FACE), color=C_(1.0),
      heat=f"1.25 * (1.0 - {ramp(.05, .6)}) + 0.25", erode=ramp(.45, 1.), reveal="saturate(@AGE / 0.09)", sort=1, **k)
    P(s, "Shards", mat=M("Wisp"), t0=TH, count=18, life=(0.25, 0.45), size=(60, 110), aspect=3.2, align="vel", pos=f"@O + {ALONG} * 0.8 + float3(0,0,15)",
      vel=f"({SIDEF} * {SGN} * {E_rng((500, 1100))} + float3(0,0,{E_rng((250, 650))})) * @S", drag=4.0, color=C_(1.0),
      heat="1.0 - 0.6 * @A", erode=ramp(.3, 1.), sort=9, **k)
    P(s, "SoulBurst", mat=M("Wisp"), t0=TH + 0.02, count=22, life=(0.55, 0.95), size=(50, 90), aspect=4.0, align="vel",
      pos=f"@O + {ALONG} + {RINGDIR} * 30.0 * @S + float3(0,0,20)", vel=f"(float3(0,0,{E_rng((500, 1100))}) + {RANDDIR} * 150.0) * @S", drag=1.6,
      curl=(300, .01), color=C_(1.0), heat="0.9 - 0.5 * @A", erode=ramp(.4, 1.), grow="(0.7 + 0.5 * @A)", sort=10, **k)
    P(s, "Smoke", mat=M("Puff"), t0=TH + 0.02, count=9, life=(0.8, 1.3), size=(160, 260), rot=True, spin=20.0, pos=f"@O + {ALONG} + float3(0,0,40)",
      vel=f"({SIDEF} * {SGN} * {E_rng((80, 250))} + float3(0,0,{E_rng((60, 160))})) * @S", drag=2.0, color=C_(1.0, "0.9"),
      heat="0.5 * (1.0 - @A * 2.0)", erode=ramp(.25, 1.), grow="(0.6 + 0.6 * sqrt(@A))", sort=4, **k)
    P(s, "Sparks", mat=M("Spark"), t0=TH, count=26, life=(0.25, 0.5), size=(8, 15), aspect=8.0, align="vel", pos=f"@O + {ALONG} * 0.6 + float3(0,0,30)",
      vel=f"({SIDEF} * {SGN} * {E_rng((400, 1200))} + float3(0,0,{E_rng((200, 800))})) * @S", gravity=900, drag=2.0, color=C_(1.2, FADE),
      heat="1.15 - 0.6 * @A", sort=13, **k)
    P(s, "Embers", mat=M("Ember"), t0=TH + 0.05, count=22, life=(0.8, 1.5), size=(10, 20), pos=f"@O + {ALONG} + float3(0,0,{E_rng((20, 150))}) * @S",
      vel=f"float3(0,0,{E_rng((40, 160))}) * @S", curl=(200, .01), drag=1.2, color=C_(1.0, "(1.0 - @A) * (0.6 + 0.4 * sin(@AGE * 25.0 + @M * 40.0))"),
      heat="1.0 - 0.7 * @A", sort=11, **k)
    E(s, "GatherLight", r="light", t0=0.05, life=TD, size=500, pos="@O + float3(0,0,450)", hq=True,
      color="float4(@C.rgb * 4.0 * saturate(@A * 3.0), 1.0)", **k)
    E(s, "HitLight", r="light", t0=TH, life=0.4, size=900, pos="@O + float3(0,0,150)", hq=True, color="float4(@C.rgb * 10.0 * pow(1.0 - @A, 2.0), 1.0)", **k)
