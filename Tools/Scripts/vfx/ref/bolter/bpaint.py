"""Painter helpers shared by the meteor / hammer / knockback texture generators (system Python, numpy + Pillow).
Channel layout used by paintkit's M_*_Paint material:
  R erosion priority (1 = dissolves last)   G heat (emissive ramp position)   B opacity of the dark body   A painted shading
"""
import math
import os
import random
import sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(os.path.dirname(HERE)))
from gen_textures import periodic_fbm, smooth   # noqa
import gen_meshes
from gen_meshes import Mesh   # noqa

N = 512
NZ = [periodic_fbm(N, seed=s, base=4, persistence=p) for s, p in ((101, .5), (102, .55), (103, .6), (104, .5))]


def nz(u, v, k=0):
    """Tileable fBm, one tile per unit. Smooth bilinear sample, 0..1, contrast stretched."""
    img = NZ[k % 4]
    x, y = np.asarray(u) * N, np.asarray(v) * N
    x, y = np.broadcast_arrays(x, y)
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - x0, y - y0
    a, b = img[y0 % N, x0 % N], img[y0 % N, (x0 + 1) % N]
    c, d = img[(y0 + 1) % N, x0 % N], img[(y0 + 1) % N, (x0 + 1) % N]
    r = (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy
    return np.clip((r - .5) * 1.5 + .5, 0, 1).astype(np.float32)


def ridge(u, v, k=0, p=3.0):
    return (1 - np.abs(nz(u, v, k) * 2 - 1)) ** p


def grid(w, h=None):
    h = h or w
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    return (x + .5) / w * 2 - 1, (y + .5) / h * 2 - 1


def blur(m, px):
    h, w = m.shape
    fy, fx = np.fft.fftfreq(h)[:, None], np.fft.rfftfreq(w)[None]
    return np.fft.irfft2(np.fft.rfft2(m) * np.exp(-2 * (np.pi * px) ** 2 * (fx * fx + fy * fy)), s=m.shape).astype(np.float32)


def save(folder, name, r, g, b, a=None, half=False):
    a = np.ones_like(r) if a is None else a
    # alpha never 0: the PNG importer repaints colour under fully transparent texels
    arr = np.stack([np.clip(r, 0, 1), np.clip(g, 0, 1), np.clip(b, 0, 1), np.clip(a, .03, 1)], -1)
    if half:
        h, w = arr.shape[:2]
        arr = arr.reshape(h // 2, 2, w // 2, 2, 4).mean((1, 3))
    os.makedirs(folder, exist_ok=True)
    Image.fromarray((arr * 255 + .5).astype(np.uint8), "RGBA").save(os.path.join(folder, name + ".png"))
    print("tex", name, arr.shape)


def stroke(X, Y, x0, y0, ang, L, W, bend=0., prof=None, ragged=.35, freq=2.2, seed=0.):
    """Tapered brush stroke. Returns (f, t, s): f 1 at the spine -> 0 at the ragged edge, t 0..1 along, s signed across."""
    c, sn = math.cos(ang), math.sin(ang)
    dx, dy = X - x0, Y - y0
    t = (dx * c + dy * sn) / L
    s = (-dx * sn + dy * c) - bend * L * t * t
    tc = np.clip(t, 0, 1)
    w = W * (prof(tc) if prof else (1 - tc) ** .8)
    side = np.where(s > 0, .23, .71)
    w = w * (1 + ragged * 2 * (nz(tc * freq * .5 + seed, side + seed * 1.7, 2) - .5))
    f = np.clip(1 - np.abs(s) / np.maximum(w, 1e-4), 0, 1) * (t > 0) * (t < 1)
    return f.astype(np.float32), tc, s / max(W, 1e-5)


def flame_cell(w, h, seed, lean=0., fat=.62, split=1.0, both=False):
    """One flame tongue. Tip at the top (v=0), root at the bottom. Ragged, split into fibres towards the tip."""
    x, y = grid(w, h)
    v = (y + 1) / 2                         # 0 tip .. 1 root
    e = 1 - v
    if both:
        wid = fat * np.clip(np.sin(np.pi * np.clip(v, 0, 1) ** .62), 0, 1) ** 1.25
    else:
        wid = fat * np.clip(v, 0, 1) ** .85 * smooth(1.0, .84, v)
    cx = lean * e * e + .16 * (nz(v * .55 + seed * .37, seed * .11) - .5) * e
    q = x - cx
    fib = nz(q * .95 + seed * .13 + (nz(v * .9, seed * .3, 1) - .5) * .34, v * .30 + seed * .29, 2)   # long fibres
    fine = nz(q * 1.6 + seed * .7, v * .42 + seed * .5, 3)
    f = 1 - np.abs(q) / np.maximum(wid, 1e-3)
    f = f + (fib - .56) * 2.3 * split * (.22 + 1.0 * e) + (fine - .5) * .45
    f *= smooth(0, .05, v)
    lim = smooth(.98, .86, np.abs(x)) * smooth(.0, .04, v) * smooth(1., .9, v)
    body = smooth(.06, .34, f) * lim
    heat = np.clip(.18 + .95 * smooth(.1, 1.25, f + .25 * v), 0, 1) * body
    heat *= .50 + .62 * smooth(.3, .75, fib)
    ero = np.clip(.30 * f + .45 * fib + .35 * v, 0, 1)
    return ero, heat, body, fib


def atlas(cells, cols):
    rows = [np.concatenate(cells[i:i + cols], 1) for i in range(0, len(cells), cols)]
    return np.concatenate(rows, 0)


def puff_cell(n, seed, veins=1.0, crisp=.05):
    """Cauliflower cloud from overlapping spheres. Creases between the lobes carry the heat (lava veins)."""
    rnd = random.Random(seed)
    x, y = grid(n)
    wx = x + .16 * (nz(x * .5 + seed * .31, y * .5, 0) - .5) + .07 * (nz(x * 1.3, y * 1.3 + seed * .17, 1) - .5)
    wy = y + .16 * (nz(x * .5, y * .5 + seed * .23, 1) - .5) + .07 * (nz(x * 1.3 + seed * .19, y * 1.3, 2) - .5)
    h1 = np.zeros_like(x); h2 = np.zeros_like(x); lx = np.zeros_like(x)
    balls = [(0, 0, .46)]
    for (k, rr, r0, r1) in ((9, .42, .25, .34), (20, .56, .13, .22), (34, .66, .06, .13)):
        for i in range(k):
            a = (i + rnd.random() * .9) / k * 6.2832
            d = rr * rnd.uniform(.55, 1.08)
            balls.append((d * math.cos(a), d * math.sin(a), rnd.uniform(r0, r1)))
    for (bx, by, br) in balls:
        dx, dy = wx - bx, wy - by
        q = np.clip(1 - (dx * dx + dy * dy) / (br * br), 0, 1)
        hh = np.sqrt(q) * br ** .75
        up = hh > h1
        h2 = np.where(up, h1, np.maximum(h2, hh))
        lx = np.where(up, (-dy * .85 - dx * .45) / br, lx)
        h1 = np.where(up, hh, h1)
    mask = smooth(.0, crisp * 4, h1)
    mask *= smooth(1., .86, np.sqrt(x * x + y * y))
    crease = np.exp(-(h1 - h2) / .035) * smooth(.12, .3, h1)
    vn = ridge(x * .75 + seed * .41, y * .75 + seed * .27, 3, 7.)
    pick = smooth(.42, .68, nz(x * .45 + seed * .5, y * .45, 0))
    rim = np.exp(-((h1 - .15) / .045) ** 2)
    heat = np.clip((crease * .75 + vn * .8) * pick * veins + rim * .30, 0, 1) * mask
    shade = np.clip(.5 + .42 * lx + .5 * (h1 - .35) + .35 * (nz(x * .9, y * .9 + seed, 2) - .5), 0, 1)
    ero = np.clip(.75 * h1 / .55 + .55 * (nz(x * .8 + seed * .2, y * .8, 1) - .45), 0, 1)
    return ero, heat, mask, shade


def voronoi(X, Y, pts):
    d1 = np.full_like(X, 9.); d2 = np.full_like(X, 9.); gx = np.zeros_like(X)
    for i, (px, py) in enumerate(pts):
        d = np.sqrt((X - px) ** 2 + (Y - py) ** 2)
        up = d < d1
        d2 = np.where(up, d1, np.minimum(d2, d))
        gx = np.where(up, (i * .6180339) % 1, gx)
        d1 = np.where(up, d, d1)
    return d1, d2, gx


def write_mesh(m, folder, name):
    os.makedirs(folder, exist_ok=True)
    old, gen_meshes.OUT = gen_meshes.OUT, folder
    m.write(name)
    gen_meshes.OUT = old
    print("mesh", name, len(m.v), "verts")


def strip(m, spine, side, width, u0, u1, v0=1., v1=0.):
    """Ribbon of quads along spine points; side(i) -> unit side vector, width(t) half width; v runs root(v0) -> tip(v1)."""
    ids = []
    k = len(spine) - 1
    for i, p in enumerate(spine):
        t = i / k
        s, w = side(i), width(t)
        a, b = spine[max(0, i - 1)], spine[min(k, i + 1)]
        tg = [b[j] - a[j] for j in range(3)]
        n = (tg[1] * s[2] - tg[2] * s[1], tg[2] * s[0] - tg[0] * s[2], tg[0] * s[1] - tg[1] * s[0])
        v = v0 + (v1 - v0) * t
        ids.append((m.vert(tuple(p[j] - s[j] * w for j in range(3)), (u0, v), n),
                    m.vert(tuple(p[j] + s[j] * w for j in range(3)), (u1, v), n)))
    for (a, b), (c, d) in zip(ids[:-1], ids[1:]):
        m.tri(a, b, d); m.tri(a, d, c)


def rock(folder, name, seed, flat=.8):
    """Angular boulder: sphere cut by random planes, faceted normals."""
    rnd = random.Random(seed)
    planes = []
    for _ in range(15):
        v = [rnd.gauss(0, 1) for _ in range(3)]
        l = math.sqrt(sum(c * c for c in v))
        planes.append(([c / l for c in v], rnd.uniform(26, 42)))
    m = Mesh()
    S, T = 18, 12
    def p(i, j):
        th, ph = j / T * math.pi, i / S * 2 * math.pi
        d = (math.sin(th) * math.cos(ph), math.sin(th) * math.sin(ph), math.cos(th))
        r = 50.
        for n, o in planes:
            q = sum(d[k] * n[k] for k in range(3))
            if q > .02:
                r = min(r, o / q)
        return (d[0] * r, d[1] * r, d[2] * r * flat)
    for j in range(T):
        for i in range(S):
            q = [p(i, j), p(i + 1, j), p(i + 1, j + 1), p(i, j + 1)]
            for tri in ((0, 1, 2), (0, 2, 3)):
                a, b, c = (q[k] for k in tri)
                u = [b[k] - a[k] for k in range(3)]; w = [c[k] - a[k] for k in range(3)]
                n = (u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0])
                if sum(k * k for k in n) < 1e-6:
                    continue
                cen = [a[k] + b[k] + c[k] for k in range(3)]
                if sum(n[k] * cen[k] for k in range(3)) < 0:
                    b, c, n = c, b, tuple(-k for k in n)
                ids = [m.vert(z, (.5 + (z[0] + z[2] * .6) / 130, .5 + (z[1] + z[2] * .4) / 130), n) for z in (a, b, c)]
                m.tri(*ids)
    write_mesh(m, folder, name)
