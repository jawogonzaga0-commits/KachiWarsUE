"""Painting helpers shared by the blizzard / lightning generators (system Python). All procedural, no external images."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
from gen_textures import periodic_fbm, sample_wrap, smooth, grid   # noqa (its main is guarded)


def save(out, name, r, g=None, b=None):
    """R = body (opacity + tint), G = hot highlights, B = erosion order (low goes first)."""
    g = np.zeros_like(r) if g is None else g
    b = np.ones_like(r) if b is None else b
    a = np.stack([np.clip(c, 0, 1) for c in (r, g, b)], -1)
    os.makedirs(out, exist_ok=True)
    Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(out, name + ".png"))


def blur(m, s):
    """Gaussian blur in float precision (frequency domain, wraps)."""
    if s <= 0:
        return m
    fy = np.fft.fftfreq(m.shape[0])[:, None]
    fx = np.fft.rfftfreq(m.shape[1])[None, :]
    k = np.exp(-2 * np.pi ** 2 * s * s * (fx * fx + fy * fy))
    return np.clip(np.fft.irfft2(np.fft.rfft2(m) * k, m.shape), 0, None).astype(np.float32)


def norm(m):
    return (m - m.min()) / (m.max() - m.min() + 1e-6)


def noise(n, seed, base=4, pers=0.55, shape=None):
    m = norm(periodic_fbm(n, seed=seed, base=base, persistence=pers))
    # equalise so thresholds are predictable
    o = np.argsort(np.argsort(m.ravel())).reshape(m.shape) / (m.size - 1.0)
    return (0.5 * m + 0.5 * o).astype(np.float32)


def warp(img, dx, dy, amt):
    n = img.shape[0]
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    return sample_wrap(img, x + (dx - .5) * amt, y + (dy - .5) * amt)


class Canvas:
    """Supersampled stroke canvas; coordinates are 0..1."""
    def __init__(self, w, h, ss=3):
        self.w, self.h, self.ss = w, h, ss
        self.im = Image.new("F", (w * ss, h * ss), 0.0)

    def stroke(self, pts, widths, val=1.0):
        """Tapered polyline (width in px of the final image), max-blended through overdraw order."""
        d = ImageDraw.Draw(self.im)
        s = self.ss
        P = [(p[0] * self.w * s, p[1] * self.h * s) for p in pts]
        for i in range(len(P) - 1):
            (x0, y0), (x1, y1) = P[i], P[i + 1]
            w0, w1 = widths[i] * s / 2, widths[i + 1] * s / 2
            L = max(np.hypot(x1 - x0, y1 - y0), 1e-3)
            nx, ny = -(y1 - y0) / L, (x1 - x0) / L
            d.polygon([(x0 + nx * w0, y0 + ny * w0), (x1 + nx * w1, y1 + ny * w1),
                       (x1 - nx * w1, y1 - ny * w1), (x0 - nx * w0, y0 - ny * w0)], fill=val)
            if w0 > 0.8:
                d.ellipse([x0 - w0, y0 - w0, x0 + w0, y0 + w0], fill=val)

    def poly(self, pts, val=1.0):
        s = self.ss
        ImageDraw.Draw(self.im).polygon([(p[0] * self.w * s, p[1] * self.h * s) for p in pts], fill=val)

    def arr(self):
        return np.asarray(self.im.resize((self.w, self.h), Image.BOX)).astype(np.float32)


def worley(n, pts_n, seed):
    """Tileable worley: returns F1, F2, id (distances in 0..1 uv units)."""
    r = np.random.default_rng(seed)
    p = r.random((pts_n, 2)).astype(np.float32)
    y, x = ((np.mgrid[0:n, 0:n] + .5) / n).astype(np.float32)
    f1 = np.full((n, n), 9., np.float32); f2 = f1.copy(); idx = np.zeros((n, n), int)
    for k, (px, py) in enumerate(p):
        dx = np.abs(x - px); dy = np.abs(y - py)
        d = np.hypot(np.minimum(dx, 1 - dx), np.minimum(dy, 1 - dy))
        c = d < f1
        f2 = np.where(c, f1, np.minimum(f2, d))
        idx[c] = k
        f1 = np.minimum(f1, d)
    return f1, f2, idx
