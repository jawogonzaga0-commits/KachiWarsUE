"""Kachi Wars VFX — one-editor-session batch: rebuild the named systems (build_systems.py), re-assign effect types
(build_scalability.py) and optionally wipe the debug Scratch folder. Saves lock round-trips.
  kw_run.ps1 py rebuild_batch.py -ScriptArgs "NS_A NS_B [--clean-scratch] [--no-scalability]"
Rebuilt systems are also re-saved through save_compiled.py (compile finished before save).
"""
import os
import sys
import runpy
HERE = os.path.dirname(os.path.abspath(__file__))
args = sys.argv[1:]
names = [a for a in args if a.startswith("NS_")]
if names:
    sys.argv = [os.path.join(HERE, "build_systems.py")] + names
    runpy.run_path(sys.argv[0], run_name="__main__")
    # re-save with finished compile data (shipping + _TL copies) so the game never compiles them on load
    sys.argv = [os.path.join(HERE, "save_compiled.py")] + names
    runpy.run_path(sys.argv[0], run_name="__main__")
if "--no-scalability" not in args:
    sys.argv = [os.path.join(HERE, "build_scalability.py")]
    runpy.run_path(sys.argv[0], run_name="__main__")
if "--clean-scratch" in args:
    import unreal
    d = "/Game/KachiWars/VFX/Scratch"
    if unreal.EditorAssetLibrary.does_directory_exist(d):
        ok = unreal.EditorAssetLibrary.delete_directory(d)
        if not ok:  # fall back to per-asset deletes (a loaded debug level can block the directory delete)
            for a in unreal.EditorAssetLibrary.list_assets(d, recursive=True):
                unreal.EditorAssetLibrary.delete_asset(a.split(".")[0])
            ok = not unreal.EditorAssetLibrary.list_assets(d, recursive=True)
        print("[kwvfx] delete scratch:", ok)
