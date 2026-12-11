"""Arena step 5: validate L_Arena - required marker tags (Contracts §4), NavMeshBoundsVolume, nav mesh build + path queries.
Prints 'KWARENA CHECK PASS/FAIL ...' lines and a final summary. Saves the level after building navigation.
Run: kw_run.ps1 py <this file>
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena')
import unreal
from kw_arena_common import *

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
# In a commandlet the editor never ticks, so the nav system's 'wait for async loading' lock would never release.
unreal.get_default_object(unreal.NavigationSystemV1).set_editor_property('wait_for_async_loading_before_building_navigation_automatically', False)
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

required = []
for team in ('Red', 'Blue'):
    required += ['KW.HeroSpawn.%s.%d' % (team, n) for n in range(1, 6)]
    required += ['KW.Core.' + team, 'KW.Fountain.' + team, 'KW.Turret.%s.1' % team, 'KW.Turret.%s.2' % team, 'KW.Portal.' + team,
                 'KW.Teleport.%s.Base' % team, 'KW.Teleport.%s.Mid' % team, 'KW.MinionGoal.' + team, 'KW.Shop.' + team]
    required += ['KW.MinionSpawn.%s.%d' % (team, n) for n in range(1, 8)]
required += ['KW.Pillar.%d' % n for n in range(1, 5)]
required += ['KW.Camp.' + c for c in ('NWScouts', 'SWSpiders', 'NEBandits', 'SESpiders', 'NMidBruisers', 'SMidGolems', 'WAncientRonin', 'EAncientStalkers')]
required += ['KW.Boss.NorthTitan', 'KW.Boss.SouthWarlord', 'KW.Boss.Calamity', 'KW.Rune.North', 'KW.Rune.South',
             'KW.SecretShop.West', 'KW.SecretShop.East', 'KW.CameraBounds.Min', 'KW.CameraBounds.Max']
missing = [r for r in required if r not in tags]
dupes = [r for r in required if len(tags.get(r, [])) > 1]
check(not missing, 'all %d required marker tags present (missing: %s)' % (len(required), missing))
check(not dupes, 'no duplicate marker tags (%s)' % dupes)
for r in required:
    for a in tags.get(r, []):
        check(isinstance(a, unreal.TargetPoint), '%s is a TargetPoint' % r) if not isinstance(a, unreal.TargetPoint) else None


def at(tag):
    return tags[tag][0].get_actor_location()


# spot-check expanded Tactical Coliseum v2 coordinates (cm, 138.6 m x 96.6 m)
spec = {'KW.Core.Red': (-5760, 0), 'KW.Core.Blue': (5760, 0), 'KW.Fountain.Red': (-5120, 0), 'KW.Fountain.Blue': (5120, 0),
        'KW.Turret.Red.1': (-5600, -1150), 'KW.Turret.Blue.2': (5600, -1150), 'KW.Rune.North': (1280, -3350), 'KW.Rune.South': (-1280, 3350),
        'KW.SecretShop.West': (-650, -4250), 'KW.SecretShop.East': (650, 4250), 'KW.Boss.NorthTitan': (3660, -3660),
        'KW.Boss.SouthWarlord': (-3660, 3660), 'KW.Pillar.1': (-640, -780), 'KW.Portal.Red': (-5800, 720), 'KW.Portal.Blue': (5800, -720),
        'KW.Teleport.Red.Base': (-5280, -1480), 'KW.Teleport.Blue.Base': (5280, 1480),
        'KW.Teleport.Red.Mid': (-1820, -4360), 'KW.Teleport.Blue.Mid': (1820, 4360),
        'KW.MinionGoal.Red': (5000, 0),
        'KW.CameraBounds.Min': (-7150, -5100), 'KW.CameraBounds.Max': (7150, 5100)}
for tg, (x, y) in spec.items():
    if tg in tags:
        l = at(tg)
        check(abs(l.x - x) < 1 and abs(l.y - y) < 1, 'position %s = (%.0f, %.0f)' % (tg, l.x, l.y))

# Explicitly verify NO teleport pad sits in the center or middle lane (all 4 placed cleanly in corners!)
for tg in ('KW.Teleport.Red.Mid', 'KW.Teleport.Blue.Mid'):
    if tg in tags:
        l = at(tg)
        check(abs(l.x) >= 1500 and abs(l.y) >= 3500, 'teleport corner placement (off center/mid) %s = (%.0f, %.0f)' % (tg, l.x, l.y))
for tg in ('KW.Teleport.Red.Base', 'KW.Teleport.Blue.Base'):
    if tg in tags:
        l = at(tg)
        check(abs(l.x) >= 4800 and abs(l.y) >= 1200, 'base corner teleport placement %s = (%.0f, %.0f)' % (tg, l.x, l.y))

navvols = [a for a in actors if isinstance(a, unreal.NavMeshBoundsVolume)]
check(len(navvols) == 1, 'one NavMeshBoundsVolume')
if navvols:
    o, e = navvols[0].get_actor_bounds(False)
    check(e.x >= 7000 and e.y >= 5000 and o.z + e.z >= 800, 'nav bounds cover the deck and blocker heights (extent %.0f x %.0f x %.0f)' % (e.x, e.y, e.z))
ppv = [a for a in actors if isinstance(a, unreal.PostProcessVolume)]
check(len(ppv) == 1 and ppv[0].get_editor_property('unbound'), 'unbound PostProcessVolume')
check(any(isinstance(a, unreal.PlayerStart) for a in actors), 'PlayerStart present')
check(any(isinstance(a, unreal.DirectionalLight) for a in actors) and any(isinstance(a, unreal.SkyLight) for a in actors)
      and any(isinstance(a, unreal.ExponentialHeightFog) for a in actors), 'key light + sky light + height fog')

# ---- navigation build + queries
nav = unreal.NavigationSystemV1.get_navigation_system(world)
log('nav system', nav)
unreal.SystemLibrary.execute_console_command(world, 'RebuildNavigation')
navdata = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh)]
log('recast actors', len(navdata))


# Targets that sit inside a prop's blocker (rune shrine plinth, secret-shop counter) can only be reached to within the
# interaction radius (spec: rune pickup 2.4 m, shop 7.5 m) - a partial path that ends that close counts as reachable.
REACH = {'KW.Rune.North': 240, 'KW.Rune.South': 240, 'KW.SecretShop.West': 750, 'KW.SecretShop.East': 750}


def path(a, b, reach=0):
    p = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, a, b)
    if p is None:
        return None, 0, 0
    pts = p.get_editor_property('path_points')
    length = p.get_path_length() if hasattr(p, 'get_path_length') else 0
    ok_ = p.is_valid() and not p.is_partial()
    if not ok_ and p.is_valid() and pts and reach > 0:
        end = pts[-1]
        ok_ = math.hypot(end.x - b.x, end.y - b.y) <= reach
    return ok_, len(pts), length


start = at('KW.Fountain.Red') + unreal.Vector(0, 0, 60)
goals = ['KW.Fountain.Blue', 'KW.Boss.NorthTitan', 'KW.Boss.SouthWarlord', 'KW.Boss.Calamity', 'KW.Rune.North', 'KW.Rune.South',
         'KW.SecretShop.West', 'KW.SecretShop.East', 'KW.Teleport.Red.Mid', 'KW.Teleport.Blue.Mid', 'KW.Teleport.Red.Base',
         'KW.Teleport.Blue.Base', 'KW.Portal.Red', 'KW.MinionGoal.Red',
         'KW.MinionGoal.Blue'] + [t for t in required if t.startswith('KW.Camp.')]
for g in goals:
    valid, n, length = path(start, at(g) + unreal.Vector(0, 0, 60), REACH.get(g, 0))
    check(bool(valid), 'nav path Red fountain -> %s (points %d, length %.0f m)' % (g, n, (length or 0) / 100.0))

# obstacles must not be walkable: a point at the turret / reactor centre projects away
for tg in ('KW.Turret.Red.1', 'KW.Turret.Blue.2', 'KW.Core.Blue', 'KW.Core.Red'):
    l = at(tg) + unreal.Vector(0, 0, 50)
    pr = unreal.NavigationSystemV1.project_point_to_navigation(world, l, None, None, unreal.Vector(20, 20, 150))
    on = pr is not None and (pr - l).length() < 30 if isinstance(pr, unreal.Vector) else False
    check(not on, 'no nav mesh inside %s blocker' % tg)

for x, z in ((0, -48.3), (0, 48.3), (-69.3, 0), (69.3, 0), (-68.5, -47.5), (68.5, 47.5), (-7.35, -13.44), (7.35, 13.44)):
    l = unreal.Vector(x * 100, z * 100, 40)
    pr = unreal.NavigationSystemV1.project_point_to_navigation(world, l, None, None, unreal.Vector(20, 20, 150))
    check(not isinstance(pr, unreal.Vector), 'perimeter/wall is not walkable at (%.1f, %.1f)' % (x, z))

les.save_current_level()
log('SUMMARY', 'PASS' if not fails else 'FAIL', '%d failures' % len(fails), fails)
log('DONE a05_validate')
