"""Original textures + meshes for NS_BlizzardBurst (system Python)."""
import math, os, random, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from texlib import *
import gen_meshes as GM
TEX, MSH = os.path.join(HERE, "textures"), os.path.join(HERE, "meshes")
os.makedirs(MSH, exist_ok=True)
GM.OUT = MSH


def frost():
    n = 1024
    x, y, r, a = grid(n)
    wx, wy = noise(n, 1, 3), noise(n, 2, 3)
    # painted streaks: noise stretched along a slowly turning direction, then domain warped
    st = np.zeros((n, n), np.float32)
    Y, X = np.mgrid[0:n, 0:n].astype(np.float32)
    nz = noise(n, 3, 8, 0.6)
    for k, (ang, w) in enumerate([(0.25, 1.0), (1.2, .7), (2.3, .7)]):
        c, s = math.cos(ang), math.sin(ang)
        U, V = X * c + Y * s, -X * s + Y * c
        l = sample_wrap(nz, U * 0.9 + (wx - .5) * 300 + k * 177, V * 4.6 + (wy - .5) * 300)
        sel = smooth(.35, .65, noise(n, 10 + k, 4))
        st = np.maximum(st, smooth(.50, .9, l) * w * (0.35 + 0.65 * sel))
    # ice plates: cracked cells with bright edges
    f1, f2, cid = worley(n, 70, 5)
    ff1, ff2, cid2 = worley(n, 420, 6)
    px, py = (wx - .5) * 90, (wy - .5) * 90
    e1 = sample_wrap(np.exp(-(f2 - f1) / 0.0045), X + px, Y + py)
    e2 = sample_wrap(np.exp(-(ff2 - ff1) / 0.0022), X + px, Y + py)
    tone = sample_wrap(np.random.default_rng(3).random(70)[cid].astype(np.float32), X + px, Y + py)
    cloud = noise(n, 8, 5)
    rim = r * (0.80 + 0.42 * noise(n, 9, 10)) + 0.10 * np.abs(np.sin(a * 7 + wx * 9)) * r
    fall = smooth(1.0, 0.45, rim)
    body = fall * (0.18 + 0.42 * cloud * (0.6 + .6 * tone) + 0.65 * st + 0.22 * e1 * cloud + .12 * e2 * cloud)
    # torn outer strokes
    body *= 0.45 + 0.55 * smooth(.2, .5, cloud + (1 - rim) * 0.7)
    fine = np.maximum(sample_wrap(nz, X * 1.3 + (wx - .5) * 340, Y * 8 + (wy - .5) * 340),
                      sample_wrap(nz, (X - Y) * 1.2 + (wy - .5) * 340, (X + Y) * 6 + (wx - .5) * 340))
    patch = smooth(.35, .75, noise(n, 15, 8))
    hot = fall ** 1.2 * (smooth(.74, .97, fine) * patch * 1.1 + smooth(.8, 1.0, st) * patch * .5 + e1 * patch * .45)
    hot = hot + blur(hot, 5) * .45
    ero = np.clip(0.62 * noise(n, 12, 14) + 0.38 * (1 - r) + .25 * st, 0, 1)
    save(TEX, "T_BlzFrost", body * 1.1, hot, ero)


def burst():
    """Radial frost splash: long tapered ice feathers thrown outward."""
    n = 1024
    c = Canvas(n, n, 2)
    R = random.Random(4)
    fine = Canvas(n, n, 2)
    for k in range(46):
        a = k / 46 * 2 * math.pi + R.uniform(-.07, .07)
        L = R.uniform(.22, .47) * (1.0 if k % 3 else 1.0)
        r0 = R.uniform(.03, .12)
        w = R.uniform(7, 20)
        pts, ws = [], []
        for i in range(12):
            t = i / 11
            aa = a + math.sin(t * 3 + k) * .03
            rr = r0 + (L - r0) * t
            pts.append((.5 + math.cos(aa) * rr, .5 + math.sin(aa) * rr))
            ws.append(w * math.sin(math.pi * min(1, .12 + t * .88)) ** .8 * (1.1 - t) + .3)
        c.stroke(pts, ws, R.uniform(.45, 1))
        fine.stroke(pts, [q * .28 for q in ws], 1.0)
        for j in range(4):     # side barbs
            t = R.uniform(.3, .85)
            rr = r0 + (L - r0) * t
            b = a + R.choice([-1, 1]) * .55
            p0 = (.5 + math.cos(a) * rr, .5 + math.sin(a) * rr)
            l2 = L * .22 * (1 - t * .5)
            fine.stroke([p0, (p0[0] + math.cos(b) * l2, p0[1] + math.sin(b) * l2)], [2.4, .3], .8)
    x, y, r, a = grid(n)
    b = blur(c.arr(), 1.5)
    nz = noise(n, 21, 16)
    b = b * (.4 + .8 * nz) + .35 * np.exp(-r * r * 6) * nz
    save(TEX, "T_BlzBurst", b * smooth(1, .9, r), blur(fine.arr(), .8) * smooth(.95, .3, r), np.clip(.55 * nz + .45 * r, 0, 1))


def wisp():
    """2x1 brush curls (crescent of many thin hairs)."""
    W, H = 512, 512
    cells = []
    for v in range(2):
        R = random.Random(30 + v)
        c = Canvas(W, H, 2)
        hair = np.zeros((H, W), np.float32)
        for k in range(26):
            o = R.gauss(0, 1)
            rad = .34 + o * .022
            a0, a1 = -2.6 + R.uniform(-.2, .5), -.4 + R.uniform(-.7, .25)
            c = Canvas(W, H, 2)
            pts = [(.5 + math.cos(a0 + (a1 - a0) * i / 24) * rad * (1 + .18 * v * i / 24), .62 + math.sin(a0 + (a1 - a0) * i / 24) * rad * (.8 - .25 * v)) for i in range(25)]
            c.stroke(pts, [R.uniform(2, 6) * math.sin(math.pi * (i + .5) / 25) ** 1.2 + .2 for i in range(25)], 1)
            hair += c.arr() * R.uniform(.15, .5)
        cells.append(np.clip(blur(hair, 1.2), 0, 1))
    b = np.concatenate(cells, 1)
    nz = np.concatenate([noise(512, 33, 10), noise(512, 34, 10)], 1)
    save(TEX, "T_BlzWisp", b, b ** 3 * .8, nz)


def needle():
    n = 512
    x, y, r, a = grid(n)
    w = .012 + .11 * np.clip(1 - np.abs(y), 0, 1) ** 1.8
    core = np.clip(1 - np.abs(x) / w, 0, 1) ** 1.5
    halo = np.exp(-np.abs(x) / (w * 2.6)) * np.clip(1 - np.abs(y), 0, 1) ** 1.5 * smooth(1, .6, np.abs(x))
    save(TEX, "T_BlzNeedle", np.clip(core * .7 + halo * .55, 0, 1), core ** 2, np.ones_like(x))


def mist():
    """2x2 soft puffs: R density, G top light, B erosion."""
    n = 512
    rows = []
    for j in range(2):
        row = []
        for i in range(2):
            s = 40 + j * 2 + i
            x, y, r, a = grid(n)
            d = warp(noise(n, s, 4, .5), noise(n, s + 10, 6), noise(n, s + 20, 6), 90)
            sh = smooth(.95, .15, r * (.72 + .6 * d))
            dens = sh * (.35 + .75 * d)
            up = np.roll(blur(dens, 10), 26, 0)
            light = np.clip(.45 + (dens - up) * 2.2, 0, 1) * dens
            row.append(np.stack([dens, light, np.clip(d * .7 + .3 * (1 - r), 0, 1)], -1))
        rows.append(np.concatenate(row, 1))
    m = np.concatenate(rows, 0)
    save(TEX, "T_BlzMist", m[..., 0], m[..., 1], m[..., 2])


def glint():
    n = 128
    x, y, r, a = grid(n)
    s = np.exp(-np.abs(x) / .03) * np.exp(-np.abs(y) / .22) + np.exp(-np.abs(y) / .03) * np.exp(-np.abs(x) / .22)
    m = np.exp(-r * r * 30) + s * .8
    m *= smooth(1, .7, r)
    save(TEX, "T_BlzGlint", np.clip(m + .25 * np.exp(-r * r * 5) * smooth(1, .7, r), 0, 1), np.exp(-r * r * 70))


# ------------------------------------------------------------------ crystals
def cry(m, base, tilt, yaw, h, w, seed, cid, sides=6):
    """Lance-shaped ice crystal: root below ground, waist at ~40 %, long off-centre tip. uv: u = cid%4 + across facet, v = height."""
    R = random.Random(seed)
    th0 = R.uniform(0, 6.28)
    ang = sorted(th0 + (i + R.uniform(-.22, .22)) / sides * 2 * math.pi for i in range(sides))
    flat = R.uniform(.6, .9)
    tip = (R.uniform(-.35, .35) * w, R.uniform(-.35, .35) * w, h)
    zl = [-.12 * h, R.uniform(.30, .42) * h, R.uniform(.62, .70) * h]
    rl = [.62 * w, 1.0 * w, .66 * w]
    ct, st = math.cos(tilt), math.sin(tilt)
    cy, sy = math.cos(yaw), math.sin(yaw)

    def X(p):
        x, y, z = p
        x, z = x * ct + z * st, -x * st + z * ct     # lean along +x
        x, y = x * cy - y * sy, x * sy + y * cy
        return (x + base[0], y + base[1], z + base[2])
    rings = []
    for z, r in zip(zl, rl):
        k = (z / h) ** 2 if z > 0 else 0
        jz = [R.uniform(-.05, .05) * h if z > 0 else 0 for _ in ang]
        rings.append([X((math.cos(a) * r + tip[0] * k, math.sin(a) * r * flat + tip[1] * k, z + j)) for a, j in zip(ang, jz)])
    T = X(tip)
    cen = X((0, 0, h * .4))

    def face(pts, uvs):
        a, b, c = pts[0], pts[1], pts[2]
        u = [b[i] - a[i] for i in range(3)]; q = [c[i] - a[i] for i in range(3)]
        n = (u[1] * q[2] - u[2] * q[1], u[2] * q[0] - u[0] * q[2], u[0] * q[1] - u[1] * q[0])
        fc = [sum(p[i] for p in pts) / len(pts) - cen[i] for i in range(3)]
        flip = sum(n[i] * fc[i] for i in range(3)) < 0
        if flip:
            n = tuple(-v for v in n)
        ids = [m.vert(p, ((cid % 4) + .002 + .996 * uv[0], uv[1]), n) for p, uv in zip(pts, uvs)]
        for i in range(1, len(ids) - 1):
            m.tri(*((ids[0], ids[i + 1], ids[i]) if flip else (ids[0], ids[i], ids[i + 1])))
    for i in range(sides):
        j = (i + 1) % sides
        for k in range(2):
            v0, v1 = max(0, zl[k] / h), zl[k + 1] / h
            face([rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]], [(0, v0), (1, v0), (1, v1), (0, v1)])
        face([rings[2][i], rings[2][j], T], [(0, zl[2] / h), (1, zl[2] / h), (.5, 1)])


def clusters():
    """Authored for radius 100 (Niagara scale = User.Radius / 100)."""
    R = random.Random(77)
    D = math.radians
    m = GM.Mesh()       # centre: one hero spire off-centre + 4 companions
    cry(m, (6, -4, 0), D(7), D(-20), 168, 15, 1, 0)
    cry(m, (-14, 2, 0), D(16), D(170), 112, 13, 2, 1)
    cry(m, (4, 14, 0), D(20), D(80), 92, 12, 3, 2)
    cry(m, (20, -2, 0), D(24), D(8), 118, 11, 4, 3)
    cry(m, (-4, -16, 0), D(19), D(-105), 104, 12, 5, 1)
    m.write("SM_BlzCore")
    m = GM.Mesh()
    for k in range(8):
        a = k / 8 * 2 * math.pi + R.uniform(-.2, .2)
        big = k % 2
        cry(m, (math.cos(a) * 26, math.sin(a) * 26, 0), D(R.uniform(30, 40)), a, (R.uniform(88, 112) if big else R.uniform(58, 74)),
            R.uniform(8.5, 11), 20 + k, k)
    m.write("SM_BlzMid")
    m = GM.Mesh()
    for k in range(17):
        a = k / 17 * 2 * math.pi + R.uniform(-.12, .12)
        rr = R.uniform(36, 52)
        cry(m, (math.cos(a) * rr, math.sin(a) * rr, 0), D(R.uniform(42, 62)), a + R.uniform(-.2, .2), R.uniform(24, 52), R.uniform(4, 7.5), 40 + k, k, 5)
    m.write("SM_BlzOuter")
    m = GM.Mesh()       # hovering spindle, centred, 100 tall
    cry(m, (0, 0, -42), 0, 0, 92, 13, 90, 0)
    m.write("SM_BlzSpindle")
    for k in range(2):
        m = GM.Mesh()
        cry(m, (0, 0, -35), 0, 0, 80, 17 + 8 * k, 95 + k, k + 1, 4 + k)
        m.write(f"SM_BlzChip{k + 1}")


if __name__ == "__main__":
    for f in (frost, burst, wisp, needle, mist, glint, clusters):
        f(); print(f.__name__)
