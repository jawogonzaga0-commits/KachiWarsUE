"""Lists the notifies, sections' slots and source clips of the montages and the samples of the walk blend space (read only)."""
import unreal
K='/Game/KachiWars/Characters/Kachi'; AL=unreal.AnimationLibrary
for p in sorted(unreal.EditorAssetLibrary.list_assets(K+'/Montages', recursive=False)):
    m=unreal.load_asset(p)
    if not isinstance(m, unreal.AnimMontage): continue
    ev=[(str(AL.get_anim_notify_event_trigger_time(e))[:5], e.get_editor_property('notify').get_class().get_name() if e.get_editor_property('notify') else '-', str(e.get_editor_property('notify_name'))) for e in AL.get_animation_notify_events(m)]
    print('MO', m.get_name(), round(m.get_play_length(),3), 'auto', m.get_editor_property('enable_auto_blend_out'), ev, [str(x) for x in unreal.AnimationLibrary.get_montage_slot_names(m)])
b=unreal.load_asset(K+'/Anims/Retargeted/BS_Idle_Walk_Run')
print('BS', [(p.get_editor_property('display_name'),p.get_editor_property('min'),p.get_editor_property('max'),p.get_editor_property('grid_num')) for p in b.get_editor_property('blend_parameters')])
for s in b.get_editor_property('sample_data'): print('BS', s.get_editor_property('animation').get_name(), s.get_editor_property('sample_value'))
abp=unreal.load_asset(K+'/ABP_Kachi')
for g in unreal.BlueprintEditorLibrary.list_graphs(abp):
    for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_all_nodes(): print('ABP', g.get_name(), n.get_class().get_name())
sk=unreal.load_asset(K+'/SKM_Kachi'); print('BONES', [str(sk.get_socket_by_index(i).socket_name) for i in range(sk.num_sockets())], sk.get_bounds())
lib=unreal.load_asset(K+'/Classes/SKM_Kachi_kachi'); print('CLASS', lib.get_bounds())
