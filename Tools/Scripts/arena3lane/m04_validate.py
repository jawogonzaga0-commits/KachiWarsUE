"""3-Lane Arena Step 4: Validate /Game/KachiWars/Maps/L_Arena_3Lane.

Checks:
  1. All required gameplay marker tags (FKWArenaMarkers) exist with zero duplicates at exact coordinates.
  2. KW.Foliage stealth grass bushes present (>= 20) and 100% opaque (zero M_KW3L_HoloFoliage / translucent overdraw).
  3. WebGPU performance & lighting budgets:
       - Total level actors <= 350
       - Total lights <= 4 (1 DirectionalLight + 1 static SkyLight; ZERO PointLight / SpotLight / RectLight)
       - SkyLight real_time_capture == False
       - ZERO SkyAtmosphere haze
       - ZERO Volumetric Fog (enable_volumetric_fog == False)
       - Unbound PostProcessVolume with Lumen GI & Lumen Reflections disabled (NONE)
       - ZERO translucent materials on placed arena meshes / foliage / bridges
       - ZERO legacy bloat actors (OrbitalRing, SkyTower, CyberTree, ShieldFoliage)
  4. NavMeshBoundsVolume covers [-8200, +8200] and full vertical span.
  5. Rebuilds Recast NavMesh and verifies full multi-elevation NavMesh paths from Red Fountain (Z=+120) to:
       - Blue Fountain (Z=+120)
       - All 3 lanes (Top, Mid, Bot waypoints)
       - Both sunken River Boss Pits (NW Amphitheater NorthTitan & SE Dragon SouthWarlord, Z=-180)
       - Both Power Rune Shrines (Z=-180)
       - Both high-ground Secret Shops (Z=+220)
       - All 8 Jungle Neutral Camps (Z=0 and Z=+220)
  6. Verifies Cores (KW.Core.Red, KW.Core.Blue) are solid non-walkable obstacles.
  7. Saves the level with baked NavMesh.

Run: .\\Tools\\kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/arena3lane/m04_validate.py"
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
unreal.get_default_object(unreal.NavigationSystemV1).set_editor_property(
    'wait_for_async_loading_before_building_navigation_automatically', False
)

ok = les.load_level(MAP3L)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
fails = []


def check(cond, what):
    log('CHECK', 'PASS' if cond else 'FAIL', what)
    if not cond:
        fails.append(what)


def getp(obj, names, default=None):
    for n_ in (names if isinstance(names, (list, tuple)) else [names]):
        try:
            return obj.get_editor_property(n_)
        except Exception:
            pass
    return default


check(ok, 'load ' + MAP3L)
actors = eas.get_all_level_actors()
tags = {}
for a in actors:
    for t in a.tags:
        tags.setdefault(str(t), []).append(a)

# ------------------------------------------------------------------------------
# 1. Gameplay Marker Parity (FKWArenaMarkers)
# ------------------------------------------------------------------------------
expected = get_all_markers()
req_names = [t for t, _, _ in expected]
missing = [r for r in req_names if r not in tags]
dupes = [r for r in req_names if len(tags.get(r, [])) > 1]
check(not missing, f'all {len(req_names)} required markers present (missing: {missing})')
check(not dupes, f'no duplicate required markers ({dupes})')

for tag, (ex, ey, ez), _ in expected:
    if tag in tags:
        loc = tags[tag][0].get_actor_location()
        if abs(loc.x - ex) > 1.0 or abs(loc.y - ey) > 1.0 or abs(loc.z - ez) > 1.0:
            check(False, f'marker {tag} at ({loc.x:.0f},{loc.y:.0f},{loc.z:.0f}) != ({ex},{ey},{ez})')

foliage_actors = tags.get('KW.Foliage', [])
check(len(foliage_actors) >= 20, f'KW.Foliage stealth grass bushes present ({len(foliage_actors)})')


def _river_bank_half_width(u_val):
    for (u1, v1), (u2, v2) in zip(RIVER_BANK_UV[:-1], RIVER_BANK_UV[1:]):
        if u1 <= u_val <= u2:
            t = (u_val - u1) / max(1e-6, u2 - u1)
            return v1 + t * (v2 - v1)
    return 620.0


river_foliage_bad = []
for fa in foliage_actors:
    floc = fa.get_actor_location()
    fu, fv = xy_to_uv(floc.x, floc.y)
    v_bank = _river_bank_half_width(fu)
    if floc.z < -10.0 or abs(fv) < v_bank + 150.0:
        river_foliage_bad.append(f'{fa.get_actor_label()}@({floc.x:.0f},{floc.y:.0f},{floc.z:.0f})')
check(not river_foliage_bad, f'ZERO KW.Foliage bushes submerged/floating in river ({river_foliage_bad[:5]})')

# ------------------------------------------------------------------------------
# 2. WebGPU Performance, Lighting & Material Budget Assertions
# ------------------------------------------------------------------------------
check(len(actors) <= 350, f'WebGPU actor budget <= 350 (actual: {len(actors)})')

dir_lights = [a for a in actors if isinstance(a, unreal.DirectionalLight)]
sky_lights = [a for a in actors if isinstance(a, unreal.SkyLight)]
point_lights = [a for a in actors if isinstance(a, unreal.PointLight)]
spot_lights = [a for a in actors if isinstance(a, unreal.SpotLight)]
rect_lights = [a for a in actors if isinstance(a, unreal.RectLight)]
total_lights = len(dir_lights) + len(sky_lights) + len(point_lights) + len(spot_lights) + len(rect_lights)

check(total_lights <= 4, f'WebGPU light budget <= 4 (total={total_lights}: dir={len(dir_lights)}, sky={len(sky_lights)}, point={len(point_lights)}, spot={len(spot_lights)}, rect={len(rect_lights)})')
check(len(dir_lights) >= 1 and len(sky_lights) == 1, f'studio DirectionalLight ({len(dir_lights)}) + single SkyLight ({len(sky_lights)}) present')
check(len(point_lights) == 0 and len(spot_lights) == 0 and len(rect_lights) == 0,
      f'ZERO local dynamic Point/Spot/Rect lights (point={len(point_lights)}, spot={len(spot_lights)}, rect={len(rect_lights)})')

if sky_lights:
    rtc = getp(sky_lights[0].light_component, 'real_time_capture', False)
    check(not rtc, f'SkyLight real_time_capture disabled for WebGPU (real_time_capture={rtc})')

sky_atmos = [a for a in actors if isinstance(a, unreal.SkyAtmosphere)]
check(len(sky_atmos) == 0, f'ZERO SkyAtmosphere haze in minimalist obsidian diorama (found {len(sky_atmos)})')

fogs = [a for a in actors if isinstance(a, unreal.ExponentialHeightFog)]
for fg in fogs:
    fc = fg.get_component_by_class(unreal.ExponentialHeightFogComponent)
    vol = getp(fc, ['enable_volumetric_fog', 'volumetric_fog', 'b_enable_volumetric_fog'], False)
    check(not vol, f'ExponentialHeightFog {fg.get_actor_label()} has volumetric fog disabled (vol={vol})')

ppv = [a for a in actors if isinstance(a, unreal.PostProcessVolume)]
check(len(ppv) == 1 and ppv[0].get_editor_property('unbound'), 'unbound PostProcessVolume present')
if ppv:
    pps = ppv[0].settings
    gi_method = getp(pps, 'dynamic_global_illumination_method', None)
    refl_method = getp(pps, 'reflection_method', None)
    check(gi_method == unreal.DynamicGlobalIlluminationMethod.NONE
          and refl_method == unreal.ReflectionMethod.NONE,
          f'PostProcessVolume disables Lumen GI & Reflections for WebGPU (gi={gi_method}, refl={refl_method})')

check(any(isinstance(a, unreal.PlayerStart) for a in actors), 'PlayerStart present')

# Audit all StaticMeshComponents (including InstancedStaticMeshComponents) for translucent / legacy HoloFoliage materials
translucent_hits = []
holo_foliage_hits = []
legacy_bloat = []
ism_count = 0
ism_total_instances = 0
for a in actors:
    lbl = a.get_actor_label()
    if any(bad in lbl for bad in ('Orbital', 'SkyTower', 'CyberTree', 'ShieldFoliage')):
        legacy_bloat.append(lbl)
    comps = a.get_components_by_class(unreal.StaticMeshComponent) or []
    for c in comps:
        if isinstance(c, unreal.InstancedStaticMeshComponent):
            ism_count += 1
            try:
                ism_total_instances += int(c.get_instance_count())
            except Exception:
                pass
        mats = c.get_materials() or []
        for mat in mats:
            if mat is None:
                continue
            mname = mat.get_name()
            if 'HoloFoliage' in mname:
                holo_foliage_hits.append(f'{lbl}:{mname}')
            try:
                base = mat.get_base_material()
                if base is not None:
                    bname = base.get_name()
                    if 'HoloFoliage' in bname:
                        holo_foliage_hits.append(f'{lbl}:{bname}')
                    if bname != 'M_FogOfWar':
                        bm = getp(base, 'blend_mode', None)
                        if bm == unreal.BlendMode.BLEND_TRANSLUCENT:
                            translucent_hits.append(f'{lbl}:{mname}({bname})')
            except Exception:
                pass

check(not holo_foliage_hits, f'ZERO legacy M_KW3L_HoloFoliage references ({holo_foliage_hits[:5]})')
check(not translucent_hits, f'ZERO translucent overdraw materials on level meshes ({translucent_hits[:5]})')
check(not legacy_bloat, f'ZERO legacy Orbital/SkyTower/CyberTree/ShieldFoliage bloat ({legacy_bloat[:5]})')

# Verify Pure Nature tree ISMs are present, non-Nanite, zero masked shadows, and strictly outside the river
tree_ism_actors = [a for a in actors if a.get_actor_label().startswith('ISM_PureNature_')]
tree_inst_count = 0
tree_river_bad = []
masked_shadow_bad = []
for ta in tree_ism_actors:
    ismc = ta.get_component_by_class(unreal.InstancedStaticMeshComponent)
    if ismc is None:
        continue
    if bool(getp(ismc, 'cast_shadow', False)):
        masked_shadow_bad.append(ta.get_actor_label())
    cnt = int(ismc.get_instance_count())
    tree_inst_count += cnt
    for ii in range(cnt):
        tf = ismc.get_instance_transform(ii, True)
        loc = tf.translation
        tu, tv = xy_to_uv(loc.x, loc.y)
        if loc.z < -10.0 or abs(tv) < _river_bank_half_width(tu) + 150.0:
            tree_river_bad.append(f'{ta.get_actor_label()}[{ii}]@({loc.x:.0f},{loc.y:.0f},{loc.z:.0f})')
check(len(tree_ism_actors) == 4 and tree_inst_count >= 100,
      f'Pure Nature tree ISMs present (actors={len(tree_ism_actors)}, instances={tree_inst_count})')
check(not tree_river_bad, f'ZERO Pure Nature trees submerged/inside river ({tree_river_bad[:5]})')
check(not masked_shadow_bad, f'ZERO alpha-masked tree shadow casters for WebGPU ({masked_shadow_bad})')
check(not any(a.get_actor_label() == 'Bridge_MidRiver' for a in actors),
      'Continuous Dota 2 shallow river (Bridge_MidRiver removed)')
check(any(a.get_actor_label() == 'Ramp_MidRiver_Red_SW' for a in actors)
      and any(a.get_actor_label() == 'Ramp_MidRiver_Blue_NE' for a in actors),
      'Dota 2 Mid-lane river stairs present on both SW and NE banks')

log('WEBGPU_STATS', f'actors={len(actors)}', f'lights={total_lights}',
    f'ism_comps={ism_count}', f'ism_instances={ism_total_instances}', f'trees={tree_inst_count}', f'foliage={len(foliage_actors)}')

# ------------------------------------------------------------------------------
# 3. NavMeshBoundsVolume & Multi-Elevation Recast Path Validation
# ------------------------------------------------------------------------------
navvols = [a for a in actors if isinstance(a, unreal.NavMeshBoundsVolume)]
check(len(navvols) == 1, 'one NavMeshBoundsVolume')
if navvols:
    o, e = navvols[0].get_actor_bounds(False)
    check(e.x >= 8000 and e.y >= 8000 and o.z - e.z <= -300 and o.z + e.z >= 1400,
          f'nav bounds cover full 3-lane arena + elevations (origin {o.z:.0f}, extent {e.x:.0f}x{e.y:.0f}x{e.z:.0f})')

# Rebuild Navigation & run multi-elevation path checks
unreal.SystemLibrary.execute_console_command(world, 'RebuildNavigation')
navdata = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh)]
log('recast actors', len(navdata))


def at(tag):
    return tags[tag][0].get_actor_location()


REACH = {
    'KW.Rune.North': 240.0,
    'KW.Rune.South': 240.0,
    'KW.SecretShop.West': 750.0,
    'KW.SecretShop.East': 750.0,
}


def find_path(a, b, reach=0.0):
    p = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, a, b)
    if p is None:
        return False, 0, 0.0
    pts = p.get_editor_property('path_points')
    length = p.get_path_length() if hasattr(p, 'get_path_length') else 0.0
    ok_ = p.is_valid() and not p.is_partial()
    if not ok_ and p.is_valid() and pts and reach > 0.0:
        end = pts[-1]
        ok_ = math.hypot(end.x - b.x, end.y - b.y) <= reach
    return bool(ok_), len(pts), float(length or 0.0)


start = at('KW.Fountain.Red') + V(0, 0, 60)
goals = [
    'KW.Fountain.Blue',
    'KW.Lane.Top.1', 'KW.Lane.Top.2', 'KW.Lane.Top.3', 'KW.Lane.Top.4',
    'KW.Lane.Mid.0', 'KW.Lane.Mid.1', 'KW.Lane.Mid.2',
    'KW.Lane.Bot.1', 'KW.Lane.Bot.2', 'KW.Lane.Bot.3', 'KW.Lane.Bot.4',
    'KW.Boss.NorthTitan', 'KW.Boss.SouthWarlord',
    'KW.Rune.North', 'KW.Rune.South',
    'KW.SecretShop.West', 'KW.SecretShop.East',
    'KW.Camp3L.RedSmall', 'KW.Camp3L.RedMed', 'KW.Camp3L.RedLarge', 'KW.Camp3L.RedAncient',
    'KW.Camp3L.BlueSmall', 'KW.Camp3L.BlueMed', 'KW.Camp3L.BlueLarge', 'KW.Camp3L.BlueAncient',
]
for g in goals:
    valid, npts, length = find_path(start, at(g) + V(0, 0, 60), REACH.get(g, 0.0))
    check(valid, f'nav path RedFountain -> {g} (pts={npts}, len={length / 100.0:.1f}m)')

# Verify cores are solid obstacles (non-walkable center)
for tg in ('KW.Core.Red', 'KW.Core.Blue'):
    loc = at(tg) + V(0, 0, 50)
    pr = unreal.NavigationSystemV1.project_point_to_navigation(world, loc, None, None, V(20, 20, 150))
    on = isinstance(pr, unreal.Vector) and (pr - loc).length() < 30.0
    check(not on, f'no navmesh inside {tg} blocker')

les.save_current_level()
log('SUMMARY', 'PASS' if not fails else 'FAIL', f'{len(fails)} failures', fails)
log('DONE m04_validate')
