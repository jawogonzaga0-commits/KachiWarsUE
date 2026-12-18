"""NS_SpiritTotem textures + meshes (system Python, numpy + Pillow). All procedural.

Totem: carved jade pole, 100 units tall (Niagara size 250 -> 2.5 m), front (+X) carries two stacked spirit faces, a crest
with side wings and a pointed cap. UV: u = angle / 2pi (u = 0 front), v = height / 100, unique (non tiling) texture
painted in the same (u, v) space: R = jade marbling, G = glowing carved glyph grooves and eyes. Wings use id 3.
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
N1, N2 = fbm(512, seed=91, base=8), fbm(512, seed=92, base=16, persistence=0.6)


def save(name, r, g=None, b=None):
    g = np.zeros_like(r) if g is None else g
    b = np.ones_like(r) if b is None else b
    a = np.stack([np.clip(c, 0, 1) for c in (r, g, b)], -1)
    Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(TEX, name + ".png"))


def blur(m, s):
    fy = np.fft.fftfreq(m.shape[0])[:, None]
    fx = np.fft.rfftfreq(m.shape[1])[None, :]
    k = np.exp(-2 * np.pi ** 2 * s * s * (fx * fx + fy * fy))
    return np.clip(np.fft.irfft2(np.fft.rfft2(m) * k, m.shape), 0, None).astype(np.float32)


def nz(n, sx, sy, seed=0, m=None):
    y, x = np.mgrid[0:n, 0:(m or n)].astype(np.float32)
    return wrap(N1, x * sx + seed * 37, y * sy + seed * 11) * 0.6 + wrap(N2, x * sx * 2 + 9, y * sy * 2 + seed * 5) * 0.4


# ------------------------------------------------------------------ totem shape (shared by mesh and texture)
SEGS = [(-8, 12, 17.0, 4.0), (12, 41, 13.0, 3.2), (41, 45, 15.5, 4.0), (45, 71, 12.0, 3.0), (71, 74, 14.0, 4.0),
        (74, 92, 10.5, 2.6), (92, 101, 0.0, 2.0)]


def base_r(z):
    for z0, z1, r, p in SEGS:
        if z <= z1:
            if r == 0.0:                      # cap cone
                t = (z - z0) / (z1 - z0)
                return 10.5 * (1 - t) ** 0.9 + 0.3, p
            # soft bevel at both ends of a block
            b = min(1.0, (z - z0) / 1.6 + 0.35, (z1 - z) / 1.6 + 0.35)
            return r * (0.9 + 0.1 * b), p
    return 0.3, 2.0


def feat(th, z):
    """Carving relief (fraction of radius): + raised, - cut in. th = angle from the front (+X)."""
    g = lambda a, w: math.exp(-((th - a) / w) ** 2)
    G = lambda c, w: math.exp(-((z - c) / w) ** 2)
    f = 0.0
    # lower face (12-41): heavy brow, deep eye sockets, broad nose, wide grimace
    f += 0.16 * G(33.5, 1.6) * math.exp(-(th / 0.75) ** 4)
    f -= 0.22 * G(29.5, 2.0) * (g(0.36, 0.16) + g(-0.36, 0.16))
    f += 0.20 * G(23.5, 4.0) * g(0.0, 0.14)
    f -= 0.16 * G(16.5, 1.2) * math.exp(-(th / 0.6) ** 4)
    # upper face (45-71): round eyes, beak nose, fangs
    f -= 0.24 * G(62.0, 2.4) * (g(0.42, 0.17) + g(-0.42, 0.17))
    f += 0.28 * G(55.0, 4.5) * g(0.0, 0.12) * (1 if z < 60 else math.exp(-((z - 60) / 2) ** 2))
    f -= 0.12 * G(49.5, 1.0) * math.exp(-(th / 0.55) ** 4)
    f += 0.10 * G(48.0, 1.6) * (g(0.22, 0.06) + g(-0.22, 0.06))
    # crest (74-92): small face with a single third eye
    f -= 0.18 * G(85.0, 1.8) * g(0.0, 0.17)
    # vertical carved grooves round the back
    f -= 0.05 * (math.cos(th * 8) > 0.92) * (12 < z < 71)
    return f


def sq(th, p):
    return 1.0 / (abs(math.cos(th)) ** p + abs(math.sin(th)) ** p) ** (1.0 / p)


def totem_mesh():
    m = GM.Mesh()
    NT, NZ = 64, 220
    zs = [-8 + 109 * j / NZ for j in range(NZ + 1)]
    P = np.zeros((NZ + 1, NT + 1, 3))
    for j, z in enumerate(zs):
        r, p = base_r(z)
        for i in range(NT + 1):
            th = i / NT * 2 * math.pi
            tc = th if th <= math.pi else th - 2 * math.pi
            rr = r * sq(th + math.pi / 4 * (z > 92), p) * (1 + feat(tc, z))
            P[j, i] = (rr * math.cos(th), rr * math.sin(th), z)
    ids = np.zeros((NZ + 1, NT + 1), int)
    for j in range(NZ + 1):
        for i in range(NT + 1):
            dt = P[j, min(i + 1, NT)] - P[j, max(i - 1, 0)]
            dz = P[min(j + 1, NZ), i] - P[max(j - 1, 0), i]
            n = np.cross(dt, dz)
            if np.linalg.norm(n) < 1e-6:
                n = np.array([P[j, i][0], P[j, i][1], 0.0])
            n = n / (np.linalg.norm(n) + 1e-9)
            if np.dot(n, [P[j, i][0], P[j, i][1], 0]) < 0:
                n = -n
            ids[j, i] = m.vert(tuple(P[j, i]), (i / NT * 0.999, max(0.0, min(1.0, zs[j] / 100))), tuple(n))
    for j in range(NZ):
        for i in range(NT):
            a, b, c, d = ids[j, i], ids[j, i + 1], ids[j + 1, i + 1], ids[j + 1, i]
            m.tri(a, c, b); m.tri(a, d, c)
    # wings: swept slabs on both sides of the crest (id 3)
    for s in (-1, 1):
        prof = [(9, 75), (30, 78), (46, 84), (50, 95), (40, 90), (30, 91), (20, 87), (9, 90)]
        th = 2.2
        top = [(x, s * 0.0, z) for x, z in prof]
        def W(pt, off):
            x, _, z = pt
            return (-2.0 + off, s * x, z)
        front = [W(p, th) for p in top]
        back = [W(p, -th) for p in top]
        nf = m.vert  # alias
        fi = [m.vert(p, (3.0 + 0.2 * k, (p[2]) / 100), (1, 0, 0)) for k, p in enumerate(front)]
        bi = [m.vert(p, (3.0 + 0.2 * k, (p[2]) / 100), (-1, 0, 0)) for k, p in enumerate(back)]
        for k in range(1, len(prof) - 1):
            m.tri(fi[0], fi[k], fi[k + 1]); m.tri(bi[0], bi[k + 1], bi[k])
        for k in range(len(prof)):
            k2 = (k + 1) % len(prof)
            a, b = front[k], front[k2]
            e = (0, s * (b[2] - a[2]), -(b[1] - a[1]))
            q = [m.vert(front[k], (3.1, a[2] / 100), e), m.vert(front[k2], (3.1, b[2] / 100), e),
                 m.vert(back[k2], (3.1, b[2] / 100), e), m.vert(back[k], (3.1, a[2] / 100), e)]
            m.tri(q[0], q[1], q[2]); m.tri(q[0], q[2], q[3])
    m.write("SM_JdTotem")


def totem_tex():
    """R = jade marbling (lighter veins), G = glowing carved lines (glyph bands, eye pupils, face outlines)."""
    W, H = 512, 1024
    y, x = np.mgrid[0:H, 0:W].astype(np.float32)
    u, v = (x + 0.5) / W, (y + 0.5) / H
    th = np.where(u <= 0.5, u, u - 1.0) * 2 * math.pi
    z = v * 100
    marb = nz(512, 0.9, 0.5, 3)
    marb = np.concatenate([marb, marb[::-1]], 0)[:H, :W]
    vein = np.exp(-((np.sin(marb * 18 + u * 6) ) / 0.18) ** 2)
    R = np.clip(0.35 + 0.45 * marb + 0.35 * vein, 0, 1)
    G = np.zeros_like(R)
    # pupils (glow inside the sockets)
    for zc, a0, w in ((29.5, 0.36, 0.06), (62.0, 0.42, 0.07)):
        for sgn in (-1, 1):
            G = np.maximum(G, np.exp(-(((th - sgn * a0) / w) ** 2 + ((z - zc) / 1.4) ** 2)))
    G = np.maximum(G, np.exp(-((th / 0.06) ** 2 + ((z - 85) / 1.5) ** 2)))              # third eye
    # glyph bands on the collars and plinth: dashes like trigrams
    for zc in (6.0, 43.0, 72.5):
        band = np.exp(-((z - zc) / 0.45) ** 2) + np.exp(-((z - zc - 1.6) / 0.45) ** 2) * (np.sin(u * 2 * math.pi * 12) > -0.3)
        G = np.maximum(G, band * 0.8)
    # spiral glyph lines on the back (|th| > 1.6)
    back = smooth(1.5, 1.9, np.abs(th))
    sp = np.exp(-((np.sin(z * 0.55 + th * 3) - 0.95) / 0.04) ** 2) * back * ((z > 12) & (z < 71))
    G = np.maximum(G, sp * 0.7)
    # mouth slits glow faintly
    G = np.maximum(G, 0.6 * np.exp(-((z - 16.5) / 0.6) ** 2) * np.exp(-(th / 0.45) ** 4))
    G = np.maximum(G, 0.6 * np.exp(-((z - 49.5) / 0.5) ** 2) * np.exp(-(th / 0.4) ** 4))
    save("T_JdTotem", R, np.clip(G, 0, 1))


# ------------------------------------------------------------------ sprites / ground
def talisman():
    """Paper charm (drawn for a 1 : 2.6 sprite): R paper body with torn edges, G ink glyph, B burn order (bottom first)."""
    n = 256
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    u, v = (x + 0.5) / n, (y + 0.5) / n
    e = nz(n, 4, 1.5, 7)
    body = smooth(0.0, 0.05, u - 0.04 - 0.03 * e) * smooth(0.0, 0.05, 0.96 - u - 0.03 * e) * smooth(0.0, 0.02, v - 0.02) * smooth(0.0, 0.04, 0.985 - v - 0.04 * e)
    im = Image.new("F", (n * 2, n * 2), 0.0); d = ImageDraw.Draw(im)
    R = random.Random(3)
    S = lambda a, b: (a * n * 2, b * n * 2)
    d.rectangle([S(0.12, 0.05), S(0.88, 0.07)], fill=1.0)            # top frame line
    d.rectangle([S(0.12, 0.93), S(0.88, 0.95)], fill=1.0)
    d.ellipse([S(0.3, 0.1), S(0.7, 0.24)], outline=1.0, width=10)      # seal circle (squashed: shown 2.6x tall)
    d.line([S(0.5, 0.12), S(0.5, 0.22)], fill=1.0, width=10)
    yy = 0.3
    while yy < 0.88:                                                    # column of invented strokes
        k = R.randint(0, 3)
        if k == 0:
            d.line([S(0.25, yy), S(0.75, yy)], fill=1.0, width=12)
        elif k == 1:
            d.line([S(0.3, yy), S(0.7, yy + 0.05)], fill=1.0, width=10)
            d.line([S(0.7, yy), S(0.3, yy + 0.05)], fill=1.0, width=10)
        elif k == 2:
            d.line([S(0.5, yy - 0.01), S(0.5, yy + 0.06)], fill=1.0, width=12)
            d.line([S(0.3, yy + 0.025), S(0.7, yy + 0.025)], fill=1.0, width=8)
        else:
            d.arc([S(0.28, yy - 0.02), S(0.72, yy + 0.07)], 200, 340, fill=1.0, width=10)
        yy += 0.075
    ink = np.asarray(im.resize((n, n), Image.BOX)).astype(np.float32) * body
    burn = np.clip(0.75 * (1 - v) + 0.25 * nz(n, 3, 3, 9), 0, 1)
    save("T_JdTalisman", body * (0.85 + 0.15 * nz(n, 6, 2, 4)), ink, burn)


def petal():
    n = 128
    x, y, r, a = grid(n)
    t = (-y + 1) / 2
    half = 0.36 * np.sin(np.clip(t, 0, 1) * math.pi) ** 0.6 * (1 - 0.5 * t) + 0.02
    notch = np.exp(-((x) / 0.05) ** 2) * smooth(0.85, 1.0, t) * 0.5
    body = smooth(0.03, -0.01, np.abs(x) - half) * (t > 0.02) * (t < 0.98 - notch)
    save("T_JdPetal", body * (0.75 + 0.25 * t), body * np.exp(-((x) / 0.12) ** 2) * t * 0.6, np.clip(0.5 + 0.5 * nz(n, 4, 4, 2), 0, 1))


def pulse():
    """Ground pulse: thin double ring with trigram dashes between, soft inner fill. R body, G bright lines, B erosion."""
    n = 1024
    x, y, r, a = grid(n)
    ph = (a / (2 * math.pi) * 24) % 1.0
    dash = (np.abs(ph - 0.5) < 0.36).astype(np.float32)
    ring = np.exp(-((r - 0.9) / 0.0035) ** 2) + np.exp(-((r - 0.78) / 0.0028) ** 2) * 0.8
    tri = sum(np.exp(-((r - rr) / 0.003) ** 2) for rr in (0.815, 0.84, 0.865)) * (dash * (np.abs(ph - 0.5) > (0.08 * (np.sin(a * 24 * 3) > 0))))
    fill = smooth(0.9, 0.5, r) * smooth(0.2, 0.75, r) * 0.06
    body = np.clip(ring + tri * 0.8 + fill, 0, 1) * smooth(1, 0.95, r)
    save("T_JdPulse", body, np.clip(ring + tri * 0.5, 0, 1), np.clip(0.5 + 0.5 * nz(n, 2, 2, 6), 0, 1))


def seal():
    """Dark jade ground seal under the totem: dark disc (R), carved concentric glyph rings + 8 spokes glowing (G)."""
    n = 1024
    x, y, r, a = grid(n)
    fill = smooth(0.98, 0.85, r) * (0.8 + 0.2 * nz(n, 2, 2, 12))
    lines = np.exp(-((r - 0.92) / 0.0035) ** 2) + np.exp(-((r - 0.6) / 0.0028) ** 2) * 0.8
    ph = (a / (2 * math.pi) * 8) % 1.0
    spokes = np.exp(-((ph - 0.5) / 0.004) ** 2) * smooth(0.62, 0.66, r) * smooth(0.9, 0.86, r)
    ticks = (np.abs(((a / (2 * math.pi) * 48) % 1.0) - 0.5) < 0.05) * smooth(0.64, 0.66, r) * smooth(0.7, 0.68, r)
    save("T_JdSeal", fill, np.clip(lines + spokes * 0.8 + ticks * 0.7, 0, 1), np.clip(0.6 * nz(n, 3, 3, 13) + 0.4 * r, 0, 1))


def puff():
    n = 256
    rows = []
    for j in range(2):
        row = []
        for i in range(2):
            x, y, r, a = grid(n)
            d = nz(n, 1.5, 1.5, 40 + j * 2 + i)
            dens = smooth(0.95, 0.2, r * (0.7 + 0.6 * d)) * (0.4 + 0.7 * d)
            row.append(np.stack([dens, np.clip(0.5 - y * 0.5, 0, 1) * dens, np.clip(d * 0.7 + 0.3 * (1 - r), 0, 1)], -1))
        rows.append(np.concatenate(row, 1))
    m = np.concatenate(rows, 0)
    save("T_JdPuff", m[..., 0], m[..., 1], m[..., 2])


def glint():
    n = 128
    x, y, r, a = grid(n)
    m = np.exp(-r * r * 14) * 0.8 + np.exp(-r * r * 60) * 0.6
    save("T_JdMote", np.clip(m * smooth(1, .7, r), 0, 1), np.exp(-r * r * 60))


if __name__ == "__main__":
    for f in (totem_mesh, totem_tex, talisman, petal, pulse, seal, puff, glint):
        f(); print(f.__name__)
