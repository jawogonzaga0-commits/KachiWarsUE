"""NS_FusionCannon art (original, procedural). python gen.py
Channel layout (meteor/paintkit master): R erosion priority (1 = last), G heat, B dark-body opacity, A painted shading."""
import os, sys
D = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(D), "meteor"))
from paint import *
import importlib.util
_s = importlib.util.spec_from_file_location("metgen", os.path.join(os.path.dirname(D), "meteor", "gen.py"))
MG = importlib.util.module_from_spec(_s); _s.loader.exec_module(MG)
TX, MS = os.path.join(D, "textures"), os.path.join(D, "meshes")


def ring():
    """Charge ring seen from below/above: crisp outer line, segmented inner band with ticks, a dashed faint inner circle.
    Dark band behind the lines so the ring reads against a bright floor."""
    n = 1024
    X, Y = grid(n)
    r, a = np.sqrt(X * X + Y * Y), (np.arctan2(Y, X) / 6.2832 + .5)
    nn = nz(X * 3, Y * 3, 1)
    outer = np.exp(-((r - .86) / .0035) ** 2)
    segm = smooth(.03, .06, (a * 8) % 1) * smooth(.97, .94, (a * 8) % 1)
    band = (np.exp(-((r - .74) / .0028) ** 2) + np.exp(-((r - .78) / .0028) ** 2)) * segm
    tk = smooth(.6, .8, np.abs(((a * 64) % 1) - .5) * 2) * smooth(.79, .80, r) * smooth(.845, .835, r)
    dsh = smooth(.4, .5, (a * 40) % 1) * smooth(.9, .8, (a * 40) % 1)
    inner = np.exp(-((r - .62) / .0025) ** 2) * dsh * .7
    lines = np.clip(outer + band * .85 + tk * .8 + inner, 0, 1)
    heat = lines * (.8 + .3 * nn)
    body = np.clip(blur(lines, 4) * 1.6, 0, 1) * smooth(.55, .62, r) * smooth(.95, .9, r)
    save(TX, "T_Pu_Ring", np.clip(.5 + .5 * nz(X * 4, Y * 4, 2), 0, 1), heat, body, np.ones_like(r))


def column():
    """Plasma column (v 0 sky .. 1 ground): white core, streaky sheath, dark edge fringe, ground flare."""
    x, y = grid(256, 1024)
    v = (y + 1) / 2
    st = nz(x * .8, v * .12, 2); st2 = nz(x * 2.2 + .3, v * .2 + .4, 3)
    w = .22 + .03 * (nz(v * 1.5, .5, 1) - .5)
    core = np.exp(-(np.abs(x) / w) ** 2)
    sheath = np.exp(-(np.abs(x) / .50) ** 2) * (.25 + .55 * smooth(.5, .8, st2))
    flare = np.exp(-((v - .97) / .05) ** 2) * np.exp(-(np.abs(x) / .7) ** 2) * .5
    top = smooth(.0, .12, v)
    heat = np.clip((core * (.8 + .3 * st) + sheath * .55) * top + flare, 0, 1) * smooth(1., .9, np.abs(x)) * smooth(1., .985, v)
    edge = smooth(.45, .62, np.abs(x)) * smooth(.95, .78, np.abs(x)) * (.55 + .45 * st)
    body = np.clip(edge * .85 + core * .15, 0, 1) * top * smooth(1., .97, v)
    save(TX, "T_Pu_Column", np.clip(.3 + .5 * st + .2 * (1 - np.abs(x)), 0, 1), heat, body, .5 + .5 * st)


def crater():
    """Fresh glass crater: glossy dark disc with ripple rings frozen into it, hot rim, radial cracks running out into the floor."""
    n = 1024
    X, Y = grid(n)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X)
    nn = nz(X * 2, Y * 2, 1)
    rr = r + .03 * (nn - .5)
    disc = smooth(.66, .60, rr)
    rip = sum(np.exp(-((rr - c) / w) ** 2) * k for c, w, k in ((.21, .010, .35), (.38, .012, .25), (.52, .014, .2)))
    rim = np.exp(-((rr - .64) / .035) ** 2)
    e, cell = MG.web(X * 1.1, Y * 1.1, 4, 60, .55)
    crack = np.exp(-(e / (.004 + .012 * np.clip(1 - r, 0, 1))) ** 2) * smooth(.15, .45, r) * smooth(.98, .75, r)
    pit = np.exp(-(r / .10) ** 2)
    heat = np.clip(rip * disc + rim * (.25 + .5 * smooth(.35, .7, nz(a * 1.3, .5, 2))) + crack * .8 + pit * .9, 0, 1)
    outer = smooth(.98, .80, r) * smooth(.55, .75, r) * (.35 + .3 * nn)
    body = np.clip(np.maximum(disc * .9, outer), 0, 1)
    gloss = np.exp(-(((a + 2.3) % 6.2832 - 3.1416) / .5) ** 2) * np.exp(-((r - .40) / .12) ** 2)
    shade = np.clip(.25 + .2 * nn + .9 * gloss, 0, 1)
    ero = np.clip(1.05 - r * .9 + .25 * (nz(X * 3, Y * 3, 2) - .5), 0, 1)
    save(TX, "T_Pu_Crater", ero, heat, body, shade)


def crown_tex():
    """Molten splash strip (v 0 tip .. 1 base): hot base and hot droplet tip, streaky cooler middle."""
    x, y = grid(256, 512)
    v = (y + 1) / 2
    fib = nz(x * .7, v * .4, 2)
    w = .25 + .65 * v ** 1.3
    bulb = np.exp(-((x / .45) ** 2 + ((v - .06) / .05) ** 2))
    f = np.maximum(1 - np.abs(x) / w + (fib - .5) * .5, bulb * 1.2)
    body = smooth(0, .3, f) * smooth(1, .9, v)
    heat = np.clip((.35 + .5 * fib) * smooth(.1, .8, f) + .55 * smooth(.6, 1, v) + .7 * bulb, 0, 1) * body
    save(TX, "T_Pu_Crown", np.clip(.3 + .5 * v + .3 * (fib - .5), 0, 1), heat, body * .6, .4 + .6 * fib)


def drop():
    """Molten drop: round hot head at v=0, short tapering tail."""
    x, y = grid(128, 256)
    v = (y + 1) / 2
    head = np.clip(1 - np.sqrt((x / .7) ** 2 + ((v - .17) / .17) ** 2), 0, 1)
    w = .6 * (1 - v) ** 1.3
    tail = np.clip(1 - np.abs(x) / np.maximum(w, 1e-3), 0, 1) * smooth(.1, .2, v)
    f = np.maximum(head * 1.6, tail)
    body = smooth(0, .25, f) * .5
    heat = np.clip(smooth(.0, .9, f), 0, 1)
    save(TX, "T_Pu_Drop", np.clip(f, 0, 1), heat, body, np.ones_like(f))


def puffs():
    cs = [puff_cell(512, s, veins=.2, crisp=.08) for s in (111, 112, 113, 114)]
    save(TX, "T_Pu_Puff", *[atlas([c[i] for c in cs], 2) for i in range(4)], half=True)


def crown_mesh():
    """Splash coronet: 26 tapered strips rising from a ring and flaring outward, heights varied (unit ~100 cm across)."""
    rnd = random.Random(17)
    m = Mesh()
    cnt = 26
    for i in range(cnt):
        a = (i + rnd.uniform(-.3, .3)) / cnt * 6.2832
        c, s = math.cos(a), math.sin(a)
        H = rnd.uniform(38, 70); out = rnd.uniform(10, 22)
        sp = []
        for k in range(9):
            t = k / 8
            rr = 30 + out * t ** 1.4
            sp.append((c * rr, s * rr, H * t))
        ww = rnd.uniform(4.0, 6.5)
        strip(m, sp, lambda i_, c=c, s=s: (-s, c, 0.), lambda t, ww=ww: ww * (1 - .7 * t) + .8, 0.0, 1.0)
    MG.write_mesh(m, MS, "SM_Pu_Crown")


if __name__ == "__main__":
    ring(); column(); crater(); crown_tex(); drop(); puffs(); MG.sparks_tex(TX, "T_Pu_"); crown_mesh()
