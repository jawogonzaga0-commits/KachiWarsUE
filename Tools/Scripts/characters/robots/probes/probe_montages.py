import unreal
for r in ('MinionRobot', 'GpuMonster'):
    for an in ('Attack', 'Death', 'HitReact'):
        m = unreal.load_asset(f'/Game/KachiWars/Characters/{r}/AM_{r}_{an}')
        ev = unreal.AnimationLibrary.get_animation_notify_events(m)
        out = []
        for e in ev:
            n = e.get_editor_property('notify')
            try: nm = str(n.get_editor_property('notify_name'))
            except Exception: nm = n.get_class().get_name() if n else None
            out.append((nm, round(unreal.AnimationLibrary.get_animation_notify_event_trigger_time(m, e) if hasattr(unreal.AnimationLibrary,'get_animation_notify_event_trigger_time') else -1, 3)))
        slots = [str(t.get_editor_property('slot_name')) for t in m.get_editor_property('slot_anim_tracks')]
        print('PROBE', r, an, 'len', round(m.get_play_length(), 3), 'slots', slots, 'notifies', out,
              'autoBlendOut', m.get_editor_property('enable_auto_blend_out'))
    mesh = unreal.load_asset(f'/Game/KachiWars/Characters/{r}/SKM_{r}')
    sk = mesh.get_editor_property('skeleton')
    print('PROBE', r, 'bounds', mesh.get_bounds().box_extent, mesh.get_bounds().origin, 'phys', mesh.get_editor_property('physics_asset'))
