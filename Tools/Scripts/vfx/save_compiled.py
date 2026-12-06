"""Kachi Wars VFX — make sure every Niagara system is saved WITH its compiled scripts.

Systems saved while their compile was still in flight are recompiled when the game loads them; in -game such a
load-time compile leaves the system invisible (seen on NS_Recall_Loop / NS_RuneHaste_Loop). This script waits for
each system's compile (toolset GetSystemCompileState waits for in-flight compiles), then re-saves it.
Run:  kw_run.ps1 py <this file> [-ScriptArgs "NS_A NS_B"]   (no args = every NS_* in VFX and VFX/Test)
"""
import os
import sys
import json
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kwfx import System, R, TS, ref
import unreal

EAL = unreal.EditorAssetLibrary


def wait_compiled(s, tries=240):   # up to 60 s; saving while a compile is in flight can crash the editor
    for i in range(tries):
        res = R.execute_tool(TS, "GetSystemCompileState", json.dumps({"system": ref(s.path)}))
        if res.is_complete:
            try:
                v = json.loads(res.value)
                rv = v.get("returnValue", v)
                return not rv.get("bHasErrors", False), rv
            except Exception as e:
                return True, str(e)
        time.sleep(0.25)
    return False, "timeout"


def main():
    want = [a for a in sys.argv[1:] if a.startswith("NS_")]
    paths = []
    for folder in ("/Game/KachiWars/VFX", "/Game/KachiWars/VFX/Test"):
        for a in EAL.list_assets(folder, recursive=False):
            pkg = a.split(".")[0]
            n = pkg.split("/")[-1]
            if not n.startswith("NS_"):
                continue
            base = n[:-3] if n.endswith("_TL") else n
            if want and base not in want:
                continue
            paths.append(pkg)
    for p in paths:
        s = System(p)
        s.summary()  # loads it
        # A structural edit (add + remove a scratch emitter) forces a full graph recompile with a fresh change id.
        # (A plain SetSystemData touch is NOT enough: the game still recompiled those systems on load.)
        s.add_emitter("KWTmpRecompile", "Minimal")
        s.remove_emitter("KWTmpRecompile")
        ok, st = wait_compiled(s)
        s.save()
        print(f"[kwvfx] resaved {p} compiled_ok={ok}")


main()
