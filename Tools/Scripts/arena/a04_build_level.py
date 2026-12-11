"""Arena step 4: build /Game/KachiWars/Maps/L_Arena from scratch (Tactical Coliseum v2 — faithful 3D recreation of reference map).
Places: 12-vertex stepped-base octagonal slate-navy tiled deck + NE/SW protruding dark-navy octagonal boss alcoves,
crimson monolith perimeter & interior tactical cover walls with dark-navy plinths and embossed wall emblems,
5 recessed square hero spawn pads per base, 14 stepped square red-and-navy tactical turrets, inlaid white center crest,
clean studio backdrop & crisp daylight lighting, hidden BlockAll NavMesh blockers, all 58 KW.* gameplay markers,
NavMeshBoundsVolume, and PlayerStart.
Re-runnable: the map is cleared and rebuilt cleanly every run.
Run: kw_run.ps1 py <this file>
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena')
import unreal
from kw_arena_common import *

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
M = MI + '/'
ME = MESH + '/'
STATIC = unreal.ComponentMobility.STATIC
MOVABLE = unreal.ComponentMobility.MOVABLE
RED, BLUE = 'Red', 'Blue'
TILE = 4.2  # 4.2 m (420 cm) per floor grid tile -> expanded 138.6 m x 96.6 m Classic Coliseum footprint (+79% area)

# ------------------------------------------------------------------ level reset
ensure_dir(ROOT + '/Maps')
ok = False
if eal.does_asset_exist(MAP):
    ok = les.load_level(MAP)
    keep = (unreal.WorldSettings, unreal.Brush)
    n = 0
    for act in eas.get_all_level_actors():
        if isinstance(act, keep) and not isinstance(act, unreal.Volume):
            continue
        eas.destroy_actor(act)
        n += 1
    log('loaded existing', MAP, ok, 'cleared actors', n)
else:
    ok = les.new_level(MAP)
    log('new_level', MAP, ok)
if not ok:
    raise RuntimeError('could not open/create ' + MAP)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

_count = {'actors': 0}


def _finish(a, label, folder):
    if label:
        a.set_actor_label(label)
    if folder:
        a.set_folder_path(folder)
    _count['actors'] += 1
    return a


def sm(mesh, loc, yaw=0.0, scale=(1, 1, 1), label=None, folder='Arena', mats=None, shadow=True, collide=False, pitch=0.0, roll=0.0,
       cull=0.0, nav=None):
    mesh_obj = unreal.load_asset(mesh if mesh.startswith('/') else ME + mesh)
    if mesh_obj is None:
        raise RuntimeError('missing mesh ' + mesh)
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc, unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw))
    a.set_actor_scale3d(unreal.Vector(*scale))
    c = a.static_mesh_component
    c.set_static_mesh(mesh_obj)
    c.set_editor_property('mobility', STATIC)
    for slot, mp in (mats or {}).items():
        c.set_material_by_name(slot, unreal.load_asset(mp if mp.startswith('/') else M + mp))
    c.set_editor_property('cast_shadow', shadow)
    c.set_collision_profile_name('BlockAll' if collide else 'NoCollision')
    c.set_editor_property('can_ever_affect_navigation', collide if nav is None else nav)
    if cull > 0:
        c.set_editor_property('ld_max_draw_distance', cull)
    return _finish(a, label, folder)


def team_mats(team, extra=None):
    t = 'Red' if team == RED else 'Blue'
    d = {'Team': 'MI_KW_TacCore_' + t, 'TeamHot': 'MI_KW_TacCore_' + t}
    d.update(extra or {})
    return d


def blocker(shape, loc, size, yaw=0.0, label=None):
    """Hidden-in-game BlockAll NavMesh cutter. size in cm (x, y, z) - cylinder uses x as diameter."""
    mesh = '/Engine/BasicShapes/Cube' if shape == 'box' else '/Engine/BasicShapes/Cylinder'
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(loc.x, loc.y, loc.z + size[2] * 0.5), unreal.Rotator(yaw=yaw))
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
    c.set_material(0, unreal.load_asset(M + 'MI_KW_Holo_Cyan'))
    return _finish(a, label, 'Collision')


def marker(tag, x, z, y=0.0, yaw=0.0):
    a = eas.spawn_actor_from_class(unreal.TargetPoint, P(x, z, y), unreal.Rotator(yaw=yaw))
    a.set_editor_property('tags', [unreal.Name(tag)])
    return _finish(a, tag, 'Markers')


def wall_seg(x0, z0, x1, z1, outer=True, folder='Arena/Walls', label='Wall', add_block=True):
    """Spawn a continuous crimson+navy-plinth wall segment from (x0,z0) to (x1,z1) metres + matching NavMesh blocker."""
    dx, dz = x1 - x0, z1 - z0
    L = math.hypot(dx, dz)
    if L < 0.05:
        return None
    mx, mz = (x0 + x1) * 0.5, (z0 + z1) * 0.5
    yaw = math.degrees(math.atan2(dz, dx))
    mesh_name = 'SM_KW_TacWallOuter' if outer else 'SM_KW_TacWallInner'
    act = sm(mesh_name, P(mx, mz, 0.0), yaw=yaw, scale=(L, 1.0, 1.0), label=label, folder=folder, shadow=True, collide=False)
    if add_block:
        thick = 112.0 if outer else 102.0
        blocker('box', P(mx, mz, 0.0), (L * 100.0 + 36.0, thick, 520.0), yaw=yaw, label='Block_' + label)
    return act


def corner_post(x, z, outer=True, folder='Arena/Walls', label='CornerPost'):
    mesh_name = 'SM_KW_TacCornerOuter' if outer else 'SM_KW_TacCornerInner'
    return sm(mesh_name, P(x, z, 0.0), label=label, folder=folder, shadow=True, collide=False)


# ================================================================== 1. floor deck & studio ground
sm('SM_KW_TacDeck', P(0, 0, 0.0), label='Arena_TacticalDeck', folder='Arena/Deck', collide=True, shadow=True)
sm('SM_KW_TacStudioGround', P(0, 0, 0.0), label='Studio_BackdropGround', folder='Arena/Outer', collide=False, shadow=False)

# ================================================================== 2. outer 12-vertex perimeter walls + NE/SW boss alcoves
F = 'Arena/Perimeter'
# Vertices in metres (TILE = 4.2 m; expanded octagon R=11.5*TILE=48.3, base width 9*TILE=37.8, base depth 5*TILE=21.0 -> 138.6 m x 96.6 m)
V = [
    (-69.3,  18.9),  # 0  Red back-south
    (-69.3, -18.9),  # 1  Red back-north
    (-48.3, -18.9),  # 2  Red front-north
    (-18.9, -48.3),  # 3  NW chamfer top
    ( 18.9, -48.3),  # 4  NE chamfer top
    ( 48.3, -18.9),  # 5  Blue front-north
    ( 69.3, -18.9),  # 6  Blue back-north
    ( 69.3,  18.9),  # 7  Blue back-south
    ( 48.3,  18.9),  # 8  Blue front-south
    ( 18.9,  48.3),  # 9  SE chamfer bottom
    (-18.9,  48.3),  # 10 SW chamfer bottom
    (-48.3,  18.9),  # 11 Red front-south
]

# Solid outer walls (skipping index 4->5 NE chamfer and 10->11 SW chamfer which split around the two Boss Alcoves)
SOLID_EDGES = [
    (0, 1, 'Wall_RedBack'),
    (1, 2, 'Wall_RedSide_N'),
    (2, 3, 'Wall_Chamfer_NW'),
    (3, 4, 'Wall_Long_North'),
    (5, 6, 'Wall_BlueSide_N'),
    (6, 7, 'Wall_BlueBack'),
    (7, 8, 'Wall_BlueSide_S'),
    (8, 9, 'Wall_Chamfer_SE'),
    (9, 10, 'Wall_Long_South'),
    (11, 0, 'Wall_RedSide_S'),
]
for i0, i1, lbl in SOLID_EDGES:
    wall_seg(V[i0][0], V[i0][1], V[i1][0], V[i1][1], outer=True, folder=F, label=lbl)

for idx, (vx, vz) in enumerate(V):
    corner_post(vx, vz, outer=True, folder=F, label='OuterCorner_%02d' % idx)

# NE & SW Boss Alcoves centered at (+33.6, -33.6) and (-33.6, +33.6) with crimson chamfer stubs on each side
SQ2 = math.sqrt(0.5)
ALCOVE_HALF_SPAN = 5.58  # metres along chamfer from midpoint to clean butt-join at dark-navy alcove outer flank (y=+-560, zero Z-fight)
for name, mx, mz, out_yaw, p_start, p_end in (
    ('NorthTitan',   33.6, -33.6, -45.0, V[4],  V[5]),
    ('SouthWarlord', -33.6,  33.6, 135.0, V[10], V[11]),
):
    # Tangent along chamfer edge from p_start -> p_end
    tx = (p_end[0] - p_start[0]) / math.hypot(p_end[0] - p_start[0], p_end[1] - p_start[1])
    tz = (p_end[1] - p_start[1]) / math.hypot(p_end[0] - p_start[0], p_end[1] - p_start[1])
    gap_a = (mx - tx * ALCOVE_HALF_SPAN, mz - tz * ALCOVE_HALF_SPAN)
    gap_b = (mx + tx * ALCOVE_HALF_SPAN, mz + tz * ALCOVE_HALF_SPAN)
    wall_seg(p_start[0], p_start[1], gap_a[0], gap_a[1], outer=True, folder=F, label='Wall_BossStub_%s_A' % name)
    wall_seg(gap_b[0], gap_b[1], p_end[0], p_end[1], outer=True, folder=F, label='Wall_BossStub_%s_B' % name)

    # Dark-navy octagonal fortress alcove with continuous crimson exterior cladding & front/inner jamb crimson bars
    sm('SM_KW_TacBossAlcove', P(mx, mz, 0.0), yaw=out_yaw, label='BossAlcove_' + name, folder=F)

    # Exact local-to-world NavMesh blockers for Boss Alcove jambs & 5 thick chamber walls (leaving 6.0 m doorway open!)
    rad = math.radians(out_yaw)
    ca, sa = math.cos(rad), math.sin(rad)

    def alc_pt(lx_cm, ly_cm):
        wx = mx * 100.0 + lx_cm * ca - ly_cm * sa
        wy = mz * 100.0 + lx_cm * sa + ly_cm * ca
        return unreal.Vector(wx, wy, 0.0)

    for sy in (-1, 1):
        blocker('box', alc_pt(34, sy * 430), (175, 260, 520), yaw=out_yaw, label='Block_AlcoveJamb_' + name)
    alc_segs = [
        (45, -492, 512, -492),
        (512, -492, 808, -198),
        (808, -198, 808, 198),
        (808, 198, 512, 492),
        (512, 492, 45, 492),
    ]
    for si, (lx0, ly0, lx1, ly1) in enumerate(alc_segs):
        lmx, lmy = (lx0 + lx1) * 0.5, (ly0 + ly1) * 0.5
        seg_l = math.hypot(lx1 - lx0, ly1 - ly0)
        seg_yaw = out_yaw + math.degrees(math.atan2(ly1 - ly0, lx1 - lx0))
        blocker('box', alc_pt(lmx, lmy), (seg_l + 80.0, 150.0, 520.0), yaw=seg_yaw, label='Block_AlcoveWall_%s_%d' % (name, si))

# ================================================================== 3. interior tactical walls (100% 180-deg symmetric!)
F = 'Arena/InteriorWalls'

# 3a. Team Base Entrance Bulkhead Walls (exact 180-deg rotational mirror!)
# Red upper-left bent shoulder: (-48.3, -18.9) -> (-42.0, -12.6) -> (-42.0, -6.3)
wall_seg(-48.3, -18.9, -42.0, -12.6, outer=False, folder=F, label='BaseBulkhead_Red_N_Diag')
wall_seg(-42.0, -12.6, -42.0,  -6.3, outer=False, folder=F, label='BaseBulkhead_Red_N_Straight')
corner_post(-42.0, -12.6, outer=False, folder=F, label='Corner_Bulkhead_Red_N')
corner_post(-42.0,  -6.3, outer=False, folder=F, label='EndCap_Bulkhead_Red_N')
# Red lower-right straight wing: (-48.3, +18.9) -> (-48.3, +8.4)
wall_seg(-48.3,  18.9, -48.3,   8.4, outer=False, folder=F, label='BaseBulkhead_Red_S')
corner_post(-48.3, 8.4, outer=False, folder=F, label='EndCap_Bulkhead_Red_S')

# Blue lower-right bent shoulder (exact 180-deg mirror of Red upper-left!): (+48.3, +18.9) -> (+42.0, +12.6) -> (+42.0, +6.3)
wall_seg( 48.3,  18.9,  42.0,  12.6, outer=False, folder=F, label='BaseBulkhead_Blue_S_Diag')
wall_seg( 42.0,  12.6,  42.0,   6.3, outer=False, folder=F, label='BaseBulkhead_Blue_S_Straight')
corner_post( 42.0,  12.6, outer=False, folder=F, label='Corner_Bulkhead_Blue_S')
corner_post( 42.0,   6.3, outer=False, folder=F, label='EndCap_Bulkhead_Blue_S')
# Blue upper-left straight wing (exact 180-deg mirror of Red lower-right!): (+48.3, -18.9) -> (+48.3, -8.4)
wall_seg( 48.3, -18.9,  48.3,  -8.4, outer=False, folder=F, label='BaseBulkhead_Blue_N')
corner_post( 48.3, -8.4, outer=False, folder=F, label='EndCap_Bulkhead_Blue_N')

# 3b. NW Central Bunker U-Bracket + Outward North Spur
# Long wall: V = -3.2*TILE = -13.44 m, U from -5.6*TILE (-23.52) to +2.1*TILE (+8.82)
wall_seg(-23.52, -13.44,   8.82, -13.44, outer=False, folder=F, label='CenterBunker_NW_Main')
wall_seg(-23.52, -13.44, -23.52,  -2.94, outer=False, folder=F, label='CenterBunker_NW_HookW')
wall_seg(  8.82, -13.44,   8.82,  -2.94, outer=False, folder=F, label='CenterBunker_NW_HookE')
wall_seg(  4.20, -13.44,   4.20, -29.82, outer=False, folder=F, label='CenterBunker_NW_Spur')
for cx, cz in ((-23.52, -13.44), (8.82, -13.44), (4.20, -13.44), (-23.52, -2.94), (8.82, -2.94), (4.20, -29.82)):
    corner_post(cx, cz, outer=False, folder=F, label='Corner_Bunker_NW')

# 3c. SE Central Bunker U-Bracket + Outward South Spur (EXACT 180-deg mirror!)
wall_seg( -8.82,  13.44,  23.52,  13.44, outer=False, folder=F, label='CenterBunker_SE_Main')
wall_seg( 23.52,  13.44,  23.52,   2.94, outer=False, folder=F, label='CenterBunker_SE_HookE')
wall_seg( -8.82,  13.44,  -8.82,   2.94, outer=False, folder=F, label='CenterBunker_SE_HookW')
wall_seg( -4.20,  13.44,  -4.20,  29.82, outer=False, folder=F, label='CenterBunker_SE_Spur')
for cx, cz in ((23.52, 13.44), (-8.82, 13.44), (-4.20, 13.44), (23.52, 2.94), (-8.82, 2.94), (-4.20, 29.82)):
    corner_post(cx, cz, outer=False, folder=F, label='Corner_Bunker_SE')

# 3d. Two Standalone Outer Flank Cover Walls (exact 180-deg mirror, running along V!)
wall_seg(-21.42, -33.18, -21.42, -21.84, outer=False, folder=F, label='FlankCover_NW')
wall_seg( 21.42,  21.84,  21.42,  33.18, outer=False, folder=F, label='FlankCover_SE')
for cx, cz in ((-21.42, -33.18), (-21.42, -21.84), (21.42, 21.84), (21.42, 33.18)):
    corner_post(cx, cz, outer=False, folder=F, label='EndCap_Flank')

# ================================================================== 4. wall relief emblems & PC Worth center logo
F = 'Arena/Emblems'
# Official PC Worth center arena medallion logo inlaid cleanly on the slate-navy court (upright in gameplay camera)
sm('SM_KW_Medallion', P(0.0, 0.0, 0.025), yaw=0.0, scale=(1.15, 1.15, 1.0),
   label='Centre_PCWorthLogo', folder=F, mats={'Logo': 'MI_KW_TacPCWLogo'}, shadow=False)

# Outer wall emblems (local +Y = normal direction: yaw 0 -> +Y South, 180 -> -Y North, 90 -> -X West, -90 -> +X East)
sm('SM_KW_TacEmblem_Diamond', P(0.0, -48.3 + 0.475, 1.92), yaw=0.0, label='Emblem_NorthWall_Diamond', folder=F)
sm('SM_KW_TacEmblem_DoubleChevron', P(0.0, 48.3 + 0.475, 1.92), yaw=0.0, label='Emblem_SouthWall_OuterChevron', folder=F)
sm('SM_KW_TacEmblem_DoubleChevron', P(0.0, 48.3 - 0.475, 1.92), yaw=180.0, label='Emblem_SouthWall_InnerChevron', folder=F)
sm('SM_KW_TacEmblem_Diamond', P(69.3 - 0.475, 0.0, 1.92), yaw=90.0, label='Emblem_BlueBack_Diamond', folder=F)
sm('SM_KW_TacEmblem_DoubleV', P(-69.3 - 0.475, 0.0, 1.92), yaw=90.0, label='Emblem_RedBack_OuterV', folder=F)
sm('SM_KW_TacEmblem_Diamond', P(-69.3 + 0.475, 0.0, 1.92), yaw=-90.0, label='Emblem_RedBack_InnerDiamond', folder=F)

# Central bunker wall emblems (centered vertically well below the 295 cm top edge, matching reference faces!)
sm('SM_KW_TacEmblem_DoubleDiamond', P(-7.35, -13.44 + 0.425, 1.50), yaw=0.0, label='Emblem_BunkerNW_DoubleDiamond', folder=F)
sm('SM_KW_TacEmblem_DoubleV', P(7.35, 13.44 + 0.425, 1.50), yaw=0.0, label='Emblem_BunkerSE_OuterDoubleV', folder=F)
sm('SM_KW_TacEmblem_DoubleV', P(7.35, 13.44 - 0.425, 1.50), yaw=180.0, label='Emblem_BunkerSE_InnerDoubleV', folder=F)

# ================================================================== 5. recessed base spawn pads & 14 tactical turrets
F = 'Arena/Bases'
SPAWN_YS = (-12.6, -6.3, 0.0, 6.3, 12.6)  # 5 evenly spaced square spawn pads along each back wall
for team, sg in ((RED, -1), (BLUE, 1)):
    sx = sg * 64.8  # 4.5 m inside the +-69.3 m back wall
    for idx, sy in enumerate(SPAWN_YS):
        sm('SM_KW_TacSpawnPad', P(sx, sy, 0.0), label='SpawnPad_%s_%d' % (team, idx + 1), folder=F, shadow=True)
    # Sleek armored team Ancient Core inside base (between spawn row and center court)
    sm('SM_KW_TacCore', P(sg * 57.6, 0.0, 0.0), yaw=0.0 if sg < 0 else 180.0, label='Base_Core_' + team, folder=F, mats=team_mats(team))
    blocker('cyl', P(sg * 57.6, 0.0, 0.0), (450, 450, 360), label='Block_Core_' + team)

# All 14 Tactical Red-and-Navy Stepped Turrets (exact 180-deg symmetry matching reference image 14 for 14!)
F = 'Arena/Turrets'
TURRETS_HALF = [
    ('BaseInnerN',  -56.0, -11.5),  # (1) Inside Red base north -> KW.Turret.Red.1
    ('BaseInnerS',  -56.0,  11.5),  # (2) Inside Red base south -> KW.Turret.Red.2
    ('BaseOuterN',  -39.0,  -9.2),  # (3) Outside Red bent upper bulkhead
    ('BaseOuterS',  -43.2,  13.0),  # (4) Outside Red straight lower bulkhead
    ('FlankMidW',   -31.4, -19.0),  # (5) Mid-west open flank court
    ('SpurPocketN',  -1.8, -25.8),  # (6) Pocket tucked left of North Spur
    ('BossGuardN',   15.6, -24.5),  # (7) Guarding NE Boss Alcove approach
]
for tag, tx, tz in TURRETS_HALF:
    # Red / NW half
    sm('SM_KW_TacTurret', P(tx, tz, 0.0), yaw=0.0, label='Turret_Red_' + tag, folder=F)
    blocker('cyl', P(tx, tz, 0.0), (205, 205, 320), label='Block_Turret_Red_' + tag)
    # Exact 180-deg mirror on Blue / SE half
    sm('SM_KW_TacTurret', P(-tx, -tz, 0.0), yaw=180.0, label='Turret_Blue_' + tag, folder=F)
    blocker('cyl', P(-tx, -tz, 0.0), (205, 205, 320), label='Block_Turret_Blue_' + tag)

# ================================================================== 6. neutral camp coordinates (floor stays 100% clean — zero floor rings!)
CAMPS = [
    ('NWScouts',       -33.2, -25.6, 1),
    ('SWSpiders',      -29.5,  22.2, 1),
    ('NEBandits',       29.5, -22.2, 1),
    ('SESpiders',       33.2,  25.6, 1),
    ('NMidBruisers',    -8.6, -29.2, 2),
    ('SMidGolems',       8.6,  29.2, 2),
    ('WAncientRonin',  -20.2,  36.0, 3),
    ('EAncientStalkers', 20.2, -36.0, 3),
]

# ================================================================== 7. clean studio daylight sky & lighting
F = 'Lighting'
sky = sm('SM_KW_SkyDome', P(0, 0), scale=(3200, 3200, 3200), label='SkyDome_Studio', folder=F,
         mats={'Sky': 'MI_KW_TacSky'}, shadow=False)
sky.static_mesh_component.set_editor_property('affect_distance_field_lighting', False)


def hexcolor(h):
    r, g, b = bytes.fromhex(h.lstrip('#'))
    return unreal.Color(r=r, g=g, b=b, a=255)


def dir_light(label, yaw, pitch, lux, color, shadows):
    a = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 3500), unreal.Rotator(yaw=yaw, pitch=pitch))
    c = a.light_component
    c.set_editor_property('intensity', lux)
    c.set_editor_property('light_color', hexcolor(color))
    c.set_editor_property('cast_shadows', shadows)
    c.set_editor_property('mobility', MOVABLE)
    c.set_editor_property('atmosphere_sun_light', False)
    return _finish(a, label, F)


# Exact sun angle matching the reference image (casts crisp shadow leftwards off walls, illuminates +Y & +X crimson faces!)
KEY = dir_light('Key_Directional', -134.0, -40.0, 4.6, '#FFF8F2', True)
KEY.light_component.set_editor_property('light_source_angle', 1.4)
try:
    KEY.light_component.set_editor_property('dynamic_shadow_distance_movable_light', 34000.0)
    KEY.light_component.set_editor_property('dynamic_shadow_cascades', 4)
    KEY.light_component.set_editor_property('cascade_distribution_exponent', 2.2)
    KEY.light_component.set_editor_property('shadow_bias', 0.35)
except Exception as ex:
    log('WARN key shadow params', ex)

# Soft cool architectural fill so shaded crimson & dark-navy faces stay crisp and readable (zero pitch-black crushes)
FILL = dir_light('Fill_Directional', 46.0, -36.0, 1.05, '#C6D4E5', False)
for d, prio in ((KEY, 1), (FILL, 0)):
    try:
        d.light_component.set_editor_property('forward_shading_priority', prio)
    except Exception:
        pass

sl = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 2500))
slc = sl.light_component
slc.set_editor_property('mobility', MOVABLE)
slc.set_editor_property('real_time_capture', True)
slc.set_editor_property('source_type', unreal.SkyLightSourceType.SLS_CAPTURED_SCENE)
slc.set_editor_property('intensity', 1.25)
slc.set_editor_property('lower_hemisphere_is_black', False)
slc.set_editor_property('lower_hemisphere_color', lin('#546375'))
_finish(sl, 'SkyLight_Studio', F)

# Ultra-clean subtle studio aerial haze (keeps validation check satisfied with zero murky fog)
fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, -200))
fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)


def setp(obj, names, value):
    for n_ in (names if isinstance(names, (list, tuple)) else [names]):
        try:
            obj.set_editor_property(n_, value)
            return True
        except Exception:
            pass
    return False


setp(fc, 'fog_density', 0.0004)
setp(fc, 'fog_height_falloff', 0.25)
setp(fc, 'start_distance', 20000.0)
setp(fc, 'fog_max_opacity', 0.14)
setp(fc, ['fog_inscattering_luminance', 'fog_inscattering_color'], lin('#8C98A8'))
setp(fc, ['enable_volumetric_fog', 'volumetric_fog', 'b_enable_volumetric_fog'], False)
_finish(fog, 'HeightFog_CleanStudio', F)

# Clean Unbound PostProcess (crisp studio exposure, controlled bloom, sharp readability on Windows DX12 & WebGPU)
ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 500))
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
pp('auto_exposure_bias', 0.0)
pp('bloom_method', unreal.BloomMethod.BM_SOG)
pp('bloom_intensity', 0.14)
pp('bloom_threshold', 1.8)
pp('vignette_intensity', 0.08)
pp('film_slope', 0.88)
pp('film_toe', 0.52)
pp('film_shoulder', 0.26)
pp('color_saturation', unreal.Vector4(1.01, 1.01, 1.02, 1.0))
pp('color_contrast', unreal.Vector4(1.02, 1.02, 1.02, 1.0))
pp('scene_fringe_intensity', 0.0)
pp('dynamic_global_illumination_method', unreal.DynamicGlobalIlluminationMethod.LUMEN)
pp('reflection_method', unreal.ReflectionMethod.LUMEN)
pp('lumen_scene_lighting_quality', 1.0)
pp('lumen_final_gather_quality', 1.2)
pp('lumen_scene_detail', 1.2)
pp('lumen_reflection_quality', 1.0)
pp('lumen_surface_cache_resolution', 1.0)
pp('lumen_max_trace_distance', 10000.0)
pp('motion_blur_amount', 0.0)
ppv.set_editor_property('settings', s)
_finish(ppv, 'PostProcess_Unbound', F)

# ================================================================== 8. all 58 required gameplay markers (Contracts §4)
for t, sg in ((RED, -1), (BLUE, 1)):
    # 5 Hero Spawns directly on the 5 crimson-framed square pads along each back wall
    for idx, sy in enumerate(SPAWN_YS):
        marker('KW.HeroSpawn.%s.%d' % (t, idx + 1), sg * 64.8, sy, 0.10, yaw=0.0 if sg < 0 else 180.0)
    marker('KW.Core.' + t, sg * 57.6, 0.0, 0.0)
    marker('KW.Fountain.' + t, sg * 51.2, 0.0, 0.0)
    marker('KW.Turret.%s.1' % t, sg * 56.0, -11.5 if sg < 0 else 11.5, 0.0)
    marker('KW.Turret.%s.2' % t, sg * 56.0, 11.5 if sg < 0 else -11.5, 0.0)
    marker('KW.Portal.' + t, sg * 58.0, 7.2 if t == RED else -7.2, 0.0)
    # Teleportation pads placed cleanly in CORNERS (NEVER in center or middle lane!):
    # Red: Base NW corner (-52.8, -14.8) <-> Arena NW outer corner (-18.2, -43.6)
    # Blue: Base SE corner (+52.8, +14.8) <-> Arena SE outer corner (+18.2, +43.6)
    marker('KW.Teleport.%s.Base' % t, sg * 52.8, -14.8 if t == RED else 14.8, 0.0)
    marker('KW.Teleport.%s.Mid' % t, sg * 18.2, -43.6 if t == RED else 43.6, 0.0)
    # 7 Minion Spawns cleanly inside/at base gateway facing the arena
    for n, rz in enumerate((-4.0, -2.0, 0.0, 2.0, 4.0, -5.6, 5.6)):
        marker('KW.MinionSpawn.%s.%d' % (t, n + 1), sg * 44.0, rz, 0.0, yaw=0.0 if sg < 0 else 180.0)
    marker('KW.MinionGoal.' + t, -sg * 50.0, 0.0, 0.0)
    marker('KW.Shop.' + t, sg * 62.5, -14.8 if t == RED else 14.8, 0.0)

for n, (sx, sz) in enumerate(((-1, -1), (1, -1), (-1, 1), (1, 1))):
    marker('KW.Pillar.%d' % (n + 1), sx * 6.4, sz * 7.8, 0.0)
for cid, cx, cz, tier in CAMPS:
    marker('KW.Camp.' + cid, cx, cz, 0.0)

marker('KW.Boss.NorthTitan',   36.6, -36.6, 0.0)
marker('KW.Boss.SouthWarlord', -36.6,  36.6, 0.0)
marker('KW.Boss.Calamity',      0.0,   0.0, 0.0)
marker('KW.Rune.North',        12.8, -33.5, 0.0)
marker('KW.Rune.South',       -12.8,  33.5, 0.0)
marker('KW.SecretShop.West',   -6.5, -42.5, 0.0)
marker('KW.SecretShop.East',    6.5,  42.5, 0.0)
marker('KW.CameraBounds.Min', -71.5, -51.0, 0.0)
marker('KW.CameraBounds.Max',  71.5,  51.0, 0.0)

ps = eas.spawn_actor_from_class(unreal.PlayerStart, P(-51.2, 0.0, 1.2), unreal.Rotator(yaw=0.0))
ps.set_editor_property('player_start_tag', unreal.Name('Red'))
_finish(ps, 'PlayerStart_Red_Fountain', 'Markers')

# ================================================================== 9. navigation
# Volume encloses ALL walls, both protruding Boss Alcoves (+-42.5 m) and all blocker heights (<= 5.2 m) with generous margin.
nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 400))
nav.set_actor_scale3d(unreal.Vector(76.0, 56.0, 6.0))  # default brush 200 uu -> +-7600 x +-5600 x (-200..1000)
_finish(nav, 'NavMeshBounds_Arena', 'Navigation')
o, e = nav.get_actor_bounds(False)
log('navbounds origin', o, 'extent', e)

# ------------------------------------------------------------------ save
les.save_current_level()
log('actors placed', _count['actors'])
log('DONE a04_build_level')
