"""Step 6: crowd performance setup for one robot: auto-generated LODs (Unreal skeletal mesh reduction),
LOD screen sizes + bone stripping on far LODs, a simple physics asset (one capsule/box per rigid part, used for
traces / ragdoll fallback), and removal of stale assets from earlier runs.
Usage: kw_run.ps1 py build_robot_perf.py -ScriptArgs "MinionRobot|GpuMonster" """
import unreal, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kw_robots_common as C
robot = sys.argv[1] if len(sys.argv) > 1 else 'MinionRobot'
cfg = C.ROBOTS[robot]; folder = cfg['folder']
mesh_path = f'{folder}/SKM_{robot}'
phys_path = f'{folder}/PHYS_{robot}'
mesh = unreal.load_asset(mesh_path)
SMES = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)

# stale skeleton from a very early run (nothing should reference it)
if robot == 'MinionRobot':
    stale = f'{folder}/SK_MinionRobot_Skeleton'
    if C.asset_exists(stale):
        refs = unreal.EditorAssetLibrary.find_package_referencers_for_asset(stale)
        C.log('stale skeleton referencers', list(refs))
        if not refs:
            C.delete_asset(stale); C.log('deleted', stale)

# ---- LODs: LOD0 full, LOD1 50 %, LOD2 25 %, LOD3 12 % triangles ----
LODS = {   # lod: (triangle %, screen size, bones removed at this LOD and below)
    'MinionRobot': [(1.0, 1.0, []), (0.5, 0.45, []), (0.25, 0.22, ['claw_lower_l', 'claw_lower_r']), (0.12, 0.1, ['claw_upper_l', 'claw_upper_r', 'claw_lower_l', 'claw_lower_r', 'calf_b', 'foot_b'])],
    'GpuMonster': [(1.0, 1.0, []), (0.5, 0.5, []), (0.25, 0.25, ['jaw', 'tail_05']), (0.12, 0.12, ['jaw', 'tail_04', 'tail_05', 'foot_l', 'foot_r'])],
}[robot]
C.log('LOD count before', SMES.get_lod_count(mesh))
# LODInfo is not script-visible in 5.8, so LOD parameters go through a SkeletalMeshLODSettings data asset that
# RegenerateLOD copies onto the mesh (screen size, reduction %, bones to remove).
lods_path = f'{folder}/LODS_{robot}'
lset = unreal.load_asset(lods_path) if C.asset_exists(lods_path) else None   # reuse (the mesh references it)
if not lset:
    dfac = unreal.DataAssetFactory()
    dfac.set_editor_property('data_asset_class', unreal.SkeletalMeshLODSettings)
    lset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(f'LODS_{robot}', folder, unreal.SkeletalMeshLODSettings, dfac)
groups = []
for i, (pct, ss, rm) in enumerate(LODS):
    g = unreal.SkeletalMeshLODGroupSettings()
    for k, v in (('screen_size', unreal.PerPlatformFloat(default=ss)), ('lod_hysteresis', 0.02)):
        try: g.set_editor_property(k, v)
        except Exception as ex: C.log('group prop fail', k, ex)
    rs = g.get_editor_property('reduction_settings')
    rs.set_editor_property('num_of_triangles_percentage', pct)
    try: rs.set_editor_property('termination_criterion', unreal.SkeletalMeshTerminationCriterion.SMTC_NUM_OF_TRIANGLES)
    except Exception as ex: C.log('termination', ex)
    rs.set_editor_property('max_bones_per_vertex', 2 if i >= 2 else 4)
    g.set_editor_property('reduction_settings', rs)
    refs = []
    for b in rm:
        br = unreal.BoneFilter(); br.set_editor_property('bone_name', b); br.set_editor_property('exclude_self', False); refs.append(br)
    for k in ('bone_list',):
        try:
            g.set_editor_property(k, refs); break
        except Exception as ex:
            if k == 'bone_list': C.log('bones_to_remove not settable', ex)
    groups.append(g)
try:
    lset.set_editor_property('lod_groups', groups)
except Exception as ex:
    C.log('lod_groups set failed', ex, [x for x in dir(lset) if not x.startswith('_')][:40])
C.save(lods_path)
mesh.set_editor_property('lod_settings', lset)
ok = SMES.regenerate_lod(mesh, len(LODS), True, False)
C.log('regenerate_lod', ok, 'count', SMES.get_lod_count(mesh))
for i in range(SMES.get_lod_count(mesh)):
    C.log(f'LOD{i} verts', SMES.get_num_verts(mesh, i))

# ---- physics asset ----
# keep an existing PHYS_ asset (the mesh references it, so the editor will not delete it); otherwise auto-create
for old in unreal.EditorAssetLibrary.list_assets(folder, recursive=False):
    if old.split('.')[0].endswith('_PhysicsAsset'): C.hard_delete(old.split('.')[0])
pa = None
if C.asset_exists(phys_path):
    pa = unreal.load_asset(phys_path); C.log('keeping', phys_path)
else:
    try:
        pa = SMES.create_physics_asset(mesh)
        C.log('create_physics_asset ->', pa.get_path_name() if pa else None)
    except Exception as ex:
        C.log('create_physics_asset failed', ex)
if pa:
    cur = pa.get_path_name().split('.')[0]
    if cur != phys_path:
        unreal.EditorAssetLibrary.rename_asset(cur, phys_path)
        pa = unreal.load_asset(phys_path)
    try:
        bodies = pa.get_editor_property('skeletal_body_setups')
        C.log('physics bodies', len(bodies), [str(b.get_editor_property('bone_name')) for b in bodies])
    except Exception as ex:
        C.log('physics bodies n/a', ex)
    if mesh.get_editor_property('physics_asset') != pa:
        try: SMES.assign_physics_asset(mesh, pa)
        except Exception as ex: C.log('assign failed', ex)
    C.save(phys_path)
C.log('mesh physics asset', mesh.get_editor_property('physics_asset').get_path_name() if mesh.get_editor_property('physics_asset') else None)
C.save(mesh_path)
C.log('DONE perf', robot)
