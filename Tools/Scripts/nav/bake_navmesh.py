"""Bake the runtime navmesh into the arena maps (not 3-Lane or Tropical, see MAPS) and save each one only if fountain/camp path checks pass.
Re-run after any change to arena geometry, otherwise bots use a stale navmesh (KWGameMode falls back to a runtime
rebuild only when a map has no navmesh tiles at all). Run: kw_run.ps1 py <this file>
"""
import time, unreal
unreal.get_default_object(unreal.NavigationSystemV1).set_editor_property('wait_for_async_loading_before_building_navigation_automatically', False)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
# L_Arena_Tropical is left unbaked on purpose: with a baked navmesh, bots stalled repeatedly about 12-20 m south of the
# centre (kw.TestDefend, 2026-12-20) while the full runtime rebuild had none, so it keeps the 0-tile rebuild fallback.
# L_Arena_3Lane was restored to its pre-bake version on 2026-12-20 at the owner's request; leave it out so a re-bake does
# not overwrite it.
MAPS = ['L_Arena', 'L_Arena_Skybridge']
for m in MAPS:
    path = '/Game/KachiWars/Maps/' + m
    ok = les.load_level(path)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    t0 = time.time()
    unreal.SystemLibrary.execute_console_command(world, 'RebuildNavigation')
    dt = time.time() - t0
    actors = eas.get_all_level_actors()
    tagged = {}
    for a in actors:
        for t in a.tags:
            tagged.setdefault(str(t), a)
    spawns = sorted(k for k in tagged if k.startswith('KW.HeroSpawn.') or k.startswith('KW.Fountain.') or k.startswith('KW.Camp.') or k.startswith('KW.Boss.'))
    red = [k for k in spawns if '.Red' in k][:1]
    pts = red + [k for k in spawns if '.Blue' in k][:1] + [k for k in spawns if k.startswith('KW.Camp.') or k.startswith('KW.Boss.')][:4]
    good = 0; total = 0
    if pts:
        a = tagged[pts[0]].get_actor_location()
        for k in pts[1:]:
            b = tagged[k].get_actor_location()
            p = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, a, b)
            n = len(p.path_points) if p else 0
            plen = p.get_path_length() if p else 0
            total += 1
            fine = bool(p) and n >= 2 and not p.is_partial()
            good += 1 if fine else 0
            print('KWBAKE %s path %s -> %s points=%d len=%.0fm partial=%s' % (m, pts[0], k, n, plen / 100.0, p.is_partial() if p else None))
    navs = [x for x in eas.get_all_level_actors() if isinstance(x, unreal.RecastNavMesh)]
    print('KWBAKE %s loaded=%s build=%.1fs recast=%d paths %d/%d' % (m, ok, dt, len(navs), good, total))
    if ok and total and good == total:
        les.save_current_level()
        print('KWBAKE %s SAVED' % m)
    else:
        print('KWBAKE %s NOT SAVED' % m)
