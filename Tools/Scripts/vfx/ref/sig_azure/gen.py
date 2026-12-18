"""NS_AzureSanctum textures + meshes (system Python, numpy + Pillow). All procedural.

RGB masks read by M_AZ_FX (fxmat.py): R glow, G dark body, B gold accent.
"""
import math, os, sys
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(os.path.dirname(HERE)))
import gen_textures as GT
import gen_meshes as GM
smooth, fbm, wrap = GT.smooth, GT.periodic_fbm, GT.sample_wrap
TEX, MSH = os.path.join(HERE, "textures"), os.path.join(HERE, "meshes")
GM.OUT = MSH
N1, N2 = fbm(512, seed=71, base=8), fbm(512, seed=72, base=16, persistence=0.6)


def uv(w, h):
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    return (x + 0.5) / w, (y + 0.5) / h


def border(m, bx=0.02, by=0.01):
    h, w = m.shape
    x, y = uv(w, h)
    if bx > 0:
        m = m * smooth(0, bx, x) * smooth(1, 1 - bx, x)
    if by > 0:
        m = m * smooth(0, by, y) * smooth(1, 1 - by, y)
    return np.nan_to_num(m)


def save_rgb(name, r, g, b, bx=0.02, by=0.01):
    arr = np.stack([border(np.clip(c, 0, 1), bx, by) for c in (r, g, b)], -1)
    Image.fromarray((arr * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(TEX, name + ".png"))


def save_gray(name, m):
    save_rgb(name, m, m, m)


# ------------------------------------------------------------------ sword (card 0.3 wide x 1 tall; row 0 = pommel, bottom = tip)
def sword():
    W, H = 320, 1024
    x, y = uv(W, H)
    X = (x - 0.5) * 0.3          # card-space units: width 0.3, height 1
    Y = y
    n = wrap(N1, x * 40, y * 300)
    # blade: from guard (0.215) to tip (1.0); half width 0.058 tapering in the last 18%
    g0, tipS = 0.215, 0.80
    hw = np.where(Y < tipS, 0.058 - 0.010 * (Y - g0) / (tipS - g0), 0.048 * np.clip((1.0 - Y) / (1.0 - tipS), 0, 1) ** 0.85)
    hw = np.where(Y < g0, 0, hw)
    d = np.abs(X)
    inside = (d < hw) & (Y > g0) & (Y < 0.995)
    edge_d = hw - d                     # distance to blade edge
    edge = np.exp(-(np.clip(edge_d, 0, None) / 0.0045) ** 2) * inside
    halo = np.exp(-(np.abs(edge_d) / 0.016) ** 2) * (Y > g0) * (Y < 1.0) * 0.35
    ridge = np.exp(-(d / 0.0035) ** 2) * (Y > g0 + 0.02) * (Y < 0.97) * 0.9
    fuller = np.exp(-((d - hw * 0.45) / 0.004) ** 2) * (Y > g0 + 0.03) * (Y < tipS - 0.05) * 0.35
    shimmer = (0.75 + 0.5 * smooth(0.35, 0.75, n))
    R = (edge * 1.0 + ridge + fuller + halo) * shimmer
    R = R * (0.75 + 0.25 * smooth(1.0, 0.4, Y))          # slightly hotter near the hilt
    G = inside * (0.75 + 0.25 * smooth(0.2, 0.8, n)) * smooth(0.0, 0.012, edge_d)
    # hilt (gold): crossguard 0.175..0.215, grip 0.045..0.175, pommel round at 0.025
    guard_hw = 0.135 * (1 - 0.3 * (np.abs(X) / 0.135) ** 2)
    guard = (np.abs(X) < 0.135) & (Y > 0.172 + 0.012 * (np.abs(X) / 0.135) ** 2) & (Y < 0.212 + 0.004 * (np.abs(X) / 0.135))
    grip = (np.abs(X) < 0.022) & (Y > 0.05) & (Y < 0.175)
    wraps = 0.65 + 0.35 * (np.sin(Y * 260) > 0)
    pom = np.sqrt(X ** 2 + (Y - 0.032) ** 2) < 0.03
    gem = np.exp(-((X ** 2 + (Y - 0.193) ** 2) / 0.011 ** 2))
    B = guard * 1.0 + grip * wraps * 0.8 + pom * 1.0
    B = np.clip(B, 0, 1) * (0.8 + 0.2 * n)
    R = R + gem * 1.2 + 0.25 * np.exp(-((X ** 2 + (Y - 0.032) ** 2) / 0.02 ** 2))
    G = np.maximum(G, (guard | grip | pom) * 0.6)
    save_rgb("T_AZ_Sword", R, G, B, 0.03, 0.004)


def hexpanel():
    """Pointy-top hexagon panel: R thin rim + faint inner rim, G faint fill, B gold corner sparks."""
    n = 256
    x, y, r, a = GT.grid(n)
    # hex distance (pointy top): max(|x|*cos30 + |y|*sin30 , |y|)
    ax, ay = np.abs(x), np.abs(y)
    hd = np.maximum(ax * 0.8660 + ay * 0.5, ay)
    R0 = 0.86
    d = hd - R0
    rim = np.exp(-(d / 0.022) ** 2) + 0.35 * np.exp(-((hd - 0.68) / 0.012) ** 2)
    glow = np.exp(-np.clip(-d, 0, None) / 0.12) * (d < 0) * 0.35
    nn = wrap(N2, (x + 1) * 120, (y + 1) * 120)
    fill = (d < 0) * (0.55 + 0.45 * smooth(0.3, 0.8, nn)) * smooth(0.0, 0.05, -d)
    corners = np.zeros_like(x)
    for k in range(6):
        an = math.pi / 2 + k * math.pi / 3
        cx, cy = R0 / 0.866 * 0.995 * math.cos(an), R0 / 0.866 * 0.995 * math.sin(an)
        corners = np.maximum(corners, np.exp(-((x - cx) ** 2 + (y - cy) ** 2) / 0.03 ** 2))
    R = np.clip(rim + glow, 0, 1) * smooth(1.0, 0.96, r)
    G = fill
    B = corners * (hd < 1.0)
    save_rgb("T_AZ_Hex", R, G, B, 0.01, 0.01)


def line():
    """Ground boundary line: R thin bright core with knots, G wide soft dark-blue band; ends taper."""
    x, y = uv(1024, 128)
    d = np.abs(y - 0.5) * 2
    n = wrap(N1, x * 200, y * 20)
    ends = smooth(0.0, 0.06, x) * smooth(1.0, 0.94, x)
    R = (np.exp(-(d / 0.07) ** 2) + 0.3 * np.exp(-(d / 0.3) ** 2)) * ends * (0.75 + 0.5 * smooth(0.3, 0.8, n))
    G = np.exp(-(d / 0.55) ** 2) * ends * 0.9
    knots = np.zeros_like(x)
    for c in np.linspace(0.12, 0.88, 6):
        knots = np.maximum(knots, np.exp(-(((x - c) * 8) ** 2 + (d / 0.25) ** 2)))
    B = knots * ends * 0.6
    save_rgb("T_AZ_Line", R, G, B, 0.0, 0.02)


def impact():
    """Ground impact under a sword: 8 tapered light spikes (holy star) + dark soft disc."""
    x, y, r, a = GT.grid(512)
    rr = np.random.default_rng(5)
    m = np.zeros_like(r)
    for k in range(8):
        an = k * math.pi / 4 + rr.uniform(-0.08, 0.08)
        L = 0.95 if k % 2 == 0 else 0.55
        t = (x * np.cos(an) + y * np.sin(an)) / L
        dd = np.abs(-x * np.sin(an) + y * np.cos(an))
        w = 0.05 * np.clip(1 - t, 0, 1) ** 1.2 + 1e-4
        m = np.maximum(m, np.exp(-(dd / w) ** 2) * (t > 0) * (t < 1) * (1 - 0.6 * np.clip(t, 0, 1)))
    m = np.maximum(m, np.exp(-(r / 0.12) ** 2)) + 0.2 * np.exp(-(r / 0.4) ** 2)
    G = np.exp(-(r / 0.55) ** 2) * 0.9
    save_rgb("T_AZ_Impact", np.clip(m, 0, 1) * smooth(1, 0.9, r), G * smooth(1, 0.85, r), m * 0.4, 0.0, 0.0)


def floor_fill():
    """Sanctum floor: faint hex lattice R, G radial fill stronger toward the rim, soft outer edge."""
    n = 1024
    x, y, r, a = GT.grid(n)
    s = 0.075
    # hex lattice (pointy) distance via axial coords
    qx = (x * 0.57735 * 2) / s
    qy = (y) / s
    # use 3 line families for a triangular/hex look
    fam = []
    for k in range(3):
        an = k * math.pi / 3
        p = (x * math.cos(an) + y * math.sin(an)) / s
        fam.append(np.abs(p - np.round(p)))
    lat = np.minimum(np.minimum(fam[0], fam[1]), fam[2])
    lines = np.exp(-(lat / 0.05) ** 2)
    nn = wrap(N1, (x + 1) * 160, (y + 1) * 160)
    edge = smooth(1.0, 0.93, r)
    R = lines * (0.25 + 0.75 * smooth(0.3, 0.95, r)) * edge * (0.5 + 0.5 * smooth(0.35, 0.75, nn)) * 0.7
    R = R + np.exp(-((r - 0.93) / 0.025) ** 2) * 0.5
    G = (0.35 + 0.65 * smooth(0.2, 0.92, r)) * edge
    save_rgb("T_AZ_Floor", R, G, R * 0.0, 0.0, 0.0)


def star4():
    x, y, r, a = GT.grid(256)
    m = np.zeros_like(r)
    for k, L in enumerate([0.95, 0.5, 0.95, 0.5, 0.95, 0.5, 0.95, 0.5]):
        an = k * math.pi / 4
        t = (x * np.cos(an) + y * np.sin(an)) / L
        dd = np.abs(-x * np.sin(an) + y * np.cos(an))
        w = (0.045 if k % 2 == 0 else 0.03) * np.clip(1 - t, 0, 1) ** 1.3 + 1e-4
        m = np.maximum(m, np.exp(-(dd / w) ** 2) * (t > 0) * (t < 1))
    m = np.maximum(m, np.exp(-(r / 0.08) ** 2)) + 0.25 * np.exp(-(r / 0.3) ** 2)
    m = np.clip(m, 0, 1) * smooth(1, 0.9, r)
    save_rgb("T_AZ_Star", m, m * 0.0, m, 0.0, 0.0)


def comet():
    """Fall streak: v=0 leading tip."""
    x, y = uv(128, 512)
    d = np.abs(x - 0.5) * 2
    head = 0.12
    p = np.where(y < head, smooth(0, 1, y / head), np.clip((1 - y) / (1 - head), 0, 1) ** 1.5)
    core = np.exp(-(d / (0.12 * p + 1e-3)) ** 2) * p
    body = np.exp(-(d / (0.45 * p + 1e-3)) ** 2) * p
    save_rgb("T_AZ_Comet", 0.6 * core + 0.3 * body, body * 0.8, core * 0.0, 0.0, 0.0)


def puff():
    x, y, r, a = GT.grid(256)
    n = wrap(N1, (x + 1) * 90, (y + 1) * 90) * 0.6 + wrap(N2, (x + 1) * 160, (y + 1) * 160) * 0.4
    m = smooth(0.95, 0.2, r + (n - 0.5) * 0.7) * smooth(0.25, 0.65, n)
    m = np.clip(m * smooth(1.0, 0.85, r), 0, 1)
    save_rgb("T_AZ_Puff", m * 0.15, m, m * 0.0, 0.0, 0.0)


def glint():
    x, y, r, a = GT.grid(128)
    m = np.exp(-(r / 0.18) ** 2) + 0.4 * np.exp(-(r / 0.5) ** 2)
    m = np.clip(m, 0, 1) * smooth(1, 0.9, r)
    save_rgb("T_AZ_Dot", m, m * 0.0, m, 0.0, 0.0)


# ------------------------------------------------------------------ meshes
def sword_cards():
    """Two crossed vertical cards, tip at z=0, top at z=100, width 30. v = 1 - z/100 (row 0 = pommel)."""
    m = GM.Mesh()
    for (dx, dy) in [(1, 0), (0, 1)]:
        vs = []
        for (u, z) in [(0, 0), (1, 0), (1, 100), (0, 100)]:
            off = (u - 0.5) * 30
            vs.append(m.vert((dx * off, dy * off, z), (u, 1 - z / 100), (dy, -dx, 0)))
        m.tri(vs[0], vs[1], vs[2]); m.tri(vs[0], vs[2], vs[3])
    m.write("SM_AZ_SwordX")


def strip():
    """Flat quad in XY, 100 x 100, u along X, v along Y."""
    m = GM.Mesh()
    vs = [m.vert((x, y, 0), ((x + 50) / 100, (y + 50) / 100), (0, 0, 1)) for (x, y) in [(-50, -50), (50, -50), (50, 50), (-50, 50)]]
    m.tri(vs[0], vs[1], vs[2]); m.tri(vs[0], vs[2], vs[3])
    m.write("SM_AZ_Strip")


def dome():
    """Flattened hemisphere (radius 50, height 30) of separate hexagon panel quads in latitude rings.
    UV = (band + local u, panel id + local v): band 0 = bottom ring."""
    R, Hh, s = 50.0, 30.0, 11.0
    rr = np.random.default_rng(9)
    # rings: sample meridian by arc length
    th = np.linspace(0, math.pi / 2, 400)
    P = np.stack([R * np.cos(th), Hh * np.sin(th)], -1)
    seg = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
    rows = []
    d = s * 0.5
    while d < seg[-1] - s * 0.3:
        rows.append(np.interp(d, seg, th))
        d += s * 0.80
    m = GM.Mesh()
    total = 0
    for j, t in enumerate(rows):
        rad = R * math.cos(t)
        n = max(3, int(round(2 * math.pi * rad / (s * 0.93))))
        off = 0.5 * (j % 2)
        for i in range(n):
            ph = (i + off) / n * 2 * math.pi
            c = np.array([rad * math.cos(ph), rad * math.sin(ph), Hh * math.sin(t)])
            e = np.array([-math.sin(ph), math.cos(ph), 0.0])                       # east
            nm = np.array([math.cos(t) / R * math.cos(ph), math.cos(t) / R * math.sin(ph), math.sin(t) / Hh])
            nm /= np.linalg.norm(nm)
            north = np.cross(nm, e)
            hs = s * 0.5 * 0.97
            pid = int(rr.integers(0, 8))
            band = min(j, 7)
            vs = []
            for (u, v) in [(0, 0), (1, 0), (1, 1), (0, 1)]:
                p = c + e * (u - 0.5) * 2 * hs + north * (0.5 - v) * 2 * hs
                lu, lv = 0.01 + 0.98 * u, 0.01 + 0.98 * v
                vs.append(m.vert(tuple(p), (band + lu, pid + lv), tuple(nm)))
            m.tri(vs[0], vs[1], vs[2]); m.tri(vs[0], vs[2], vs[3])
            total += 1
    # cap
    c = np.array([0, 0, Hh]); hs = s * 0.5
    vs = [m.vert((c[0] + (u - 0.5) * 2 * hs, c[1] + (0.5 - v) * 2 * hs, Hh), (min(len(rows), 7) + 0.01 + 0.98 * u, 3 + 0.01 + 0.98 * v), (0, 0, 1))
          for (u, v) in [(0, 0), (1, 0), (1, 1), (0, 1)]]
    m.tri(vs[0], vs[1], vs[2]); m.tri(vs[0], vs[2], vs[3])
    m.write("SM_AZ_Dome")
    print("dome rows", len(rows), "panels", total + 1)


if __name__ == "__main__":
    sword(); hexpanel(); line(); impact(); floor_fill(); star4(); comet(); puff(); glint()
    sword_cards(); strip(); dome()
    if len(sys.argv) > 1:
        fs = sorted(f for f in os.listdir(TEX) if f.endswith(".png"))
        Wd = Image.new("RGB", (1500, 260 * ((len(fs) + 2) // 3)))
        for i, f in enumerate(fs):
            im = Image.open(os.path.join(TEX, f)); im.thumbnail((490, 250)); Wd.paste(im, (i % 3 * 500, i // 3 * 260))
        Wd.save(sys.argv[1]); print(fs)
