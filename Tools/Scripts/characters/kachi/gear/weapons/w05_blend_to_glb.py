# Blender step: weapon supplied as a .blend -> upright .glb that w10 can read (shaft along +Z with the head on top, striking faces along X).
#   blender -b <weapon>.blend --disable-autoexec --python-exit-code 1 -P w05_blend_to_glb.py -- <out.glb>
import bpy, sys
import numpy as np
from mathutils import Matrix
o = next(x for x in bpy.data.objects if x.type == "MESH"); V = np.array([o.matrix_world @ v.co for v in o.data.vertices])
lo, hi = V.min(0), V.max(0); t = (V[:, 0] - lo[0]) / (hi[0] - lo[0]); ends = []
for a, b in ((.12, .22), (.45, .55)):                      # two slices of the handle give the shaft direction
    s = V[(t > a) & (t < b)]; ends.append((s.min(0) + s.max(0)) / 2)
z = ends[1] - ends[0]; z /= np.linalg.norm(z); y = np.array([0, 1., 0]); y -= z * y.dot(z); y /= np.linalg.norm(y); x = np.cross(y, z)
o.data.transform(o.matrix_world); o.matrix_world = Matrix.Identity(4); o.data.transform(Matrix(np.stack([x, y, z])).to_4x4()); o.data.update()
for x in bpy.data.objects: x.select_set(x == o)
bpy.ops.export_scene.gltf(filepath=sys.argv[-1], export_format="GLB", use_selection=True, export_animations=False)
P = np.array([v.co for v in o.data.vertices]); print("KWB", "lo", P.min(0).round(3), "hi", P.max(0).round(3))
