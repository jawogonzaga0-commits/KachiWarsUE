# Shared helpers for the Kachi test maps (headless editor). Lit stage like L_KachiTest, plain GameModeBase (no match).
import unreal

eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(*a):
    print("KW", *a)


def fresh_level(path):
    if eal.does_asset_exist(path):
        les.load_level(path)
        for a in eas.get_all_level_actors():
            if not isinstance(a, unreal.WorldSettings):
                eas.destroy_actor(a)
    else:
        les.new_level(path)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", unreal.GameModeBase)
    return world


def spawn(cls, loc=(0, 0, 0), rot=(0, 0, 0)):
    """rot = (roll, pitch, yaw)"""
    return eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(roll=rot[0], pitch=rot[1], yaw=rot[2]))


def stage(floor_scale=60, expo=1.3, dark=False):
    floor = spawn(unreal.StaticMeshActor, (0, 0, 0))
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Game/LevelPrototyping/Meshes/SM_Plane"))
    floor.set_actor_scale3d(unreal.Vector(floor_scale, floor_scale, 1))
    floor.static_mesh_component.set_material(0, unreal.load_asset("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray"))
    sun = spawn(unreal.DirectionalLight, (0, 0, 800), (0, -42, -60))
    sun.light_component.set_editor_property("intensity", 2.5 if dark else 6.0)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
    sky = spawn(unreal.SkyLight, (0, 0, 300))
    sky.light_component.set_editor_property("real_time_capture", True)
    spawn(unreal.SkyAtmosphere)
    spawn(unreal.ExponentialHeightFog, (0, 0, -100))
    pp = spawn(unreal.PostProcessVolume)
    pp.set_editor_property("unbound", True)
    s = pp.get_editor_property("settings")
    for k, v in (("auto_exposure_min_brightness", expo), ("auto_exposure_max_brightness", expo), ("auto_exposure_bias", 0.0)):
        s.set_editor_property("override_" + k, True)
        s.set_editor_property(k, v)
    s.set_editor_property("override_motion_blur_amount", True)
    s.set_editor_property("motion_blur_amount", 0.0)
    pp.set_editor_property("settings", s)
    spawn(unreal.PlayerStart, (0, 20000, 100))   # default pawn far away from every test camera
    return floor


def key_light(loc, rot, intensity=4.0, size=300.0, radius=2500.0):
    key = spawn(unreal.RectLight, loc, rot)
    key.light_component.set_editor_property("intensity", intensity)
    key.light_component.set_editor_property("source_width", size)
    key.light_component.set_editor_property("source_height", size)
    key.light_component.set_editor_property("attenuation_radius", radius)
    return key


def label(text, loc, size=18.0, color=(20, 20, 20), yaw=90):
    tr = spawn(unreal.TextRenderActor, loc, (0, 0, yaw))
    tr.text_render.set_editor_property("text", text)
    tr.text_render.set_editor_property("world_size", size)
    tr.text_render.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
    tr.text_render.set_editor_property("text_render_color", unreal.Color(color[0], color[1], color[2], 255))
    return tr


def showcase(class_id, loc, yaw=0.0, height=266.0, team=(0.62, 0.008, 0.01), gear=True, speed=0.0, offset=(1500, 0, 0),
             pose_anim=None, pose_time=-1.0):
    cls = unreal.load_class(None, "/Script/KachiWars.KWClassShowcaseCharacter")
    a = spawn(cls, (loc[0], loc[1], loc[2] + height * 0.5 + 2), (0, 0, yaw))
    a.set_editor_property("class_id", class_id)
    a.set_editor_property("team_color", unreal.LinearColor(team[0], team[1], team[2], 1.0))
    a.set_editor_property("height_cm", height)
    a.set_editor_property("equip_gear", gear)
    a.set_editor_property("patrol_speed", speed)
    a.set_editor_property("patrol_offset", unreal.Vector(*offset))
    if pose_anim:
        a.set_editor_property("pose_anim", unreal.load_asset(pose_anim))
        a.set_editor_property("pose_time", pose_time)
    a.set_actor_label("KW_%s_%s" % (class_id, int(loc[0])))
    return a


def save():
    log("save level", les.save_current_level())
