"""Dump system summary/topology/renderer data to JSON files (debug). Args: NS names."""
import os, sys, json
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from kwfx import *
import unreal
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "dump")
os.makedirs(OUT, exist_ok=True)
for n in [a for a in sys.argv[1:] if a.startswith("NS_")]:
    p = f"/Game/KachiWars/VFX/{n}" if not n.endswith("_TL") else f"/Game/KachiWars/VFX/Test/{n}"
    s = System(p)
    d = {"summary": s.summary(), "system": None, "emitters": {}}
    try:
        d["system"] = json.loads(tool("GetSystemData", system=ref(s.path))["propertyValues"])
    except Exception as e:
        d["system"] = str(e)
    for em in d["summary"].get("emitters", []):
        en = em["emitterName"]
        e = {"topo": s.topology(en)}
        try:
            e["emitter"] = json.loads(tool("GetEmitterData", emitterRef=sref(s.path, en))["propertyValues"])
        except Exception as ex:
            e["emitter"] = str(ex)
        try:
            e["r0"] = s.get_renderer_data(en, 0)
        except Exception as ex:
            e["r0"] = str(ex)
        d["emitters"][en] = e
    with open(os.path.join(OUT, n + ".json"), "w") as f:
        json.dump(d, f, indent=1)
    print("[probe] dumped", n)
