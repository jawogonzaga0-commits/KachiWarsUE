# Blender step: the 15 new heroes (Bip01 skeleton, T-pose, several meshes + textures) -> one skinned mesh on SK_Kachi's bones.
#   blender -b --factory-startup --python-exit-code 1 -P n10_build_bodies.py -- [hero ids...]
# Same idea as meshy/m10: limbs turned to Kachi's rest directions, Kachi's joints moved to this body, rest rotations kept, so every clip works.
# Slots: "ClassBody" (armour, own 1024 atlas baked from the source textures) + "Kachi_ClassHead" (face + hair: the same texture for all 15 heroes).
# Hands are Kachi's own five-finger hands in the colour of the outfit's glove (the source gloves are flat 14-triangle fingers that cannot make a fist).
import bpy, sys, os, json, math, time
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from newhero_defs import HEROES, SRC, WORK, OUT
from nh_lib import *
def tick(m): print("KBT %.0f" % (time.time() - t0), m, flush=True)


ids = (sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []) or list(HEROES)
os.makedirs(OUT, exist_ok=True)
TRIS = dict(head=3500, hair=3900, hands=1500, total=21700, headgear=1300)
ATLAS = 1024
HAND_SCALE = 1.10
NECK = .82
SKIN_HOLE = {"ember": ((-.043, None, 1.158), .045)}          # stray skin-coloured patch in the outfit: takes the colour around it
MIRROR = {"nightshade": 0, "tigra": -1, "raven": -1, "shogun": -1}   # headgear torn on one side in the source: the good side (sign of x) is mirrored; 0 = both halves on both sides
COLLAR = {"ember": (-1, .078, 1.315), "glacia": (-1, .085, 1.315)}     # half of the collar is missing in the source: good side, radius around the neck, from this height
TILT = {"ember": 20, "sylvan": 7}         # headgear that covers the eyes: turned up and back around the skull (deg)
BAND = {"ember": (.035, .030, .032), "shogun": (.045, .040, .042), "tigra": (.050, .045, .045), "vanguard": (.16, .15, .145), "glacia": (.62, .72, .82), "sylvan": (.10, .20, .10)}   # inner neckband (sRGB) that closes the gap between neck and outfit
FRONT = {"ember": (.034, .080, 1.322)}    # ragged strips in front of the neck: half width, radius, from this height
KEEP_NECK = ()                                               # heroes whose low "Body" neck patch must stay


def mirror_headgear(part, sg):
    """keeps the faces on side sg and adds their mirror image (same texture)"""
    if not sg:
        a, b = mirror_headgear(part, 1), mirror_headgear(part, -1); return np.concatenate([a[0], b[0]]), np.concatenate([a[1], b[1] + len(a[0])]), np.concatenate([a[2], b[2]])
    V, T, UV = part[0].copy(), part[1], part[2]; mid = 0.0; k = sg * (V[T][:, :, 0].mean(1) - mid) > 0; T, UV = T[k], UV[k]
    used = np.unique(T); re = np.full(len(V), -1); re[used] = np.arange(len(used)); V = V[used]; T = re[T]; V[:, 0] = sg * np.maximum(sg * V[:, 0], 0)
    return (np.concatenate([V, V * [-1, 1, 1]]), np.concatenate([T, T[:, ::-1] + len(V)]), np.concatenate([UV, UV[:, ::-1]])) + tuple(part[3:])


CUFF = {"stella": .022, "jade": .030, "maverick": .016, "shogun": .034, "azure": .016, "reaper": .02}      # ragged cuff ends of the source: straight cut this far from the end (m)


def neckband(V, G, names):
    """tube around the neck of the head mesh: from inside the outfit up to just under the jaw"""
    k = (np.abs(V[:, 0]) < .062) & (V[:, 2] < 1.372) & (V[:, 2] > 1.30); q = V[k]; c = (q.min(0) + q.max(0)) / 2; rx, ry = (q.max(0) - q.min(0))[:2] / 2; n = 24; P = []
    for z, g in ((1.376, .0005), (1.374, .0040), (1.350, .0045), (1.325, .0075), (1.295, .0140)):
        for i in range(n):
            a = 2 * math.pi * i / n; P.append((c[0] + (rx + g) * math.cos(a), c[1] + (ry + g) * math.sin(a), z + (.012 * math.sin(a) if z > 1.34 else 0)))
    T = []
    for r in range(4):
        for i in range(n): a, b, d, e = r * n + i, r * n + (i + 1) % n, (r + 1) * n + i, (r + 1) * n + (i + 1) % n; T += [(a, d, b), (b, d, e)]
    P = np.array(P); near = np.argmin(((P[:, None] - V[None]) ** 2).sum(2), 1); print("KB neckband c", c.round(3), "r %.3f %.3f" % (rx, ry), "low", V[np.abs(V[:, 0]) < .062][:, 2].min().round(3))
    return P, np.array(T), np.zeros((len(T), 3, 2), np.float32), G[near]


# clean stand collar in place of the torn source collar: base radius, colour, rim colour (sRGB)
GORGET = {"glacia": (.078, (.66, .77, .88), (.30, .56, .78)), "tigra": (.070, (.13, .115, .11), (.60, .27, .08)), "ember": (.070, (.115, .10, .095), (.70, .52, .24)),
          "shogun": (.068, (.13, .115, .115), (.36, .07, .07)), "vanguard": (.066, (.30, .28, .26), (.17, .16, .155))}
BOSS = {"shogun": ((0, -.104, 1.496), (.014, .0085, .013), (.80, .58, .16)), "raven": ((0, -.1055, 1.508), (.0098, .0075, .0150), (.50, .20, .68))}      # centre piece over torn crest centres: centre, radii, colour


def gorget(VA, TA, GA, VH, GH, Rb):
    n = 40; c = np.array([0, .011]); k = (np.abs(VH[:, 0]) < .062) & (VH[:, 2] < 1.372) & (VH[:, 2] > 1.30); rt = (VH[k].max(0) - VH[k].min(0))[:2].max() / 2 + .010
    bvh = BVHTree.FromPolygons(VA.tolist(), TA.tolist()); an = np.arange(n) * 2 * math.pi / n; dr = np.stack([np.cos(an), np.sin(an)], 1); zs = []
    for d in dr:
        h = [bvh.ray_cast(Vector((*(c + d * (Rb + e)), 1.36)), Vector((0, 0, -1)), .12)[0] for e in (0, .004, .008)]; h = [x.z for x in h if x]; zs.append(np.median(h) if h else np.nan)
    zs = np.array(zs); zs = np.where(np.isnan(zs), np.nanmedian(zs), zs); zs = np.median([np.roll(zs, i) for i in range(-3, 4)], 0); zs = np.max([np.roll(zs, i) for i in range(-2, 3)], 0)
    for _ in range(3): zs = (np.roll(zs, 1) + 2 * zs + np.roll(zs, -1)) / 4
    zs = np.minimum(zs, 1.342); zt = 1.364 + .010 * dr[:, 1]; rows = [(np.full(n, rt - .004), zt - .014), (np.full(n, rt - .002), zt), (np.full(n, rt + .0005), zt)]
    for t in (.14, .35, .6, .80, .92, 1): rows.append((np.full(n, rt + (Rb - rt) * t ** 1.9 + (.0015 if t > .9 else 0)), zt + (zs + .006 - zt) * t))
    rows.append((np.full(n, Rb + .004), zs - .010)); P = np.array([(*(c + dr[i] * r[i]), z[i]) for r, z in rows for i in range(n)]); T, pid = [], []
    for r in range(len(rows) - 1):
        for i in range(n): a, b, d, e = r * n + i, r * n + (i + 1) % n, (r + 1) * n + i, (r + 1) * n + (i + 1) % n; T += [(a, d, b), (b, d, e)]; pid += [-5 if r < 3 or r > 6 else -4] * 2
    near = lambda V, G: G[[int(np.argmin(((V - p) ** 2).sum(1))) for p in P]]
    w = np.repeat([0, 0, 0, .14, .35, .6, .80, .92, 1, 1], n)[:, None]; G = near(VH, GH) * (1 - w) + near(VA, GA) * w
    return P, np.array(T), G, pid, (lambda x, y: np.interp(math.atan2(y - c[1], x) % (2 * math.pi), np.append(an, 2 * math.pi), np.append(zs, zs[0])))


def ellipsoid(c, r, n=16, m=8):
    P = [(c[0] + r[0] * math.sin(math.pi * j / m) * math.cos(2 * math.pi * i / n), c[1] + r[1] * math.sin(math.pi * j / m) * math.sin(2 * math.pi * i / n), c[2] + r[2] * math.cos(math.pi * j / m)) for j in range(m + 1) for i in range(n)]; T = []
    for j in range(m):
        for i in range(n):
            a, b, d, e = j * n + i, j * n + (i + 1) % n, (j + 1) * n + i, (j + 1) * n + (i + 1) % n; T += ([(a, d, b)] if j else []) + ([(b, d, e)] if j < m - 1 else [])
    return np.array(P)[:], np.array([t for t in T])


def diadem(V, z0):
    """gold band with pointed ends along the lower edge of the flame headpiece"""
    X = np.linspace(-.066, .066, 25); lo = V[V[:, 2] < z0 + .016]; yy = np.array([min([-.102 * math.sqrt(1 - (x / .094) ** 2)] + [v[1] for v in lo if abs(v[0] - x) < .006]) for x in X])
    k = np.polyfit(X ** 2, yy, 1); y = k[0] * X ** 2 + k[1]; y -= max(0, (y - yy).max() * .7) + .002; print("KB diadem y", y[12].round(3), y[0].round(3)); P, T = [], []
    for x, yc in zip(X, y):
        h = .0145 * (1 - (abs(x) / .066) ** 2.2) + .0012
        for dz, dy in ((1, .010), (.9, .001), (.35, -.0015), (-.35, -.0015), (-.9, .001), (-1, .010)): P.append((x, yc + dy, z0 + h * dz - 1.0 * x * x))
    for i in range(24):
        for j in range(5): a, b = i * 6 + j, (i + 1) * 6 + j; T += [(a, a + 1, b), (b, a + 1, b + 1)]
    return np.array(P), np.array(T)


def src_colour(part, tex):
    H, W = tex.shape[:2]; u = part[2].mean(1); return tex[np.clip((u[:, 1] * H).astype(int), 0, H - 1), np.clip((u[:, 0] * W).astype(int), 0, W - 1)]


def cut_cuffs(o, d):
    import bmesh
    bm = bmesh.new(); bm.from_mesh(o.data)
    for sg in (1, -1):
        x = max(v.co.x * sg for v in bm.verts) - d
        bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(sg * x, 0, 0), plane_no=(sg, 0, 0), clear_outer=True); print("KB cuff", sg, "%.3f" % x)
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 3]); bm.to_mesh(o.data); bm.free()


def sleeve(o, VA, TA, cid):
    """the open wrist edge of the hand and the cuffs of the source are ragged: pull the hand's edge onto one ring and run it up the arm as a clean glove hem, over a narrow cuff or inside a wide one"""
    import bmesh
    bvh = BVHTree.FromPolygons(VA.tolist(), TA.tolist()); bm = bmesh.new(); bm.from_mesh(o.data)
    for sg in (1, -1):
        be = [e for e in bm.edges if e.is_boundary and all(v.co.x * sg > .3 for v in e.verts)]; x0 = min(v.co.x * sg for e in be for v in e.verts)
        ed = [e for e in be if all(v.co.x * sg < x0 + .035 for v in e.verts)]; vs = list({v for e in ed for v in e.verts}); cy, cz = (sum(v.co[k] for v in vs) / len(vs) for k in (1, 2)); R = []
        for dx in (-.004, .004, .012, .020):
            for v in vs:
                d = Vector((0, v.co.y - cy, v.co.z - cz)); r = d.length; d.normalize(); c = Vector((sg * (x0 - dx), cy, cz)); h, far = 0, 0
                while True:
                    hit = bvh.ray_cast(c + d * (h + 1e-4), d, .07 - h)
                    if hit[0] is None: break
                    h = (hit[0] - c).length; far = h
                if far: R.append(far / r)
        q = np.percentile(R, 92) if len(R) > 20 else 0; over = 0 < q < 1.45; sc = max(1.0, q + .06) if over else .8
        for dx, f in (((.002, .5 + .5 * sc), (.026, sc), (.026, sc - .12)) if over else ((.010, .9), (.040, sc))):
            geo = bmesh.ops.extrude_edge_only(bm, edges=ed)["geom"]; nv = [g for g in geo if isinstance(g, bmesh.types.BMVert)]; k0 = f / last if dx != .002 and over else f
            for v in nv: v.co = (sg * (x0 - dx), cy + (v.co.y - cy) * k0, cz + (v.co.z - cz) * k0)
            last = f; ns = set(nv); ed = [e for e in geo if isinstance(e, bmesh.types.BMEdge) and e.is_boundary and all(v in ns for v in e.verts)]
        print("KB sleeve", cid, sg, "cuff/hand %.2f" % q, "over" if over else "inside", len(ed))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:]); bm.to_mesh(o.data); bm.free()


def trim_neck(lows, ax, part, V, tex, cid):
    """drops the ragged skin scraps of the outfit around the neck and the hidden neck patch of the source (the head mesh has its own neck)"""
    import bmesh
    T, UV = part[1], part[2]; c = V[T].mean(1); bvh = BVHTree.FromPolygons(V.tolist(), T.tolist()); H, W = tex.shape[:2]; uc = UV.mean(1)
    col = tex[np.clip((uc[:, 1] * H).astype(int), 0, H - 1), np.clip((uc[:, 0] * W).astype(int), 0, W - 1)]
    skin = (col[:, 0] > col[:, 1] * 1.12) & (col[:, 0] < col[:, 1] * 2.3) & (col[:, 1] > col[:, 2] * 1.05) & (col[:, 0] - col[:, 2] > .10)
    skin &= ~((col[:, 1] - col[:, 2]) > (col[:, 0] - col[:, 1]) * 1.6)          # gold trim is yellower than skin
    for n in ("Armor", "Body"):
        bm = bmesh.new(); bm.from_mesh(lows[n].data); kill = []
        for f in bm.faces:
            p = f.calc_center_median()
            if n == "Body": hit = p.z > 1.29 and abs(p.x) < .1 and cid not in KEEP_NECK
            else: hit = p.z > 1.335 and math.hypot(p.x - ax[0], p.y - ax[1]) < .066 and skin[bvh.find_nearest(p)[2]]
            if n == "Armor" and cid == "tigra" and p.z > 1.385 and math.hypot(p.x - ax[0], p.y - ax[1]) < .10: hit = True     # scraps on the chin
            if n == "Armor" and cid in BAND and p.z > 1.335 and math.hypot(p.x - ax[0], p.y - ax[1]) < .048: hit = True
            if n == "Armor" and cid in FRONT and abs(p.x) < FRONT[cid][0] and p.y < ax[1] and math.hypot(p.x - ax[0], p.y - ax[1]) < FRONT[cid][1] and p.z > FRONT[cid][2]: hit = True
            if hit: kill.append(f)
        print("KB trim", cid, n, len(kill)); bmesh.ops.delete(bm, geom=kill, context="FACES"); bm.to_mesh(lows[n].data); bm.free()
B = "Bip01_"
MAP = {B + "Head": "head"}
for S, d in (("L_", "_l"), ("R_", "_r")):
    MAP.update({B + S + a: k + d for a, k in (("Clavicle", "clavicle"), ("UpperArm", "upperarm"), ("Forearm", "lowerarm"), ("Hand", "hand"),
                                              ("Thigh", "thigh"), ("Calf", "calf"), ("Foot", "foot"), ("Toe0", "ball"))})
TORSO = {B + "Pelvis": ["pelvis", "spine_01", "spine_02"], B + "Spine": ["spine_02", "spine_03"], B + "Spine1": ["spine_03", "spine_04"],
         B + "Spine2": ["spine_04", "spine_05"], B + "Neck": ["neck_01", "neck_02"]}


for cid in ids:
    t0 = time.time(); bpy.ops.wm.open_mainfile(filepath=WORK + "/Kachi_rig.blend")
    arm = bpy.data.objects["Armature"]; names = [b.name for b in arm.data.bones if not b.name.startswith("ponytail")]; col = {b: i for i, b in enumerate(names)}
    K = {b.name: np.array(b.head_local) for b in arm.data.bones}; kbody = bpy.data.objects["Body"]
    # ---- Kachi's hands: finger skin + glove shell
    kv = np.array([kbody.matrix_world @ v.co for v in kbody.data.vertices]); hv, hm = [], []
    mats = [m.name for m in kbody.data.materials]
    for p in kbody.data.polygons:
        if all(abs(kv[i, 0]) > .517 for i in p.vertices) and mats[p.material_index] != "Kachi_Cloth04": hv.append(list(p.vertices)); hm.append(p.material_index)
    used = sorted({i for f in hv for i in f}); re = {v: i for i, v in enumerate(used)}; HT = [[re[i] for i in f] for f in hv]; HV = kv[used]
    HG = np.zeros((len(used), len(names))); gn = {g.index: g.name for g in kbody.vertex_groups}
    for i, v in enumerate(used):
        for g in kbody.data.vertices[v].groups:
            if gn[g.group] in col: HG[i, col[gn[g.group]]] = g.weight
    for o in list(bpy.data.objects):
        if o != arm: bpy.data.objects.remove(o)
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=f"{SRC}/Kachi_{HEROES[cid]}.glb")
    new = {o.name.split(".")[0]: o for o in bpy.data.objects if o not in before and o.type == "MESH" and not o.name.startswith("Icosphere")}
    marm = next(o for o in bpy.data.objects if o not in before and o.type == "ARMATURE")
    marm.data.pose_position = "REST"; marm.animation_data_clear(); bpy.context.view_layer.update()
    M = {b.name: np.array(marm.matrix_world @ b.head_local) for b in marm.data.bones}; par = {b.name: b.parent.name if b.parent else None for b in marm.data.bones}
    known = set(MAP) | set(TORSO)
    def owner(b):
        while b and b not in known: b = par[b]
        return b or B + "Pelvis"
    parts = {n: mesh_arrays(o) for n, o in new.items()}
    if cid in MIRROR: parts["Headgear"] = mirror_headgear(parts["Headgear"], MIRROR[cid])
    body = [n for n in ("Armor", "Headgear", "Body", "Head", "Hair", "Gloves", "Fingers") if n in parts]
    zlo = min(parts[n][0][:, 2].min() for n in body); zhi = parts["Hair"][0][:, 2].max(); s = 1.65 / (zhi - zlo)
    off = np.array([0, K["foot_l"][1] - s * .5 * (M[B + "L_Foot"][1] + M[B + "R_Foot"][1]), -s * zlo]); M = {b: p * s + off for b, p in M.items()}
    # ---- limbs to Kachi's rest directions
    LIMB = {}
    for S, d in (("L_", "_l"), ("R_", "_r")):
        for a, c in (("UpperArm", "Forearm"), ("Forearm", "Hand"), ("Thigh", "Calf"), ("Calf", "Foot")):
            LIMB[B + S + a] = (B + S + c, K[MAP[B + S + c]] - K[MAP[B + S + a]])
    R, P = {}, {}
    for b in [b for b in M if b in known]:
        p = par[b]
        while p and p not in known: p = par[p]
        P[b] = M[b] if p is None else P[p] + R[p] @ (M[b] - M[p])
        R[b] = rot_between(M[LIMB[b][0]] - M[b], LIMB[b][1]) if b in LIMB else np.eye(3)
    W, V2 = {}, {}
    for n in body:
        o = new[n]; V = parts[n][0] * s + off; w = {b: np.zeros(len(V)) for b in known}; g2 = {g.index: owner(g.name) for g in o.vertex_groups}
        if n == "Headgear" and cid in MIRROR: w[B + "Head"][:] = 1
        for v in (() if n == "Headgear" and cid in MIRROR else o.data.vertices):
            for g in v.groups: w[g2[g.group]][v.index] += g.weight
        tot = sum(w.values()); w[B + "Pelvis"][tot < 1e-4] = 1; tot = np.maximum(tot, 1e-9) + (tot < 1e-4); w = {b: a / tot for b, a in w.items()}
        V2[n] = sum(w[b][:, None] * ((V - M[b]) @ R[b].T + P[b]) for b in known); W[n] = w
    dz = min(V2[n][:, 2].min() for n in body)
    for n in body: V2[n][:, 2] -= dz
    for b in P: P[b] = P[b] - np.array([0, 0, dz])
    # ---- slimmer neck (the source neck pokes through the collars); the chin and jaw stay
    ax = P[B + "Neck"][:2] * .5 + P[B + "Head"][:2] * .5
    for n in ("Head", "Body"):
        q = V2[n]; r = np.linalg.norm(q[:, :2] - ax, axis=1); k = r < (.066 if n == "Head" else .075); k &= q[:, 2] > 1.29
        f = NECK + (1 - NECK) * np.clip((q[:, 2] - 1.385) / .04, 0, 1); q[k, :2] = ax + (q[k, :2] - ax) * f[k, None]
    if cid in TILT:
        a = math.radians(TILT[cid]); c = np.array([0, V2["Hair"][:, 1].min() + .115, 1.50]); q = V2["Headgear"] - c       # faces -Y: up and back
        V2["Headgear"] = c + np.stack([q[:, 0], q[:, 1] * math.cos(a) + q[:, 2] * math.sin(a), -q[:, 1] * math.sin(a) + q[:, 2] * math.cos(a)], 1)
    # ---- Kachi's joints on this body (as in m10)
    T = {"root": K["root"]}
    for S, d in (("L_", "_l"), ("R_", "_r")):
        for a in ("UpperArm", "Forearm", "Hand", "Thigh", "Calf", "Foot", "Toe0"): T[MAP[B + S + a]] = P[B + S + a]
        ua = P[B + S + "UpperArm"]; T["clavicle" + d] = ua + (K["clavicle" + d] - K["upperarm" + d]) * abs(ua[0] / K["upperarm" + d][0])
        T["ball" + d] = T["foot" + d] + (K["ball" + d] - K["foot" + d]) * (T["foot" + d][2] / K["foot" + d][2])
        for b in K:
            if b.endswith(d) and b.split("_")[0] in ("thumb", "index", "middle", "ring", "pinky"): T[b] = T["hand" + d] + (K[b] - K["hand" + d]) * HAND_SCALE
    th, kth = (T["thigh_l"] + T["thigh_r"]) / 2, (K["thigh_l"] + K["thigh_r"]) / 2; neck, head = P[B + "Neck"], P[B + "Head"]
    f = (neck[2] - th[2]) / (K["neck_01"][2] - kth[2])
    for k in ["pelvis"] + [f"spine_0{i}" for i in range(1, 6)] + ["neck_01"]:
        t = (K[k][2] - kth[2]) / (K["neck_01"][2] - kth[2]); kline = kth[1] + t * (K["neck_01"][1] - kth[1]); line = th[1] + t * (neck[1] - th[1])
        T[k] = np.array([0, line + (K[k][1] - kline), th[2] + f * (K[k][2] - kth[2])])
    T["head"] = np.array([0, head[1], head[2]]); T["neck_02"] = (T["neck_01"] + T["head"]) / 2
    # ---- weights on Kachi's bones
    GW = {}
    for n in body:
        z = V2[n][:, 2]; G = np.zeros((len(z), len(names)))
        for b, w in W[n].items():
            if b in MAP: G[:, col[MAP[b]]] += w; continue
            ch, rem = TORSO[b], w.copy()
            for i in range(len(ch) - 1):
                mid = T[ch[i + 1]][2]; h = .5 * (mid - T[ch[i]][2]); up = np.clip((z - mid + h) / max(2 * h, 1e-4), 0, 1); G[:, col[ch[i]]] += rem * (1 - up); rem = rem * up
            G[:, col[ch[-1]]] += rem
        GW[n] = G
    if cid in COLLAR:
        sg, rad, z0 = COLLAR[cid]; A = parts["Armor"]; V, t, uv, G = V2["Armor"], A[1], A[2], GW["Armor"]; c = V[t].mean(1); k = (np.hypot(c[:, 0], c[:, 1] - ax[1]) < rad) & (c[:, 2] > z0)
        good = k & (c[:, 0] * sg > 0); bad = k & ~good; swap = [col[b[:-2] + {"_l": "_r", "_r": "_l"}[b[-2:]]] if b[-2:] in ("_l", "_r") else i for i, b in enumerate(names)]
        Vg = V.copy(); far = Vg[:, 0] * sg < 0; gv = np.unique(t[good]); Vg[gv[far[gv]], 0] = 0; V2["Armor"] = np.concatenate([Vg, Vg * [-1, 1, 1]]); GW["Armor"] = np.concatenate([G, G[:, swap]]); m = t[good][:, ::-1] + len(V)
        parts["Armor"] = (V2["Armor"], np.concatenate([t[~bad], m]), np.concatenate([uv[~bad], uv[good][:, ::-1]])); print("KB collar", cid, int(good.sum()), "mirrored", int(bad.sum()), "dropped")
    tex = {n: pixels(next(x.image for x in new[n].data.materials[0].node_tree.nodes if x.type == "TEX_IMAGE")) for n in body}
    tick("arrays")
    if cid == "ember": V2["Headgear"] = V2["Headgear"] + (0, .036, 0)      # sits on the hair, not in front of it
    if cid in ("tigra", "raven", "ember"):       # headgear repairs on the source triangles
        A = parts["Headgear"]; V = V2["Headgear"]; c = V[A[1]].mean(1); q = src_colour(A, tex["Headgear"])
        if cid == "tigra":               # brown scraps under the band; band as wide as the hair
            bad = (q[:, 0] > q[:, 1] * 1.18) & (q[:, 0] > .12) & (c[:, 2] < 1.522); V2["Headgear"] = V * (.88, .84, 1) + (0, -.0055, 0); q = 1 - np.array([.17, .03]) * np.clip((V[:, 2:] - 1.522) / .058, 0, 1.1); V2["Headgear"][:, :2] = (V2["Headgear"][:, :2] - (0, -.003)) * q + (0, -.003)      # narrower at the top like the skull
        elif cid == "raven": bad = (q.mean(1) > .30) & (c[:, 1] > 0)            # pale lining sheet behind the hair
        else: bad = c[:, 2] < 1.531
        parts["Headgear"] = (A[0], A[1][~bad], A[2][~bad]); print("KB headgear", cid, int(bad.sum()), "of", len(bad), "dropped")
    # ---- low meshes
    lows = {n: make_mesh(n, V2[n], parts[n][1], parts[n][2], GW[n], names) for n in body if n not in ("Gloves", "Fingers")}
    occ = [(V2[n], parts[n][1]) for n in ("Armor", "Headgear", "Body", "Head") if n in lows]; stat = {}
    for n, o in lows.items(): weld(o)
    trim_neck(lows, ax, parts["Armor"], V2["Armor"], tex["Armor"], cid)
    extra = {}
    if cid in GORGET:
        Rb, c1, c2 = GORGET[cid]; P_, T_, G_, pd, zsf = gorget(V2["Armor"], parts["Armor"][1], GW["Armor"], V2["Head"], GW["Head"], Rb); import bmesh
        bm = bmesh.new(); bm.from_mesh(lows["Armor"].data); rr = lambda p: math.hypot(p.x, p.y - .011)
        kill = {f for f in bm.faces for p in [f.calc_center_median()] if p.z < 1.44 and (rr(p) < Rb and p.z > zsf(p.x, p.y) + .003 or max(rr(v.co) for v in f.verts) < Rb - .002 and p.z > zsf(p.x, p.y) - (.006 if cid == "glacia" else .03) or cid == "tigra" and p.z > 1.365 and rr(p) < .12 and p.y < -.03)}
        seen = set(kill)                 # crumbs left hanging round the new collar
        for f in bm.faces:
            if f in seen: continue
            comp, q = [], [f]; seen.add(f)
            while q:
                g = q.pop(); comp.append(g); new = {h for v in g.verts for h in v.link_faces if h not in seen}; seen |= new; q += new
            m = sum((g.calc_center_median() for g in comp), Vector()) / len(comp)
            if len(comp) < 60 and rr(m) < Rb + .03 and m.z > (1.33 if cid == "glacia" else 1.28) and sum(g.calc_area() for g in comp) < 4e-4: kill |= set(comp); print("KB crumb", cid, len(comp), [round(x, 3) for x in m])
        kill = list(kill)
        print("KB gorget", cid, len(kill), "dropped"); bmesh.ops.delete(bm, geom=kill, context="FACES"); bm.to_mesh(lows["Armor"].data); bm.free()
        extra["Gorget"] = (P_, T_, G_, pd); cols4 = {-4: np.array(c1), -5: np.array(c2)}
    else: cols4 = {}
    hw = np.zeros(len(names)); hw[col["head"]] = 1
    if cid in BOSS: P_, T_ = ellipsoid(*BOSS[cid][:2]); extra["Boss"] = (P_, T_, np.tile(hw, (len(P_), 1)), [-6] * len(T_)); cols4[-6] = np.array(BOSS[cid][2])
    if cid == "ember": P_, T_ = diadem(V2["Headgear"], 1.543); extra["Diadem"] = (P_, T_, np.tile(hw, (len(P_), 1)), [-6] * len(T_)); cols4[-6] = np.array((.80, .56, .20))
    if cid in CUFF: cut_cuffs(lows["Armor"], CUFF[cid])
    if cid == "raven":               # bare belly: the source is a few big triangles
        import bmesh
        bm = bmesh.new(); bm.from_mesh(lows["Body"].data); bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=1, smooth=1.0, use_grid_fill=True); bmesh.ops.triangulate(bm, faces=bm.faces[:])
        bmesh.ops.smooth_vert(bm, verts=[v for v in bm.verts if not v.is_boundary], factor=.5, use_axis_x=True, use_axis_y=True, use_axis_z=True); print("KB belly", len(bm.faces)); bm.to_mesh(lows["Body"].data); bm.free()
    stat["hidden"] = {n: drop_hidden(lows[n], occ + ([(V2["Hair"], parts["Hair"][1])] if n == "Head" else []), keep=(lambda p: p.z < 1.43 and math.hypot(p.x - ax[0], p.y - ax[1]) < (.12 if cid == "tigra" else .07)) if n == "Head" else None) for n in ("Armor", "Body", "Head", "Headgear") if n in lows}
    nh = decimate(lows["Head"], TRIS["head"]); nr = decimate(lows["Hair"], TRIS["hair"]); ng = decimate(lows["Headgear"], TRIS["headgear"]); nhand = 0; cols = {}
    if "Gloves" in parts:
        side = np.sign(HV[:, 0]); V = np.empty_like(HV)
        for d, sg in (("_l", 1), ("_r", -1)): k = side == sg; V[k] = T["hand" + d] + (HV[k] - K["hand" + d]) * HAND_SCALE
        me = bpy.data.meshes.new("Hands"); me.from_pydata(V.tolist(), [], HT); me.uv_layers.new(name="UVMap"); ho = bpy.data.objects.new("Hands", me); bpy.context.scene.collection.objects.link(ho)
        for k, b in enumerate(names):
            idx = np.nonzero(HG[:, k] > 1e-3)[0]
            if len(idx):
                g = ho.vertex_groups.new(name=b)
                for i in idx: g.add([int(i)], float(HG[i, k]), "REPLACE")
        skin = mats.index("Kachi_BodySkin")
        fing = [i for i, b in enumerate(names) if b.split("_")[0] in ("thumb", "index", "middle", "ring", "pinky") and "metacarpal" not in b]
        me.materials.append(None); me.materials.append(None); me.polygons.foreach_set("material_index", [0 if m == skin and HG[f][:, fing].sum() / len(f) > .5 else 1 for m, f in zip(hm, HT)])
        weld(ho, 1e-5); sleeve(ho, V2["Armor"], parts["Armor"][1], cid); nhand = decimate(ho, TRIS["hands"]); lows["Hands"] = ho
        def mean_col(n):
            V, t, uv = parts[n]; H, Wd = tex[n].shape[:2]; c = uv.mean(1); return np.median(tex[n][np.clip((c[:, 1] * H).astype(int), 0, H - 1), np.clip((c[:, 0] * Wd).astype(int), 0, Wd - 1)], 0)
        glove = mean_col("Gloves"); cols = {-1: mean_col("Fingers") if "Fingers" in parts else glove, -2: glove}
    nb = 0
    for k, (P_, T_, G_, pd) in extra.items(): lows[k] = make_mesh(k, P_, T_, np.zeros((len(T_), 3, 2), np.float32), G_, names)
    cols.update(cols4); ne = sum(len(x[1]) for x in extra.values())
    if cid in BAND: lows["Band"] = make_mesh("Band", *neckband(V2["Head"], GW["Head"], names), names); cols[-3] = np.array(BAND[cid]); nb = len(lows["Band"].data.polygons)
    left = TRIS["total"] - nh - nr - ng - nhand - len(lows["Body"].data.polygons); na = decimate(lows["Armor"], left - max(0, ne - 100))
    tick("decimated")
    # ---- armour atlas
    order = [n for n in ("Armor", "Headgear", "Body", "Hands", "Gorget", "Boss", "Diadem", "Band") if n in lows]; pid = []
    for i, n in enumerate(order):
        o = lows[n]; pid += ([-1 - p.material_index for p in o.data.polygons] if n == "Hands" else [-3] * len(o.data.polygons) if n == "Band" else extra[n][3] if n in extra else [i] * len(o.data.polygons)); o.data.materials.clear()
    activate(lows["Armor"])
    for n in order: lows[n].select_set(True)
    bpy.ops.object.join(); low = lows["Armor"]; pid = np.array(pid)
    at = low.data.attributes.new("part", "INT", "FACE"); at.data.foreach_set("value", pid.astype(np.int32))
    nch = charts(low); tick("charts"); uvd = low.data.uv_layers[0].data
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.unwrap(method="ANGLE_BASED", fill_holes=True, margin=0); bpy.ops.object.mode_set(mode="OBJECT"); rescue(low); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.average_islands_scale(); bpy.ops.object.mode_set(mode="OBJECT")
    density(low, pid, order); tick("unwrapped")
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, rotate_method="ANY", scale=True, margin_method="SCALED", margin=.0012, shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    tick("packed")
    src = {i: (V2[n], parts[n][1], parts[n][2], tex[n]) for i, n in enumerate(order) if n not in ("Hands", "Band") and n not in extra}
    img, fillr = bake(low, pid, src, ATLAS, cols, skip=SKIN_HOLE.get(cid)); dtex = f"{OUT}/T_KachiClass_{cid}_D.png"; save_png(img, dtex)
    tick("baked")
    # ---- face + hair (shared texture)
    activate(lows["Head"]); hu = lows["Head"].data.uv_layers[0].data; ru = lows["Hair"].data.uv_layers[0].data
    kx = ((0, .20, .78, 1), (.004, .045, .745, .80)); ky = ((0, .42, .86, 1), (.40, .425, .965, .996))
    def remap(u, hair): return (u[0] * .99 + .005, u[1] * .385 + .004) if hair else (warp(u[0], kx), warp(u[1], ky))
    for x in hu: x.uv = remap(x.uv, False)
    for x in ru: x.uv = remap(x.uv, True)
    htex = f"{OUT}/T_KachiClass_NewHead_D.png"
    if not os.path.exists(htex) or "--head" in sys.argv:
        Y, X = np.meshgrid((np.arange(2048) + .5) / 2048, (np.arange(2048) + .5) / 2048, indexing="ij"); A = np.zeros((2048, 2048, 3), np.float32)
        def samp(t, u, v): H, Wd = t.shape[:2]; return t[np.clip((v * H).astype(int), 0, H - 1), np.clip((u * Wd).astype(int), 0, Wd - 1)]
        hk = Y < .395; A[hk] = samp(tex["Hair"], np.clip((X[hk] - .005) / .99, 0, 1), np.clip((Y[hk] - .004) / .385, 0, 1))
        fk = ~hk; A[fk] = samp(tex["Head"], np.interp(X[fk], kx[1], kx[0]), np.interp(Y[fk], ky[1], ky[0]))
        save_png(A.reshape(1024, 2, 1024, 2, 3).mean((1, 3)), htex)
    lows["Hair"].select_set(True); lows["Head"].select_set(True); bpy.ops.object.join(); hd = lows["Head"]
    for o in (low, hd): o.data.materials.clear()
    mb, mh = bpy.data.materials.new("ClassBody"), bpy.data.materials.new("Kachi_ClassHead")
    for m, pth in ((mb, dtex), (mh, htex)):
        m.use_nodes = True; nt = m.node_tree; ti = nt.nodes.new("ShaderNodeTexImage"); ti.image = bpy.data.images.load(pth); nt.links.new(ti.outputs[0], next(x for x in nt.nodes if x.type == "BSDF_PRINCIPLED").inputs["Base Color"])
    low.data.materials.append(mb); hd.data.materials.append(mh)
    for o, ang in ((low, .9), (hd, 1.3)): activate(o); bpy.ops.object.shade_smooth_by_angle(angle=ang)
    if "Body" in order:              # bare skin has no hard edges
        sk = {tuple(sorted(k)) for p in low.data.polygons if pid[p.index] == order.index("Body") for k in p.edge_keys}
        for e in low.data.edges:
            if tuple(sorted(e.vertices)) in sk: e.use_edge_sharp = False
    activate(low); hd.select_set(True); bpy.ops.object.join(); mesh = low; mesh.name = mesh.data.name = f"SKM_Kachi_{cid}"
    activate(mesh)
    for g in list(mesh.vertex_groups):
        if g.name not in col: mesh.vertex_groups.remove(g)
    bpy.ops.object.vertex_group_clean(group_select_mode="ALL", limit=.02); bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=4); bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)
    bare = [v.index for v in mesh.data.vertices if not v.groups]
    for n in names:
        if n not in mesh.vertex_groups: mesh.vertex_groups.new(name=n)
    # ---- armature
    for o in list(bpy.data.objects):
        if o not in (arm, mesh): bpy.data.objects.remove(o)
    activate(arm); bpy.ops.object.mode_set(mode="EDIT")
    for eb in arm.data.edit_bones: eb.use_connect = False
    for eb in list(arm.data.edit_bones):
        if eb.name.startswith("ponytail"): arm.data.edit_bones.remove(eb); continue
        dl = Vector(T[eb.name]) - eb.head; h, t, r = eb.head + dl, eb.tail + dl, eb.roll; eb.head, eb.tail = h, t; eb.roll = r
    bpy.ops.object.mode_set(mode="OBJECT"); mesh.parent = arm; mesh.modifiers.new("Armature", "ARMATURE").object = arm
    # joints for the weapon step: middle of the closed fist exactly as UKWGripMeshComponent::FistOffset computes it (y up = -Blender y there, same plane)
    fist = {d: [float(T["middle_01" + d][0] + (-.012 if d == "_l" else .012)), float(T["hand" + d][1]), float(T["middle_01" + d][2] - .024)] for d in ("_l", "_r")}
    jp = OUT + f"/Kachi_{cid}_fit.json"
    json.dump(dict(scale=float(s), offset=off.tolist(), dz=float(dz), src_hand={d: M[B + S + "Hand"].tolist() for S, d in (("L_", "_l"), ("R_", "_r"))}, hand={d: T["hand" + d].tolist() for d in ("_l", "_r")},
                   fist=fist, skin=[float(x) for x in cols.get(-1, (0, 0, 0))]), open(jp, "w"), indent=1)
    bpy.ops.wm.save_as_mainfile(filepath=f"{OUT}/Kachi_{cid}.blend")
    arm.select_set(True); mesh.select_set(True); bpy.context.view_layer.objects.active = arm; arm.scale = (100, 100, 100); bpy.context.view_layer.update()
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True); bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.ops.export_scene.fbx(filepath=f"{OUT}/SKM_Kachi_{cid}.fbx", use_selection=True, object_types={"ARMATURE", "MESH"}, apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE",
        global_scale=1.0, axis_forward="Z", axis_up="Y", use_mesh_modifiers=False, mesh_smooth_type="FACE", use_tspace=False, add_leaf_bones=False, primary_bone_axis="Y",
        secondary_bone_axis="X", use_armature_deform_only=False, armature_nodetype="NULL", bake_anim=False, path_mode="STRIP", embed_textures=False)
    print("KB", cid, "tris", len(mesh.data.polygons), dict(head=nh, hair=nr, headgear=ng, hands=nhand, armor=na), "hidden", stat["hidden"], "charts", nch, "atlas fill %.2f" % fillr, "bare", len(bare), "scale %.3f" % s, "%.0fs" % (time.time() - t0))
