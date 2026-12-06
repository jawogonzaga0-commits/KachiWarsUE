"""Kachi Wars VFX — author all Niagara systems (Contracts §5 slice set) with Epic's NiagaraToolsets.

Run:  kw_run.ps1 py <this file> [-ScriptArgs "NS_HitImpact NS_GroundSmash"]   (no args = all systems)
Each system is deleted and rebuilt from scratch (idempotent). For every one-shot system a looping
test copy /Game/KachiWars/VFX/Test/<name>_TL is made too (duplicate with every emitter's Loop Behavior
= Infinite) so the test map shows it at any time. Requires build_assets.py to have run first.
Recipes: build_systems_common.py (helpers + first systems) and systems_more.py (the rest).
"""
import os
import sys
import traceback

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib
for _m in ("kwfx", "kwfx_emit", "build_systems_common", "systems_more"):
    if _m in sys.modules:
        importlib.reload(sys.modules[_m])
from build_systems_common import *
import systems_more  # noqa: F401  (registers the remaining systems)
import unreal

# ------------------------------------------------------------------ driver
def user_defaults(spec):
    out = []
    for u in spec["user"]:
        if u == "Color":
            out.append(("User.Color", COL(*spec["color"], 1.0)))
        elif u == "Scale":
            out.append(("User.Scale", F(1.0)))
        elif u == "Radius":
            out.append(("User.Radius", F(spec["radius"])))
        elif u == "Target":
            out.append(("User.Target", V3(0, 0, 0)))
        elif u == "Duration":
            out.append(("User.Duration", F(spec["duration"])))
    return out


def check(s, sname):
    st = s.compile_state()
    ok = isinstance(st, dict) and not st.get("returnValue", {}).get("bHasErrors", True)
    if not ok:
        msgs = []
        try:
            for sc in st["returnValue"]["scripts"]:
                for ev in sc.get("compileEvents", []):
                    msgs.append(f"{sc['emitterName']}/{sc['scriptName']}: {ev.get('message', '')[:300]}")
        except Exception:
            msgs.append(str(st)[:1500])
        print(f"[kwvfx] COMPILE ERRORS {sname}: " + " | ".join(msgs[:20]))
    else:
        print(f"[kwvfx] built {sname} ok")
    return ok


def build(name, folder=ROOT, asset_name=None, save=True):
    spec = SYSTEMS[name]
    s = System.create(folder, asset_name or name)
    s.user_vars(user_defaults(spec))
    spec["fn"](s, spec["cycle"], spec["looping"])
    b = spec["bounds"]
    s.system_data({"bFixedBounds": True,
                   "FixedBounds": {"min": {"x": -b[0], "y": -b[1], "z": -200}, "max": {"x": b[0], "y": b[1], "z": b[2]}, "isValid": True},
                   "MaxPoolSize": 16})
    if not save:
        return s
    s.save()
    return check(s, name)


TEST_MODE = "delay"   # "delay" (default) or "loop"
TEST_DELAY = 1.0


def build_test_loop(name):
    """Test-map copy of a one-shot system: either delayed start (default) or Loop Behavior = Infinite."""
    # Rebuilt from the recipe IN PLACE (System.create empties an existing asset): deleting + duplicating fails while
    # the test map references the copy, which used to leave stale test copies behind.
    s = build(name, folder=TEST, asset_name=f"{name}_TL", save=False)
    for em in s.summary()["emitters"]:
        n = em["emitterName"]
        if TEST_MODE == "loop":
            s.set_enum(n, "EmitterUpdateScript", "EmitterState", "Loop Behavior", "Infinite")
        else:  # delayed one-shot: starts TEST_DELAY s after BeginPlay so shots at -Seconds (delay + t) show time t
            s.set(n, "EmitterUpdateScript", "EmitterState", "UseLoopDelay", B(True))
            s.set(n, "EmitterUpdateScript", "EmitterState", "Loop Delay", F(TEST_DELAY))
    s.save()
    return check(s, name + "_TL")


def main():
    global TEST_MODE
    args = [a for a in sys.argv[1:] if a.startswith("NS_")]
    if "--testloop" in sys.argv[1:]:
        TEST_MODE = "loop"
    only_test = "--testonly" in sys.argv[1:]
    names = args or list(SYSTEMS.keys())
    for d in (ROOT, TEST):
        if not unreal.EditorAssetLibrary.does_directory_exist(d):
            unreal.EditorAssetLibrary.make_directory(d)
    results = {}
    for n in names:
        try:
            results[n] = True if only_test else build(n)
            if not SYSTEMS[n]["looping"]:
                build_test_loop(n)
        except Exception as e:
            results[n] = False
            print(f"[kwvfx] FAILED {n}: {e}")
            traceback.print_exc()
    print("[kwvfx] SUMMARY", {k: ("ok" if v else "FAIL") for k, v in results.items()})


main()
