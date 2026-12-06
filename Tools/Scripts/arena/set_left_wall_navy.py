"""Create MI_KW_Holo_Navy (rich PC Worth navy blue wall backdrop) and assign it to SideBay_Screen_Red
on the left side of /Game/KachiWars/Maps/L_Arena so the dark-background PC WORTH logo pops cleanly.
Run: kw_run.ps1 py Tools/Scripts/arena/set_left_wall_navy.py
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena')
import unreal
from kw_arena_common import *

mel = unreal.MaterialEditingLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

# 1. Create / update MI_KW_Holo_Navy (rich PC Worth navy blue screen over the solid Navy back panel)
parent = unreal.load_asset(MAT + '/M_KW_Holo')
if not parent:
    raise RuntimeError('Missing M_KW_Holo')

mi_path = MI + '/MI_KW_Holo_Navy'
if eal.does_asset_exist(mi_path):
    inst = unreal.load_asset(mi_path)
    mel.clear_all_material_instance_parameters(inst)
else:
    inst = asset_tools.create_asset('MI_KW_Holo_Navy', MI, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())

mel.set_material_instance_parent(inst, parent)
# Deep rich PC Worth navy blue (#0E3C6B linear) with gentle glow + subtle scanlines so white PC & red WORTH pop cleanly
mel.set_material_instance_vector_parameter_value(inst, 'Color', lin('#0E3C6B'))
mel.set_material_instance_scalar_parameter_value(inst, 'Opacity', 0.36)
mel.set_material_instance_scalar_parameter_value(inst, 'Intensity', 5.2)
mel.set_material_instance_scalar_parameter_value(inst, 'ScanAmount', 0.35)
mel.set_material_instance_scalar_parameter_value(inst, 'FresnelAmount', 0.25)
mel.set_material_instance_scalar_parameter_value(inst, 'PulseAmp', 0.08)
mel.update_material_instance(inst)
eal.save_asset(mi_path)
log('saved', mi_path)

# 2. Also create an opaque metallic-navy screen backing (MI_KW_SideBay_Navy) for crisp solid navy readability
metal_parent = unreal.load_asset(MAT + '/M_KW_Metal')
solid_path = MI + '/MI_KW_SideBay_Navy'
if eal.does_asset_exist(solid_path):
    sinst = unreal.load_asset(solid_path)
    mel.clear_all_material_instance_parameters(sinst)
else:
    sinst = asset_tools.create_asset('MI_KW_SideBay_Navy', MI, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
mel.set_material_instance_parent(sinst, metal_parent)
mel.set_material_instance_vector_parameter_value(sinst, 'BaseColor', lin('#0C304A'))
mel.set_material_instance_scalar_parameter_value(sinst, 'Metallic', 0.35)
mel.set_material_instance_scalar_parameter_value(sinst, 'Roughness', 0.42)
mel.set_material_instance_vector_parameter_value(sinst, 'EmissiveColor', lin('#0D375E'))
mel.set_material_instance_scalar_parameter_value(sinst, 'EmissiveStrength', 1.35)
try:
    ov = sinst.get_editor_property('base_property_overrides')
    ov.set_editor_property('override_two_sided', True)
    ov.set_editor_property('two_sided', True)
    sinst.set_editor_property('base_property_overrides', ov)
except Exception as ex:
    log('two_sided override note:', ex)
mel.update_material_instance(sinst)
eal.save_asset(solid_path)
log('saved', solid_path)

# 3. Update SideBay_Screen_Red in L_Arena in place (preserve all other actors/lighting/navmesh)
if not les.load_level(MAP):
    raise RuntimeError('Failed to load ' + MAP)

updated = 0
for act in eas.get_all_level_actors():
    lbl = act.get_actor_label()
    if lbl == 'SideBay_Screen_Red':
        smc = act.static_mesh_component
        # Face +X inward toward the arena (yaw -90) and apply solid rich navy blue wall panel
        rot = act.get_actor_rotation()
        act.set_actor_rotation(unreal.Rotator(roll=rot.roll, pitch=rot.pitch, yaw=-90.0), False)
        smc.set_material_by_name('Holo', sinst)
        updated += 1
        log('updated', lbl, 'to MI_KW_SideBay_Navy (yaw=-90 facing +X inward)')

if updated == 0:
    raise RuntimeError('SideBay_Screen_Red actor not found in ' + MAP)

les.save_current_level()
log('DONE set_left_wall_navy updated=', updated)
