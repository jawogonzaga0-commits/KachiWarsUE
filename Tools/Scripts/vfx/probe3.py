import sys, os, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib, kwfx
importlib.reload(kwfx)
from kwfx import *
import unreal

OUT = r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Saved\vfx_probe"
print("ENUMINFO", enum_info("/Niagara/Enums/ENiagara_EmitterStateOptions")[:1500])

s = System.create("/Game/KachiWars/VFX/Scratch", "NS_Probe3")
s.add_emitter("E", "Minimal")
s.user_vars([("User.Color", COL(0, 0.9, 1, 1)), ("User.Scale", F(1.0))])
try:
    s.set_enum("E", "EmitterUpdateScript", "EmitterState", "Life Cycle Mode", "Self")
except Exception as e:
    print("lcm", e)
try:
    s.set_enum("E", "EmitterUpdateScript", "EmitterState", "Loop Behavior", "Infinite")
    s.set("E", "EmitterUpdateScript", "EmitterState", "Loop Duration", F(1.5))
except Exception as e:
    print("loop", e)
m = s.add_module("E", "EmitterUpdateScript", "/Niagara/Modules/Emitter/SpawnBurst_Instantaneous")
print("burst module", m)
s.set("E", "EmitterUpdateScript", m, "Spawn Count", I(20))
s.set("E", "ParticleSpawnScript", "InitializeParticle", "Lifetime", F(1.2))
s.set("E", "ParticleSpawnScript", "InitializeParticle", "Write Material Random", B(True))
sp = s.set_params("E", "ParticleSpawnScript", [
    ("Particles.Position", "pos", HLSL("Engine.Owner.Position + float3(cos(Particles.MaterialRandom*6.2831), sin(Particles.MaterialRandom*6.2831), 0) * 150.0 * User.Scale")),
    ("Particles.KWSize", "float", HLSL("(40.0 + 30.0*rand(1.0)) * User.Scale")),
])
print("spawn setparams", sp)
up = s.set_params("E", "ParticleUpdateScript", [
    ("Particles.Color", "color", HLSL("User.Color * float4(8,8,8,1) * (1.0 - Particles.NormalizedAge)")),
    ("Particles.SpriteSize", "vec2", HLSL("float2(1,1) * Particles.KWSize * (0.5 + Particles.NormalizedAge)")),
])
print("update setparams", up)
topo = s.topology("E")
open(os.path.join(OUT, "probe3_topo.json"), "w").write(json.dumps(topo, indent=1))
s.save()
print("COMPILE", json.dumps(s.compile_state())[:3000])
res = R.execute_tool(TS, "GetStackIssues", json.dumps({"system": ref(s.path)}))
print("ISSUES complete", res.is_complete, (res.value or "")[:3000], res.error)
