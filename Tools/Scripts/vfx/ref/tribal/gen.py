"""NS_TribalArrowRain textures + meshes (system Python, numpy + Pillow). All procedural, nothing downloaded.

RGB masks read by M_TR_FX (fxmat.py): R glow, G dark body (alpha-blended contrast), B faint wash.
"""
from genlib import *


def save_rgb(name, r, g, b, edges=True):
    f = fit_edges if edges else (lambda c: c)
    arr = np.stack([f(np.clip(c, 0, 1)) for c in (r, g, b)], -1)
    Image.fromarray((arr * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(TEX, name + ".png"))


def glint(n=256, arms=((0, 1.0), (90, 0.62), (180, 1.0), (270, 0.62)), width=0.045, core=0.10, halo=0.28):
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


def flare():
    """Aiming flare: long thin horizontal anamorphic streak, short vertical, round core, faint ring."""
    x, y, r, a = GT.grid(512)
    h = np.exp(-(y / (0.012 + 0.02 * np.clip(1 - np.abs(x), 0, 1))) ** 2) * np.clip(1 - np.abs(x), 0, 1) ** 1.5
    v = np.exp(-(x / 0.02) ** 2) * np.clip(1 - np.abs(y) / 0.45, 0, 1) ** 2
    core = np.exp(-(r / 0.07) ** 2) + 0.35 * np.exp(-(r / 0.22) ** 2)
    ring = 0.18 * np.exp(-((r - 0.36) / 0.012) ** 2)
    return np.clip(h + 0.7 * v + core + ring, 0, 1) * smooth(1.0, 0.95, r)


def glyph(seed=21):
    """Ground ring of marks: double circle, dashed outer band, rune ticks between, faint inner circle."""
    x, y, r, a = GT.grid(1024)
    rr = np.random.default_rng(seed)
    t = (a / (2 * np.pi)) % 1.0
    m = 0.9 * np.exp(-((r - 0.88) / 0.006) ** 2) + 0.7 * np.exp(-((r - 0.80) / 0.005) ** 2)
    dash = smooth(0.25, 0.4, np.abs(((t * 72) % 1.0) - 0.5) * 2)
    m += 0.6 * np.exp(-((r - 0.84) / 0.008) ** 2) * dash
    for k in range(36):                                   # rune ticks in the band
        c = (k + rr.uniform(-0.2, 0.2)) / 36
        dt = np.angle(np.exp(1j * 2 * np.pi * (t - c))) / (2 * np.pi)
        kind = rr.integers(0, 3)
        if kind == 0:
            m += 0.8 * np.exp(-(dt * 2 * np.pi * r / 0.005) ** 2) * smooth(0.805, 0.815, r) * smooth(0.875, 0.865, r)
        elif kind == 1:
            m += 0.8 * np.exp(-(((dt * 2 * np.pi * r) - (r - 0.84) * 0.8) / 0.005) ** 2) * smooth(0.805, 0.815, r) * smooth(0.875, 0.865, r)
        else:
            m += 0.9 * np.exp(-((dt * 2 * np.pi * r) ** 2 + (r - 0.84) ** 2) / 0.006 ** 2)
    m += 0.35 * np.exp(-((r - 0.52) / 0.004) ** 2) * smooth(0.3, 0.5, np.abs(((t * 24) % 1.0) - 0.5) * 2)
    m += 0.08 * np.exp(-((r - 0.95) / 0.02) ** 2)
    n = wrap(N1, (x + 1) * 200, (y + 1) * 200)
    m *= 0.65 + 0.6 * n
    B = 0.35 * np.exp(-((r - 0.84) / 0.06) ** 2)
    save_rgb("T_TR_Glyph", m * smooth(1, 0.97, r), 0 * m, B * smooth(1, 0.97, r), edges=False)


def beam():
    """Vertical light beam (u across, v along): thin core, soft fringe, streaks along, soft ends."""
    x, y = uv(128, 512)
    d = np.abs(x - 0.5) * 2
    st = strands(y, x, 0.5, 6, 3)                       # streaks run along v
    ends = smooth(0.0, 0.25, y) * smooth(1.0, 0.6, y)
    core = np.exp(-(d / 0.07) ** 2)
    fringe = np.exp(-(d / 0.4) ** 2) * (0.35 + 0.65 * st) * 0.5
    save("T_TR_Beam", np.clip((core + fringe) * ends, 0, 1) * smooth(1, 0.9, d))


def cracks(seed=31):
    """Ground crack web: thin bright crack lines (R) inside a dark scorched patch (G), radial bias."""
    n = 1024
    x, y, r, a = GT.grid(n)
    rr = np.random.default_rng(seed)
    wx = x + 0.16 * (wrap(N1, (x + 1) * 200, (y + 1) * 200) - 0.5)
    wy = y + 0.16 * (wrap(N2, (x + 1) * 200 + 77, (y + 1) * 200) - 0.5)
    pts = []
    while len(pts) < 56:                                  # sparse: large cells, wandering cracks (not a dense web)
        rad = 0.95 * rr.random() ** 0.65
        an = rr.uniform(0, 2 * math.pi)
        q = (rad * math.cos(an), rad * math.sin(an))
        if all((q[0] - u) ** 2 + (q[1] - v) ** 2 > 0.13 ** 2 for u, v in pts):     # no near-duplicate seeds (smeared blobs)
            pts.append(q)
    P = np.array(pts, np.float32)
    d1 = np.full(x.shape, 9.0, np.float32); d2 = np.full(x.shape, 9.0, np.float32)
    ca, sa = np.cos(a), np.sin(a)
    for px, py in P:
        dx, dy = wx - px, wy - py
        dr = dx * ca + dy * sa; dt = -dx * sa + dy * ca      # stretch cells along the radius -> cracks run outward
        d = np.sqrt((0.7 * dr) ** 2 + dt * dt)
        d2 = np.where(d < d1, d1, np.minimum(d2, d)); d1 = np.minimum(d1, d)
    e = d2 - d1
    wid = 0.0040 * (0.6 + 0.8 * wrap(N2, (x + 1) * 90 + 5, (y + 1) * 90))     # line width varies along the crack
    line = np.exp(-(e / wid) ** 2)
    keep = smooth(0.25, 0.34, wrap(N1, (x + 1) * 110 + 11, (y + 1) * 110))     # about half the edges survive -> broken, sparse
    fade = smooth(0.98, 0.55, r + 0.2 * (wrap(N2, (x + 1) * 60 + 3, (y + 1) * 60) - 0.5))
    R = line * keep * fade
    halo = np.exp(-(e / 0.010) ** 2) * 0.15 * fade
    R = np.clip(1.4 * R + halo * keep, 0, 1)
    G = smooth(0.98, 0.45, r + 0.25 * (wrap(N2, (x + 1) * 70, (y + 1) * 70) - 0.5)) * (0.5 + 0.5 * wrap(N1, (x + 1) * 150, (y + 1) * 150))
    B = smooth(0.9, 0.2, r) * 0.3
    save_rgb("T_TR_Crack", R, G, B, edges=False)


def puff(seed=5):
    x, y, r, a = GT.grid(256)
    n = wrap(N1, (x + 1) * 90 + seed * 17, (y + 1) * 90) * 0.6 + wrap(N2, (x + 1) * 160, (y + 1) * 160 + seed * 29) * 0.4
    m = smooth(0.95, 0.2, r + (n - 0.5) * 0.7) * smooth(0.25, 0.65, n)
    return np.clip(m * smooth(1.0, 0.85, r), 0, 1)


def soft():
    x, y, r, a = GT.grid(256)
    return np.clip(np.exp(-(r / 0.42) ** 2) * smooth(1.0, 0.8, r) + 0.6 * np.exp(-(r / 0.12) ** 2), 0, 1)


def dustring():
    x, y, r, a = GT.grid(1024)
    n = wrap(N1, (a / np.pi + 1) * 256, r * 160) * 0.6 + wrap(N2, (a / np.pi + 1) * 512, r * 300) * 0.4
    rr = r + (n - 0.5) * 0.12
    return np.clip(smooth(0.45, 0.82, rr) * smooth(0.98, 0.86, rr) * smooth(0.2, 0.7, n), 0, 1)


save("T_TR_Glint", glint())
save("T_TR_Flare", flare())
save("T_TR_Comet", comet(128, 512, 0.2))
save("T_TR_Puff", puff())
save("T_TR_Soft", soft())
save("T_TR_DustRing", dustring())
glyph(); beam(); cracks()
needle("SM_TR_Streak", 0.86, 0.5, 0.6, seg=12, rings=48, x0=0.0)
if len(sys.argv) > 1: preview(sys.argv[1])
