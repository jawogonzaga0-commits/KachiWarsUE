import bpy, sys, os
sys.path.insert(0, os.path.dirname(__file__))
from kb_common import *
clear_scene()
bpy.ops.import_scene.gltf(filepath=SRC_GLB)
hair = bpy.data.objects['Hair']
names = {g.index: g.name for g in hair.vertex_groups}
import collections
cnt = collections.Counter()
zs = collections.defaultdict(list)
for v in hair.data.vertices:
    if not v.groups: cnt['none'] += 1; continue
    g = max(v.groups, key=lambda g: g.weight)
    n = names[g.group]
    cnt[n] += 1
    zs[n].append(v.co.z)
for n, c in sorted(cnt.items(), key=lambda x: x[0]):
    print("HAIRW", n, c, round(min(zs[n]),3) if zs[n] else '', round(max(zs[n]),3) if zs[n] else '')
body = bpy.data.objects['Body']
names = {g.index: g.name for g in body.vertex_groups}
cnt = collections.Counter()
for p in body.data.polygons:
    pass
mat_of_vert = {}
for p in body.data.polygons:
    for vi in p.vertices: mat_of_vert[vi] = p.material_index
for v in body.data.vertices:
    if not v.groups: continue
    g = max(v.groups, key=lambda g: g.weight)
    if 'Hair' in names[g.group] or body.data.materials[mat_of_vert.get(v.index,0)].name.startswith('N00_000_00_HairBack'):
        cnt[(names[g.group], body.data.materials[mat_of_vert.get(v.index,0)].name[:20])] += 1
print("BODYHAIR", cnt)
# islands count
import bmesh
for o in (body, hair, bpy.data.objects['Face']):
    bm = bmesh.new(); bm.from_mesh(o.data)
    before = len(bm.verts)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    print("MERGE", o.name, before, len(bm.verts))
