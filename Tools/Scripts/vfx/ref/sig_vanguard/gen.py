"""NS_ReactorMeltdown textures + meshes (system Python). R = glow, G = dark body, B = secondary (molten) hue."""
from genlib import *


def plate():
    """Armour plate: flat-top hexagon, bright edge + inner trim line, dark brushed body, vent slits and seams."""
    x, y, r, a = grid(512)
    d = hex_sdf(x, y, 0.86)
    n = noise((x + 1) / 2, (y + 1) / 2, 1.5, 3)
    edge = np.exp(-(d / 0.022) ** 2) * (0.75 + 0.25 * n)
    trim = np.exp(-((d + 0.16) / 0.012) ** 2) * 0.55
    # bolts near the corners
    bolts = np.zeros_like(x)
    for k in range(6):
        an = k * np.pi / 3
        bx, by = 0.66 * np.cos(an), 0.66 * np.sin(an)
        bolts = np.maximum(bolts, np.exp(-((x - bx) ** 2 + (y - by) ** 2) / 0.0012))
    # three vent slits across the middle
    slits = np.zeros_like(x)
    for k, yy in enumerate((-0.22, 0.0, 0.22)):
        L = 0.42 - 0.1 * abs(k - 1)
        slits = np.maximum(slits, np.exp(-((y - yy) / 0.035) ** 2) * smooth(L, L - 0.06, np.abs(x)))
    R = edge + trim + 0.6 * bolts + 0.25 * slits
    inside = smooth(0.01, -0.02, d)
    brushed = 0.8 + 0.2 * noise((x + 1) / 2 * 0.3, (y + 1) / 2 * 3, 2, 8)
    groove = 1 - 0.5 * np.exp(-((d + 0.16) / 0.03) ** 2)
    G = inside * brushed * groove * (1 - 0.6 * slits)
    # seams: Y crack from the centre to three corners + the slits (molten)
    seams = np.zeros_like(x)
    for k in (0, 2, 4):
        an = k * np.pi / 3 + np.pi / 6
        t = x * np.cos(an) + y * np.sin(an)
        dl = np.abs(-x * np.sin(an) + y * np.cos(an)) + 0.02 * (noise((x + 1) / 2, (y + 1) / 2, 4, k) - 0.5)
        seams = np.maximum(seams, np.exp(-(dl / 0.018) ** 2) * (t > 0) * smooth(0.82, 0.6, t))
    B = (0.8 * seams + 0.9 * slits) * inside
    save_rgb("T_VG_Plate", R, G, B)


def hexring():
    """Thin hexagon outline with corner ticks; faint dark fill inside the line (contrast on a bright floor)."""
    x, y, r, a = grid(512)
    d = hex_sdf(x, y, 0.84, flat=False)
    line = np.exp(-(d / 0.014) ** 2)
    halo = np.exp(-np.abs(d) / 0.05) * 0.35
    ticks = np.zeros_like(x)
    for k in range(6):
        an = k * np.pi / 3 + np.pi / 2
        t = x * np.cos(an) + y * np.sin(an)
        dl = np.abs(-x * np.sin(an) + y * np.cos(an))
        ticks = np.maximum(ticks, np.exp(-(dl / 0.012) ** 2) * smooth(0.80, 0.84, t) * smooth(0.98, 0.94, t))
    R = line + halo + 0.8 * ticks
    G = np.exp(-np.abs(d + 0.06) / 0.05) * 0.6 * (d < 0.02)
    save_rgb("T_VG_HexRing", R, G, 0 * x)


def core():
    """Reactor core: hot bead, thin ring, six iris blades; dark shell behind for contrast."""
    x, y, r, a = grid(256)
    bead = np.exp(-(r / 0.16) ** 2) + 0.4 * np.exp(-(r / 0.35) ** 2)
    ring = np.exp(-((r - 0.55) / 0.02) ** 2) * 0.8
    blades = np.zeros_like(r)
    for k in range(6):
        an = k * np.pi / 3
        da = np.angle(np.exp(1j * (a - an)))
        blades = np.maximum(blades, smooth(0.16, 0.08, np.abs(da)) * smooth(0.66, 0.7, r) * smooth(0.9, 0.86, r))
    R = bead + ring + 0.55 * blades
    G = smooth(0.98, 0.8, r) * (1 - 0.7 * np.exp(-(r / 0.3) ** 2))
    save_rgb("T_VG_Core", R, G, 0 * r)


def shock():
    """Flat heat shockwave disc: razor leading edge, dark rippled heat band behind it with light ripple lines."""
    x, y, r, a = grid(1024)
    u = (a / np.pi + 1) / 2
    n = noise(u * 4, r * 0.5, 1, 5)
    rs = r + (noise(u * 6, r, 1, 7) - 0.5) * 0.03
    lead = np.exp(-((rs - 0.95) / 0.012) ** 2)
    rip = np.zeros_like(r)
    for k, rr in enumerate((0.88, 0.80, 0.71, 0.6)):
        rip = np.maximum(rip, np.exp(-((rs - rr) / 0.009) ** 2) * (0.7 - 0.13 * k) * smooth(0.35, 0.6, noise(u * 3, r, 1, 11 + k)))
    streak = smooth(0.45, 0.8, noise(u * 22, r * 0.1, 1, 9))
    R = lead * (0.8 + 0.2 * n) + 0.55 * rip
    band = smooth(0.25, 0.8, rs) * smooth(0.975, 0.94, rs)
    G = band * (0.6 + 0.4 * streak) * (0.75 + 0.25 * n) * (1 - 0.6 * rip)
    B = smooth(0.6, 0.85, noise(u * 30, r * 0.2, 1, 13)) * smooth(0.55, 0.75, rs) * smooth(0.93, 0.85, rs) * 0.8
    save_rgb("T_VG_Shock", R, G, B)


def hexgrid():
    """Reactor floor: hex lattice disc. R = cell edges, G = dark scorched fill, B = molten cells near the centre."""
    x, y, r, a = grid(1024)
    s = 0.13                               # cell apothem
    # axial hex coordinates (pointy-top)
    q = (x * np.sqrt(3) / 3 - y / 3) / s
    rr_ = (y * 2 / 3) / s
    cx, cz = q, rr_
    cy = -cx - cz
    rx, ry, rz = np.round(cx), np.round(cy), np.round(cz)
    dx, dy, dz = np.abs(rx - cx), np.abs(ry - cy), np.abs(rz - cz)
    fx = np.where((dx > dy) & (dx > dz), -ry - rz, rx)
    fz = np.where(~((dx > dy) & (dx > dz)) & ~(dy > dz), -rx - ry, rz)
    # cell centre
    ccx = s * np.sqrt(3) * (fx + fz / 2)
    ccy = s * 1.5 * fz
    lx, ly = x - ccx, y - ccy
    d = hex_sdf(lx, ly, s * 0.866 * 0.965, flat=False)
    h = np.sin(fx * 12.9898 + fz * 78.233) * 43758.5453
    cr = h - np.floor(h)                    # random per cell
    rn = r + (noise((x + 1) / 2, (y + 1) / 2, 2, 21) - 0.5) * 0.25
    fall = smooth(0.95, 0.35, rn)
    edge = np.exp(-(d / 0.010) ** 2) * fall * (0.55 + 0.45 * smooth(0.2, 0.6, cr))
    R = edge
    G = smooth(0.0, -0.02, d) * (0.45 + 0.45 * cr) * smooth(1.0, 0.55, rn)
    hot = (cr > 0.62) * smooth(0.65, 0.15, rn) * smooth(0.005, -0.04, d)
    B = hot * (0.5 + 0.5 * smooth(-0.11, -0.02, d)) * 0.9
    save_rgb("T_VG_HexGrid", R, G, B)


def spark():
    m = comet(64, 256, 0.3)
    save_rgb("T_VG_Spark", 0 * m, 0 * m, m, edges=False)


def drop():
    x, y, r, a = grid(128)
    R = np.exp(-(r / 0.3) ** 2) + 0.5 * np.exp(-(r / 0.6) ** 2)
    save_rgb("T_VG_Drop", 0 * r, 0 * r, R, edges=False)


# ------------------------------------------------------------------ meshes
def plates(name, n, R0, H, size, lean, phase):
    """n flat plates in a ring round Z (centre R0, height H), each leaning outward by `lean` deg; UV 0..1 per plate."""
    m = GM.Mesh()
    for i in range(n):
        an = phase + i * 2 * math.pi / n
        o = np.array([math.cos(an), math.sin(an), 0.0])
        t = np.array([-math.sin(an), math.cos(an), 0.0])
        L = math.radians(lean)
        up = o * math.sin(L) + np.array([0, 0, 1.0]) * math.cos(L)
        nrm = np.cross(t, up)
        C = o * R0 + np.array([0, 0, H])
        ids = []
        for (px, py) in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            p = C + t * px * size / 2 + up * py * size / 2
            ids.append(m.vert(tuple(p), ((px + 1) / 2, (1 - py) / 2), tuple(nrm)))
        m.tri(ids[0], ids[1], ids[2]); m.tri(ids[0], ids[2], ids[3])
    m.write(name)


if __name__ == "__main__":
    plate(); hexring(); core(); shock(); hexgrid(); spark(); drop()
    plates("SM_VG_Plates", 6, 215.0, 100.0, 155.0, 36.0, math.pi / 6)
    plates("SM_VG_PlatesIn", 6, 125.0, 55.0, 95.0, 60.0, 0.0)
    if len(sys.argv) > 1:
        preview(sys.argv[1])
