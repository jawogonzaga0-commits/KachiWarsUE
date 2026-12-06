# Check: both fists through AnimRig.apply (kb_anim finger/thumb rules), close-ups of each hand.
#   blender -b --factory-startup --python-exit-code 1 -P k53_fist_check.py
import bpy, os, sys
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
# both arms forward, mirrored, fists closed
rig.apply({"hand_r": (0.18, 0.55, 1.35), "hand_l": (-0.18, 0.55, 1.35), "fist_r": 1.0, "fist_l": 1.0})
bpy.context.view_layer.update()
for s, views in (("r", ("front", "side", "top")), ("l", ("front", "lside", "top"))):
    hand = (rig.arm.matrix_world @ rig.pb["hand_" + s].matrix).to_translation()
    paths = render_views(os.path.join(OUT, "fist_" + s), views=views, target=tuple(hand), dist=1.0, res=(320, 320), ortho_scale=0.22)
    print("KB", s, paths)
