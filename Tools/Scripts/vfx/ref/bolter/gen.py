"""NS_BolterBurst art (original, procedural, system Python).  python gen.py [preview.png]
Channels (see bpaint.py): R erosion priority, G heat, B dark-body opacity, A shading."""
import math, os, random, sys
D = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, D)
from bpaint import *

TX = os.path.join(D, "textures")


def muzzle_cell(n, seed, arms):
    """Chunky cartoon muzzle star: a few fat uneven spikes, round hot core, thin dark fringe."""
    rnd = random.Random(seed)
    X, Y = grid(n)
    r = np.sqrt(X * X + Y * Y)
    F = np.zeros_like(X); T = np.ones_like(X)
    for i in range(arms):
        a = (i + rnd.uniform(-.3, .3)) / arms * 6.2832
        L = rnd.uniform(.55, .97) if i % 2 == 0 else rnd.uniform(.3, .6)
        f, t, s = stroke(X, Y, 0, 0, a, L, rnd.uniform(.08, .13), prof=lambda q: (1 - q) ** 1.1, ragged=.25, freq=3, seed=rnd.random() * 9)
        up = f > F
        T = np.where(up, t, T); F = np.maximum(F, f)
    core = np.exp(-(r / .14) ** 2)
    F = np.maximum(F, smooth(.24, .08, r + .05 * (nz(X, Y, 1) - .5)))
    body = smooth(.0, .25, F)
    heat = np.clip(smooth(.05, .9, F) * (1.05 - .55 * T) + core * .9, 0, 1) * body
    return np.clip(F * .7 + core * .3, 0, 1), heat, body * .55, np.ones_like(X)


def ring_cell(n, seed):
    """Hollow glowing ring: thin hot line, uneven thickness, a dark outline and a faint inner film."""
    rnd = random.Random(seed)
    X, Y = grid(n)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X)
    R0 = .66 + .03 * (nz(a / 6.2832 * 2 + seed * .1, .3, 0) - .5)
    th = .055 + .035 * nz(a / 6.2832 * 3 + seed * .3, .7, 1)
    gap = smooth(.15, .30, nz(a / 6.2832 * 2 + seed * .7, .5, 2)) * rnd.uniform(.0, .55)
    d = np.abs(r - R0)
    line = np.exp(-(d / th) ** 2)
    hot = np.exp(-(d / (th * .45)) ** 2)
    outl = np.exp(-(d / (th * 2.2)) ** 2)
    film = smooth(R0, R0 * .3, r) * .18
    lim = smooth(.99, .93, r)
    heat = np.clip(line * .75 + hot * .45 + film * .5, 0, 1) * (1 - gap) * lim
    body = np.clip(outl * .75 + film * .4, 0, 1) * (1 - gap * .8) * lim
    ero = np.clip(.55 + .45 * nz(a / 6.2832 * 4 + seed, r, 3) - .2 * gap, 0, 1)
    return ero, heat, body, np.ones_like(X)


def tracer():
    """Tracer bolt, tip at the top: white-hot needle head, long thin tail that cools; feathered sides."""
    x, y = grid(128, 1024)
    v = (y + 1) / 2
    head = .06
    p = np.where(v < head, smooth(0, 1, v / head) ** .6, np.clip((1 - v) / (1 - head), 0, 1) ** 1.6)
    w = .20 + .45 * p
    d = np.abs(x) / w
    core = np.exp(-(d / (.25 + .2 * p)) ** 2) * p
    halo = np.exp(-(d / .9) ** 2) * p ** .7
    heat = np.clip(core * 1.15 + halo * .35, 0, 1)
    body = np.clip(halo * .55, 0, 1) * smooth(1, .9, np.abs(x))
    save(TX, "T_Bo_Tracer", np.clip(1 - v, 0, 1), heat, body, np.ones_like(x))


def line():
    """Pale speed line: hair-thin, tapered at both ends, a little broken along its length."""
    x, y = grid(64, 1024)
    v = (y + 1) / 2
    p = np.sin(np.pi * np.clip(v, 0, 1)) ** .7 * (1 - .45 * v)
    brk = .55 + .45 * smooth(.3, .6, nz(v * 3, .4, 2))
    f = np.exp(-(np.abs(x) / (.28 * p + .02)) ** 2) * p * brk
    save(TX, "T_Bo_Line", np.clip(1 - v + .2 * (nz(v * 2, .1, 1) - .5), 0, 1), f, f * .15, np.ones_like(x))


def star4():
    X, Y = grid(256)
    r = np.sqrt(X * X + Y * Y)
    def ray(x, y, L, w):
        t = np.abs(x) / L
        return np.clip(1 - np.abs(y) / np.maximum(w * np.clip(1 - t, 0, 1) ** 2.0, 1e-4), 0, 1) * (t < 1)
    f = np.maximum(ray(X, Y, .95, .13), ray(Y, X, .70, .13))
    c = math.sqrt(.5)
    f = np.maximum(f, .6 * np.maximum(ray((X + Y) * c, (X - Y) * c, .35, .07), ray((X - Y) * c, (X + Y) * c, .35, .07)))
    heat = np.clip(f + np.exp(-(r / .15) ** 2), 0, 1)
    save(TX, "T_Bo_Star", np.clip(1 - r, 0, 1), heat, heat * .2, np.ones_like(r))


def sparks_tex(pre):
    x, y = grid(128, 512)
    v = (y + 1) / 2
    w = .30 * np.sin(np.pi * np.clip(v, 0, 1) ** .6) ** 1.3
    f = np.clip(1 - np.abs(x) / np.maximum(w, 1e-3), 0, 1)
    save(TX, pre + "Spark", f, smooth(0, .9, f) * (1.1 - .75 * v), smooth(0, .4, f) * .25, np.ones_like(f))
    x, y = grid(128)
    r = np.sqrt(x * x + y * y)
    g = np.exp(-r * r * 26) + .30 * np.exp(-r * r * 5) * smooth(1, .5, r)
    save(TX, pre + "Ember", np.clip(1 - r, 0, 1), g, np.exp(-r * r * 30) * .5, np.ones_like(g))


def preview(path):
    fs = sorted(f for f in os.listdir(TX) if f.endswith(".png"))
    W = Image.new("RGB", (1500, 520 * ((len(fs) + 2) // 3)))
    for i, f in enumerate(fs):
        im = Image.open(os.path.join(TX, f)).convert("RGBA")
        a = np.asarray(im).astype(np.float32) / 255
        rgb = np.stack([a[..., 1], a[..., 1] * .5 + a[..., 2] * .3, a[..., 2]], -1)   # heat red-ish, body blue
        im = Image.fromarray((np.clip(rgb, 0, 1) * 255).astype(np.uint8)); im.thumbnail((490, 510))
        W.paste(im, (i % 3 * 500, i // 3 * 520))
    W.save(path); print(fs)


if __name__ == "__main__":
    cs = [muzzle_cell(512, s, a) for s, a in ((1, 6), (2, 5), (3, 7), (4, 6))]
    save(TX, "T_Bo_Muzzle", *[atlas([c[i] for c in cs], 2) for i in range(4)], half=True)
    cs = [ring_cell(512, s) for s in (11, 12, 13, 14)]
    save(TX, "T_Bo_Ring", *[atlas([c[i] for c in cs], 2) for i in range(4)], half=True)
    tracer(); line(); star4(); sparks_tex("T_Bo_")
    if len(sys.argv) > 1:
        preview(sys.argv[1])
