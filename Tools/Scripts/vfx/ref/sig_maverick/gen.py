"""NS_HighNoon art (original, procedural). python gen.py
Channel layout (meteor/paintkit master): R erosion priority (1 = last), G heat, B dark-body opacity, A painted shading."""
import os, sys
D = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(D), "meteor"))
from paint import *
import importlib.util
_s = importlib.util.spec_from_file_location("metgen", os.path.join(os.path.dirname(D), "meteor", "gen.py"))
MG = importlib.util.module_from_spec(_s); _s.loader.exec_module(MG)
TX = os.path.join(D, "textures")
DEG = math.pi / 180


def line_ring(r, r0, w):
    return np.exp(-((r - r0) / w) ** 2)


def seg(X, Y, ax, ay, bx, by):
    """Distance to segment a-b."""
    px, py = X - ax, Y - ay
    dx, dy = bx - ax, by - ay
    t = np.clip((px * dx + py * dy) / (dx * dx + dy * dy), 0, 1)
    return np.sqrt((px - t * dx) ** 2 + (py - t * dy) ** 2)


def reticle():
    """Gun sight: broken outer ring, four inward ticks, dashed inner ring, centre pip. Thin hot lines, wider dark outline."""
    n = 1024
    X, Y = grid(n)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X)
    q = np.abs(((a / (math.pi / 2)) + .5) % 1 - .5) * 90          # degrees from the nearest axis
    nn = nz(X * 2, Y * 2, 1)
    outer = np.exp(-((r - .88) / .011) ** 2) * smooth(9, 13, q)
    outer2 = np.exp(-((r - .94) / .006) ** 2) * smooth(30, 34, q) * .7
    dsh = smooth(.35, .45, ((a / 6.2832) * 24) % 1) * smooth(.75, .65, ((a / 6.2832) * 24) % 1)
    inner = np.exp(-((r - .34) / .009) ** 2) * dsh
    ticks = np.zeros_like(r)
    for k in range(4):
        c, s = math.cos(k * math.pi / 2), math.sin(k * math.pi / 2)
        ticks = np.maximum(ticks, np.exp(-(seg(X, Y, c * .48, s * .48, c * .99, s * .99) / .010) ** 2))
    pip = np.exp(-(r / .035) ** 2)
    lines = np.clip(outer + outer2 + inner + ticks + pip, 0, 1)
    heat = lines * (.8 + .3 * nn)
    body = np.clip(blur(lines, 6) * 3.2, 0, 1) * .95
    ero = np.clip(.55 + .45 * nz(X * 3, Y * 3, 2) - .2 * r, 0, 1)
    save(TX, "T_Mv_Reticle", ero, heat, body, np.ones_like(r))


def cylinder():
    """Revolver cylinder face: rim, six chambers centred on angles 30 + 60k at r .55, flutes between them, centre pin.
    A faint dark fill so the gold lines read on a bright floor."""
    n = 1024
    X, Y = grid(n)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X)
    nn = nz(X * 2.5, Y * 2.5, 0)
    rim = np.exp(-((r - .93) / .012) ** 2) + .5 * np.exp(-((r - .86) / .006) ** 2)
    ch = np.zeros_like(r); chf = np.zeros_like(r); fl = np.zeros_like(r)
    for k in range(6):
        ang = (30 + 60 * k) * DEG
        cx, cy = .55 * math.cos(ang), .55 * math.sin(ang)
        d = np.sqrt((X - cx) ** 2 + (Y - cy) ** 2)
        ch = np.maximum(ch, np.exp(-((d - .205) / .011) ** 2) + .45 * np.exp(-((d - .165) / .005) ** 2))
        chf = np.maximum(chf, smooth(.21, .18, d))
        fa = (60 * k) * DEG
        sd = seg(X, Y, .76 * math.cos(fa), .76 * math.sin(fa), .88 * math.cos(fa), .88 * math.sin(fa))
        fl = np.maximum(fl, np.exp(-((sd - .030) / .006) ** 2))        # flute = capsule outline
    pin = np.exp(-((r - .13) / .010) ** 2) + np.exp(-(r / .04) ** 2) * .6
    lines = np.clip(rim + ch + fl + pin, 0, 1)
    heat = lines * (.75 + .35 * nn)
    fill = smooth(.95, .90, r) * (.30 + .10 * nn) - chf * .2
    body = np.clip(np.maximum(fill, blur(lines, 5) * 2.6), 0, 1)
    ero = np.clip(.45 + .55 * nz(X * 2, Y * 2, 3) - .1 * r, 0, 1)
    save(TX, "T_Mv_Cylinder", ero, heat, body, .6 + .4 * nn)


def glint():
    """Anamorphic noon glint: long horizontal streak, short vertical, a small four-point star at the centre."""
    x, y = grid(1024, 256)
    xs, ys = x, y * .25                                  # square units
    h = np.exp(-(np.abs(ys) / (.012 + .02 * (1 - np.abs(xs)))) ** 1.2) * (1 - np.abs(xs)) ** 1.5
    v = np.exp(-(np.abs(xs) / .010) ** 1.2) * np.clip(1 - np.abs(ys) / .25, 0, 1) ** 2
    rr = np.sqrt(xs * xs + ys * ys)
    core = np.exp(-(rr / .03) ** 2) + .4 * np.exp(-(rr / .09) ** 2)
    heat = np.clip(h * .9 + v * .8 + core, 0, 1)
    save(TX, "T_Mv_Glint", np.ones_like(x), heat, np.zeros_like(x), np.ones_like(x))


def muzzle():
    """Flat muzzle-flash star bursts, 2 variants: 5-7 uneven needle petals, hot round core, sooty dark edges."""
    cells = []
    for seed, cnt in ((3, 6), (5, 7)):
        n = 512
        X, Y = grid(n)
        r = np.sqrt(X * X + Y * Y)
        rnd = random.Random(seed)
        F = np.zeros_like(X); T = np.ones_like(X)
        for i in range(cnt):
            ang = (i + rnd.uniform(-.25, .25)) / cnt * 6.2832
            L = rnd.uniform(.6, .97) if i % 2 == 0 else rnd.uniform(.35, .6)
            f, t, _ = stroke(X, Y, 0., 0., ang, L, rnd.uniform(.10, .15), ragged=.25, freq=2.5, seed=seed + i * .3)
            T = np.where(f > F, t, T); F = np.maximum(F, f)
        core = smooth(.30, .06, r)
        body = np.clip(smooth(0, .2, F) + core, 0, 1)
        heat = np.clip(core + smooth(.05, .7, F) * (1 - T) ** 1.2 * 1.1, 0, 1)
        ero = np.clip(1.0 - r + .2 * (nz(X * 2, Y * 2, 1) - .5), 0, 1)
        cells.append((ero, heat, body * .55, np.ones_like(r)))
    save(TX, "T_Mv_Muzzle", *[atlas([c[i] for c in cells], 2) for i in range(4)])


def hole():
    """Bullet hole: black pit, thin hot rim, a few radial cracks, a soft dark powder burn."""
    n = 256
    X, Y = grid(n)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X)
    rnd = random.Random(9)
    cr = np.zeros_like(r)
    for i in range(7):
        ang = rnd.uniform(0, 6.2832); L = rnd.uniform(.35, .75)
        cr = np.maximum(cr, np.exp(-(seg(X, Y, .14 * math.cos(ang), .14 * math.sin(ang), L * math.cos(ang + rnd.uniform(-.2, .2)),
                                               L * math.sin(ang + rnd.uniform(-.2, .2))) / .012) ** 2) * smooth(.8, .2, r))
    pit = smooth(.16, .11, r + .03 * (nz(X * 3, Y * 3, 1) - .5))
    rim = np.exp(-((r - .17) / .035) ** 2)
    burn = smooth(.62, .15, r + .15 * (nz(X * 2, Y * 2, 2) - .5)) * .55
    heat = np.clip(rim * 1.0 + cr * .45 + pit * .0, 0, 1)
    body = np.clip(np.maximum(burn, pit) + cr * .6, 0, 1)
    save(TX, "T_Mv_Hole", np.clip(1.1 - r * 1.2, 0, 1), heat, body, .3 + .4 * (1 - pit))


def wisps():
    """Thin curling gun-smoke wisps, 2 variants, rising (v=1 bottom)."""
    cells = []
    for seed in (1, 2):
        x, y = grid(128, 512)
        v = (y + 1) / 2
        e = 1 - v
        cx = .35 * np.sin(e * 6.2832 * (1.0 + .3 * seed) + seed) * e ** .8
        w = .10 + .22 * e ** 1.2
        nn = nz(x * .6 + seed, v * .5, 2)
        f = 1 - np.abs(x - cx) / w + (nn - .5) * .8
        body = smooth(0, .5, f) * smooth(1, .85, v) * smooth(0, .25, e + .05) * (1 - .55 * e)
        cells.append((np.clip(.2 + .8 * v + .3 * (nn - .5), 0, 1), smooth(.85, 1, v) * body * .3, body, .4 + .6 * nn))
    save(TX, "T_Mv_Wisp", *[atlas([c[i] for c in cells], 2) for i in range(4)])


def sepia():
    """Warm vignette disc under the whole shot: light centre, darker ragged edge."""
    n = 512
    X, Y = grid(n)
    r = np.sqrt(X * X + Y * Y)
    nn = nz(X * 1.5, Y * 1.5, 1)
    body = (smooth(1.0, .8, r + .08 * (nn - .5)) * (.22 + .55 * smooth(.3, .9, r)))
    save(TX, "T_Mv_Sepia", np.clip(1.1 - r + .3 * (nn - .5), 0, 1), smooth(.5, 0, r) * .25, body, .5 + .5 * nn)


def puffs():
    cs = [puff_cell(512, s, veins=.15, crisp=.08) for s in (91, 92, 93, 94)]
    save(TX, "T_Mv_Puff", *[atlas([c[i] for c in cs], 2) for i in range(4)], half=True)


if __name__ == "__main__":
    reticle(); cylinder(); glint(); muzzle(); hole(); wisps(); sepia(); puffs(); MG.sparks_tex(TX, "T_Mv_")
