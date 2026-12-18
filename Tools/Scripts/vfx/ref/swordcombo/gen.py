"""NS_CrimsonSlashCombo textures + meshes (system Python, numpy + Pillow). All procedural.

Crescent textures are RGB masks read by M_SC_FX (fxmat.py):
  R = glow (hot outer rim + magenta inner falloff)   G = dark body (alpha-blended crimson)   B = faint ghost wash
u (x) runs along the stroke, 0 = tail, 1 = head; v (y) runs across, 0 = outer rim, 1 = toward the arc centre.
"""
from genlib import *


def save_rgb(name, r, g, b):
    arr = np.stack([fit_edges(np.clip(c, 0, 1)) for c in (r, g, b)], -1)
    Image.fromarray((arr * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(TEX, name + ".png"))


def crescent(name, wmax=0.42, peak=0.62, rimw=0.010, body=1.0, wash=0.5, hot=0.9, seed=3, streaks=10):
    """Moon-shaped stroke: pointed at both ends, thick a little ahead of the middle, bright razor rim outside,
    brushed dark body inside, ghost wash further in."""
    x, y = uv(1024, 256)
    k = math.log(0.5) / math.log(peak)
    prof = np.sin(np.pi * np.clip(x, 0, 1) ** k) ** 0.75          # 0 at both tips, 1 at `peak`
    W = wmax * prof + 1e-3
    y0 = 0.03
    d = (y - y0) / W                                               # 0 rim .. 1 inner boundary of the body
    st = strands(x, y, 1.4, 16, seed)
    st2 = strands(x, y, 0.9, 30, seed + 5)
    # ---- R: glow
    rw = rimw + 0.004 + 0.03 * prof ** 1.5
    rim = np.exp(-((y - y0 - 0.006) / rw) ** 2) * smooth(0.0, 0.35, x) ** 0.7 * (0.35 + 0.65 * prof ** 0.5)
    inner = np.exp(-np.clip(d, 0, None) * 6.5) * (d > -0.05) * (0.6 + 0.4 * st) * prof
    lines = np.zeros_like(x)
    r_ = np.random.default_rng(seed)
    for _ in range(streaks):            # a few hairline streaks inside the body (motion trails of the blade)
        c = r_.uniform(0.12, 0.85); s0 = r_.uniform(0.05, 0.45); s1 = s0 + r_.uniform(0.25, 0.5)
        lines = np.maximum(lines, np.exp(-((d - c) / 0.03) ** 2) * smooth(s0, s0 + 0.12, x) * smooth(s1, s1 - 0.15, x))
    head = smooth(0.55, 0.9, x) * smooth(1.0, 0.93, x)              # extra heat in the leading third
    R = hot * rim + 0.3 * inner + 0.15 * lines * (d < 1) + 0.18 * head * np.exp(-np.clip(d, 0, None) * 2.0) * (d > 0)
    # ---- G: dark body (brushed along u, ragged inner edge)
    edge = 1.0 + 0.25 * (st2 - 0.5)
    G = body * smooth(-0.04, 0.12, d) * np.clip(1 - d / edge, 0, 1) ** 0.4 * (0.72 + 0.28 * st) * smooth(0.0, 0.25, x)
    # ---- B: ghost wash, wide and faint, fades toward the centre
    W2 = (wmax * 2.3) * np.sin(np.pi * np.clip(x, 0, 1) ** k) ** 0.5 + 1e-3
    d2 = (y - y0) / W2
    B = wash * np.clip(1 - d2, 0, 1) ** 1.6 * (d2 > 0) * (0.5 + 0.5 * strands(x, y, 0.7, 8, seed + 9)) * smooth(0.1, 0.6, x)
    save_rgb(name, R, G, B)


def flash():
    """Ground flash: soft disc, hot core, faint uneven rays."""
    x, y, r, a = GT.grid(512)
    rr = np.random.default_rng(11)
    rays = np.zeros_like(r)
    for k in range(18):
        an = rr.uniform(0, 2 * np.pi); w = rr.uniform(0.02, 0.06); L = rr.uniform(0.4, 0.95)
        da = np.angle(np.exp(1j * (a - an)))
        rays = np.maximum(rays, np.exp(-(da / w) ** 2) * smooth(L, 0.05, r))
    m = 0.55 * np.exp(-(r / 0.5) ** 2) + 0.55 * np.exp(-(r / 0.12) ** 2) + 0.25 * rays
    n = wrap(N1, (x + 1) * 120, (y + 1) * 120)
    m *= 0.75 + 0.5 * n
    return np.clip(m * smooth(1.0, 0.7, r), 0, 1)


def puff(seed=5):
    """Wispy dust puff (alpha mask)."""
    x, y, r, a = GT.grid(256)
    n = wrap(N1, (x + 1) * 90 + seed * 17, (y + 1) * 90) * 0.6 + wrap(N2, (x + 1) * 160, (y + 1) * 160 + seed * 29) * 0.4
    m = smooth(0.95, 0.2, r + (n - 0.5) * 0.7) * smooth(0.25, 0.65, n)
    return np.clip(m * smooth(1.0, 0.85, r), 0, 1)


def dustring():
    """Low dust wave: ragged ring, soft inner side, billowy outer edge."""
    x, y, r, a = GT.grid(1024)
    n = wrap(N1, (a / np.pi + 1) * 256, r * 160) * 0.6 + wrap(N2, (a / np.pi + 1) * 512, r * 300) * 0.4
    rr = r + (n - 0.5) * 0.12
    m = smooth(0.45, 0.82, rr) * smooth(0.98, 0.86, rr) * smooth(0.2, 0.7, n)
    return np.clip(m, 0, 1)


crescent("T_SC_Crescent", wmax=0.5)
crescent("T_SC_CrescentB", wmax=0.30, peak=0.55, rimw=0.008, body=0.8, wash=0.35, hot=1.0, seed=7, streaks=6)
crescent("T_SC_Finisher", wmax=0.62, peak=0.58, rimw=0.012, body=1.0, wash=0.45, hot=0.85, seed=13, streaks=14)
save("T_SC_Flash", flash())
save("T_SC_Puff", puff())
save("T_SC_DustRing", dustring())
save("T_SC_Comet", comet(128, 512, 0.35))
save("T_SC_Glint", star(256, 4, 3, lmin=0.6, width=0.05, core=0.14, halo=0.35))
arc("SM_SC_Arc", 250, 50, 12, seg=144, dish=16)
if len(sys.argv) > 1: preview(sys.argv[1])
