"""Step 5: test map /Game/KachiWars/Characters/Test/L_RobotTest — rows of both robots in different animation frames,
red and blue team tints, lit with sun + sky + fog, 1 m world grid floor. Usage: kw_run.ps1 py build_robot_testmap.py"""
import unreal, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kw_robots_common as C
TEST = '/Game/KachiWars/Characters/Test'
LEVEL = f'{TEST}/L_RobotTest'
EAS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LES = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()

# blue-team test material instances (red is the master default)
blue = {}
for robot in C.ROBOTS:
    p = f'{TEST}/RobotTest_MI_{robot}_Blue'
    C.delete_asset(p)
    parent = unreal.load_asset(f"{C.ROBOTS[robot]['folder']}/Materials/MI_{robot}")
    mi = AT.create_asset(f'RobotTest_MI_{robot}_Blue', TEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, parent)
    MEL.set_material_instance_vector_parameter_value(mi, 'TeamColor', unreal.LinearColor(0.012, 0.27, 0.75, 1))   # #1D8FE1 linear
    MEL.update_material_instance(mi); C.save(p); blue[robot] = mi

C.delete_asset(LEVEL)
LES.new_level(LEVEL)
def spawn(cls, loc, rot=(0, 0, 0)):
    return EAS.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(roll=rot[0], pitch=rot[1], yaw=rot[2]))

floor = spawn(unreal.StaticMeshActor, (0, 0, 0))
floor.static_mesh_component.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Plane'))
floor.set_actor_scale3d(unreal.Vector(60, 60, 1))
grid = unreal.load_asset('/Engine/EngineMaterials/WorldGridMaterial')
if grid: floor.static_mesh_component.set_material(0, grid)
sun = spawn(unreal.DirectionalLight, (0, 0, 800), (0, -42, 135))
sun.light_component.set_editor_property('intensity', 7.0)
sun.light_component.set_editor_property('atmosphere_sun_light', True)
spawn(unreal.SkyAtmosphere, (0, 0, 0))
sky = spawn(unreal.SkyLight, (0, 0, 300))
sky.light_component.set_editor_property('real_time_capture', True)
sky.light_component.set_editor_property('intensity', 1.0)
fog = spawn(unreal.ExponentialHeightFog, (0, 0, 0))
fog.component.set_editor_property('fog_density', 0.005)
pp = spawn(unreal.PostProcessVolume, (0, 0, 0))
pp.set_editor_property('unbound', True)
s = pp.get_editor_property('settings')
s.set_editor_property('override_auto_exposure_method', True); s.set_editor_property('auto_exposure_method', unreal.AutoExposureMethod.AEM_MANUAL)
s.set_editor_property('override_auto_exposure_bias', True); s.set_editor_property('auto_exposure_bias', 10.5)
pp.set_editor_property('settings', s)
# keep the default pawn far away from the shot
spawn(unreal.PlayerStart, (0, 9000, 120))
ws = unreal.EditorLevelLibrary.get_editor_world().get_world_settings()
ws.set_editor_property('default_game_mode', unreal.GameModeBase)

def robot_actor(robot, loc, anim, pos, playing=True, loop=True, team='red', yaw=0.0, rate=1.0):
    cfg = C.ROBOTS[robot]
    a = spawn(unreal.SkeletalMeshActor, loc, (0, 0, yaw))
    comp = a.skeletal_mesh_component
    comp.set_skeletal_mesh_asset(unreal.load_asset(f"{cfg['folder']}/SKM_{robot}")) if hasattr(comp, 'set_skeletal_mesh_asset') else comp.set_editor_property('skeletal_mesh_asset', unreal.load_asset(f"{cfg['folder']}/SKM_{robot}"))
    if anim:
        seq = unreal.load_asset(f"{cfg['folder']}/Anims/A_{robot}_{anim}")
        comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        d = unreal.SingleAnimationPlayData()
        d.set_editor_property('anim_to_play', seq); d.set_editor_property('saved_position', pos)
        d.set_editor_property('saved_play_rate', rate); d.set_editor_property('saved_looping', loop); d.set_editor_property('saved_playing', playing)
        comp.set_editor_property('animation_data', d)
    if team == 'blue':
        comp.set_material(0, blue[robot])
    a.set_actor_label(f'{robot}_{anim}_{team}')
    return a

# Minion row (x = 250), facing +X (toward the camera side)
mrow = [('Idle', 0.7, True, True, 'red'), ('Walk', 0.2, True, True, 'blue'), ('Run', 0.1, True, True, 'red'),
        ('Attack', 0.30, False, False, 'blue'), ('HitReact', 0.07, False, False, 'red'), ('Death', 1.59, False, False, 'blue'),
        ('Attack', 0.16, False, False, 'red')]
for i, (an, pos, playing, loop, team) in enumerate(mrow):
    robot_actor('MinionRobot', (250, -900 + i * 300, 0), an, pos, playing, loop, team)
# GPU row behind (x = -250)
grow = [('Idle', 0.5, True, True, 'blue'), ('Walk', 0.3, True, True, 'red'), ('Run', 0.2, True, True, 'blue'),
        ('Attack', 0.22, False, False, 'red'), ('Attack', 0.32, False, False, 'blue'), ('Death', 1.79, False, False, 'red')]
for i, (an, pos, playing, loop, team) in enumerate(grow):
    robot_actor('GpuMonster', (-250, -1000 + i * 400, 0), an, pos, playing, loop, team)
# ABP row (x = -700): AnimationBlueprint mode, no pawn owner => GroundSpeed 0 => Idle state through the full ABP graph
for i, robot in enumerate(['MinionRobot', 'GpuMonster', 'MinionRobot', 'GpuMonster']):
    cfg = C.ROBOTS[robot]
    a = spawn(unreal.SkeletalMeshActor, (-750, -900 + i * 600, 0), (0, 0, 0))
    comp = a.skeletal_mesh_component
    comp.set_skeletal_mesh_asset(unreal.load_asset(f"{cfg['folder']}/SKM_{robot}"))
    comp.set_animation_mode(unreal.AnimationMode.ANIMATION_BLUEPRINT)
    comp.set_anim_instance_class(unreal.load_asset(f"{cfg['folder']}/ABP_{robot}").generated_class())
    if i >= 2: comp.set_material(0, blue[robot])
    a.set_actor_label(f'{robot}_ABP_{i}')
LES.save_current_level()
C.log('DONE testmap', LEVEL)
