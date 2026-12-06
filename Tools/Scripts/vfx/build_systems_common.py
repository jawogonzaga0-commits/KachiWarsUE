"""Kachi Wars VFX — shared helpers + first systems (imported by build_systems.py). Author all Niagara systems (Contracts §5 slice set) with Epic's NiagaraToolsets.

Run:  kw_run.ps1 py <this file> [-ScriptArgs "NS_HitImpact NS_GroundSmash"]   (no args = all systems)
Each system is deleted and rebuilt from scratch (idempotent). For every one-shot system a looping
test copy /Game/KachiWars/VFX/Test/<name>_TL is built too (same emitters, Loop Behavior = Infinite)
so the test map shows it at any time.
Requires build_assets.py to have run (materials / meshes / textures).
"""
import os
import sys
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwfx
import kwfx_emit
from kwfx import *
from kwfx_emit import E, X, PLANE, SPHERE
import unreal

ROOT = "/Game/KachiWars/VFX"
TEST = f"{ROOT}/Test"

# linear-space default colours (sRGB brand colours converted)
CYAN = (0.0, 0.78, 1.0)
RED = (0.62, 0.007, 0.01)
GOLD = (1.0, 0.58, 0.047)
EMERALD = (0.0, 1.0, 0.34)
BLUE = (0.012, 0.275, 0.75)
ORANGE = (1.0, 0.28, 0.04)
WHITEHOT = (1.0, 0.62, 0.3)

FADE = "(1.0 - @A)"
FADE2 = "(1.0 - @A) * (1.0 - @A)"
INOUT = "saturate(@A * 8.0) * (1.0 - @A)"
EASE = "(1.0 - (1.0 - @A) * (1.0 - @A) * (1.0 - @A))"   # ease-out cubic 0..1
UP = "float3(0,0,1)"
RANDDIR = "normalize(float3(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0) + 0.0001)"
RANDDIR_UP = "normalize(float3(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(1.0) + 0.15))"
RINGDIR = "float3(cos(@M * @TAU), sin(@M * @TAU), 0.0)"


def col(k, a="1.0 - @A"):
    """HDR tint of User.Color with alpha expression."""
    return f"float4(@C.rgb * {k}, {a})"


def colmix(k, w, a="1.0 - @A"):
    """User.Color blended toward white by w (0..1)."""
    return f"float4(lerp(@C.rgb, float3(1,1,1), {w}) * {k}, {a})"


# ------------------------------------------------------------------ reusable layers
def flash(s, n, cyc, loop, t0=0.0, size=180, life=0.14, k=3.0, z=0.0, mat="MI_KW_Glow", white=0.6, local=False):
    E(s, n, cycle=cyc, loop=loop, local=local, t0=t0, count=1, life=life, size=size, mat=mat,
      pos=f"@O + float3(0,0,{z})", color=colmix(k, white, FADE2), grow="(0.6 + 0.4 * @A)", sort=5)


def flare(s, n, cyc, loop, t0=0.0, size=260, life=0.2, k=3.0, z=0.0, local=False, count=1):
    E(s, n, cycle=cyc, loop=loop, local=local, t0=t0, count=count, life=life, size=size, mat="MI_KW_Flare",
      rot=True, pos=f"@O + float3(0,0,{z})", color=colmix(k, 0.5, FADE), grow="(1.0 + 0.6 * @A)", sort=6)


def sparks(s, n, cyc, loop, t0=0.0, count=24, speed=(600, 1400), life=(0.25, 0.5), size=(18, 30), k=4.0, z=0.0,
           dirx=RANDDIR, gravity=900, drag=2.5, aspect=4.0, local=False, origin="@O"):
    E(s, n, cycle=cyc, loop=loop, local=local, t0=t0, count=count, life=life, size=size, mat="MI_KW_Spark",
      pos=f"{origin} + float3(0,0,{z})", vel=f"({dirx}) * {E_rng(speed)} * @S", gravity=gravity, drag=drag,
      align="vel", aspect=aspect, color=colmix(k, 0.35, FADE), grow="(1.0 - 0.5 * @A)", sort=4)


def E_rng(v):
    return kwfx_emit.rng(v)


def ground_ring(s, n, cyc, loop, t0=0.0, r0=30, r1=300, life=0.45, k=3.0, mat="MI_KW_Shock", z=4.0, local=False,
                ease=EASE, alpha=FADE, origin="@O", spin=0.0):
    # plane mesh = 100 cm; scale = diameter/100
    E(s, n, r="mesh", mesh=PLANE, mat=mat, cycle=cyc, loop=loop, local=local, t0=t0, count=1, life=life,
      size=2 * r1, pos=f"{origin} + float3(0,0,{z})", grow=f"({r0 / r1:.4f} + (1.0 - {r0 / r1:.4f}) * {ease})",
      color=col(k, alpha), rot=True, spin=spin, sort=2)


def light(s, n, cyc, loop, t0=0.0, radius=600, life=0.25, k=40.0, z=120.0, local=False, a=FADE2, count=1, pos=None):
    E(s, n, r="light", cycle=cyc, loop=loop, local=local, t0=t0, count=count, life=life, size=radius,
      pos=pos or f"@O + float3(0,0,{z})", color=f"float4(@C.rgb * {k * 0.5} * {a}, 1.0)", hq=True)


def smoke(s, n, cyc, loop, t0=0.0, count=10, radius=80, speed=(80, 200), life=(1.0, 1.8), size=(140, 240), tint="0.08",
          a=0.8, rise=60.0, mat="MI_KW_Smoke", z=30.0, local=False, drag=1.5):
    E(s, n, mat=mat, cycle=cyc, loop=loop, local=local, t0=t0, count=count, life=life, size=size, rot=True,
      pos=f"@O + {RINGDIR} * {radius} * @R * @S + float3(0,0,{z})",
      vel=f"({RINGDIR} * {E_rng(speed)} + float3(0,0,{rise})) * @S", drag=drag,
      color=f"float4(lerp(float3({tint},{tint},{tint}), @C.rgb * {tint}, 0.25), {a} * saturate(@A * 6.0) * (1.0 - @A))",
      grow="(0.5 + 0.8 * sqrt(@A))", spin=20.0, sort=1)


def rocks(s, n, cyc, loop, t0=0.0, count=12, speed=(500, 900), up=(500, 1000), life=(0.9, 1.4), size=(18, 40), radius=60):
    for i, m in enumerate(["SM_KW_Rock1", "SM_KW_Rock2", "SM_KW_Rock3"]):
        E(s, f"{n}{i}", r="mesh", mesh=m, mat="MI_KW_Rock", cycle=cyc, loop=loop, t0=t0, count=max(1, count // 3),
          life=life, size=size, pos=f"@O + {RINGDIR} * {radius} * @R * @S + float3(0,0,20)",
          vel=f"({RINGDIR} * {E_rng(speed)} + float3(0,0,{E_rng(up)})) * @S", gravity=1800, drag=0.4,
          color="float4(0.32, 0.29, 0.26, 1.0)", grow="saturate((1.0 - @A) * 6.0)",
          update=[("Particles.MeshOrientation", "quat",
                   "float4(normalize(float3(@M - 0.5, @R - 0.5, 0.3)) * sin(0.5 * (@M * 6.28 + 9.0 * Particles.Age)), cos(0.5 * (@M * 6.28 + 9.0 * Particles.Age)))")])


def scorch(s, n, cyc, loop, t0=0.0, size=500, life=3.0):
    E(s, n, r="decal", cycle=cyc, loop=loop, t0=t0, count=1, life=life, size=size, pos="@O + float3(0,0,10)",
      color="float4(1,1,1, saturate((1.0 - @A) * 3.0))")


def crack_glow(s, n, cyc, loop, t0=0.0, size=500, life=1.6, k=2.5):
    E(s, n, r="mesh", mesh=PLANE, mat="MI_KW_CrackGlow", cycle=cyc, loop=loop, t0=t0, count=1, life=life, size=size,
      pos="@O + float3(0,0,3)", rot=True, color=col(k, "pow(1.0 - @A, 1.5)"), sort=1)


# ------------------------------------------------------------------ systems
SYSTEMS = {}


def system(name, cycle, user=("Color", "Scale"), color=CYAN, bounds=(800, 800, 800), radius=300.0, duration=1.0, looping=False):
    def deco(fn):
        SYSTEMS[name] = dict(fn=fn, cycle=cycle, user=user, color=color, bounds=bounds, radius=radius,
                             duration=duration, looping=looping)
        return fn
    return deco


@system("NS_HitImpact", 1.0, color=WHITEHOT, bounds=(400, 400, 400))
def _(s, c, L):
    flash(s, "Flash", c, L, size=150, life=0.12, k=4.0)
    flare(s, "Star", c, L, size=200, life=0.16, k=3.5)
    E(s, "Ring", mat="MI_KW_Ring", cycle=c, loop=L, count=1, life=0.22, size=260, color=colmix(3.0, 0.3, FADE),
      grow=f"(0.15 + 0.85 * {EASE})", sort=3)
    sparks(s, "Sparks", c, L, count=16, speed=(700, 1500), life=(0.18, 0.38), size=(14, 22))
    light(s, "Light", c, L, radius=350, life=0.15, k=25.0, z=40)


@system("NS_CritImpact", 1.4, color=(1.0, 0.12, 0.03), bounds=(600, 600, 500))
def _(s, c, L):
    flash(s, "Flash", c, L, size=280, life=0.16, k=5.0)
    flare(s, "Star", c, L, size=420, life=0.24, k=4.0)
    flare(s, "Star2", c, L, size=300, life=0.3, k=2.5, t0=0.04)
    E(s, "SlashX", mat="MI_KW_Slash", cycle=c, loop=L, count=2, life=0.28, size=(320, 360), rot=True,
      color=colmix(4.0, 0.4, FADE), grow=f"(0.6 + 0.6 * {EASE})", sort=5)
    E(s, "Ring", mat="MI_KW_Shock", cycle=c, loop=L, count=1, life=0.3, size=480, rot=True,
      color=colmix(3.0, 0.2, FADE), grow=f"(0.1 + 0.9 * {EASE})", sort=3)
    sparks(s, "Sparks", c, L, count=36, speed=(900, 2000), life=(0.25, 0.55), size=(16, 28), k=5.0)
    E(s, "Embers", mat="MI_KW_Glow", cycle=c, loop=L, count=14, life=(0.6, 1.1), size=(10, 18),
      vel=f"{RANDDIR_UP} * {E_rng((150, 400))} * @S", drag=2.0, curl=(300, 0.02),
      color=colmix(5.0, 0.3, FADE), sort=4)
    ground_ring(s, "Ground", c, L, r0=40, r1=260, life=0.4, k=2.0)
    light(s, "Light", c, L, radius=600, life=0.22, k=40.0, z=60)


@system("NS_BasicProjectile", 1.0, user=("Color", "Scale", "Target", "Duration"), color=CYAN, duration=0.3,
        bounds=(1500, 1500, 600))
def _(s, c, L):
    head = "lerp(@P0, @TGT, saturate(@AGE / max(@D, 0.01)))"
    E(s, "Head", mat="MI_KW_Glow", cycle=c, loop=L, count=1, life="@D", size=90, keep_pos=True, pos="@O + float3(0,0,0)",
      update=[("Particles.Position", "pos", head)], color=colmix(5.0, 0.4, "1.0"), grow="1.0", sort=6)
    E(s, "HeadStar", mat="MI_KW_Flare", cycle=c, loop=L, count=1, life="@D", size=120, keep_pos=True, rot=True, spin=720,
      update=[("Particles.Position", "pos", head)], color=colmix(3.0, 0.5, "1.0"), sort=7)
    E(s, "Trail", r="ribbon", mat="MI_KW_Trail", cycle=c, loop=L, rate=240, t0=0.0, t1="@D", life=0.22, size=38,
      pos="lerp(Engine.Owner.Position, @TGT, saturate(Emitter.LoopedAge / max(@D, 0.01)))",
      color=colmix(4.0, 0.2, FADE), grow="(1.0 - 0.6 * @A)", sort=3)
    E(s, "Motes", mat="MI_KW_Glow", cycle=c, loop=L, rate=120, t1="@D", life=(0.2, 0.45), size=(10, 22),
      pos="lerp(Engine.Owner.Position, @TGT, saturate(Emitter.LoopedAge / max(@D, 0.01)))",
      vel=f"{RANDDIR} * {E_rng((60, 200))}", drag=3.0, color=colmix(4.0, 0.3, FADE), sort=4)
    E(s, "ImpactFlash", mat="MI_KW_Glow", cycle=c, loop=L, t0="@D", count=1, life=0.14, size=200, pos="@TGT",
      color=colmix(4.0, 0.6, FADE2), sort=6)
    E(s, "ImpactRing", mat="MI_KW_Ring", cycle=c, loop=L, t0="@D", count=1, life=0.22, size=220, pos="@TGT",
      color=colmix(3.0, 0.3, FADE), grow=f"(0.15 + 0.85 * {EASE})", sort=5)
    sparks(s, "ImpactSparks", c, L, t0="@D", count=14, speed=(500, 1100), life=(0.15, 0.35), size=(12, 20),
           origin="@TGT")
    E(s, "Light", r="light", cycle=c, loop=L, count=1, life="@D + 0.1", size=320, keep_pos=True, hq=True,
      update=[("Particles.Position", "pos", head)], color="float4(@C.rgb * 20.0, 1.0)")


@system("NS_GroundSmash", 2.2, user=("Color", "Scale", "Radius"), color=(1.0, 0.42, 0.08), radius=450.0,
        bounds=(900, 900, 700))
def _(s, c, L):
    flash(s, "Flash", c, L, size=380, life=0.16, k=4.0, z=40)
    flare(s, "Star", c, L, size=500, life=0.22, k=3.0, z=40)
    E(s, "ShockGround", r="mesh", mesh=PLANE, mat="MI_KW_Shock", cycle=c, loop=L, count=1, life=0.55,
      size="2.0 * @RAD / @S * 1.15", pos="@O + float3(0,0,5)", rot=True, color=colmix(3.0, 0.2, FADE),
      grow=f"(0.05 + 0.95 * {EASE})", sort=2)
    E(s, "ShockWall", r="mesh", mesh="SM_KW_Band", mat="MI_KW_ShockMesh", cycle=c, loop=L, count=1, life=0.5,
      size="2.0 * @RAD / @S", axes="float3(1, 1, 2.5)", pos="@O", color=colmix(2.5, 0.2, FADE),
      grow=f"(0.05 + 0.95 * {EASE})", sort=2)
    crack_glow(s, "Cracks", c, L, size="1.4 * @RAD / @S", life=1.6, k=3.0)
    scorch(s, "Scorch", c, L, size="1.6 * @RAD / @S", life=2.2)
    rocks(s, "Rocks", c, L, count=12, speed=(300, 700), up=(500, 900), radius=80)
    smoke(s, "Dust", c, L, count=14, radius=120, speed=(350, 600), life=(0.8, 1.4), size=(160, 260), tint="0.22",
          a=0.55, rise=60, mat="MI_KW_Dust", drag=3.0)
    sparks(s, "Sparks", c, L, count=30, speed=(700, 1600), life=(0.3, 0.6), size=(16, 26), dirx=RANDDIR_UP, gravity=1400)
    light(s, "Light", c, L, radius=900, life=0.3, k=40.0, z=80)


