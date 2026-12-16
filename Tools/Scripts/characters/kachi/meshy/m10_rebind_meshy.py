# Blender step: rebind the Meshy class outfits to Kachi's own skeleton (SK_Kachi bone names and rest rotations, joints moved to
# each outfit's proportions) so all existing animations, montages and weapon sockets work. The Meshy armature is dropped.
#   blender -b --factory-startup --python-exit-code 1 -P m10_rebind_meshy.py -- <Meshy folder> [class ids...]
import bpy, sys, os, glob, json, struct
import numpy as np
from mathutils import Vector
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from meshy_classes import CLASSES, WORK, OUT
from meshy_face import fit_face
args = sys.argv[sys.argv.index("--") + 1:]
SRC, ids = args[0], args[1:] or list(CLASSES)
os.makedirs(OUT, exist_ok=True)
FINGERS = ["index", "middle", "ring", "pinky"]


def dump_textures(glb, cid):
    b = open(glb, "rb").read()
    n = struct.unpack("<I", b[12:16])[0]
    j = json.loads(b[20:20 + n]); base = 20 + n + 8
    m = j["materials"][0]; res = {}
    refs = {"base": m.get("pbrMetallicRoughness", {}).get("baseColorTexture"), "normal": m.get("normalTexture")}
    if not refs["base"]:
        refs["base"] = m.get("emissiveTexture")
    for k, r in refs.items():
        if not r: continue
        im = j["images"][j["textures"][r["index"]]["source"]]
        bv = j["bufferViews"][im["bufferView"]]; o = base + bv.get("byteOffset", 0)
        p = f"{OUT}/T_KachiClass_{cid}_{'D' if k == 'base' else 'N'}.{'png' if 'png' in im['mimeType'] else 'jpg'}"
        open(p, "wb").write(b[o:o + bv["byteLength"]]); res[k] = p
    return res


def rot_between(a, b):
    return np.array(Vector(a).rotation_difference(Vector(b)).to_matrix())


manifest = {}
for cid in ids:
    glb = glob.glob(f"{SRC}/*{CLASSES[cid]}*/*.glb")[0]
    bpy.ops.wm.open_mainfile(filepath=WORK + "/Kachi_rig.blend")
    for o in list(bpy.data.objects):
        if o.type != "ARMATURE" and o.name != "Face": bpy.data.objects.remove(o)
    arm = bpy.data.objects["Armature"]
    K = {b.name: np.array(b.head_local) for b in arm.data.bones}
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=glb)
    new = [o for o in bpy.data.objects if o not in before]; face = bpy.data.objects["Face"]
    marm = next(o for o in new if o.type == "ARMATURE")
    mesh = next(o for o in new if o.type == "MESH" and o.find_armature() == marm)
    marm.data.pose_position = "REST"
    if marm.animation_data: marm.animation_data_clear()
    bpy.context.view_layer.update()
    M = {b.name: np.array(marm.matrix_world @ b.head_local) for b in marm.data.bones}
    par = {b.name: (b.parent.name if b.parent else None) for b in marm.data.bones}
    order = [b.name for b in marm.data.bones]
    n = len(mesh.data.vertices)
    V = np.array([mesh.matrix_world @ v.co for v in mesh.data.vertices])
    W = {b: np.zeros(n) for b in order}
    gn = {g.index: g.name for g in mesh.vertex_groups}
    for v in mesh.data.vertices:
        for g in v.groups:
            if gn[g.group] in W: W[gn[g.group]][v.index] = g.weight
    tot = sum(W.values())
    if (tot < 1e-4).any():
        print("KB", cid, "unweighted verts ->Hips", int((tot < 1e-4).sum())); W["Hips"][tot < 1e-4] = 1
    tot = sum(W.values())
    for b in W: W[b] /= tot

    s = 1.65 / (V[:, 2].max() - V[:, 2].min())          # same overall height as SKM_Kachi (weapons are sized for it)
    off = np.array([0, K["foot_l"][1] - s * 0.5 * (M["LeftFoot"][1] + M["RightFoot"][1]), -s * V[:, 2].min()])
    V = V * s + off; M = {b: p * s + off for b, p in M.items()}

    # limbs: turn each segment to Kachi's rest direction so both rest poses agree
    LIMB = {}
    for S, d in (("Left", "_l"), ("Right", "_r")):
        for a, c, ka, kc in (("Arm", "ForeArm", "upperarm", "lowerarm"), ("ForeArm", "Hand", "lowerarm", "hand"),
                             ("UpLeg", "Leg", "thigh", "calf"), ("Leg", "Foot", "calf", "foot")):
            LIMB[S + a] = (S + c, K[kc + d] - K[ka + d])
    R, P = {}, {}
    for b in order:
        p = par[b]
        P[b] = M[b] if p is None else P[p] + R[p] @ (M[b] - M[p])
        R[b] = rot_between(M[LIMB[b][0]] - M[b], LIMB[b][1]) if b in LIMB else np.eye(3)
    V2 = sum(W[b][:, None] * ((V - M[b]) @ R[b].T + P[b]) for b in order)
    dz = V2[:, 2].min(); V2[:, 2] -= dz
    for b in P: P[b] = P[b] - np.array([0, 0, dz])

    # ---- Kachi joints on this body
    T = {"root": K["root"]}
    for S, d in (("Left", "_l"), ("Right", "_r")):
        for a, k in (("Arm", "upperarm"), ("ForeArm", "lowerarm"), ("Hand", "hand"), ("UpLeg", "thigh"), ("Leg", "calf"),
                     ("Foot", "foot"), ("ToeBase", "ball")):
            T[k + d] = P[S + a]
        T["clavicle" + d] = P[S + "Arm"] + (K["clavicle" + d] - K["upperarm" + d]) * abs(P[S + "Arm"][0] / K["upperarm" + d][0])
    th, kth = (T["thigh_l"] + T["thigh_r"]) / 2, (K["thigh_l"] + K["thigh_r"]) / 2
    neck, head = P["neck"], P["Head"]
    f = (neck[2] - th[2]) / (K["neck_01"][2] - kth[2])
    for k in ["pelvis"] + [f"spine_0{i}" for i in range(1, 6)] + ["neck_01"]:
        t = (K[k][2] - kth[2]) / (K["neck_01"][2] - kth[2])
        kline = kth[1] + t * (K["neck_01"][1] - kth[1]); line = th[1] + t * (neck[1] - th[1])
        T[k] = np.array([0, line + (K[k][1] - kline), th[2] + f * (K[k][2] - kth[2])])
    T["head"] = np.array([0, head[1], head[2]]); T["neck_02"] = (T["neck_01"] + T["head"]) / 2

    # ---- weights
    G = {b.name: np.zeros(n) for b in arm.data.bones}
    z = V2[:, 2]; sm = lambda lo, hi: np.clip((z - lo) / max(hi - lo, 1e-4), 0, 1)
    def split(w, chain):      # spread a torso weight along consecutive joints by height
        rem = w.copy()
        for i in range(len(chain) - 1):
            mid = T[chain[i + 1]][2]; h = 0.5 * (mid - T[chain[i]][2])
            up = sm(mid - h, mid + h); G[chain[i]] += rem * (1 - up); rem = rem * up
        G[chain[-1]] += rem
    split(W["Hips"], ["pelvis", "spine_01", "spine_02"])
    split(W["Spine02"], ["spine_02", "spine_03"])
    split(W["Spine01"], ["spine_03", "spine_04"])
    split(W["Spine"], ["spine_04", "spine_05"])
    split(W["neck"], ["neck_01", "neck_02"])
    for b in ("Head", "head_end", "headfront"): G["head"] += W[b]
    note = []
    adj = [[] for _ in range(n)]
    # weld split (seam) vertices by position so islands are real fingers, not UV shells
    key, weld = {}, np.zeros(n, int)
    for i, p in enumerate(np.round(V2, 5)): weld[i] = key.setdefault(tuple(p), i)
    for e in mesh.data.edges:
        a, c = weld[e.vertices[0]], weld[e.vertices[1]]; adj[a].append(c); adj[c].append(a)
    for S, d, sg in (("Left", "_l", 1), ("Right", "_r", -1)):
        for a, k in (("Shoulder", "clavicle"), ("Arm", "upperarm"), ("ForeArm", "lowerarm"), ("UpLeg", "thigh"), ("Leg", "calf"),
                     ("Foot", "foot"), ("ToeBase", "ball")):
            G[k + d] += W[S + a]
        wh = W[S + "Hand"]; H = P[S + "Hand"]; hb = "hand" + d
        hv = np.where(wh > 0.5)[0]; x = (V2[:, 0] - H[0]) * sg
        L = x[hv].max(); kL = abs(K["middle_03" + d][0] - K[hb][0]) + 0.022; fs = L / kL
        for b in K:          # default finger joints: Kachi's, scaled to this hand
            if b.endswith(d) and b.split("_")[0] in FINGERS + ["thumb"]: T[b] = H + (K[b] - K[hb]) * fs
        best = None
        if cid != "ignis":   # ignis wears dragon-head gauntlets: no fingers
            for cut in (0.50, 0.54, 0.58, 0.62, 0.66, 0.70):
                inn = set(int(w) for w in weld[hv[x[hv] > cut * L]]); comps = []
                while inn:
                    st = [inn.pop()]; c = list(st)
                    while st:
                        for q in adj[st.pop()]:
                            if q in inn: inn.discard(q); st.append(q); c.append(q)
                    c = np.array(c)
                    if x[c].max() - cut * L > 0.12 * L and x[c].max() > 0.78 * L and len(c) > 4: comps.append(c)
                if cid == 'volt': print('KB   cut', cut, [(len(c), round(float(x[c].max() / L), 2), round(float(V2[c, 1].mean() - H[1]), 3)) for c in comps])
                if len(comps) == 3 and cut > 0.65 and best is None: best = (cut, sorted(comps, key=lambda c: V2[c, 1].mean()))   # two fingers modelled as one
                if len(comps) == 4: best = (cut, sorted(comps, key=lambda c: V2[c, 1].mean())); break
        left = wh.copy()
        if cid == "ignis":   # dragon-head mitten: three hinge rows on the middle finger chain so it can close around a handle
            t = x[hv] / L; ramp = lambda c: np.clip((t - c) / 0.16 + 0.5, 0, 1); r1, r2, r3 = ramp(0.40), ramp(0.62), ramp(0.82)
            for i, c in enumerate((0.40, 0.62, 0.82)): T[f"middle_0{i + 1}{d}"] = np.array([H[0] + sg * c * L, H[1], V2[hv, 2].mean()])
            w0 = wh[hv]
            G["middle_01" + d][hv] += w0 * r1 * (1 - r2); G["middle_02" + d][hv] += w0 * r2 * (1 - r3); G["middle_03" + d][hv] += w0 * r3
            left[hv] -= w0 * (r1 * (1 - r2) + r2 * (1 - r3) + r3)
        if best:
            cut, comps = best; x0 = cut * L; wi = {int(w): [] for c in comps for w in c}
            for i in hv:
                if int(weld[i]) in wi: wi[int(weld[i])].append(i)
            for fn, c in zip(FINGERS, comps):
                tip = x[c].max(); cs = c[np.argsort(x[c])]; q3 = max(3, len(cs) // 3); lo, hi = cs[:q3], cs[-q3:]
                p0, p1 = V2[lo].mean(0), V2[hi].mean(0); dr = (p1 - p0) / abs(p1[0] - p0[0])
                ln = tip - x0; at = lambda t: p0 + dr * ((x0 + t * ln) - (p0[0] - H[0]) * sg)
                q = [at(0.0), at(0.40), at(0.72)]
                for i in range(3): T[f"{fn}_0{i + 1}{d}"] = q[i]
                T[f"{fn}_metacarpal{d}"] = H + (q[0] - H) * 0.35
                allv = np.array([i for w in c for i in wi[int(w)]]); t = (x[allv] - x0) / ln
                r1 = np.clip(t / 0.16 + 0.5, 0.5, 1); r2 = np.clip((t - 0.40) / 0.16 + .5, 0, 1); r3 = np.clip((t - 0.72) / 0.14 + .5, 0, 1)
                w0 = wh[allv]
                G[f"{fn}_01{d}"][allv] += w0 * r1 * (1 - r2); G[f"{fn}_02{d}"][allv] += w0 * r1 * r2 * (1 - r3)
                G[f"{fn}_03{d}"][allv] += w0 * r1 * r2 * r3; left[allv] -= w0 * r1
            # knuckle row: fade the remaining palm edge into the nearest finger
            my = np.array([T[f"{fn}_01{d}"][1] for fn in FINGERS]); used = {i for v in wi.values() for i in v}
            for i in hv:
                if i in used: continue
                t = (x[i] - x0) / L
                if -0.07 < t < 0.3:
                    r = min(0.5, 0.5 + t / 0.14); fn = FINGERS[int(np.argmin(abs(my - V2[i, 1])))]
                    if V2[i, 1] > my[0] - 0.015: G[f"{fn}_01{d}"][i] += left[i] * r; left[i] -= left[i] * r
        note.append(best[0] if best else None)
        G[hb] += left
    # ---- armature: move joints, keep every rest rotation; no ponytail chain on these bodies
    bpy.ops.object.select_all(action="DESELECT"); bpy.context.view_layer.objects.active = arm; arm.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    for eb in arm.data.edit_bones: eb.use_connect = False
    for eb in list(arm.data.edit_bones):
        if eb.name.startswith("ponytail"): arm.data.edit_bones.remove(eb); continue
        delta = Vector(T[eb.name]) - eb.head; h, t, r = eb.head + delta, eb.tail + delta, eb.roll
        eb.head, eb.tail = h, t; eb.roll = r
    bpy.ops.object.mode_set(mode="OBJECT")
    # ---- mesh
    mesh.parent = None; mesh.matrix_world.identity(); mesh.modifiers.clear(); mesh.vertex_groups.clear()
    mesh.data.vertices.foreach_set("co", V2.astype(np.float32).ravel()); mesh.data.update()
    names = [b.name for b in arm.data.bones]; A = np.stack([G[b] for b in names], 1)
    top = np.argsort(-A, 1)[:, :6]; keep = np.zeros_like(A); np.put_along_axis(keep, top, np.take_along_axis(A, top, 1), 1)
    keep[keep < 0.01] = 0; keep /= keep.sum(1, keepdims=True)
    for k, b in enumerate(names):
        g = mesh.vertex_groups.new(name=b)
        for i in np.nonzero(keep[:, k])[0]: g.add([int(i)], float(keep[i, k]), "REPLACE")
    mesh.name = f"SKM_Kachi_{cid}"; mesh.data.materials[0].name = "ClassBody"
    mesh.parent = arm; mesh.modifiers.new("Armature", "ARMATURE").object = arm
    for o in list(bpy.data.objects):
        if o not in (arm, mesh, face): bpy.data.objects.remove(o)
    files = dump_textures(glb, cid)
    finfo = fit_face(cid, mesh, face, arm, T, files["base"])      # also recolours the skin in files["base"]
    bpy.ops.wm.save_as_mainfile(filepath=f"{OUT}/Kachi_{cid}.blend")
    # ---- export (same conventions as k12_export_fbx.py)
    for o in [arm, mesh] + ([face] if finfo else []): o.select_set(True)
    bpy.context.view_layer.objects.active = arm; arm.scale = (100, 100, 100); bpy.context.view_layer.update()
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.ops.export_scene.fbx(filepath=f"{OUT}/SKM_Kachi_{cid}.fbx", use_selection=True, object_types={"ARMATURE", "MESH"},
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", global_scale=1.0, axis_forward="Z", axis_up="Y",
        use_mesh_modifiers=False, mesh_smooth_type="FACE", use_tspace=False, add_leaf_bones=False, primary_bone_axis="Y",
        secondary_bone_axis="X", use_armature_deform_only=False, armature_nodetype="NULL", bake_anim=False, path_mode="STRIP",
        embed_textures=False)
    manifest[cid] = files; manifest[cid]["face"] = finfo
    print("KB", cid, CLASSES[cid], "finger cut L/R", note, "pelvis", np.round(T["pelvis"], 3), "dims", np.round(V2.max(0) - V2.min(0), 3), list(manifest[cid]))
mp = OUT + "/classes.json"
old = json.load(open(mp)) if os.path.exists(mp) else {}
old.update(manifest); json.dump(old, open(mp, "w"), indent=1)
