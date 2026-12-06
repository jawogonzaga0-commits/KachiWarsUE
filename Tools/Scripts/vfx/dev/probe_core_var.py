"""Debug: NS_CoreExplosion renders nothing in game since the 17:09 rebuild. Build recipe variants into Scratch
(base / no GPU emitters / single burst per emitter / both), wait for their compile, and lay them out in
/Game/KachiWars/VFX/Scratch/L_Dbg_corevar next to the shipping NS_CoreExplosion and NS_MeteorCrash."""
import os, sys, json, time
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, HERE)
import build_systems_common as bsc
from build_systems_common import *
import systems_more
from kwfx import R, TS, ref
import unreal

SCR = "/Game/KachiWars/VFX/Scratch"
NAME = "NS_CoreExplosion"
ORIG_E = bsc.E


def wait_compiled(s, tries=60):
    for i in range(tries):
        res = R.execute_tool(TS, "GetSystemCompileState", json.dumps({"system": ref(s.path)}))
        if res.is_complete:
            return res.value[:300]
        time.sleep(0.25)
    return "timeout"


def build_var(tag, nogpu=False, oneburst=False):
    def E2(*a, **k):
        if nogpu:
            k["gpu"] = False
        if oneburst and k.get("bursts"):
            k["bursts"] = k["bursts"][:1]
        return ORIG_E(*a, **k)
    bsc.E = E2
    systems_more.E = E2
    try:
        spec = dict(SYSTEMS[NAME])
        s = System.create(SCR, f"Var_core_{tag}")
        s.user_vars([("User.Color", COL(*spec["color"], 1.0)), ("User.Scale", F(1.0)), ("User.Radius", F(spec["radius"]))])
        spec["fn"](s, spec["cycle"], False)
        b = spec["bounds"]
        s.system_data({"bFixedBounds": True,
                       "FixedBounds": {"min": {"x": -b[0], "y": -b[1], "z": -200}, "max": {"x": b[0], "y": b[1], "z": b[2]}, "isValid": True}})
        s.add_emitter("KWTmpRecompile", "Minimal")
        s.remove_emitter("KWTmpRecompile")
        print("[dbg] compile", tag, wait_compiled(s))
        s.save()
    finally:
        bsc.E = ORIG_E
        systems_more.E = ORIG_E
    return f"{SCR}/Var_core_{tag}"


paths = [build_var("base"), build_var("nogpu", nogpu=True), build_var("oneburst", oneburst=True),
         build_var("both", nogpu=True, oneburst=True), "/Game/KachiWars/VFX/NS_CoreExplosion", "/Game/KachiWars/VFX/NS_MeteorCrash"]
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LV = f"{SCR}/L_Dbg_corevar"
if unreal.EditorAssetLibrary.does_asset_exist(LV):
    les.load_level(LV)
    for a in eas.get_all_level_actors():
        if not isinstance(a, unreal.WorldSettings):
            eas.destroy_actor(a)
else:
    les.new_level(LV)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property("default_game_mode", unreal.GameModeBase)
def spawn(cls, loc, rot=unreal.Rotator(0, 0, 0)):
    return eas.spawn_actor_from_class(cls, loc, rot)
spawn(unreal.PlayerStart, unreal.Vector(0, 0, 2000))
sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 500))
floor = spawn(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
floor.set_actor_scale3d(unreal.Vector(160, 60, 1))
fm = unreal.load_asset("/Game/KachiWars/VFX/Test/M_KW_TestFloor")
if fm:
    floor.static_mesh_component.set_material(0, fm)
for i, p in enumerate(paths):
    x = (i - (len(paths) - 1) / 2.0) * 2600.0
    a = spawn(unreal.NiagaraActor, unreal.Vector(x, 0, 0))
    a.niagara_component.set_asset(unreal.load_asset(p))
    print("[dbg] placed", p, x)
print("[dbg] save", les.save_current_level())
