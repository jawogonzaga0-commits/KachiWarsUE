"""Build /Game/KachiWars/VFX/NS_GpuLaser and NS_GpuLaserCharge using the project's kwfx_emit engine.
Standalone and idempotent; does not modify any other VFX scripts or systems.
Run via: kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/characters/robots/build_gpu_laser_vfx.py"
"""
import os
import sys
import json
import time
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
VFX_DIR = os.path.abspath(os.path.join(HERE, "..", "..", "vfx"))
sys.path.insert(0, VFX_DIR)

from kwfx import System, R, TS, ref, F, V3, COL, B
from kwfx_emit import E, PLANE

EAL = unreal.EditorAssetLibrary
VFX_ROOT = "/Game/KachiWars/VFX"

FADE = "pow(1.0 - @A, 1.5)"
FADE2 = "pow(1.0 - @A, 2.2)"
EASE = "(1.0 - pow(1.0 - @A, 3.0))"
RANDDIR = "normalize(float3(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0) + float3(0.01, 0, 0))"


def colmix(k, white, alpha):
    return f"float4(lerp(@C.rgb, float3(1,1,1), {white}) * {k}, {alpha})"


def wait_compiled(s, tries=240):
    for _ in range(tries):
        res = R.execute_tool(TS, "GetSystemCompileState", json.dumps({"system": ref(s.path)}))
        if res.is_complete:
            try:
                v = json.loads(res.value)
                rv = v.get("returnValue", v)
                return not rv.get("bHasErrors", False), rv
            except Exception as ex:
                return True, str(ex)
        time.sleep(0.25)
    return False, "timeout"


def make_system(name, cycle, color, duration, bounds):
    s = System.create(VFX_ROOT, name)
    s.user_vars([
        ("User.Color", COL(*color, 1.0)),
        ("User.Scale", F(1.0)),
        ("User.Target", V3(0, 0, 0)),
        ("User.Duration", F(duration)),
    ])
    b = bounds
    s.system_data({
        "bFixedBounds": True,
        "FixedBounds": {"min": {"x": -b[0], "y": -b[1], "z": -300}, "max": {"x": b[0], "y": b[1], "z": b[2]}, "isValid": True},
        "MaxPoolSize": 16,
    })
    return s


def finalize(s, name):
    # Wait for full compilation before saving so -game never encounters an uncompiled system.
    s.add_emitter("KWTmpRecompile", "Minimal")
    s.remove_emitter("KWTmpRecompile")
    ok, st = wait_compiled(s)
    if not ok:
        print(f"[kwlaser] COMPILE WARNING {name}: {str(st)[:800]}")
    # Assign shared burst scalability effect type if present.
    eft_path = f"{VFX_ROOT}/EFT_KW_Burst"
    if EAL.does_asset_exist(eft_path):
        try:
            sys_obj = unreal.load_asset(s.pkg)
            eft_obj = unreal.load_asset(eft_path)
            if sys_obj and eft_obj:
                sys_obj.set_editor_property("effect_type", eft_obj)
        except Exception as ex:
            print(f"[kwlaser] effect_type skip for {name}: {ex}")
    s.save()
    print(f"[kwlaser] DONE {s.path} compiled_ok={ok}")


def build_charge():
    """Mouth energy charge-up before laser fire (origin = fx_mouth, Target = enemy aim)."""
    c = 1.25
    s = make_system("NS_GpuLaserCharge", c, (1.0, 0.28, 0.08), 0.45, (1600, 1600, 600))
    dirv = "normalize(@TGT - @O + float3(0.01, 0, 0))"
    # Growing plasma orb right inside the open jaws
    E(s, "ChargeCore", mat="MI_KW_Glow", cycle=c, count=1, life="@D", size=145,
      pos="@O", color=colmix(5.5, 0.55, "saturate(@A * 2.5) * (1.0 - 0.15 * @A)"),
      grow="(0.18 + 0.92 * pow(@A, 0.7))", sort=7)
    # Rapidly spinning charge flare
    E(s, "ChargeStar", mat="MI_KW_Flare", cycle=c, count=1, life="@D", size=220, rot=True, spin=680,
      pos="@O", color=colmix(4.5, 0.45, "saturate(@A * 2.2)"),
      grow="(0.15 + 1.05 * @A)", sort=8)
    # Converging energy motes pulled inward into the jaws
    E(s, "ConvergeMotes", mat="MI_KW_Glow", cycle=c, rate=95, t0=0.0, t1="@D * 0.85",
      life=0.22, size=(14, 26),
      pos=f"@O + {RANDDIR} * lerp(95.0, 155.0, rand(1.0)) * @S",
      keep_pos=True,
      update=[("Particles.Position", "pos", "lerp(@P0, @O, pow(@A, 1.4))")],
      color=colmix(5.0, 0.35, "sin(@A * 3.14159)"), grow="(1.0 - 0.5 * @A)", sort=5)
    # Subtle laser sight telegraph streaks pointing from mouth toward target
    E(s, "AimSight", mat="MI_KW_Spark", cycle=c, rate=55, t0=0.04, t1="@D",
      life=0.14, size=(12, 20), aspect=7.0, align="vel",
      pos="lerp(@O, @TGT, @R)",
      vel=f"{dirv} * 320.0",
      color=colmix(2.6, 0.25, "sin(@A * 3.14159) * 0.55"), sort=4)
    # Dynamic charge light at the jaws
    E(s, "ChargeLight", r="light", cycle=c, count=1, life="@D", size=420, hq=True,
      pos="@O", color="float4(@C.rgb * (8.0 + 28.0 * @A), 1.0)")
    finalize(s, "NS_GpuLaserCharge")


def build_laser():
    """High-energy continuous GPU Monster mouth laser beam from @O (fx_mouth) to @TGT over @D seconds."""
    c = 1.45
    s = make_system("NS_GpuLaser", c, (1.0, 0.24, 0.06), 0.55, (2000, 2000, 800))
    dirv = "normalize(@TGT - @O + float3(0.01, 0, 0))"
    # Pulse envelope over beam duration: snaps on fast, hums at high power, dissipates cleanly
    beam_env = "saturate(@A * 10.0) * pow(1.0 - @A, 0.65)"
    pulse = "(0.86 + 0.16 * sin(@AGE * 55.0))"

    # 1. White-hot inner core ribbon laid across @O -> @TGT in 0.05 s, burning for @D
    E(s, "BeamCore", r="ribbon", mat="MI_KW_Trail", cycle=c, rate=420, t0=0.0, t1=0.055,
      life="@D", size=34,
      pos="lerp(@O, @TGT, saturate(Emitter.LoopedAge / 0.055))",
      color=colmix(9.0, 0.78, beam_env),
      grow=f"({pulse} * (1.0 - 0.35 * pow(@A, 2.0)))", sort=7)

    # 2. Wider colored outer plasma sheath ribbon
    E(s, "BeamOuter", r="ribbon", mat="MI_KW_TrailSoft", cycle=c, rate=420, t0=0.0, t1=0.055,
      life="@D + 0.06", size=92,
      pos="lerp(@O, @TGT, saturate(Emitter.LoopedAge / 0.055))",
      color=colmix(4.2, 0.22, f"{beam_env} * 0.85"),
      grow=f"({pulse} * (0.9 + 0.35 * @A))", sort=4)

    # 3. Continuous blazing energy bolts racing along the beam shaft
    E(s, "BeamStreaks", mat="MI_KW_Spark", cycle=c, rate=180, t0=0.0, t1="@D * 0.9",
      life=(0.12, 0.20), size=(26, 44), aspect=6.5, align="vel",
      pos=f"lerp(@O, @TGT, @R) + {RANDDIR} * 14.0 * @S",
      vel=f"{dirv} * 1600.0 * @S",
      color=colmix(5.5, 0.45, FADE), sort=6)

    # 4. Crackling plasma sparks shedding off the laser shaft
    E(s, "ShaftSparks", mat="MI_KW_Spark", cycle=c, rate=110, t0=0.02, t1="@D",
      life=(0.16, 0.34), size=(12, 22), aspect=3.5, align="vel",
      pos="lerp(@O, @TGT, @R)",
      vel=f"{dirv} * 350.0 + {RANDDIR} * 420.0 * @S", drag=3.0, gravity=400,
      color=colmix(4.5, 0.35, FADE), sort=5)

    # 5. Muzzle blast at the GPU monster's open jaws (@O)
    E(s, "MuzzleFlash", mat="MI_KW_Glow", cycle=c, count=1, life="@D * 0.95", size=210,
      pos="@O", color=colmix(6.0, 0.6, beam_env), grow=pulse, sort=8)
    E(s, "MuzzleFlare", mat="MI_KW_Flare", cycle=c, count=1, life="@D", size=310, rot=True, spin=540,
      pos="@O", color=colmix(4.5, 0.45, beam_env), grow=pulse, sort=9)
    E(s, "MuzzleRing", mat="MI_KW_Ring", cycle=c, bursts=[(1, 0.0), (1, 0.18)], life=0.26, size=240,
      pos="@O", color=colmix(3.5, 0.3, FADE), grow=f"(0.15 + 0.95 * {EASE})", sort=5)

    # 6. Scorching impact flare, shock rings, and molten spark shower at @TGT
    E(s, "ImpactFlash", mat="MI_KW_Glow", cycle=c, t0=0.04, count=1, life="@D", size=260,
      pos="@TGT", color=colmix(6.0, 0.55, beam_env), grow=pulse, sort=8)
    E(s, "ImpactFlare", mat="MI_KW_Flare", cycle=c, t0=0.04, count=1, life="@D + 0.08", size=360, rot=True, spin=-480,
      pos="@TGT", color=colmix(4.5, 0.45, beam_env), grow=pulse, sort=9)
    E(s, "ImpactRings", mat="MI_KW_Shock", cycle=c, bursts=[(1, 0.04), (1, 0.22), (1, 0.40)],
      life=0.28, size=310, rot=True, pos="@TGT",
      color=colmix(3.5, 0.25, FADE), grow=f"(0.12 + 0.95 * {EASE})", sort=6)
    E(s, "ImpactSparks", mat="MI_KW_Spark", cycle=c, rate=130, t0=0.04, t1="@D",
      life=(0.18, 0.42), size=(14, 24), aspect=3.8, align="vel",
      pos="@TGT", vel=f"(-{dirv} * 350.0 + {RANDDIR} * 780.0 + float3(0,0,260)) * @S",
      drag=2.5, gravity=950, color=colmix(5.0, 0.4, FADE), sort=6)

    # 7. Dynamic Lumen lights at muzzle and impact (HQ-gated)
    E(s, "MuzzleLight", r="light", cycle=c, count=1, life="@D + 0.08", size=520, hq=True,
      pos="@O", color=f"float4(@C.rgb * 32.0 * {beam_env}, 1.0)")
    E(s, "ImpactLight", r="light", cycle=c, t0=0.04, count=1, life="@D + 0.1", size=600, hq=True,
      pos="@TGT", color=f"float4(@C.rgb * 36.0 * {beam_env}, 1.0)")

    finalize(s, "NS_GpuLaser")


if __name__ == "__main__":
    build_charge()
    build_laser()
    print("[kwlaser] ALL DONE")
