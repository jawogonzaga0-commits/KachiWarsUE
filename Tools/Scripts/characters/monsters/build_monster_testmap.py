"""Test map /Game/KachiWars/Characters/Test/L_MonsterTest: the 4 PC-hardware monsters in a row per clip
(Idle, Walk, Attack, Laser, Death), each turned by the same -90 yaw the game uses, so a correct model faces +X,
toward the camera. Shot: kw_run.ps1 shot /Game/KachiWars/Characters/Test/L_MonsterTest <png> (the map has its own camera)
Usage: kw_run.ps1 py build_monster_testmap.py"""
import unreal

ROOT = '/Game/KachiWars/Characters/Monsters'
LEVEL = '/Game/KachiWars/Characters/Test/L_MonsterTest'
MONSTERS = ['RamChomper', 'CpuSpider', 'SsdScorpion', 'GpuTitan']
CLIPS = [('Idle', 0.5, True), ('Walk', 0.3, True), ('Attack', 0.55, False), ('Laser', 0.8, False), ('Death', 1.75, False)]
GAME_YAW = -90.0
EAS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LES = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

import os
# The headless editor can keep the file of a deleted level, so remove the .umap itself before making it again.
if unreal.EditorAssetLibrary.does_asset_exist(LEVEL):
    unreal.EditorAssetLibrary.delete_asset(LEVEL)
UMAP = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'Content', 'KachiWars', 'Characters', 'Test', 'L_MonsterTest.umap'))
if os.path.exists(UMAP):
    os.remove(UMAP)
    unreal.AssetRegistryHelpers.get_asset_registry().scan_files_synchronous([UMAP], True)
assert LES.new_level(LEVEL), 'new_level failed'

def spawn(cls, loc, yaw=0.0, pitch=0.0):
    return EAS.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(roll=0, pitch=pitch, yaw=yaw))

floor = spawn(unreal.StaticMeshActor, (0, 0, 0))
floor.static_mesh_component.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Plane'))
floor.set_actor_scale3d(unreal.Vector(60, 60, 1))
floor.static_mesh_component.set_material(0, unreal.load_asset('/Engine/EngineMaterials/WorldGridMaterial'))
sun = spawn(unreal.DirectionalLight, (0, 0, 800), yaw=150, pitch=-45)
sun.light_component.set_editor_property('intensity', 7.0)
sun.light_component.set_editor_property('atmosphere_sun_light', True)
spawn(unreal.SkyAtmosphere, (0, 0, 0))
sky = spawn(unreal.SkyLight, (0, 0, 300))
sky.light_component.set_editor_property('real_time_capture', True)
pp = spawn(unreal.PostProcessVolume, (0, 0, 0))
pp.set_editor_property('unbound', True)
s = pp.get_editor_property('settings')
s.set_editor_property('override_auto_exposure_method', True); s.set_editor_property('auto_exposure_method', unreal.AutoExposureMethod.AEM_MANUAL)
s.set_editor_property('override_auto_exposure_bias', True); s.set_editor_property('auto_exposure_bias', 10.5)
pp.set_editor_property('settings', s)
spawn(unreal.PlayerStart, (0, 9000, 120))
# fixed shot camera: takes the view for player 0 on start (the default pawn would otherwise keep it)
cam = spawn(unreal.CameraActor, (1100, 0, 700), yaw=180, pitch=-28)
cam.set_editor_property('auto_activate_for_player', unreal.AutoReceiveInput.PLAYER0)
unreal.EditorLevelLibrary.get_editor_world().get_world_settings().set_editor_property('default_game_mode', unreal.GameModeBase)

# rows go back along -X (one row per clip), monsters spread along Y
for r, (clip, pos, loop) in enumerate(CLIPS):
    for c, m in enumerate(MONSTERS):
        a = spawn(unreal.SkeletalMeshActor, (-r * 450.0, (c - 1.5) * 420.0, 0), yaw=GAME_YAW)
        comp = a.skeletal_mesh_component
        mesh = unreal.load_asset(f'{ROOT}/{m}/SKM_{m}')
        comp.set_skeletal_mesh_asset(mesh) if hasattr(comp, 'set_skeletal_mesh_asset') else comp.set_editor_property('skeletal_mesh_asset', mesh)
        comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        d = unreal.SingleAnimationPlayData()
        d.set_editor_property('anim_to_play', unreal.load_asset(f'{ROOT}/{m}/Anims/A_{m}_{clip}'))
        d.set_editor_property('saved_position', pos); d.set_editor_property('saved_play_rate', 1.0)
        d.set_editor_property('saved_looping', loop); d.set_editor_property('saved_playing', loop)
        comp.set_editor_property('animation_data', d)
        if m == 'GpuTitan':
            a.set_actor_scale3d(unreal.Vector(0.55, 0.55, 0.55))
        a.set_actor_label(f'{m}_{clip}')
n = sum(1 for x in EAS.get_all_level_actors() if isinstance(x, unreal.SkeletalMeshActor) and x.skeletal_mesh_component.get_skeletal_mesh_asset())
print('KWMONTEST meshes', n)
LES.save_current_level()
print('KWMONTEST DONE')
