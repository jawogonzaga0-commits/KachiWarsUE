"""NS_HammerQuake art (original, procedural). python gen.py"""
import os, sys
D = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(D), "meteor"))
from paint import *
import importlib.util
_s = importlib.util.spec_from_file_location("metgen", os.path.join(os.path.dirname(D), "meteor", "gen.py"))
MG = importlib.util.module_from_spec(_s); _s.loader.exec_module(MG)
TX, MS = os.path.join(D, "textures"), os.path.join(D, "meshes")


def flower():
    """Overlapping pointed petals, painted outer ring first. Dark streaky interiors, thin partly lit gold rims."""
    n = 2048
    X, Y = grid(n)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X) / 6.2832 + .5
    FX, FY = X, Y
    HEAT = np.zeros_like(X); OP = np.zeros_like(X); SHADE = np.full_like(X, .4)
    rnd = random.Random(12)
    WX = .030 * (nz(X * 1.4, Y * 1.4, 0) - .5) * 2; WY = .030 * (nz(X * 1.4 + .5, Y * 1.4, 1) - .5) * 2
    for ring_i, (cnt, r0, L0, L1, W) in enumerate(((19, .30, .50, .66, .105), (16, .22, .36, .50, .100), (12, .12, .26, .36, .085), (8, .03, .20, .28, .075))):
        order = list(range(cnt)); rnd.shuffle(order)
        for i in order:
            ang = (i + rnd.uniform(-.28, .28)) / cnt * 6.2832 + ring_i * .4
            L = rnd.uniform(L0, L1); w0 = W * rnd.uniform(.8, 1.35); bend = rnd.uniform(-.25, .25)
            c, s = math.cos(ang), math.sin(ang)
            ex, ey = [r0 * c, (r0 + L) * c], [r0 * s, (r0 + L) * s]      # work inside the petal's box only
            px = lambda q: int(np.clip((q + 1) / 2 * n, 0, n))
            bx = np.s_[px(min(ey) - .2):px(max(ey) + .2), px(min(ex) - .2):px(max(ex) + .2)]
            X, Y, wx, wy, heat, op, shade = (z[bx] for z in (FX, FY, WX, WY, HEAT, OP, SHADE))
            dx, dy = X + wx - r0 * c, Y + wy - r0 * s
            t = (dx * c + dy * s) / L
            q = (-dx * s + dy * c) - bend * L * t * t * .35
            tc = np.clip(t, 0, 1)
            prof = np.clip(np.sin(np.pi * tc ** 1.15), 0, 1) ** .62
            d = (w0 * prof - np.abs(q)) / w0
            d = np.where((t > 0) & (t < 1), d, -1)
            ins = smooth(0, .05, d)
            if not ins.any():
                continue
            seed = rnd.random() * 7
            lit = smooth(.40, .70, nz(tc * .55 + seed, np.where(q > 0, .2, .7) + seed, 1) * .8 + .50 * tc - .20)
            width = .030 + .34 * tc ** 3.0 * lit
            rim = np.exp(-(np.clip(d, 0, 9) / width) ** 1.3) * (.05 + 1.0 * lit)
            flick = smooth(.35, 1.1, tc + .6 * (nz(q / w0 * .5 + seed, tc * .22, 2) - .5)) * smooth(.5, .8, nz(q / w0 * .8 + seed, tc * .18, 3)) * .22 * lit
            h = np.clip(rim + flick, 0, 1)
            st = nz(q / w0 * .6 + seed, tc * .25 + seed, 3)
            HEAT[bx] = heat * (1 - ins) + h * ins
            o = (.62 + .36 * st) * (1 - .45 * smooth(.75, 1, tc) * (1 - h))
            OP[bx] = np.maximum(op * (1 - ins), 0) + np.maximum(op * .5, o) * ins
            SHADE[bx] = shade * (1 - ins) + (.10 + .45 * st + .25 * tc) * ins
    ero = np.clip(.95 - r * .55 + .75 * (nz(a * 6, r * .5, 1) - .5), 0, 1)
    lim = smooth(1., .93, r)
    heat, op, shade = HEAT, OP, SHADE
    save(TX, "T_Ham_Flower", ero, heat * lim, op * lim, shade, half=True)


def fringe():
    """Motion-blurred brush strokes flung outwards from under the petals."""
    X, Y = grid(1024)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X) / 6.2832 + .5
    aw = a + .010 * (nz(a * 3, r * .8, 0) - .5)
    s1 = nz(aw * 13, r * .10, 2); s2 = nz(aw * 37, r * .22 + .3, 3); clump = nz(aw * 5, .37, 0)
    s = np.clip(s1 * .6 + s2 * .4, 0, 1)
    tip = .62 + .38 * smooth(.25, .75, clump * .6 + s * .5)
    prof = smooth(.42, .60, r) * smooth(tip, tip - .20, r)
    str_ = smooth(.46, .74, s)
    heat = np.clip(str_ * prof * (.25 + .75 * smooth(.45, .66, clump)), 0, 1) * smooth(1, .95, r)
    dark = np.clip(smooth(.30, .6, s2) * prof * .8, 0, 1) * smooth(1, .95, r)
    save(TX, "T_Ham_Fringe", np.clip(.25 + .75 * s, 0, 1), heat, dark, s1)


def cracks():
    X, Y = grid(1024)
    r, a = np.sqrt(X * X + Y * Y), np.arctan2(Y, X) / 6.2832 + .5
    e, cell = MG.web(X, Y, 17, 95, .80, warp=.022)
    e2, _ = MG.web(X * 1.9, Y * 1.9, 23, 110, .6, warp=.02)
    thick = .45 + .75 * smooth(.5, .8, nz(X * 1.1, Y * 1.1, 0))
    lw = (0.0045 + .011 * np.clip(1 - r, 0, 1) ** 2) * thick
    main = np.exp(-(np.clip(e, 0, 9) / lw) ** 1.6)
    fine = np.exp(-(np.clip(e2, 0, 9) / .010) ** 1.6) * smooth(.48, .22, r) * .75
    reach = .62 + .42 * (nz(a * 8, .3, 1) - .35)
    lim = smooth(reach + .04, reach - .12, r)
    core = np.exp(-(r / .10) ** 2) * .8
    h = np.clip((main + fine), 0, 1) * lim
    glow = np.clip(blur(h, 9) * 1.5, 0, .40) * lim
    heat = np.clip(h + glow + core, 0, 1)
    ero = np.clip(1.0 - r * 1.25 + .28 * (nz(X * 2, Y * 2, 2) - .5), 0, 1)
    save(TX, "T_Ham_Crack", ero, heat, np.clip(h * .6 + core * .4, 0, 1), np.ones_like(r))


def pillar():
    x, y = grid(256, 1024)
    v = (y + 1) / 2         # 0 top .. 1 ground
    st = nz(x * .9, v * .10, 2); st2 = nz(x * 2.6 + .3, v * .16 + .4, 3)
    w = .20 + .10 * smooth(.75, 1., v) + .05 * (nz(v * 1.2, .5, 1) - .5)
    core = np.exp(-(np.abs(x) / w) ** 2.2)
    hair = smooth(.62, .85, st2) * np.exp(-(np.abs(x) / .55) ** 2) * smooth(.0, .5, v + .35 * (st - .5)) * .8
    top = smooth(.0, .55, v + .7 * (st - .5) - .4 * np.abs(x))
    flare = np.exp(-(((v - .93) / .05) ** 2)) * np.exp(-(np.abs(x) / .6) ** 2) * .35
    heat = np.clip((core * (.45 + .75 * st) + hair * .55) * top + flare, 0, 1) * smooth(1., .80, np.abs(x)) * smooth(1., .95, v)
    save(TX, "T_Ham_Pillar", np.clip(.2 + .4 * v + .4 * st, 0, 1), heat, heat * .35, st)


def needle():
    cs = [flame_cell(256, 1024, s, lean=l, fat=.5, split=.55, both=True) for s, l in ((31, .15), (32, -.2), (33, 0.), (34, .1))]
    save(TX, "T_Ham_Needle", *[atlas([c[i] for c in cs], 4) for i in range(4)], half=True)


def puffs():
    cs = [puff_cell(1024, s, veins=.5, crisp=.09) for s in (41, 42, 43, 44)]
    save(TX, "T_Ham_Puff", *[atlas([c[i] for c in cs], 2) for i in range(4)], half=True)


if __name__ == "__main__":
    flower(); fringe(); cracks(); pillar(); needle(); puffs(); MG.sparks_tex(TX, "T_Ham_")
    rock(MS, "SM_Ham_Chunk1", 51, .7); rock(MS, "SM_Ham_Chunk2", 52, .9)
