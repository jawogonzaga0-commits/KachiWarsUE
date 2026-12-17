# Blender step: user-supplied weapon GLBs -> game-sized static meshes held by the Kachi classes.
#   blender -b --factory-startup --python-exit-code 1 -P w10_build_weapons.py -- [weapon ids...]
# Then: kw_run.ps1 py w20_import_weapons.py
# Space: SKM_Kachi reference pose in cm, Blender axes (faces -Y, right hand at -X); Unreal Y = -Y. Vertices are relative to the socket pivot.
import bpy, sys, os, json, struct
import numpy as np
from mathutils import Matrix
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from weapon_defs import WEAPONS, SRC, OUT, PIVOT

os.makedirs(OUT, exist_ok=True); args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
mp = OUT + "/weapons.json"; man = json.load(open(mp)) if os.path.exists(mp) else {}


def textures(glb, wid, size):
    b = open(glb, "rb").read(); n = struct.unpack("<I", b[12:16])[0]; j = json.loads(b[20:20 + n]); base = 28 + n; m = j["materials"][0]; res = {}
    p = m.get("pbrMetallicRoughness", {})
    for k, r in (("D", p.get("baseColorTexture") or m.get("emissiveTexture")), ("MR", p.get("metallicRoughnessTexture")), ("N", m.get("normalTexture"))):
        if not r: continue
        im = j["images"][j["textures"][r["index"]]["source"]]; bv = j["bufferViews"][im["bufferView"]]; o = base + bv.get("byteOffset", 0)
        raw = f"{OUT}/_raw.{'png' if 'png' in im['mimeType'] else 'jpg'}"; open(raw, "wb").write(b[o:o + bv["byteLength"]])
        i = bpy.data.images.load(raw); i.alpha_mode = "CHANNEL_PACKED"
        if max(i.size) > size: i.scale(size, size)
        i.filepath_raw = f"{OUT}/T_KachiWeapon_{wid}_{k}.png"; i.file_format = "PNG"; i.save(); res[k] = i.filepath_raw; bpy.data.images.remove(i); os.remove(raw)
    return res


def basis(kind, side, flip=False):
    """columns = where the weapon's own X, Y, Z axes go"""
    n = lambda v: np.array(v, float) / np.linalg.norm(v)
    if kind == "shaft":                     # blade / staff: up the shaft -> forward, cutting edge (+X, or -X with flip) -> knuckles
        z = n((0, -1, .06)); x = np.array([side, 0, 0.]) * (-1 if flip else 1); return np.stack([x, np.cross(z, x), z], 1)
    if kind == "rifle":                     # muzzle -X -> forward
        f = n((0, -1, .06)); x = -f; z = n((0, .06, 1)); return np.stack([x, np.cross(z, x), z], 1)
    if kind == "shield":                    # painted side -Y -> away from the forearm, bottom tip towards the hand
        out = n((.247, .686, .684)); z = np.array([-1., 0, 0]); z = n(z - out * z.dot(out)); y = -out; return np.stack([np.cross(y, z), y, z], 1)
    if kind == "book":                      # pages towards the front and up (arm hanging) / up (arm raised)
        z = n((-.55, -.45, .7)); y = np.array([-1., 0, 0]); y = n(y - z * y.dot(z)); return np.stack([np.cross(y, z), y, z], 1)
    if kind == "karambit":                  # handle -> back of the fist, hook -> towards the knuckles
        a = n((-.90, 0, -.43)); b = n((.43, 0, -.90)); A = np.array([0, 1., 0]); Bv = np.array([side, 0, 0.])
        return np.stack([A, Bv, np.cross(A, Bv)], 1) @ np.stack([a, b, np.cross(a, b)], 1).T
    z = np.array([side, 0, 0.]); y = np.array([0, 0, 1.]); return np.stack([np.cross(y, z), y, z], 1)    # sleeve: blades along the arm, plates on the back of it


for wid, d in WEAPONS.items():
    if args and wid not in args: continue
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.context.scene.unit_settings.scale_length = 0.01; glb = f"{SRC}/{d['file']}.glb"
    bpy.ops.import_scene.gltf(filepath=glb); o = next(x for x in bpy.data.objects if x.type == "MESH")
    o.data.transform(o.matrix_world); o.parent = None; o.matrix_world = Matrix.Identity(4)
    for x in list(bpy.data.objects):
        if x != o: bpy.data.objects.remove(x)
    bpy.context.view_layer.objects.active = o; o.select_set(True); tris0 = len(o.data.polygons)
    if d.get("cut_x"):
        import bmesh
        bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.x > d["cut_x"] * 100], context="VERTS"); bm.to_mesh(o.data); bm.free()
    if d.get("tris") and tris0 > d["tris"]:
        bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.remove_doubles(threshold=1e-5); bpy.ops.object.mode_set(mode="OBJECT")
        if o.data.has_custom_normals: bpy.ops.mesh.customdata_custom_splitnormals_clear()
        md = o.modifiers.new("d", "DECIMATE"); md.ratio = d["tris"] / tris0; bpy.ops.object.modifier_apply(modifier="d")
        bpy.ops.object.shade_smooth_by_angle(angle=0.7)
    if d.get("thin"): o.data.transform(Matrix.Diagonal((1, d["thin"], 1, 1)))
    V = np.array([v.co for v in o.data.vertices]); lo, hi = V.min(0), V.max(0); L = hi - lo; s = d["length"] / L.max()
    ax = 0 if d["kind"] == "rifle" else 2
    g = np.array(d["grip"], float) * 100                          # grip point: metres in weapon_defs, cm here
    if d.get("measure"):
        zc = lo[2] + d["measure"] * L[2]; E = np.array([e.vertices[:] for e in o.data.edges]); a, b = V[E[:, 0]], V[E[:, 1]]   # section through the handle
        k = (a[:, 2] - zc) * (b[:, 2] - zc) < 0; f = (zc - a[k, 2]) / (b[k, 2] - a[k, 2]); C = a[k] + (b[k] - a[k]) * f[:, None]
        g[:2] = (C.min(0) + C.max(0))[:2] / 2; g[2] = lo[2] + d["grip"][2] * L[2]
    out = []
    for side in d["sides"]:
        Bm = basis(d["kind"], side, d.get("flip")); ob = o.copy(); ob.data = o.data.copy(); bpy.context.scene.collection.objects.link(ob)
        Q = (V - g) * s @ Bm.T + np.array(d.get("shift", (0, 0, 0))) * (side, 1, 1)
        ob.data.vertices.foreach_set("co", Q.astype(np.float32).ravel()); ob.data.transform(Matrix.Identity(4)); ob.data.update()
        sfx = "" if len(d["sides"]) == 1 else ("_L" if side > 0 else "_R"); nm = f"SM_KachiWeapon_{wid}{sfx}"; ob.name = nm
        ob.data.materials[0].name = "Weapon"
        bpy.ops.object.select_all(action="DESELECT"); ob.select_set(True); bpy.context.view_layer.objects.active = ob
        bpy.ops.export_scene.fbx(filepath=f"{OUT}/{nm}.fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
            apply_scale_options="FBX_SCALE_NONE", global_scale=1.0, axis_forward="Z", axis_up="Y", use_mesh_modifiers=False,
            mesh_smooth_type="FACE", use_tspace=False, bake_anim=False, path_mode="STRIP", embed_textures=False)
        e = Q[np.argmax(Q @ (np.array([0, 1., 0]) if d["kind"] == "karambit" else Bm[:, 2] if ax == 2 else -Bm[:, 0]))]; socket = d["socket"] if len(d["sides"]) == 1 else d["socket"] + ("_l" if side > 0 else "_r")
        piv = d.get("pivot") or PIVOT[socket]; out.append(dict(asset=nm, fbx=f"{OUT}/{nm}.fbx", socket=socket, pivot=piv, tip=[piv[0] + e[0], piv[1] - e[1], piv[2] + e[2]]))
    # w11_red_weapons.py paints the claws and the Treasure Blade bright red afterwards
    man[wid] = dict(meshes=out, tex=textures(glb, wid, d.get("size", 1024)))
    print("KWW", wid, "tris", tris0, "->", len(o.data.polygons), "cm", np.round(L * s, 1), "grip", np.round(g, 3), "tip", np.round(out[0]["tip"], 1), list(man[wid]["tex"]))
json.dump(man, open(mp, "w"), indent=1)
