import unreal
cdo = unreal.get_default_object(unreal.NavigationSystemV1)
for n in ('wait_for_async_loading_before_building_navigation_automatically', 'b_wait_for_async_loading_before_building_navigation_automatically'):
    try:
        print('KWARENA before', n, cdo.get_editor_property(n)); cdo.set_editor_property(n, False); print('KWARENA set', n); break
    except Exception as ex:
        print('KWARENA noprop', n, ex)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level('/Game/KachiWars/Maps/L_Arena')
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
print('KWARENA locked', unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world))
unreal.SystemLibrary.execute_console_command(world, 'RebuildNavigation')
p = unreal.NavigationSystemV1.project_point_to_navigation(world, unreal.Vector(-1000, 0, 50), None, None, unreal.Vector(100,100,300))
print('KWARENA project', p)
