"""Shared config for the Kachi Wars robot pipeline (characters area, robots only)."""
import unreal, os, json, sys

RIG_SRC = r"C:/Users/My PC/Documents/Kachi Wars/UnrealRig/Robots"
ROBOTS = {
    'MinionRobot': {
        'folder': '/Game/KachiWars/Characters/MinionRobot',
        'fbx': RIG_SRC + '/MinionRobot/SK_MinionRobot_unrigged.fbx',
        'json': RIG_SRC + '/MinionRobot/MinionRobot_rig.json',
        'tex': {'BaseColor': RIG_SRC + '/MinionRobot/textures/T_MinionRobot_BaseColor.png',
                'Normal': RIG_SRC + '/MinionRobot/textures/T_MinionRobot_Normal.png',
                'RM': RIG_SRC + '/MinionRobot/textures/T_MinionRobot_RM.png'},
        'move_speed': 415.0,   # cm/s (spec 4.15 m/s)
    },
    'GpuMonster': {
        'folder': '/Game/KachiWars/Characters/GpuMonster',
        'fbx': RIG_SRC + '/GpuMonster/SK_GpuMonster_unrigged.fbx',
        'json': RIG_SRC + '/GpuMonster/GpuMonster_rig.json',
        'tex': {'BaseColor': RIG_SRC + '/GpuMonster/textures/T_GpuMonster_BaseColor.png'},
        'move_speed': 375.0,   # cm/s (spec 3.75 m/s)
    },
}
MASTER_MAT = '/Game/KachiWars/Characters/MinionRobot/Materials/M_KW_RobotMaster'

def log(*a):
    print('KWROBOT', *a)

def asset_exists(p):
    return unreal.EditorAssetLibrary.does_asset_exist(p)

def delete_asset(p):
    if asset_exists(p):
        unreal.EditorAssetLibrary.delete_asset(p)

def save(p):
    unreal.EditorAssetLibrary.save_asset(p, only_if_is_dirty=False)

def load_json(robot):
    with open(ROBOTS[robot]['json']) as f:
        return json.load(f)

PROJECT_CONTENT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'Content'))

def package_file(p):
    """/Game/KachiWars/X/Y -> <project>/Content/KachiWars/X/Y.uasset"""
    return os.path.join(PROJECT_CONTENT, *p.split('.')[0][len('/Game/'):].split('/')) + '.uasset'

def hard_delete(p):
    """Delete an asset of OURS so it can be recreated under the same name. In the headless commandlet the
    editor delete sometimes only force-deletes the in-memory package and leaves the file (e.g. Anim Blueprints),
    so fall back to removing the file and rescanning it."""
    if asset_exists(p):
        unreal.EditorAssetLibrary.delete_asset(p)
    unreal.SystemLibrary.collect_garbage()
    f = package_file(p)
    if os.path.exists(f):
        try:
            os.remove(f)
            log('hard_delete removed file', f)
        except Exception as ex:
            log('hard_delete could not remove', f, ex)
        ar = unreal.AssetRegistryHelpers.get_asset_registry()
        ar.scan_files_synchronous([f], True)
    return not os.path.exists(f)
