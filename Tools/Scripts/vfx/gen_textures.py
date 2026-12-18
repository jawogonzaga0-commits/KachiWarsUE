"""Generate ORIGINAL procedural VFX textures for Kachi Wars (run with system Python: numpy + Pillow).

    python gen_textures.py            -> writes PNGs into ./textures/

All textures are synthesized from math (gaussians, polar shapes, periodic fBm noise, random walks);
no external images are used. Grayscale masks are stored in R (and duplicated to G/B) unless noted.
"""
import os
import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "textures")
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(20261205)


def grid(n):
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    x = (x + 0.5) / n * 2 - 1
    y = (y + 0.5) / n * 2 - 1
    r = np.sqrt(x * x + y * y)
    a = np.arctan2(y, x)
    return x, y, r, a


def save_gray(name, m):
    m = np.clip(m, 0, 1)
    img = (m * 255 + 0.5).astype(np.uint8)
    Image.fromarray(img, "L").convert("RGB").save(os.path.join(OUT, name + ".png"))


def save_rgba(name, r, g, b, a):
    arr = np.stack([np.clip(c, 0, 1) for c in (r, g, b, a)], -1)
    Image.fromarray((arr * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUT, name + ".png"))


def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def periodic_fbm(n, octaves=6, persistence=0.55, seed=0, base=4):
    """Tileable fBm via spectral synthesis (sum of periodic band-limited noise)."""
    r = np.random.default_rng(seed)
    out = np.zeros((n, n), np.float32)
    amp = 1.0
    tot = 0.0
    freq = base
    for _ in range(octaves):
        g = r.standard_normal((freq, freq)).astype(np.float32)
        # bicubic-ish periodic upsample via FFT zero-padding
        G = np.fft.fft2(g)
        P = np.zeros((n, n), np.complex64)
        h = freq // 2
        P[:h, :h] = G[:h, :h]
        P[:h, -h:] = G[:h, -h:]
        P[-h:, :h] = G[-h:, :h]
        P[-h:, -h:] = G[-h:, -h:]
        layer = np.real(np.fft.ifft2(P)).astype(np.float32)
        layer /= (np.abs(layer).max() + 1e-6)
        out += amp * layer
        tot += amp
        amp *= persistence
        freq *= 2
        if freq > n:
            break
    out /= tot
    out = (out - out.min()) / (out.max() - out.min() + 1e-6)
    return out


def sample_wrap(img, x, y):
    """Bilinear sample a tileable image at float pixel coords (wrapping)."""
    n = img.shape[0]
    x0 = np.floor(x).astype(int)
    y0 = np.floor(y).astype(int)
    fx = x - x0
    fy = y - y0
    x0 %= n
    y0 %= n
    x1 = (x0 + 1) % n
    y1 = (y0 + 1) % n
    return (img[y0, x0] * (1 - fx) * (1 - fy) + img[y0, x1] * fx * (1 - fy) +
            img[y1, x0] * (1 - fx) * fy + img[y1, x1] * fx * fy)


# ------------------------------------------------------------------ basic shapes
def glow():
    x, y, r, a = grid(256)
    m = np.exp(-r * r * 5.0) * 0.75 + np.exp(-r * r * 40.0) * 0.6
    m *= smooth(1.0, 0.85, r)
    save_gray("T_KW_Glow", m / m.max())


def spark():
    n = 128
    x, y, r, a = grid(n)
    m = np.exp(-(x * x) / 0.006) * np.exp(-(y * y) / 0.35)
    m += 0.6 * np.exp(-(x * x) / 0.0015) * np.exp(-(y * y) / 0.12)
    m *= smooth(1.0, 0.8, np.abs(y))
    save_gray("T_KW_Spark", m / m.max())


def ring():
    x, y, r, a = grid(512)
    m = np.exp(-((r - 0.86) ** 2) / 0.0009) + 0.12 * smooth(0.86, 0.3, r) * (r < 0.86)
    m *= smooth(1.0, 0.95, r)
    save_gray("T_KW_Ring", m / m.max())


def shock():
    n = 512
    x, y, r, a = grid(n)
    nz = periodic_fbm(n, seed=3, base=8)
    # polar noise breakup
    u = (a / (2 * np.pi) + 0.5) * n
    v = r * n * 0.5
    nzp = sample_wrap(nz, u * 1.0, v)
    edge = 0.88
    front = np.exp(-((r - edge) ** 2) / 0.0006)
    wake = np.where(r < edge, np.exp(-(edge - r) * 9.0), 0.0) * 0.65
    m = (front + wake) * (0.55 + 0.6 * nzp)
    m *= smooth(1.0, 0.94, r)
    save_gray("T_KW_Shock", m / m.max())


def noise():
    n = 256
    r_ = periodic_fbm(n, seed=11, base=4)
    g_ = periodic_fbm(n, seed=12, base=8, persistence=0.6)
    b_ = periodic_fbm(n, seed=13, base=16, persistence=0.5)
    save_rgba("T_KW_Noise", r_, g_, b_, np.ones_like(r_))


def slash():
    n = 256
    x, y, r, a = grid(n)
    # crescent: ring segment, thick in middle, thin at tips, bright outer edge
    ang = np.degrees(a)  # -180..180, 0 = +x
    span = 150.0
    t = np.clip(1 - np.abs(ang - 0) / (span / 2), 0, 1)  # 1 at centre of arc
    thick = 0.05 + 0.22 * t ** 0.7
    rad = 0.78
    d = rad - r  # inside distance from outer edge
    body = np.where((d > 0) & (d < thick), 1.0, 0.0) * np.clip(1 - d / np.maximum(thick, 1e-3), 0, 1) ** 1.6
    edge = np.exp(-(d ** 2) / 0.0004) * (t > 0)
    m = (body * 0.8 + edge) * t ** 0.5
    m *= smooth(1.0, 0.9, r)
    save_gray("T_KW_Slash", np.clip(m, 0, 1))


def flare():
    n = 256
    x, y, r, a = grid(n)
    rays = np.exp(-np.abs(x) / 0.012) * np.exp(-np.abs(y) / 0.55) + np.exp(-np.abs(y) / 0.012) * np.exp(-np.abs(x) / 0.55)
    xr = (x + y) / np.sqrt(2)
    yr = (x - y) / np.sqrt(2)
    rays2 = (np.exp(-np.abs(xr) / 0.01) * np.exp(-np.abs(yr) / 0.25) + np.exp(-np.abs(yr) / 0.01) * np.exp(-np.abs(xr) / 0.25)) * 0.5
    core = np.exp(-r * r * 30) + 0.35 * np.exp(-r * r * 6)
    m = rays + rays2 + core
    m *= smooth(1.0, 0.8, r)
    save_gray("T_KW_Flare", m / m.max())


def hexgrid():
    """Tileable hexagon line grid (4 hexes across, 2 sqrt3-rows down; slight 15% stretch keeps it tileable)."""
    n = 256
    y, x = np.mgrid[0:n, 0:n].astype(np.float32) / n
    px, py = x * 4.0, y * 2.0 * np.sqrt(3)
    sx, sy = 1.0, np.sqrt(3)
    ax = np.mod(px, sx) - sx / 2
    ay = np.mod(py, sy) - sy / 2
    bx = np.mod(px - sx / 2, sx) - sx / 2
    by = np.mod(py - sy / 2, sy) - sy / 2
    use_a = (ax * ax + ay * ay) < (bx * bx + by * by)
    gx = np.where(use_a, ax, bx)
    gy = np.where(use_a, ay, by)
    cx = np.where(use_a, px - ax, px - bx)
    cy = np.where(use_a, py - ay, py - by)
    # hex distance (flat edges left/right): 0 centre .. 0.5 edge
    d = np.maximum(np.abs(gx), np.abs(gx) * 0.5 + np.abs(gy) * np.sqrt(3) / 2)
    line = smooth(0.43, 0.495, d)
    cellrand = np.abs(np.sin(np.round(cx * 2) * 12.9898 + np.round(cy * 2) * 78.233) * 43758.5453) % 1.0
    fill = 0.08 + 0.14 * cellrand
    m = np.maximum(line, fill)
    save_gray("T_KW_Hex", m)


def swirl():
    n = 512
    x, y, r, a = grid(n)
    arms = 3
    s = np.sin(arms * a + 7.0 * np.log(r + 0.03))
    m = smooth(0.1, 1.0, s) * smooth(1.0, 0.55, r) * smooth(0.0, 0.25, r)
    nz = periodic_fbm(n, seed=5, base=8)
    m *= 0.6 + 0.6 * nz
    save_gray("T_KW_Swirl", np.clip(m / m.max(), 0, 1))


def rune_circle():
    """Magic circle drawn only in thin lines (no filled blocks, no centre blob): double rim with fine ticks,
    a glyph band of outlined runes, a thin hexagram and small inner rings."""
    n = 1024
    x, y, r, a = grid(n)
    m = np.zeros_like(r)
    _ = rng.random(48)                       # keep the shared rng sequence of the later textures unchanged
    R = np.random.default_rng(31)
    TAU = 2 * np.pi
    W = 0.0026                               # line half-width (~1.3 px at 1024)

    def line(d, w=W):
        return np.exp(-(d / w) ** 2)

    def ring(rad, w=W, k=1.0):
        return k * line(r - rad, w)

    def ang_d(cells, off=0.0):
        """arc-length distance to the nearest of `cells` evenly spaced radial lines"""
        ph = (a / TAU * cells + off) % 1.0
        return np.minimum(ph, 1.0 - ph) / cells * TAU * r

    # rims
    m += ring(0.955, 0.0032) + ring(0.93, 0.0022, 0.8) + ring(0.86, 0.0026) + ring(0.70, 0.0026) + ring(0.62, 0.0026)
    m += ring(0.595, 0.0018, 0.7) + ring(0.30, 0.0024, 0.9) + ring(0.27, 0.0016, 0.6) + ring(0.11, 0.0018, 0.7)
    # fine ticks between the outer rims, longer every 6th
    t72 = line(ang_d(72), 0.0016) * (r > 0.932) * (r < 0.953)
    t12 = line(ang_d(12), 0.0018) * (r > 0.862) * (r < 0.953)
    m += t72 * 0.8 + t12 * 0.7
    # glyph band: 48 cells, each an outlined rune (rectangle outline, plus a cross-stroke or an inner arc)
    cells = 48
    u = (a / TAU + 0.5) * cells
    seg = np.floor(u).astype(int) % cells
    loc = u % 1.0
    kind = R.integers(0, 4, cells)[seg]
    r0, r1 = 0.725, 0.835
    inb = (r > r0 - 0.004) & (r < r1 + 0.004) & (loc > 0.16) & (loc < 0.84)
    arc = lambda q: np.abs(loc - q) / cells * TAU * r          # arc distance to a radial edge inside the cell
    box = np.minimum.reduce([np.abs(r - r0), np.abs(r - r1), arc(0.2), arc(0.8)])
    m += line(box, 0.0022) * inb * (kind != 3) * 0.85
    m += line(np.abs(r - 0.78), 0.0018) * inb * (kind == 1) * 0.8                                   # bar
    m += line(arc(0.5), 0.0018) * inb * ((kind == 2) | (kind == 3)) * 0.8                            # stem
    m += line(np.abs(r - (0.745 + 0.07 * np.abs(loc - 0.5) * 2)), 0.0018) * inb * (kind == 3) * 0.8   # chevron
    # 12 thin spokes linking the inner rims
    m += line(ang_d(12, 0.5), 0.0018) * (r > 0.62) * (r < 0.70) * 0.7
    # hexagram of thin lines inside the 0.595 rim
    def tri(rot):
        ang = a + rot
        k = np.cos(np.pi / 3) / np.cos(((ang % (TAU / 3)) - np.pi / 3))
        return line(r - 0.585 * k, 0.0022)
    m += (tri(0) + tri(np.pi / 3)) * (r < 0.597) * 0.85
    m *= smooth(1.0, 0.975, r)
    save_gray("T_KW_RuneCircle", np.clip(m, 0, 1))


def chevrons():
    n = 256
    x, y, r, a = grid(n)
    m = np.zeros_like(r)
    for k in range(4):
        th = k * np.pi / 2
        # rotate into local frame where chevron points toward centre along -x
        lx = x * np.cos(th) + y * np.sin(th)
        ly = -x * np.sin(th) + y * np.cos(th)
        d = np.abs(lx - 0.62 - np.abs(ly) * 0.9)
        m += np.exp(-(d ** 2) / 0.0012) * (np.abs(ly) < 0.22) * (lx > 0.45)
    m += np.exp(-((r - 0.9) ** 2) / 0.0007) * 0.7
    m *= smooth(1.0, 0.95, r)
    save_gray("T_KW_Chevrons", np.clip(m, 0, 1))


def plus():
    n = 128
    x, y, r, a = grid(n)
    d = np.minimum(np.maximum(np.abs(x) - 0.55, np.abs(y) - 0.17), np.maximum(np.abs(y) - 0.55, np.abs(x) - 0.17))
    m = smooth(0.05, -0.02, d) + 0.5 * np.exp(-np.maximum(d, 0) / 0.12) * (d > 0)
    save_gray("T_KW_Plus", np.clip(m * smooth(1, 0.85, r), 0, 1))


def crack_decal():
    """RGBA: R = crack glow mask (lava), A = scorch darkness."""
    n = 512
    x, y, r, a = grid(n)
    nz = periodic_fbm(n, seed=21, base=4)
    scorch = smooth(0.95, 0.25, r * (0.85 + 0.35 * nz))
    glow = np.zeros_like(r)
    img = np.zeros((n, n), np.float32)
    # random-walk cracks from centre
    rr = np.random.default_rng(7)
    for k in range(11):
        ang = k / 11 * 2 * np.pi + rr.normal(0, 0.2)
        base = ang
        px, py = n / 2, n / 2
        steps = int(rr.uniform(60, 105))
        width = 2.6
        for s in range(steps):
            ang += rr.normal(0, 0.22)
            ang = ang * 0.9 + base * 0.1
            px += np.cos(ang) * 2.0
            py += np.sin(ang) * 2.0
            if s % 25 == 24 and rr.random() < 0.6:
                # branch
                bx, by, ba = px, py, ang + rr.choice([-0.8, 0.8])
                for t in range(int(rr.uniform(15, 35))):
                    ba += rr.normal(0, 0.3)
                    bx += np.cos(ba) * 2.0
                    by += np.sin(ba) * 2.0
                    ix, iy = int(bx), int(by)
                    if 2 < ix < n - 3 and 2 < iy < n - 3:
                        img[iy - 1:iy + 2, ix - 1:ix + 2] = np.maximum(img[iy - 1:iy + 2, ix - 1:ix + 2], 0.7)
            ix, iy = int(px), int(py)
            w = max(1, int(width * (1 - s / steps) + 1))
            if w < ix < n - w - 1 and w < iy < n - w - 1:
                img[iy - w:iy + w + 1, ix - w:ix + w + 1] = 1.0
    # blur cracks a bit for glow
    from PIL import ImageFilter
    cr = Image.fromarray((img * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2))
    crk = np.asarray(cr).astype(np.float32) / 255
    cg = Image.fromarray((img * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(5))
    halo = np.asarray(cg).astype(np.float32) / 255
    glow = np.clip(crk + halo * 0.8, 0, 1) * smooth(1.0, 0.2, r)
    alpha = np.clip(scorch * 0.9 + crk * 0.6, 0, 1) * smooth(1.0, 0.85, r)
    save_rgba("T_KW_Scorch", glow, nz, scorch, alpha)


# ------------------------------------------------------------------ flipbooks (4x4, 16 frames)
def flipbook(name, frame_fn, fs=128, grid_n=4):
    frames = grid_n * grid_n
    rgba = np.zeros((fs * grid_n, fs * grid_n, 4), np.float32)
    for i in range(frames):
        t = i / (frames - 1)
        fr = frame_fn(t, fs)
        gx, gy = i % grid_n, i // grid_n
        rgba[gy * fs:(gy + 1) * fs, gx * fs:(gx + 1) * fs, :] = fr
    Image.fromarray((np.clip(rgba, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUT, name + ".png"))


_NZ_A = periodic_fbm(256, seed=31, base=4, persistence=0.6)
_NZ_B = periodic_fbm(256, seed=32, base=8, persistence=0.55)


def smoke_frame(t, fs):
    x, y, r, a = grid(fs)
    n = 256
    # warped noise scrolling outward
    u = (x * 0.5 + 0.5) * n * 0.9 + t * 40
    v = (y * 0.5 + 0.5) * n * 0.9 - t * 25
    w = sample_wrap(_NZ_B, u * 1.3, v * 1.3) - 0.5
    d = sample_wrap(_NZ_A, u + w * 60, v + w * 60)
    radius = 0.85 + 0.25 * t
    shape = smooth(radius, radius * 0.15, r * (0.75 + 0.55 * d))
    dens = np.clip(shape * (0.25 + 1.0 * d) - t * 0.3, 0, 1)
    dens = np.clip(dens * 1.1, 0, 1) ** 1.2
    light = np.clip(0.55 - y * 0.35 + (d - 0.5) * 0.8, 0, 1)  # fake top-lighting
    return np.stack([dens, light, d, dens], -1)


def fire_frame(t, fs):
    x, y, r, a = grid(fs)
    n = 256
    u = (x * 0.5 + 0.5) * n + t * 30
    v = (y * 0.5 + 0.5) * n + t * 60
    w = sample_wrap(_NZ_B, u * 1.5, v * 1.5) - 0.5
    d = sample_wrap(_NZ_A, u + w * 80, v + w * 80)
    radius = 0.6 + 0.4 * t ** 0.6
    shape = smooth(radius, radius * 0.1, r * (0.7 + 0.6 * d))
    heat = np.clip(shape * (0.6 + 0.8 * d) * (1.25 - t * 1.05), 0, 1)  # cools over time
    dens = np.clip(shape * (0.6 + 0.7 * d) * (1.0 - t * 0.55), 0, 1)
    return np.stack([heat, d, shape, dens], -1)


if __name__ == "__main__":
    import sys
    if "rune" in sys.argv[1:]:
        rune_circle(); raise SystemExit(0)
    glow(); spark(); ring(); shock(); noise(); slash(); flare(); hexgrid(); swirl()
    rune_circle(); chevrons(); plus(); crack_decal()
    flipbook("T_KW_Smoke_4x4", smoke_frame)
    flipbook("T_KW_Fire_4x4", fire_frame)
    print("wrote", sorted(os.listdir(OUT)))
