from genlib import *


def energy():
    """Charge strand: several hair strands converging into a bright head."""
    x, y = uv(1024, 256)
    m = np.zeros_like(x)
    rr = np.random.default_rng(5)
    for k in range(9):
        c = 0.5 + rr.uniform(-0.34, 0.34) * (1 - x) ** 0.8 + 0.03 * np.sin(x * rr.uniform(6, 14) + k)
        w = 0.012 + 0.03 * rr.random() * x
        st = rr.uniform(0, 0.45)
        m = np.maximum(m, np.exp(-((y - c) / w) ** 2) * smooth(st, st + 0.5, x) * rr.uniform(0.45, 1))
    m += 0.55 * np.exp(-((y - 0.5) / (0.05 + 0.10 * x)) ** 2) * x ** 2
    m *= smooth(1.0, 0.93, x) * (0.6 + 0.5 * strands(x, y, 3, 8))
    save("T_SP_Energy", fit_edges(m))


def cross():
    x, y, r, a = GT.grid(512)
    ax, ay = np.abs(x), np.abs(y)
    hx = np.clip(1 - ax, 0, 1)
    m = np.exp(-(ay / (0.028 * hx ** 1.5 + 5e-4)) ** 1.3) * hx ** 0.5
    L = 0.36
    vy = np.clip(1 - ay / L, 0, 1)
    m = np.maximum(m, np.exp(-(ax / (0.03 * vy ** 1.4 + 5e-4)) ** 1.3) * vy ** 0.5)
    m += np.exp(-(r / 0.07) ** 2) + 0.22 * np.exp(-(r / 0.2) ** 2) + 0.16 * np.exp(-(ay / 0.035) ** 2) * hx ** 2
    save("T_SP_Cross", m * smooth(1, 0.9, np.maximum(ax, ay)))


def wind():
    """Pale wind ribbon: soft, broad, brushy; frayed tail."""
    x, y = uv(1024, 256)
    w = 0.10 + 0.30 * np.sin(np.pi * x ** 0.8) ** 1.2
    d = np.abs(y - 0.45) / w
    s = strands(x, y, 2, 7, 3)
    m = smooth(1, 0.25, d) * (0.25 + 0.75 * s) * smooth(0, 0.35, x) * smooth(1, 0.75, x)
    m += 0.5 * np.exp(-((d - 0.8) / 0.07) ** 2) * (y < 0.45) * smooth(0.1, 0.5, x) * smooth(1, 0.8, x)
    save("T_SP_Wind", fit_edges(m * 0.9))


def ground():
    """Streaky ground light: elongated along u, brushed."""
    x, y = uv(512, 256)
    d = np.abs(y - 0.5) * 2
    m = np.exp(-(d / 0.36) ** 2) * np.sin(np.pi * x) ** 1.2 * (0.45 + 0.75 * strands(x, y, 2, 9, 5))
    save("T_SP_Ground", fit_edges(m))


energy(); cross(); wind(); ground()
save("T_SP_Comet", comet(128, 512))
save("T_SP_Star", star(512, 17, 3, width=0.035))
needle("SM_SP_Needle", 0.50, 1.15, 0.85, seg=32, rings=64, soft=False)
needle("SM_SP_Flame", 0.42, 1.0, 1.0, seg=32, rings=64, soft=False)
coil("SM_SP_Coil", 1.0, 44, 54, 26, 1.2)
coil("SM_SP_CoilB", 0.8, 50, 44, -18, 0.95, squash=0.86)
arc("SM_SP_Arc", 300, 50, 34, dish=5)
band_x("SM_SP_Wind", 285, 50, 30, slant=16)
if len(sys.argv) > 1: preview(sys.argv[1])
