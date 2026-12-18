"""NS_InfernoCrown textures + meshes (system Python). RGB masks for M_EM_FX: R fire glow, G dark soot body, B unused."""
from siglib import *


def flame():
    """Tall flame tongue, image top = tip, bottom = rounded base. R heat (hot core low), G soot at the tip and the rims."""
    W, H = 256, 1024
    x, y = uv(W, H)
    X = (x - 0.5) * 2                               # -1..1 across
    t = y                                           # 0 tip .. 1 base
    n = wrap(N1, x * 60, y * 240)
    n2 = wrap(N2, x * 120, y * 500 + 77)
    w = 0.78 * np.clip(t / 0.9, 0, 1) ** 0.62 * (1 - smooth(0.9, 1.0, t) * 0.0)
    w = w * (0.85 + 0.3 * (n - 0.5)) + 1e-3
    base_round = np.sqrt(np.clip(1 - ((t - 0.86) / 0.13).clip(0, None) ** 2, 0, 1))
    w = w * np.where(t > 0.86, base_round, 1.0)
    d = np.abs(X + 0.12 * (n2 - 0.5) * (1 - t)) / w
    shape = smooth(1.0, 0.72, d) * (t > 0.002)
    core = np.exp(-(d / 0.5) ** 2) * smooth(0.25, 0.75, t) * smooth(1.0, 0.9, t)
    licks = smooth(0.35, 0.75, wrap(N2, x * 90, y * 160))
    R = shape * (0.35 + 0.35 * licks) * smooth(0.0, 0.35, t) + 0.75 * core * shape
    R = R + 0.35 * shape * smooth(0.0, 0.2, t) * smooth(0.6, 0.2, t) * licks
    soot = shape * (smooth(0.55, 0.05, t) * 0.9 + smooth(0.55, 0.95, d) * 0.6) * (0.6 + 0.4 * n)
    G = np.clip(soot, 0, 1) * (1 - 0.7 * core)
    save_rgb("T_EM_Flame", R, G, R * 0, 0.02, 0.005)


def fire_pat():
    """Tileable fire licks for panning up the flames (one full noise period per axis, stretched by TV)."""
    x, y = uv(256, 256)
    n = wrap(N1, x * 512, y * 512) * 0.6 + wrap(N2, x * 512, y * 512) * 0.4
    save_tile("T_EM_FirePat", smooth(0.3, 0.8, n))


def ring():
    """Burning ring at r = 0.8: thin bright fire line with outward licks (R), wider charred band (G)."""
    n = 1024
    x, y, r, a = GT.grid(n)
    nn = wrap(N1, (a / np.pi + 1) * 256, r * 128)
    n2 = wrap(N2, (a / np.pi + 1) * 512, r * 200)
    rr = r + (nn - 0.5) * 0.03
    line = np.exp(-((rr - 0.8) / 0.018) ** 2)
    licks = np.exp(-((rr - 0.8) / 0.06) ** 2) * smooth(0.45, 0.8, n2) * 0.7
    R = np.clip(line * (0.6 + 0.6 * n2) + licks, 0, 1)
    G = np.exp(-((rr - 0.8) / 0.11) ** 2) * (0.7 + 0.3 * nn)
    save_rgb("T_EM_Ring", R * smooth(1, 0.95, r), G * smooth(1, 0.95, r), R * 0, 0, 0)


def smoke():
    m, x, y, r = puff(256, 3)
    lit = m * smooth(0.0, 0.7, y) * 0.35               # ember-lit underside (y down = image bottom)
    save_rgb("T_EM_Smoke", lit, m, m * 0, 0, 0)


def scorch():
    """Crown burn left on the ground: 8 dark arms from the centre to the pillar spots, glowing cracks along them."""
    n = 1024
    x, y, r, a = GT.grid(n)
    nn = wrap(N1, (x + 1) * 200, (y + 1) * 200)
    G = np.zeros_like(r); R = np.zeros_like(r)
    rng = np.random.default_rng(4)
    for k in range(8):
        an = k * math.pi / 4
        t = (x * np.cos(an) + y * np.sin(an))
        dd = np.abs(-x * np.sin(an) + y * np.cos(an))
        w = 0.09 * (1 - 0.5 * np.clip(t / 0.8, 0, 1)) + 0.04 * (nn - 0.5)
        G = np.maximum(G, smooth(1.0, 0.5, dd / np.maximum(w, 0.01)) * smooth(-0.05, 0.1, t) * smooth(0.92, 0.75, t))
        spot = np.exp(-((x - 0.8 * np.cos(an)) ** 2 + (y - 0.8 * np.sin(an)) ** 2) / 0.09 ** 2)
        G = np.maximum(G, spot * 0.9)
        # zigzag crack along the arm
        off = 0.015 * np.sin(t * 60 + rng.uniform(0, 6)) + 0.01 * np.sin(t * 140)
        R = np.maximum(R, np.exp(-((dd - off) / 0.007) ** 2) * smooth(0.02, 0.15, t) * smooth(0.85, 0.7, t))
        R = np.maximum(R, spot * smooth(0.4, 0.8, nn) * 0.8)
    G = np.maximum(G, np.exp(-(r / 0.28) ** 2))
    R = np.maximum(R, np.exp(-(r / 0.12) ** 2) * 0.8)
    G = G * (0.7 + 0.3 * nn)
    save_rgb("T_EM_Scorch", R * smooth(1, 0.95, r), np.clip(G, 0, 1) * smooth(1, 0.95, r), R * 0, 0, 0)


def flash():
    x, y, r, a = GT.grid(512)
    rr = np.random.default_rng(11)
    rays = np.zeros_like(r)
    for k in range(16):
        an = rr.uniform(0, 2 * np.pi); w = rr.uniform(0.03, 0.07); L = rr.uniform(0.5, 0.95)
        da = np.angle(np.exp(1j * (a - an)))
        rays = np.maximum(rays, np.exp(-(da / w) ** 2) * smooth(L, 0.05, r))
    m = 0.5 * np.exp(-(r / 0.45) ** 2) + 0.6 * np.exp(-(r / 0.13) ** 2) + 0.3 * rays
    save_rgb("T_EM_Flash", np.clip(m, 0, 1) * smooth(1, 0.8, r), m * 0, m * 0, 0, 0)


if __name__ == "__main__":
    flame(); fire_pat(); ring(); smoke(); scorch(); flash()
    save_rgb("T_EM_Dot", dot(), dot() * 0, dot() * 0, 0, 0)
    strip("SM_EM_Strip")
    if len(sys.argv) > 1:
        preview(sys.argv[1])
