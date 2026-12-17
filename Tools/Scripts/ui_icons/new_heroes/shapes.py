"""Hand-drawn parts used by several icons."""
import math
import numpy as np
from paint import *


def mirror(P, cx=0.0):
    P = np.asarray(P, float)
    return np.vstack([P, (P * [-1, 1] + [2 * cx, 0])[::-1]])


def circle(c, r, n=48, sy=1.0, a0=0, a1=360):
    t = np.radians(np.linspace(a0, a1, n))
    return np.stack([c[0] + np.cos(t) * r, c[1] + np.sin(t) * r * sy], 1)


def star(c, r, n=5, inner=.42, deg=-90):
    t = np.radians(deg + np.arange(n * 2) * 180 / n)
    rr = np.where(np.arange(n * 2) % 2 == 0, r, r * inner)
    return np.stack([c[0] + np.cos(t) * rr, c[1] + np.sin(t) * rr], 1)


def spot(ic, c, r, col, k=1.0, sy=1.0):
    ic.add(np.exp(-(np.hypot(XX - c[0], (YY - c[1]) / sy) / r) ** 2), col, k)


def faceted_star(ic, c, r, n=5, inner=.42, deg=-90, pal=None, glow=1.0, sq=1.0):
    p = pal or ic.pal
    P = (star((0, 0), r, n, inner, deg)) * [sq, 1] + c
    m = poly(P)
    ic.glow(m, p.c, .13, .7 * glow).glow(m, p.hi, .04, .8 * glow)
    ic.over(poly(np.array(c) + (P - c) * 1.10), p.deep * .5)
    for i in range(2 * n):
        a, b = P[i], P[(i + 1) % (2 * n)]
        ic.over(poly([c, a, b]), mix(p.core if i % 2 == 0 else p.c, p.hi, .35))
    spot(ic, c, r * .3, p.core, .6)


def skull(ic, at, k, pal, eye, deg=0):
    """Front skull."""
    half = [(0, -1), (-.42, -.95), (-.74, -.66), (-.82, -.25), (-.72, .10), (-.60, .22), (-.56, .42), (-.36, .48), (-.34, .86), (-.16, .95), (0, .96)]
    T = lambda P: xf(P, at, k, deg)
    ic.glow(poly(T(mirror(half))), eye, .12, .8)
    ic.solid(T(mirror(bez(*half, n=80))), pal, outline=.03, bevel=.13 * k * 1.5, flat=.50, tex=.35)
    dk = np.array([.03, .01, .02], np.float32)
    for s in (-1, 1):                                             # temples, cheek hollows, brow
        ic.over(blur(poly(T([(s * .84, -.45), (s * .62, -.40), (s * .60, -.02), (s * .84, .05)])), .03), pal.deep, .65)
        ic.over(blur(poly(T([(s * .60, .22), (s * .24, .30), (s * .34, .62), (s * .58, .46)])), .025), pal.deep, .7)
    ic.over(ribbon([(T([(.10, -.94), (.20, -.74), (.12, -.62), (.24, -.46)]), np.array([.05, .035, .03, .01]) * k), (T([(.20, -.74), (.36, -.66)]), np.array([.03, .008]) * k)]), dk)
    for s in (-1, 1):
        ic.over(poly(T(bez((s * .14, -.02), (s * .24, -.24), (s * .52, -.30), (s * .60, -.06), (s * .42, .14), (s * .20, .12), (s * .14, -.02)))), dk)
        c = T([(s * .37, -.05)])[0]
        spot(ic, c, .17 * k, eye, 1.6)
        spot(ic, c, .07 * k, np.ones(3), 1.2)
        ic.over(ribbon([(T([(s * .12, -.22), (s * .62, -.42)]), [.05 * k, .09 * k])]), pal.deep)
    ic.over(poly(T([(0, .10), (-.11, .34), (0, .29), (.11, .34)])), dk)
    for x in (-.26, -.13, 0, .13, .26):
        ic.over(ribbon([(T([(x, .52), (x * .95, .90)]), [.035 * k, .02 * k])]), dk)
    q = T(bez((-.34, .68), (0, .74), (.34, .68)))
    ic.over(ribbon([(q, np.full(len(q), .03 * k))]), dk)


def shield_shape(at=(0, 0), k=1.0):
    return mirror(bez((0, -1), (-.35, -.86), (-.82, -.80), (-.86, -.2), (-.66, .42), (-.30, .82), (0, 1.02), n=70)) * k + at


def dragon_head(ic, at, k, pal, deg=0, sx=1, eye=(1, .95, .5)):
    """Side view, snout to the right."""
    T = lambda P: xf(P, at, k, deg, sx=sx)
    up = [(-.95, .1), (-1.35, -.30), (-.85, -.25), (-1.25, -.78), (-.62, -.48), (-.72, -1.15), (-.26, -.62), (-.05, -.56), (.12, -.66), (.20, -.46), (.55, -.34), (.86, -.36),
          (1.02, -.24), (1.06, -.02), (.94, .04), (.86, .20), (.78, .04), (.58, .06), (.50, .24), (.40, .07), (.16, .10), (-.02, .30)]
    lo = [(-.95, .05), (-.02, .24), (.14, .42), (.30, .36), (.36, .20), (.45, .40), (.62, .42), (.70, .28), (.78, .46), (.86, .56), (.66, .68), (.30, .66), (-.05, .70), (-.25, .98), (-.30, .68), (-.62, .88), (-.62, .58), (-1.05, .62)]
    mouth = poly(T([(-.1, .05), (.9, .0), (.8, .5), (.2, .5)]))
    ic.glow(poly(T(up), T(lo)), pal.c, .12, .9)
    ic.over(mouth, pal.deep * .5).glow(mouth, pal.hi, .05, .8)
    ic.solid(T(lo), pal, bevel=.035, flat=.38, outline=.022)
    ic.solid(T(up), pal, bevel=.045, flat=.50, outline=.022)
    for a, b, c in (((-.5, -.35), (-.1, -.28), (.25, -.36)), ((-.6, -.1), (-.2, -.05), (.1, -.14)), ((.35, -.22), (.6, -.18), (.85, -.24))):
        P = T(bez(a, b, c, n=20))
        ic.over(ribbon([(P, taper(len(P), .035 * k))]), pal.deep)
    for a, b in (((-.75, -.95), (-.40, -.55)), ((-1.1, -.62), (-.62, -.36))):
        ic.over(ribbon([(T(bez(a, b, n=10)), taper(10, .06 * k))]), pal.core)
    e = T([(.02, -.30), (.20, -.38), (.36, -.22), (.18, -.20)])
    ic.over(poly(e), np.array(eye, np.float32)).glow(poly(e), np.array(eye, np.float32), .03, 2.0)
    P = T(bez((.95, .05), (1.25, .25), (1.15, .6), (1.4, .75)))
    Q = T(bez((.85, .1), (1.0, .4), (.75, .75), (.95, 1.0)))
    ic.stroke([(P, taper(len(P), .06 * k, a=.8, peak=.2)), (Q, taper(len(Q), .05 * k, a=.8, peak=.2))], pal, .6)


def chain(ic, P, pal=STEEL, n=10, lit=None):
    """Chain links along a curve."""
    P = np.asarray(P)
    d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
    u = np.linspace(0, d[-1], n)
    pts = np.stack([np.interp(u, d, P[:, i]) for i in (0, 1)], 1)
    for i in range(n - 1):
        e = pts[i + 1] - pts[i]
        a, mid, L = math.degrees(math.atan2(e[1], e[0])), (pts[i] + pts[i + 1]) / 2, np.linalg.norm(e)
        sy = .55 if i % 2 == 0 else .22
        m = poly(xf(circle((0, 0), 1), mid, L * .72, a, sy=sy))
        if i % 2 == 0:
            m = m * (1 - poly(xf(circle((0, 0), 1), mid, L * .42, a, sy=sy * .75)))
        ic.solid(m, pal, outline=.014, bevel=.018, flat=.55, glow=lit)


def feather(ic, at, k, deg, pal, sx=1, dark=True):
    """Feather with the quill at the origin, pointing up."""
    T = lambda P: xf(P, at, k, deg, sx=sx)
    L = bez((0, 0), (-.16, -.25), (-.20, -.6), (-.06, -1.0), n=30)
    R_ = bez((-.06, -1.0), (.14, -.72), (.17, -.35), (0, 0), n=30)
    m = poly(T(np.vstack([L, R_])))
    for y0 in (-.35, -.62):
        m = m * (1 - poly(T([(.22, y0 - .02), (.03, y0 + .14), (.22, y0 + .07)])))
    ic.glow(m, pal.c, .05, .8)
    ic.over(smooth(.05, .5, blur(m, .008)), pal.hi if dark else pal.deep)
    ic.over(m, pal.deep * .55 if dark else pal.c)
    ic.over(poly(T(np.vstack([R_, [(0, 0), (-.06, -1.0)]]))) * m, pal.c * .6 if dark else pal.hi)
    q = T(bez((.02, .16), (0, -.3), (-.05, -.95), n=20))
    ic.over(ribbon([(q, np.linspace(.035 * k, .006 * k, len(q)))]), pal.core)


def crow(ic, at, k, deg, pal, flap=0.0, eye=None, sx=1, rim=1.0):
    """Flying crow, beak to the right, wings raised."""
    T = lambda P: xf(P, at, k, deg, sx=sx)

    def wing_(sc, off, tw):
        A = rot(bez((0, 0), (.16, -.46), (.02, -.80), (-.16, -1.12 - flap), n=40) * sc, tw) + off
        it = [(T(A), np.linspace(.20, .06, len(A)) * k)]
        for i in range(8):
            t = i / 7
            b = A[int(3 + (len(A) - 4) * t)]
            a = math.radians(176 + 76 * t ** 1.3 + tw)
            L = (.62 + .18 * math.sin(math.pi * t)) * sc
            e = b + np.array([math.cos(a), math.sin(a)]) * L
            m = (b + e) / 2 + np.array([-math.sin(a), math.cos(a)]) * -.06
            q = bez(b, m, e, n=14)
            it.append((T(q), np.interp(np.linspace(0, 1, len(q)), [0, .65, 1], [.17, .13, .0]) * sc * k))
        return it

    far, near = wing_(.82, (.26, -.06), 30), wing_(1.0, (.06, -.02), -6)
    body = np.vstack([bez((1.06, .06), (.82, -.06), (.62, -.16), (.42, -.12), (.05, -.12), (-.50, .06), n=60), [(-1.08, .12), (-1.0, .22), (-1.12, .32), (-.92, .36)], bez((-.50, .24), (.0, .24), (.42, .14), (.66, .08), (1.06, .06), n=40)])
    ms = [ribbon(far), poly(T(body)), ribbon(near)]
    al = np.clip(sum(ms), 0, 1)
    ic.glow(al, pal.c, .05, .9 * rim).over(smooth(.05, .5, blur(al, .007)), pal.hi)
    for m, c in zip(ms, (.16, .22, .34)):
        ic.over(smooth(.0, .5, blur(m, .004)), pal.deep * .35).over(m, pal.deep * .45 + pal.c * c * .55)
    ic.over(ribbon([(P[2:], np.full(len(P) - 2, .014 * k)) for P, W in near[1:]]), pal.hi, .55)
    if eye is not None:
        spot(ic, T([(.66, -.06)])[0], .06 * k, eye, 2.2)


def leaf(ic, at, k, deg, pal, glow=.6):
    L = bez((0, 0), (-.22, -.35), (-.16, -.72), (0, -1), n=24)
    R_ = L[::-1] * [-1, 1]
    T = lambda P: xf(P, at, k, deg)
    m = poly(T(np.vstack([L, R_])))
    ic.glow(m, pal.c, .05, glow).over(smooth(.05, .5, blur(m, .006)), pal.deep * .4)
    ic.over(poly(T(L)), pal.c).over(poly(T(R_)), pal.hi)
    ic.over(ribbon([(T([(0, .12), (0, -.9)]), [.04 * k, .01 * k])]), pal.core)


def arrow(ic, a, b, pal, head=.16, w=.03, trail=True, fletch=True, glow=1.0):
    """Arrow flying from a to b."""
    a, b = np.array(a, float), np.array(b, float)
    d = (b - a) / np.linalg.norm(b - a)
    n = np.array([-d[1], d[0]])
    if trail:
        ic.slash(a - d * .5, b - d * head, 0, w * 2.4, pal, .9, glow)
    ic.over(ribbon([([a, b - d * head * .5], [w, w])]), pal.core)
    if fletch:
        for s in (1, -1):
            ic.solid([a + d * .02, a - d * .07 + n * s * .075, a + d * .13 + n * s * .075, a + d * .22], pal, outline=.008, bevel=.015, flat=.6)
    h = np.array([b, b - d * head + n * head * .48, b - d * head * .72, b - d * head - n * head * .48])
    ic.glow(poly(h), pal.c, .06, 1.0 * glow)
    ic.over(smooth(.02, .5, blur(poly(h), .010)), pal.deep * .3)
    ic.over(poly(h[:3]), pal.core).over(poly(h[[0, 2, 3]]), pal.hi)


def cloud(ic, at, rx, ry, pal, k=1.0, n=14, lit=(0, 1)):
    """Cel shaded billow: many shaded puffs."""
    r = ic.rng
    P = [(at[0] + r.normal() * rx * .45, at[1] + r.normal() * ry * .4, r.uniform(.35, .7) * min(rx, ry)) for _ in range(n)]
    P.sort(key=lambda q: q[1])
    for x, y, q in P:
        puff(ic, x, y, q, pal, k, lit)


def puff(ic, x, y, q, pal, k=1.0, lit=(0, 1), lo=.30, hi=.35):
    d = np.hypot(XX - x, YY - y) / q + (noise(ic.rng, 7, 4) - .5) * .9
    l = ((XX - x) * lit[0] + (YY - y) * lit[1]) / q
    ic.over(smooth(1.0, .86, d) * k, pal.ramp(lo + hi * l + (noise(ic.rng, 10, 3) - .5) * .35 - .10 * smooth(.55, 1, d)))


def crosshair(ic, c, r, pal, w=.03, a=1.0):
    ic.ring(c, r, w, pal, a=a).ring(c, r * .55, w * .7, pal, a=a * .9)
    for d in (0, 90, 180, 270):
        v = np.array([math.cos(math.radians(d)), math.sin(math.radians(d))])
        ic.stroke([(np.array([c + v * r * .72, c + v * r * 1.28]), [w, w * 1.3])], pal, .7)


def bullet(ic, at, k, deg, trail=None, pal=GOLD, tip=None):
    """Cartridge pointing right."""
    T = lambda P: xf(P, at, k, deg)
    if trail is not None:
        ic.stroke([(T([(-3.6, 0), (0, 0)]), np.array([.0, .7]) * k)], trail, .9)
    kw = dict(outline=.012, bevel=.12 * k, lx=0, ly=-1, flat=.5)
    ic.solid(T([(-1, -.32), (.2, -.32), (.2, .32), (-1, .32)]), pal, **kw)
    ic.solid(T(np.vstack([[(.2, -.30)], bez((.2, -.30), (.7, -.26), (1.1, 0), (.7, .26), (.2, .30), n=24)])), tip or Pal("C2702E", "4A1C08", "FFC08A"), **kw)
    ic.over(poly(T([(-.86, -.32), (-.74, -.32), (-.74, .32), (-.86, .32)])), pal.deep)


def hexgrid(r, w=.10):
    x, y, s3 = XX / r, YY / r, math.sqrt(3)
    a = np.stack([np.mod(x, s3) - s3 / 2, np.mod(y, 3) - 1.5])
    b = np.stack([np.mod(x - s3 / 2, s3) - s3 / 2, np.mod(y - 1.5, 3) - 1.5])
    q = np.abs(np.where((a ** 2).sum(0) < (b ** 2).sum(0), a, b))
    c = np.maximum(q[0], q[0] * .5 + q[1] * s3 / 2)
    return smooth(s3 / 2 - w * 1.5, s3 / 2 - w * .5, c)


def vdir(a, sq=1.0):
    return np.array([math.cos(math.radians(a)), math.sin(math.radians(a)) * sq])


def chevron(ic, c, d, size, w, pal, glow=.8):
    """Arrow head at c pointing along d (deg)."""
    v, n = vdir(d), vdir(d + 90)
    c = np.array(c)
    ic.stroke([([c - v * size + n * size, c, c - v * size - n * size], [w * .8, w * 1.1, w * .8])], pal, glow)


def speed(ic, ys, x0, x1, w, pal, dy=0.0):
    for y in ys:
        ic.slash((x0, y + dy), (x1 + ic.rng.uniform(-.2, .2), y), 0, w * ic.rng.uniform(.7, 1.2), pal)


def ghosts(ic, name, at, k, deg, steps, pal=None):
    for dx, dy, a in steps:
        ic.sprite(name, (at[0] + dx, at[1] + dy), k, deg, a=a, mode="ghost", glow=.5, pal=pal)
