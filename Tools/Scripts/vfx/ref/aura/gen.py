"""Original textures + meshes for NS_AuraShield_Loop (system Python)."""
import math, os, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(os.path.dirname(HERE)))
import gen_textures as GT
import gen_meshes as GM
TX = os.path.join(HERE, "textures"); GM.OUT = os.path.join(HERE, "meshes")


def equalize(a):
    o = np.argsort(a.ravel(), kind="stable"); e = np.empty(a.size, np.float32)
    e[o] = np.linspace(0, 1, a.size); return e.reshape(a.shape)


def noise():
    """R,G large soft noise, B = crackle (ridged, fine)."""
    r = equalize(GT.periodic_fbm(512, 5, .5, 5, 4)); g = equalize(GT.periodic_fbm(512, 5, .5, 8, 4))
    f = GT.periodic_fbm(512, 6, .6, 13, 8); b = equalize(1 - np.abs(f - np.median(f)))
    a = np.stack([r, g, b], -1)
    Image.fromarray((a * 255 + .5).astype(np.uint8), "RGB").save(os.path.join(TX, "T_AU_Noise.png"))


def wisps():
    """Tileable in u: soft feather strokes rising from v=0 (image top = bottom of mesh). R wisps, G thin vertical curtain lines."""
    R = np.random.default_rng(4); w, h = 1024, 256
    u, v = np.meshgrid(np.arange(w) / w, np.arange(h) / h)
    a = np.zeros((h, w), np.float32); b = a.copy()
    for i in range(34):
        c = R.random(); ln = R.uniform(.35, .95); wd = R.uniform(.006, .02); lean = R.normal(0, .05)
        d = (u - c - lean * v ** 1.7 + .5) % 1 - .5
        t = np.clip(v / ln, 0, 1)
        a = np.maximum(a, np.exp(-(d / (wd * (1 - .8 * t) + .0015)) ** 2) * (1 - t) ** 1.2 * R.uniform(.4, 1))
    for i in range(110):
        c = R.random(); d = (u - c + .5) % 1 - .5; v0 = R.uniform(-.2, .9); l = R.uniform(.1, .5)
        b = np.maximum(b, np.exp(-(d / R.uniform(.0012, .005)) ** 2) * np.exp(-((v - v0) / l) ** 2) * R.uniform(.3, 1))
    m = np.stack([a, b, b * 0], -1)
    Image.fromarray((np.clip(m, 0, 1) * 255 + .5).astype(np.uint8), "RGB").save(os.path.join(TX, "T_AU_Wisp.png"))


def strip(name, prof, seg):
    """prof: (radius, z, v). seg=6 makes a hexagonal prism whose corners match the shader hexagon (corner on +X)."""
    m = GM.Mesh(); ids = []; sub = 8 if seg == 6 else 1
    for (r, z, v) in prof:
        row = []
        for i in range(seg * sub + 1):
            s = i / sub; k = int(s) % seg; f = s - int(s)
            a0, a1 = k / seg * 2 * math.pi, (k + 1) / seg * 2 * math.pi
            x = r * (math.cos(a0) * (1 - f) + math.cos(a1) * f); y = r * (math.sin(a0) * (1 - f) + math.sin(a1) * f)
            a = math.atan2(y, x)
            row.append(m.vert((x, y, z), (i / (seg * sub), v), (math.cos(a), math.sin(a), 0)))
        ids.append(row)
    for j in range(len(ids) - 1):
        for i in range(seg * sub):
            a, b, c, d = ids[j][i], ids[j][i + 1], ids[j + 1][i + 1], ids[j + 1][i]
            m.tri(a, b, c); m.tri(a, c, d)
    m.write(name)


def bubble():
    """Full sphere, radius 50 round the origin; u round the body, v from bottom pole (0) to top pole (1)."""
    prof = []
    for k in range(33):
        t = k / 32; a = -math.pi / 2 + t * math.pi
        prof.append((50 * math.cos(a) + 0.001, 50 * math.sin(a), t))
    GM.surface_of_revolution("SM_AU_Bubble", prof)


if __name__ == "__main__":
    if "bubble" in sys.argv[1:]:
        bubble(); print(os.listdir(GM.OUT)); sys.exit(0)
    noise(); wisps(); bubble()
    strip("SM_AU_Prism", [(50, i * 25, i / 4) for i in range(5)], 6)          # corner radius 50, height 100
    strip("SM_AU_Skirt", [(50 + 20 * (i / 6) ** 1.4, 60 * i / 6, i / 6) for i in range(7)], 48)
    print(os.listdir(TX), os.listdir(GM.OUT))
