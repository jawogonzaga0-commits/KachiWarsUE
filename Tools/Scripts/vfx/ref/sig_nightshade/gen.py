"""NS_ShadowStep textures + meshes (system Python). R = violet rim glow, G = dark ink body, B = eye glints."""
from genlib import *


def cap(px, py, ax, ay, bx, by, r0, r1=None):
    """Distance to a tapered capsule a->b (radius r0 at a, r1 at b)."""
    r1 = r0 if r1 is None else r1
    pax, pay, bax, bay = px - ax, py - ay, bx - ax, by - ay
    h = np.clip((pax * bax + pay * bay) / (bax * bax + bay * bay), 0, 1)
    return np.hypot(pax - bax * h, pay - bay * h) - (r0 + (r1 - r0) * h)


def smin(a, b, k=0.05):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b * (1 - h) + a * h - k * h * (1 - h)


def ghost():
    """Hooded assassin silhouette, crouched, cloak flared both sides, reverse-grip daggers (symmetric-ish, so it reads
    the same whichever way the dash runs on screen). y up 0..2, x -1..1."""
    W, H = 256, 512
    x, y = uv(W, H)
    px, py = (x - 0.5) * 2, (1 - y) * 2
    n = noise(x, y * 2, 2, 4)
    head = np.hypot(px, (py - 1.62) * 1.05) - 0.16
    hood = cap(px, py, 0.0, 1.66, 0.0, 1.86, 0.15, 0.02)
    torso = cap(px, py, 0.0, 1.42, 0.0, 0.95, 0.21, 0.17)
    shoulders = cap(px, py, -0.26, 1.36, 0.26, 1.36, 0.09)
    d = smin(smin(smin(head, hood, 0.06), torso, 0.08), shoulders, 0.08)
    arms = np.minimum(cap(px, py, -0.26, 1.34, -0.5, 1.02, 0.075, 0.06), cap(px, py, 0.26, 1.34, 0.5, 1.02, 0.075, 0.06))
    daggers = np.minimum(cap(px, py, -0.52, 1.0, -0.8, 0.62, 0.03, 0.003), cap(px, py, 0.52, 1.0, 0.8, 0.62, 0.03, 0.003))
    legs = np.minimum(cap(px, py, -0.08, 0.95, -0.38, 0.06, 0.1, 0.06), cap(px, py, 0.08, 0.95, 0.38, 0.06, 0.1, 0.06))
    # cloak: flared skirt between hip and knee, ragged hem with tatters
    hem = 0.42 + 0.12 * np.sin(px * 17 + 1.3) * np.sin(px * 5.1) + 0.1 * (n - 0.5)
    cw = 0.2 + 0.42 * np.clip((1.1 - py) / 0.68, 0, 1)
    cloak = np.maximum(np.abs(px) - cw, np.maximum(py - 1.12, hem - py))
    scarf = cap(px, py, 0.08, 1.48, 0.55, 1.74 + 0.05 * np.sin(px * 9), 0.05, 0.015)
    d = np.minimum.reduce([d, smin(d, arms, 0.05), daggers, smin(d, legs, 0.06), smin(d, cloak, 0.06), scarf])
    d = d + (n - 0.5) * 0.03
    rim = np.exp(-(d / 0.018) ** 2) + 0.35 * np.exp(-np.clip(d, 0, None) / 0.05) * (d > 0)
    # brighter rim on the dagger edges
    rim = rim + 0.8 * np.exp(-(daggers / 0.012) ** 2)
    inside = smooth(0.01, -0.02, d)
    smoke = smooth(0.0, 0.45, py + (noise(x * 1.5, y * 3, 1, 9) - 0.5) * 0.4)   # dissolves into smoke at the feet
    G = inside * (0.82 + 0.18 * noise(x, y, 3, 2)) * (0.4 + 0.6 * smoke)
    R = rim * (0.45 + 0.55 * smoke)
    eyes = np.exp(-(((px - 0.065) / 0.035) ** 2 + ((py - 1.63) / 0.012) ** 2)) + np.exp(-(((px + 0.065) / 0.035) ** 2 + ((py - 1.63) / 0.012) ** 2))
    save_rgb("T_SH_Ghost", R, G, eyes)


def stroke():
    """Ink brush stroke along u (0 start, thick, 1 end, tapering and splitting into dry-brush hairs)."""
    W, H = 1024, 256
    x, y = uv(W, H)
    v = (y - 0.5) * 2
    width = 0.78 * (1 - x) ** 0.55 * smooth(0.0, 0.06, x) + 0.05
    wob = 0.12 * np.sin(x * 9.0 + 0.7) * x
    d = np.abs(v - wob) / width
    hair = noise(x * 0.25, y * 2.4, 1, 3, 0.4)
    dry = smooth(0.18, 0.5, hair + 0.75 * (1 - x) - 0.15 * x)
    edge = 1 + 0.25 * (noise(x * 2, y * 0.5, 1, 7) - 0.5)
    G = smooth(edge, edge - 0.18, d) * dry
    G = np.maximum(G, smooth(0.08, 0.0, np.hypot((x - 0.03) * 4, v * 0.9) - 0.1))      # blob at the start
    # splatter drops along the sides
    r_ = np.random.default_rng(5)
    for _ in range(26):
        cx, cy, rr = r_.uniform(0.05, 0.95), r_.choice([-1, 1]) * r_.uniform(0.6, 0.95), r_.uniform(0.008, 0.025)
        G = np.maximum(G, smooth(rr, rr * 0.4, np.hypot((x - cx) * 4, (v - cy) * 0.5)))
    Gb = blur(G, 2.0)
    R = np.clip(Gb * (1 - Gb) * 4, 0, 1) * (0.7 + 0.3 * hair)
    save_rgb("T_SH_Stroke", R, G * 0.95, 0 * G)


def splat(name, seed, spikes=14):
    x, y, r, a = grid(512)
    r_ = np.random.default_rng(seed)
    rad = 0.32 + 0.06 * noise((a / np.pi + 1) * 2, 0 * r, 1, seed)
    for k in range(spikes):
        an = r_.uniform(0, 2 * np.pi); w = r_.uniform(0.04, 0.12); L = r_.uniform(0.15, 0.5)
        da = np.angle(np.exp(1j * (a - an)))
        rad = rad + L * np.exp(-(da / w) ** 2)
    G = smooth(0.02, -0.02, r - rad * 0.95)
    for _ in range(30):
        an = r_.uniform(0, 2 * np.pi); dd = r_.uniform(0.45, 0.92); rr = r_.uniform(0.01, 0.04)
        G = np.maximum(G, smooth(rr, rr * 0.3, np.hypot(x - dd * np.cos(an), y - dd * np.sin(an))))
    G *= 0.85 + 0.15 * noise((x + 1) / 2, (y + 1) / 2, 2, seed)
    Gb = blur(G, 2.5)
    R = np.clip(Gb * (1 - Gb) * 4, 0, 1)
    save_rgb(name, R, G, 0 * G)


def eyes():
    """Pair of narrow eye glints with a thin horizontal flare; soft dark mask behind them."""
    W, H = 512, 256
    x, y = uv(W, H)
    px, py = (x - 0.5) * 2, (y - 0.5) * 2
    R = np.zeros_like(x)
    for sx in (-0.22, 0.22):
        ex = (px - sx) / 0.16
        almond = np.exp(-(ex ** 2) - (py / (0.07 * np.clip(1 - ex * ex, 0.02, 1) + 0.01)) ** 2)
        R = np.maximum(R, almond)
    flare = np.exp(-(py / 0.018) ** 2) * np.exp(-np.abs(px) / 0.35) * 0.6
    R = np.clip(R + flare, 0, 1)
    G = np.exp(-((px / 0.55) ** 2 + (py / 0.4) ** 2)) * 0.55
    save_rgb("T_SH_Eyes", R, G, R)


def wisp():
    m = comet(64, 256, 0.25)
    save_rgb("T_SH_Wisp", m * 0.6, np.clip(m * 1.6, 0, 1), 0 * m, edges=False)


def mote():
    x, y, r, a = grid(128)
    st = np.exp(-(r / 0.08) ** 2) + 0.5 * np.exp(-((x / 0.025) ** 2 + (y / 0.5) ** 2)) + 0.5 * np.exp(-((y / 0.025) ** 2 + (x / 0.5) ** 2))
    save_rgb("T_SH_Mote", np.clip(st, 0, 1), 0 * r, 0 * r, edges=False)


def strip(name):
    """Ground strip from x=0 to 100 (pivot at the start), y -50..50; u along x, v across."""
    m = GM.Mesh()
    ids = [m.vert((0, -50, 0), (0, 0), (0, 0, 1)), m.vert((100, -50, 0), (1, 0), (0, 0, 1)),
           m.vert((100, 50, 0), (1, 1), (0, 0, 1)), m.vert((0, 50, 0), (0, 1), (0, 0, 1))]
    m.tri(ids[0], ids[2], ids[1]); m.tri(ids[0], ids[3], ids[2])
    m.write(name)


if __name__ == "__main__":
    ghost(); stroke(); splat("T_SH_Splat", 3); eyes(); wisp(); mote()
    strip("SM_SH_Strip")
    if len(sys.argv) > 1:
        preview(sys.argv[1])
