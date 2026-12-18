"""Original textures + meshes for NS_ThunderSurge (system Python)."""
import math, os, random, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from texlib import *
import gen_meshes as GM
TEX, MSH = os.path.join(HERE, "textures"), os.path.join(HERE, "meshes")
os.makedirs(MSH, exist_ok=True)
GM.OUT = MSH
PI2 = 2 * math.pi


def jag(p0, p1, rough, R, depth=6):
    """Midpoint displacement with a hard, kinked character."""
    pts = [p0, p1]
    L = math.hypot(p1[0] - p0[0], p1[1] - p0[1])
    d = rough * L
    for _ in range(depth):
        out = [pts[0]]
        for a, b in zip(pts, pts[1:]):
            nx, ny = -(b[1] - a[1]), b[0] - a[0]
            l = math.hypot(nx, ny) + 1e-9
            k = R.choice([-1, 1]) * R.uniform(.35, 1) * d
            t = R.uniform(.35, .65)
            out += [(a[0] + (b[0] - a[0]) * t + nx / l * k, a[1] + (b[1] - a[1]) * t + ny / l * k), b]
        pts = out
        d *= .52
    return pts


def glowpack(core, W, H, s=(2, 7, 22), k=(1.3, .95, .75)):
    """core line -> R halo body, G hot core."""
    r = np.zeros_like(core)
    for a, b in zip(s, k):
        g = blur(core, a)
        r += b * g / (np.percentile(g[core > .5], 60) + 1e-4 if (core > .5).any() else 1) * (1.0 if a < 3 else .55 if a < 10 else .28)
    return np.clip(r, 0, 1), np.clip(blur(core, .7) * 1.15, 0, 1)


def frame_fade(w, h, e=.06):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    x, y = (x + .5) / w, (y + .5) / h
    return smooth(0, e * h / w if h > w else e, np.minimum(x, 1 - x)) * smooth(0, e, np.minimum(y, 1 - y))


def bolts():
    """4x2 atlas, 256x512 cells: forked bolts, root at the bottom, thin tips at the top."""
    W, H = 256, 512
    rows = []
    n = 0
    for j in range(2):
        row = []
        for i in range(4):
            R = random.Random(100 + n); n += 1
            c = Canvas(W, H, 3)
            main = jag((.5 + R.uniform(-.05, .05), .97), (.5 + R.uniform(-.18, .18), .05), .085, R)
            N = len(main)
            c.stroke(main, [R.uniform(.8, 1.2) * (6.5 * (1 - q / N) ** .8 + 1.2) for q in range(N)], 1)
            for b in range(R.randint(4, 6)):
                q = int(N * R.uniform(.12, .8))
                px, py = main[q]
                sd = 1 if b % 2 else -1
                l = R.uniform(.12, .34) * (1 - q / N * .4)
                a = sd * R.uniform(.5, 1.0)
                e = (min(max(px + math.sin(a) * l * 2.0 * .6, .06), .94), py - math.cos(a) * l)
                br = jag((px, py), e, .11, R, 5)
                M = len(br)
                c.stroke(br, [3.4 * (1 - t / M) ** .8 + .6 for t in range(M)], 1)
                if R.random() < .7:
                    bx, by = br[M // 2]
                    tw = jag((bx, by), (min(max(bx + sd * R.uniform(-.1, .2), .06), .94), by - R.uniform(.05, .14)), .13, R, 4)
                    c.stroke(tw, [1.9 * (1 - t / len(tw)) + .4 for t in range(len(tw))], 1)
            core = c.arr()
            r, g = glowpack(core, W, H)
            f = frame_fade(W, H, .03)
            nz = noise(512, 60 + n, 12)[:, :256]
            row.append(np.stack([r * f, g * f, nz], -1))
        rows.append(np.concatenate(row, 1))
    m = np.concatenate(rows, 0)
    save(TEX, "T_ThuBolts", m[..., 0], m[..., 1], m[..., 2])


def arcs():
    """4x4 atlas: small crackles - curled, broken arcs."""
    S = 256
    rows, n = [], 0
    for j in range(4):
        row = []
        for i in range(4):
            R = random.Random(300 + n); n += 1
            c = Canvas(S, S, 3)
            a0 = R.uniform(0, PI2)
            rad = R.uniform(.24, .36)
            span = R.uniform(1.6, 3.6)
            K = 4
            an = [(.5 + math.cos(a0 + span * q / K) * rad * R.uniform(.75, 1.2), .5 + math.sin(a0 + span * q / K) * rad * R.uniform(.75, 1.2)) for q in range(K + 1)]
            P = []
            for q in range(K):
                P += jag(an[q], an[q + 1], .2, R, 4)[:-1]
            N = len(P)
            c.stroke(P, [4.2 * math.sin(math.pi * (t + .5) / N) ** .7 + .4 for t in range(N)], 1)
            for b in range(3):
                q = R.randrange(4, N - 4)
                a = R.uniform(0, PI2)
                l = R.uniform(.08, .2)
                br = jag(P[q], (P[q][0] + math.cos(a) * l, P[q][1] + math.sin(a) * l), .2, R, 4)
                c.stroke(br, [2.2 * (1 - t / len(br)) + .4 for t in range(len(br))], 1)
            r, g = glowpack(c.arr(), S, S, (1.5, 5, 14))
            f = frame_fade(S, S, .08)
            row.append(np.stack([r * f, g * f, noise(S, 400 + n, 8)], -1))
        rows.append(np.concatenate(row, 1))
    m = np.concatenate(rows, 0)
    save(TEX, "T_ThuArcs", m[..., 0], m[..., 1], m[..., 2])


def shell():
    """Orb shell: translucent dark sphere body, bright swirling rim strands, hollow middle."""
    n = 512
    x, y, r, a = grid(n)
    nz, n2 = noise(n, 70, 5), noise(n, 71, 8)
    u = (a / PI2 + .5) * n
    rw = r + (sample_wrap(nz, u * 1.0, r * 80) - .5) * .10
    inside = smooth(.93, .82, rw)
    swirl = sample_wrap(n2, u * 1.0 + rw * 260, rw * 420)
    rim = smooth(.45, .86, rw) ** 1.6
    strands = smooth(.50, .85, swirl) * smooth(.40, .80, rw)
    body = inside * (.20 + .55 * rim + .7 * strands)
    hot = inside * (smooth(.72, .95, swirl) * smooth(.62, .85, rw) * .8 + np.exp(-((rw - .83) / .018) ** 2) * smooth(.4, .75, nz) * .9)
    save(TEX, "T_ThuShell", body, hot, np.clip(.6 * n2 + .4 * (1 - r), 0, 1))


def orbrings():
    """Thin concentric broken rings with beads."""
    n = 512
    x, y, r, a = grid(n)
    body = np.zeros((n, n), np.float32); hot = body.copy()
    R = np.random.default_rng(5)
    for rad, w, seg in [(.30, .010, 3), (.40, .006, 5), (.58, .012, 2), (.66, .005, 7), (.90, .009, 4)]:
        ph = R.random() * PI2
        g = np.clip(.5 + .5 * np.sin(a * seg + ph) * 1.6 + R.uniform(-.1, .2), 0, 1)
        rr = rad + .012 * np.sin(a * 2 + ph)
        hot += np.exp(-((r - rr) / w) ** 2) * g * .8
        body += np.exp(-np.abs(r - rr) / (w * 4)) * g * .6
        for q in range(seg):
            t = R.random() * PI2
            d = np.hypot(x - math.cos(t) * rad, y - math.sin(t) * rad)
            hot += np.exp(-(d / .018) ** 2) * .7
    f = smooth(1, .93, r)
    save(TEX, "T_ThuRings", body * f, hot * f, noise(n, 72, 10))


def comet():
    """Plane texture: orbiting comet - bright head, long tapered brushy tail along a 200 degree arc."""
    n = 512
    x, y, r, a = grid(n)
    t = (a / PI2) % 1.0          # 0 at +x, grows clockwise
    t = t / .62
    nz = sample_wrap(noise(n, 73, 6), t * 90, r * n * 1.6)
    on = (t < 1)
    w = .012 + .060 * np.clip(1 - t, 0, 1) ** 1.6
    d = (r - .80 - .05 * t) / w
    streak = np.exp(-d * d) * np.clip(1 - t, 0, 1) ** 1.1 * (.35 + .9 * nz) * on
    hd = np.hypot(x - .80, (y - .02))
    head = np.exp(-(hd / .05) ** 2)
    front = np.exp(-(d / 1.0) ** 2) * np.exp(-((t - 1 / .62) * 22) ** 2)
    body = np.clip(streak * 1.1 + head + front * .3, 0, 1) * smooth(1, .95, r)
    hot = np.clip(np.exp(-(d / .4) ** 2) * np.clip(1 - t * 1.5, 0, 1) ** 1.5 * on + np.exp(-(hd / .03) ** 2), 0, 1)
    save(TEX, "T_ThuComet", body, hot, np.clip(.5 * nz + .5 * (1 - np.clip(t, 0, 1)), 0, 1))


def glyph():
    """Detailed storm seal: double rim, rune band, forked-bolt spokes, inner star polygon."""
    n = 1024
    c = Canvas(n, n, 2)
    R = random.Random(9)
    P = lambda rad, a: (.5 + math.cos(a) * rad * .5, .5 + math.sin(a) * rad * .5)

    def ring(rad, w, a0=0., a1=PI2, v=1.):
        k = max(12, int(120 * (a1 - a0) / PI2))
        c.stroke([P(rad, a0 + (a1 - a0) * i / k) for i in range(k + 1)], [w] * (k + 1), v)
    ring(.93, 2.6); ring(.885, 1.3, v=.8); ring(.70, 1.8); ring(.675, 1.1, v=.7); ring(.36, 1.8); ring(.33, 1.1, v=.8)
    # rune band: angular strokes in 24 slots
    for k in range(24):
        a = k / 24 * PI2
        if k % 6 == 0:      # diamond node
            for q in (.085, .045):
                c.stroke([P(.79 + q, a), P(.79, a + q * 1.15), P(.79 - q, a), P(.79, a - q * 1.15), P(.79 + q, a)], [1.5] * 5, 1)
            continue
        g = [(R.choice([.73, .79, .85]), R.uniform(-.055, .055)) for _ in range(4)]
        g[0] = (.735, g[0][1]); g[-1] = (.85, g[-1][1])
        c.stroke([P(q[0], a + q[1]) for q in g], [1.6] * 4, .95)
        if k % 2:
            m = R.uniform(.77, .82)
            c.stroke([P(m, a - .05), P(m, a + .05)], [1.4, 1.4], .9)
        c.stroke([P(.72, a + PI2 / 48), P(.75, a + PI2 / 48)], [1.1, 1.1], .6)
    # outer flame-teeth
    for k in range(48):
        a = k / 48 * PI2
        c.stroke([P(.935, a - .022), P(.985 if k % 4 == 0 else .957, a), P(.935, a + .022)], [1.1, 1, 1.1], .8)
    # star polygon {9/4} and bolt spokes
    for k in range(9):
        c.stroke([P(.67, k * PI2 / 9), P(.67, (k + 4) * PI2 / 9)], [1.1, 1.1], .65)
    for k in range(6):
        a = k / 6 * PI2 + .2
        z = [(.36, 0), (.46, .10), (.50, -.06), (.60, .07), (.63, -.04), (.70, 0)]
        c.stroke([P(q, a + o) for q, o in z], [2.2, 2, 2.4, 1.6, 1.6, 1], 1)
    for k in range(3):
        c.stroke([P(.33, k * PI2 / 3), P(.33, (k + 1) * PI2 / 3)], [1.3] * 2, 1)
        c.stroke([P(.33, k * PI2 / 3 + PI2 / 6), P(.33, (k + 1) * PI2 / 3 + PI2 / 6)], [1.3] * 2, 1)
    ring(.13, 1.5); ring(.10, 1)
    core = c.arr()
    x, y, r, a = grid(n)
    nz, fine = noise(n, 80, 6), noise(n, 81, 20)
    halo = blur(core, 3) * 1.1 + blur(core, 12) * 0.7
    # energy haze hugging the rim
    haze = np.exp(-((r - .92) / .03) ** 2) * (.2 + .4 * nz) + smooth(.95, .4, r) * .08 * nz
    body = np.clip(core * .8 + halo * .75 + haze * .8, 0, 1) * smooth(1, .965, r)
    hot = core * (.35 + .75 * smooth(.35, .7, nz)) + np.exp(-((r - .93) / .005) ** 2) * .5
    save(TEX, "T_ThuGlyph", body, hot * smooth(1, .97, r), np.clip(.55 * fine + .45 * nz, 0, 1))


def darkburst():
    """Ragged ink blast: R density, G lit rim, B erosion (centre opens first)."""
    n = 512
    x, y, r, a = grid(n)
    nz, n2 = noise(n, 90, 6), noise(n, 91, 14)
    u = (a / PI2 + .5) * n
    spike = sample_wrap(n2, u * 2, r * 40)
    e = r * (.75 + .45 * spike) + (nz - .5) * .25
    d = smooth(.88, .55, e)
    body = d * (.55 + .5 * nz)
    hot = d * smooth(.45, .86, e) * smooth(.35, .7, n2) * .7
    save(TEX, "T_ThuInk", body, hot, np.clip(.45 * nz + .55 * r, 0, 1))


def streak():
    """Tapered streak: hot head at the top of the cell, long tail."""
    n = 256
    x, y, r, a = grid(n)
    t = (y + 1) / 2
    w = .03 + .20 * np.clip(1 - t, 0, 1) ** .7 * smooth(0, .12, t)
    core = np.exp(-(x / w) ** 2) * np.clip(1 - t, 0, 1) ** 1.1 * smooth(0, .06, t)
    halo = np.exp(-np.abs(x) / (w * 2.2)) * np.clip(1 - t, 0, 1) ** 1.2 * smooth(0, .1, t) * smooth(1, .6, np.abs(x))
    save(TEX, "T_ThuStreak", np.clip(core * .8 + halo * .5, 0, 1), np.exp(-(x / (w * .45)) ** 2) * np.clip(1 - t * 1.3, 0, 1) ** 1.3 * smooth(0, .08, t))


def smokes():
    n = 512
    rows = []
    for j in range(2):
        row = []
        for i in range(2):
            s = 140 + j * 2 + i
            x, y, r, a = grid(n)
            d = warp(noise(n, s, 5, .58), noise(n, s + 10, 6), noise(n, s + 20, 6), 120)
            sh = smooth(.92, .2, r * (.62 + .75 * d))
            dens = sh * (.3 + .8 * d)
            up = np.roll(blur(dens, 8), 20, 0)
            row.append(np.stack([dens, np.clip(.35 + (dens - up) * 3, 0, 1) * dens, np.clip(d * .75 + .25 * (1 - r), 0, 1)], -1))
        rows.append(np.concatenate(row, 1))
    m = np.concatenate(rows, 0)
    save(TEX, "T_ThuSmoke", m[..., 0], m[..., 1], m[..., 2])


def spike_mesh():
    """Flat-ish jagged blade shards (tetra slivers): uv like the ice crystals so M_Crystal facets work."""
    for k in range(3):
        R = random.Random(50 + k)
        m = GM.Mesh()
        L, w = 100, [16, 24, 11][k]
        ring = [(-w * R.uniform(.6, 1), 0, L * .18), (0, 4.5, L * .30), (w * R.uniform(.6, 1), 0, L * R.uniform(.3, .5)), (0, -4.5, L * .34)]
        T, B = (R.uniform(-.2, .5) * w, 0, L), (R.uniform(-.4, .4) * w, 0, 0)
        for i in range(4):
            a, b = ring[i], ring[(i + 1) % 4]
            for tip, vt in ((T, 1.), (B, 0.)):
                u = [b[q] - a[q] for q in range(3)]; t = [tip[q] - a[q] for q in range(3)]
                nn = (u[1] * t[2] - u[2] * t[1], u[2] * t[0] - u[0] * t[2], u[0] * t[1] - u[1] * t[0])
                if sum(nn[q] * ((a[q] + b[q] + tip[q]) / 3 - (0, 0, 35)[q]) for q in range(3)) < 0:
                    nn = tuple(-q for q in nn)
                ids = [m.vert(p, (i + .002 + .996 * uu, vv), nn) for p, uu, vv in ((a, 0, a[2] / L), (b, 1, b[2] / L), (tip, .5, vt))]
                m.tri(*ids)
        m.write(f"SM_ThuShard{k + 1}")


if __name__ == "__main__":
    for f in (bolts, arcs, shell, orbrings, comet, glyph, darkburst, streak, smokes, spike_mesh):
        f(); print(f.__name__)
