"""NS_CarpetBombing art (original, procedural). python gen.py
Channel layout (meteor/paintkit master): R erosion priority (1 = last), G heat, B dark-body opacity, A painted shading."""
import os, sys
D = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(D), "meteor"))
from paint import *
import importlib.util
_s = importlib.util.spec_from_file_location("metgen", os.path.join(os.path.dirname(D), "meteor", "gen.py"))
MG = importlib.util.module_from_spec(_s); _s.loader.exec_module(MG)
TX, MS = os.path.join(D, "textures"), os.path.join(D, "meshes")


def lane():
    """Bombing lane along U (u 0 = first shell, 1 = last): dashed edge rails + chevrons pointing +U on a dark strip.
    R rises with u, so the lane erodes from the back forward as the shells walk along it."""
    W, H = 1024, 256
    x, y = grid(W, H)
    u, v = (x + 1) / 2, y                       # v -1..1 across
    n1 = nz(u * 6, v * .6, 0); n2 = nz(u * 14, v * 1.5 + .3, 2)
    heat = np.zeros_like(u); body = np.zeros_like(u)
    for i in range(7):
        c = .07 + i * .86 / 6
        d = (u - c) + .055 * np.abs(v)          # chevron '>' : apex at v=0 leading +u
        ln = np.exp(-(d / .012) ** 2) * smooth(.78, .55, np.abs(v))
        heat += ln * (.75 + .35 * n2)
        body += smooth(.035, .0, np.abs(d)) * smooth(.80, .55, np.abs(v))
    rail = sum(np.exp(-((np.abs(v) - .86) / .03) ** 2) * smooth(.45, .55, (u * 22 + .25) % 1) for _ in range(1))
    heat += rail * .7
    fill = smooth(1., .78, np.abs(v)) * (.40 + .25 * n1)
    ends = smooth(0, .04, u) * smooth(1, .96, u)
    heat = np.clip(heat, 0, 1) * ends
    body = np.clip(np.maximum(fill, body * .9 + rail * .6), 0, 1) * ends
    ero = np.clip(.10 + .80 * u + .18 * (n1 - .5), 0, 1)
    save(TX, "T_Hv_Lane", ero, heat, body, .5 + .5 * n1)


def blast():
    """Dirt-and-fire burst seen from above: ragged spikes, hot centre, dark dirt at the spike tips."""
    n = 512
    X, Y = grid(n)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X)
    rnd = random.Random(7)
    F = np.zeros_like(X); T = np.ones_like(X)
    for i in range(17):
        ang = (i + rnd.uniform(-.35, .35)) / 17 * 6.2832
        L = rnd.uniform(.55, .95); Wd = rnd.uniform(.07, .14)
        f, t, _ = stroke(X, Y, 0., 0., ang, L, Wd, bend=rnd.uniform(-.15, .15), ragged=.55, freq=3., seed=i * .37)
        up = f > F
        T = np.where(up, t, T); F = np.maximum(F, f)
    core = smooth(.42, .05, r + .12 * (nz(X * 1.2, Y * 1.2, 1) - .5))
    body = np.clip(smooth(.0, .25, F) + core, 0, 1) * smooth(.99, .9, r)
    fib = nz(a / 6.2832 * 9 + .5, r * 1.3, 2)
    heat = np.clip(core * (.75 + .4 * fib) + smooth(.1, .8, F) * (1 - T) ** 1.6 * (.6 + .5 * fib), 0, 1) * body
    ero = np.clip(1.05 - r * .95 + .30 * (fib - .5), 0, 1)
    save(TX, "T_Hv_Blast", ero, heat, body, .35 + .5 * fib)


def crater():
    """Small blast crater for the ground: glowing pit, radial dirt throw, ragged dark rim."""
    n = 512
    X, Y = grid(n)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X) / 6.2832 + .5
    spl = nz(a * 9, r * .3, 2) * .6 + nz(a * 23, r * .3, 3) * .4
    edge = .52 + .18 * (spl - .3)
    body = smooth(edge + .08, edge - .12, r)
    pit = smooth(.34, .08, r + .1 * (nz(X * 2, Y * 2, 1) - .5))
    e, cell = MG.web(X * .9, Y * .9, 9, 40, .7)
    crack = np.exp(-(e / (.006 + .02 * np.clip(1 - r * 1.6, 0, 1))) ** 2) * smooth(.62, .2, r)
    heat = np.clip(pit * .95 + crack * .8 + np.exp(-((r - .30) / .05) ** 2) * .25, 0, 1) * body
    streak = smooth(.55, .8, spl) * smooth(.2, .5, r)
    ero = np.clip(1.1 - r * 1.1 + .30 * (spl - .5), 0, 1)
    save(TX, "T_Hv_Crater", ero, heat, np.clip(body * (.8 + .2 * streak), 0, 1) * smooth(1., .8, r), .3 + .5 * cell)


def clod():
    """Dirt clod streak, head at v=0 (velocity end), dark body with a thin hot leading edge."""
    x, y = grid(128, 256)
    v = (y + 1) / 2
    w = .55 * np.sqrt(np.clip(np.sin(np.pi * np.clip(v, 0, 1) ** .55), 0, 1)) * (1 - .55 * v)
    nn = nz(x * .8, v * .9, 1)
    f = 1 - np.abs(x + .15 * (nn - .5)) / np.maximum(w, 1e-3) + (nn - .5) * .6
    body = smooth(.0, .3, f) * smooth(1., .9, v)
    heat = smooth(.25, .0, v) * body * .7
    save(TX, "T_Hv_Clod", np.clip(f, 0, 1), heat, body, .3 + .6 * nn)


def shell():
    """Falling shell: dark capsule head (v=0 leads) inside a hot tracer that streams back and frays."""
    x, y = grid(128, 512)
    v = (y + 1) / 2
    head = np.clip(1 - np.sqrt((x / .42) ** 2 + ((v - .07) / .07) ** 2), 0, 1)
    fib = nz(x * .6, v * .5, 2)
    w = .28 * (1 - .75 * v) + .04
    tr = np.clip(1 - np.abs(x) / w, 0, 1) * smooth(1., .55, v) * (.6 + .6 * fib)
    rim = np.clip(1 - np.sqrt((x / .55) ** 2 + ((v - .07) / .10) ** 2), 0, 1)
    heat = np.clip(tr * (1.1 - .7 * v) + (rim - head * 1.6) * 1.2, 0, 1)
    body = np.clip(smooth(0, .25, head) + tr * .25, 0, 1)
    save(TX, "T_Hv_Shell", np.clip(.3 + .7 * (1 - v), 0, 1), heat, body, np.ones_like(v))


def tongues():
    cs = [flame_cell(256, 512, s, lean=l, fat=f, split=sp) for s, l, f, sp in ((61, .15, .58, 1.1), (62, -.2, .5, 1.25), (63, .08, .66, .95), (64, -.1, .48, 1.3))]
    save(TX, "T_Hv_Tongue", *[atlas([c[i] for c in cs], 4) for i in range(4)])


def puffs():
    cs = [puff_cell(512, s, veins=.45, crisp=.07) for s in (71, 72, 73, 74)]
    save(TX, "T_Hv_Puff", *[atlas([c[i] for c in cs], 2) for i in range(4)], half=True)


if __name__ == "__main__":
    lane(); blast(); crater(); clod(); shell(); tongues(); puffs(); MG.sparks_tex(TX, "T_Hv_")
    rock(MS, "SM_Hv_Chunk", 81, .7)
