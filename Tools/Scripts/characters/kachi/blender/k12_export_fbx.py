# Export the rigged Kachi (Kachi_rig.blend) to SKM_Kachi.fbx for Unreal.
# Blender scene: metres, Z-up, Kachi faces +Y.  Unreal wants: cm, Z-up, faces +Y like SKM_Manny (left side at +X).
import bpy, os, sys, math, mathutils
sys.path.insert(0, os.path.dirname(__file__))
from kb_common import *
bpy.ops.wm.open_mainfile(filepath=os.path.join(WORK, "Kachi_rig.blend"))
# Work in centimetres for the export so bones carry no 100x scale in Unreal:
# scale everything by 100, apply, and declare 1 Blender unit = 1 cm.
arm = bpy.data.objects["Armature"]
for o in bpy.data.objects:
    o.select_set(o.type in ('ARMATURE', 'MESH'))
bpy.context.view_layer.objects.active = arm
arm.scale = (100, 100, 100)
bpy.context.view_layer.update()
bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
bpy.context.scene.unit_settings.scale_length = 0.01
print("KB arm scale", tuple(arm.scale), "pelvis head", tuple(arm.data.bones["pelvis"].head_local),
      "mesh dims", [tuple(round(x, 1) for x in o.dimensions) for o in bpy.data.objects if o.type == 'MESH'])
out = os.path.join(WORK, "SKM_Kachi.fbx")
bpy.ops.export_scene.fbx(
    filepath=out, use_selection=True, object_types={'ARMATURE', 'MESH'},
    apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', global_scale=1.0,
    axis_forward='Z', axis_up='Y',   # 'Z' => faces +Y in Unreal like SKM_Manny
    use_mesh_modifiers=False, mesh_smooth_type='FACE', use_tspace=False,
    add_leaf_bones=False, primary_bone_axis='Y', secondary_bone_axis='X',
    use_armature_deform_only=False, armature_nodetype='NULL',
    bake_anim=False, path_mode='STRIP', embed_textures=False)
print("KB exported", out)
