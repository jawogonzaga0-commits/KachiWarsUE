"""Debug: build variants of a loop recipe into Scratch and lay them out in L_Dbg_var."""
import os, sys, json
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, HERE)
from build_systems_common import *
import systems_more  # noqa
import unreal
SCR = "/Game/KachiWars/VFX/Scratch"
name = "NS_Recall_Loop"

def build_var(tag, cycle=None, user=None, bounds_fixed=True):
    spec = dict(SYSTEMS[name])
    if cycle: spec["cycle"] = cycle
    if user: spec["user"] = user
    s = System.create(SCR, f"Var_{tag}")
    out = []
    for u in spec["user"]:
        out.append({"Color": ("User.Color", COL(*spec["color"], 1.0)), "Scale": ("User.Scale", F(1.0)),
                    "Radius": ("User.Radius", F(300.0))}[u])
    s.user_vars(out)
    spec["fn"](s, spec["cycle"], True)
    if bounds_fixed:
        b = spec["bounds"]
        s.system_data({"bFixedBounds": True,
                       "FixedBounds": {"min": {"x": -b[0], "y": -b[1], "z": -200}, "max": {"x": b[0], "y": b[1], "z": b[2]}, "isValid": True}})
    s.save()
    print("[dbg] built", tag, s.compile_state() and "ok")
    return f"{SCR}/Var_{tag}"

paths = [build_var("base"), build_var("cyc2", cycle=2.0), build_var("rad", user=("Color", "Scale", "Radius")),
         build_var("nofix", bounds_fixed=False), "/Game/KachiWars/VFX/NS_Heal_Loop"]
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LV = f"{SCR}/L_Dbg_var"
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
for i, p in enumerate(paths):
    x = (i - (len(paths) - 1) / 2.0) * 700.0
    a = spawn(unreal.NiagaraActor, unreal.Vector(x, 0, 0))
    a.niagara_component.set_asset(unreal.load_asset(p))
    print("[dbg] placed", p, x)
print("[dbg] save", les.save_current_level())
