# Shared helpers for the Kachi Blender scripts (import, render previews).
import bpy, mathutils, math, os

SRC_GLB = r"C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Kachi\Kachi_Final.glb"
WORK = r"C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Kachi"

def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)

def render_views(path_prefix, views=("front", "side", "back"), target=(0, 0, 0.85), dist=3.2, res=(700, 900), ortho_scale=1.9, engine="workbench", objects=None):
    """Orthographic preview renders. views: front (looks -Y from +Y), side, back, top, persp34"""
    scn = bpy.context.scene
    try:
        scn.render.engine = 'BLENDER_WORKBENCH' if engine == "workbench" else 'BLENDER_EEVEE_NEXT'
    except TypeError:
        scn.render.engine = 'BLENDER_EEVEE'
    scn.render.resolution_x, scn.render.resolution_y = res
    scn.render.film_transparent = False
    if engine == "workbench":
        sh = scn.display.shading
        sh.light = 'STUDIO'
        sh.color_type = 'TEXTURE'
        sh.show_cavity = False
    cam_data = bpy.data.cameras.new("PrevCam")
    cam = bpy.data.objects.new("PrevCam", cam_data)
    scn.collection.objects.link(cam)
    scn.camera = cam
    cam_data.type = 'ORTHO'
    cam_data.ortho_scale = ortho_scale
    t = mathutils.Vector(target)
    # Kachi faces -Y in the rig scene
    dirs = {"front": (0, -1, 0), "back": (0, 1, 0), "side": (-1, 0, 0), "lside": (1, 0, 0), "top": (0, -0.001, 1),
            "persp34": (-0.7, -0.9, 0.35)}
    out = []
    for v in views:
        d = mathutils.Vector(dirs[v]).normalized()
        cam.location = t + d * dist
        rot = (t - cam.location).to_track_quat('-Z', 'Y')
        cam.rotation_euler = rot.to_euler()
        scn.render.filepath = path_prefix + "_" + v + ".png"
        bpy.ops.render.render(write_still=True)
        out.append(scn.render.filepath)
    bpy.data.objects.remove(cam)
    return out
