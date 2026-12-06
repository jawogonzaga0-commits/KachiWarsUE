# Probe: what ABP_Kachi depends on (retargeted copy of Epic's ABP_Manny_Combat) and its graphs/nodes.
import unreal
def log(*a): print("KW", *a)
ar = unreal.AssetRegistryHelpers.get_asset_registry()
opts = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True)
for p in ("/Game/KachiWars/Characters/Kachi/ABP_Kachi", "/Game/Variant_Combat/Anims/ABP_Manny_Combat"):
    log(p, "deps", [str(d) for d in ar.get_dependencies(p, opts)])
abp = unreal.load_asset("/Game/KachiWars/Characters/Kachi/ABP_Kachi")
try:
    graphs = unreal.BlueprintEditorLibrary.find_event_graph(abp)
    log("event graph", graphs)
except Exception as e:
    log("eg err", e)
for g in ("get_animation_graphs",):
    pass
try:
    log("parent", abp.get_editor_property("parent_class"))
except Exception as e:
    log("parent err", e)
cdo = unreal.get_default_object(abp.generated_class())
props = [p for p in dir(cdo) if not p.startswith("_")]
log("cdo custom props", [p for p in props if p[0].isupper() or "speed" in p.lower() or "fall" in p.lower() or "velocity" in p.lower() or "move" in p.lower()])
