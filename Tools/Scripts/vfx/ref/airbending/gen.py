"""Original textures + meshes for NS_AirTornado (system Python). Everything is synthesised from math."""
import math, os, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(os.path.dirname(HERE)))
import gen_textures as GT
import gen_meshes as GM
TX = os.path.join(HERE, "textures"); GM.OUT = os.path.join(HERE, "meshes")
R = np.random.default_rng(77)
sm = GT.smooth


def equalize(a):
    o = np.argsort(a.ravel(), kind="stable"); e = np.empty(a.size, np.float32)
    e[o] = np.linspace(0, 1, a.size); return e.reshape(a.shape)


def save(name, *ch):
    a = np.stack([np.clip(c, 0, 1) for c in ch], -1)
    Image.fromarray((a * 255 + .5).astype(np.uint8), "RGB").save(os.path.join(TX, name + ".png"))


def stroke(buf, cx, cy, l, w, ang, curve, val, mode, hard=.5, bristle=.5):
    """Tapered bristle stroke, running along the image's vertical; buf is tileable, all units in tiles."""
    n = buf.shape[0]; h = int((l / 2 + w + abs(curve) * 1.2) * n) + 2
    h = min(h, n // 2 - 1)
    ix = np.arange(-h, h)
    X, Y = np.meshgrid(ix / n, ix / n)
    c, s = math.cos(ang), math.sin(ang)
    a = (-X * s + Y * c) / (l / 2); t = X * c + Y * s
    t = t - curve * (a * a - .3)
    prof = np.clip(1 - np.abs(a), 0, 1) ** .55 * (0.55 + .45 * np.clip(a + .4, 0, 1))   # fat head, thin tail
    q = t / np.maximum(w * prof, 1e-4)
    k = R.random(24); qi = np.clip((q + 1) / 2, 0, .999) * 22; i0 = qi.astype(int); f = qi - i0
    br = k[i0] * (1 - f) + k[i0 + 1] * f
    al = sm(1, hard, np.abs(q)) * (np.abs(a) < 1) * (1 - bristle * br * sm(-.2, 1, np.abs(a) + .3 * br))
    py = (int(cy * n) + ix) % n; px = (int(cx * n) + ix) % n
    g = np.ix_(py, px)
    if mode == "over": buf[g] = buf[g] * (1 - al) + val * al
    else: buf[g] = np.maximum(buf[g], al * val)


def brush():
    n = 1024
    r = np.full((n, n), .45, np.float32)
    for i in range(900):
        big = 1 - i / 900
        stroke(r, R.random(), R.random(), R.uniform(.22, .6), R.uniform(.012, .022) + .04 * big * R.random(),
               R.normal(0, .12), R.normal(0, .02), R.random() ** 1.0, "over", .35, .55)
    g = np.zeros((n, n), np.float32)
    for i in range(34):
        stroke(g, R.random(), R.random(), R.uniform(.18, .5), R.uniform(.004, .013), R.normal(0, .14), R.normal(0, .03), R.uniform(.6, 1), "max", 0, .35)
    b = np.zeros((n, n), np.float32)
    for i in range(30):
        stroke(b, R.random(), R.random(), R.uniform(.22, .55), R.uniform(.018, .05), R.normal(0, .16), R.normal(0, .045), R.uniform(.7, 1), "max", .05, .6)
    save("T_AB_Brush", equalize(r), g, b)


def streak():
    """u = along (head at u=1), v = across. R body, G fine hairs, B soft glow."""
    w, h = 1024, 256
    u, v = np.meshgrid(np.linspace(0, 1, w), np.linspace(-1, 1, h))
    env = sm(0, .75, u) * sm(1, .93, u)
    body = np.zeros((h, w), np.float32); fine = body.copy()
    for i in range(46):
        c0 = R.normal(0, .26); cv = R.normal(0, .18); a0 = R.uniform(0, .5); a1 = R.uniform(.6, 1)
        c = (c0 + cv * np.sin(u * 3.1 + R.random() * 3)) * (1 - .75 * u ** 3)
        wd = R.uniform(.01, .07) * (1 if i % 2 else .35)
        l = np.exp(-((v - c) / wd) ** 2) * sm(a0, a0 + .25, u) * sm(a1, a1 - .2, u) * R.uniform(.35, 1)
        if i % 2: body = 1 - (1 - body) * (1 - l * .8)
        else: fine = np.maximum(fine, l)
    body = body * env + np.exp(-(v / (.02 + .16 * env)) ** 2) * env * .55
    soft = np.exp(-(v / (.1 + .35 * env)) ** 2) * env
    edge = sm(1, .8, np.abs(v))
    save("T_AB_Streak", body * edge, fine * edge, soft * edge)


def noise():
    save("T_AB_Noise", *[equalize(GT.periodic_fbm(512, 6, .55, s, 4)) for s in (3, 9, 21)])


def lathe(name, rad, height, v_rows=26, seg=56, lump=0., wob=0., turns=1.2):
    """Twisted lumpy column so the silhouette is irregular while it spins. rad(t) and height in 'ground radius = 50'."""
    m = GM.Mesh(); ids = []
    for j in range(v_rows + 1):
        t = j / v_rows; row = []
        for i in range(seg + 1):
            a = i / seg * 2 * math.pi; tw = turns * 2 * math.pi * t
            r = rad(t) * (1 + lump * (.6 * math.sin(2 * a - tw) + .4 * math.sin(3 * a - 1.7 * tw + 1)))
            x = r * math.cos(a) + wob * math.cos(tw) * t; y = r * math.sin(a) + wob * math.sin(tw) * t
            row.append(m.vert((x, y, t * height), (i / seg, t), (math.cos(a), math.sin(a), 0)))
        ids.append(row)
    for j in range(v_rows):
        for i in range(seg):
            a, b, c, d = ids[j][i], ids[j][i + 1], ids[j + 1][i + 1], ids[j + 1][i]
            m.tri(a, b, c); m.tri(a, c, d)
    m.write(name)


def annulus(name, r0, r1, seg=64, rows=6, bowl=0.):
    m = GM.Mesh(); ids = []
    for j in range(rows + 1):
        t = j / rows; r = r0 + (r1 - r0) * t
        ids.append([m.vert((r * math.cos(i / seg * 2 * math.pi), r * math.sin(i / seg * 2 * math.pi), bowl * t * t), (i / seg, t), (0, 0, 1)) for i in range(seg + 1)])
    for j in range(rows):
        for i in range(seg):
            a, b, c, d = ids[j][i], ids[j][i + 1], ids[j + 1][i + 1], ids[j + 1][i]
            m.tri(a, b, c); m.tri(a, c, d)
    m.write(name)


def arc(name, span, rise, width, r0=50, r1=50, seg=48, lean=0.):
    """Strip sweeping round Z, radius 50: u along, v across. lean 0 = vertical strip, 1 = flat strip."""
    m = GM.Mesh(); ids = []
    for i in range(seg + 1):
        t = i / seg; a = -t * span; r = r0 + (r1 - r0) * t; row = []
        for k in range(3):
            o = (k - 1) * width
            rr = r + o * lean; z = rise * t + o * (1 - lean)
            row.append(m.vert((rr * math.cos(a), rr * math.sin(a), z), (t, k / 2), (math.cos(a), math.sin(a), 0)))
        ids.append(row)
    for i in range(seg):
        for k in range(2):
            a, b, c, d = ids[i][k], ids[i + 1][k], ids[i + 1][k + 1], ids[i][k + 1]
            m.tri(a, b, c); m.tri(a, c, d)
    m.write(name)


def slab(name, seed):
    r = np.random.default_rng(seed); m = GM.Mesh(); n = int(r.integers(5, 8))
    an = np.sort((np.arange(n) + r.uniform(-.3, .3, n)) / n * 2 * math.pi)
    rad = r.uniform(30, 52, n)
    top = [(rad[i] * .9 * math.cos(an[i]), rad[i] * .62 * math.sin(an[i]), 5 + r.uniform(-2, 2)) for i in range(n)]
    bot = [(p[0] * 1.08, p[1] * 1.08, -7 + r.uniform(-2, 1)) for p in top]
    def face(ps):
        u = np.subtract(ps[1], ps[0]); w = np.subtract(ps[2], ps[0]); nn = np.cross(u, w); cen = np.mean(ps, 0)
        if np.dot(nn, cen) < 0: ps = ps[::-1]; nn = -nn
        ii = [m.vert(tuple(p), (.5 + p[0] / 100, .5 + (p[1] + p[2] * 2) / 100), tuple(nn)) for p in ps]
        # wound clockwise: the Y mirror in GM.Mesh.write flips handedness (open slabs showed only their inner walls)
        for k in range(1, len(ii) - 1): m.tri(ii[0], ii[k + 1], ii[k])
    c = (0, 0, 7)
    for i in range(n):
        k = (i + 1) % n
        face([c, top[i], top[k]]); face([top[i], bot[i], bot[k], top[k]])
        face([(0, 0, -9), bot[k], bot[i]])          # closed underside
    m.write(name)


if __name__ == "__main__":
    if "--mesh" not in sys.argv: brush(); streak(); noise()
    # ground radius 50 == User.Radius. Column ~2.3 x radius tall.
    flare = lambda t, w, f, top: w + f * math.exp(-t * 9) + top * t ** 1.6
    lathe("SM_AB_ColBig", lambda t: flare(t, 23, 11, 12), 122, lump=.13, wob=3)
    lathe("SM_AB_ColSmall", lambda t: flare(t, 15, 9, 8), 112, lump=.16, wob=3, turns=1.6)
    lathe("SM_AB_Skirt", lambda t: 26 + 20 * (1 - t) ** 2, 30, v_rows=10, lump=.10)
    annulus("SM_AB_Disc", 6, 62)
    arc("SM_AB_Arc", math.radians(215), 16, 7)
    arc("SM_AB_ArcFlat", math.radians(250), 5, 8, r0=58, r1=40, lean=.75)
    arc("SM_AB_Helix", math.radians(760), 108, 4.2, r0=44, r1=50, seg=110)
    for k in range(3): slab(f"SM_AB_Slab{k+1}", 40 + k)
    print(sorted(os.listdir(GM.OUT)), os.listdir(TX))
