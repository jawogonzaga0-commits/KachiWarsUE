"""Shared constants, coordinates, and helpers for the 3-Lane Minimalist Obsidian MOBA Arena (L_Arena_3Lane).

All coordinates are directly in Unreal Engine centimetres (X, Y, Z).
Arena playable bounds: [-7600, +7600] cm (152 m x 152 m).
Diagonal River axis: X = Y (from NW (-6800,-6800) to SE (+6800,+6800)), Z = -180 cm.
Radiant / Red Base (SW, Ice-Cyan Obsidian): centered around (-5800, +5800, +120).
Dire / Blue Base (NE, Warm Amber-Orange Obsidian): centered around (+5800, -5800, +120).
High-ground Jungle Plateaus: Z = +220 cm.
"""
import math
import os
import unreal

ROOT = '/Game/KachiWars'
# Existing shared cyberpunk environment assets (read-only reuse)
ENV_TEX = ROOT + '/Environment/Textures'
ENV_MAT = ROOT + '/Environment/Materials'
ENV_MI = ROOT + '/Environment/Materials/Instances'
ENV_MESH = ROOT + '/Environment/Meshes'
ENV_MODELS = ROOT + '/Environment/Models'

# New standalone 3-lane assets
A3L = ROOT + '/Arena3Lane'
TEX3L = A3L + '/Textures'
MAT3L = A3L + '/Materials'
MESH3L = A3L + '/Meshes'
MAP3L = ROOT + '/Maps/L_Arena_3Lane'

HERE = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else \
    r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena3lane'

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

SQRT2 = math.sqrt(2.0)

# Elevations (cm) — Dota 2 shallow continuous river (78 cm valley, 12 cm ankle-deep water!)
Z_RIVER_BED = -140.0
Z_PLASMA = -78.0
Z_RIVER = -78.0
Z_WATER = -66.0
Z_LANE = 0.0
Z_BASE = 120.0
Z_CLIFF = 220.0

# Playable bounds (cm)
ARENA_HALF = 7600.0
NAV_HALF = 8200.0

# 3-Lane Minimalist Dark-Obsidian Diorama Palette (WebGPU-optimized, ACES-calibrated)
COLORS = {
    # Blueprint void diorama backdrop
    'voidBg': '#111722',
    'voidGrid': '#2A3A50',

    # Core natural soil / mossy forest terrain + sculpted dark rock architecture (Pure Nature + ACES-calibrated)
    'laneRoad': '#C4B6A2',        # Packed natural compacted earth/gravel lane soil (crisp contrast vs mossy jungle)
    'jungleFloor': '#A6907A',     # Rich natural forest soil earth (multiplied over T_KW3L_Soil_D without crushing)
    'jungleMoss': '#86B874',      # Lush natural Pure Nature forest moss/grass (multiplied over T_KW3L_Moss_D)
    'rockWall': '#8C99A8',        # Weathered dark basalt-slate cliff rock (multiplied over T_KW3L_Soil_D)
    'rockCap': '#8AB878',         # Sunlit mossy weathered rock cap
    'perimeterFrame': '#56667E',
    'pitFloor': '#94897B',        # Damp river-edge mud & rocky soil inside boss pits & camp alcoves
    'brushDark': '#285A3C',       # Rich opaque forest emerald stealth grass
    'brushRim': '#5CA864',        # Sunlit forest leaf rim on stealth grass

    # SW Base (Radiant / Red spawn): Matte cool obsidian + Ice-Cyan accents
    'iceCyan': '#38D4FF',
    'iceCyanBright': '#64E4FF',
    'radiantDeck': '#2C394C',
    'radiantBody': '#3E4F66',
    'radiantWhite': '#3E4F66',     # backward-compat alias -> SW base body
    'radiantTrim': '#576C88',
    'radiantCyan': '#38D4FF',
    'radiantRed': '#38D4FF',       # backward-compat alias -> SW base Ice-Cyan accent

    # NE Base (Dire / Blue spawn): Matte dark charcoal-obsidian + Warm Amber-Orange accents
    'warmAmber': '#FF7A38',
    'warmAmberBright': '#FFB067',
    'direDeck': '#362D2E',
    'direBody': '#493C3B',
    'direObsidian': '#493C3B',     # backward-compat alias -> NE base body
    'direTrim': '#68544C',
    'direIron': '#68544C',         # backward-compat alias -> NE base trim
    'direCrimson': '#FF7A38',      # backward-compat alias -> NE base Warm Amber accent
    'direBlue': '#FFB067',         # backward-compat alias -> NE base bright amber core

    # Dota 2 shallow clear river palette (visible mossy pebble bed through slate-teal water + crisp shoreline foam)
    'riverDeep': '#194955',
    'riverMid': '#266A75',
    'riverGlow': '#3F9498',
    'riverBright': '#6BC2C2',
    'riverFoam': '#DCF6F4',
    'riverBed': '#685F4B',
    'traceRiverTeal': '#45D0CE',

    # Backward-compatible shared neutral & accent keys (mapped to minimalist obsidian palette)
    'wetRoad': '#313D4F',
    'wetJungle': '#263040',
    'wetCliff': '#3B485C',
    'darkAlloy': '#323D4E',
    'steelTrim': '#4D5C73',
    'steelLight': '#677B96',
    'deepNavy': '#111722',
    'cyan': '#38D4FF',
    'teal': '#21707B',
    'plasmaCore': '#55D4D2',
    'emerald': '#45D0CE',
    'gold': '#FFB067',
    'violet': '#38D4FF',
    'magenta': '#FF7A38',
    'lavaOrange': '#FF7A38',
    'white': '#E8F2FA',
}


def srgb_to_lin(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def lin(hexstr, a=1.0, mul=1.0):
    h = hexstr.lstrip('#')
    r, g, b = (int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))
    return unreal.LinearColor(srgb_to_lin(r) * mul, srgb_to_lin(g) * mul, srgb_to_lin(b) * mul, a)


def col(name, a=1.0, mul=1.0):
    return lin(COLORS[name], a, mul)


def hexcolor(h):
    r, g, b = bytes.fromhex(h.lstrip('#'))
    return unreal.Color(r=r, g=g, b=b, a=255)


def V(x, y, z=0.0):
    return unreal.Vector(float(x), float(y), float(z))


def uv_to_xy(u, v):
    """River-aligned coords (u along NW->SE river axis, v perpendicular toward SW/Red) -> world (x, y)."""
    x = (u - v) / SQRT2
    y = (u + v) / SQRT2
    return (x, y)


def xy_to_uv(x, y):
    return ((x + y) / SQRT2, (y - x) / SQRT2)


def ensure_dir(path):
    if not eal.does_directory_exist(path):
        eal.make_directory(path)


def log(*a):
    print('KW3LANE', *a)


# ==============================================================================
# Authoritative Geometry Polygons (shared between m02_meshes, m03_build_level, m04_validate)
# ==============================================================================

# River bank profile along u (from NW -7600*sqrt2 to SE +7600*sqrt2):
# v_bank(u) = half-width of river trench:
#   - Normal canal bank: 620 cm
#   - Recessed ramp pockets (5 total: outer NW, inner NW, Mid, inner SE, outer SE): 1100..1120 cm
#   - Widened Boss Containment Pit basins (u = +-3960): 1160 cm
RIVER_BANK_UV = [
    (-10800.0, 620.0),
    (-6915.0, 620.0),
    (-6900.0, 1100.0),   # Outer NW river ramp pocket (-6600)
    (-6300.0, 1100.0),
    (-6285.0, 620.0),
    (-5000.0, 620.0),
    (-4750.0, 1160.0),   # North Boss Containment Pit basin (-3960)
    (-3150.0, 1160.0),
    (-2900.0, 620.0),
    (-2465.0, 620.0),
    (-2450.0, 1100.0),   # Inner NW jungle river ramp pocket (-2150)
    (-1850.0, 1100.0),
    (-1835.0, 620.0),
    (-585.0, 620.0),
    (-570.0, 1120.0),    # Mid Lane wide river ramp pocket (0)
    (570.0, 1120.0),
    (585.0, 620.0),
    (1835.0, 620.0),
    (1850.0, 1100.0),    # Inner SE jungle river ramp pocket (+2150)
    (2450.0, 1100.0),
    (2465.0, 620.0),
    (2900.0, 620.0),
    (3150.0, 1160.0),    # South Boss Containment Pit basin (+3960)
    (4750.0, 1160.0),
    (5000.0, 620.0),
    (6285.0, 620.0),
    (6300.0, 1100.0),    # Outer SE river ramp pocket (+6600)
    (6900.0, 1100.0),
    (6915.0, 620.0),
    (10800.0, 620.0),
]


def half_slab_polygon_red():
    """CCW polygon in world XY for the SW (Red) Z=0 terrain half-slab.
    Carves out the diagonal river channel and boss-pit basins cleanly.
    Rotated by yaw=180 gives the exact NE (Blue) Z=0 half-slab.
    """
    pts = [(-8000.0, 8000.0)]  # SW outer corner (beyond playable 7600 to sit under perimeter wall)
    # Walk from SE corner (+8000,+8000) along river bank back to NW (-8000,-8000) so polygon is CCW in XY
    # Wait: in UE XY (X right, Y down in top-down or Y right-hand), let's verify signed area and ensure CCW!
    bank = [uv_to_xy(u, v) for (u, v) in RIVER_BANK_UV]
    # Clip endpoints cleanly onto the square [-8000, +8000]
    # u=-10800, v=620 -> x=-8075, y=-7198; let's intersect x=-8000 directly:
    # At x = -8000, y - x = 620*sqrt2 = 876.8 -> y = -7123.2
    # At y = +8000, y - x = 620*sqrt2 = 876.8 -> x = +7123.2
    poly = [
        (-8000.0, 8000.0),
        (7123.0, 8000.0),
    ]
    # Walk bank from SE (u=+5200) to NW (u=-5200)
    for (u, v) in reversed(RIVER_BANK_UV[1:-1]):
        poly.append(uv_to_xy(u, v))
    poly.append((-8000.0, -7123.0))
    return ensure_ccw(poly)


def ensure_ccw(pts):
    area = 0.0
    for i in range(len(pts)):
        x1, y1 = pts[i]
        x2, y2 = pts[(i + 1) % len(pts)]
        area += x1 * y2 - x2 * y1
    return list(pts) if area > 0 else list(reversed(pts))


# Base Citadel Deck polygon (Red SW; Blue NE is rotated yaw=180)
# Covers [-7200..-3500] x [+3500..+7200] with diagonal chamfer y - x = 8200 facing Mid lane.
BASE_DECK_POLY_RED = ensure_ccw([
    (-7200.0, 7200.0),
    (-3500.0, 7200.0),
    (-3500.0, 4700.0),
    (-4700.0, 3500.0),
    (-7200.0, 3500.0),
])

# High-Ground Jungle Plateaus (Z = +220 cm, Red side; Blue side is exact yaw=180 mirror!)
# Plateau 1 (Inner): holds RedMed (-3800, 2200, 220) and RedLarge (-4600, 600, 220)
PLATEAU_INNER_RED = ensure_ccw([
    (-5250.0, -50.0),
    (-3250.0, -50.0),
    (-2950.0, 1550.0),
    (-3250.0, 2350.0),
    (-4200.0, 2900.0),
    (-5250.0, 2600.0),
])

# Plateau 2 (Outer): holds SecretShop.West (-4500, -1400, 220) and RedAncient (-4800, -2800, 220)
PLATEAU_OUTER_RED = ensure_ccw([
    (-5350.0, -3550.0),
    (-4400.0, -3150.0),
    (-3950.0, -2200.0),
    (-3700.0, -1000.0),
    (-4250.0, -750.0),
    (-5350.0, -850.0),
])

# Plateau 3 (Lookout): SW Bot-Mid high-ground tactical warding cliff (clear of RedSmall (-2000, 4600, 0)!)
PLATEAU_LOOKOUT_RED = ensure_ccw([
    (-650.0, 2350.0),
    (550.0, 2600.0),
    (2050.0, 4100.0),
    (1550.0, 5050.0),
    (-800.0, 5050.0),
    (-1050.0, 3400.0),
])


def poly_centroid(pts):
    cx = sum(p[0] for p in pts) / len(pts)
    cy = sum(p[1] for p in pts) / len(pts)
    return (cx, cy)


def poly_centered(pts):
    cx, cy = poly_centroid(pts)
    return [(x - cx, y - cy) for (x, y) in pts], (cx, cy)


# ==============================================================================
# Authoritative Gameplay Markers (Contracts for FKWArenaMarkers 3-Lane Mode)
# ==============================================================================
def get_all_markers():
    """Returns list of (tag, (x, y, z), yaw_deg)."""
    m = []
    # Map mode & camera bounds
    m.append(('KW.Map.ThreeLane', (0, 0, 0), 0.0))
    m.append(('KW.CameraBounds.Min', (-7600, -7600, 0), 0.0))
    m.append(('KW.CameraBounds.Max', (7600, 7600, 0), 0.0))

    # Bases, Fountains, Shops, Cores, Hero Spawns
    m.append(('KW.Fountain.Red', (-6600, 6600, 120), -45.0))
    m.append(('KW.Fountain.Blue', (6600, -6600, 120), 135.0))
    m.append(('KW.Shop.Red', (-6400, 6200, 120), -45.0))
    m.append(('KW.Shop.Blue', (6400, -6200, 120), 135.0))
    m.append(('KW.Core.Red', (-5600, 5600, 120), -45.0))
    m.append(('KW.Core.Blue', (5600, -5600, 120), 135.0))

    spawn_offsets_red = [
        (0, 0), (-180, 140), (140, -180), (-260, -120), (120, 260)
    ]
    for i, (dx, dy) in enumerate(spawn_offsets_red, 1):
        m.append((f'KW.HeroSpawn.Red.{i}', (-6600 + dx, 6600 + dy, 120), -45.0))
        m.append((f'KW.HeroSpawn.Blue.{i}', (6600 - dx, -6600 - dy, 120), 135.0))

    # 22 Defense Towers (3 tiers per lane + 2 core guardians per team)
    # Note: Blue Top towers sit physically on Top lane (Y=-6200) and Blue Bot towers on Bot lane (X=+6200),
    # forming the exact river-mirrored (and negated-XY) set of 11 Blue positions!
    towers_red = [
        ('Top.1', (-6200, -2400, 0), -90.0),
        ('Top.2', (-6200, 1200, 0), -90.0),
        ('Top.3', (-6000, 4000, 120), -90.0),
        ('Mid.1', (-1600, 1600, 0), -45.0),
        ('Mid.2', (-3100, 3100, 0), -45.0),
        ('Mid.3', (-4400, 4400, 120), -45.0),
        ('Bot.1', (2400, 6200, 0), 0.0),
        ('Bot.2', (-1200, 6200, 0), 0.0),
        ('Bot.3', (-4000, 6000, 120), 0.0),
        ('Core.1', (-5200, 5950, 120), -45.0),
        ('Core.2', (-5950, 5200, 120), -45.0),
    ]
    towers_blue = [
        ('Top.1', (-2400, -6200, 0), 180.0),
        ('Top.2', (1200, -6200, 0), 180.0),
        ('Top.3', (4000, -6000, 120), 180.0),
        ('Mid.1', (1600, -1600, 0), 135.0),
        ('Mid.2', (3100, -3100, 0), 135.0),
        ('Mid.3', (4400, -4400, 120), 135.0),
        ('Bot.1', (6200, 2400, 0), 90.0),
        ('Bot.2', (6200, -1200, 0), 90.0),
        ('Bot.3', (6000, -4000, 120), 90.0),
        ('Core.1', (5200, -5950, 120), 135.0),
        ('Core.2', (5950, -5200, 120), 135.0),
    ]
    for suffix, pos, yaw in towers_red:
        m.append((f'KW.Tower.Red.{suffix}', pos, yaw))
    for suffix, pos, yaw in towers_blue:
        m.append((f'KW.Tower.Blue.{suffix}', pos, yaw))

    # 2 Secret Shop Alcoves (high ground Z=+220)
    m.append(('KW.SecretShop.West', (-4500, -1400, 220), 45.0))
    m.append(('KW.SecretShop.East', (4500, 1400, 220), -135.0))

    # 2 Fortified Shallow River Boss Containment Pits (Z_RIVER = -78)
    m.append(('KW.Boss.NorthTitan', (-2800, -2800, -78), 45.0))
    m.append(('KW.Boss.SouthWarlord', (2800, 2800, -78), -135.0))

    # 8 High-Tech Jungle Neutral Camps
    camps = [
        ('RedSmall', (-2000, 4600, 0)),
        ('RedMed', (-3800, 2200, 220)),
        ('RedLarge', (-4600, 600, 220)),
        ('RedAncient', (-4800, -2800, 220)),
        ('BlueSmall', (2000, -4600, 0)),
        ('BlueMed', (3800, -2200, 220)),
        ('BlueLarge', (4600, -600, 220)),
        ('BlueAncient', (4800, 2800, 220)),
    ]
    for cid, pos in camps:
        m.append((f'KW.Camp3L.{cid}', pos, 0.0))

    # 2 Power Rune Shrines (in shallow river Z_RIVER = -78)
    m.append(('KW.Rune.North', (-1200, -1200, -78), 45.0))
    m.append(('KW.Rune.South', (1200, 1200, -78), -135.0))

    # 3-Lane Waypoints (Top, Mid, Bot — Mid.1 sits directly in the continuous shallow river!)
    lanes = [
        ('Top.0', (-5600, 4200, 120), -90.0),
        ('Top.1', (-6200, 0, 0), -90.0),
        ('Top.2', (-6200, -6200, 0), 0.0),
        ('Top.3', (0, -6200, 0), 0.0),
        ('Top.4', (4200, -5600, 120), 0.0),
        ('Mid.0', (-4500, 4500, 120), -45.0),
        ('Mid.1', (0, 0, -78), -45.0),
        ('Mid.2', (4500, -4500, 120), -45.0),
        ('Bot.0', (-4200, 5600, 120), 0.0),
        ('Bot.1', (0, 6200, 0), 0.0),
        ('Bot.2', (6200, 6200, 0), -90.0),
        ('Bot.3', (6200, 0, 0), -90.0),
        ('Bot.4', (5600, -4200, 120), -90.0),
    ]
    for suffix, pos, yaw in lanes:
        m.append((f'KW.Lane.{suffix}', pos, yaw))

    return m
