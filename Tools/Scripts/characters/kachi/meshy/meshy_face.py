# Replaces a Meshy outfit's baked face with Kachi's own Face mesh (clean eyes/mouth + 56 expression morphs).
import bpy, bmesh, numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from meshy_skin import recolor, clean_mark

HELMET = {"titan"}   # face is behind a visor: align on skin only and keep the visor
SKIP = {"titan"}       # user decision 2026-12-16: the Heavy Mecha keeps its original Meshy head and helmet
SCALE = {"seraphina": 0.90}              # class id -> face size override (1 = original Kachi face)
DEBUG = False            # True: also write T_KachiClass_<id>_skinmask.png (recoloured texels in blue)
NUDGE = {}              # class id -> (dx, dy, dz) metres, manual correction on top of the automatic fit
_lin = lambda c: np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def _img(path):
    im = bpy.data.images.load(path); w, h = im.size
    a = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(a); return a.reshape(h, w, 4)[:, :, :3]


def _sample(a, uv):
    h, w = a.shape[:2]; return a[(uv[:, 1] % 1 * (h - 1)).astype(int), (uv[:, 0] % 1 * (w - 1)).astype(int)]


def _tris(me):
    """centroids, normals, colours-uv per polygon"""
    n = len(me.polygons); c = np.empty(n * 3); me.polygons.foreach_get("center", c)
    nn = np.empty(n * 3); me.polygons.foreach_get("normal", nn)
    uv = np.empty(len(me.loops) * 2); me.uv_layers.active.data.foreach_get("uv", uv); uv = uv.reshape(-1, 2)
    st = np.array([p.loop_start for p in me.polygons]); tot = np.array([p.loop_total for p in me.polygons])
    return c.reshape(-1, 3), nn.reshape(-1, 3), np.stack([uv[st], uv[st + 1], uv[st + 2]], 1)


def fit_face(cid, mesh, face, arm, T, base_png):
    if cid in SKIP:
        bpy.data.objects.remove(face); return None
    me, fm = mesh.data, face.data
    tex = _img(base_png); C, N, UV = _tris(me)
    col = np.median(np.stack([_sample(tex, UV.mean(1))] + [_sample(tex, UV[:, k] * .7 + UV.mean(1) * .3) for k in range(3)]), 0)
    mx, mn = col.max(1), col.min(1); sat = (mx - mn) / np.maximum(mx, 1e-3)
    hair = (sat > 0.60) & (col[:, 0] > 0.28) & (col[:, 1] < 0.45 * col[:, 0])
    skin = (mx > 0.55) & (sat < 0.45) & (sat > 0.03) & (col[:, 0] >= col[:, 1]) & (col[:, 1] >= col[:, 2] - 0.02)
    hz, hy = T["head"][2], T["head"][1]
    # polygons that carry some hair colour (strand edges): cutting those by their middle colour leaves a saw-tooth hairline
    w7 = [(1, 0, 0), (0, 1, 0), (0, 0, 1), (.5, .5, 0), (0, .5, .5), (.5, 0, .5), (1/3, 1/3, 1/3)]
    c7 = np.stack([_sample(tex, sum(a * (UV[:, k] * .9 + UV.mean(1) * .1) for k, a in enumerate(w))) for w in w7])
    m7, n7 = c7.max(2), c7.min(2)
    strand = (((m7 - n7) / np.maximum(m7, 1e-3) > 0.60) & (c7[..., 0] > 0.28) & (c7[..., 1] < 0.45 * c7[..., 0])).mean(0) >= 0.28
    # chin: centre-line, front, skin facing down/forward around the head joint
    fv = np.array([v.co for v in fm.vertices]); kslot = {m.name: i for i, m in enumerate(fm.materials)}
    fmi = np.array([p.material_index for p in fm.polygons]); fc = np.array([p.center for p in fm.polygons])
    fs = fc[fmi == kslot["Kachi_FaceSkin"]]
    def profile(P, z0, z1, n=60):                 # most forward y per height on the centre line
        zs = np.linspace(z0, z1, n); m = np.abs(P[:, 0]) < 0.014; out = np.full(n, np.nan)
        for i, zz in enumerate(zs):
            k = m & (np.abs(P[:, 2] - zz) < 0.004)
            if k.any(): out[i] = P[k, 1].min()
        return zs, out
    # dense surface points of the Meshy head (polygons are large compared with facial features)
    me.calc_loop_triangles(); bv = BVHTree.FromPolygons([v.co for v in me.vertices], [p.vertices[:] for p in me.polygons])
    fb = BVHTree.FromPolygons([v.co for v in fm.vertices], [p.vertices[:] for p in fm.polygons if p.material_index == kslot["Kachi_FaceSkin"]])
    def cast(b, x, z, ok=None):                   # first surface from the front, skipping rejected polygons
        o = Vector((x, -1.0, z))
        for _ in range(8):
            p, n, i, d = b.ray_cast(o, Vector((0, 1, 0)))
            if p is None: return np.nan
            if ok is None or ok[i]: return p.y
            o = p + Vector((0, 1e-4, 0))
        return np.nan
    zk = np.arange(fv[:, 2].min(), fv[:, 2].min() + 0.15, 0.002); xs = (-0.03, -0.02, -0.01, 0, 0.01, 0.02, 0.03)
    K = np.array([[cast(fb, x, z) for x in xs] for z in zk])
    nh = skin if cid in HELMET else ~hair; best = (1e9, 0, 0)
    for dz in np.arange(-0.056, -0.0199, 0.002):
        A = np.array([[cast(bv, x, z + dz, nh) for x in xs] for z in zk]); D = A - K
        D = D[(zk > 1.395) & (zk < (1.45 if cid in HELMET else 1.50))]; g = np.isfinite(D)
        if g.mean() < 0.3: continue
        dy = np.median(D[g]); e = np.minimum(np.abs(D[g] - dy), 0.02).mean() + 0.02 * (1 - g.mean())
        if e < best[0]: best = (e, dy, dz)
    e, dy, dz = best; nd = NUDGE.get(cid, (0, 0, 0))
    # ---- size: match the width of this outfit's own face (the hair is modelled around it). Cheek profile of both faces at
    # several heights above the chin; anchored at the chin tip so only size changes.
    chin = np.array([0, np.nanmin(K[:8]), zk[0]])
    lowz = [z for z, r in zip(zk, K) if np.isfinite(r[3])]; chin[2] = lowz[0]
    def halfwidth(b, ok, z, yfront, depth):       # half width where the cheek has receded by `depth` from the centre
        w = []
        for sg in (1, -1):
            last = np.nan
            for x in np.arange(0.02, 0.10, 0.001):
                y = cast(b, sg * x, z, ok)
                if np.isfinite(y) and y < yfront + depth: last = x
            w.append(last)
        return np.nanmean(w) if np.isfinite(w).any() else np.nan
    rat = []
    for h in np.arange(0.012, 0.062, 0.004):
        kf, mf = cast(fb, 0, chin[2] + h), cast(bv, 0, chin[2] + h + dz, nh)
        if not (np.isfinite(kf) and np.isfinite(mf)): continue
        for dep in (0.02, 0.03, 0.04):
            r = halfwidth(bv, nh, chin[2] + h + dz, mf, dep) / halfwidth(fb, None, chin[2] + h, kf, dep)
            if np.isfinite(r): rat.append(r)
    auto = float(np.median(rat)) if rat else 0.9
    scl = SCALE.get(cid, float(np.clip(auto, 0.84, 1.0)))
    fv0 = fv.copy(); rs = lambda a: (a - chin) * scl + chin
    if fm.shape_keys:
        for kb in fm.shape_keys.key_blocks:
            q = np.empty(len(fm.vertices) * 3, np.float32); kb.data.foreach_get("co", q); kb.data.foreach_set("co", rs(q.reshape(-1, 3)).astype(np.float32).ravel())
    fv = rs(fv); fc = rs(fc); fs = rs(fs); fm.vertices.foreach_set("co", fv.astype(np.float32).ravel()); fm.update()
    off = Vector((nd[0], dy + nd[1], dz + nd[2])); ov = np.array(off)
    if cid in HELMET: hair = hair | ~skin          # keep the visor like hair
    # ---- which part of Kachi's face is visible: drop skull / ears that sit over this outfit's own hair
    eyes = fc[np.isin(fmi, [kslot["Kachi_EyeIris"]])] + ov
    el = [eyes[eyes[:, 0] * q > 0].mean(0) for q in (1, -1)]; ez = el[0][2]
    isskin = fmi == kslot["Kachi_FaceSkin"]; fn_ = np.array([p.normal for p in fm.polygons]); drop = np.zeros(len(fc), bool)
    for i in np.nonzero(isskin)[0]:
        c = fc[i] + ov
        if c[2] > ez + 0.062 or c[1] > hy - 0.005 and c[2] > chin[2] + off.z + 0.045: drop[i] = True; continue
        if c[2] > ez + 0.022 or abs(c[0]) > 0.058 and c[2] > ez - 0.05:
            o = Vector(c); dr = Vector((-fn_[i])); far = 0.0
            for _ in range(5):
                h, _n, j, d = bv.ray_cast(o, dr, 0.03 - far)
                if h is None: break
                if hair[j]: drop[i] = True; break
                far += d + 1e-4; o = h + dr * 1e-4
                if far >= 0.03: break
    # ---- remove Meshy's face
    keepf = [p.vertices[:] for p in fm.polygons if not drop[p.index] and p.material_index in
             (kslot["Kachi_FaceSkin"], kslot["Kachi_EyeWhite"], kslot["Kachi_EyeIris"])]
    S = BVHTree.FromPolygons([v.co + off for v in fm.vertices], keepf)
    kill = np.zeros(len(C), bool); zmin = fv[:, 2].min() + off.z; chinz = chin[2] + off.z + 0.06
    def ineye(q, a, b): return any(((q[0] - w[0]) / a) ** 2 + ((q[2] - w[2]) / b) ** 2 < 1 for w in el)
    lens = lambda q: cid == "nova" and q[0] > 0.0 and abs(q[2] - ez) < 0.032
    for i in np.nonzero((C[:, 2] > zmin + 0.004) & (C[:, 1] < hy + 0.05) & (np.abs(C[:, 0]) < 0.10))[0]:
        p, n, _, d = S.find_nearest(Vector(C[i]))
        if p is None or d > 0.030: continue
        front = (Vector(C[i]) - p).dot(n)         # > 0: in front of the new face
        if lens(C[i]) and not skin[i]: kill[i] = front < -0.012; continue
        if not hair[i]:
            lim = 0.016 if ineye(C[i], 0.030, 0.022) else (0.014 if skin[i] else 0.005)
            if skin[i] and abs(C[i, 0]) < 0.045 and abs(C[i, 2] - (chin[2] + off.z)) < 0.022: lim = 0.024      # loose chin slivers
            if strand[i] and not ineye(C[i], 0.030, 0.022): lim = min(lim, 0.001)
            kill[i] = front < lim
        elif cid not in HELMET and ineye(C[i], 0.015, 0.014): kill[i] = front < 0.011       # old iris
        elif cid not in HELMET and ineye(C[i], 0.022, 0.015): kill[i] = front < 0.005
        elif abs(C[i, 0]) < 0.034 and C[i, 2] < ez - 0.030 and C[i, 2] > chinz - 0.05: kill[i] = front < 0.006
    # The new face is an open shell (no ears, nape or skull). Around its outer rim the outfit's own head stays, tucked just
    # under the new skin, so nothing is see-through behind the ears and under the jaw.
    tuck = np.zeros(len(me.vertices), bool)
    if cid not in HELMET:
        front_y = np.nanmin(K[:, 3] if np.isfinite(K[:, 3]).any() else K) + off.y; cnt = {}
        pos = [tuple(np.round(np.array(v.co + off), 5)) for v in fm.vertices]
        for f in keepf:
            for a, b in zip(f, f[1:] + f[:1]):
                k = tuple(sorted((pos[a], pos[b]))); cnt[k] = cnt.get(k, 0) + 1
        rim = np.array([q for k, c in cnt.items() if c == 1 for q in k if q[1] > front_y + 0.035 or q[2] > ez + 0.035])
        near = np.array([np.sqrt(((rim - c) ** 2).sum(1).min()) if kill[i] else 9.0 for i, c in enumerate(C)])
        save = kill & (near < 0.032) & ((C[:, 1] > front_y + 0.030) | (C[:, 2] > ez + 0.035))
        save &= np.array([not ineye(c, 0.036, 0.026) for c in C])
        save |= kill & (C[:, 1] > front_y + 0.050)          # whole ear / nape
        live = np.zeros(len(me.vertices), bool)
        for pl in me.polygons:
            if not kill[pl.index]: live[list(pl.vertices)] = True
        for pl in me.polygons:
            if save[pl.index]: tuck[list(pl.vertices)] = True
        tuck &= ~live
        for i in np.nonzero(tuck)[0]:
            q = me.vertices[i].co; p, n, _, d = S.find_nearest(q)
            if p is None: continue
            f = (q - p).dot(n)
            if -0.0025 < f < 0.010 and abs(d - abs(f)) < 0.002: me.vertices[i].co = p - n * 0.0025
        kill_mesh = kill & ~save
    else: kill_mesh = kill
    # strands / visor / lens that now sit in or just under the new skin are lifted in front of it
    vk = np.zeros(len(me.vertices), bool); va = np.zeros(len(me.vertices), bool); lift = {}
    for pl in me.polygons:
        if not kill[pl.index]: va[list(pl.vertices)] = True
    deep = 0.016 if cid in HELMET or cid == "nova" else 0.008
    for i in np.nonzero(va)[0]:
        q = me.vertices[i].co
        if q.y > hy - 0.02 or q.z < chinz - 0.03 or abs(q.x) > 0.085: continue
        p, n, _, d = S.find_nearest(q)
        if p is None or d > 0.02: continue
        f = (q - p).dot(n)
        if -deep < f < 0.003 and abs(d - abs(f)) < 0.002: lift[i] = p + n * 0.003
    for i, q in lift.items(): me.vertices[i].co = q
    # skin tone of this outfit: neck / chest skin below the face
    # lit, exposed body skin: chest / neck / upper arms / hands (not the shadowed strip under the chin)
    tc = sat * 0 + (col[:, 1] - col[:, 2]) / np.maximum(mx - mn, 1e-3)          # 0 = pink, 1 = yellow
    strict = skin & (mx > 0.78) & (sat > 0.09) & (sat < 0.42) & (tc > 0.02) & (tc < 0.62)
    body = strict & (C[:, 2] > zmin - 0.22) & (C[:, 2] < zmin + 0.02) & (C[:, 1] < hy + 0.03)
    if cid in ("seraphina", "nova"): body = strict & kill                       # no bare skin on these outfits: original face tone
    area = np.array([q.area for q in me.polygons]); gname = {g.index: g.name for g in mesh.vertex_groups}
    vb = [gname[max(v.groups, key=lambda g: g.weight).group] if v.groups else "" for v in me.vertices]; pb = [vb[p.vertices[0]] for p in me.polygons]
    bm = bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[bm.faces[i] for i in np.nonzero(kill_mesh)[0]], context="FACES"); bm.to_mesh(me); bm.free(); me.update()
    # ---- new face: moved (all shape keys too), rigid on the head bone
    if fm.shape_keys:
        for kb in fm.shape_keys.key_blocks:
            a = np.empty(len(fm.vertices) * 3, np.float32); kb.data.foreach_get("co", a)
            kb.data.foreach_set("co", (a.reshape(-1, 3) + np.array(off, np.float32)).ravel())
    fm.vertices.foreach_set("co", (fv + np.array(off)).astype(np.float32).ravel()); fm.update()
    for g in list(face.vertex_groups):
        if g.name not in arm.data.bones: face.vertex_groups.remove(g)
    fi = _img(bpy.path.abspath(next(n.image.filepath for n in fm.materials[kslot["Kachi_FaceSkin"]].node_tree.nodes if n.type == "TEX_IMAGE")))
    kt = _lin(np.median(_sample(fi, _tris(fm)[2].mean(1)[fmi == kslot["Kachi_FaceSkin"]]), 0))
    face.vertex_groups.clear(); face.vertex_groups.new(name="head").add(list(range(len(fv))), 1.0, "REPLACE")
    bm = bmesh.new(); bm.from_mesh(fm); bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[bm.faces[i] for i in np.nonzero(drop)[0]], context="FACES"); bm.to_mesh(fm); bm.free(); fm.update()
    vid = {}; tri = np.array([[vid.setdefault(tuple(np.round(me.vertices[v].co, 5)), len(vid)) for v in p.vertices[:3]] for p in me.polygons])
    noskin = (C[:, 2] > ez + 0.03) if cid == "seraphina" else np.zeros(len(C), bool)      # gold hat
    if cid == "nova":
        tex = clean_mark(tex, UV, np.nonzero(hair & (C[:, 2] > ez + 0.045) & (C[:, 2] < ez + 0.085) & (np.abs(C[:, 0]) < 0.03) & (C[:, 1] < hy))[0])
    recolor(cid, base_png, tex, UV, col, area, pb, tri, noskin, body, kt, debug=base_png.replace("_D.png", "_skinmask.png") if DEBUG else None)
    if DEBUG: recolor(cid, base_png, tex, UV, col, area, pb, tri, noskin, body, kt)
    tint = [1.0, 1.0, 1.0]           # the face keeps Kachi's own colour; the body texture was matched to it
    print("KB   face", cid, "err %.4f" % e, "scale %.3f (auto %.3f)" % (scl, auto), "off", [round(v, 3) for v in off], "removed", int(kill_mesh.sum()), "kept rim", int((kill & ~kill_mesh).sum()), "dropped", int(drop.sum()), "lifted", len(lift), "tint", np.round(tint, 2), "skin polys", int(body.sum()))
    return {"tint": tint}
