"""Build one reference-study effect: private assets -> Niagara system -> contact-sheet test map.

kw_run.ps1 py "<forward/slash/path>/ref/build_ref.py" -ScriptArgs "<key> [--no-assets] [--map-only] [--existing NS_X]"
ref/<key>/effect.py must define:
  NAME     system asset name, registered with @system(NAME, ...)
  MOMENTS  nine times in s (contact-sheet pads, left->right, top->bottom)
  assets() optional: textures / meshes / materials (import_private, mi_private, material_private)
  SPACING  optional pad spacing cm (1600)     TARGET  optional (x,y,z) offset written to User.Target
Outputs: /Game/KachiWars/VFX/<NAME>, Test/Ref/L_Ref_<key> (each pad starts the shipping asset t s before the shot)
"""
import importlib.util
import json
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from refkit import *
import build_systems_common as C

SHOT_AT = 12.0   # shot.ps1 takes the picture this many seconds after BeginPlay

args = sys.argv[1:]
key = args[0]
_bs = open(os.path.join(VFX, "build_systems.py"), encoding="utf-8").read().rstrip()
assert _bs.endswith("\nmain()")
BS = {"__file__": os.path.join(VFX, "build_systems.py"), "__name__": "bs_lib"}
exec(compile(_bs[: -len("main()")], "build_systems.py", "exec"), BS)
C.SYSTEMS = BS["SYSTEMS"]


def settle(s):
    """Force a full recompile and wait, so the game never compiles on load (see save_compiled.py)."""
    s.add_emitter("KWTmpRecompile", "Minimal")
    s.remove_emitter("KWTmpRecompile")
    for _ in range(60):
        res = R_.execute_tool(kwfx.TS, "GetSystemCompileState", json.dumps({"system": ref(s.path)}))
        if res.is_complete:
            return
        time.sleep(0.25)
    print("[kwref] compile wait timed out")


R_ = kwfx.R


def build_map(name, moments, spacing, target):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    lvl = f"{TEST}/Ref/L_Ref_{key}"
    if EAL.does_asset_exist(lvl):
        les.load_level(lvl)
        for a in eas.get_all_level_actors():
            if not isinstance(a, unreal.WorldSettings):
                eas.destroy_actor(a)
    else:
        les.new_level(lvl)
    sp = eas.spawn_actor_from_class
    V, Ro = unreal.Vector, unreal.Rotator
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", unreal.GameModeBase)  # its default pawn (a sphere) sits at the PlayerStart
    fl = sp(unreal.StaticMeshActor, V(0, 0, 0), Ro(0, 0, 0))
    fl.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
    fl.set_actor_scale3d(V(200, 200, 1))
    fl.static_mesh_component.set_material(0, unreal.load_asset(f"{TEST}/M_KW_TestFloor"))
    sp(unreal.PlayerStart, V(0, spacing * 1.5, spacing * 1.5), Ro(0, 0, 0))
    sun = sp(unreal.DirectionalLight, V(0, 0, 1000), Ro(0, -65, 35))
    sun.light_component.set_editor_property("intensity", 3.0)
    sp(unreal.SkyAtmosphere, V(0, 0, 0), Ro(0, 0, 0))
    sk = sp(unreal.SkyLight, V(0, 0, 500), Ro(0, 0, 0))
    sk.light_component.set_editor_property("real_time_capture", True)
    sk.light_component.set_editor_property("intensity", 0.6)
    ppv = sp(unreal.PostProcessVolume, V(0, 0, 0), Ro(0, 0, 0))
    ppv.set_editor_property("unbound", True)
    ps = ppv.get_editor_property("settings")
    for k, v in [("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
                 ("override_auto_exposure_bias", True), ("auto_exposure_bias", 0.0),
                 ("override_auto_exposure_apply_physical_camera_exposure", True),
                 ("auto_exposure_apply_physical_camera_exposure", False),
                 ("override_bloom_intensity", True), ("bloom_intensity", 0.8)]:
        ps.set_editor_property(k, v)
    ppv.set_editor_property("settings", ps)
    lm = unreal.load_asset(f"{TEST}/M_KW_TestLabel")
    loop = name.endswith("_Loop")
    asset = unreal.load_asset(f"{ROOT}/{name}")
    for i, t in enumerate(moments[:9]):
        r, c = divmod(i, 3)
        p = V((c - 1) * spacing, (r - 1) * spacing, 0)
        lb = sp(unreal.TextRenderActor, p + V(0, spacing * 0.42, 5), Ro(0, 0, 90))
        tc = lb.text_render
        tc.set_editor_property("text", f"t={t:.2f}")
        tc.set_editor_property("world_size", spacing * 0.055)
        tc.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
        tc.set_editor_property("text_material", lm)
        # 1.8 m capsule-sized dummy = hero scale reference
        d = sp(unreal.StaticMeshActor, p + V(0, 0, 90), Ro(0, 0, 0))
        d.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cylinder"))
        d.set_actor_scale3d(V(0.45, 0.45, 1.8))
        a = sp(unreal.NiagaraActor, p, Ro(0, 0, 0))
        co = a.niagara_component
        co.set_asset(asset)
        if not loop:   # KWFXSheetSubsystem activates this pad t seconds before the shot
            co.set_editor_property("auto_activate", False)
            a.set_editor_property("tags", [f"KWFXAge={t:.3f}"])
        if target:
            co.set_variable_vec3("Target", p + V(*target))
    print("[kwref] map saved", les.save_current_level(), lvl)


def main():
    if "--existing" in args:   # harness self-test on a system that already has a recipe
        name = args[args.index("--existing") + 1]
        moments, spacing, target, mod = [0.02, 0.08, 0.16, 0.3, 0.5, 0.8, 1.2, 1.6, 2.1], 1600, None, None
    else:
        sp_ = importlib.util.spec_from_file_location("effect", os.path.join(HERE, key, "effect.py"))
        mod = importlib.util.module_from_spec(sp_)
        sp_.loader.exec_module(mod)
        name, moments = mod.NAME, mod.MOMENTS
        spacing, target = getattr(mod, "SPACING", 1600), getattr(mod, "TARGET", None)
    if "--map-only" not in args:
        if mod and hasattr(mod, "assets") and "--no-assets" not in args:
            mod.assets()
        if mod:
            ok = BS["build"](name)
            s = System(f"{ROOT}/{name}")
            settle(s)
            s.save()
    build_map(name, moments, spacing, target)
    print("[kwref] DONE", key, name)


main()
