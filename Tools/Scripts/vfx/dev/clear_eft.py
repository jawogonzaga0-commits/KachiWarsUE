"""Debug: clear (or show) the EffectType of the given systems. Args: NS names [--show]"""
import os, sys, json
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from kwfx import *
import unreal
for n in [a for a in sys.argv[1:] if a.startswith("NS_")]:
    s = System(f"/Game/KachiWars/VFX/{n}")
    d = json.loads(tool("GetSystemData", system=ref(s.path))["propertyValues"])
    print("[dbg]", n, "EffectType=", d.get("EffectType"), "keys:", [k for k in d.keys()][:80])
    if "--show" not in sys.argv:
        s.system_data({"EffectType": None})
        s.save()
        d = json.loads(tool("GetSystemData", system=ref(s.path))["propertyValues"])
        print("[dbg] after", n, d.get("EffectType"))
