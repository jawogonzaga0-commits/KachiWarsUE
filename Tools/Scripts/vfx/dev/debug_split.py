"""Debug: split a system into one-emitter copies in /Game/KachiWars/VFX/Scratch and lay them out in L_Dbg.
Args: NS_Name [tag]"""
import os, sys, json
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from kwfx import *
import unreal
EAL = unreal.EditorAssetLibrary
args = [a for a in sys.argv[1:]]
name = args[0]
tag = args[1] if len(args) > 1 else "a"
minus = "minus" in args
SCR = "/Game/KachiWars/VFX/Scratch"
src = f"/Game/KachiWars/VFX/{name}"
ems = [e["emitterName"] for e in System(src).summary()["emitters"]]
paths = []
for keep in ems + ["ALL"]:
    dst = f"{SCR}/Dbg_{tag}_{keep}"
    if not EAL.does_asset_exist(dst):
        EAL.duplicate_asset(src, dst)
    s = System(dst)
    if keep != "ALL":
        for e in ems:
            if (e == keep) if minus else (e != keep):
                s.remove_emitter(e)
    s.save()
    paths.append((keep, dst))
    print("[dbg] made", dst)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LV = f"{SCR}/L_Dbg_{tag}"
les.new_level(LV)
def spawn(cls, loc, rot=unreal.Rotator(0, 0, 0)):
    return eas.spawn_actor_from_class(cls, loc, rot)
floor = spawn(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
floor.set_actor_scale3d(unreal.Vector(80, 40, 1))
fm = unreal.load_asset("/Game/KachiWars/VFX/Test/M_KW_TestFloor")
if fm:
    floor.static_mesh_component.set_material(0, fm)
spawn(unreal.PlayerStart, unreal.Vector(-6000, -6000, 300))
sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 500))
sky.light_component.set_editor_property("intensity", 0.5)
ppv = spawn(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
ppv.set_editor_property("unbound", True)
ps = ppv.get_editor_property("settings")
for k, v in [("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
             ("override_auto_exposure_bias", True), ("auto_exposure_bias", 0.0),
             ("override_auto_exposure_apply_physical_camera_exposure", True), ("auto_exposure_apply_physical_camera_exposure", False)]:
    ps.set_editor_property(k, v)
ppv.set_editor_property("settings", ps)
n = len(paths)
for i, (keep, p) in enumerate(paths):
    x = (i - (n - 1) / 2.0) * 500.0
    a = spawn(unreal.NiagaraActor, unreal.Vector(x, 0, 0))
    a.niagara_component.set_asset(unreal.load_asset(p))
    lb = spawn(unreal.TextRenderActor, unreal.Vector(x, 330, 10), unreal.Rotator(0, 0, 90))
    lb.text_render.set_editor_property("text", keep)
    lb.text_render.set_editor_property("world_size", 60.0)
    lb.text_render.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
    print(f"[dbg] {keep} at x={x}")
print("[dbg] save level", les.save_current_level(), LV)
