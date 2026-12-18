"""NS_FusionCannon (pulsar R Fusion Cannon). Impact anchor, User.Radius = 575.
Charge: three stacked charge rings hover high over the target, spin up and contract while plasma motes spiral in and a
thin pilot beam marks the spot. Fire: a plasma column slams down (white core, cyan sheath, dark-violet fringe), a molten
splash coronet and drops burst out, dark steam rolls along the floor, and a glowing glass crater is left that cools
cyan -> violet -> dark while thin plasma strands rise off it."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "meteor"))
from paintkit import *

KEY, NAME = "sig_pulsar", "NS_FusionCannon"
MOMENTS = [0.18, 0.40, 0.57, 0.645, 0.66, 0.76, 0.98, 1.40, 2.10]
SPACING, TARGET = 2300, None
M = lambda n: f"{KEY}/MI_Pu_{n}"
T = 0.62                      # the slam
PURP = "lerp(@C.rgb, float3(0.40, 0.05, 1.0), 0.8)"
COLH = 950.0                  # column height (cm at Scale 1)


def CP(k, a="1.0", hue=PURP):
    return f"float4({hue} * {k}, {a})"


def assets():
    import_private(KEY); bc7(KEY); build_master(KEY, "M_Pu_Paint")
    def mk(n, tex, **sc):
        tint = sc.pop("tint", None)
        mi_private(KEY, "MI_Pu_" + n, f"{KEY}/M_Pu_Paint", sc, {"Tex": f"{KEY}/T_Pu_{tex}"}, {"SmokeTint": tint} if tint else None)
    violet = (.020, .008, .040, 1)
    mk("Ring", "Ring", Bright=1.4, White=.3, Soft=.2, DepthFade=3, NoiseErode=.25, NoiseScale=2., Opacity=.75, tint=violet)
    mk("Core", "Column", Bright=1.7, White=.9, Soft=.25, Warp=.03, NoiseScale=.8, PanV=-2.5, HeatNoise=.3, DepthFade=30, Opacity=.0, tint=violet)
    mk("Sheath", "Column", Bright=1.3, White=.0, HotPow=.9, Soft=.3, Warp=.06, NoiseScale=.9, PanV=-1.6, HeatNoise=.6, DepthFade=30, Opacity=.85, tint=violet)
    mk("Pilot", "Column", Bright=1.4, White=.5, Soft=.25, PanV=-1.0, DepthFade=10, Opacity=.4, tint=violet)
    mk("Glow", "Ember", Bright=1.5, White=.6, DepthFade=30)
    mk("Crown", "Crown", Bright=1.5, White=.35, Soft=.25, NoiseScale=1.6, PanV=.5, Warp=.03, HeatNoise=.4, DepthFade=10, Opacity=.8, tint=violet)
    mk("Drop", "Drop", Bright=1.7, White=.5, DepthFade=8, Opacity=.6, tint=violet)
    mk("Crater", "Crater", Bright=1.45, White=.35, Soft=.3, DepthFade=3, HeatNoise=.45, NoiseScale=1.4, PanU=.05, NoiseErode=.2, Opacity=.92, Shade=.25,
       TintHue=.35, tint=(.022, .020, .045, 1))
    mk("Steam", "Puff", Cols=2, Rows=2, Bright=1.2, White=0., Soft=.4, NoiseScale=.8, Warp=.07, PanV=.1, HeatNoise=.6, NoiseErode=.5, DepthFade=40,
       Shade=.4, Opacity=.85, TintHue=.3, tint=(.030, .034, .060, 1))
    mk("Spark", "Spark", Bright=1.9, White=.6, DepthFade=8)


TAN = "float3(-sin(@M * @TAU), cos(@M * @TAU), 0.0)"


@system(NAME, 2.7, user=("Color", "Scale", "Radius"), color=(0.016, 0.651, 0.855), radius=575.0, bounds=(1500, 1500, 1500))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    t = f"saturate(@AGE / {T})"
    # ---- charge: three stacked rings spin up and contract, alternate colours and directions
    for i, (z, d0, dr, hue) in enumerate(((560, 1.55, 1., "@C.rgb"), (720, 1.30, -1., PURP), (880, 1.05, 1., "@C.rgb"))):
        ang = f"({dr} * (0.6 * {t} + 4.5 * {t} * {t} * {t}) + {i * 0.5})"
        P(s, f"Ring{i}", r="mesh", mesh=PLANE, mat=M("Ring"), t0=0.04 * i, life=T + .09 - .04 * i, size=f"{d0} * @RAD / @S", pos=f"@O + float3(0,0,{z}) * @S",
          orient=f"float4(0, 0, sin(0.5 * {ang}), cos(0.5 * {ang}))",
          grow=f"(lerp(1.0, {0.62 / d0:.3f}, pow({t}, 1.8)) * (0.9 + 0.1 * " + ramp(0, .12) + ") + 0.02 * sin(@AGE * 70.0) * " + t + ")",
          color=f"float4({hue}, {ramp(0, .1)})", heat=f"(0.45 + 0.9 * {t} * {t})", erode=f"saturate((@AGE - {T - .04 * i:.3f}) / 0.09)", sort=8 + i, **k)
    P(s, "Motes", mat=M("Spark"), rate=110, t0=.05, t1=T - .05, life=(.25, .4), size=(10, 18), aspect=6, align="vel",
      pos=f"@O + {RINGDIR} * @RAD * {E_rng((.6, .9))} + float3(0,0,{E_rng((520, 900))}) * @S",
      vel=f"(-{RINGDIR} * {E_rng((700, 1100))} + {TAN} * 600.0) * @S * (@RAD / 575.0)", drag=1.0, color=C_(1.1, "saturate(@A * 5.0) * (1.0 - @A)"),
      heat="1.0", sort=11, **k)
    P(s, "Bead", mat=M("Glow"), t0=.1, life=T - .1, size=260, pos="@O + float3(0,0,540) * @S", color=C_(1.0, "@A"), grow="(0.25 + 0.75 * @A * @A)",
      heat="1.0", sort=12, **k)
    P(s, "Pilot", mat=M("Pilot"), t0=.18, life=T - .18, size=36, align="vel", vel="float3(0,0,1)", pos=f"@O + float3(0,0,{COLH * .5 - 40})  * @S",
      update=[("Particles.SpriteSize", "vec2", f"float2(36.0 * (0.4 + 0.6 * @A), {COLH - 80}) * @S")], color=C_(1.0, "@A * 0.8"), heat="0.8", sort=5, **k)
    # ---- the slam: falling head, core column + violet sheath, ground flash
    P(s, "Head", mat=M("Glow"), t0=T - .05, life=.05, size=340, keep_pos=True, pos=f"@O + float3(0,0,{COLH}) * @S",
      update=[("Particles.Position", "pos", f"@O + float3(0,0,{COLH}) * @S * (1.0 - @A)")], color=C_(1.2), heat="1.0", sort=14, **k)
    wg = "(min(saturate(@AGE * 28.0) * 1.15, 1.0 + 0.15 * (1.0 - saturate((@AGE - 0.04) * 12.0))) * (1.0 - " + ramp(.55, 1.) + "))"
    P(s, "Core", mat=M("Core"), t0=T, life=.44, size=1, align="vel", vel="float3(0,0,1)", pos=f"@O + float3(0,0,{COLH * .5}) * @S",
      update=[("Particles.SpriteSize", "vec2", f"float2(0.58 * @RAD * {wg}, {COLH} * @S)")], color=C_(1.0), heat="1.05", erode=ramp(.75, 1.), sort=15, **k)
    P(s, "Sheath", mat=M("Sheath"), t0=T, life=.5, size=1, align="vel", vel="float3(0,0,1)", pos=f"@O + float3(0,0,{COLH * .5}) * @S",
      update=[("Particles.SpriteSize", "vec2", f"float2(1.10 * @RAD * {wg}, {COLH} * @S)")], color=CP(1.0, "1.0", "lerp(@C.rgb, " + PURP + ", 0.7)"),
      heat="0.85", erode=ramp(.6, 1.), sort=13, **k)
    P(s, "Flash", mat=M("Glow"), t0=T, life=.13, size=900, pos="@O + float3(0,0,60) * @S", color=C_(1.0, "1.0 - @A"), grow="(0.6 + 0.5 * @A)", heat="1.0", sort=16, **k)
    # ---- molten splash coronet and drops
    P(s, "Crown", r="mesh", mesh=f"{KEY}/SM_Pu_Crown", mat=M("Crown"), t0=T + .01, life=.5, size="1.25 * @RAD / @S",
      axes="float3(1.0, 1.0, 2.2 * (1.0 - 0.45 * @A))", pos="@O + float3(0,0,4)", rot=True, grow=f"(0.30 + 0.70 * {OUT5})",
      color=CP(1.0, "1.0", f"lerp(@C.rgb, {PURP}, " + ramp(.2, .9) + ")"), heat="1.05 - 0.55 * @A", erode=ramp(.25, 1.), sort=12, **k)
    P(s, "Drops", mat=M("Drop"), t0=T + .01, count=26, life=(.55, .9), size=(22, 38), aspect=2.0, align="vel",
      pos=f"@O + {RINGDIR} * @RAD * 0.28 + float3(0,0,40) * @S", vel=f"({RINGDIR} * {E_rng((350, 850))} + float3(0,0,{E_rng((600, 1300))})) * @S * (@RAD / 575.0)",
      gravity=2100, drag=.3, color=CP(1.0, "1.0", f"lerp(@C.rgb, {PURP}, @A)"), heat="1.1 - 0.75 * @A", erode=ramp(.8, 1.), sort=13, **k)
    # ---- glass crater cools cyan -> violet -> dark; dark steam rolls out along the floor
    P(s, "Crater", r="mesh", mesh=PLANE, mat=M("Crater"), t0=T, life=1.95, size="1.8 * @RAD / @S", pos="@O + float3(0,0,4)", rot=True,
      grow="(0.55 + 0.45 * saturate(@AGE * 16.0))", color=CP(1.0, "1.0", f"lerp(@C.rgb, {PURP}, " + ramp(.08, .5) + ")"),
      heat="0.12 + 1.1 * (1.0 - " + ramp(.04, .65) + ")", erode=ramp(.62, 1.), sort=1, **k)
    P(s, "Steam", mat=M("Steam"), t0=T + .03, count=14, life=(.9, 1.5), size=(240, 380), rot=True, spin=10,
      pos=f"@O + {RINGDIR} * @RAD * 0.45 + float3(0,0,70) * @S", vel=f"({RINGDIR} * {E_rng((280, 650))} + float3(0,0,{E_rng((40, 140))})) * @S * (@RAD / 575.0)",
      drag=2.2, color=C_(1.0, "0.9 * " + ramp(0, .1)), heat="0.0", fill="0.7 * (1.0 - " + ramp(0, .25) + ")", erode=ramp(.3, 1.),
      grow="(0.5 + 0.7 * sqrt(@A))", sort=6, **k)
    P(s, "Sparks", mat=M("Spark"), t0=T, count=30, life=(.3, .6), size=(10, 18), aspect=9, align="vel", pos="@O + float3(0,0,60) * @S",
      vel=f"{RANDDIR_UP} * {E_rng((1000, 2200))} * @S", gravity=1300, drag=2.0, color=C_(1.2, FADE), heat="1.15 - 0.6 * @A", sort=17, **k)
    P(s, "Strands", mat=M("Spark"), rate=40, t0=T + .3, t1=T + 1.0, life=(.35, .6), size=(14, 24), aspect=12, align="vel",
      pos=f"@O + {RINGDIR} * @RAD * 0.5 * sqrt(@R) + float3(0,0,20) * @S", vel=f"float3(0,0,{E_rng((350, 700))}) * @S", drag=1.0,
      color=CP(1.0, "saturate(@A * 6.0) * (1.0 - @A)", f"lerp(@C.rgb, {PURP}, 0.4)"), heat="1.0", sort=10, **k)
    E(s, "ChargeLight", r="light", t0=.05, life=T - .05, size="1.3 * @RAD / @S", pos="@O + float3(0,0,500) * @S", hq=True, color="float4(@C.rgb * 7.0 * @A * @A, 1.0)", **k)
    E(s, "HitLight", r="light", t0=T, life=.8, size="2.0 * @RAD / @S", pos="@O + float3(0,0,180) * @S", hq=True,
      color=f"float4(lerp(@C.rgb, {PURP}, @A) * 12.0 * pow(1.0 - @A, 2.5), 1.0)", **k)
