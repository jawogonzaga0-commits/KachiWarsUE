"""Debug helper: builds nav for L_Arena in the commandlet and prints an ASCII walkability map (1 char = 2 m x 2.5 m)."""
import unreal
unreal.get_default_object(unreal.NavigationSystemV1).set_editor_property('wait_for_async_loading_before_building_navigation_automatically', False)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level('/Game/KachiWars/Maps/L_Arena')
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
import sys
eas0 = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if 'unhide' in sys.argv:
    for a in eas0.get_all_level_actors():
        if a.get_actor_label().startswith('Block_'):
            a.set_actor_hidden_in_game(False)
    print('KWARENA unhid blockers')
unreal.SystemLibrary.execute_console_command(world, 'RebuildNavigation')
for zi in range(-16, 17):
    z = zi * 2.5
    row = ''
    for xi in range(-28, 29):
        x = xi * 2.0
        l = unreal.Vector(x * 100, z * 100, 40)
        p = unreal.NavigationSystemV1.project_point_to_navigation(world, l, None, None, unreal.Vector(20, 20, 120))
        if isinstance(p, unreal.Vector) and abs(p.x - l.x) < 25 and abs(p.y - l.y) < 25:
            row += '#' if p.z > 10 else '.'
        else:
            row += ' '
    print('KWARENA NAV %6.1f |%s|' % (z, row))
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for a in eas.get_all_level_actors():
    lab = a.get_actor_label()
    if lab.startswith('Block_Wall_North') or lab.startswith('Block_Corner') or lab.startswith('Block_Turret_Red_1'):
        o, e = a.get_actor_bounds(False)
        c = a.static_mesh_component
        print('KWARENA BLK', lab, o, e, c.get_collision_profile_name(), c.get_editor_property('can_ever_affect_navigation'), c.get_collision_enabled())
for (x, z) in ((0, -37.5), (0, -36.0), (-52, -37.5), (-31.8, -9.4), (-30, -9.4), (0, -34)):
    l = unreal.Vector(x * 100, z * 100, 40)
    p = unreal.NavigationSystemV1.project_point_to_navigation(world, l, None, None, unreal.Vector(20, 20, 120))
    print('KWARENA PROJ', x, z, p)
