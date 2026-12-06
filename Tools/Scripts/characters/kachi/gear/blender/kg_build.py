# Kachi class gear - Blender build: 10 class forms -> FBX (merged skinned armour + static pieces + cloth segments),
# palette textures and a manifest for Unreal (g10_import_gear.py).
# Run: blender -b --factory-startup --python-exit-code 1 -P kg_build.py -- [class ids...] [--preview] [--no-export]
# Output: C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Kachi\Gear\  (fbx\, palette\, preview\, gear_manifest.json)
import bpy, bmesh, sys, os, json, math
from mathutils import Matrix, Vector
from mathutils.kdtree import KDTree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kg_three as K
import kg_classes as KC

WORK = r"C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Kachi"
OUT = os.path.join(WORK, "Gear")
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
PREVIEW = "--preview" in argv
EXPORT = "--no-export" not in argv
CLASSES = [a for a in argv if a in KC.HERO] or KC.CLASS_IDS
for d in ("fbx", "palette", "preview"):
    os.makedirs(os.path.join(OUT, d), exist_ok=True)

bpy.ops.wm.open_mainfile(filepath=os.path.join(WORK, "Kachi_rig.blend"))
ARM = bpy.data.objects["Armature"]
BODY = [o for o in bpy.data.objects if o.type == 'MESH']
BONES = [b.name for b in ARM.data.bones]
print("KG armature bones", len(BONES), "body meshes", [o.name for o in BODY])

# ---- body sample (rest pose, VRM space) for cloth clearance
RIG_TO_VRM = K.VRM_TO_RIG.inverted()
body_pts = []
for o in BODY:
    me = o.data
    mw = o.matrix_world
    hair = {vg.index for vg in o.vertex_groups if vg.name.startswith("ponytail")}
    for v in me.vertices:
        if hair and any(g.group in hair and g.weight > 0.25 for g in v.groups):
            continue   # the ponytail is simulated in game; cloth clearance is against the body only
        body_pts.append((RIG_TO_VRM @ (mw @ v.co).to_4d()).to_3d())
print("KG body verts", len(body_pts))


def body_back_z(x0, x1, y0, y1):
    """most-backward (max VRM z) body point inside the x/y window"""
    best = None
    for p in body_pts:
        if x0 <= p.x <= x1 and y0 <= p.y <= y1:
            if best is None or p.z > best:
                best = p.z
    return best


# ---- work in centimetres exactly like k12_export_fbx.py (scale x100 applied, unit scale 0.01)
for o in bpy.data.objects:
    o.select_set(o.type in ('ARMATURE', 'MESH'))
bpy.context.view_layer.objects.active = ARM
ARM.scale = (100, 100, 100)
bpy.context.view_layer.update()
bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
bpy.context.scene.unit_settings.scale_length = 0.01
CM = Matrix.Scale(100.0, 4)
V2R = CM @ K.VRM_TO_RIG          # VRM metres -> rig centimetres


def vrm_to_cm(p):
    return (V2R @ Vector((p[0], p[1], p[2], 1.0))).to_3d()


def cm_to_ue(p):
    return [round(p[0], 4), round(-p[1], 4), round(p[2], 4)]


def dir_to_ue(d):
    d = Vector(d).normalized()
    return [round(d[0], 5), round(-d[1], 5), round(d[2], 5)]


# ---------------------------------------------------------------------------------------------------------------- baking
class Target:
    def __init__(self, name, pivot_cm=Vector((0, 0, 0)), skinned=False):
        self.name, self.pivot, self.skinned = name, Vector(pivot_cm), skinned
        self.bm = bmesh.new()
        self.uv0 = self.bm.loops.layers.uv.new("UVMap")
        self.uv1 = self.bm.loops.layers.uv.new("Palette")
        self.col = self.bm.loops.layers.color.new("Col")
        self.dl = self.bm.verts.layers.deform.verify() if skinned else None
        self.mats = set()


def bake_part(t, part, pal, bone=None):
    M = Matrix.Translation(-t.pivot) @ V2R @ part.matrix
    src = part.bm
    src.verts.ensure_lookup_table()
    vmap = []
    for v in src.verts:
        nv = t.bm.verts.new(M @ v.co)
        if t.dl is not None:
            nv[t.dl][BONES.index(bone)] = 1.0
        vmap.append(nv)
    e = pal.entries[part.role]
    u = (part.role + 0.5) / 32.0
    rgb = e["base"] if e["emis"] <= 0 else e["ecol"]
    mi = 1 if part.energy else 0
    t.mats.add(mi)
    cos_lim = math.cos(math.radians(part.smooth_angle))
    new_faces = []
    for f in src.faces:
        try:
            nf = t.bm.faces.new([vmap[v.index] for v in f.verts])
        except ValueError:
            continue
        nf.material_index = mi
        nf.smooth = True
        new_faces.append(nf)
    for nf in new_faces:
        nf.normal_update()
    for nf in new_faces:
        n = nf.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        a, b = [(1, 2), (0, 2), (0, 1)][ax]
        for l in nf.loops:
            co = l.vert.co
            l[t.uv0].uv = (co[a] * 0.05, co[b] * 0.05)
            l[t.uv1].uv = (u, 0.5)
            l[t.col] = (rgb[0], rgb[1], rgb[2], 1.0)
        for ed in nf.edges:
            if len(ed.link_faces) == 2 and ed.link_faces[0].normal.dot(ed.link_faces[1].normal) < cos_lim:
                ed.smooth = False


def make_object(t, collection):
    me = bpy.data.meshes.new(t.name)
    obj = bpy.data.objects.new(t.name, me)
    collection.objects.link(obj)
    if t.skinned:
        for b in BONES:
            obj.vertex_groups.new(name=b)
    t.bm.to_mesh(me)
    t.bm.free()
    for i in (0, 1):
        mname = "Gear" if i == 0 else "Energy"
        mat = bpy.data.materials.get(mname) or bpy.data.materials.new(mname)
        me.materials.append(mat)
    # drop the unused slot (keeps slot order Gear, Energy when both exist)
    used = sorted(t.mats)
    if used == [1]:
        for p in me.polygons:
            p.material_index = 0
        me.materials.pop(index=0)
    elif used == [0]:
        me.materials.pop(index=1)
    if t.skinned:
        obj.parent = ARM
        mod = obj.modifiers.new("Armature", 'ARMATURE')
        mod.object = ARM
    me.uv_layers.active_index = 0
    if not t.skinned:
        obj.location = t.pivot   # shown in place for previews; exported at the origin (geometry is pivot-relative)
    return obj


def export_fbx(objs, path, with_armature):
    bpy.ops.object.select_all(action='DESELECT')
    saved = [o.location.copy() for o in objs]
    for o in objs:
        o.select_set(True)
        if not with_armature:
            o.location = (0, 0, 0)
    if with_armature:
        ARM.select_set(True)
        bpy.context.view_layer.objects.active = ARM
    else:
        bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={'ARMATURE', 'MESH'} if with_armature else {'MESH'},
        apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', global_scale=1.0,
        axis_forward='Z', axis_up='Y', use_mesh_modifiers=False, mesh_smooth_type='OFF', use_tspace=False,
        colors_type='SRGB', add_leaf_bones=False, primary_bone_axis='Y', secondary_bone_axis='X',
        use_armature_deform_only=False, armature_nodetype='NULL', bake_anim=False, path_mode='STRIP', embed_textures=False)
    for o, l in zip(objs, saved):
        o.location = l


def write_palette(pal, path):
    W, H = 32, 4
    img = bpy.data.images.new(os.path.basename(path), W, H, alpha=True)
    img.colorspace_settings.name = 'Non-Color'
    px = [1.0] * (W * H * 4)

    def put(row_png, x, rgba):
        r = H - 1 - row_png
        i = (r * W + x) * 4
        px[i:i + 4] = rgba

    for x in range(W):
        put(0, x, (0.5, 0.5, 0.5, 1.0)); put(1, x, (0.0, 0.6, 0.0, 0.0)); put(2, x, (0, 0, 0, 1)); put(3, x, (1, 1, 1, 1))
    for x, e in enumerate(pal.entries):
        put(0, x, (e["base"][0], e["base"][1], e["base"][2], 1.0))
        put(1, x, (e["metal"], e["rough"], min(1.0, e["emis"] / 32.0), e["team"]))
        put(2, x, (e["ecol"][0], e["ecol"][1], e["ecol"][2], 1.0))
    img.pixels[:] = px
    img.filepath_raw = path
    img.file_format = 'PNG'
    img.save()
    bpy.data.images.remove(img)


# ---------------------------------------------------------------------------------------------------------------- chains
def finalize_chain(sc, ch):
    """rest points (VRM) hanging down and slightly back, pushed behind the body; segment geometry routed to ('chain', name, k)"""
    att = K.VRM_JOINT[ch["attach"]]
    p = Vector(ch["pos"]) + att
    pts = [p.copy()]
    for k in range(ch["n"]):
        a = ch["tilt"] + 0.05 * k
        p = p + Vector((0, -ch["seg_len"] * math.cos(a), ch["seg_len"] * math.sin(a)))
        pts.append(p.copy())
    widths = [ch["w0"] + (ch["w1"] - ch["w0"]) * k / ch["n"] for k in range(ch["n"] + 1)]
    for k, q in enumerate(pts):
        if k == 0:
            continue
        hw = widths[k] / 2 + 0.01
        z = body_back_z(q.x - hw, q.x + hw, q.y - 0.03, q.y + 0.03)
        if z is not None and q.z < z + 0.02:
            shift = z + 0.02 - q.z
            for j in range(k, len(pts)):
                pts[j].z += shift
    segs = []
    for k in range(ch["n"]):
        d = (pts[k + 1] - pts[k])
        L = d.length
        d.normalize()
        X = Vector((1, 0, 0)) - d * d.x
        X.normalize()
        Y = -d
        Z = X.cross(Y)
        rot = Matrix((X, Y, Z)).transposed().to_4x4()
        g = sc.group(None, None, name="%s_%d" % (ch["name"], k), target=("chain", ch["name"], k))
        g.local = Matrix.Translation(pts[k]) @ rot
        last = k == ch["n"] - 1
        sc.add(g, K.curved_panel(widths[k], widths[k + 1], L * (1.0 if last else 1.18), 0.008, ch["curve"], 10, 4, ch["flare"]), ch["cloth"], smooth_angle=60.0)
        sc.add(g, K.box(widths[k + 1] * 0.92, 0.006, 0.0105, 0.0015), ch["glow"] if last else sc.m.trimGold, (0, -L + 0.006, -ch["curve"] * 0.0))
        if k == 0:
            sc.add(g, K.box(widths[0] * 0.95, 0.012, 0.014, 0.003), sc.m.trimGold, (0, 0.002, 0))
        segs.append(g)
    ch["points"] = pts
    ch["groups"] = segs


# ---------------------------------------------------------------------------------------------------------------- per class
manifest_path = os.path.join(OUT, "gear_manifest.json")
manifest = json.load(open(manifest_path)) if os.path.exists(manifest_path) else {"classes": {}}
manifest["sockets"] = {
    # socket: (bone, position in SKM_Kachi mesh space cm) - g10 converts to bone-local
    "weapon_r": ["hand_r", cm_to_ue(vrm_to_cm(K.VRM_JOINT["rightHand"] + Vector((0.055, -0.014, 0))))],
    "weapon_l": ["hand_l", cm_to_ue(vrm_to_cm(K.VRM_JOINT["leftHand"] + Vector((-0.055, -0.014, 0))))],
    "shield_l": ["lowerarm_l", cm_to_ue(vrm_to_cm(K.VRM_JOINT["leftLowerArm"] + Vector((-0.145, 0.078, 0.078))))],
    "drone": ["spine_05", cm_to_ue(vrm_to_cm(K.VRM_JOINT["upperChest"] + Vector((0.32, 0.34, 0.02))))],
    "back": ["spine_05", cm_to_ue(vrm_to_cm(K.VRM_JOINT["upperChest"] + Vector((0, 0.068, 0.12))))],
    "hip_l": ["pelvis", cm_to_ue(vrm_to_cm(K.VRM_JOINT["hips"] + Vector((-0.168, -0.01, 0.02))))],
}
coll = bpy.data.collections.new("Gear")
bpy.context.scene.collection.children.link(coll)
preview_objs = {}

for cid in CLASSES:
    sc = KC.build(cid)
    for ch in sc.chains:
        finalize_chain(sc, ch)
    pal = sc.m.P
    targets = {}
    armor = Target("SKM_KachiGear_%s" % cid, skinned=True)
    for part in sc.parts:
        route, rg = part.group.route()
        if route is None:
            raise RuntimeError("unrouted part in %s" % cid)
        if route[0] == "armor":
            bake_part(armor, part, pal, route[1])
        else:
            key = route[1] if route[0] == "piece" else "%s_%d" % (route[1], route[2])
            if key not in targets:
                pivot = (V2R @ rg.world()).to_translation()
                targets[key] = Target("SM_KachiGear_%s_%s" % (cid, key), pivot)
            bake_part(targets[key], part, pal)
    objs = {"__armor__": make_object(armor, coll)}
    for key, t in targets.items():
        objs[key] = make_object(t, coll)
    nverts = sum(len(o.data.vertices) for o in objs.values())
    ntris = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in objs.values())
    print("KG class %s: armour %d verts, %d pieces/segments, total %d verts %d tris, palette %d" % (
        cid, len(objs["__armor__"].data.vertices), len(targets), nverts, ntris, len(pal.entries)))

    entry = {"name": KC.HERO[cid]["name"], "weapon_name": KC.HERO[cid]["weapon"], "armor_name": KC.HERO[cid]["armor"],
             "primary": KC.HERO[cid]["primary"], "accent": KC.HERO[cid]["accent"],
             "armor_fbx": os.path.join(OUT, "fbx", objs["__armor__"].name + ".fbx"),
             "palette": os.path.join(OUT, "palette", "T_KachiGearPalette_%s.png" % cid), "pieces": [], "chains": [],
             "tris": ntris}
    for name, pc in sc.pieces.items():
        W = pc["group"].world()
        R3 = W.to_3x3().normalized()
        d = {"name": name, "fbx": os.path.join(OUT, "fbx", objs[name].name + ".fbx"), "asset": objs[name].name, "socket": pc["socket"],
             "pivot": cm_to_ue((V2R @ W).to_translation()), "weapon": pc["weapon"], "shadow": pc["shadow"]}
        if pc["spin"]:
            ax = (V2R.to_3x3() @ (R3 @ Vector(pc["spin"][0])))
            d["spin_axis"], d["spin_deg"] = dir_to_ue(ax), pc["spin"][1]
        if pc["bob"]:
            ax = (V2R.to_3x3() @ (R3 @ Vector(pc["bob"][0])))
            d["bob_axis"], d["bob_amp"], d["bob_hz"] = dir_to_ue(ax), pc["bob"][1] * 100 * K.RIG_SCALE, pc["bob"][2]
        if pc["swing"]:
            ax = (V2R.to_3x3() @ (R3 @ Vector(pc["swing"][0])))
            d["swing_axis"], d["swing_deg"], d["swing_hz"] = dir_to_ue(ax), pc["swing"][1], pc["swing"][2]
        entry["pieces"].append(d)
    for ch in sc.chains:
        entry["chains"].append({"name": ch["name"], "socket": ch["socket"],
                                "points": [cm_to_ue(vrm_to_cm(p)) for p in ch["points"]],
                                "segments": [{"asset": objs["%s_%d" % (ch["name"], k)].name,
                                              "fbx": os.path.join(OUT, "fbx", objs["%s_%d" % (ch["name"], k)].name + ".fbx")}
                                             for k in range(ch["n"])]})
    if getattr(sc, "weapon_tip", None):
        pname, off = sc.weapon_tip
        W = sc.pieces[pname]["group"].world()
        entry["weapon_tip"] = cm_to_ue((V2R @ W @ Vector((off[0], off[1], off[2], 1.0))).to_3d())
        entry["weapon_socket"] = sc.pieces[pname]["socket"]
    manifest["classes"][cid] = entry
    write_palette(pal, entry["palette"])
    if EXPORT:
        export_fbx([objs["__armor__"]], entry["armor_fbx"], True)
        for key, o in objs.items():
            if key != "__armor__":
                # static pieces: geometry already relative to the pivot; object at the origin
                export_fbx([o], os.path.join(OUT, "fbx", o.name + ".fbx"), False)
    if PREVIEW:
        preview_objs[cid] = list(objs.values())
    else:
        for o in objs.values():
            bpy.data.objects.remove(o, do_unlink=True)

json.dump(manifest, open(manifest_path, "w"), indent=1)
print("KG manifest", manifest_path)

# ---------------------------------------------------------------------------------------------------------------- previews
if PREVIEW:
    import kg_preview
    kg_preview.render(preview_objs, BODY, ARM, os.path.join(OUT, "preview"), {cid: manifest["classes"][cid] for cid in preview_objs})
print("KG done", CLASSES)

