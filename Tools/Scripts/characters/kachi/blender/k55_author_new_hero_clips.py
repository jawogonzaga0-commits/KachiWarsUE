# Author the clips of the 15 new heroes: kb_clips_new.py -> UnrealRig\Kachi\anims\Kachi_<clip>.json (imported by ../k63_build_new_hero_anims.py), joint audit, frame strips.
#   blender -b --factory-startup --python-exit-code 1 -P k55_author_new_hero_clips.py -- [clips or prefixes...] [--audit] [--strip=<folder>] [--weapons=<folder with <hero>.blend>] [--view=x,y,z;...] [--step=n]
# Clips are written when neither --strip nor --audit is given, or with --save.
import bpy, os, sys, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from kb_anim import AnimRig, save_clip, FPS, WORK, V, cs, Mtx
import kb_anim as KA, kb_weapons as KW, kb_clips_new as KN
a = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; opt = dict((x[2:].split("=", 1) + [""])[:2] for x in a if x.startswith("--")); want = [x for x in a if not x.startswith("--")]
names = [n for n in KN.CLIPS if not want or any(n[6:].startswith(w) or n == w for w in want)]
rig = AnimRig(); OUT = opt.get("out") or os.path.join(WORK, "anims"); save = "save" in opt or not ({"strip", "audit", "touch"} & set(opt)); scn = bpy.context.scene
for o in rig.meshes:
    for m in o.modifiers:
        if m.type == 'ARMATURE': m.object = rig.arm
rig.exp.hide_render = True
PAIRS = [("thigh", "pelvis"), ("calf", "thigh"), ("foot", "calf"), ("upperarm", "clavicle"), ("lowerarm", "upperarm"), ("hand", "lowerarm")]
LIMIT = dict(thigh=45, calf=25, foot=45, upperarm=95, lowerarm=60, hand=80)


def twist(b, p):
    r = (rig.rest_anim[p].inverted() @ rig.rest_anim[b]).to_quaternion(); m = (rig.pb[p].matrix.inverted() @ rig.pb[b].matrix).to_quaternion(); q = r.inverted() @ m
    return (math.degrees(2 * math.atan2(q.y, q.w)) + 180) % 360 - 180


def bend(s):      # wrist: angle between forearm and hand
    h, f = rig.pb["hand_" + s], rig.pb["lowerarm_" + s]; return math.degrees((h.tail - h.head).angle(f.tail - f.head))


def load_weapon(cid):
    """preview only: the hero's real body (Classes/Kachi_<id>.blend when it exists) and its weapon placed by the same numbers as newheroes/n30_build_weapons.py"""
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "newheroes")); import newhero_defs as D
    out = []; body = os.path.join(WORK, "Classes", "Kachi_%s.blend" % cid); real = os.path.isfile(body)
    for o in rig.meshes: o.hide_render = real
    if real:
        with bpy.data.libraries.load(body) as (src, dst): dst.objects = [x for x in src.objects if x.startswith("SKM_")]
        for o in dst.objects:
            scn.collection.objects.link(o); o.parent = None; out.append(o)
            for m in o.modifiers:
                if m.type == 'ARMATURE': m.object = rig.arm
    key = next(k for k, v in D.WEAPONS.items() if v["hero"] == cid); p = D.WOUT + "/new_%s.blend" % key
    if os.path.isfile(p):                                # the finished game weapon (centimetres around the fist)
        with bpy.data.libraries.load(p) as (src, dst): dst.objects = [x for x in src.objects if x.startswith("SM_KachiWeapon_")]
        for o in dst.objects:
            s = "l" if D.WEAPONS[key]["kind"] == "bow" or o.name.split(".")[0].endswith("_L") else "r"; x = 1 if s == "l" else -1; scn.collection.objects.link(o); o.parent = None
            piv = V((x * .518, .023, 1.312)) if D.WEAPONS[key]["kind"] == "worn" else V((x * .5745, .0234, 1.2972)); o.data.transform(Mtx.Translation(piv) @ Mtx.Scale(.01, 4)); o["hand"] = "hand_" + s; out.append(o)
        return out
    p = os.path.join(opt.get("weapons", ""), cid + ".blend")
    if not os.path.isfile(p): return out
    d = next(v for v in D.WEAPONS.values() if v["hero"] == cid); kind = d["kind"]
    with bpy.data.libraries.load(p) as (src, dst): dst.objects = src.objects
    ws = list(dst.objects); main = [o for o in ws if "string" not in o.name.lower()]; L = max(max(v.co[i] for v in main[0].data.vertices) - min(v.co[i] for v in main[0].data.vertices) for i in range(3))
    for o in ws:
        scn.collection.objects.link(o); s = o.name.split(".")[0][-1].lower(); x = -1 if s == "r" else 1; k = rig.head["hand_" + s]
        if kind == "worn": T = Mtx.Translation(k) @ Mtx.Scale(.9, 4) @ Mtx.Translation(-V((x * .58, .05, 1.48)))
        else:
            g = V(d["grip"]); g.x = abs(g.x) * x; B4 = Mtx.Rotation(math.radians(d.get("roll", 0)), 4, 'Y')
            if kind == "rifle": B4 = Mtx(((0, 0, -1), (1, 0, 0), (0, -1, 0))).to_4x4()
            T = Mtx.Translation(V((x * .5745, .0234, 1.2972))) @ B4 @ Mtx.Scale(d["length"] / 100 / L, 4) @ Mtx.Translation(-g)
        o.data.transform(T); o["hand"] = "hand_" + s; out.append(o)
    return out


def place(ws):
    for o in ws:
        if "hand" in o: o.matrix_world = rig.pb[o["hand"]].matrix @ rig.rest_anim[o["hand"]].inverted()


def touch(ws, frames, n):
    """--touch: worn fists against each other and against the body (without the arm that wears the fist), centimetres, negative = inside"""
    import numpy as np
    from mathutils.bvhtree import BVHTree
    fist = {o["hand"][-1]: o for o in ws if "hand" in o}; body = [o for o in ws if "hand" not in o]; arm = lambda s: {"clavicle_" + s, "upperarm_" + s, "lowerarm_" + s, "hand_" + s}; res = {k: [] for k in ("fists", "body_l", "body_r")}; keep = {}
    isarm = lambda nm, s: nm in arm(s) or nm.endswith("_" + s) and nm.split("_")[0] in ("thumb", "index", "middle", "ring", "pinky")
    for o in body:
        for s in "lr":
            g = {x.index for x in o.vertex_groups if isarm(x.name, s)}; g |= {x.index for x in o.vertex_groups if 'hair' in x.name.lower() or 'pony' in x.name.lower()}; bad = np.array([sum(e.weight for e in v.groups if e.group in g) > .2 for v in o.data.vertices]); keep[o.name, s] = [tuple(q.vertices) for q in o.data.polygons if not any(bad[i] for i in q.vertices)]
    DIR = [V(d).normalized() for d in ((1, .13, .21), (-1, .17, -.11), (.12, 1, .19), (-.14, -1, .23), (.11, .16, -1))]
    def inside(T, x):                                      # odd number of walls in most directions
        votes = 0
        for d in DIR:
            k, y = 0, x
            while k < 40:
                c, _, _, dist = T.ray_cast(y, d)
                if c is None: break
                k += 1; y = c + d * 1e-4
            votes += k % 2
        return votes >= 4
    def signed(T, pts):
        d = 9.0
        for x in pts:
            c, nn, _, dist = T.find_nearest(x)
            if c is not None: d = min(d, -dist if (x - c).dot(nn) < 0 and dist < .15 and inside(T, x) else dist)
        return d * 100
    for P in frames:
        rig.apply(P); place(ws); bpy.context.view_layer.update(); dg = bpy.context.evaluated_depsgraph_get(); V_, T_ = {}, {}
        for s, o in fist.items(): M = o.matrix_world; v = [M @ x.co for x in o.data.vertices]; V_[s] = v[::max(1, len(v) // 900)]; T_[s] = BVHTree.FromPolygons(v, [tuple(q.vertices) for q in o.data.polygons])
        res["fists"].append(min(signed(T_["l"], V_["r"]), signed(T_["r"], V_["l"]))); ev = [(o, [o.matrix_world @ x.co for x in o.evaluated_get(dg).data.vertices]) for o in body]
        for s in "lr": res["body_" + s].append(min(signed(BVHTree.FromPolygons(v, keep[o.name, s]), V_[s]) for o, v in ev if keep[o.name, s]))
    for k, v in res.items(): print("TOUCH %-18s %-7s min %5.1f at %.2f s | below 0:" % (n[6:], k, min(v), v.index(min(v)) / FPS), " ".join("%.2f:%.0f" % (i / FPS, x) for i, x in enumerate(v) if x < 0) or "none", flush=True)


def camera(d, scale):
    c = bpy.data.objects.get("StripCam")
    if not c: c = bpy.data.objects.new("StripCam", bpy.data.cameras.new("StripCam")); scn.collection.objects.link(c); c.data.type = 'ORTHO'
    scn.camera = c; c.data.ortho_scale = scale; t = V((0, -.15, 1.0)); c.location = t + V(d).normalized() * 9; c.rotation_euler = (t - c.location).to_track_quat('-Z', 'Y').to_euler()


def load_json(n):
    """finished clip -> one {bone: matrix_basis} per frame (--from=<folder>: look at the file that goes to Unreal, nothing is solved again)"""
    import json
    js = json.load(open(os.path.join(opt["from"], n + ".json"))); out = []; U = Mtx.Diagonal((1, -1, 1))
    for i in range(js["frames"]):
        G, B = {}, {}
        for b in rig.names:
            tr = js["tracks"][b]; q = tr["q"][i]; t = tr["t"][i]; L = Mtx.Translation(V((t[0], -t[1], t[2])) / 100) @ (U @ KA.Q((q[3], q[0], q[1], q[2])).to_matrix() @ U).to_4x4(); p = rig.parent[b]; G[b] = G[p] @ L if p else L
        A = {b: G[b] @ rig.rest_exp[b].inverted() @ rig.rest_anim[b] for b in rig.names}
        for b in rig.names: p = rig.parent[b]; B[b] = (rig.rest_anim[p].inverted() @ rig.rest_anim[b]).inverted() @ A[p].inverted() @ A[b] if p else rig.rest_anim[b].inverted() @ A[b]
        out.append(B)
    return out


def pose_json(B):
    for b in rig.pb:
        for c in b.constraints: c.influence = 0
        b.matrix_basis = B[b.name]
    bpy.context.view_layer.update()


if "strip" in opt:
    scn.render.engine = 'BLENDER_WORKBENCH'; sh = scn.display.shading; sh.light = 'STUDIO'; sh.color_type = 'TEXTURE'; scn.render.resolution_x, scn.render.resolution_y = 300, 330
    g = bpy.data.meshes.new("g"); g.from_pydata([(-9, -9, 0), (9, -9, 0), (9, 9, 0), (-9, 9, 0)], [], [(0, 1, 2, 3)]); go = bpy.data.objects.new("g", g); scn.collection.objects.link(go)
import time
cur, ws = None, []
for n in names:
    t0 = time.time()
    spec = KN.CLIPS[n]()
    if "from" in opt: frames = load_json(n); samples, curves, st, rig.apply = [], {}, {}, pose_json
    else: frames, samples, curves, st = KW.build_clip(rig, spec["keys"], spec.get("face"), hits=[t for _, t in spec.get("notifies", [])], relax="raw" not in opt, opts=KN.relax_opts(n))
    nts = spec.get("notifies", [])
    if save: save_clip(n, samples, curves, nts, OUT, loop=spec.get("loop", False), extra={"sections": spec.get("sections", []), "key_times": [k[0] for k in spec["keys"]]})
    print("KWN %-22s len %.2f hits %s sections %s pull %.0f cm" % (n, (len(frames) - 1) / FPS, [(a, round(b, 2)) for a, b in nts], [(a, round(b, 2)) for a, b in spec.get("sections", [])], st.get("pull_cm", 0)), st.get("relax", ""), "%.0fs" % (time.time() - t0), flush=True)
    if "audit" in opt:
        R, jump, last = {}, {}, None
        def note(k, v, i, big=True):
            if k not in R or abs(v) > abs(R[k][0]): R[k] = (round(v, 2), round(i / FPS, 2))
        for i, P in enumerate(frames):
            rig.apply(P); pos = {}
            for s in "lr":
                for b, p in PAIRS:
                    v = twist(b + "_" + s, p + "_" + s if p != "pelvis" else p)
                    if abs(v) > LIMIT[b]: note(b + "_" + s, round(v), i)
                if bend(s) > 75: note("bend_" + s, round(bend(s)), i)
                for b in ("lowerarm_", "hand_", "calf_"): pos[b + s] = rig.pb[b + s].matrix.to_quaternion()
                for k, c in (("foot_", P.get("foot_" + s)), ("hand_", None if "grip_" + s in P else P.get("hand_" + s))):
                    if c is not None:
                        e = (rig.pb[k + s].head - rig.Rroot @ cs(c)).length
                        if e > (.03 if k == "foot_" else .06): note(k + "miss_" + s, e, i)
                if rig.pb["foot_" + s].head.z < .085: note("footlow_" + s, rig.pb["foot_" + s].head.z, i)
            if last:
                for k in pos:
                    d = math.degrees(pos[k].rotation_difference(last[k]).angle); d = min(d, 360 - d)
                    if d > 75 and d > jump.get(k, (0, 0))[0]: jump[k] = (round(d), round(i / FPS, 2))
            last = pos
        print("   AUD", " ".join("%s %s@%s" % (k, *v) for k, v in R.items()), "| jumps", " ".join("%s %d@%s" % (k, *v) for k, v in jump.items()), flush=True)
    if "touch" in opt:
        if KN.hero_of(n) != cur:
            for o in ws: bpy.data.objects.remove(o)
            ws, cur = load_weapon(KN.hero_of(n)), KN.hero_of(n)
        touch(ws, frames, n)
    if "strip" in opt:
        h = opt.get("hero") or KN.hero_of(n)
        if h != cur:
            for o in ws: bpy.data.objects.remove(o)
            ws, cur = load_weapon(h), h
        step = int(opt.get("step", 0)); T = sorted({int(round(k[0] * FPS)) for k in spec["keys"]} | {int(round(b * FPS)) for _, b in nts}) if not step else list(range(0, len(frames), step))
        if spec.get("loop") and not step: T = [0, len(frames) // 4, len(frames) // 2]
        for vi, d in enumerate([tuple(float(x) for x in v.split(",")) for v in opt.get("view", "-.8,-.8,.3").split(";")]):
            camera(d, float(opt.get("scale", 2.7)))
            for i in T:
                i = min(i, len(frames) - 1); rig.apply(frames[i]); place(ws); hit = "H" if any(abs(i / FPS - b) < .51 / FPS for _, b in nts) else ""
                scn.render.filepath = os.path.join(opt["strip"], "%s@%d@%03d%s.png" % (n, vi, i, hit)); bpy.ops.render.render(write_still=True)
