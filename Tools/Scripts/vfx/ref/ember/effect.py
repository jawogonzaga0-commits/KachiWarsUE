"""NS_EmberMissile: red launch flash + spark ring -> flame teardrop missile that sheds black soot flakes and red embers which
fall and linger behind it -> impact crown: a ring of sparks and embers bursting outward, small red flash, embers drifting down.
Origin = the caster's feet (launch point 120 cm up, 50 cm forward), User.Target = what is hit, User.Duration = flight time."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "bolter"))
from bpaintkit import *

KEY, NAME = "ember", "NS_EmberMissile"
FLY = 0.55                                     # default User.Duration
MOMENTS = [0.03, 0.15, 0.30, 0.45, 0.56, 0.62, 0.72, 0.90, 1.25]
SPACING, TARGET = 2000, (900.0, -250.0, 110.0)
M = lambda n: f"{KEY}/MI_Em_{n}"


def assets():
    import_private(KEY); bc7(KEY); build_master(KEY, "M_Em_Paint")
    def mk(n, tex, **sc):
        tint = sc.pop("tint", None)
        mi_private(KEY, "MI_Em_" + n, f"{KEY}/M_Em_Paint", sc, {"Tex": f"{KEY}/T_Em_{tex}"}, {"SmokeTint": tint} if tint else None)
    black = (.012, .008, .008, 1)
    mk("Head", "Head", Cols=4, Bright=1.45, White=.45, HotPow=.6, Soft=.2, NoiseErode=.2, NoiseScale=1.4, PanV=-1.2, Warp=.04, DepthFade=10, tint=(.05, .006, .004, 1))
    mk("Tongue", "Head", Cols=4, Flip=1, Bright=1.3, White=.1, HotPow=.7, Soft=.25, NoiseErode=.4, NoiseScale=1.6, PanV=-.8, Warp=.06, DepthFade=10, tint=black)
    mk("Soot", "Soot", Cols=2, Rows=2, Bright=1.4, White=.0, Soft=.25, NoiseErode=.35, NoiseScale=2.0, DepthFade=10, Shade=.45, Opacity=1.0, tint=black)
    mk("Crown", "Crown", Bright=1.5, White=.25, Soft=.25, NoiseErode=.25, NoiseScale=2.0, PanU=.2, DepthFade=6, Opacity=.8, tint=black)
    mk("Flash", "Flash", Bright=1.35, White=.3, Soft=.3, NoiseErode=.3, DepthFade=20, Opacity=.4, tint=(.04, .005, .004, 1))
    mk("Spark", "Spark", Bright=1.9, White=.35, DepthFade=6)
    mk("Ember", "Ember", Bright=1.9, White=.25, DepthFade=6)


@system(NAME, 1.9, user=("Color", "Scale", "Target", "Duration"), color=(1.0, 0.10, 0.02), duration=FLY, bounds=(1700, 1700, 900))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    MUZ = "(Engine.Owner.Position + (Engine.Owner.SystemXAxis * 50.0 + float3(0,0,120)) * @S)"
    DV = f"(@TGT - {MUZ})"
    D = f"normalize({DV} + float3(0.001, 0, 0))"
    SIDE = f"normalize(cross(float3(0,0,1), {D}) + float3(0, 0.0001, 0))"
    UPV = f"cross({D}, {SIDE})"
    ARC = "70.0 * @S"
    path = lambda u: f"({MUZ} + {DV} * saturate({u}) + float3(0,0,1) * sin(3.14159 * saturate({u})) * {ARC})"
    vdir = lambda u: f"normalize({DV} + float3(0,0,1) * 3.14159 * cos(3.14159 * saturate({u})) * {ARC} + float3(0.001,0,0))"
    UF = "(Emitter.LoopedAge / max(@D, 0.05))"          # flight progress at spawn time
    UH = "(@AGE / max(@D, 0.05))"                        # head particle's own progress
    HIT = "(@TGT - " + D + " * 25.0 * @S)"
    N2 = f"normalize(float3(0,0,1) - {D} * 0.8)"          # crown plane tilted half-way to the ground: reads from above and from the side
    RING = f"(cos(@M * @TAU) * {SIDE} + sin(@M * @TAU) * cross({N2}, {SIDE}))"
    # ---------------------------------------------------------------- launch
    P(s, "LaunchFlash", mat=M("Flash"), t0=0.0, life=.12, size=120, rot=True, pos=f"{MUZ} + {D} * 20.0 * @S", color=C_(1.0),
      heat="1.1 - 0.6 * @A", erode=ramp(.3, 1.), grow="(0.5 + 0.6 * " + OUT3 + ")", sort=8, **k)
    P(s, "LaunchRing", mat=M("Spark"), t0=0.0, count=16, life=(.15, .3), size=(9, 14), aspect=4.0, align="vel", pos=f"{MUZ} + {D} * 25.0 * @S",
      vel=f"({RING} * {E_rng((350, 650))} + {D} * 120.0) * @S", drag=5.0, color=C_(1.05, FADE), heat="1.1 - 0.6 * @A", sort=9, **k)
    # ---------------------------------------------------------------- missile head (lives exactly the flight time)
    HU = [("Particles.Position", "pos", path(UH)), ("Particles.Velocity", "vec3", f"{vdir(UH)} * 10.0")]
    P(s, "Head", mat=M("Head"), t0=0.0, life="@D", size=72, align="vel", pos=MUZ, vel=f"{D} * 10.0",
      update=[("Particles.Position", "pos", f"{path(UH)} - {vdir(UH)} * 38.0 * @S"), HU[1],
              ("Particles.SpriteSize", "vec2", f"float2(1.0 + 0.10 * sin(@AGE * 47.0), 3.0 + 0.3 * sin(@AGE * 31.0)) * @Z * saturate(@AGE * 14.0 + 0.3)")],
      color=C_(1.0, "1.0"), heat="1.1", sort=10, **k)
    P(s, "HeadB", mat=M("Tongue"), t0=0.0, life="@D", size=95, align="vel", pos=MUZ, vel=f"{D} * 10.0",
      update=[("Particles.Position", "pos", f"{path(UH)} - {vdir(UH)} * 60.0 * @S"), HU[1],
              ("Particles.SpriteSize", "vec2", f"float2(1.0 + 0.15 * sin(@AGE * 37.0 + 1.0), 3.2 + 0.5 * sin(@AGE * 23.0)) * @Z * saturate(@AGE * 10.0 + 0.2)")],
      color=C_(1.0, "1.0"), heat="0.9", erode="0.1", sort=9, **k)
    P(s, "Core", mat=M("Ember"), t0=0.0, life="@D", size=62, pos=MUZ, update=[HU[0]], color=C_(1.0, "1.0"), heat="1.25",
      grow="(0.9 + 0.15 * sin(@AGE * 53.0))", sort=11, **k)
    # ---------------------------------------------------------------- body licks, soot and embers left behind
    HERE = path(UF)
    VD = vdir(UF)
    P(s, "Licks", mat=M("Tongue"), rate=120, t0=0.02, t1="@D", life=(.08, .16), size=(22, 36), aspect=3.0, align="vel",
      pos=f"{HERE} - {VD} * 30.0 * @S + {RANDDIR} * 8.0 * @S", vel=f"({VD} * 80.0 + {RANDDIR} * 40.0) * @S",
      color=C_(1.0), heat="0.95 - 0.6 * @A", erode="0.25 + 0.75 * @A", grow="(1.0 - 0.5 * @A)", sort=7, **k)
    P(s, "Soot", mat=M("Soot"), rate=170, t0=0.03, t1="@D", life=(.6, 1.1), size=(14, 30), rot=True, spin=220.0,
      pos=f"{HERE} - {VD} * 45.0 * @S + {RANDDIR} * 12.0 * @S", vel=f"({RANDDIR} * 70.0 + float3(0,0,-30) - {VD} * 40.0) * @S",
      gravity=160, drag=2.5, curl=(120, .01), color=C_(1.0, "1.0"), heat="0.9 * saturate(1.0 - @A * 4.0)", erode=ramp(.45, 1.),
      grow="(1.0 - 0.3 * @A)", sort=3, **k)
    P(s, "TrailEmbers", mat=M("Ember"), rate=130, t0=0.03, t1="@D", life=(.4, 1.0), size=(9, 15),
      pos=f"{HERE} - {VD} * 35.0 * @S + {RANDDIR} * 14.0 * @S", vel=f"({RANDDIR} * 110.0 - {VD} * 60.0) * @S", gravity=260, drag=2.0,
      color=C_(1.0, "(1.0 - @A) * (0.55 + 0.45 * sin(@AGE * 33.0 + @M * 30.0))"), heat="1.15 - 0.7 * @A", sort=6, **k)
    P(s, "HeadSparks", mat=M("Spark"), rate=120, t0=0.02, t1="@D", life=(.08, .22), size=(6, 11), aspect=3.5, align="vel",
      pos=f"{HERE} - {VD} * 15.0 * @S", vel=f"({RANDDIR} * 260.0 + {VD} * 150.0) * @S", drag=3.0, color=C_(1.05, FADE), heat="1.15", sort=12, **k)
    # ---------------------------------------------------------------- impact crown
    P(s, "HitFlash", mat=M("Flash"), t0="@D", life=.14, size=170, rot=True, pos=HIT, color=C_(1.0),
      heat="0.9 - 0.6 * @A", erode=ramp(.25, 1.), grow="(0.45 + 0.7 * " + OUT3 + ")", sort=8, **k)
    P(s, "Crown", mat=M("Crown"), t0="@D", life=.40, size=320, pos=HIT + " + float3(0,0,35) * @S", color=C_(1.0),
      heat="1.1 - 0.8 * @A", erode="0.22 + 0.78 * " + ramp(.0, .75), grow="(0.3 + 0.8 * " + OUT5 + ")", sort=7, **k)
    P(s, "CrownSparks", mat=M("Spark"), t0="@D", count=52, life=(.22, .5), size=(9, 15), aspect=5.0, align="vel", pos=HIT,
      vel=f"({RING} * {E_rng((600, 1250))} - {D} * {E_rng((60, 260))} + float3(0,0,1) * {E_rng((150, 450))}) * @S", drag=4.5, gravity=250, color=C_(1.05, FADE), heat="1.15 - 0.6 * @A", sort=9, **k)
    P(s, "CrownEmbers", mat=M("Ember"), t0="@D + 0.01", count=64, life=(.7, 1.25), size=(16, 26), pos=f"{HIT} + {RING} * 30.0 * @S",
      vel=f"({RING} * {E_rng((200, 480))} - {D} * 90.0) * @S", drag=3.0, gravity=110, curl=(90, .01),
      color=C_(1.1, "(1.0 - @A * @A) * (0.6 + 0.4 * sin(@AGE * 29.0 + @M * 30.0))"), heat="1.2 - 0.6 * @A", sort=6, **k)
    P(s, "HitSoot", mat=M("Soot"), t0="@D + 0.02", count=12, life=(.5, .85), size=(8, 16), rot=True, spin=260.0, pos=f"{HIT} + {RING} * 20.0 * @S",
      vel=f"({RING} * {E_rng((120, 300))} - {D} * 60.0) * @S", drag=2.5, gravity=180, color=C_(1.0, "1.0"), heat="0.7 * saturate(1.0 - @A * 4.0)",
      erode=ramp(.4, 1.), sort=4, **k)
    # ---------------------------------------------------------------- lights
    E(s, "HeadLight", r="light", t0=0.0, life="@D", size=380, pos=MUZ, update=[HU[0]], hq=True, color="float4(@C.rgb * 3.0, 1.0)", **k)
    E(s, "HitLight", r="light", t0="@D", life=.25, size=520, pos=HIT, hq=True, color=f"float4(@C.rgb * 9.0 * {FADE2}, 1.0)", **k)
