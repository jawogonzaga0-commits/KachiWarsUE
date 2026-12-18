"""Texture / mesh helpers for swordcombo (copied from slashes/genlib.py) (system Python, numpy + Pillow). All procedural."""
import math, os, sys
import numpy as np
from PIL import Image, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(os.path.dirname(HERE)))
import gen_textures as GT
import gen_meshes as GM
smooth, fbm, wrap = GT.smooth, GT.periodic_fbm, GT.sample_wrap
TEX, MSH = os.path.join(HERE, "textures"), os.path.join(HERE, "meshes")
GM.OUT = MSH
N1, N2 = fbm(512, seed=41, base=8), fbm(512, seed=42, base=16, persistence=0.6)


def save(name, m):
    a = (np.clip(m, 0, 1) * 255 + 0.5).astype(np.uint8)
    Image.fromarray(a, "L").convert("RGB").save(os.path.join(TEX, name + ".png"))


def uv(w, h):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    return (x + 0.5) / w, (y + 0.5) / h


def strands(x, y, fx, fy, seed=0):
    """Noise stretched along x, 0..1 with good contrast."""
    n = wrap(N1, x * fx * 64 + seed * 37, y * fy * 64 + seed * 91) * 0.6 + wrap(N2, x * fx * 64 + 50, y * fy * 110 + seed * 13) * 0.4
    return smooth(0.3, 0.72, n)


def fit_edges(m):
    """Force the border to black so no sprite / strip edge can show."""
    h, w = m.shape
    x, y = uv(w, h)
    return m * smooth(0, 0.03, y) * smooth(1, 0.97, y) * smooth(0, 0.015, x) * smooth(1, 0.985, x)


def star(n, count, seed, lmin=0.35, width=0.03, core=0.10, halo=0.25):
    """Star-burst of tapered needle spikes with uneven angles and lengths."""
    r_ = np.random.default_rng(seed)
    x, y, r, a = GT.grid(n)
    m = np.zeros_like(r)
    for k in range(count):
        an = (k + r_.uniform(-0.45, 0.45)) / count * 2 * np.pi
        L = lmin + (0.97 - lmin) * r_.random() ** 1.8
        w = width * r_.uniform(0.45, 1.2) * (0.6 + 0.6 * L)
        t = (x * np.cos(an) + y * np.sin(an)) / L
        d = np.abs(-x * np.sin(an) + y * np.cos(an))
        ww = w * np.clip(1 - t, 0, 1) ** 0.8 * smooth(-0.02, 0.22, t) + 1e-4
        spike = np.exp(-(d / ww) ** 2 * 1.6) * (t > 0) * (t < 1) * (1 - 0.55 * np.clip(t, 0, 1))
        m = np.maximum(m, spike)
    m = np.maximum(m, np.exp(-(r / core) ** 2)) + halo * np.exp(-r * r * 9)
    return np.clip(m * smooth(1.0, 0.9, r), 0, 1)


def comet(w, h, head=0.28):
    """Tapered streak, v=0 (image top) is the leading tip. Spindle body, bright thin core, soft fringe."""
    x, y = uv(w, h)
    d = np.abs(x - 0.5) * 2
    p = np.where(y < head, smooth(0, 1, y / head) ** 0.9, np.clip((1 - y) / (1 - head), 0, 1) ** 1.3)
    body = np.exp(-(d / (0.34 * p + 1e-3)) ** 2) * (0.35 + 0.65 * p)
    core = np.exp(-(d / (0.11 * p + 1e-3)) ** 2) * p
    return np.clip(0.5 * body + 0.6 * core, 0, 1) * smooth(0, 0.02, y) * smooth(1, 0.95, y) * smooth(1, 0.8, d)


def arc(name, span_deg, r_out, r_in, seg=96, dish=0.0):
    """Flat strip in XY: u along the angle (0..1), v 0 = outer edge, 1 = inner edge. dish lifts the inner edge."""
    m = GM.Mesh()
    sp = math.radians(span_deg)
    rows = []
    for i in range(seg + 1):
        t = i / seg
        a = t * sp
        row = []
        for j in range(5):
            v = j / 4
            r = r_out + (r_in - r_out) * v
            row.append(m.vert((r * math.cos(a), r * math.sin(a), dish * v), (t, v), (0, 0, 1)))
        rows.append(row)
    for i in range(seg):
        for j in range(4):
            a, b, c, d = rows[i][j], rows[i][j + 1], rows[i + 1][j + 1], rows[i + 1][j]
            m.tri(a, b, c); m.tri(a, c, d)
    m.write(name)


def band_x(name, span_deg, r, width, slant=0.0, seg=96):
    """Strip wrapped round the X axis (wind ring). u along the angle, v across the width (along X)."""
    m = GM.Mesh()
    sp = math.radians(span_deg)
    rows = []
    for i in range(seg + 1):
        t = i / seg
        a = t * sp
        row = []
        for j in range(5):
            v = j / 4
            rr = r * (1 - 0.35 * v)
            row.append(m.vert((width * (v - 0.5) + slant * (t - 0.5), rr * math.cos(a), rr * math.sin(a)), (t, v), (0, math.cos(a), math.sin(a))))
        rows.append(row)
    for i in range(seg):
        for j in range(4):
            a, b, c, d = rows[i][j], rows[i][j + 1], rows[i + 1][j + 1], rows[i + 1][j]
            m.tri(a, b, c); m.tri(a, c, d)
    m.write(name)


def coil(name, turns, r0, r1, pitch, thick, seg=110, sides=8, squash=1.0):
    """Tube following a helix round X. u around the tube, v along (0..1), thickness tapers to both ends."""
    m = GM.Mesh()
    P = []
    for i in range(seg + 1):
        t = i / seg
        a = t * turns * 2 * math.pi
        r = r0 + (r1 - r0) * t
        P.append(np.array([pitch * (t - 0.5), r * math.cos(a), r * math.sin(a) * squash]))
    rows = []
    for i in range(seg + 1):
        t = i / seg
        T = P[min(i + 1, seg)] - P[max(i - 1, 0)]
        T = T / np.linalg.norm(T)
        rad = np.array([0, P[i][1], P[i][2]])
        A = rad - T * np.dot(rad, T)
        A /= np.linalg.norm(A)
        B = np.cross(T, A)
        th = thick * math.sin(math.pi * min(max(t, 0.0), 1.0)) ** 0.6 + 0.02
        rows.append([m.vert(tuple(P[i] + th * (A * math.cos(k / sides * 2 * math.pi) + B * math.sin(k / sides * 2 * math.pi))),
                            (k / sides, t), tuple(A * math.cos(k / sides * 2 * math.pi) + B * math.sin(k / sides * 2 * math.pi)))
                     for k in range(sides + 1)])
    for i in range(seg):
        for k in range(sides):
            a, b, c, d = rows[i][k], rows[i][k + 1], rows[i + 1][k + 1], rows[i + 1][k]
            m.tri(a, b, c); m.tri(a, c, d)
    m.write(name)


def needle(name, peak=0.55, p0=0.9, p1=0.75, seg=24, rings=48, x0=0.0, soft=True):
    """Pointed lance body along +X, length 100, max radius 50; v 0 = back, 1 = tip."""
    pr = []
    for i in range(rings + 1):
        t = i / rings
        r = (t / peak) ** p0 if t < peak else ((1 - t) / (1 - peak)) ** p1
        r = math.sin(min(r, 1) * math.pi / 2) if soft else min(r, 1) * (1 - 0.18 * min(r, 1) ** 6)
        pr.append((50 * r + 0.02, 100 * t + x0, t))
    GM.surface_of_revolution(name, pr, seg=seg, axis="x")


def preview(path):
    fs = sorted(f for f in os.listdir(TEX) if f.endswith(".png"))
    W = Image.new("RGB", (1500, 260 * ((len(fs) + 2) // 3)))
    for i, f in enumerate(fs):
        im = Image.open(os.path.join(TEX, f)); im.thumbnail((490, 250)); W.paste(im, (i % 3 * 500, i // 3 * 260))
    W.save(path); print(fs)
