import unreal
abp = unreal.load_asset("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed")
g = unreal.BlueprintEditorLibrary.find_graph(abp, "AnimGraph")
try:
    nodes = g.get_editor_property("nodes")
    for n in nodes: print("KWPROBE node", n.get_class().get_name(), n.get_name())
except Exception as e:
    print("KWPROBE err", e)
