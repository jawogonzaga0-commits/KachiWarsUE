"""Shared constants & helpers for the Skybridge ARAM (/Game/KachiWars/Maps/L_Arena_Skybridge) pipeline.

Coordinate convention (direct Unreal cm; 1 m = 100 cm):
  X: West (-X, Red Team)  ->  East (+X, Blue Team)
  Y: North (-Y, near side in iso_ref) -> South (+Y, far side in iso_ref)
  Z: Up (+Z; walkable bridge deck surface is exact Z = 0)
"""
import math
import os
import unreal

ROOT = '/Game/KachiWars'
SKY = ROOT + '/ArenaSkybridge'
TEX = SKY + '/Textures'
MAT = SKY + '/Materials'
MI = SKY + '/Materials/Instances'
MESH = SKY + '/Meshes'
MAP = ROOT + '/Maps/L_Arena_Skybridge'

HERE = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else \
    r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arenaskybridge'

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

# ---- Skybridge ARAM palette (faithful to high-altitude overcast cyber-skybridge reference) ----
COLORS = {
    'deckBase':       '#1D2430',
    'deckRedTint':    '#3A2326',
    'deckBlueTint':   '#1A2E3F',
    'darkSteel':      '#1B2534',
    'deepArmor':      '#101722',
    'lightTrim':      '#42546C',
    'gold':           '#DDA942',
    'copperGold':     '#C48448',
    'skyscraper':     '#33455C',
    'skyscraperFore': '#1D2939',
    'relayHull':      '#2B3C52',
    'cyan':           '#14ECFF',
    'cyanCore':       '#00D8FF',
    'cyanRim':        '#B8FFFF',
    'cyanSoft':       '#3CD4FF',
    'iceWhite':       '#E2F2FF',
    'redCrystal':     '#FF1B2B',
    'redCore':        '#FF1222',
    'redRim':         '#FF7C50',
    'orange':         '#FF581A',
    'orangeCore':     '#FF4414',
    'orangeRim':      '#FFB64A',
    'shieldRed':      '#FF2A42',
    'teal':           '#12E8C6',
    'tealRim':        '#8CFFF2',
    'grassDark':      '#0B3D2C',
    'grassMid':       '#15803D',
    'grassLush':      '#22C55E',
    'grassTip':       '#4ADE80',
    'grassSoil':      '#0E1E1B',
    'violet':         '#7D58FF',
    'violetRim':      '#38F0FF',
    'cloudTop':       '#F2F6FB',
    'cloudShadow':    '#9BB2CA',
    'skyHorizon':     '#D6E2EE',
    'skyZenith':      '#9BB4CC',
    'skyGround':      '#BDD0E2',
}


def srgb_to_lin(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def lin(hexstr, a=1.0, mul=1.0):
    """'#RRGGBB' (sRGB) -> unreal.LinearColor (linear)."""
    h = hexstr.lstrip('#')
    r, g, b = (int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))
    return unreal.LinearColor(srgb_to_lin(r) * mul, srgb_to_lin(g) * mul, srgb_to_lin(b) * mul, a)


def col(name, a=1.0, mul=1.0):
    return lin(COLORS[name], a, mul)


def hexcolor(h):
    r, g, b = bytes.fromhex(h.lstrip('#'))
    return unreal.Color(r=r, g=g, b=b, a=255)


def P(x_m, y_m, z_m=0.0):
    """Metres (X=East/Blue, Y=South, Z=Up) -> Unreal Vector (cm)."""
    return unreal.Vector(float(x_m) * 100.0, float(y_m) * 100.0, float(z_m) * 100.0)


def ensure_dir(path):
    if not eal.does_directory_exist(path):
        eal.make_directory(path)


def log(*a):
    print('KWSKY', *a)


# ---- Canonical Skybridge ARAM Deck Polygon (cm, strictly CCW, symmetric in X & Y) ----
# Total span X in [-6600, +6600] (132 m):
#   - Chamfered widened Nexus plazas at |X| in [4800..6600], Y out to +-1340 cm, end nose chamfer at (6600, +-960)
#   - Main straight tower corridors |X| in [2400..4580], Y = +-1200 cm (24 m wide)
#   - Extended Top (-Y) & Bottom (+Y) mid-battle flank wings X in [-1850..+1850], Y = +-2450 cm (49 m wide!)
#     tapering cleanly back to Y = +-1200 cm at |X| = 2400 cm
DECK_HALF_TOP = [
    (-6600.0,   960.0),
    (-6220.0,  1340.0),
    (-4800.0,  1340.0),
    (-4580.0,  1200.0),
    (-2400.0,  1200.0),
    (-1850.0,  2450.0),
    ( 1850.0,  2450.0),
    ( 2400.0,  1200.0),
    ( 4580.0,  1200.0),
    ( 4800.0,  1340.0),
    ( 6220.0,  1340.0),
    ( 6600.0,   960.0),
]


def deck_half_width_cm(x_cm):
    """Exact walkable deck half-width |Y| (cm) at any X along DECK_HALF_TOP."""
    ax = abs(float(x_cm))
    if ax <= 1850.0:
        return 2450.0
    if ax <= 2400.0:
        t = (ax - 1850.0) / (2400.0 - 1850.0)
        return 2450.0 + (1200.0 - 2450.0) * t
    if ax <= 4580.0:
        return 1200.0
    if ax <= 4800.0:
        t = (ax - 4580.0) / (4800.0 - 4580.0)
        return 1200.0 + (1340.0 - 1200.0) * t
    if ax <= 6220.0:
        return 1340.0
    t = min(1.0, (ax - 6220.0) / (6600.0 - 6220.0))
    return 1340.0 + (960.0 - 1340.0) * t


def _offset_ccw_polygon(poly, inset):
    """Exact perpendicular mitered edge offset for a simple CCW 2D polygon (positive = inward, negative = outward)."""
    if abs(inset) < 1e-4:
        return list(poly)
    n = len(poly)
    lines = []
    for i in range(n):
        x0, y0 = poly[i]
        x1, y1 = poly[(i + 1) % n]
        dx, dy = x1 - x0, y1 - y0
        L = math.hypot(dx, dy)
        if L < 1e-6:
            lines.append((x0, y0, 1.0, 0.0))
            continue
        # For CCW polygon in UE XY (signed area > 0), inward normal is (-dy/L, +dx/L)
        ix, iy = -dy / L, dx / L
        lines.append((x0 + ix * inset, y0 + iy * inset, dx / L, dy / L))
    out = []
    for i in range(n):
        px, py, ux, uy = lines[(i - 1) % n]
        qx, qy, vx, vy = lines[i]
        det = ux * vy - uy * vx
        if abs(det) < 1e-5:
            out.append((qx, qy))
        else:
            t = ((qx - px) * vy - (qy - py) * vx) / det
            # Clamp miter spike on sharp corners just in case
            ox, oy = px + ux * t, py + uy * t
            out.append((ox, oy))
    return out


def deck_polygon_cm(inset=0.0):
    """Return 24-vertex strictly-CCW polygon for the Skybridge deck (optionally perpendicularly inset/outset)."""
    pts_pos_y = list(DECK_HALF_TOP)
    pts_neg_y = [(x, -y) for (x, y) in pts_pos_y]
    base_poly = ensure_ccw(pts_neg_y + list(reversed(pts_pos_y)))
    return ensure_ccw(_offset_ccw_polygon(base_poly, float(inset)))


def ensure_ccw(pts):
    """Guarantee positive signed area (CCW in XY) so GeometryScript extrusions face outward."""
    area = 0.0
    n = len(pts)
    for i in range(n):
        x0, y0 = pts[i]
        x1, y1 = pts[(i + 1) % n]
        area += (x0 * y1 - x1 * y0)
    return list(pts) if area >= 0.0 else list(reversed(pts))


# ---- Canonical Gameplay Markers (metres -> cm via P()) ----
HERO_SPAWN_OFFSETS = [
    (62.5,  0.0),
    (61.2, -4.8),
    (61.2,  4.8),
    (57.0, -8.6),
    (57.0,  8.6),
]

MINION_SPAWN_YS = (-3.0, -2.0, -1.0, 0.0, 1.0, 2.0, 3.0)

TOWER_POSITIONS = [
    ('Red',  1, -17.5, 0.0,   0.0),
    ('Red',  2, -38.5, 0.0,   0.0),
    ('Blue', 1,  17.5, 0.0, 180.0),
    ('Blue', 2,  38.5, 0.0, 180.0),
]

# 4 Luminous Cyber-Crystal Stealth Bushes tucked along straight outer corridor rails (between T1 & T2 towers)
CRYSTAL_BUSHES = [
    # (name, x_m, y_m, yaw_deg, theme)
    ('North_West', -29.0, -10.7,   0.0, 'teal'),
    ('North_East',  29.0, -10.7, 180.0, 'teal'),
    ('South_West', -29.0,  10.7,  10.0, 'violet'),
    ('South_East',  29.0,  10.7, 190.0, 'violet'),
]

# 10 Lush Tall Stealth Grass Patches hiding heroes across BOTH extended Top (-Y) & Bottom (+Y) wings + mid flanks!
STEALTH_GRASS_PATCHES = [
    # (name, x_m, y_m, yaw_deg, scale_xy)
    # Extended Top (-Y) battle flank bay (3 wide ambush patches)
    ('Top_West',       -12.5, -19.8,  10.0, 1.08),
    ('Top_Mid',          0.0, -21.2,   0.0, 1.18),
    ('Top_East',        12.5, -19.8, -10.0, 1.08),
    # Extended Bottom (+Y) battle flank bay (3 wide ambush patches)
    ('Bot_West',       -12.5,  19.8, 170.0, 1.08),
    ('Bot_Mid',          0.0,  21.2, 180.0, 1.18),
    ('Bot_East',        12.5,  19.8, 190.0, 1.08),
    # Mid-lane entrance flank grass (between main lane and extended bays)
    ('Mid_North_West', -10.4, -11.6,   6.0, 0.98),
    ('Mid_North_East',  10.4, -11.6, 174.0, 0.98),
    ('Mid_South_West', -10.4,  11.6,  -6.0, 0.98),
    ('Mid_South_East',  10.4,  11.6, 186.0, 0.98),
]

# 6 Cascading Holographic Data-Waterfalls pouring off both flanks of the bridge into the clouds
WATERFALLS = [
    # Near side in iso_ref (-Y North rail) — mid waterfall moved cleanly to new outer Top extended bay lip (-25.15 m)!
    ('North_Red',  -34.0, -12.65,   0.0, 1.00),
    ('North_Mid',    2.0, -25.15,   0.0, 1.25),
    ('North_Blue',  38.0, -12.65,   0.0, 1.05),
    # Far side in iso_ref (+Y South rail) — mid waterfall moved cleanly to new outer Bottom extended bay lip (+25.15 m)!
    ('South_Red',  -38.0,  12.65, 180.0, 1.00),
    ('South_Mid',   -2.0,  25.15, 180.0, 1.25),
    ('South_Blue',  34.0,  12.65, 180.0, 1.05),
]


def get_skybridge_markers():
    """Return list of (tag, x_m, y_m, z_m, yaw_deg) for every required Skybridge ARAM marker."""
    out = [('KW.Map.Skybridge', 0.0, 0.0, 0.0, 0.0)]
    for team, sg, yaw in (('Red', -1.0, 0.0), ('Blue', 1.0, 180.0)):
        out.append(('KW.Core.' + team, sg * 56.5, 0.0, 0.0, yaw))
        out.append(('KW.Fountain.' + team, sg * 60.5, 0.0, 0.0, yaw))
        out.append(('KW.Shop.' + team, sg * 60.5, 0.0, 0.0, yaw))
        for idx, (ax, ay) in enumerate(HERO_SPAWN_OFFSETS, start=1):
            out.append(('KW.HeroSpawn.%s.%d' % (team, idx), sg * ax, ay, 0.10, yaw))
        for idx, my in enumerate(MINION_SPAWN_YS, start=1):
            out.append(('KW.MinionSpawn.%s.%d' % (team, idx), sg * 48.5, my, 0.0, yaw))
        out.append(('KW.MinionGoal.' + team, -sg * 51.5, 0.0, 0.0, yaw))
    for team, tier, tx, ty, tyaw in TOWER_POSITIONS:
        out.append(('KW.Tower.%s.Mid.%d' % (team, tier), tx, ty, 0.0, tyaw))
    for gname, gx, gy, gyaw, _ in STEALTH_GRASS_PATCHES:
        out.append(('KW.Bush.Grass_' + gname, gx, gy, 0.0, gyaw))
    for bname, bx, by, byaw, _ in CRYSTAL_BUSHES:
        out.append(('KW.Bush.Crystal_' + bname, bx, by, 0.0, byaw))
    out.append(('KW.Rune.North', 0.0, 0.0, 0.0, 0.0))
    out.append(('KW.CameraBounds.Min', -67.0, -29.0, 0.0, 0.0))
    out.append(('KW.CameraBounds.Max',  67.0,  29.0, 0.0, 0.0))
    return out
