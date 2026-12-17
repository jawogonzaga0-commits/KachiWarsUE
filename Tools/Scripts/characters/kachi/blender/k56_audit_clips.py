# Arm audit of finished clips, straight from the JSON files that go to Unreal (same maths for old and new versions).
#   blender -b --factory-startup -P k56_audit_clips.py -- <folder with Kachi_*.json> [clip prefixes...]
# Per clip, worst value @ second: upper arm twist (against the collarbone), forearm and hand twist, wrist bend, and the largest turn between two
# frames (30 fps) of forearm and hand, against the upper body (arm) and in the world (world: includes a spinning body).
import bpy, os, sys, json, glob, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kb_anim import AnimRig
a = sys.argv[sys.argv.index("--") + 1:]; rig = AnimRig(); N = rig.names; M = np.diag([1.0, -1, 1])
RE = {n: np.array(rig.rest_exp[n].to_3x3().normalized()) for n in N}; RA = {n: np.array(rig.rest_anim[n].to_3x3().normalized()) for n in N}


def mats(q):
    q = np.array(q, float); q /= np.linalg.norm(q, axis=1, keepdims=True); x, y, z, w = q.T
    return np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), 2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)], -1).reshape(-1, 3, 3)


def audit(path):
    js = json.load(open(path)); G = {}
    for n in N:
        L = mats(js["tracks"][n]["q"]); p = rig.parent[n]; G[n] = G[p] @ L if p else L
    A = {n: M @ G[n] @ M @ RE[n].T @ RA[n] for n in N}; out = {}
    tw = lambda b, p: (lambda R: (np.degrees(2 * np.arctan2(R[:, 0, 2] - R[:, 2, 0], 1 + np.trace(R, axis1=1, axis2=2))) + 180) % 360 - 180)((RA[p].T @ RA[b]).T @ (np.transpose(A[p], (0, 2, 1)) @ A[b]))
    ang = lambda R: np.degrees(np.arccos(np.clip((np.trace(np.transpose(R[:-1], (0, 2, 1)) @ R[1:], axis1=1, axis2=2) - 1) / 2, -1, 1)))
    sec = [round(t * js["fps"]) for _, t in js.get("sections", [])]
    for s in "lr":
        out["uarm_" + s] = np.abs(tw("upperarm_" + s, "clavicle_" + s)); out["farm_" + s] = np.abs(tw("lowerarm_" + s, "upperarm_" + s)); out["hand_" + s] = np.abs(tw("hand_" + s, "lowerarm_" + s))
        out["bend_" + s] = np.degrees(np.arccos(np.clip((A["hand_" + s][:, :, 1] * A["lowerarm_" + s][:, :, 1]).sum(1), -1, 1)))
        for nm, R in (("arm", None), ("world", 1)):
            v = np.max([ang(A[b + s] if R else np.transpose(A["spine_05"], (0, 2, 1)) @ A[b + s]) for b in ("lowerarm_", "hand_")], 0); out["turn_%s_%s" % (nm, s)] = np.concatenate([[0], v])
    return {k: (float(v.max()), int(v.argmax()) / js["fps"]) for k, v in out.items()}


if __name__ == "__main__":
    LIM = dict(uarm=90, farm=60, hand=75, bend=70, turn=60); bad = 0
    for p in sorted(glob.glob(os.path.join(a[0], "Kachi_*.json"))):
        n = os.path.basename(p)[6:-5]
        if len(a) > 1 and not any(n.startswith(x) for x in a[1:]): continue
        r = audit(p); over = {k: v for k, v in r.items() if v[0] > LIM[k.split("_")[0]] + .5}; bad += bool(over)
        print("ARM %-18s" % n, " ".join("%s %d" % (k, round(v[0])) for k, v in r.items()), "|| OVER", " ".join("%s %d@%.2f" % (k, round(v[0]), v[1]) for k, v in over.items()), flush=True)
    print("ARM clips over a limit:", bad)
