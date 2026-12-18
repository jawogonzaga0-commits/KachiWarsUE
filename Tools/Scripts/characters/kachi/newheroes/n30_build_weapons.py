# Blender step: the new heroes' weapons out of their GLBs -> SM_KachiWeapon_<Name>.fbx + 512 texture + newheroes.json (gear rows).
#   blender -b --factory-startup --python-exit-code 1 -P n30_build_weapons.py -- [weapon names...]      (n10 must have run: hand positions)
# Same space as gear/weapons/w10: SKM_Kachi reference pose in cm, vertices relative to the socket pivot (middle of the fist).
import bpy, sys, os, json, math
import numpy as np
from mathutils import Vector, Matrix
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from newhero_defs import HEROES, WEAPONS, SRC, OUT, WOUT
from nh_lib import *
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []; mp = WOUT + "/newheroes.json"; man = json.load(open(mp)) if os.path.exists(mp) else {}
PIV = {"weapon_r": [-57.451, -2.3384, 129.7153], "weapon_l": [57.451, -2.3384, 129.7153], "hand_r": [-51.8, -2.3, 131.2], "hand_l": [51.8, -2.3, 131.2]}      # Unreal axes
RY = lambda a: np.array(Matrix.Rotation(math.radians(a), 3, "Y"))

for wid, d in WEAPONS.items():
    if args and wid not in args: continue
    bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=f"{SRC}/Kachi_{HEROES[d['hero']]}.glb"); bpy.context.scene.unit_settings.scale_length = .01
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE"); arm.data.pose_position = "REST"; kind = d["kind"]
    hand = {s: np.array(arm.data.bones[f"Bip01_{s}_Hand"].head_local) for s in "LR"}; fit = json.load(open(f"{OUT}/Kachi_{d['hero']}_fit.json")); outs, tex = [], f"{WOUT}/T_KachiWeapon_{wid}_D.png"
    for src in [o for o in bpy.data.objects if o.type == "MESH" and o.name in ("Weapon", "Weapon_L")]:
        V, T, UV = mesh_arrays(src); im = pixels(next(x.image for x in src.data.materials[0].node_tree.nodes if x.type == "TEX_IMAGE"))
        left = V[:, 0].mean() > 0; two = "Weapon_L" in bpy.data.objects; mir = np.array([-1 if left and kind != "bow" else 1, 1, 1])
        s = fit["scale"] * 100 if kind == "worn" else d["length"] / (V.max(0) - V.min(0)).max(); g = hand["L" if left else "R"] if kind == "worn" else np.array(d["grip"]) * mir
        Q = (V - g) * s; off = None
        if d.get("slim"):
            y0, y1 = (d["slim"][0] - g[1]) * s, (d["slim"][1] - g[1]) * s; k = (Q[:, 1] > y0) & (Q[:, 1] < y1); r = np.percentile(np.linalg.norm(Q[k][:, [0, 2]], axis=1), 75) if k.sum() > 8 else 2
            f = np.minimum(1, d["slim"][2] / 2 / r); w = np.clip((Q[:, 1] - y0) / 2, 0, 1) * np.clip((y1 - Q[:, 1]) / 2, 0, 1); w = w * w * (3 - 2 * w)
            Q[:, [0, 2]] *= (1 + (f - 1) * w)[:, None]; print("KWW slim", wid, "dia %.1f -> x%.2f" % (2 * r, f))
        if kind == "bow":
            Q[:, 0] *= d["depth"]; b = bpy.data.objects["Bowstring"]; SV = (np.array([b.matrix_world @ v.co for v in b.data.vertices]) - g) * s * (d["depth"], 1, 1)
            e0, e1 = SV[SV[:, 1] < SV[:, 1].min() + 1].mean(0), SV[SV[:, 1] > SV[:, 1].max() - 1].mean(0)
        if kind == "worn" and d.get("roll_x"):        # turn the glove about the forearm, around the middle of its wrist opening (it stays on the arm)
            sd = 1 if left else -1; w = Q[:, 0] * -sd > (Q[:, 0] * -sd).max() - 3; c = np.array([0, *Q[w][:, 1:].mean(0)])
            Q = (Q - c) @ np.array(Matrix.Rotation(math.radians(d["roll_x"]), 3, "X")).T + c; print("KWW roll_x", wid, d["roll_x"], "about", np.round(c, 1))
        Bm = RY(d.get("roll", 0)) if kind in ("shaft",) else np.eye(3)
        if kind == "rifle": Bm = np.stack([(0, 1., 0), (0, 0, -1.), (-1., 0, 0)], 1)
        if kind == "bow": Bm = RY(180 - 12)            # string to the arm side, tilted so it runs along the palm side of the forearm
        Q = Q @ Bm.T; sfx = "" if not two else ("_L" if left else "_R"); nm = f"SM_KachiWeapon_{wid}{sfx}"
        o = make_mesh(nm, Q, T, UV, np.zeros((len(Q), 0)), []); weld(o, 2e-3); n0 = len(T); n1 = decimate(o, d.get("tris", 5900)); o.data.materials.clear()
        if not outs or not two or True:
            charts(o); activate(o); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.unwrap(method="ANGLE_BASED", fill_holes=True, margin=0)
            bpy.ops.uv.select_all(action="SELECT"); bpy.ops.uv.average_islands_scale(); bpy.ops.uv.pack_islands(rotate=True, rotate_method="ANY", scale=True, margin_method="SCALED", margin=.0025, shape_method="CONCAVE")
            bpy.ops.object.mode_set(mode="OBJECT")
        outs.append([nm, o, left, Q, T, UV, im, Bm, n0, n1, (e0 @ Bm.T, e1 @ Bm.T) if kind == "bow" else None])
    if len(outs) == 2 and d["kind"] != "x":        # both hands share one texture: the left piece is the mirrored right piece
        a = next(x for x in outs if not x[2]); b = next(x for x in outs if x[2]); bpy.data.objects.remove(b[1]); m = a[1].copy(); m.data = a[1].data.copy(); bpy.context.scene.collection.objects.link(m); m.name = b[0]
        m.data.transform(Matrix.Diagonal((-1, 1, 1, 1))); m.data.flip_normals(); b[1] = m; b[3] = a[3] * (-1, 1, 1); b[9] = a[9]
    a = next((x for x in outs if not x[2]), outs[0]); o = a[1]
    img, fr = bake(o, np.zeros(len(o.data.polygons), int), {0: (a[3], a[4], a[5], a[6])}, 512, SS=4)
    if a[10] is not None:            # bow string: thin prism on one light texel block
        p, q = a[10]; dr = (q - p) / np.linalg.norm(q - p); u = np.cross(dr, (0, 0, 1.)); u /= np.linalg.norm(u); v = np.cross(dr, u); r = .22; img[:6, -6:] = (.86, .90, .92)
        C = [c + r * (math.cos(t) * u + math.sin(t) * v) for c in (p, q) for t in (0, 2.094, 4.189)]; me = bpy.data.meshes.new("s"); me.from_pydata([list(map(float, c)) for c in C], [], [(0, 1, 4, 3), (1, 2, 5, 4), (2, 0, 3, 5)])
        ul = me.uv_layers.new(name="UVMap"); [setattr(x, "uv", (1 - 3 / 512, 3 / 512)) for x in ul.data]; so = bpy.data.objects.new("s", me); bpy.context.scene.collection.objects.link(so); activate(o); so.select_set(True); bpy.ops.object.join()
    save_png(img, tex); meshes = []; mat = bpy.data.materials.new("Weapon")
    for nm, o, left, Q, *_ in outs:
        o.data.materials.clear(); o.data.materials.append(mat); activate(o); bpy.ops.object.shade_smooth_by_angle(angle=.75)
        bpy.ops.export_scene.fbx(filepath=f"{WOUT}/{nm}.fbx", use_selection=True, object_types={"MESH"}, apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", global_scale=1.0, axis_forward="Z", axis_up="Y",
            use_mesh_modifiers=False, mesh_smooth_type="FACE", use_tspace=False, bake_anim=False, path_mode="STRIP", embed_textures=False)
        sd = 1 if left else -1
        if d["kind"] in ("shaft", "rifle"): e = Q[np.argmax(-Q[:, 1])]
        elif d["kind"] == "bow": e = np.array([14., 0, 0])
        else: e = Q[np.argmax(Q[:, 0] * sd)]
        if d["kind"] == "rifle": f = Q[Q[:, 1] < Q[:, 1].min() + 1.5]; e = f.mean(0)
        sock = ("hand" if d["kind"] == "worn" else "weapon") + ("_l" if left else "_r"); pv = PIV[sock]
        meshes.append(dict(asset=nm, fbx=f"{WOUT}/{nm}.fbx", socket=sock, pivot=pv, tip=[float(pv[0] + e[0]), float(pv[1] - e[1]), float(pv[2] + e[2])], lo=np.round(Q.min(0), 1).tolist(), hi=np.round(Q.max(0), 1).tolist()))
    meshes.sort(key=lambda m: m["socket"].endswith("_l")); man[wid] = dict(hero=d["hero"], title=d["title"], kind=d["kind"], two_hand=d.get("two_hand", 0), glow=d.get("glow", 0), meshes=meshes, tex=tex)
    bpy.ops.wm.save_as_mainfile(filepath=f"{WOUT}/new_{wid}.blend")
    print("KWW", wid, "tris", a[8], "->", a[9], "fill %.2f" % fr, [(m["asset"], m["socket"], "lo", m["lo"], "hi", m["hi"]) for m in meshes])
    json.dump(man, open(mp, "w"), indent=1)
