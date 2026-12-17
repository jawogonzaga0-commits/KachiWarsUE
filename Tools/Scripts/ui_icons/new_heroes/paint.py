"""Small numpy + PIL painting kit for the skill icons. Coordinates: x right, y down, -1..1 over the icon."""
import math, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

S = 768
YY, XX = np.mgrid[0:S, 0:S].astype(np.float32)
XX, YY = (XX + .5) * 2 / S - 1, (YY + .5) * 2 / S - 1
SPR = os.environ.get("KW_SPR", "")


def C(h):
    return np.array([int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)], np.float32)


def mix(a, b, t):
    return a * (1 - t) + b * t


class Pal:
    """deep, mid, hi, core ramp around one colour."""
    def __init__(s, c, deep=None, hi=None, core=None):
        s.c = C(c)
        s.deep = C(deep) if deep else s.c * .35
        s.hi = C(hi) if hi else mix(s.c, np.ones(3, np.float32), .45)
        s.core = C(core) if core else mix(s.hi, np.ones(3, np.float32), .75)

    def ramp(s, v):
        v = np.clip(v, 0, 1)[..., None]
        st = [s.deep, s.c, s.hi, s.core]
        x = v * 3
        out = st[0] + (st[1] - st[0]) * np.clip(x, 0, 1)
        out = out + (st[2] - st[1]) * np.clip(x - 1, 0, 1)
        return out + (st[3] - st[2]) * np.clip(x - 2, 0, 1)


FIRE = Pal("FF6A00", "8A1500", "FFB52E", "FFF6C8")
EARTH = Pal("2A3140", "0B1018", "566074", "8F9BB0")
GOLD = Pal("E0A526", "6B3E06", "FFD873", "FFF8DC")
STEEL = Pal("8C9BB2", "2A3346", "CBD6E6", "FFFFFF")


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def _conv(a, k, ax):
    r = len(k) // 2
    p = np.pad(a, [(r, r) if i == ax else (0, 0) for i in range(a.ndim)], mode="edge")
    out = 0
    for i, w in enumerate(k):
        sl = [slice(None)] * a.ndim
        sl[ax] = slice(i, i + a.shape[ax])
        out = out + p[tuple(sl)] * w
    return out


def blur(a, sig):
    """Gaussian blur, sig in icon units (1 = half the icon)."""
    px = sig * S / 2
    if px < .4:
        return a
    f = 1
    while px / f > 3 and f < 32:
        f *= 2
    n = S // f
    b = a.reshape(n, f, n, f, *a.shape[2:]).mean((1, 3)) if f > 1 else a
    s = px / f
    r = max(1, int(s * 2.6 + .5))
    k = np.exp(-.5 * (np.arange(-r, r + 1) / s) ** 2)
    k = (k / k.sum()).astype(np.float32)
    b = _conv(_conv(b.astype(np.float32), k, 0), k, 1)
    return resize(b, S) if f > 1 else b


def resize(b, n):
    if b.ndim == 2:
        return np.asarray(Image.fromarray(b.astype(np.float32), "F").resize((n, n), Image.BICUBIC))
    return np.stack([resize(b[..., i], n) for i in range(b.shape[2])], -1)


def noise(rng, freq, octv=4, sx=1.0, sy=1.0):
    out, amp, tot = 0, 1.0, 0
    for o in range(octv):
        nx, ny = max(2, int(freq * sx * 2 ** o)) + 3, max(2, int(freq * sy * 2 ** o)) + 3
        g = rng.random((ny, nx)).astype(np.float32)
        out = out + amp * np.asarray(Image.fromarray(g, "F").resize((S, S), Image.BICUBIC))
        tot += amp
        amp *= .5
    return np.clip(out / tot, 0, 1)


def px(p):
    return [((x + 1) * S / 2, (y + 1) * S / 2) for x, y in p]


def poly(*shapes):
    im = Image.new("L", (S, S))
    d = ImageDraw.Draw(im)
    for p in shapes:
        if len(p) > 2:
            d.polygon(px(p), fill=255)
    return np.asarray(im, np.float32) / 255


def ribbon(items):
    """items: [(points Nx2, widths N)] -> mask, round joints."""
    im = Image.new("L", (S, S))
    d = ImageDraw.Draw(im)
    for P, W in items:
        P, W = np.asarray(P, float), np.asarray(W, float)
        T = np.gradient(P, axis=0)
        T /= np.linalg.norm(T, axis=1)[:, None] + 1e-9
        N = np.stack([-T[:, 1], T[:, 0]], 1) * W[:, None] / 2
        A, B = px(P + N), px(P - N)
        for i in range(len(P) - 1):
            d.polygon([A[i], A[i + 1], B[i + 1], B[i]], fill=255)
            r = W[i] * S / 4
            if r > 1.5:
                x, y = px([P[i]])[0]
                d.ellipse((x - r, y - r, x + r, y + r), fill=255)
    return np.asarray(im, np.float32) / 255


def bez(*p, n=48):
    """Smooth curve through control points (Catmull-Rom)."""
    p = np.asarray(p, float)
    if len(p) == 2:
        return p[0] + (p[1] - p[0]) * np.linspace(0, 1, n)[:, None]
    q = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    out = []
    m = max(4, n // (len(p) - 1))
    for i in range(len(p) - 1):
        a, b, c, d = q[i:i + 4]
        t = np.linspace(0, 1, m, endpoint=i == len(p) - 2)[:, None]
        out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    return np.vstack(out)


def taper(n, w, a=.0, b=.0, peak=.5):
    """Widths rising from a*w to w at peak and falling to b*w."""
    t = np.linspace(0, 1, n)
    return w * np.where(t < peak, a + (1 - a) * np.sin(np.clip(t / max(peak, 1e-6), 0, 1) * np.pi / 2),
                        b + (1 - b) * np.cos(np.clip((t - peak) / max(1 - peak, 1e-6), 0, 1) * np.pi / 2))


def rot(P, deg, c=(0, 0)):
    P = np.asarray(P, float) - c
    a = math.radians(deg)
    return P @ np.array([[math.cos(a), math.sin(a)], [-math.sin(a), math.cos(a)]]) + c


def xf(P, at=(0, 0), k=1.0, deg=0.0, sx=1.0, sy=1.0):
    return rot(np.asarray(P, float) * [k * sx, k * sy], deg) + at


class Icon:
    def __init__(s, seed, tint, bg=None):
        s.rng = np.random.default_rng(seed)
        s.pal = tint if isinstance(tint, Pal) else Pal(tint)
        base = np.array([9, 21, 36], np.float32) / 255
        r = np.hypot(XX, YY)
        g = np.exp(-(r / .75) ** 2)
        n = noise(s.rng, 3)
        s.im = base[None, None] * (1 + .35 * (n[..., None] - .5)) + s.pal.c * (g * (.10 + .10 * n))[..., None] * (1 if bg is None else bg)

    # --- compositing
    def over(s, m, col, a=1.0):
        m = np.clip(m * a, 0, 1)[..., None]
        s.im = s.im * (1 - m) + (col if np.ndim(col) == 3 else np.asarray(col, np.float32)) * m
        return s

    def add(s, m, col, k=1.0):
        s.im = s.im + (m * k)[..., None] * (col if np.ndim(col) == 3 else np.asarray(col, np.float32))
        return s

    def glow(s, m, col, sig=.06, k=1.0):
        return s.add(blur(m, sig), col, k)

    def dark(s, m, sig=.05, k=.6):
        s.im = s.im * (1 - np.clip(blur(m, sig) * k, 0, 1))[..., None]
        return s

    # --- energy strokes
    def stroke(s, items, pal=None, glow=1.0, core=True, a=1.0, edge=True):
        """Cel shaded energy strokes: coloured body, light inside, white core and a halo."""
        p = pal or s.pal
        items = [(np.asarray(P), np.asarray(W, float)) for P, W in items]
        m = ribbon(items)
        if glow:
            s.glow(m, p.c, .11, .55 * glow).glow(m, p.c, .035, .6 * glow)
        s.over(m, p.c, a)
        if edge:
            s.over(ribbon([(P, W * .68) for P, W in items]), p.hi, a)
        if core:
            s.over(ribbon([(P, W * .34) for P, W in items]), p.core, a)
        return s

    def slash(s, a, b, bend=0.0, w=.1, pal=None, peak=.6, glow=1.0):
        a, b = np.array(a, float), np.array(b, float)
        d = b - a
        mid = (a + b) / 2 + np.array([-d[1], d[0]]) * bend
        P = bez(a, mid, b, n=60)
        return s.stroke([(P, taper(len(P), w, peak=peak))], pal, glow)

    def swoosh(s, c, r, a0, a1, w, pal=None, squash=1.0, tilt=0.0, strands=9, k=1.0, inner=.35, head=1.0):
        """Painterly sword arc from angle a0 to a1 (deg, clockwise on screen), bright at the a1 end and outer edge."""
        p = pal or s.pal
        x, y = XX - c[0], YY - c[1]
        t = math.radians(tilt)
        u, v = x * math.cos(t) + y * math.sin(t), (-x * math.sin(t) + y * math.cos(t)) / squash
        rho = np.hypot(u, v)
        span = a1 - a0
        ang = (np.degrees(np.arctan2(v, u)) - min(a0, a1)) % 360
        q = ang / abs(span)
        if span < 0:
            q = 1 - q
        ok = (q >= 0) & (q <= 1)
        q = np.clip(q, 0, 1)
        ww = w * np.sin(np.clip(q / .8, 0, 1) * np.pi / 2) ** 1.2 * np.clip((1 - q) / .1 * .7 + .05, 0, 1) ** .6
        e = (rho - (r - ww)) / (ww + 1e-4)             # 0 inner edge, 1 outer edge
        g = s.rng.random(strands * 4 + 2)
        st = np.interp(np.clip(e + .12 * np.sin(q * 5), 0, 1) * (len(g) - 1), np.arange(len(g)), g)
        I = np.clip(e, 0, 1) ** 1.3 * (.45 + .65 * q) + (st - .5) * .55
        m = ok * smooth(0, .06, e) * smooth(1.02, .97, e) * smooth(inner * st * .9, inner * st * .9 + .15, e)
        s.glow(m, p.c, .1, .5 * k).over(m, p.ramp(I * 1.15), np.clip(.25 + q * 1.3, 0, 1) * head)
        return s

    # --- flames
    def flames(s, tongues, pal=FIRE, glow=1.0, wob=.16):
        """tongues: [(x, y, angle deg (0 = up, clockwise), length, width)] merged into one cel shaded flame."""
        T = []
        for x, y, a, L, w in tongues:
            d = np.array([math.sin(math.radians(a)), -math.cos(math.radians(a))])
            n = np.array([-d[1], d[0]])
            ph, am = s.rng.random() * 6.28, wob * L * (.5 + s.rng.random())
            t = np.linspace(0, 1, 40)
            P = np.array([x, y]) + d * (t * L)[:, None] + n * (np.sin(t * 4.2 + ph) * am * t)[:, None]
            T.append((P, t, w))
        for P, t, w in list(T):                     # thin side licks and torn-off wisps
            if s.rng.random() < .75:
                i = s.rng.integers(8, 24)
                d = P[i + 3] - P[i]
                d = rot([d / np.linalg.norm(d)], s.rng.choice([-1, 1]) * s.rng.uniform(12, 32))[0]
                L = np.linalg.norm(P[-1] - P[0]) * s.rng.uniform(.35, .65)
                n = np.array([-d[1], d[0]])
                T.append((P[i] + d * (t * L)[:, None] + n * (np.sin(t * 3 + s.rng.random() * 6) * L * .12 * t)[:, None], t, w * .42))
        prof = lambda t: np.clip(1 - t, 0, 1) ** .8 * np.sqrt(np.clip(t * 5 + .10, 0, 1))
        layers = [(1.0, 1.0, p) for p in [pal.deep]] + [(.8, .9, pal.c), (.56, .74, pal.hi), (.3, .52, pal.core)]
        for i, (kw, kl, col) in enumerate(layers):
            m = ribbon([(P[: max(3, int(40 * kl))], w * kw * prof(np.linspace(0, 1, max(3, int(40 * kl))))) for P, t, w in T])
            if i == 0 and glow:
                s.glow(m, pal.c, .16, .55 * glow).glow(m, pal.c, .05, .4 * glow)
            s.over(blur(m, .004), col)
        return s

    def firebase(s, y, x0, x1, n, L, pal=FIRE, w=.2, lean=0):
        r = s.rng
        xs = np.linspace(x0, x1, n)
        mid, half = (x0 + x1) / 2, (x1 - x0) / 2
        return s.flames([(x, y, lean + r.uniform(-14, 14), L * (1 - .45 * abs((x - mid) / half) ** 2) * r.uniform(.65, 1.15), w * r.uniform(.8, 1.2)) for x in xs], pal)

    # --- crystals, rocks, sparks
    def crystal(s, base, tip, w, pal=None, a=1.0, glow=.6, shoulder=.72):
        p = pal or s.pal
        b, t = np.array(base, float), np.array(tip, float)
        d = t - b
        n = np.array([-d[1], d[0]]) / (np.linalg.norm(d) + 1e-9) * w / 2
        sh = b + d * shoulder
        L, R_, M = sh + n, sh - n * .9, sh - n * .12 + d * .02
        bl, br, bm = b + n * .7, b - n * .6, b - n * .1
        m = poly([bl, L, t, R_, br])
        s.glow(m, p.c, .07, glow).over(blur(poly([bl - d * .01 + n * .12, L + n * .16, t + d * .02, R_ - n * .16, br - n * .12]), .002), p.deep * .6, a)
        light = n @ np.array([.6, .8]) < 0
        A, B_ = (p.hi, p.c * .75) if light else (p.c * .75, p.hi)
        s.over(poly([bl, L, M, bm]), A, a).over(poly([bm, M, R_, br]), B_, a)
        s.over(poly([L, t, M]), mix(A, p.core, .55), a).over(poly([M, t, R_]), mix(B_, p.c, .4), a)
        s.over(ribbon([([bm, M, t], [.004, .010, .003])]), p.core, a * .9)
        return s

    def rock(s, c, r, pal=EARTH, lit=None, a=1.0):
        k = s.rng.integers(5, 8)
        an = np.sort(s.rng.random(k) * .6 + np.arange(k)) / k * 2 * np.pi
        P = np.array(c) + np.stack([np.cos(an), np.sin(an)], 1) * (r * s.rng.uniform(.65, 1.1, k))[:, None]
        q = np.array(c) + np.array([-.15, -.2]) * r
        s.over(poly(np.array(c) + (P - c) * 1.15), np.array([.01, .02, .04]), a)
        for i in range(k):
            A, B_ = P[i], P[(i + 1) % k]
            nrm = (A + B_) / 2 - c
            l = np.clip(.5 - (nrm[1] * .8 + nrm[0] * .4) / r * .6, 0, 1)
            col = mix(pal.deep, pal.hi, l)
            if lit is not None:
                col = mix(col, lit, .45 * l)
            s.over(poly([A, B_, q]), col, a)
        return s

    def rocks(s, n, c=(0, 0), r0=.5, r1=.95, size=.05, pal=EARTH, lit=None, a0=0, a1=360):
        for _ in range(n):
            a, r = math.radians(s.rng.uniform(a0, a1)), s.rng.uniform(r0, r1)
            s.rock((c[0] + math.cos(a) * r, c[1] + math.sin(a) * r), size * s.rng.uniform(.4, 1.2), pal, lit)
        return s

    def sparks(s, n, c=(0, 0), r0=.3, r1=1.0, w=.016, L=.12, pal=None, a0=0, a1=360, dirn=None, box=None):
        p = pal or s.pal
        it, dots = [], []
        for _ in range(n):
            if box:
                P = np.array([s.rng.uniform(box[0], box[2]), s.rng.uniform(box[1], box[3])])
                d = np.array([math.cos(math.radians(dirn or 0)), math.sin(math.radians(dirn or 0))])
            else:
                a, r = math.radians(s.rng.uniform(a0, a1)), s.rng.uniform(r0, r1)
                d = np.array([math.cos(a), math.sin(a)])
                P = np.array(c) + d * r
                if dirn is not None:
                    d = np.array([math.cos(math.radians(dirn)), math.sin(math.radians(dirn))])
            l = L * s.rng.uniform(.3, 1.2)
            it.append((bez(P - d * l / 2, P + d * l / 2, n=6), taper(6, w * s.rng.uniform(.6, 1.5), peak=.7)))
        return s.stroke(it, p, .9, core=True)

    def rays(s, c, n, r0, r1, w, pal=None, a=1.0, jit=.4, a0=0, a1=360):
        """Spiky burst."""
        p = pal or s.pal
        sh = []
        for i in range(n):
            an = math.radians(a0 + (a1 - a0) * (i + s.rng.uniform(-jit, jit)) / n)
            d, r = np.array([math.cos(an), math.sin(an)]), r0 + (r1 - r0) * s.rng.uniform(.45, 1)
            nn = np.array([-d[1], d[0]]) * w * s.rng.uniform(.5, 1.3)
            sh.append([np.array(c) + nn, np.array(c) + d * r, np.array(c) - nn])
        m = poly(*sh)
        rr = np.hypot(XX - c[0], YY - c[1]) / r1
        s.glow(m, p.c, .06, .6 * a)
        return s.over(m, p.ramp(1.25 - rr * 1.25), a)

    def ball(s, c, r, pal=None, k=1.0, inner=1.0):
        """Round energy ball with a hot centre."""
        p = pal or s.pal
        d = np.hypot(XX - c[0], YY - c[1]) / r
        s.add(np.exp(-(d * .8) ** 2), p.c, .55 * k)
        return s.over(smooth(1.0, .88, d), p.ramp((1.25 - d * 1.0) * inner))

    def ring(s, c, r, w, pal=None, squash=1.0, tilt=0.0, a=1.0, broken=.0, core=True, gap=None, glow=1.0):
        p = pal or s.pal
        x, y = XX - c[0], YY - c[1]
        t = math.radians(tilt)
        u, v = x * math.cos(t) + y * math.sin(t), -x * math.sin(t) + y * math.cos(t)
        ang = np.arctan2(v / squash, u)
        rr = r * (1 + 0)
        e = np.hypot(u / rr, v / (rr * squash))
        g = np.hypot(u / (rr * rr), v / (rr * squash) ** 2) / np.maximum(e, 1e-5)
        dist = np.abs(e - 1) / np.maximum(g, 1e-5)
        ww = w / 2 * np.ones_like(ang)
        if squash < .75:
            ww = ww * (.55 + .45 * smooth(-1, 1, v / (rr * squash)))
        if broken:
            b = s.rng.random(28)
            ww = ww * smooth(broken - .25, broken + .25, np.interp((ang + np.pi) / (2 * np.pi) * 28, np.arange(29), np.append(b, b[0])))
        if gap:
            q = (np.degrees(ang) - gap[0]) % 360
            ww = ww * (q > (gap[1] - gap[0]) % 360)
        m = smooth(0, .006, ww - dist)
        if glow:
            s.glow(m, p.c, .05, .9 * a * glow)
        s.over(m, p.c, a).over(smooth(0, .006, ww * .66 - dist), p.hi, a)
        return s.over(smooth(0, .005, ww * .3 - dist), p.core, a) if core else s

    def bolt(s, a, b, w=.03, pal=None, j=.16, branch=2):
        items = []

        def rec(a, b, w, j, br):
            P = [np.array(a, float), np.array(b, float)]
            L = np.linalg.norm(P[1] - P[0])
            jj = j * L
            for _ in range(5):
                Q = [P[0]]
                for q0, q1 in zip(P, P[1:]):
                    d = q1 - q0
                    n = np.array([-d[1], d[0]]) / (np.linalg.norm(d) + 1e-9)
                    Q += [(q0 + q1) / 2 + n * s.rng.uniform(-jj, jj), q1]
                P, jj = Q, jj * .5
            P = np.array(P)
            items.append((P, np.linspace(w, w * .25, len(P))))
            for _ in range(br):
                i = s.rng.integers(len(P) // 5, len(P) * 3 // 4)
                d = (P[-1] - P[0]) * s.rng.uniform(.25, .4)
                rec(P[i], P[i] + rot([d], s.rng.choice([-1, 1]) * s.rng.uniform(25, 55))[0], w * .5, j, 0)
        rec(a, b, w, j, branch)
        return s.stroke(items, pal)

    # --- ground
    def ground(s, c=(0, .55), r=.85, squash=.36, pal=None, k=1.0, cells=46, rim=True, heat=1.0):
        """Broken dark floor slab in perspective with glowing cracks."""
        p = pal or s.pal
        x, y = (XX - c[0]) / r, (YY - c[1]) / (r * squash)
        d = np.hypot(x, y) + (noise(s.rng, 5) - .5) * .35
        A = s.rng.random(cells) * 2 * np.pi
        RR = np.sqrt(s.rng.random(cells)) * 1.2
        ds = np.sort(np.stack([np.hypot(x - rr * math.cos(a), y - rr * math.sin(a)) for a, rr in zip(A, RR)]), 0)[:2]
        idx = np.argmin(np.stack([np.hypot(x - rr * math.cos(a), y - rr * math.sin(a)) for a, rr in zip(A, RR)]), 0)
        e = ds[1] - ds[0]
        sh = s.rng.uniform(.6, 1.25, cells)[idx] * (.8 + .4 * noise(s.rng, 18, 3))
        m = smooth(1.0, .9, d)
        base = mix(np.array([.085, .10, .14], np.float32), p.c * .45, .30) * sh[..., None]
        s.over(m, base + p.c * (np.exp(-(d / .45) ** 2) * .5 * heat)[..., None])
        fall = np.clip(1.15 - d, 0, 1)
        cr = smooth(.10 * fall + .015, .0, e) * m
        s.over(cr, p.ramp(fall * 1.1 * heat + .1)).glow(cr * fall, p.c, .04, 1.0 * k * heat)
        return s

    # --- shapes with bevel
    def solid(s, shape, pal=STEEL, outline=.02, lx=-.5, ly=-.8, bevel=.03, tex=0.0, a=1.0, glow=None, flat=.5):
        """Filled shape (mask or polygon) with a soft bevel and dark outline."""
        m = shape if isinstance(shape, np.ndarray) and shape.shape == (S, S) else poly(shape)
        b = blur(m, bevel)
        gy, gx = np.gradient(b)
        g = -(gx * lx + gy * ly) * S * bevel * .9
        if glow is not None:
            s.glow(m, glow, .08, .9)
        if outline:
            s.over(smooth(.02, .5, blur(m, outline * .5)), np.array([.015, .02, .035]), a)
        on = np.argwhere(m > .5)
        if not len(on):
            return s
        (y0, x0), (y1, x1) = on.min(0) * 2 / S - 1, on.max(0) * 2 / S - 1
        h = max(x1 - x0, y1 - y0, .02)
        big = ((XX - (x0 + x1) / 2) * lx + (YY - (y0 + y1) / 2) * ly) / h          # whole form: lit side to shadow side
        brush = rot(np.stack([XX.ravel(), YY.ravel()], 1), 35).reshape(S, S, 2)
        bx, by = brush[..., 0], brush[..., 1]
        g1 = noise(s.rng, 7, 3, 1, 1) - .5
        st = np.sin(by * 60 + g1 * 22 + bx * 5) * np.sin(by * 23 - bx * 9 + g1 * 14)
        I = flat - .09 + g * .9 + big * .55 + (st * .22 + g1 * 1.6) * (.10 + tex * .45)
        s.over(m, pal.ramp(I), a)
        edge = np.clip(m - smooth(.5, 1.0, blur(m, .010)), 0, 1)                     # thin light edge, coloured back light
        s.add(edge * np.clip(g * 3, 0, 1), pal.core, .35 * a)
        return s.add(np.clip(m * (1 - b) * 2, 0, 1) * np.clip(-g * 2.2, 0, 1), s.pal.c, .75 * a)

    def sprite(s, name, at=(0, 0), k=1.0, deg=0.0, flip=False, pal=None, rim=1.0, outline=.018, sat=1.35, gain=1.3, a=1.0, mode="paint",
               tint=None, fade=None, glow=1.0, gamma=.85):
        """Blender render stamped as a painted object. k = size (1 = 2 units wide), deg = counter-clockwise."""
        p = pal or s.pal
        im = Image.open(os.path.join(SPR, name + ".png")).convert("RGBA")
        if flip:
            im = im.transpose(Image.FLIP_TOP_BOTTOM)
        arr = np.asarray(im, np.float32) / 255
        arr[..., :3] *= arr[..., 3:]
        n = int(S * k)
        big = Image.fromarray((arr * 255).astype(np.uint8), "RGBA").resize((n, n), Image.LANCZOS).rotate(deg, Image.BICUBIC, expand=True)
        cv = Image.new("RGBA", (S, S))
        cv.paste(big, (int((at[0] + 1) * S / 2 - big.size[0] / 2), int((at[1] + 1) * S / 2 - big.size[1] / 2)))
        v = np.asarray(cv, np.float32) / 255
        al = v[..., 3]
        col = v[..., :3] / np.maximum(al, .02)[..., None]
        if fade is not None:
            al = al * fade
        if mode == "shade":                         # dark shape, bright rim
            i = blur(al, .02)
            e = np.clip(al - smooth(.45, .98, i), 0, 1)
            lum = col.mean(-1)
            s.glow(al, p.c, .09, .9 * glow)
            return s.over(al, (tint if tint is not None else p.deep * .25) + p.c * (lum * .45)[..., None] + p.hi * (e * 1.1 * rim)[..., None], a)
        if mode == "ghost":
            s.glow(al, p.c, .05, .5 * a * glow)
            return s.over(al, p.ramp(col.mean(-1) * 1.5 + .1), a)
        # painted look: smooth small detail, push contrast and saturation
        sm = col * al[..., None]
        sm = np.asarray(Image.fromarray((np.clip(sm, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.MedianFilter(5)), np.float32) / 255
        sm = sm / np.maximum(al, .05)[..., None]
        sm = sm + .9 * (sm - blur(sm, .03))
        lum = sm.mean(-1, keepdims=True)
        sm = np.clip(lum + (sm - lum) * sat, 0, 1) ** gamma * gain
        sm = np.clip(sm, 0, 1.15)
        if tint is not None:
            sm = sm * tint
        if rim:
            s.glow(al, p.c, .10, .75 * rim).glow(al, p.hi, .025, .9 * rim)
        s.over(smooth(.03, .5, blur(al, outline * .5)), p.deep * .22, a)
        e = np.clip(al - smooth(.4, .95, blur(al, .012)), 0, 1)
        return s.over(al, sm + p.hi * (e * .55 * rim)[..., None], a)

    def save(s, path, vign=.2):
        im = s.im
        b = np.clip(im - .75, 0, 1.5)
        im = im + blur(b, .035) * .5 + blur(b, .12) * .35
        r = np.maximum(np.abs(XX), np.abs(YY))
        im = im * (1 - vign * smooth(.72, 1.05, np.hypot(XX, YY) * .85))[..., None]
        im = np.clip(im, 0, None) ** 1.14 * .95                    # same exposure as the first 12 heroes
        im = np.where(im > .8, .8 + .2 * np.tanh((im - .8) / .2 * .8), im)
        out = Image.fromarray((np.clip(im, 0, 1) * 255 + .5).astype(np.uint8)).resize((256, 256), Image.LANCZOS)
        out.filter(ImageFilter.UnsharpMask(1.2, 60, 2)).convert("RGBA").save(path)
