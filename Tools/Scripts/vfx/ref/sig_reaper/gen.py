"""NS_ReaperVerdict art (original, procedural). python gen.py [preview.png]
R erosion priority (1 = last to go), G heat, B dark body, A shading."""
from siggen import *


def crescent():
    """The swept scythe path: tall '(' shaped crescent. Razor rim on the outer (right) curve, crimson-black body inside,
    soul fibres trailing. v = 0 top (drawn first) .. 1 bottom (blade arrives at the ground)."""
    X, Y = grid(1024)
    cx, ro = -1.0, 1.15
    r = np.sqrt((X - cx) ** 2 + Y ** 2)
    t = np.clip((Y + .93) / 1.86, 0, 1)
    prof = np.clip(np.sin(np.pi * t ** 1.36), 0, 1) ** .85
    th = .44 * prof + 1e-3
    d = ro - r + .012 * (nz(t * 3, .3, 1) - .5)
    fib = nz(d * 3.2 + .08 * nz(t * 2, .7, 0), t * .55, 2)
    fib2 = nz(d * 7.0, t * .9 + .4, 3)
    f = 1 - d / th
    ff = f + (fib - .55) * .9 * smooth(.05, .5, d / th)
    inside = (d > -.004) & (t > 0) & (t < 1)
    body = smooth(.0, .22, ff) * smooth(-.006, .006, d) * inside * (.55 + .45 * prof)
    rim = np.exp(-(np.abs(d) / (.006 + .012 * prof)) ** 1.5) * (.25 + .75 * prof ** .5) * (t > 0) * (t < 1)
    streak = smooth(.58, .8, fib2) * body * .35
    heat = np.clip(rim * 1.0 + .40 * np.exp(-np.clip(d, 0, 9) / .05) * body + streak + .12 * body * smooth(.5, 1, t), 0, 1)
    ero = np.clip(.15 + .55 * t + .25 * (fib - .5) + .25 * np.clip(f, 0, 1), 0, 1)
    shade = np.clip(.35 + .65 * np.clip(f, 0, 1) - .3 * (fib2 - .5), 0, 1)
    save(TX, "T_Rp_Crescent", ero, heat, np.clip(body + rim * .5, 0, 1), shade)


def blade():
    """Spectral scythe: long snath (handle) and a hooked blade at its top, sharp edge on the inner (concave) curve."""
    X, Y = grid(1024)
    B = np.zeros_like(X); H = np.zeros_like(X)
    # snath: slightly bent pole from bottom right to the blade heel
    f, t, s = stroke(X, Y, .30, .96, math.atan2(-1.74, -.22), 1.76, .032, bend=.04, prof=lambda q: np.ones_like(q) * (1 - .25 * q),
                     ragged=.12, freq=3, seed=1.3)
    B = np.maximum(B, smooth(0, .25, f)); H = np.maximum(H, np.exp(-((1 - f) / .18) ** 2) * .0 + smooth(.0, .3, f) * (1 - f) * .9 * .5)
    # blade: arc around (cx, cy) from the heel (angle a0) to the tip (a1), width tapers to the tip
    cx, cy, R0 = -.12, .04, .84
    r = np.sqrt((X - cx) ** 2 + (Y - cy) ** 2)
    a = np.arctan2(Y - cy, X - cx)
    a0, a1 = math.radians(-74), math.radians(-168)
    u = np.clip((a0 - a) / (a0 - a1), -.2, 1.2)                 # 0 heel .. 1 tip
    inb = (u >= 0) & (u <= 1)
    w = .20 * np.clip(1 - u, 0, 1) ** .75 + .004
    d = R0 - r                                                    # 0 at the back (outer) edge, w at the cutting edge
    q = d / w
    blade_f = np.clip(np.minimum(q, 1 - q) * 2, 0, 1) * inb
    tex = nz(u * 2.5, q * .6, 2)
    bm = smooth(0, .12, blade_f)
    edge = np.exp(-((1 - q) / .09) ** 2) * (q < 1.15) * (q > .4) * inb * (.4 + .6 * smooth(1, .3, u))
    back = np.exp(-(q / .08) ** 2) * inb * .45
    B = np.maximum(B, bm * (.85 + .15 * tex))
    H = np.maximum(H, np.clip(edge * 1.0 + back * .5 + bm * .10 * smooth(.6, .8, tex), 0, 1))
    # collar where blade meets the snath
    rc = np.sqrt((X - .04) ** 2 + (Y + .78) ** 2)
    col = smooth(.075, .045, rc)
    B = np.maximum(B, col); H = np.maximum(H, col * .35 + np.exp(-((rc - .06) / .01) ** 2) * .6)
    rr = np.sqrt(X * X + Y * Y)
    ero = np.clip(.35 + .4 * smooth(1.0, .2, rr) + .35 * (nz(X * 1.4, Y * 1.4, 1) - .5), 0, 1)
    lim = smooth(1, .96, np.maximum(np.abs(X), np.abs(Y)))
    save(TX, "T_Rp_Blade", ero, H * lim, np.clip(B, 0, 1) * lim, np.clip(.4 + .6 * tex, 0, 1))


def scar():
    """Ground cut line along V (256 x 1024): jagged dark slit, red-hot lips, little side cracks, soft dark scorch."""
    w_, h_ = 256, 1024
    X, Y = grid(w_, h_)
    v = (Y + 1) / 2
    prof = np.clip(np.sin(np.pi * v), 0, 1)
    cxl = .10 * (nz(v * 2.2, .2, 0) - .5) + .05 * (nz(v * 7, .6, 1) - .5)
    dx = X - cxl
    hw = .16 * prof ** .7 + .01
    slit = np.clip(1 - np.abs(dx) / hw, 0, 1)
    lips = np.exp(-((np.abs(dx) - hw * .85) / (.05 + .03 * prof)) ** 2) * prof ** .5
    rnd = random.Random(5)
    cr = np.zeros_like(X)
    for _ in range(16):
        v0 = rnd.uniform(.1, .9); sd = rnd.choice((-1, 1)); L = rnd.uniform(.25, .7)
        ang = math.atan2(rnd.uniform(-.6, .6), sd * 1.0)
        f, t, s = stroke(X * .25, Y, .25 * (sd * .1), v0 * 2 - 1, ang, L * .25, .010, prof=lambda q: (1 - q) ** 1.2, ragged=.5, freq=4, seed=rnd.random() * 9)
        cr = np.maximum(cr, smooth(0, .4, f) * math.sin(math.pi * v0) ** .5)
    halo = np.exp(-(dx / (.55 * prof + .05)) ** 2) * prof ** .6 * (.7 + .3 * nz(X * .6, v * 3, 2))
    heat = np.clip(lips * .95 + cr * .7 + smooth(.3, 1, slit) * .18 * ridge(v * 4, X * .5, 3, 4.), 0, 1)
    body = np.clip(smooth(0, .2, slit) * 1.0 + cr * .6 + halo * .45, 0, 1)
    ero = np.clip(.15 + .7 * prof + .4 * slit - .2 * np.abs(X) + .25 * (nz(X * 2, v * 4, 1) - .5), 0, 1)
    lim = smooth(1, .92, np.abs(X)) * smooth(0, .04, v) * smooth(1, .96, v)
    save(TX, "T_Rp_Scar", ero, heat * lim, body * lim, np.clip(.3 + .7 * (1 - slit), 0, 1))


def wisps():
    """Soul wisps: 2 x 2 atlas of tall flame-like tongues, tip up (v = 0 leads), dark body, thin crimson core."""
    cs = []
    for k, (l, f, sp) in enumerate(((.25, .55, 1.2), (-.30, .48, 1.3), (.12, .62, 1.0), (-.10, .42, 1.4))):
        e, h, b, fib = flame_cell(256, 1024, 31 + k, lean=l, fat=f, split=sp)
        cs.append((e, np.clip(h * .62, 0, 1), b, fib))
    save(TX, "T_Rp_Wisp", *[atlas([c[i] for c in cs], 2) for i in range(4)])


def pool():
    """Soul pool: ragged dark ink splat with tendrils, crimson veins and a hot ragged rim."""
    X, Y = grid(1024)
    r = np.sqrt(X * X + Y * Y)
    rnd = random.Random(9)
    M = smooth(.42, .30, r + .12 * (nz(X * 1.2, Y * 1.2, 1) - .5))
    for i in range(15):
        a = (i + rnd.uniform(-.4, .4)) / 15 * 2 * math.pi
        f, t, s = stroke(X, Y, .25 * math.cos(a), .25 * math.sin(a), a + rnd.uniform(-.2, .2), rnd.uniform(.35, .70), rnd.uniform(.05, .10),
                         bend=rnd.uniform(-.2, .2), prof=lambda q: (1 - q) ** .9, ragged=.5, freq=4, seed=rnd.random() * 9)
        M = np.maximum(M, smooth(0, .25, f))
    M *= smooth(1, .93, r)
    g = blur(M, 6)
    rim = np.clip(smooth(.1, .5, g) * (1 - smooth(.6, .95, g)), 0, 1)
    veins = ridge(X * .9, Y * .9, 3, 6.) * smooth(.5, .9, g)
    heat = np.clip(rim * .75 + veins * .55, 0, 1) * smooth(0, .2, M + rim * .5)
    ero = np.clip(1 - r * .9 + .3 * (nz(X * 1.5, Y * 1.5, 2) - .5), 0, 1)
    save(TX, "T_Rp_Pool", ero, heat, np.clip(M * .95 + rim * .3, 0, 1), np.clip(.4 + .6 * nz(X, Y, 0), 0, 1))


def puffs():
    cs = [puff_cell(512, s, veins=.6, crisp=.03) for s in (41, 42, 43, 44)]
    save(TX, "T_Rp_Puff", *[atlas([c[i] for c in cs], 2) for i in range(4)], half=True)


if __name__ == "__main__":
    crescent(); blade(); scar(); wisps(); pool(); puffs()
    needle_spark("T_Rp_")
    star4("T_Rp_Star", lx=.42, ly=.97, wx=.07, wy=.10, core=.09, body=.15)
    strip_mesh("SM_Rp_Strip")
    if len(sys.argv) > 1:
        from PIL import Image
        fs = sorted(f for f in os.listdir(TX) if f.endswith(".png"))
        W = Image.new("RGB", (4 * 300, 2 * 3 * 300 // 2 * 2), (40, 60, 90))
        for i, fn in enumerate(fs):
            im = Image.open(os.path.join(TX, fn)).convert("RGBA")
            a = np.asarray(im).astype(np.float32) / 255
            # preview: dark body over blue-grey, heat as red-white glow
            bg = np.array([.35, .42, .55])
            body = a[..., 2:3]; heat = a[..., 1:2]
            col = bg * (1 - body) + np.array([.06, .01, .01]) * body
            col = col + heat * np.array([1.0, .15, .1]) + np.clip(heat - .8, 0, 1) * 3
            img = Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8), "RGB")
            img.thumbnail((290, 290))
            W.paste(img, (i % 4 * 300, i // 4 * 300))
        W.save(sys.argv[1]); print(fs)
