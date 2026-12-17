"""Transparent weapon sprites for the icon painter. blender -b --python bl_weapons.py -- <outdir> [ids]"""
import sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, numpy as np
from mathutils import Matrix, Vector, Euler
import bl_common as B

a = sys.argv[sys.argv.index("--") + 1:]
OUT, IDS = a[0], a[1:] or list(B.HEROES)
# view name: euler (deg) applied to a weapon lying along +X (tip right), broad side to the camera; perspective distance
VIEWS = {"flat": ((0, 0, 0), None), "tq": ((20, -32, 0), 3.2), "tq2": ((-25, 35, 0), 3.2), "end": ((10, -72, 0), 2.6),
         "top": ((80, 0, 0), None), "end2": ((-20, -58, 0), 2.6)}
for cid in IDS:
    arm, M = B.load(cid)
    w = M["Weapon"]
    me = bpy.data.meshes.new_from_object(w.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    me.transform(w.matrix_world)
    P = np.array([v.co for v in me.vertices])
    c = (P.min(0) + P.max(0)) / 2
    if cid in ("vanguard", "tigra"):
        X, Y, Z = Vector((1, 0, 0)), Vector((0, 0, 1)), Vector((0, -1, 0))   # worn on the left fist: knuckles = +X
    else:
        _, _, vt = np.linalg.svd(P - P.mean(0), full_matrices=False)
        X, Y = Vector(vt[0]), Vector(vt[1])
        hand = Vector((-.68, .05, 1.47)) if cid not in ("sylvan", "glacia") else Vector(c)
        if (Vector(c) - hand).dot(X) < 0:
            X = -X
        if cid in ("sylvan", "glacia") and Y.x < 0:
            Y = -Y
        if cid in ("maverick", "pulsar", "havoc") and Y.z < 0:
            Y = -Y
        Z = X.cross(Y)
    R = Matrix((X, Y, Z)).to_4x4()
    s = 2.0 / max((P - c) @ np.array([X, Y, Z]).T.max() if False else np.ptp((P - c) @ np.array([X, Y, Z]).T, axis=0))
    me.transform(Matrix.Scale(s, 4) @ R @ Matrix.Translation(-Vector(c)))
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    ob = bpy.data.objects.new("W", me)
    bpy.context.scene.collection.objects.link(ob)
    B.setup(1024)
    col = B.rgb(B.HEROES[cid][1])
    B.world((.35, .42, .6), .55)
    B.light("SUN", (-2, 3, 4), (0, 0, 0), 3.2, (1, .95, .88))
    B.light("SUN", (3, 2, -1.5), (0, 0, 0), 5.0, col)
    B.light("SUN", (-3, -2.5, -1), (0, 0, 0), 4.0, col)
    for v, (e, dist) in VIEWS.items():
        ob.matrix_world = Euler([math.radians(x) for x in e]).to_matrix().to_4x4()
        bpy.context.view_layer.update()
        cam = B.camera(ortho=2.15) if dist is None else B.camera(lens=36 * dist / 2.5)
        B.look_at(cam, (0, 0, dist or 5), (0, 0, 0))
        cam.rotation_euler = (0, 0, 0)
        B.shoot(os.path.join(OUT, "%s_w_%s.png" % (cid, v)))
    print("KWICON weapon", cid)
