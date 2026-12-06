"""Debug: why NS_CoreExplosion_TL renders nothing in game. Dumps system data + emitter state for comparison."""
import os, sys, json
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from kwfx import *
import unreal
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "dump")
os.makedirs(OUT, exist_ok=True)
KEYS = ("bFixedBounds", "FixedBounds", "EffectType", "WarmupTime", "MaxPoolSize", "bOverrideScalabilitySettings",
        "SystemScalabilityOverrides", "Platforms")
for p in ["/Game/KachiWars/VFX/Test/NS_CoreExplosion_TL", "/Game/KachiWars/VFX/NS_CoreExplosion",
          "/Game/KachiWars/VFX/Test/NS_MeteorCrash_TL"]:
    s = System(p)
    summ = s.summary()
    sysd = json.loads(tool("GetSystemData", system=ref(s.path))["propertyValues"])
    print("[dbg]", p, {k: sysd.get(k) for k in KEYS})
    print("[dbg]   emitters", [(e["emitterName"], e["bEnabled"], e["simTarget"]) for e in summ.get("emitters", [])])
    d = {"summary": summ, "system": sysd, "emitters": {}}
    for em in summ.get("emitters", [])[:3]:
        en = em["emitterName"]
        ed = json.loads(tool("GetEmitterData", emitterRef=sref(s.path, en))["propertyValues"])
        d["emitters"][en] = {"emitter": ed, "topo": s.topology(en)}
        print("[dbg]   emitter", en, {k: ed.get(k) for k in ("Platforms", "ScalabilityOverrides", "bLocalSpace", "SimTarget", "CalculateBoundsMode", "FixedBounds")})
    st = s.compile_state()
    print("[dbg]   compile", json.dumps(st)[:600] if st else st)
    with open(os.path.join(OUT, "core_" + p.split("/")[-1] + ".json"), "w") as f:
        json.dump(d, f, indent=1)
