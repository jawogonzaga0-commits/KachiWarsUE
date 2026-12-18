"""NS_MeteorCataclysm art: textures + meshes (original, procedural). python gen.py"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paint import *
TX, MS = os.path.join(HERE, "textures"), os.path.join(HERE, "meshes")


def sparks_tex(folder, pre):
    # needle spark (tip up) and a soft irregular ember
    x, y = grid(128, 512)
    v = (y + 1) / 2
    w = .30 * np.sin(np.pi * np.clip(v, 0, 1) ** .6) ** 1.3
    f = np.clip(1 - np.abs(x) / np.maximum(w, 1e-3), 0, 1)
    save(folder, pre + "Spark", f, smooth(0, .9, f) * (1.1 - .75 * v), smooth(0, .4, f) * .25, np.ones_like(f))
    x, y = grid(128)
    r = np.sqrt(x * x + y * y)
    g = np.exp(-r * r * 26) + .30 * np.exp(-r * r * 5) * smooth(1, .5, r)
    save(folder, pre + "Ember", np.clip(1 - r, 0, 1), g, np.exp(-r * r * 30) * .5, np.ones_like(g))


def tongues():
    cs = [flame_cell(512, 1024, s, lean=l, fat=f, split=sp) for s, l, f, sp in ((1, .18, .60, 1.), (2, -.22, .52, 1.2), (3, .10, .68, .9), (4, -.12, .46, 1.3))]
    save(TX, "T_Met_Tongue", *[atlas([c[i] for c in cs], 4) for i in range(4)], half=True)


def puffs():
    cs = [puff_cell(1024, s) for s in (11, 12, 13, 14)]
    save(TX, "T_Met_Puff", *[atlas([c[i] for c in cs], 2) for i in range(4)], half=True)


def ring():
    x, y = grid(1024)
    r, a = np.sqrt(x * x + y * y), np.arctan2(y, x) / 6.2832 + .5
    n1 = nz(a * 3, r * .8, 1); n2 = nz(a * 9, r * 1.4, 2); n3 = nz(a * 5, .3, 0)
    # flame licks leaning round the ring, hot thin inner edge
    sw = nz((a + (r - .74) * .35) * 14, r * .35, 2)
    out = r - .74 - .02 * (n3 - .5)
    lick = np.clip(1 - out / (.03 + .22 * sw ** 1.6), 0, 1) * smooth(-.012, .0, out)
    inner = np.exp(-np.clip(-out, 0, 1) / .10) * (out < 0) * (.15 + .5 * n2)
    line = np.exp(-(out / .010) ** 2) * (.55 + .6 * n2)
    thin = np.exp(-((r - .52) / .0055) ** 2) * smooth(.40, .6, nz(a * 4, .7, 0)) * .6
    spokes = smooth(.72, .95, nz(a * 24, r * .25 + .2, 3)) * smooth(.25, .5, r) * smooth(.74, .55, r) * .35
    heat = np.clip(lick ** 1.4 * .8 + line + inner * .6 + thin + spokes, 0, 1.0) * smooth(1, .95, r)
    dark = np.clip(smooth(.80, .55, r) * .30 + smooth(.1, .5, lick) * .45, 0, 1) * smooth(1, .95, r)
    save(TX, "T_Met_Ring", np.clip(.3 + .7 * n1 - .2 * lick, 0, 1), heat, dark, n2)


def web(x, y, seed, count, pw, warp=.05, lw=.010):
    """Crack web: voronoi walls, denser towards the centre."""
    rnd = random.Random(seed)
    pts = []
    for i in range(count):
        rr = ((i + .5) / count) ** pw
        a = i * 2.39996 + rnd.uniform(-.5, .5)
        pts.append((rr * 1.05 * math.cos(a), rr * 1.05 * math.sin(a)))
    wx = x + warp * (nz(x * 1.5, y * 1.5, 0) - .5) * 2 + warp * .5 * (nz(x * 4, y * 4, 1) - .5) * 2
    wy = y + warp * (nz(x * 1.5 + .4, y * 1.5, 1) - .5) * 2 + warp * .5 * (nz(x * 4 + .3, y * 4, 2) - .5) * 2
    d1, d2, cell = voronoi(wx, wy, pts)
    e = (d2 - d1)
    return e, cell


def ground():
    x, y = grid(1024)
    r, a = np.sqrt(x * x + y * y), np.arctan2(y, x) / 6.2832 + .5
    e, cell = web(x, y, 5, 120, .62)
    lw = .006 + .022 * np.clip(1 - r, 0, 1) ** 1.5
    crack = np.exp(-(e / lw) ** 2)
    halo = np.exp(-e / .05) * .35
    pick = smooth(.38, .62, nz(x * .8, y * .8, 0) + .35 * (1 - r) - .05)
    spl = nz(a * 7, r * .25, 2) * .55 + nz(a * 19, r * .2, 3) * .45      # radial splatter
    edge = .52 + .52 * (spl - .28)
    body = smooth(edge + .10, edge - .10, r)
    heat = np.clip((crack + halo) * pick, 0, 1) * smooth(.92, .45, r)
    blast = smooth(edge + .02, edge - .05, r) - smooth(edge - .03, edge - .16, r)
    heat = np.clip(heat + np.clip(blast, 0, 1) * smooth(.45, .75, nz(a * 5, .5, 1)) * .5, 0, 1)
    ero = np.clip(1.05 - r * .9 + .35 * (nz(x * 1.2, y * 1.2, 1) - .5), 0, 1)
    save(TX, "T_Met_Ground", ero, heat, body * (.70 + .3 * cell), .25 + .6 * cell)


def comet():
    x, y = grid(512, 1024)
    v = (y + 1) / 2     # 0 = head (points along velocity), 1 = tail end
    e = np.clip(v, 0, 1)
    w = .60 * np.sqrt(np.clip(1 - ((.16 - np.minimum(e, .16)) / .16) ** 2, 0, 1)) * (1 - .62 * smooth(.16, 1., e))
    fib = nz(x * .55 + .2 * (nz(v, .2, 1) - .5), v * .45, 2); fine = nz(x * 1.8, v * 1.1, 3)
    f = 1 - np.abs(x + .12 * (nz(v * .8, .6, 0) - .5) * e) / np.maximum(w, 1e-3)
    f = f + (fib - .55) * 1.5 * smooth(.05, .5, e) + (fine - .5) * .5 * smooth(.1, .5, e) - smooth(.7, 1, e) * .8
    lim = smooth(.99, .85, np.abs(x)) * smooth(.0, .03, v) * smooth(1., .9, v)
    body = smooth(.05, .35, f) * lim
    rim = np.exp(-((f - .16) / .10) ** 2) * smooth(.35, .0, e)
    heat = np.clip((.25 + .9 * smooth(.1, 1.1, f) * (1 - .75 * e) + rim * .6) * (.6 + .6 * fib), 0, 1) * body
    save(TX, "T_Met_Comet", np.clip(f * .5 + .5 * fib, 0, 1), heat, body, fib)


def front_tex():
    x, y = grid(1024, 512)
    u, v = (x + 1) / 2, (y + 1) / 2         # u around (tileable), v 0 = top pole
    w = .12 * (nz(u * 2, v, 0) - .5)
    ve = ridge(u * 3 + w, v * 1.4 + w, 1, 9.) + .7 * ridge(u * 6 + w, v * 2.6, 3, 10.)
    pick = smooth(.42, .70, nz(u * 2, v * .8 + .3, 2))
    body = np.clip(.35 + .75 * nz(u * 3, v * 1.2, 0), 0, 1)
    # ragged base: the dome's ground edge dissolves first, so no clean ellipse outline
    edge = .80 + .14 * nz(u * 7, .3, 1)
    fade = smooth(1.0, edge, v)
    heat = np.clip(ve * pick * .8 + .22 * nz(u * 4, v * 1.6, 1) ** 2, 0, 1) * fade
    ero = np.clip(.15 + .85 * nz(u * 3, v * 1.3, 2), 0, 1) * (.35 + .65 * fade)
    save(TX, "T_Met_Front", ero, heat, body * .8 * fade, nz(u * 4, v * 1.7, 3))


def crown():
    """Splash crown: 34 tapered strips that leave a ring, curve outwards and lift at the tips (a bowl, not a ball)."""
    rnd = random.Random(3)
    m = Mesh()
    for layer, (cnt, r0, L0, L1, el0, el1, w) in enumerate(((20, 12, 30, 44, 8, 26, 9.5), (14, 8, 26, 40, 34, 58, 9.0))):
        for i in range(cnt):
            a = (i + rnd.uniform(-.3, .3)) / cnt * 6.2832
            el = math.radians(rnd.uniform(el0, el1)); L = rnd.uniform(L0, L1)
            c, s = math.cos(a), math.sin(a)
            sp = []
            for k in range(9):
                t = k / 8
                ee = el * (1.25 - .75 * t) - .22 * t * (layer == 0)
                rr = r0 + L * t * math.cos(ee)
                sp.append((c * rr, s * rr, 1.5 + L * t * math.sin(ee)))
            tw = rnd.uniform(-.5, .5)
            side = (-s * math.cos(tw), c * math.cos(tw), math.sin(tw))
            ww = w * rnd.uniform(.8, 1.35)
            cell = rnd.randrange(4)
            strip(m, sp, lambda i_, side=side: side, lambda t, ww=ww: ww * (.8 + .5 * t), cell / 4 + .004, (cell + 1) / 4 - .004)
    write_mesh(m, MS, "SM_Met_Crown")


def front_mesh():
    """Billowing dome: lobed radius, smooth normals so a fresnel rim outlines the lobes."""
    rnd = random.Random(8)
    dirs = []
    for i in range(46):
        a = i * 2.39996; z = (i + .5) / 46
        rr = math.sqrt(1 - z * z)
        dirs.append((rr * math.cos(a), rr * math.sin(a), z, rnd.uniform(.16, .40)))
    S, T = 112, 34
    def rad(d):
        b = 0
        for (x, y, z, w) in dirs:
            q = 1 - (d[0] * x + d[1] * y + d[2] * z)
            b = max(b, math.sqrt(max(0, 1 - q / (w * .62))) * w)
        return 39 + 30 * b
    P = []
    for j in range(T + 1):
        el = j / T * math.pi / 2 * .995
        row = []
        for i in range(S):
            a = i / S * 2 * math.pi
            d = (math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el))
            r = rad(d)
            row.append((d[0] * r, d[1] * r, d[2] * r * .72))
        P.append(row)
    m = Mesh(); idx = []
    for j in range(T + 1):
        ids = []
        for i in range(S + 1):
            g = lambda jj, ii: P[min(max(jj, 0), T)][ii % S]
            u = [g(j, i + 1)[k] - g(j, i - 1)[k] for k in range(3)]; w = [g(j + 1, i)[k] - g(j - 1, i)[k] for k in range(3)]
            n = (u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0])
            if j == T: n = (0, 0, 1)
            ids.append(m.vert(g(j, i), (i / S, 1 - j / T), n))
        idx.append(ids)
    for j in range(T):
        for i in range(S):
            a, b, c, d = idx[j][i], idx[j][i + 1], idx[j + 1][i + 1], idx[j + 1][i]
            m.tri(a, b, c); m.tri(a, c, d)
    write_mesh(m, MS, "SM_Met_Front")


if __name__ == "__main__":
    sparks_tex(TX, "T_Met_"); tongues(); puffs(); ring(); ground(); comet(); front_tex()
    crown(); front_mesh(); rock(MS, "SM_Met_Rock", 21, 1.0); rock(MS, "SM_Met_Chunk", 33, .75)
