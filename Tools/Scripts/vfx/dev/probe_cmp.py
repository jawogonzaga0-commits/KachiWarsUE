"""Debug: dump systems (full paths) to dev/dump/<name>.json and build L_Dbg_cmp with them at several spots."""
import os, sys, json
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from kwfx import *
import unreal
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "dump")
os.makedirs(OUT, exist_ok=True)
paths = ["/Game/KachiWars/VFX/NS_Recall_Loop", "/Game/KachiWars/VFX/Scratch/Dbg_rc_ALL", "/Game/KachiWars/VFX/NS_Heal_Loop"]
for p in paths:
    s = System(p)
    d = {"summary": s.summary(), "system": None, "emitters": {}}
    d["system"] = json.loads(tool("GetSystemData", system=ref(s.path))["propertyValues"])
    for em in d["summary"].get("emitters", []):
        en = em["emitterName"]
        e = {"topo": s.topology(en)}
        e["emitter"] = json.loads(tool("GetEmitterData", emitterRef=sref(s.path, en))["propertyValues"])
        d["emitters"][en] = e
    with open(os.path.join(OUT, "cmp_" + p.split("/")[-1] + ".json"), "w") as f:
        json.dump(d, f, indent=1)
    print("[dbg] dumped", p)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LV = "/Game/KachiWars/VFX/Scratch/L_Dbg_cmp"
if unreal.EditorAssetLibrary.does_asset_exist(LV):
    les.load_level(LV)
    for a in eas.get_all_level_actors():
        if not isinstance(a, unreal.WorldSettings):
            eas.destroy_actor(a)
else:
    les.new_level(LV)
def spawn(cls, loc, rot=unreal.Rotator(0, 0, 0)):
    return eas.spawn_actor_from_class(cls, loc, rot)
floor = spawn(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
floor.set_actor_scale3d(unreal.Vector(80, 40, 1))
floor.static_mesh_component.set_material(0, unreal.load_asset("/Game/KachiWars/VFX/Test/M_KW_TestFloor"))
spawn(unreal.PlayerStart, unreal.Vector(0, 0, 2000))
sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 500))
sky.light_component.set_editor_property("intensity", 0.5)
for i, p in enumerate(paths):
    a = spawn(unreal.NiagaraActor, unreal.Vector((i - 1) * 900.0, 0, 0))
    a.niagara_component.set_asset(unreal.load_asset(p))
print("[dbg] save", les.save_current_level())
