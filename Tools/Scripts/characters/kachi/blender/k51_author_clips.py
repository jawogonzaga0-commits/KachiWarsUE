# Author Kachi's keyframed clips (kb_clips.py) on the animation rig, write Unreal-local bone tracks to
# Kachi Wars\UnrealRig\Kachi\anims\<clip>.json (imported by ../k60_build_anims.py) and render preview frames.
#   blender -b --factory-startup --python-exit-code 1 -P k51_author_clips.py -- [clip names...] [--preview] [--top]
import bpy, os, sys, json
sys.path.insert(0, os.path.dirname(__file__))
from kb_anim import *
import kb_clips as KC

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
preview = "--preview" in args
views = tuple(next((a.split("=")[1] for a in args if a.startswith("--views=")), "persp34").split(","))
names = [a for a in args if not a.startswith("--")] or list(KC.CLIPS.keys())
OUT = os.path.join(WORK, "anims")
PREV = os.path.join(WORK, "renders", "clips")
os.makedirs(PREV, exist_ok=True)

rig = AnimRig()
for o in rig.meshes:
    for m in o.modifiers:
        if m.type == 'ARMATURE': m.object = rig.arm
rig.exp.hide_render = True
os.makedirs(OUT, exist_ok=True)
rig.apply({})
json.dump(rig.sample_ue(), open(os.path.join(OUT, "_rest.json"), "w"))     # conversion check in k60
for name in names:
    spec = KC.CLIPS[name]()
    frames, samples, curves = build_clip(rig, spec["keys"], face=spec.get("face"))
    extra = {"sections": spec.get("sections", []), "key_times": [k[0] for k in spec["keys"]]}
    save_clip(name, samples, curves, spec.get("notifies", []), OUT, loop=spec.get("loop", False), extra=extra)
    print("KB clip", name, "frames", len(samples), "notifies", spec.get("notifies"), "curves", list(curves))
    if preview:
        times = sorted(set([k[0] for k in spec["keys"]] + [n[1] for n in spec.get("notifies", [])]))
        for t in times:
            i = min(len(frames) - 1, int(round(t * FPS)))
            rig.apply(frames[i])
            render_views(os.path.join(PREV, "%s_%03d" % (name, i)), views=views, dist=5, res=(300, 420), ortho_scale=2.6,
                         target=(0, 0, 1.0))
