import os, sys, json
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from kwfx import *
import unreal
for n in ["NS_Recall_Loop", "NS_RuneHaste_Loop", "NS_RuneDoubleDamage_Loop"]:
    s = System(f"/Game/KachiWars/VFX/{n}")
    summ = s.summary()
    print("[probe]", n, json.dumps(summ)[:3000])
    st = s.compile_state()
    print("[probe] compile", n, json.dumps(st)[:1500])
    for em in summ.get("emitters", [])[:2]:
        print("[probe] topo", em["emitterName"], json.dumps(s.topology(em["emitterName"]))[:3000])
