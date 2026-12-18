"""Build several signature effects in one editor launch, then make their test maps look like the arena.

kw_run.ps1 py ".../ref/sig_azure/build_sig.py" -ScriptArgs "sig_azure sig_stella sig_ember [--no-assets] [--map-only] [--althue]" -AllowRender
After each build_ref run: the floor gets the key's bright blue-grey M_*_TestFloor (arena tile look) and the PlayerStart
(its default pawn sphere hid pad 5) moves out of the sheet.
"""
import os, sys, traceback
import unreal
B = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "build_ref.py")
FLOORS = {"sig_azure": "M_AZ_TestFloor", "sig_stella": "M_ST_TestFloor", "sig_ember": "M_EM_TestFloor"}
keys = [a for a in sys.argv[1:] if not a.startswith("--")]
flags = [a for a in sys.argv[1:] if a.startswith("--")]
bad = []


def post(key):
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    fm = unreal.load_asset(f"/Game/KachiWars/VFX/Materials/{key}/{FLOORS[key]}")
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.PlayerStart):
            a.set_actor_location(unreal.Vector(0, 60000, 50), False, False)
        if isinstance(a, unreal.StaticMeshActor) and fm:
            sm = a.static_mesh_component.static_mesh
            if sm and sm.get_name() == "Plane" and a.get_actor_scale3d().x > 50:
                a.static_mesh_component.set_material(0, fm)
        if isinstance(a, unreal.DirectionalLight):
            a.light_component.set_editor_property("intensity", 6.0)
    print("[kwref] post", key, bool(fm), unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level())


for k in keys:
    sys.argv = [B, k] + flags
    try:
        exec(compile(open(B, encoding="utf-8").read(), B, "exec"), {"__file__": B, "__name__": "__main__"})
        post(k)
    except Exception:
        bad.append(k)
        traceback.print_exc()
        print("[kwref] FAILED", k, traceback.format_exc()[-1500:].replace("\n", " | "))
if bad:
    raise RuntimeError("failed: " + " ".join(bad))
