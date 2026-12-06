"""Debug helper: why is nav present inside the north/south wall and corner blockers? Prints traces + nav projections."""
import unreal
unreal.get_default_object(unreal.NavigationSystemV1).set_editor_property('wait_for_async_loading_before_building_navigation_automatically', False)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level('/Game/KachiWars/Maps/L_Arena')
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
unreal.SystemLibrary.execute_console_command(world, 'RebuildNavigation')
for (x, z) in ((0, -37.6), (0, -37.0), (0, -36.8), (5, -37.0), (20, -37.0), (-51.5, -35.5), (-50, -34), (-52.8, 0), (0, -35.0)):
    s = unreal.Vector(x * 100, z * 100, 2000)
    e = unreal.Vector(x * 100, z * 100, -500)
    hits = unreal.SystemLibrary.line_trace_multi(world, s, e, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    hs = []
    for h in hits or []:
        t = h.to_tuple()
        # (blocking_hit, initial_overlap, time, distance, location, impact_point, normal, impact_normal, phys_mat, hit_actor, hit_component, ...)
        act = None
        loc = None
        for v in t:
            if isinstance(v, unreal.Actor):
                act = v.get_actor_label()
            if isinstance(v, unreal.Vector) and loc is None:
                loc = v
        hs.append('%s@%.0f' % (act, loc.z if loc else -1))
    l = unreal.Vector(x * 100, z * 100, 40)
    p = unreal.NavigationSystemV1.project_point_to_navigation(world, l, None, None, unreal.Vector(5, 5, 2000))
    print('KWARENA DBG (%.1f,%.1f) hits=%s nav=%s' % (x, z, hs, p))
