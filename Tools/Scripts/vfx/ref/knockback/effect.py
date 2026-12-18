"""NS_KnockbackStrike: slash arc -> jagged burst -> three crossing lances -> X star -> heavy hit star + beam -> ink impact frame ->
comet streaks, smoke dots and a fan scorch along the launch. Origin = the struck body, User.Target = where it is thrown."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "meteor"))
from paintkit import *

KEY, NAME = "knockback", "NS_KnockbackStrike"
MOMENTS = [0.10, 0.24, 0.55, 0.78, 0.92, 1.03, 1.09, 1.22, 1.80]
SPACING, TARGET = 1700, (560.0, -420.0, 60.0)
M = lambda n: f"{KEY}/MI_Kb_{n}"
H = 1.00            # heavy hit


def assets():
    import_private(KEY); bc7(KEY); build_master(KEY, "M_Kb_Paint")
    def mk(n, tex, **sc):
        tint = sc.pop("tint", None)
        mi_private(KEY, "MI_Kb_" + n, f"{KEY}/M_Kb_Paint", sc, {"Tex": f"{KEY}/T_Kb_{tex}"}, {"SmokeTint": tint} if tint else None)
    dark = (.030, .010, .012, 1)
    mk("Arc", "Arc", Bright=1.6, White=.5, Soft=.25, DepthFade=5, NoiseErode=.15, tint=dark)
    mk("BurstFat", "Burst", Cols=2, Rows=1, Bright=1.5, White=.6, Soft=.3, DepthFade=10, NoiseScale=2., Warp=.02, tint=dark)
    mk("Burst", "Burst", Cols=2, Rows=2, Bright=1.5, White=.6, Soft=.3, DepthFade=10, NoiseScale=2., Warp=.015, tint=dark)
    mk("Lance", "Lance", Cols=4, Flip=1, Bright=1.6, White=.6, Soft=.3, DepthFade=10, NoiseScale=1.5, Warp=.02, tint=dark)
    mk("Star", "Star", Bright=1.7, White=1., Soft=.3, DepthFade=10)
    mk("Splash", "Splash", Bright=1.8, White=1.6, Soft=.2, DepthFade=40, HotPow=.25, tint=(.001, .001, .001, 1))
    mk("Fan", "Fan", Bright=1.35, White=.4, Soft=.35, DepthFade=4, NoiseErode=.25, NoiseScale=1.5, Opacity=.95, tint=(.016, .009, .010, 1))
    mk("Puff", "Puff", Cols=2, Rows=2, Bright=1., White=0., Soft=.3, DepthFade=20, NoiseScale=1., Warp=.05, Opacity=.85, Shade=.35, TintHue=.05, tint=(.16, .14, .14, 1))
    mk("DarkPuff", "Puff", Cols=2, Rows=2, Bright=1., White=0., Soft=.4, DepthFade=40, NoiseScale=1., Warp=.07, Opacity=.7, Shade=.4, tint=(.028, .016, .017, 1))
    mk("Ember", "Ember", Bright=2.0, White=.6, DepthFade=8)
    mk("Spark", "Spark", Bright=1.9, White=.6, DepthFade=8)


@system(NAME, 2.6, user=("Color", "Scale", "Target"), color=(1.0, 0.17, 0.035), bounds=(1800, 1800, 900))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    Z = "float3(0,0,95) * @S"
    D3 = "normalize(@TGT - Engine.Owner.Position + float3(0.001, 0, 0))"
    DF = f"normalize({D3} * float3(1,1,0) + float3(0.0001, 0, 0))"           # flat launch direction
    LEN = "length(@TGT - Engine.Owner.Position)"
    SIDE = f"cross(float3(0,0,1), {DF})"
    YAW = f"(0.5 * atan2({DF}.y, {DF}.x))"
    FLAT = f"float4(0, 0, sin({YAW}), cos({YAW}))"
    # ---- 1 slash arc, tilted disc that spins through
    P(s, "Slash", r="mesh", mesh=PLANE, mat=M("Arc"), t0=0.0, life=.24, size=520, pos=f"@O + {Z}", color=C_(1.1),
      orient="float4(0.21, 0, 0, 0.977)", update=[("Particles.MeshOrientation", "quat", "float4(0.21 * cos(1.6 - 3.0 * " + OUT3 + "), 0.21 * sin(1.6 - 3.0 * " + OUT3 + "), 0.977 * sin(1.6 - 3.0 * " + OUT3 + "), 0.977 * cos(1.6 - 3.0 * " + OUT3 + "))")],
      heat="1.15 - 0.4 * @A", erode=ramp(.25, 1.), sort=3, **k)
    P(s, "SlashDark", r="mesh", mesh=PLANE, mat=M("Arc"), t0=0.03, life=.30, size=600, pos=f"@O + {Z} - float3(0,0,25)", color=C_(.6, ".8"),
      update=[("Particles.MeshOrientation", "quat", "float4(0.12 * cos(1.2 - 2.6 * " + OUT3 + "), 0.12 * sin(1.2 - 2.6 * " + OUT3 + "), 0.993 * sin(1.2 - 2.6 * " + OUT3 + "), 0.993 * cos(1.2 - 2.6 * " + OUT3 + "))")],
      heat="0.35 * (1.0 - @A)", erode=ramp(.2, 1.), sort=1, **k)
    # ---- 2 jagged burst
    P(s, "Burst1", mat=M("BurstFat"), t0=.17, count=2, life=(.18, .26), size=(520, 680), rot=True, pos=f"@O + {Z}", color=C_(1.1), heat="1.1 - 0.3 * @A", erode=ramp(.25, 1.),
      grow=f"(0.45 + 0.6 * {OUT5})", sort=6, **k)
    P(s, "Burst1Dark", mat=M("DarkPuff"), t0=.19, count=5, life=(.35, .55), size=(110, 180), rot=True, pos=f"@O + {Z} + {RANDDIR} * 70.0", vel=f"{RANDDIR} * 160.0", drag=3, color=C_(1.0, ".8"),
      heat="0.5 * (1.0 - @A * 2.0)", erode=ramp(.2, 1.), grow="(0.6 + 0.6 * @A)", sort=2, **k)
    # ---- 3 piercing lances crossing on the body (0.42 / 0.53 / 0.64), long ragged comet shapes
    for i, (t, v) in enumerate(((.42, f"({DF} * 0.9 + {SIDE} * 0.35 + float3(0,0,0.25))"), (.53, f"({DF} * -0.35 + {SIDE} * 0.95 + float3(0,0,0.30))"), (.64, f"({DF} * 0.45 - {SIDE} * 0.9 + float3(0,0,0.10))"))):
        P(s, f"Lance{i}", mat=M("Lance"), t0=t, life=.26, size=105, aspect=7.2, align="vel", pos=f"@O + {Z}", vel=f"normalize({v}) * 10.0",
          update=[("Particles.Position", "pos", f"@O + {Z} + normalize({v}) * @S * lerp(-330.0, 130.0, {OUT5})"),
                  ("Particles.SpriteSize", "vec2", "float2(1.0 - 0.65 * @A, 7.2 * (0.55 + 0.5 * saturate(@A * 6.0))) * @Z")],
          color=C_(1.15), heat="1.15 - 0.45 * @A", erode=ramp(.25, 1.), sort=7 + i, **k)
    P(s, "PierceSparks", mat=M("Spark"), bursts=[(6, .44), (6, .55), (6, .66)], life=(.15, .32), size=(8, 14), aspect=8, align="vel", pos=f"@O + {Z}", vel=f"{RANDDIR} * {E_rng((500, 1100))} * @S", drag=3,
      color=C_(1.2, FADE), sort=8, **k)
    # ---- 4 X star
    P(s, "XStar", mat=M("Burst"), t0=.74, count=3, life=(.22, .32), size=(850, 1150), rot=True, pos=f"@O + {Z}", color=C_(1.1), heat="1.25 - 0.35 * @A", erode=ramp(.3, 1.),
      grow=f"(0.5 + 0.55 * {OUT5})", sort=11, **k)
    P(s, "XRays", mat=M("Lance"), bursts=[(7, .17), (14, .74)], life=(.16, .28), size=(40, 70), aspect=13.0, align="vel", pos=f"@O + {Z}",
      vel=f"{RANDDIR} * 10.0", update=[("Particles.Position", "pos", f"@O + {Z} + normalize(Particles.Velocity) * @S * lerp(80.0, 400.0, {OUT3})")],
      color=C_(1.1), heat="1.25 - 0.45 * @A", erode=ramp(.3, 1.), grow="(0.6 + 0.6 * " + OUT3 + ")", sort=12, **k)
    # ---- 5 heavy hit: star with ring, beam along the path
    P(s, "Star", mat=M("Star"), t0=H - .03, life=.14, size=720, pos=f"@O + {Z}", color=C_(1.2, "1.0"), heat="1.2", erode=ramp(.6, 1.), grow="(0.55 + 0.55 * sqrt(@A))", sort=14, **k)
    P(s, "Beam", mat=M("Lance"), t0=H, life=.20, size=120, aspect=9.5, align="vel", pos=f"@O + {Z}", vel=f"{D3} * 10.0",
      update=[("Particles.Position", "pos", f"@O + {Z} + {D3} * {LEN} * lerp(0.0, 0.35, {OUT5})"), ("Particles.SpriteSize", "vec2", f"float2(@Z * (1.0 - 0.6 * @A), {LEN} * 2.2)")],
      color=C_(1.2), heat="1.15 - 0.3 * @A", erode=ramp(.35, 1.), sort=13, **k)
    # ---- 6 ink impact frame, 0.06 s, local
    P(s, "Ink", mat=M("Splash"), t0=H + .055, life=.085, size=1050, align="vel", pos=f"@O + {Z}", vel=f"{D3} * 10.0",
      update=[("Particles.Position", "pos", f"@O + {Z} * 1.9 + {D3} * 90.0 * @S"), ("Particles.CameraOffset", "float", "520.0 * @S")], color=C_(1.0, "1.0"), heat="2.2", grow="(0.9 + 0.2 * @A)", sort=20, **k)
    # ---- 7 launch: red comet streaks, smoke dots, scorch
    P(s, "Comets", mat=M("Lance"), t0=H + .10, count=15, life=(.3, .6), size=(46, 92), aspect=8.0, align="vel", pos=f"@O + {Z} * {E_rng((.2, 1.6))} + {DF} * {E_rng((-60, 520))} * @S + {SIDE} * (@R - 0.5) * 420.0 * @S",
      vel=f"({DF} * {E_rng((1500, 3200))} + {SIDE} * (@R - 0.5) * 950.0 + float3(0,0,{E_rng((-20, 160))})) * @S", drag=2.6, color=C_(1.0), heat="1.0 - 0.55 * @A", erode=ramp(.3, 1.),
      grow="(1.0 - 0.3 * @A)", sort=12, **k)
    P(s, "Dots", mat=M("Puff"), rate=170, t0=H + .06, t1=H + .30, life=(.6, 1.0), size=(60, 120), rot=True,
      pos=f"lerp(Engine.Owner.Position + {Z}, @TGT + float3(0,0,60), saturate((Emitter.LoopedAge - {H + .06}) / 0.24)) + {RANDDIR} * 16.0 * @S", vel=f"{RANDDIR} * 25.0 + float3(0,0,30)", drag=1.5,
      color=C_(1.0, ".95"), heat="0.0", erode=ramp(.25, 1.), grow="(0.75 + 0.45 * sqrt(@A))", sort=9, **k)
    P(s, "Fan", r="mesh", mesh=PLANE, mat=M("Fan"), t0=H + .07, life=1.25, size=780, axes="float3(1.0, 0.62, 1.0)", orient=FLAT, pos=f"@O + {DF} * 290.0 * @S + float3(0,0,4)",
      grow=f"(0.55 + 0.45 * (1.0 - pow(1.0 - saturate(@AGE * 6.0), 3.0)))", color=C_(1.4), heat="1.2 * (1.0 - " + ramp(.08, .6) + ")", erode=ramp(.35, 1.), sort=0, **k)
    P(s, "Kick", mat=M("DarkPuff"), t0=H + .08, count=9, life=(.45, .8), size=(120, 200), rot=True, pos=f"@O + {DF} * {E_rng((-40, 260))} * @S + float3(0,0,40)",
      vel=f"({DF} * {E_rng((150, 600))} + {SIDE} * (@R - 0.5) * 420.0 + float3(0,0,40)) * @S", drag=3, color=C_(1.0, ".7"), heat="0.55 * (1.0 - @A * 2.5)", erode=ramp(.2, 1.),
      grow="(0.6 + 0.7 * sqrt(@A))", sort=5, **k)
    P(s, "Sparks", mat=M("Spark"), t0=H + .02, count=30, life=(.3, .7), size=(9, 17), aspect=8, align="vel", pos=f"@O + {Z}", vel=f"({DF} * {E_rng((300, 1500))} + {RANDDIR_UP} * 480.0) * @S",
      drag=2, gravity=900, color=C_(1.2, FADE), heat="1.15 - 0.6 * @A", sort=15, **k)
    P(s, "Embers", mat=M("Ember"), t0=H + .08, count=26, life=(.6, 1.4), size=(10, 22), pos=f"@O + {Z} * 0.6 + {DF} * {E_rng((0, 520))} * @S + {SIDE} * (@R - 0.5) * 400.0 * @S", vel=f"({DF} * 130.0 + float3(0,0,{E_rng((30, 190))})) * @S",
      drag=1.3, curl=(260, .007), color=C_(1.0, "(1.0 - @A) * (0.6 + 0.4 * sin(@AGE * 25.0 + @M * 40.0))"), heat="1.1 - 0.8 * @A", sort=16, **k)
    E(s, "ComboLight", r="light", bursts=[(1, .17), (1, .74)], life=.2, size=520, pos="@O + float3(0,0,130)", hq=True, color="float4(@C.rgb * 7.0 * pow(1.0 - @A, 2.0), 1.0)", **k)
    E(s, "HitLight", r="light", t0=H, life=.45, size=950, pos="@O + float3(0,0,150)", hq=True, color="float4(@C.rgb * 10.0 * pow(1.0 - @A, 2.0), 1.0)", **k)
