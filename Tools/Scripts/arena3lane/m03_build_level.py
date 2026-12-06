"""3-Lane Arena Step 3: Build /Game/KachiWars/Maps/L_Arena_3Lane from scratch.

Symmetrical 3-lane Dota 2-inspired futuristic cyberpunk sci-fi MOBA arena ([-7600, +7600] cm = 152 m x 152 m):
  - Radiant Citadel (SW, white/gold/cyan, Z=+120) & Dire Citadel (NE, obsidian/crimson, Z=+120)
  - 3 wet-reflective metallic alloy lanes (Top, Mid, Bot) at Z=0 with neon circuit trim & lane blast barriers
  - Sunken diagonal cyan/teal plasma-coolant river at Z=-180 with energy bridges & 10 smooth access ramps
  - 6 elevated high-ground jungle cliffside plateaus (Z=+220) with 14 walkable ramps, cyber-trees & KW.Foliage
  - 2 fortified sunken Boss Containment Pits, 2 hidden Secret Shop alcoves, 8 neutral camps, 2 Power Rune shrines
  - 22 Defense Tower pedestals & markers + all 3-lane gameplay markers for FKWArenaMarkers
  - UE 5.8 Lumen twilight moonlight + SkyAtmosphere + SkyLight + Volumetric HeightFog + Orbital Ring + Skyline
  - NavMeshBoundsVolume covering [-8200, +8200] + PlayerStart

Re-runnable: clears and rebuilds L_Arena_3Lane every run.
Run: .\Tools\kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/arena3lane/m03_build_level.py"
"""
import math
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else
                r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena3lane')
import unreal
from kw3l_common import *

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

STATIC = unreal.ComponentMobility.STATIC
MOVABLE = unreal.ComponentMobility.MOVABLE
M3 = MAT3L + '/'
ME = ENV_MI + '/'
MESH_NEW = MESH3L + '/'
MESH_ENV = ENV_MESH + '/'

# ==============================================================================
# Open / Create L_Arena_3Lane
# ==============================================================================
ensure_dir(ROOT + '/Maps')
if eal.does_asset_exist(MAP3L):
    ok = les.load_level(MAP3L)
    keep = (unreal.WorldSettings, unreal.Brush)
    n = 0
    for act in eas.get_all_level_actors():
        if isinstance(act, keep) and not isinstance(act, unreal.Volume):
            continue
        eas.destroy_actor(act)
        n += 1
    log('loaded existing', MAP3L, ok, 'cleared actors', n)
else:
    ok = les.new_level(MAP3L)
    log('new_level', MAP3L, ok)
if not ok:
    raise RuntimeError('could not open/create ' + MAP3L)

_count = {'actors': 0}


def _finish(a, label, folder, tags=None):
    if label:
        a.set_actor_label(label)
    if folder:
        a.set_folder_path(folder)
    if tags:
        a.set_editor_property('tags', [unreal.Name(t) for t in tags])
    _count['actors'] += 1
    return a


def resolve_mesh(path):
    if path.startswith('/'):
        return unreal.load_asset(path)
    obj = unreal.load_asset(MESH_NEW + path)
    if obj is None:
        obj = unreal.load_asset(MESH_ENV + path)
    return obj


def resolve_mat(path):
    if path.startswith('/'):
        return unreal.load_asset(path)
    obj = unreal.load_asset(M3 + path)
    if obj is None:
        obj = unreal.load_asset(ME + path)
    return obj


def sm(mesh, loc, yaw=0.0, scale=(1, 1, 1), label=None, folder='Arena3L', mats=None,
       shadow=True, collide=False, pitch=0.0, roll=0.0, cull=0.0, nav=None, tags=None):
    mesh_obj = resolve_mesh(mesh)
    if mesh_obj is None:
        raise RuntimeError('missing mesh: ' + mesh)
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc, unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw))
    a.set_actor_scale3d(unreal.Vector(*scale))
    c = a.static_mesh_component
    c.set_static_mesh(mesh_obj)
    c.set_editor_property('mobility', STATIC)
    for slot, mp in (mats or {}).items():
        mat_obj = resolve_mat(mp)
        if mat_obj is None:
            log('WARN missing mat', mp, 'for', label)
        else:
            c.set_material_by_name(slot, mat_obj)
    c.set_editor_property('cast_shadow', shadow)
    c.set_collision_profile_name('BlockAll' if collide else 'NoCollision')
    c.set_editor_property('can_ever_affect_navigation', collide if nav is None else nav)
    if cull > 0:
        c.set_editor_property('ld_max_draw_distance', cull)
    return _finish(a, label, folder, tags=tags)


def blocker(shape, loc, size, yaw=0.0, label=None):
    """Hidden-in-game WorldStatic BlockAll blocker that carves NavMesh and blocks FOW high-ground/wall LOS."""
    mesh = '/Engine/BasicShapes/Cube' if shape == 'box' else '/Engine/BasicShapes/Cylinder'
    a = eas.spawn_actor_from_class(
        unreal.StaticMeshActor,
        unreal.Vector(loc.x, loc.y, loc.z + size[2] * 0.5),
        unreal.Rotator(yaw=yaw),
    )
    a.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    a.set_actor_hidden_in_game(True)
    c = a.static_mesh_component
    c.set_static_mesh(unreal.load_asset(mesh))
    c.set_editor_property('mobility', STATIC)
    c.set_collision_profile_name('BlockAll')
    c.set_editor_property('can_ever_affect_navigation', True)
    try:
        c.set_editor_property('fill_collision_underneath_for_navmesh', True)
    except Exception:
        pass
    c.set_editor_property('cast_shadow', False)
    c.set_editor_property('affect_distance_field_lighting', False)
    c.set_editor_property('visible_in_ray_tracing', False)
    c.set_material(0, resolve_mat('MI_KW_Holo_Cyan'))
    return _finish(a, label, 'Collision')


def marker(tag, x, y, z=0.0, yaw=0.0):
    a = eas.spawn_actor_from_class(unreal.TargetPoint, V(x, y, z), unreal.Rotator(yaw=yaw))
    return _finish(a, tag, 'Markers', tags=[tag])


# Team material override dicts
RADIANT_MATS = {
    'BaseTop': 'MI_KW3L_Radiant_Deck',
    'BaseBody': 'MI_KW3L_Radiant_White',
    'BaseTrim': 'MI_KW3L_Radiant_Gold',
    'BaseGlow': 'MI_KW3L_Radiant_Glow',
    'BaseTeam': 'MI_KW3L_Radiant_TeamGlow',
}

DIRE_MATS = {
    'BaseTop': 'MI_KW3L_Dire_Deck',
    'BaseBody': 'MI_KW3L_Dire_Obsidian',
    'BaseTrim': 'MI_KW3L_Dire_Iron',
    'BaseGlow': 'MI_KW3L_Dire_Glow',
    'BaseTeam': 'MI_KW3L_Dire_TeamGlow',
}

# ==============================================================================
# 1. TERRAIN HALF-SLABS & SUNKEN PLASMA RIVER CANAL
# ==============================================================================
F = 'Arena3L/Terrain'
# SW (Red / Radiant) Z=0 half-slab
sm('SM_KW3L_HalfSlab', V(0, 0, 0), yaw=0.0, label='Terrain_HalfSlab_Radiant', folder=F, collide=True)
# NE (Blue / Dire) Z=0 half-slab (exact yaw=180 mirror with darker Dire jungle tint)
sm('SM_KW3L_HalfSlab', V(0, 0, 0), yaw=180.0, label='Terrain_HalfSlab_Dire', folder=F, collide=True,
   mats={'Jungle': 'MI_KW3L_WetAlloy_JungleDire', 'Cyan': 'MI_KW3L_Dire_Glow'})

# Walkable sunken river deck (Z=-180) + animated glowing cyan/teal plasma coolant (Z=-194)
sm('SM_KW3L_RiverFloor', V(0, 0, 0), label='River_WalkableFloor', folder=F, collide=True, shadow=False)
sm('SM_KW3L_PlasmaSurface', V(0, 0, 0), label='River_PlasmaCoolant', folder=F, collide=False, shadow=False)

# Translucent glowing energy bridges at Top (-6200,-6200) & Bot (+6200,+6200) corners (Z=0)
sm('SM_KW3L_EnergyBridge_Corner', V(-6200, -6200, 0), yaw=0.0, label='Bridge_TopCorner', folder=F, collide=True, shadow=False)
sm('SM_KW3L_EnergyBridge_Corner', V(6200, 6200, 0), yaw=180.0, label='Bridge_BotCorner', folder=F, collide=True, shadow=False)
# Illuminated Mid River energy crossing (Z=-180)
sm('SM_KW3L_MidCrossing', V(0, 0, Z_RIVER), yaw=0.0, label='Bridge_MidRiver', folder=F, collide=False, shadow=False)

# 10 Smooth Walkable River Access Ramps (Z=0 -> Z=-180, fitted into exact RIVER_BANK_UV pockets)
# Mid wide ramps (u=0, v=+-1120)
for team_name, sv, yaw, glow in (('Red', 1120.0, -45.0, 'MI_KW3L_Radiant_Glow'), ('Blue', -1120.0, 135.0, 'MI_KW3L_Dire_Glow')):
    rx, ry = uv_to_xy(0.0, sv)
    sm('SM_KW3L_Ramp_RiverMid', V(rx, ry, Z_RIVER), yaw=yaw, label=f'Ramp_RiverMid_{team_name}', folder=F,
       collide=True, mats={'Cyan': glow})

# 8 Jungle & Outer River ramps (u = -6600, -2150, +2150, +6600; v = +-1100)
for u_pos, tag_u in ((-6600.0, 'OuterNW'), (-2150.0, 'InnerNW'), (2150.0, 'InnerSE'), (6600.0, 'OuterSE')):
    for side, sv, yaw in (('Red', 1100.0, -45.0), ('Blue', -1100.0, 135.0)):
        rx, ry = uv_to_xy(u_pos, sv)
        sm('SM_KW3L_Ramp_RiverJungle', V(rx, ry, Z_RIVER), yaw=yaw, label=f'Ramp_River_{tag_u}_{side}', folder=F, collide=True)

# ==============================================================================
# 2. THREE MAIN LANES (TOP, MID, BOT) — WET-ALLOY ROAD DECKS & BLAST BARRIERS
# ==============================================================================
F = 'Arena3L/Lanes'


def road_run(x1, y1, x2, y2, label, team_glow='MI_KW_Conduit_Cyan', edge_glow='MI_KW_Glow_Cyan'):
    dx, dy = x2 - x1, y2 - y1
    ln = math.hypot(dx, dy)
    yaw = math.degrees(math.atan2(dy, dx))
    sm('SM_KW3L_RoadSegment', V((x1 + x2) * 0.5, (y1 + y2) * 0.5, 1.5), yaw=yaw, scale=(ln / 100.0, 1.0, 1.0),
       label=label, folder=F, shadow=False, mats={'TrimGlow': team_glow, 'EdgeGlow': edge_glow})


# Top Lane: Red west leg (-6200, 3100 -> -6200, -5300) & Blue north leg (-5300, -6200 -> 3100, -6200)
road_run(-6200, 3100, -6200, -5300, 'Road_Top_RedLeg', 'MI_KW3L_Radiant_Conduit', 'MI_KW3L_Radiant_Glow')
road_run(-5300, -6200, 3100, -6200, 'Road_Top_BlueLeg', 'MI_KW3L_Dire_Conduit', 'MI_KW3L_Dire_Glow')

# Bot Lane: Red south leg (-3100, 6200 -> 5300, 6200) & Blue east leg (6200, 5300 -> 6200, -3100)
road_run(-3100, 6200, 5300, 6200, 'Road_Bot_RedLeg', 'MI_KW3L_Radiant_Conduit', 'MI_KW3L_Radiant_Glow')
road_run(6200, 5300, 6200, -3100, 'Road_Bot_BlueLeg', 'MI_KW3L_Dire_Conduit', 'MI_KW3L_Dire_Glow')

# Mid Lane: Red diagonal (-3780, 3780 -> -810, 810) & Blue diagonal (810, -810 -> 3780, -3780)
road_run(-3780, 3780, -810, 810, 'Road_Mid_RedLeg', 'MI_KW3L_Radiant_Conduit', 'MI_KW3L_Radiant_Glow')
road_run(810, -810, 3780, -3780, 'Road_Mid_BlueLeg', 'MI_KW3L_Dire_Conduit', 'MI_KW3L_Dire_Glow')

# Reinforced Lane Blast Barriers (placed with generous jungle entry gaps, plus matching hidden blockers!)
def lane_barrier(x, y, yaw, label, glow='MI_KW_Glow_Cyan', add_blocker=True):
    sm('SM_KW3L_LaneBarrier', V(x, y, 0.0), yaw=yaw, label=label, folder=F + '/Barriers', mats={'Glow': glow}, cull=18000)
    if add_blocker:
        blocker('box', V(x, y, 0.0), (390.0, 56.0, 120.0), yaw=yaw, label='Block_' + label)


# Top & Bot inner lane barriers (leave clean 12-16 m openings into jungle valleys & ramps)
for y in (-4800, -3400, -1800, 200, 2100):
    lane_barrier(-5560, y, 90.0, f'Barrier_TopW_{y}', 'MI_KW3L_Radiant_Glow')
    lane_barrier(5560, -y, 90.0, f'Barrier_BotE_{-y}', 'MI_KW3L_Dire_Glow')
for x in (-4800, -3400, -1800, 200, 2100):
    lane_barrier(x, -5560, 0.0, f'Barrier_TopN_{x}', 'MI_KW3L_Dire_Glow')
    lane_barrier(-x, 5560, 0.0, f'Barrier_BotS_{-x}', 'MI_KW3L_Radiant_Glow')
# Mid lane border barriers (flanking T1/T2 stretches, clear of jungle ramps)
for d in (1950, 2750):
    for side_u in (-640, 640):
        # Red mid
        rx, ry = uv_to_xy(side_u, d * SQRT2)
        lane_barrier(rx, ry, -45.0, f'Barrier_MidR_{d}_{side_u}', 'MI_KW3L_Radiant_Glow')
        # Blue mid
        bx, by = uv_to_xy(-side_u, -d * SQRT2)
        lane_barrier(bx, by, 135.0, f'Barrier_MidB_{d}_{side_u}', 'MI_KW3L_Dire_Glow')

# ==============================================================================
# 3. RADIANT (RED, SW) & DIRE (BLUE, NE) ELEVATED BASE CITADELS (Z = +120)
# ==============================================================================
base_cx, base_cy = poly_centroid(BASE_DECK_POLY_RED)

BASES = [
    dict(team='Red', arch='Radiant', sign=1, yaw=0.0, mats=RADIANT_MATS,
         glow='MI_KW3L_Radiant_Glow', team_glow='MI_KW_Glow_Red', team_hot='MI_KW_GlowHot_Red'),
    dict(team='Blue', arch='Dire', sign=-1, yaw=180.0, mats=DIRE_MATS,
         glow='MI_KW3L_Dire_Glow', team_glow='MI_KW_Glow_Blue', team_hot='MI_KW_GlowHot_Blue'),
]

for b in BASES:
    t, s, yaw_b, bm = b['team'], b['sign'], b['yaw'], b['mats']
    FB = f'Arena3L/Base_{t}_{b["arch"]}'

    # Main elevated Citadel platform (Z = +120)
    sm('SM_KW3L_BaseDeck', V(s * base_cx, s * base_cy, 0.0), yaw=yaw_b, label=f'BaseDeck_{t}', folder=FB, collide=True, mats=bm)

    # 3 Base Entry Ramps (Top, Bot, Mid) + Citadel Laser-Gate Archways
    # Top exit (Red: (-6100, 3500) yaw=-90; Blue: (3500, -6100) yaw=180 -> wait: sign=-1 mirrors (-6100,3500) to (+6100,-3500) which is Blue Bot!)
    ramps_red = [
        ('Top', (-6100, 3500), -90.0),
        ('Bot', (-3500, 6100), 0.0),
        ('Mid', (-4100, 4100), -45.0),
    ]
    for rname, (rx, ry), ryaw in ramps_red:
        # Mirroring (-6100,3500) by -1 gives (+6100,-3500) which is Blue's Bot lane exit; label properly!
        actual_lane = rname if s > 0 else ({'Top': 'Bot', 'Bot': 'Top', 'Mid': 'Mid'}[rname])
        px, py = s * rx, s * ry
        pyaw = ryaw if s > 0 else (ryaw + 180.0)
        sm('SM_KW3L_Ramp_Base', V(px, py, 0.0), yaw=pyaw, label=f'BaseRamp_{t}_{actual_lane}', folder=FB, collide=True, mats=bm)
        sm('SM_KW3L_BaseGateArch', V(px, py, Z_BASE), yaw=pyaw, label=f'BaseGate_{t}_{actual_lane}', folder=FB, mats=bm)
        # Gate pillar blockers (flank the 11 m opening cleanly without blocking the ramp!)
        rad = math.radians(pyaw)
        for sy_p in (-620.0, 620.0):
            gx = px - sy_p * math.sin(rad)
            gy = py + sy_p * math.cos(rad)
            blocker('box', V(gx, gy, Z_BASE), (190.0, 160.0, 560.0), yaw=pyaw, label=f'Block_GatePillar_{t}_{actual_lane}')

    # Solid Base Perimeter Walls between the 3 gates (so enemies must assault through Top/Mid/Bot high-ground ramps!)
    # Red north wall segment between Top gate (-5480, 3500) & Mid corner (-4700, 3500) -> length 780 cm
    # Red east wall segment between Mid corner (-3500, 4700) & Bot gate (-3500, 5480) -> length 780 cm
    # Red outer wing wall left of Top gate (-7200..-6720, 3500) & below Bot gate (-3500, 6720..7200)
    wall_segs_red = [
        ((-5090, 3500), 780.0, 0.0, 'NorthInner'),
        ((-6960, 3500), 480.0, 0.0, 'NorthOuter'),
        ((-3500, 5090), 780.0, 90.0, 'EastInner'),
        ((-3500, 6960), 480.0, 90.0, 'EastOuter'),
    ]
    for (wx, wy), wlen, wyaw, wtag in wall_segs_red:
        sm('SM_KW3L_PerimeterWall', V(s * wx, s * wy, Z_BASE), yaw=wyaw + yaw_b, scale=(wlen / 800.0, 0.65, 0.52),
           label=f'BaseWall_{t}_{wtag}', folder=FB, mats={'Glow': b['glow'], 'Navy': bm['BaseBody'], 'Trim': bm['BaseTrim']})
        blocker('box', V(s * wx, s * wy, Z_BASE), (wlen, 150.0, 420.0), yaw=wyaw + yaw_b, label=f'Block_BaseWall_{t}_{wtag}')

    # Central Energy Core Pedestal at KW.Core.{Red,Blue} (+-5600, -+5600, 120)
    cx_c, cy_c = s * -5600.0, s * 5600.0
    sm('SM_KW3L_CorePedestal', V(cx_c, cy_c, Z_BASE), yaw=-45.0 if s > 0 else 135.0,
       label=f'BaseCorePedestal_{t}', folder=FB, mats=bm)
    blocker('cyl', V(cx_c, cy_c, Z_BASE), (760.0, 760.0, 680.0), label=f'Block_Core_{t}')

    # Healing Fountain Deck at KW.Fountain.{Red,Blue} (+-6600, -+6600, 120)
    fx_c, fy_c = s * -6600.0, s * 6600.0
    sm('SM_KW_Fountain', V(fx_c, fy_c, Z_BASE), yaw=-45.0 if s > 0 else 135.0, scale=(1.35, 1.35, 1.0),
       label=f'BaseFountain_{t}', folder=FB, shadow=False, mats={'Team': b['glow']})

    # Base Shop Kiosk at KW.Shop.{Red,Blue} (+-6400, -+6200, 120)
    sx_c, sy_c = s * -6400.0, s * 6200.0
    sm('SM_KW_ShopKiosk', V(sx_c, sy_c, Z_BASE), yaw=-45.0 if s > 0 else 135.0,
       label=f'BaseShopKiosk_{t}', folder=FB)
    blocker('cyl', V(sx_c, sy_c, Z_BASE), (160.0, 160.0, 220.0), label=f'Block_BaseShop_{t}')

    # 6 Laser-Grid Barracks structures across Top / Mid / Bot exits (clear of lanes & lane waypoints!)
    barracks_red = [
        ('Top_Melee', (-6580, 4560), -90.0),
        ('Top_Range', (-5280, 4420), -90.0),
        ('Mid_Melee', (-5120, 4340), -45.0),
        ('Mid_Range', (-4340, 5120), -45.0),
        ('Bot_Melee', (-4420, 5280), 0.0),
        ('Bot_Range', (-4560, 6580), 0.0),
    ]
    for bname, (bx, by), byaw in barracks_red:
        px, py = s * bx, s * by
        pyaw = byaw if s > 0 else (byaw + 180.0)
        sm('SM_KW3L_Barracks', V(px, py, Z_BASE), yaw=pyaw, label=f'Barracks_{t}_{bname}', folder=FB, mats=bm)
        blocker('box', V(px, py, Z_BASE), (340.0, 270.0, 340.0), yaw=pyaw, label=f'Block_Barracks_{t}_{bname}')

# ==============================================================================
# 4. 22 DEFENSE TOWER PEDESTALS (UNDER EVERY KW.Tower.* MARKER)
# ==============================================================================
F = 'Arena3L/Towers'
for tag, (tx, ty, tz), tyaw in get_all_markers():
    if not tag.startswith('KW.Tower.'):
        continue
    is_red = '.Red.' in tag
    sm('SM_KW3L_TowerPedestal', V(tx, ty, tz), yaw=tyaw, label='Pedestal_' + tag.replace('KW.', ''),
       folder=F, mats=RADIANT_MATS if is_red else DIRE_MATS)

# ==============================================================================
# 5. HIGH-TECH JUNGLE: 6 ELEVATED PLATEAUS (Z=+220) + 14 WALKABLE RAMPS
# ==============================================================================
F = 'Arena3L/Jungle'
plateaus_spec = [
    ('Inner', 'SM_KW3L_Plateau_Inner', PLATEAU_INNER_RED),
    ('Outer', 'SM_KW3L_Plateau_Outer', PLATEAU_OUTER_RED),
    ('Lookout', 'SM_KW3L_Plateau_Lookout', PLATEAU_LOOKOUT_RED),
]
for pname, mesh_name, poly in plateaus_spec:
    cx, cy = poly_centroid(poly)
    # Red side (Radiant cyan glow)
    sm(mesh_name, V(cx, cy, 0.0), yaw=0.0, label=f'Plateau_{pname}_Red', folder=F, collide=True,
       mats={'Glow': 'MI_KW3L_Radiant_Glow'})
    # Blue side (exact yaw=180 mirror, Dire crimson glow)
    sm(mesh_name, V(-cx, -cy, 0.0), yaw=180.0, label=f'Plateau_{pname}_Blue', folder=F, collide=True,
       mats={'Glow': 'MI_KW3L_Dire_Glow', 'Cliff': 'MI_KW3L_WetAlloy_JungleDire'})

# 7 Red cliff ramps + 7 mirrored Blue cliff ramps (high-point on plateau edge -> low-point on Z=0 floor)
cliff_ramps_red = [
    ('Inner_South', (-4725, 2660), 105.0),
    ('Inner_Mid', (-3100, 1150), 40.0),
    ('Inner_North', (-4100, -50), -90.0),
    ('Outer_South', (-3820, -900), 45.0),
    ('Outer_NW', (-4900, -3370), -90.0),
    ('Lookout_West', (-950, 3700), 180.0),
    ('Lookout_South', (750, 5050), 90.0),
]
for rname, (rx, ry), ryaw in cliff_ramps_red:
    sm('SM_KW3L_Ramp_Cliff', V(rx, ry, 0.0), yaw=ryaw, label=f'Ramp_Cliff_Red_{rname}', folder=F,
       collide=True, mats={'Cyan': 'MI_KW3L_Radiant_Glow'})
    sm('SM_KW3L_Ramp_Cliff', V(-rx, -ry, 0.0), yaw=ryaw + 180.0, label=f'Ramp_Cliff_Blue_{rname}', folder=F,
       collide=True, mats={'Cyan': 'MI_KW3L_Dire_Glow'})

# ==============================================================================
# 6. BOSS CONTAINMENT PITS, SECRET SHOP ALCOVES, RUNE SHRINES, NEUTRAL CAMPS
# ==============================================================================
F = 'Arena3L/Landmarks'

# 2 Fortified Sunken River Boss Containment Pits (Z=-180, open blast doorway facing center)
for bname, bx, by, byaw, prim, acc in (
    ('NorthTitan', -2800, -2800, 45.0, 'MI_KW_Glow_Violet', 'MI_KW_Glow_Red'),
    ('SouthWarlord', 2800, 2800, -135.0, 'MI_KW_Glow_Orange', 'MI_KW_Glow_DeepRed'),
):
    sm('SM_KW3L_BossContainmentPit', V(bx, by, Z_RIVER), yaw=byaw, label=f'BossPit_{bname}', folder=F,
       mats={'Primary': prim, 'Accent': acc})
    # Curved solid wall blockers matching the 270-deg blast walls (degrees 48..312 around local +X)
    # Leaves the +X doorway (-42..+42 deg) WIDE OPEN for NavMesh while blocking outside access & FOW LOS!
    for seg in range(11):
        ang_local = 55.0 + seg * 25.0  # 55..305 deg
        ang_world = math.radians(byaw + ang_local)
        wx = bx + 642.0 * math.cos(ang_world)
        wy = by + 642.0 * math.sin(ang_world)
        blocker('box', V(wx, wy, Z_RIVER), (125.0, 290.0, 390.0), yaw=byaw + ang_local,
                label=f'Block_BossPitWall_{bname}_{seg}')

# 2 Hidden Black-Market Secret Shop Alcoves (high ground Z=+220)
for sname, sx, sy, syaw in (('West', -4500, -1400, 45.0), ('East', 4500, 1400, -135.0)):
    sm('SM_KW3L_SecretShopAlcove', V(sx, sy, Z_CLIFF), yaw=syaw, label=f'SecretShop_{sname}', folder=F)
    sm('SM_KW_HoloRing', V(sx, sy, Z_CLIFF + 4.0), scale=(7.2, 7.2, 1.0), label=f'SecretShop_Range_{sname}',
       folder=F, shadow=False, mats={'Holo': 'MI_KW_HoloRange_Gold'})
    rad = math.radians(syaw)
    # Block the back shelter wall & counter cleanly while keeping interaction ring walkable
    bx = sx - 195.0 * math.cos(rad)
    by = sy - 195.0 * math.sin(rad)
    blocker('box', V(bx, by, Z_CLIFF), (130.0, 470.0, 320.0), yaw=syaw, label=f'Block_SecretShopBack_{sname}')
    blocker('cyl', V(sx - 15.0 * math.cos(rad), sy - 15.0 * math.sin(rad), Z_CLIFF), (190.0, 190.0, 120.0),
            label=f'Block_SecretShopCounter_{sname}')

# 2 Power Rune Shrines in the Sunken River (Z=-180)
for rname, rx, ry, ryaw in (('North', -1200, -1200, 45.0), ('South', 1200, 1200, -135.0)):
    sm('SM_KW_RuneShrine', V(rx, ry, Z_RIVER), yaw=ryaw, label=f'RuneShrine_{rname}', folder=F)
    blocker('cyl', V(rx, ry, Z_RIVER), (160.0, 160.0, 80.0), label=f'Block_RuneShrine_{rname}')

# 8 High-Tech Jungle Neutral Camp Sigils (tinted by difficulty tier)
CAMP_TIERS = {
    'RedSmall': 1, 'BlueSmall': 1,
    'RedMed': 2, 'BlueMed': 2,
    'RedLarge': 3, 'BlueLarge': 3,
    'RedAncient': 4, 'BlueAncient': 4,
}
TIER_GLOW = {
    1: 'MI_KW_GlowDim_Emerald',
    2: 'MI_KW_GlowDim_Cyan',
    3: 'MI_KW_GlowDim_Gold',
    4: 'MI_KW_GlowDim_Orange',
}
for tag, (cx, cy, cz), _ in get_all_markers():
    if not tag.startswith('KW.Camp3L.'):
        continue
    cid = tag.split('.')[-1]
    tier = CAMP_TIERS[cid]
    sm('SM_KW_CampSigil', V(cx, cy, cz + 1.0), yaw=(cx * 0.03 + cy * 0.05) % 120.0,
       label='CampSigil_' + cid, folder=F + '/Camps', shadow=False, mats={'Tier': TIER_GLOW[tier]})

# ==============================================================================
# 7. BIOMECHANICAL CYBER-TREES & GLOWING ENERGY-SHIELD FOLIAGE (KW.Foliage)
# ==============================================================================
F_TREES = 'Arena3L/Jungle/Trees'
F_FOL = 'Arena3L/Jungle/Foliage'

# Red-side cyber-trees (x, y, z, scale) — mirrored to Blue side automatically!
# Carefully placed along plateau rims, lane shoulders, and jungle choke points (NEVER blocking ramps/camps/markers!)
TREES_RED = [
    # Around Plateau R1 (Inner high ground Z=+220)
    (-5080, 180, Z_CLIFF, 1.15), (-5100, 1450, Z_CLIFF, 1.05), (-5050, 2320, Z_CLIFF, 1.20),
    (-3450, 120, Z_CLIFF, 1.10), (-3180, 1880, Z_CLIFF, 1.00), (-3950, 2680, Z_CLIFF, 1.15),
    # Around Plateau R2 (Outer high ground Z=+220)
    (-5180, -1100, Z_CLIFF, 1.10), (-5180, -2100, Z_CLIFF, 1.20), (-5180, -3320, Z_CLIFF, 1.05),
    (-4150, -2450, Z_CLIFF, 1.15), (-3900, -1550, Z_CLIFF, 1.00),
    # Around Plateau R3 (Lookout high ground Z=+220)
    (-520, 2620, Z_CLIFF, 1.15), (420, 2850, Z_CLIFF, 1.10), (1720, 4180, Z_CLIFF, 1.20),
    (1380, 4820, Z_CLIFF, 1.05), (-600, 4820, Z_CLIFF, 1.10), (-820, 3150, Z_CLIFF, 1.00),
    # Low-ground jungle valleys & choke points (Z=0)
    (-2650, 3950, 0.0, 1.15), (-2580, 5180, 0.0, 1.10), (-1320, 5200, 0.0, 1.05),
    (-2850, 5150, 0.0, 1.20), (-3050, 3350, 0.0, 1.00), (-2150, 3150, 0.0, 1.10),
    (-5250, 3180, 0.0, 1.05), (-5300, -4550, 0.0, 1.20), (-4150, -4850, 0.0, 1.15),
    (-1900, 5250, 0.0, 1.10), (2600, 5200, 0.0, 1.15), (3650, 5150, 0.0, 1.20),
    # Scenic trees framing Red Base exterior flanks
    (-7080, 2400, 0.0, 1.25), (-7080, -600, 0.0, 1.20), (-7080, -3800, 0.0, 1.25),
    (-2400, 7080, 0.0, 1.25), (800, 7080, 0.0, 1.20), (4000, 7080, 0.0, 1.25),
]

for idx, (tx, ty, tz, sc) in enumerate(TREES_RED):
    yaw_t = (idx * 53.0) % 360.0
    # Red / Radiant emerald-cyan cyber tree
    sm('SM_KW3L_CyberTree', V(tx, ty, tz), yaw=yaw_t, scale=(sc, sc, sc),
       label=f'CyberTree_Red_{idx:02d}', folder=F_TREES, cull=22000,
       mats={'Canopy': 'MI_KW3L_Foliage_Radiant', 'Vein': 'MI_KW3L_Radiant_Glow'})
    blocker('cyl', V(tx, ty, tz), (95.0 * sc, 95.0 * sc, 240.0), label=f'Block_Tree_R_{idx:02d}')
    # Blue / Dire violet-crimson cyber tree (mirrored)
    sm('SM_KW3L_CyberTree', V(-tx, -ty, tz), yaw=(yaw_t + 180.0) % 360.0, scale=(sc, sc, sc),
       label=f'CyberTree_Blue_{idx:02d}', folder=F_TREES, cull=22000,
       mats={'Canopy': 'MI_KW3L_Foliage_Dire', 'Vein': 'MI_KW3L_Dire_Glow'})
    blocker('cyl', V(-tx, -ty, tz), (95.0 * sc, 95.0 * sc, 240.0), label=f'Block_Tree_B_{idx:02d}')

# Glowing Energy-Shield Foliage Clusters (tagged KW.Foliage! NoCollision so heroes can step inside to juke/hide!)
FOLIAGE_RED = [
    # Mid lane river bank ambush bushes
    (-1950, 950, 0.0, 1.1), (-950, 1950, 0.0, 1.1),
    # Top & Bot lane juke pockets
    (-5420, -1100, 0.0, 1.15), (-5420, 2600, 0.0, 1.1),
    (1100, 5420, 0.0, 1.15), (-2600, 5420, 0.0, 1.1),
    # High-ground plateau ambush bushes (Z=+220)
    (-3550, 750, Z_CLIFF, 1.15), (-4550, 1850, Z_CLIFF, 1.1),
    (-4200, -1950, Z_CLIFF, 1.15), (-4900, -2050, Z_CLIFF, 1.05),
    (150, 3450, Z_CLIFF, 1.15), (1050, 4250, Z_CLIFF, 1.15),
    # River bank & jungle choke stealth pockets
    (-3200, -450, 0.0, 1.15), (-1550, 4250, 0.0, 1.1),
    (-3450, -3450, Z_RIVER, 1.05), (-1850, -1050, 0.0, 1.1),
]
for idx, (fx, fy, fz, sc) in enumerate(FOLIAGE_RED):
    yaw_f = (idx * 37.0) % 360.0
    sm('SM_KW3L_ShieldFoliage', V(fx, fy, fz), yaw=yaw_f, scale=(sc, sc, sc),
       label=f'ShieldFoliage_Red_{idx:02d}', folder=F_FOL, shadow=False, collide=False,
       mats={'Shield': 'MI_KW3L_Foliage_Radiant', 'Core': 'MI_KW_Glow_Emerald'},
       tags=['KW.Foliage'])
    sm('SM_KW3L_ShieldFoliage', V(-fx, -fy, fz), yaw=(yaw_f + 180.0) % 360.0, scale=(sc, sc, sc),
       label=f'ShieldFoliage_Blue_{idx:02d}', folder=F_FOL, shadow=False, collide=False,
       mats={'Shield': 'MI_KW3L_Foliage_Dire', 'Core': 'MI_KW_Glow_Violet'},
       tags=['KW.Foliage'])

# ==============================================================================
# 8. PERIMETER WALLS, DISTANT SKYLINE MEGATOWERS & ORBITAL MEGASTRUCTURE RING
# ==============================================================================
F_PERIM = 'Arena3L/Perimeter'
# Perimeter walls wrapping +-7680 cm (20 segments of 800 cm per side -> spans -7600..+7600 cleanly!)
for i in range(-9, 10):
    pos = i * 800.0
    # North (Y=-7680), South (Y=+7680), West (X=-7680), East (X=+7680)
    sm('SM_KW3L_PerimeterWall', V(pos, -7680, -40), yaw=0.0, label=f'PerimWall_N_{i}', folder=F_PERIM,
       mats={'Glow': 'MI_KW3L_Dire_Glow' if pos > -2000 else 'MI_KW_Glow_Cyan'})
    sm('SM_KW3L_PerimeterWall', V(pos, 7680, -40), yaw=180.0, label=f'PerimWall_S_{i}', folder=F_PERIM,
       mats={'Glow': 'MI_KW3L_Radiant_Glow' if pos < 2000 else 'MI_KW_Glow_Cyan'})
    sm('SM_KW3L_PerimeterWall', V(-7680, pos, -40), yaw=90.0, label=f'PerimWall_W_{i}', folder=F_PERIM,
       mats={'Glow': 'MI_KW3L_Radiant_Glow' if pos > -2000 else 'MI_KW_Glow_Cyan'})
    sm('SM_KW3L_PerimeterWall', V(7680, pos, -40), yaw=-90.0, label=f'PerimWall_E_{i}', folder=F_PERIM,
       mats={'Glow': 'MI_KW3L_Dire_Glow' if pos < 2000 else 'MI_KW_Glow_Cyan'})

# Solid perimeter blockers completely inside NavMeshBoundsVolume (+-8200)
blocker('box', V(0, -7680, -260), (15600.0, 260.0, 1100.0), label='Block_Perim_North')
blocker('box', V(0, 7680, -260), (15600.0, 260.0, 1100.0), label='Block_Perim_South')
blocker('box', V(-7680, 0, -260), (260.0, 15600.0, 1100.0), label='Block_Perim_West')
blocker('box', V(7680, 0, -260), (260.0, 15600.0, 1100.0), label='Block_Perim_East')

# Distant Cyberpunk Skyline Megatowers outside the arena perimeter (dramatic horizon silhouettes!)
F_SKY = 'Arena3L/Skyline'
for i in range(24):
    ang = i * 15.0 + 7.5
    rad = math.radians(ang)
    dist = 11200.0 + (i % 3) * 2400.0
    sx, sy = dist * math.cos(rad), dist * math.sin(rad)
    sc_xy = 1.0 + (i % 4) * 0.35
    sc_z = 0.85 + ((i * 7) % 5) * 0.35
    glow_m = 'MI_KW3L_Radiant_Glow' if (sy - sx) > 0 else 'MI_KW3L_Dire_Glow'
    if i % 4 == 0:
        glow_m = 'MI_KW_Glow_Cyan'
    sm('SM_KW3L_SkyTower', V(sx, sy, -1800.0), yaw=ang, scale=(sc_xy, sc_xy, sc_z),
       label=f'SkyTower_{i:02d}', folder=F_SKY, shadow=False, mats={'Glow': glow_m})

# Colossal Distant Orbital Megastructure Ring arcing high across the twilight sky!
sm('SM_KW3L_OrbitalRing', V(4000, -14000, 15500), yaw=28.0, pitch=24.0, roll=-18.0,
   scale=(1.35, 1.35, 1.35), label='Orbital_MegastructureRing_Main', folder=F_SKY, shadow=False)
sm('SM_KW3L_OrbitalRing', V(-8000, -20000, 21000), yaw=-15.0, pitch=38.0, roll=22.0,
   scale=(1.65, 1.65, 0.9), label='Orbital_MegastructureRing_Outer', folder=F_SKY, shadow=False,
   mats={'Glow': 'MI_KW_Glow_Violet'})

# ==============================================================================
# 9. UE 5.8 LUMEN LIGHTING, SKY ATMOSPHERE, VOLUMETRIC FOG & POST-PROCESS
# ==============================================================================
F_LIT = 'Lighting'


def setp(obj, names, value):
    for n_ in (names if isinstance(names, (list, tuple)) else [names]):
        try:
            obj.set_editor_property(n_, value)
            return True
        except Exception:
            pass
    log('WARN prop not found', names)
    return False


# SkyAtmosphere (real physical twilight scattering!)
sa = eas.spawn_actor_from_class(unreal.SkyAtmosphere, V(0, 0, 0))
sac = sa.get_component_by_class(unreal.SkyAtmosphereComponent)
setp(sac, 'rayleigh_scattering', lin('#102D5E'))
setp(sac, 'mie_scattering_scale', 0.008)
setp(sac, 'mie_anisotropy', 0.78)
_finish(sa, 'SkyAtmosphere_Twilight', F_LIT)

# Subtle star-horizon SkyDome far outside everything so deep zenith stays crisp twilight navy
sky_dome = sm(MESH_ENV + 'SM_KW_SkyDome', V(0, 0, 0), scale=(12000, 12000, 12000),
              label='SkyDome_Fallback', folder=F_LIT, shadow=False)
sky_dome.static_mesh_component.set_editor_property('affect_distance_field_lighting', False)


def dir_light(label, yaw, pitch, lux, color, shadows, atmo_sun=False):
    a = eas.spawn_actor_from_class(unreal.DirectionalLight, V(0, 0, 6000), unreal.Rotator(yaw=yaw, pitch=pitch))
    c = a.light_component
    c.set_editor_property('intensity', lux)
    c.set_editor_property('light_color', hexcolor(color))
    c.set_editor_property('cast_shadows', shadows)
    c.set_editor_property('mobility', MOVABLE)
    c.set_editor_property('atmosphere_sun_light', atmo_sun)
    return _finish(a, label, F_LIT)


# Moody twilight moonlight key light (casts crisp dramatic Lumen shadows across cliffs & towers)
KEY = dir_light('Key_TwilightMoonlight', -128.0, -44.0, 5.2, '#CFE4FF', True, atmo_sun=True)
KEY.light_component.set_editor_property('light_source_angle', 1.6)
# Radiant warm-cyan fill & Dire crimson rim
FILL = dir_light('Fill_RadiantCyan', 42.0, -28.0, 1.5, '#38A8FF', False)
RIM = dir_light('Rim_DireCrimson', -52.0, -22.0, 1.1, '#FF3B4F', False)
for d, prio in ((KEY, 1), (FILL, 0), (RIM, 0)):
    try:
        d.light_component.set_editor_property('forward_shading_priority', prio)
    except Exception:
        pass

# Real-time SkyLight
sl = eas.spawn_actor_from_class(unreal.SkyLight, V(0, 0, 4000))
slc = sl.light_component
slc.set_editor_property('mobility', MOVABLE)
slc.set_editor_property('real_time_capture', True)
slc.set_editor_property('source_type', unreal.SkyLightSourceType.SLS_CAPTURED_SCENE)
slc.set_editor_property('intensity', 1.15)
slc.set_editor_property('lower_hemisphere_is_black', False)
slc.set_editor_property('lower_hemisphere_color', lin('#0A1C30'))
_finish(sl, 'SkyLight_Twilight', F_LIT)

# ExponentialHeightFog with Volumetric Fog hovering low over the sunken river & jungle
fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, V(0, 0, -160))
fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
setp(fc, 'fog_density', 0.016)
setp(fc, 'fog_height_falloff', 0.24)
setp(fc, 'start_distance', 1800.0)
setp(fc, 'fog_max_opacity', 0.85)
setp(fc, ['fog_inscattering_luminance', 'fog_inscattering_color'], lin('#0B2238'))
setp(fc, ['enable_volumetric_fog', 'volumetric_fog', 'b_enable_volumetric_fog'], True)
setp(fc, 'volumetric_fog_scattering_distribution', 0.42)
setp(fc, 'volumetric_fog_extinction_scale', 0.85)
setp(fc, 'volumetric_fog_albedo', unreal.Color(r=140, g=215, b=245, a=255))
setp(fc, 'volumetric_fog_distance', 15000.0)
_finish(fog, 'VolumetricFog_RiverJungle', F_LIT)

# Unbound PostProcessVolume: Lumen GI + Lumen Reflections + Bloom + Filmic Twilight Grade
ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, V(0, 0, 500))
ppv.set_editor_property('unbound', True)
ppv.set_editor_property('priority', 0.0)
s = ppv.settings


def pp(name, value):
    try:
        s.set_editor_property('override_' + name, True)
    except Exception:
        pass
    try:
        s.set_editor_property(name, value)
    except Exception as ex:
        log('WARN pp', name, ex)


pp('auto_exposure_method', unreal.AutoExposureMethod.AEM_MANUAL)
pp('auto_exposure_apply_physical_camera_exposure', False)
pp('auto_exposure_bias', 0.15)
pp('bloom_method', unreal.BloomMethod.BM_SOG)
pp('bloom_intensity', 0.72)
pp('bloom_threshold', -1.0)
pp('vignette_intensity', 0.34)
pp('film_slope', 0.88)
pp('film_toe', 0.54)
pp('film_shoulder', 0.26)
pp('color_saturation', unreal.Vector4(1.08, 1.08, 1.12, 1.0))
pp('color_contrast', unreal.Vector4(1.05, 1.05, 1.06, 1.0))
pp('scene_fringe_intensity', 0.12)
pp('dynamic_global_illumination_method', unreal.DynamicGlobalIlluminationMethod.LUMEN)
pp('reflection_method', unreal.ReflectionMethod.LUMEN)
pp('lumen_scene_lighting_quality', 1.0)
pp('lumen_final_gather_quality', 1.5)
pp('lumen_scene_detail', 1.5)
pp('lumen_reflection_quality', 1.2)
pp('lumen_surface_cache_resolution', 1.0)
pp('lumen_max_trace_distance', 16000.0)
pp('local_exposure_highlight_contrast_scale', 0.85)
pp('local_exposure_shadow_contrast_scale', 0.85)
pp('motion_blur_amount', 0.0)
ppv.set_editor_property('settings', s)
_finish(ppv, 'PostProcess_3Lane_Lumen', F_LIT)


# Strategic Non-Shadowing Accent Lights (feed Volumetric Fog & Wet Reflections!)
def point(label, loc, color, cd, radius, source_radius=40.0):
    a = eas.spawn_actor_from_class(unreal.PointLight, loc)
    c = a.light_component
    c.set_editor_property('mobility', MOVABLE)
    c.set_editor_property('intensity_units', unreal.LightUnits.CANDELAS)
    c.set_editor_property('intensity', cd)
    c.set_editor_property('light_color', hexcolor(color))
    c.set_editor_property('attenuation_radius', radius)
    c.set_editor_property('cast_shadows', False)
    c.set_editor_property('source_radius', source_radius)
    return _finish(a, label, F_LIT + '/Accents')


# Radiant & Dire Cores and Fountains
point('Light_Core_Radiant', V(-5600, 5600, 680), '#28F0FF', 360.0, 3800, 180.0)
point('Light_Core_RadiantGold', V(-5200, 5200, 520), '#FFC845', 140.0, 2600, 120.0)
point('Light_Core_Dire', V(5600, -5600, 680), '#FF2438', 360.0, 3800, 180.0)
point('Light_Core_DireBlue', V(5200, -5200, 520), '#1E96FF', 130.0, 2600, 120.0)
point('Light_Fountain_Red', V(-6600, 6600, 340), '#00FF9D', 85.0, 1800)
point('Light_Fountain_Blue', V(6600, -6600, 340), '#00FF9D', 85.0, 1800)

# Plasma River & Energy Bridge volumetric uplights
point('Light_MidCrossing', V(0, 0, 220), '#00E8FF', 160.0, 2800, 160.0)
point('Light_TopBridge', V(-6200, -6200, 320), '#00E8FF', 150.0, 2600, 140.0)
point('Light_BotBridge', V(6200, 6200, 320), '#00E8FF', 150.0, 2600, 140.0)
point('Light_Rune_North', V(-1200, -1200, 100), '#28FFF2', 75.0, 1800)
point('Light_Rune_South', V(1200, 1200, 100), '#28FFF2', 75.0, 1800)

# Boss Containment Pits & Secret Shops
point('Light_BossPit_North', V(-2800, -2800, 160), '#A855F7', 175.0, 2400, 120.0)
point('Light_BossPit_South', V(2800, 2800, 160), '#FF5A1F', 175.0, 2400, 120.0)
point('Light_SecretShop_West', V(-4500, -1400, 480), '#FF2E93', 95.0, 1600, 80.0)
point('Light_SecretShop_East', V(4500, 1400, 480), '#FF2E93', 95.0, 1600, 80.0)

# ==============================================================================
# 10. ALL GAMEPLAY MARKERS (FKWArenaMarkers) + PLAYERSTART + NAVMESH
# ==============================================================================
for tag, (mx, my, mz), myaw in get_all_markers():
    marker(tag, mx, my, mz, yaw=myaw)

ps = eas.spawn_actor_from_class(unreal.PlayerStart, V(-6600, 6600, Z_BASE + 100.0), unreal.Rotator(yaw=-45.0))
ps.set_editor_property('player_start_tag', unreal.Name('Red'))
_finish(ps, 'PlayerStart_Red_Fountain', 'Markers')

# NavMeshBoundsVolume covering full [-8200, +8200] x [-8200, +8200] x [-400, +1600]
nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, V(0, 0, 600))
nav.set_actor_scale3d(unreal.Vector(82.0, 82.0, 10.0))  # default 200 uu cube -> +-8200 x +-8200 x (-400..+1600)
_finish(nav, 'NavMeshBounds_Arena3Lane', 'Navigation')
o, e = nav.get_actor_bounds(False)
log('navbounds origin', o, 'extent', e)

# Save level
les.save_current_level()
log('actors placed', _count['actors'])
log('DONE m03_build_level')
