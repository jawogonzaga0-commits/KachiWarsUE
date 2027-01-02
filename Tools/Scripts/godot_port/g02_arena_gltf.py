"""Godot arena dump (g01_export_arena.gd) -> one .glb per Unreal static mesh, placements.json and textures.
glTF has Godot's axes (y up, metres); Interchange turns (x, y, z) m into (x, z, y) * 100 cm, which is exactly the layout of L_Arena_3Lane.
Everything the Godot shaders read from vertex colours goes into UV channels as linear floats, so nothing depends on sRGB vertex colours.
Plain Python with numpy + Pillow:  python g02_arena_gltf.py
"""
import json, math, os, shutil, struct
import numpy as np
from PIL import Image

PROJECT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
GODOT = os.environ.get('KW_GODOT', r'E:\Jawo Game Creation\KachiWar Godo')
SRC = os.path.join(PROJECT, 'Saved', 'GodotPort', 'arena')
OUT = os.path.join(PROJECT, 'Saved', 'GodotPort', 'arena_ue')
os.makedirs(OUT + '/tex', exist_ok=True)
M = json.load(open(SRC + '/manifest.json'))
WIDTH = {'PackedVector3Array': 3, 'PackedColorArray': 4, 'PackedVector2Array': 2}


def lin(c):
    c = np.asarray(c, float)
    return np.where(c < 0.04045, c / 12.92, ((np.maximum(c, 0) + 0.055) / 1.055) ** 2.4)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def dire(p):
    return smooth(-6.0, 6.0, p[:, 0] - p[:, 2])


def basis(at):
    return np.array(at[:3]).T, np.array(at[3])       # columns


def surface(key, s=0):
    info = M['meshes'][key]; a = {}
    for k, v in info['surfaces'][s]['arrays'].items():
        raw = open(f"{SRC}/{v['file']}", 'rb').read()
        if k == 'idx': a[k] = np.frombuffer(raw, '<i4').reshape(-1, 3)
        elif k == 'cus': a[k] = np.frombuffer(raw, '<f2').reshape(-1, 4).astype(float)
        else: a[k] = np.frombuffer(raw, '<f4').reshape(-1, WIDTH[v['type']]).astype(float)
    if 'idx' not in a: a['idx'] = np.arange(len(a['pos'])).reshape(-1, 3)
    b, o = basis(info['at'])
    a['pos'] = a['pos'] @ b.T + o
    if 'nrm' in a: a['nrm'] = a['nrm'] @ b.T
    return a


def join(parts):
    out, n = {}, 0
    for p in parts:
        for k, v in p.items():
            out.setdefault(k, []).append(v + n if k == 'idx' else v)
        n += len(p['pos'])
    return {k: np.concatenate(v) for k, v in out.items()}


def glb(name, prims):
    """prims: list of (slot name, dict(pos, nrm, idx, uvs=[...])). Godot's front faces are clockwise, glTF's are not."""
    views, acc, blob, pr = [], [], bytearray(), []
    def add(arr, comp, kind, target, bounds=False):
        arr = np.ascontiguousarray(arr)
        views.append({'buffer': 0, 'byteOffset': len(blob), 'byteLength': arr.nbytes, 'target': target})
        e = {'bufferView': len(views) - 1, 'componentType': comp, 'count': len(arr), 'type': kind}
        if bounds: e['min'] = arr.min(0).tolist(); e['max'] = arr.max(0).tolist()
        acc.append(e); blob.extend(arr.tobytes())
        while len(blob) % 4: blob.append(0)
        return len(acc) - 1
    for i, (slot, p) in enumerate(prims):
        n = p['nrm'] / np.maximum(np.linalg.norm(p['nrm'], axis=1, keepdims=True), 1e-9)
        at = {'POSITION': add(p['pos'].astype('<f4'), 5126, 'VEC3', 34962, True), 'NORMAL': add(n.astype('<f4'), 5126, 'VEC3', 34962)}
        for c, uv in enumerate(p['uvs']): at[f'TEXCOORD_{c}'] = add(uv.astype('<f4'), 5126, 'VEC2', 34962)
        idx = p['idx'][:, [0, 2, 1]].astype('<u4').reshape(-1)
        v = {'bufferView': None}
        views.append({'buffer': 0, 'byteOffset': len(blob), 'byteLength': idx.nbytes, 'target': 34963})
        acc.append({'bufferView': len(views) - 1, 'componentType': 5125, 'count': len(idx), 'type': 'SCALAR'}); blob.extend(idx.tobytes())
        pr.append({'attributes': at, 'indices': len(acc) - 1, 'material': i})
    j = {'asset': {'version': '2.0', 'generator': 'kw godot port'}, 'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'mesh': 0, 'name': name}],
         'meshes': [{'name': name, 'primitives': pr}], 'materials': [{'name': s, 'doubleSided': False} for s, _ in prims],
         'accessors': acc, 'bufferViews': views, 'buffers': [{'byteLength': len(blob)}]}
    js = json.dumps(j).encode(); js += b' ' * (-len(js) % 4)
    with open(f'{OUT}/{name}.glb', 'wb') as f:
        f.write(struct.pack('<III', 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(blob)) + struct.pack('<II', len(js), 0x4E4F534A) + js + struct.pack('<II', len(blob), 0x004E4942) + blob)
    print(f'{name}: {sum(len(p["idx"]) for _, p in prims)} tris, {sum(len(p["pos"]) for _, p in prims)} verts')


two = lambda *c: np.stack(c, 1)
place = {}

# ---- ground: UV0 world, UV1 tint r g, UV2 tint b + moss, UV3 rock + deck, UV4 glow + dire share
chunks = {}
for k in M['meshes']:
    if k.startswith('Terrain_'):
        i, j = (int(v) for v in k.split('_')[1:])
        chunks.setdefault((i, j), []).append(surface(k))
ni = max(i for i, _ in chunks) + 1
step = max(1, math.ceil(ni / 4)); big = {}
for (i, j), v in chunks.items(): big.setdefault((i // step, j // step), []).extend(v)
def ground(a):
    t, c = lin(a['col'][:, :3]), a['cus']
    a['uvs'] = [two(a['pos'][:, 0] / 6, a['pos'][:, 2] / 6), two(t[:, 0], t[:, 1]), two(t[:, 2], np.maximum(c[:, 0], 0)), two(np.maximum(c[:, 1], 0), np.maximum(c[:, 2], 0)),
                two((c[:, 0] < -0.5).astype(float), dire(a['pos']))]
    return a
for (i, j), v in sorted(big.items()): glb(f'SM_KWG_Terrain_{i}_{j}', [('Ground', ground(join(v)))])
glb('SM_KWG_Void', [('Void', ground(surface('Ground')))])

# ---- river, one vertex per 0.5 m so that the waves have something to move
w = surface('Water'); tri = w['pos'][w['idx']]; cells = {}
for f in range(0, len(tri) - 1, 2):
    q = tri[f:f + 2].reshape(-1, 3); lo, hi = q.min(0), q.max(0); s = (hi[0] - lo[0]) / 4
    for a in range(4):
        for b in range(4): cells[(round(lo[0] + a * s, 3), round(lo[2] + b * s, 3))] = s
pts, idx = {}, []
y = w['pos'][0, 1]; at = lambda x, z: pts.setdefault((round(x, 3), round(z, 3)), len(pts))
for (x, z), s in cells.items():
    a, b, c, d = at(x, z), at(x + s, z), at(x + s, z + s), at(x, z + s); idx += [[a, b, c], [a, c, d]]
p = np.array([[x, y, z] for x, z in pts])
glb('SM_KWG_River', [('Water', dict(pos=p, nrm=np.tile([0, 1.0, 0], (len(p), 1)), idx=np.array(idx), uvs=[two(p[:, 0] / 10, p[:, 2] / 10)]))])

# ---- bases
for t in ('Red', 'Blue'):
    a = surface('BaseFloor' + t); a['uvs'] = [a['uv']]; glb('SM_KWG_BaseFloor_' + t, [('Floor', a)])
    a = surface('BaseProps' + t); c = lin(a['col'][:, :3])
    a['uvs'] = [a['uv'], two(c[:, 0], c[:, 1]), two(c[:, 2], a['col'][:, 3]), a['uv2']]; glb('SM_KWG_BaseProps_' + t, [('Props', a)])

# ---- trees: the shaders make the normals round, so they are baked that way
def tree(key, name):
    out = []
    for s, info in enumerate(M['meshes'][key]['surfaces']):
        a = surface(key, s); q = a['pos']; a['nrm'] = two(q[:, 0], np.full(len(q), 1.6), q[:, 2])
        c = a.get('col', np.ones((len(q), 4)))[:, :3]
        a['uvs'] = [a['uv'], two(c[:, 0], c[:, 1]), two(c[:, 2], np.clip(q[:, 1] / 6.5, 0, 1))]
        out.append(('Leaves' if info['material'].get('cutoff') else 'Trunk', a))
    glb(name, out)
kinds = {}
for k in M['instances']:
    kind = k.split('_')[0]
    if kind in ('Oak', 'Birch', 'PineA', 'PineB', 'DeadA', 'DeadB', 'DeadC', 'BaseTreesRed', 'BaseTreesBlue'): kinds.setdefault(kind, []).append(k)
for kind, keys in kinds.items():
    tree(keys[0], 'SM_KWG_Tree_' + kind); place['SM_KWG_Tree_' + kind] = [i for k in keys for i in M['instances'][k]]

# ---- boulders and lily pads (colour per instance)
for kind in ('Boulder', 'LilyPad'):
    a = surface(kind); a['uvs'] = [two(a['pos'][:, 0], a['pos'][:, 2])]; glb('SM_KWG_' + kind, [('Prop', a)]); place['SM_KWG_' + kind] = M['instances'][kind]

# ---- tall grass: one mesh per patch, because the fog of war makes one hiding place of each tagged actor
tuft = surface('GrassTuft'); blade = np.repeat(tuft['col'][:, 2] < 0.75, 1); grass = []
for n in range(len(M['patches']) * 2):
    rows = M['instances'].get('Grass_%02d' % n)
    if not rows: print('empty patch', n); continue
    half, way = M['patches'][n % len(M['patches'])]; way = np.array(way) * (1 if n < len(M['patches']) else -1)
    d = way[-1] - way[0]; ln = np.linalg.norm(d); d /= ln; ang = math.atan2(d[1], d[0]); mid = (way[0] + way[-1]) / 2
    if len(way) > 2: mid = way.mean(0)
    parts = []
    for row in rows:
        b, o = basis(row); cat = math.modf(abs(math.sin(o[0] * 39.3 + o[2] * 11.1) * 24634.6))[0] > 0.04
        keep = tuft['idx'][~blade[tuft['idx']].any(1)] if cat else tuft['idx']
        q = tuft['pos'] @ b.T + o; seed = math.sin(o[0] * 12.98 + o[2] * 78.23) * 43758.5; seed -= math.floor(seed)
        nr = tuft['nrm'] @ np.linalg.inv(b)
        parts.append(dict(pos=q, nrm=nr, idx=keep, uvs0=tuft['col'][:, :2], uvs1=tuft['col'][:, 2:], uvs2=np.tile([seed, float(dire(o[None])[0])], (len(q), 1))))
    a = join(parts); base = np.array([mid[0], a['pos'][:, 1].min(), mid[1]]); c, s = math.cos(-ang), math.sin(-ang)
    turn = np.array([[c, 0, -s], [0, 1, 0], [s, 0, c]])                     # world -> patch axes, x along the patch
    used = np.unique(a['idx']); new = np.full(len(a['pos']), -1); new[used] = np.arange(len(used))
    name = 'SM_KWG_Grass_%02d' % n
    glb(name, [('Grass', dict(pos=((a['pos'] - base) @ turn.T)[used], nrm=(a['nrm'] @ turn.T)[used], idx=new[a['idx']], uvs=[a['uvs0'][used], a['uvs1'][used], a['uvs2'][used]]))])
    grass.append(dict(mesh=name, x=base[0] * 100, y=base[2] * 100, z=base[1] * 100, yaw=math.degrees(ang), half=[(ln / 2 + half) * 100, half * 100], red=n < len(M['patches'])))
place['grass'] = grass

# ---- towers
for n in ('cyan', 'orange'):
    a = surface('Tower_' + n); a['uvs'] = [a['uv']]; glb('SM_KWG_Tower_' + n, [('Tower', a)])

# ---- air: cards for sunbeams and for drifting pollen, petals and embers. The material turns them to the camera and moves them
def cards(name, slot, rows):
    """rows: centre (4x3 or 3), uv1, uv2 per card; corners in UV0"""
    P, A, B, C, I = [], [], [], [], []
    for pos, b, c in rows:
        k = len(P)
        for n, (u, v) in enumerate(((0, 1), (1, 1), (1, 0), (0, 0))): P.append(pos[n] if np.ndim(pos) == 2 else pos); A.append((u, v)); B.append(b); C.append(c)
        I += [[k, k + 1, k + 2], [k, k + 2, k + 3]]
    P = np.array(P, float); glb(name, [(slot, dict(pos=P, nrm=np.tile([0, 1.0, 0], (len(P), 1)), idx=np.array(I), uvs=[np.array(A, float), np.array(B, float), np.array(C, float)]))])
def beam(root, size, axis):
    axis = np.array(axis, float); axis /= np.linalg.norm(axis); root = np.array(root, float)
    return [root + axis * (1 - v) * 9.0 for v in (1, 1, 0, 0)], (size, 0), (root[0] * .37 % 1, root[2] * .37 % 1)
SUN = (-0.5, 0.72, -0.5); shafts = []
for k, rows in place.items():
    if k.startswith('SM_KWG_Tree_'):
        for r in rows:
            o = np.array(r[3])
            for off in ((1.8, 0, 1.4), (-1.5, 0, 2.6)): shafts.append(beam(o + off, 1.2 + (o[0] * 1.7 + off[0]) % 1.4, SUN))
cards('SM_KWG_Shafts_Sun', 'Shaft', shafts)
PYLONS = [(-67.2, 38.5), (-52.0, 38.8), (-50.5, 42.5), (-42.5, 50.5), (-38.8, 52.0), (-38.5, 67.2), (-68.5, 52.0), (-52.0, 68.5)]
for side, n in ((1, 'Red'), (-1, 'Blue')):
    cards('SM_KWG_Shafts_' + n, 'Shaft', [beam((x * side, 1.8, z * side), 1.3, (.1, 1, .05)) for x, z in PYLONS] + [beam((-56 * side, 2, 56 * side), 3.4, (.1, 1, .05)), beam((-72.4 * side, 1.5, 72.4 * side), 2.6, (.1, 1, .05))])
R = np.random.default_rng(7)
def air(name, n, lo, hi, size):
    cards(name, 'Air', [(R.uniform(lo, hi), (R.random(), size * R.uniform(.5, 1.3)), (R.random(), R.random())) for _ in range(n)])
air('SM_KWG_Air_Pollen', 1800, (-76, .5, -76), (76, 7.5, 76), .07)
air('SM_KWG_Air_Leaves', 220, (-76, 1, -76), (10, 7.5, 76), .20)
air('SM_KWG_Air_Petals', 110, (-73, 2, 35), (-35, 8, 73), .17)
air('SM_KWG_Air_Embers', 110, (35, 2, -73), (73, 8, -35), .09)
place['crystals'] = M['crystals']
json.dump(place, open(OUT + '/placements.json', 'w'))

# ---- textures
T = {'arena/textures': ['T_KW3L_Soil_D', 'T_KW3L_OakTrunk_D', 'T_KW3L_BirchTrunk_D', 'T_KW3L_PineTrunk_D', 'T_KW3L_OakLeaves_D', 'T_KW3L_BirchLeaves_D', 'T_KW3L_PineLeaves_D'],
     'arena/bases': ['BlossomLeaves', 'EmberLeaves', 'cyan_floor', 'orange_floor', 'stone'], 'arena/towers': ['cyan', 'orange'],
     'high/textures': ['arena_ao', 'arena_depth', 'base_floor_n', 'base_stone_n', 'T_KW3L_Moss_D', 'T_KW3L_Soil_N', 'T_KW3L_RockDetail_N']}
for folder, names in T.items():
    for n in names:
        to = 'T_KWG_' + {'cyan': 'Tower_cyan', 'orange': 'Tower_orange'}.get(n, n.replace('T_KW3L_', ''))
        shutil.copyfile(f'{GODOT}/{folder}/{n}.png', f'{OUT}/tex/{to}.png')
for n, to in (('noise', 'Noise'), ('ripple_a', 'RippleA'), ('ripple_b', 'RippleB')): shutil.copyfile(f'{SRC}/{n}.png', f'{OUT}/tex/T_KWG_{to}.png')

# ---- sky as Radiance .hdr (Unreal makes a cube map of it). Unreal and Godot start the panorama at different sides; see g03
sw, sh = M['sky']; sky = np.frombuffer(open(SRC + '/sky.bin', 'rb').read(), '<f4').reshape(sh, sw, 3)
m = sky.max(2); e = np.where(m > 1e-32, np.ceil(np.log2(np.maximum(m, 1e-32)) + 1e-9), 0); k = np.where(m > 1e-32, 256.0 / 2.0 ** e, 0)
rgbe = np.concatenate([np.clip(sky * k[..., None], 0, 255), np.where(m > 1e-32, e + 128, 0)[..., None]], 2).astype(np.uint8)
with open(OUT + '/tex/T_KWG_Sky.hdr', 'wb') as f:
    f.write(b'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %d +X %d\n' % (sh, sw)); f.write(rgbe.tobytes())
print('sky', sw, sh, 'mean', sky.mean((0, 1)), 'max', sky.max())
