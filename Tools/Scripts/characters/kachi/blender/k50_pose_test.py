# Render test poses on the animation rig (calibration of IK/pole conventions).
import bpy, os, sys, math
sys.path.insert(0, os.path.dirname(__file__))
from kb_anim import *
import kb_poses as KP

rig = AnimRig()
for o in rig.meshes:
    for m in o.modifiers:
        if m.type == 'ARMATURE': m.object = rig.arm
rig.exp.hide_render = True
which = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["STANCE"]
for name in which:
    P = getattr(KP, name)
    rig.apply(P)
    render_views(os.path.join(WORK, "renders", "pose_" + name), views=("front", "persp34", "side"), dist=4, res=(500, 700))
