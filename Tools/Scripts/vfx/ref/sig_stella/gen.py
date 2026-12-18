"""NS_Starfall textures + meshes (system Python). RGB masks for M_ST_FX: R glow, G dark body, B accent (unused = 0)."""
from siglib import *


def star_head():
    """4-point star: long vertical/horizontal arms, tiny diagonal glints, soft halo, dark-navy halo in G."""
    m, r = star(256, 8, [0.95, 0.32], [0.05, 0.022], core=0.07, halo=0.3)
    G = np.exp(-(r / 0.45) ** 2) * 0.8
    save_rgb("T_ST_Star", m, G, m * 0, 0, 0)


def flash():
    m, r = star(256, 4, [0.98], [0.07], core=0.12, halo=0.45)
    save_rgb("T_ST_Flash", m, m * 0, m * 0, 0, 0)


def trail():
    core, body = comet(128, 1024, head=0.04, core_w=0.10, body_w=0.5, tail_pow=1.8)
    x, y = uv(128, 1024)
    n = wrap(N1, x * 30, y * 400)
    sp = smooth(0.55, 0.8, n) * (1 - y) * 0.6            # a few sparkles shed along the trail
    save_rgb("T_ST_Trail", 0.75 * core + 0.25 * body + sp * body, body * 0.7, core * 0, 0, 0)


def line():
    """Constellation line: hairline core, soft halo, dark band body, faint dashes."""
    x, y = uv(1024, 64)
    d = np.abs(y - 0.5) * 2
    ends = smooth(0.0, 0.04, x) * smooth(1.0, 0.96, x)
    n = wrap(N1, x * 300, y * 10)
    R = (np.exp(-(d / 0.09) ** 2) + 0.25 * np.exp(-(d / 0.35) ** 2)) * (0.7 + 0.45 * smooth(0.3, 0.8, n)) * ends
    G = np.exp(-(d / 0.6) ** 2) * ends * 0.8
    save_rgb("T_ST_Line", R, G, R * 0, 0.0, 0.03)


def night():
    """Night falls over the area: soft dark disc (G) speckled with faint tiny stars (R)."""
    n = 1024
    x, y, r, a = GT.grid(n)
    rr = np.random.default_rng(3)
    R = np.zeros_like(r)
    for _ in range(260):
        cx, cy = rr.uniform(-0.85, 0.85, 2)
        if cx * cx + cy * cy > 0.8:
            continue
        s = rr.uniform(0.003, 0.008)
        R = np.maximum(R, np.exp(-((x - cx) ** 2 + (y - cy) ** 2) / s ** 2) * rr.uniform(0.3, 1.0))
    nn = wrap(N1, (x + 1) * 128, (y + 1) * 128)
    G = smooth(1.0, 0.45, r + (nn - 0.5) * 0.25) * (0.75 + 0.25 * nn)
    save_rgb("T_ST_Night", R * smooth(0.95, 0.6, r), G, R * 0, 0, 0)


def landglow():
    """Small ground glow at a landing: soft disc with a faint 4-point cross."""
    m, r = star(256, 4, [0.9], [0.03], core=0.15, halo=0.6)
    G = np.exp(-(r / 0.5) ** 2) * 0.6
    save_rgb("T_ST_Land", m * 0.8, G, m * 0, 0, 0)


def twinkle_pat():
    """Tileable sparkle field for the night disc twinkle (panned)."""
    x, y = uv(256, 256)
    n = wrap(N2, x * 256, y * 256)
    save_tile("T_ST_Twinkle", smooth(0.45, 0.75, n))


if __name__ == "__main__":
    star_head(); flash(); trail(); line(); night(); landglow(); twinkle_pat()
    save_rgb("T_ST_Dot", dot(), dot() * 0, dot() * 0, 0, 0)
    strip("SM_ST_Strip")
    if len(sys.argv) > 1:
        preview(sys.argv[1])
