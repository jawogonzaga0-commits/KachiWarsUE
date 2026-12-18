"""NS_PredatorClaws art (original, procedural). python gen.py [preview.png]
R erosion priority (1 = last to go), G heat, B dark body, A shading. Long textures run along V (v = 0 = front / dash end)."""
from siggen import *


def gouge():
    """Torn-earth claw trench: pointed entry and exit, dark churned floor, ragged chunky lips that glow orange-hot,
    broken clods thrown just outside the lips."""
    X, Y = grid(256, 1024)
    v = (Y + 1) / 2
    t = 1 - v                                                     # 0 entry .. 1 exit
    prof = np.clip(np.sin(np.pi * np.clip(t, 0, 1) ** .75), 0, 1) ** .7
    w = .55 * prof + .005
    cl = .05 * (nz(t * 3, .2, 0) - .5)
    xs = X - cl
    chunk = nz(xs * 2.5, t * 14, 1)
    q = np.abs(xs) / w + .16 * (chunk - .5)
    floor_ = smooth(1.0, .85, q)
    lips = np.exp(-((q - .92) / .10) ** 2) * prof ** .5
    clods = smooth(.62, .75, nz(xs * 4.0 + 3, t * 22, 3)) * smooth(1.7, 1.05, q) * (q > 1.0) * prof
    groove = np.exp(-(xs / (.10 * prof + .01)) ** 2) * prof
    heat = np.clip(lips * .95 + clods * .45 + groove * .25 * smooth(.45, .8, nz(xs, t * 6, 2)), 0, 1)
    body = np.clip(floor_ * (.85 + .15 * chunk) + clods * .85 + lips * .4, 0, 1)
    shade = np.clip(.25 + .6 * (1 - floor_) + .4 * (chunk - .5) + .3 * clods, 0, 1)
    ero = np.clip(.2 + .6 * prof + .3 * (1 - np.clip(q, 0, 1.5) / 1.5) + .2 * (chunk - .5), 0, 1)
    lim = smooth(1, .93, np.abs(X)) * smooth(0, .02, v) * smooth(1, .98, v)
    save(TX, "T_Tg_Gouge", ero, heat * lim, body * lim, shade)


def rake():
    """Airborne claw streak: hooked sliver, sharp point at the front (v = 0), long thinning tail, hot cutting edge."""
    X, Y = grid(128, 1024)
    v = (Y + 1) / 2
    prof = smooth(0, .12, v) ** .7 * (1 - v) ** 1.2
    bend = .25 * (v - .1) ** 2
    xs = X - bend
    w = .75 * prof + .004
    q = xs / w
    m = smooth(1.0, .7, np.abs(q))
    edge = np.exp(-((q + .55) / .22) ** 2) * prof ** .3
    fib = nz(xs * 2, v * 4, 2)
    heat = np.clip(edge * 1.0 + m * .45 * (.6 + .4 * fib), 0, 1)
    body = np.clip(m * .45 * smooth(.2, .8, q * .5 + .5), 0, 1)
    save(TX, "T_Tg_Rake", np.clip(.3 + .7 * (1 - v) + .2 * (fib - .5), 0, 1), heat * m, body, np.ones_like(X))


def fur():
    """2 x 2 tufts of fur: thin curved strands that converge at the root (v = 1) and fan to dark tips (v = 0)."""
    cs = []
    for k in range(4):
        rnd = random.Random(70 + k)
        X, Y = grid(256, 512)
        H = np.zeros_like(X); B = np.zeros_like(X); R = np.zeros_like(X)
        for i in range(rnd.randint(6, 9)):
            a = math.radians(-90 + rnd.uniform(-14, 14))
            L = rnd.uniform(1.2, 1.85)
            f, tt, s = stroke(X, Y, rnd.uniform(-.08, .08), .92, a, L, rnd.uniform(.035, .07), bend=rnd.uniform(-.25, .25),
                              prof=lambda q: np.clip(q * 6, 0, 1) * (1 - q) ** .9, ragged=.25, freq=3, seed=rnd.random() * 9)
            hot = smooth(0, .6, f) * (1.0 - .8 * tt)
            H = np.maximum(H, hot * .9); B = np.maximum(B, smooth(0, .3, f) * (.4 + .6 * tt)); R = np.maximum(R, f * (1 - .7 * tt))
        cs.append((np.clip(R + .1, 0, 1), np.clip(H, 0, 1), np.clip(B, 0, 1), np.ones_like(X)))
    save(TX, "T_Tg_Fur", *[atlas([c[i] for c in cs], 2) for i in range(4)])


def puffs():
    cs = [puff_cell(512, s, veins=0., crisp=.03) for s in (61, 62, 63, 64)]
    save(TX, "T_Tg_Puff", *[atlas([c[i] for c in cs], 2) for i in range(4)], half=True)


if __name__ == "__main__":
    gouge(); rake(); fur(); puffs()
    needle_spark("T_Tg_")
    star4("T_Tg_Star", lx=.9, ly=.9, wx=.09, wy=.09, core=.10, body=.1)
    strip_mesh("SM_Tg_Strip")
    if len(sys.argv) > 1:
        from PIL import Image
        fs = sorted(f for f in os.listdir(TX) if f.endswith(".png"))
        W = Image.new("RGB", (4 * 300, 2 * 300), (40, 60, 90))
        for i, fn in enumerate(fs):
            a = np.asarray(Image.open(os.path.join(TX, fn)).convert("RGBA")).astype(np.float32) / 255
            bg = np.array([.35, .42, .55]); body = a[..., 2:3]; heat = a[..., 1:2]
            col = bg * (1 - body) + np.array([.06, .03, .01]) * body + heat * np.array([1.0, .4, .05]) + np.clip(heat - .8, 0, 1) * 3
            img = Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8), "RGB"); img.thumbnail((290, 290))
            W.paste(img, (i % 4 * 300, i // 4 * 300))
        W.save(sys.argv[1]); print(fs)
