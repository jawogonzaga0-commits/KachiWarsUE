import unreal
MEL = unreal.MaterialEditingLibrary
for r in ('MinionRobot','GpuMonster'):
    m = unreal.load_asset(f'/Game/KachiWars/Characters/{r}/SKM_{r}')
    mi = m.get_editor_property('materials')[0].get_editor_property('material_interface')
    print('PROBE', r, mi.get_path_name() if mi else None, )
    continue
    for p in ('UseRMTexture','UseNormalTex'):
        print('PROBE   switch', p, MEL.get_material_instance_static_switch_parameter_value(mi, p))
    print('PROBE   tex', MEL.get_material_instance_texture_parameter_value(mi, 'BaseColorTex'))
    sp = mi.get_editor_property('static_parameters') if True else None
    print('PROBE   static', sp)
b = unreal.load_asset('/Game/KachiWars/Characters/Test/RobotTest_MI_MinionRobot_Blue')
print('PROBE blue static', b.get_editor_property('static_parameters'))
