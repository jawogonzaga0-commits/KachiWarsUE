# Probe: fist thumb variants on the animation rig (renders close-ups of the right hand).
#   blender -b --factory-startup --python-exit-code 1 -P k52_thumb_probe.py
import bpy, os, sys, math
sys.path.insert(0, os.path.dirname(__file__))
from kb_anim import *
from kb_common import render_views

OUT = os.path.join(WORK, "renders", "thumb")
os.makedirs(OUT, exist_ok=True)
rig = AnimRig()
for o in rig.meshes:
    for m in o.modifiers:
        if m.type == 'ARMATURE': m.object = rig.arm
rig.exp.hide_render = True
# right arm forward (jab), fist closed
P = {"hand_r": (0.18, 0.55, 1.35), "fist_r": 1.0, "fist_l": 1.0, "hand_l": (-0.15, 0.2, 1.2)}
rig.apply(P)
pb = rig.pb
for s in ("r",):
    for k in ("01", "02", "03"):
        b = pb["thumb_%s_%s" % (k, s)]
        print("KB thumb", k, "rest y-axis", [round(x, 2) for x in (rig.arm.matrix_world @ b.matrix).to_3x3().col[1]],
              "z-axis", [round(x, 2) for x in (rig.arm.matrix_world @ b.matrix).to_3x3().col[2]])
hand = (rig.arm.matrix_world @ pb["hand_r"].matrix).to_translation()
print("KB hand at", hand)

VARIANTS = {
    "cur": [((1, 0, 0), 20), ((0, 0, 1), 30), ((0, 0, 1), 40)],
    "a": [((0, 0, 1), 40), ((0, 0, 1), 40), ((0, 0, 1), 50)],
    "b": [((0, 0, 1), -40), ((0, 0, 1), -40), ((0, 0, 1), -50)],
    "c": [((1, 0, 0), 50), ((0, 0, 1), 40), ((0, 0, 1), 50)],
    "d": [((1, 0, 0), -50), ((0, 0, 1), 40), ((0, 0, 1), 50)],
}
sel = [a for a in (sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])]
if sel:
    VARIANTS = {}
    for spec in sel:      # name:ax0,deg0;ax1,deg1;ax2,deg2  with ax in x/y/z
        name, rest = spec.split(":")
        lst = []
        for part in rest.split(";"):
            ax, deg = part.split(",")
            lst.append(({"x": (1, 0, 0), "y": (0, 1, 0), "z": (0, 0, 1)}[ax], float(deg)))
        VARIANTS[name] = lst
sg = 1.0  # right side
for name, rots in VARIANTS.items():
    for (ax, w), k in zip(rots, ("01", "02", "03")):
        b = pb["thumb_%s_r" % k]
        b.rotation_mode = 'QUATERNION'; b.rotation_quaternion = Q(ax, math.radians(sg * w))
    bpy.context.view_layer.update()
    render_views(os.path.join(OUT, "thumb_" + name), views=("front", "side", "top"), target=tuple(hand), dist=1.0,
                 res=(320, 320), ortho_scale=0.22)
