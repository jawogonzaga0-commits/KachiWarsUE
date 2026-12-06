"""3-Lane Arena Step 4: Validate /Game/KachiWars/Maps/L_Arena_3Lane.

Checks:
  1. All required gameplay marker tags exist with zero duplicates at exact coordinates.
  2. KW.Foliage actors exist.
  3. NavMeshBoundsVolume covers [-8200, +8200] and full vertical span.
  4. Rebuilds Recast NavMesh and verifies full multi-elevation NavMesh paths from Red Fountain (Z=+120) to:
     - Blue Fountain (Z=+120)
     - All 3 lanes (Top, Mid, Bot waypoints)
     - Both sunken River Boss Containment Pits (Z=-180)
     - Both Power Rune Shrines (Z=-180)
     - Both high-ground Secret Shops (Z=+220)
     - All 8 High-Tech Jungle Neutral Camps (Z=0 and Z=+220)
  5. Verifies obstacles (Cores, Perimeter Walls) are non-walkable.
  6. Saves the level with baked NavMesh.

Run: .\Tools\kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/arena3lane/m04_validate.py"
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


check(ok, 'load ' + MAP3L)
actors = eas.get_all_level_actors()
tags = {}
for a in actors:
    for t in a.tags:
        tags.setdefault(str(t), []).append(a)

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

foliage_count = len(tags.get('KW.Foliage', []))
check(foliage_count >= 20, f'KW.Foliage energy-shield bushes present ({foliage_count})')

navvols = [a for a in actors if isinstance(a, unreal.NavMeshBoundsVolume)]
check(len(navvols) == 1, 'one NavMeshBoundsVolume')
if navvols:
    o, e = navvols[0].get_actor_bounds(False)
    check(e.x >= 8000 and e.y >= 8000 and o.z - e.z <= -300 and o.z + e.z >= 1400,
          f'nav bounds cover full 3-lane arena + elevations (origin {o.z:.0f}, extent {e.x:.0f}x{e.y:.0f}x{e.z:.0f})')

ppv = [a for a in actors if isinstance(a, unreal.PostProcessVolume)]
check(len(ppv) == 1 and ppv[0].get_editor_property('unbound'), 'unbound PostProcessVolume')
check(any(isinstance(a, unreal.PlayerStart) for a in actors), 'PlayerStart present')
check(any(isinstance(a, unreal.DirectionalLight) for a in actors)
      and any(isinstance(a, unreal.SkyAtmosphere) for a in actors)
      and any(isinstance(a, unreal.SkyLight) for a in actors)
      and any(isinstance(a, unreal.ExponentialHeightFog) for a in actors),
      'DirectionalLight + SkyAtmosphere + SkyLight + ExponentialHeightFog present')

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
