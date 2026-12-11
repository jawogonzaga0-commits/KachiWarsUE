"""Arena step 3: author the arena kit meshes with Geometry Script (bevelled, multi-material, Nanite).
Every prop is a single static mesh with named material slots; team-coloured slots are named 'Team'/'TeamHot'
so the level script can override them per instance (red default, blue override).
Re-runnable: meshes are updated in place (or created) under /Game/KachiWars/Environment/Meshes.
Run: kw_run.ps1 py <this file> [-ScriptArgs "SM_KW_Name ..."]   (optional subset)
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena')
import unreal
from kw_arena_common import *

GP = unreal.GeometryScript_Primitives
GM = unreal.GeometryScript_MeshModeling
GE = unreal.GeometryScript_MeshEdits
GSEL = unreal.GeometryScript_MeshSelection
GMAT = unreal.GeometryScript_Materials
GN = unreal.GeometryScript_Normals
GT = unreal.GeometryScript_MeshTransforms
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


class K:
    """Kit mesh under construction."""

    def __init__(self, slots):
        self.m = unreal.DynamicMesh()
        self.slots = slots  # list of (slot_name, default material path)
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

    # --- primitives (all dims cm). origin BASE = bottom centre at the transform.
    def box(self, slot, dx, dy, dz, tf, bev=1.5, center=False):
        t = tmp()
        GP.append_box(t, O(self.id(slot)), TF(), dx, dy, dz, 0, 0, 0, CENTER if center else BASE)
        bevel(t, min(bev, dx * 0.24, dy * 0.24, dz * 0.24))
        self._mat(t, slot)
        self.append(t, tf)

    def prism(self, slot, r_bottom, r_top, h, sides, tf, bev=1.2, phase=None):
        """n-sided tapered prism (hex/oct plinths). phase rotates so a flat faces +X."""
        t = tmp()
        GP.append_cone(t, O(self.id(slot)), TF(yaw=(180.0 / sides if phase is None else phase)), r_bottom, max(r_top, 0.05), h, sides, 1, True, BASE)
        if sides <= 8:
            bevel(t, min(bev, h * 0.2))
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

    def torus(self, slot, R, r, tf, major=48, minor=10, degrees=360.0, offset=0.0):
        t = tmp()
        ro = unreal.GeometryScriptRevolveOptions()
        ro.revolve_degrees = degrees
        ro.degree_offset = offset
        GP.append_torus(t, O(self.id(slot), group=False), TF(), ro, R, r, major, minor, CENTER)
        self._mat(t, slot)
        self.append(t, tf)

    def ring(self, slot, r_in, r_out, thick, tf, steps=64, degrees=360.0, offset=0.0):
        """flat solid annulus (bottom at transform z)"""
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

    def wall_arc(self, slot, r_in, r_out, h, tf, steps=24, degrees=90.0, offset=0.0):
        t = tmp()
        ro = unreal.GeometryScriptRevolveOptions()
        ro.revolve_degrees = degrees
        ro.degree_offset = offset
        ro.fill_partial_revolve_endcaps = True
        w = (r_out - r_in) * 0.5
        poly = [unreal.Vector2D(-w, 0), unreal.Vector2D(w, 0), unreal.Vector2D(w, h), unreal.Vector2D(-w, h)]
        GP.append_revolve_polygon(t, O(self.id(slot)), TF(), poly, ro, (r_in + r_out) * 0.5, steps)
        bevel(t, 1.5)
        self._mat(t, slot)
        self.append(t, tf)

    def disc(self, slot, r, tf, steps=48, hole=0.0, a0=0.0, a1=360.0):
        t = tmp()
        GP.append_disc(t, O(self.id(slot), group=False), TF(), r, steps, 0, a0, a1, hole)
        self._mat(t, slot)
        self.append(t, tf)

    def octa(self, slot, rx, rz, tf):
        """octahedron: 4-sided double cone, centre at transform"""
        t = tmp()
        GP.append_cone(t, O(self.id(slot)), TF(yaw=45), rx, 0.05, rz, 4, 1, True, BASE)
        GP.append_cone(t, O(self.id(slot)), TF(yaw=45, roll=180), rx, 0.05, rz, 4, 1, True, BASE)
        self._mat(t, slot)
        self.append(t, tf)

    def extrude(self, slot, pts, h, tf, bev=1.5, top_slot=None):
        t = tmp()
        GP.append_simple_extrude_polygon(t, O(self.id(slot)), TF(), [unreal.Vector2D(x, y) for x, y in pts], h, 0, True, BASE)
        bevel(t, bev)
        self._mat(t, slot)
        if top_slot is not None:
            t, sel = GSEL.select_mesh_elements_by_normal_angle(t, unreal.Vector(0, 0, 1), 3.0)
            GMAT.set_material_id_for_mesh_selection(t, sel, self.id(top_slot))
        self.append(t, tf)

    def rect(self, slot, dx, dy, tf):
        t = tmp()
        GP.append_rectangle_xy(t, O(self.id(slot), group=False), TF(), dx, dy, 0, 0)
        self._mat(t, slot)
        self.append(t, tf)


def chamfer_pts(w, d, c):
    hw, hd = w * 0.5, d * 0.5
    return [(-hw + c, -hd), (hw - c, -hd), (hw, -hd + c), (hw, hd - c), (hw - c, hd), (-hw + c, hd), (-hw, hd - c), (-hw, -hd + c)]


def polar(r, deg, z=0.0):
    a = math.radians(deg)
    return (r * math.cos(a), r * math.sin(a), z)


M = MI + '/'
S_SLATE = ('Slate', M + 'MI_KW_Metal_Slate')
S_NAVY = ('Navy', M + 'MI_KW_Metal_Navy')
S_STEEL = ('Steel', M + 'MI_KW_Metal_SteelLight')
S_TRIM = ('Trim', M + 'MI_KW_Metal_SteelTrim')
S_TEAM = ('Team', M + 'MI_KW_Glow_Red')
S_TEAMHOT = ('TeamHot', M + 'MI_KW_GlowHot_Red')
S_CYAN = ('Cyan', M + 'MI_KW_Glow_Cyan')
S_GOLD = ('Gold', M + 'MI_KW_Glow_Gold')
S_EMERALD = ('Emerald', M + 'MI_KW_Glow_Emerald')

BUILDERS = {}


def builder(name, slots, nanite=True, collision=None):
    def deco(fn):
        BUILDERS[name] = (fn, slots, nanite, collision)
        return fn
    return deco


# =============================================================== floors
@builder('SM_KW_DeckTile', [('Deck', M + 'MI_KW_Deck_Main')])
def b_decktile(k):
    k.box('Deck', 1000, 1000, 30, TF(z=-30), bev=2.5)


@builder('SM_KW_SubDeck', [S_SLATE, ('DeepNavy', M + 'MI_KW_Metal_DeepNavy')], collision='complex')
def b_subdeck(k):
    # top at -1 cm: it is the single walkable collision / nav surface under the (visual-only) deck tiles,
    # and shows through the tile bevels as dark grout lines
    k.box('DeepNavy', 12600, 9600, 72, TF(z=-73), bev=4)


@builder('SM_KW_Dais', [('Top', M + 'MI_KW_Deck_Plaza'), S_SLATE, S_TRIM], collision='complex')
def b_dais(k):
    # 24 x 24 m chamfered titanium dais, top at 21 cm (spec getSurfaceY 0.21)
    k.extrude('Slate', chamfer_pts(2400, 2400, 280), 21, TF(), bev=3.0, top_slot='Top')
    k.extrude('Trim', chamfer_pts(2460, 2460, 300), 6, TF(z=-1), bev=1.5)


@builder('SM_KW_BaseDeck', [('Top', M + 'MI_KW_Deck_BaseRed'), S_SLATE, S_TRIM], collision='complex')
def b_basedeck(k):
    # 22 x 26 m chamfer 2.2, top at 22 cm
    k.extrude('Slate', chamfer_pts(2200, 2600, 220), 22, TF(), bev=3.0, top_slot='Top')
    k.extrude('Trim', chamfer_pts(2260, 2660, 240), 7, TF(z=-1), bev=1.5)


@builder('SM_KW_BaseRamp', [S_NAVY, S_TEAM], collision='complex')
def b_ramp(k):
    # wedge in front of the base deck (local +X = toward arena centre), 22 cm rise over 170 cm
    t = tmp()
    prof = [unreal.Vector2D(0, 0), unreal.Vector2D(170, 0), unreal.Vector2D(170, 1.5), unreal.Vector2D(0, 22)]
    GP.append_simple_extrude_polygon(t, O(k.id('Navy')), TF(), prof, 960, 0, True, BASE)
    bevel(t, 1.0)
    # profile is in XY, extruded along +Z -> rotate so extrusion runs along Y and profile Y becomes Z
    k.append(t, TF(y=480, roll=-90))
    for sy in (-1, 1):
        k.box('Team', 160, 10, 3, TF(x=85, y=sy * 470), bev=0.5)


# =============================================================== conduits / traces
@builder('SM_KW_Conduit', [S_SLATE, ('Glow', M + 'MI_KW_Conduit_Cyan')])
def b_conduit(k):
    # unit segment: 100 long (X), 100 wide (Y) -> scaled per placement; core is half the width
    k.box('Slate', 100, 100, 2.4, TF(x=-50), bev=0.6)
    k.box('Glow', 100, 50, 3.4, TF(x=-50), bev=0.4)


@builder('SM_KW_NodePad', [S_SLATE, ('Glow', M + 'MI_KW_Glow_Cyan')])
def b_nodepad(k):
    k.prism('Slate', 130, 115, 4, 8, TF(), bev=1.0, phase=22.5)
    k.ring('Glow', 68, 88, 1.2, TF(z=4), steps=48)
    k.cyl('Glow', 26, 1.4, TF(z=4), steps=24)
    for a in range(0, 360, 90):
        x, y, _ = polar(104, a + 45)
        k.box('Glow', 14, 6, 1.0, TF(x=x, y=y, z=4, yaw=a + 45), bev=0.2)


# =============================================================== centre dais set
@builder('SM_KW_DaisClamp', [S_SLATE, S_STEEL])
def b_clamp(k):
    k.box('Slate', 380, 55, 24, TF(), bev=2.0)
    k.box('Steel', 260, 16, 10, TF(z=24 - 4), bev=1.0)
    for x in (-150, 150):
        k.cyl('Steel', 7, 4, TF(x=x, z=23), steps=12)


@builder('SM_KW_DaisRail', [('Glow', M + 'MI_KW_Glow_Cyan'), S_SLATE])
def b_daisrail(k):
    k.box('Slate', 30, 1790, 8, TF(), bev=1.0)
    k.box('Glow', 18, 1760, 12, TF(), bev=0.8)


@builder('SM_KW_LedPip', [('Glow', M + 'MI_KW_Glow_Cyan')])
def b_pip(k):
    k.box('Glow', 75, 26, 6, TF(), bev=0.8)


@builder('SM_KW_DaisCollar', [S_SLATE, ('Glow', M + 'MI_KW_Glow_Cyan'), S_STEEL])
def b_collar(k):
    k.torus('Slate', 598, 24, TF(z=19), major=96, minor=12)
    k.torus('Glow', 622, 5.5, TF(z=22), major=96, minor=8)
    for a in range(0, 360, 30):
        x, y, _ = polar(598, a)
        k.box('Steel', 30, 12, 6, TF(x=x, y=y, z=40, yaw=a), bev=0.8)


@builder('SM_KW_Medallion', [('Logo', M + 'MI_KW_Medallion')])
def b_medallion(k):
    k.rect('Logo', 1160, 1160, TF())


@builder('SM_KW_PillarSocket', [('Plate', M + 'MI_KW_Metal_DeepNavy'), ('Glow', M + 'MI_KW_Glow_Cyan')])
def b_socket(k):
    # flush hex socket on the dais where gameplay spawns the destructible pillars (radius 1.15 m)
    k.prism('Plate', 132, 128, 1.2, 6, TF(), bev=0.4)
    k.ring('Glow', 124, 134, 1.6, TF(), steps=6)


# =============================================================== bases
@builder('SM_KW_BaseRailLong', [S_TEAM, S_SLATE])
def b_raillong(k):
    k.box('Slate', 1800, 30, 6, TF(), bev=1.0)
    k.box('Team', 1780, 16, 12, TF(), bev=0.8)


@builder('SM_KW_BaseRailShort', [S_TEAM, S_SLATE])
def b_railshort(k):
    k.box('Slate', 30, 560, 6, TF(), bev=1.0)
    k.box('Team', 18, 540, 12, TF(), bev=0.8)


@builder('SM_KW_Chevron', [S_TEAM])
def b_chevron(k):
    # ">" pointing +X: arms 150 x 150, 40 thick, 1.5 high (CCW polygon)
    t = 40.0
    k.extrude('Team', [(-150, -150), (-150 + t, -150), (t, 0), (-150 + t, 150), (-150, 150), (0, 0)], 1.5, TF(), bev=0.3)


@builder('SM_KW_Reactor', [S_SLATE, S_NAVY, S_STEEL, S_TEAM, S_TEAMHOT, S_CYAN])
def b_reactor(k):
    z0 = 0
    k.prism('Slate', 365, 320, 55, 8, TF(z=z0), bev=3)
    k.prism('Navy', 285, 235, 62, 8, TF(z=z0 + 55), bev=3)
    k.torus('Team', 295, 8, TF(z=z0 + 58), major=64, minor=8)
    k.cyl('TeamHot', 190, 2, TF(z=z0 + 117), steps=48)
    k.ring('Cyan', 200, 214, 2, TF(z=z0 + 117), steps=48)
    for i in range(4):
        a = i * 90 + 45
        x, y, _ = polar(235, a)
        k.box('Steel', 58, 46, 310, TF(x=x, y=y, z=z0 + 70, yaw=a, pitch=13.75), bev=2.5)
        x, y, _ = polar(188, a)
        k.box('Slate', 42, 32, 130, TF(x=x, y=y, z=z0 + 350, yaw=a, pitch=-18.3), bev=2)
        x, y, _ = polar(205, a)
        k.box('Team', 14, 10, 240, TF(x=x, y=y, z=z0 + 115, yaw=a, pitch=13.75), bev=0.8)
    core_z = z0 + 405
    k.octa('TeamHot', 135, 192, TF(z=core_z))
    for (p, r) in ((0, 0), (60, 0), (60, 90)):
        k.torus('Team', 185, 2.5, TF(z=core_z, pitch=p, yaw=r), major=48, minor=6)
    k.torus('Team', 238, 7.5, TF(z=core_z, roll=61, yaw=11), major=64, minor=8)
    k.torus('Cyan', 272, 5.5, TF(z=core_z, roll=-50, yaw=50), major=64, minor=8)


@builder('SM_KW_Fountain', [S_SLATE, S_TEAM, S_EMERALD, S_TRIM])
def b_fountain(k):
    k.cone('Slate', 315, 295, 6, TF(), steps=48)
    k.ring('Trim', 300, 318, 3, TF(z=0), steps=48)
    k.ring('Team', 255, 286, 1.5, TF(z=6), steps=64)
    k.ring('Emerald', 155, 178, 1.5, TF(z=6), steps=48)
    k.box('Emerald', 145, 34, 1.2, TF(z=6), bev=0.3)
    k.box('Emerald', 34, 145, 1.2, TF(z=6), bev=0.3)
    k.torus('Emerald', 220, 4, TF(z=20), major=64, minor=6)
    for a in range(0, 360, 45):
        x, y, _ = polar(300, a)
        k.box('Trim', 40, 20, 10, TF(x=x, y=y, z=0, yaw=a), bev=1)


@builder('SM_KW_Turret', [S_SLATE, S_NAVY, S_TRIM, S_TEAM, S_TEAMHOT, S_CYAN])
def b_turret(k):
    k.prism('Slate', 165, 135, 55, 6, TF(), bev=2.5)
    k.ring('Team', 143, 153, 5, TF(z=50), steps=6)
    k.prism('Navy', 105, 68, 275, 6, TF(z=52), bev=2)
    for i in range(3):
        a = i * 120
        x, y, _ = polar(82, a)
        k.box('Trim', 58, 22, 250, TF(x=x, y=y, z=80, yaw=a), bev=2)
        x, y, _ = polar(108, a)
        k.box('Team', 12, 8, 225, TF(x=x, y=y, z=92, yaw=a), bev=0.8)
    k.prism('Slate', 72, 105, 42, 6, TF(z=321), bev=2)
    k.ring('Cyan', 96, 106, 4, TF(z=361), steps=6)
    k.octa('TeamHot', 62, 62, TF(z=442))
    k.torus('Cyan', 92, 4.5, TF(z=442, roll=65), major=48, minor=6)


@builder('SM_KW_CombinePortal', [S_SLATE, S_GOLD, S_CYAN, S_TRIM])
def b_portal(k):
    k.cone('Slate', 275, 255, 8, TF(), steps=48)
    k.torus('Gold', 238, 7.5, TF(z=11), major=64, minor=8)
    k.torus('Cyan', 162, 5.5, TF(z=12), major=64, minor=8)
    k.ring('Trim', 120, 140, 2, TF(z=8), steps=48)
    for a in range(0, 360, 90):
        x, y, _ = polar(198, a)
        k.octa('Gold', 18, 22, TF(x=x, y=y, z=44))
    for a in range(45, 360, 90):
        x, y, _ = polar(262, a)
        k.box('Trim', 36, 36, 40, TF(x=x, y=y, z=0, yaw=a), bev=2)
        k.box('Gold', 10, 26, 30, TF(x=x + 0.0, y=y, z=6, yaw=a), bev=0.5)


@builder('SM_KW_TeleportPad', [S_SLATE, S_TEAM, S_CYAN, ('CyanDim', M + 'MI_KW_GlowDim_Cyan')])
def b_tp(k):
    k.prism('Slate', 205, 185, 8, 6, TF(), bev=1.5, phase=0)
    k.ring('Team', 162, 174, 6, TF(z=4), steps=6)
    k.cyl('CyanDim', 115, 1.0, TF(z=8), steps=48)
    k.ring('Cyan', 100, 106, 1.4, TF(z=8), steps=48)
    k.torus('Cyan', 138, 4.5, TF(z=20), major=48, minor=6)
    for a in range(0, 360, 60):
        x, y, _ = polar(190, a)
        k.box('Team', 24, 10, 6, TF(x=x, y=y, z=6, yaw=a + 90), bev=0.5)


@builder('SM_KW_ShopKiosk', [S_SLATE, S_GOLD, ('Violet', M + 'MI_KW_GlowHot_Violet'), S_TRIM])
def b_kiosk(k):
    k.prism('Slate', 120, 110, 10, 6, TF(), bev=1.5)
    k.prism('Trim', 70, 58, 100, 6, TF(z=10), bev=2)
    k.ring('Gold', 60, 72, 4, TF(z=110), steps=6)
    k.octa('Violet', 30, 42, TF(z=165))
    k.torus('Gold', 52, 3.5, TF(z=165, roll=60), major=32, minor=6)


# =============================================================== perimeter
@builder('SM_KW_Gateway', [S_SLATE, S_NAVY, S_TRIM, ('Red', M + 'MI_KW_Glow_Red'), S_CYAN])
def b_gateway(k):
    # local +Y = arena side. pillars at x ±910 (2.6 x 3.2 x 5.4 m)
    for sx in (-1, 1):
        k.box('Slate', 260, 320, 540, TF(x=sx * 910), bev=3)
        k.box('Trim', 280, 340, 55, TF(x=sx * 910, z=492), bev=2.5)
        k.box('Cyan', 18, 22, 410, TF(x=sx * 775, y=155, z=50), bev=0.8)
        k.box('Cyan', 18, 22, 410, TF(x=sx * 775, y=-155, z=50), bev=0.8)
        for z in (90, 200, 310, 420):
            k.box('Trim', 270, 330, 10, TF(x=sx * 910, z=z), bev=1)
    k.box('Navy', 2100, 260, 105, TF(z=492), bev=3)
    k.box('Trim', 2120, 120, 18, TF(z=597), bev=1.5)
    k.box('Red', 1460, 42, 32, TF(y=120, z=470), bev=1)
    k.box('Red', 1460, 42, 32, TF(y=-120, z=470), bev=1)
    k.box('Red', 1520, 65, 8, TF(y=135), bev=0.8)
    k.box('Red', 1520, 65, 8, TF(y=-135), bev=0.8)
    k.box('Slate', 1540, 40, 6, TF(), bev=1)
    # sign board above the header (PC Worth mark is placed on its arena face by the level script)
    k.box('Navy', 300, 40, 240, TF(z=612), bev=3)
    k.box('Trim', 320, 50, 14, TF(z=846), bev=1.5)
    k.box('Cyan', 300, 46, 6, TF(z=606), bev=0.8)


@builder('SM_KW_SideBay', [S_SLATE, S_TRIM, S_TEAM, S_NAVY])
def b_sidebay(k):
    # local +X = arena side (inward). jambs at y ±1760
    for sy in (-1, 1):
        k.box('Slate', 320, 280, 600, TF(y=sy * 1760), bev=3)
        k.box('Team', 14, 20, 520, TF(x=165, y=sy * 1660, z=40), bev=0.8)
        k.box('Trim', 340, 300, 30, TF(y=sy * 1760, z=600), bev=2)
    k.box('Trim', 280, 3800, 95, TF(z=538), bev=3)
    k.box('Team', 35, 3280, 34, TF(x=125, z=508), bev=1)
    for y in (-1050, -350, 350, 1050):
        k.box('Trim', 55, 45, 520, TF(x=40, y=y), bev=2)
        k.box('Team', 8, 12, 480, TF(x=70, y=y, z=20), bev=0.5)
    k.box('Navy', 140, 3300, 20, TF(x=-40), bev=2)  # screen sill
    k.box('Navy', 60, 3400, 520, TF(x=-140), bev=3)  # back panel behind the screen


@builder('SM_KW_CornerRails', [('Team', M + 'MI_KW_Glow_Red'), S_EMERALD, S_CYAN, S_SLATE, S_TRIM])
def b_corner(k):
    # quadrant 0..90 deg around the arc centre (+X,+Y); rails r 5.55/6.45/7.35 m (spec), slate bumper at the ground seam
    k.torus('Team', 555, 11, TF(z=255), major=40, minor=10, degrees=90)
    k.torus('Emerald', 645, 12, TF(z=312), major=44, minor=10, degrees=90)
    k.torus('Cyan', 735, 12, TF(z=368), major=48, minor=10, degrees=90)
    k.torus('Slate', 520, 36, TF(z=35), major=32, minor=12, degrees=90)
    k.torus('Trim', 520, 8, TF(z=70), major=32, minor=8, degrees=90)
    # end stanchions carrying the three rails
    for a in (2.0, 88.0):
        for (r, z) in ((555, 255), (645, 312), (735, 368)):
            x, y, _ = polar(r, a)
            k.box('Slate', 24, 24, z, TF(x=x, y=y, yaw=a), bev=2)
            k.box('Trim', 30, 30, 10, TF(x=x, y=y, z=z - 20, yaw=a), bev=1)


@builder('SM_KW_PylonHalo', [S_TEAM])
def b_pylonhalo(k):
    k.torus('Team', 46, 5, TF(), major=32, minor=8)


@builder('SM_KW_WallCap', [S_TRIM, S_CYAN])
def b_wallcap(k):
    # continuous coping on top of a 6.2 m wall module (local -Y = arena side)
    k.box('Trim', 620, 60, 12, TF(y=40, z=0), bev=2)
    k.box('Cyan', 600, 6, 4, TF(y=8, z=4), bev=0.5)


# =============================================================== landmarks
@builder('SM_KW_RuneShrine', [S_SLATE, S_NAVY, S_CYAN, S_GOLD, ('CyanHot', M + 'MI_KW_GlowHot_Cyan')])
def b_shrine(k):
    k.prism('Slate', 270, 245, 14, 8, TF(), bev=2)
    k.ring('Cyan', 205, 232, 1.5, TF(z=14), steps=64)
    k.ring('Gold', 110, 128, 1.5, TF(z=14), steps=48)
    k.prism('Navy', 88, 62, 48, 6, TF(z=12), bev=2)
    k.torus('Cyan', 65, 4.5, TF(z=61), major=32, minor=6)
    for a in (90, 210, 330):
        x, y, _ = polar(215, a)
        k.box('Navy', 34, 34, 135, TF(x=x, y=y, z=12, yaw=a, pitch=12.6), bev=2)
        sx, sy, _ = polar(215 - 30, a)
        k.octa('CyanHot', 17, 35, TF(x=sx, y=sy, z=164))


@builder('SM_KW_SecretShop', [S_SLATE, ('Relic', M + 'MI_KW_Metal_RelicTrim'), S_GOLD, ('Violet', M + 'MI_KW_GlowHot_Violet')])
def b_secret(k):
    # local +Y = front (faces the centre)
    k.prism('Slate', 320, 290, 16, 6, TF(), bev=2)
    for sx in (-1, 1):
        k.prism('Relic', 32, 24, 310, 6, TF(x=sx * 195, y=-115, z=7), bev=1.5)
        k.box('Gold', 10, 12, 250, TF(x=sx * 195, y=-88, z=37), bev=0.5)
    k.box('Relic', 460, 210, 34, TF(y=-85, z=308), bev=2.5)
    k.box('Gold', 420, 18, 12, TF(y=22, z=306), bev=0.8)
    k.prism('Slate', 98, 82, 95, 6, TF(y=-20, z=15), bev=2)
    k.ring('Gold', 80, 92, 3, TF(y=-20, z=110), steps=6)
    k.octa('Violet', 46, 46, TF(y=-20, z=182))
    k.torus('Gold', 76, 4.5, TF(y=-20, z=182, roll=63), major=40, minor=6)


@builder('SM_KW_BossPit', [('Obsidian', M + 'MI_KW_Metal_Obsidian'), ('Primary', M + 'MI_KW_Glow_Red'), ('Accent', M + 'MI_KW_Glow_Violet'), S_SLATE])
def b_bosspit(k):
    # local -Y = back (away from the arena centre)
    k.cyl('Obsidian', 560, 2, TF(), steps=64)
    k.ring('Primary', 522, 558, 1.2, TF(z=2), steps=96)
    k.ring('Accent', 265, 292, 1.2, TF(z=2), steps=64)
    k.ring('Slate', 300, 330, 1.0, TF(z=2), steps=64)
    for i in range(8):
        a = i * 45
        x, y, _ = polar(405, a)
        k.box('Primary', 135, 24, 1.2, TF(x=x, y=y, z=2, yaw=a), bev=0.3)
    for off in (-0.95, -0.35, 0.35, 0.95):
        a = -90 + math.degrees(off)
        x, y, _ = polar(575, a)
        k.cone('Obsidian', 42, 3, 165, TF(x=x, y=y), steps=5)
        k.octa('Primary', 22, 22, TF(x=x, y=y, z=172))


@builder('SM_KW_CampSigil', [('Tier', M + 'MI_KW_Glow_Emerald'), S_SLATE])
def b_camp(k):
    k.ring('Slate', 372, 408, 0.8, TF(), steps=64)
    for a in range(0, 360, 120):
        k.ring('Tier', 380, 400, 1.2, TF(), steps=16, degrees=70, offset=a + 25)
    for a in range(0, 360, 120):
        x, y, _ = polar(420, a + 60)
        k.box('Tier', 36, 10, 1.2, TF(x=x, y=y, yaw=a + 60), bev=0.3)


@builder('SM_KW_Crate', [S_NAVY, S_TRIM, S_CYAN])
def b_crate(k):
    k.box('Navy', 120, 80, 90, TF(), bev=3)
    k.box('Trim', 126, 86, 8, TF(z=82), bev=1.5)
    k.box('Trim', 126, 86, 8, TF(z=0), bev=1.5)
    k.box('Cyan', 80, 4, 6, TF(y=-41, z=50), bev=0.5)
    k.box('Cyan', 80, 4, 6, TF(y=41, z=50), bev=0.5)


@builder('SM_KW_ServerRack', [S_SLATE, S_TRIM, S_CYAN, ('Team', M + 'MI_KW_Glow_Red')])
def b_rack(k):
    k.box('Slate', 90, 110, 230, TF(), bev=3)
    k.box('Trim', 96, 116, 10, TF(z=228), bev=1.5)
    for i in range(6):
        k.box('Cyan' if i % 2 == 0 else 'Team', 4, 70, 4, TF(x=-46, z=40 + i * 30), bev=0.5)


# =============================================================== outer coliseum set dressing
TIERS = 5


@builder('SM_KW_Stands', [S_SLATE, ('Navy', M + 'MI_KW_Metal_Navy'), S_TRIM, ('Red', M + 'MI_KW_Glow_Red'), ('Blue', M + 'MI_KW_Glow_Blue'), S_CYAN])
def b_stands(k):
    """Stepped coliseum stands outside the perimeter walls (world-space mesh, pivot at world origin)."""
    x0, y0 = 5720.0, 4120.0  # inner edge of the first tier (just outside walls at x=+-54, z=+-38)
    depth, rise = 260.0, 120.0
    for i in range(TIERS):
        xi, yi = x0 + i * depth, y0 + i * depth
        h = 150 + i * rise
        xo, yo = xi + depth, yi + depth
        # north / south runs (leave a 20 m tunnel behind the gateways)
        for sy in (-1, 1):
            for sx in (-1, 1):
                xa, xb = 1000.0, xo
                k.box('Slate', xb - xa, depth, h, TF(x=sx * (xa + xb) * 0.5, y=sy * (yi + depth * 0.5), z=-30), bev=3)
                k.box('Cyan', xb - xa - 40, 10, 5, TF(x=sx * (xa + xb) * 0.5, y=sy * (yi + 3), z=h - 30 - 14), bev=0.8)
                k.box('Trim', xb - xa, 30, 6, TF(x=sx * (xa + xb) * 0.5, y=sy * (yi + 15), z=h - 30), bev=1)
        # west / east runs
        for sx in (-1, 1):
            k.box('Slate', depth, 2 * yi, h, TF(x=sx * (xi + depth * 0.5), y=0, z=-30), bev=3)
            k.box('Red' if sx < 0 else 'Blue', 10, 2 * yi - 40, 5, TF(x=sx * (xi + 3), z=h - 30 - 14), bev=0.8)
            k.box('Trim', 30, 2 * yi, 6, TF(x=sx * (xi + 15), z=h - 30), bev=1)
    # top parapet
    xo, yo = x0 + TIERS * depth, y0 + TIERS * depth
    htop = 150 + TIERS * rise + 160
    for sy in (-1, 1):
        for sx in (-1, 1):
            k.box('Navy', xo + 60 - 1000, 60, htop, TF(x=sx * (1000 + xo + 60) * 0.5, y=sy * (yo + 30), z=-30), bev=3)
    for sx in (-1, 1):
        k.box('Navy', 60, 2 * yo + 120, htop, TF(x=sx * (xo + 30), z=-30), bev=3)
    # tunnel walls behind the north / south gateways
    for sy in (-1, 1):
        for sx in (-1, 1):
            k.box('Navy', 60, yo - y0 + 60, 640, TF(x=sx * 1000, y=sy * (y0 + yo) * 0.5, z=-30), bev=3)
            k.box('Cyan', 6, yo - y0, 6, TF(x=sx * 968, y=sy * (y0 + yo) * 0.5, z=40), bev=0.5)


@builder('SM_KW_LightMast', [S_SLATE, S_TRIM, ('Lamp', M + 'MI_KW_GlowHot_White'), S_CYAN])
def b_mast(k):
    k.prism('Slate', 160, 130, 120, 8, TF(), bev=3)
    k.prism('Trim', 70, 40, 2000, 8, TF(z=120), bev=2)
    for z in (400, 900, 1400):
        k.ring('Cyan', 58 - z * 0.012, 70 - z * 0.012, 8, TF(z=z), steps=8)
    # lamp head (faces local +X, tilted down toward the arena)
    k.box('Slate', 120, 520, 260, TF(x=20, z=2060, pitch=-35), bev=4)
    for i in range(3):
        for j in range(2):
            k.box('Lamp', 10, 140, 90, TF(x=86, y=-170 + i * 170, z=2060 + 30 + j * 110, pitch=-35), bev=1)


@builder('SM_KW_SkyDome', [('Sky', MAT + '/M_KW_Sky')], nanite=False)
def b_sky(k):
    t = tmp()
    GP.append_sphere_lat_long(t, O(0, flip=True, group=False), TF(), 100.0, 24, 32, CENTER)
    k.append(t, TF())


# =============================================================== translucent holograms (never Nanite)
@builder('SM_KW_HoloSplitRing', [('Red', M + 'MI_KW_HoloFlat_Red'), ('Blue', M + 'MI_KW_HoloFlat_Blue'), ('Cyan', M + 'MI_KW_HoloFlat_Cyan')], nanite=False)
def b_holosplit(k):
    k.disc('Red', 656, TF(), steps=48, hole=628, a0=100.8, a1=259.2)
    k.disc('Blue', 656, TF(), steps=48, hole=628, a0=-79.2, a1=79.2)
    k.disc('Cyan', 652, TF(), steps=8, hole=632, a0=84.6, a1=95.4)
    k.disc('Cyan', 652, TF(), steps=8, hole=632, a0=264.6, a1=275.4)


@builder('SM_KW_HoloTelemetry', [('Cyan', M + 'MI_KW_HoloFlat_Cyan'), ('White', M + 'MI_KW_HoloFlat_White')], nanite=False)
def b_holotele(k):
    step = 30.0
    for i in range(12):
        a0 = i * step + step * 0.14
        card = i % 3 == 0
        k.disc('White' if card else 'Cyan', 730 if card else 722, TF(), steps=8, hole=694 if card else 702, a0=a0, a1=a0 + step * 0.62)


@builder('SM_KW_HoloCone', [('Holo', M + 'MI_KW_Holo_Spotlight')], nanite=False)
def b_holocone(k):
    k.cone('Holo', 575, 690, 820, TF(), steps=48, capped=False)


@builder('SM_KW_HoloCylinder', [('Holo', M + 'MI_KW_HoloFade_Gold')], nanite=False)
def b_holocyl(k):
    # unit-ish open cylinder r 100, h 100 (scaled per use)
    k.cone('Holo', 100, 88, 100, TF(), steps=40, capped=False)


@builder('SM_KW_HoloPlane', [('Holo', M + 'MI_KW_Holo_Red')], nanite=False)
def b_holoplane(k):
    # vertical 100 x 100 plane in XZ, bottom at z=0 (scaled per use)
    t = tmp()
    GP.append_rectangle_xy(t, O(0, group=False), TF(), 100, 100, 4, 4)
    k.append(t, TF(z=50, roll=90))


@builder('SM_KW_HoloRing', [('Holo', M + 'MI_KW_HoloFlat_Gold')], nanite=False)
def b_holoring(k):
    # flat ring r 0.957..1.0 of 100 (scaled per use)
    k.disc('Holo', 100, TF(), steps=64, hole=95.7)


@builder('SM_KW_LogoPlane', [('Logo', M + 'MI_KW_LogoMark')])
def b_logoplane(k):
    # vertical logo card in XZ facing -Y, 100 x 100 bottom-centred (scale per aspect)
    t = tmp()
    GP.append_rectangle_xy(t, O(0, group=False), TF(), 100, 100, 0, 0)
    k._mat(t, 'Logo')
    k.append(t, TF(z=50, roll=90, yaw=180))


# =============================================================== tactical coliseum v2 kit (reference image 3D)
S_TAC_FLOOR = ('Floor', M + 'MI_KW_TacFloor_Navy')
S_TAC_ALCOVE = ('AlcoveFloor', M + 'MI_KW_TacFloor_Alcove')
S_TAC_RED = ('Red', M + 'MI_KW_TacWall_Red')
S_TAC_REDB = ('RedBright', M + 'MI_KW_TacWall_RedBright')
S_TAC_REDD = ('RedDark', M + 'MI_KW_TacWall_RedDark')
S_TAC_NAVY = ('Navy', M + 'MI_KW_TacPlinth_Navy')
S_TAC_DARK = ('Dark', M + 'MI_KW_TacPlinth_Dark')
S_TAC_SPAWN = ('SpawnInner', M + 'MI_KW_TacSpawnInner')
S_TAC_SEAM = ('Seam', M + 'MI_KW_TacSeam_Navy')
S_TAC_WHITE = ('White', M + 'MI_KW_TacEmblem_White')
S_TAC_BG = ('Backdrop', M + 'MI_KW_TacBackdrop')


def _bar2d(k, slot, x0, y0, x1, y1, thick, h, z=0.0, bev=0.4, overshoot=0.0):
    """Horizontal 2D bar from (x0,y0) to (x1,y1) extruded vertically by h."""
    dx, dy = x1 - x0, y1 - y0
    L = math.hypot(dx, dy)
    if L < 1.0:
        return
    yaw = math.degrees(math.atan2(dy, dx))
    k.box(slot, L + thick * overshoot, thick, h, TF(x=(x0 + x1) * 0.5, y=(y0 + y1) * 0.5, z=z, yaw=yaw), bev=bev)


def _extrude_x(k, slot, yz_pts, length_x=100.0):
    """Extrude a bevelled YZ cross-section along X in [-length_x/2, +length_x/2] with razor-flat X end caps
    so scaling the wall along X NEVER stretches or pinches the top bevels!"""
    t = tmp()
    # Map (y, z) -> (u=-z, v=y); rotating by pitch=-90 maps (u, v, w) -> (w, v, -u) = (x, y, z) with det=+1.
    uv_pts = [unreal.Vector2D(-z, y) for y, z in yz_pts]
    GP.append_simple_extrude_polygon(t, O(k.id(slot)), TF(), uv_pts, length_x, 0, True, BASE)
    k._mat(t, slot)
    k.append(t, TF(x=-length_x * 0.5, pitch=-90.0))


def _bar_xz(k, slot, x0, z0, x1, z1, thick, depth, y=0.0, bev=0.6):
    """Vertical-plane relief bar in XZ (extruded in +Y by depth) for wall emblems."""
    dx, dz = x1 - x0, z1 - z0
    L = math.hypot(dx, dz)
    if L < 1.0:
        return
    pitch = math.degrees(math.atan2(dz, dx))
    k.box(slot, L + thick * 0.38, depth, thick,
          TF(x=(x0 + x1) * 0.5, y=y + depth * 0.5, z=(z0 + z1) * 0.5, pitch=pitch), bev=bev, center=True)


def _relief_bar_xz(k, x0, z0, x1, z1, thick, depth, bev=0.9):
    """Sculpted architectural relief bar: recessed dark-crimson crevice lip + raised bevelled crimson bar."""
    _bar_xz(k, 'RedDark', x0, z0, x1, z1, thick + 8.0, 4.0, y=0.0, bev=0.4)
    _bar_xz(k, 'RedBright', x0, z0, x1, z1, thick, depth, y=2.5, bev=bev)


@builder('SM_KW_TacDeck', [S_TAC_FLOOR, S_TAC_ALCOVE, S_TAC_NAVY, S_TAC_SEAM], nanite=False, collision='complex')
def b_tac_deck(k):
    """12-vertex stepped-base regular octagon arena floor + NE/SW protruding boss alcove floors + outer navy foundation."""
    # Exact 12-vertex outer floor polygon (TILE = 420 cm; R = 11.5*420 = 4830, V_base = 4.5*420 = 1890, U_max = 16.5*420 = 6930 -> 138.6 m x 96.6 m)
    arena_poly = [
        (-6930, -1890), (-4830, -1890), (-1890, -4830), (1890, -4830),
        (4830, -1890), (6930, -1890), (6930, 1890), (4830, 1890),
        (1890, 4830), (-1890, 4830), (-4830, 1890), (-6930, 1890),
    ]
    # Stepped dark-navy outer foundation plinth framing the perimeter walls cleanly
    plinth_poly = [
        (-7045, -2005), (-4875, -2005), (-1935, -4945), (1935, -4945),
        (4875, -2005), (7045, -2005), (7045, 2005), (4875, 2005),
        (1935, 4945), (-1935, 4945), (-4875, 2005), (-7045, 2005),
    ]
    k.extrude('Navy', plinth_poly, 38.0, TF(z=-40.0), bev=0.0)
    k.extrude('Navy', arena_poly, 36.0, TF(z=-36.0), bev=0.0, top_slot='Floor')

    # Protruding NE (+3360, -3360, yaw=-45) and SW (-3360, +3360, yaw=+135) Boss Alcove continuous floors (top flush at Z=0)
    alcove_local = [(-180, -560), (520, -560), (840, -240), (840, 240), (520, 560), (-180, 560)]
    alcove_plinth = [(-140, -640), (560, -640), (925, -275), (925, 275), (560, 640), (-140, 640)]
    for cx, cy, yaw in ((3360.0, -3360.0, -45.0), (-3360.0, 3360.0, 135.0)):
        k.extrude('Navy', alcove_plinth, 38.0, TF(x=cx, y=cy, z=-40.0, yaw=yaw), bev=0.0)
        k.extrude('Navy', alcove_local, 36.0, TF(x=cx, y=cy, z=-36.0, yaw=yaw), bev=0.0, top_slot='AlcoveFloor')

    # Crisp flush 45-deg architectural floor grooves aligned EXACTLY to tile-grid intersections (10.5*420=4410, 3.5*420=1470)
    for (x0, y0, x1, y1) in (
        (-4410, -1470, -1470, -4410), (1470, -4410, 4410, -1470),
        (4410, 1470, 1470, 4410), (-1470, 4410, -4410, 1470),
    ):
        _bar2d(k, 'Seam', x0, y0, x1, y1, 8.0, 0.35, z=0.0, bev=0.0, overshoot=0.0)


@builder('SM_KW_TacStudioGround', [S_TAC_BG], nanite=False)
def b_tac_studio(k):
    """Huge seamless cool-slate studio cyclorama ground receiving crisp wall drop shadows with zero horizon edge."""
    k.box('Backdrop', 320000, 320000, 30, TF(z=-70), bev=0.0)


@builder('SM_KW_TacWallOuter', [S_TAC_RED, S_TAC_NAVY], nanite=False)
def b_tac_wall_outer(k):
    """Unit-length (100 cm X) perimeter crimson monolith wall (96 cm thick, 375 cm tall) with stepped dark-navy plinth.
    Extruded along X with flat end caps so X-scaling never stretches or pinches the top bevels."""
    # Navy plinth: 122 cm wide, 42 cm tall, 2.5 cm top chamfer
    _extrude_x(k, 'Navy', [(-61, 0), (61, 0), (61, 39.5), (58.5, 42), (-58.5, 42), (-61, 39.5)], 100.0)
    # Crimson monolith: 96 cm wide, 375 cm tall, 3.5 cm top chamfer
    _extrude_x(k, 'Red', [(-48, 0), (48, 0), (48, 371.5), (44.5, 375), (-44.5, 375), (-48, 371.5)], 100.0)


@builder('SM_KW_TacWallInner', [S_TAC_RED, S_TAC_NAVY], nanite=False)
def b_tac_wall_inner(k):
    """Unit-length (100 cm X) interior tactical cover wall (86 cm thick, 295 cm tall) with dark-navy floor skirting."""
    _extrude_x(k, 'Navy', [(-51, 0), (51, 0), (51, 22.5), (49.5, 24), (-49.5, 24), (-51, 22.5)], 100.0)
    _extrude_x(k, 'Red', [(-43, 0), (43, 0), (43, 291.5), (39.5, 295), (-39.5, 295), (-43, 291.5)], 100.0)


@builder('SM_KW_TacCornerOuter', [S_TAC_RED, S_TAC_NAVY], nanite=False)
def b_tac_corner_outer(k):
    """Flush octagonal corner post matching 96 cm outer walls (apothem = 48.0 -> circumradius = 51.96) & 122 cm plinth."""
    k.prism('Navy', 66.0, 66.0, 42.0, 8, TF(), bev=2.0)
    k.prism('Red', 52.0, 52.0, 375.0, 8, TF(), bev=3.2)


@builder('SM_KW_TacCornerInner', [S_TAC_RED, S_TAC_NAVY], nanite=False)
def b_tac_corner_inner(k):
    """Flush square corner/end-cap post matching 86 cm interior walls (295 cm tall) with 102 cm skirting."""
    k.box('Navy', 102, 102, 24, TF(), bev=1.5)
    k.box('Red', 86, 86, 295, TF(), bev=3.2)


@builder('SM_KW_TacBossAlcove', [S_TAC_NAVY, S_TAC_DARK, S_TAC_RED, S_TAC_REDB], nanite=False)
def b_tac_boss_alcove(k):
    """Unified protruding octagonal dark-navy boss bay with continuous crimson exterior wrap & front/inner jamb crimson bars.
    Origin at doorway center; +X = outward from arena, Y = along chamfer wall. Door opening Y in [-300, +300] (6.0 m wide)."""
    h_wall = 425.0
    # Single unified C-octagonal navy fortress shell (strictly CCW so outward normals are guaranteed!)
    shell_poly = [
        (115, 300), (115, 425), (485, 425), (740, 170), (740, -170), (485, -425), (115, -425), (115, -300),
        (-48, -300), (-48, -560), (540, -560), (875, -225), (875, 225), (540, 560), (-48, 560), (-48, 300),
    ]
    k.extrude('Navy', shell_poly, h_wall, TF(z=0.0), bev=2.2)

    # Stepped dark-navy exterior base plinth around the protruding alcove perimeter (strictly CCW)
    plinth_poly = [
        (120, 296), (120, 415), (480, 415), (730, 165), (730, -165), (480, -415), (120, -415), (120, -296),
        (-54, -296), (-54, -600), (558, -600), (915, -243), (915, 243), (558, 600), (-54, 600), (-54, 296),
    ]
    k.extrude('Dark', plinth_poly, 44.0, TF(z=0.0), bev=1.5)

    # Continuous seamless crimson exterior armor cladding wrapping rear + angled rear corners + outer side walls (strictly CCW)
    # Sits cleanly above the 44 cm dark-navy plinth and stops at z=375 cm so the navy coping rim crowns the top!
    armor_poly = [
        (48, 558), (540, 558), (873, 225), (873, -225), (540, -558), (48, -558),
        (48, -586), (552, -586), (901, -237), (901, 237), (552, 586), (48, 586),
    ]
    k.extrude('Red', armor_poly, 331.0, TF(z=44.0), bev=1.8)

    # Iconic vertical crimson doorway jamb L-bars (single unified L-polygon per jamb — zero box-join seam!)
    for sy in (-1, 1):
        # CCW L-bracket hugging the arena-facing front corner + inner reveal of each doorway jamb
        if sy > 0:
            l_pts = [(-56, 294), (112, 294), (112, 306), (-44, 306), (-44, 368), (-56, 368)]
        else:
            l_pts = [(-56, -368), (-44, -368), (-44, -306), (112, -306), (112, -294), (-56, -294)]
        k.extrude('Red', l_pts, 368.0, TF(z=0.0), bev=1.2)


@builder('SM_KW_TacTurret', [S_TAC_NAVY, S_TAC_DARK, S_TAC_RED, S_TAC_REDB], nanite=False)
def b_tac_turret(k):
    """Sleek stepped square dark-navy & crimson tactical turret matching all 14 towers in the reference image."""
    # Stepped navy & crimson pedestal base
    k.box('Navy', 184, 184, 22, TF(z=0), bev=2.0)
    k.box('Red', 160, 160, 18, TF(z=20), bev=1.8)
    # Taller dark-navy lower armored column (reads predominantly dark-navy like reference!)
    k.box('Navy', 114, 114, 96, TF(z=36), bev=2.0)
    for sx in (-1, 1):
        for sy in (-1, 1):
            k.box('Dark', 24, 24, 90, TF(x=sx * 52, y=sy * 52, z=38), bev=1.2)
    # Subtle crimson side ribs on the lower column
    k.box('Red', 120, 22, 56, TF(z=54), bev=1.0)
    k.box('Red', 22, 120, 56, TF(z=54), bev=1.0)
    # Recessed dark neck collar
    k.box('Dark', 102, 102, 24, TF(z=130), bev=1.5)
    # Bold crimson armored upper turret head
    k.box('Red', 112, 112, 74, TF(z=152), bev=2.4)
    # Dark optical visor band + compact top cap
    k.box('Dark', 116, 72, 16, TF(z=188), bev=1.0)
    k.box('Dark', 72, 116, 16, TF(z=188), bev=1.0)
    k.box('Navy', 64, 64, 18, TF(z=224), bev=1.5)
    k.box('RedBright', 36, 36, 14, TF(z=240), bev=1.2)


@builder('SM_KW_TacSpawnPad', [S_TAC_RED, S_TAC_DARK, S_TAC_SPAWN], nanite=False)
def b_tac_spawnpad(k):
    """Refined flush recessed slate-navy square hero spawn pad framed with crisp crimson trim (272 x 272 cm)."""
    k.box('Red', 272, 272, 12, TF(z=0), bev=1.6)
    k.box('Dark', 238, 238, 11, TF(z=2.0), bev=0.8)
    k.box('SpawnInner', 218, 218, 12, TF(z=2.6), bev=1.0)


@builder('SM_KW_TacCenterLogo', [S_TAC_WHITE], nanite=False)
def b_tac_centerlogo(k):
    """Razor-sharp mitered pure white layered-V + diamond crown crest at center (0,0), pointing toward +Y in local space."""
    # Outer mitered V-shield (clean 10-vertex CCW polygon — zero box overlap notches!)
    outer_v = [
        (-310, -165), (-252, -223), (-252, 22), (0, 274), (252, 22),
        (252, -223), (310, -165), (310, 46), (0, 356), (-310, 46),
    ]
    k.extrude('White', outer_v, 2.4, TF(z=0.2), bev=0.25)

    # Inner nested mitered V-shield (uniform 62 cm channel gap inside outer V!)
    inner_v = [
        (-190, -145), (-134, -201), (-134, -20), (0, 114), (134, -20),
        (134, -201), (190, -145), (190, 4), (0, 194), (-190, 4),
    ]
    k.extrude('White', inner_v, 2.4, TF(z=0.2), bev=0.25)

    # Crisp top diamond/kite crown nestled cleanly inside the inner V pocket
    diamond = [(0, -245), (86, -152), (0, -58), (-86, -152)]
    k.extrude('White', diamond, 2.4, TF(z=0.2), bev=0.25)


@builder('SM_KW_TacEmblem_Diamond', [S_TAC_REDB, S_TAC_REDD], nanite=False)
def b_tac_emblem_diamond(k):
    """Single crisp sculpted geometric diamond <> wall relief in XZ, protruding +Y."""
    r, t, d = 108.0, 24.0, 14.5
    _relief_bar_xz(k, 0, r, r, 0, t, d)
    _relief_bar_xz(k, r, 0, 0, -r, t, d)
    _relief_bar_xz(k, 0, -r, -r, 0, t, d)
    _relief_bar_xz(k, -r, 0, 0, r, t, d)


@builder('SM_KW_TacEmblem_DoubleDiamond', [S_TAC_REDB, S_TAC_REDD], nanite=False)
def b_tac_emblem_dbldiamond(k):
    """Nested sculpted double-diamond wall relief (NW central bunker inner wall) in XZ, protruding +Y."""
    for r, t, d in ((102.0, 22.0, 14.5), (54.0, 17.0, 13.0)):
        _relief_bar_xz(k, 0, r, r, 0, t, d)
        _relief_bar_xz(k, r, 0, 0, -r, t, d)
        _relief_bar_xz(k, 0, -r, -r, 0, t, d)
        _relief_bar_xz(k, -r, 0, 0, r, t, d)


@builder('SM_KW_TacEmblem_DoubleChevron', [S_TAC_REDB, S_TAC_REDD], nanite=False)
def b_tac_emblem_dblchev(k):
    """Sculpted outward double chevron << >> wall relief (South outer long wall) in XZ, protruding +Y."""
    for sx in (-1, 1):
        for off in (40.0, 114.0):
            _relief_bar_xz(k, sx * off, 96.0, sx * (off + 68.0), 0.0, 24.0, 14.5)
            _relief_bar_xz(k, sx * (off + 68.0), 0.0, sx * off, -96.0, 24.0, 14.5)


@builder('SM_KW_TacEmblem_DoubleV', [S_TAC_REDB, S_TAC_REDD], nanite=False)
def b_tac_emblem_dblv(k):
    """Sculpted stacked double downward-V wall relief (SE central bunker & Red outer back wall) in XZ, protruding +Y."""
    # Upper wider V + nested lower V matching reference bunker emblem
    _relief_bar_xz(k, -112.0, 68.0, 0.0, -34.0, 24.0, 14.5)
    _relief_bar_xz(k, 112.0, 68.0, 0.0, -34.0, 24.0, 14.5)
    _relief_bar_xz(k, -80.0, 10.0, 0.0, -72.0, 22.0, 13.5)
    _relief_bar_xz(k, 80.0, 10.0, 0.0, -72.0, 22.0, 13.5)


@builder('SM_KW_TacCore', [S_TAC_NAVY, S_TAC_DARK, ('Team', M + 'MI_KW_TacCore_Red'), ('TeamHot', M + 'MI_KW_TacCore_Red')], nanite=False)
def b_tac_core(k):
    """Sleek low-profile armored octagonal team Ancient Core harmonized with the matte tactical red-and-navy aesthetic."""
    k.prism('Navy', 210, 188, 34, 8, TF(), bev=2.2)
    k.prism('Dark', 158, 136, 40, 8, TF(z=34), bev=2.0)
    k.ring('Team', 172, 186, 3.5, TF(z=34), steps=8)
    for i in range(4):
        a = i * 90 + 45
        x, y, _ = polar(128, a)
        k.box('Navy', 34, 34, 148, TF(x=x, y=y, z=48, yaw=a, pitch=10), bev=2.0)
        k.box('Team', 9, 9, 112, TF(x=x * 0.9, y=y * 0.9, z=66, yaw=a, pitch=10), bev=0.5)
    k.octa('TeamHot', 68, 98, TF(z=180))
    k.torus('Team', 108, 4.0, TF(z=180, roll=55), major=48, minor=6)


@builder('SM_KW_TacFloorRing', [S_TAC_DARK, ('Glow', M + 'MI_KW_TacRing_Cyan')], nanite=False)
def b_tac_floorring(k):
    """Whisper-subtle flush architectural tactical ground inlay (unit radius 100 cm, zero neon glare)."""
    k.ring('Dark', 92, 100, 0.8, TF(z=0.15), steps=48)
    k.ring('Glow', 94.5, 97.5, 1.1, TF(z=0.2), steps=48)


# =============================================================== build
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
        bs.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE if mode == 'complex'
                               else unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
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
    path = MESH + '/' + name
    if eal.does_asset_exist(path):
        sm = unreal.load_asset(path)
    else:
        opt = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        opt.enable_nanite = nanite
        opt.enable_collision = True
        opt.enable_recompute_normals = False
        opt.enable_recompute_tangents = True
        sm, outcome = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(m, path, opt)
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
    log('mesh', name, 'tris', unreal.GeometryScript_MeshQueries.get_num_triangle_i_ds(m), 'bounds', [round(v, 1) for v in (bb.min.x, bb.min.y, bb.min.z, bb.max.x, bb.max.y, bb.max.z)],
        'nanite', sm.get_editor_property('nanite_settings').enabled, 'slots', len(sm.get_editor_property('static_materials')))


args = [a for a in (sys.argv[1:] if len(sys.argv) > 1 else []) if a.startswith('SM_')]
for name in (args or list(BUILDERS.keys())):
    try:
        build(name)
    except Exception as ex:
        import traceback
        log('ERROR building', name, ex)
        traceback.print_exc()


# ---- perimeter GLB models: swap the glTF-generated materials for the arena PBR set, enable Nanite
GLB_SLOT_MAP = {
    'TechSlate': 'MI_KW_Metal_Slate', 'PCWorthNavy': 'MI_KW_Metal_Navy', 'NeonCyan': 'MI_KW_Glow_Cyan',
    'PCWorthRed': 'MI_KW_Glow_Red', 'TechTrim': 'MI_KW_Metal_SteelTrim',
}
if not args:
    for p in eal.list_assets(MODELS, recursive=True):
        a = unreal.load_asset(p)
        if not isinstance(a, unreal.StaticMesh):
            continue
        mats = a.get_editor_property('static_materials')
        new = []
        for sm in mats:
            key = str(sm.material_slot_name).split('_')[0]
            mi_name = GLB_SLOT_MAP.get(key)
            if mi_name:
                sm.set_editor_property('material_interface', unreal.load_asset(M + mi_name))
            new.append(sm)
        a.set_editor_property('static_materials', new)
        ns = a.get_editor_property('nanite_settings')
        ns.set_editor_property('enabled', True)
        a.set_editor_property('nanite_settings', ns)
        eal.save_asset(p)
        log('glb mesh', p, [(str(s.material_slot_name), s.material_interface.get_name()) for s in a.get_editor_property('static_materials')])
    # remove the now-unused glTF material instances
    for p in eal.list_assets(MODELS, recursive=True):
        a = unreal.load_asset(p)
        if isinstance(a, unreal.MaterialInstance):
            eal.delete_asset(p)

log('DONE a03_meshes')
