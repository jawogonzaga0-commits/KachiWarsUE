import unreal
AT = unreal.AssetToolsHelpers.get_asset_tools()
mesh = unreal.load_asset('/Game/KachiWars/Characters/MinionRobot/SKM_MinionRobot')
fac = unreal.AnimBlueprintFactory()
fac.set_editor_property('target_skeleton', mesh.skeleton)
fac.set_editor_property('parent_class', unreal.AnimInstance)
if unreal.EditorAssetLibrary.does_asset_exist('/Game/KachiWars/Characters/Test/RobotProbe_ABP'):
    unreal.EditorAssetLibrary.delete_asset('/Game/KachiWars/Characters/Test/RobotProbe_ABP')
abp = AT.create_asset('RobotProbe_ABP', '/Game/KachiWars/Characters/Test', unreal.AnimBlueprint, fac)
for g in unreal.BlueprintEditorLibrary.list_graphs(abp):
    ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
    names = [str(n) for n in ed.list_available_nodes([])]
    print('PROBE', g.get_name(), 'total', len(names))
    keys = ['blend', 'slot', 'sequence', 'pose', 'owning', 'pawnowner', 'update', 'state', 'falling', 'speed', 'montage', 'cache', 'inertial', 'layered', 'velocity']
    sel = [n for n in names if any(k in n.lower().replace(' ', '') for k in keys) and 'Casting' not in n and 'Struct|' not in n]
    for n in sel[:300]: print('PROBE  ', g.get_name(), n)
