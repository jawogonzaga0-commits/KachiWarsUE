"""3-Lane Arena Step 2: Author minimalist dark-obsidian diorama procedural static meshes
under /Game/KachiWars/Arena3Lane/Meshes/ using UE 5.9 Geometry Script.

Design & WebGPU Optimization Principles:
  - Clean chamfered low-poly minimalist dark-obsidian architectural forms matching the diorama reference.
  - Ultra-low triangle counts, nanite=False on every mesh for zero fallback/cluster overhead on WebGPU.
  - 100% opaque single-pass default material slots pointing directly to /Game/KachiWars/Arena3Lane/Materials/MI_KW3L_*.
  - Crisp split normals (38 deg) so curved walls shade smoothly while 45 deg chamfers catch sharp edge highlights.
  - Airtight collision ('complex' on walkable slabs/ramps/bridges/plateaus/alcoves, 'box' on straight walls/pylons,
    None on purely visual overlays/bushes/pedestals) so RecastNavMesh builds cleanly across all elevations.

Run: .\\Tools\\kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/arena3lane/m02_meshes.py"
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

# ==============================================================================
# Diorama Shared Geometry Constants (exact tangency across perimeter, terrain, corners)
# ==============================================================================
# Straight outer perimeter parapet sits at centerline +-7680 cm (inner face +-7580, outer face +-7780).
# NW (-4800, -4800) and SE (+4800, +4800) rounded quarter-circle corners share exact tangency:
#   4800 + 2880 = 7680 (centerline), 4800 + 2780 = 7580 (inner), 4800 + 2980 = 7780 (outer).
PERIM_CENTERLINE = 7680.0
CORNER_ARC_CENTER = 4800.0
CORNER_R_MID = PERIM_CENTERLINE - CORNER_ARC_CENTER   # 2880.0 cm
CORNER_R_IN = CORNER_R_MID - 100.0                    # 2780.0 cm (inner wall face, 800 cm clear of Top.2/Bot.2)
CORNER_R_OUT = CORNER_R_MID + 100.0                   # 2980.0 cm (outer wall face)
CORNER_R_PLINTH = CORNER_R_MID + 140.0                # 3020.0 cm (outer diorama table plinth)
TERRAIN_OUTER = 7760.0                                # tucked 20 cm inside outer parapet face (+-7780)
TERRAIN_R_ARC = TERRAIN_OUTER - CORNER_ARC_CENTER     # 2960.0 cm


# ==============================================================================
# Low-Level Geometry Script Helpers (100% proven UE 5.9 API)
# ==============================================================================

def O(mid, flip=False, group=True):
    o = unreal.GeometryScriptPrimitiveOptions()
    o.material_id = mid
    o.polygroup_mode = (
        unreal.GeometryScriptPrimitivePolygroupMode.PER_FACE
        if group else unreal.GeometryScriptPrimitivePolygroupMode.SINGLE_GROUP
    )
    o.flip_orientation = flip
    return o


def TF(x=0.0, y=0.0, z=0.0, yaw=0.0, pitch=0.0, roll=0.0, s=(1.0, 1.0, 1.0)):
    return unreal.Transform(
        unreal.Vector(float(x), float(y), float(z)),
        unreal.Rotator(roll=float(roll), pitch=float(pitch), yaw=float(yaw)),
        unreal.Vector(float(s[0]), float(s[1]), float(s[2])),
    )


def bevel(m, dist, subdiv=1):
    if dist <= 0:
        return m
    bo = unreal.GeometryScriptMeshBevelOptions()
    bo.bevel_distance = float(dist)
    bo.subdivisions = int(subdiv)
    GM.apply_mesh_polygroup_bevel(m, bo)
    return m


def tmp():
    return unreal.DynamicMesh()


def polar(r, deg, z=0.0):
    a = math.radians(deg)
    return (r * math.cos(a), r * math.sin(a), z)


def outset_poly(pts, dist):
    """Outward miter-clamped polygon offset for a CCW 2D polygon (for stepped cliff terraces)."""
    pts = ensure_ccw(pts)
    n = len(pts)
    normals = []
    for i in range(n):
        x1, y1 = pts[i]
        x2, y2 = pts[(i + 1) % n]
        dx, dy = x2 - x1, y2 - y1
        ln = math.hypot(dx, dy)
        if ln < 1e-5:
            normals.append((0.0, 0.0))
        else:
            # CCW polygon -> outward normal is (+dy, -dx) / len
            normals.append((dy / ln, -dx / ln))
    out = []
    for i in range(n):
        n1 = normals[(i - 1) % n]
        n2 = normals[i]
        bx, by = n1[0] + n2[0], n1[1] + n2[1]
        bl = math.hypot(bx, by)
        if bl < 1e-4:
            bx, by = n2
            cos_h = 1.0
        else:
            bx, by = bx / bl, by / bl
            cos_h = max(0.55, bx * n2[0] + by * n2[1])
        scale = dist / cos_h
        out.append((pts[i][0] + bx * scale, pts[i][1] + by * scale))
    return ensure_ccw(out)


def terrain_half_polygon_rounded():
    """CCW polygon in world XY for the SW (Red) Z=0 terrain half-slab with rounded NW/SE diorama corners.

    - Outer straight edges sit at X=-7760, Y=+7760 (tucked cleanly under the +-7680 perimeter walls).
    - NW (-4800,-4800) and SE (+4800,+4800) outer corners follow exact R=2960 quarter-circle arcs until
      meeting the diagonal river bank line (v = +620 cm), so zero terrain triangles poke past the
      rounded perimeter parapet.
    - Inner edge follows RIVER_BANK_UV verbatim, carving out the diagonal river, 5 ramp pockets, and
      both Boss Pit basins.
    - Rotating by yaw=180 produces the exact mirrored NE (Blue) half-slab.
    """
    v_bank = 620.0
    delta_deg = math.degrees(math.asin(v_bank / TERRAIN_R_ARC))  # ~12.09 deg

    poly = [(-TERRAIN_OUTER, TERRAIN_OUTER)]  # SW corner under base fortress

    # SE rounded arc around (+4800, +4800): 90 deg (South tangent) -> 45 + delta_deg (Red river bank)
    se_steps = 6
    a_se_start = 90.0
    a_se_end = 45.0 + delta_deg
    for i in range(se_steps + 1):
        ang = math.radians(a_se_start + (a_se_end - a_se_start) * (i / float(se_steps)))
        poly.append((CORNER_ARC_CENTER + TERRAIN_R_ARC * math.cos(ang),
                     CORNER_ARC_CENTER + TERRAIN_R_ARC * math.sin(ang)))

    # River bank walking SE -> NW along authoritative RIVER_BANK_UV
    for (u, v) in reversed(RIVER_BANK_UV[1:-1]):
        poly.append(uv_to_xy(u, v))

    # NW rounded arc around (-4800, -4800): 225 - delta_deg (Red river bank) -> 180 deg (West tangent)
    nw_steps = 6
    a_nw_start = 225.0 - delta_deg
    a_nw_end = 180.0
    for i in range(nw_steps + 1):
        ang = math.radians(a_nw_start + (a_nw_end - a_nw_start) * (i / float(nw_steps)))
        poly.append((-CORNER_ARC_CENTER + TERRAIN_R_ARC * math.cos(ang),
                     -CORNER_ARC_CENTER + TERRAIN_R_ARC * math.sin(ang)))

    return ensure_ccw(poly)


def river_contour_polygon_xy(u_end=7850.0, v_wide=1230.0, v_narrow=670.0):
    """Contoured river polygon in world XY staying strictly inside the NW/SE curved corner road decks."""
    # (u, half_width_v) symmetric profile from NW (-u_end) to SE (+u_end)
    profile = [
        (-u_end, v_narrow),
        (-7150.0, v_narrow),
        (-7050.0, v_wide),
        (7050.0, v_wide),
        (7150.0, v_narrow),
        (u_end, v_narrow),
    ]
    pts = []
    # SW side (+v) NW -> SE
    for u, v in profile:
        pts.append(uv_to_xy(u, v))
    # NE side (-v) SE -> NW
    for u, v in reversed(profile):
        pts.append(uv_to_xy(u, -v))
    return ensure_ccw(pts)


class K:
    """Minimalist low-poly procedural kit mesh builder."""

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

    def _top_mat(self, part, top_slot, angle=46.0):
        if top_slot is not None:
            part, sel = GSEL.select_mesh_elements_by_normal_angle(part, unreal.Vector(0, 0, 1), float(angle))
            GMAT.set_material_id_for_mesh_selection(part, sel, self.id(top_slot))

    def append(self, part, tf):
        GMAT.enable_material_i_ds(self.m)
        GE.append_mesh(self.m, part, tf)

    def box(self, slot, dx, dy, dz, tf, bev=0.0, center=False, top_slot=None, top_angle=46.0):
        t = tmp()
        GP.append_box(t, O(self.id(slot)), TF(), float(dx), float(dy), float(dz),
                      0, 0, 0, CENTER if center else BASE)
        if bev > 0:
            bevel(t, min(float(bev), dx * 0.24, dy * 0.24, dz * 0.24))
        self._mat(t, slot)
        self._top_mat(t, top_slot, top_angle)
        self.append(t, tf)

    def prism(self, slot, r_bottom, r_top, h, sides, tf, bev=0.0, phase=None, top_slot=None, top_angle=46.0):
        t = tmp()
        yaw_p = (180.0 / sides) if phase is None else phase
        GP.append_cone(t, O(self.id(slot)), TF(yaw=yaw_p),
                       float(r_bottom), max(float(r_top), 0.05), float(h), int(sides), 1, True, BASE)
        if bev > 0 and sides <= 12:
            bevel(t, min(float(bev), h * 0.20, r_bottom * 0.20))
        self._mat(t, slot)
        self._top_mat(t, top_slot, top_angle)
        self.append(t, tf)

    def cyl(self, slot, r, h, tf, steps=20, capped=True, flip=False, top_slot=None, top_angle=46.0):
        t = tmp()
        GP.append_cylinder(t, O(self.id(slot), flip, group=False), TF(),
                           float(r), float(h), int(steps), 0, capped, BASE)
        self._mat(t, slot)
        self._top_mat(t, top_slot, top_angle)
        self.append(t, tf)

    def cone(self, slot, r_bottom, r_top, h, tf, steps=16, capped=True, flip=False):
        t = tmp()
        GP.append_cone(t, O(self.id(slot), flip, group=False), TF(),
                       float(r_bottom), max(float(r_top), 0.05), float(h), int(steps), 1, capped, BASE)
        self._mat(t, slot)
        self.append(t, tf)

    def torus(self, slot, R, r, tf, major=28, minor=6, degrees=360.0, offset=0.0):
        t = tmp()
        ro = unreal.GeometryScriptRevolveOptions()
        ro.revolve_degrees = float(degrees)
        ro.degree_offset = float(offset)
        GP.append_torus(t, O(self.id(slot), group=False), TF(), ro, float(R), float(r), int(major), int(minor), CENTER)
        self._mat(t, slot)
        self.append(t, tf)

    def ring(self, slot, r_in, r_out, thick, tf, steps=28, degrees=360.0, offset=0.0):
        t = tmp()
        ro = unreal.GeometryScriptRevolveOptions()
        ro.revolve_degrees = float(degrees)
        ro.degree_offset = float(offset)
        ro.fill_partial_revolve_endcaps = True
        ro.hard_normals = False
        w = (r_out - r_in) * 0.5
        poly = [
            unreal.Vector2D(-w, 0.0),
            unreal.Vector2D(w, 0.0),
            unreal.Vector2D(w, float(thick)),
            unreal.Vector2D(-w, float(thick)),
        ]
        GP.append_revolve_polygon(t, O(self.id(slot), group=False), TF(), poly, ro, (r_in + r_out) * 0.5, int(steps))
        self._mat(t, slot)
        self.append(t, tf)

    def revolve_profile(self, slot, rz_pts, tf=None, steps=16, degrees=90.0, offset=0.0,
                        top_slot=None, top_angle=48.0, endcaps=True):
        """Revolve a 2D (radius, z) cross-section polygon around local Z with automatic top/chamfer material slot."""
        pts_ccw = ensure_ccw(rz_pts)
        r_min = min(p[0] for p in pts_ccw)
        r_max = max(p[0] for p in pts_ccw)
        r_mid = (r_min + r_max) * 0.5
        poly = [unreal.Vector2D(r - r_mid, z) for (r, z) in pts_ccw]
        ro = unreal.GeometryScriptRevolveOptions()
        ro.revolve_degrees = float(degrees)
        ro.degree_offset = float(offset)
        ro.fill_partial_revolve_endcaps = bool(endcaps)
        ro.hard_normals = False
        t = tmp()
        GP.append_revolve_polygon(t, O(self.id(slot), group=False), TF(), poly, ro, r_mid, int(steps))
        self._mat(t, slot)
        self._top_mat(t, top_slot, top_angle)
        self.append(t, tf if tf is not None else TF())

    def octa(self, slot, rx, rz, tf):
        t = tmp()
        GP.append_cone(t, O(self.id(slot)), TF(yaw=45), float(rx), 0.05, float(rz), 4, 1, True, BASE)
        GP.append_cone(t, O(self.id(slot)), TF(yaw=45, roll=180), float(rx), 0.05, float(rz), 4, 1, True, BASE)
        self._mat(t, slot)
        self.append(t, tf)

    def extrude(self, slot, pts, h, tf, bev=0.0, top_slot=None, top_angle=46.0):
        pts_ccw = ensure_ccw(pts)
        t = tmp()
        GP.append_simple_extrude_polygon(
            t, O(self.id(slot)), TF(),
            [unreal.Vector2D(float(x), float(y)) for x, y in pts_ccw],
            float(h), 0, True, BASE
        )
        if bev > 0:
            bevel(t, bev)
        self._mat(t, slot)
        self._top_mat(t, top_slot, top_angle)
        self.append(t, tf)

    def extrude_xz(self, slot, xz_pts, width, tf=None, bev=0.0, top_slot=None, top_angle=48.0):
        """Extrude a 2D (x, z) side-profile along Y centered on Y=0 (span [-width/2, +width/2])."""
        pts_ccw = ensure_ccw(xz_pts)
        t = tmp()
        GP.append_simple_extrude_polygon(
            t, O(self.id(slot)), TF(),
            [unreal.Vector2D(float(x), float(z)) for x, z in pts_ccw],
            float(width), 0, True, BASE
        )
        if bev > 0:
            bevel(t, bev)
        self._mat(t, slot)
        # Rotate (x, z, extrude_depth) -> world (x, y in [-w/2, +w/2], z) before applying optional tf
        t2 = tmp()
        GMAT.enable_material_i_ds(t2)
        GE.append_mesh(t2, t, TF(y=float(width) * 0.5, roll=-90.0))
        self._top_mat(t2, top_slot, top_angle)
        self.append(t2, tf if tf is not None else TF())

    def rect(self, slot, dx, dy, tf):
        t = tmp()
        GP.append_rectangle_xy(t, O(self.id(slot), group=False), TF(), float(dx), float(dy), 0, 0)
        self._mat(t, slot)
        self.append(t, tf)

    def ramp_wedge(self, deck_slot, wall_slot, cap_slot, length, width, height,
                   center_trace_slot=None, trace_width=22.0):
        """Minimalist chamfered obsidian walkable ramp descending from local X=0 (Z=height) to X=length (Z=0)."""
        # Solid wedge with 55 cm back overlap and 26 cm bottom skirt below Z=0 for airtight NavMesh seams
        prof = [
            (-55.0, -26.0),
            (length + 28.0, -26.0),
            (length + 28.0, 1.0),
            (length, 1.5),
            (0.0, height),
            (-55.0, height),
        ]
        self.extrude_xz(wall_slot, prof, width, top_slot=deck_slot, top_angle=35.0)

        # Clean low chamfered obsidian side curbs along exact ramp slope (no garish neon rails)
        slope_len = math.hypot(length, height)
        pitch = -math.degrees(math.atan2(height, length))
        mid_x = length * 0.5
        mid_z = height * 0.5
        for sy in (-1, 1):
            ry = sy * (width * 0.5 - 15.0)
            self.box(wall_slot, slope_len, 28.0, 22.0,
                     TF(x=mid_x, y=ry, z=mid_z + 8.0, pitch=pitch),
                     bev=3.5, center=True, top_slot=cap_slot, top_angle=48.0)

        # Optional razor-thin glowing center circuit trace along the ramp (used on Base exit ramps)
        if center_trace_slot is not None:
            self.box(center_trace_slot, slope_len + 36.0, trace_width, 3.0,
                     TF(x=mid_x - 8.0, y=0.0, z=mid_z + 1.6, pitch=pitch),
                     bev=0.0, center=True)


# ==============================================================================
# Material Slot Presets (100% Opaque Minimalist Obsidian MI_KW3L_* defaults)
# ==============================================================================
M3 = MAT3L + '/'

S_LANE_ROAD = ('LaneRoad', M3 + 'MI_KW3L_LaneRoad')
S_JUNGLE_FLOOR = ('JungleFloor', M3 + 'MI_KW3L_JungleFloor')
S_ROCK_WALL = ('RockWall', M3 + 'MI_KW3L_RockWall')
S_ROCK_CAP = ('RockCap', M3 + 'MI_KW3L_RockCap')
S_PERIM_FRAME = ('PerimeterFrame', M3 + 'MI_KW3L_PerimeterFrame')
S_PIT_FLOOR = ('PitFloor', M3 + 'MI_KW3L_PitFloor')
S_RIVER_WATER = ('RiverWater', M3 + 'MI_KW3L_PlasmaCoolant')
S_VOID_GRID = ('VoidGrid', M3 + 'MI_KW3L_VoidGrid')
S_BRUSH_DARK = ('BrushDark', M3 + 'MI_KW3L_BrushDark')

S_TRACE_CYAN = ('Trace', M3 + 'MI_KW3L_TraceCyan')
S_TRACE_SW = ('TraceSW', M3 + 'MI_KW3L_TraceCyan')
S_TRACE_NE = ('TraceNE', M3 + 'MI_KW3L_TraceAmber')
S_TRACE_RIVER = ('Trace', M3 + 'MI_KW3L_TraceRiverTeal')

# Team-swappable base slots (SW Ice-Cyan Obsidian default; NE Warm Amber overrides in m03_build_level.py)
S_BASE_TOP = ('BaseTop', M3 + 'MI_KW3L_Radiant_Deck')
S_BASE_BODY = ('BaseBody', M3 + 'MI_KW3L_Radiant_White')
S_BASE_TRIM = ('BaseTrim', M3 + 'MI_KW3L_Radiant_Gold')
S_BASE_GLOW = ('BaseGlow', M3 + 'MI_KW3L_Radiant_Glow')
S_BASE_TEAM = ('BaseTeam', M3 + 'MI_KW3L_Radiant_TeamGlow')

BUILDERS = {}


def builder(name, slots, collision=None):
    """Register a WebGPU-optimized low-poly static mesh builder (always nanite=False)."""
    def deco(fn):
        BUILDERS[name] = (fn, slots, False, collision)
        return fn
    return deco


# ==============================================================================
# 1. TERRAIN, RIVER, BRIDGES & WALKABLE RAMPS
# ==============================================================================

@builder('SM_KW3L_TerrainHalf', [S_JUNGLE_FLOOR, S_ROCK_WALL, S_ROCK_CAP], collision='complex')
def b_terrain_half(k):
    """SW half-arena Z=0 terrain slab with rounded NW/SE diorama corners and carved river/boss-pit banks.

    Pivot: world (0, 0, 0). Rotate yaw=180 for exact NE half-slab.
    Top surface strictly at Z=0.0, bottom slab apron at Z=-260.0.
    """
    poly = terrain_half_polygon_rounded()
    k.extrude('RockWall', poly, 260.0, TF(z=-260.0), bev=0.0, top_slot='JungleFloor', top_angle=8.0)

    # Crisp chamfered matte stone riverbank lip coping along non-ramp river stretches (no neon bars)
    bank = RIVER_BANK_UV[1:-1]
    for (u1, v1), (u2, v2) in zip(bank[:-1], bank[1:]):
        if v1 in (1100.0, 1120.0) and v2 in (1100.0, 1120.0):
            continue  # open ramp entrance lip
        x1, y1 = uv_to_xy(u1, v1)
        x2, y2 = uv_to_xy(u2, v2)
        dx, dy = x2 - x1, y2 - y1
        ln = math.hypot(dx, dy)
        if ln < 20.0:
            continue
        yaw = math.degrees(math.atan2(dy, dx))
        k.box('RockWall', ln, 26.0, 16.0,
              TF(x=(x1 + x2) * 0.5, y=(y1 + y2) * 0.5, z=-12.0, yaw=yaw),
              bev=3.0, top_slot='RockCap', top_angle=48.0)


@builder('SM_KW3L_RiverWater', [S_RIVER_WATER], collision=None)
def b_river_water(k):
    """Opaque continuous shallow Dota 2 river water surface at Z_WATER=-66.0 (12 cm ankle-deep over Z_RIVER=-78.0!).

    Pivot: world (0, 0, 0). Visual water sheet (collision=None; SM_KW3L_RiverBed provides walkable Z=-78 floor so
    heroes & minions wade ankle-deep directly in the continuous shallow stream with zero translucent overdraw!).
    """
    poly = river_contour_polygon_xy(u_end=7850.0, v_wide=1230.0, v_narrow=670.0)
    k.extrude('RiverWater', poly, 4.0, TF(z=Z_WATER - 4.0), bev=0.0)


@builder('SM_KW3L_RiverBed', [S_ROCK_WALL, S_PIT_FLOOR], collision='complex')
def b_river_bed(k):
    """Walkable shallow Dota 2 riverbed floor at Z_RIVER=-78.0 (12 cm below Z_WATER=-66.0).

    Pivot: world (0, 0, 0). Complex collision provides smooth walkable NavMesh straight through the continuous river!
    """
    poly = river_contour_polygon_xy(u_end=7900.0, v_wide=1240.0, v_narrow=680.0)
    k.extrude('RockWall', poly, abs(Z_RIVER_BED) - abs(Z_RIVER), TF(z=Z_RIVER_BED), bev=0.0,
              top_slot='PitFloor', top_angle=10.0)


@builder('SM_KW3L_MidBridge', [S_LANE_ROAD, S_ROCK_WALL, S_ROCK_CAP, S_TRACE_SW, S_TRACE_NE], collision='complex')
def b_mid_bridge(k):
    """Opaque matte dark-slate Mid-Lane bridge crossing cleanly over the luminous teal river at Z=0.

    Pivot: center (0, 0, 0); place at V(0, 0, 0), yaw=-45.0 (local +X = NE Mid, local +Y = SE River).
    Span: 2320 cm long (X in [-1160, +1160], overlapping 40 cm into both TerrainHalf pockets) x 1160 cm wide.
    NavMesh detail: bridge soffit sits at Z=-86 (94 cm above Z_RIVER=-180, strictly < 144 cm AgentHeight)
    so NO sub-bridge NavMesh layer generates and KW.Lane.Mid.1 (0,0,-180) projects cleanly UP onto Z=0!
    River water still passes visually beneath the dark stone arch while Mid minions march straight across.
    """
    # Solid opaque bridge deck slab (Z=-86..+1.5 -> 94 cm visual water clearance, zero sub-bridge NavMesh!)
    k.box('RockWall', 2320.0, 1160.0, 87.5, TF(z=-86.0), bev=0.0, top_slot='LaneRoad', top_angle=15.0)

    # Solid bank abutments sealing the pocket transitions (X in [-1160..-620] and [+620..+1160], Z=-205..-84)
    for sx in (-890.0, 890.0):
        k.box('RockWall', 540.0, 1150.0, 122.0, TF(x=sx, z=-205.0), bev=0.0)

    # Sleek chamfered obsidian bridge parapets along river-facing edges (Y=+-552)
    for sy in (-552.0, 552.0):
        # Main span parapet over open river
        k.box('RockWall', 1420.0, 54.0, 46.0, TF(y=sy, z=-10.0),
              bev=6.0, top_slot='RockCap', top_angle=48.0)
        # Tapered approach curbs onto the banks
        for sx in (-920.0, 920.0):
            k.box('RockWall', 440.0, 42.0, 22.0, TF(x=sx, y=sy, z=-2.0),
                  bev=3.5, top_slot='RockCap', top_angle=48.0)
        # Architectural chamfered end bolsters marking the bridge abutments
        for sx in (-680.0, 680.0):
            k.box('RockWall', 110.0, 78.0, 56.0, TF(x=sx, y=sy, z=-10.0),
                  bev=6.0, top_slot='RockCap', top_angle=48.0)

    # Razor-thin split glowing center lane trace: Ice-Cyan (SW, X<0) meets Warm Amber (NE, X>0) at center
    k.box('TraceSW', 1160.0, 22.0, 2.0, TF(x=-580.0, z=1.5), bev=0.0)
    k.box('TraceNE', 1160.0, 22.0, 2.0, TF(x=580.0, z=1.5), bev=0.0)


@builder('SM_KW3L_CornerBridge',
         [S_LANE_ROAD, S_JUNGLE_FLOOR, S_ROCK_WALL, S_ROCK_CAP, S_TRACE_SW, S_TRACE_NE],
         collision='complex')
def b_corner_bridge(k):
    """Opaque 90-degree curved Top/Bot corner highway deck matching the rounded NW & SE diorama perimeter.

    Pivot: arc center (0, 0, 0)!
      - NW (Top-Left) corner: place at V(-4800, -4800, 0), yaw=0.0 (sweeps 180->270 deg).
        180->225 = West approach (TraceSW=Cyan), 225->270 = North leg (TraceNE=Amber).
      - SE (Bottom-Right) corner: place at V(+4800, +4800, 0), yaw=180.0 (sweeps 0->90 deg).
        Swap TraceSW/TraceNE overrides on SE instance so East=Amber, South=Cyan!
    Curve tangency: straight roads at x=-6200 & y=-6200 align C1-tangentially at R=1400 cm (Z=+1.5).
    KW.Lane.Top.2 (-6200,-6200) sits at R=1980 cm squarely on the walkable LaneRoad deck [830..2080].
    """
    # Main curved matte slate road highway (R=830..2080, Z=-260..+1.5 -> cleanly caps the river end!)
    road_prof = [
        (830.0, -260.0),
        (2080.0, -260.0),
        (2080.0, 1.5),
        (830.0, 1.5),
    ]
    k.revolve_profile('RockWall', road_prof, steps=18, degrees=90.0, offset=180.0,
                      top_slot='LaneRoad', top_angle=15.0)

    # Outer paved shoulder apron sealing cleanly to inner curved perimeter wall (R=2075..2795, Z=-260..+0.8)
    apron_prof = [
        (2075.0, -260.0),
        (2795.0, -260.0),
        (2795.0, 0.8),
        (2075.0, 0.8),
    ]
    k.revolve_profile('RockWall', apron_prof, steps=18, degrees=90.0, offset=180.0,
                      top_slot='JungleFloor', top_angle=15.0)

    # Crisp low chamfered inner road curb overlooking the river bend (R=830..872, Z=1.5..20)
    curb_prof = [
        (830.0, 1.5),
        (872.0, 1.5),
        (872.0, 15.0),
        (866.0, 20.0),
        (836.0, 20.0),
        (830.0, 15.0),
    ]
    k.revolve_profile('RockWall', curb_prof, steps=18, degrees=90.0, offset=180.0,
                      top_slot='RockCap', top_angle=48.0)

    # Razor-thin curved center lane trace at exact tangential radius R=1400 cm (width 22 cm, Z=1.5..3.2)
    k.ring('TraceSW', 1389.0, 1411.0, 1.8, TF(z=1.5), steps=12, degrees=45.0, offset=180.0)
    k.ring('TraceNE', 1389.0, 1411.0, 1.8, TF(z=1.5), steps=12, degrees=45.0, offset=225.0)


@builder('SM_KW3L_Ramp_RiverMid', [S_LANE_ROAD, S_ROCK_WALL, S_ROCK_CAP, S_TRACE_CYAN], collision='complex')
def b_ramp_river_mid(k):
    """Wide Dota 2-style stepped stone Mid-lane stairs descending gently from Z=0 into the shallow river (Z=-78).

    Gentle 8.2-deg slope (length 540 cm, width 1120 cm, drop 78 cm). Bottom lip enters right beneath Z_WATER=-66
    so the stairs transition seamlessly into the continuous ankle-deep river!
    """
    drop = abs(Z_RIVER)  # 78.0 cm
    length = 540.0
    width = 1120.0
    # Smooth walkable ramp wedge underneath (butter-smooth NavMesh & foot motion!)
    k.ramp_wedge('LaneRoad', 'RockWall', 'RockCap', length, width, drop,
                 center_trace_slot=None)

    # 8 crisp weathered Dota 2 stone stair treads laid cleanly along the gentle slope
    steps = 8
    step_dx = length / float(steps)
    for i in range(steps):
        sx = (i + 0.5) * step_dx
        sz = drop * (1.0 - (i + 0.5) / float(steps))
        k.box('RockWall', step_dx * 0.94, width - 58.0, 7.5,
              TF(x=sx, y=0.0, z=sz - 2.6), bev=1.2, center=True, top_slot='LaneRoad', top_angle=35.0)

    # Weathered Dota 2 stone shoulder retaining piers framing the top & bottom of the Mid stairs + subtle brazier caps
    for sy in (-1.0, 1.0):
        ry = sy * (width * 0.5 - 12.0)
        k.box('RockWall', 96.0, 82.0, 62.0, TF(x=18.0, y=ry, z=drop - 8.0),
              bev=5.0, top_slot='RockCap', top_angle=48.0)
        # Subtle Dota 2 stair brazier accent atop each top shoulder pier (keeps stone treads 100% clean)
        k.box('Trace', 46.0, 38.0, 4.0, TF(x=18.0, y=ry, z=drop + 54.0), bev=0.0)
        k.box('RockWall', 74.0, 68.0, 38.0, TF(x=length - 45.0, y=ry, z=4.0),
              bev=4.0, top_slot='RockCap', top_angle=48.0)


@builder('SM_KW3L_Ramp_RiverJungle', [S_LANE_ROAD, S_ROCK_WALL, S_ROCK_CAP], collision='complex')
def b_ramp_river_jungle(k):
    """Gentle Dota 2 jungle-to-river ramp descending Z=0 -> Z_RIVER (-78) over 500 cm (width 580 cm)."""
    drop = abs(Z_RIVER)  # 78.0 cm
    length = 500.0
    width = 580.0
    k.ramp_wedge('LaneRoad', 'RockWall', 'RockCap', length, width, drop)
    steps = 6
    step_dx = length / float(steps)
    for i in range(steps):
        sx = (i + 0.5) * step_dx
        sz = drop * (1.0 - (i + 0.5) / float(steps))
        k.box('LaneRoad', step_dx * 0.90, width - 52.0, 4.5,
              TF(x=sx, y=0.0, z=sz - 1.8), bev=1.0, center=True)


@builder('SM_KW3L_Ramp_Base', [S_BASE_TOP, S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW], collision='complex')
def b_ramp_base(k):
    """Stepped obsidian Citadel base entry ramp descending Z=+120 -> Z=0 over 540 cm (width 1060 cm)
    with a crisp glowing center lane exit trace."""
    k.ramp_wedge('BaseTop', 'BaseBody', 'BaseTrim', 540.0, 1060.0, 120.0,
                 center_trace_slot='BaseGlow', trace_width=24.0)


@builder('SM_KW3L_Ramp_Cliff', [S_ROCK_CAP, S_ROCK_WALL], collision='complex')
def b_ramp_cliff(k):
    """Minimalist matte obsidian high-ground jungle plateau ramp descending Z=+220 -> Z=0 over 640 cm (width 500 cm)."""
    k.ramp_wedge('RockCap', 'RockWall', 'RockCap', 640.0, 500.0, 220.0)


@builder('SM_KW3L_BaseDeck', [S_BASE_TOP, S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW, S_BASE_TEAM], collision='complex')
def b_base_deck(k):
    """Minimalist stepped obsidian Base Citadel platform (Z=-14..+120) with chamfered rim and recessed radial
    circuit inlays matching the SW Ice-Cyan and NE Warm Amber bases in the reference diorama.

    Pivot: centroid of BASE_DECK_POLY_RED (-5220, +5220). Place SW at V(-5220, +5220, 0) yaw=0,
    NE at V(+5220, -5220, 0) yaw=180 with DIRE_MATS override.
    """
    pts, (cx, cy) = poly_centered(BASE_DECK_POLY_RED)

    # Main beveled obsidian platform slab (Z=-14..+120, flat walkable top strictly at Z=+120)
    k.extrude('BaseBody', pts, 134.0, TF(z=-14.0), bev=7.0, top_slot='BaseTop', top_angle=25.0)

    # Crisp stepped outer chamfer trim ledge around the lower base perimeter (Z=-14..+46)
    plinth_pts = outset_poly(pts, 28.0)
    k.extrude('BaseBody', plinth_pts, 60.0, TF(z=-14.0), bev=4.0, top_slot='BaseTrim', top_angle=45.0)

    # Local coordinates of key landmarks relative to centroid (-5220, +5220)
    core_x, core_y = -5600.0 - cx, 5600.0 - cy       # (-380, +380)
    fnt_x, fnt_y = -6600.0 - cx, 6600.0 - cy         # (-1380, +1380)
    exits = [
        (-6100.0 - cx, 3500.0 - cy),                 # Top exit (-880, -1720)
        (-4100.0 - cx, 4100.0 - cy),                 # Mid exit (+1120, -1120)
        (-3500.0 - cx, 6100.0 - cy),                 # Bot exit (+1720, +880)
    ]

    # Stepped chamfered corner Fountain terrace dais (Z=120..128, well within AgentMaxStepHeight)
    k.prism('BaseTrim', 490.0, 460.0, 8.0, 8, TF(x=fnt_x, y=fnt_y, z=120.0), bev=1.5)
    k.ring('BaseGlow', 356.0, 390.0, 2.4, TF(x=fnt_x, y=fnt_y, z=128.0), steps=24)

    # Concentric glowing radial circuit arcs radiating outward from the Core toward the 3 lane exits
    # Facing NE (-45 deg): widened to 28-32 cm so SW Ice-Cyan / NE Warm Amber circuits read crisply from overhead!
    k.ring('BaseGlow', 620.0, 652.0, 2.6, TF(x=core_x, y=core_y, z=120.0), steps=20, degrees=130.0, offset=-110.0)
    k.ring('BaseGlow', 1136.0, 1168.0, 2.6, TF(x=core_x, y=core_y, z=120.0), steps=24, degrees=116.0, offset=-103.0)
    k.ring('BaseTeam', 1592.0, 1618.0, 2.4, TF(x=core_x, y=core_y, z=120.0), steps=24, degrees=102.0, offset=-96.0)

    # Three radial glowing lane-exit circuit traces shooting straight from Core to Top / Mid / Bot ramps
    for ex, ey in exits:
        dx, dy = ex - core_x, ey - core_y
        ln = math.hypot(dx, dy)
        yaw = math.degrees(math.atan2(dy, dx))
        # Start just outside core pedestal (r=420) and run right to ramp lip
        t0 = 420.0 / ln
        sx, sy = core_x + dx * t0, core_y + dy * t0
        seg_len = ln - 420.0
        k.box('BaseGlow', seg_len, 30.0, 2.6,
              TF(x=(sx + ex) * 0.5, y=(sy + ey) * 0.5, z=120.0, yaw=yaw), bev=0.0)
        # Crisp glowing circuit junction nodes where radial lane traces cross the concentric arcs
        for r_node in (636.0, 1152.0):
            if r_node < ln - 80.0:
                nx, ny = core_x + dx * (r_node / ln), core_y + dy * (r_node / ln)
                k.cyl('BaseTeam', 44.0, 2.8, TF(x=nx, y=ny, z=120.0), steps=12)

    # Subtle circuit trace linking Fountain alcove -> Core
    dx_f, dy_f = core_x - fnt_x, core_y - fnt_y
    ln_f = math.hypot(dx_f, dy_f)
    k.box('BaseGlow', ln_f - 780.0, 26.0, 2.6,
          TF(x=(core_x + fnt_x) * 0.5, y=(core_y + fnt_y) * 0.5, z=120.0, yaw=-45.0), bev=0.0)

    # Crisp recessed glowing perimeter inlay inset 110 cm along the 3 interior courtyard edges
    inlay_segs = [
        ((-7080.0 - cx, 3620.0 - cy), (-4740.0 - cx, 3620.0 - cy)),   # North courtyard edge
        ((-4740.0 - cx, 3620.0 - cy), (-3620.0 - cx, 4740.0 - cy)),   # Diagonal mid courtyard edge
        ((-3620.0 - cx, 4740.0 - cy), (-3620.0 - cx, 7080.0 - cy)),   # East courtyard edge
    ]
    for (x1, y1), (x2, y2) in inlay_segs:
        dx, dy = x2 - x1, y2 - y1
        ln = math.hypot(dx, dy)
        yaw = math.degrees(math.atan2(dy, dx))
        k.box('BaseGlow', ln, 22.0, 2.4,
              TF(x=(x1 + x2) * 0.5, y=(y1 + y2) * 0.5, z=120.0, yaw=yaw), bev=0.0)


# ==============================================================================
# 2. SIGNATURE DIORAMA ARCHITECTURE: PERIMETER, CLIFFS, ROCK WALLS
# ==============================================================================

@builder('SM_KW3L_PerimeterWall', [S_PERIM_FRAME, S_ROCK_CAP, S_ROCK_WALL], collision='box')
def b_perimeter_wall(k):
    """Straight chamfered obsidian diorama border parapet + solid table plinth skirt.

    Pivot: center at Z=0. Length 800 cm (X in [-400, +400]), thickness 200 cm (Y in [-100, +100]),
    plinth base 280 cm wide (Y in [-140, +140]), height Z=-280..+220 cm.
    """
    # Deep sculpted dark diorama side apron dropping to blueprint void table (Z=-280..+6)
    k.box('RockWall', 800.0, 280.0, 286.0, TF(z=-280.0), bev=0.0, top_slot='RockCap', top_angle=48.0)
    # Main stepped gunmetal parapet body (Z=0..+186)
    k.box('PerimeterFrame', 800.0, 204.0, 186.0, TF(z=0.0), bev=4.0)
    # Crisp chamfered top coping cap (Z=180..+220)
    k.box('PerimeterFrame', 800.0, 232.0, 40.0, TF(z=180.0), bev=7.0, top_slot='RockCap', top_angle=48.0)
    # Two subtle rhythmic architectural pilaster joints matching the reference diorama border cadence
    for sx in (-265.0, 265.0):
        k.box('PerimeterFrame', 64.0, 242.0, 206.0, TF(x=sx, z=0.0), bev=4.0, top_slot='RockCap', top_angle=48.0)


@builder('SM_KW3L_PerimeterCorner', [S_PERIM_FRAME, S_ROCK_CAP, S_ROCK_WALL], collision='complex')
def b_perimeter_corner(k):
    """Smooth 90-degree rounded chamfered obsidian corner parapet for NW (Top-Left) and SE (Bottom-Right).

    Pivot: arc center (0, 0, 0)!
      - NW corner: place at V(-4800, -4800, 0), yaw=0.0 (connects X=-7680 tangent at 180 deg to Y=-7680 at 270 deg).
      - SE corner: place at V(+4800, +4800, 0), yaw=180.0 (connects X=+7680 at 0 deg to Y=+7680 at 90 deg).
    Radii: R_in=2780 (800 cm clear of KW.Lane.Top.2/Bot.2), R_mid=2880, R_out=2980, R_plinth=3020. Z=-280..+220 cm.
    """
    # Deep diorama side plinth skirt (Z=-280..+6)
    plinth_prof = [
        (CORNER_R_MID - 140.0, -280.0),
        (CORNER_R_PLINTH, -280.0),
        (CORNER_R_PLINTH, -4.0),
        (CORNER_R_PLINTH - 10.0, 6.0),
        (CORNER_R_MID - 130.0, 6.0),
        (CORNER_R_MID - 140.0, -4.0),
    ]
    k.revolve_profile('RockWall', plinth_prof, steps=20, degrees=90.0, offset=180.0,
                      top_slot='RockCap', top_angle=48.0)

    # Stepped parapet wall + chamfered top coping in one clean continuous profile (Z=0..+220)
    wall_prof = [
        (CORNER_R_IN, 0.0),
        (CORNER_R_OUT, 0.0),
        (CORNER_R_OUT, 182.0),
        (CORNER_R_OUT + 16.0, 182.0),
        (CORNER_R_OUT + 16.0, 212.0),
        (CORNER_R_OUT + 8.0, 220.0),
        (CORNER_R_IN - 8.0, 220.0),
        (CORNER_R_IN - 16.0, 212.0),
        (CORNER_R_IN - 16.0, 182.0),
        (CORNER_R_IN, 182.0),
    ]
    k.revolve_profile('PerimeterFrame', wall_prof, steps=20, degrees=90.0, offset=180.0,
                      top_slot='RockCap', top_angle=48.0)

    # 3 subtle radial pilaster piers along the curved parapet (198, 225, 252 deg)
    for ang in (198.0, 225.0, 252.0):
        px, py, _ = polar(CORNER_R_MID, ang)
        k.box('PerimeterFrame', 242.0, 64.0, 206.0, TF(x=px, y=py, z=0.0, yaw=ang),
              bev=4.0, top_slot='RockCap', top_angle=48.0)


@builder('SM_KW3L_BaseWall', [S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW], collision='box')
def b_base_wall(k):
    """Minimalist stepped obsidian Base fortress wall with subtle recessed glow channel & bollard nodes.

    Pivot: bottom center (0, 0, 0). Size: 800 cm long (X in [-400,+400]) x 170 cm thick x 240 cm tall.
    Use RADIANT_MATS (SW Ice-Cyan) or DIRE_MATS (NE Warm Amber) overrides.
    """
    k.box('BaseBody', 800.0, 170.0, 195.0, TF(), bev=4.0)
    k.box('BaseTrim', 800.0, 192.0, 42.0, TF(z=192.0), bev=6.0)
    # Subtle razor-thin horizontal base accent line tucked beneath the coping
    k.box('BaseGlow', 750.0, 178.0, 10.0, TF(z=176.0), bev=0.0)
    # Two clean fortress end bollards with minimal glowing beacon caps
    for sx in (-340.0, 340.0):
        k.box('BaseTrim', 105.0, 205.0, 240.0, TF(x=sx), bev=5.0)
        k.box('BaseGlow', 42.0, 42.0, 18.0, TF(x=sx, z=240.0), bev=1.5)


@builder('SM_KW3L_BaseCornerFort', [S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW, S_ROCK_WALL], collision='box')
def b_base_corner_fort(k):
    """Beveled octagonal obsidian corner bastion for SW (-7680,+7680, yaw=0) and NE (+7680,-7680, yaw=180)
    matching the iconic stepped corner turrets with glowing corner nodes in the reference diorama.

    Pivot: corner intersection at Z=0. Footprint ~920 x 920 cm, Z=-280..+268 cm.
    """
    # Deep corner diorama plinth (Z=-280..+10)
    k.prism('RockWall', 520.0, 495.0, 290.0, 8, TF(z=-280.0), bev=4.0)
    # Stepped beveled octagonal fortress bastion body (Z=0..+250)
    k.prism('BaseBody', 465.0, 435.0, 215.0, 8, TF(z=0.0), bev=6.0)
    k.prism('BaseTrim', 410.0, 380.0, 40.0, 8, TF(z=212.0), bev=5.0)
    k.ring('BaseGlow', 295.0, 325.0, 6.0, TF(z=252.0), steps=8)
    # Two flanking corner beacon piers (along +X and -Y for SW; mirrored to -X and +Y for NE)
    for px, py in ((440.0, 0.0), (0.0, -440.0)):
        k.box('BaseTrim', 140.0, 140.0, 245.0, TF(x=px, y=py, z=0.0), bev=5.0)
        k.box('BaseGlow', 58.0, 58.0, 22.0, TF(x=px, y=py, z=245.0), bev=2.0)


def _build_terraced_plateau(k, poly):
    """Build a 2-tier sculpted matte obsidian jungle plateau (top strictly flat at Z=+220)."""
    pts, _ = poly_centered(poly)
    # Lower outward-stepped obsidian rock terrace skirt (Z=-20..+92, +34 cm step)
    skirt = outset_poly(pts, 34.0)
    k.extrude('RockWall', skirt, 112.0, TF(z=-20.0), bev=7.0, top_slot='RockCap', top_angle=48.0)
    # Upper main cliff plateau (Z=+85..+220, exact authoritative footprint, crisp chamfered top edge)
    k.extrude('RockWall', pts, 135.0, TF(z=85.0), bev=8.0, top_slot='RockCap', top_angle=46.0)


@builder('SM_KW3L_Plateau_Inner', [S_ROCK_WALL, S_ROCK_CAP], collision='complex')
def b_plateau_inner(k):
    """Terraced matte obsidian Inner Jungle Plateau (Z=+220, centered at PLATEAU_INNER_RED centroid)."""
    _build_terraced_plateau(k, PLATEAU_INNER_RED)


@builder('SM_KW3L_Plateau_Outer', [S_ROCK_WALL, S_ROCK_CAP], collision='complex')
def b_plateau_outer(k):
    """Terraced matte obsidian Outer Jungle Plateau (Z=+220, centered at PLATEAU_OUTER_RED centroid)."""
    _build_terraced_plateau(k, PLATEAU_OUTER_RED)


@builder('SM_KW3L_Plateau_Lookout', [S_ROCK_WALL, S_ROCK_CAP], collision='complex')
def b_plateau_lookout(k):
    """Terraced matte obsidian Lookout Jungle Plateau (Z=+220, centered at PLATEAU_LOOKOUT_RED centroid)."""
    _build_terraced_plateau(k, PLATEAU_LOOKOUT_RED)


@builder('SM_KW3L_RockWall_Straight', [S_ROCK_WALL, S_ROCK_CAP], collision='box')
def b_rock_wall_straight(k):
    """Modular 2-tier terraced chamfered obsidian jungle labyrinth wall (straight).

    Pivot: bottom center (0, 0, 0). Bounds: X in [-400, +400] (800 cm), Y in [-130, +130] (260 cm), Z in [-15, +230].
    """
    # Lower broader stone terrace plinth (Z=-15..+98)
    k.box('RockWall', 800.0, 260.0, 113.0, TF(z=-15.0), bev=9.0, top_slot='RockCap', top_angle=48.0)
    # Upper chamfered main stone ridge (Z=+90..+230)
    k.box('RockWall', 768.0, 182.0, 140.0, TF(z=90.0), bev=10.0, top_slot='RockCap', top_angle=48.0)
    # Subtle stepped architectural stone shoulder to break silhouette monotony
    k.box('RockWall', 310.0, 215.0, 165.0, TF(x=-185.0, y=18.0, z=-15.0), bev=8.0, top_slot='RockCap', top_angle=48.0)


@builder('SM_KW3L_RockWall_Curve', [S_ROCK_WALL, S_ROCK_CAP], collision='complex')
def b_rock_wall_curve(k):
    """Modular 90-degree curved 2-tier terraced chamfered obsidian jungle wall.

    Pivot: arc center (0, 0, 0)! Sweeps 0..90 deg (+X -> +Y).
    Radii: base plinth R=480..720 cm (240 cm thick), upper crest R=515..685 cm (170 cm thick), Z=-15..+230 cm.
    """
    prof = [
        (480.0, -15.0),
        (720.0, -15.0),
        (720.0, 86.0),
        (710.0, 96.0),
        (685.0, 96.0),
        (685.0, 218.0),
        (673.0, 230.0),
        (527.0, 230.0),
        (515.0, 218.0),
        (515.0, 96.0),
        (490.0, 96.0),
        (480.0, 86.0),
    ]
    k.revolve_profile('RockWall', prof, steps=12, degrees=90.0, offset=0.0,
                      top_slot='RockCap', top_angle=48.0)


@builder('SM_KW3L_RockBlock', [S_ROCK_WALL, S_ROCK_CAP], collision='box')
def b_rock_block(k):
    """Compact faceted 3-step obsidian rock outcrop / wall endcap pillar.

    Pivot: bottom center (0, 0, 0). Bounds: X in [-170, +170] (340 cm), Y in [-140, +140] (280 cm), Z in [-15, +210].
    """
    k.box('RockWall', 330.0, 250.0, 125.0, TF(z=-15.0), bev=9.0, top_slot='RockCap', top_angle=48.0)
    k.box('RockWall', 255.0, 200.0, 130.0, TF(x=-18.0, y=-10.0, z=80.0), bev=10.0, top_slot='RockCap', top_angle=48.0)
    k.box('RockWall', 195.0, 275.0, 85.0, TF(x=55.0, y=5.0, z=-15.0), bev=8.0, top_slot='RockCap', top_angle=48.0)


# ==============================================================================
# 3. ICONIC LANDMARKS: NW AMPHITHEATER PIT, SE DRAGON PIT, JUNGLE CAMP RING
# ==============================================================================

@builder('SM_KW3L_BossPit_North', [S_ROCK_WALL, S_ROCK_CAP, S_PIT_FLOOR, S_TRACE_RIVER], collision='complex')
def b_boss_pit_north(k):
    """Iconic 3-tier semicircular Obsidian Amphitheater Boss Pit (NW NorthTitan at Z=-180).

    Pivot: arena center at floor Z=0. Local +X = wide open 116-deg river entrance (opening width ~920 cm).
    Outer radius: 805 cm (fits cleanly inside the 800 cm basin), inner floor radius: 540 cm, max height: 285 cm.
    Collision='complex': open center floor (Z=+3) is 100% walkable; 90 cm stone tier risers naturally block walls!
    """
    # Dry recessed stone/earth arena floor (+15 cm above Z_RIVER=-78 -> Z=-63, +3 cm dry above shallow water!)
    k.cyl('PitFloor', 555.0, 15.0, TF(z=0.0), steps=28)
    # Subtle glowing teal-cyan emblem ring + minimalist inner crescent glyph on pit floor
    k.ring('Trace', 310.0, 332.0, 2.0, TF(z=15.0), steps=28)
    k.ring('Trace', 165.0, 182.0, 2.0, TF(z=15.0), steps=20, degrees=220.0, offset=70.0)
    k.box('Trace', 175.0, 16.0, 2.0, TF(x=90.0, z=15.0), bev=0.0)

    # 3 Stepped Semicircular Amphitheater Stone Tiers (offset=58, degrees=244 -> -58..+58 around +X WIDE OPEN!)
    tier_prof = [
        (540.0, -10.0),
        (805.0, -10.0),
        (805.0, 275.0),
        (795.0, 285.0),
        (720.0, 285.0),
        (710.0, 275.0),
        (710.0, 185.0),
        (630.0, 185.0),
        (620.0, 175.0),
        (620.0, 90.0),
        (550.0, 90.0),
        (540.0, 80.0),
    ]
    k.revolve_profile('RockWall', tier_prof, steps=22, degrees=244.0, offset=58.0,
                      top_slot='RockCap', top_angle=48.0)

    # 7 Stepped outer-rim amphitheater divider piers (keeps all 3 concentric stone seating tiers cleanly readable!)
    for ang in (76.0, 110.0, 145.0, 180.0, 215.0, 250.0, 284.0):
        # Outer crown buttress pier
        rx, ry, _ = polar(762.0, ang)
        k.box('RockWall', 102.0, 34.0, 294.0, TF(x=rx, y=ry, z=-4.0, yaw=ang),
              bev=4.0, top_slot='RockCap', top_angle=48.0)
        # Subtle mid-tier step rib matching Tier 2 height
        mx, my, _ = polar(668.0, ang)
        k.box('RockWall', 90.0, 26.0, 194.0, TF(x=mx, y=my, z=-4.0, yaw=ang),
              bev=3.0, top_slot='RockCap', top_angle=48.0)

    # Stepped chamfered entrance jamb piers flanking the wide +X river mouth (+-58 deg)
    for ang in (-58.0, 58.0):
        jx, jy, _ = polar(670.0, ang)
        k.box('RockWall', 275.0, 95.0, 225.0, TF(x=jx, y=jy, z=-6.0, yaw=ang),
              bev=6.0, top_slot='RockCap', top_angle=48.0)


@builder('SM_KW3L_BossPit_South', [S_ROCK_WALL, S_ROCK_CAP, S_PIT_FLOOR, S_TRACE_RIVER], collision='complex')
def b_boss_pit_south(k):
    """Iconic curved Obsidian Alcove with sculpted overhanging Low-Poly Stone Dragon-Head Crest (SE SouthWarlord).

    Pivot: arena center at floor Z=0. Local +X = wide open 124-deg river entrance (opening width ~960 cm).
    Outer radius: 770 cm, inner floor radius: 540 cm, alcove rim height: 265 cm, dragon crest peak: 565 cm.
    Headroom beneath overhanging dragon head/jaw over pit floor is >= 315 cm (> 2x AgentHeight -> 100% walkable!).
    """
    # Dry recessed stone/earth arena floor (+15 cm above Z_RIVER=-78 -> Z=-63, +3 cm dry above shallow water!)
    k.cyl('PitFloor', 555.0, 15.0, TF(z=0.0), steps=28)
    # Subtle glowing floor rune rings
    k.ring('Trace', 325.0, 348.0, 2.0, TF(z=15.0), steps=28)
    k.ring('Trace', 175.0, 192.0, 2.0, TF(z=15.0), steps=20)

    # 2-Tier Sculpted Curved Obsidian Alcove Wall (offset=62, degrees=236 -> -62..+62 around +X WIDE OPEN!)
    alcove_prof = [
        (540.0, -10.0),
        (770.0, -10.0),
        (770.0, 253.0),
        (758.0, 265.0),
        (632.0, 265.0),
        (620.0, 253.0),
        (620.0, 142.0),
        (552.0, 142.0),
        (540.0, 130.0),
    ]
    k.revolve_profile('RockWall', alcove_prof, steps=20, degrees=236.0, offset=62.0,
                      top_slot='RockCap', top_angle=48.0)

    # 5 Angular rock-scale dorsal crest fins sweeping along the rear curved rim
    for ang in (122.0, 148.0, 180.0, 212.0, 238.0):
        fx, fy, _ = polar(705.0, ang)
        h_fin = 95.0 if ang == 180.0 else (72.0 if abs(ang - 180.0) < 40.0 else 52.0)
        k.prism('RockWall', 58.0, 14.0, h_fin, 4, TF(x=fx, y=fy, z=255.0, yaw=ang),
                bev=3.0, top_slot='RockCap', top_angle=52.0)

    # Sculpted entrance promontories flanking the wide +X river mouth (+-62 deg)
    for ang in (-62.0, 62.0):
        jx, jy, _ = polar(655.0, ang)
        k.box('RockWall', 240.0, 96.0, 210.0, TF(x=jx, y=jy, z=-6.0, yaw=ang),
              bev=6.0, top_slot='RockCap', top_angle=48.0)

    # --- Sculpted Minimalist Low-Poly Obsidian Dragon-Head Crest overhanging +X river mouth ---
    # 1. Arched stone neck rising solidly from rear alcove wall (X=-750..-320, Z=130..460)
    neck_prof = [
        (-750.0, 130.0), (-560.0, 130.0),
        (-520.0, 265.0), (-420.0, 355.0),
        (-320.0, 385.0), (-330.0, 460.0),
        (-475.0, 455.0), (-615.0, 355.0),
        (-730.0, 245.0),
    ]
    k.extrude_xz('RockWall', neck_prof, 185.0, bev=6.0, top_slot='RockCap', top_angle=50.0)

    # 2. Chiseled angular Dragon Skull & brow cheeks (X=-395..-25, Z=368..488; bold top-down silhouette!)
    skull_prof = [
        (-375.0, 375.0), (-175.0, 368.0),
        (-25.0,  382.0), (-45.0,  432.0),
        (-135.0, 438.0), (-230.0, 478.0),
        (-360.0, 488.0), (-400.0, 432.0),
    ]
    k.extrude_xz('RockWall', skull_prof, 192.0, bev=6.0, top_slot='RockCap', top_angle=50.0)

    # 3. Raised narrow angular snout prow & brow crest ridge (gives razor-sharp top-down dragon silhouette!)
    snout_ridge = [
        (-335.0, 422.0), (-65.0, 394.0),
        (-5.0,   404.0), (-38.0, 446.0),
        (-150.0, 452.0), (-248.0, 496.0),
        (-355.0, 500.0),
    ]
    k.extrude_xz('RockCap', snout_ridge, 112.0, bev=4.0)

    # 4. Sleek angular lower jaw (lowest Z=315 cm -> >= 315 cm clear walking headroom underneath!)
    jaw_prof = [
        (-360.0, 338.0), (-165.0, 315.0),
        (-90.0,  345.0), (-132.0, 362.0),
        (-310.0, 370.0),
    ]
    k.extrude_xz('RockWall', jaw_prof, 134.0, bev=4.0, top_slot='RockCap', top_angle=50.0)

    # 5. Twin swept-back faceted obsidian dragon horns + cheek spikes (dramatic isometric silhouette!)
    for sy in (-1.0, 1.0):
        # Upper sweeping main horn: pitch=+64 tilts +Z backward (-X), yaw=-sy*26 flares tips outward (+-Y)!
        k.prism('RockCap', 42.0, 6.0, 325.0, 4,
                TF(x=-335.0, y=sy * 78.0, z=462.0, yaw=-sy * 26.0, pitch=64.0),
                bev=0.0)
        # Secondary lower cheek flare horn
        k.prism('RockWall', 28.0, 5.0, 185.0, 4,
                TF(x=-330.0, y=sy * 96.0, z=394.0, yaw=-sy * 38.0, pitch=74.0),
                bev=0.0, top_slot='RockCap', top_angle=52.0)
        # Subtle glowing eye slit set under angular brow
        k.box('Trace', 38.0, 14.0, 14.0, TF(x=-240.0, y=sy * 96.0, z=428.0, yaw=sy * -12.0), bev=0.0, center=True)

    # 6. Three angular dorsal neck fin spines along the arched neck
    for nx, nz, fh, fp in ((-445.0, 452.0, 74.0, 26.0), (-545.0, 405.0, 66.0, 38.0), (-640.0, 322.0, 58.0, 48.0)):
        k.prism('RockCap', 36.0, 4.0, fh, 4, TF(x=nx, y=0.0, z=nz, pitch=fp), bev=0.0)


@builder('SM_KW3L_CampRing', [S_ROCK_WALL, S_ROCK_CAP, S_PIT_FLOOR, S_TRACE_CYAN], collision='complex')
def b_camp_ring(k):
    """Recessed circular Jungle Buff Camp Alcove with low-profile stepped C-shaped stone framing wall.

    Pivot: camp center at floor Z=0. Local +X = wide 140-deg walkable opening (~750 cm clear width).
    Inner floor radius: 400 cm, outer wall radius: 565 cm, max wall height: 165 cm.
    Override 'Trace' slot to MI_KW3L_TraceCyan / MI_KW3L_TraceAmber / MI_KW3L_TraceRiverTeal per quadrant.
    """
    # Recessed circular matte obsidian camp pad (flush Z=+2.5)
    k.cyl('PitFloor', 410.0, 2.5, TF(z=0.0), steps=24)
    # Subtle glowing circular camp rune ring
    k.ring('Trace', 248.0, 268.0, 1.8, TF(z=2.5), steps=24)

    # 2-Step C-shaped low obsidian framing wall (offset=70, degrees=220 -> -70..+70 around +X WIDE OPEN!)
    wall_prof = [
        (400.0, -10.0),
        (565.0, -10.0),
        (565.0, 155.0),
        (555.0, 165.0),
        (485.0, 165.0),
        (475.0, 155.0),
        (475.0, 86.0),
        (410.0, 86.0),
        (400.0, 76.0),
    ]
    k.revolve_profile('RockWall', wall_prof, steps=16, degrees=220.0, offset=70.0,
                      top_slot='RockCap', top_angle=48.0)

    # Crisp beveled endcap blocks at +-70 deg
    for ang in (-70.0, 70.0):
        ex, ey, _ = polar(482.0, ang)
        k.box('RockWall', 162.0, 56.0, 145.0, TF(x=ex, y=ey, z=-8.0, yaw=ang),
              bev=5.0, top_slot='RockCap', top_angle=48.0)


# ==============================================================================
# 4. MINIMALIST BASE STRUCTURES & TOWER SOCKET PEDESTAL
# ==============================================================================

@builder('SM_KW3L_CoreSpire', [S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW, S_BASE_TEAM], collision='complex')
def b_core_spire(k):
    """Minimalist stepped concentric dark-obsidian Base Core Pedestal + sleek luminous tapered Crystal Spire.

    Pivot: center at base Z=0. Radius: 430 cm, height: 565 cm.
    SW default = Ice-Cyan Obsidian (RADIANT_MATS); NE override = Warm Amber Obsidian (DIRE_MATS).
    """
    # 3 Concentric stepped chamfered dark-obsidian circular pedestal tiers (Z=0..104)
    k.prism('BaseBody', 430.0, 405.0, 38.0, 12, TF(z=0.0), bev=4.0)
    k.ring('BaseGlow', 345.0, 382.0, 4.0, TF(z=38.0), steps=28)
    k.prism('BaseTrim', 338.0, 315.0, 36.0, 12, TF(z=36.0), bev=3.5)
    k.prism('BaseBody', 250.0, 228.0, 34.0, 12, TF(z=70.0), bev=3.0)
    k.ring('BaseGlow', 180.0, 214.0, 5.0, TF(z=104.0), steps=24)

    # Central obsidian spire base collar + 4 sleek minimalist angled petals framing the glowing crystal
    k.prism('BaseBody', 148.0, 96.0, 108.0, 8, TF(z=102.0), bev=3.0)
    for i in range(4):
        ang = i * 90.0 + 45.0
        px, py, _ = polar(195.0, ang)
        k.box('BaseTrim', 56.0, 46.0, 235.0, TF(x=px, y=py, z=85.0, yaw=ang, pitch=14.0), bev=3.5)
        gx, gy, _ = polar(172.0, ang)
        k.box('BaseGlow', 14.0, 12.0, 185.0, TF(x=gx, y=gy, z=115.0, yaw=ang, pitch=14.0), bev=0.0)

    # Central luminous tapered octagonal spire & bright crown crystal
    k.prism('BaseGlow', 98.0, 24.0, 345.0, 8, TF(z=125.0), bev=0.0)
    k.octa('BaseTeam', 68.0, 105.0, TF(z=475.0))
    # One clean minimalist horizontal energy halo ring
    k.torus('BaseGlow', 195.0, 8.0, TF(z=315.0), major=28, minor=6)


@builder('SM_KW3L_InhibitorPylon', [S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW, S_BASE_TEAM], collision='box')
def b_inhibitor_pylon(k):
    """Sleek minimalist stepped obsidian Inhibitor / Base Spire Pylon with vertical glowing core beam.

    Pivot: center at base Z=0. Radius: 168 cm, height: 430 cm.
    Matches the tall glowing Ice-Cyan & Warm Amber spires lining both bases in the reference image.
    """
    # Concentric stepped circular obsidian socket pad + bright glowing halo ring
    k.prism('BaseBody', 168.0, 152.0, 24.0, 12, TF(z=0.0), bev=3.0)
    k.ring('BaseGlow', 115.0, 144.0, 3.5, TF(z=24.0), steps=24)
    k.prism('BaseTrim', 108.0, 90.0, 32.0, 8, TF(z=22.0), bev=2.5)

    # Tall sleek glowing vertical light column
    k.cone('BaseGlow', 42.0, 18.0, 315.0, TF(z=50.0), steps=12)

    # 4 Slim chamfered dark-obsidian framing fins cradling the glowing core
    for i in range(4):
        ang = i * 90.0 + 45.0
        fx, fy, _ = polar(54.0, ang)
        k.box('BaseBody', 32.0, 18.0, 248.0, TF(x=fx, y=fy, z=50.0, yaw=ang, pitch=3.5), bev=2.0)

    # Subtle obsidian upper collar + bright crown diamond
    k.ring('BaseTrim', 34.0, 58.0, 12.0, TF(z=292.0), steps=12)
    k.octa('BaseTeam', 30.0, 52.0, TF(z=378.0))


@builder('SM_KW3L_TowerPedestal', [S_BASE_BODY, S_BASE_TRIM, S_BASE_GLOW], collision=None)
def b_tower_pedestal(k):
    """Clean stepped circular dark-obsidian Defense Tower Foundation Socket with subtle glowing base ring.

    Pivot: center at base Z=0. Radius: 215 cm, height: 26 cm. Flush beneath all 22 KW.Tower.* markers.
    """
    k.prism('BaseBody', 215.0, 196.0, 15.0, 12, TF(z=0.0), bev=2.5)
    k.ring('BaseGlow', 168.0, 188.0, 3.5, TF(z=15.0), steps=24)
    k.prism('BaseTrim', 162.0, 152.0, 12.0, 12, TF(z=14.0), bev=2.0)
    for a in (0.0, 90.0, 180.0, 270.0):
        lx, ly, _ = polar(196.0, a)
        k.box('BaseBody', 42.0, 28.0, 22.0, TF(x=lx, y=ly, z=0.0, yaw=a), bev=2.0)


# ==============================================================================
# 5. OPAQUE TACTICAL BRUSH & MINIMALIST DIORAMA SUPPORT MESHES
# ==============================================================================

@builder('SM_KW3L_BrushCluster', [S_BRUSH_DARK], collision=None)
def b_brush_cluster(k):
    """Ultra-low-poly (~60-80 tris) opaque faceted dark slate-teal Stealth Grass bush mound (NoCollision).

    Pivot: local XY center (0, 0), base Z=0.
    Bounding box: ~[-176..+176] x [-170..+170] x [0..+135] cm (radius ~173 cm) so KWFogOfWar's
    GetBoundingBox()*0.80 stealth ellipse (~138 cm radius) matches the visual bush cleanly!
    """
    # 5 crisp 4-sided faceted low-poly shrub peaks (~60-80 tris total, 100% opaque single-pass)
    tufts = [
        (0.0,    0.0,   92.0, 135.0,   18.0,  4.0),
        (94.0,  62.0,   82.0, 108.0,   32.0, 14.0),
        (-94.0, 62.0,   82.0, 112.0,  148.0, 15.0),
        (74.0, -86.0,   80.0,  96.0,  -48.0, 16.0),
        (-74.0, -86.0,  80.0, 102.0, -132.0, 15.0),
    ]
    for tx, ty, rad, h, yaw, pitch in tufts:
        k.cone('BrushDark', rad, 0.05, h, TF(x=tx, y=ty, z=0.0, yaw=yaw, pitch=pitch), steps=4, capped=True)


@builder('SM_KW3L_RoadSegment', [S_LANE_ROAD, S_ROCK_WALL, S_TRACE_CYAN], collision=None)
def b_road_segment(k):
    """Unit 100 cm long (X in [-50,+50]) x 1140 cm wide (Y in [-570,+570]) matte charcoal lane road overlay
    with a single razor-thin glowing center circuit trace and dark stone shoulder strips.

    Place at Z=+1.5, scale X = length / 100.0; override 'Trace' to MI_KW3L_TraceCyan or MI_KW3L_TraceAmber.
    """
    k.box('LaneRoad', 100.0, 1120.0, 2.5, TF(z=-1.0), bev=0.0)
    k.box('Trace', 100.0, 22.0, 3.2, TF(z=-1.0), bev=0.0)
    for sy in (-562.0, 562.0):
        k.box('RockWall', 100.0, 20.0, 4.0, TF(y=sy, z=-1.0), bev=0.0)


@builder('SM_KW3L_TraceStrip', [S_TRACE_CYAN], collision=None)
def b_trace_strip(k):
    """Ultra-lightweight (12-tri) 100 x 24 x 3 cm modular glowing circuit trace strip for ISM placement."""
    k.box('Trace', 100.0, 24.0, 3.0, TF(), bev=0.0)


@builder('SM_KW3L_VoidBackdrop', [S_VOID_GRID], collision=None)
def b_void_backdrop(k):
    """2-triangle 360 m x 360 m flat blueprint grid diorama table backdrop plane (place at V(0, 0, -320))."""
    k.rect('VoidGrid', 36000.0, 36000.0, TF())


@builder('SM_KW3L_SecretShopAlcove', [S_ROCK_WALL, S_ROCK_CAP, S_PIT_FLOOR, S_TRACE_RIVER], collision='box')
def b_secret_shop_alcove(k):
    """Minimalist sculpted obsidian Secret Shop merchant alcove (high ground Z=+220, zero neon billboards).

    Pivot: center at floor Z=0, local +X = front interaction side. Radius ~280 cm, height ~225 cm.
    """
    k.prism('PitFloor', 280.0, 260.0, 14.0, 6, TF(z=0.0), bev=2.0)
    k.ring('Trace', 215.0, 236.0, 2.5, TF(z=14.0), steps=6)
    # Sculpted curved stone back alcove screen (140 deg behind -X)
    back_prof = [
        (215.0, 12.0),
        (290.0, 12.0),
        (290.0, 205.0),
        (278.0, 218.0),
        (227.0, 218.0),
        (215.0, 205.0),
    ]
    k.revolve_profile('RockWall', back_prof, steps=10, degrees=140.0, offset=110.0,
                      top_slot='RockCap', top_angle=48.0)
    # Minimalist merchant monolith & subtle glowing beacon octahedron
    k.prism('RockWall', 76.0, 62.0, 96.0, 6, TF(x=-40.0, z=14.0), bev=3.0, top_slot='RockCap', top_angle=48.0)
    k.octa('Trace', 34.0, 48.0, TF(x=-40.0, z=168.0))


@builder('SM_KW3L_RunePedestal', [S_PIT_FLOOR, S_ROCK_CAP, S_TRACE_RIVER], collision=None)
def b_rune_pedestal(k):
    """Circular weathered stone river rune medallion (height 16 cm -> +4 cm above shallow Z_WATER=-66!)."""
    k.prism('RockCap', 130.0, 118.0, 16.0, 12, TF(z=0.0), bev=2.0, top_slot='PitFloor', top_angle=20.0)
    k.ring('Trace', 78.0, 96.0, 2.5, TF(z=16.0), steps=20)


@builder('SM_KW3L_WaterRippleDisc', [('Ripple', M3 + 'M_KW3L_WaterRipple')], collision=None)
def b_water_ripple_disc(k):
    """Ultra-lean 2-tri 100x100 cm UV-mapped flat quad for AKWRiverSplashManager RingISM (WebGPU-fast!)."""
    k.rect('Ripple', 100.0, 100.0, TF())


@builder('SM_KW3L_WaterDrop', [('Splash', M3 + 'M_KW3L_WaterSplash')], collision=None)
def b_water_drop(k):
    """Ultra-lean 8-tri 12 cm water splash droplet octahedron for AKWRiverSplashManager SplashISM."""
    k.octa('Splash', 6.5, 9.0, TF(z=9.0))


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
    loaded_mats = []
    for sn, mp in slots:
        mat = unreal.load_asset(mp)
        if mat is None:
            log('WARN missing default mat', mp, 'for', name, 'slot', sn)
        loaded_mats.append(mat)
    copt.new_materials = loaded_mats
    copt.new_material_slot_names = [sn for sn, _ in slots]
    copt.apply_nanite_settings = True
    nset = unreal.MeshNaniteSettings()
    nset.set_editor_property('enabled', nanite)
    copt.new_nanite_settings = nset

    unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(
        m, sm, copt, unreal.GeometryScriptMeshWriteLOD()
    )
    if collision:
        apply_collision(sm, collision)
    else:
        _sme().remove_collisions(sm)

    eal.save_asset(path)
    bb = sm.get_bounding_box()
    log('mesh', name,
        'tris', unreal.GeometryScript_MeshQueries.get_num_triangle_i_ds(m),
        'col', collision or 'None',
        'bounds', [round(v, 1) for v in (bb.min.x, bb.min.y, bb.min.z, bb.max.x, bb.max.y, bb.max.z)],
        'nanite', sm.get_editor_property('nanite_settings').enabled)


if __name__ == '__main__' or 'unreal' in sys.modules:
    args = [a for a in (sys.argv[1:] if len(sys.argv) > 1 else []) if a.startswith('SM_')]
    for name in (args or list(BUILDERS.keys())):
        try:
            build(name)
        except Exception as ex:
            import traceback
            log('ERROR building', name, ex)
            traceback.print_exc()

    log('DONE m02_meshes', f'({len(args or BUILDERS)} meshes)')
