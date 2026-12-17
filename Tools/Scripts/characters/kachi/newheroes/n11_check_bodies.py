# Quick look without Unreal: contact sheet per hero (rest + arms down, fists closed, one knee up).  blender ... -P n11_check_bodies.py -- <out folder> [ids...]
import bpy, sys, os, math
import numpy as np
from mathutils import Vector, Matrix, Quaternion
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from newhero_defs import HEROES, OUT
a = sys.argv[sys.argv.index("--") + 1:]; DST, ids = a[0], a[1:] or list(HEROES)
W, H = 520, 760


def turn(arm, bone, axis, deg):
    pb = arm.pose.bones[bone]; bpy.context.view_layer.update(); m = pb.matrix.copy(); p = m.translation.copy()
    r = Matrix.Rotation(math.radians(deg), 4, Vector(axis)); pb.matrix = Matrix.Translation(p) @ r @ Matrix.Translation(-p) @ m; bpy.context.view_layer.update()


for cid in ids:
    bpy.ops.wm.open_mainfile(filepath=f"{OUT}/Kachi_{cid}.blend"); sc = bpy.context.scene; arm = bpy.data.objects["Armature"]
    for x in [x for x in bpy.data.objects if x.type in ("CAMERA", "LIGHT")]: bpy.data.objects.remove(x)
    arm.hide_render = True; sc.render.engine = "BLENDER_WORKBENCH"; sh = sc.display.shading; sh.light = "STUDIO"; sh.color_type = "TEXTURE"; sh.show_backface_culling = False
    sc.render.resolution_x, sc.render.resolution_y = W, H; sc.render.film_transparent = False; sc.view_settings.view_transform = "Standard"
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); cam.data.type = "ORTHO"; sc.camera = cam; tiles = []
    def shot(loc, tgt, scale):
        cam.location = loc; cam.data.ortho_scale = scale; cam.rotation_euler = (Vector(tgt) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = DST + "/_t.png"; bpy.ops.render.render(write_still=True); im = bpy.data.images.load(DST + "/_t.png"); tiles.append(np.array(im.pixels[:]).reshape(H, W, 4)); bpy.data.images.remove(im)
    shot((0, -4, .85), (0, 0, .85), 1.8); shot((0, 4, .85), (0, 0, .85), 1.8); shot((0, -4, 1.45), (0, 0, 1.45), .42)
    turn(arm, "upperarm_l", (0, 1, 0), 72); turn(arm, "upperarm_r", (0, 1, 0), -72); turn(arm, "lowerarm_l", (1, 0, 0), -60); turn(arm, "lowerarm_r", (1, 0, 0), -60)
    for d, sg in (("_l", 1), ("_r", -1)):
        for f in ("index", "middle", "ring", "pinky"):
            for k, c in zip(("01", "02", "03"), (68, 88, 58)):
                pb = arm.pose.bones[f"{f}_{k}{d}"]; ax = pb.bone.matrix_local.to_3x3().inverted() @ Vector((0, 1, 0)); pb.rotation_mode = "QUATERNION"; pb.rotation_quaternion = Quaternion(ax, math.radians(sg * c))
    turn(arm, "thigh_l", (1, 0, 0), -70); turn(arm, "calf_l", (1, 0, 0), 80); turn(arm, "spine_03", (0, 0, 1), 15)
    shot((0, -4, .85), (0, 0, .85), 1.8); shot((0, 4, .85), (0, 0, .85), 1.8); shot((-3, -3, 1.2), (0, 0, .85), 1.8)
    h = arm.pose.bones["hand_r"].matrix.translation; shot(h + Vector((-2, -2.4, .6)), h + Vector((0, -.04, 0)), .34); shot((-2.2, -3.4, 2.0), (0, 0, 1.3), .75)
    sheet = np.concatenate([np.concatenate(tiles[4:], 1), np.concatenate(tiles[:4], 1)], 0); im = bpy.data.images.new("s", sheet.shape[1], sheet.shape[0]); im.pixels = sheet.astype(np.float32).ravel()
    im.filepath_raw = f"{DST}/check_{cid}.png"; im.file_format = "PNG"; im.save()
