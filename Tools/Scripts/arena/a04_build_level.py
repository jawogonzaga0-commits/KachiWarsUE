"""Arena step 4: build /Game/KachiWars/Maps/L_Arena from scratch (layout at spec §2 coordinates).
Places: decks, dais, bases, conduits, landmarks, perimeter, set dressing, lights/sky/fog/post,
hidden blocking collision, gameplay markers (Contracts §4), NavMeshBoundsVolume, PlayerStart.
Re-runnable: the map is deleted and rebuilt every run.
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

# ------------------------------------------------------------------ level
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
    """Static mesh actor. mats: {slotName: MI path}. collide: True -> BlockAll (floors only); props use hidden blockers."""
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
    if collide:
        c.set_collision_profile_name('BlockAll')
    else:
        c.set_collision_profile_name('NoCollision')
    c.set_editor_property('can_ever_affect_navigation', collide if nav is None else nav)
    if cull > 0:
        c.set_editor_property('ld_max_draw_distance', cull)
    return _finish(a, label, folder)


def team_mats(team, extra=None):
    t = 'Red' if team == RED else 'Blue'
    d = {'Team': 'MI_KW_Glow_' + t, 'TeamHot': 'MI_KW_GlowHot_' + t}
    d.update(extra or {})
    return d


def blocker(shape, loc, size, yaw=0.0, label=None):
    """Hidden-in-game collision (BlockAll) that also cuts the nav mesh. size in cm (x, y, z) - cylinder uses x as diameter."""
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


def ism(mesh, transforms, label, folder='Arena', mats=None, collide=False, shadow=True):
    """One actor with an InstancedStaticMeshComponent (falls back to separate actors if the subobject API is unavailable)."""
    try:
        a = eas.spawn_actor_from_class(unreal.Actor, unreal.Vector(0, 0, 0))
        sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        root = sds.k2_gather_subobject_data_for_instance(a)[0]
        params = unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.InstancedStaticMeshComponent, blueprint_context=None)
        h, fail = sds.add_new_subobject(params)
        comp = unreal.SubobjectDataBlueprintFunctionLibrary.get_associated_object(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h))
        comp.set_editor_property('mobility', STATIC)
        comp.set_static_mesh(unreal.load_asset(mesh if mesh.startswith('/') else ME + mesh))
        for slot, mp in (mats or {}).items():
            comp.set_material_by_name(slot, unreal.load_asset(mp if mp.startswith('/') else M + mp))
        comp.set_collision_profile_name('BlockAll' if collide else 'NoCollision')
        comp.set_editor_property('can_ever_affect_navigation', collide)
        comp.set_editor_property('cast_shadow', shadow)
        for t in transforms:
            comp.add_instance(t, world_space=True)
        n = comp.get_instance_count()
        if n != len(transforms):
            raise RuntimeError('instance count mismatch %d/%d' % (n, len(transforms)))
        return _finish(a, label, folder)
    except Exception as ex:
        log('WARN ISM fallback for', label, ex)
        try:
            eas.destroy_actor(a)
        except Exception:
            pass
        for i, t in enumerate(transforms):
            r = t.rotation.rotator()
            sm(mesh, t.translation, yaw=r.yaw, pitch=r.pitch, roll=r.roll, scale=(t.scale3d.x, t.scale3d.y, t.scale3d.z),
               label='%s_%02d' % (label, i), folder=folder, mats=mats, collide=collide, shadow=shadow)
        return None


def T(loc, yaw=0.0, scale=(1, 1, 1)):
    return unreal.Transform(loc, unreal.Rotator(yaw=yaw), unreal.Vector(*scale))


# ================================================================== 1. decks
tiles = [T(P(x, z, 0.0)) for x in range(-50, 51, 10) for z in range(-35, 36, 10)]
ism('SM_KW_DeckTile', tiles, 'Deck_Main_ISM', 'Arena/Deck', collide=False)
sm('SM_KW_SubDeck', P(0, 0), label='Deck_SubChassis', folder='Arena/Deck', collide=True)
sm('SM_KW_Dais', P(0, 0), label='Centre_Dais', folder='Arena/Centre', collide=True)

# ================================================================== 2. centre dais set (spec §2 centre)
F = 'Arena/Centre'
for sx in (-1, 1):
    for sz in (-1, 1):
        yaw = -45.0 if sx * sz > 0 else 45.0
        # three rotation.y = -pi/4 for sx*sz>0 -> UE yaw +45; mapping yaw = -deg(rotY)
        yaw = 45.0 if sx * sz > 0 else -45.0
        sm('SM_KW_DaisClamp', P(sx * 10.65, sz * 10.65, 0.0), yaw=yaw, label='Dais_Clamp', folder=F)
sm('SM_KW_DaisRail', P(-12.02, 0, 0.12), label='Dais_Rail_W', folder=F, mats={'Glow': 'MI_KW_Glow_Red'}, shadow=False)
sm('SM_KW_DaisRail', P(12.02, 0, 0.12), label='Dais_Rail_E', folder=F, mats={'Glow': 'MI_KW_Glow_Blue'}, shadow=False)
for sz in (-1, 1):
    sm('SM_KW_DaisRail', P(0, sz * 12.02, 0.12), yaw=90, label='Dais_Rail_NS', folder=F, shadow=False)
    for px in (-6.0, -3.0, 0.0, 3.0, 6.0):
        sm('SM_KW_LedPip', P(px, sz * 11.45, 0.205), label='Dais_Pip', folder=F, shadow=False, cull=12000)
sm('SM_KW_DaisCollar', P(0, 0, 0.0), label='Dais_Collar', folder=F)
sm('SM_KW_Medallion', P(0, 0, 0.215), yaw=0, label='Dais_Medallion', folder=F, shadow=False)
sm('SM_KW_HoloSplitRing', P(0, 0, 0.32), label='Dais_HoloRing_Team', folder=F, shadow=False)
sm('SM_KW_HoloTelemetry', P(0, 0, 0.46), label='Dais_HoloRing_Telemetry', folder=F, shadow=False)
sm('SM_KW_HoloCone', P(0, 0, 0.2), label='Dais_Spotlight_Cone', folder=F, shadow=False)
for i, (sx, sz) in enumerate(((-1, -1), (1, -1), (-1, 1), (1, 1))):
    sm('SM_KW_PillarSocket', P(sx * 9.5, sz * 9.5, 0.212), label='Pillar_Socket_%d' % (i + 1), folder=F, shadow=False,
       mats={'Glow': 'MI_KW_Glow_Red' if sx < 0 else 'MI_KW_Glow_Blue'})

# ================================================================== 3. conduits & PCB traces
F = 'Arena/Conduits'


def conduit(x1, z1, x2, z2, width_m, color):
    dx, dz = x2 - x1, z2 - z1
    length = math.hypot(dx, dz) * 100.0
    yaw = math.degrees(math.atan2(dz, dx))  # UE yaw of the (x,z)->(X,Y) direction
    housing = width_m * 100.0 * 1.9
    return sm('SM_KW_Conduit', P(x2, z2, 0.0), yaw=yaw, scale=(length / 100.0, housing / 100.0, 1.0), label='Conduit_' + color, folder=F,
              mats={'Glow': 'MI_KW_Conduit_' + color}, shadow=False)


for sgn, colr in ((-1, 'Red'), (1, 'Blue')):
    x_out, x_in = sgn * 31.2, sgn * 12.3
    conduit(x_out, -2.5, x_in, -2.5, 0.16, colr)
    conduit(x_out, 2.5, x_in, 2.5, 0.16, colr)
    conduit(x_out, 0.0, x_in, 0.0, 0.08, colr)
routes = [
    ([(-34, -12.8), (-25, -21.8), (-12.5, -21.8), (-5, -12.3)], 'Red'),
    ([(-34, 12.8), (-25, 21.8), (-12.5, 21.8), (-5, 12.3)], 'Red'),
    ([(34, -12.8), (25, -21.8), (12.5, -21.8), (5, -12.3)], 'Blue'),
    ([(34, 12.8), (25, 21.8), (12.5, 21.8), (5, 12.3)], 'Blue'),
    ([(0, -12.3), (0, -36.4)], 'Cyan'),
    ([(0, 12.3), (0, 36.4)], 'Cyan'),
]
for pts, colr in routes:
    for (x1, z1), (x2, z2) in zip(pts[:-1], pts[1:]):
        conduit(x1, z1, x2, z2, 0.11, colr)
node_pads = [(-25, -21.8, 'Red', 1.05), (-25, 21.8, 'Red', 1.05), (25, -21.8, 'Blue', 1.05), (25, 21.8, 'Blue', 1.05),
             (-21.5, 0, 'Red', 0.9), (21.5, 0, 'Blue', 0.9), (0, -24.5, 'Cyan', 0.95), (0, 24.5, 'Cyan', 0.95)]
for x, z, colr, s in node_pads:
    if abs(x) < 0.1:
        continue  # the rune shrines at (0, +-24) sit on these pads
    sm('SM_KW_NodePad', P(x, z, 0.0), scale=(s, s, 1), label='NodePad_' + colr, folder=F, mats={'Glow': 'MI_KW_Glow_' + colr}, shadow=False,
       cull=15000)

# ================================================================== 4. team bases (mirrored)
BASES = [
    dict(team=RED, cx=-42.0, sign=-1, tint='Red'),
    dict(team=BLUE, cx=42.0, sign=1, tint='Blue'),
]
for b in BASES:
    t, cx, sg = b['team'], b['cx'], b['sign']
    F = 'Arena/Base_' + t
    tm = team_mats(t)
    sm('SM_KW_BaseDeck', P(cx, 0), label='Base_Deck_' + t, folder=F, collide=True, mats={'Top': 'MI_KW_Deck_Base' + t})
    for sz in (-1, 1):
        sm('SM_KW_BaseRailLong', P(cx, sz * 12.96, 0.16), label='Base_Rail_' + t, folder=F, mats=tm, shadow=False)
    front_x = cx - sg * 10.95
    for sz in (-1, 1):
        sm('SM_KW_BaseRailShort', P(front_x, sz * 8.1, 0.16), label='Base_FrontRail_' + t, folder=F, mats=tm, shadow=False)
    # entry ramp (local +X toward the centre)
    ramp_x = cx - sg * 11.0
    sm('SM_KW_BaseRamp', P(ramp_x - sg * 0.0, 0, 0.0), yaw=0.0 if sg < 0 else 180.0, label='Base_Ramp_' + t, folder=F, mats=tm, collide=True)
    for i in range(3):
        sm('SM_KW_Chevron', P(cx - sg * (8.6 + i * 1.15), 0, 0.222), yaw=0.0 if sg < 0 else 180.0, scale=(1, 1.0 - i * 0.16, 1),
           label='Base_Chevron_' + t, folder=F, mats=tm, shadow=False)
    # Reactor Nexus / Ancient Core (x = +-46)
    sm('SM_KW_Reactor', P(cx + sg * 4.0, 0, 0.22), yaw=0.0 if sg < 0 else 180.0, label='Base_ReactorCore_' + t, folder=F,
       mats=team_mats(t, {'Cyan': 'MI_KW_Glow_Cyan' if t == BLUE else 'MI_KW_Glow_RedAccent'}))
    blocker('cyl', P(cx + sg * 4.0, 0, 0.22), (700, 700, 650), label='Block_Reactor_' + t)
    # Healing fountain (x = +-39)
    sm('SM_KW_Fountain', P(cx - sg * 3.0, 0, 0.22), label='Base_Fountain_' + t, folder=F, mats=tm, shadow=False)
    # Turrets (+-31.8, +-9.4) - decorative (spec: no attack code)
    tx = cx - sg * 10.2
    for i, sz in enumerate((-1, 1)):
        sm('SM_KW_Turret', P(tx, sz * 9.4, 0.22), yaw=0.0 if sg < 0 else 180.0, label='Base_Turret_%s_%d' % (t, i + 1), folder=F, mats=tm)
        blocker('cyl', P(tx, sz * 9.4, 0.22), (320, 320, 520), label='Block_Turret_%s_%d' % (t, i + 1))
    # Combine portal: red (-42, +8), blue (+42, -8)
    pz = 8.0 if t == RED else -8.0
    sm('SM_KW_CombinePortal', P(cx, pz, 0.22), label='Base_CombinePortal_' + t, folder=F, mats=tm, shadow=False)
    sm('SM_KW_HoloCylinder', P(cx, pz, 0.3), scale=(1.95, 1.95, 3.4), label='Base_CombinePortal_Beam_' + t, folder=F, shadow=False)
    # Teleport pads: base (-40,-8)/(40,8) <-> mid (-18,0)/(18,0)
    bz = -8.0 if t == RED else 8.0
    sm('SM_KW_TeleportPad', P(sg * 40.0, bz, 0.22), label='Teleport_%s_Base' % t, folder=F, mats=tm, shadow=False)
    sm('SM_KW_TeleportPad', P(sg * 18.0, 0.0, 0.0), label='Teleport_%s_Mid' % t, folder=F, mats=tm, shadow=False)
    # base shop kiosk
    kz = -9.0 if t == RED else 9.0
    sm('SM_KW_ShopKiosk', P(sg * 48.0, kz, 0.22), yaw=0.0 if sg < 0 else 180.0, label='Base_ShopKiosk_' + t, folder=F)
    blocker('cyl', P(sg * 48.0, kz, 0.22), (150, 150, 220), label='Block_Kiosk_' + t)
    # back-corner server racks (set dressing)
    for rz in (-11.2, -9.6, 9.6, 11.2):
        if (t == RED and rz < 0 and rz > -10) or (t == BLUE and rz > 0 and rz < 10):
            continue
        sm('SM_KW_ServerRack', P(sg * 51.6, rz, 0.22), yaw=0.0 if sg > 0 else 180.0, label='Base_Rack_' + t, folder=F,
           mats={'Team': 'MI_KW_Glow_' + t}, cull=14000)
        blocker('box', P(sg * 51.6, rz, 0.22), (100, 120, 240), label='Block_Rack_' + t)

# ================================================================== 5. perimeter
F = 'Arena/Perimeter'
WALL = MODELS + '/wall_modern_tech/StaticMeshes/SM_KW_WallModernTech'
CORNER = MODELS + '/corner_modern_neon/StaticMeshes/SM_KW_CornerModernNeon'
PYLON = MODELS + '/prop_tech_pylon/StaticMeshes/SM_KW_TechPylon'
wall_scale = (1.55, 1.35, 1.5)  # three (1.55, 1.5, 1.35) -> UE (X, Y=three z, Z=three y)
walls = []
for wx in (-43.8, -37.6, -31.4, -25.2, -19.0, -12.8, 12.8, 19.0, 25.2, 31.4, 37.6, 43.8):
    walls.append(T(P(wx, -38), yaw=180.0, scale=wall_scale))  # north, faces +Y (centre)
    walls.append(T(P(wx, 38), yaw=0.0, scale=wall_scale))     # south, faces -Y
for wz in (-27.8, -21.6, 21.6, 27.8):
    walls.append(T(P(-54, wz), yaw=90.0, scale=wall_scale))   # west, faces +X
    walls.append(T(P(54, wz), yaw=-90.0, scale=wall_scale))   # east, faces -X
ism(WALL, walls, 'Perimeter_Walls_ISM', F)
for zpos, yaw in ((-38.0, 0.0), (38.0, 180.0)):
    sm('SM_KW_Gateway', P(0, zpos), yaw=yaw, label='Gateway_' + ('North' if zpos < 0 else 'South'), folder=F)
    sm('SM_KW_HoloPlane', P(0, zpos, 0.05), yaw=yaw, scale=(15.4, 1, 4.55), label='Gateway_Barrier', folder=F, shadow=False)
    sm('SM_KW_LogoPlane', P(0, zpos + (0.215 if zpos < 0 else -0.215), 6.25), yaw=yaw + 180.0, scale=(2.5, 1, 2.2), label='Gateway_Logo', folder=F,
       shadow=False)
    sm(PYLON, P(-10.4, zpos * 0.9), scale=(1, 1, 1), label='Pylon_Gate', folder=F)
    sm(PYLON, P(10.4, zpos * 0.9), scale=(1, 1, 1), label='Pylon_Gate', folder=F)
for xpos, t in ((-54.4, RED), (54.4, BLUE)):
    sm('SM_KW_SideBay', P(xpos, 0), yaw=0.0 if xpos < 0 else 180.0, label='SideBay_' + t, folder=F, mats=team_mats(t))
    sm('SM_KW_HoloPlane', P(xpos, 0, 0.1), yaw=-90.0 if xpos < 0 else 90.0, scale=(33.2, 1, 5.1), label='SideBay_Screen_' + t, folder=F, shadow=False,
       mats={'Holo': 'MI_KW_SideBay_Navy' if xpos < 0 else ('MI_KW_Holo_' + t)})
    inward = 1.0 if xpos < 0 else -1.0
    sm('SM_KW_LogoPlane', P(xpos + inward * 0.35, 0, 1.0), yaw=90.0 if xpos < 0 else -90.0, scale=(14.0, 1, 3.2),
       label='SideBay_LogoScreen_' + t, folder=F, shadow=False, mats={'Logo': 'MI_KW_LogoWide'})
# corners: GLB bastion + triple neon rails (team rail colour by side)
for sx, sz in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
    sm(CORNER, P(sx * 51.6, sz * 35.6), scale=(1.65, 1.65, 1.65), label='Corner_Bastion', folder=F, mats={'NeonCyan_001': 'MI_KW_GlowDim_Cyan'})
    quad_yaw = {(1, 1): 0.0, (-1, 1): 90.0, (-1, -1): 180.0, (1, -1): 270.0}[(sx, sz)]
    sm('SM_KW_CornerRails', P(sx * 45.2, sz * 29.2), yaw=quad_yaw, label='Corner_NeonRails', folder=F,
       mats={'Team': 'MI_KW_Glow_Red' if sx < 0 else 'MI_KW_Glow_Blue'})
# tech pylons (dais corners, mid chokes) + team cap halos
pylons = [(-14.6, -14.6, 1.15, RED), (-14.6, 14.6, 1.15, RED), (14.6, -14.6, 1.15, BLUE), (14.6, 14.6, 1.15, BLUE),
          (-26.5, -10.8, 1.05, RED), (-26.5, 10.8, 1.05, RED), (26.5, -10.8, 1.05, BLUE), (26.5, 10.8, 1.05, BLUE)]
for x, z, s, t in pylons:
    sm(PYLON, P(x, z), scale=(s, s, s), label='Pylon_' + t, folder=F, mats={'PCWorthRed_001': 'MI_KW_Glow_' + t})
    sm('SM_KW_PylonHalo', P(x, z, 3.45 * s), scale=(s, s, s), label='Pylon_Halo_' + t, folder=F, mats=team_mats(t), shadow=False)
    blocker('cyl', P(x, z), (130 * s, 130 * s, 380 * s), label='Block_Pylon')
for x in (-10.4, 10.4):
    for z in (-34.2, 34.2):
        blocker('cyl', P(x, z), (130, 130, 380), label='Block_Pylon_Gate')
# perimeter blocking (walls, gateways' barriers, side bays) + corner fillers
# Every blocker must lie COMPLETELY inside the NavMeshBoundsVolume (+-5400 x +-3800): Recast clips geometry at the bounds and a
# clipped box no longer rasterises as solid, which leaves walkable floor inside it.
blocker('box', P(0, -37.2), (10780, 140, 700), label='Block_Wall_North')
blocker('box', P(0, 37.2), (10780, 140, 700), label='Block_Wall_South')
blocker('box', P(-53.2, 0), (140, 7580, 700), label='Block_Wall_West')
blocker('box', P(53.2, 0), (140, 7580, 700), label='Block_Wall_East')
# corner cut-offs (region |x| + |z| >= 81.74 m) as an axis-aligned staircase that stays inside the nav bounds
for sx, sz in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
    for x0 in (45.6, 47.0, 48.4, 49.8, 51.2):
        z0 = 81.74 - x0
        w, d = 53.9 - x0, 37.9 - z0
        blocker('box', P(sx * (x0 + w * 0.5), sz * (z0 + d * 0.5)), (w * 100.0, d * 100.0, 700), label='Block_Corner')

# ================================================================== 6. landmarks
F = 'Arena/Landmarks'
for name, z in (('North', -24.0), ('South', 24.0)):
    sm('SM_KW_RuneShrine', P(0, z), yaw=0.0 if z < 0 else 180.0, label='RuneShrine_' + name, folder=F)
    blocker('cyl', P(0, z), (180, 180, 80), label='Block_RuneShrine_' + name)
for name, x, z in (('West', -24.0, -30.0), ('East', 24.0, 30.0)):
    yaw = yaw_from_three(math.atan2(-x, -z))
    sm('SM_KW_SecretShop', P(x, z), yaw=yaw, label='SecretShop_' + name, folder=F)
    sm('SM_KW_HoloRing', P(x, z, 0.04), scale=(5.98, 5.98, 1), label='SecretShop_Range_' + name, folder=F, shadow=False,
       mats={'Holo': 'MI_KW_HoloRange_Gold'})
    # counter + two back columns
    r = math.radians(yaw)

    def loc(lx, ly):
        return unreal.Vector(x * 100 + lx * math.cos(r) - ly * math.sin(r), z * 100 + lx * math.sin(r) + ly * math.cos(r), 0)
    blocker('cyl', loc(0, -20), (200, 200, 120), label='Block_SecretShop_Counter')
    blocker('cyl', loc(-195, -115), (70, 70, 320), label='Block_SecretShop_Col')
    blocker('cyl', loc(195, -115), (70, 70, 320), label='Block_SecretShop_Col')
for name, z, prim, acc in (('NorthTitan', -33.0, 'Red', 'Violet'), ('SouthWarlord', 33.0, 'DeepRed', 'Orange')):
    yaw = 0.0 if z < 0 else 180.0
    sm('SM_KW_BossPit', P(0, z), yaw=yaw, label='BossPit_' + name, folder=F, mats={'Primary': 'MI_KW_Glow_' + prim, 'Accent': 'MI_KW_Glow_' + acc})
    for off in (-0.95, -0.35, 0.35, 0.95):
        a = math.radians(-90 + math.degrees(off) + yaw)
        blocker('cyl', unreal.Vector(575 * math.cos(a), z * 100 + 575 * math.sin(a), 0), (90, 90, 180), label='Block_BossSpire')
# neutral camps (spec §6) - floor sigils tinted by tier + a little dressing
CAMPS = [  # id, x, z, tier
    ('NWScouts', -24, -18, 1), ('SWSpiders', -24, 18, 1), ('NEBandits', 24, -18, 1), ('SESpiders', 24, 18, 1),
    ('NMidBruisers', -14, -25, 2), ('SMidGolems', 14, 25, 2), ('WAncientRonin', -32, 24, 3), ('EAncientStalkers', 32, -24, 3),
]
TIER_GLOW = {1: 'MI_KW_GlowDim_Emerald', 2: 'MI_KW_GlowDim_Gold', 3: 'MI_KW_GlowDim_Orange'}
for cid, x, z, tier in CAMPS:
    sm('SM_KW_CampSigil', P(x, z, 0.0), yaw=(x * 7 + z * 3) % 120, label='Camp_' + cid, folder=F + '/Camps', mats={'Tier': TIER_GLOW[tier]}, shadow=False)
    # dressing on the outward side of each camp
    ox, oz = (1 if x > 0 else -1), (1 if z > 0 else -1)
    for j, (dx, dz) in enumerate(((ox * 5.2, oz * 1.4), (ox * 4.6, oz * 3.4))):
        yaw = 15.0 * j + (x + z) % 30
        if j == 0:
            sm('SM_KW_Crate', P(x + dx, z + dz), yaw=yaw, label='Camp_Crate', folder=F + '/Camps', cull=14000)
            blocker('box', P(x + dx, z + dz), (130, 90, 95), yaw=yaw, label='Block_Crate')
        else:
            sm('SM_KW_ServerRack', P(x + dx, z + dz), yaw=yaw, label='Camp_Rack', folder=F + '/Camps', mats={'Team': TIER_GLOW[tier]}, cull=14000)
            blocker('box', P(x + dx, z + dz), (100, 120, 240), yaw=yaw, label='Block_Rack')

# painted floor decals (PC Worth mark / wordmark) in open deck areas
F = 'Arena/Decals'


def decal(mi_name, x, z, w, h, yaw=0.0, label='Decal'):
    d = eas.spawn_actor_from_class(unreal.DecalActor, P(x, z, 0.0), unreal.Rotator(pitch=-90.0, yaw=yaw))
    dc = d.decal
    dc.set_decal_material(unreal.load_asset(M + mi_name))
    dc.set_editor_property('decal_size', unreal.Vector(60.0, h * 50.0, w * 50.0))
    dc.set_editor_property('fade_screen_size', 0.0)
    return _finish(d, label, F)


decal('MI_KW_Decal_Mark', 14.0, -25.0, 5.2, 4.66, label='Decal_Mark_NE')
decal('MI_KW_Decal_Mark', -14.0, 25.0, 5.2, 4.66, label='Decal_Mark_SW')
for sx in (-1, 1):
    for sz in (-1, 1):
        decal('MI_KW_Decal_Logo', sx * 40.5, sz * 19.0, 9.0, 2.06, label='Decal_Logo_Base')

# ================================================================== 7. outer coliseum
F = 'Arena/Outer'
sm('SM_KW_Stands', P(0, 0), label='Coliseum_Stands', folder=F)
for sx, sz in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
    yaw = math.degrees(math.atan2(-sz, -sx))  # face the centre
    sm('SM_KW_LightMast', P(sx * 69.0, sz * 52.0, -0.3), yaw=yaw, label='Coliseum_LightMast', folder=F)
sky = sm('SM_KW_SkyDome', P(0, 0), scale=(3000, 3000, 3000), label='SkyDome', folder='Lighting', shadow=False)
sky.static_mesh_component.set_editor_property('affect_distance_field_lighting', False)

# ================================================================== 8. lighting / atmosphere / post
F = 'Lighting'


def hexcolor(h):
    r, g, b = bytes.fromhex(h.lstrip('#'))
    return unreal.Color(r=r, g=g, b=b, a=255)


def dir_light(label, yaw, pitch, lux, color, shadows):
    a = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 3000), unreal.Rotator(yaw=yaw, pitch=pitch))
    c = a.light_component
    c.set_editor_property('intensity', lux)
    c.set_editor_property('light_color', hexcolor(color))
    c.set_editor_property('cast_shadows', shadows)
    c.set_editor_property('mobility', MOVABLE)
    c.set_editor_property('atmosphere_sun_light', False)
    return _finish(a, label, F)


KEY = dir_light('Key_Directional', -135.0, -51.0, 7.0, '#FFF1E0', True)
KEY.light_component.set_editor_property('light_source_angle', 1.2)
FILL = dir_light('Fill_Directional', 36.9, -26.6, 1.6, '#2890E8', False)
RIM = dir_light('Rim_Directional', -61.7, -20.4, 1.2, '#CF151A', False)
for d, prio in ((KEY, 1), (FILL, 0), (RIM, 0)):
    try:
        d.light_component.set_editor_property('forward_shading_priority', prio)
    except Exception as ex:
        log('WARN forward_shading_priority', ex)

sl = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 2000))
slc = sl.light_component
slc.set_editor_property('mobility', MOVABLE)
slc.set_editor_property('real_time_capture', True)
slc.set_editor_property('source_type', unreal.SkyLightSourceType.SLS_CAPTURED_SCENE)
slc.set_editor_property('intensity', 1.0)
slc.set_editor_property('lower_hemisphere_is_black', False)
slc.set_editor_property('lower_hemisphere_color', lin('#0B1F30'))
_finish(sl, 'SkyLight', F)

fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, -200))
fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)


def setp(obj, names, value):
    for n_ in (names if isinstance(names, (list, tuple)) else [names]):
        try:
            obj.set_editor_property(n_, value)
            return True
        except Exception:
            pass
    log('WARN property not found', names)
    return False


setp(fc, 'fog_density', 0.018)
setp(fc, 'fog_height_falloff', 0.12)
setp(fc, 'start_distance', 2600.0)
setp(fc, 'fog_max_opacity', 0.9)
setp(fc, ['fog_inscattering_luminance', 'fog_inscattering_color'], lin('#0A1A2A'))
setp(fc, ['enable_volumetric_fog', 'volumetric_fog', 'b_enable_volumetric_fog'], True)
setp(fc, 'volumetric_fog_scattering_distribution', 0.35)
setp(fc, 'volumetric_fog_extinction_scale', 0.6)
setp(fc, 'volumetric_fog_albedo', unreal.Color(r=170, g=200, b=230, a=255))
setp(fc, ['volumetric_fog_distance'], 9000.0)
_finish(fog, 'HeightFog_Navy', F)

# ---- post process (unbound): fixed exposure, bloom, vignette, Lumen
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
pp('bloom_intensity', 0.7)
pp('bloom_threshold', -1.0)
pp('vignette_intensity', 0.38)
pp('film_slope', 0.86)
pp('film_toe', 0.56)
pp('film_shoulder', 0.24)
pp('color_saturation', unreal.Vector4(1.06, 1.06, 1.08, 1.0))
pp('color_contrast', unreal.Vector4(1.04, 1.04, 1.04, 1.0))
pp('scene_fringe_intensity', 0.15)
pp('dynamic_global_illumination_method', unreal.DynamicGlobalIlluminationMethod.LUMEN)
pp('reflection_method', unreal.ReflectionMethod.LUMEN)
pp('lumen_scene_lighting_quality', 1.0)
pp('lumen_final_gather_quality', 1.5)
pp('lumen_scene_detail', 1.5)
pp('lumen_reflection_quality', 1.0)
pp('lumen_surface_cache_resolution', 1.0)
pp('lumen_max_trace_distance', 12000.0)
pp('local_exposure_highlight_contrast_scale', 0.85)
pp('local_exposure_shadow_contrast_scale', 0.85)
pp('motion_blur_amount', 0.0)
ppv.set_editor_property('settings', s)
_finish(ppv, 'PostProcess_Unbound', F)


# ---- accent lights (no shadows; Lumen does the bounce)
def point(label, loc, color, cd, radius, shadows=False, source_radius=20.0):
    a = eas.spawn_actor_from_class(unreal.PointLight, loc)
    c = a.light_component
    c.set_editor_property('mobility', MOVABLE)
    c.set_editor_property('intensity_units', unreal.LightUnits.CANDELAS)
    c.set_editor_property('intensity', cd)
    c.set_editor_property('light_color', hexcolor(color))
    c.set_editor_property('attenuation_radius', radius)
    c.set_editor_property('cast_shadows', shadows)
    c.set_editor_property('source_radius', source_radius)
    return _finish(a, label, F + '/Accents')


def rect(label, loc, yaw, pitch, color, cd, radius, w, h):
    a = eas.spawn_actor_from_class(unreal.RectLight, loc, unreal.Rotator(yaw=yaw, pitch=pitch))
    c = a.light_component
    c.set_editor_property('mobility', MOVABLE)
    c.set_editor_property('intensity_units', unreal.LightUnits.CANDELAS)
    c.set_editor_property('intensity', cd)
    c.set_editor_property('light_color', hexcolor(color))
    c.set_editor_property('attenuation_radius', radius)
    c.set_editor_property('cast_shadows', False)
    c.set_editor_property('source_width', w)
    c.set_editor_property('source_height', h)
    c.set_editor_property('barn_door_angle', 70.0)
    return _finish(a, label, F + '/Accents')


point('Light_Centre_Cyan', P(0, 0, 3.8), '#00E5FF', 40.0, 1800)
point('Light_Reactor_Red', P(-46, 0, 4.6), '#CF151A', 220.0, 2800, source_radius=120)
point('Light_Reactor_Blue', P(46, 0, 4.6), '#1D8FE1', 220.0, 2800, source_radius=120)
point('Light_Fountain_Red', P(-39, 0, 1.2), '#00FF9D', 18.0, 900)
point('Light_Fountain_Blue', P(39, 0, 1.2), '#00FF9D', 18.0, 900)
point('Light_Rune_North', P(0, -24, 1.8), '#00E5FF', 25.0, 1000)
point('Light_Rune_South', P(0, 24, 1.8), '#00E5FF', 25.0, 1000)
point('Light_BossPit_North', P(0, -33, 2.0), '#A855F7', 45.0, 1400)
point('Light_BossPit_South', P(0, 33, 2.0), '#FF5A1F', 45.0, 1400)
point('Light_SecretShop_West', P(-24, -30, 2.4), '#A855F7', 30.0, 900)
point('Light_SecretShop_East', P(24, 30, 2.4), '#A855F7', 30.0, 900)
rect('Light_Gateway_North', P(0, -36.4, 4.6), 90.0, -35.0, '#CF151A', 60.0, 1800, 1400, 60)
rect('Light_Gateway_South', P(0, 36.4, 4.6), -90.0, -35.0, '#CF151A', 60.0, 1800, 1400, 60)
rect('Light_SideBay_Red', P(-52.8, 0, 3.0), 0.0, -12.0, '#CF151A', 90.0, 2600, 3000, 300)
rect('Light_SideBay_Blue', P(52.8, 0, 3.0), 180.0, -12.0, '#1D8FE1', 90.0, 2600, 3000, 300)
for sx, sz in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
    point('Light_Corner', P(sx * 49.5, sz * 33.0, 3.2), '#00FF9D', 30.0, 1200, source_radius=300)

# ================================================================== 9. gameplay markers (Contracts §4)
for t, sg in ((RED, -1), (BLUE, 1)):
    fx = sg * 39.0
    for n, (dx, dz) in enumerate(((0.0, 0.0), (-1.6, -2.0), (-1.6, 2.0), (1.4, -2.8), (1.4, 2.8))):
        marker('KW.HeroSpawn.%s.%d' % (t, n + 1), fx + sg * dx, dz, 0.22, yaw=0.0 if sg < 0 else 180.0)
    marker('KW.Core.' + t, sg * 46.0, 0.0, 0.22)
    marker('KW.Fountain.' + t, fx, 0.0, 0.22)
    marker('KW.Turret.%s.1' % t, sg * 31.8, -9.4, 0.22)
    marker('KW.Turret.%s.2' % t, sg * 31.8, 9.4, 0.22)
    marker('KW.Portal.' + t, sg * 42.0, 8.0 if t == RED else -8.0, 0.22)
    marker('KW.Teleport.%s.Base' % t, sg * 40.0, -8.0 if t == RED else 8.0, 0.22)
    marker('KW.Teleport.%s.Mid' % t, sg * 18.0, 0.0, 0.0)
    for n, rz in enumerate((-3.6, -1.2, 1.2, 3.6, -5.6, 5.6, 0.0)):
        marker('KW.MinionSpawn.%s.%d' % (t, n + 1), sg * 32.2, rz, 0.0, yaw=0.0 if sg < 0 else 180.0)
    marker('KW.MinionGoal.' + t, -sg * 37.0, 0.0, 0.0)
    marker('KW.Shop.' + t, sg * 48.0, -9.0 if t == RED else 9.0, 0.22)
for n, (sx, sz) in enumerate(((-1, -1), (1, -1), (-1, 1), (1, 1))):
    marker('KW.Pillar.%d' % (n + 1), sx * 9.5, sz * 9.5, 0.21)
for cid, x, z, tier in CAMPS:
    marker('KW.Camp.' + cid, x, z, 0.0)
marker('KW.Boss.NorthTitan', 0, -33, 0.0)
marker('KW.Boss.SouthWarlord', 0, 33, 0.0)
marker('KW.Boss.Calamity', 0, 0, 0.21)
marker('KW.Rune.North', 0, -24, 0.14)
marker('KW.Rune.South', 0, 24, 0.14)
marker('KW.SecretShop.West', -24, -30, 0.0)
marker('KW.SecretShop.East', 24, 30, 0.0)
marker('KW.CameraBounds.Min', -52, -38, 0.0)
marker('KW.CameraBounds.Max', 52, 38, 0.0)

ps = eas.spawn_actor_from_class(unreal.PlayerStart, P(-39.0, 0.0, 1.2), unreal.Rotator(yaw=0.0))
ps.set_editor_property('player_start_tag', unreal.Name('Red'))
_finish(ps, 'PlayerStart_Red_Fountain', 'Markers')

# ================================================================== 10. navigation
# NOTE: the volume must enclose the full height of every blocker - Recast clips geometry at the bounds and a box whose top
# face is clipped away leaves a walkable 'floor' inside it. Blockers are <= 7 m tall.
nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 400))
nav.set_actor_scale3d(unreal.Vector(54.0, 38.0, 6.0))  # default brush is 200 uu -> +-5400 x +-3800 x (-200..1000)
_finish(nav, 'NavMeshBounds_Arena', 'Navigation')
o, e = nav.get_actor_bounds(False)
log('navbounds origin', o, 'extent', e)

# ------------------------------------------------------------------ save
les.save_current_level()
log('actors placed', _count['actors'])
log('DONE a04_build_level')
