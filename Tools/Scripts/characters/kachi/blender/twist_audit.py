# Joint twist audit: how far each limb bone is turned around its own axis against its parent, per clip (degrees from the bind pose).
#   blender -b --factory-startup -P twist_audit.py -- [clip names...]
import sys, os, math, bpy
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kb_anim as KA, kb_clips as KC
names = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; names = names or list(KC.CLIPS)
rig = KA.AnimRig()
if not names or names[0] != "-": print("BONES", [n for n in rig.names if "twist" in n or "corrective" in n])
def twist(b, p):                        # swing/twist of b relative to p about b's long axis (Y in the animation rig)
    r = (rig.rest_anim[p].inverted() @ rig.rest_anim[b]).to_quaternion(); m = (rig.pb[p].matrix.inverted() @ rig.pb[b].matrix).to_quaternion()
    q = r.inverted() @ m; a = math.degrees(2 * math.atan2(q.y, q.w)); return (a + 180) % 360 - 180
PAIRS = [("thigh", "pelvis"), ("calf", "thigh"), ("foot", "calf"), ("upperarm", "clavicle"), ("lowerarm", "upperarm"), ("hand", "lowerarm")]
for n in names:
    c = KC.CLIPS[n](); frames, _, _ = KA.build_clip(rig, c["keys"]); R = {}
    for P in frames[::2]:
        rig.apply(P)
        for s in "lr":
            for b, p in PAIRS:
                k = b + "_" + s; v = twist(k, p + "_" + s if p != "pelvis" else p); a = R.setdefault(k, [v, v]); a[0] = min(a[0], v); a[1] = max(a[1], v)
    print("TW %-24s" % n, " ".join("%s %d..%d" % (k.replace("upperarm", "uarm").replace("lowerarm", "farm"), *v) for k, v in R.items() if max(abs(v[0]), abs(v[1])) > 40))
