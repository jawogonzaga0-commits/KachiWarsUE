"""Texture / mesh helpers for the hero signature effects (system Python, numpy + Pillow). All procedural.
Copied per key folder so each key stays self-contained."""
import math, os, sys
import numpy as np
from PIL import Image, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
import gen_textures as GT
import gen_meshes as GM
smooth, fbm, wrap = GT.smooth, GT.periodic_fbm, GT.sample_wrap
TEX, MSH = os.path.join(HERE, "textures"), os.path.join(HERE, "meshes")
os.makedirs(TEX, exist_ok=True)
os.makedirs(MSH, exist_ok=True)
GM.OUT = MSH
N1, N2 = fbm(512, seed=71, base=8), fbm(512, seed=72, base=16, persistence=0.6)


def uv(w, h):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    return (x + 0.5) / w, (y + 0.5) / h


def grid(n):
    return GT.grid(n)


def noise(x, y, f=1.0, seed=0, mix=0.6):
    return wrap(N1, x * f * 64 + seed * 37, y * f * 64 + seed * 91) * mix + wrap(N2, x * f * 128 + seed * 13, y * f * 128 + 50) * (1 - mix)


def fit_edges(m, e=0.02):
    h, w = m.shape
    x, y = uv(w, h)
    return m * smooth(0, e, y) * smooth(1, 1 - e, y) * smooth(0, e, x) * smooth(1, 1 - e, x)


def save_rgb(name, r, g, b, edges=True):
    chans = [np.clip(c, 0, 1) for c in (r, g, b)]
    if edges:
        chans = [fit_edges(c) for c in chans]
    arr = np.stack(chans, -1)
    Image.fromarray((arr * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(TEX, name + ".png"))


def hex_sdf(x, y, r, flat=True):
    """Signed distance-ish to a regular hexagon of apothem r (negative inside)."""
    qx, qy = np.abs(x), np.abs(y)
    if flat:
        return np.maximum(qx * 0.8660254 + qy * 0.5, qy) - r
    return np.maximum(qy * 0.8660254 + qx * 0.5, qx) - r


def comet(w, h, head=0.28):
    """Tapered streak, v=0 (image top) is the leading tip."""
    x, y = uv(w, h)
    d = np.abs(x - 0.5) * 2
    p = np.where(y < head, smooth(0, 1, y / head) ** 0.9, np.clip((1 - y) / (1 - head), 0, 1) ** 1.3)
    body = np.exp(-(d / (0.34 * p + 1e-3)) ** 2) * (0.35 + 0.65 * p)
    core = np.exp(-(d / (0.11 * p + 1e-3)) ** 2) * p
    return np.clip(0.5 * body + 0.6 * core, 0, 1) * smooth(0, 0.02, y) * smooth(1, 0.95, y) * smooth(1, 0.8, d)


def blur(m, r):
    im = Image.fromarray((np.clip(m, 0, 1) * 255).astype(np.uint8), "L").filter(ImageFilter.GaussianBlur(r))
    return np.asarray(im).astype(np.float32) / 255.0


def preview(path):
    fs = sorted(f for f in os.listdir(TEX) if f.endswith(".png"))
    W = Image.new("RGB", (1500, 260 * ((len(fs) + 2) // 3)))
    for i, f in enumerate(fs):
        im = Image.open(os.path.join(TEX, f)); im.thumbnail((490, 250)); W.paste(im, (i % 3 * 500, i // 3 * 260))
    W.save(path); print(fs)
