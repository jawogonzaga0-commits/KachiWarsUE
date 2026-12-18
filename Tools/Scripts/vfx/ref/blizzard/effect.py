"""NS_BlizzardBurst: frost disc + hovering ice spindle -> needle drop -> faceted crystal eruption -> shatter, mist, erosion."""
import os, sys, importlib.util
from refkit import *
_s = importlib.util.spec_from_file_location("blz_fxmat", os.path.join(os.path.dirname(os.path.abspath(__file__)), "fxmat.py"))
FX = importlib.util.module_from_spec(_s); _s.loader.exec_module(FX)

NAME, K = "NS_BlizzardBurst", "blizzard"
MOMENTS = [0.3, 0.7, 1.26, 1.4, 1.5, 1.9, 2.12, 2.4, 2.9]
SPACING = 1700
T = 1.36        # eruption
H = 0.72        # crystals stay this long


def assets():
    import_private(K)
    FX.fx_master(K)
    FX.crystal_master(K)
    m = lambda n, tex, **k: mi_private(K, n, f"{K}/M_FX", k, {"Tex": f"{K}/{tex}"})
    m("MI_Frost", "T_BlzFrost", Intensity=0.46, Opacity=0.42, HotAmt=0.58, HotWhite=0.35, Erode=1, Soft=0.35, EdgeGlow=0.25, DepthFade=2)
    m("MI_FrostHot", "T_BlzFrost", Intensity=0.2, Opacity=0.03, HotAmt=0.9, HotWhite=0.45, BodyPow=2, Erode=1, Soft=0.3, DepthFade=2)
    m("MI_Burst", "T_BlzBurst", Intensity=0.6, Opacity=0.25, HotAmt=0.7, Erode=1, Soft=0.3, RandRot=1, DepthFade=2)
    m("MI_Wisp", "T_BlzWisp", GX=2, Intensity=0.7, Opacity=0.25, HotAmt=0.8, Erode=1, Soft=0.4, NoiseAmt=0.03)
    m("MI_Needle", "T_BlzNeedle", Intensity=0.8, Opacity=0.1, HotAmt=1.6, Erode=0, DepthFade=10)
    m("MI_Mist", "T_BlzMist", GX=2, GY=2, Intensity=0.26, Opacity=0.2, HotAmt=0.35, HotWhite=0.25, Erode=0.8, Soft=0.5, RandRot=0, DepthFade=90)
    m("MI_Glint", "T_BlzGlint", Intensity=0.8, Opacity=0, HotAmt=1.8, Erode=0, DepthFade=5)
    mi_private(K, "MI_Glow", f"{K}/M_FX", dict(Intensity=0.8, Opacity=0, HotAmt=0, Erode=0, DepthFade=60), {"Tex": "T_KW_Glow"})
    mi_private(K, "MI_Shade", f"{K}/M_FX", dict(Intensity=0.03, Opacity=0.55, HotAmt=0, Erode=0, DepthFade=2), {"Tex": "T_KW_Glow"})
    mi_private(K, "MI_Crystal", f"{K}/M_Crystal", dict(Intensity=1.0, BaseGlow=0.9, FlashRate=5, FlashAmt=0.5))
    mi_private(K, "MI_Chip", f"{K}/M_Crystal", dict(Intensity=1.0, BaseGlow=0, FlashRate=3, FlashAmt=0.4))


TUMBLE = ("float4(normalize(float3(@M - 0.5, @R - 0.5, @Q - 0.4)) * sin(0.5 * (@M * 6.28 + 8.0 * @AGE)), "
          "cos(0.5 * (@M * 6.28 + 8.0 * @AGE)))")


@system(NAME, 3.6, user=("Color", "Scale", "Radius"), color=(0.36, 0.66, 1.0), radius=400.0, bounds=(1000, 1000, 1000))
def _(s, c, L):
    P = lambda n: f"{K}/{n}"
    W = lambda k, a, w=0.0: colmix(k, w, a)
    zsp = "(lerp(250.0, 390.0, 1.0 - pow(1.0 - saturate(@AGE), 3.0)) * (1.0 - pow(saturate((@AGE - 1.12) * 8.5), 2.0)) + 25.0) * @S"
    # ---------------------------------------------------------------- ground frost (0 - 3.4)
    E(s, "FrostShade", r="mesh", mesh=PLANE, mat=P("MI_Shade"), cycle=c, loop=L, life=3.3, size="1.75 * @RAD / @S", pos="@O + float3(0,0,2)",
      color=W(1.0, "0.75 * saturate(@AGE * 2.0) * saturate((3.2 - @AGE) * 0.9)"), sort=0)
    E(s, "FrostDisc", r="mesh", mesh=PLANE, mat=P("MI_Frost"), cycle=c, loop=L, life=3.4, size="1.6 * @RAD / @S", pos="@O + float3(0,0,3)",
      grow="(0.40 + 0.60 * (1.0 - pow(1.0 - saturate(@AGE * 1.5), 3.0)))",
      color=W(1.0, "min(saturate(@AGE * 1.7 + 0.15), saturate((3.4 - @AGE) * 0.75))"), sort=1)
    E(s, "FrostHot", r="mesh", mesh=PLANE, mat=P("MI_FrostHot"), cycle=c, loop=L, t0=T, life=1.5, size="1.6 * @RAD / @S",
      pos="@O + float3(0,0,4)", color=W(1.3, "pow(1.0 - @A, 1.4)", 0.2), sort=3)
    # ---------------------------------------------------------------- spindle forming overhead
    E(s, "Spindle", r="mesh", mesh=P("SM_BlzSpindle"), mat=P("MI_Chip"), cycle=c, loop=L, t0=0.12, life=1.25, size=130, pos="@O",
      update=[("Particles.Position", "pos", f"@O + float3(0, 0, {zsp})"),
              ("Particles.Scale", "vec3", "float3(1.0 - 0.45 * saturate((@AGE - 1.1) * 10.0), 1.0 - 0.45 * saturate((@AGE - 1.1) * 10.0), 1.0 + 0.9 * saturate((@AGE - 1.1) * 10.0))"
               " * @Z * 0.01 * saturate(@AGE * 2.6 + 0.1)")],
      spin=2.5, color=W(1.05, "saturate(@AGE * 3.0 + 0.3)", 0.15), sort=5)
    E(s, "SpindleGlow", mat=P("MI_Glow"), cycle=c, loop=L, t0=0.1, life=1.25, size=270, pos="@O",
      update=[("Particles.Position", "pos", f"@O + float3(0, 0, {zsp})")], color=W(0.55, "saturate(@AGE * 4.0) * (0.7 + 0.3 * sin(@AGE * 22.0))"), sort=4)
    E(s, "Wisps", mat=P("MI_Wisp"), cycle=c, loop=L, bursts=[(2, 0.12), (2, 0.28), (1, 0.45)], life=(0.4, 0.6), size=(230, 330), rot=True,
      pos="@O + float3(0, 0, 330.0 * @S)", spin=-260.0, grow="(1.25 - 0.55 * @A)", color=W(0.75, "saturate(@A * 5.0) * (1.0 - @A * @A)"), sort=3)
    E(s, "Gather", mat=P("MI_Glint"), cycle=c, loop=L, rate=34, t1=0.75, life=(0.35, 0.6), size=(16, 34), pos=f"@O + {RANDDIR} * 260.0 * @S + float3(0,0,330.0 * @S)",
      keep_pos=True, update=[("Particles.Position", "pos", "lerp(@P0, @O + float3(0, 0, 360.0 * @S), @A * @A * 0.95)")],
      color=W(0.9, "saturate(@A * 5.0) * saturate((1.0 - @A) * 4.0)", 0.2), sort=5)
    # ---------------------------------------------------------------- drop + impact
    E(s, "Needle", mat=P("MI_Needle"), cycle=c, loop=L, t0=1.24, life=0.2, size=90, aspect=8.0, pos="@O + float3(0, 0, 300.0 * @S)",
      update=[("Particles.SpriteSize", "vec2", "float2(1.3 - 1.1 * @A, 8.0) * @Z")], color=W(1.1, "saturate((1.0 - @A) * 2.0)", 0.2), sort=8)
    E(s, "Splash", r="mesh", mesh=PLANE, mat=P("MI_Burst"), cycle=c, loop=L, t0=T - 0.02, life=0.55, size="2.3 * @RAD / @S", rot=True,
      pos="@O + float3(0,0,6)", grow=f"(0.22 + 0.78 * {EASE})", color=W(1.0, "1.0 - @A * @A", 0.15), sort=4)
    E(s, "BaseFlash", mat=P("MI_Glow"), cycle=c, loop=L, t0=T - 0.02, life=0.3, size=380, pos="@O + float3(0,0,70)", color=W(1.0, FADE2, 0.2), sort=9)
    E(s, "BaseGlow", mat=P("MI_Glow"), cycle=c, loop=L, t0=T, life=H + 0.1, size=760, pos="@O + float3(0,0,120)", color=W(0.35, "saturate((1.0 - @A) * 3.0)"), sort=2)
    # ---------------------------------------------------------------- crystals: three staggered rings, opaque masked so they sort cleanly
    for n, mesh, dt, rise, hold in (("CrystalCore", "SM_BlzCore", 0.0, 0.10, H), ("CrystalMid", "SM_BlzMid", 0.03, 0.09, H - 0.06),
                                    ("CrystalOuter", "SM_BlzOuter", 0.065, 0.08, H - 0.12)):
        g = f"(1.0 - pow(1.0 - saturate(@AGE / {rise}), 3.0))"
        E(s, n, r="mesh", mesh=P(mesh), mat=P("MI_Crystal"), cycle=c, loop=L, t0=T + dt, life=hold, size="@RAD / @S", pos="@O",
          update=[("Particles.Scale", "vec3", f"float3(0.6 + 0.4 * {g}, 0.6 + 0.4 * {g}, {g} * (1.0 + 0.10 * saturate(1.0 - abs(@AGE - 0.1) * 9.0))) * @Z * 0.01")],
          color=W(1.0, f"saturate(({hold} - @AGE) * 8.0)"), sort=5)
    E(s, "SnowKick", mat=P("MI_Mist"), cycle=c, loop=L, t0=T, count=12, life=(0.5, 0.8), size=(150, 260), rot=True, spin=30,
      pos=f"@O + {RINGDIR} * @RAD * 0.45 + float3(0,0,30)", vel=f"({RINGDIR} * {E_rng((350, 650))} + float3(0,0,60)) * @S", drag=4.0,
      color=W(0.8, "0.5 * saturate(@A * 8.0) * (1.0 - @A)"), grow="(0.5 + 0.7 * sqrt(@A))", sort=3)
    E(s, "Chips", r="mesh", mesh=P("SM_BlzChip1"), mat=P("MI_Chip"), cycle=c, loop=L, t0=T, count=9, life=(0.5, 0.8), size=(16, 34),
      pos=f"@O + {RINGDIR} * @RAD * 0.35 + float3(0,0,40)", vel=f"({RINGDIR} * {E_rng((250, 620))} + float3(0,0,{E_rng((400, 900))})) * @S", gravity=1700, drag=0.6,
      color=W(1.0, "saturate((1.0 - @A) * 4.0)"), orient=TUMBLE, sort=5)
    # ---------------------------------------------------------------- shatter + aftermath
    T2 = T + H - 0.08
    E(s, "Shards", r="mesh", mesh=P("SM_BlzChip2"), mat=P("MI_Chip"), cycle=c, loop=L, t0=T2, count=18, life=(0.28, 0.5), size=(20, 50),
      pos=f"@O + {RINGDIR} * @RAD * (0.1 + 0.6 * @R) + float3(0, 0, (30.0 + 380.0 * @Q * (1.0 - 0.7 * @R)) * @S)",
      vel=f"({RINGDIR} * {E_rng((120, 480))} + float3(0,0,{E_rng((-50, 420))})) * @S", gravity=1500, drag=0.5,
      color=W(1.25, "saturate((1.0 - @A) * 2.5)"), orient=TUMBLE, sort=5)
    E(s, "ShatterSplash", r="mesh", mesh=PLANE, mat=P("MI_Burst"), cycle=c, loop=L, t0=T2 + 0.02, life=0.5, size="2.0 * @RAD / @S", rot=True,
      pos="@O + float3(0,0,5)", grow=f"(0.5 + 0.5 * {EASE})", color=W(0.6, "0.6 - 0.6 * @A"), sort=3)
    E(s, "MistRoll", mat=P("MI_Mist"), cycle=c, loop=L, t0=T2, count=11, life=(0.75, 1.1), size=(190, 290), rot=True, spin=18,
      pos=f"@O + {RINGDIR} * @RAD * (0.35 + 0.35 * @R) + float3(0,0,12)", vel=f"({RINGDIR} * {E_rng((220, 380))}) * @S", drag=2.4,
      color=W(0.6, "0.42 * saturate(@A * 7.0) * pow(1.0 - @A, 1.5)"), grow="(0.6 + 0.8 * sqrt(@A))", sort=4)
    E(s, "SnowGlints", mat=P("MI_Glint"), cycle=c, loop=L, bursts=[(16, T + 0.05), (30, T2)], life=(0.5, 1.2), size=(14, 34), rot=True,
      pos=f"@O + {RINGDIR} * @RAD * (0.2 + 0.8 * @R) + float3(0, 0, (20.0 + 330.0 * @Q) * @S)", vel=f"({RANDDIR_UP} * {E_rng((60, 240))}) * @S", drag=1.6, gravity=90,
      color=W(0.95, "saturate(@A * 8.0) * (1.0 - @A) * (0.55 + 0.45 * sin(@AGE * 30.0 + @M * 20.0))", 0.2), sort=6)
    light(s, "LightHover", c, L, t0=0.15, radius=650, life=1.1, k=7.0, z=260, a="saturate(@A * 4.0)")
    light(s, "LightBurst", c, L, t0=T, radius=950, life=0.95, k=14.0, z=200, a="(1.0 - @A)")
