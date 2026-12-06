# Kachi rebuild (Blender 5.2, headless):
#   VRM (glTF) mesh  ->  strip the VRM armature  ->  new UE5-mannequin-named skeleton fitted to Kachi
#   -> fresh skin weights (heat/automatic weights on a welded proxy + custom ponytail weights)
#   -> FBX for Unreal + textures + material table.
# Run:  blender -b --factory-startup --python-exit-code 1 -P k10_build_kachi.py
# Outputs (WORK dir): SKM_Kachi.fbx, Kachi_rig.blend, textures\*.png, kachi_materials.json, kachi_skeleton.json
import bpy, bmesh, mathutils, math, os, sys, json, collections
import mathutils.bvhtree, mathutils.interpolate, mathutils.kdtree
sys.path.insert(0, os.path.dirname(__file__))
from kb_common import *

V = mathutils.Vector
TARGET_HEIGHT = 1.65          # metres, top of hair
N_PONY = 8                    # ponytail_01..08
MANNY_JSON = os.path.join(WORK, "manny", "manny_skeleton.json")

clear_scene()
bpy.ops.import_scene.gltf(filepath=SRC_GLB)
vrm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
body, face, hair = bpy.data.objects['Body'], bpy.data.objects['Face'], bpy.data.objects['Hair']
meshes = [body, face, hair]

# ---------------------------------------------------------------- scale
top = max((o.matrix_world @ V(c)).z for o in meshes for c in o.bound_box)
S = TARGET_HEIGHT / top
print("KB scale", S, "orig height", top)
# the VRM faces +Y in Blender; rotate 180 deg so Kachi faces -Y (Blender front) => +Y in Unreal, left side at +X (like SKM_Manny)
ROT = mathutils.Matrix.Rotation(math.pi, 3, 'Z')
J = {b.name: ROT @ ((vrm.matrix_world @ b.head_local) * S) for b in vrm.data.bones}

# ---------------------------------------------------------------- segmentation from the VRM data (which verts are ponytail)
def dominant_groups(o):
    names = {g.index: g.name for g in o.vertex_groups}
    out = {}
    for v in o.data.vertices:
        if v.groups:
            g = max(v.groups, key=lambda g: g.weight)
            out[v.index] = names[g.group]
    return out
hdom = dominant_groups(hair)
pony_verts = {i for i, n in hdom.items() if n.startswith("J_Sec_Hair") and n[-3:] in ("_08", "_09", "_10")}
print("KB ponytail verts", len(pony_verts))

# ---------------------------------------------------------------- strip VRM rig
for o in meshes:
    for m in list(o.modifiers):
        o.modifiers.remove(m)
    mw = o.matrix_world.copy()
    o.parent = None
    o.matrix_world = mw
    o.vertex_groups.clear()
for o in list(bpy.data.objects):
    if o not in meshes:
        bpy.data.objects.remove(o, do_unlink=True)
for o in meshes:
    o.scale = (S, S, S)
    o.rotation_mode = "XYZ"
    o.rotation_euler = (0, 0, math.pi)
    o.location = (0, 0, 0)
    bpy.context.view_layer.objects.active = o
    for x in meshes: x.select_set(x == o)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

# ---------------------------------------------------------------- joints
manny = {b["name"]: b for b in json.load(open(MANNY_JSON))}
def mg(n): return V(manny[n]["global"]["t"])
# spine fractions along pelvis->neck_01 (Manny, by height)
mz0, mz1 = mg("pelvis").z, mg("neck_01").z
spine_frac = {n: (mg(n).z - mz0) / (mz1 - mz0) for n in ["spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]}

def along(points, f):
    """point at fraction f of the arc length of a polyline"""
    L = [0.0]
    for a, b in zip(points, points[1:]): L.append(L[-1] + (b - a).length)
    t = f * L[-1]
    for i in range(len(points) - 1):
        if t <= L[i + 1] or i == len(points) - 2:
            u = (t - L[i]) / max(1e-9, L[i + 1] - L[i])
            return points[i].lerp(points[i + 1], u)

spine_poly = [J["J_Bip_C_Hips"], J["J_Bip_C_Spine"], J["J_Bip_C_Chest"], J["J_Bip_C_UpperChest"], J["J_Bip_C_Neck"]]
P = {}   # name -> head position
T = {}   # name -> tail position (only where not = child head)
PARENT = {}
def add(name, parent, pos):
    P[name] = V(pos); PARENT[name] = parent

add("root", None, (0, 0, 0)); T["root"] = V((0, 0.25, 0))
add("pelvis", "root", J["J_Bip_C_Hips"])
prev = "pelvis"
for n in ["spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]:
    add(n, prev, along(spine_poly, spine_frac[n])); prev = n
add("neck_01", "spine_05", J["J_Bip_C_Neck"])
add("neck_02", "neck_01", J["J_Bip_C_Neck"].lerp(J["J_Bip_C_Head"], 0.5))
add("head", "neck_02", J["J_Bip_C_Head"])
T["head"] = V((J["J_Bip_C_Head"].x, J["J_Bip_C_Head"].y, TARGET_HEIGHT - 0.02))
T["pelvis"] = P["spine_01"] if (P["spine_01"] - P["pelvis"]).length > 0.03 else P["pelvis"] + V((0, 0, 0.08))

FING = {"index": "Index", "middle": "Middle", "ring": "Ring", "pinky": "Little"}
for side, S_ in (("l", "L"), ("r", "R")):
    vb = lambda n: J["J_Bip_%s_%s" % (S_, n)]
    add("clavicle_" + side, "spine_05", vb("Shoulder"))
    add("upperarm_" + side, "clavicle_" + side, vb("UpperArm"))
    add("lowerarm_" + side, "upperarm_" + side, vb("LowerArm"))
    add("hand_" + side, "lowerarm_" + side, vb("Hand"))
    T["hand_" + side] = vb("Middle1")
    add("thumb_01_" + side, "hand_" + side, vb("Thumb1"))
    add("thumb_02_" + side, "thumb_01_" + side, vb("Thumb2"))
    add("thumb_03_" + side, "thumb_02_" + side, vb("Thumb3"))
    T["thumb_03_" + side] = vb("Thumb3") + (vb("Thumb3") - vb("Thumb2")) * 0.9
    for f, F in FING.items():
        f1 = vb(F + "1")
        add("%s_metacarpal_%s" % (f, side), "hand_" + side, vb("Hand").lerp(f1, 0.35) + V((0, (f1.y - vb("Hand").y) * 0.65, 0)))
        add("%s_01_%s" % (f, side), "%s_metacarpal_%s" % (f, side), f1)
        add("%s_02_%s" % (f, side), "%s_01_%s" % (f, side), vb(F + "2"))
        add("%s_03_%s" % (f, side), "%s_02_%s" % (f, side), vb(F + "3"))
        T["%s_03_%s" % (f, side)] = vb(F + "3") + (vb(F + "3") - vb(F + "2")) * 0.85
    add("thigh_" + side, "pelvis", vb("UpperLeg"))
    add("calf_" + side, "thigh_" + side, vb("LowerLeg"))
    add("foot_" + side, "calf_" + side, vb("Foot"))
    add("ball_" + side, "foot_" + side, vb("ToeBase"))
    # toe tip from the shoe geometry
    tb = vb("ToeBase")
    cand = [v.co for v in body.data.vertices if abs(v.co.x - tb.x) < 0.05 and v.co.z < 0.07]
    tipy = min(c.y for c in cand) if cand else tb.y - 0.06
    T["ball_" + side] = V((tb.x, tipy + 0.01, tb.z))

# ---- ponytail centreline from the ponytail vertices
pv = [hair.data.vertices[i].co.copy() for i in pony_verts]
zmax, zmin = max(c.z for c in pv), min(c.z for c in pv)
NB = 14
cent = []
for k in range(NB):
    z0 = zmax - (zmax - zmin) * k / NB
    z1 = zmax - (zmax - zmin) * (k + 1) / NB
    sel = [c for c in pv if z1 <= c.z <= z0]
    if sel:
        cent.append(sum(sel, V()) / len(sel))
# tie point: where the ponytail leaves the head (top-back of the skull), take the VRM chain-10 root for it
tie = J["J_Sec_Hair1_10"].copy()
poly = [tie] + [c for c in cent if c.z < tie.z - 0.03]
poly[-1] = V((poly[-1].x, poly[-1].y, zmin + 0.01))
pts = [along(poly, i / N_PONY) for i in range(N_PONY + 1)]
prev = "head"
for i in range(N_PONY):
    n = "ponytail_%02d" % (i + 1)
    add(n, prev, pts[i]); prev = n
T["ponytail_%02d" % N_PONY] = pts[N_PONY]
print("KB ponytail pts", [tuple(round(x, 3) for x in p) for p in pts])

# ---------------------------------------------------------------- armature
CHILD = {"pelvis": "spine_01", "spine_05": "neck_01", "neck_01": "neck_02", "neck_02": "head",
         "clavicle_l": "upperarm_l", "clavicle_r": "upperarm_r"}
arm_data = bpy.data.armatures.new("Armature")
arm = bpy.data.objects.new("Armature", arm_data)
bpy.context.scene.collection.objects.link(arm)
bpy.context.view_layer.objects.active = arm
for o in bpy.data.objects: o.select_set(o == arm)
bpy.ops.object.mode_set(mode='EDIT')
eb = arm_data.edit_bones
order = list(P.keys())
for n in order:
    b = eb.new(n)
    b.head = P[n]
    if n in T:
        tail = T[n]
    else:
        kids = [k for k in order if PARENT.get(k) == n]
        c = CHILD.get(n) or (kids[0] if kids else None)
        tail = P[c] if c else P[n] + V((0, 0, 0.05))
    if (tail - b.head).length < 0.004:
        tail = b.head + V((0, 0, 0.02))
    b.tail = tail
for n in order:
    if PARENT[n]:
        eb[n].parent = eb[PARENT[n]]
        eb[n].use_connect = False
# rolls: Z axis forward (+Y) for the trunk/legs/ponytail, up (+Z) for arms and fingers
for b in eb:
    d = (b.tail - b.head).normalized()
    up = V((0, 0, 1)) if abs(d.z) < 0.7 else V((0, 1, 0))
    b.align_roll(up)
bpy.ops.object.mode_set(mode='OBJECT')
arm_data.display_type = 'STICK'

# ---------------------------------------------------------------- skin weights
DEFORM = [n for n in order if n != "root"]
NON_PONY = [n for n in DEFORM if not n.startswith("ponytail")]

def set_deform(names):
    for b in arm_data.bones:
        b.use_deform = b.name in names

# proxy = welded copy of the SKIN only (body skin + face skin) so the heat solver sees one connected surface.
# Clothes/accessories then copy weights from the nearest point on that skin surface (classic cloth transfer).
SKIN_MATS = ("N00_000_00_Body_00_SKIN", "N00_000_00_Face_00_SKIN")
proxy_me = bpy.data.meshes.new("Proxy")
bm = bmesh.new()
for o in (body, face):
    tmp = bmesh.new(); tmp.from_mesh(o.data)
    keep_idx = {i for i, m in enumerate(o.data.materials) if m and any(m.name.startswith(k) for k in SKIN_MATS)}
    bmesh.ops.delete(tmp, geom=[f for f in tmp.faces if f.material_index not in keep_idx], context='FACES')
    me_tmp = bpy.data.meshes.new("tmp"); tmp.to_mesh(me_tmp); tmp.free()
    bm.from_mesh(me_tmp); bpy.data.meshes.remove(me_tmp)
bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=2e-4)
bmesh.ops.triangulate(bm, faces=bm.faces)
bm.to_mesh(proxy_me); bm.free()
proxy = bpy.data.objects.new("Proxy", proxy_me)
bpy.context.scene.collection.objects.link(proxy)
print("KB skin proxy verts", len(proxy_me.vertices))

set_deform(NON_PONY)
for o in bpy.data.objects: o.select_set(o in (proxy, arm))
bpy.context.view_layer.objects.active = arm
bpy.ops.object.parent_set(type='ARMATURE_AUTO')
print("KB proxy groups", len(proxy.vertex_groups))
pnames = {g.index: g.name for g in proxy.vertex_groups}
PW = [{pnames[g.group]: g.weight for g in v.groups if g.weight > 0.001} for v in proxy_me.vertices]
nzero = sum(1 for w in PW if not w)
print("KB proxy verts without weights", nzero)
bvh = mathutils.bvhtree.BVHTree.FromPolygons([v.co for v in proxy_me.vertices], [tuple(p.vertices) for p in proxy_me.polygons])
TRI = [tuple(p.vertices) for p in proxy_me.polygons]
def proxy_weights(co):
    loc, nrm, fi, dist = bvh.find_nearest(co)
    tri = TRI[fi]
    bw = mathutils.interpolate.poly_3d_calc([proxy_me.vertices[i].co for i in tri], loc)
    out = collections.defaultdict(float)
    for i, b in zip(tri, bw):
        for n, w in PW[i].items(): out[n] += w * b
    return dict(out)

def assign(o, weights_per_vert):
    o.vertex_groups.clear()
    groups = {}
    for vi, wd in weights_per_vert.items():
        tot = sum(wd.values())
        if tot <= 0: wd = {"head": 1.0}; tot = 1.0
        items = sorted(wd.items(), key=lambda x: -x[1])[:4]
        tot = sum(w for _, w in items)
        for n, w in items:
            if w / tot < 0.01: continue
            g = groups.get(n) or o.vertex_groups.new(name=n)
            groups[n] = g
            g.add([vi], w / tot, 'REPLACE')

mat_name = lambda o, p: o.data.materials[p.material_index].name if o.data.materials else ""
def vert_materials(o):
    m = {}
    for p in o.data.polygons:
        for vi in p.vertices: m[vi] = mat_name(o, p)
    return m

head_z = P["head"].z
# BODY
bm_mat = vert_materials(body)
W = {}
for v in body.data.vertices:
    mn = bm_mat.get(v.index, "")
    if "HairBack" in mn:
        W[v.index] = {"head": 1.0}
    elif "Shoes" in mn and v.co.z < P["foot_l"].z + 0.04:
        side = "l" if v.co.x > 0 else "r"
        by = P["ball_" + side].y
        f = max(0.0, min(1.0, ((by + 0.025) - v.co.y) / 0.05))
        W[v.index] = {"foot_" + side: 1 - f, "ball_" + side: f}
    else:
        W[v.index] = proxy_weights(v.co)
assign(body, W)
# FACE: everything above the jaw pivot is rigid head; seam verts copy the body/neck weights
fm = vert_materials(face)
W = {}
for v in face.data.vertices:
    if v.co.z > head_z + 0.01 or "Face_00_SKIN" not in fm.get(v.index, ""):
        W[v.index] = {"head": 1.0}
    else:
        w = proxy_weights(v.co)
        f = max(0.0, min(1.0, (v.co.z - (head_z - 0.03)) / 0.04))
        w = {k: x * (1 - f) for k, x in w.items()}
        w["head"] = w.get("head", 0) + f
        W[v.index] = w
assign(face, W)
# HAIR: head + ponytail chain along the centreline
segs = [(pts[i], pts[i + 1]) for i in range(N_PONY)]
def chain_param(co):
    best = (1e9, 0.0)
    for i, (a, b) in enumerate(segs):
        ab = b - a
        t = max(0.0, min(1.0, (co - a).dot(ab) / ab.length_squared))
        d = (a + ab * t - co).length
        if d < best[0]: best = (d, i + t)
    return best[1]
W = {}
for v in hair.data.vertices:
    if v.index not in pony_verts:
        W[v.index] = {"head": 1.0}; continue
    u = chain_param(v.co)           # 0..N_PONY
    w = {}
    if u < 0.35:
        w["head"] = 1.0 - u / 0.35 * 0.6
        w["ponytail_01"] = u / 0.35 * 0.6
    else:
        # tent weights centred on the middle of each segment
        c = u - 0.5
        i0 = max(0, min(N_PONY - 1, int(math.floor(c))))
        i1 = min(N_PONY - 1, i0 + 1)
        f = max(0.0, min(1.0, c - i0))
        w["ponytail_%02d" % (i0 + 1)] = 1 - f
        w["ponytail_%02d" % (i1 + 1)] = w.get("ponytail_%02d" % (i1 + 1), 0) + f
        if u < 1.0:   # soften the root
            w = {k: x * 0.6 for k, x in w.items()}; w["head"] = 0.4 + (1.0 - u) * 0.4
    W[v.index] = w
assign(hair, W)

bpy.data.objects.remove(proxy, do_unlink=True)

# ---------------------------------------------------------------- UE-compatible bone orientations
# Target (Unreal component space) rotation of every bone = Manny's rotation for that bone, minimally re-aimed so its
# bone axis points at Kachi's child joint; bones without a matching child keep Manny's rotation relative to the parent.
# Unreal <- Blender (this export path): position (x, -y, z)*100, rotation R_ue = M R_b M with M = diag(1,-1,1).
Mq = mathutils.Matrix(((1, 0, 0), (0, -1, 0), (0, 0, 1)))
def ue(p): return V((p.x, -p.y, p.z))
def mq(n):
    q = manny[n]["global"]["q"]; return mathutils.Quaternion((q[3], q[0], q[1], q[2]))
AIM = {"pelvis": "spine_01", "spine_01": "spine_02", "spine_02": "spine_03", "spine_03": "spine_04", "spine_04": "spine_05",
       "spine_05": "neck_01", "neck_01": "neck_02", "neck_02": "head"}
for sd in "lr":
    AIM.update({"clavicle_" + sd: "upperarm_" + sd, "upperarm_" + sd: "lowerarm_" + sd, "lowerarm_" + sd: "hand_" + sd,
                "hand_" + sd: "middle_metacarpal_" + sd, "thumb_01_" + sd: "thumb_02_" + sd, "thumb_02_" + sd: "thumb_03_" + sd,
                "thigh_" + sd: "calf_" + sd, "calf_" + sd: "foot_" + sd})
    for f in ("index", "middle", "ring", "pinky"):
        AIM.update({"%s_metacarpal_%s" % (f, sd): "%s_01_%s" % (f, sd), "%s_01_%s" % (f, sd): "%s_02_%s" % (f, sd),
                    "%s_02_%s" % (f, sd): "%s_03_%s" % (f, sd)})
RT = {}      # target UE rotation (Quaternion)
DELTA = {}   # re-aim delta
for n in order:
    if n == "root":
        RT[n] = mathutils.Quaternion(); DELTA[n] = mathutils.Quaternion(); continue
    par = PARENT[n]
    if n.startswith("ponytail"):
        prevq = RT[par]
        x_prev = prevq @ V((1, 0, 0))
        kid = "ponytail_%02d" % (int(n[-2:]) + 1)
        d = ue((P[kid] if kid in P else T[n]) - P[n]).normalized()
        RT[n] = x_prev.rotation_difference(d) @ prevq
        continue
    if n in AIM:
        c = AIM[n]
        dm = (V(manny[c]["global"]["t"]) - V(manny[n]["global"]["t"])).normalized()
        dk = ue(P[c] - P[n]).normalized()
        DELTA[n] = dm.rotation_difference(dk)
        RT[n] = DELTA[n] @ mq(n)
    else:
        # keep Manny's parent-relative rotation
        RT[n] = RT[par] @ (mq(par).inverted() @ mq(n))
bpy.context.view_layer.objects.active = arm
for o in bpy.data.objects: o.select_set(o == arm)
bpy.ops.object.mode_set(mode='EDIT')
for n in order:
    b = arm_data.edit_bones[n]
    Rb = Mq @ RT[n].to_matrix() @ Mq
    L = b.length
    b.matrix = mathutils.Matrix.Translation(P[n]) @ Rb.to_4x4()
    b.length = L
bpy.ops.object.mode_set(mode='OBJECT')
json.dump({n: [RT[n].x, RT[n].y, RT[n].z, RT[n].w] for n in order}, open(os.path.join(WORK, "kachi_target_rot.json"), "w"), indent=1)
set_deform(DEFORM)
for o in meshes:
    o.parent = arm
    mod = o.modifiers.new("Armature", 'ARMATURE'); mod.object = arm
    # make sure every deform bone exists as a group name (harmless)

# ---------------------------------------------------------------- materials, textures
MAT_RENAME = {
    "N00_000_00_FaceMouth_00_FACE": "Kachi_FaceMouth", "N00_000_00_EyeIris_00_EYE": "Kachi_EyeIris",
    "N00_000_00_EyeHighlight_00_EYE": "Kachi_EyeHighlight", "N00_000_00_Face_00_SKIN": "Kachi_FaceSkin",
    "N00_000_00_EyeWhite_00_EYE": "Kachi_EyeWhite", "N00_000_00_FaceBrow_00_FACE": "Kachi_Brow",
    "N00_000_00_FaceEyeline_00_FACE": "Kachi_Eyeline", "N00_000_00_Body_00_SKIN": "Kachi_BodySkin",
    "N00_006_01_Shoes_01_CLOTH": "Kachi_Shoes", "N00_010_01_Onepiece_00_CLOTH_01": "Kachi_Cloth01",
    "Shirt_NewLogo": "Kachi_Shirt", "N00_001_01_Bottoms_01_CLOTH": "Kachi_Shorts",
    "N00_010_01_Onepiece_00_CLOTH_03": "Kachi_Cloth03", "N00_010_01_Onepiece_00_CLOTH_04": "Kachi_Cloth04",
    "N00_000_00_HairBack_00_HAIR": "Kachi_HairBack", "N00_000_Hair_00_HAIR": "Kachi_Hair"}
texdir = os.path.join(WORK, "textures"); os.makedirs(texdir, exist_ok=True)
TEXMAP = {}
for img in bpy.data.images:
    if img.name in ("Render Result",): continue
    p = os.path.join(texdir, "T_Kachi_" + bpy.path.clean_name(img.name).strip("_") + ".png")
    TEXMAP[img.name] = os.path.basename(p)
    img.filepath_raw = p
    img.file_format = 'PNG'
    try:
        img.save()
    except Exception as e:
        print("KB tex save fail", img.name, e)
for m in bpy.data.materials:
    base = m.name.replace(" (Instance)", "")
    if base in MAT_RENAME:
        m.name = MAT_RENAME[base]

json.dump(TEXMAP, open(os.path.join(WORK, "kachi_textures.json"), "w"), indent=1)
# ---------------------------------------------------------------- save + export
skel = {n: {"parent": PARENT[n], "head": list(P[n]), "tail": list(arm_data.bones[n].tail_local)} for n in order}
json.dump({"scale": S, "bones": skel, "order": order}, open(os.path.join(WORK, "kachi_skeleton.json"), "w"), indent=1)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(WORK, "Kachi_rig.blend"))
print("KB saved blend")
