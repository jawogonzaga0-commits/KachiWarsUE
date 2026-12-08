"""Skybridge ARAM step 5: validate /Game/KachiWars/Maps/L_Arena_Skybridge.

Checks:
  1. All required Skybridge ARAM markers exist with zero duplicates at exact coordinates.
  2. 4 KW.Foliage crystal stealth bushes present (NoCollision).
  3. NavMeshBoundsVolume covers the entire bridge (+-66m x +-13.4m) and 6m blocker height.
  4. Lighting (DirectionalLight, SkyLight, ExponentialHeightFog, unbound PostProcessVolume) & PlayerStart present.
  5. Rebuilds Recast NavMesh and verifies:
     - Full path Red Fountain -> Blue Fountain
     - All 10 HeroSpawn pads reachable
     - Center Relic KW.Rune.North reachable
     - Both MinionGoals reachable
     - North & South flanks around all 4 mid-lane Towers walkable!
     - Void off the floating bridge (|Y| >= 16m, |X| >= 70m) is NOT walkable!
     - Tower interiors & Core interiors are NOT walkable!
  6. Saves the level with baked NavMesh.

Run: & "...\Tools\kw_run.ps1" py "...\Tools\Scripts\arenaskybridge\s05_validate.py"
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
unreal.get_default_object(unreal.NavigationSystemV1).set_editor_property(
    'wait_for_async_loading_before_building_navigation_automatically', False
)

ok = les.load_level(MAP)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
fails = []


def check(cond, what):
    log('CHECK', 'PASS' if cond else 'FAIL', what)
    if not cond:
        fails.append(what)


check(ok, 'load ' + MAP)
actors = eas.get_all_level_actors()
tags = {}
for a in actors:
    for t in a.tags:
        tags.setdefault(str(t), []).append(a)

expected = get_skybridge_markers()
req_names = [t for t, _, _, _, _ in expected]
missing = [r for r in req_names if r not in tags]
dupes = [r for r in req_names if len(tags.get(r, [])) > 1]
check(not missing, 'all %d required Skybridge markers present (missing: %s)' % (len(req_names), missing))
check(not dupes, 'no duplicate required markers (%s)' % dupes)

for tag, ex_m, ey_m, ez_m, _ in expected:
    if tag in tags:
        loc = tags[tag][0].get_actor_location()
        if abs(loc.x - ex_m * 100.0) > 1.0 or abs(loc.y - ey_m * 100.0) > 1.0:
            check(False, 'marker %s at (%.0f, %.0f) != (%.0f, %.0f)' % (tag, loc.x, loc.y, ex_m * 100.0, ey_m * 100.0))

foliage = tags.get('KW.Foliage', [])
expected_foliage = len(CRYSTAL_BUSHES) + len(STEALTH_GRASS_PATCHES)
check(len(foliage) == expected_foliage, '%d KW.Foliage stealth bushes/grass present (found %d)' % (expected_foliage, len(foliage)))

navvols = [a for a in actors if isinstance(a, unreal.NavMeshBoundsVolume)]
check(len(navvols) == 1, 'one NavMeshBoundsVolume')
if navvols:
    o, e = navvols[0].get_actor_bounds(False)
    check(e.x >= 6800 and e.y >= 2800 and o.z + e.z >= 900,
          'nav bounds cover extended skybridge & blockers (origin %.0f, extent %.0f x %.0f x %.0f)' % (o.z, e.x, e.y, e.z))

ppv = [a for a in actors if isinstance(a, unreal.PostProcessVolume)]
check(len(ppv) == 1 and ppv[0].get_editor_property('unbound'), 'unbound PostProcessVolume')
check(any(isinstance(a, unreal.PlayerStart) for a in actors), 'PlayerStart present')
check(any(isinstance(a, unreal.DirectionalLight) for a in actors)
      and any(isinstance(a, unreal.SkyLight) for a in actors)
      and any(isinstance(a, unreal.ExponentialHeightFog) for a in actors),
      'DirectionalLight + SkyLight + ExponentialHeightFog present')

# Rebuild Navigation & run full NavMesh path + obstacle + void-drop tests
unreal.SystemLibrary.execute_console_command(world, 'RebuildNavigation')
navdata = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh)]
log('recast actors', len(navdata))


def at(tag):
    return tags[tag][0].get_actor_location()


def find_path(a, b):
    p = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, a, b)
    if p is None:
        return False, 0, 0.0
    pts = p.get_editor_property('path_points')
    length = p.get_path_length() if hasattr(p, 'get_path_length') else 0.0
    return bool(p.is_valid() and not p.is_partial()), len(pts), float(length or 0.0)


start = at('KW.Fountain.Red') + unreal.Vector(0, 0, 60)
goal_tags = [
    'KW.Fountain.Blue',
    'KW.Rune.North',
    'KW.MinionGoal.Red',
    'KW.MinionGoal.Blue',
] + ['KW.HeroSpawn.%s.%d' % (t, i) for t in ('Red', 'Blue') for i in range(1, 6)]

for g in goal_tags:
    valid, npts, length = find_path(start, at(g) + unreal.Vector(0, 0, 60))
    check(valid, 'nav path RedFountain -> %s (pts=%d, len=%.1fm)' % (g, npts, length / 100.0))

# Verify both North (-6m) & South (+6m) flanks around all 4 mid-lane Towers are smoothly walkable!
for team, tier, tx, _, _ in TOWER_POSITIONS:
    for side, sy in (('North', -6.0), ('South', 6.0)):
        valid, npts, length = find_path(start, P(tx, sy, 0.6))
        check(valid, 'walkable around %s T%d %s flank (%.1f, %.1f)' % (team, tier, side, tx, sy))

# Verify Crystal Stealth Bushes & Extended Top/Bottom Stealth Grass patches are walkable inside (NoCollision)!
for bname, bx, by, _, _ in CRYSTAL_BUSHES:
    valid, npts, length = find_path(start, P(bx, by, 0.6))
    check(valid, 'walkable inside CrystalBush %s (%.1f, %.1f)' % (bname, bx, by))

for gname, gx, gy, _, _ in STEALTH_GRASS_PATCHES:
    valid, npts, length = find_path(start, P(gx, gy, 0.6))
    check(valid, 'walkable inside StealthGrass %s (%.1f, %.1f)' % (gname, gx, gy))

# Verify extended Top (-Y) & Bottom (+Y) wing battle zones are smoothly walkable!
for wx, wy in ((0.0, -21.0), (0.0, 21.0), (-15.0, -20.0), (15.0, 20.0)):
    valid, npts, length = find_path(start, P(wx, wy, 0.6))
    check(valid, 'walkable in extended wing (%.1f, %.1f)' % (wx, wy))

# Verify Tower & Core interiors are NOT walkable
for tg in ('KW.Core.Red', 'KW.Core.Blue', 'KW.Tower.Red.Mid.1', 'KW.Tower.Red.Mid.2',
           'KW.Tower.Blue.Mid.1', 'KW.Tower.Blue.Mid.2'):
    loc = at(tg) + unreal.Vector(0, 0, 50)
    pr = unreal.NavigationSystemV1.project_point_to_navigation(world, loc, None, None, unreal.Vector(20, 20, 150))
    on = isinstance(pr, unreal.Vector) and (pr - loc).length() < 30.0
    check(not on, 'no navmesh inside %s blocker' % tg)

# Verify void off the extended floating bridge is NOT walkable!
for vx, vy in ((0.0, -27.5), (0.0, 27.5), (-30.0, -15.5), (30.0, 15.5), (-69.0, 0.0), (69.0, 0.0)):
    loc = P(vx, vy, 0.4)
    pr = unreal.NavigationSystemV1.project_point_to_navigation(world, loc, None, None, unreal.Vector(20, 20, 150))
    check(not isinstance(pr, unreal.Vector), 'void off-bridge NOT walkable at (%.1f, %.1f)' % (vx, vy))

les.save_current_level()
log('SUMMARY', 'PASS' if not fails else 'FAIL', '%d failures' % len(fails), fails)
log('DONE s05_validate')
