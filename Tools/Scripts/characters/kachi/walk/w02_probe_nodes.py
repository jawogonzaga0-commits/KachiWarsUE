# Probe: which K2 node type ids exist in ABP_Kachi's EventGraph for the scale-aware speed fix (read-only, no save).
import unreal
from editor_toolset.toolsets.blueprint import BlueprintTools, _BlueprintCache
abp = unreal.load_asset("/Game/KachiWars/Characters/Kachi/ABP_Kachi")
eg = [g for g in unreal.BlueprintEditorLibrary.list_graphs(abp) if g.get_name() == "EventGraph"][0]
cache = _BlueprintCache.get(eg)
allids = [n for nodes in cache.values() for n in nodes]
print("KW total node types", len(allids))
for key in ("owningcomponent", "componentscale", "divide", "breakvector", "break vector", "float / float", "getvelocity", "fintertop", "finterp", "max (float)", "maxfloat", "multiply", "getworlddeltaseconds", "deltatime"):
    hits = [n for n in allids if key in n.lower().replace(" ", "") or key in n.lower()]
    print("KW", key, hits[:12])
ag = [g for g in unreal.BlueprintEditorLibrary.list_graphs(abp) if g.get_name() == "AnimGraph"][0]
try:
    c2 = _BlueprintCache.get(ag)
    ids2 = [n for nodes in c2.values() for n in nodes]
    print("KW animgraph types", len(ids2))
    for key in ("speed", "warp", "stride", "inertial", "blendspace", "sequence", "slot", "layered", "dynamics", "rigid", "leg"):
        print("KW AG", key, [n for n in ids2 if key in n.lower()][:15])
except Exception as e:
    print("KW animgraph cache err", e)
