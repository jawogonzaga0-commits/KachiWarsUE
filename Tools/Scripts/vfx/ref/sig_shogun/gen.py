"""NS_IaidoFlash art (original, procedural). python gen.py [preview.png]
R erosion priority (1 = last to go), G heat, B dark body, A shading. Long textures run along V (v = 0 = dash end / front)."""
from siggen import *


def line():
    """Razor line: hairline white core, thin glow, ends taper to needles."""
    X, Y = grid(128, 1024)
    v = (Y + 1) / 2
    prof = np.clip(np.sin(np.pi * v), 0, 1) ** .35
    core = np.exp(-(np.abs(X) / (.10 * prof + .005)) ** 2) * prof
    glow = np.exp(-(np.abs(X) / (.45 * prof + .01)) ** 1.5) * prof
    save(TX, "T_Sh_Line", np.clip(.5 + .5 * prof, 0, 1), np.clip(core * 1.0 + glow * .45, 0, 1), np.clip(glow * .08, 0, 1), np.ones_like(X))


def rift():
    """The opened cut: pointed lens, ragged torn lips (hot), crimson-black inside, torn fibres along the length."""
    X, Y = grid(256, 1024)
    v = (Y + 1) / 2
    prof = np.clip(np.sin(np.pi * v), 0, 1) ** .9
    w = .80 * prof + .004
    fib = nz(X * .6, v * 5.0, 2)
    rag = .10 * (nz(v * 9.0, np.sign(X) * .3 + .5, 1) - .5) + .08 * (fib - .5)
    q = np.abs(X) / w + rag
    inside = smooth(1.02, .90, q)
    lips = np.exp(-((q - .9) / .09) ** 2) * prof ** .4
    veins = smooth(.62, .85, nz(X * .8, v * 7.0, 3)) * smooth(.85, .3, q) * .35
    heat = np.clip(lips * .95 + veins + .08 * inside, 0, 1)
    body = np.clip(inside * (.75 + .25 * fib) + lips * .4, 0, 1)
    ero = np.clip(.25 + .6 * (1 - np.clip(q, 0, 1)) * prof ** .5 + .25 * (fib - .5), 0, 1)
    lim = smooth(1, .95, np.abs(X)) * smooth(0, .03, v) * smooth(1, .97, v)
    save(TX, "T_Sh_Rift", ero, heat * lim, body * lim, np.clip(.4 + .6 * fib, 0, 1))


def brush():
    """Sumi brush cut on the ground: blunt pressed start (v = 1), sharp flicked end (v = 0), dry-brush streaks in the tail,
    red-hot lips. The stroke is the dark contrast layer on the bright floor."""
    X, Y = grid(256, 1024)
    v = (Y + 1) / 2
    t = 1 - v                                             # 0 start .. 1 end
    prof = smooth(0, .07, t) ** .6 * (1 - t) ** .55 + .02
    w = .62 * prof
    bend = .10 * np.sin(np.pi * t) - .06 * t
    xs = X - bend
    hair = nz(xs * 1.8 / np.maximum(w, .05), t * .35, 2) * .6 + nz(xs * 4.0, t * .6, 3) * .4
    dry = smooth(.35, .95, t) * smooth(.55, .30, hair)           # gaps open toward the tail
    q = np.abs(xs) / np.maximum(w, 1e-3) + .12 * (nz(t * 8, np.sign(xs) * .4 + .5, 1) - .5)
    ink = smooth(1.0, .82, q) * (1 - dry) * smooth(0, .015, t)
    lips = np.exp(-((q - .9) / .1) ** 2) * (1 - dry) * smooth(0, .03, t) * (.5 + .5 * smooth(.2, .7, t))
    heat = np.clip(lips * .85 + ink * .10 * smooth(.6, .9, hair), 0, 1)
    body = np.clip(ink * (.80 + .2 * hair) + lips * .3, 0, 1)
    ero = np.clip(.3 + .5 * (1 - t) + .3 * (hair - .5) + .2 * (1 - np.clip(q, 0, 1)), 0, 1)
    lim = smooth(1, .95, np.abs(X)) * smooth(0, .02, v) * smooth(1, .98, v)
    save(TX, "T_Sh_Brush", ero, heat * lim, body * lim, np.clip(.35 + .65 * hair, 0, 1))


def petals():
    """2 x 2 sakura-like petals: soft oval, notch at the tip, darker vein toward the base."""
    cs = []
    for k, (ry, rx, notch, curl) in enumerate(((.85, .52, .16, .0), (.80, .45, .12, .15), (.88, .58, .2, -.12), (.75, .48, .10, .08))):
        X, Y = grid(256)
        xx = X - curl * (Y + 1) ** 2 * .5
        yy = Y + .05
        e = (xx / rx) ** 2 + (yy / ry) ** 2
        # widest toward the tip (top), pinched base
        pinch = 1 + .45 * smooth(-.2, .9, yy)
        e = (xx * pinch / rx) ** 2 + (yy / ry) ** 2
        cut = np.exp(-(xx / (notch * .55)) ** 2) * smooth(-.55, -.85, yy) * .9      # notch at the top
        m = smooth(1.0, .82, e + cut)
        vein = np.exp(-(xx / .05) ** 2) * smooth(-.6, .7, yy) * .35
        heat = np.clip(.38 + .25 * smooth(-.4, .9, yy) - vein * .3 + .15 * nz(X * .6 + k, Y * .6, 1), 0, 1) * m
        shade = np.clip(.55 + .45 * (1 - e) - vein, 0, 1)
        cs.append((np.clip(.4 + .6 * (1 - e), 0, 1) * m + .02, heat, m, shade))
    save(TX, "T_Sh_Petal", *[atlas([c[i] for c in cs], 2) for i in range(4)])


def tongues():
    cs = []
    for k, (l, f, sp) in enumerate(((.18, .5, 1.1), (-.22, .45, 1.2), (.08, .58, .9), (-.1, .40, 1.3))):
        e, h, b, fib = flame_cell(256, 1024, 51 + k, lean=l, fat=f, split=sp, both=True)
        cs.append((e, np.clip(h * .8, 0, 1), b, fib))
    save(TX, "T_Sh_Tongue", *[atlas([c[i] for c in cs], 2) for i in range(4)])


if __name__ == "__main__":
    line(); rift(); brush(); petals(); tongues()
    needle_spark("T_Sh_")
    star4("T_Sh_Flash", lx=.97, ly=.30, wx=.05, wy=.06, core=.07, body=.0)
    strip_mesh("SM_Sh_Strip")
    if len(sys.argv) > 1:
        from PIL import Image
        fs = sorted(f for f in os.listdir(TX) if f.endswith(".png"))
        W = Image.new("RGB", (4 * 300, 3 * 300), (40, 60, 90))
        for i, fn in enumerate(fs):
            a = np.asarray(Image.open(os.path.join(TX, fn)).convert("RGBA")).astype(np.float32) / 255
            bg = np.array([.35, .42, .55]); body = a[..., 2:3]; heat = a[..., 1:2]
            col = bg * (1 - body) + np.array([.06, .01, .01]) * body + heat * np.array([1.0, .15, .1]) + np.clip(heat - .8, 0, 1) * 3
            img = Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8), "RGB"); img.thumbnail((290, 290))
            W.paste(img, (i % 4 * 300, i // 4 * 300))
        W.save(sys.argv[1]); print(fs)
