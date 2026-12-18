"""Texture / mesh helpers shared by the signature effects (copy per key; system Python, numpy + Pillow). All procedural."""
import math, os, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(sys.modules["__main__"].__file__))
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
import gen_textures as GT
import gen_meshes as GM
smooth, fbm, wrap = GT.smooth, GT.periodic_fbm, GT.sample_wrap
TEX, MSH = os.path.join(HERE, "textures"), os.path.join(HERE, "meshes")
GM.OUT = MSH
N1, N2 = fbm(512, seed=81, base=8), fbm(512, seed=82, base=16, persistence=0.6)


def uv(w, h):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    return (x + 0.5) / w, (y + 0.5) / h


def border(m, bx=0.02, by=0.01):
    h, w = m.shape
    x, y = uv(w, h)
    if bx > 0:
        m = m * smooth(0, bx, x) * smooth(1, 1 - bx, x)
    if by > 0:
        m = m * smooth(0, by, y) * smooth(1, 1 - by, y)
    return np.nan_to_num(m)


def save_rgb(name, r, g, b, bx=0.02, by=0.01):
    arr = np.stack([border(np.clip(np.nan_to_num(c), 0, 1), bx, by) for c in (r, g, b)], -1)
    Image.fromarray((arr * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(TEX, name + ".png"))


def save_tile(name, m):
    """Tileable pattern: no border fade."""
    a = (np.clip(m, 0, 1) * 255 + 0.5).astype(np.uint8)
    Image.fromarray(np.stack([a, a, a], -1), "RGB").save(os.path.join(TEX, name + ".png"))


def star(n, arms, lens, widths, core=0.08, halo=0.25):
    x, y, r, a = GT.grid(n)
    m = np.zeros_like(r)
    for k in range(arms):
        an = k * 2 * math.pi / arms
        L, w0 = lens[k % len(lens)], widths[k % len(widths)]
        t = (x * np.cos(an) + y * np.sin(an)) / L
        dd = np.abs(-x * np.sin(an) + y * np.cos(an))
        w = w0 * np.clip(1 - t, 0, 1) ** 1.4 + 1e-4
        m = np.maximum(m, np.exp(-(dd / w) ** 2) * (t > 0) * (t < 1))
    m = np.maximum(m, np.exp(-(r / core) ** 2)) + halo * np.exp(-(r / 0.3) ** 2)
    return np.clip(m, 0, 1) * smooth(1, 0.9, r), r


def comet(w, h, head=0.1, core_w=0.12, body_w=0.45, tail_pow=1.5):
    """Streak, v=0 (image top) = leading tip."""
    x, y = uv(w, h)
    d = np.abs(x - 0.5) * 2
    p = np.where(y < head, smooth(0, 1, y / head), np.clip((1 - y) / (1 - head), 0, 1) ** tail_pow)
    core = np.exp(-(d / (core_w * p + 1e-3)) ** 2) * p
    body = np.exp(-(d / (body_w * p + 1e-3)) ** 2) * p
    return core, body


def puff(n=256, seed=0):
    x, y, r, a = GT.grid(n)
    n1 = wrap(N1, (x + 1) * 90 + seed * 17, (y + 1) * 90) * 0.6 + wrap(N2, (x + 1) * 160, (y + 1) * 160 + seed * 29) * 0.4
    m = smooth(0.95, 0.2, r + (n1 - 0.5) * 0.7) * smooth(0.25, 0.65, n1)
    return np.clip(m * smooth(1.0, 0.85, r), 0, 1), x, y, r


def dot(n=128):
    x, y, r, a = GT.grid(n)
    return np.clip(np.exp(-(r / 0.18) ** 2) + 0.4 * np.exp(-(r / 0.5) ** 2), 0, 1) * smooth(1, 0.9, r)


def strip(name="SM_Strip"):
    """Flat quad in XY, 100 x 100, u along X, v along Y."""
    m = GM.Mesh()
    vs = [m.vert((x, y, 0), ((x + 50) / 100, (y + 50) / 100), (0, 0, 1)) for (x, y) in [(-50, -50), (50, -50), (50, 50), (-50, 50)]]
    m.tri(vs[0], vs[1], vs[2]); m.tri(vs[0], vs[2], vs[3])
    m.write(name)


def preview(path):
    fs = sorted(f for f in os.listdir(TEX) if f.endswith(".png"))
    W = Image.new("RGB", (1500, 260 * ((len(fs) + 2) // 3)))
    for i, f in enumerate(fs):
        im = Image.open(os.path.join(TEX, f)); im.thumbnail((490, 250)); W.paste(im, (i % 3 * 500, i // 3 * 260))
    W.save(path); print(fs)
