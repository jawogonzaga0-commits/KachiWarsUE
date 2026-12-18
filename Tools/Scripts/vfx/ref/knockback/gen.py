"""NS_KnockbackStrike art (original, procedural). python gen.py"""
import os, sys
D = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(D), "meteor"))
from paint import *
import importlib.util
_s = importlib.util.spec_from_file_location("metgen", os.path.join(os.path.dirname(D), "meteor", "gen.py"))
MG = importlib.util.module_from_spec(_s); _s.loader.exec_module(MG)
TX, MS = os.path.join(D, "textures"), os.path.join(D, "meshes")


def heat_of(f, t, hot=1.):
    return np.clip(.22 + 1.0 * smooth(.08, .85, f), 0, 1) * (1 - .55 * t) * hot * smooth(.0, .22, f)


def arc():
    """Crescent swept round the target: bright ragged outer edge, fibres trailing off inside. Head at angle +, tail -."""
    X, Y = grid(1024)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X)
    t = np.clip((a + 2.3) / 4.2, 0, 1)                       # 0 tail .. 1 head
    inr = (a > -2.3) & (a < 1.9)
    th = .30 * np.clip(np.sin(np.pi * t ** 1.7), 0, 1) ** .9
    ed = .86 + .03 * (nz(t * 2, .2, 1) - .5)
    d = (ed - r)
    fib = nz(d * 2.6 + .1 * nz(t * 1.5, .6, 0), t * .55, 2)
    f = np.where(inr & (d > -.02), 1 - d / np.maximum(th, 1e-3), 0)
    f = f + (fib - .6) * 1.3 * smooth(0, .12, d)
    body = smooth(.05, .30, f) * smooth(-.012, .004, d) * inr
    heat = np.clip(.95 * np.exp(-np.clip(d, 0, 1) / .045) + .35 * smooth(.2, 1., f) * fib, 0, 1) * body * smooth(0, .25, t)
    save(TX, "T_Kb_Arc", np.clip(t * .8 + .3 * (fib - .3), 0, 1), heat, body, fib)


def spikes(n, seed, cnt, L0, L1, W, ragged, hot, core=.16, jitter=.35, bias=None):
    X, Y = grid(n)
    rnd = random.Random(seed)
    H = np.zeros_like(X); B = np.zeros_like(X); R = np.zeros_like(X); S = np.zeros_like(X)
    for i in range(cnt):
        a = (i + rnd.uniform(-jitter, jitter)) / cnt * 6.2832
        L = rnd.uniform(L0, L1) if rnd.random() > .3 else rnd.uniform(L0 * .5, L0)
        if bias:
            L *= .55 + .45 * abs(math.cos(a - bias)) ** 2
        f, t, s = stroke(X, Y, .02 * math.cos(a), .02 * math.sin(a), a, L, W * rnd.uniform(.6, 1.3), bend=rnd.uniform(-.14, .14),
                         prof=lambda q: (np.clip(q * 5 + .25, 0, 1)) * (1 - q) ** .75, ragged=ragged, freq=5, seed=rnd.random() * 9)
        fib = nz(s * .30 + i * .37, t * .5 + i * .21, 2)
        f = np.clip(f + (fib - .5) * .5 * (f > 0), 0, 1)
        H = np.maximum(H, heat_of(f, t, hot)); B = np.maximum(B, smooth(.02, .22, f)); R = np.maximum(R, np.clip(f * .5 + .5 * (1 - t), 0, 1))
        S = np.maximum(S, fib)
    r = np.sqrt(X * X + Y * Y)
    H = np.clip(H + np.exp(-(r / core) ** 2) * hot, 0, 1)
    return R, H, np.maximum(B, smooth(core * 1.2, core * .5, r)), S


def bursts():
    cs = [spikes(1024, 61, 17, .55, .95, .085, .75, 1.0, .18), spikes(1024, 62, 13, .5, .95, .10, .85, 1.0, .20),
          spikes(1024, 63, 11, .60, .97, .042, .5, 1.0, .09), spikes(1024, 64, 14, .5, .97, .036, .5, 1.0, .08)]
    save(TX, "T_Kb_Burst", *[atlas([c[i] for c in cs], 2) for i in range(4)], half=True)


def lances():
    cs = []
    for k, (l, sp) in enumerate(((.10, .9), (-.12, 1.15), (.05, .7), (-.05, 1.0))):
        c = flame_cell(512, 2048, 71 + k, lean=l, fat=.50, split=sp, both=True)
        x, y = grid(512, 2048); v = (y + 1) / 2
        core = np.exp(-(np.abs(x - .05 * (nz(v * .7, k * .3, 0) - .5)) / (.11 * np.clip(np.sin(np.pi * v ** .6), 0, 1) ** 1.2 + .002)) ** 2) * smooth(.0, .06, v) * smooth(1, .9, v)
        cs.append((c[0], np.clip(c[1] * .62 + core, 0, 1), np.clip(c[2] + core, 0, 1), c[3]))
    save(TX, "T_Kb_Lance", *[atlas([c[i] for c in cs], 4) for i in range(4)], half=True)


def star():
    X, Y = grid(1024)
    r = np.sqrt(X * X + Y * Y)
    def ray(x, y, L, w):
        t = np.abs(x) / L
        return np.clip(1 - np.abs(y) / np.maximum(w * np.clip(1 - t, 0, 1) ** 2.2, 1e-4), 0, 1) * (t < 1)
    f = np.maximum(ray(X, Y, .97, .16), ray(Y, X, .97, .16))
    c = math.sqrt(.5)
    f2 = np.maximum(ray((X + Y) * c, (X - Y) * c, .42, .07), ray((X - Y) * c, (X + Y) * c, .42, .07))
    rr = np.exp(-((r - .50) / .012) ** 2) + .5 * np.exp(-((r - .44) / .006) ** 2)
    halo = np.exp(-(r / .34) ** 2) * .38
    heat = np.clip(smooth(0, .5, f) + smooth(0, .8, f2) * .8 + rr * .85 + halo, 0, 1)
    save(TX, "T_Kb_Star", np.clip(1 - r * .7, 0, 1), heat, np.clip(smooth(0, .6, f) * .6, 0, 1), np.ones_like(r))


def splash():
    """Ink impact: black torn crescent whose arms sweep back from the hit, thin white-hot rim. Launch direction = up."""
    n = 2048
    X, Y = grid(n)
    rnd = random.Random(77)
    M = np.full_like(X, 0.)
    up = -math.pi / 2
    # two big swept wings, a broad spear towards the launch, ragged splinters between them
    arms = [(.12, 1.10, .24, .18), (-.50, 1.02, .17, -.75), (.75, 1.05, .20, .85), (-1.25, .80, .12, -.95), (1.65, .70, .10, .8),
            (2.9, .42, .07, .3), (-.25, .78, .10, -.10), (.42, .80, .11, .12), (-2.3, .36, .06, -.3)]
    for (da, L, W, b) in arms:
        f, t, s = stroke(X, Y, 0, .18, up + da, L, W, bend=b, prof=lambda q: np.clip(q * 3 + .45, 0, 1) * (1 - q) ** .85, ragged=.55, freq=6, seed=rnd.random() * 9)
        tear = nz(s * .35 + L, t * .35 + W * 9, 2)
        M = np.maximum(M, smooth(.0, .06, f - smooth(.60, .72, tear) * smooth(.25, .7, t) * .75))
    for _ in range(26):
        a = up + rnd.uniform(-2.2, 2.2); d = rnd.uniform(.25, .72)
        f, t, s = stroke(X, Y, d * math.cos(a), .18 + d * math.sin(a), a + rnd.uniform(-.25, .25), rnd.uniform(.06, .22), rnd.uniform(.006, .020),
                         prof=lambda q: np.sin(np.pi * q ** .7), ragged=.5, seed=rnd.random() * 9)
        M = np.maximum(M, smooth(.0, .3, f))
    r = np.sqrt(X * X + (Y - .18) ** 2)
    M = np.maximum(M, smooth(.20, .18, r + .06 * (nz(X, Y, 1) - .5)))
    M *= smooth(1, .97, np.maximum(np.abs(X), np.abs(Y)))
    g = blur(M, 11)
    rim = np.clip(smooth(.04, .45, g) * (1 - M), 0, 1)
    save(TX, "T_Kb_Splash", np.clip(1 - r * .8 + .3 * (nz(X * 2, Y * 2, 2) - .5), 0, 1), rim, np.clip(M + rim * .3, 0, 1), np.zeros_like(X), half=True)


def fan():
    """Ground scorch: a blunt tip whose streaks sweep back and open towards +U (the launch side). Bright rim, dark inside."""
    X, Y = grid(1024)
    u = (X + 1) / 2
    uu = np.clip((u - .04) / .94, 0, 1)
    w = .80 * uu ** .52 * (1 - .10 * uu)
    wob = .05 * (nz(uu * .9, Y * .3, 0) - .5)
    s = (Y + wob) / np.maximum(w, 1e-3)
    sa = np.abs(s)
    st = nz(s * .75, uu * .22, 2); st2 = nz(s * 2.1 + .3, uu * .30, 3)
    streak = st * .55 + st2 * .45
    edge = 1 + .22 * (streak - .5)
    ins = smooth(edge, edge - .10, sa) * (u > .04)
    length = .55 + .50 * smooth(.2, .75, st) * (.45 + .55 * sa)
    tail = smooth(length, length - .40, uu)
    rim = np.exp(-((edge - .10 - sa) / .10) ** 2) * smooth(1., .25, uu) * (.35 + .8 * st2)
    tip = np.exp(-uu / .16) * (.4 + .8 * streak)
    lines = smooth(.56, .80, streak) * smooth(.75, .05, uu) * (.35 + .65 * sa)
    heat = np.clip((rim * .9 + tip * .9 + lines * .7) * ins * tail, 0, 1)
    dark = np.clip((.22 + .95 * smooth(.30, .70, streak) * (.35 + .65 * sa ** 2) + tip * .5) * ins * tail, 0, 1) * .92
    lim = smooth(1., .96, np.abs(Y)) * smooth(1., .94, u)
    ero = np.clip(.85 - .55 * uu + .6 * (streak - .5) + .15 * sa, 0, 1)
    save(TX, "T_Kb_Fan", ero, heat * lim, dark * lim, st)


def puffs():
    cs = [puff_cell(512, s, veins=0., crisp=.02) for s in (81, 82, 83, 84)]
    save(TX, "T_Kb_Puff", *[atlas([c[i] for c in cs], 2) for i in range(4)], half=True)


if __name__ == "__main__":
    arc(); bursts(); lances(); star(); splash(); fan(); puffs(); MG.sparks_tex(TX, "T_Kb_")
