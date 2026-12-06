"""Step 1: import the stripped mesh (single fresh 'root' bone), build the skeleton with SkeletonModifier and
skin it with SkinWeightModifier from the rig JSON (joint layout + rigid/blended part weights), then LODs, sockets,
physics asset. Usage: kw_run.ps1 py build_robot_mesh.py -ScriptArgs "MinionRobot|GpuMonster" """
import unreal, sys, os, math
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kw_robots_common as C

robot = sys.argv[1] if len(sys.argv) > 1 else 'MinionRobot'
cfg = C.ROBOTS[robot]
folder = cfg['folder']
mesh_path = f"{folder}/SKM_{robot}"
skel_path = f"{folder}/SKM_{robot}_Skeleton"
phys_path = f"{folder}/PHYS_{robot}"
rig = C.load_json(robot)

# ---------- 1. clean + import ----------
for p in (mesh_path, skel_path, phys_path, f"{folder}/SKM_{robot}_PhysicsAsset", f"{folder}/SK_{robot}_Skeleton"):
    C.delete_asset(p)
ui = unreal.FbxImportUI()
ui.set_editor_property('import_mesh', True)
ui.set_editor_property('import_as_skeletal', True)
ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_SKELETAL_MESH)
ui.set_editor_property('import_materials', False)
ui.set_editor_property('import_textures', False)
ui.set_editor_property('import_animations', False)
ui.set_editor_property('create_physics_asset', False)
smd = ui.get_editor_property('skeletal_mesh_import_data')
smd.set_editor_property('import_morph_targets', False)
smd.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
smd.set_editor_property('convert_scene', True)
smd.set_editor_property('use_t0_as_ref_pose', False)
task = unreal.AssetImportTask()
task.set_editor_property('filename', cfg['fbx'])
task.set_editor_property('destination_path', folder)
task.set_editor_property('destination_name', f"SKM_{robot}")
task.set_editor_property('automated', True)
task.set_editor_property('replace_existing', True)
task.set_editor_property('save', False)
task.set_editor_property('options', ui)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
C.log('imported objects', list(task.get_editor_property('imported_object_paths')))
mesh = unreal.load_asset(mesh_path)
assert mesh, 'mesh import failed'
skel = mesh.get_editor_property('skeleton')
C.log('skeleton', skel.get_path_name() if skel else None)
# rename skeleton to our convention
if skel and skel.get_path_name().split('.')[0] != skel_path:
    if C.asset_exists(skel_path):
        unreal.EditorAssetLibrary.delete_asset(skel_path)
    unreal.EditorAssetLibrary.rename_asset(skel.get_path_name().split('.')[0], skel_path)
    skel = unreal.load_asset(skel_path)
for p in list(unreal.EditorAssetLibrary.list_assets(folder, recursive=False)):
    C.log('asset in folder', p)
b = mesh.get_bounds()
C.log('bounds origin', b.origin, 'extent', b.box_extent)

# ---------- 2. skeleton (Unreal SkeletonModifier) ----------
sm = unreal.SkeletonModifier()
assert sm.set_skeletal_mesh(mesh)
C.log('bones before', list(sm.get_all_bone_names()))
root_g = sm.get_bone_transform('root', True)
C.log('root global', root_g)
assert abs(root_g.scale3d.x - 1) < 1e-3, 'root bone must have unit scale (check FBX export scale options)'
glob = {}
for bd in rig['bones']:
    name, parent, pos = bd['name'], bd['parent'], bd['pos']
    g = unreal.Transform(location=unreal.Vector(*pos), rotation=unreal.Rotator(0, 0, 0), scale=unreal.Vector(1, 1, 1))
    glob[name] = g
    if parent is None:
        continue
    pg = glob[parent]
    local = unreal.Transform(location=unreal.Vector(pos[0] - pg.translation.x, pos[1] - pg.translation.y, pos[2] - pg.translation.z),
                             rotation=unreal.Rotator(0, 0, 0), scale=unreal.Vector(1, 1, 1))
    ok = sm.add_bone(name, parent, local)
    if not ok: C.log('add_bone FAILED', name)
FX_BONES = {
    'MinionRobot': [('fx_core', 'spine_01', (32, 0, 40)), ('fx_overhead', 'spine_01', (-10, 0, 100))],
    'GpuMonster': [('fx_core', 'spine_01', (10, 0, 20)), ('fx_mouth', 'jaw', (12, 0, -2)), ('fx_overhead', 'spine_01', (0, 0, 75))],
}[robot]
for (fn, parent, off) in FX_BONES:
    ok = sm.add_bone(fn, parent, unreal.Transform(location=unreal.Vector(*off), rotation=unreal.Rotator(0, 0, 0), scale=unreal.Vector(1, 1, 1)))
    if not ok: C.log('add fx bone FAILED', fn)
ok = sm.commit_skeleton_to_skeletal_mesh()
C.log('skeleton commit', ok, 'bones', list(sm.get_all_bone_names()))

# ---------- 3. skin weights (Unreal SkinWeightModifier) ----------
dm = unreal.DynamicMesh()
opts = unreal.GeometryScriptCopyMeshFromAssetOptions()
lod = unreal.GeometryScriptMeshReadLOD()
res = unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(mesh, dm, opts, lod)
dm = res[0] if isinstance(res, tuple) else res
r = unreal.GeometryScript_MeshQueries.get_all_vertex_positions(dm, False)
C.log('get_all_vertex_positions ->', [type(x) for x in r] if isinstance(r, tuple) else type(r))
plist = next(x for x in (r if isinstance(r, tuple) else (r,)) if isinstance(x, unreal.GeometryScriptVectorList))
gaps = [x for x in (r if isinstance(r, tuple) else ()) if isinstance(x, bool)]
nvd = unreal.GeometryScript_MeshQueries.get_vertex_count(dm)
positions = []
for vid in range(nvd):
    r = unreal.GeometryScript_MeshQueries.get_vertex_position(dm, vid)
    positions.append(r[0] if isinstance(r, tuple) else r)
swm = unreal.SkinWeightModifier()
assert swm.set_skeletal_mesh(mesh)
nv = swm.get_num_vertices()
C.log('skin verts', nv, 'dynmesh verts', len(positions), 'gaps', gaps)
# spatial hash of rig verts (UE cm)
cell = 1.0
grid = {}
for v in rig['verts']:
    k = (math.floor(v[0] / cell), math.floor(v[1] / cell), math.floor(v[2] / cell))
    grid.setdefault(k, []).append(v)
names = [b['name'] for b in rig['bones']]
def lookup(p):
    k0 = (math.floor(p.x / cell), math.floor(p.y / cell), math.floor(p.z / cell))
    best, bd = None, 1e9
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                for v in grid.get((k0[0] + dx, k0[1] + dy, k0[2] + dz), ()):
                    d = (v[0] - p.x) ** 2 + (v[1] - p.y) ** 2 + (v[2] - p.z) ** 2
                    if d < bd: bd, best = d, v
    return best, bd
miss = 0; maxd = 0
for vid in range(nv):
    p = positions[vid]
    v, d = lookup(p)
    if v is None:
        miss += 1
        continue
    maxd = max(maxd, d)
    w = {}
    rest = v[3:]
    for i in range(0, len(rest), 2):
        w[names[int(rest[i])]] = float(rest[i + 1])
    swm.set_vertex_weights(vid, w, True)
C.log('weights assigned; misses', miss, 'max sq dist', maxd)
swm.normalize_all_weights()
swm.enforce_max_influences(4)
ok = swm.commit_weights_to_skeletal_mesh()
C.log('weights commit', ok)

# ---------- 4. FX attach points ----------
# Python cannot author SkeletalMeshSocket names in 5.8 (read-only), so attach points are extra zero-weight bones
# added above with the SkeletonModifier (see FX_BONES); gameplay attaches by bone name.
C.save(mesh_path); C.save(skel_path)
C.log('DONE mesh', robot)
