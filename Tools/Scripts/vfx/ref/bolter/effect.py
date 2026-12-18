"""NS_BolterBurst: six heavy rounds in 0.5 s. Per round a chunky star muzzle flash, a white-hot tracer, pale speed lines fanning
from the muzzle, and at the target a cluster of hollow glowing rings with a tiny star and sparks. No smoke; short life.
Origin = the shooter's feet (muzzle is 135 cm up, 40 cm forward), User.Target = what is hit."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bpaintkit import *

KEY, NAME = "bolter", "NS_BolterBurst"
RT = [0.0, 0.085, 0.17, 0.255, 0.34, 0.425]        # round times
FT = 0.055                                          # tracer flight
MOMENTS = [0.01, 0.03, 0.07, 0.10, 0.20, 0.30, 0.44, 0.53, 0.70]
SPACING, TARGET = 2000, (850.0, -300.0, 110.0)
M = lambda n: f"{KEY}/MI_Bo_{n}"


def assets():
    import_private(KEY); bc7(KEY); build_master(KEY, "M_Bo_Paint")
    def mk(n, tex, **sc):
        tint = sc.pop("tint", None)
        mi_private(KEY, "MI_Bo_" + n, f"{KEY}/M_Bo_Paint", sc, {"Tex": f"{KEY}/T_Bo_{tex}"}, {"SmokeTint": tint} if tint else None)
    dark = (.030, .010, .004, 1)
    mk("Muzzle", "Muzzle", Cols=2, Rows=2, Bright=1.5, White=.45, Soft=.2, NoiseErode=.2, DepthFade=6, tint=dark)
    mk("Ring", "Ring", Cols=2, Rows=2, Bright=1.55, White=.3, Soft=.25, NoiseErode=.3, NoiseScale=1.5, DepthFade=6, Opacity=.85, tint=dark)
    mk("Tracer", "Tracer", Bright=1.7, White=.55, Soft=.2, NoiseErode=.0, DepthFade=6, tint=dark)
    mk("Line", "Line", Bright=1.1, White=1.0, Soft=.3, NoiseErode=.35, NoiseScale=2.0, DepthFade=6, Opacity=.8, tint=(.02, .02, .02, 1))
    mk("Star", "Star", Bright=1.7, White=.7, DepthFade=6)
    mk("Spark", "Spark", Bright=1.9, White=.45, DepthFade=6)
    mk("Ember", "Ember", Bright=1.8, White=.3, DepthFade=6)


@system(NAME, 1.3, user=("Color", "Scale", "Target"), color=(1.0, 0.42, 0.05), bounds=(1600, 1600, 700))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    MUZ = "(Engine.Owner.Position + (Engine.Owner.SystemXAxis * 40.0 + float3(0,0,135)) * @S)"
    D = f"normalize(@TGT - {MUZ} + float3(0.001, 0, 0))"
    LEN = f"length(@TGT - {MUZ})"
    SIDE = f"normalize(cross(float3(0,0,1), {D}) + float3(0, 0.0001, 0))"
    UPV = f"cross({D}, {SIDE})"
    JIT = "((float3(@R, @Q, @M) - 0.5) * float3(30.0, 60.0, 60.0) * @S)"
    HIT = f"(@TGT + {JIT})"
    DT = f"normalize({HIT} - {MUZ})"
    rounds = lambda n, d=0.0: [(n, round(t + d, 4)) for t in RT]
    # ---------------------------------------------------------------- muzzle
    P(s, "Muzzle", mat=M("Muzzle"), bursts=rounds(1), life=.055, size=(185, 235), rot=True, pos=f"{MUZ} + {D} * 18.0 * @S",
      color=C_(1.0), heat="1.15 - 0.4 * @A", erode=ramp(.5, 1.), grow="(0.75 + 0.4 * @A)", sort=10, **k)
    P(s, "MuzzleCone", mat=M("Tracer"), bursts=rounds(3), life=.045, size=(12, 18), aspect=6.5, align="vel", pos=f"{MUZ} + {D} * 50.0 * @S",
      vel=f"normalize({D} + {SIDE} * (@R - 0.5) * 0.7 + {UPV} * (@Q - 0.5) * 0.7) * 10.0", color=C_(1.0), heat="1.1",
      grow="(0.7 + 0.5 * @A)", sort=11, **k)
    P(s, "MuzzleGlow", mat=M("Ember"), bursts=rounds(1), life=.04, size=75, pos=f"{MUZ} + {D} * 22.0 * @S", color=C_(1.0, FADE),
      heat="0.85", grow="(0.8 + 0.4 * @A)", sort=8, **k)
    # ---------------------------------------------------------------- tracer (head reaches the hit point in FT)
    HEAD = f"lerp({MUZ}, {HIT}, saturate(@AGE / {FT}))"
    P(s, "Tracer", mat=M("Tracer"), bursts=rounds(1), life=FT + .03, size=26, align="vel", pos=MUZ, vel=f"{DT} * 10.0",
      update=[("Particles.Position", "pos", f"{HEAD} - {DT} * 170.0 * @S * saturate(@AGE / 0.02)"),
              ("Particles.SpriteSize", "vec2", "float2(@Z, @Z * 19.0 * saturate(@AGE / 0.02 + 0.2))")],
      color=C_(1.0, f"1.0 - {ramp(.7, 1.)}"), heat="1.2", sort=9, **k)
    # ---------------------------------------------------------------- pale speed lines fanning from the muzzle
    DL = f"normalize({D} + {SIDE} * (@R - 0.5) * 0.16 + {UPV} * (@Q - 0.5) * 0.16)"
    P(s, "Lines", mat=M("Line"), bursts=rounds(5, .005), life=(.12, .2), size=(14, 20), align="vel",
      pos=f"{MUZ} + {DL} * ({LEN} * (0.08 + 0.32 * @M) + 0.5 * {LEN} * (0.35 + 0.45 * @R))", vel=f"{DL} * 260.0 * @S",
      update=[("Particles.SpriteSize", "vec2", f"float2(@Z, {LEN} * (0.35 + 0.45 * @R) * (0.85 + 0.25 * @A))")],
      color="float4(lerp(@C.rgb, float3(1,1,1), 0.75) * 1.1, (1.0 - @A) * (1.0 - @A))", heat="0.95", erode=ramp(.35, 1.), sort=4, **k)
    P(s, "Shed", mat=M("Spark"), rate=140, t0=0.0, t1=RT[-1] + FT, life=(.18, .38), size=(7, 11), aspect=3.5, align="vel",
      pos=f"lerp({MUZ}, @TGT, 0.1 + 0.85 * @R) + {SIDE} * (@Q - 0.5) * 30.0 * @S", vel=f"({D} * {E_rng((150, 650))} + {RANDDIR} * 120.0) * @S",
      gravity=350, drag=1.5, color=C_(1.0, FADE), heat="1.15 - 0.6 * @A", sort=6, **k)
    # ---------------------------------------------------------------- impact: hollow ring cluster, tiny star, sparks
    RP = f"(@TGT + {RANDDIR} * {E_rng((15, 85))} * @S - {D} * 15.0 * @S)"
    P(s, "Rings", mat=M("Ring"), bursts=rounds(4, FT) + rounds(4, FT + .035), life=(.18, .32), size=(55, 95), rot=True, pos=RP,
      vel=f"({RANDDIR} * 40.0) * @S", drag=3.0,
      color=C_(1.0), heat="(0.35 + 0.8 * @M) - 0.55 * @A", erode=ramp(.45, 1.), grow=f"(0.25 + 0.75 * {OUT3})", sort=12, **k)
    P(s, "HitStar", mat=M("Star"), bursts=rounds(1, FT) + rounds(1, FT + .04), life=.07, size=(70, 120), rot=True, pos=f"@TGT - {D} * 20.0 * @S + {RANDDIR} * 30.0 * @S",
      color=C_(1.0), heat="1.2 - 0.3 * @A", grow="(0.6 + 0.6 * @A)", sort=13, **k)
    P(s, "HitSparks", mat=M("Spark"), bursts=rounds(9, FT), life=(.12, .28), size=(7, 12), aspect=4.0, align="vel", pos=f"@TGT - {D} * 20.0 * @S",
      vel=f"normalize(-{D} * 0.7 + {RANDDIR}) * {E_rng((350, 950))} * @S", drag=3.0, gravity=700, color=C_(1.05, FADE), heat="1.15 - 0.6 * @A", sort=14, **k)
    P(s, "Chips", mat=M("Ember"), bursts=rounds(2, FT + .01), life=(.3, .5), size=(8, 13), pos=f"@TGT - {D} * 20.0 * @S",
      vel=f"({RANDDIR_UP} * {E_rng((200, 420))} - {D} * 150.0) * @S", gravity=1000, drag=1.0,
      color=C_(1.0, "(1.0 - @A) * (0.6 + 0.4 * sin(@AGE * 40.0 + @M * 20.0))"), heat="1.1 - 0.7 * @A", sort=11, **k)
    # ---------------------------------------------------------------- lights
    E(s, "MuzzleLight", r="light", bursts=rounds(1), life=.06, size=320, pos=MUZ, hq=True, color=f"float4(@C.rgb * 8.0 * {FADE}, 1.0)", **k)
    E(s, "HitLight", r="light", bursts=rounds(1, FT), life=.10, size=260, pos=f"@TGT - {D} * 40.0 * @S", hq=True, color=f"float4(@C.rgb * 6.0 * {FADE2}, 1.0)", **k)
