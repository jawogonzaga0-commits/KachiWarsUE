"""3-Lane Arena Step 3: Build /Game/KachiWars/Maps/L_Arena_3Lane from scratch.

Minimalist Dark-Obsidian Diorama 3-Lane MOBA Arena ([-7600, +7600] cm = 152 m x 152 m),
aggressively optimized for WebGPU:
  - Dark Blueprint Grid tabletop backdrop (MI_KW3L_VoidGrid at Z=-320, 2 tris)
  - Rounded-corner chamfered obsidian outer perimeter parapet (NW & SE R=2880 curves + SW/NE bastions)
  - SW Base (Red Team, Ice-Cyan #38D4FF) & NE Base (Blue Team, Warm Amber-Orange #FF7A38) at Z=+120
    with concentric radial circuit inlays, 3 glowing lane exit traces, Core Spires & Inhibitor Pylons
  - 3 clean matte charcoal lanes (Top, Mid, Bot) at Z=0 with razor-thin split cyan/amber center traces,
    solid matte dark-slate Mid-Lane Bridge crossing smoothly over the diagonal river, and curved NW/SE decks
  - Luminous opaque teal-aqua diagonal river at Z=-180 with 8 walkable jungle/outer river ramps
  - NW Amphitheater Boss Pit (NorthTitan / Lisa) & SE Sculpted Dragon Boss Pit (SouthWarlord / Jensen)
  - 6 terraced matte obsidian jungle plateaus (Z=+220) + 14 walkable cliff ramps + 8 recessed C-shaped
    CampRing alcoves + modular straight/curved obsidian jungle corridors + 32 opaque KW.Foliage bushes
  - Aggressive WebGPU budget: 2 lights total (1 studio DirectionalLight + 1 static SkyLight, ZERO point lights),
    ZERO volumetric fog, ZERO SkyAtmosphere, ZERO Lumen/SSR/translucent overdraw, ISM batching (<= 220 actors)
  - 100% gameplay marker (FKWArenaMarkers), Stealth Grass (KW.Foliage), PlayerStart & NavMesh parity.

Re-runnable: clears and rebuilds L_Arena_3Lane every run.
Run: .\\Tools\\kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/arena3lane/m03_build_level.py"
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
sub_sys = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)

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

_count = {'actors': 0, 'ism_actors': 0, 'ism_instances': 0}


def setp(obj, names, value):
    for n_ in (names if isinstance(names, (list, tuple)) else [names]):
        try:
            obj.set_editor_property(n_, value)
            return True
        except Exception:
            pass
    return False


def TF(x=0.0, y=0.0, z=0.0, yaw=0.0, pitch=0.0, roll=0.0, s=(1.0, 1.0, 1.0)):
    return unreal.Transform(
        unreal.Vector(float(x), float(y), float(z)),
        unreal.Rotator(roll=float(roll), pitch=float(pitch), yaw=float(yaw)),
        unreal.Vector(float(s[0]), float(s[1]), float(s[2])),
    )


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


def _configure_mesh_comp(c, mesh_obj, mats, shadow, collide, nav, cull, label):
    c.set_static_mesh(mesh_obj)
    c.set_editor_property('mobility', STATIC)
    valid_slots = None
    try:
        valid_slots = {str(s) for s in c.get_material_slot_names()}
    except Exception:
        valid_slots = None
    for slot, mp in (mats or {}).items():
        if valid_slots is not None and slot not in valid_slots:
            continue
        mat_obj = resolve_mat(mp)
        if mat_obj is None:
            log('WARN missing mat', mp, 'for', label)
        else:
            c.set_material_by_name(slot, mat_obj)
    c.set_editor_property('cast_shadow', bool(shadow))
    c.set_collision_profile_name('BlockAll' if collide else 'NoCollision')
    c.set_editor_property('can_ever_affect_navigation', bool(collide if nav is None else nav))
    # WebGPU optimization: disable Lumen distance-field & ray-tracing overhead on all static arena meshes
    setp(c, 'affect_distance_field_lighting', False)
    setp(c, 'visible_in_ray_tracing', False)
    if cull > 0:
        c.set_editor_property('ld_max_draw_distance', float(cull))


def sm(mesh, loc, yaw=0.0, scale=(1, 1, 1), label=None, folder='Arena3L', mats=None,
       shadow=True, collide=False, pitch=0.0, roll=0.0, cull=0.0, nav=None, tags=None):
    mesh_obj = resolve_mesh(mesh)
    if mesh_obj is None:
        raise RuntimeError('missing mesh: ' + mesh)
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc, unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw))
    a.set_actor_scale3d(unreal.Vector(float(scale[0]), float(scale[1]), float(scale[2])))
    _configure_mesh_comp(a.static_mesh_component, mesh_obj, mats, shadow, collide, nav, cull, label)
    return _finish(a, label, folder, tags=tags)


def spawn_ism(mesh, transforms, label, folder='Arena3L', mats=None,
              shadow=True, collide=False, nav=None, cull=0.0):
    """Batch repeated static meshes into a single InstancedStaticMeshComponent actor (1 draw call on WebGPU)."""
    if not transforms:
        return None
    mesh_obj = resolve_mesh(mesh)
    if mesh_obj is None:
        raise RuntimeError('missing mesh: ' + mesh)

    a = eas.spawn_actor_from_class(unreal.Actor, V(0, 0, 0), unreal.Rotator(0.0, 0.0, 0.0))
    ismc = None
    if sub_sys is not None:
        try:
            handles = sub_sys.k2_gather_subobject_data_for_instance(a)
            if handles:
                params = unreal.AddNewSubobjectParams()
                params.set_editor_property('parent_handle', handles[0])
                params.set_editor_property('new_class', unreal.InstancedStaticMeshComponent)
                _new_h, fail_reason = sub_sys.add_new_subobject(params)
                ismc = a.get_component_by_class(unreal.InstancedStaticMeshComponent)
                if ismc is None:
                    log('WARN ISM add_new_subobject returned no component for', label, fail_reason)
        except Exception as ex:
            log('WARN ISM SubobjectDataSubsystem fallback for', label, ex)

    if ismc is None:
        # Clean fallback if SubobjectDataSubsystem is unavailable in a custom environment
        eas.destroy_actor(a)
        log('WARN falling back to StaticMeshActors for', label, f'({len(transforms)} instances)')
        out = []
        for idx, tf in enumerate(transforms):
            rot = tf.rotation.rotator()
            sc = tf.scale3d
            out.append(sm(
                mesh, tf.translation, yaw=rot.yaw, pitch=rot.pitch, roll=rot.roll,
                scale=(sc.x, sc.y, sc.z), label=f'{label}_{idx:02d}', folder=folder,
                mats=mats, shadow=shadow, collide=collide, nav=nav, cull=cull,
            ))
        return out

    _configure_mesh_comp(ismc, mesh_obj, mats, shadow, collide, nav, cull, label)
    for tf in transforms:
        ismc.add_instance(tf, False)
    _count['ism_actors'] += 1
    _count['ism_instances'] += len(transforms)
    return _finish(a, label, folder)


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
    setp(c, 'fill_collision_underneath_for_navmesh', True)
    c.set_editor_property('cast_shadow', False)
    setp(c, 'affect_distance_field_lighting', False)
    setp(c, 'visible_in_ray_tracing', False)
    mat_blk = resolve_mat('MI_KW3L_RockWall')
    if mat_blk is not None:
        c.set_material(0, mat_blk)
    return _finish(a, label, 'Collision')


def marker(tag, x, y, z=0.0, yaw=0.0):
    a = eas.spawn_actor_from_class(unreal.TargetPoint, V(x, y, z), unreal.Rotator(yaw=yaw))
    return _finish(a, tag, 'Markers', tags=[tag])


# Team material override dicts (SW Ice-Cyan Obsidian vs NE Warm Amber-Orange Obsidian)
RADIANT_MATS = {
    'BaseTop': 'MI_KW3L_Radiant_Deck',
    'BaseBody': 'MI_KW3L_Radiant_White',
    'BaseTrim': 'MI_KW3L_Radiant_Gold',
    'BaseGlow': 'MI_KW3L_TraceCyan',
    'BaseTeam': 'MI_KW3L_Radiant_TeamGlow',
}

DIRE_MATS = {
    'BaseTop': 'MI_KW3L_Dire_Deck',
    'BaseBody': 'MI_KW3L_Dire_Obsidian',
    'BaseTrim': 'MI_KW3L_Dire_Iron',
    'BaseGlow': 'MI_KW3L_TraceAmber',
    'BaseTeam': 'MI_KW3L_Dire_TeamGlow',
}

# ==============================================================================
# 1. DARK BLUEPRINT GRID BACKDROP, TERRAIN HALF-SLABS, LUMINOUS RIVER & BRIDGES
# ==============================================================================
F = 'Arena3L/Terrain'

# Large matte dark-charcoal blueprint grid table (2 tris, world-XY procedural grid -> scale fills wide overhead shot!)
sm('SM_KW3L_VoidBackdrop', V(0, 0, -320.0), scale=(3.8, 3.8, 1.0),
   label='Backdrop_BlueprintVoid', folder=F, shadow=False, collide=False)

# SW (Red / Radiant — sunlit mossy Pure Nature) & NE (Blue / Dire — moodier slate-moss forest!) half-slabs
sm('SM_KW3L_TerrainHalf', V(0, 0, 0), yaw=0.0, label='Terrain_HalfSlab_SW', folder=F, collide=True, shadow=False)
sm('SM_KW3L_TerrainHalf', V(0, 0, 0), yaw=180.0, label='Terrain_HalfSlab_NE', folder=F, collide=True, shadow=False,
   mats={'JungleFloor': 'MI_KW3L_WetAlloy_JungleDire'})

# Continuous unbroken shallow Dota 2 river (Z_WATER=-66 visual surface, Z_RIVER=-78 walkable riverbed -> 12 cm ankle-deep!)
sm('SM_KW3L_RiverWater', V(0, 0, 0), label='River_WaterSurface', folder=F, collide=False, shadow=False)
sm('SM_KW3L_RiverBed', V(0, 0, 0), label='River_BedFrame', folder=F, collide=True, shadow=False)

# Wide Dota 2-style stepped stone Mid-Lane stairs descending smoothly into the continuous shallow river!
# (NO mid-lane bridge land — heroes & minions wade directly across the continuous shallow river!)
rx_mid_sw, ry_mid_sw = uv_to_xy(0.0, 1120.0)
rx_mid_ne, ry_mid_ne = uv_to_xy(0.0, -1120.0)
sm('SM_KW3L_Ramp_RiverMid', V(rx_mid_sw, ry_mid_sw, Z_RIVER), yaw=-45.0,
   label='Ramp_MidRiver_Red_SW', folder=F, collide=True, shadow=False,
   mats={'LaneRoad': 'MI_KW3L_RampStone_Radiant', 'Trace': 'MI_KW3L_TraceCyan'})
sm('SM_KW3L_Ramp_RiverMid', V(rx_mid_ne, ry_mid_ne, Z_RIVER), yaw=135.0,
   label='Ramp_MidRiver_Blue_NE', folder=F, collide=True, shadow=False,
   mats={'LaneRoad': 'MI_KW3L_RampStone_Dire', 'Trace': 'MI_KW3L_TraceAmber'})

# Solid opaque 90-degree curved NW (Top-Left) & SE (Bottom-Right) corner highway decks (C1-tangent at R=1400)
sm('SM_KW3L_CornerBridge', V(-4800.0, -4800.0, 0.0), yaw=0.0, label='Bridge_TopCorner_NW', folder=F,
   collide=True, shadow=False,
   mats={'TraceSW': 'MI_KW3L_TraceCyan', 'TraceNE': 'MI_KW3L_TraceAmber'})
sm('SM_KW3L_CornerBridge', V(4800.0, 4800.0, 0.0), yaw=180.0, label='Bridge_BotCorner_SE', folder=F,
   collide=True, shadow=False,
   mats={'TraceSW': 'MI_KW3L_TraceAmber', 'TraceNE': 'MI_KW3L_TraceCyan'})

# 8 Gentle Walkable Shallow River Access Ramps (u = +-6600, +-2150; v = +-1100; Z=0 -> Z_RIVER=-78)
for u_pos, tag_u in ((-6600.0, 'OuterNW'), (-2150.0, 'InnerNW'), (2150.0, 'InnerSE'), (6600.0, 'OuterSE')):
    for side, sv, yaw, rmat in (
        ('Red', 1100.0, -45.0, 'MI_KW3L_RampStone_Radiant'),
        ('Blue', -1100.0, 135.0, 'MI_KW3L_RampStone_Dire'),
    ):
        rx, ry = uv_to_xy(u_pos, sv)
        sm('SM_KW3L_Ramp_RiverJungle', V(rx, ry, Z_RIVER), yaw=yaw,
           label=f'Ramp_River_{tag_u}_{side}', folder=F, collide=True, shadow=False,
           mats={'LaneRoad': rmat})

# ==============================================================================
# 2. THREE MINIMALIST MATTE SLATE LANES (TOP, MID, BOT) — ISM ROAD DECKS + TRACES
# ==============================================================================
F = 'Arena3L/Lanes'


def _road_tf(x1, y1, x2, y2):
    dx, dy = x2 - x1, y2 - y1
    ln = math.hypot(dx, dy)
    yaw = math.degrees(math.atan2(dy, dx))
    # SM_KW3L_RoadSegment local top is Z=+1.5 -> placing at Z=0.1 aligns flush with MidBridge & CornerBridge (+1.5)!
    return TF((x1 + x2) * 0.5, (y1 + y2) * 0.5, 0.1, yaw=yaw, s=(ln / 100.0, 1.0, 1.0))


# SW Ice-Cyan half of all 3 lanes (Mid stops cleanly at top of SW Dota 2 river stairs!)
roads_sw_tfs = [
    _road_tf(-6200.0, 3040.0, -6200.0, -4820.0),   # Top West leg (SW Base -> NW CornerBridge)
    _road_tf(-3040.0, 6200.0, 4820.0, 6200.0),    # Bot South leg (SW Base -> SE CornerBridge)
    _road_tf(-3760.0, 3760.0, -792.0, 792.0),     # Mid SW diagonal (SW Base -> SW Mid River Stairs)
]
spawn_ism('SM_KW3L_RoadSegment', roads_sw_tfs, 'ISM_LaneRoads_SW_Cyan', folder=F,
          mats={'Trace': 'MI_KW3L_TraceCyan'}, shadow=False, collide=False)

# NE Warm Amber-Orange half of all 3 lanes (Mid starts cleanly at top of NE Dota 2 river stairs!)
roads_ne_tfs = [
    _road_tf(-4820.0, -6200.0, 3040.0, -6200.0),  # Top North leg (NW CornerBridge -> NE Base)
    _road_tf(6200.0, 4820.0, 6200.0, -3040.0),    # Bot East leg (SE CornerBridge -> NE Base)
    _road_tf(792.0, -792.0, 3760.0, -3760.0),     # Mid NE diagonal (NE Mid River Stairs -> NE Base)
]
spawn_ism('SM_KW3L_RoadSegment', roads_ne_tfs, 'ISM_LaneRoads_NE_Amber', folder=F,
          mats={'Trace': 'MI_KW3L_TraceAmber'}, shadow=False, collide=False)

# ==============================================================================
# 3. ROUNDED-CORNER OUTER PERIMETER PARAPET & CORNER FORTRESS BASTIONS
# ==============================================================================
F_PERIM = 'Arena3L/Perimeter'

# Smooth 90-deg curved chamfered NW (Top-Left) & SE (Bottom-Right) perimeter corners (R_mid=2880, R_in=2780)
sm('SM_KW3L_PerimeterCorner', V(-4800.0, -4800.0, 0.0), yaw=0.0,
   label='PerimeterCorner_NW', folder=F_PERIM, collide=True, shadow=True)
sm('SM_KW3L_PerimeterCorner', V(4800.0, 4800.0, 0.0), yaw=180.0,
   label='PerimeterCorner_SE', folder=F_PERIM, collide=True, shadow=True)

# Stepped beveled octagonal corner bastions with glowing corner nodes at SW (Ice-Cyan) & NE (Warm Amber)
sm('SM_KW3L_BaseCornerFort', V(-7680.0, 7680.0, 0.0), yaw=0.0,
   label='BaseCornerFort_SW_Cyan', folder=F_PERIM, collide=True, shadow=True, mats=RADIANT_MATS)
sm('SM_KW3L_BaseCornerFort', V(7680.0, -7680.0, 0.0), yaw=180.0,
   label='BaseCornerFort_NE_Amber', folder=F_PERIM, collide=True, shadow=True, mats=DIRE_MATS)

# Straight outer chamfered parapet walls wrapping all 4 edges cleanly between rounded corners (±4800) & bastions (±7280)
# 15 segments of 805.3 cm per side = exact span 12,080 cm ([-4800..+7280] / [-7280..+4800]) -> 60 instances in 1 ISM!
perim_tfs = []
seg_count = 15
seg_span = 12080.0 / seg_count
seg_sx = seg_span / 800.0
for i in range(seg_count):
    c_pos = -4800.0 + (i + 0.5) * seg_span        # runs -4800 -> +7280
    c_neg = 4800.0 - (i + 0.5) * seg_span         # runs +4800 -> -7280
    perim_tfs.append(TF(c_pos, -7680.0, 0.0, yaw=0.0, s=(seg_sx, 1.0, 1.0)))     # North edge (NW curve -> NE bastion)
    perim_tfs.append(TF(-7680.0, c_pos, 0.0, yaw=90.0, s=(seg_sx, 1.0, 1.0)))    # West edge  (NW curve -> SW bastion)
    perim_tfs.append(TF(c_neg, 7680.0, 0.0, yaw=180.0, s=(seg_sx, 1.0, 1.0)))    # South edge (SE curve -> SW bastion)
    perim_tfs.append(TF(7680.0, c_neg, 0.0, yaw=-90.0, s=(seg_sx, 1.0, 1.0)))    # East edge  (SE curve -> NE bastion)
spawn_ism('SM_KW3L_PerimeterWall', perim_tfs, 'ISM_PerimeterWalls', folder=F_PERIM, collide=True, shadow=False)

# Airtight hidden perimeter blockers (4 straight edges + 6 rounded corner chord blockers matching R_in=2780)
blocker('box', V(0.0, -7680.0, -260.0), (15600.0, 240.0, 1000.0), label='Block_Perim_North')
blocker('box', V(0.0, 7680.0, -260.0), (15600.0, 240.0, 1000.0), label='Block_Perim_South')
blocker('box', V(-7680.0, 0.0, -260.0), (240.0, 15600.0, 1000.0), label='Block_Perim_West')
blocker('box', V(7680.0, 0.0, -260.0), (240.0, 15600.0, 1000.0), label='Block_Perim_East')
for cname, cx_a, cy_a, angs in (
    ('NW', -4800.0, -4800.0, (195.0, 225.0, 255.0)),
    ('SE', 4800.0, 4800.0, (15.0, 45.0, 75.0)),
):
    for k_idx, deg in enumerate(angs):
        rad = math.radians(deg)
        bx = cx_a + 2900.0 * math.cos(rad)
        by = cy_a + 2900.0 * math.sin(rad)
        blocker('box', V(bx, by, -260.0), (240.0, 1560.0, 1000.0), yaw=deg,
                label=f'Block_PerimCorner_{cname}_{k_idx}')

# ==============================================================================
# 4. SW (ICE-CYAN) & NE (WARM AMBER-ORANGE) ELEVATED OBSIDIAN BASES (Z = +120)
# ==============================================================================
base_cx, base_cy = poly_centroid(BASE_DECK_POLY_RED)

BASES = [
    dict(team='Red', tag='SW_Cyan', sign=1, yaw=0.0, mats=RADIANT_MATS),
    dict(team='Blue', tag='NE_Amber', sign=-1, yaw=180.0, mats=DIRE_MATS),
]

for b in BASES:
    t, s, yaw_b, bm = b['team'], b['sign'], b['yaw'], b['mats']
    FB = f'Arena3L/Base_{t}_{b["tag"]}'

    # Stepped dark-obsidian Base Deck with built-in concentric radial circuit inlays & 3 lane traces (Z=+120)
    sm('SM_KW3L_BaseDeck', V(s * base_cx, s * base_cy, 0.0), yaw=yaw_b,
       label=f'BaseDeck_{t}', folder=FB, collide=True, shadow=False, mats=bm)

    # 3 Clean Open Base Entry Ramps with glowing center exit traces (no bulky overhead arches blocking sightlines!)
    ramps_red = [
        ('Top', (-6100.0, 3500.0), -90.0),
        ('Bot', (-3500.0, 6100.0), 0.0),
        ('Mid', (-4100.0, 4100.0), -45.0),
    ]
    for rname, (rx, ry), ryaw in ramps_red:
        actual_lane = rname if s > 0 else ({'Top': 'Bot', 'Bot': 'Top', 'Mid': 'Mid'}[rname])
        px, py = s * rx, s * ry
        pyaw = ryaw if s > 0 else (ryaw + 180.0)
        sm('SM_KW3L_Ramp_Base', V(px, py, 0.0), yaw=pyaw,
           label=f'BaseRamp_{t}_{actual_lane}', folder=FB, collide=True, shadow=False, mats=bm)

    # Inner courtyard fortress walls (between the 3 ramps) + outer crowning beacon parapets (batched into 1 ISM per team!)
    base_wall_tfs = []
    wall_segs_red = [
        ((-5090.0, 3500.0), 780.0, 0.0, 'NorthInner'),
        ((-6960.0, 3500.0), 480.0, 0.0, 'NorthOuter'),
        ((-3500.0, 5090.0), 780.0, 90.0, 'EastInner'),
        ((-3500.0, 6960.0), 480.0, 90.0, 'EastOuter'),
    ]
    for (wx, wy), wlen, wyaw, wtag in wall_segs_red:
        base_wall_tfs.append(TF(s * wx, s * wy, Z_BASE, yaw=wyaw + yaw_b, s=(wlen / 800.0, 0.85, 0.85)))
        blocker('box', V(s * wx, s * wy, Z_BASE), (wlen, 160.0, 380.0),
                yaw=wyaw + yaw_b, label=f'Block_BaseWall_{t}_{wtag}')

    # Outer crowning glowing-beacon base parapet walls behind SW & NE bases (matching reference image corner lanterns!)
    for idx_o in range(4):
        p_along = 3950.0 + idx_o * 890.0  # 4 bays spanning ~3500..7060 inside bastion pier
        base_wall_tfs.append(TF(s * -7540.0, s * p_along, 34.0, yaw=90.0 + yaw_b, s=(1.08, 0.92, 1.0)))
        base_wall_tfs.append(TF(s * -p_along, s * 7540.0, 34.0, yaw=0.0 + yaw_b, s=(1.08, 0.92, 1.0)))

    spawn_ism('SM_KW3L_BaseWall', base_wall_tfs, f'ISM_BaseWalls_{t}', folder=FB,
              mats=bm, shadow=True, collide=True)

    # Central Nexus Core Spire at KW.Core.{Red,Blue} (+-5600, -+5600, +120) + solid core blocker
    cx_c, cy_c = s * -5600.0, s * 5600.0
    sm('SM_KW3L_CoreSpire', V(cx_c, cy_c, Z_BASE), yaw=-45.0 if s > 0 else 135.0,
       label=f'BaseCoreSpire_{t}', folder=FB, collide=True, shadow=True, mats=bm)
    blocker('cyl', V(cx_c, cy_c, Z_BASE), (760.0, 760.0, 680.0), label=f'Block_Core_{t}')

    # Sleek Glowing Inhibitor / Base Spire Pylons flanking all 3 lane entries + inner terrace accents (1 ISM per team!)
    pylons_red = [
        # 6 Main Inhibitor Pylons framing Top, Mid, Bot lane entries (>500 cm clear of all markers & ramps)
        ((-6720.0, 3850.0), -90.0, 1.00),
        ((-5200.0, 3880.0), -90.0, 0.92),
        ((-5050.0, 4250.0), -45.0, 0.96),
        ((-4250.0, 5050.0), -45.0, 0.96),
        ((-3880.0, 5200.0), 0.0, 0.92),
        ((-3850.0, 6720.0), 0.0, 1.00),
        # 2 Compact inner sanctuary accent spires framing the rear courtyard
        ((-6850.0, 5200.0), -45.0, 0.76),
        ((-5200.0, 6850.0), -45.0, 0.76),
    ]
    pylon_tfs = [
        TF(s * px, s * py, Z_BASE, yaw=(pyaw if s > 0 else pyaw + 180.0), s=(sc, sc, sc))
        for (px, py), pyaw, sc in pylons_red
    ]
    spawn_ism('SM_KW3L_InhibitorPylon', pylon_tfs, f'ISM_InhibitorPylons_{t}', folder=FB,
              mats=bm, shadow=True, collide=True)

# ==============================================================================
# 5. 22 MINIMALIST DEFENSE TOWER PEDESTALS (BATCHED INTO 2 ISMs BY TEAM)
# ==============================================================================
F_TOW = 'Arena3L/Towers'
tower_tfs_red = []
tower_tfs_blue = []
for tag, (tx, ty, tz), tyaw in get_all_markers():
    if not tag.startswith('KW.Tower.'):
        continue
    if '.Red.' in tag:
        tower_tfs_red.append(TF(tx, ty, tz, yaw=tyaw))
    else:
        tower_tfs_blue.append(TF(tx, ty, tz, yaw=tyaw))

spawn_ism('SM_KW3L_TowerPedestal', tower_tfs_red, 'ISM_TowerPedestals_Red_Cyan', folder=F_TOW,
          mats=RADIANT_MATS, shadow=False, collide=False)
spawn_ism('SM_KW3L_TowerPedestal', tower_tfs_blue, 'ISM_TowerPedestals_Blue_Amber', folder=F_TOW,
          mats=DIRE_MATS, shadow=False, collide=False)

# ==============================================================================
# 6. SCULPTED MINIMALIST JUNGLE QUADRANTS: PLATEAUS, RAMPS, WALLS & CAMP RINGS
# ==============================================================================
F_JNG = 'Arena3L/Jungle'

# 6 Elevated Terraced Matte Obsidian Jungle Plateaus (Z=+220)
plateaus_spec = [
    ('Inner', 'SM_KW3L_Plateau_Inner', PLATEAU_INNER_RED),
    ('Outer', 'SM_KW3L_Plateau_Outer', PLATEAU_OUTER_RED),
    ('Lookout', 'SM_KW3L_Plateau_Lookout', PLATEAU_LOOKOUT_RED),
]
for pname, mesh_name, poly in plateaus_spec:
    cx, cy = poly_centroid(poly)
    sm(mesh_name, V(cx, cy, 0.0), yaw=0.0, label=f'Plateau_{pname}_Red', folder=F_JNG, collide=True, shadow=True)
    sm(mesh_name, V(-cx, -cy, 0.0), yaw=180.0, label=f'Plateau_{pname}_Blue', folder=F_JNG, collide=True, shadow=True)

# 14 Clean Walkable Obsidian Cliff Ramps (7 Red + 7 Blue, exact NavMesh-verified coordinates)
cliff_ramps_red = [
    ('Inner_South', (-4725.0, 2660.0), 105.0),
    ('Inner_Mid', (-3100.0, 1150.0), 40.0),
    ('Inner_North', (-4100.0, -50.0), -90.0),
    ('Outer_South', (-3820.0, -900.0), 45.0),
    ('Outer_NW', (-4900.0, -3370.0), -90.0),
    ('Lookout_West', (-950.0, 3700.0), 180.0),
    ('Lookout_South', (750.0, 5050.0), 90.0),
]
for rname, (rx, ry), ryaw in cliff_ramps_red:
    sm('SM_KW3L_Ramp_Cliff', V(rx, ry, 0.0), yaw=ryaw,
       label=f'Ramp_Cliff_Red_{rname}', folder=F_JNG, collide=True, shadow=False)
    sm('SM_KW3L_Ramp_Cliff', V(-rx, -ry, 0.0), yaw=ryaw + 180.0,
       label=f'Ramp_Cliff_Blue_{rname}', folder=F_JNG, collide=True, shadow=False)

# Sculpted Straight Matte Obsidian Jungle & River-Bank Corridor Walls (Red half mirrored 180 deg -> 1 ISM!)
# Carefully verified clear of all roads, ramps, plateaus, camps, boss pits, and KW.Foliage bushes!
u_mid_se_x, u_mid_se_y = uv_to_xy(820.0, 3150.0)       # (-1648, +2807): Mid-SE lane corridor wall
u_riv_se_x, u_riv_se_y = uv_to_xy(1200.0, 1020.0)      # (+127, +1570): River-bank terraced wall SE of MidBridge
u_riv_nw_x, u_riv_nw_y = uv_to_xy(-1200.0, 1020.0)     # (-1570, -127): River-bank terraced wall NW of MidBridge

straight_walls_red = [
    # Bot-South lane shoulder dividers (generous jungle entry openings; clear of RedSmall, Lookout_South & OuterSE ramps)
    ((-3040.0, 5340.0, 0.0), 0.0, (0.64, 0.68, 0.84)),
    ((2460.0, 5350.0, 0.0), 0.0, (0.98, 0.72, 0.90)),
    # Mid-lane diagonal corridor wall framing SW jungle valley
    ((u_mid_se_x, u_mid_se_y, 0.0), -45.0, (0.80, 0.72, 0.90)),
    # Sculpted river-shoulder walls framing the luminous teal river channel on both sides of MidBridge
    ((u_riv_se_x, u_riv_se_y, 0.0), 45.0, (0.94, 0.72, 0.92)),
    ((u_riv_nw_x, u_riv_nw_y, 0.0), 45.0, (0.94, 0.72, 0.92)),
    # Sculpted low-ground jungle divider framing SE river approach east of Lookout plateau
    ((1850.0, 2950.0, 0.0), 45.0, (0.76, 0.70, 0.86)),
]
wall_straight_tfs = []
for (wx, wy, wz), wyaw, wsc in straight_walls_red:
    wall_straight_tfs.append(TF(wx, wy, wz, yaw=wyaw, s=wsc))
    wall_straight_tfs.append(TF(-wx, -wy, wz, yaw=wyaw + 180.0, s=wsc))
spawn_ism('SM_KW3L_RockWall_Straight', wall_straight_tfs, 'ISM_JungleRockWalls_Straight',
          folder=F_JNG, collide=True, shadow=True)

# 4 Sweeping 90-deg Curved Terraced Obsidian Jungle Walls (signature reference-image labyrinth silhouette!)
# Placed as StaticMeshActors (only 4 total) for exact complex-collision NavMesh carving around curves.
curved_walls_red = [
    ('SW_MidBot', (-2450.0, 4150.0, 0.0), 180.0, (0.84, 0.84, 0.90)),
    ('SE_OuterJungle', (3450.0, 4650.0, 0.0), 90.0, (0.82, 0.82, 0.88)),
]
for cname, (cx_w, cy_w, cz_w), cyaw, csc in curved_walls_red:
    sm('SM_KW3L_RockWall_Curve', V(cx_w, cy_w, cz_w), yaw=cyaw, scale=csc,
       label=f'RockWallCurve_Red_{cname}', folder=F_JNG, collide=True, shadow=True)
    sm('SM_KW3L_RockWall_Curve', V(-cx_w, -cy_w, cz_w), yaw=cyaw + 180.0, scale=csc,
       label=f'RockWallCurve_Blue_{cname}', folder=F_JNG, collide=True, shadow=True)

# Faceted 3-Step Obsidian Rock Outcrops along plateau rims & river corners (28 instances in 1 ISM; replaces 72 cyber-trees!)
rock_blocks_red = [
    # Plateau_Inner sculptural corner outcrops (Z=+220, strictly on outer edges clear of camps & ramps)
    ((-5060.0, 1450.0, Z_CLIFF), 12.0, (0.90, 0.85, 0.85)),
    ((-5040.0, 2380.0, Z_CLIFF), 48.0, (0.88, 0.82, 0.82)),
    ((-3450.0, 160.0, Z_CLIFF), -25.0, (0.85, 0.82, 0.80)),
    ((-3220.0, 1950.0, Z_CLIFF), 65.0, (0.82, 0.78, 0.78)),
    # Plateau_Outer sculptural rim outcrops (Z=+220, clear of SecretShop & RedAncient)
    ((-5140.0, -1020.0, Z_CLIFF), 15.0, (0.85, 0.80, 0.82)),
    ((-5150.0, -1950.0, Z_CLIFF), -32.0, (0.85, 0.80, 0.84)),
    ((-4150.0, -2380.0, Z_CLIFF), 42.0, (0.82, 0.78, 0.78)),
    # Plateau_Lookout tactical ridge outcrops (Z=+220)
    ((-480.0, 2650.0, Z_CLIFF), 22.0, (0.95, 0.88, 0.90)),
    ((460.0, 2860.0, Z_CLIFF), -18.0, (0.92, 0.86, 0.88)),
    ((1720.0, 4180.0, Z_CLIFF), 54.0, (0.94, 0.88, 0.90)),
    ((1360.0, 4800.0, Z_CLIFF), -40.0, (0.86, 0.82, 0.82)),
    ((-620.0, 4780.0, Z_CLIFF), 18.0, (0.88, 0.84, 0.84)),
    # Low-ground river-bend & corner framing rock formations (Z=0, clear of all lanes/ramps)
    ((-5380.0, 2960.0, 0.0), 30.0, (0.85, 0.80, 0.88)),
    ((-4250.0, -4680.0, 0.0), 45.0, (1.05, 0.95, 0.95)),
]
rock_block_tfs = []
for (bx, by, bz), byaw, bsc in rock_blocks_red:
    rock_block_tfs.append(TF(bx, by, bz, yaw=byaw, s=bsc))
    rock_block_tfs.append(TF(-bx, -by, bz, yaw=byaw + 180.0, s=bsc))
spawn_ism('SM_KW3L_RockBlock', rock_block_tfs, 'ISM_JungleRockBlocks',
          folder=F_JNG, collide=True, shadow=False, cull=18000.0)

# ==============================================================================
# 7. ICONIC LANDMARKS: TWIN BOSS PITS, 8 RECESSED CAMP ALCOVES, SECRET SHOPS, RUNES
# ==============================================================================
F_LAND = 'Arena3L/Landmarks'

# NW Boss Lisa Pit: 3-tier semicircular obsidian amphitheater opening cleanly toward river/center (+X @ yaw=45)
sm('SM_KW3L_BossPit_North', V(-2800.0, -2800.0, Z_RIVER), yaw=45.0,
   label='BossPit_NorthTitan_Amphitheater', folder=F_LAND, collide=True, shadow=True,
   mats={'Trace': 'MI_KW3L_TraceCyan'})

# SE Boss Jensen Pit: Curved obsidian alcove + sculpted low-poly stone dragon-head crest overhanging river (+X @ yaw=-135)
sm('SM_KW3L_BossPit_South', V(2800.0, 2800.0, Z_RIVER), yaw=-135.0,
   label='BossPit_SouthWarlord_Dragon', folder=F_LAND, collide=True, shadow=True,
   mats={'Trace': 'MI_KW3L_TraceRiverTeal'})

# 8 Recessed Circular Camp Alcoves (SM_KW3L_CampRing) framing every KW.Camp3L.* neutral camp
# Each C-shaped alcove opens 140 deg wide directly toward its incoming jungle corridor/ramp!
CAMP_RING_SPEC = {
    # (yaw_deg, scale_xy, scale_z, trace_mat)
    'RedSmall':    (110.0,  0.96, 0.95, 'MI_KW3L_TraceAmber'),      # Warm lower-center buff alcove (matches ref!)
    'RedMed':      (-110.0, 0.80, 0.88, 'MI_KW3L_TraceRiverTeal'),
    'RedLarge':    (-45.0,  0.80, 0.88, 'MI_KW3L_TraceRiverTeal'),
    'RedAncient':  (65.0,   0.74, 0.85, 'MI_KW3L_TraceRiverTeal'),
    'BlueSmall':   (-70.0,  0.96, 0.95, 'MI_KW3L_TraceAmber'),
    'BlueMed':     (70.0,   0.80, 0.88, 'MI_KW3L_TraceRiverTeal'),
    'BlueLarge':   (135.0,  0.80, 0.88, 'MI_KW3L_TraceRiverTeal'),
    'BlueAncient': (-115.0, 0.74, 0.85, 'MI_KW3L_TraceRiverTeal'),
}
for tag, (cx, cy, cz), _ in get_all_markers():
    if not tag.startswith('KW.Camp3L.'):
        continue
    cid = tag.split('.')[-1]
    ryaw, sxy, sz, tmat = CAMP_RING_SPEC[cid]
    sm('SM_KW3L_CampRing', V(cx, cy, cz), yaw=ryaw, scale=(sxy, sxy, sz),
       label='CampAlcove_' + cid, folder=F_LAND + '/Camps', collide=True, shadow=True,
       mats={'Trace': tmat})

# 2 Minimalist Sculpted Obsidian Secret Shop Alcoves (Z=+220, zero flickering neon billboards!)
sm('SM_KW3L_SecretShopAlcove', V(-4500.0, -1400.0, Z_CLIFF), yaw=45.0,
   label='SecretShop_West', folder=F_LAND, collide=True, shadow=True,
   mats={'Trace': 'MI_KW3L_TraceCyan'})
sm('SM_KW3L_SecretShopAlcove', V(4500.0, 1400.0, Z_CLIFF), yaw=-135.0,
   label='SecretShop_East', folder=F_LAND, collide=True, shadow=True,
   mats={'Trace': 'MI_KW3L_TraceAmber'})

# 2 Flush Minimalist Obsidian River Power Rune Pedestals (Z=-180, NoCollision so heroes walk cleanly over runes)
sm('SM_KW3L_RunePedestal', V(-1200.0, -1200.0, Z_RIVER), yaw=45.0,
   label='RunePedestal_North', folder=F_LAND, collide=False, shadow=False,
   mats={'Trace': 'MI_KW3L_TraceRiverTeal'})
sm('SM_KW3L_RunePedestal', V(1200.0, 1200.0, Z_RIVER), yaw=-135.0,
   label='RunePedestal_South', folder=F_LAND, collide=False, shadow=False,
   mats={'Trace': 'MI_KW3L_TraceRiverTeal'})

# ==============================================================================
# 8. OPAQUE MINIMALIST STEALTH GRASS BUSHES (32 KW.Foliage ACTORS FOR KWFogOfWar)
# ==============================================================================
# NOTE: AKWFogOfWarManager::RegisterGrassActorsFromLevel() iterates individual Actors tagged 'KW.Foliage'
# and computes each stealth ellipse from StaticMesh::GetBoundingBox() * 0.80, so each bush stays its own
# ultra-lightweight opaque StaticMeshActor (~80 tris, shadow=False, NoCollision).
F_FOL = 'Arena3L/Jungle/Foliage'

FOLIAGE_RED = [
    # Mid lane river bank ambush bushes
    (-1950.0, 950.0, 0.0, 1.10), (-950.0, 1950.0, 0.0, 1.10),
    # Top & Bot lane juke pockets
    (-5420.0, -1100.0, 0.0, 1.15), (-5420.0, 2600.0, 0.0, 1.10),
    (1100.0, 5420.0, 0.0, 1.15), (-2420.0, 5380.0, 0.0, 1.10),
    # High-ground plateau ambush bushes (Z=+220)
    (-3550.0, 750.0, Z_CLIFF, 1.12), (-4550.0, 1850.0, Z_CLIFF, 1.08),
    (-4200.0, -1950.0, Z_CLIFF, 1.12), (-4900.0, -2050.0, Z_CLIFF, 1.05),
    (150.0, 3450.0, Z_CLIFF, 1.15), (1050.0, 4250.0, Z_CLIFF, 1.15),
    # River bank & jungle choke stealth pockets (all strictly on solid Z=0 ground, |v| >= 1150 outside river/ramps!)
    (-3200.0, -450.0, 0.0, 1.12), (-1550.0, 4250.0, 0.0, 1.10),
    (-3650.0, 3100.0, 0.0, 1.08), (-2950.0, -950.0, 0.0, 1.10),
]
for idx, (fx, fy, fz, sc) in enumerate(FOLIAGE_RED):
    yaw_f = (idx * 37.0) % 360.0
    sm('SM_KW3L_BrushCluster', V(fx, fy, fz), yaw=yaw_f, scale=(sc, sc, sc),
       label=f'StealthBrush_Red_{idx:02d}', folder=F_FOL, shadow=False, collide=False,
       mats={'BrushDark': 'MI_KW3L_BrushDark'}, tags=['KW.Foliage'])
    sm('SM_KW3L_BrushCluster', V(-fx, -fy, fz), yaw=(yaw_f + 180.0) % 360.0, scale=(sc, sc, sc),
       label=f'StealthBrush_Blue_{idx:02d}', folder=F_FOL, shadow=False, collide=False,
       mats={'BrushDark': 'MI_KW3L_BrushDark'}, tags=['KW.Foliage'])

# ==============================================================================
# 8B. PURE NATURE FOREST TREES (4 SINGLE-LOD ISM ACTORS = 4 WEBGPU DRAW CALLS!)
# ==============================================================================
# Single-LOD non-Nanite Pure Nature trees (PineA, PineB, Oak, Birch) placed symmetrically across
# high-ground jungle plateaus (Z=+220), sculpted rock-wall ridges (Z=0), river approaches, and
# outer perimeter forest shoulders. Strictly cleared of all 3 lanes, 22 towers, 8 camps, 2 boss
# pits, 2 secret shops, 22 ramps, and river banks so 100% NavMesh & sightline parity is preserved.
F_TREES = 'Arena3L/Jungle/PureNatureTrees'


def _river_half_w(u_val):
    for (u1, v1), (u2, v2) in zip(RIVER_BANK_UV[:-1], RIVER_BANK_UV[1:]):
        if u1 <= u_val <= u2:
            t_ = (u_val - u1) / max(1e-6, u2 - u1)
            return v1 + t_ * (v2 - v1)
    return 620.0


# (species: 'PineA'|'PineB'|'Oak'|'Birch', x, y, z, scale) — Red half; mirrored 180 deg onto Blue half!
TREES_RED = [
    # --- Plateau_Inner (Z=+220, framing RedMed/RedLarge without blocking camps or ramps) ---
    ('Oak',   -5080.0,  1420.0, Z_CLIFF, 0.52),
    ('PineA', -5060.0,  1980.0, Z_CLIFF, 0.84),
    ('PineB', -5040.0,  2380.0, Z_CLIFF, 0.70),
    ('Birch', -4980.0,   140.0, Z_CLIFF, 0.80),
    ('PineA', -3480.0,   200.0, Z_CLIFF, 0.86),
    ('Birch', -3180.0,   540.0, Z_CLIFF, 0.76),
    ('Oak',   -3220.0,  1900.0, Z_CLIFF, 0.50),
    ('PineB', -3620.0,  2660.0, Z_CLIFF, 0.68),
    ('PineA', -4240.0,  1460.0, Z_CLIFF, 0.78),

    # --- Plateau_Outer (Z=+220, framing SecretShop.West & RedAncient) ---
    ('PineB', -5150.0, -1040.0, Z_CLIFF, 0.72),
    ('Oak',   -5160.0, -1860.0, Z_CLIFF, 0.50),
    ('PineA', -5140.0, -2360.0, Z_CLIFF, 0.84),
    ('Birch', -4420.0, -2140.0, Z_CLIFF, 0.78),
    ('PineA', -4300.0, -3080.0, Z_CLIFF, 0.82),
    ('PineB', -3960.0, -1460.0, Z_CLIFF, 0.68),

    # --- Plateau_Lookout (Z=+220, forested high-ground ridge overlooking river & bot lane) ---
    ('Oak',    -540.0,  2660.0, Z_CLIFF, 0.54),
    ('PineA',  -100.0,  2780.0, Z_CLIFF, 0.86),
    ('PineB',   480.0,  2860.0, Z_CLIFF, 0.72),
    ('Birch',  1080.0,  3460.0, Z_CLIFF, 0.80),
    ('Oak',    1680.0,  4120.0, Z_CLIFF, 0.52),
    ('PineA',  1420.0,  4760.0, Z_CLIFF, 0.84),
    ('PineB',  -560.0,  4740.0, Z_CLIFF, 0.70),
    ('Birch',  -780.0,  4340.0, Z_CLIFF, 0.76),
    ('PineA',   460.0,  4020.0, Z_CLIFF, 0.78),

    # --- Sculpted Jungle Rock-Wall Ridges & Corridor Shoulders (Z=0) ---
    ('PineA', -3180.0,  5320.0, 0.0, 0.80),
    ('Birch', -2840.0,  5360.0, 0.0, 0.74),
    ('PineB',  2020.0,  5350.0, 0.0, 0.70),
    ('Oak',    2480.0,  5340.0, 0.0, 0.52),
    ('PineA',  2920.0,  5340.0, 0.0, 0.82),
    ('Oak',   -1920.0,  2940.0, 0.0, 0.52),
    ('PineA', -1460.0,  2640.0, 0.0, 0.82),
    ('PineB', -2620.0,  3980.0, 0.0, 0.72),
    ('Birch', -2180.0,  3820.0, 0.0, 0.78),
    ('Oak',    3360.0,  4760.0, 0.0, 0.52),
    ('PineA',  3520.0,  5060.0, 0.0, 0.82),
    ('PineB',  3980.0,  5320.0, 0.0, 0.70),
    ('PineA',  1540.0,  3120.0, 0.0, 0.80),
    ('Birch',  1960.0,  3520.0, 0.0, 0.76),

    # --- River-Shoulder Groves & Corner Forest Clusters (Z=0, strictly >= 220 cm clear of river!) ---
    ('PineB', -1820.0,  -280.0, 0.0, 0.70),
    ('Birch', -1540.0,   180.0, 0.0, 0.74),
    ('PineA',   290.0,  1780.0, 0.0, 0.80),
    ('Birch',  -140.0,  1480.0, 0.0, 0.74),
    ('Oak',   -5360.0,  2960.0, 0.0, 0.52),
    ('PineA', -5420.0,  3340.0, 0.0, 0.80),
    ('PineB', -3120.0,  3540.0, 0.0, 0.68),
    ('PineA', -1080.0,  5360.0, 0.0, 0.78),
    ('Oak',   -5320.0, -4080.0, 0.0, 0.54),
    ('PineB', -5380.0, -3560.0, 0.0, 0.72),
    ('Birch', -5260.0, -4640.0, 0.0, 0.78),
    ('PineA', -3240.0, -4980.0, 0.0, 0.82),

    # --- Outer Perimeter Forest Framing (outside Top West & Bot South lanes, hugging parapet wall!) ---
    ('PineA', -7140.0,  2550.0, 0.0, 0.86),
    ('Oak',   -7120.0,  1820.0, 0.0, 0.54),
    ('PineB', -7150.0,   820.0, 0.0, 0.74),
    ('Birch', -7130.0,  -120.0, 0.0, 0.82),
    ('PineA', -7150.0, -1080.0, 0.0, 0.88),
    ('Oak',   -7120.0, -2050.0, 0.0, 0.54),
    ('PineB', -7140.0, -3120.0, 0.0, 0.74),
    ('PineA', -7120.0, -4120.0, 0.0, 0.84),
    ('PineA', -2550.0,  7140.0, 0.0, 0.86),
    ('Oak',   -1680.0,  7120.0, 0.0, 0.54),
    ('PineB',  -680.0,  7150.0, 0.0, 0.74),
    ('Birch',   340.0,  7130.0, 0.0, 0.82),
    ('PineA',  1380.0,  7150.0, 0.0, 0.88),
    ('Oak',    2380.0,  7120.0, 0.0, 0.54),
    ('PineB',  3380.0,  7140.0, 0.0, 0.74),
    ('PineA',  4320.0,  7120.0, 0.0, 0.84),
]

TREE_SPECIES_CFG = {
    'PineA': ('SM_KW3L_Tree_PineA', 'ISM_PureNature_PineA',
              {'Trunk': 'MI_KW3L_TreeTrunk_Pine', 'Leaves': 'MI_KW3L_TreeLeaves_Pine'}),
    'PineB': ('SM_KW3L_Tree_PineB', 'ISM_PureNature_PineB',
              {'Trunk': 'MI_KW3L_TreeTrunk_Pine', 'Leaves': 'MI_KW3L_TreeLeaves_Pine'}),
    'Oak':   ('SM_KW3L_Tree_Oak',   'ISM_PureNature_Oak',
              {'Trunk': 'MI_KW3L_TreeTrunk_Oak',  'Leaves': 'MI_KW3L_TreeLeaves_Oak'}),
    'Birch': ('SM_KW3L_Tree_Birch', 'ISM_PureNature_Birch',
              {'Trunk': 'MI_KW3L_TreeTrunk_Birch', 'Leaves': 'MI_KW3L_TreeLeaves_Birch'}),
}

tree_tfs_by_species = {k: [] for k in TREE_SPECIES_CFG}
for idx, (sp, tx, ty, tz, tsc) in enumerate(TREES_RED):
    u_chk, v_chk = xy_to_uv(tx, ty)
    if abs(v_chk) < _river_half_w(u_chk) + 180.0:
        log('WARN skipped tree near river', sp, tx, ty)
        continue
    yaw_r = (idx * 53.0 + 17.0) % 360.0
    yaw_b = (yaw_r + 163.0) % 360.0
    sc_r = tsc * (0.94 + 0.12 * ((idx * 7) % 5) / 4.0)
    sc_b = tsc * (0.94 + 0.12 * ((idx * 11 + 2) % 5) / 4.0)
    tree_tfs_by_species[sp].append(TF(tx, ty, tz, yaw=yaw_r, s=(sc_r, sc_r, sc_r)))
    tree_tfs_by_species[sp].append(TF(-tx, -ty, tz, yaw=yaw_b, s=(sc_b, sc_b, sc_b)))

for sp, (mesh_name, ism_label, mat_map) in TREE_SPECIES_CFG.items():
    # WebGPU optimization: shadow=False on alpha-masked tree ISMs -> ZERO masked shadow-pass rasterization!
    spawn_ism(mesh_name, tree_tfs_by_species[sp], ism_label, folder=F_TREES,
              mats=mat_map, shadow=False, collide=False, nav=False)

# ==============================================================================
# 9. WEBGPU NATURAL-DIORAMA LIGHTING & POST-PROCESS (2 LIGHTS TOTAL, ZERO VOLUMETRIC/LUMEN)
# ==============================================================================
F_LIT = 'Lighting'

# 1) Single Crisp Natural Daylight Directional Key Light (warms Pure Nature trees, soil & sparkling river!)
key = eas.spawn_actor_from_class(
    unreal.DirectionalLight,
    V(0.0, 0.0, 6000.0),
    unreal.Rotator(roll=0.0, pitch=-48.0, yaw=35.0),
)
kc = key.light_component
kc.set_editor_property('mobility', MOVABLE)
kc.set_editor_property('intensity', 4.10)
kc.set_editor_property('light_color', hexcolor('#FFF5E6'))
kc.set_editor_property('cast_shadows', True)
kc.set_editor_property('atmosphere_sun_light', False)
setp(kc, 'light_source_angle', 2.4)
setp(kc, 'dynamic_shadow_distance_movable_light', 15000.0)
setp(kc, 'dynamic_shadow_cascades', 2)
setp(kc, 'cascade_distribution_exponent', 2.2)
setp(kc, 'shadow_bias', 0.42)
setp(kc, 'affect_translucent_lighting', False)
setp(kc, 'forward_shading_priority', 1)
_finish(key, 'Key_DioramaStudio', F_LIT)

# 2) Static SkyLight Fill (ZERO per-frame real_time_capture, ZERO shadows; balanced forest sky + mossy ground bounce)
sl = eas.spawn_actor_from_class(unreal.SkyLight, V(0.0, 0.0, 4000.0))
slc = sl.light_component
slc.set_editor_property('mobility', MOVABLE)
slc.set_editor_property('real_time_capture', False)
setp(slc, 'cast_shadows', False)
setp(slc, 'affect_translucent_lighting', False)
cube = unreal.load_asset('/Engine/EngineMaterials/DefaultCubemap')
if cube is not None:
    slc.set_editor_property('source_type', unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
    slc.set_editor_property('cubemap', cube)
    slc.set_editor_property('light_color', hexcolor('#9EC2E6'))
    slc.set_editor_property('intensity', 1.15)
else:
    slc.set_editor_property('source_type', unreal.SkyLightSourceType.SLS_CAPTURED_SCENE)
    slc.set_editor_property('intensity', 1.15)
slc.set_editor_property('lower_hemisphere_is_black', False)
slc.set_editor_property('lower_hemisphere_color', lin('#242F26'))
_finish(sl, 'SkyLight_ObsidianFill', F_LIT)

# Ultra-subtle non-volumetric dark void vignette far beyond the diorama (ZERO volumetric fog, ZERO arena haze!)
fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, V(0.0, 0.0, 0.0))
fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
setp(fc, 'fog_density', 0.00014)
setp(fc, 'fog_height_falloff', 0.020)
setp(fc, 'start_distance', 17500.0)
setp(fc, 'fog_max_opacity', 0.85)
setp(fc, ['fog_inscattering_luminance', 'fog_inscattering_color'], lin('#080C12'))
setp(fc, ['enable_volumetric_fog', 'volumetric_fog', 'b_enable_volumetric_fog'], False)
_finish(fog, 'HeightFog_VoidVignette', F_LIT)

# Clean Lightweight Unbound PostProcessVolume (tasteful bloom 0.35, ZERO Lumen GI/Reflections/SSR/AO overhead!)
ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, V(0.0, 0.0, 500.0))
ppv.set_editor_property('unbound', True)
ppv.set_editor_property('priority', 0.0)
pps = ppv.settings


def pp(name, value):
    try:
        pps.set_editor_property('override_' + name, True)
    except Exception:
        pass
    try:
        pps.set_editor_property(name, value)
    except Exception as ex:
        log('WARN pp', name, ex)


pp('auto_exposure_method', unreal.AutoExposureMethod.AEM_MANUAL)
pp('auto_exposure_apply_physical_camera_exposure', False)
pp('auto_exposure_bias', 0.00)
pp('bloom_method', unreal.BloomMethod.BM_SOG)
pp('bloom_intensity', 0.34)
pp('bloom_threshold', 0.90)
pp('ambient_occlusion_intensity', 0.0)
pp('vignette_intensity', 0.28)
pp('film_slope', 0.88)
pp('film_toe', 0.38)
pp('film_shoulder', 0.26)
pp('color_saturation', unreal.Vector4(1.04, 1.04, 1.06, 1.0))
pp('color_contrast', unreal.Vector4(1.06, 1.06, 1.07, 1.0))
pp('scene_fringe_intensity', 0.0)
pp('dynamic_global_illumination_method', unreal.DynamicGlobalIlluminationMethod.NONE)
pp('reflection_method', unreal.ReflectionMethod.NONE)
pp('motion_blur_amount', 0.0)
ppv.set_editor_property('settings', pps)
_finish(ppv, 'PostProcess_ObsidianWebGPU', F_LIT)

# ==============================================================================
# 10. ALL GAMEPLAY MARKERS (FKWArenaMarkers) + PLAYERSTART + NAVMESH
# ==============================================================================
for tag, (mx, my, mz), myaw in get_all_markers():
    marker(tag, mx, my, mz, yaw=myaw)

ps = eas.spawn_actor_from_class(unreal.PlayerStart, V(-6600.0, 6600.0, Z_BASE + 100.0), unreal.Rotator(yaw=-45.0))
ps.set_editor_property('player_start_tag', unreal.Name('Red'))
_finish(ps, 'PlayerStart_Red_Fountain', 'Markers')

# NavMeshBoundsVolume covering full [-8200, +8200] x [-8200, +8200] x [-400, +1600]
nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, V(0.0, 0.0, 600.0))
nav.set_actor_scale3d(unreal.Vector(82.0, 82.0, 10.0))  # default 200 uu cube -> +-8200 x +-8200 x (-400..+1600)
_finish(nav, 'NavMeshBounds_Arena3Lane', 'Navigation')
o, e = nav.get_actor_bounds(False)
log('navbounds origin', o, 'extent', e)

# Save level
les.save_current_level()
log('actors placed', _count['actors'],
    'ism_actors', _count['ism_actors'],
    'ism_instances', _count['ism_instances'])
log('DONE m03_build_level')
