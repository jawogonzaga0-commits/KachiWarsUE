# Quick Blender workbench previews of the class gear on the rest-pose body (fit / silhouette check before Unreal).
import bpy, os, math
from mathutils import Vector

VIEWS = {"front": (0, -1, 0.05), "back": (0, 1, 0.12), "side": (1, 0, 0.05), "persp34": (0.75, -0.9, 0.45)}


def _ensure_col(o, rgb=(0.78, 0.76, 0.74)):
    me = o.data
    if "Col" not in me.color_attributes:
        a = me.color_attributes.new("Col", 'FLOAT_COLOR', 'CORNER')
        for d in a.data:
            d.color = (rgb[0], rgb[1], rgb[2], 1.0)
    me.color_attributes.active_color = me.color_attributes["Col"]


def render(per_class, body, arm, out_dir, info, views=("front", "back", "persp34"), res=(640, 760)):
    scn = bpy.context.scene
    try:
        scn.render.engine = 'BLENDER_WORKBENCH'
    except TypeError:
        pass
    scn.render.resolution_x, scn.render.resolution_y = res
    sh = scn.display.shading
    sh.light = 'STUDIO'
    sh.color_type = 'VERTEX' if 'VERTEX' in [i.identifier for i in type(sh).bl_rna.properties['color_type'].enum_items] else 'ATTRIBUTE'
    sh.show_cavity = True
    sh.show_object_outline = True
    for o in body:
        _ensure_col(o)
    cam_data = bpy.data.cameras.new("PrevCam")
    cam = bpy.data.objects.new("PrevCam", cam_data)
    scn.collection.objects.link(cam)
    scn.camera = cam
    cam_data.type = 'ORTHO'
    cam_data.ortho_scale = 260.0
    target = Vector((0, 0, 100))
    all_objs = [o for objs in per_class.values() for o in objs]
    for cid, objs in per_class.items():
        for o in all_objs:
            o.hide_render = o not in objs
        for o in objs:
            _ensure_col(o)
        for v in views:
            d = Vector(VIEWS[v]).normalized()
            cam.location = target + d * 600
            cam.rotation_euler = (target - cam.location).to_track_quat('-Z', 'Y').to_euler()
            scn.render.filepath = os.path.join(out_dir, "%s_%s.png" % (cid, v))
            bpy.ops.render.render(write_still=True)
        print("KG preview", cid)
