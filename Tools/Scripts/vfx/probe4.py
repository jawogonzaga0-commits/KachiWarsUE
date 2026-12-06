import sys, os, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kwfx import *

OUT = r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Saved\vfx_probe"
d = {}
for e in ["/Niagara/Enums/ENiagara_EmitterStateOptions", "/Niagara/Enums/ENiagaraEmitterLifeCycleMode"]:
    d[e] = enum_info(e)
open(os.path.join(OUT, "enums.json"), "w").write(json.dumps(d, indent=1))
s = System("/Game/KachiWars/VFX/Scratch/NS_Probe3")
open(os.path.join(OUT, "probe3_vals.json"), "w").write(json.dumps(tool("GetEmitterInputValues", emitterRef=sref(s.path, "E")), indent=1))
