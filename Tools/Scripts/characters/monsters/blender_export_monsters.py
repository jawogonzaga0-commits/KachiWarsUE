"""Blender (headless): turn the 4 rigged PC-hardware monster GLBs into Unreal-ready FBX files.

For each Monster_<Kind>.glb it writes SourceArt/Characters/Monsters/<Name>/:
  SKM_<Name>.fbx (mesh + skeleton, rest pose), A_<Name>_<Clip>.fbx per clip, T_<Name>_Base.png.
Clips: Idle, Walk, Attack (GLB Attack1), Laser (GLB Attack3), HitReact (GLB Hit), Death.
Usage: blender -b -P blender_export_monsters.py -- <folder with the GLBs>
"""
import bpy, os, sys

SRC = sys.argv[sys.argv.index("--") + 1]
OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "..", "SourceArt", "Characters", "Monsters"))
MONSTERS = {"CPU_Spider": "CpuSpider", "GPU_Titan": "GpuTitan", "RAM_Chomper": "RamChomper", "SSD_Scorpion": "SsdScorpion"}
CLIPS = {"Idle": "Idle", "Walk": "Walk", "Attack": "Attack1", "Laser": "Attack3", "HitReact": "Hit", "Death": "Death"}

def fbx(path, **kw):
    # The scene is already in centimetres (see to_centimetres), so nothing is scaled on export and the root bone keeps
    # scale 1. Exporting metres with a unit scale put 100x on Bip01's rest pose only, and Unreal then played every
    # animation at 1/100 size, so the monsters were invisible in game.
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False,
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", mesh_smooth_type="FACE",
                             primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL", **kw)


def action_fcurves(act):
    """All F-curves of an action (Blender 5 keeps them in layers / strips / channel bags)."""
    if getattr(act, "fcurves", None):
        return list(act.fcurves)
    out = []
    for layer in getattr(act, "layers", []):
        for strip in layer.strips:
            for bag in getattr(strip, "channelbags", []):
                out.extend(bag.fcurves)
    return out


def to_centimetres(arm, meshes):
    """Scene unit = 1 cm: scale the rig and meshes 100x, apply it, and scale every bone location key to match."""
    bpy.context.scene.unit_settings.system = "METRIC"
    bpy.context.scene.unit_settings.scale_length = 0.01
    for o in [arm] + meshes:
        if o.parent is None:
            o.scale = (o.scale[0] * 100.0, o.scale[1] * 100.0, o.scale[2] * 100.0)
            o.location = (o.location[0] * 100.0, o.location[1] * 100.0, o.location[2] * 100.0)
    bpy.context.view_layer.update()
    bpy.ops.object.select_all(action="DESELECT")
    for o in [arm] + meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    for act in bpy.data.actions:
        for fc in action_fcurves(act):
            if fc.data_path.endswith(".location") or fc.data_path == "location":
                for k in fc.keyframe_points:
                    k.co[1] *= 100.0
                    k.handle_left[1] *= 100.0
                    k.handle_right[1] *= 100.0
                fc.update()

for src_key, name in MONSTERS.items():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.scale_length = 1.0
    bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, f"Monster_{src_key}.glb"))
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    arm.name = "Armature"   # Unreal skips an armature object named Armature and keeps Bip01 as the root bone
    d = os.path.join(OUT, name); os.makedirs(d, exist_ok=True)
    # texture
    for img in bpy.data.images:
        if img.has_data or img.packed_file:
            img.filepath_raw = os.path.join(d, f"T_{name}_Base.png"); img.file_format = "PNG"; img.save(); break
    zs = [(o.matrix_world @ v.co).z for o in meshes for v in o.data.vertices]
    print("KWMON", name, "height_m", round(max(zs) - min(zs), 3), "actions", [a.name for a in bpy.data.actions])
    to_centimetres(arm, meshes)
    zs = [(o.matrix_world @ v.co).z for o in meshes for v in o.data.vertices]
    print("KWMON", name, "height_cm", round(max(zs) - min(zs), 1), "arm scale", tuple(round(v, 3) for v in arm.scale))
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    for o in meshes: o.select_set(True)
    bpy.context.view_layer.objects.active = arm
    arm.animation_data_create(); arm.animation_data.action = None
    for t in list(arm.animation_data.nla_tracks): arm.animation_data.nla_tracks.remove(t)
    fbx(os.path.join(d, f"SKM_{name}.fbx"), bake_anim=False)
    for clip, src_action in CLIPS.items():
        act = next((a for a in bpy.data.actions if a.name == src_action or a.name.startswith(src_action + "_") or a.name.endswith("|" + src_action)), None)
        assert act, (name, src_action, [a.name for a in bpy.data.actions])
        arm.animation_data.action = act
        s, e = act.frame_range
        bpy.context.scene.frame_start, bpy.context.scene.frame_end = int(s), int(e)
        fbx(os.path.join(d, f"A_{name}_{clip}.fbx"), bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
            bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0)
        print("KWMON", name, clip, "<-", act.name, "frames", int(s), int(e), "fps", bpy.context.scene.render.fps)
print("KWMON DONE")
