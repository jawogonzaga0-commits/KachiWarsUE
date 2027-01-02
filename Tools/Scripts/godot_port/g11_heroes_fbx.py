"""Blender step: Godot hero dump (g10) -> SKM_Kachi_<id>.fbx + <id>_clips.json (keys in Unreal's axes, cm) in Saved/GodotPort/heroes_ue.
blender -b --factory-startup --python-exit-code 1 -P g11_heroes_fbx.py [-- ids...]
Skeleton space of the heroes is z up, facing -y, like Blender; Unreal's importer turns y around: (x, y, z) -> (x, -y, z).
What the Godot shader reads from COLOR goes into UV1 (r, g) and UV2 (b, a): no sRGB in between."""
import bpy, glob, json, os, shutil, sys
import numpy as np
from mathutils import Matrix

P = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'Saved', 'GodotPort'))
SRC, OUT = P + '/heroes', P + '/heroes_ue'; os.makedirs(OUT, exist_ok=True)
ALL = {os.path.basename(f)[:-5]: json.load(open(f)) for f in sorted(glob.glob(SRC + '/*.json'))}
ids = [a for a in (sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else [])] or list(ALL)
FINGER = ('index', 'middle', 'ring', 'pinky', 'thumb')

# ---- one skeleton for all: a chain bone that hangs elsewhere on another hero gets the parent's name behind its own
usual = {}
for h in ALL.values():
    for b in h['bones']:
        if b['parent'] >= 0: usual.setdefault(b['name'], {}).setdefault(h['bones'][b['parent']]['name'], []).append(h['id'])
usual = {n: max(sorted(v), key=lambda p: len(v[p])) for n, v in usual.items()}
def names(h):
    out = []
    for b in h['bones']:
        n = b['name']
        if b['parent'] < 0: out.append(n if not out else f"{n}_{h['id']}"); continue
        up = h['bones'][b['parent']]['name']
        if n.startswith('kit_') or n == 'weapon': n = f"{n}_{h['id']}"
        elif up != usual[n]: n += '__' + out[b['parent']]
        elif out[b['parent']] != up: n += '__' + out[b['parent']].split('__')[-1]
        out.append(n)
    assert len(set(out)) == len(out); return out


def mat(x):
    m = np.eye(4); m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = x; return m


def quat(m):                                            # x y z w
    q = Matrix(m[:3, :3].tolist()).to_quaternion(); return [q.x, q.y, q.z, q.w]


ue_t = lambda t: [[round(float(v[0]), 4), round(float(-v[1]), 4), round(float(v[2]), 4)] for v in t]
ue_q = lambda q: [[round(float(-v[0]), 6), round(float(v[1]), 6), round(float(-v[2]), 6), round(float(v[3]), 6)] for v in q]
summary = {}
for cid in ids:
    h = ALL[cid]; raw = open(f'{SRC}/{cid}.bin', 'rb').read(); nm = names(h); S = 100.0                # native size; the game scales the body by h['scale'] (KWPortedBodies.inl)
    arr = lambda e, t, w: np.frombuffer(raw, t, e[1] // np.dtype(t).itemsize, e[0]).reshape(-1, w)
    par = [b['parent'] for b in h['bones']]
    for i, p in enumerate(par):
        if i and p < 0: par[i] = 0
    rest = [mat(b['rest']) for b in h['bones']]; world = []
    for i, r in enumerate(rest): world.append(world[par[i]] @ r if i else r)
    bind = np.array([mat(m) for _, m in h['binds']]); skin = np.array([world[b] @ m for (b, _), m in zip(h['binds'], bind)]); to = np.array([b for b, _ in h['binds']])

    bpy.ops.wm.read_factory_settings(use_empty=True)
    ad = bpy.data.armatures.new('Armature'); arm = bpy.data.objects.new('Armature', ad); bpy.context.collection.objects.link(arm); bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode='EDIT'); eb = []
    for i, n in enumerate(nm):
        e = ad.edit_bones.new(n); e.length = 5.0; m = world[i].copy(); m[:3, 3] *= S
        m[:3, :3] = np.linalg.qr(m[:3, :3])[0] * np.sign(np.diag(np.linalg.qr(m[:3, :3])[1]))
        e.matrix = Matrix(m.tolist()); e.length = 5.0
        if i: e.parent = eb[par[i]]
        eb.append(e)
    bpy.ops.object.mode_set(mode='OBJECT')
    drift = max(np.abs(np.array(ad.bones[n].matrix_local) - np.block([[world[i][:3, :3], world[i][:3, 3:] * S], [np.zeros((1, 3)), 1]])).max() for i, n in enumerate(nm))

    s = h['surfaces'][0]; pos, nrm, uv, col = arr(s['pos'], '<f4', 3).astype(float), arr(s['nrm'], '<f4', 3).astype(float), arr(s['uv'], '<f4', 2), arr(s['col'], '<f4', 4)
    tri = arr(s['idx'], '<i4', 3); per = len(np.frombuffer(raw, '<i4', s['bones'][1] // 4, s['bones'][0])) // len(pos); bi, bw = arr(s['bones'], '<i4', per), arr(s['weights'], '<f4', per).astype(float)
    bw = bw / np.maximum(bw.sum(1, keepdims=True), 1e-9); M = np.einsum('vi,viab->vab', bw, skin[bi])
    V = (np.einsum('vab,vb->va', M[:, :3, :3], pos) + M[:, :3, 3]) * S; N = np.einsum('vab,vb->va', M[:, :3, :3], nrm); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    tri = tri[:, [0, 2, 1]]; bad = (tri[:, 0] == tri[:, 1]) | (tri[:, 1] == tri[:, 2]) | (tri[:, 0] == tri[:, 2]); tri = tri[~bad]
    me = bpy.data.meshes.new('Body'); me.from_pydata(V.tolist(), [], tri.tolist()); ob = bpy.data.objects.new('Body', me); bpy.context.collection.objects.link(ob)
    loop = np.empty(len(me.loops), np.int32); me.loops.foreach_get('vertex_index', loop)
    for n, d in (('UVMap', uv), ('ColRG', col[:, :2]), ('ColBA', col[:, 2:])):
        l = me.uv_layers.new(name=n); l.data.foreach_set('uv', np.stack([d[loop, 0], 1.0 - d[loop, 1]], 1).astype('f4').ravel())
    me.materials.append(bpy.data.materials.new('HeroBody')); me.polygons.foreach_set('use_smooth', np.ones(len(me.polygons), bool)); me.normals_split_custom_set(N[loop].tolist()); me.update()
    for k in sorted(set(to[bi[bw > 1e-4]])): ob.vertex_groups.new(name=nm[k])
    for c in range(per):
        for v in np.nonzero(bw[:, c] > 1e-4)[0]: ob.vertex_groups[nm[to[bi[v, c]]]].add([int(v)], float(bw[v, c]), 'ADD')
    ob.parent = arm; ob.modifiers.new('Armature', 'ARMATURE').object = arm
    bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); arm.select_set(True); bpy.context.view_layer.objects.active = arm
    bpy.context.scene.unit_settings.scale_length = 0.01
    bpy.ops.export_scene.fbx(filepath=f'{OUT}/SKM_Kachi_{cid}.fbx', use_selection=True, object_types={'ARMATURE', 'MESH'}, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', global_scale=1.0,
        axis_forward='Z', axis_up='Y', use_mesh_modifiers=False, mesh_smooth_type='FACE', use_tspace=False, add_leaf_bones=False, primary_bone_axis='Y', secondary_bone_axis='X', use_armature_deform_only=False,
        armature_nodetype='NULL', bake_anim=False, path_mode='STRIP', embed_textures=False)
    shutil.copyfile(f'{SRC}/{cid}_albedo.png', f'{OUT}/T_KWG_Hero_{cid}.png')

    # ---- clips
    hands = h['arms']['hands']; clips = {}
    def held(n):                                        # the closed fingers are stored in the model
        side = 1 if n.endswith('_r') else 2 if n.endswith('_l') else 0
        return side & hands and ('_0' in n or 'metacarpal' in n) and n.split('_')[0] in FINGER
    for cn, c in h['clips'].items():
        F = c['frames'] + 1; got = {}
        for b, kind, e in c['tracks']:
            if not held(h['bones'][b]['name']): got.setdefault(b, {})[kind] = arr(e, '<f4', 4 if kind == 'r' else 3)
        for i, b in enumerate(h['bones']):
            if b['name'] == 'weapon' and i not in got: got[i] = dict(r=np.tile([0, 0, 0, 1.0], (F, 1)), p=np.zeros((F, 3)))
        clips[cn] = dict(frames=F, length=c['length'], loop=c['loop'], tracks={nm[b]: dict(t=ue_t((g['p'] if 'p' in g else np.tile(rest[b][:3, 3], (F, 1))) * S), q=ue_q(g['r'] if 'r' in g else np.tile(quat(rest[b]), (F, 1)))) for b, g in got.items()})
    at = lambda v: ue_t(np.array([v]) * S)[0]; dr = lambda v: [v[0], -v[1], v[2]]; arms = h['arms']
    meta = dict(scale=h['scale'], tip_bone=nm[arms['tip_bone']], tip=at(arms['tip']), grip=at(arms['grip']), worn=arms.get('worn', False), hands=hands, glows=[[nm[g[0]], at(g[1]), at(g[2])] + [x * 1.0 if isinstance(x, float) else x for x in g[3:]] for g in arms['glows']],
        kits=[{**{k: v for k, v in kit.items() if not k.endswith('_axis') and k != 'bone'}, 'bone': nm[kit['bone']], **{k: dr(v) for k, v in kit.items() if k.endswith('_axis')}} for kit in arms['kits']])
    json.dump(dict(id=cid, bones=[[nm[i], nm[par[i]] if i else '', ue_t([rest[i][:3, 3] * S])[0], ue_q([quat(rest[i])])[0]] for i in range(len(nm))], arms=meta, clips=clips), open(f'{OUT}/{cid}_clips.json', 'w'))
    summary[cid] = meta; print('KWH', cid, 'tris', len(tri), 'dropped', int(bad.sum()), 'bones', len(nm), 'renamed', sum(a != b['name'] for a, b in zip(nm, h['bones'])), 'bone drift %.4f' % drift,
        'box', V.min(0).round(1).tolist(), V.max(0).round(1).tolist(), 'flipped' if np.mean(np.einsum('ij,ij->i', np.cross(V[tri[:, 1]] - V[tri[:, 0]], V[tri[:, 2]] - V[tri[:, 0]]), N[tri].mean(1)) > 0) < .5 else 'outward')
old = json.load(open(OUT + '/arms.json')) if os.path.exists(OUT + '/arms.json') else {}      # a run for a few heroes keeps the others
json.dump({**old, **summary}, open(OUT + '/arms.json', 'w'), indent=1)
