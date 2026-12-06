"""Blender (headless) prep of the web build's perimeter models for Unreal.
Joins every node of wall_modern_tech / corner_modern_neon / prop_tech_pylon into ONE mesh object
(material slots preserved: TechSlate, PCWorthNavy, NeonCyan, PCWorthRed, TechTrim), adds a small
weighted bevel so the boxy modules catch light, and exports a single-mesh GLB per model to
Tools/Scripts/arena/source_models/. Re-runnable.
Run: blender.exe -b --factory-startup --python-exit-code 1 -P blender_prep_models.py
"""
import bpy, os, sys
SRC = r"C:\Users\My PC\Documents\Simso Project\PCWorthMobaArena\public\assets\models"
DST = os.path.join(os.path.dirname(os.path.abspath(__file__)), "source_models")
os.makedirs(DST, exist_ok=True)

for name in ["wall_modern_tech", "corner_modern_neon", "prop_tech_pylon"]:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, name + ".glb"))
    meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    # apply transforms of all parts, then join
    bpy.ops.object.select_all(action='DESELECT')
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    # clear parents keeping transforms
    bpy.ops.object.parent_clear(type='CLEAR_KEEP_TRANSFORM')
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = name
    # remove empties
    for o in list(bpy.context.scene.objects):
        if o.type != 'MESH':
            bpy.data.objects.remove(o, do_unlink=True)
    # merge-by-distance and bevel (weighted normals keep flat faces flat)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.remove_doubles(threshold=0.0005)
    bpy.ops.object.mode_set(mode='OBJECT')
    bev = obj.modifiers.new("Bevel", 'BEVEL')
    bev.width = 0.018
    bev.segments = 2
    bev.limit_method = 'ANGLE'
    bev.angle_limit = 0.6
    bev.harden_normals = True
    try:
        obj.data.use_auto_smooth = True
    except AttributeError:
        pass
    wn = obj.modifiers.new("WN", 'WEIGHTED_NORMAL')
    wn.keep_sharp = True
    bpy.ops.object.modifier_apply(modifier="Bevel")
    bpy.ops.object.modifier_apply(modifier="WN")
    # smart UVs for detail texturing
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=1.15, island_margin=0.01)
    bpy.ops.object.mode_set(mode='OBJECT')
    mins = [min(v.co[i] for v in obj.data.vertices) for i in range(3)]
    maxs = [max(v.co[i] for v in obj.data.vertices) for i in range(3)]
    print("PREP", name, "verts", len(obj.data.vertices), "mats", [m.name for m in obj.data.materials], "bounds", [round(a, 3) for a in mins], [round(a, 3) for a in maxs])
    out = os.path.join(DST, name + ".glb")
    bpy.ops.export_scene.gltf(filepath=out, export_format='GLB', use_selection=False, export_apply=True, export_yup=True)
    print("PREP wrote", out)
