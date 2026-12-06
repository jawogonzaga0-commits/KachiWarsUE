# Deformation test: open Kachi_rig.blend, pose stress poses, render previews to renders/deform_*.png
import bpy, mathutils, math, os, sys
sys.path.insert(0, os.path.dirname(__file__))
from kb_common import *
bpy.ops.wm.open_mainfile(filepath=os.path.join(WORK, "Kachi_rig.blend"))
arm = bpy.data.objects["Armature"]
pb = arm.pose.bones
def rot_world(name, axis, deg):
    """rotate pose bone about a world axis (rest-relative, applied on top of current)"""
    b = pb[name]
    arm_mat = b.matrix.copy()
    R = mathutils.Matrix.Rotation(math.radians(deg), 4, V(axis))
    loc = arm_mat.to_translation()
    new = mathutils.Matrix.Translation(loc) @ R @ mathutils.Matrix.Translation(-loc) @ arm_mat
    b.matrix = new
    bpy.context.view_layer.update()
V = mathutils.Vector
pose = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else "a"
for b in pb: b.matrix_basis = mathutils.Matrix()
bpy.context.view_layer.update()
if pose == "a":
    # arms down (A pose / relaxed), elbows bent, fists, one leg raised, head turned
    rot_world("upperarm_l", (0, 1, 0), 70)    # left arm (at -X) down
    rot_world("upperarm_r", (0, 1, 0), -70)
    rot_world("lowerarm_l", (0, 0, 1), 80)
    rot_world("lowerarm_r", (0, 0, 1), -30)
    for s in "lr":
        for f in ("index", "middle", "ring", "pinky"):
            for k in ("01", "02", "03"):
                rot_world("%s_%s_%s" % (f, k, s), (0, 1, 0) if True else None, (80 if s == "l" else -80) * (0.0 if False else 1))
    rot_world("thigh_r", (1, 0, 0), -70)
    rot_world("calf_r", (1, 0, 0), 90)
    rot_world("thigh_l", (0, 1, 0), -25)
    rot_world("spine_03", (0, 0, 1), 20)
    rot_world("head", (0, 0, 1), 35)
    rot_world("ponytail_03", (1, 0, 0), -30)
elif pose == "b":
    # arms raised overhead, deep squat
    rot_world("upperarm_l", (0, 1, 0), -60)
    rot_world("upperarm_r", (0, 1, 0), 60)
    rot_world("clavicle_l", (0, 1, 0), -15)
    rot_world("clavicle_r", (0, 1, 0), 15)
    for s in "lr":
        rot_world("thigh_" + s, (1, 0, 0), -95)
        rot_world("calf_" + s, (1, 0, 0), 120)
        rot_world("foot_" + s, (1, 0, 0), -25)
    rot_world("spine_01", (1, 0, 0), -20)
    rot_world("pelvis", (0, 0, 1), 0)
os.makedirs(os.path.join(WORK, "renders"), exist_ok=True)
render_views(os.path.join(WORK, "renders", "deform_" + pose), views=("front", "persp34", "side"), dist=4)
