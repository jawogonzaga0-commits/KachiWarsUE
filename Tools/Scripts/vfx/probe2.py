"""Probe 2: create a scratch system via the Niagara toolset and dump topology (diagnostic)."""
import json, os
import unreal

OUT = r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Saved\vfx_probe"
R = unreal.ToolsetRegistry
TS = "NiagaraToolsets.NiagaraToolset_System"


def tool(name, **kw):
    res = R.execute_tool(TS, name, json.dumps(kw))
    print(name, "complete:", res.is_complete)
    err = res.error
    if err:
        print("  ERROR:", err)
        return None
    v = res.value
    try:
        return json.loads(v)
    except Exception:
        return v


def ref(p):
    return {"refPath": p}


SYS_DIR = "/Game/KachiWars/VFX/Scratch"
name = "NS_Probe"
if unreal.EditorAssetLibrary.does_asset_exist(f"{SYS_DIR}/{name}"):
    unreal.EditorAssetLibrary.delete_asset(f"{SYS_DIR}/{name}")
r = tool("CreateNiagaraSystem", assetName=name, assetPath=SYS_DIR, templateSystem=ref("/Niagara/DefaultAssets/DefaultSystem.DefaultSystem"))
print("create ->", r)
sp = f"{SYS_DIR}/{name}.{name}"
summ = tool("GetSystemSummary", system=ref(sp))
print(json.dumps(summ)[:2000])
for em in ["OmnidirectionalBurst", "SingleLoopingParticle", "UpwardMeshBurst", "Minimal", "StaticBeam", "LocationBasedRibbon"]:
    topo = tool("AddEmitter", system=ref(sp), templateEmitter=ref(f"/Niagara/DefaultAssets/Templates/Emitters/{em}.{em}"), emitterName=em)
    open(os.path.join(OUT, f"topo_{em}.json"), "w").write(json.dumps(topo, indent=1))
    vals = tool("GetEmitterInputValues", emitterRef={"system": ref(sp), "emitterName": em, "scriptName": "", "moduleName": "", "rendererIndex": -1, "inputNameStack": []})
    open(os.path.join(OUT, f"vals_{em}.json"), "w").write(json.dumps(vals, indent=1))
    for i in range(3):
        rd = tool("GetRendererData", rendererRef={"system": ref(sp), "emitterName": em, "scriptName": "", "moduleName": "", "rendererIndex": i, "inputNameStack": []})
        if rd is None:
            break
        open(os.path.join(OUT, f"rend_{em}_{i}.json"), "w").write(json.dumps(rd, indent=1))
    ed = tool("GetEmitterData", emitterRef={"system": ref(sp), "emitterName": em, "scriptName": "", "moduleName": "", "rendererIndex": -1, "inputNameStack": []})
    open(os.path.join(OUT, f"emdata_{em}.json"), "w").write(json.dumps(ed, indent=1))
sd = tool("GetSystemData", system=ref(sp))
open(os.path.join(OUT, "sysdata.json"), "w").write(json.dumps(sd, indent=1))
for n, a in [("GetSystemSchema", {}), ("GetEmitterSchema", {})]:
    s = tool(n, **a)
    open(os.path.join(OUT, n + ".json"), "w").write(json.dumps(s, indent=1))
for rc in ["NiagaraSpriteRendererProperties", "NiagaraMeshRendererProperties", "NiagaraRibbonRendererProperties", "NiagaraLightRendererProperties", "NiagaraDecalRendererProperties"]:
    s = tool("GetRendererSchema", rendererClass=ref(f"/Script/Niagara.{rc}"))
    open(os.path.join(OUT, f"rschema_{rc}.json"), "w").write(json.dumps(s, indent=1))
unreal.EditorAssetLibrary.save_asset(sp)
print("done")
