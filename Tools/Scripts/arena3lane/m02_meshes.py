"""3-Lane Arena Step 2: Author procedural Nanite & translucent meshes under /Game/KachiWars/Arena3Lane/Meshes/
using UE 5.8 Geometry Script.

Every prop has named material slots so Radiant (SW) and Dire (NE) instances can share meshes cleanly
via per-actor material overrides.
Run: .\Tools\kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/arena3lane/m02_meshes.py"
"""
import math
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else
                r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena3lane')
import unreal
from kw3l_common import *

GP = unreal.GeometryScript_Primitives
GM = unreal.GeometryScript_MeshModeling
GE = unreal.GeometryScript_MeshEdits
GSEL = unreal.GeometryScript_MeshSelection
GMAT = unreal.GeometryScript_Materials
GN = unreal.GeometryScript_Normals
BASE = unreal.GeometryScriptPrimitiveOriginMode.BASE
CENTER = unreal.GeometryScriptPrimitiveOriginMode.CENTER

ensure_dir(MESH3L)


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
    """Kit mesh builder."""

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

    def box(self, slot, dx, dy, dz, tf, bev=2.0, center=False):
        t = tmp()
        GP.append_box(t, O(self.id(slot)), TF(), dx, dy, dz, 0, 0, 0, CENTER if center else BASE)
        if bev > 0:
            bevel(t, min(bev, dx * 0.22, dy * 0.22, dz * 0.22))
        self._mat(t, slot)
        self.append(t, tf)

    def prism(self, slot, r_bottom, r_top, h, sides, tf, bev=1.5, phase=None):
        t = tmp()
        GP.append_cone(t, O(self.id(slot)), TF(yaw=(180.0 / sides if phase is None else phase)),
                       r_bottom, max(r_top, 0.05), h, sides, 1, True, BASE)
        if bev > 0 and sides <= 8:
            bevel(t, min(bev, h * 0.18))
        self._mat(t, slot)
        self.append(t, tf)

    def cyl(self, slot, r, h, tf, steps=28, capped=True, flip=False):
        t = tmp()
        GP.append_cylinder(t, O(self.id(slot), flip, group=False), TF(), r, h, steps, 0, capped, BASE)
        self._mat(t, slot)
        self.append(t, tf)

    def cone(self, slot, r_bottom, r_top, h, tf, steps=28, capped=True, flip=False):
        t = tmp()
        GP.append_cone(t, O(self.id(slot), flip, group=False), TF(), r_bottom, max(r_top, 0.05), h, steps, 1, capped, BASE)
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

    def ring(self, slot, r_in, r_out, thick, tf, steps=48, degrees=360.0, offset=0.0):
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

    def wall_arc(self, slot, r_in, r_out, h, tf, steps=24, degrees=270.0, offset=45.0, bev=2.0):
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

    def octa(self, slot, rx, rz, tf):
        t = tmp()
        GP.append_cone(t, O(self.id(slot)), TF(yaw=45), rx, 0.05, rz, 4, 1, True, BASE)
        GP.append_cone(t, O(self.id(slot)), TF(yaw=45, roll=180), rx, 0.05, rz, 4, 1, True, BASE)
        self._mat(t, slot)
        self.append(t, tf)

    def extrude(self, slot, pts, h, tf, bev=0.0, top_slot=None):
        t = tmp()
        GP.append_simple_extrude_polygon(t, O(self.id(slot)), TF(), [unreal.Vector2D(x, y) for x, y in pts], h, 0, True, BASE)
        if bev > 0:
            bevel(t, bev)
        self._mat(t, slot)
        if top_slot is not None:
            t, sel = GSEL.select_mesh_elements_by_normal_angle(t, unreal.Vector(0, 0, 1), 4.0)
            GMAT.set_material_id_for_mesh_selection(t, sel, self.id(top_slot))
        self.append(t, tf)

    def rect(self, slot, dx, dy, tf):
        t = tmp()
        GP.append_rectangle_xy(t, O(self.id(slot), group=False), TF(), dx, dy, 0, 0)
        self._mat(t, slot)
        self.append(t, tf)

    def ramp_wedge(self, deck_slot, trim_slot, glow_slot, length, width, height):
        """Smooth walkable ramp descending from local X=0 (Z=height) to X=length (Z=0), centered on Y=0."""
        t = tmp()
        # Solid wedge with 50 cm back overlap and 24 cm skirt below Z=0 for airtight NavMesh seams
        prof = [
            unreal.Vector2D(-50.0, -24.0),
            unreal.Vector2D(length + 25.0, -24.0),
            unreal.Vector2D(length + 25.0, 1.0),
            unreal.Vector2D(length, 1.5),
            unreal.Vector2D(0.0, height),
            unreal.Vector2D(-50.0, height),
        ]
        GP.append_simple_extrude_polygon(t, O(self.id(deck_slot)), TF(), prof, width, 0, True, BASE)
        self._mat(t, deck_slot)
        self.append(t, TF(y=width * 0.5, roll=-90.0))

        # Side curb rails & glowing strip pitched along exact ramp slope
        slope_len = math.hypot(length, height)
        pitch = -math.degrees(math.atan2(height, length))
        mid_x = length * 0.5
        mid_z = height * 0.5
        for sy in (-1, 1):
            ry = sy * (width * 0.5 - 16.0)
            self.box(trim_slot, slope_len, 30.0, 26.0, TF(x=mid_x, y=ry, z=mid_z + 10.0, pitch=pitch), bev=2.0, center=True)
            self.box(glow_slot, slope_len - 20.0, 12.0, 8.0, TF(x=mid_x, y=ry, z=mid_z + 25.0, pitch=pitch), bev=1.0, center=True)


# Material shorthand
M3 = MAT3L + '/'
ME = ENV_MI + '/'

S_WET_LANE = ('Lane', M3 + 'MI_KW3L_WetAlloy_Lane')
S_WET_JUNGLE = ('Jungle', M3 + 'MI_KW3L_WetAlloy_Jungle')
S_WET_CLIFF = ('Cliff', M3 + 'MI_KW3L_WetAlloy_Cliff')
S_DARK = ('Dark', M3 + 'MI_KW3L_DarkAlloy')
S_SLATE = ('Slate', ME + 'MI_KW_Metal_Slate')
S_NAVY = ('Navy', ME + 'MI_KW_Metal_Navy')
S_TRIM = ('Trim', ME + 'MI_KW_Metal_SteelTrim')
S_STEEL = ('Steel', ME + 'MI_KW_Metal_SteelLight')
S_OBSIDIAN = ('Obsidian', M3 + 'MI_KW3L_Dire_Obsidian')
S_CYAN = ('Cyan', ME + 'MI_KW_Glow_Cyan')
S_CYAN_HOT = ('CyanHot', ME + 'MI_KW_GlowHot_Cyan')
S_GOLD = ('Gold', M3 + 'MI_KW3L_Radiant_Gold')
S_GOLD_GLOW = ('GoldGlow', ME + 'MI_KW_Glow_Gold')
S_EMERALD = ('Emerald', ME + 'MI_KW_Glow_Emerald')
S_VIOLET = ('Violet', ME + 'MI_KW_Glow_Violet')
S_ORANGE = ('Orange', ME + 'MI_KW_Glow_Orange')
S_RED = ('Red', ME + 'MI_KW_Glow_Red')

# Team-swappable base slots (Radiant default; Dire overrides in m03_build_level.py)
S_BASE_TOP = ('BaseTop', M3 + 'MI_KW3L_Radiant_Deck')
S_BASE_BODY = ('BaseBody', M3 + 'MI_KW3L_Radiant_White')
S_BASE_TRIM = ('BaseTrim', M3 + 'MI_KW3L_Radiant_Gold')
S_BASE_GLOW = ('BaseGlow', M3 + 'MI_KW3L_Radiant_Glow')
S_BASE_TEAM = ('BaseTeam', M3 + 'MI_KW3L_Radiant_TeamGlow')

BUILDERS = {}


def builder(name, slots, nanite=True, collision=None):
    def deco(fn):
        BUILDERS[name] = (fn, slots, nanite, collision)
        return fn
    return deco


# ==============================================================================
# 1. TERRAIN SLABS, RIVER CANAL, BRIDGES, RAMPS, PLATEAUS
# ==============================================================================

@builder('SM_KW3L_HalfSlab', [S_WET_JUNGLE, S_DARK, S_CYAN], nanite=True, collision='complex')
def b_half_slab(k):
    """Half-arena Z=0 ground slab (Red SW half; yaw=180 = Blue NE half), top at Z=0, depth to Z=-260."""
    poly = half_slab_polygon_red()
    k.extrude('Dark', poly, 260.0, TF(z=-260.0), bev=0.0, top_slot='Jungle')
    # Add glowing cyan river embankment trim line along river cliff lips (skip ramp pocket openings!)
    bank = RIVER_BANK_UV[1:-1]
    for (u1, v1), (u2, v2) in zip(bank[:-1], bank[1:]):
        if v1 in (1100.0, 1120.0) and v2 in (1100.0, 1120.0):
            continue  # open ramp top lip — no glowing bar across the ramp entrance!
        x1, y1 = uv_to_xy(u1, v1)
        x2, y2 = uv_to_xy(u2, v2)
        dx, dy = x2 - x1, y2 - y1
        ln = math.hypot(dx, dy)
        yaw = math.degrees(math.atan2(dy, dx))
        k.box('Cyan', ln, 16.0, 10.0, TF(x=(x1 + x2) * 0.5, y=(y1 + y2) * 0.5, z=-12.0, yaw=yaw), bev=1.0, center=True)


@builder('SM_KW3L_RiverFloor', [S_DARK, S_TRIM, ('EnergyDeck', M3 + 'MI_KW3L_EnergyDeck_River')], nanite=False, collision='complex')
def b_river_floor(k):
    """Walkable sunken river canal floor at Z=-180 (origin at world 0,0,0, rotated 45 deg along X=Y)."""
    # Deep solid containment sub-trough below plasma at Z=-260
    k.box('Dark', 21600.0, 2600.0, 60.0, TF(z=-320.0, yaw=45.0), bev=0.0)
    # Translucent walkable energy-grate walkway deck at Z=-180 (thin slab -184..-180 so collision hits exactly Z=-180!)
    k.box('EnergyDeck', 21400.0, 2450.0, 4.0, TF(z=-184.0, yaw=45.0), bev=0.0)
    # Subtle metallic walkway support ribs running along the river banks at Z=-182
    for v_off in (-580.0, 580.0):
        x, y = uv_to_xy(0.0, v_off)
        k.box('Trim', 21000.0, 36.0, 10.0, TF(x=x, y=y, z=-186.0, yaw=45.0), bev=1.5)


@builder('SM_KW3L_PlasmaSurface', [('Plasma', M3 + 'MI_KW3L_PlasmaCoolant')], nanite=False, collision=None)
def b_plasma_surface(k):
    """Animated glowing cyan/teal plasma-coolant liquid plane sitting at Z=-194 under the walkway."""
    k.rect('Plasma', 21600.0, 2600.0, TF(z=-194.0, yaw=45.0))


@builder('SM_KW3L_EnergyBridge_Corner', [('Bridge', M3 + 'MI_KW3L_EnergyBridge_Cyan'), S_DARK, S_TRIM, S_CYAN], nanite=False, collision='complex')
def b_energy_bridge_corner(k):
    """Translucent glowing cyan energy bridge spanning Top (-6200,-6200) & Bot (+6200,+6200) river corners at Z=0."""
    # Solid walkable translucent bridge deck (top at Z=0, spans 1850 x 1850 cm across the diagonal river channel!)
    k.box('Bridge', 1850.0, 1850.0, 14.0, TF(z=-14.0), bev=0.0)
    # Twin side metallic truss arches along the diagonal crossing (yaw=45 / -45)
    for sy in (-880.0, 880.0):
        k.box('Dark', 1860.0, 70.0, 45.0, TF(y=sy, z=-22.0), bev=3.0)
        k.box('Cyan', 1820.0, 16.0, 14.0, TF(y=sy, z=23.0), bev=1.0)
    for sx in (-880.0, 880.0):
        k.box('Dark', 70.0, 1860.0, 45.0, TF(x=sx, z=-22.0), bev=3.0)
        k.box('Cyan', 16.0, 1820.0, 14.0, TF(x=sx, z=23.0), bev=1.0)
    # Four glowing holographic energy pylons at the corners of the bridge
    for sx in (-840.0, 840.0):
        for sy in (-840.0, 840.0):
            k.prism('Trim', 65.0, 45.0, 240.0, 6, TF(x=sx, y=sy, z=-10.0), bev=2.0)
            k.octa('Cyan', 36.0, 48.0, TF(x=sx, y=sy, z=265.0))
            k.torus('Cyan', 56.0, 5.0, TF(x=sx, y=sy, z=240.0), major=24, minor=6)


@builder('SM_KW3L_MidCrossing', [('Bridge', M3 + 'MI_KW3L_EnergyBridge_Cyan'), S_DARK, S_TRIM, S_CYAN], nanite=False, collision=None)
def b_mid_crossing(k):
    """Illuminated translucent energy causeway & flanking guide pylons at Mid River (0, 0, -180)."""
    # Visually enriches the walkable river floor at (0, 0, -180) with glowing bridge ribs along Mid (yaw=-45)
    k.box('Bridge', 1320.0, 1140.0, 4.0, TF(z=0.5, yaw=-45.0), bev=0.0)
    for sy in (-575.0, 575.0):
        x, y = uv_to_xy(sy, 0.0)
        k.box('Dark', 1340.0, 44.0, 26.0, TF(x=x, y=y, z=0.0, yaw=-45.0), bev=2.0)
        k.box('Cyan', 1300.0, 14.0, 12.0, TF(x=x, y=y, z=26.0, yaw=-45.0), bev=1.0)
    for su in (-590.0, 590.0):
        for sv in (-590.0, 590.0):
            x, y = uv_to_xy(su, sv)
            k.prism('Trim', 48.0, 34.0, 185.0, 6, TF(x=x, y=y, z=0.0), bev=2.0)
            k.octa('Cyan', 26.0, 36.0, TF(x=x, y=y, z=215.0))


@builder('SM_KW3L_Ramp_RiverMid', [S_WET_LANE, S_TRIM, S_CYAN], nanite=True, collision='complex')
def b_ramp_river_mid(k):
    """Wide Mid-lane ramp descending Z=0 -> Z=-180 over 580 cm (width 1120 cm, fits cleanly in Mid pocket)."""
    k.ramp_wedge('Lane', 'Trim', 'Cyan', 580.0, 1120.0, 180.0)


@builder('SM_KW3L_Ramp_RiverJungle', [S_WET_LANE, S_TRIM, S_CYAN], nanite=True, collision='complex')
def b_ramp_river_jungle(k):
    """Jungle-to-river ramp descending Z=0 -> Z=-180 over 560 cm (width 580 cm, fits cleanly in river pockets)."""
    k.ramp_wedge('Lane', 'Trim', 'Cyan', 560.0, 580.0, 180.0)


@builder('SM_KW3L_Ramp_Base', [S_BASE_TOP, S_BASE_TRIM, S_BASE_GLOW], nanite=True, collision='complex')
def b_ramp_base(k):
    """Citadel base entry ramp descending Z=+120 -> Z=0 over 540 cm (width 1060 cm)."""
    k.ramp_wedge('BaseTop', 'BaseTrim', 'BaseGlow', 540.0, 1060.0, 120.0)


@builder('SM_KW3L_Ramp_Cliff', [S_WET_CLIFF, S_TRIM, S_CYAN], nanite=True, collision='complex')
def b_ramp_cliff(k):
    """High-ground jungle plateau ramp descending Z=+220 -> Z=0 over 640 cm (width 500 cm, slope 19 deg)."""
    k.ramp_wedge('Cliff', 'Trim', 'Cyan', 640.0, 500.0, 220.0)


@builder('SM_KW3L_BaseDeck', [S_BASE_TOP, S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW], nanite=True, collision='complex')
def b_base_deck(k):
    """Elevated Citadel Platform (Z=-10..+120), centered at local origin; placed at centroid of BASE_DECK_POLY_RED."""
    pts, (cx, cy) = poly_centered(BASE_DECK_POLY_RED)
    k.extrude('BaseBody', pts, 130.0, TF(z=-10.0), bev=4.0, top_slot='BaseTop')
    # Luminous rim molding wrapping the upper cliff lip
    for (x1, y1), (x2, y2) in zip(pts, pts[1:] + pts[:1]):
        dx, dy = x2 - x1, y2 - y1
        ln = math.hypot(dx, dy)
        yaw = math.degrees(math.atan2(dy, dx))
        k.box('BaseTrim', ln, 32.0, 18.0, TF(x=(x1 + x2) * 0.5, y=(y1 + y2) * 0.5, z=112.0, yaw=yaw), bev=2.0, center=True)
        k.box('BaseGlow', ln - 40.0, 14.0, 10.0, TF(x=(x1 + x2) * 0.5, y=(y1 + y2) * 0.5, z=120.0, yaw=yaw), bev=1.0, center=True)


def _build_plateau(k, poly):
    pts, _ = poly_centered(poly)
    k.extrude('Dark', pts, 235.0, TF(z=-15.0), bev=5.0, top_slot='Cliff')
    # Glowing cyberpunk cliff-face circuit ribs + upper metallic coping
    for (x1, y1), (x2, y2) in zip(pts, pts[1:] + pts[:1]):
        dx, dy = x2 - x1, y2 - y1
        ln = math.hypot(dx, dy)
        yaw = math.degrees(math.atan2(dy, dx))
        mx, my = (x1 + x2) * 0.5, (y1 + y2) * 0.5
        k.box('Trim', ln, 28.0, 18.0, TF(x=mx, y=my, z=212.0, yaw=yaw), bev=2.0, center=True)
        k.box('Glow', ln - 60.0, 14.0, 8.0, TF(x=mx, y=my, z=115.0, yaw=yaw), bev=1.0, center=True)


@builder('SM_KW3L_Plateau_Inner', [S_WET_CLIFF, S_DARK, S_TRIM, ('Glow', M3 + 'MI_KW3L_Radiant_Glow')], nanite=True, collision='complex')
def b_plateau_inner(k):
    _build_plateau(k, PLATEAU_INNER_RED)


@builder('SM_KW3L_Plateau_Outer', [S_WET_CLIFF, S_DARK, S_TRIM, ('Glow', M3 + 'MI_KW3L_Radiant_Glow')], nanite=True, collision='complex')
def b_plateau_outer(k):
    _build_plateau(k, PLATEAU_OUTER_RED)


@builder('SM_KW3L_Plateau_Lookout', [S_WET_CLIFF, S_DARK, S_TRIM, ('Glow', M3 + 'MI_KW3L_Radiant_Glow')], nanite=True, collision='complex')
def b_plateau_lookout(k):
    _build_plateau(k, PLATEAU_LOOKOUT_RED)


# ==============================================================================
# 2. LANES, BARRIERS, PERIMETER, SKYLINE
# ==============================================================================

@builder('SM_KW3L_RoadSegment', [S_WET_LANE, S_DARK, ('TrimGlow', ME + 'MI_KW_Conduit_Cyan'), ('EdgeGlow', ME + 'MI_KW_Glow_Cyan')], nanite=True, collision=None)
def b_road_segment(k):
    """Unit 100 cm long (X) x 1160 cm wide (Y) wet-alloy lane deck overlay with glowing neon circuit trim."""
    k.box('Lane', 100.0, 1120.0, 3.0, TF(x=0.0, z=-1.0), bev=0.0)
    # Recessed center neon data trace
    k.box('Dark', 100.0, 68.0, 3.5, TF(x=0.0, z=-1.0), bev=0.0)
    k.box('TrimGlow', 100.0, 26.0, 4.5, TF(x=0.0, z=-1.0), bev=0.0)
    # Twin glowing edge strips
    for sy in (-555.0, 555.0):
        k.box('Dark', 100.0, 42.0, 5.0, TF(y=sy, z=-1.0), bev=0.5)
        k.box('EdgeGlow', 100.0, 14.0, 7.0, TF(y=sy, z=-1.0), bev=0.5)


@builder('SM_KW3L_LaneBarrier', [S_DARK, S_TRIM, ('Glow', ME + 'MI_KW_Glow_Cyan')], nanite=True, collision=None)
def b_lane_barrier(k):
    """Reinforced low cybernetic blast barrier along lane borders (400 x 56 x 92 cm)."""
    k.box('Dark', 400.0, 56.0, 42.0, TF(), bev=3.0)
    k.box('Trim', 380.0, 42.0, 42.0, TF(z=40.0), bev=2.5)
    k.box('Glow', 350.0, 16.0, 12.0, TF(z=82.0), bev=1.0)
    for sx in (-165.0, 0.0, 165.0):
        k.box('Trim', 36.0, 64.0, 94.0, TF(x=sx), bev=2.0)


@builder('SM_KW3L_PerimeterWall', [S_DARK, S_NAVY, S_TRIM, ('Glow', ME + 'MI_KW_Glow_Cyan')], nanite=True, collision=None)
def b_perimeter_wall(k):
    """Towering cyberpunk arena boundary wall module (800 long X, 220 thick Y, 760 tall Z)."""
    k.box('Dark', 800.0, 220.0, 720.0, TF(), bev=6.0)
    k.box('Navy', 760.0, 250.0, 120.0, TF(z=620.0), bev=4.0)
    k.box('Trim', 800.0, 265.0, 32.0, TF(z=740.0), bev=2.5)
    for sx in (-280.0, 0.0, 280.0):
        k.box('Trim', 75.0, 260.0, 680.0, TF(x=sx), bev=3.0)
        k.box('Glow', 18.0, 268.0, 520.0, TF(x=sx, z=80.0), bev=1.0)
    k.box('Glow', 740.0, 256.0, 18.0, TF(z=660.0), bev=1.0)


@builder('SM_KW3L_OrbitalRing', [('Metal', M3 + 'MI_KW3L_Orbital_Metal'), ('Glow', M3 + 'MI_KW3L_Orbital_Glow'), ('Gold', ME + 'MI_KW_Glow_Gold')], nanite=False, collision=None)
def b_orbital_ring(k):
    """Colossal distant orbital megastructure ring arcing across the twilight sky (radius 36000 cm)."""
    R = 36000.0
    k.torus('Metal', R, 520.0, TF(), major=120, minor=10)
    k.torus('Glow', R - 540.0, 95.0, TF(), major=120, minor=8)
    k.torus('Glow', R + 540.0, 75.0, TF(), major=120, minor=8)
    for i in range(18):
        a = i * 20.0
        x, y, _ = polar(R, a)
        k.box('Metal', 1800.0, 1400.0, 2400.0, TF(x=x, y=y, yaw=a), bev=0.0, center=True)
        k.box('Gold' if i % 3 == 0 else 'Glow', 2000.0, 320.0, 460.0, TF(x=x, y=y, yaw=a), bev=0.0, center=True)


@builder('SM_KW3L_SkyTower', [('Metal', M3 + 'MI_KW3L_Orbital_Metal'), S_DARK, ('Glow', ME + 'MI_KW_Glow_Cyan')], nanite=True, collision=None)
def b_sky_tower(k):
    """Distant futuristic skyline megatower silhouette outside the arena perimeter."""
    k.box('Dark', 900.0, 900.0, 3800.0, TF(), bev=10.0)
    k.box('Metal', 660.0, 660.0, 2200.0, TF(z=3800.0), bev=8.0)
    k.prism('Metal', 260.0, 35.0, 1400.0, 4, TF(z=6000.0), bev=0.0)
    for z in range(600, 5600, 520):
        w = 920.0 if z < 3700 else 680.0
        k.box('Glow', w, w, 28.0, TF(z=z), bev=0.0)


# ==============================================================================
# 3. BASE STRUCTURES: CORE PEDESTAL, LASER-GRID BARRACKS, BASE GATE, TOWER PEDESTAL
# ==============================================================================

@builder('SM_KW3L_CorePedestal', [S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW, S_BASE_TEAM, S_DARK], nanite=True, collision=None)
def b_core_pedestal(k):
    """Monumental Energy Core Sanctuary Pedestal (Radiant white/gold/cyan or Dire obsidian/crimson)."""
    k.prism('BaseBody', 460.0, 410.0, 55.0, 8, TF(), bev=4.0)
    k.prism('Dark', 360.0, 315.0, 65.0, 8, TF(z=55.0), bev=3.5)
    k.torus('BaseGlow', 375.0, 12.0, TF(z=60.0), major=64, minor=8)
    k.ring('BaseTrim', 250.0, 310.0, 8.0, TF(z=120.0), steps=48)
    k.cyl('BaseGlow', 235.0, 4.0, TF(z=120.0), steps=48)
    # Four soaring angled containment spires curving around the floating crystal
    for i in range(4):
        a = i * 90.0 + 45.0
        x, y, _ = polar(305.0, a)
        k.box('BaseBody', 80.0, 64.0, 410.0, TF(x=x, y=y, z=70.0, yaw=a, pitch=14.0), bev=3.0)
        x2, y2, _ = polar(240.0, a)
        k.box('BaseTrim', 56.0, 44.0, 190.0, TF(x=x2, y=y2, z=440.0, yaw=a, pitch=-20.0), bev=2.5)
        x3, y3, _ = polar(272.0, a)
        k.box('BaseGlow', 18.0, 14.0, 340.0, TF(x=x3, y=y3, z=110.0, yaw=a, pitch=14.0), bev=1.0)
    # Central floating reactor octahedron + dual gyroscopic rings
    cz = 520.0
    k.octa('BaseGlow', 155.0, 230.0, TF(z=cz))
    k.torus('BaseTeam', 240.0, 11.0, TF(z=cz, roll=58.0, yaw=18.0), major=64, minor=8)
    k.torus('BaseTrim', 295.0, 9.0, TF(z=cz, roll=-52.0, yaw=64.0), major=64, minor=8)


@builder('SM_KW3L_Barracks', [S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW, S_BASE_TEAM, S_DARK], nanite=True, collision=None)
def b_barracks(k):
    """Futuristic Laser-Grid Barracks structure (6 per base across Top/Mid/Bot exits)."""
    k.box('Dark', 360.0, 290.0, 44.0, TF(), bev=3.0)
    k.box('BaseBody', 320.0, 250.0, 210.0, TF(z=42.0), bev=4.0)
    k.box('BaseTrim', 345.0, 275.0, 28.0, TF(z=248.0), bev=2.5)
    # Recessed vertical laser-grid emitter bars on the front (+X) & back (-X) bay faces
    for sx in (-162.0, 162.0):
        for y in (-72.0, -36.0, 0.0, 36.0, 72.0):
            k.box('BaseGlow', 10.0, 8.0, 155.0, TF(x=sx, y=y, z=66.0), bev=0.5)
        for z in (95.0, 145.0, 195.0):
            k.box('BaseTeam', 12.0, 180.0, 7.0, TF(x=sx, z=z), bev=0.5)
    # Roof emitter pylon & holographic crown
    k.prism('BaseTrim', 75.0, 48.0, 85.0, 6, TF(z=276.0), bev=2.0)
    k.torus('BaseGlow', 68.0, 6.0, TF(z=365.0), major=32, minor=6)
    k.octa('BaseTeam', 32.0, 48.0, TF(z=385.0))


@builder('SM_KW3L_BaseGateArch', [S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW, S_DARK], nanite=True, collision=None)
def b_base_gate_arch(k):
    """Tall fortified Citadel Laser-Gate Archway spanning each 11 m base exit (local +X = outward)."""
    span = 620.0
    for sy in (-span, span):
        k.box('Dark', 190.0, 160.0, 560.0, TF(y=sy), bev=4.0)
        k.box('BaseBody', 150.0, 130.0, 520.0, TF(y=sy, z=20.0), bev=3.5)
        k.box('BaseTrim', 210.0, 180.0, 45.0, TF(y=sy, z=520.0), bev=3.0)
        k.box('BaseGlow', 24.0, 22.0, 460.0, TF(x=92.0, y=sy * 0.91, z=45.0), bev=1.0)
    # Overhead bridge beam spanning high above units (Z=520..610, never blocks camera/walk)
    k.box('BaseBody', 175.0, span * 2.0 + 180.0, 82.0, TF(z=525.0), bev=4.0)
    k.box('BaseTrim', 200.0, span * 2.0 + 210.0, 22.0, TF(z=605.0), bev=2.0)
    k.box('BaseGlow', 32.0, span * 1.75, 22.0, TF(x=86.0, z=555.0), bev=1.0)
    k.box('BaseGlow', 32.0, span * 1.75, 22.0, TF(x=-86.0, z=555.0), bev=1.0)


@builder('SM_KW3L_TowerPedestal', [S_DARK, S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW], nanite=True, collision=None)
def b_tower_pedestal(k):
    """Armored hexagonal Defense Tower Foundation Socket placed flush beneath all 22 KW.Tower.* markers."""
    k.prism('Dark', 215.0, 192.0, 14.0, 6, TF(), bev=2.0)
    k.prism('BaseBody', 172.0, 158.0, 12.0, 6, TF(z=12.0), bev=1.5)
    k.ring('BaseGlow', 175.0, 196.0, 4.0, TF(z=14.0), steps=6)
    k.ring('BaseTrim', 120.0, 142.0, 3.0, TF(z=24.0), steps=36)
    for a in range(0, 360, 60):
        x, y, _ = polar(204.0, a)
        k.box('BaseTrim', 48.0, 28.0, 28.0, TF(x=x, y=y, yaw=a), bev=1.5)
        k.box('BaseGlow', 24.0, 10.0, 10.0, TF(x=x, y=y, z=28.0, yaw=a), bev=0.5)


# ==============================================================================
# 4. SUNKEN BOSS CONTAINMENT PIT, SECRET SHOP ALCOVE, CYBER TREES & SHIELD FOLIAGE
# ==============================================================================

@builder('SM_KW3L_BossContainmentPit', [S_OBSIDIAN, S_DARK, S_TRIM, ('Primary', ME + 'MI_KW_Glow_Violet'), ('Accent', ME + 'MI_KW_Glow_Red')], nanite=True, collision=None)
def b_boss_containment_pit(k):
    """Fortified Sunken River Boss Containment Chamber (radius 640 cm, 270-deg heavy blast wall, open +X blast doorway)."""
    # Floor containment rune circle (flush at Z=+2 over walkable river floor)
    k.cyl('Obsidian', 620.0, 3.0, TF(), steps=64)
    k.ring('Primary', 540.0, 580.0, 4.0, TF(z=3.0), steps=64)
    k.ring('Accent', 280.0, 315.0, 4.0, TF(z=3.0), steps=48)
    for i in range(8):
        a = i * 45.0
        x, y, _ = polar(430.0, a)
        k.box('Primary', 160.0, 24.0, 3.5, TF(x=x, y=y, z=3.0, yaw=a), bev=0.5)
    # 270-degree fortified curved blast wall (offset 45 deg -> leaves [-45..+45] around +X open!)
    k.wall_arc('Obsidian', 590.0, 695.0, 340.0, TF(), steps=24, degrees=270.0, offset=45.0, bev=3.0)
    k.wall_arc('Trim', 580.0, 710.0, 36.0, TF(z=336.0), steps=24, degrees=270.0, offset=45.0, bev=2.0)
    k.wall_arc('Primary', 584.0, 594.0, 24.0, TF(z=180.0), steps=24, degrees=270.0, offset=45.0, bev=0.0)
    # Vertical armored containment ribs & rune pillars around the exterior & interior
    for a in range(60, 305, 30):
        x, y, _ = polar(650.0, a)
        k.box('Dark', 135.0, 55.0, 410.0, TF(x=x, y=y, yaw=a), bev=3.0)
        ix, iy, _ = polar(575.0, a)
        k.box('Accent', 18.0, 14.0, 280.0, TF(x=ix, y=iy, z=40.0, yaw=a), bev=0.8)
        tx, ty, _ = polar(650.0, a)
        k.octa('Primary', 28.0, 46.0, TF(x=tx, y=ty, z=450.0))
    # Heavy metallic hydraulic blast-door jambs framing the open +X entrance (+45 & -45 deg)
    for a in (-42.0, 42.0):
        x, y, _ = polar(635.0, a)
        k.box('Dark', 170.0, 145.0, 440.0, TF(x=x, y=y, yaw=a), bev=4.0)
        k.box('Trim', 190.0, 165.0, 42.0, TF(x=x, y=y, z=435.0, yaw=a), bev=2.5)
        k.box('Accent', 26.0, 150.0, 360.0, TF(x=x, y=y, z=45.0, yaw=a), bev=1.0)
    # Overhead doorway header beam connecting the two blast-door jambs
    dx, dy, _ = polar(635.0, 42.0)
    k.box('Dark', 150.0, dy * 2.0 + 120.0, 80.0, TF(x=dx, z=410.0), bev=4.0)
    k.box('Primary', 162.0, dy * 1.75, 22.0, TF(x=dx, z=438.0), bev=1.0)


@builder('SM_KW3L_SecretShopAlcove', [S_DARK, S_TRIM, ('Gold', M3 + 'MI_KW3L_Radiant_Gold'),
                                      ('SignMain', M3 + 'MI_KW3L_SecretShop_Sign'),
                                      ('SignAlt', M3 + 'MI_KW3L_SecretShop_SignCyan'),
                                      ('Violet', ME + 'MI_KW_GlowHot_Violet')], nanite=False, collision=None)
def b_secret_shop_alcove(k):
    """Hidden subterranean black-market drone kiosk with flickering holographic neon signs (local +X = front)."""
    # Armored hexagonal alcove pad
    k.prism('Dark', 360.0, 330.0, 16.0, 6, TF(), bev=2.0)
    k.ring('SignAlt', 295.0, 322.0, 3.0, TF(z=16.0), steps=6)
    # Back shelter wall & overhanging black-market canopy
    k.box('Dark', 130.0, 480.0, 310.0, TF(x=-195.0, z=14.0), bev=3.5)
    k.box('Trim', 390.0, 530.0, 36.0, TF(x=-60.0, z=315.0), bev=3.0)
    for sy in (-215.0, 215.0):
        k.prism('Trim', 32.0, 26.0, 310.0, 6, TF(x=95.0, y=sy, z=14.0), bev=1.5)
        k.box('SignAlt', 12.0, 12.0, 240.0, TF(x=115.0, y=sy, z=45.0), bev=0.5)
    # Drone service counter + hovering black-market holographic core
    k.prism('Dark', 105.0, 90.0, 100.0, 6, TF(x=-15.0, z=16.0), bev=2.0)
    k.ring('Gold', 84.0, 98.0, 4.0, TF(x=-15.0, z=116.0), steps=6)
    k.octa('Violet', 44.0, 56.0, TF(x=-15.0, z=195.0))
    k.torus('Gold', 76.0, 5.0, TF(x=-15.0, z=195.0, roll=62.0), major=36, minor=6)
    # Flickering rooftop holographic billboard signs (front +X & angled wings)
    k.box('SignMain', 10.0, 380.0, 105.0, TF(x=135.0, z=362.0), bev=0.0)
    k.box('SignAlt', 10.0, 240.0, 58.0, TF(x=145.0, y=0.0, z=478.0), bev=0.0)
    # Stacked contraband cyber-crates flanking the counter
    for sy in (-165.0, 165.0):
        k.box('Dark', 90.0, 85.0, 75.0, TF(x=-85.0, y=sy, z=16.0, yaw=sy * 0.12), bev=2.0)
        k.box('SignMain', 62.0, 88.0, 8.0, TF(x=-85.0, y=sy, z=56.0, yaw=sy * 0.12), bev=0.5)


@builder('SM_KW3L_CyberTree', [('Bark', M3 + 'MI_KW3L_TreeBark'), S_TRIM, ('Vein', ME + 'MI_KW_Glow_Cyan'),
                               ('Canopy', M3 + 'MI_KW3L_Foliage_Radiant')], nanite=False, collision=None)
def b_cyber_tree(k):
    """Biomechanical cyber-tree: dark armored metallic trunk, glowing circuit veins, hexagonal energy canopy."""
    # Root buttresses
    for i in range(4):
        a = i * 90.0 + 22.0
        x, y, _ = polar(48.0, a)
        k.box('Bark', 86.0, 30.0, 62.0, TF(x=x, y=y, yaw=a, pitch=28.0), bev=2.0)
    # Tapered biomechanical trunk + glowing vein strips
    k.prism('Bark', 56.0, 34.0, 260.0, 6, TF(), bev=2.0)
    k.prism('Trim', 42.0, 24.0, 175.0, 6, TF(z=245.0), bev=1.5)
    for a in (0.0, 120.0, 240.0):
        x, y, _ = polar(44.0, a)
        k.box('Vein', 10.0, 12.0, 290.0, TF(x=x, y=y, z=30.0, yaw=a), bev=0.5)
    # Branch struts supporting layered hexagonal holographic energy-leaf canopy
    for i in range(3):
        a = i * 120.0 + 30.0
        bx, by, _ = polar(75.0, a)
        k.box('Bark', 145.0, 24.0, 24.0, TF(x=bx, y=by, z=355.0, yaw=a, pitch=32.0), bev=1.5)
        cx, cy, _ = polar(120.0, a)
        k.prism('Canopy', 165.0, 88.0, 95.0, 6, TF(x=cx, y=cy, z=385.0 + i * 18.0, yaw=a), bev=0.0)
    # Main upper crown canopy
    k.prism('Canopy', 235.0, 110.0, 125.0, 6, TF(z=435.0), bev=0.0)
    k.ring('Vein', 120.0, 134.0, 5.0, TF(z=425.0), steps=6)


@builder('SM_KW3L_ShieldFoliage', [S_DARK, S_TRIM, ('Shield', M3 + 'MI_KW3L_Foliage_Radiant'), ('Core', ME + 'MI_KW_Glow_Emerald')], nanite=False, collision=None)
def b_shield_foliage(k):
    """Glowing energy-shield foliage cluster (tagged KW.Foliage for juking/stealth pockets)."""
    # Low armored emitter planter base
    k.prism('Dark', 135.0, 120.0, 20.0, 6, TF(), bev=2.0)
    k.ring('Core', 96.0, 114.0, 4.0, TF(z=20.0), steps=6)
    # Cluster of 5 overlapping translucent holographic energy-shield fern/crystal fronds (~180 cm tall)
    fronds = [
        (0.0, 0.0, 115.0, 205.0, 0.0),
        (78.0, 40.0, 92.0, 165.0, 25.0),
        (-75.0, 46.0, 95.0, 170.0, -30.0),
        (45.0, -76.0, 88.0, 155.0, 55.0),
        (-56.0, -68.0, 90.0, 160.0, -60.0),
    ]
    for fx, fy, r, h, yaw in fronds:
        k.prism('Shield', r, r * 0.32, h, 6, TF(x=fx, y=fy, z=18.0, yaw=yaw), bev=0.0)
    k.octa('Core', 30.0, 45.0, TF(z=95.0))


# ==============================================================================
# Build & Save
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


def apply_collision(sm, mode):
    sme = _sme()
    sme.remove_collisions(sm)
    if mode == 'box':
        sme.add_simple_collisions(sm, unreal.ScriptCollisionShapeType.BOX)
    bs = sm.get_editor_property('body_setup')
    if bs:
        bs.set_editor_property(
            'collision_trace_flag',
            unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE if mode == 'complex'
            else unreal.CollisionTraceFlag.CTF_USE_DEFAULT
        )
    return bs


def build(name):
    fn, slots, nanite, collision = BUILDERS[name]
    k = K(slots)
    fn(k)
    m = k.m
    so = unreal.GeometryScriptSplitNormalsOptions()
    so.split_by_opening_angle = True
    so.opening_angle_deg = 38.0
    co = unreal.GeometryScriptCalculateNormalsOptions()
    GN.compute_split_normals(m, so, co)
    path = MESH3L + '/' + name
    if eal.does_asset_exist(path):
        sm = unreal.load_asset(path)
    else:
        opt = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        opt.enable_nanite = nanite
        opt.enable_collision = True
        opt.enable_recompute_normals = False
        opt.enable_recompute_tangents = True
        sm, _ = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(m, path, opt)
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
    unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(m, sm, copt, unreal.GeometryScriptMeshWriteLOD())
    if collision:
        apply_collision(sm, collision)
    else:
        _sme().remove_collisions(sm)
    eal.save_asset(path)
    bb = sm.get_bounding_box()
    log('mesh', name, 'tris', unreal.GeometryScript_MeshQueries.get_num_triangle_i_ds(m),
        'bounds', [round(v, 1) for v in (bb.min.x, bb.min.y, bb.min.z, bb.max.x, bb.max.y, bb.max.z)],
        'nanite', sm.get_editor_property('nanite_settings').enabled)


args = [a for a in (sys.argv[1:] if len(sys.argv) > 1 else []) if a.startswith('SM_')]
for name in (args or list(BUILDERS.keys())):
    try:
        build(name)
    except Exception as ex:
        import traceback
        log('ERROR building', name, ex)
        traceback.print_exc()

log('DONE m02_meshes')
