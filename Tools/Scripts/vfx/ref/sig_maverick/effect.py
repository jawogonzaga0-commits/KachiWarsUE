"""NS_HighNoon (maverick F High Noon). Impact anchor, X = facing, User.Radius = 300.
A gun-sight reticle spins down onto the target and snaps; a warm noon glint flashes; a revolver-cylinder face
clicks into place on the ground; six rapid shots punch into its six chambers in firing order (tracer, flat star
muzzle flash, chamber flash, bullet hole, dust kick, ricochet sparks); gun-smoke wisps curl up and it all erodes."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "meteor"))
from paintkit import *

KEY, NAME = "sig_maverick", "NS_HighNoon"
MOMENTS = [0.12, 0.29, 0.37, 0.50, 0.60, 0.67, 0.90, 1.20, 1.75]
SPACING, TARGET = 1500, None
M = lambda n: f"{KEY}/MI_Mv_{n}"
N, TS, DT = 6, 0.47, 0.085
LOCK = 0.34
XA, YA = "Engine.Owner.SystemXAxis", "Engine.Owner.SystemYAxis"
YAW = f"atan2({XA}.y, {XA}.x)"
WARM = "lerp(@C.rgb, float3(1.0, 0.42, 0.10), 0.45)"          # hot brass / powder flash, derived from the hero colour
SEPIA = "lerp(@C.rgb, float3(1.0, 0.55, 0.22), 0.55)"


def CW(k, a="1.0", hue=WARM):
    return f"float4({hue} * {k}, {a})"


def IDX(off=0.0):
    return f"clamp(floor((Emitter.LoopedAge - {TS + off:.3f}) / {DT} + 0.5), 0.0, {N - 1:.1f})"


def CH(off=0.0, z=0.0):
    """Chamber centre i (angles 90, 30, -30 ... deg from the facing axis, clockwise), at .55 R."""
    a = f"(1.5707963 - {IDX(off)} * 1.0471976)"
    return f"(@O + ({XA} * cos({a}) + {YA} * sin({a})) * 0.55 * @RAD + float3(0,0,{z}) * @S)"


def B(n, off=0.0):
    return [(n, round(TS + off + i * DT, 3)) for i in range(N)]


def YAWQ(extra="0.0"):
    return f"float4(0, 0, sin(0.5 * ({YAW} + {extra})), cos(0.5 * ({YAW} + {extra})))"


def assets():
    import_private(KEY); bc7(KEY); build_master(KEY, "M_Mv_Paint")
    def mk(n, tex, **sc):
        tint = sc.pop("tint", None)
        mi_private(KEY, "MI_Mv_" + n, f"{KEY}/M_Mv_Paint", sc, {"Tex": f"{KEY}/T_Mv_{tex}"}, {"SmokeTint": tint} if tint else None)
    ink = (.016, .012, .006, 1)
    mk("Reticle", "Reticle", Bright=1.35, White=.25, Soft=.2, DepthFade=3, NoiseErode=.2, NoiseScale=2., Opacity=.85, tint=ink)
    mk("Cylinder", "Cylinder", Bright=1.3, White=.2, Soft=.2, DepthFade=3, NoiseErode=.25, NoiseScale=1.6, HeatNoise=.3, Opacity=.9, Shade=.5, tint=(.022, .016, .008, 1))
    mk("Sepia", "Sepia", Bright=1., White=0., Soft=.3, DepthFade=3, NoiseErode=.3, Opacity=.85, Shade=.5, TintHue=.6, tint=(.10, .06, .025, 1))
    mk("Glint", "Glint", Bright=1.6, White=.9, DepthFade=20)
    mk("Muzzle", "Muzzle", Cols=2, Bright=1.6, White=.7, Soft=.2, DepthFade=15, tint=ink)
    mk("Flash", "Ember", Bright=1.4, White=.5, DepthFade=8)
    mk("Hole", "Hole", Bright=1.5, White=.3, Soft=.25, DepthFade=2, NoiseErode=.2, NoiseScale=2., Opacity=1., Shade=.3, tint=(.010, .008, .006, 1))
    mk("Dust", "Puff", Cols=2, Rows=2, Bright=1., White=0., Soft=.45, NoiseScale=.8, Warp=.07, NoiseErode=.5, DepthFade=20, Shade=.5, Opacity=.88,
       TintHue=0., tint=(.12, .09, .06, 1))
    mk("Wisp", "Wisp", Cols=2, Bright=1., White=0., Soft=.4, NoiseScale=1.2, Warp=.06, PanV=.25, NoiseErode=.5, DepthFade=10, Shade=.6, Opacity=.8,
       TintHue=0., tint=(.20, .19, .17, 1))
    mk("Spark", "Spark", Bright=1.9, White=.6, DepthFade=8)


@system(NAME, 2.2, user=("Color", "Scale", "Radius"), color=(0.955, 0.604, 0.0075), radius=300.0, bounds=(1300, 1300, 900))
def _(s, c, L):
    k = dict(cycle=c, loop=L)
    LAST = TS + (N - 1) * DT
    lt = f"saturate(@AGE / {LOCK})"
    # ---- reticle: spins down from 2x and snaps onto the target, kicks once, then fades while the rounds land
    P(s, "Reticle", r="mesh", mesh=PLANE, mat=M("Reticle"), t0=0.0, life=LAST + .3, size="2.5 * @RAD / @S", pos="@O + float3(0,0,9)",
      orient=YAWQ(f"1.6 * pow(1.0 - {lt}, 3.0)"),
      grow=f"(1.0 + 0.95 * pow(1.0 - {lt}, 3.0) - 0.07 * exp(-((@AGE - {LOCK + .025}) / 0.035) * ((@AGE - {LOCK + .025}) / 0.035)))",
      color=C_(1.0, ramp(0, .06)), heat=f"(0.65 + 0.7 * exp(-((@AGE - {LOCK}) / 0.05) * ((@AGE - {LOCK}) / 0.05)))",
      erode=f"0.55 * saturate((@AGE - {TS}) / {LAST + .2 - TS:.3f})", sort=4, **k)
    # ---- warm noon vignette on the ground under everything, then the glint at the lock
    P(s, "Sepia", r="mesh", mesh=PLANE, mat=M("Sepia"), t0=LOCK - .06, life=1.35, size="3.0 * @RAD / @S", pos="@O + float3(0,0,2)", rot=True,
      color=CW(1.0, ramp(0, .08) + " * (1.0 - " + ramp(.6, 1.) + ")", SEPIA), heat="0.6", erode=ramp(.55, 1.), sort=0, **k)
    P(s, "Glint", mat=M("Glint"), t0=LOCK, life=.16, size=1150, aspect=.25, pos="@O + float3(0,0,150) * @S",
      color=CW(1.0, "1.0 - @A", SEPIA), grow="(0.5 + 0.7 * " + OUT3 + ")", heat="1.0", sort=12, **k)
    P(s, "GlintCore", mat=M("Flash"), t0=LOCK, life=.12, size=260, pos="@O + float3(0,0,150) * @S", color=CW(1.0, "1.0 - @A", SEPIA), sort=13, **k)
    # ---- revolver cylinder clicks round into place
    ct = "saturate(@AGE / 0.16)"
    P(s, "Cylinder", r="mesh", mesh=PLANE, mat=M("Cylinder"), t0=LOCK - .06, life=1.45, size="2.0 * @RAD / @S", pos="@O + float3(0,0,5)",
      orient=YAWQ(f"(-1.0472 * pow(1.0 - {ct}, 3.0) + 0.06 * sin({ct} * 3.14159))"),
      grow=f"(0.8 + 0.2 * {ct})", color=C_(1.0, ramp(0, .06)),
      heat=f"(0.55 + 0.6 * exp(-((@AGE - 0.16) / 0.05) * ((@AGE - 0.16) / 0.05)) + 0.7 * exp(-((@AGE - {LAST - LOCK + .1:.3f}) / 0.06) * ((@AGE - {LAST - LOCK + .1:.3f}) / 0.06)))",
      erode=ramp(.62, 1.), sort=2, **k)
    # ---- six shots, one chamber each
    src = f"(({XA}) * -950.0 + float3(0,0,520.0)) * @S"
    P(s, "Tracer", mat=M("Spark"), bursts=B(1, -.05), life=.06, size=36, aspect=16, align="vel", keep_pos=True, pos=CH(-.05, 30),
      vel=f"-{src} / 0.06", update=[("Particles.Position", "pos", f"@P0 + {src} * (1.0 - @A)")], color=C_(1.2), heat="1.2", sort=11, **k)
    P(s, "Muzzle", mat=M("Muzzle"), bursts=B(1), life=.09, size=380, rot=True, pos=CH(0, 45), color=CW(1.0, "1.0"), grow="(0.75 + 0.45 * @A)",
      heat="1.2 - 0.6 * @A", erode=ramp(.5, 1.), sort=14, **k)
    P(s, "ChamberFlash", mat=M("Flash"), bursts=B(1), life=.24, size=250, pos=CH(0, 12), color=CW(1.0, "pow(1.0 - @A, 2.0)"), sort=10, **k)
    P(s, "Hole", r="mesh", mesh=PLANE, mat=M("Hole"), bursts=B(1), life=(1.15, 1.25), size=230, pos=CH(0, 7), rot=True,
      grow="(0.6 + 0.4 * saturate(@AGE * 25.0))", color=CW(1.0), heat="0.15 + 1.0 * (1.0 - " + ramp(.04, .45) + ")", erode=ramp(.72, 1.), sort=3, **k)
    P(s, "Dust", mat=M("Dust"), bursts=B(3), life=(.5, .8), size=(100, 160), rot=True, pos=CH(0, 30) + f" + {RINGDIR} * 15.0 * @S",
      vel=f"({RINGDIR} * {E_rng((80, 220))} + float3(0,0,{E_rng((120, 280))})) * @S", drag=2.5, color=CW(1.0, "0.85 * " + ramp(0, .1)), heat="0.0",
      erode=ramp(.25, 1.), grow="(0.5 + 0.8 * sqrt(@A))", sort=6, **k)
    P(s, "Sparks", mat=M("Spark"), bursts=B(7), life=(.18, .38), size=(8, 14), aspect=8, align="vel", pos=CH(0, 25),
      vel=f"{RANDDIR_UP} * {E_rng((600, 1500))} * @S", gravity=1600, drag=2.0, color=CW(1.2, FADE), heat="1.15 - 0.6 * @A", sort=15, **k)
    P(s, "Wisps", mat=M("Wisp"), bursts=B(2, .04), life=(1.0, 1.4), size=(60, 90), aspect=4.0, rot=False, pos=CH(.04, 150) + f" + {RINGDIR} * 18.0 * @S",
      vel=f"float3(0,0,{E_rng((50, 110))}) * @S", drag=.5, curl=(80, .01), color=CW(1.0, ramp(0, .12) + " * 0.85"), heat="0.0", erode=ramp(.3, 1.),
      grow="(0.7 + 0.5 * @A)", sort=7, **k)
    E(s, "Light", r="light", bursts=B(1), life=.07, size=480, pos=CH(0, 120), hq=True, color=f"float4({WARM} * 10.0 * (1.0 - @A), 1.0)", **k)
    E(s, "LockLight", r="light", t0=LOCK, life=.2, size=700, pos="@O + float3(0,0,200)", hq=True, color=f"float4({SEPIA} * 6.0 * pow(1.0 - @A, 2.0), 1.0)", **k)
