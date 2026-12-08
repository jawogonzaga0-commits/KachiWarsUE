"""Skybridge ARAM step 3: author all procedural 3D meshes under /Game/KachiWars/ArenaSkybridge/Meshes/
using UE 5.9 Geometry Script (bevelled, multi-material, WebGPU-friendly nanite=False).

Run: & "...\Tools\kw_run.ps1" py "...\Tools\Scripts\arenaskybridge\s03_meshes.py"
"""
import math
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else
                r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arenaskybridge')
import unreal
from kwsky_common import *

GP = unreal.GeometryScript_Primitives
GM = unreal.GeometryScript_MeshModeling
GE = unreal.GeometryScript_MeshEdits
GSEL = unreal.GeometryScript_MeshSelection
GMAT = unreal.GeometryScript_Materials
GN = unreal.GeometryScript_Normals
BASE = unreal.GeometryScriptPrimitiveOriginMode.BASE
CENTER = unreal.GeometryScriptPrimitiveOriginMode.CENTER

ensure_dir(MESH)


def O(mid, flip=False, group=True):
    o = unreal.GeometryScriptPrimitiveOptions()
    o.material_id = mid
    o.polygroup_mode = unreal.GeometryScriptPrimitivePolygroupMode.PER_FACE if group else unreal.GeometryScriptPrimitivePolygroupMode.SINGLE_GROUP
    o.flip_orientation = flip
    return o


def TF(x=0.0, y=0.0, z=0.0, yaw=0.0, pitch=0.0, roll=0.0, s=(1.0, 1.0, 1.0)):
    return unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw), unreal.Vector(*s))


def bevel(m, dist, subdiv=1):
    if dist <= 0:
        return m
    bo = unreal.GeometryScriptMeshBevelOptions()
    bo.bevel_distance = dist
    bo.subdivisions = subdiv
    GM.apply_mesh_polygroup_bevel(m, bo)
    return m


def tmp():
    return unreal.DynamicMesh()


def polar(r, deg, z=0.0):
    a = math.radians(deg)
    return (r * math.cos(a), r * math.sin(a), z)


class K:
    """GeometryScript multi-material kit mesh builder."""

    def __init__(self, slots):
        self.m = unreal.DynamicMesh()
        self.slots = slots
        self.ids = {n: i for i, (n, _) in enumerate(slots)}

    def id(self, slot):
        return self.ids[slot]

    def _mat(self, part, slot):
        GMAT.enable_material_i_ds(part)
        part, sel = GSEL.create_select_all_mesh_selection(part)
        GMAT.set_material_id_for_mesh_selection(part, sel, self.id(slot))

    def append(self, part, tf):
        GMAT.enable_material_i_ds(self.m)
        GE.append_mesh(self.m, part, tf)

    def box(self, slot, dx, dy, dz, tf, bev=1.5, center=False):
        t = tmp()
        GP.append_box(t, O(self.id(slot)), TF(), dx, dy, dz, 0, 0, 0, CENTER if center else BASE)
        if bev > 0:
            bevel(t, min(bev, dx * 0.22, dy * 0.22, dz * 0.22))
        self._mat(t, slot)
        self.append(t, tf)

    def prism(self, slot, r_bottom, r_top, h, sides, tf, bev=1.2, phase=None):
        t = tmp()
        GP.append_cone(t, O(self.id(slot)), TF(yaw=(180.0 / sides if phase is None else phase)),
                       r_bottom, max(r_top, 0.05), h, sides, 1, True, BASE)
        if bev > 0 and sides <= 8:
            bevel(t, min(bev, h * 0.18))
        self._mat(t, slot)
        self.append(t, tf)

    def cyl(self, slot, r, h, tf, steps=32, capped=True, flip=False):
        t = tmp()
        GP.append_cylinder(t, O(self.id(slot), flip, group=False), TF(), r, h, steps, 0, capped, BASE)
        self._mat(t, slot)
        self.append(t, tf)

    def cone(self, slot, r_bottom, r_top, h, tf, steps=32, capped=True, flip=False):
        t = tmp()
        GP.append_cone(t, O(self.id(slot), flip, group=False), TF(), r_bottom, max(r_top, 0.05), h, steps, 1, capped, BASE)
        self._mat(t, slot)
        self.append(t, tf)

    def sphere(self, slot, r, tf, lat=16, lon=24, flip=False, origin=CENTER):
        t = tmp()
        GP.append_sphere_lat_long(t, O(self.id(slot), flip, group=False), TF(), r, lat, lon, origin)
        self._mat(t, slot)
        self.append(t, tf)

    def torus(self, slot, R, r, tf, major=48, minor=10, degrees=360.0, offset=0.0):
        t = tmp()
        ro = unreal.GeometryScriptRevolveOptions()
        ro.revolve_degrees = degrees
        ro.degree_offset = offset
        GP.append_torus(t, O(self.id(slot), group=False), TF(), ro, R, r, major, minor, CENTER)
        self._mat(t, slot)
        self.append(t, tf)

    def ring(self, slot, r_in, r_out, thick, tf, steps=64, degrees=360.0, offset=0.0):
        t = tmp()
        ro = unreal.GeometryScriptRevolveOptions()
        ro.revolve_degrees = degrees
        ro.degree_offset = offset
        ro.fill_partial_revolve_endcaps = True
        ro.hard_normals = False
        w = (r_out - r_in) * 0.5
        poly = [unreal.Vector2D(-w, 0), unreal.Vector2D(w, 0), unreal.Vector2D(w, thick), unreal.Vector2D(-w, thick)]
        GP.append_revolve_polygon(t, O(self.id(slot), group=False), TF(), poly, ro, (r_in + r_out) * 0.5, steps)
        self._mat(t, slot)
        self.append(t, tf)

    def wall_arc(self, slot, r_in, r_out, h, tf, steps=24, degrees=90.0, offset=0.0, bev=1.5):
        t = tmp()
        ro = unreal.GeometryScriptRevolveOptions()
        ro.revolve_degrees = degrees
        ro.degree_offset = offset
        ro.fill_partial_revolve_endcaps = True
        w = (r_out - r_in) * 0.5
        poly = [unreal.Vector2D(-w, 0), unreal.Vector2D(w, 0), unreal.Vector2D(w, h), unreal.Vector2D(-w, h)]
        GP.append_revolve_polygon(t, O(self.id(slot)), TF(), poly, ro, (r_in + r_out) * 0.5, steps)
        if bev > 0:
            bevel(t, bev)
        self._mat(t, slot)
        self.append(t, tf)

    def extrude(self, slot, pts, h, tf, bev=0.0, top_slot=None):
        t = tmp()
        ccw = ensure_ccw(pts)
        GP.append_simple_extrude_polygon(t, O(self.id(slot)), TF(), [unreal.Vector2D(x, y) for x, y in ccw], h, 0, True, BASE)
        if bev > 0:
            bevel(t, bev)
        self._mat(t, slot)
        if top_slot is not None:
            t, sel = GSEL.select_mesh_elements_by_normal_angle(t, unreal.Vector(0, 0, 1), 3.0)
            GMAT.set_material_id_for_mesh_selection(t, sel, self.id(top_slot))
        self.append(t, tf)

    def rect(self, slot, dx, dy, tf, sx=0, sy=0):
        t = tmp()
        GP.append_rectangle_xy(t, O(self.id(slot), group=False), TF(), dx, dy, sx, sy)
        self._mat(t, slot)
        self.append(t, tf)

    def bar2d(self, slot, x0, y0, x1, y1, width, height, z=0.0, bev=0.4, overshoot=0.0):
        dx, dy = x1 - x0, y1 - y0
        L = math.hypot(dx, dy)
        if L < 1.0:
            return
        yaw = math.degrees(math.atan2(dy, dx))
        self.box(slot, L + width * overshoot, width, height, TF(x=(x0 + x1) * 0.5, y=(y0 + y1) * 0.5, z=z, yaw=yaw), bev=bev)

    def crystal_shard(self, slot, r_base, r_mid, h_shaft, h_tip, sides, tf):
        """Sharp faceted hexagonal/pentagonal gem crystal shard with chiseled spire point."""
        t = tmp()
        GP.append_cone(t, O(self.id(slot)), TF(), r_base, r_mid, h_shaft, sides, 1, True, BASE)
        GP.append_cone(t, O(self.id(slot)), TF(z=h_shaft), r_mid, 2.0, h_tip, sides, 1, True, BASE)
        self._mat(t, slot)
        self.append(t, tf)


# ---- Material slot definitions ----
M = MI + '/'
S_DECK = ('Deck', M + 'MI_KW_SkyDeck_Main')
S_STEEL = ('DarkSteel', M + 'MI_KW_SkyHull_DarkSteel')
S_DEEP = ('DeepArmor', M + 'MI_KW_SkyHull_DeepArmor')
S_TRIM = ('LightTrim', M + 'MI_KW_SkyHull_LightTrim')
S_GOLD = ('Gold', M + 'MI_KW_SkyHull_Gold')
S_SKYSCRAPER = ('Skyscraper', M + 'MI_KW_SkyHull_Skyscraper')
S_RELAY = ('RelayHull', M + 'MI_KW_SkyHull_Relay')

S_CYAN = ('Cyan', M + 'MI_KW_SkyGlow_Cyan')
S_CYAN_FLOW = ('CyanFlow', M + 'MI_KW_SkyGlow_CyanFlow')
S_CYAN_SOFT = ('CyanSoft', M + 'MI_KW_SkyGlow_CyanSoft')
S_WHITE = ('IceWhite', M + 'MI_KW_SkyGlow_IceWhite')
S_ORANGE = ('Orange', M + 'MI_KW_SkyGlow_Orange')
S_ORANGE_FLOW = ('OrangeFlow', M + 'MI_KW_SkyGlow_OrangeFlow')
S_RED_GLOW = ('RedGlow', M + 'MI_KW_SkyGlow_Red')

S_CRYSTAL_RED = ('Crystal', M + 'MI_KW_SkyCrystal_Red')
S_CRYSTAL_BLUE = ('Crystal', M + 'MI_KW_SkyCrystal_Blue')
S_GRASS_LUSH = ('GrassLush', M + 'MI_KW_SkyGrass_Lush')
S_GRASS_TEAL = ('GrassTeal', M + 'MI_KW_SkyGrass_TealTip')
S_GRASS_SOIL = ('GrassSoil', M + 'MI_KW_SkyGrass_Soil')
S_TEAM_GLOW = ('TeamGlow', M + 'MI_KW_SkyGlow_Orange')
S_TEAM_CORE = ('TeamCore', M + 'MI_KW_SkyGlow_Red')

BUILDERS = {}


def builder(name, slots, nanite=False, collision=None, split_angle=38.0):
    def deco(fn):
        BUILDERS[name] = (fn, slots, nanite, collision, split_angle)
        return fn
    return deco


# ==============================================================================
# 1. SM_KW_SkyDeck — Unified walkable bridge deck (exact Z = 0, collision='complex')
# ==============================================================================
@builder('SM_KW_SkyDeck', [S_DECK, S_STEEL], nanite=False, collision='complex')
def b_sky_deck(k):
    poly = deck_polygon_cm(inset=0.0)
    k.extrude('DarkSteel', poly, 60.0, TF(z=-60.0), bev=0.0, top_slot='Deck')


# ==============================================================================
# 2. SM_KW_SkyDeckTrim — Crisp glowing lane lines, circuit traces, tower & Nexus rings
# ==============================================================================
@builder('SM_KW_SkyDeckTrim', [S_ORANGE, S_WHITE, S_CYAN, S_ORANGE_FLOW, S_CYAN_FLOW, S_TRIM], nanite=False, collision=None)
def b_sky_deck_trim(k):
    # Outer glowing perimeter circuit line inset 88 cm from parapet edge
    poly = deck_polygon_cm(inset=88.0)
    n = len(poly)
    for i in range(n):
        x0, y0 = poly[i]
        x1, y1 = poly[(i + 1) % n]
        # Subdivide long horizontal spans across team transition zones (-850, +850)
        if abs(y0 - y1) < 1.0 and min(x0, x1) < -850.0 and max(x0, x1) > 850.0:
            xa, xb = (x0, x1) if x0 < x1 else (x1, x0)
            k.bar2d('Orange', xa, y0, -850.0, y0, 14.0, 1.4, z=0.3, bev=0.2, overshoot=0.15)
            k.bar2d('IceWhite', -850.0, y0, 850.0, y0, 14.0, 1.4, z=0.3, bev=0.2, overshoot=0.15)
            k.bar2d('Cyan', 850.0, y0, xb, y0, 14.0, 1.4, z=0.3, bev=0.2, overshoot=0.15)
        else:
            mx = 0.5 * (x0 + x1)
            slot = 'Orange' if mx < -700.0 else ('Cyan' if mx > 700.0 else 'IceWhite')
            k.bar2d(slot, x0, y0, x1, y1, 14.0, 1.4, z=0.3, bev=0.2, overshoot=0.2)

    # Secondary sleek metallic + glowing inner lane tracks along Y = +-580 cm
    for sy in (-1.0, 1.0):
        y = sy * 580.0
        k.bar2d('LightTrim', -4850.0, y, 4850.0, y, 22.0, 0.9, z=0.1, bev=0.1)
        k.bar2d('Orange', -4850.0, y, -900.0, y, 8.0, 1.4, z=0.3, bev=0.1)
        k.bar2d('IceWhite', -900.0, y, 900.0, y, 8.0, 1.4, z=0.3, bev=0.1)
        k.bar2d('Cyan', 900.0, y, 4850.0, y, 8.0, 1.4, z=0.3, bev=0.1)

        # Diagonal cyber-circuit spurs angling out from lane track toward side rails
        for sx, slot in ((-1.0, 'Orange'), (1.0, 'Cyan')):
            for bx in (1100.0, 2750.0, 4450.0):
                x_a = sx * bx
                x_b = sx * (bx + 240.0)
                k.bar2d(slot, x_a, sy * 580.0, x_b, sy * 880.0, 8.0, 1.3, z=0.3, bev=0.1, overshoot=0.15)
                k.bar2d(slot, x_b, sy * 880.0, sx * (bx + 540.0), sy * 880.0, 8.0, 1.3, z=0.3, bev=0.1, overshoot=0.15)

        # Sleek flank-bay cyber-circuit guides across BOTH extended Top (-Y) & Bottom (+Y) battle wings!
        wy_mid = sy * 1680.0
        k.bar2d('LightTrim', -1720.0, wy_mid, 1720.0, wy_mid, 18.0, 0.8, z=0.1, bev=0.1)
        k.bar2d('Orange', -1720.0, wy_mid, -720.0, wy_mid, 7.0, 1.3, z=0.3, bev=0.1)
        k.bar2d('IceWhite', -720.0, wy_mid, 720.0, wy_mid, 7.0, 1.3, z=0.3, bev=0.1)
        k.bar2d('Cyan', 720.0, wy_mid, 1720.0, wy_mid, 7.0, 1.3, z=0.3, bev=0.1)
        # Angled feeder lines connecting main lane Y=+-580 out into the extended Top & Bottom bays
        for sx, slot in ((-1.0, 'Orange'), (1.0, 'Cyan')):
            k.bar2d(slot, sx * 2120.0, sy * 580.0, sx * 1720.0, wy_mid, 8.0, 1.3, z=0.3, bev=0.1, overshoot=0.15)

    # Centerline glowing energy conduit segments along Y = 0 (cleanly stopping outside tower & relic rings)
    center_runs = [
        (-5020.0, -4120.0, 'OrangeFlow'),
        (-3580.0, -2020.0, 'OrangeFlow'),
        (-1480.0,  -780.0, 'Orange'),
        ( -780.0,  -220.0, 'IceWhite'),
        (  220.0,   780.0, 'IceWhite'),
        (  780.0,  1480.0, 'Cyan'),
        ( 2020.0,  3580.0, 'CyanFlow'),
        ( 4120.0,  5020.0, 'CyanFlow'),
    ]
    for x0, x1, slot in center_runs:
        k.bar2d('LightTrim', x0, 0.0, x1, 0.0, 32.0, 0.8, z=0.1, bev=0.1)
        k.bar2d(slot, x0, 0.0, x1, 0.0, 14.0, 1.5, z=0.3, bev=0.15)

    # Concentric glowing inlaid rings around all 4 mid-lane Tower bases
    for tx, slot in ((-3850.0, 'Orange'), (-1750.0, 'Orange'), (1750.0, 'Cyan'), (3850.0, 'Cyan')):
        k.ring('LightTrim', 200.0, 232.0, 0.9, TF(x=tx, z=0.1), steps=64)
        k.ring(slot, 210.0, 224.0, 1.5, TF(x=tx, z=0.3), steps=64)
        k.ring(slot, 266.0, 276.0, 1.4, TF(x=tx, z=0.3), steps=48, degrees=130.0, offset=25.0)
        k.ring(slot, 266.0, 276.0, 1.4, TF(x=tx, z=0.3), steps=48, degrees=130.0, offset=205.0)

    # Nexus plaza circular circuit rings & spokes linking the 5 hero spawn pads back into each Nexus
    for sg, slot in ((-1.0, 'Orange'), (1.0, 'Cyan')):
        nx = sg * 5650.0
        k.ring('LightTrim', 495.0, 526.0, 0.9, TF(x=nx, z=0.1), steps=64)
        k.ring(slot, 504.0, 518.0, 1.5, TF(x=nx, z=0.3), steps=64)
        # Spokes out to the 5 spawn pads
        for (ax, ay) in HERO_SPAWN_OFFSETS:
            px, py = sg * ax * 100.0, ay * 100.0
            dx, dy = px - nx, py
            d = math.hypot(dx, dy)
            if d > 540.0:
                ux, uy = dx / d, dy / d
                k.bar2d(slot, nx + ux * 518.0, uy * 518.0, px - ux * 150.0, py - uy * 150.0, 10.0, 1.4, z=0.3, bev=0.1)


# ==============================================================================
# 3. SM_KW_SkyBridgeHull — Sculpted side parapets, outrigger bays, waterfall hoods & deep armored hull
# ==============================================================================
@builder('SM_KW_SkyBridgeHull', [S_STEEL, S_DEEP, S_TRIM, S_CYAN_SOFT, S_ORANGE], nanite=False, collision=None)
def b_sky_bridge_hull(k):
    # 3a. Perimeter beveled parapets wrapping the entire 24-vertex bridge outline (centered 48 cm outside walkable deck)
    poly = deck_polygon_cm(inset=-48.0)
    n = len(poly)
    for i in range(n):
        x0, y0 = poly[i]
        x1, y1 = poly[(i + 1) % n]
        dx, dy = x1 - x0, y1 - y0
        L = math.hypot(dx, dy)
        if L < 5.0:
            continue
        mx, my = 0.5 * (x0 + x1), 0.5 * (y0 + y1)
        yaw = math.degrees(math.atan2(dy, dx))
        # Outward normal (for CCW polygon, outward right-hand normal is (dy/L, -dx/L))
        nx, ny = dy / L, -dx / L

        # Main armored parapet body (extends below deck down to z=-220 and up to z=+112)
        k.box('DarkSteel', L + 26.0, 96.0, 332.0, TF(x=mx, y=my, z=-220.0, yaw=yaw), bev=4.0)
        # Beveled light-steel top coping rail
        k.box('LightTrim', L + 20.0, 62.0, 20.0, TF(x=mx, y=my, z=106.0, yaw=yaw), bev=2.5)
        # Lower cantilevered armored ledge along exterior face
        k.box('DeepArmor', L + 16.0, 42.0, 140.0,
              TF(x=mx + nx * 56.0, y=my + ny * 56.0, z=-190.0, yaw=yaw), bev=3.0)

        # Glowing exterior & interior circuit channels along parapet sides
        glow_slot = 'Orange' if mx < -2000.0 else 'CyanSoft'
        k.box(glow_slot, max(L - 40.0, 20.0), 10.0, 16.0,
              TF(x=mx + nx * 50.0, y=my + ny * 50.0, z=48.0, yaw=yaw), bev=0.8)
        k.box(glow_slot, max(L - 40.0, 20.0), 10.0, 14.0,
              TF(x=mx + nx * 72.0, y=my + ny * 72.0, z=-88.0, yaw=yaw), bev=0.8)
        k.box(glow_slot, max(L - 50.0, 20.0), 8.0, 10.0,
              TF(x=mx - nx * 46.0, y=my - ny * 46.0, z=54.0, yaw=yaw), bev=0.5)

    # 3b. Heavy rhythmic vertical armor stanchions & outrigger pods along both sides of the bridge
    for sy in (-1.0, 1.0):
        for sx_cm in range(-5800, 5801, 640):
            ax = abs(sx_cm)
            # Skip diagonal wing-ramp transition zones so stanchions sit flush only on straight parapet spans
            if 1780.0 < ax < 2480.0 or 4520.0 < ax < 4840.0:
                continue
            edge_y = deck_half_width_cm(sx_cm) + 48.0
            y = sy * (edge_y + 24.0)
            k.box('LightTrim', 92.0, 86.0, 310.0, TF(x=sx_cm, y=y, z=-180.0), bev=4.0)
            k.box('DarkSteel', 64.0, 110.0, 210.0, TF(x=sx_cm, y=y + sy * 22.0, z=-280.0), bev=3.5)

        # Corner anchor armor pylons at the 4 wing elbows (X = +-1850, Y = +-2450)
        for sx in (-1.0, 1.0):
            k.box('LightTrim', 125.0, 125.0, 340.0, TF(x=sx * 1890.0, y=sy * 2520.0, z=-195.0, yaw=45.0), bev=4.0)

        # Cantilevered mid-bridge mechanical outrigger bays framing the NEW outer Top & Bottom extended wing walls!
        for ox in (-1180.0, 1180.0):
            k.box('DarkSteel', 780.0, 145.0, 260.0, TF(x=ox, y=sy * 2555.0, z=-145.0), bev=5.0)
            k.box('LightTrim', 800.0, 56.0, 30.0, TF(x=ox, y=sy * 2600.0, z=95.0), bev=2.5)
            k.box('CyanSoft', 660.0, 14.0, 18.0, TF(x=ox, y=sy * 2628.0, z=20.0), bev=1.0)

    # 3c. Sculpted Waterfall Spillway Outfall Hoods at all 6 cascading data-waterfall locations
    for _, wx_m, wy_m, _, wscale in WATERFALLS:
        sy = -1.0 if wy_m < 0 else 1.0
        wx, wy = wx_m * 100.0, wy_m * 100.0
        wlen = 760.0 * wscale
        k.box('DarkSteel', wlen + 80.0, 110.0, 185.0, TF(x=wx, y=wy - sy * 10.0, z=-155.0), bev=5.0)
        k.box('LightTrim', wlen + 100.0, 128.0, 28.0, TF(x=wx, y=wy - sy * 4.0, z=18.0), bev=3.0)
        k.box('CyanSoft', wlen - 20.0, 24.0, 26.0, TF(x=wx, y=wy + sy * 36.0, z=-64.0), bev=1.2)
        for end_s in (-1.0, 1.0):
            k.box('LightTrim', 56.0, 145.0, 240.0, TF(x=wx + end_s * (wlen * 0.5 + 18.0), y=wy, z=-180.0), bev=3.5)

    # 3d. Deep Armored Under-Bridge Hull & Structural Truss Keel (Z = -60 .. -780 cm)
    # Upper sub-deck armored skirt
    k.extrude('DeepArmor', deck_polygon_cm(inset=-24.0), 190.0, TF(z=-250.0), bev=0.0)
    # Mid hull box girder
    k.box('DarkSteel', 12400.0, 2040.0, 240.0, TF(z=-480.0), bev=12.0)
    # Tapered bottom armored keel spine
    k.box('DeepArmor', 11400.0, 1260.0, 290.0, TF(z=-760.0), bev=14.0)
    # Heavy structural cross-girders & knee braces under hull every 10.5 m (extended across Top & Bottom mid wings!)
    for gx in range(-5250, 5251, 1050):
        wing_w = max(2320.0, (deck_half_width_cm(gx) - 80.0) * 2.0)
        k.box('LightTrim', 165.0, wing_w, 175.0, TF(x=gx, z=-390.0), bev=5.0)
        k.box('DarkSteel', 210.0, min(wing_w - 400.0, 3400.0), 290.0, TF(x=gx, z=-680.0), bev=6.0)
        for sy in (-1.0, 1.0):
            brace_y = 920.0 if abs(gx) > 2200.0 else 1720.0
            k.box('LightTrim', 120.0, 760.0 if abs(gx) <= 2200.0 else 620.0, 80.0,
                  TF(x=gx, y=sy * brace_y, z=-450.0, roll=sy * 32.0), bev=3.0, center=True)
    # Dedicated under-wing armored box girders supporting the extended Top (-Y) & Bottom (+Y) flank bays
    for sy in (-1.0, 1.0):
        k.box('DarkSteel', 3600.0, 960.0, 220.0, TF(y=sy * 1820.0, z=-440.0), bev=10.0)
        k.box('CyanSoft', 3300.0, 20.0, 18.0, TF(y=sy * 2310.0, z=-340.0), bev=1.0)
    # Underside glowing circuit conduits
    for sy in (-1.0, 1.0):
        k.box('CyanSoft', 11000.0, 22.0, 18.0, TF(y=sy * 645.0, z=-640.0), bev=1.0)


# ==============================================================================
# 4. SM_KW_SkyPylon — Massive structural bridge support piers plunging into the clouds
# ==============================================================================
@builder('SM_KW_SkyPylon', [S_STEEL, S_DEEP, S_TRIM, S_CYAN_SOFT], nanite=False, collision=None)
def b_sky_pylon(k):
    # Origin at z=0 (underside mount point at Z=-520 cm in level); plunges 52 m straight down into clouds!
    # Upper flared mounting capital
    k.box('LightTrim', 740.0, 1280.0, 260.0, TF(z=-260.0), bev=8.0)
    k.box('DarkSteel', 640.0, 1080.0, 420.0, TF(z=-680.0), bev=8.0)
    # Twin heavy tapered pier shafts flanking central armored spine
    for sy in (-1.0, 1.0):
        k.prism('DarkSteel', 240.0, 320.0, 4600.0, 4, TF(y=sy * 360.0, z=-5200.0, yaw=45.0), bev=6.0)
        k.box('LightTrim', 120.0, 90.0, 4500.0, TF(y=sy * 545.0, z=-5150.0), bev=4.0)
        k.box('CyanSoft', 28.0, 18.0, 3200.0, TF(y=sy * 590.0, z=-3950.0), bev=1.0)
    # Central armored connecting web & horizontal bracing collars
    k.box('DeepArmor', 320.0, 720.0, 4700.0, TF(z=-5250.0), bev=6.0)
    for cz in (-1250.0, -2350.0, -3450.0):
        k.box('LightTrim', 490.0, 1180.0, 145.0, TF(z=cz), bev=5.0)
        k.box('CyanSoft', 506.0, 820.0, 22.0, TF(z=cz + 62.0), bev=1.0)


# ==============================================================================
# 5. SM_KW_SkyNexusDais — Iconic stepped gold & steel circular Nexus pedestal
# ==============================================================================
@builder('SM_KW_SkyNexusDais', [S_STEEL, S_DEEP, S_TRIM, S_GOLD, S_TEAM_GLOW], nanite=False, collision=None)
def b_sky_nexus_dais(k):
    # Outer dark-steel beveled circular platform
    k.cone('DarkSteel', 468.0, 452.0, 18.0, TF(z=0.0), steps=48)
    k.ring('LightTrim', 442.0, 466.0, 12.0, TF(z=10.0), steps=48)

    # Iconic bold brushed-gold segmented circular ring (8 sculpted gold sectors matching reference Blue Nexus!)
    for i in range(8):
        k.wall_arc('Gold', 306.0, 434.0, 26.0, TF(z=14.0), steps=6, degrees=36.0, offset=i * 45.0 + 4.5, bev=2.2)
    # Dark-steel radial divider ribs framing the 8 gold arcs
    for i in range(8):
        ang = i * 45.0
        x, y, _ = polar(370.0, ang)
        k.box('DeepArmor', 142.0, 26.0, 32.0, TF(x=x, y=y, z=12.0, yaw=ang), bev=1.5)

    # Recessed dark-steel inner floor + glowing team energy moat ring
    k.cyl('DeepArmor', 308.0, 26.0, TF(z=0.0), steps=48)
    k.ring('TeamGlow', 268.0, 294.0, 8.0, TF(z=24.0), steps=48)

    # Stepped octagonal dark-steel & gold crystal housing pedestal
    k.prism('DarkSteel', 266.0, 232.0, 56.0, 8, TF(z=24.0), bev=3.0)
    k.ring('Gold', 216.0, 242.0, 10.0, TF(z=76.0), steps=8)
    k.prism('DeepArmor', 218.0, 198.0, 24.0, 8, TF(z=78.0), bev=2.0)
    # Glowing team socket core & glowing collar channel
    k.ring('TeamGlow', 246.0, 262.0, 14.0, TF(z=46.0), steps=8)
    k.cyl('TeamGlow', 186.0, 6.0, TF(z=98.0), steps=32)

    # Front mechanical stair/grille access facing local +X (toward center lane!)
    for step_i in range(4):
        sx = 258.0 + step_i * 46.0
        sh = 62.0 - step_i * 14.0
        k.box('DarkSteel', 52.0, 178.0, sh, TF(x=sx, z=14.0), bev=1.5)
        k.box('Gold', 14.0, 156.0, 6.0, TF(x=sx + 20.0, z=14.0 + sh), bev=0.6)
    for sy in (-1.0, 1.0):
        k.box('LightTrim', 196.0, 26.0, 54.0, TF(x=328.0, y=sy * 102.0, z=14.0, pitch=-16.0), bev=1.5)


# ==============================================================================
# 6. SM_KW_SkyCrystalCluster — Dramatic multi-shard faceted glowing Nexus Crystal
# ==============================================================================
@builder('SM_KW_SkyCrystalCluster', [S_CRYSTAL_RED], nanite=False, collision=None, split_angle=22.0)
def b_sky_crystal_cluster(k):
    # Tall hero central faceted 6-sided crystal spire (rises to Z ~ 745 cm!)
    k.crystal_shard('Crystal', 102.0, 118.0, 410.0, 240.0, 6, TF(z=92.0, yaw=15.0, pitch=3.0))

    # 4 Bold secondary flanking crystal shards fanning dramatically outward
    secondary = [
        ( 78.0,  -45.0,  94.0,  62.0,  76.0, 270.0, 175.0,  22.0, -18.0,  14.0),
        (-86.0,   52.0,  94.0,  58.0,  72.0, 250.0, 165.0, 148.0, -21.0, -12.0),
        ( 35.0,   92.0,  94.0,  52.0,  66.0, 225.0, 150.0,  82.0, -24.0,   8.0),
        (-62.0,  -84.0,  94.0,  56.0,  68.0, 235.0, 155.0, 235.0, -20.0, -10.0),
    ]
    for (x, y, z, rb, rm, hs, ht, yaw, pitch, roll) in secondary:
        k.crystal_shard('Crystal', rb, rm, hs, ht, 6, TF(x=x, y=y, z=z, yaw=yaw, pitch=pitch, roll=roll))

    # 6 Lower base crystal blades cradling the perimeter of the socket
    base_shards = [
        ( 128.0,   20.0, 88.0, 38.0, 48.0, 145.0, 110.0,  10.0, -34.0,  6.0),
        (-125.0,  -26.0, 88.0, 40.0, 50.0, 155.0, 115.0, 192.0, -32.0, -8.0),
        (  12.0, -128.0, 88.0, 36.0, 46.0, 140.0, 105.0, 275.0, -36.0,  5.0),
        ( -18.0,  132.0, 88.0, 38.0, 48.0, 150.0, 110.0,  96.0, -35.0, -5.0),
        ( 104.0,   94.0, 88.0, 34.0, 42.0, 125.0,  95.0,  46.0, -38.0,  4.0),
        (-102.0,   98.0, 88.0, 34.0, 42.0, 130.0,  98.0, 134.0, -37.0, -4.0),
    ]
    for (x, y, z, rb, rm, hs, ht, yaw, pitch, roll) in base_shards:
        k.crystal_shard('Crystal', rb, rm, hs, ht, 5, TF(x=x, y=y, z=z, yaw=yaw, pitch=pitch, roll=roll))


# ==============================================================================
# 7. SM_KW_SkyShieldDome — Translucent glowing crimson energy shield dome around Red Nexus
# ==============================================================================
@builder('SM_KW_SkyShieldDome', [('Shield', M + 'MI_KW_SkyShield_Red'), ('Ring', M + 'MI_KW_SkyGlow_Red')],
         nanite=False, collision=None, split_angle=60.0)
def b_sky_shield_dome(k):
    # Sleek translucent ruby energy bubble tightly framing the Red Nexus Dais & Crystal (deck radius 438 cm,
    # leaving ALL 5 circular orange spawn pads cleanly OUTSIDE the shield dome just like the reference image!)
    k.sphere('Shield', 492.0, TF(z=224.0), lat=28, lon=44)
    k.ring('Ring', 430.0, 446.0, 6.0, TF(z=2.0), steps=64)


# ==============================================================================
# 8. SM_KW_SkySpawnPad — Circular glowing Hero Spawn Pad (5 in semicircular arc around each Nexus)
# ==============================================================================
@builder('SM_KW_SkySpawnPad', [S_STEEL, S_TRIM, S_TEAM_GLOW, S_TEAM_CORE], nanite=False, collision=None)
def b_sky_spawn_pad(k):
    k.cone('DarkSteel', 168.0, 156.0, 10.0, TF(z=0.0), steps=36)
    k.ring('LightTrim', 136.0, 158.0, 8.0, TF(z=6.0), steps=36)
    k.cyl('TeamGlow', 132.0, 6.0, TF(z=8.0), steps=36)
    k.ring('TeamCore', 86.0, 102.0, 4.0, TF(z=13.0), steps=36)
    k.cyl('TeamCore', 56.0, 3.0, TF(z=14.0), steps=28)
    for a in (0, 90, 180, 270):
        x, y, _ = polar(154.0, a)
        k.box('LightTrim', 28.0, 20.0, 14.0, TF(x=x, y=y, z=2.0, yaw=a), bev=1.2)


# ==============================================================================
# 9. SM_KW_SkyTower — Sculpted fluted dark-steel Crystal Spire Tower (height ~8.6 m)
# ==============================================================================
@builder('SM_KW_SkyTower', [S_STEEL, S_DEEP, S_TRIM, S_TEAM_GLOW, ('Crystal', M + 'MI_KW_SkyCrystal_RedTower')],
         nanite=False, collision=None, split_angle=26.0)
def b_sky_tower(k):
    # Stepped circular dark-steel base plinth + inlaid glowing deck ring
    k.cone('DarkSteel', 174.0, 144.0, 56.0, TF(z=0.0), steps=24)
    k.ring('LightTrim', 142.0, 162.0, 14.0, TF(z=44.0), steps=24)
    k.ring('TeamGlow', 180.0, 198.0, 6.0, TF(z=1.5), steps=48)

    # Tapered octagonal fluted tower column shaft (z = 52..556 cm)
    k.prism('DarkSteel', 102.0, 74.0, 504.0, 8, TF(z=52.0), bev=2.5)
    k.prism('DeepArmor', 114.0, 86.0, 120.0, 8, TF(z=52.0), bev=2.5)

    # 4 Sculpted vertical armor buttress fins + 4 luminous vertical team energy channels!
    for i in range(4):
        ang_fin = i * 90.0 + 45.0
        fx, fy, _ = polar(96.0, ang_fin)
        k.box('LightTrim', 44.0, 26.0, 485.0, TF(x=fx, y=fy, z=56.0, yaw=ang_fin, pitch=2.5), bev=2.2)
        k.box('DarkSteel', 64.0, 34.0, 140.0, TF(x=fx * 1.12, y=fy * 1.12, z=36.0, yaw=ang_fin), bev=2.5)

        ang_glow = i * 90.0
        gx, gy, _ = polar(84.0, ang_glow)
        k.box('TeamGlow', 24.0, 20.0, 476.0, TF(x=gx, y=gy, z=66.0, yaw=ang_glow, pitch=2.8), bev=1.2)

    # Flared dark-steel & LightTrim capital collar crown (z = 548..636 cm)
    k.prism('DarkSteel', 78.0, 130.0, 74.0, 8, TF(z=548.0), bev=3.0)
    k.ring('LightTrim', 94.0, 136.0, 22.0, TF(z=616.0), steps=8)
    k.ring('TeamGlow', 116.0, 134.0, 18.0, TF(z=592.0), steps=8)
    k.cyl('TeamGlow', 92.0, 10.0, TF(z=634.0), steps=24)

    # Sculpted glowing faceted Crystal Spire flame crowning the tower summit (z = 632..865 cm!)
    k.crystal_shard('Crystal', 56.0, 66.0, 128.0, 112.0, 6, TF(z=630.0, yaw=18.0))
    for i in range(4):
        a = i * 90.0 + 22.0
        cx, cy, _ = polar(48.0, a)
        k.crystal_shard('Crystal', 26.0, 32.0, 78.0, 68.0, 5, TF(x=cx, y=cy, z=628.0, yaw=a, pitch=-22.0))


# ==============================================================================
# 10. SM_KW_SkyRelicPad — Dead-center glowing Health/Power Relic Pad
# ==============================================================================
@builder('SM_KW_SkyRelicPad', [S_STEEL, S_TRIM, S_CYAN, ('Core', M + 'MI_KW_SkyCrystal_Blue')], nanite=False, collision=None)
def b_sky_relic_pad(k):
    k.cone('DarkSteel', 186.0, 172.0, 14.0, TF(z=0.0), steps=48)
    k.ring('LightTrim', 142.0, 166.0, 10.0, TF(z=10.0), steps=48)
    k.ring('Cyan', 168.0, 180.0, 6.0, TF(z=12.0), steps=48)
    k.cyl('Cyan', 132.0, 8.0, TF(z=12.0), steps=48)
    # Domed glowing crystalline energy lens in center
    k.sphere('Core', 102.0, TF(z=4.0, s=(1.0, 1.0, 0.34)), lat=14, lon=32)


# ==============================================================================
# 11. SM_KW_SkyCrystalBrush — Luminous Cyber-Crystal Foliage Stealth Bush (KW.Foliage)
# ==============================================================================
@builder('SM_KW_SkyCrystalBrush', [S_STEEL, S_TRIM,
                                   ('CrystalPrimary', M + 'MI_KW_SkyCrystal_BrushTeal'),
                                   ('CrystalAccent', M + 'MI_KW_SkyCrystal_BrushAqua')],
         nanite=False, collision=None, split_angle=22.0)
def b_sky_crystal_brush(k):
    # Sleek beveled dark-steel planter curb tucked along bridge rail (450 x 185 cm)
    k.box('DarkSteel', 450.0, 185.0, 22.0, TF(z=0.0), bev=3.0)
    k.box('LightTrim', 462.0, 196.0, 10.0, TF(z=16.0), bev=1.5)

    # Dense dramatic cluster of 26 faceted crystalline shrub shards (varied heights 80..255 cm)
    shards = [
        # Central tall hero crystals
        (   0.0,   0.0, 32.0, 42.0, 130.0, 110.0,  18.0,  -8.0,   6.0, 'CrystalPrimary'),
        ( -55.0,  18.0, 28.0, 36.0, 118.0,  96.0, 145.0, -16.0, -10.0, 'CrystalAccent'),
        (  62.0, -15.0, 30.0, 38.0, 122.0, 102.0,  62.0, -14.0,  12.0, 'CrystalPrimary'),
        (-115.0, -10.0, 26.0, 34.0, 106.0,  88.0, 210.0, -20.0,  -8.0, 'CrystalPrimary'),
        ( 120.0,  12.0, 26.0, 34.0, 110.0,  92.0,  34.0, -18.0,   8.0, 'CrystalAccent'),
        ( -24.0, -34.0, 24.0, 32.0, 100.0,  82.0, 285.0, -22.0,   5.0, 'CrystalAccent'),
        (  32.0,  38.0, 25.0, 32.0, 104.0,  84.0, 105.0, -20.0,  -6.0, 'CrystalPrimary'),
        # Flanking mid shards
        (-168.0,   6.0, 22.0, 28.0,  88.0,  74.0, 192.0, -28.0,  -6.0, 'CrystalAccent'),
        ( 172.0,  -8.0, 22.0, 28.0,  90.0,  76.0,  12.0, -26.0,   6.0, 'CrystalPrimary'),
        ( -86.0,  48.0, 22.0, 28.0,  84.0,  70.0, 128.0, -28.0, -10.0, 'CrystalPrimary'),
        (  88.0, -48.0, 22.0, 28.0,  86.0,  72.0, 308.0, -26.0,  10.0, 'CrystalAccent'),
        ( -82.0, -46.0, 20.0, 26.0,  80.0,  66.0, 245.0, -30.0,   4.0, 'CrystalPrimary'),
        (  86.0,  44.0, 20.0, 26.0,  82.0,  68.0,  74.0, -28.0,  -4.0, 'CrystalAccent'),
        (-142.0, -40.0, 18.0, 24.0,  72.0,  60.0, 225.0, -34.0,   6.0, 'CrystalPrimary'),
        ( 146.0,  38.0, 18.0, 24.0,  74.0,  62.0,  48.0, -32.0,  -6.0, 'CrystalPrimary'),
        (-146.0,  42.0, 18.0, 24.0,  70.0,  58.0, 152.0, -35.0,  -8.0, 'CrystalAccent'),
        ( 142.0, -42.0, 18.0, 24.0,  72.0,  60.0, 332.0, -34.0,   8.0, 'CrystalAccent'),
        # Low outer rim crystal shoots
        (-196.0, -18.0, 16.0, 20.0,  58.0,  48.0, 204.0, -40.0,   4.0, 'CrystalPrimary'),
        ( 198.0,  16.0, 16.0, 20.0,  60.0,  50.0,  22.0, -40.0,  -4.0, 'CrystalAccent'),
        ( -34.0,  64.0, 16.0, 21.0,  60.0,  50.0, 100.0, -38.0,  -5.0, 'CrystalAccent'),
        (  38.0, -64.0, 16.0, 21.0,  62.0,  52.0, 280.0, -38.0,   5.0, 'CrystalPrimary'),
        ( -10.0, -68.0, 15.0, 19.0,  54.0,  46.0, 265.0, -42.0,   2.0, 'CrystalPrimary'),
        (  12.0,  68.0, 15.0, 19.0,  56.0,  46.0,  86.0, -42.0,  -2.0, 'CrystalPrimary'),
        (-188.0,  34.0, 14.0, 18.0,  52.0,  44.0, 164.0, -44.0,  -4.0, 'CrystalPrimary'),
        ( 190.0, -32.0, 14.0, 18.0,  54.0,  44.0, 344.0, -44.0,   4.0, 'CrystalPrimary'),
        (   4.0,  12.0, 22.0, 28.0,  94.0,  78.0, 315.0, -15.0,  -6.0, 'CrystalAccent'),
    ]
    for idx, (x, y, rb, rm, hs, ht, yaw, pitch, roll, slot) in enumerate(shards):
        sides = 5 if idx % 2 else 6
        k.crystal_shard(slot, rb, rm, hs, ht, sides, TF(x=x, y=y, z=14.0, yaw=yaw, pitch=pitch, roll=roll))


# ==============================================================================
# 11b. SM_KW_SkyStealthGrass — Lush Tall Cyber-Emerald Stealth Grass Patch (hides players!)
# ==============================================================================
def _grass_blade(k, slot, x, y, h, half_w, yaw, pitch0, bend, flat=0.38):
    """One long tapering hand-painted-style grass blade: 3 stacked thin segments, each bending further toward `yaw`.
    pitch < 0 leans the blade toward its yaw direction (UE rotator: negative pitch tips +Z toward +X)."""
    segs = ((0.44, 1.00, 0.70), (0.33, 0.70, 0.40), (0.27, 0.40, 0.0))   # (length share, r_bottom, r_top) x half_w
    px, py, pz = x, y, 2.0
    pitch = pitch0
    yr = math.radians(yaw)
    for i, (share, rb, rt) in enumerate(segs):
        seg_h = h * share * 1.04                                        # slight overlap hides the joints
        k.cone(slot, half_w * rb, max(half_w * rt, 0.05), seg_h,
               TF(x=px, y=py, z=pz, yaw=yaw, pitch=pitch, s=(1.0, flat, 1.0)), steps=3, capped=(i == 0))
        tilt = math.radians(-pitch)
        step = h * share
        px += math.sin(tilt) * math.cos(yr) * step
        py += math.sin(tilt) * math.sin(yr) * step
        pz += math.cos(tilt) * step
        pitch -= bend                                                    # each segment droops a little more


@builder('SM_KW_SkyStealthGrass', [S_GRASS_SOIL, S_GRASS_LUSH, S_GRASS_TEAL],
         nanite=False, collision=None, split_angle=42.0)
def b_sky_stealth_grass(k):
    # League-of-Legends-style river grass: dense clusters of long, thin, tapering blades, mostly upright with a gentle bend,
    # dark forest green at the base to bright lime at the tips (colours come from MI_KW_SkyGrass_*). Oval ~560 x 340 cm footprint;
    # the C++ hide zone is derived from this mesh's bounds (inset 0.8), so what you see is exactly what hides you.
    AX, AY = 262.0, 162.0
    WIND = 28.0   # shared lean direction (deg) so the patch reads as one swaying field, like the reference

    # Dark, almost hidden ground pad flush with the deck (no curb: heroes walk straight in)
    k.cyl('GrassSoil', 255.0, 5.0, TF(z=0.0, s=(1.18, 0.74, 1.0)), steps=28)

    golden = 137.507764
    # 46 clumps spread evenly over the oval; each clump fans 8 tall blades out from a tight root
    CLUMPS, PER = 46, 8
    for c in range(CLUMPS):
        ring = math.sqrt((c + 0.5) / CLUMPS)
        a = math.radians((c * golden) % 360.0)
        cx, cy = math.cos(a) * ring * AX * 0.94, math.sin(a) * ring * AY * 0.94
        clump_h = 168.0 - ring * 46.0 + ((c * 23) % 18) - 9.0          # taller in the middle, ~120 cm at the rim
        for b in range(PER):
            j = c * PER + b
            ang = (b * 360.0 / PER) + ((j * 41) % 37)
            off = 6.0 + ((j * 13) % 14)
            bx = cx + math.cos(math.radians(ang)) * off
            by = cy + math.sin(math.radians(ang)) * off
            # Lean: mostly the shared wind direction, spread a little around the clump so it fans
            yaw = WIND + (ang - 180.0) * 0.35 + ((j * 29) % 24) - 12.0
            pitch0 = -(4.0 + ((j * 17) % 13))                           # near-upright roots
            bend = 7.0 + ((j * 11) % 8)                                 # tips curl over
            h = clump_h * (0.78 + ((j * 7) % 23) / 100.0)
            half_w = 5.2 + ((j * 5) % 3)
            slot = 'GrassTeal' if (j % 3 == 0) else 'GrassLush'
            _grass_blade(k, slot, bx, by, h, half_w, yaw, pitch0, bend)

    # 70 short filler blades fill the base so the deck never shows through between clumps
    for i in range(70):
        ring = math.sqrt((i + 0.5) / 70.0)
        a = math.radians((i * golden + 61.0) % 360.0)
        fx, fy = math.cos(a) * ring * AX * 0.97, math.sin(a) * ring * AY * 0.97
        _grass_blade(k, 'GrassLush', fx, fy, 62.0 + ((i * 19) % 26), 5.5, WIND + ((i * 47) % 140) - 70.0,
                     -(10.0 + ((i * 13) % 12)), 9.0)


# ==============================================================================
# 12. SM_KW_SkyWaterfall — Dual-layer cascading holographic data-waterfall ribbon
# ==============================================================================
@builder('SM_KW_SkyWaterfall', [('Waterfall', M + 'MI_KW_SkyWaterfall_Cyan')], nanite=False, collision=None)
def b_sky_waterfall(k):
    # Origin at top center of waterfall outfall (z=0); drops 38 m straight down into the cloud sea.
    # Two subtly separated rich holographic curtains for volumetric shimmer!
    k.rect('Waterfall', 840.0, 3850.0, TF(y=0.0, z=-1950.0, roll=90.0), sx=8, sy=18)
    k.rect('Waterfall', 760.0, 3700.0, TF(y=-48.0, z=-1890.0, roll=90.0), sx=6, sy=16)


# ==============================================================================
# 13. Cloud Sea Meshes — SM_KW_SkyCloudBank, SM_KW_SkyCloudSheet, SM_KW_SkyCloudWisp
# ==============================================================================
@builder('SM_KW_SkyCloudBank', [('Clouds', M + 'MI_KW_SkyClouds_Sea')], nanite=False, collision=None, split_angle=75.0)
def b_sky_cloud_bank(k):
    # Lush multi-lobe billowing cumulus cloud mound (~42 m x 30 m x 12 m)
    lobes = [
        (   0.0,    0.0,  140.0, 1280.0, (1.15, 0.95, 0.44)),
        ( 950.0,  280.0,   60.0, 1080.0, (1.10, 0.90, 0.40)),
        (-980.0, -240.0,   80.0, 1140.0, (1.15, 0.88, 0.42)),
        ( 420.0, -680.0,   30.0,  960.0, (1.05, 0.95, 0.38)),
        (-480.0,  640.0,   40.0,  980.0, (1.08, 0.92, 0.40)),
        (1620.0, -180.0,  -90.0,  860.0, (1.12, 0.88, 0.34)),
        (-1680.0, 260.0,  -80.0,  880.0, (1.10, 0.90, 0.35)),
        ( 220.0,  960.0, -110.0,  820.0, (1.15, 0.85, 0.32)),
        (-280.0, -980.0, -120.0,  840.0, (1.12, 0.86, 0.33)),
        ( 640.0,  460.0,  310.0,  680.0, (0.98, 0.92, 0.52)),
        (-560.0, -360.0,  340.0,  720.0, (0.96, 0.90, 0.54)),
        (  80.0, -180.0,  420.0,  640.0, (0.95, 0.94, 0.55)),
        (1240.0,  780.0, -140.0,  740.0, (1.05, 0.92, 0.30)),
        (-1280.0,-760.0, -140.0,  760.0, (1.08, 0.90, 0.31)),
    ]
    for (x, y, z, r, sc) in lobes:
        k.sphere('Clouds', r, TF(x=x, y=y, z=z, s=sc), lat=10, lon=14)


@builder('SM_KW_SkyCloudSheet', [('Clouds', M + 'MI_KW_SkyClouds_Sheet')], nanite=False, collision=None, split_angle=75.0)
def b_sky_cloud_sheet(k):
    # Vast seamless cloud-sea horizon floor disc (radius 950 m!) so no dark gap ever appears below clouds
    t = tmp()
    GP.append_disc(t, O(0, group=False), TF(), 95000.0, 48, 8, 0.0, 360.0, 0.0)
    k._mat(t, 'Clouds')
    k.append(t, TF())


@builder('SM_KW_SkyCloudWisp', [('Mist', M + 'MI_KW_SkyCloudWisp')], nanite=False, collision=None)
def b_sky_cloud_wisp(k):
    # Soft drifting horizontal mist disc quad (70 m x 70 m, radial-faded in shader)
    k.rect('Mist', 7000.0, 7000.0, TF(), sx=2, sy=2)


# ==============================================================================
# 14. Futuristic Sci-Fi Skyscrapers (A: Slanted Megatower, B: Winged Citadel, C: Twin-Blade Tower)
# ==============================================================================
@builder('SM_KW_SkyScraperA', [S_SKYSCRAPER, S_DEEP, S_TRIM, S_CYAN_SOFT, S_WHITE], nanite=False, collision=None)
def b_skyscraper_a(k):
    # Sleek slender stepped slanted-crown sci-fi skyscraper with delicate architectural light seams
    k.box('Skyscraper', 1750.0, 1450.0, 9200.0, TF(z=0.0), bev=22.0)
    k.box('Skyscraper', 1320.0, 1080.0, 4000.0, TF(x=120.0, z=9000.0), bev=16.0)
    k.box('LightTrim', 1200.0, 940.0, 880.0, TF(x=150.0, z=12800.0, pitch=-18.0), bev=12.0)
    k.box('DeepArmor', 120.0, 120.0, 2100.0, TF(x=420.0, y=-240.0, z=13000.0), bev=5.0)
    k.box('DeepArmor', 85.0, 85.0, 1450.0, TF(x=360.0, y=220.0, z=13000.0), bev=4.0)

    # Subtle razor-thin vertical window seams (not bulky neon bars!)
    for sy in (-1.0, 1.0):
        for lx in (-480.0, 480.0):
            k.box('CyanSoft', 22.0, 14.0, 7400.0, TF(x=lx, y=sy * 730.0, z=1200.0), bev=1.0)
        k.box('IceWhite', 18.0, 14.0, 2800.0, TF(x=320.0, y=sy * 546.0, z=9400.0), bev=1.0)
    for sx in (-1.0, 1.0):
        k.box('CyanSoft', 14.0, 24.0, 7400.0, TF(x=sx * 880.0, y=0.0, z=1200.0), bev=1.0)
    for hz in (4400.0, 8800.0, 12100.0):
        w = 1800.0 if hz < 9000.0 else 1360.0
        d = 1500.0 if hz < 9000.0 else 1120.0
        cx = 0.0 if hz < 9000.0 else 120.0
        k.box('DeepArmor', w, d, 95.0, TF(x=cx, z=hz), bev=6.0)


@builder('SM_KW_SkyScraperB', [S_SKYSCRAPER, S_DEEP, S_TRIM, S_CYAN_SOFT, S_WHITE], nanite=False, collision=None)
def b_skyscraper_b(k):
    # Iconic Cruciform Winged Citadel Megatower (sleek brutalist silhouette matching reference background center-right!)
    k.box('Skyscraper', 1950.0, 1950.0, 14000.0, TF(z=0.0), bev=28.0)
    k.box('LightTrim', 1350.0, 1350.0, 1800.0, TF(z=13800.0), bev=16.0)
    # Sleek cantilevered cruciform structural wings (dark steel with delicate thin light slits, zero giant glowing blocks!)
    k.box('Skyscraper', 5400.0, 820.0, 1250.0, TF(z=8200.0), bev=20.0)
    k.box('DeepArmor', 4400.0, 620.0, 680.0, TF(z=7600.0), bev=14.0)
    k.box('Skyscraper', 820.0, 4200.0, 1100.0, TF(z=8500.0), bev=18.0)
    for sx in (-1.0, 1.0):
        k.box('DeepArmor', 240.0, 960.0, 1850.0, TF(x=sx * 2650.0, z=7850.0), bev=10.0)
        k.box('CyanSoft', 24.0, 260.0, 1250.0, TF(x=sx * 2780.0, z=8150.0), bev=2.0)
    # Razor-thin vertical cyan architectural ribs up the central tower shaft
    for sy in (-1.0, 1.0):
        k.box('CyanSoft', 34.0, 18.0, 12000.0, TF(y=sy * 982.0, z=1400.0), bev=2.0)
        for lx in (-520.0, 520.0):
            k.box('CyanSoft', 18.0, 14.0, 11200.0, TF(x=lx, y=sy * 980.0, z=1600.0), bev=1.0)
    for sx in (-1.0, 1.0):
        k.box('CyanSoft', 18.0, 34.0, 12000.0, TF(x=sx * 982.0, z=1400.0), bev=2.0)
    for sy in (-1.0, 1.0):
        k.box('DeepArmor', 150.0, 320.0, 2400.0, TF(y=sy * 440.0, z=14400.0), bev=8.0)


@builder('SM_KW_SkyScraperC', [S_SKYSCRAPER, S_DEEP, S_TRIM, S_CYAN_SOFT, S_WHITE], nanite=False, collision=None)
def b_skyscraper_c(k):
    # Sleek slender chamfered octagonal twin-blade skyscraper with crisp subtle vertical light seams
    k.prism('Skyscraper', 1050.0, 920.0, 11400.0, 8, TF(z=0.0), bev=18.0)
    k.prism('DeepArmor', 980.0, 980.0, 220.0, 8, TF(z=11250.0), bev=10.0)
    k.box('Skyscraper', 760.0, 340.0, 2500.0, TF(y=-290.0, z=11350.0), bev=12.0)
    k.box('Skyscraper', 640.0, 290.0, 1750.0, TF(y=300.0, z=11350.0), bev=10.0)
    for i in range(8):
        ang = i * 45.0
        x, y, _ = polar(930.0, ang)
        if i % 2 == 0:
            k.box('CyanSoft', 16.0, 26.0, 8800.0, TF(x=x, y=y, z=1600.0, yaw=ang), bev=1.5)
    for hz in (3800.0, 6800.0, 9600.0):
        k.ring('DeepArmor', 880.0, 1000.0, 120.0, TF(z=hz), steps=8)
        k.ring('CyanSoft', 990.0, 1004.0, 18.0, TF(z=hz + 50.0), steps=8)


# ==============================================================================
# 15. SM_KW_SkyRelay & SM_KW_SkyBeam — Floating Aerial Relay Citadel + Vertical Cyan Sky-Beam
# ==============================================================================
@builder('SM_KW_SkyRelay', [S_RELAY, S_DEEP, S_TRIM, S_CYAN, S_CYAN_SOFT], nanite=False, collision=None)
def b_sky_relay(k):
    # Origin at main floating ring deck Z=0!
    # Main heavy armored circular ring platform (outer r=960, inner r=540, h=290 cm)
    k.wall_arc('RelayHull', 540.0, 960.0, 290.0, TF(z=-145.0), steps=32, degrees=360.0, offset=0.0, bev=8.0)
    k.ring('LightTrim', 520.0, 990.0, 36.0, TF(z=135.0), steps=32)
    k.ring('LightTrim', 520.0, 990.0, 36.0, TF(z=-170.0), steps=32)

    # Inner luminous cyan reactor basin & emitter rings
    k.cyl('DeepArmor', 545.0, 140.0, TF(z=-140.0), steps=32)
    k.cyl('Cyan', 490.0, 24.0, TF(z=-10.0), steps=32)
    k.ring('Cyan', 528.0, 562.0, 26.0, TF(z=142.0), steps=32)
    k.ring('CyanSoft', 964.0, 994.0, 28.0, TF(z=0.0), steps=32)

    # 4 Bold outer armored stabilizer pods + vertical hanging intake blades (matching reference silhouette!)
    for i in range(4):
        ang = i * 90.0 + 45.0
        px, py, _ = polar(1120.0, ang)
        k.box('RelayHull', 340.0, 280.0, 560.0, TF(x=px, y=py, z=-320.0, yaw=ang), bev=8.0)
        k.box('LightTrim', 160.0, 110.0, 920.0, TF(x=px * 1.12, y=py * 1.12, z=-520.0, yaw=ang), bev=5.0)
        k.box('CyanSoft', 36.0, 48.0, 640.0, TF(x=px * 1.18, y=py * 1.18, z=-380.0, yaw=ang), bev=2.0)
        # Upper curved antenna claw rising above ring
        ux, uy, _ = polar(1040.0, ang)
        k.box('DeepArmor', 130.0, 110.0, 460.0, TF(x=ux, y=uy, z=140.0, yaw=ang, pitch=-14.0), bev=4.0)

    # Stepped downward hovering spire / thruster tail descending 24 m below the ring!
    k.prism('RelayHull', 580.0, 380.0, 480.0, 8, TF(z=-620.0), bev=8.0)
    k.prism('DeepArmor', 420.0, 260.0, 680.0, 8, TF(z=-1300.0), bev=6.0)
    k.prism('RelayHull', 280.0, 110.0, 1180.0, 8, TF(z=-2480.0), bev=5.0)
    for tz, tr in ((-580.0, 490.0), (-1150.0, 340.0), (-1850.0, 220.0)):
        k.ring('LightTrim', tr - 20.0, tr + 45.0, 56.0, TF(z=tz), steps=16)
        k.ring('CyanSoft', tr + 38.0, tr + 56.0, 20.0, TF(z=tz + 18.0), steps=16)


@builder('SM_KW_SkyBeam', [('BeamOuter', M + 'MI_KW_SkyBeam_Cyan'), ('BeamCore', M + 'MI_KW_SkyBeam_Core')],
         nanite=False, collision=None, split_angle=60.0)
def b_sky_beam(k):
    # Delicate ethereal vertical cyan light-shaft shooting straight up from the floating relay basin!
    k.cone('BeamOuter', 135.0, 240.0, 6000.0, TF(z=-20.0), steps=32, capped=False)
    k.cone('BeamCore', 56.0, 110.0, 6400.0, TF(z=-20.0), steps=24, capped=False)


# ==============================================================================
# 16. SM_KW_SkyDome — High-altitude overcast sky dome
# ==============================================================================
@builder('SM_KW_SkyDome', [('Sky', M + 'MI_KW_SkyOvercast')], nanite=False, collision=None, split_angle=75.0)
def b_sky_dome(k):
    t = tmp()
    GP.append_sphere_lat_long(t, O(0, flip=True, group=False), TF(), 100.0, 24, 32, CENTER)
    k.append(t, TF())


# ==============================================================================
# Build & save all meshes
# ==============================================================================
def _sme():
    for getter in (getattr(unreal, 'get_editor_subsystem', None), getattr(unreal, 'get_engine_subsystem', None)):
        try:
            sub = getter(unreal.StaticMeshEditorSubsystem) if getter else None
            if sub:
                return sub
        except Exception:
            pass
    return unreal.EditorStaticMeshLibrary


def apply_collision(sm_asset, mode):
    sme = _sme()
    sme.remove_collisions(sm_asset)
    if mode == 'box':
        sme.add_simple_collisions(sm_asset, unreal.ScriptCollisionShapeType.BOX)
    bs = sm_asset.get_editor_property('body_setup')
    if bs:
        bs.set_editor_property(
            'collision_trace_flag',
            unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE if mode == 'complex'
            else unreal.CollisionTraceFlag.CTF_USE_DEFAULT,
        )
    return bs


def build(name):
    fn, slots, nanite, collision, split_angle = BUILDERS[name]
    k = K(slots)
    fn(k)
    m = k.m
    so = unreal.GeometryScriptSplitNormalsOptions()
    so.split_by_opening_angle = True
    so.opening_angle_deg = split_angle
    co = unreal.GeometryScriptCalculateNormalsOptions()
    GN.compute_split_normals(m, so, co)

    path = MESH + '/' + name
    if eal.does_asset_exist(path):
        sm_asset = unreal.load_asset(path)
    else:
        opt = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        opt.enable_nanite = nanite
        opt.enable_collision = bool(collision)
        opt.enable_recompute_normals = False
        opt.enable_recompute_tangents = True
        sm_asset, _ = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(m, path, opt)

    copt = unreal.GeometryScriptCopyMeshToAssetOptions()
    copt.enable_recompute_normals = False
    copt.enable_recompute_tangents = True
    copt.emit_transaction = False
    copt.replace_materials = True
    copt.new_materials = [unreal.load_asset(mp) for _, mp in slots]
    copt.new_material_slot_names = [sn for sn, _ in slots]
    copt.apply_nanite_settings = True
    nset = unreal.MeshNaniteSettings()
    nset.set_editor_property('enabled', nanite)
    copt.new_nanite_settings = nset
    unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(m, sm_asset, copt, unreal.GeometryScriptMeshWriteLOD())

    if collision:
        apply_collision(sm_asset, collision)
    else:
        _sme().remove_collisions(sm_asset)

    eal.save_asset(path)
    bb = sm_asset.get_bounding_box()
    log('mesh', name, 'tris', unreal.GeometryScript_MeshQueries.get_num_triangle_i_ds(m),
        'bounds', [round(v, 1) for v in (bb.min.x, bb.min.y, bb.min.z, bb.max.x, bb.max.y, bb.max.z)],
        'slots', len(sm_asset.get_editor_property('static_materials')))


args = [a for a in (sys.argv[1:] if len(sys.argv) > 1 else []) if a.startswith('SM_')]
for name in (args or list(BUILDERS.keys())):
    try:
        build(name)
    except Exception as ex:
        import traceback
        log('ERROR building', name, ex)
        traceback.print_exc()
        raise

log('DONE s03_meshes')
