"""Generate simple VFX particle meshes as OBJ (system Python). Units = cm, Z-up in our math; written
as OBJ (x, -y, z): the UE 5.8 OBJ importer maps OBJ (x, y, z) -> UE (x, -y, z), so meshes land Z-up as authored.
Sizes: everything ~100 cm across (radius 50) so Niagara Scale 1 = 1 m.

    python gen_meshes.py  -> ./meshes/*.obj
"""
import math
import os
import random

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "meshes")
os.makedirs(OUT, exist_ok=True)


class Mesh:
    def __init__(self):
        self.v, self.vt, self.vn, self.f = [], [], [], []

    def vert(self, p, uv, n):
        self.v.append(p); self.vt.append(uv)
        l = math.sqrt(sum(c * c for c in n)) or 1
        self.vn.append(tuple(c / l for c in n))
        return len(self.v)

    def tri(self, a, b, c):
        self.f.append((a, b, c))

    def write(self, name, yup=True):
        with open(os.path.join(OUT, name + ".obj"), "w") as fh:
            fh.write(f"# Kachi Wars VFX mesh {name} (procedural)\n")
            for (x, y, z) in self.v:
                fh.write(f"v {x:.4f} {-y:.4f} {z:.4f}\n")
            for (u, v) in self.vt:
                fh.write(f"vt {u:.5f} {1 - v:.5f}\n")
            for (x, y, z) in self.vn:
                fh.write(f"vn {x:.5f} {-y:.5f} {z:.5f}\n")
            for (a, b, c) in self.f:
                fh.write(f"f {a}/{a}/{a} {b}/{b}/{b} {c}/{c}/{c}\n")


def surface_of_revolution(name, profile, seg=48, axis="z"):
    """profile: list of (radius, height, v) bottom->top. Open surface, UV u around, v along profile.
    axis='x' builds it along +X (for cones pointing forward)."""
    m = Mesh()
    rows = []
    for (r, h, v) in profile:
        row = []
        for i in range(seg + 1):
            a = i / seg * 2 * math.pi
            c, s = math.cos(a), math.sin(a)
            if axis == "z":
                p = (r * c, r * s, h)
            else:
                p = (h, r * c, r * s)
            row.append((p, (i / seg, v), a))
        rows.append(row)
    idx = []
    for j, row in enumerate(rows):
        # normal: perpendicular to profile tangent
        j0, j1 = max(0, j - 1), min(len(profile) - 1, j + 1)
        dr = profile[j1][0] - profile[j0][0]
        dh = profile[j1][1] - profile[j0][1]
        ids = []
        for (p, uv, a) in row:
            c, s = math.cos(a), math.sin(a)
            nr, nh = dh, -dr
            n = (nr * c, nr * s, nh) if axis == "z" else (nh, nr * c, nr * s)
            ids.append(m.vert(p, uv, n))
        idx.append(ids)
    for j in range(len(idx) - 1):
        for i in range(seg):
            a, b, c, d = idx[j][i], idx[j][i + 1], idx[j + 1][i + 1], idx[j + 1][i]
            m.tri(a, b, c); m.tri(a, c, d)
    m.write(name)


def funnel():
    # tornado funnel: narrow bottom, wide flared top, 200 cm tall
    prof = []
    for k in range(17):
        t = k / 16
        r = 12 + 38 * t ** 1.6
        prof.append((r, t * 200, t))
    surface_of_revolution("SM_KW_Funnel", prof)


def dome():
    prof = []
    for k in range(17):
        t = k / 16
        ang = t * math.pi / 2
        prof.append((50 * math.cos(ang) + 0.001, 50 * math.sin(ang), t))
    surface_of_revolution("SM_KW_Dome", prof)


def tube():
    surface_of_revolution("SM_KW_Tube", [(50, 0, 0), (50, 25, 0.25), (50, 50, 0.5), (50, 75, 0.75), (50, 100, 1)])


def cone_shell():
    # shockwave cone opening forward along +X: tip at x=0, mouth radius 50 at x=100
    prof = []
    for k in range(9):
        t = k / 8
        prof.append((2 + 48 * t ** 0.8, t * 100, t))
    surface_of_revolution("SM_KW_ConeShell", prof, axis="x")


def band():
    # vertical ring wall (shockwave wall), radius 50, height 30, UV v up
    surface_of_revolution("SM_KW_Band", [(50, 0, 0), (50, 15, 0.5), (50, 30, 1)], seg=64)


def rock(name, seed):
    random.seed(seed)
    m = Mesh()
    # jittered icosphere-ish (octahedron subdivided once), flat-shaded faces
    base = [(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)]
    faces = [(0, 2, 4), (2, 1, 4), (1, 3, 4), (3, 0, 4), (2, 0, 5), (1, 2, 5), (3, 1, 5), (0, 3, 5)]
    verts = [list(v) for v in base]
    def mid(a, b, cache={}):
        key = (min(a, b), max(a, b))
        if key not in cache:
            p = [(verts[a][i] + verts[b][i]) / 2 for i in range(3)]
            l = math.sqrt(sum(c * c for c in p))
            verts.append([c / l for c in p]); cache[key] = len(verts) - 1
        return cache[key]
    nf = []
    for (a, b, c) in faces:
        ab, bc, ca = mid(a, b), mid(b, c), mid(c, a)
        nf += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
    sx, sy, sz = random.uniform(0.8, 1.2), random.uniform(0.7, 1.1), random.uniform(0.55, 0.9)
    vv = [(v[0] * 50 * sx * random.uniform(0.75, 1.15), v[1] * 50 * sy * random.uniform(0.75, 1.15),
           v[2] * 50 * sz * random.uniform(0.75, 1.15)) for v in verts]
    for (a, b, c) in nf:
        pa, pb, pc = vv[a], vv[b], vv[c]
        u = [pb[i] - pa[i] for i in range(3)]; w = [pc[i] - pa[i] for i in range(3)]
        n = (u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0])
        ia = m.vert(pa, (0.5 + pa[0] / 100, 0.5 + pa[1] / 100), n)
        ib = m.vert(pb, (0.5 + pb[0] / 100, 0.5 + pb[1] / 100), n)
        ic = m.vert(pc, (0.5 + pc[0] / 100, 0.5 + pc[1] / 100), n)
        # outward winding check
        cen = [(pa[i] + pb[i] + pc[i]) / 3 for i in range(3)]
        if sum(n[i] * cen[i] for i in range(3)) < 0:
            m.tri(ia, ic, ib)
        else:
            m.tri(ia, ib, ic)
    m.write(name)


def shard():
    # elongated crystal: hexagonal bipyramid along +Z, 100 tall, radius 18
    m = Mesh()
    top, bot = (0, 0, 100), (0, 0, 0)
    ring = [(18 * math.cos(i / 6 * 2 * math.pi), 18 * math.sin(i / 6 * 2 * math.pi), 30) for i in range(6)]
    for i in range(6):
        a, b = ring[i], ring[(i + 1) % 6]
        for (p0, p1, p2) in ((a, b, top), (b, a, bot)):
            u = [p1[k] - p0[k] for k in range(3)]; w = [p2[k] - p0[k] for k in range(3)]
            n = (u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0])
            i0 = m.vert(p0, (0, 1), n); i1 = m.vert(p1, (1, 1), n); i2 = m.vert(p2, (0.5, 0), n)
            m.tri(i0, i1, i2)
    m.write("SM_KW_Shard")


if __name__ == "__main__":
    funnel(); dome(); tube(); cone_shell(); band(); shard()
    for k in range(3):
        rock(f"SM_KW_Rock{k + 1}", 100 + k)
    print(sorted(os.listdir(OUT)))
