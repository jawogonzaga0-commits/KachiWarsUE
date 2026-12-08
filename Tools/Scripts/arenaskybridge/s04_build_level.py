"""Skybridge ARAM step 4: build /Game/KachiWars/Maps/L_Arena_Skybridge from scratch.

Places:
  1. Floating Skybridge Deck (Z=0, collision='complex'), glowing inlaid lane trim, armored hull & parapets,
     5 massive support pylons plunging into the clouds below.
  2. Red Nexus (West -56.5m: Crimson Crystal Cluster + Translucent Crimson Energy Shield Dome + CopperGold Dais + 5 orange spawn pads)
     & Blue Nexus (East +56.5m: Icy-Cyan Crystal Cluster + Gold Dais + 5 cyan spawn pads) + core NavMesh blockers.
  3. 4 Mid-Lane Crystal Spire Towers (Red T1/T2 fiery orange-red at -17.5/-38.5m; Blue T1/T2 icy cyan at +17.5/+38.5m) + tower blockers.
  4. Center Glowing Relic Pad at (0,0) + 4 Luminous Cyber-Crystal Foliage Stealth Bushes (tagged KW.Foliage).
  5. 6 Cascading Holographic Data-Waterfalls pouring off both flanks into the clouds.
  6. Multi-layered Billowing Cloud Sea, drifting mist wisps, 24+ Futuristic Sci-Fi Skyscrapers (background skyline +
     dramatic closer foreground framing towers), and Floating Aerial Relay Citadel with vertical cyan sky-beam.
  7. High-altitude overcast daylight lighting, atmospheric silver-blue HeightFog, Lumen PostProcessVolume,
     subtle local team crystal bounce lights, all required Skybridge gameplay markers, PlayerStart, and NavMeshBoundsVolume.

Re-runnable: clears and rebuilds L_Arena_Skybridge every run.
Run: & "...\Tools\kw_run.ps1" py "...\Tools\Scripts\arenaskybridge\s04_build_level.py"
"""
import math
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else
                r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arenaskybridge')
import unreal
from kwsky_common import *

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
M = MI + '/'
ME = MESH + '/'
STATIC = unreal.ComponentMobility.STATIC
MOVABLE = unreal.ComponentMobility.MOVABLE

# ==============================================================================
# Reset / Open L_Arena_Skybridge
# ==============================================================================
ensure_dir(ROOT + '/Maps')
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


def sm(mesh, loc, yaw=0.0, scale=(1, 1, 1), label=None, folder='Skybridge', mats=None,
       shadow=True, collide=False, pitch=0.0, roll=0.0, nav=None, tags=None, dfao=True):
    mesh_obj = unreal.load_asset(mesh if mesh.startswith('/') else ME + mesh)
    if mesh_obj is None:
        raise RuntimeError('missing mesh: ' + mesh)
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc, unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw))
    a.set_actor_scale3d(unreal.Vector(*scale))
    c = a.static_mesh_component
    c.set_static_mesh(mesh_obj)
    c.set_editor_property('mobility', STATIC)
    for slot, mp in (mats or {}).items():
        mat_obj = unreal.load_asset(mp if mp.startswith('/') else M + mp)
        if mat_obj is None:
            raise RuntimeError('missing mat: ' + mp)
        c.set_material_by_name(slot, mat_obj)
    c.set_editor_property('cast_shadow', shadow)
    c.set_collision_profile_name('BlockAll' if collide else 'NoCollision')
    c.set_editor_property('can_ever_affect_navigation', collide if nav is None else nav)
    if not dfao:
        try:
            c.set_editor_property('affect_distance_field_lighting', False)
        except Exception:
            pass
    return _finish(a, label, folder, tags=tags)


def blocker(shape, loc, size, yaw=0.0, label=None):
    """Hidden-in-game BlockAll NavMesh & physical collider. size in cm (x, y, z); cylinder uses x as diameter."""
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
    c.set_material(0, unreal.load_asset(M + 'MI_KW_SkyGlow_CyanSoft'))
    return _finish(a, label, 'Collision')


def marker(tag, x_m, y_m, z_m=0.0, yaw=0.0):
    a = eas.spawn_actor_from_class(unreal.TargetPoint, P(x_m, y_m, z_m), unreal.Rotator(yaw=yaw))
    return _finish(a, tag, 'Markers', tags=[tag])


# ==============================================================================
# 1. FLOATING SKYBRIDGE DECK, TRIM, ARMORED HULL, PYLONS & RAIL BLOCKERS
# ==============================================================================
F = 'Skybridge/Bridge'
sm('SM_KW_SkyDeck', P(0, 0, 0), label='Skybridge_Deck', folder=F, collide=True, shadow=True)
sm('SM_KW_SkyDeckTrim', P(0, 0, 0), label='Skybridge_DeckTrim', folder=F, collide=False, shadow=False)
sm('SM_KW_SkyBridgeHull', P(0, 0, 0), label='Skybridge_ArmoredHull', folder=F, collide=False, shadow=True)

# 5 Massive structural bridge support pylons plunging straight down into the cloud sea
for idx, px_m in enumerate((-52.0, -26.0, 0.0, 26.0, 52.0)):
    sm('SM_KW_SkyPylon', P(px_m, 0.0, -5.2), label='Skybridge_Pylon_%d' % (idx + 1), folder=F, collide=False, shadow=True)

# Invisible perimeter parapet blockers along every outer edge of the bridge deck so heroes never step into the void
parapet_poly = deck_polygon_cm(inset=-48.0)
for i in range(len(parapet_poly)):
    x0, y0 = parapet_poly[i]
    x1, y1 = parapet_poly[(i + 1) % len(parapet_poly)]
    L = math.hypot(x1 - x0, y1 - y0)
    if L < 5.0:
        continue
    yaw = math.degrees(math.atan2(y1 - y0, x1 - x0))
    blocker('box', unreal.Vector(0.5 * (x0 + x1), 0.5 * (y0 + y1), 0.0), (L + 40.0, 110.0, 420.0),
            yaw=yaw, label='Block_Parapet_%02d' % i)

# ==============================================================================
# 2. TWO ICONIC TEAM CRYSTAL NEXUS PLAZAS + 10 CIRCULAR HERO SPAWN PADS
# ==============================================================================
F = 'Skybridge/Nexuses'

# Red Nexus (West -56.5 m): Crimson Crystal Cluster + Translucent Red Energy Shield Dome + CopperGold Dais
sm('SM_KW_SkyNexusDais', P(-56.5, 0.0, 0.0), yaw=0.0, label='Nexus_Dais_Red', folder=F,
   mats={'Gold': 'MI_KW_SkyHull_CopperGold', 'TeamGlow': 'MI_KW_SkyGlow_Red'})
sm('SM_KW_SkyCrystalCluster', P(-56.5, 0.0, 0.0), yaw=12.0, scale=(0.90, 0.90, 0.90), label='Nexus_Crystal_Red', folder=F,
   mats={'Crystal': 'MI_KW_SkyCrystal_Red'})
sm('SM_KW_SkyShieldDome', P(-56.5, 0.0, 0.0), yaw=0.0, label='Nexus_ShieldDome_Red', folder=F,
   shadow=False, collide=False, dfao=False)
blocker('cyl', P(-56.5, 0.0, 0.0), (560.0, 560.0, 600.0), label='Block_Core_Red')

# Blue Nexus (East +56.5 m): Icy-Cyan Crystal Cluster + Brushed Gold Dais
sm('SM_KW_SkyNexusDais', P(56.5, 0.0, 0.0), yaw=180.0, label='Nexus_Dais_Blue', folder=F,
   mats={'Gold': 'MI_KW_SkyHull_Gold', 'TeamGlow': 'MI_KW_SkyGlow_Cyan'})
sm('SM_KW_SkyCrystalCluster', P(56.5, 0.0, 0.0), yaw=192.0, label='Nexus_Crystal_Blue', folder=F,
   mats={'Crystal': 'MI_KW_SkyCrystal_Blue'})
blocker('cyl', P(56.5, 0.0, 0.0), (560.0, 560.0, 600.0), label='Block_Core_Blue')

# 10 Circular Glowing Hero Spawn Pads (5 warm copper-orange arc around Red Nexus, 5 bright cyan arc around Blue Nexus)
for idx, (ax, ay) in enumerate(HERO_SPAWN_OFFSETS, start=1):
    sm('SM_KW_SkySpawnPad', P(-ax, ay, 0.0), yaw=0.0, label='SpawnPad_Red_%d' % idx, folder=F, shadow=False,
       mats={'TeamGlow': 'MI_KW_SkyPad_RedGlow', 'TeamCore': 'MI_KW_SkyPad_RedCore'})
    sm('SM_KW_SkySpawnPad', P(ax, ay, 0.0), yaw=180.0, label='SpawnPad_Blue_%d' % idx, folder=F, shadow=False,
       mats={'TeamGlow': 'MI_KW_SkyPad_BlueGlow', 'TeamCore': 'MI_KW_SkyPad_BlueCore'})

# ==============================================================================
# 3. 4 MID-LANE CRYSTAL SPIRE TOWERS (2 RED ORANGE-CRIMSON + 2 BLUE CYAN)
# ==============================================================================
F = 'Skybridge/Towers'
for team, tier, tx, ty, tyaw in TOWER_POSITIONS:
    is_red = (team == 'Red')
    mats = {
        'TeamGlow': 'MI_KW_SkyGlow_Orange' if is_red else 'MI_KW_SkyGlow_Cyan',
        'Crystal':  'MI_KW_SkyCrystal_RedTower' if is_red else 'MI_KW_SkyCrystal_Blue',
    }
    sm('SM_KW_SkyTower', P(tx, ty, 0.0), yaw=tyaw, label='SkyTower_%s_Mid_%d' % (team, tier),
       folder=F, mats=mats, shadow=True, collide=False)
    blocker('cyl', P(tx, ty, 0.0), (340.0, 340.0, 600.0), label='Block_Tower_%s_Mid_%d' % (team, tier))

# ==============================================================================
# 4. CENTER GLOWING RELIC PAD & 4 LUMINOUS CYBER-CRYSTAL STEALTH BUSHES
# ==============================================================================
F = 'Skybridge/Center'
sm('SM_KW_SkyRelicPad', P(0.0, 0.0, 0.0), label='Center_RelicPad', folder=F, shadow=False, collide=False)

for bname, bx, by, byaw, theme in CRYSTAL_BUSHES:
    if theme == 'teal':
        bmats = {'CrystalPrimary': 'MI_KW_SkyCrystal_BrushTeal', 'CrystalAccent': 'MI_KW_SkyCrystal_BrushAqua'}
    else:
        bmats = {'CrystalPrimary': 'MI_KW_SkyCrystal_BrushAqua', 'CrystalAccent': 'MI_KW_SkyCrystal_BrushViolet'}
    sm('SM_KW_SkyCrystalBrush', P(bx, by, 0.0), yaw=byaw, scale=(1.05, 1.05, 1.05),
       label='CrystalBrush_' + bname, folder=F + '/Bushes', mats=bmats,
       shadow=True, collide=False, tags=['KW.Foliage'])

# 10 Lush Tall Stealth Grass Patches hiding heroes in Top (-Y) & Bottom (+Y) extended wings + mid flanks!
for gname, gx, gy, gyaw, gsc in STEALTH_GRASS_PATCHES:
    sm('SM_KW_SkyStealthGrass', P(gx, gy, 0.0), yaw=gyaw, scale=(gsc, gsc, 1.05),
       label='StealthGrass_' + gname, folder=F + '/Grass',
       shadow=True, collide=False, nav=False, tags=['KW.Foliage', 'KW.Grass'])

# ==============================================================================
# 5. 6 CASCADING HOLOGRAPHIC DATA-WATERFALLS
# ==============================================================================
F = 'Skybridge/Waterfalls'
for wname, wx, wy, wyaw, wscale in WATERFALLS:
    sm('SM_KW_SkyWaterfall', P(wx, wy, -0.4), yaw=wyaw, scale=(wscale, 1.0, 1.0),
       label='Waterfall_' + wname, folder=F, shadow=False, collide=False, dfao=False)

# ==============================================================================
# 6. EPIC CLOUD SEA, DRIFTING MIST, FUTURISTIC SKYSCRAPERS & FLOATING AERIAL RELAY
# ==============================================================================
F_CLOUD = 'Skybridge/Clouds'

# Vast seamless cloud-sea horizon floor at Z = -44 m
sm('SM_KW_SkyCloudSheet', P(0, 0, -44.0), label='CloudSea_HorizonSheet', folder=F_CLOUD, shadow=False, collide=False, dfao=False)

# 48 Sculpted overlapping billowing cumulus cloud banks swirling beneath & around the bridge!
# Carefully sculpted so dramatic thick cloud billows frame the bridge pylons & waterfalls in iso_ref & overview!
CLOUD_BANKS = [
    # Near-bridge lush billowing banks (Z = -24..-34 m)
    (-55, -24, -27,  15, 1.25, 1.15, 1.10), (-22, -26, -26,  42, 1.35, 1.20, 1.15),
    ( 14, -28, -28,  78, 1.30, 1.15, 1.08), ( 48, -24, -26, 118, 1.25, 1.10, 1.05),
    (-62,  26, -26, 165, 1.35, 1.20, 1.10), (-26,  28, -25, 210, 1.40, 1.25, 1.15),
    ( 12,  30, -24, 245, 1.45, 1.30, 1.20), ( 48,  28, -26, 290, 1.35, 1.20, 1.12),
    (  0,   0, -32,  30, 1.50, 1.35, 1.05), (-38,   2, -31, 120, 1.40, 1.25, 1.05),
    ( 38,  -2, -31, 210, 1.40, 1.25, 1.05), (-82,   0, -26,  55, 1.45, 1.30, 1.15),
    ( 82,   0, -27, 145, 1.40, 1.25, 1.10),
    # Mid-distance grand cloud pillows framing the floating relay & skyline (dist 55..140 m)
    ( 34,  58, -24,  22, 1.65, 1.45, 1.25), ( -8,  66, -22,  65, 1.75, 1.55, 1.35),
    (-56,  64, -24, 110, 1.70, 1.50, 1.28), (-96,  44, -23, 152, 1.75, 1.55, 1.30),
    ( 76,  54, -25, 200, 1.65, 1.45, 1.25), (105,  22, -26, 240, 1.60, 1.45, 1.20),
    ( 72, -56, -26, 285, 1.65, 1.50, 1.25), ( 22, -64, -27, 320, 1.70, 1.50, 1.25),
    (-32, -66, -26,  12, 1.75, 1.55, 1.28), (-82, -54, -25,  48, 1.70, 1.50, 1.25),
    (-112, -16,-25,  88, 1.65, 1.45, 1.22), (110, -30, -27, 134, 1.60, 1.40, 1.18),
    # Outer dramatic cloud-horizon ridges (dist 140..320 m, rising gently to Z = -18..-26 m)
]
for i in range(22):
    ang = i * (360.0 / 22.0) + 8.0
    rad = math.radians(ang)
    dist = 155.0 + (i % 3) * 58.0
    cx = dist * math.cos(rad)
    cy = dist * math.sin(rad)
    cz = -22.0 - (i % 4) * 3.5
    sc = 2.2 + (i % 3) * 0.55
    CLOUD_BANKS.append((cx, cy, cz, ang * 1.7, sc, sc * 0.88, 1.35 + (i % 3) * 0.22))

for idx, (cx, cy, cz, cyaw, sx, sy, sz) in enumerate(CLOUD_BANKS):
    sm('SM_KW_SkyCloudBank', P(cx, cy, cz), yaw=cyaw, scale=(sx, sy, sz),
       label='CloudBank_%02d' % idx, folder=F_CLOUD, shadow=False, collide=False, dfao=False)

# Soft translucent drifting cloud mist veils wrapping bridge pylons, waterfalls & cloud-bank seams for painterly softness!
MIST_WISPS = [
    (-52, -20, -19, 1.35), (-18, -22, -20, 1.50), (20, -20, -19, 1.45), (52, -22, -20, 1.35),
    (-46,  22, -19, 1.45), ( -6,  24, -18, 1.55), (34,  22, -19, 1.45), (68,  20, -20, 1.40),
    ( 30,  52, -17, 1.75), (-24,  62, -17, 1.85), (-82,  24, -17, 1.75), (86, -12, -19, 1.65),
    (-62, -56, -17, 1.80), (  6, -58, -18, 1.75), ( 62, -52, -18, 1.70), (-110, 66, -16, 2.2),
    ( -10, 118, -16, 2.4), ( 78, 108, -16, 2.3),  (-95, -92, -16, 2.2), ( 20, -110, -17, 2.2),
]
for idx, (mx, my, mz, msc) in enumerate(MIST_WISPS):
    sm('SM_KW_SkyCloudWisp', P(mx, my, mz), yaw=idx * 33.0, scale=(msc, msc, 1.0),
       label='CloudWisp_%02d' % idx, folder=F_CLOUD + '/Wisps', shadow=False, collide=False, dfao=False)

# ---- 28 Futuristic Sci-Fi Skyscrapers piercing dramatically through the distant misty cloud sea! ----
F_CITY = 'Skybridge/Skyline'
# (mesh_type, x_m, y_m, z_base_m, yaw, sc_xy, sc_z, foreground_mat)
# Set back at realistic cinematic skyline depth (145..360 m) so atmospheric perspective fades them softly like reference!
SKYSCRAPERS = [
    # Iconic cruciform winged megatower rising gracefully through mist behind center-right of bridge in iso_ref!
    ('SM_KW_SkyScraperB',  -68.0,  156.0, -76.0,  140.0, 0.96, 0.98, False),
    # Tall sleek towers behind Red Nexus (top-right horizon in iso_ref)
    ('SM_KW_SkyScraperC', -122.0,  112.0, -80.0,  125.0, 0.92, 1.04, False),
    ('SM_KW_SkyScraperA', -172.0,  136.0, -84.0,  155.0, 1.05, 1.12, False),
    # Upper-left misty sci-fi skyline cluster behind the Floating Aerial Relay in iso_ref!
    ('SM_KW_SkyScraperA',   44.0,  198.0, -82.0,  115.0, 0.95, 1.08, False),
    ('SM_KW_SkyScraperC',    6.0,  224.0, -88.0,   92.0, 0.90, 1.02, False),
    ('SM_KW_SkyScraperA',   92.0,  176.0, -78.0,  138.0, 0.92, 1.05, False),
    ('SM_KW_SkyScraperC',  138.0,  144.0, -82.0,  158.0, 0.96, 1.06, False),
    ('SM_KW_SkyScraperA',  -30.0,  248.0, -90.0,  175.0, 1.10, 1.10, False),
    ('SM_KW_SkyScraperA',  -46.0,  295.0, -94.0,   64.0, 1.18, 1.12, False),
    ('SM_KW_SkyScraperC',   78.0,  265.0, -92.0,   32.0, 1.08, 1.14, False),
    ('SM_KW_SkyScraperB',  185.0,  196.0, -90.0,  110.0, 1.04, 1.08, False),
    # Dramatic closer dark-steel FOREGROUND framing towers peeking into bottom-left & bottom-right of iso_ref!
    ('SM_KW_SkyScraperC',  104.0,  -16.0, -98.0,  132.0, 0.85, 0.88, True),
    ('SM_KW_SkyScraperC',  -46.0,  -88.0, -100.0, 145.0, 0.88, 0.86, True),
    # Full 360-degree horizon skyline for overview, red_base, blue_base & live gameplay camera angles!
    ('SM_KW_SkyScraperA', -178.0,   20.0, -88.0,   20.0, 1.06, 1.08, False),
    ('SM_KW_SkyScraperB', -196.0,  -64.0, -88.0,   45.0, 1.05, 1.08, False),
    ('SM_KW_SkyScraperC', -154.0, -142.0, -86.0,   72.0, 1.00, 1.05, False),
    ('SM_KW_SkyScraperA',  -88.0, -186.0, -88.0,  104.0, 1.04, 1.08, False),
    ('SM_KW_SkyScraperC',  -12.0, -205.0, -92.0,  130.0, 1.08, 1.04, False),
    ('SM_KW_SkyScraperB',   68.0, -192.0, -90.0,  160.0, 1.04, 1.10, False),
    ('SM_KW_SkyScraperA',  148.0, -156.0, -88.0,  195.0, 1.04, 1.08, False),
    ('SM_KW_SkyScraperC',  198.0,  -84.0, -88.0,  220.0, 1.04, 1.08, False),
    ('SM_KW_SkyScraperA',  210.0,   24.0, -90.0,  255.0, 1.10, 1.08, False),
    ('SM_KW_SkyScraperA', -245.0,  188.0, -96.0,  140.0, 1.25, 1.24, False),
    ('SM_KW_SkyScraperC', -138.0,  252.0, -96.0,  165.0, 1.20, 1.22, False),
    ('SM_KW_SkyScraperA',   -8.0,  330.0, -100.0,  85.0, 1.32, 1.28, False),
    ('SM_KW_SkyScraperC',  168.0,  275.0, -98.0,  120.0, 1.24, 1.24, False),
    ('SM_KW_SkyScraperB',  260.0,  108.0, -96.0,  200.0, 1.20, 1.18, False),
    ('SM_KW_SkyScraperA', -265.0,  -20.0, -98.0,   12.0, 1.25, 1.20, False),
]
for idx, (mname, sx, sy, sz, syaw, scxy, scz, is_fore) in enumerate(SKYSCRAPERS):
    ov = {'Skyscraper': 'MI_KW_SkyHull_SkyscraperFore'} if is_fore else None
    sm(mname, P(sx, sy, sz), yaw=syaw, scale=(scxy, scxy, scz),
       label='Skyscraper_%02d' % idx, folder=F_CITY, mats=ov, shadow=False, collide=False, dfao=False)

# ---- Iconic Floating Aerial Relay Citadel + Delicate Vertical Glowing Cyan Sky-Beam! ----
sm('SM_KW_SkyRelay', P(30.0, 52.0, 6.0), yaw=24.0, scale=(0.86, 0.86, 0.86),
   label='Floating_AerialRelay', folder=F_CITY, shadow=True, collide=False)
sm('SM_KW_SkyBeam', P(30.0, 52.0, 6.0), yaw=0.0, scale=(0.90, 0.90, 1.0),
   label='Floating_AerialRelay_SkyBeam', folder=F_CITY, shadow=False, collide=False, dfao=False)

# ==============================================================================
# 7. HIGH-ALTITUDE OVERCAST DAYLIGHT LIGHTING, ATMOSPHERIC FOG & POST-PROCESS
# ==============================================================================
F_LIT = 'Lighting'

sky = sm('SM_KW_SkyDome', P(0, 0, 0), scale=(8500, 8500, 8500), label='SkyDome_Overcast', folder=F_LIT,
         shadow=False, collide=False, dfao=False)


def setp(obj, names, value):
    for n_ in (names if isinstance(names, (list, tuple)) else [names]):
        try:
            obj.set_editor_property(n_, value)
            return True
        except Exception:
            pass
    return False


def dir_light(label, yaw, pitch, lux, color, shadows):
    a = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 4500), unreal.Rotator(yaw=yaw, pitch=pitch))
    c = a.light_component
    c.set_editor_property('intensity', lux)
    c.set_editor_property('light_color', hexcolor(color))
    c.set_editor_property('cast_shadows', shadows)
    c.set_editor_property('mobility', MOVABLE)
    c.set_editor_property('atmosphere_sun_light', False)
    return _finish(a, label, F_LIT)


# Soft high-altitude directional sunlight (casts crisp diagonal bridge shadows & specular highlights on wet deck!)
KEY = dir_light('Key_OvercastSun', -135.0, -42.0, 4.1, '#FFF8F0', True)
KEY.light_component.set_editor_property('light_source_angle', 2.4)
try:
    KEY.light_component.set_editor_property('dynamic_shadow_distance_movable_light', 28000.0)
    KEY.light_component.set_editor_property('dynamic_shadow_cascades', 4)
    KEY.light_component.set_editor_property('cascade_distribution_exponent', 2.2)
    KEY.light_component.set_editor_property('shadow_bias', 0.35)
except Exception as ex:
    log('WARN key shadow params', ex)

# Cool sky-cloud bounce fill so dark-steel hull faces stay crisp & detailed (zero crushed blacks!)
FILL = dir_light('Fill_CloudBounce', 45.0, -32.0, 1.35, '#C8DCF0', False)
for d, prio in ((KEY, 1), (FILL, 0)):
    try:
        d.light_component.set_editor_property('forward_shading_priority', prio)
    except Exception:
        pass

sl = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 3200))
slc = sl.light_component
slc.set_editor_property('mobility', MOVABLE)
slc.set_editor_property('real_time_capture', True)
slc.set_editor_property('source_type', unreal.SkyLightSourceType.SLS_CAPTURED_SCENE)
slc.set_editor_property('intensity', 1.15)
slc.set_editor_property('lower_hemisphere_is_black', False)
slc.set_editor_property('lower_hemisphere_color', lin('#8EA7C2'))
_finish(sl, 'SkyLight_OvercastCloud', F_LIT)

# Atmospheric silver-blue ExponentialHeightFog fading distant skyscrapers & lower clouds into dreamy aerial perspective!
fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 1400))
fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
setp(fc, 'fog_density', 0.0046)
setp(fc, 'fog_height_falloff', 0.018)
setp(fc, 'start_distance', 7200.0)
setp(fc, 'fog_max_opacity', 0.86)
setp(fc, ['fog_inscattering_luminance', 'fog_inscattering_color'], lin('#B8CBE0'))
setp(fc, ['enable_volumetric_fog', 'volumetric_fog', 'b_enable_volumetric_fog'], False)
_finish(fog, 'HeightFog_CloudMist', F_LIT)

# Unbound PostProcessVolume (manual exposure, controlled crisp bloom 0.45 so crystals, towers, waterfalls & shield pop!)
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
pp('bloom_intensity', 0.45)
pp('bloom_threshold', 1.15)
pp('vignette_intensity', 0.14)
pp('film_slope', 0.88)
pp('film_toe', 0.53)
pp('film_shoulder', 0.26)
pp('color_saturation', unreal.Vector4(1.04, 1.04, 1.06, 1.0))
pp('color_contrast', unreal.Vector4(1.03, 1.03, 1.04, 1.0))
pp('scene_fringe_intensity', 0.0)
pp('dynamic_global_illumination_method', unreal.DynamicGlobalIlluminationMethod.LUMEN)
pp('reflection_method', unreal.ReflectionMethod.LUMEN)
pp('lumen_scene_lighting_quality', 1.0)
pp('lumen_final_gather_quality', 1.2)
pp('lumen_scene_detail', 1.2)
pp('lumen_reflection_quality', 1.0)
pp('lumen_surface_cache_resolution', 1.0)
pp('lumen_max_trace_distance', 12000.0)
pp('motion_blur_amount', 0.0)
ppv.set_editor_property('settings', s)
_finish(ppv, 'PostProcess_Skybridge', F_LIT)


# Subtle non-shadowing accent point lights so Nexuses, Towers & Center Relic cast wet colored sheen on the dark metallic deck!
def point(label, loc, color, cd, radius, source_radius=80.0):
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


point('Light_Nexus_Red',   P(-56.5, 0.0, 4.5), '#FF1824', 180.0, 2000.0, 160.0)
point('Light_Nexus_Blue',  P( 56.5, 0.0, 4.5), '#08DCFF', 180.0, 2000.0, 160.0)
point('Light_Tower_Red2',  P(-38.5, 0.0, 4.8), '#FF4414', 100.0, 1400.0, 90.0)
point('Light_Tower_Red1',  P(-17.5, 0.0, 4.8), '#FF4414', 100.0, 1400.0, 90.0)
point('Light_Tower_Blue1', P( 17.5, 0.0, 4.8), '#0AD8FF', 100.0, 1400.0, 90.0)
point('Light_Tower_Blue2', P( 38.5, 0.0, 4.8), '#0AD8FF', 100.0, 1400.0, 90.0)
point('Light_Center_Relic',P(  0.0, 0.0, 2.2), '#18E4FF',  55.0, 1000.0, 70.0)
point('Light_AerialRelay', P( 30.0, 52.0, 11.0), '#1CE4FF', 220.0, 2800.0, 180.0)

# ==============================================================================
# 8. ALL REQUIRED SKYBRIDGE GAMEPLAY MARKERS + PLAYERSTART + NAVMESH
# ==============================================================================
for tag, mx, my, mz, myaw in get_skybridge_markers():
    marker(tag, mx, my, mz, yaw=myaw)

ps = eas.spawn_actor_from_class(unreal.PlayerStart, P(-60.5, 0.0, 1.2), unreal.Rotator(yaw=0.0))
ps.set_editor_property('player_start_tag', unreal.Name('Red'))
_finish(ps, 'PlayerStart_Red_Fountain', 'Markers')

# NavMeshBoundsVolume enclosing the full extended skybridge deck (+-66m x +-25m) + all 6m blockers cleanly!
nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 400))
nav.set_actor_scale3d(unreal.Vector(70.0, 30.0, 6.0))  # default brush 200 uu -> +-7000 x +-3000 x (-200..1000)
_finish(nav, 'NavMeshBounds_Skybridge', 'Navigation')
o, e = nav.get_actor_bounds(False)
log('navbounds origin', o, 'extent', e)

# Save level
les.save_current_level()
log('actors placed', _count['actors'])
log('DONE s04_build_level')
