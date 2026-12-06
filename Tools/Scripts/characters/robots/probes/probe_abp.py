import unreal, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kw_robots_common as C
sys.path.insert(0, r"C:/Program Files/Epic Games/UE_5.8/Engine/Plugins/Experimental/Toolsets/EditorToolset/Content/Python")
path = '/Game/KachiWars/Characters/Test/RobotProbe_ABP'
C.delete_asset(path)
mesh = unreal.load_asset('/Game/KachiWars/Characters/MinionRobot/SKM_MinionRobot')
fac = unreal.AnimBlueprintFactory()
fac.set_editor_property('target_skeleton', mesh.skeleton)
fac.set_editor_property('parent_class', unreal.AnimInstance)
fac.set_editor_property('preview_skeletal_mesh', mesh)
abp = unreal.AssetToolsHelpers.get_asset_tools().create_asset('RobotProbe_ABP', '/Game/KachiWars/Characters/Test', unreal.AnimBlueprint, fac)
print('PROBE graphs', [g.get_name() for g in unreal.BlueprintEditorLibrary.list_graphs(abp)] if hasattr(unreal.BlueprintEditorLibrary,'list_graphs') else None)
from editor_toolset.toolsets.blueprint import BlueprintTools as BT
for g in BT.list_graphs(abp):
    print('PROBE graph', g.get_name(), g.get_class().get_name())
    ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
    print('PROBE   nodes', [(n.get_class().get_name(), n.get_node_title()) for n in ed.list_all_nodes()])
    for f in ['Blend Space', 'BlendSpace', 'Slot', 'Sequence Player', 'Output', 'Blend Poses', 'Update Animation', 'Pawn Owner', 'Velocity', 'VectorLength', 'Vector Length', 'Is Falling', 'Movement', 'Set Speed', 'Speed']:
        try:
            r = BT.find_node_types(g, f)
            print('PROBE   find', f, r[:15])
        except Exception as ex:
            print('PROBE   find err', f, ex)
