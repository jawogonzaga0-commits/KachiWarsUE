"""NS_ThornSnare textures + meshes (system Python, numpy + Pillow). All procedural.

Meshes are authored for a snare radius of 100 (Niagara scale = User.Radius / 100); every vine starts at (100, 0) below
the ground and the effect yaws copies of it round the ring. UV: x = part id + across (0 tube, 3 thorn), y = 0 root .. 1 tip.
"""
import math, os, random, sys
import numpy as np
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(os.path.dirname(HERE)))
import gen_textures as GT
import gen_meshes as GM
smooth, grid, fbm, wrap = GT.smooth, GT.grid, GT.periodic_fbm, GT.sample_wrap
TEX, MSH = os.path.join(HERE, "textures"), os.path.join(HERE, "meshes")
os.makedirs(TEX, exist_ok=True); os.makedirs(MSH, exist_ok=True)
GM.OUT = MSH
N1, N2 = fbm(512, seed=71, base=8), fbm(512, seed=72, base=16, persistence=0.6)


def save(name, r, g=None, b=None):
    g = np.zeros_like(r) if g is None else g
    b = np.ones_like(r) if b is None else b
    a = np.stack([np.clip(c, 0, 1) for c in (r, g, b)], -1)
    Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(TEX, name + ".png"))


def nz(n, sx, sy, seed=0):
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    return wrap(N1, x * sx + seed * 37, y * sy + seed * 11) * 0.6 + wrap(N2, x * sx * 2 + 9, y * sy * 2 + seed * 5) * 0.4


def blur(m, s):
    fy = np.fft.fftfreq(m.shape[0])[:, None]
    fx = np.fft.rfftfreq(m.shape[1])[None, :]
    k = np.exp(-2 * np.pi ** 2 * s * s * (fx * fx + fy * fy))
    return np.clip(np.fft.irfft2(np.fft.rfft2(m) * k, m.shape), 0, None).astype(np.float32)


# ------------------------------------------------------------------ textures
def bark():
    """Tileable bark: R = light/dark twisted fibres (base colour), G = thin glowing sap veins."""
    n = 256
    y, x = np.mgrid[0:n, 0:n].astype(np.float32) / n
    tw = x + y * 1.0                                         # fibres twist once round the tube per tile
    f = wrap(N1, tw * 512 * 0.5, y * 512 * 4.0) * 0.6 + wrap(N2, tw * 512, y * 512 * 9) * 0.4
    R = 0.25 + 0.75 * smooth(0.3, 0.75, f)
    vein = np.exp(-((np.sin((tw * 3 + 0.08 * np.sin(y * 12.566)) * math.pi * 2) - 0.97) / 0.03) ** 2)
    vein = np.maximum(vein, np.exp(-((np.sin((tw * 3) * math.pi * 2 + 1.2)) - 0.985) ** 2 / 0.0002))
    G = np.clip(vein, 0, 1) * smooth(0.35, 0.6, wrap(N1, x * 512 + 100, y * 512 * 2))
    save("T_SnBark", R, G)


def ground():
    """Torn-earth ring round the snare edge with root cracks running inward.
    Plane is 2.3 x radius wide -> the ring sits at r = 1/1.15 = 0.87 of the half size.
    R = dark soil body, G = glowing green in the cracks, B = erosion order (cracks and centre go first)."""
    n = 1024
    x, y, r, a = grid(n)
    w1 = nz(n, 0.6, 0.6, 1); w2 = nz(n, 1.3, 1.3, 2)
    R0 = 0.87
    rr = r + (w1 - 0.5) * 0.06
    ring = np.exp(-((rr - R0) / 0.085) ** 2) * (0.55 + 0.6 * smooth(0.35, 0.7, w2))
    clods = smooth(0.62, 0.8, nz(n, 3, 3, 4)) * np.exp(-((rr - R0) / 0.13) ** 2)
    # root cracks: jagged polylines from the ring inward, with forks
    im = Image.new("F", (n * 2, n * 2), 0.0); d = ImageDraw.Draw(im)
    R = random.Random(5)
    S = lambda px, py: ((px * 0.5 + 0.5) * n * 2, (py * 0.5 + 0.5) * n * 2)

    def crack(a0, r0, r1, w, depth):
        pts = []
        aa = a0
        steps = 14
        for i in range(steps + 1):
            t = i / steps
            rad = r0 + (r1 - r0) * t
            aa += R.uniform(-0.06, 0.06)
            pts.append((math.cos(aa) * rad, math.sin(aa) * rad, w * (1 - 0.8 * t)))
        for i in range(steps):
            (x0, y0, w0), (x1, y1, w1_) = pts[i], pts[i + 1]
            d.line([S(x0, y0), S(x1, y1)], fill=1.0, width=max(1, int(w0)))
        if depth > 0:
            for _ in range(2):
                k = R.randint(3, 10)
                crack(math.atan2(pts[k][1], pts[k][0]) + R.choice([-1, 1]) * R.uniform(0.15, 0.35),
                      math.hypot(pts[k][0], pts[k][1]), max(0.12, math.hypot(pts[k][0], pts[k][1]) - R.uniform(0.12, 0.3)), w * 0.55, depth - 1)
    for k in range(11):
        crack(k / 11 * 2 * math.pi + R.uniform(-0.1, 0.1), R0 + 0.06, R.uniform(0.3, 0.55), R.uniform(16, 22), 1)
    for k in range(22):   # short outward cracks
        crack(R.uniform(0, 2 * math.pi), R0 - 0.02, R0 + R.uniform(0.07, 0.12), R.uniform(8, 12), 0)
    cr = np.asarray(im.resize((n, n), Image.BOX)).astype(np.float32)
    crb = blur(cr, 5)
    body = np.clip(ring + clods * 0.6 + crb * 1.4 * 0.75 + cr * 0.5, 0, 1) * smooth(1.0, 0.93, r)
    glow = np.clip(cr * 0.8 + crb * 0.25, 0, 1) * smooth(0.98, 0.85, r)
    ero = np.clip(0.55 * nz(n, 2, 2, 7) + 0.45 * (1 - np.abs(r - R0) * 2.5) - cr * 0.15, 0, 1)
    save("T_SnGround", body, glow, ero)


def ring_band():
    """Thorny constriction band (a ring of hooked spikes) for the squeeze pulse. R body, G hot rim."""
    n = 512
    x, y, r, a = grid(n)
    k = 14
    ph = (a / (2 * math.pi) * k) % 1.0
    spike = np.clip(1 - ph, 0, 1) ** 2.2                       # saw-tooth hooks
    band = np.exp(-((r - 0.78) / 0.05) ** 2)
    hooks = np.exp(-((r - (0.78 + 0.16 * spike)) / (0.012 + 0.02 * (1 - spike))) ** 2) * (spike > 0.05)
    body = np.clip(band * 0.8 + hooks, 0, 1) * smooth(1.0, 0.95, r)
    hot = np.exp(-((r - 0.78) / 0.012) ** 2) + hooks * 0.4
    save("T_SnBand", body, np.clip(hot, 0, 1), np.clip(0.6 * nz(n, 2, 2, 3) + 0.4 * ph, 0, 1))


def leaf():
    """Single leaf, tip up. R body (with serrated edge and vein darkening), G midrib highlight, B erosion."""
    n = 256
    x, y, r, a = grid(n)
    t = (y * -1 + 1) / 2                                       # 0 bottom .. 1 tip
    half = 0.42 * np.sin(np.clip(t, 0, 1) * math.pi) ** 0.8 * (1 - 0.35 * t)
    half = half * (1 + 0.08 * np.sin(t * 60))                  # serration
    body = smooth(0.02, -0.01, np.abs(x + 0.06 * np.sin(t * 3)) - half) * (t > 0.04) * (t < 0.97)
    rib = np.exp(-((x + 0.06 * np.sin(t * 3)) / 0.018) ** 2) * (t < 0.92)
    side = np.exp(-(((np.abs(x) * 2.2 - (t - 0.1) * 1.3 + 2) % 0.28 - 0.14) / 0.02) ** 2) * body
    R = body * (0.85 - 0.25 * side) + rib * 0.1 * body
    stem = np.exp(-(x / 0.02) ** 2) * (t < 0.06) * (t > -0.15) * 0.8
    save("T_SnLeaf", np.clip(R + stem, 0, 1), rib * body * 0.8, np.clip(0.6 * nz(n, 3, 3, 9) + 0.4 * t, 0, 1))


def puff():
    """2x2 soil puffs: R density, G top light, B erosion."""
    n = 256
    rows = []
    for j in range(2):
        row = []
        for i in range(2):
            x, y, r, a = grid(n)
            d = nz(n, 1.5, 1.5, 20 + j * 2 + i)
            sh = smooth(0.95, 0.2, r * (0.7 + 0.6 * d))
            dens = sh * (0.4 + 0.7 * d)
            light = np.clip(0.5 - y * 0.5, 0, 1) * dens
            row.append(np.stack([dens, light, np.clip(d * 0.7 + 0.3 * (1 - r), 0, 1)], -1))
        rows.append(np.concatenate(row, 1))
    m = np.concatenate(rows, 0)
    save("T_SnPuff", m[..., 0], m[..., 1], m[..., 2])


def glint():
    n = 128
    x, y, r, a = grid(n)
    s = np.exp(-np.abs(x) / .04) * np.exp(-np.abs(y) / .25) + np.exp(-np.abs(y) / .04) * np.exp(-np.abs(x) / .25)
    m = (np.exp(-r * r * 25) + s * .7) * smooth(1, .7, r)
    save("T_SnGlint", np.clip(m + .3 * np.exp(-r * r * 6) * smooth(1, .7, r), 0, 1), np.exp(-r * r * 60))


def glow():
    n = 128
    x, y, r, a = grid(n)
    save("T_SnGlow", np.exp(-r * r * 4.5) * smooth(1, .8, r), np.exp(-r * r * 18) * .6)


# ------------------------------------------------------------------ meshes
def cr_spline(pts, n):
    P = [np.array(p, float) for p in pts]
    P = [P[0] * 2 - P[1]] + P + [P[-1] * 2 - P[-2]]
    out = []
    for i in range(1, len(P) - 2):
        p0, p1, p2, p3 = P[i - 1], P[i], P[i + 1], P[i + 2]
        for k in range(n):
            t = k / n
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
    out.append(P[-2])
    return out


def vine(name, ctrl, r0, r1, thorns, seed, sides=9, sub=8, leaves=0):
    R = random.Random(seed)
    P = cr_spline(ctrl, sub)
    L = [0.0]
    for i in range(1, len(P)):
        L.append(L[-1] + np.linalg.norm(P[i] - P[i - 1]))
    tot = L[-1]
    m = GM.Mesh()
    # parallel-transport frames
    T = [P[min(i + 1, len(P) - 1)] - P[max(i - 1, 0)] for i in range(len(P))]
    T = [t / np.linalg.norm(t) for t in T]
    up = np.array([0.0, 0.0, 1.0]) if abs(T[0][2]) < 0.9 else np.array([1.0, 0, 0])
    A = np.cross(T[0], up); A /= np.linalg.norm(A)
    frames = []
    for i in range(len(P)):
        if i:
            A = A - T[i] * np.dot(A, T[i]); A /= np.linalg.norm(A)
        frames.append((A.copy(), np.cross(T[i], A)))
    rad = lambda v: (r0 + (r1 - r0) * v ** 0.8) * (1 + 0.12 * math.sin(v * 37 + seed))
    rows = []
    for i, p in enumerate(P):
        v = L[i] / tot
        a_, b_ = frames[i]
        rr = rad(v)
        row = []
        for k in range(sides + 1):
            th = k / sides * 2 * math.pi + v * 6.0
            nrm = a_ * math.cos(th) + b_ * math.sin(th)
            row.append(m.vert(tuple(p + nrm * rr), (k / sides * 0.999, v), tuple(nrm)))
        rows.append(row)
    for i in range(len(P) - 1):
        for k in range(sides):
            a, b, c, d = rows[i][k], rows[i][k + 1], rows[i + 1][k + 1], rows[i + 1][k]
            m.tri(a, b, c); m.tri(a, c, d)
    tipv = m.vert(tuple(P[-1] + T[-1] * r1 * 2), (0.5, 1.0), tuple(T[-1]))
    for k in range(sides):
        m.tri(rows[-1][k], rows[-1][k + 1], tipv)
    # thorns: 4-sided cones, hooked toward the tip
    for j in range(thorns):
        v = R.uniform(0.12, 0.92)
        i = min(range(len(P)), key=lambda q: abs(L[q] / tot - v))
        a_, b_ = frames[i]
        th = R.uniform(0, 2 * math.pi)
        nrm = a_ * math.cos(th) + b_ * math.sin(th)
        rr = rad(v)
        ln = rr * R.uniform(1.6, 2.6) + 1.2
        base = P[i] + nrm * rr * 0.8
        tip = base + (nrm * 0.8 + T[i] * 0.55) * ln
        side1 = np.cross(nrm, T[i]); side1 /= np.linalg.norm(side1)
        bw = rr * 0.45 + 0.4
        corners = [base + side1 * bw, base + T[i] * bw, base - side1 * bw, base - T[i] * bw]
        tid = m.vert(tuple(tip), (3.5, v + 0.004), tuple(nrm))
        cid = [m.vert(tuple(c), (3.0 + q * 0.25, v), tuple(nrm * 0.6 + (c - base) / bw * 0.4)) for q, c in enumerate(corners)]
        for q in range(4):
            m.tri(cid[q], cid[(q + 1) % 4], tid)
    # leaves: flat double-sided pointed cards on short stalks (id 5 so they tint brighter)
    for j in range(leaves):
        v = R.uniform(0.2, 0.85)
        i = min(range(len(P)), key=lambda q: abs(L[q] / tot - v))
        a_, b_ = frames[i]
        th = R.uniform(0, 2 * math.pi)
        nrm = a_ * math.cos(th) + b_ * math.sin(th)
        rr = rad(v)
        base = P[i] + nrm * rr
        ax = nrm * 0.75 + T[i] * 0.4 + np.array([0, 0, 0.35]); ax /= np.linalg.norm(ax)
        sd = np.cross(ax, T[i]); sd /= np.linalg.norm(sd)
        ln = R.uniform(9, 13)
        nn = np.cross(ax, sd)
        pts = [base, base + ax * ln * 0.35 + sd * ln * 0.22, base + ax * ln, base + ax * ln * 0.35 - sd * ln * 0.22]
        ids = [m.vert(tuple(p), (5.0 + q * 0.25, v), tuple(nn)) for q, p in enumerate(pts)]
        m.tri(ids[0], ids[1], ids[2]); m.tri(ids[0], ids[2], ids[3])
    m.write(name)


def meshes():
    # arching claw vine: out of the ground at the ring, up, over and hooked down above the target
    vine("SM_SnArch", [(100, 0, -14), (104, -3, 22), (99, -8, 56), (82, -16, 88), (56, -20, 108), (28, -16, 116),
                       (8, -6, 108), (-2, 4, 94), (4, 10, 84)], 10.5, 0.8, 26, 1, leaves=5)
    # coil: creeps in along the ground, then winds up round the target's legs
    pts = [(100, 0, -12), (92, 4, 5), (72, 10, 8), (50, 12, 8)]
    a0 = math.atan2(12, 50)
    for k in range(1, 15):
        t = k / 14
        ang = a0 + t * 1.7 * 2 * math.pi
        rr = 46 - 24 * min(1, t * 2.2)
        pts.append((math.cos(ang) * rr, math.sin(ang) * rr, 8 + 62 * t))
    vine("SM_SnCoil", pts, 7.0, 0.9, 22, 2, leaves=3)
    # short tendril that curls outward at the ring
    vine("SM_SnTendril", [(100, 0, -10), (103, 1, 14), (110, 6, 34), (118, 14, 46), (116, 23, 52), (108, 24, 47), (106, 18, 42)],
         5.2, 0.6, 9, 3, leaves=2)
    GM.rock("SM_SnClod", 7)


if __name__ == "__main__":
    for f in (bark, ground, ring_band, leaf, puff, glint, glow, meshes):
        f(); print(f.__name__)
