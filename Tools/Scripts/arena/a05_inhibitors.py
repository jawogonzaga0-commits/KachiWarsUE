# Swaps the two Classic Coliseum base cores for the Skybridge crystal inhibitor (crystal + gold dais).
# Run after a04_build_level.py (safe to run again):  Tools/kw_run.ps1 py <this file>
import unreal

LEVEL = '/Game/KachiWars/Maps/L_Arena'
MESH = '/Game/KachiWars/ArenaSkybridge/Meshes/'
MATS = '/Game/KachiWars/ArenaSkybridge/Materials/Instances/'

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not les.load_level(LEVEL):
    raise RuntimeError('cannot load ' + LEVEL)
actors = {a.get_actor_label(): a for a in eas.get_all_level_actors()}


def load(path):
    asset = unreal.load_asset(path)
    if asset is None:
        raise RuntimeError('missing asset: ' + path)
    return asset


def dress(actor, mesh, mats):
    c = actor.static_mesh_component
    c.set_static_mesh(load(MESH + mesh))
    c.set_editor_property('override_materials', [])
    for slot, mat in mats.items():
        c.set_material_by_name(slot, load(MATS + mat))
    c.set_editor_property('cast_shadow', True)
    c.set_collision_profile_name('NoCollision')
    c.set_editor_property('can_ever_affect_navigation', False)


for team, gold, glow in (('Red', 'MI_KW_SkyHull_CopperGold', 'MI_KW_SkyGlow_Red'), ('Blue', 'MI_KW_SkyHull_Gold', 'MI_KW_SkyGlow_Cyan')):
    base = actors['Base_Core_' + team]
    base.set_actor_scale3d(unreal.Vector(0.85, 0.85, 0.85))  # pedestal as wide as Block_Core_* (navmesh unchanged)
    dress(base, 'SM_KW_SkyNexusDais', {'Gold': gold, 'TeamGlow': glow})
    label = 'Base_InhibitorCrystal_' + team
    crystal = actors.get(label)
    if crystal is None:
        rot = base.get_actor_rotation()
        crystal = eas.spawn_actor_from_class(unreal.StaticMeshActor, base.get_actor_location(), unreal.Rotator(roll=0.0, pitch=0.0, yaw=rot.yaw + 12.0))
        crystal.set_actor_label(label)
        crystal.set_folder_path(base.get_folder_path())
        crystal.static_mesh_component.set_editor_property('mobility', unreal.ComponentMobility.STATIC)
    crystal.set_actor_scale3d(unreal.Vector(0.8, 0.8, 0.8))
    dress(crystal, 'SM_KW_SkyCrystalCluster', {'Crystal': 'MI_KW_SkyCrystal_' + team})
    print('INHIBITOR', team, base.get_actor_location(), base.get_actor_scale3d())

if not les.save_current_level():
    raise RuntimeError('save failed')
print('INHIBITORS_DONE')
