"""High-level emitter recipe on top of kwfx (NiagaraToolsets). One call = one fully configured emitter.

Expression tokens (replaced before sending to Niagara):
  @A  Particles.NormalizedAge      @O  emitter origin (Engine.Owner.Position, or 0 in local space)
  @C  User.Color                   @S  User.Scale          @RAD User.Radius      @D User.Duration
  @M  Particles.MaterialRandom     @R  Particles.KWR       @Q  Particles.KWQ (extra randoms, 0..1)
  @Z  Particles.KWSize (cm, already * User.Scale)          @AGE Particles.Age    @EA Emitter.LoopedAge
  @TGT world target (User.Target, falls back to 8 m ahead of the system if Target is left at 0,0,0)
  @P0 Particles.KWP0 (spawn position, saved)               @TAU 6.2831853
"""
from kwfx import *

TOK = [
    ("@TGT", "lerp(Engine.Owner.Position + Engine.Owner.SystemXAxis * 800.0, User.Target, step(1.0, length(User.Target)))"),
    ("@RAD", "User.Radius"), ("@AGE", "Particles.Age"), ("@TAU", "6.2831853"), ("@P0", "Particles.KWP0"),
    ("@EA", "Emitter.LoopedAge"),
    ("@A", "Particles.NormalizedAge"), ("@C", "User.Color"), ("@S", "User.Scale"), ("@D", "User.Duration"),
    ("@M", "Particles.MaterialRandom"), ("@R", "Particles.KWR"), ("@Q", "Particles.KWQ"), ("@Z", "Particles.KWSize"),
]

MAT = "/Game/KachiWars/VFX/Materials"
MESH = "/Game/KachiWars/VFX/Meshes"
PLANE = "/Engine/BasicShapes/Plane"
SPHERE = "/Engine/BasicShapes/Sphere"

PU = "ParticleUpdateScript"
PS = "ParticleSpawnScript"
EU = "EmitterUpdateScript"

HQ_MASK = 4 | 8 | 16  # High, Epic, Cinematic


def X(expr, local=False):
    s = str(expr)
    s = s.replace("@O", "float3(0,0,0)" if local else "Engine.Owner.Position")
    for k, v in TOK:
        s = s.replace(k, v)
    return s


def rng(v):
    if isinstance(v, (tuple, list)):
        return f"lerp({float(v[0])}, {float(v[1])}, rand(1.0))"
    return str(v)


def E(s, name, *, r="sprite", mat="MI_KW_Glow", mesh=None, local=False, gpu=False, cycle=2.0, loop=False,
      t0=0.0, t1=None, count=1, rate=None, bursts=None,
      life=1.0, size=100.0, aspect=1.0, axes="float3(1,1,1)",
      pos="@O", vel=None, spawn=(), color="float4(@C.rgb, 1.0 - @A)", grow="1.0", update=(),
      gravity=None, drag=None, curl=None, align=None, rot=False, spin=0.0, orient=None, facing_vel=False,
      hq=False, sort=0, bounds=None, keep_pos=False, light_exp=None):
    """Create emitter `name` in system s. See module doc for tokens. Times in s, sizes in cm."""
    s.add_emitter(name, "Minimal")
    L = lambda e: X(e, local)

    # ---- emitter properties
    ed = {"bLocalSpace": bool(local), "SimTarget": "GPUComputeSim" if gpu else "CPUSim"}
    if gpu or bounds:
        b = bounds or (1000, 1000, 1000)
        ed["CalculateBoundsMode"] = "Fixed"
        ed["FixedBounds"] = {"min": {"x": -b[0], "y": -b[1], "z": -200}, "max": {"x": b[0], "y": b[1], "z": b[2]}, "isValid": True}
    if hq:
        ed["Platforms"] = {"qualityLevelMask": HQ_MASK}
    s.emitter_data(name, ed)

    # ---- lifecycle
    s.set_enum(name, EU, "EmitterState", "Life Cycle Mode", "Self")
    s.set_enum(name, EU, "EmitterState", "Loop Behavior", "Infinite" if loop else "Once")
    # NOTE: a Loop Duration of exactly 1.0 (the module default) left looping emitters dead in game (verified with
    # variant tests: identical recipe with 2.0 rendered, 1.0 did not) -> never write exactly 1.0.
    s.set(name, EU, "EmitterState", "Loop Duration", F(cycle if abs(float(cycle) - 1.0) > 1e-3 else 1.002))

    # ---- spawning
    if rate is not None:
        m = s.add_module(name, EU, "/Niagara/Modules/Emitter/SpawnRate")
        end = cycle if t1 is None else t1
        full = isinstance(t0, (int, float)) and t0 <= 0 and isinstance(end, (int, float)) and end >= cycle
        gate = "" if full else f" * step({t0}, Emitter.LoopedAge) * step(Emitter.LoopedAge, {end})"
        s.set(name, EU, m, "SpawnRate", HLSL(X(f"{rate}{gate}")))
    else:
        for (n, t) in (bursts or [(count, t0)]):
            m = s.add_module(name, EU, "/Niagara/Modules/Emitter/SpawnBurst_Instantaneous")
            s.set(name, EU, m, "Spawn Count", I(n) if isinstance(n, int) else HLSL(X(n)))
            s.set(name, EU, m, "Spawn Time", F(t) if isinstance(t, (int, float)) else HLSL(X(t)))

    # ---- particle spawn
    s.set(name, PS, "InitializeParticle", "Lifetime", HLSL(X(rng(life))))
    s.set(name, PS, "InitializeParticle", "Write Material Random", B(True))
    s.set_params(name, PS, [
        ("Particles.KWSize", "float", HLSL(X(f"{rng(size)} * @S"))),
        ("Particles.KWR", "float", HLSL("rand(1.0)")),
        ("Particles.KWQ", "float", HLSL("rand(1.0)")),
    ])
    ent = [("Particles.Position", "pos", HLSL(L(pos)))]
    if vel is not None:
        ent.append(("Particles.Velocity", "vec3", HLSL(L(vel))))
    if r == "sprite" and rot:
        ent.append(("Particles.SpriteRotation", "float", HLSL("rand(360.0)")))
    for (n, t, e) in spawn:
        ent = [u for u in ent if u[0] != n]
        ent.append((n, t, HLSL(L(e))))
    s.set_params(name, PS, ent)
    if keep_pos:
        s.set_params(name, PS, [("Particles.KWP0", "pos", HLSL("Particles.Position"))])

    # ---- forces / solve
    solve = vel is not None or gravity or drag or curl
    if gravity:
        m = s.add_module(name, PU, "/Niagara/Modules/Update/Forces/GravityForce")
        s.set(name, PU, m, "Gravity", V3(0, 0, -abs(gravity)))
    if drag:
        m = s.add_module(name, PU, "/Niagara/Modules/Update/Forces/Drag")
        s.set(name, PU, m, "Drag", F(drag))
    if curl:
        m = s.add_module(name, PU, "/Niagara/Modules/Update/Forces/CurlNoiseForce")
        try:
            s.set(name, PU, m, "Noise Strength", F(curl[0]))
            s.set(name, PU, m, "Noise Frequency", F(curl[1]))
        except KWFXError as e:
            print("[kwvfx] curl input names:", [i["name"] for i in s.module_inputs(name, PU, m)["inputs"]])
            raise
    if solve:
        s.add_module(name, PU, "/Niagara/Modules/Solvers/SolveForcesAndVelocity")

    # ---- particle update (look over life)
    up = [("Particles.Color", "color", HLSL(L(color)))]
    g = L(grow)
    if r == "sprite":
        up.append(("Particles.SpriteSize", "vec2", HLSL(f"float2(1.0, {float(aspect)}) * Particles.KWSize * ({g})")))
        if spin:
            up.append(("Particles.SpriteRotation", "float", HLSL(f"{'Particles.MaterialRandom * 360.0 + ' if rot else ''}{float(spin)} * Particles.Age")))
    elif r == "mesh":
        up.append(("Particles.Scale", "vec3", HLSL(f"({L(axes)}) * Particles.KWSize * 0.01 * ({g})")))
        if orient:
            up.append(("Particles.MeshOrientation", "quat", HLSL(L(orient))))
        elif spin or rot:
            h = f"0.5 * ({'Particles.MaterialRandom * 6.2831853' if rot else '0.0'} + {float(spin)} * Particles.Age)"
            up.append(("Particles.MeshOrientation", "quat", HLSL(f"float4(0, 0, sin({h}), cos({h}))")))
    elif r == "ribbon":
        up.append(("Particles.RibbonWidth", "float", HLSL(f"Particles.KWSize * ({g})")))
    elif r == "light":
        up.append(("Particles.LightRadius", "float", HLSL(f"Particles.KWSize * ({g})")))
    elif r == "decal":
        up.append(("Particles.DecalSize", "vec3", HLSL(f"float3(200.0, Particles.KWSize, Particles.KWSize) * 0.5 * ({g})")))
        up.append(("Particles.DecalOrientation", "quat", HLSL("float4(0, 0.7071068, 0, 0.7071068)")))
    for (n, t, e) in update:
        up = [u for u in up if u[0] != n]  # explicit update entries override the defaults
        up.append((n, t, HLSL(L(e))))
    s.set_params(name, PU, up)

    # ---- renderer
    if r == "sprite":
        rd = {"Material": ref(obj_path(f"{MAT}/{mat}")), "SortOrderHint": sort}
        if align == "vel":
            rd["Alignment"] = "VelocityAligned"
        s.renderer_data(name, 0, rd)
    else:
        s.remove_renderer(name, 0)
        if r == "mesh":
            idx = s.add_renderer(name, "NiagaraMeshRendererProperties")
            mp = mesh if mesh.startswith("/Engine") else f"{MESH}/{mesh}"
            s.renderer_data(name, idx, {"bOverrideMaterials": True})
            rd = {"Meshes": [{"mesh": ref(obj_path(mp))}],
                  "OverrideMaterials": [{"explicitMat": ref(obj_path(f"{MAT}/{mat}"))}], "SortOrderHint": sort,
                  "bCastShadows": False}
            if facing_vel:
                rd["FacingMode"] = "Velocity"
            if mat == "MI_KW_Rock":
                rd["bCastShadows"] = True
            s.renderer_data(name, idx, rd)
        elif r == "ribbon":
            idx = s.add_renderer(name, "NiagaraRibbonRendererProperties")
            s.renderer_data(name, idx, {"Material": ref(obj_path(f"{MAT}/{mat}")), "SortOrderHint": sort,
                                        "bCastShadows": False})
        elif r == "light":
            idx = s.add_renderer(name, "NiagaraLightRendererProperties")
            s.renderer_data(name, idx, {"bUseInverseSquaredFalloff": False})
            rd = {"DefaultExponent": light_exp or 2.0, "bAffectsTranslucency": False}
            s.renderer_data(name, idx, rd)
        elif r == "decal":
            idx = s.add_renderer(name, "NiagaraDecalRendererProperties")
            s.renderer_data(name, idx, {"Material": ref(obj_path(f"{MAT}/M_KW_FX_DecalScorch"))})
    if r == "sprite":
        s.renderer_data(name, 0, {"bCastShadows": False})
    return name
