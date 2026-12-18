"""Remaining slice systems (imported by build_systems.py; helpers come from build_systems_common)."""
from build_systems_common import *

SIN = "sin(@A * 3.14159)"          # smooth in/out over life (for looping overlap cross-fades)


# ================================================================ projectiles
def projectile(s, c, L, head=90, trail=38, k=5.0, impact=200, sparks_n=14, laser=False):
    hp = "lerp(@P0, @TGT, saturate(@AGE / max(@D, 0.01)))"
    lp = "lerp(Engine.Owner.Position, @TGT, saturate(Emitter.LoopedAge / max(@D, 0.01)))"
    E(s, "Head", mat="MI_KW_Glow", cycle=c, loop=L, count=1, life="@D", size=head, keep_pos=True,
      update=[("Particles.Position", "pos", hp)], color=colmix(k, 0.45, "1.0"), sort=6)
    if not laser:
        E(s, "HeadStar", mat="MI_KW_Flare", cycle=c, loop=L, count=1, life="@D", size=head * 1.4, keep_pos=True, rot=True,
          spin=720, update=[("Particles.Position", "pos", hp)], color=colmix(3.0, 0.5, "1.0"), sort=7)
    E(s, "Trail", r="ribbon", mat="MI_KW_Trail", cycle=c, loop=L, rate=240, t1="@D", life=0.22 if not laser else 0.12,
      size=trail, pos=lp, color=colmix(k * 0.8, 0.25, FADE), grow="(1.0 - 0.6 * @A)", sort=3)
    E(s, "Motes", mat="MI_KW_Glow", cycle=c, loop=L, rate=100 if not laser else 50, t1="@D", life=(0.2, 0.45),
      size=(10, 22), pos=lp, vel=f"{RANDDIR} * {E_rng((60, 200))}", drag=3.0, color=colmix(4.0, 0.3, FADE), sort=4)
    E(s, "ImpactFlash", mat="MI_KW_Glow", cycle=c, loop=L, t0="@D", count=1, life=0.14, size=impact, pos="@TGT",
      color=colmix(4.0, 0.6, FADE2), sort=6)
    E(s, "ImpactRing", mat="MI_KW_Ring", cycle=c, loop=L, t0="@D", count=1, life=0.22, size=impact * 1.1, pos="@TGT",
      color=colmix(3.0, 0.3, FADE), grow=f"(0.15 + 0.85 * {EASE})", sort=5)
    sparks(s, "ImpactSparks", c, L, t0="@D", count=sparks_n, speed=(500, 1100), life=(0.15, 0.35), size=(12, 20),
           origin="@TGT")
    E(s, "Light", r="light", cycle=c, loop=L, count=1, life="@D + 0.1", size=320 if not laser else 220, keep_pos=True,
      hq=True, update=[("Particles.Position", "pos", hp)], color="float4(@C.rgb * 20.0, 1.0)")


@system("NS_MinionShot", 0.8, user=("Color", "Scale", "Target", "Duration"), color=(1.0, 0.06, 0.03), duration=0.2,
        bounds=(1500, 1500, 600))
def _(s, c, L):
    projectile(s, c, L, head=55, trail=22, k=6.0, impact=130, sparks_n=8, laser=True)


# ================================================================ clicks
@system("NS_MoveClick", 0.8, color=CYAN, bounds=(250, 250, 200))
def _(s, c, L):
    E(s, "Chevrons", r="mesh", mesh=PLANE, mat="MI_KW_Chevrons", cycle=c, loop=L, count=1, life=0.45, size=200,
      pos="@O + float3(0,0,4)", grow=f"(1.0 - 0.55 * {EASE})", color=colmix(3.0, 0.2, FADE), sort=3)
    E(s, "Ring", r="mesh", mesh=PLANE, mat="MI_KW_Ring", cycle=c, loop=L, count=1, life=0.4, size=170,
      pos="@O + float3(0,0,3)", grow=f"(0.25 + 0.75 * {EASE})", color=colmix(2.5, 0.2, FADE), sort=2)
    E(s, "Dot", r="mesh", mesh=PLANE, mat="MI_KW_GroundGlow", cycle=c, loop=L, count=1, life=0.35, size=90,
      pos="@O + float3(0,0,2)", color=colmix(4.0, 0.4, FADE2), sort=1)


@system("NS_AttackClick", 0.8, color=(1.0, 0.04, 0.03), bounds=(250, 250, 200))
def _(s, c, L):
    q45 = "float4(0, 0, 0.3826834, 0.9238795)"
    E(s, "Chevrons", r="mesh", mesh=PLANE, mat="MI_KW_Chevrons", cycle=c, loop=L, count=1, life=0.45, size=230,
      orient=q45, pos="@O + float3(0,0,4)", grow=f"(1.0 - 0.6 * {EASE})", color=colmix(3.5, 0.15, FADE), sort=3)
    E(s, "Rune", r="mesh", mesh=PLANE, mat="MI_KW_RuneRev", cycle=c, loop=L, count=1, life=0.5, size=200,
      pos="@O + float3(0,0,3)", grow=f"(1.15 - 0.25 * {EASE})", color=colmix(2.0, 0.1, FADE), sort=2)
    E(s, "Dot", r="mesh", mesh=PLANE, mat="MI_KW_GroundGlow", cycle=c, loop=L, count=1, life=0.3, size=110,
      pos="@O + float3(0,0,2)", color=colmix(4.0, 0.3, FADE2), sort=1)


# ================================================================ flash step / fist flurry
@system("NS_FlashStep", 1.0, user=("Color", "Scale", "Target"), color=(0.35, 0.85, 1.0), bounds=(1500, 1500, 500))
def _(s, c, L):
    # departure
    flash(s, "DepartFlash", c, L, size=240, life=0.16, k=4.0, z=100)
    E(s, "Ghost", mat="MI_KW_Glow", cycle=c, loop=L, count=1, life=0.5, size=130, aspect=2.2, pos="@O + float3(0,0,130)",
      color=colmix(2.5, 0.3, FADE2), grow="(1.0 - 0.3 * @A)", sort=4)
    ground_ring(s, "DepartRing", c, L, r0=30, r1=180, life=0.35, k=2.5, mat="MI_KW_Ring")
    # streak along the path
    E(s, "Streak", mat="MI_KW_Spark", cycle=c, loop=L, t0=0.02, count=40, life=(0.18, 0.45), size=(40, 70), aspect=5.0,
      pos="lerp(Engine.Owner.Position, @TGT, @R) + float3(0, 0, 60.0 + 80.0 * @Q) + (float3(rand(2.0), rand(2.0), 0) - 1.0) * 35.0",
      vel="normalize(@TGT - Engine.Owner.Position + float3(0.01,0,0)) * 150.0", align="vel",
      color=colmix(4.0, 0.4, FADE), sort=4)
    E(s, "StreakGlow", mat="MI_KW_Glow", cycle=c, loop=L, t0=0.0, count=16, life=(0.15, 0.3), size=(90, 140),
      pos="lerp(Engine.Owner.Position, @TGT, @R) + float3(0, 0, 100)", color=colmix(1.8, 0.2, FADE), sort=3)
    # arrival
    E(s, "ArriveFlash", mat="MI_KW_Glow", cycle=c, loop=L, t0=0.06, count=1, life=0.18, size=280, pos="@TGT + float3(0,0,100)",
      color=colmix(4.0, 0.6, FADE2), sort=6)
    E(s, "ArriveStar", mat="MI_KW_Flare", cycle=c, loop=L, t0=0.06, count=1, life=0.22, size=360, rot=True,
      pos="@TGT + float3(0,0,100)", color=colmix(3.0, 0.5, FADE), sort=7)
    E(s, "ArriveRing", r="mesh", mesh=PLANE, mat="MI_KW_Shock", cycle=c, loop=L, t0=0.06, count=1, life=0.4, size=360,
      pos="@TGT + float3(0,0,4)", rot=True, grow=f"(0.1 + 0.9 * {EASE})", color=colmix(2.5, 0.2, FADE), sort=2)
    sparks(s, "ArriveSparks", c, L, t0=0.06, count=20, speed=(500, 1100), z=60, origin="@TGT")
    E(s, "Light", r="light", cycle=c, loop=L, t0=0.06, count=1, life=0.25, size=500, pos="@TGT + float3(0,0,120)",
      hq=True, color=f"float4(@C.rgb * 30.0 * {FADE2}, 1.0)")


@system("NS_FistFlurry", 1.3, user=("Color", "Scale", "Target"), color=(1.0, 0.3, 0.05), bounds=(1500, 1500, 500))
def _(s, c, L):
    T = 0.32
    along = f"lerp(Engine.Owner.Position, @TGT, saturate(Emitter.LoopedAge / {T}))"
    dirv = "normalize(float3((@TGT - Engine.Owner.Position).xy, 0.0) + float3(0.01, 0, 0))"
    E(s, "Cones", r="mesh", mesh="SM_KW_ConeShell", mat="MI_KW_ShockMesh", cycle=c, loop=L, rate=22, t1=T, life=0.3,
      size=(150, 190), pos=f"{along} + {dirv} * 40.0 + float3(0,0,110)", vel=f"{dirv} * 1.0", facing_vel=True,
      axes="float3(1.3, 1, 1)", grow=f"(0.35 + 0.95 * {EASE})", color=colmix(3.5, 0.2, FADE), sort=3)
    E(s, "Fists", mat="MI_KW_Glow", cycle=c, loop=L, rate=45, t1=T, life=(0.12, 0.22), size=(80, 120),
      pos=f"{along} + {dirv} * 60.0 + float3((rand(2.0) - 1.0) * 50.0, (rand(2.0) - 1.0) * 50.0, 90.0 + rand(50.0))",
      color=colmix(4.0, 0.5, FADE2), grow="(0.7 + 0.5 * @A)", sort=6)
    E(s, "FistStars", mat="MI_KW_Flare", cycle=c, loop=L, rate=25, t1=T, life=(0.1, 0.18), size=(140, 200), rot=True,
      pos=f"{along} + {dirv} * 70.0 + float3(0,0,110)", color=colmix(3.0, 0.5, FADE), sort=7)
    E(s, "Rings", mat="MI_KW_Ring", cycle=c, loop=L, rate=20, t1=T, life=0.22, size=(220, 260),
      pos=f"{along} + {dirv} * 90.0 + float3(0,0,110)", color=colmix(2.5, 0.25, FADE), grow=f"(0.2 + 0.8 * {EASE})", sort=5)
    E(s, "PathSparks", mat="MI_KW_Spark", cycle=c, loop=L, rate=160, t1=T, life=(0.18, 0.4), size=(16, 26), aspect=4.0,
      pos=f"{along} + float3(0,0,100)", vel=f"({dirv} * 900.0 + {RANDDIR} * 500.0) * @S", drag=3.0, gravity=600,
      align="vel", color=colmix(4.0, 0.35, FADE), sort=4)
    E(s, "DashTrail", r="ribbon", mat="MI_KW_TrailSoft", cycle=c, loop=L, rate=200, t1=T, life=0.35, size=140,
      pos=f"{along} + float3(0,0,100)", color=colmix(2.5, 0.2, FADE), sort=2)
    # final blow
    E(s, "FinalStar", mat="MI_KW_Flare", cycle=c, loop=L, t0=T, count=1, life=0.28, size=520, rot=True,
      pos="@TGT + float3(0,0,110)", color=colmix(4.0, 0.5, FADE), sort=8)
    E(s, "FinalFlash", mat="MI_KW_Glow", cycle=c, loop=L, t0=T, count=1, life=0.16, size=360,
      pos="@TGT + float3(0,0,110)", color=colmix(4.0, 0.6, FADE2), sort=7)
    E(s, "FinalRing", r="mesh", mesh=PLANE, mat="MI_KW_Shock", cycle=c, loop=L, t0=T, count=1, life=0.45, size=520,
      pos="@TGT + float3(0,0,4)", rot=True, grow=f"(0.1 + 0.9 * {EASE})", color=colmix(3.0, 0.2, FADE), sort=2)
    sparks(s, "FinalSparks", c, L, t0=T, count=30, speed=(800, 1700), z=100, origin="@TGT")
    E(s, "Light", r="light", cycle=c, loop=L, rate=30, t1=T + 0.05, life=0.12, size=450, pos=f"{along} + float3(0,0,140)",
      hq=True, color=f"float4(@C.rgb * 25.0 * {FADE}, 1.0)")


# ================================================================ cyclone vortex
@system("NS_CycloneVortex", 2.6, user=("Color", "Scale", "Radius"), color=(0.35, 0.95, 1.0), radius=400.0,
        bounds=(900, 900, 900))
def _(s, c, L):
    alpha = "saturate(@AGE * 5.0) * saturate((1.0 - @A) * 4.0)"
    E(s, "FunnelOuter", r="mesh", mesh="SM_KW_Funnel", mat="MI_KW_Wind", cycle=c, loop=L, count=1, life=2.3,
      size="1.45 * @RAD / @S", axes="float3(1, 1, 0.42)", spin=9.0, pos="@O",
      grow="(0.7 + 0.3 * saturate(@AGE * 4.0))", color=colmix(1.4, 0.05, alpha), sort=2)
    E(s, "FunnelInner", r="mesh", mesh="SM_KW_Funnel", mat="MI_KW_Wind", cycle=c, loop=L, count=1, life=2.3,
      size="0.9 * @RAD / @S", axes="float3(1, 1, 0.6)", spin=14.0, rot=True, pos="@O",
      grow="(0.6 + 0.4 * saturate(@AGE * 4.0))", color=colmix(1.8, 0.25, alpha), sort=3)
    E(s, "GroundSwirl", r="mesh", mesh=PLANE, mat="MI_KW_Swirl", cycle=c, loop=L, count=1, life=2.4,
      size="2.3 * @RAD / @S", pos="@O + float3(0,0,4)", spin=-3.0, color=colmix(1.8, 0.1, alpha), sort=1)
    E(s, "PullRings", r="mesh", mesh=PLANE, mat="MI_KW_Ring", cycle=c, loop=L, rate=3.0, t1=1.9, life=0.6,
      size="2.4 * @RAD / @S", pos="@O + float3(0,0,6)", grow=f"(1.0 - 0.85 * {EASE})",
      color=colmix(2.0, 0.2, "saturate(@A * 4.0) * (1.0 - @A)"), sort=2)
    orbit = ("@O + float3(cos(@M * @TAU + (6.0 + 4.0 * @R) * @AGE), sin(@M * @TAU + (6.0 + 4.0 * @R) * @AGE), 0.0)"
             " * @RAD * (1.05 - 0.7 * @A) + float3(0, 0, 30.0 + 320.0 * @A * (0.6 + 0.6 * @Q) * @S)")
    E(s, "Debris", mat="MI_KW_Glow", cycle=c, loop=L, rate=45, t1=1.8, life=(0.7, 1.1), size=(14, 30),
      pos="@O", update=[("Particles.Position", "pos", orbit)], color=colmix(3.0, 0.4, SIN), sort=4)
    E(s, "Dust", mat="MI_KW_Dust", cycle=c, loop=L, rate=14, t1=1.8, life=(0.8, 1.2), size=(140, 220), rot=True, spin=40,
      pos="@O", update=[("Particles.Position", "pos", orbit)],
      color="float4(lerp(float3(0.25,0.25,0.25), @C.rgb * 0.3, 0.4), 0.45 * sin(@A * 3.14159))", sort=0)
    E(s, "Light", r="light", cycle=c, loop=L, count=1, life=2.3, size="1.8 * @RAD / @S", pos="@O + float3(0,0,150)",
      hq=True, color=f"float4(@C.rgb * 12.0 * {alpha}, 1.0)")


# ================================================================ meteor crash
# Ember counts here are modest (140 / 360, one-off events), so they run on the CPU: GPU emitters cannot be compiled
# in the -NullRHI commandlet, which left these systems compiling for 2-20 s when the uncooked game first loads them
# (seen as NS_CoreExplosion_TL rendering nothing). Flip to True for a cooked build if counts grow.
EMBERS_GPU = False


@system("NS_MeteorCrash", 3.2, user=("Color", "Scale", "Radius"), color=(1.0, 0.3, 0.04), radius=600.0,
        bounds=(1300, 1300, 2000))
def _(s, c, L):
    T = 0.36
    sky = "(Engine.Owner.Position + float3(-450.0, -250.0, 1500.0) * User.Scale)"
    fall = f"lerp({sky}, Engine.Owner.Position + float3(0,0,40), saturate(@AGE / {T}))"
    fall_e = f"lerp({sky}, Engine.Owner.Position + float3(0,0,40), saturate(Emitter.LoopedAge / {T}))"
    E(s, "Meteor", mat="MI_KW_Glow", cycle=c, loop=L, count=1, life=T, size=280, pos=sky,
      update=[("Particles.Position", "pos", fall)], color=colmix(5.0, 0.5, "1.0"), sort=8)
    E(s, "MeteorStar", mat="MI_KW_Flare", cycle=c, loop=L, count=1, life=T, size=420, rot=True, spin=400, pos=sky,
      update=[("Particles.Position", "pos", fall)], color=colmix(3.0, 0.4, "1.0"), sort=9)
    E(s, "FireTrail", mat="MI_KW_FireAdd", cycle=c, loop=L, rate=110, t1=T, life=(0.3, 0.5), size=(140, 230), rot=True,
      pos=fall_e, vel=f"{RANDDIR} * 120.0", drag=2.0, color=col(1.6, "1.0"), grow="(0.6 + 0.8 * @A)", sort=6)
    E(s, "TrailRibbon", r="ribbon", mat="MI_KW_Trail", cycle=c, loop=L, rate=160, t1=T, life=0.3, size=150, pos=fall_e,
      color=colmix(3.0, 0.2, FADE), sort=5)
    # impact
    flash(s, "Flash", c, L, t0=T, size=900, life=0.2, k=4.0, z=80)
    flare(s, "Star", c, L, t0=T, size=1100, life=0.3, k=3.0, z=80)
    E(s, "Fireball", mat="MI_KW_FireAdd", cycle=c, loop=L, t0=T, count=10, life=(0.6, 1.0), size=(320, 520), rot=True,
      pos=f"@O + {RANDDIR_UP} * 80.0 * @S + float3(0,0,60)", vel=f"{RANDDIR_UP} * {E_rng((250, 550))} * @S", drag=3.5,
      color=col(1.5, "1.0"), grow="(0.5 + 0.7 * sqrt(@A))", sort=6)
    E(s, "SmokeColumn", mat="MI_KW_FireSmoke", cycle=c, loop=L, t0=T + 0.05, count=12, life=(1.4, 2.2), size=(300, 480),
      rot=True, spin=15, pos=f"@O + {RINGDIR} * 150.0 * @R * @S + float3(0,0,80)",
      vel=f"(float3(0,0,{E_rng((250, 520))}) + {RINGDIR} * {E_rng((80, 260))}) * @S", drag=1.6,
      color="float4(0.09, 0.08, 0.075, 0.85 * saturate(@A * 5.0) * (1.0 - @A))", grow="(0.5 + 0.8 * sqrt(@A))", sort=1)
    E(s, "ShockDome", r="mesh", mesh="SM_KW_Dome", mat="MI_KW_ShockMesh", cycle=c, loop=L, t0=T, count=1, life=0.55,
      size="2.4 * @RAD / @S", axes="float3(1,1,0.7)", pos="@O", grow=f"(0.08 + 0.92 * {EASE})",
      color=colmix(1.4, 0.2, FADE2), sort=3)
    E(s, "ShockGround", r="mesh", mesh=PLANE, mat="MI_KW_Shock", cycle=c, loop=L, t0=T, count=1, life=0.7,
      size="3.0 * @RAD / @S", pos="@O + float3(0,0,5)", rot=True, grow=f"(0.05 + 0.95 * {EASE})",
      color=colmix(3.0, 0.2, FADE), sort=2)
    crack_glow(s, "Cracks", c, L, t0=T, size="1.8 * @RAD / @S", life=2.2, k=3.5)
    scorch(s, "Scorch", c, L, t0=T, size="2.2 * @RAD / @S", life=2.8)
    rocks(s, "Rocks", c, L, t0=T, count=18, speed=(400, 900), up=(600, 1200), radius=120, size=(22, 50))
    sparks(s, "Sparks", c, L, t0=T, count=50, speed=(900, 2200), life=(0.35, 0.8), size=(18, 30), dirx=RANDDIR_UP,
           gravity=1400, k=5.0, z=60)
    E(s, "Embers", mat="MI_KW_Glow", gpu=EMBERS_GPU, bounds=(1300, 1300, 2000), cycle=c, loop=L, t0=T, count=140,
      life=(1.0, 2.4), size=(8, 18), pos=f"@O + {RINGDIR} * @RAD * 0.6 * @R + float3(0,0,40)",
      vel=f"({RANDDIR_UP} * {E_rng((200, 700))} + float3(0,0,200)) * @S", drag=1.2, curl=(500, 0.004),
      color=colmix(6.0, 0.2, "(1.0 - @A) * saturate(@A * 10.0)"), sort=4)
    E(s, "Light", r="light", cycle=c, loop=L, t0=T, count=1, life=0.7, size="2.2 * @RAD / @S", pos="@O + float3(0,0,200)",
      hq=True, color=f"float4(@C.rgb * 25.0 * {FADE2}, 1.0)")
    E(s, "FallLight", r="light", cycle=c, loop=L, count=1, life=T, size=500, pos=sky, hq=True,
      update=[("Particles.Position", "pos", fall)], color="float4(@C.rgb * 25.0, 1.0)")


# ================================================================ power enhancement
@system("NS_PowerEnhancement", 1.8, color=GOLD, bounds=(600, 600, 900))
def _(s, c, L):
    E(s, "Rune", r="mesh", mesh=PLANE, mat="MI_KW_Rune", cycle=c, loop=L, count=1, life=1.3, size=460,
      pos="@O + float3(0,0,4)", grow=f"(0.4 + 0.6 * saturate(@AGE * 6.0))", color=colmix(2.5, 0.1, INOUT), sort=2)
    ground_ring(s, "Shock", c, L, r0=40, r1=380, life=0.5, k=3.0)
    E(s, "Pillar", r="mesh", mesh="SM_KW_Tube", mat="MI_KW_Beam", cycle=c, loop=L, count=1, life=0.75, size=170,
      axes="float3(1, 1, 3.5)", pos="@O", grow="1.0",
      update=[("Particles.Scale", "vec3", "float3(1.0 - 0.6 * @A, 1.0 - 0.6 * @A, 0.4 + 0.8 * sqrt(@A)) * float3(1, 1, 3.5) * Particles.KWSize * 0.01")],
      color=colmix(2.5, 0.3, FADE), sort=3)
    flare(s, "Star", c, L, size=520, life=0.3, k=3.0, z=130)
    flash(s, "Flash", c, L, size=300, life=0.15, k=3.0, z=120)
    E(s, "Flames", mat="MI_KW_FireAdd", cycle=c, loop=L, count=18, life=(0.45, 0.8), size=(90, 140), rot=True,
      pos=f"@O + {RINGDIR} * 70.0 * @S + float3(0,0,30)", vel=f"(float3(0,0,{E_rng((300, 600))}) + {RINGDIR} * 60.0) * @S",
      drag=1.5, color=col(1.6, "1.0"), sort=5)
    E(s, "Motes", mat="MI_KW_Spark", cycle=c, loop=L, count=36, life=(0.5, 1.0), size=(18, 28), aspect=4.0,
      pos=f"@O + {RINGDIR} * 90.0 * @R * @S + float3(0,0,20)", vel=f"float3(0,0,{E_rng((400, 1000))}) * @S",
      drag=1.5, align="vel", color=colmix(4.0, 0.3, FADE), sort=4)
    light(s, "Light", c, L, radius=700, life=0.6, k=35.0, z=150)


# ================================================================ supercyan aura (loop, local)
@system("NS_SupercyanAura_Loop", 1.0, color=CYAN, bounds=(400, 400, 500), looping=True)
def _(s, c, L):
    E(s, "Flames", mat="MI_KW_FireAdd", local=True, cycle=c, loop=True, rate=80, life=(0.5, 0.8), size=(90, 150),
      rot=True, pos=f"{RINGDIR} * (40.0 + 30.0 * @R) * @S + float3(0, 0, (10.0 + 130.0 * @Q) * @S)",
      vel=f"float3(0, 0, {E_rng((200, 380))}) * @S", drag=1.0, color=col(2.4, "1.0"), grow="(1.0 - 0.4 * @A)", sort=5)
    E(s, "Streaks", mat="MI_KW_Spark", local=True, cycle=c, loop=True, rate=30, life=(0.35, 0.6), size=(16, 26), aspect=5.0,
      pos=f"{RINGDIR} * (55.0 + 45.0 * @R) * @S + float3(0,0,20)", vel=f"float3(0,0,{E_rng((450, 800))}) * @S",
      align="vel", color=colmix(4.0, 0.4, FADE), sort=6)
    E(s, "WindShell", r="mesh", mesh="SM_KW_Tube", mat="MI_KW_Wind", local=True, cycle=c, loop=True, count=1, life=2.0,
      size=150, axes="float3(1, 1, 2.0)", pos="float3(0,0,0)", spin=5.0, rot=True, color=colmix(0.8, 0.15, SIN), sort=3)
    E(s, "Arcs", mat="MI_KW_Flare", local=True, cycle=c, loop=True, rate=12, life=(0.12, 0.22), size=(50, 90), rot=True,
      pos=f"{RINGDIR} * 75.0 * @S + float3(0, 0, (30.0 + 200.0 * @R) * @S)", color=colmix(4.0, 0.6, FADE), sort=6)
    E(s, "GroundGlow", r="mesh", mesh=PLANE, mat="MI_KW_GroundGlow", local=True, cycle=c, loop=True, count=1, life=2.0,
      size=460, pos="float3(0,0,3)", color=colmix(2.2, 0.1, SIN), sort=1)
    E(s, "Pulse", r="mesh", mesh=PLANE, mat="MI_KW_Ring", local=True, cycle=c, loop=True, count=1, life=0.7, size=420,
      pos="float3(0,0,4)", grow=f"(0.25 + 0.75 * {EASE})", color=colmix(2.0, 0.2, FADE), sort=2)
    E(s, "Motes", mat="MI_KW_Glow", local=True, cycle=c, loop=True, rate=25, life=(0.8, 1.2), size=(10, 20),
      pos=f"{RINGDIR} * 80.0 * @R * @S + float3(0,0,20)", vel=f"float3(0,0,{E_rng((120, 280))}) * @S", curl=(200, 0.02),
      color=colmix(4.0, 0.4, SIN), sort=4)
    E(s, "Light", r="light", local=True, cycle=c, loop=True, count=1, life=2.0, size=420, pos="float3(0,0,120)",
      hq=True, color=f"float4(@C.rgb * 10.0 * {SIN}, 1.0)")


# ================================================================ parry
@system("NS_Parry", 1.1, color=(1.0, 0.75, 0.3), bounds=(600, 600, 500))
def _(s, c, L):
    E(s, "Dome", r="mesh", mesh="SM_KW_Dome", mat="MI_KW_HexShield", cycle=c, loop=L, count=1, life=0.4, size=320,
      pos="@O", grow=f"(0.85 + 0.25 * {EASE})", color=colmix(3.0, 0.3, FADE2), sort=3)
    flash(s, "Flash", c, L, size=320, life=0.14, k=4.0, z=120)
    flare(s, "Star", c, L, size=600, life=0.25, k=3.5, z=120)
    E(s, "Shards", r="mesh", mesh="SM_KW_Shard", mat="MI_KW_Fresnel", cycle=c, loop=L, count=8, life=(0.45, 0.7),
      size=(40, 70), pos="@O + float3(0,0,120)", vel=f"({RANDDIR_UP} * {E_rng((500, 900))}) * @S", gravity=1200, drag=1.0,
      rot=True, spin=14.0, color=colmix(3.0, 0.4, "saturate((1.0 - @A) * 3.0)"), sort=4)
    ground_ring(s, "Ring", c, L, r0=60, r1=330, life=0.4, k=2.5, mat="MI_KW_Ring")
    sparks(s, "Sparks", c, L, count=40, speed=(700, 1500), z=120, k=5.0)
    light(s, "Light", c, L, radius=550, life=0.2, k=40.0)


# ================================================================ recall (loop, local)
@system("NS_Recall_Loop", 1.0, color=(0.15, 0.45, 1.0), bounds=(500, 500, 600), looping=True)
def _(s, c, L):
    E(s, "Rune", r="mesh", mesh=PLANE, mat="MI_KW_Rune", local=True, cycle=c, loop=True, count=1, life=2.0, size=400,
      pos="float3(0,0,4)", color=colmix(2.0, 0.15, SIN), sort=2)
    E(s, "RuneInner", r="mesh", mesh=PLANE, mat="MI_KW_RuneRev", local=True, cycle=c, loop=True, count=1, life=2.0,
      size=250, pos="float3(0,0,5)", color=colmix(1.8, 0.2, SIN), sort=3)
    E(s, "Converge", r="mesh", mesh=PLANE, mat="MI_KW_Ring", local=True, cycle=c, loop=True, count=1, life=0.9, size=460,
      pos="float3(0,0,6)", grow=f"(1.0 - 0.85 * {EASE})", color=colmix(2.5, 0.25, "saturate(@A * 5.0) * (1.0 - @A)"), sort=2)
    E(s, "Rise", mat="MI_KW_Spark", local=True, cycle=c, loop=True, rate=40, life=(0.7, 1.1), size=(16, 26), aspect=4.0,
      pos=f"{RINGDIR} * (60.0 + 120.0 * @R) * @S + float3(0,0,10)", vel=f"float3(0,0,{E_rng((200, 420))}) * @S",
      align="vel", color=colmix(3.5, 0.35, SIN), sort=4)
    E(s, "Beam", r="mesh", mesh="SM_KW_Tube", mat="MI_KW_Beam", local=True, cycle=c, loop=True, count=1, life=2.0,
      size=150, axes="float3(1,1,4.0)", pos="float3(0,0,0)", color=colmix(0.35, 0.05, SIN), sort=1)
    E(s, "Light", r="light", local=True, cycle=c, loop=True, count=1, life=2.0, size=450, pos="float3(0,0,120)",
      hq=True, color=f"float4(@C.rgb * 10.0 * {SIN}, 1.0)")


# ================================================================ shield (lasts User.Duration)
@system("NS_Shield", 6.6, user=("Color", "Scale", "Duration"), color=(0.2, 0.6, 1.0), duration=6.5, bounds=(500, 500, 500))
def _(s, c, L):
    hold = "saturate(@AGE * 6.0) * saturate((@D - @AGE) * 3.0)"
    # full-body barrier: clear sphere round the whole unit, glowing only at its outline (aura/ref material + mesh)
    E(s, "Bubble", r="mesh", mesh="aura/SM_AU_Bubble", mat="aura/MI_AU_Bubble", cycle=c, loop=L, count=1, life="@D", size=260,
      pos="@O + float3(0, 0, 100.0 * @S)", grow="(0.85 + 0.15 * saturate(@AGE * 5.0) + 0.012 * sin(@AGE * 3.0))",
      color=colmix(1.3, 0.1, hold), sort=4)
    E(s, "GroundRing", r="mesh", mesh=PLANE, mat="MI_KW_Ring", cycle=c, loop=L, count=1, life="@D", size=310,
      pos="@O + float3(0,0,4)", color=colmix(2.0, 0.2, hold), sort=2)
    ground_ring(s, "Activate", c, L, r0=50, r1=260, life=0.35, k=3.0, mat="MI_KW_Shock")
    flash(s, "Flash", c, L, size=300, life=0.15, k=3.0, z=100)
    E(s, "Sparkles", mat="MI_KW_Flare", cycle=c, loop=L, rate=10, t1="@D", life=(0.3, 0.5), size=(30, 55), rot=True,
      pos=f"@O + float3(0, 0, 100.0 * @S) + normalize(float3(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0)) * 128.0 * @S",
      color=colmix(3.0, 0.5, SIN), sort=5)


# ================================================================ stun (loop, local)
@system("NS_Stun_Loop", 1.2, user=("Color", "Scale", "Radius"), color=(1.0, 0.8, 0.2), radius=55.0,
        bounds=(300, 300, 400), looping=True)
def _(s, c, L):
    orb = "float3(cos(@M * @TAU + 4.5 * @AGE), sin(@M * @TAU + 4.5 * @AGE), 0.0) * @RAD * @S + float3(0, 0, 245.0 * @S + 10.0 * sin(@AGE * 6.0 + @M * 6.0))"
    E(s, "Stars", mat="MI_KW_Flare", local=True, cycle=c, loop=True, count=4, life=2.4, size=85, rot=True, spin=180,
      pos="float3(0,0,240)", update=[("Particles.Position", "pos", orb)], color=colmix(3.0, 0.4, SIN), sort=5)
    E(s, "Cores", mat="MI_KW_Glow", local=True, cycle=c, loop=True, count=4, life=2.4, size=48,
      pos="float3(0,0,240)", update=[("Particles.Position", "pos", orb)], color=colmix(4.0, 0.5, SIN), sort=6)
    E(s, "Halo", r="mesh", mesh=PLANE, mat="MI_KW_Ring", local=True, cycle=c, loop=True, count=1, life=2.4, size="2.6 * @RAD / @S",
      pos="float3(0,0,245.0 * User.Scale)", spin=2.0, color=colmix(1.5, 0.2, SIN), sort=3)


# ================================================================ heal fountain (loop, local)
@system("NS_Heal_Loop", 2.0, user=("Color", "Scale", "Radius"), color=EMERALD, radius=600.0, bounds=(800, 800, 600),
        looping=True)
def _(s, c, L):
    E(s, "Glow", r="mesh", mesh=PLANE, mat="MI_KW_GroundGlow", local=True, cycle=c, loop=True, count=1, life=4.0,
      size="2.0 * @RAD / @S", pos="float3(0,0,3)", color=colmix(0.9, 0.1, SIN), sort=1)
    E(s, "Rune", r="mesh", mesh=PLANE, mat="MI_KW_Rune", local=True, cycle=c, loop=True, count=1, life=4.0,
      size="1.9 * @RAD / @S", pos="float3(0,0,5)", color=colmix(1.3, 0.1, SIN), sort=2)
    E(s, "Pulse", r="mesh", mesh=PLANE, mat="MI_KW_Ring", local=True, cycle=c, loop=True, count=1, life=1.6,
      size="2.0 * @RAD / @S", pos="float3(0,0,6)", grow=f"(0.2 + 0.8 * {EASE})", color=colmix(1.5, 0.2, FADE), sort=2)
    E(s, "Plus", mat="MI_KW_Plus", local=True, cycle=c, loop=True, rate=7, life=(1.6, 2.4), size=(40, 70),
      pos=f"{RINGDIR} * @RAD * 0.8 * sqrt(@R) + float3(0,0,40)", vel=f"float3(0,0,{E_rng((70, 150))}) * @S",
      color=colmix(2.0, 0.3, SIN), sort=5)
    E(s, "Motes", mat="MI_KW_Glow", local=True, cycle=c, loop=True, rate=24, life=(1.2, 2.0), size=(10, 22),
      pos=f"{RINGDIR} * @RAD * 0.9 * sqrt(@R) + float3(0,0,20)", vel=f"float3(0,0,{E_rng((80, 200))}) * @S", curl=(120, 0.01),
      color=colmix(3.0, 0.3, SIN), sort=4)
    E(s, "Columns", mat="MI_KW_Glow", local=True, cycle=c, loop=True, rate=3, life=(1.2, 1.8), size=(60, 90), aspect=7.0,
      pos=f"{RINGDIR} * @RAD * 0.7 * sqrt(@R) + float3(0,0,200)", color=colmix(1.2, 0.3, SIN), sort=3)
    E(s, "Light", r="light", local=True, cycle=c, loop=True, count=1, life=4.0, size="1.6 * @RAD / @S",
      pos="float3(0,0,200)", hq=True, color=f"float4(@C.rgb * 6.0 * {SIN}, 1.0)")


# ================================================================ level up / death / respawn
@system("NS_LevelUp", 2.4, color=GOLD, bounds=(700, 700, 1000))
def _(s, c, L):
    E(s, "Rune", r="mesh", mesh=PLANE, mat="MI_KW_Rune", cycle=c, loop=L, count=1, life=1.7, size=520,
      pos="@O + float3(0,0,4)", grow=f"(0.2 + 0.8 * {EASE})", color=colmix(2.5, 0.15, INOUT), sort=2)
    E(s, "RuneInner", r="mesh", mesh=PLANE, mat="MI_KW_RuneRev", cycle=c, loop=L, count=1, life=1.5, size=330,
      pos="@O + float3(0,0,5)", color=colmix(2.0, 0.2, INOUT), sort=3)
    E(s, "Pillar", r="mesh", mesh="SM_KW_Tube", mat="MI_KW_Beam", cycle=c, loop=L, count=1, life=1.0, size=190,
      axes="float3(1,1,5)", pos="@O", grow="1.0",
      update=[("Particles.Scale", "vec3", "float3(1.0 - 0.7 * @A, 1.0 - 0.7 * @A, 0.3 + 0.9 * sqrt(@A)) * float3(1,1,5) * Particles.KWSize * 0.01")],
      color=colmix(2.5, 0.35, FADE), sort=3)
    flare(s, "Star", c, L, size=650, life=0.35, k=3.0, z=160)
    ground_ring(s, "Shock", c, L, r0=60, r1=460, life=0.55, k=2.5, mat="MI_KW_Shock")
    spiral = "float3(cos(@M * @TAU + 5.0 * @AGE), sin(@M * @TAU + 5.0 * @AGE), 0.0) * (90.0 + 40.0 * @A) * @S"
    E(s, "Spiral", mat="MI_KW_Glow", cycle=c, loop=L, count=40, life=(0.9, 1.4), size=(14, 28), pos="@O", keep_pos=True,
      update=[("Particles.Position", "pos", f"@P0 + {spiral} + float3(0,0,(40.0 + 520.0 * @A * (0.7 + 0.5 * @R)) * @S)")],
      color=colmix(4.0, 0.35, FADE), sort=5)
    E(s, "Motes", mat="MI_KW_Spark", cycle=c, loop=L, count=30, life=(0.6, 1.1), size=(18, 28), aspect=4.0,
      pos=f"@O + {RINGDIR} * 140.0 * @R * @S + float3(0,0,20)", vel=f"float3(0,0,{E_rng((500, 1100))}) * @S",
      drag=1.5, align="vel", color=colmix(4.0, 0.3, FADE), sort=4)
    light(s, "Light", c, L, radius=800, life=0.9, k=30.0, z=200)


@system("NS_Death", 2.4, color=(0.8, 0.02, 0.02), bounds=(600, 600, 700))
def _(s, c, L):
    flash(s, "Flash", c, L, size=260, life=0.18, k=3.0, z=100, white=0.3)
    E(s, "DarkDisc", r="mesh", mesh=PLANE, mat="MI_KW_DarkDisc", cycle=c, loop=L, count=1, life=2.0, size=380,
      pos="@O + float3(0,0,3)", grow=f"(0.4 + 0.6 * {EASE})", color="float4(0,0,0, 0.75 * saturate(@AGE * 6.0) * (1.0 - @A))", sort=0)
    smoke(s, "Smoke", c, L, count=12, radius=70, speed=(60, 180), life=(1.2, 2.0), size=(160, 260), tint="0.03",
          a=0.85, rise=140, z=80)
    sparks(s, "Sparks", c, L, count=30, speed=(500, 1200), z=100, k=4.0, dirx=RANDDIR_UP)
    E(s, "Wisps", mat="MI_KW_Glow", cycle=c, loop=L, t0=0.1, count=14, life=(1.2, 1.9), size=(30, 55),
      pos=f"@O + {RINGDIR} * 60.0 * @R * @S + float3(0,0,90)", vel=f"float3(0,0,{E_rng((140, 320))}) * @S",
      curl=(400, 0.01), drag=0.6, color=colmix(4.0, 0.2, SIN), sort=5)
    ground_ring(s, "Ring", c, L, r0=40, r1=260, life=0.45, k=2.0, mat="MI_KW_Ring")
    light(s, "Light", c, L, radius=500, life=0.5, k=25.0, z=100)


@system("NS_Respawn", 2.4, color=CYAN, bounds=(700, 700, 1600))
def _(s, c, L):
    E(s, "SkyBeam", r="mesh", mesh="SM_KW_Tube", mat="MI_KW_Beam", cycle=c, loop=L, count=1, life=0.9, size=170,
      axes="float3(1,1,12)", pos="@O", grow="1.0",
      update=[("Particles.Scale", "vec3", "float3(1.2 - 1.0 * @A, 1.2 - 1.0 * @A, 1.0) * float3(1,1,12) * Particles.KWSize * 0.01")],
      color=colmix(3.0, 0.4, FADE), sort=3)
    flash(s, "Flash", c, L, size=420, life=0.22, k=4.0, z=60)
    flare(s, "Star", c, L, size=650, life=0.35, k=3.0, z=120)
    E(s, "Rune", r="mesh", mesh=PLANE, mat="MI_KW_Rune", cycle=c, loop=L, count=1, life=1.8, size=460,
      pos="@O + float3(0,0,4)", grow=f"(0.6 + 0.4 * {EASE})", color=colmix(2.2, 0.15, INOUT), sort=2)
    ground_ring(s, "Shock", c, L, r0=60, r1=420, life=0.5, k=3.0)
    E(s, "Motes", mat="MI_KW_Glow", cycle=c, loop=L, count=40, life=(0.8, 1.5), size=(12, 24),
      pos=f"@O + {RINGDIR} * 130.0 * @R * @S + float3(0,0,20)", vel=f"float3(0,0,{E_rng((200, 600))}) * @S", curl=(150, 0.01),
      color=colmix(4.0, 0.35, FADE), sort=4)
    light(s, "Light", c, L, radius=800, life=0.8, k=40.0, z=200)


# ================================================================ runes (loop, local)
@system("NS_RuneHaste_Loop", 1.0, color=(0.1, 0.5, 1.0), bounds=(400, 400, 400), looping=True)
def _(s, c, L):
    for i, ph in enumerate((0.0, 3.14159)):
        pos = (f"float3(cos(9.0 * Emitter.LoopedAge + {ph}), sin(9.0 * Emitter.LoopedAge + {ph}), 0.0) * 85.0 * @S"
               f" + float3(0, 0, (60.0 + 40.0 * sin(4.5 * Emitter.LoopedAge + {ph})) * @S)")
        E(s, f"Orbit{i}", r="ribbon", mat="MI_KW_Trail", local=True, cycle=c, loop=True, rate=90, life=0.3, size=22,
          pos=pos, color=colmix(3.5, 0.3, FADE), grow="(1.0 - 0.7 * @A)", sort=4)
    E(s, "Ring", r="mesh", mesh=PLANE, mat="MI_KW_Chevrons", local=True, cycle=c, loop=True, count=1, life=2.0, size=230,
      pos="float3(0,0,4)", spin=3.0, color=colmix(1.8, 0.2, SIN), sort=2)
    E(s, "Streaks", mat="MI_KW_Spark", local=True, cycle=c, loop=True, rate=20, life=(0.25, 0.4), size=(14, 22), aspect=5.0,
      pos=f"{RINGDIR} * 90.0 * @S + float3(0,0,{E_rng((20, 160))})", vel=f"float3(-sin(@M * @TAU), cos(@M * @TAU), 0) * 600.0 * @S",
      align="vel", color=colmix(3.5, 0.3, FADE), sort=5)
    E(s, "Light", r="light", local=True, cycle=c, loop=True, count=1, life=2.0, size=300, pos="float3(0,0,100)",
      hq=True, color=f"float4(@C.rgb * 8.0 * {SIN}, 1.0)")


@system("NS_RuneDoubleDamage_Loop", 1.0, color=(1.0, 0.15, 0.03), bounds=(400, 400, 500), looping=True)
def _(s, c, L):
    E(s, "Flames", mat="MI_KW_FireAdd", local=True, cycle=c, loop=True, rate=26, life=(0.4, 0.7), size=(60, 100), rot=True,
      pos=f"{RINGDIR} * 50.0 * @S + float3(0, 0, (20.0 + 100.0 * @Q) * @S)", vel=f"float3(0,0,{E_rng((150, 300))}) * @S",
      color=col(1.6, "1.0"), sort=5)
    E(s, "Rune", r="mesh", mesh=PLANE, mat="MI_KW_RuneRev", local=True, cycle=c, loop=True, count=1, life=2.0, size=280,
      pos="float3(0,0,4)", color=colmix(2.0, 0.1, SIN), sort=2)
    E(s, "Pulse", mat="MI_KW_Flare", local=True, cycle=c, loop=True, count=2, life=1.0, size=(160, 220), rot=True,
      pos="float3(0, 0, 130)", color=colmix(2.5, 0.3, SIN), sort=6)
    E(s, "Embers", mat="MI_KW_Glow", local=True, cycle=c, loop=True, rate=30, life=(0.6, 1.0), size=(8, 16),
      pos=f"{RINGDIR} * 70.0 * @R * @S + float3(0,0,30)", vel=f"float3(0,0,{E_rng((200, 400))}) * @S", curl=(250, 0.02),
      color=colmix(5.0, 0.3, SIN), sort=4)
    E(s, "Light", r="light", local=True, cycle=c, loop=True, count=1, life=2.0, size=320, pos="float3(0,0,100)",
      hq=True, color=f"float4(@C.rgb * 9.0 * {SIN}, 1.0)")


# ================================================================ boss telegraph
@system("NS_BossTelegraph_Circle", 2.0, user=("Color", "Scale", "Radius", "Duration"), color=(1.0, 0.03, 0.02),
        radius=500.0, duration=1.5, bounds=(900, 900, 300))
def _(s, c, L):
    d2 = "2.0 * @RAD / @S"
    E(s, "Dark", r="mesh", mesh=PLANE, mat="MI_KW_DarkDisc", cycle=c, loop=L, count=1, life="@D + 0.15", size=d2,
      pos="@O + float3(0,0,2)", color="float4(0,0,0, 0.55 * saturate(@AGE * 8.0) * saturate((1.0 - @A) * 8.0))", sort=0)
    E(s, "Edge", r="mesh", mesh=PLANE, mat="MI_KW_Ring", cycle=c, loop=L, count=1, life="@D", size=f"{d2} * 1.04",
      pos="@O + float3(0,0,4)", color=colmix(3.0, 0.1, "saturate(@AGE * 8.0) * (0.75 + 0.25 * sin(@AGE * 18.0))"), sort=3)
    E(s, "Fill", r="mesh", mesh=PLANE, mat="MI_KW_GroundGlow", cycle=c, loop=L, count=1, life="@D", size=f"{d2} * 1.25",
      pos="@O + float3(0,0,3)", grow="max(@A, 0.02)", color=colmix(1.6, 0.0, "0.55 + 0.25 * @A"), sort=2)
    E(s, "Glyphs", r="mesh", mesh=PLANE, mat="MI_KW_Rune", cycle=c, loop=L, count=1, life="@D", size=d2,
      pos="@O + float3(0,0,5)", color=colmix(1.2, 0.0, "saturate(@AGE * 4.0) * 0.6"), sort=2)
    E(s, "Detonate", r="mesh", mesh=PLANE, mat="MI_KW_Shock", cycle=c, loop=L, t0="@D", count=1, life=0.35,
      size=f"{d2} * 1.15", pos="@O + float3(0,0,6)", rot=True, grow=f"(0.7 + 0.3 * {EASE})", color=colmix(4.0, 0.3, FADE), sort=4)
    E(s, "DetonateGlow", r="mesh", mesh=PLANE, mat="MI_KW_GroundGlow", cycle=c, loop=L, t0="@D", count=1, life=0.3,
      size=f"{d2} * 1.3", pos="@O + float3(0,0,5)", color=colmix(3.0, 0.3, FADE2), sort=3)


# ================================================================ pillar break / core explosion
@system("NS_PillarBreak", 2.6, color=(1.0, 0.45, 0.12), bounds=(900, 900, 900))
def _(s, c, L):
    flash(s, "Flash", c, L, size=380, life=0.15, k=3.0, z=150)
    rocks(s, "Rocks", c, L, count=21, speed=(300, 750), up=(400, 900), radius=90, size=(30, 65), life=(1.0, 1.6))
    E(s, "Dust", mat="MI_KW_Dust", cycle=c, loop=L, count=18, life=(1.2, 2.0), size=(220, 380), rot=True, spin=20,
      pos=f"@O + {RINGDIR} * 90.0 * @R * @S + float3(0,0,{E_rng((40, 260))})",
      vel=f"({RINGDIR} * {E_rng((200, 500))} + float3(0,0,{E_rng((40, 160))})) * @S", drag=2.2,
      color="float4(0.32, 0.29, 0.25, 0.6 * saturate(@A * 6.0) * (1.0 - @A))", grow="(0.5 + 0.7 * sqrt(@A))", sort=1)
    sparks(s, "Sparks", c, L, count=30, speed=(600, 1300), z=150, dirx=RANDDIR_UP, gravity=1200)
    ground_ring(s, "Ring", c, L, r0=60, r1=420, life=0.5, k=1.5, mat="MI_KW_Shock")
    light(s, "Light", c, L, radius=500, life=0.25, k=25.0, z=150)


@system("NS_CoreExplosion", 4.6, user=("Color", "Scale", "Radius"), color=(0.1, 0.6, 1.0), radius=1200.0,
        bounds=(2500, 2500, 2500))
def _(s, c, L):
    stages = [(0.0, 1.0), (0.35, 0.8), (0.8, 1.3)]
    E(s, "Flashes", mat="MI_KW_Glow", cycle=c, loop=L, bursts=[(1, t) for t, _ in stages], life=0.3, size=1100,
      pos="@O + float3(0,0,250)", color=colmix(4.0, 0.6, FADE2), sort=8)
    E(s, "Stars", mat="MI_KW_Flare", cycle=c, loop=L, bursts=[(1, t) for t, _ in stages], life=0.4, size=1500, rot=True,
      pos="@O + float3(0,0,250)", color=colmix(3.0, 0.5, FADE), sort=9)
    E(s, "Fireballs", mat="MI_KW_FireAdd", cycle=c, loop=L, bursts=[(8, t) for t, _ in stages], life=(0.8, 1.3),
      size=(500, 850), rot=True, pos=f"@O + {RANDDIR_UP} * 200.0 * @S + float3(0,0,150)",
      vel=f"{RANDDIR_UP} * {E_rng((300, 800))} * @S", drag=2.5, color=colmix(1.6, 0.25, "1.0"),
      grow="(0.5 + 0.7 * sqrt(@A))", sort=6)
    E(s, "Mushroom", mat="MI_KW_FireSmoke", cycle=c, loop=L, t0=0.5, count=20, life=(2.0, 3.2), size=(500, 800), rot=True,
      spin=10, pos=f"@O + {RINGDIR} * 300.0 * @R * @S + float3(0,0,200)",
      vel=f"(float3(0,0,{E_rng((350, 800))}) + {RINGDIR} * {E_rng((100, 400))}) * @S", drag=1.2,
      color="float4(0.08, 0.08, 0.09, 0.85 * saturate(@A * 5.0) * (1.0 - @A))", grow="(0.5 + 0.8 * sqrt(@A))", sort=1)
    E(s, "Beam", r="mesh", mesh="SM_KW_Tube", mat="MI_KW_Beam", cycle=c, loop=L, t0=0.8, count=1, life=1.3, size=520,
      axes="float3(1,1,8)", pos="@O", grow="1.0",
      update=[("Particles.Scale", "vec3", "float3(1.0 - 0.8 * @A, 1.0 - 0.8 * @A, 0.3 + 0.9 * sqrt(@A)) * float3(1,1,8) * Particles.KWSize * 0.01")],
      color=colmix(3.0, 0.4, FADE), sort=3)
    E(s, "Dome", r="mesh", mesh="SM_KW_Dome", mat="MI_KW_ShockMesh", cycle=c, loop=L, t0=0.8, count=1, life=0.8,
      size="2.0 * @RAD / @S", axes="float3(1,1,0.6)", pos="@O", grow=f"(0.05 + 0.95 * {EASE})",
      color=colmix(1.8, 0.2, FADE2), sort=3)
    E(s, "GroundRings", r="mesh", mesh=PLANE, mat="MI_KW_Shock", cycle=c, loop=L, bursts=[(1, t) for t, _ in stages],
      life=0.9, size="2.6 * @RAD / @S", pos="@O + float3(0,0,6)", rot=True, grow=f"(0.05 + 0.95 * {EASE})",
      color=colmix(3.0, 0.2, FADE), sort=2)
    crack_glow(s, "Cracks", c, L, t0=0.8, size="1.4 * @RAD / @S", life=3.2, k=3.0)
    scorch(s, "Scorch", c, L, t0=0.0, size="1.6 * @RAD / @S", life=4.4)
    rocks(s, "Rocks", c, L, t0=0.8, count=30, speed=(600, 1400), up=(900, 1800), radius=250, size=(40, 90), life=(1.4, 2.2))
    sparks(s, "Sparks", c, L, t0=0.0, count=60, speed=(1200, 2800), life=(0.5, 1.0), size=(26, 44), dirx=RANDDIR_UP,
           gravity=1400, k=5.0, z=200)
    E(s, "Embers", mat="MI_KW_Glow", gpu=EMBERS_GPU, bounds=(2500, 2500, 2500), cycle=c, loop=L, t0=0.8, count=360,
      life=(1.5, 3.2), size=(12, 26), pos=f"@O + {RINGDIR} * @RAD * 0.5 * @R + float3(0,0,80)",
      vel=f"({RANDDIR_UP} * {E_rng((300, 1100))} + float3(0,0,300)) * @S", drag=1.0, curl=(700, 0.002),
      color=colmix(6.0, 0.2, "(1.0 - @A) * saturate(@A * 10.0)"), sort=4)
    E(s, "Light", r="light", cycle=c, loop=L, bursts=[(1, t) for t, _ in stages], life=0.9, size="1.6 * @RAD / @S",
      pos="@O + float3(0,0,400)", hq=True, color=f"float4(@C.rgb * 25.0 * {FADE2}, 1.0)")


# ================================================================ Kachi Titan & Kachi Brutus bespoke STR melee VFX (CPU WebGPU-safe)
@system("NS_TitanSeismicSlam", 1.8, user=("Color", "Scale", "Radius"), color=(0.06, 0.72, 0.50), radius=520.0,
        bounds=(1200, 1200, 900))
def _(s, c, L):
    # Emerald-gold seismic dome + jagged hydraulic shock rings + flying boulder shards + glowing fault cracks
    flash(s, "ImpactFlash", c, L, size=420, life=0.18, k=4.2, z=70)
    flare(s, "ImpactStar", c, L, size=560, life=0.26, k=3.5, z=80)
    E(s, "SeismicDome", r="mesh", mesh="SM_KW_Dome", mat="MI_KW_ShockMesh", cycle=c, loop=L, count=1, life=0.52,
      size="1.95 * @RAD / @S", axes="float3(1,1,0.48)", pos="@O", grow=f"(0.08 + 0.92 * {EASE})",
      color=colmix(2.6, 0.25, FADE2), sort=4)
    E(s, "OuterShock", r="mesh", mesh=PLANE, mat="MI_KW_Shock", cycle=c, loop=L, count=1, life=0.60,
      size="2.35 * @RAD / @S", pos="@O + float3(0,0,6)", rot=True, grow=f"(0.10 + 0.90 * {EASE})",
      color=colmix(3.6, 0.18, FADE), sort=3)
    E(s, "GoldRing", r="mesh", mesh=PLANE, mat="MI_KW_Ring", cycle=c, loop=L, t0=0.05, count=1, life=0.52,
      size="2.05 * @RAD / @S", pos="@O + float3(0,0,9)", grow=f"(0.15 + 0.85 * {EASE})",
      color="float4(float3(1.0, 0.62, 0.08) * 3.8, (1.0 - @A))", sort=3)
    crack_glow(s, "FaultCracks", c, L, size="1.55 * @RAD / @S", life=1.45, k=3.4)
    rocks(s, "SeismicRocks", c, L, count=18, speed=(480, 1050), up=(580, 1180), radius=140, size=(24, 54), life=(0.75, 1.25))
    sparks(s, "HydraulicSparks", c, L, count=36, speed=(750, 1650), life=(0.28, 0.58), size=(18, 32), dirx=RANDDIR_UP, gravity=1100, k=4.5, z=60)
    smoke(s, "SeismicDust", c, L, count=12, radius=160, speed=(140, 340), life=(0.8, 1.35), size=(160, 260), a=0.55)
    light(s, "Light", c, L, radius=750, life=0.35, k=35.0, z=140)


@system("NS_TitanPistonRush", 1.35, user=("Color", "Scale", "Target"), color=(0.06, 0.72, 0.50), bounds=(1500, 1500, 500))
def _(s, c, L):
    # Heavy emerald-gold hydraulic shock-cones & piston jet stream along dash corridor
    T = 0.28
    along = f"lerp(Engine.Owner.Position, @TGT, saturate(Emitter.LoopedAge / {T}))"
    dirv = "normalize(float3((@TGT - Engine.Owner.Position).xy, 0.0) + float3(0.01, 0, 0))"
    E(s, "ShockCones", r="mesh", mesh="SM_KW_ConeShell", mat="MI_KW_ShockMesh", cycle=c, loop=L, rate=26, t1=T, life=0.32,
      size=(175, 225), pos=f"{along} + {dirv} * 55.0 + float3(0,0,105)", vel=f"{dirv} * 1.0", facing_vel=True,
      axes="float3(1.5, 1.05, 1.05)", grow=f"(0.30 + 1.05 * {EASE})", color=colmix(3.8, 0.25, FADE), sort=4)
    E(s, "PistonTrail", r="ribbon", mat="MI_KW_Trail", cycle=c, loop=L, rate=210, t1=T, life=0.34, size=165,
      pos=f"{along} + float3(0,0,105)", color=colmix(3.2, 0.2, FADE), sort=3)
    E(s, "GoldSparks", mat="MI_KW_Spark", cycle=c, loop=L, rate=170, t1=T, life=(0.18, 0.42), size=(18, 30), aspect=4.5,
      pos=f"{along} + float3(0,0,100)", vel=f"({dirv} * 950.0 + {RANDDIR} * 540.0) * @S", drag=2.8, gravity=700,
      align="vel", color="float4(float3(1.0, 0.65, 0.08) * 4.5, (1.0 - @A))", sort=5)
    E(s, "EndFlash", mat="MI_KW_Flare", cycle=c, loop=L, t0=T, count=1, life=0.30, size=620, rot=True,
      pos="@TGT + float3(0,0,105)", color=colmix(4.2, 0.5, FADE), sort=8)
    E(s, "EndRing", r="mesh", mesh=PLANE, mat="MI_KW_Shock", cycle=c, loop=L, t0=T, count=1, life=0.48, size=580,
      pos="@TGT + float3(0,0,6)", rot=True, grow=f"(0.10 + 0.90 * {EASE})", color=colmix(3.4, 0.2, FADE), sort=2)
    sparks(s, "EndSparks", c, L, t0=T, count=32, speed=(820, 1750), z=105, origin="@TGT")
    E(s, "Light", r="light", cycle=c, loop=L, rate=30, t1=T + 0.06, life=0.14, size=520, pos=f"{along} + float3(0,0,140)",
      hq=True, color=f"float4(@C.rgb * 28.0 * {FADE}, 1.0)")


@system("NS_BrutusCrimsonCleave", 1.45, user=("Color", "Scale", "Radius"), color=(1.0, 0.14, 0.34), radius=520.0,
        bounds=(1200, 1200, 700))
def _(s, c, L):
    # Blazing crimson-gold plasma greataxe crescent cleave arc + crimson blood-sparks + seared ground slash
    flash(s, "CleaveFlash", c, L, size=400, life=0.16, k=4.5, z=105)
    flare(s, "CleaveStar", c, L, size=580, life=0.24, k=4.0, z=105)
    E(s, "CrimsonArc", r="mesh", mesh=PLANE, mat="MI_KW_Swirl", cycle=c, loop=L, count=1, life=0.42,
      size="2.45 * @RAD / @S", pos="@O + float3(0,0,105)", spin=-16.0, grow=f"(0.28 + 0.85 * {EASE})",
      color=colmix(4.4, 0.22, FADE), sort=5)
    E(s, "GoldEdge", r="mesh", mesh=PLANE, mat="MI_KW_Shock", cycle=c, loop=L, t0=0.03, count=1, life=0.48,
      size="2.30 * @RAD / @S", pos="@O + float3(0,0,98)", rot=True, spin=-10.0, grow=f"(0.15 + 0.90 * {EASE})",
      color="float4(float3(1.0, 0.52, 0.08) * 3.8, (1.0 - @A))", sort=4)
    E(s, "GroundSlash", r="mesh", mesh=PLANE, mat="MI_KW_Shock", cycle=c, loop=L, count=1, life=0.58,
      size="2.20 * @RAD / @S", pos="@O + float3(0,0,5)", rot=True, grow=f"(0.10 + 0.90 * {EASE})",
      color=colmix(3.2, 0.15, FADE), sort=2)
    crack_glow(s, "CleaveCrack", c, L, size="1.35 * @RAD / @S", life=1.20, k=3.0)
    sparks(s, "BloodSparks", c, L, count=42, speed=(820, 1850), life=(0.24, 0.55), size=(18, 34), dirx=RANDDIR_UP, gravity=900, k=5.0, z=105)
    light(s, "Light", c, L, radius=720, life=0.30, k=38.0, z=130)


@system("NS_BrutusBloodWhirlwind", 2.0, user=("Color", "Scale", "Radius"), color=(1.0, 0.14, 0.34), radius=560.0,
        bounds=(1100, 1100, 800))
def _(s, c, L):
    # Furious 360-degree crimson-and-gold greataxe blade cyclone pulling enemies inward
    alpha = "saturate(@AGE * 6.0) * saturate((1.0 - @A) * 4.0)"
    E(s, "BladeSwirlMain", r="mesh", mesh=PLANE, mat="MI_KW_Swirl", cycle=c, loop=L, count=1, life=1.35,
      size="2.45 * @RAD / @S", pos="@O + float3(0,0,102)", spin=-18.0, grow="(0.55 + 0.50 * saturate(@AGE * 5.0))",
      color=colmix(3.8, 0.20, alpha), sort=5)
    E(s, "BladeSwirlGold", r="mesh", mesh=PLANE, mat="MI_KW_Swirl", cycle=c, loop=L, count=1, life=1.35,
      size="1.90 * @RAD / @S", pos="@O + float3(0,0,115)", spin=24.0, rot=True,
      color=f"float4(float3(1.0, 0.55, 0.08) * 3.4, {alpha})", sort=6)
    E(s, "FunnelCrimson", r="mesh", mesh="SM_KW_Funnel", mat="MI_KW_Wind", cycle=c, loop=L, count=1, life=1.35,
      size="1.45 * @RAD / @S", axes="float3(1, 1, 0.35)", spin=16.0, pos="@O + float3(0,0,10)",
      grow="(0.65 + 0.35 * saturate(@AGE * 5.0))", color=colmix(2.6, 0.12, alpha), sort=3)
    E(s, "PullRings", r="mesh", mesh=PLANE, mat="MI_KW_Ring", cycle=c, loop=L, rate=4.5, t1=1.15, life=0.45,
      size="2.45 * @RAD / @S", pos="@O + float3(0,0,6)", grow=f"(1.0 - 0.85 * {EASE})",
      color=colmix(2.8, 0.20, "saturate(@A * 4.0) * (1.0 - @A)"), sort=2)
    orbit = ("@O + float3(cos(@M * @TAU + (10.0 + 5.0 * @R) * @AGE), sin(@M * @TAU + (10.0 + 5.0 * @R) * @AGE), 0.0)"
             " * @RAD * (1.08 - 0.65 * @A) + float3(0, 0, 50.0 + 180.0 * @A * (0.6 + 0.5 * @Q) * @S)")
    E(s, "BladeEmbers", mat="MI_KW_Glow", cycle=c, loop=L, rate=75, t1=1.15, life=(0.45, 0.80), size=(16, 34),
      pos="@O", update=[("Particles.Position", "pos", orbit)], color=colmix(4.5, 0.35, SIN), sort=7)
    sparks(s, "WhirlSparks", c, L, count=36, speed=(650, 1500), life=(0.3, 0.65), size=(18, 30), dirx=RANDDIR_UP, gravity=800, k=4.8, z=105)
    light(s, "Light", c, L, radius=820, life=1.35, k=28.0, z=140, a=alpha)
