"""NS_VerdantArrowShot textures + meshes (system Python, numpy + Pillow). All procedural, nothing downloaded.

RGB masks read by M_VA_FX (fxmat.py): R glow, G dark body (alpha-blended contrast), B faint wash.
"""
from genlib import *


def save_rgb(name, r, g, b, edges=True):
    f = fit_edges if edges else (lambda c: c)
    arr = np.stack([f(np.clip(c, 0, 1)) for c in (r, g, b)], -1)
    Image.fromarray((arr * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(TEX, name + ".png"))


def glint(n=256, arms=((0, 1.0), (90, 0.62), (180, 1.0), (270, 0.62)), width=0.045, core=0.10, halo=0.28):
    """Four-point twinkle: long horizontal arms, shorter vertical ones, hot round core."""
    x, y, r, a = GT.grid(n)
    m = np.zeros_like(r)
    for deg, L in arms:
        an = math.radians(deg)
        t = (x * np.cos(an) + y * np.sin(an)) / L
        d = np.abs(-x * np.sin(an) + y * np.cos(an))
        ww = width * np.clip(1 - t, 0, 1) ** 1.2 + 1e-4
        m = np.maximum(m, np.exp(-(d / ww) ** 2) * (t > 0) * np.clip(1 - t, 0, 1) ** 0.7)
    m = np.maximum(m, np.exp(-(r / core) ** 2)) + halo * np.exp(-r * r * 14)
    return np.clip(m * smooth(1.0, 0.92, r), 0, 1)


def ring(seed=4):
    """Vertical energy ring: thin uneven bright rim, faint swirling inner strokes, dark filled disc in G."""
    x, y, r, a = GT.grid(1024)
    R0 = 0.80
    n_a = wrap(N1, (a / np.pi + 1) * 256 + seed * 31, r * 40) * 0.6 + wrap(N2, (a / np.pi + 1) * 512, r * 90 + seed) * 0.4
    rim_w = 0.010 + 0.016 * smooth(0.3, 0.8, n_a)
    rim = np.exp(-((r - R0 - (n_a - 0.5) * 0.02) / rim_w) ** 2) * (0.55 + 0.45 * smooth(0.25, 0.7, n_a))
    glow = np.exp(-((r - R0) / 0.07) ** 2) * 0.32
    # swirling strokes inside: spiral arcs (angle offset grows with radius)
    sw = wrap(N1, (a / np.pi + 1) * 128 + r * 260 + seed * 7, r * 30) 
    strokes = smooth(0.62, 0.8, sw) * smooth(0.25, 0.7, r) * smooth(R0 - 0.02, R0 - 0.15, r) * 0.45
    core = 0.18 * np.exp(-(r / 0.25) ** 2)
    R = rim + glow + strokes + core
    G = smooth(R0 + 0.01, R0 - 0.08, r) * (0.55 + 0.45 * wrap(N2, (x + 1) * 140, (y + 1) * 140)) * (0.5 + 0.5 * smooth(0.1, 0.7, r))
    B = np.exp(-((r - R0) / 0.16) ** 2) * smooth(0.95, 0.85, r)
    save_rgb("T_VA_Ring", R * smooth(1, 0.95, r), G, B, edges=False)


def burst(seed=9):
    """Impact star: a few long horizontal-biased rays plus many short needles, round hot core."""
    x, y, r, a = GT.grid(512)
    rr = np.random.default_rng(seed)
    m = np.zeros_like(r)
    for k in range(16):
        an = rr.uniform(0, 2 * np.pi)
        L = rr.uniform(0.3, 0.7) * (1.0 + 0.4 * abs(math.cos(an)))
        w = rr.uniform(0.02, 0.04)
        t = (x * np.cos(an) + y * np.sin(an)) / L
        d = np.abs(-x * np.sin(an) + y * np.cos(an))
        ww = w * np.clip(1 - t, 0, 1) ** 1.1 + 1e-4
        m = np.maximum(m, np.exp(-(d / ww) ** 2) * (t > 0) * np.clip(1 - t, 0, 1) ** 0.9)
    m = np.maximum(m, glint(512, width=0.03, core=0.13, halo=0.0))
    m = m + 0.3 * np.exp(-(r / 0.3) ** 2)
    save("T_VA_Burst", np.clip(m * smooth(1.0, 0.9, r), 0, 1))


def wisp(seed=12):
    """Thin crescent wisp along u: needle-sharp at both ends, a little thicker ahead of the middle, frayed."""
    x, y = uv(1024, 128)
    prof = np.sin(np.pi * np.clip(x, 0, 1) ** 0.75) ** 0.9
    y0 = 0.35
    w = 0.02 + 0.10 * prof
    st = strands(x, y, 1.0, 10, seed)
    line = np.exp(-((y - y0) / (0.012 + 0.03 * prof)) ** 2) * prof
    trail = np.where(y > y0, np.exp(-(np.clip(y - y0, 0, None) / (w * 2.4)) ** 1.5), 0) * (0.25 + 0.75 * st) * prof * 0.55
    R = line + trail
    G = np.where(y > y0, np.exp(-((y - y0 - 0.06) / (w * 2.2)) ** 2), 0) * prof * (0.4 + 0.6 * st) * 0.8
    save_rgb("T_VA_Wisp", R, G, 0 * R)


def puff(seed=5):
    x, y, r, a = GT.grid(256)
    n = wrap(N1, (x + 1) * 90 + seed * 17, (y + 1) * 90) * 0.6 + wrap(N2, (x + 1) * 160, (y + 1) * 160 + seed * 29) * 0.4
    m = smooth(0.95, 0.2, r + (n - 0.5) * 0.7) * smooth(0.25, 0.65, n)
    return np.clip(m * smooth(1.0, 0.85, r), 0, 1)


def soft():
    x, y, r, a = GT.grid(256)
    return np.clip(np.exp(-(r / 0.42) ** 2) * smooth(1.0, 0.8, r) + 0.6 * np.exp(-(r / 0.12) ** 2), 0, 1)


save("T_VA_Glint", glint())
save("T_VA_Comet", comet(128, 512, 0.25))
save("T_VA_Puff", puff())
save("T_VA_Soft", soft())
ring(); burst(); wisp()
arc("SM_VA_Arc", 230, 50, 42, seg=128, dish=4)
needle("SM_VA_Streak", 0.86, 0.5, 0.6, seg=12, rings=48, x0=0.0)
if len(sys.argv) > 1: preview(sys.argv[1])
