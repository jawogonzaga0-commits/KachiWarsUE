"""NS_MeteorCataclysm: telegraph ring -> falling meteor with smoke-fire trail -> splash crown -> lava-veined cloud front -> black smoke + embers."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "meteor"))
from paintkit import *

KEY, NAME = "meteor", "NS_MeteorCataclysm"
MOMENTS = [0.30, 0.62, 0.78, 0.86, 1.00, 1.20, 1.55, 2.00, 2.60]
SPACING, TARGET = 2000, None
T = 0.74           # impact
M = lambda n: f"{KEY}/MI_Met_{n}"
S_ = lambda n: f"{KEY}/SM_Met_{n}"


def assets():
    import_private(KEY); bc7(KEY); build_master(KEY, "M_Met_Paint")
    def mk(n, tex, **sc):
        tint = sc.pop("tint", None)
        mi_private(KEY, "MI_Met_" + n, f"{KEY}/M_Met_Paint", sc, {"Tex": f"{KEY}/T_Met_{tex}"}, {"SmokeTint": tint} if tint else None)
    black = (.016, .012, .012, 1)
    mk("Tongue", "Tongue", Cols=4, Flip=1, Bright=1.35, White=.0, HotPow=.75, Soft=.25, NoiseScale=1.2, PanV=.6, Warp=.05, DepthFade=25, tint=black)
    mk("Crown", "Tongue", Bright=1.35, White=.0, HotPow=.75, Soft=.25, NoiseScale=2.0, PanV=.7, Warp=.012, DepthFade=12, tint=black)
    mk("Puff", "Puff", Cols=2, Rows=2, Bright=1.45, White=.2, Soft=.35, NoiseScale=.8, Warp=.07, PanV=.12, HeatNoise=.7, EdgeHeat=.35, NoiseErode=.45,
       DepthFade=90, Shade=.35, Opacity=.92, tint=(.020, .015, .015, 1))
    mk("Ring", "Ring", Bright=1.4, White=.3, Soft=.3, DepthFade=4, Warp=.02, PanU=.2, PanV=.3, HeatNoise=.6, NoiseScale=2., Opacity=.8, tint=black)
    mk("Ground", "Ground", Bright=1.5, White=.35, Soft=.3, DepthFade=4, HeatNoise=.5, NoiseScale=1.5, PanU=.08, Opacity=.9, tint=(.014, .011, .011, 1))
    mk("Comet", "Comet", Bright=1.6, White=.35, Soft=.3, Warp=.07, PanV=-1.4, NoiseScale=.9, HeatNoise=.35, DepthFade=40, tint=black)
    mk("Front", "Front", Bright=1.3, White=.05, Soft=.3, RimAmt=.0, RimPow=1.4, RimOp=-.95, HeatNoise=.8, NoiseScale=1.6, PanV=-.15, Opacity=.7,
       DepthFade=30, EdgeHeat=.6, NoiseErode=.62, tint=(.030, .016, .013, 1))
    mk("Ember", "Ember", Bright=2.0, White=.2, DepthFade=8)
    mk("Spark", "Spark", Bright=2.0, White=.5, DepthFade=8)
    mi_private(KEY, "MI_Met_Rock", "M_KW_FX_Debris", {"EmberAmt": 1.3, "CoolRate": .25})
    mi_private(KEY, "MI_Met_Chunk", "M_KW_FX_Debris", {"EmberAmt": .8, "CoolRate": 1.1})


TUMBLE = ("float4(normalize(float3(@M - 0.5, @R - 0.5, 0.3)) * sin(0.5 * (@M * 6.28 + {w} * @AGE)), cos(0.5 * (@M * 6.28 + {w} * @AGE)))")


@system(NAME, 3.4, user=("Color", "Scale", "Radius"), color=(1.0, 0.27, 0.03), radius=600.0, bounds=(1500, 1500, 2200))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    SKY = "(Engine.Owner.Position + float3(-820.0, -520.0, 1750.0) * User.Scale)"
    HIT = "(Engine.Owner.Position + float3(0.0, 0.0, 50.0) * User.Scale)"
    T0 = 0.22                                     # meteor appears
    fq = lambda a: f"lerp({SKY}, {HIT}, pow(saturate({a}), 1.35))"
    along = "normalize(float3(820.0, 520.0, -1700.0))"
    RR = "(@RAD / 600.0)"
    # ---- telegraph
    P(s, "TeleRing", r="mesh", mesh=PLANE, mat=M("Ring"), t0=0.0, life=T + .05, size="1.75 * @RAD / @S", pos="@O + float3(0,0,5)", spin=-.7, rot=True,
      grow="(1.12 - 0.12 * " + ramp(0, .35) + ")", color=C_(1.0, "smoothstep(0.0, 0.16, @A)"), heat="(0.45 + 0.75 * @A * @A)", erode="(1.0 - smoothstep(0.0, 0.4, @A)) * 0.75", sort=1, **k)
    P(s, "TeleShrink", r="mesh", mesh=PLANE, mat=M("Ring"), t0=0.12, life=T - .12, size="1.75 * @RAD / @S", pos="@O + float3(0,0,7)", spin=1.6, rot=True,
      grow="(1.0 - 0.80 * @A * @A)", color=C_(.9, "smoothstep(0.0, 0.3, @A) * 0.8"), heat="(0.35 + 0.6 * @A)", erode="0.25", sort=2, **k)
    P(s, "TeleFlames", mat=M("Tongue"), rate=34, t0=.05, t1=T - .1, life=(.28, .5), size=(60, 115), aspect=2.0, align="vel",
      pos=f"@O + {RINGDIR} * @RAD * 0.64 + float3(0,0,30)", vel="float3(0,0,70) * @S", color=C_(1.0), heat="(1.0 - 0.5 * @A)",
      erode=ramp(.25, 1.), grow="(0.6 + 0.6 * @A)", sort=3, **k)
    # ---- fall
    P(s, "Comet", mat=M("Comet"), t0=T0, life=T - T0, size=330, aspect=2.9, align="vel", pos=SKY, vel=f"{along} * 10.0",
      update=[("Particles.Position", "pos", f"{fq('@A')} - {along} * 330.0 * @S")], color=C_(1.1, "smoothstep(0.0, 0.2, @A)"), heat="1.0", fill="0.15", sort=8, **k)
    E(s, "Rock", r="mesh", mesh=S_("Rock"), mat=M("Rock"), t0=T0, life=T - T0, size=150, pos=SKY,
      update=[("Particles.Position", "pos", fq("@A")), ("Particles.MeshOrientation", "quat", TUMBLE.format(w="7.0"))], color="float4(0.10, 0.06, 0.05, 1.0)", **k)
    P(s, "Trail", mat=M("Puff"), rate=62, t0=T0, t1=T, life=(.40, .70), size=(210, 340), rot=True,
      pos=f"lerp({SKY}, {HIT}, pow(saturate((Emitter.LoopedAge - {T0}) / {T - T0:.3f}), 1.35)) - {along} * 120.0 * @S + {RANDDIR} * 45.0 * @S", vel=f"{RANDDIR} * 70.0 * @S", drag=1.5,
      color=C_(1.0, "0.95"), heat="1.1 * (1.0 - " + ramp(.15, .75) + ")", fill="0.62 * (1.0 - " + ramp(.0, .42) + ")", erode=ramp(.25, 1.),
      grow="(0.55 + 0.65 * sqrt(@A))", sort=5, **k)
    P(s, "FallSparks", mat=M("Spark"), rate=40, t0=T0, t1=T, life=(.25, .5), size=(9, 16), aspect=9, align="vel",
      pos=f"lerp({SKY}, {HIT}, pow(saturate((Emitter.LoopedAge - {T0}) / {T - T0:.3f}), 1.35)) + {RANDDIR} * 90.0 * @S", vel=f"(-{along} * 260.0 + {RANDDIR} * 220.0) * @S",
      color=C_(1.1, FADE), sort=6, **k)
    # ---- impact: splash crown
    P(s, "CrownLow", r="mesh", mesh=S_("Crown"), mat=M("Crown"), t0=T, life=.42, size="1.95 * @RAD / @S", axes="float3(1.0, 1.0, 1.0 - 0.25 * @A)", pos="@O + float3(0,0,6)",
      rot=True, grow=f"(0.22 + 0.78 * {OUT5})", color=C_(1.0), heat="0.92 - 0.35 * @A", fill="0.25 * (1.0 - @A)", erode=ramp(.22, .98), sort=12, **k)
    P(s, "CrownHigh", r="mesh", mesh=S_("Crown"), mat=M("Crown"), t0=T + .03, life=.40, size="1.25 * @RAD / @S", axes="float3(0.9, 0.9, 2.4)", pos="@O + float3(0,0,6)",
      rot=True, grow=f"(0.25 + 0.75 * {OUT5})", color=C_(1.0), heat="0.95 - 0.4 * @A", fill="0.2 * (1.0 - @A)", erode=ramp(.15, .95), sort=13, **k)
    P(s, "Tongues", mat=M("Tongue"), t0=T, count=16, life=(.26, .46), size=(130, 210), aspect=2.3, align="vel",
      pos=f"@O + {RINGDIR} * 90.0 * @S + float3(0,0,60)", vel=f"({RINGDIR} * {E_rng((500, 1150))} + float3(0,0,{E_rng((180, 620))})) * @S * {RR}", drag=4.5, gravity=500,
      color=C_(1.0), heat="0.95 - 0.4 * @A", erode=ramp(.2, 1.), grow="(0.65 + 0.6 * @A)", sort=14, **k)
    P(s, "Core", mat=M("Ember"), t0=T, life=.13, size=560, pos="@O + float3(0,0,80) * @S", color=C_(1.0, "1.0 - @A"), grow="(0.6 + 0.6 * @A)", sort=17, **k)
    # ---- body: burns yellow, cools to lava-veined black smoke, dissolves
    P(s, "Fireball", mat=M("Puff"), t0=T, count=18, life=(1.0, 1.5), size=(330, 520), rot=True,
      pos=f"@O + {RINGDIR} * @RAD * 0.34 * sqrt(@R) + float3(0,0,{E_rng((50, 190))} * @S)", vel=f"({RINGDIR} * {E_rng((180, 520))} + float3(0,0,{E_rng((60, 260))})) * @S * {RR}", drag=3.2,
      color=C_(1.1, "0.95"), heat="1.35 * (1.0 - " + ramp(.15, .8) + ")", fill="1.0 * (1.0 - " + ramp(.04, .32) + ")", erode=ramp(.42, 1.),
      grow=f"(0.45 + 0.75 * {OUT3})", sort=10, **k)
    P(s, "Front", r="mesh", mesh=S_("Front"), mat=M("Front"), t0=T + .04, life=.95, size="2.15 * @RAD / @S", axes="float3(1.0, 1.0, 0.62)", pos="@O + float3(0,0,-8)", rot=True,
      grow=f"(0.18 + 0.82 * {OUT3})", color=C_(1.0), heat="1.15 * (1.0 - " + ramp(.25, .95) + ")", fill="0.5 * (1.0 - " + ramp(.0, .25) + ")", erode="0.22 + 0.78 * " + ramp(.25, 1.), sort=9, **k)
    P(s, "SecondPop", r="mesh", mesh=S_("Front"), mat=M("Front"), t0=T + .26, life=.75, size="1.15 * @RAD / @S", axes="float3(1.0, 1.0, 0.95)", pos="@O + float3(60,-40,0) * @S", rot=True,
      grow=f"(0.15 + 0.85 * {OUT3})", color=C_(1.1), heat="1.3 * (1.0 - " + ramp(.3, .95) + ")", fill="0.45 * (1.0 - " + ramp(.0, .3) + ")", erode="0.22 + 0.78 * " + ramp(.25, 1.), sort=11, **k)
    P(s, "BlackSmoke", mat=M("Puff"), t0=T + .10, count=13, life=(1.3, 2.1), size=(280, 430), rot=True, spin=12,
      pos=f"@O + {RINGDIR} * @RAD * 0.55 * sqrt(@R) + float3(0,0,{E_rng((50, 150))} * @S)", vel=f"({RINGDIR} * {E_rng((60, 260))} + float3(0,0,{E_rng((70, 190))})) * @S", drag=1.4,
      color=C_(1.0, "0.85 * smoothstep(0.0, 0.10, @A)"), heat="0.95 * (1.0 - " + ramp(.1, .65) + ")", erode=ramp(.30, 1.), grow="(0.6 + 0.6 * sqrt(@A))", sort=7, **k)
    # ---- ground
    P(s, "Ground", r="mesh", mesh=PLANE, mat=M("Ground"), t0=T, life=2.3, size="2.0 * @RAD / @S", pos="@O + float3(0,0,4)", rot=True,
      grow="(0.5 + 0.5 * saturate(@AGE * 9.0))", color=C_(1.0), heat="1.25 * (1.0 - " + ramp(.15, .8) + ")", erode=ramp(.55, 1.), sort=0, **k)
    for i in range(2):
        E(s, f"Chunks{i}", r="mesh", mesh=S_("Chunk"), mat=M("Chunk"), t0=T, count=6, life=(.8, 1.3), size=(16, 46), pos=f"@O + {RINGDIR} * 130.0 * @R * @S + float3(0,0,30)",
          vel=f"({RINGDIR} * {E_rng((350, 850))} + float3(0,0,{E_rng((450, 1050))})) * @S", gravity=1900, drag=.3, color="float4(0.07, 0.05, 0.045, 1.0)",
          grow="saturate((1.0 - @A) * 6.0)", update=[("Particles.MeshOrientation", "quat", TUMBLE.format(w="9.0"))], **k) if i == 0 else None
    P(s, "Sparks", mat=M("Spark"), t0=T, count=34, life=(.35, .8), size=(11, 22), aspect=8, align="vel", pos="@O + float3(0,0,50)",
      vel=f"{RANDDIR_UP} * {E_rng((900, 2100))} * @S", gravity=1500, drag=2.0, color=C_(1.2, FADE), heat="1.15 - 0.7 * @A", grow="(1.0 - 0.6 * @A)", sort=15, **k)
    P(s, "Embers", mat=M("Ember"), t0=T + .03, count=110, life=(1.0, 2.4), size=(22, 46), pos=f"@O + {RINGDIR} * @RAD * 0.75 * sqrt(@R) + float3(0,0,{E_rng((20, 160))} * @S)",
      vel=f"({RINGDIR} * {E_rng((40, 420))} + float3(0,0,{E_rng((80, 420))})) * @S", drag=1.3, gravity=60, curl=(420, .006),
      color=C_(1.1, "(1.0 - @A) * (0.55 + 0.45 * sin(@AGE * 23.0 + @M * 40.0))"), heat="1.2 - 0.95 * @A", sort=16, **k)
    light(s, "FallLight", c, L, t0=T0, radius=700, life=T - T0, k=10.0, z=500, a="@A * @A")
    E(s, "HitLight", r="light", t0=T, life=.9, size="2.2 * @RAD / @S", pos="@O + float3(0,0,220)", hq=True, color="float4(@C.rgb * 11.0 * pow(1.0 - @A, 2.5), 1.0)", **k)
