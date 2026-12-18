"""NS_RavenKing textures (system Python). R = violet rim / feather edges, G = dark feather body, B = soft spectral halo."""
from genlib import *


def cap(px, py, ax, ay, bx, by, r0, r1=None):
    r1 = r0 if r1 is None else r1
    pax, pay, bax, bay = px - ax, py - ay, bx - ax, by - ay
    h = np.clip((pax * bax + pay * bay) / (bax * bax + bay * bay), 0, 1)
    return np.hypot(pax - bax * h, pay - bay * h) - (r0 + (r1 - r0) * h)


def feather_sdf(px, py, bx, by, ang, L, w):
    """Feather: wide near the base third, pointed tip (tapered capsule pair)."""
    tx, ty = bx + L * math.cos(ang), by + L * math.sin(ang)
    mx, my = bx + 0.3 * L * math.cos(ang), by + 0.3 * L * math.sin(ang)
    return np.minimum(cap(px, py, bx, by, mx, my, w * 0.6, w), cap(px, py, mx, my, tx, ty, w, w * 0.45)), (bx, by, tx, ty)


def wing_masks(n=1024):
    """Right wing, hinge at the texture centre, spread up and to the right. Returns R (edges+shafts), G (body)."""
    x, y = uv(n, n)
    px, py = (x - 0.5) * 2, (0.5 - y) * 2
    G = np.zeros_like(px)
    edges = np.zeros_like(px)
    shafts = np.zeros_like(px)
    r_ = np.random.default_rng(17)
    feathers = []
    # primaries from the wrist: separated "fingers" fanning from out-up to down-out
    for i in range(9):
        t = i / 8
        bx, by = 0.58 - 0.10 * t, 0.36 - 0.07 * t
        ang = math.radians(22 - 82 * t + r_.uniform(-3, 3))
        L = 0.34 + 0.05 * math.sin(t * 3.0) + r_.uniform(-0.02, 0.02)
        feathers.append((bx, by, ang, L, 0.055))
    # secondaries along the forearm / upper arm, hanging down and slightly out
    for i in range(12):
        t = i / 11
        bx, by = 0.04 + 0.44 * t, 0.02 + 0.28 * t
        ang = math.radians(-96 + 26 * t + r_.uniform(-3, 3))
        L = 0.50 - 0.06 * t + r_.uniform(-0.02, 0.02)
        feathers.append((bx, by, ang, L, 0.06))
    # coverts: two short rows over the arm
    for row in range(2):
        for i in range(12):
            t = i / 11
            bx, by = 0.03 + 0.54 * t, 0.03 + 0.32 * t - 0.03 * row
            ang = math.radians(-92 + 34 * t)
            feathers.append((bx, by, ang, 0.17 + 0.07 * row, 0.055))
    for (bx, by, ang, L, w) in feathers:
        d, (ax, ay, tx, ty) = feather_sdf(px, py, bx, by, ang, L, w)
        G = np.maximum(G, smooth(0.006, -0.006, d))
        edges = np.maximum(edges, np.exp(-(d / 0.004) ** 2))
        shafts = np.maximum(shafts, np.exp(-(cap(px, py, ax, ay, tx, ty, 0.0) / 0.004) ** 2) * smooth(0.0, -0.01, d))
    arm = np.minimum(cap(px, py, 0.0, 0.0, 0.30, 0.20, 0.07, 0.05), cap(px, py, 0.30, 0.20, 0.58, 0.36, 0.05, 0.035))
    G = np.maximum(G, smooth(0.01, -0.01, arm))
    edges = np.maximum(edges * (1 - 0.7 * smooth(0.0, -0.02, arm)), np.exp(-(arm / 0.008) ** 2) * 0.8)
    return px, py, G, edges, shafts


def wing():
    px, py, G, edges, shafts = wing_masks()
    x, y = (px + 1) / 2, (1 - py) / 2
    n = noise(x, y, 2, 3)
    tips = np.hypot(px, py)                          # brighter rim toward the tips
    Gb = blur(G, 3)
    outer = np.clip(Gb * (1 - Gb) * 4, 0, 1) * (G < 0.98) + np.exp(-(np.clip(1 - G, 0, 1) / 0.5) ** 2) * 0 
    R = (0.9 * outer * (0.5 + 0.5 * smooth(0.2, 0.9, tips)) + 0.28 * edges + 0.18 * shafts) * (0.8 + 0.2 * n)
    Gm = G * (0.85 + 0.15 * n) * (1 - 0.3 * smooth(0.6, 1.0, tips))
    halo = blur(G, 18) * 0.75 * (1 - G * 0.6)
    R = np.clip(R, 0, 1)
    save_rgb("T_RK_WingR", R, Gm, halo)
    save_rgb("T_RK_WingL", R[:, ::-1], Gm[:, ::-1], halo[:, ::-1])
    # ground shadow of both wings spread (top view): x lateral, y backward
    both = np.maximum(G, G[:, ::-1])
    sh = blur(both, 10)
    from PIL import Image as _I
    im = _I.fromarray((np.clip(sh, 0, 1) * 255).astype(np.uint8), "L").resize((1024, 1024))
    S = np.asarray(im).astype(np.float32) / 255.0
    S = S[:512, :] if False else S
    Sb = blur(S, 6)
    save_rgb("T_RK_Shadow", np.clip(Sb * (1 - Sb) * 3.0, 0, 1) * 0.6, S * 0.9, 0 * S)


def head():
    """Front view raven head: dark round head, crown of three spiky crest feathers, beak pointing down, two eyes."""
    x, y = uv(512, 512)
    px, py = (x - 0.5) * 2, (0.5 - y) * 2
    d = np.hypot(px * 1.05, py - 0.05) - 0.36
    beak = cap(px, py, 0.0, -0.12, 0.0, -0.72, 0.13, 0.01)
    d = np.minimum(d, beak)
    crest = np.minimum.reduce([cap(px, py, 0.0, 0.3, 0.0, 0.88, 0.07, 0.01), cap(px, py, -0.12, 0.3, -0.38, 0.78, 0.06, 0.01),
                               cap(px, py, 0.12, 0.3, 0.38, 0.78, 0.06, 0.01)])
    d = np.minimum(d, crest)
    n = noise(x, y, 2, 5)
    d += (n - 0.5) * 0.02
    rim = np.exp(-(d / 0.014) ** 2) + 0.3 * np.exp(-np.clip(d, 0, None) / 0.05) * (d > 0)
    beakline = np.exp(-(np.abs(px) / 0.008) ** 2) * (py < -0.15) * (py > -0.6) * 0.5
    G = smooth(0.01, -0.01, d) * (0.85 + 0.15 * n)
    eyes = np.exp(-(((px - 0.15) / 0.07) ** 2 + ((py - 0.07) / 0.035) ** 2)) + np.exp(-(((px + 0.15) / 0.07) ** 2 + ((py - 0.07) / 0.035) ** 2))
    save_rgb("T_RK_Head", np.clip(rim + beakline, 0, 1), G * (1 - eyes), np.clip(eyes * 1.2, 0, 1))


def feather():
    """Single feather, tip at the top: dark vane, violet rim and shaft, a few splits in the vane."""
    W, H = 128, 512
    x, y = uv(W, H)
    px, py = (x - 0.5) * 2, (1 - y) * 2 - 1        # py -1 (quill) .. 1 (tip)
    t = (py + 1) / 2
    w = 0.75 * np.sin(np.pi * np.clip(t, 0, 1) ** 0.8) ** 0.7 * smooth(0.0, 0.15, t) + 0.001
    bend = 0.12 * t * t
    d = np.abs(px - bend) / w
    splits = 0.25 * smooth(0.6, 0.95, noise(x * 0.3, y * 6, 1, 2)) * (px > bend)
    G = smooth(1.0, 0.85, d + splits) * (t > 0.08)
    shaft = np.exp(-((px - bend) / 0.03) ** 2) * smooth(0.0, 0.1, t) * smooth(1.0, 0.85, t)
    Gb = blur(G, 2)
    R = np.clip(Gb * (1 - Gb) * 4 * 0.7 + 0.3 * shaft, 0, 1)
    save_rgb("T_RK_Feather", R, G * (1 - 0.4 * shaft), 0 * G)


def flare():
    x, y, r, a = grid(256)
    m = np.exp(-(r / 0.1) ** 2) + 0.35 * np.exp(-(r / 0.4) ** 2) + 0.5 * np.exp(-((y / 0.03) ** 2 + (x / 0.8) ** 2)) + 0.3 * np.exp(-((x / 0.03) ** 2 + (y / 0.5) ** 2))
    save_rgb("T_RK_Flare", np.clip(m, 0, 1), 0 * r, 0 * r)


def wispt():
    m = comet(64, 256, 0.25)
    save_rgb("T_RK_Wisp", m * 0.5, np.clip(m * 1.6, 0, 1), 0 * m, edges=False)


if __name__ == "__main__":
    wing(); head(); feather(); flare(); wispt()
    if len(sys.argv) > 1:
        preview(sys.argv[1])
