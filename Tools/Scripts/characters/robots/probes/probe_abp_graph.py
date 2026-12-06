import unreal
abp = unreal.load_asset('/Game/KachiWars/Characters/GpuMonster/ABP_GpuMonster')
BEL = unreal.BlueprintEditorLibrary
for g in BEL.list_graphs(abp):
    ed = unreal.BlueprintGraphEditor.get_graph_editor(g)
    print('PROBE GRAPH', g.get_name(), g.get_class().get_name())
    for n in ed.list_all_nodes():
        links = []
        for p in n.list_all_pins():
            for c in p.list_connected_pins():
                links.append(f"{p.get_pin_name()}->{str(c.get_owning_node().get_node_title()).replace(chr(10),' ')}.{c.get_pin_name()}")
        print('PROBE   ', n.get_class().get_name(), '|', str(n.get_node_title()).replace('\n', ' '), '|', links)
