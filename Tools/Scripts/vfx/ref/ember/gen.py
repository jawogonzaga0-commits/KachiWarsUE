"""NS_EmberMissile art (original, procedural, system Python).  python gen.py [preview.png]
Channels (see ../bolter/bpaint.py): R erosion priority, G heat, B dark-body opacity, A shading."""
import math, os, random, sys
D = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(D), "bolter"))
from bpaint import *

TX = os.path.join(D, "textures")


def head_cell(w, h, seed, hc=.16, hr=.30, split=1.0):
    """Flame teardrop, head at the top: round white-hot head, red body that tears into fibres towards the tail (bottom)."""
    x, y = grid(w, h)
    v = (y + 1) / 2
    e = np.clip((v - hc) / (1 - hc), 0, 1)                   # 0 at head centre .. 1 at the tail
    cap = np.sqrt(np.clip(1 - ((hc - v) / (hc * .95)) ** 2, 0, 1))
    wid = hr * np.where(v < hc, cap, (1 - e) ** 1.25)
    cx = .10 * (nz(v * .8 + seed * .37, seed * .11) - .5) * e
    q = x - cx
    fib = nz(q * 1.1 + seed * .13 + (nz(v * .9, seed * .3, 1) - .5) * .3, v * .45 + seed * .29, 2)
    fine = nz(q * 2.0 + seed * .7, v * .7 + seed * .5, 3)
    f = 1 - np.abs(q) / np.maximum(wid, 1e-3)
    f = f + (fib - .55) * 1.9 * split * e ** .8 + (fine - .5) * .35 * e
    lim = smooth(.98, .86, np.abs(x)) * smooth(.0, .03, v) * smooth(1., .93, v)
    body = smooth(.04, .30, f) * lim
    r = np.sqrt((x / hr) ** 2 + ((v - hc) / (hr * .5)) ** 2)
    core = np.exp(-(r / .55) ** 2)
    heat = np.clip(.25 + .8 * smooth(.1, 1.0, f) * (1.05 - .8 * e) + .2 * fib * (1 - e), 0, 1) * body
    heat = np.clip(heat + core * .9, 0, 1)
    ero = np.clip(.30 * f + .45 * fib + .45 * (1 - e) - .1, 0, 1)
    return ero, heat, np.clip(body + core * .3, 0, 1), fib


def soot_cell(n, seed):
    """Angular soot flake: torn convex shard (half-plane cut), black with a faint glowing edge on one side."""
    rnd = random.Random(seed)
    X, Y = grid(n)
    asp = rnd.uniform(1.2, 2.0); rot = rnd.uniform(0, 3.14)
    Xr = (X * math.cos(rot) + Y * math.sin(rot)) * asp * .8
    Yr = (-X * math.sin(rot) + Y * math.cos(rot)) * 1.1
    k = rnd.randint(5, 7)
    f = np.full_like(X, 9.)
    for i in range(k):
        an = (i + rnd.uniform(-.3, .3)) / k * 6.2832
        f = np.minimum(f, rnd.uniform(.45, .8) - (Xr * math.cos(an) + Yr * math.sin(an)))
    f = f + .05 * (nz(X * 3 + seed, Y * 3, 1) - .5)
    body = smooth(0, .03, f)
    edge = np.exp(-(f / .06) ** 2) * body * smooth(.45, .7, nz(X * .8 + seed * .3, Y * .8, 0))
    r = np.sqrt(X * X + Y * Y)
    return np.clip(.3 + .5 * smooth(0, .4, f) + .3 * (nz(X * 1.5 + seed, Y * 1.5, 2) - .5), 0, 1), edge * .9, body, np.clip(.4 + .6 * nz(X, Y + seed, 3), 0, 1)


def crown():
    """Impact crown seen face-on: a torn thin ring with short outward licks and loose ember dots around it."""
    rnd = random.Random(5)
    X, Y = grid(1024)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X)
    an = a / 6.2832 + .5
    R0 = .52 + .03 * (nz(an * 3, .2, 0) - .5)
    d = r - R0
    th = .025 + .02 * nz(an * 6, .5, 1)
    ring = np.exp(-(d / th) ** 2) * (.55 + .45 * smooth(.3, .6, nz(an * 5, .9, 2)))
    lick_n = nz(an * 22, .3, 2)
    licklen = .05 + .28 * smooth(.35, .8, lick_n)
    lick = np.clip(1 - d / licklen, 0, 1) * (d > 0) * smooth(.45, .75, nz(an * 40 + d * 2, d * 2, 3))
    dots = np.zeros_like(X)
    for _ in range(90):
        aa = rnd.uniform(0, 6.2832); rr = R0.mean() + rnd.uniform(-.06, .38)
        px, py = rr * math.cos(aa), rr * math.sin(aa)
        dots = np.maximum(dots, np.exp(-((X - px) ** 2 + (Y - py) ** 2) / (rnd.uniform(.006, .014) ** 2)))
    lim = smooth(.98, .9, r)
    # broken half-ring: keep the upper ~230 degrees (screen-up = crown), tear it into 3-5 arcs with noisy gaps
    up = -Y / np.maximum(r, 1e-3)
    arc = smooth(-.55, -.05, up) * (.45 + .55 * smooth(-.2, .6, up))
    gap = smooth(.14, .30, nz(an * 5, .7, 3))
    ring, lick = ring * arc * gap, lick * arc * (.35 + .65 * gap)
    dots = dots * (.25 + .75 * smooth(-.8, -.1, up))
    heat = np.clip(ring * 1.0 + lick * .55 + dots * .9, 0, 1) * lim
    body = np.clip(ring * .7 + lick * .55 + dots * .3, 0, 1) * lim
    ero = np.clip(1.0 - 1.1 * np.clip(d, 0, 1) - .3 * np.clip(-d, 0, 1) + .25 * (nz(X * 2, Y * 2, 1) - .5), 0, 1)
    save(TX, "T_Em_Crown", ero, heat, body, np.ones_like(X), half=True)


def flash():
    X, Y = grid(512)
    r = np.sqrt(X * X + Y * Y)
    rr = r * (1 + .35 * (nz(X * 1.2, Y * 1.2, 0) - .5))
    m = smooth(.85, .2, rr)
    heat = np.clip(m * .7 + np.exp(-(r / .25) ** 2) * .6, 0, 1)
    save(TX, "T_Em_Flash", np.clip(1 - rr, 0, 1), heat, m * .35, np.ones_like(X))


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
    W = Image.new("RGB", (1500, 520 * ((len(fs) + 2) // 3)), (90, 90, 90))
    for i, f in enumerate(fs):
        a = np.asarray(Image.open(os.path.join(TX, f)).convert("RGBA")).astype(np.float32) / 255
        h, b = a[..., 1], a[..., 2]
        em = np.stack([np.clip(h * 1.6, 0, 1), np.clip(h * h * 1.2, 0, 1), np.clip(h ** 3, 0, 1)], -1)
        bg = .35
        rgb = em + bg * (1 - np.clip(b + h, 0, 1))[..., None]
        im = Image.fromarray((np.clip(rgb, 0, 1) * 255).astype(np.uint8)); im.thumbnail((490, 510))
        W.paste(im, (i % 3 * 500, i // 3 * 520))
    W.save(path); print(fs)


if __name__ == "__main__":
    cs = [head_cell(512, 1024, s, hr=w, split=sp) for s, w, sp in ((1, .58, 1.0), (2, .52, 1.2), (3, .62, .9), (4, .50, 1.3))]
    save(TX, "T_Em_Head", *[atlas([c[i] for c in cs], 4) for i in range(4)], half=True)
    cs = [soot_cell(256, s) for s in (21, 22, 23, 24)]
    save(TX, "T_Em_Soot", *[atlas([c[i] for c in cs], 2) for i in range(4)])
    crown(); flash(); sparks_tex("T_Em_")
    if len(sys.argv) > 1:
        preview(sys.argv[1])
