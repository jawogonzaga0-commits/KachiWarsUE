# Blender helpers shared by n10 (bodies) and n30 (weapons): arrays, decimation, hidden faces, atlas charts, texture bake.
import bpy, bmesh, math
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree


def rot_between(a, b): return np.array(Vector(a).rotation_difference(Vector(b)).to_matrix())


def pixels(im):
    a = np.empty(im.size[0] * im.size[1] * 4, np.float32); im.pixels.foreach_get(a); return a.reshape(im.size[1], im.size[0], 4)[..., :3].copy()


def save_png(arr, path):
    h, w = arr.shape[:2]; im = bpy.data.images.new("out", w, h, alpha=False)
    im.pixels.foreach_set(np.concatenate([arr, np.ones((h, w, 1), np.float32)], 2).astype(np.float32).ravel())
    im.filepath_raw = path; im.file_format = "PNG"; im.save(); bpy.data.images.remove(im)


def fill_gutter(img, mask):
    """push-pull: empty texels take the colour of the nearest island"""
    img, m = img * mask[..., None], mask.astype(np.float32)
    if img.shape[0] > 1:
        h = img.shape[0] // 2; w = img.shape[1] // 2
        ms = m.reshape(h, 2, w, 2).sum((1, 3)); cs = img.reshape(h, 2, w, 2, 3).sum((1, 3))
        low = fill_gutter(cs / np.maximum(ms, 1e-6)[..., None], (ms > 0))
        return np.where(m[..., None] > 0, img, low.repeat(2, 0).repeat(2, 1))
    return img


def mesh_arrays(o):
    me = o.data; me.calc_loop_triangles()
    V = np.array([o.matrix_world @ v.co for v in me.vertices]); n = len(me.loop_triangles)
    T, L = np.empty(n * 3, np.int32), np.empty(n * 3, np.int32)
    me.loop_triangles.foreach_get("vertices", T); me.loop_triangles.foreach_get("loops", L)
    uv = np.empty(len(me.loops) * 2, np.float32); me.uv_layers[0].data.foreach_get("uv", uv)
    return V, T.reshape(-1, 3), uv.reshape(-1, 2)[L].reshape(-1, 3, 2)


def make_mesh(name, V, T, UV, G, names):
    me = bpy.data.meshes.new(name); me.from_pydata(V.tolist(), [], T.tolist()); uvl = me.uv_layers.new(name="UVMap")
    uvl.data.foreach_set("uv", UV.reshape(-1).astype(np.float32)); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    for k, b in enumerate(names):
        idx = np.nonzero(G[:, k] > 1e-3)[0]
        if len(idx):
            g = o.vertex_groups.new(name=b)
            for i in idx: g.add([int(i)], float(G[i, k]), "REPLACE")
    return o


def activate(o):
    bpy.ops.object.select_all(action="DESELECT"); bpy.context.view_layer.objects.active = o; o.select_set(True)


def weld(o, dist=2e-5):
    bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=dist)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=1e-6); bm.to_mesh(o.data); bm.free()


def decimate(o, target):
    n = len(o.data.polygons)
    if n > target:
        activate(o); m = o.modifiers.new("d", "DECIMATE"); m.ratio = target / n; m.use_collapse_triangulate = True; bpy.ops.object.modifier_apply(modifier="d")
    return len(o.data.polygons)


DIRS = np.array([(math.cos(a) * math.sqrt(1 - z * z), math.sin(a) * math.sqrt(1 - z * z), z) for i in range(120) for z in [1 - 2 * (i + .5) / 120] for a in [i * 2.399963]])


def drop_hidden(o, occluders, spread=.8, keep=None):
    """removes faces that no outside view can see (body skin and lining closed in by the armour)"""
    vs, ts, b0 = [], [], 0
    for V, T in occluders: vs.append(V); ts.append(T + b0); b0 += len(V)
    bvh = BVHTree.FromPolygons(np.concatenate(vs).tolist(), np.concatenate(ts).tolist())
    bm = bmesh.new(); bm.from_mesh(o.data); kill = []
    for f in bm.faces:
        if keep and keep(f.calc_center_median()): continue
        n = f.normal; seen = False; pts = [f.calc_center_median()] + [f.calc_center_median().lerp(v.co, spread) for v in f.verts]
        for p in pts:
            for s in (1, -1):
                q = p + n * (s * 6e-4)
                for d in DIRS:
                    d = Vector(d)
                    if d.dot(n) * s > .05 and bvh.ray_cast(q, d, 5)[0] is None: seen = True; break
                if seen: break
            if seen: break
        if not seen: kill.append(f)
    k = len(kill); bmesh.ops.delete(bm, geom=kill, context="FACES"); bm.to_mesh(o.data); bm.free(); return k


def bake(o, part_of_face, sources, size, colour=None, SS=2, skip=None):
    """o: low mesh with the new UV; sources[part] = (V, T, UV, image) of the original; nearest original surface with a matching normal gives the colour"""
    me = o.data; me.calc_loop_triangles(); R = size * SS
    img, mask = np.zeros((R, R, 3), np.float32), np.zeros((R, R), bool); uv = me.uv_layers[0].data; W = o.matrix_world
    bv = {p: (BVHTree.FromPolygons(s[0].tolist(), s[1].tolist()), s) for p, s in sources.items()}
    for t in me.loop_triangles:
        part = int(part_of_face[t.polygon_index]); q = np.array([uv[l].uv for l in t.loops]) * R - .5
        lo, hi = np.maximum(np.ceil(q.min(0) - .5).astype(int), 0), np.minimum(np.floor(q.max(0) + .5).astype(int), R - 1)
        if (hi < lo).any(): continue
        X, Y = np.meshgrid(np.arange(lo[0], hi[0] + 1), np.arange(lo[1], hi[1] + 1)); a, b, c = q
        den = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
        if abs(den) < 1e-9: continue
        w1 = ((X - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (Y - a[1])) / den; w2 = ((b[0] - a[0]) * (Y - a[1]) - (X - a[0]) * (b[1] - a[1])) / den; w0 = 1 - w1 - w2
        e = 0.75 / max(1e-6, min(np.linalg.norm(b - a), np.linalg.norm(c - a), np.linalg.norm(c - b))); ok = (w0 > -e) & (w1 > -e) & (w2 > -e)
        xs, ys = X[ok], Y[ok]
        if not len(xs): continue
        if part < 0: img[ys, xs] = colour[part]; mask[ys, xs] = True; continue
        bvh, (SV, ST, SUV, im) = bv[part]; H, Wd = im.shape[:2]
        co = [np.array(me.vertices[i].co) for i in t.vertices]; nrm = [np.array(me.vertices[i].normal) for i in t.vertices]; fn = np.array(t.normal)
        PT = w0[ok][:, None] * co[0] + w1[ok][:, None] * co[1] + w2[ok][:, None] * co[2]; fv = Vector(fn); LO, FI = [], []; near = bvh.find_nearest
        for p in PT.tolist():
            loc, n, fi, dist = near(p)
            if n.dot(fv) < .1:
                best = None
                for l2, n2, f2, d2 in bvh.find_nearest_range(p, dist + .006):
                    if n2.dot(fv) > .3 and (best is None or d2 < best[2]): best = (l2, f2, d2)
                if best: loc, fi = best[0], best[1]
            LO.append(loc[:]); FI.append(fi)
        fi = np.array(FI); A, Bb, C = SV[ST[fi, 0]], SV[ST[fi, 1]], SV[ST[fi, 2]]; v0, v1, v2 = Bb - A, C - A, np.array(LO) - A; dt = lambda i, j: (i * j).sum(1)
        d00, d01, d11, d20, d21 = dt(v0, v0), dt(v0, v1), dt(v1, v1), dt(v2, v0), dt(v2, v1); dd = np.maximum(d00 * d11 - d01 * d01, 1e-18)
        g1 = np.clip((d11 * d20 - d01 * d21) / dd, 0, 1); g2 = np.minimum(np.clip((d00 * d21 - d01 * d20) / dd, 0, 1), 1 - g1); s = SUV[fi]
        st = s[:, 0] * (1 - g1 - g2)[:, None] + s[:, 1] * g1[:, None] + s[:, 2] * g2[:, None]
        px = im[np.clip((st[:, 1] * H).astype(int), 0, H - 1), np.clip((st[:, 0] * Wd).astype(int), 0, Wd - 1)]; good = np.ones(len(px), bool)
        if skip: good = ~(((PT[:, 0] - skip[0][0]) ** 2 + (PT[:, 2] - skip[0][2]) ** 2 < skip[1] ** 2) & (PT[:, 1] > .03) & (px[:, 0] > .35))
        img[ys[good], xs[good]] = px[good]; mask[ys[good], xs[good]] = True
    n = mask.reshape(size, SS, size, SS).sum((1, 3)); im2 = (img * mask[..., None]).reshape(size, SS, size, SS, 3).sum((1, 3)) / np.maximum(n, 1)[..., None]
    return fill_gutter(im2, n > 0), (n > 0).mean()


def charts(o, limit=72):
    """seams for a clean atlas: charts grown from the biggest faces while the surface stays within `limit` degrees of the chart's own direction, crumbs merged"""
    import heapq
    bm = bmesh.new(); bm.from_mesh(o.data); bm.faces.ensure_lookup_table(); F = bm.faces; N = [f.normal.copy() for f in F]; A = [f.calc_area() for f in F]; c = math.cos(math.radians(limit))
    for _ in range(2): N = [(N[f.index] * A[f.index] + sum((N[g.index] * A[g.index] for e in f.edges for g in e.link_faces if g != f), Vector())).normalized() or N[f.index] for f in F]
    ch = [-1] * len(F); n = 0; mean = []
    for seed in sorted(range(len(F)), key=lambda i: -A[i]):
        if ch[seed] >= 0: continue
        m = N[seed] * A[seed]; q = [(0., seed)]; 
        while q:
            _, i = heapq.heappop(q)
            if ch[i] >= 0 or N[i].dot(m.normalized()) < c: continue
            ch[i] = n; m = m + N[i] * A[i]
            for e in F[i].edges:
                if len(e.link_faces) == 2:
                    for g in e.link_faces:
                        if ch[g.index] < 0: heapq.heappush(q, (1 - N[g.index].dot(m.normalized()), g.index))
        mean.append(m); n += 1
    for _ in range(4):           # crumbs -> the neighbour with the longest common border
        cnt = np.bincount(ch, minlength=n); ar = np.bincount(ch, weights=A, minlength=n); border = {}
        for e in bm.edges:
            if len(e.link_faces) == 2:
                a, b = ch[e.link_faces[0].index], ch[e.link_faces[1].index]
                if a != b:
                    for x, y in ((a, b), (b, a)): border.setdefault(x, {}); border[x][y] = border[x].get(y, 0) + e.calc_length()
        to = {}
        for x in range(n):
            if 0 < cnt[x] and (cnt[x] < 10 or ar[x] < 6e-5) and x in border:
                y = max((y for y in border[x] if y not in to), key=lambda y: border[x][y] * (1 if mean[x].normalized().dot(mean[y].normalized()) > -.2 else .02), default=None)
                if y is not None and (ar[y] >= ar[x]) and mean[x].normalized().dot(mean[y].normalized()) > -.2: to[x] = y
        if not to: break
        ch = [to.get(x, x) for x in ch]
    for e in bm.edges: e.seam = len(e.link_faces) != 2 or ch[e.link_faces[0].index] != ch[e.link_faces[1].index]
    bm.to_mesh(o.data); bm.free(); at = o.data.attributes.new("chart", "INT", "FACE"); at.data.foreach_set("value", np.array(ch, np.int32)); return len(set(ch))


def rescue(o):
    """charts the unwrapper squeezed (part of the chart with almost no texels) are laid flat along their own direction instead"""
    me = o.data; ch = np.empty(len(me.polygons), np.int32); me.attributes["chart"].data.foreach_get("value", ch); uv = me.uv_layers[0].data; V = np.array([v.co for v in me.vertices]); n = 0
    L = np.array([tuple(p.loop_indices)[:3] for p in me.polygons]); VI = np.array([tuple(p.vertices)[:3] for p in me.polygons]); U = np.array([x.uv for x in uv]); P, Q = V[VI], U[L]
    cr = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0]); ar = np.linalg.norm(cr, axis=1) / 2; e1, e2 = Q[:, 1] - Q[:, 0], Q[:, 2] - Q[:, 0]; ua = np.abs(e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]) / 2
    d = np.sqrt(np.nan_to_num(ua) / np.maximum(ar, 1e-12)); order = np.argsort(ch, kind="stable"); cut = np.nonzero(np.diff(ch[order]))[0] + 1
    for f in np.split(order, cut):
        a = ar[f]; mean = math.sqrt(max(np.nan_to_num(ua[f]).sum(), 0) / max(a.sum(), 1e-12))
        if a.sum() < 2e-4 or a[d[f] < .45 * mean].sum() < .12 * a.sum(): continue
        m = Vector(cr[f].sum(0)).normalized(); x = m.orthogonal().normalized(); y = m.cross(x); n += 1
        for l, v in zip(L[f].ravel(), VI[f].ravel()): uv[l].uv = (float(V[v] @ np.array(x)), float(V[v] @ np.array(y)))
    print("KB flat charts", n)


def density(o, pid, order):
    """texel density per chart: front torso and headgear up; plain hands, neck skin, feet and crumbs down"""
    me = o.data; ch = np.empty(len(me.polygons), np.int32); me.attributes["chart"].data.foreach_get("value", ch); ar = np.array([p.area for p in me.polygons])
    ct = np.array([p.center for p in me.polygons]); nm = np.array([p.normal for p in me.polygons]); uv = me.uv_layers[0].data
    for c in np.unique(ch):
        f = np.nonzero(ch == c)[0]; a = ar[f].sum(); w = ar[f] / max(a, 1e-12); p, n = (ct[f] * w[:, None]).sum(0), (nm[f] * w[:, None]).sum(0); part = pid[f[0]]
        k = 1.35 if p[2] > .75 and n[1] < .1 and abs(p[0]) < .25 else (.75 if p[2] < .3 else 1.)
        if part < 0: k = .3 if part > -4 else .7
        elif order[part] == "Headgear": k = 1.6
        elif order[part] == "Body": k = .6
        k *= min(1, max(.4, (a / 1.2e-3) ** .22))
        L = [l for i in f for l in me.polygons[i].loop_indices]; q = np.array([uv[l].uv for l in L])
        if not np.isfinite(q).all(): q = np.zeros_like(q)
        for l, v in zip(L, q * k): uv[l].uv = v


def warp(x, knots):      # piecewise linear: gives the eyes / mouth area of the flat face texture most of the space (the rest is plain skin)
    return np.interp(x, knots[0], knots[1])
