# Kachi Wars — gameplay greybox test map (/Game/KachiWars/Maps/Dev/L_GameplayTest).
# Re-runnable: rebuilds the level contents from scratch every time. Owner: gameplay area.
#
# Contents: 110 x 80 m deck, centre dais (24 x 24 m, +21 cm), two base decks (22 x 26 m at x = +-42 m, +22 cm),
# perimeter walls, lights/sky/fog, NavMeshBoundsVolume, PlayerStart and every Contracts §4 marker TargetPoint
# (KW.HeroSpawn.*, KW.Core.*, KW.Fountain.*, KW.Turret.*, KW.Portal.*, KW.Teleport.*, KW.MinionSpawn.*, KW.MinionGoal.*,
#  KW.Pillar.*, KW.Camp.*, KW.Boss.*, KW.Rune.*, KW.Shop.*, KW.SecretShop.*, KW.CameraBounds.*).
# Coordinates follow Contracts §3: Unreal X = three.x * 100, Unreal Y = three.z * 100, Unreal Z = three.y * 100.
import unreal

MAP_PATH = "/Game/KachiWars/Maps/Dev/L_GameplayTest"
MAT_DIR = "/Game/KachiWars/Maps/Dev/Materials"
M = 100.0  # metres -> cm

eas = unreal.EditorAssetLibrary
actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_sub = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(*a):
    print("KWMAP", *a)


# ---------------------------------------------------------------- materials
def make_mi(name, color, roughness=None):
    path = f"{MAT_DIR}/{name}"
    if eas.does_asset_exist(path):
        mi = unreal.load_asset(path)
    else:
        mi = asset_tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    parent = unreal.load_asset("/Engine/BasicShapes/BasicShapeMaterial")
    unreal.MaterialEditingLibrary.set_material_instance_parent(mi, parent)
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(*color, 1.0))
    eas.save_asset(path)
    return mi


def srgb(h):
    h = h.lstrip("#")
    c = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    return tuple(((v / 12.92) if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4) for v in c)


mats = {
    "floor": make_mi("MI_Dev_Floor", srgb("#5C768A")),
    "dais": make_mi("MI_Dev_Dais", srgb("#D8EAF6")),
    "wall": make_mi("MI_Dev_Wall", srgb("#0C304A")),
    "red": make_mi("MI_Dev_RedDeck", srgb("#7A2A2E")),
    "blue": make_mi("MI_Dev_BlueDeck", srgb("#22618A")),
    "lane": make_mi("MI_Dev_Lane", srgb("#17222B")),
}

# ---------------------------------------------------------------- level
if eas.does_asset_exist(MAP_PATH):
    level_sub.load_level(MAP_PATH)
    for a in actor_sub.get_all_level_actors():
        if not isinstance(a, unreal.WorldSettings):
            actor_sub.destroy_actor(a)
    log("cleared existing level")
else:
    level_sub.new_level(MAP_PATH)
    log("created new level")

cube = unreal.load_asset("/Engine/BasicShapes/Cube")
cyl = unreal.load_asset("/Engine/BasicShapes/Cylinder")


def box(label, center_m, size_m, mat, top_z_cm=None, mesh=None, rot_yaw=0.0):
    """Box whose top sits at top_z_cm (default: centred at center_m z)."""
    sx, sy, sz = size_m
    cx, cy = center_m[0] * M, center_m[1] * M
    if top_z_cm is None:
        cz = center_m[2] * M
    else:
        cz = top_z_cm - sz * M / 2.0
    a = actor_sub.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(cx, cy, cz), unreal.Rotator(0, 0, rot_yaw))
    a.set_actor_label(label)
    smc = a.static_mesh_component
    smc.set_static_mesh(mesh or cube)
    smc.set_material(0, mat)
    a.set_actor_scale3d(unreal.Vector(sx, sy, sz))  # basic cube = 1 m
    a.set_folder_path("Geometry")
    return a


box("Deck", (0, 0, 0), (110, 80, 0.4), mats["floor"], top_z_cm=0.0)
box("Dais", (0, 0, 0), (24, 24, 0.21), mats["dais"], top_z_cm=21.0)
box("Base_Red", (-42, 0, 0), (22, 26, 0.22), mats["red"], top_z_cm=22.0)
box("Base_Blue", (42, 0, 0), (22, 26, 0.22), mats["blue"], top_z_cm=22.0)
for z in (-2.5, 0.0, 2.5):
    for side in (-1, 1):
        box(f"Conduit_{side}_{z}", (side * 21.75, z, 0), (18.9, 0.35, 0.03), mats["lane"], top_z_cm=3.0)
# perimeter walls (deck edge), 3 m tall
box("Wall_N", (0, -40.5, 0), (112, 1, 3), mats["wall"], top_z_cm=300.0)
box("Wall_S", (0, 40.5, 0), (112, 1, 3), mats["wall"], top_z_cm=300.0)
box("Wall_W", (-55.5, 0, 0), (1, 80, 3), mats["wall"], top_z_cm=300.0)
box("Wall_E", (55.5, 0, 0), (1, 80, 3), mats["wall"], top_z_cm=300.0)

# ---------------------------------------------------------------- lights / sky
sun = actor_sub.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 3000), unreal.Rotator(0, -50, 35))
sun.set_actor_label("Sun")
sun.light_component.set_editor_property("intensity", 6.0)
try:
    sun.light_component.set_editor_property("atmosphere_sun_light", True)
except Exception as e:
    log("sun atmosphere flag", e)
sky = actor_sub.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 2000), unreal.Rotator(0, 0, 0))
sky.set_actor_label("SkyLight")
sky.light_component.set_editor_property("real_time_capture", True)
actor_sub.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0)).set_actor_label("SkyAtmosphere")
fog = actor_sub.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, -200), unreal.Rotator(0, 0, 0))
fog.set_actor_label("Fog")
fog.component.set_editor_property("fog_density", 0.004)
ppv = actor_sub.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
ppv.set_actor_label("PostProcess_Unbound")
ppv.set_editor_property("unbound", True)

# ---------------------------------------------------------------- navigation
nav = actor_sub.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
nav.set_actor_label("NavMeshBounds")
o, ext = nav.get_actor_bounds(False)
log("nav default extent", ext)
base = max(ext.x, 1.0)
# cover 114 x 84 m x 12 m
nav.set_actor_scale3d(unreal.Vector(57 * M / base, 42 * M / base, 600.0 / max(ext.z, 1.0)))
o, ext = nav.get_actor_bounds(False)
log("nav extent now", ext)

try:
    rn = actor_sub.spawn_actor_from_class(unreal.RecastNavMesh, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    rn.set_actor_label("RecastNavMesh-Default")
    log("recast navmesh actor", rn)
except Exception as e:
    log("recast spawn failed", e)

ps = actor_sub.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-39 * M, 0, 120), unreal.Rotator(0, 0, 0))
ps.set_actor_label("PlayerStart")

# ---------------------------------------------------------------- markers (Contracts §4)
markers = {}
for t, sx in (("Red", -1), ("Blue", 1)):
    for n in range(1, 6):
        markers[f"KW.HeroSpawn.{t}.{n}"] = (sx * 37.0, (n - 3) * 2.2)
    markers[f"KW.Core.{t}"] = (sx * 46.0, 0.0)
    markers[f"KW.Fountain.{t}"] = (sx * 39.0, 0.0)
    markers[f"KW.Turret.{t}.1"] = (sx * 31.8, -9.4)
    markers[f"KW.Turret.{t}.2"] = (sx * 31.8, 9.4)
    markers[f"KW.Shop.{t}"] = (sx * 40.0, sx * -4.0)
    for n, z in enumerate((-3.6, 0.0, 3.6), start=1):
        markers[f"KW.MinionSpawn.{t}.{n}"] = (sx * 32.2, z)
markers["KW.Portal.Red"] = (-42.0, 8.0)
markers["KW.Portal.Blue"] = (42.0, -8.0)
markers["KW.Teleport.Red.Base"] = (-40.0, -8.0)
markers["KW.Teleport.Red.Mid"] = (-18.0, 0.0)
markers["KW.Teleport.Blue.Base"] = (40.0, 8.0)
markers["KW.Teleport.Blue.Mid"] = (18.0, 0.0)
markers["KW.MinionGoal.Red"] = (37.0, 0.0)    # red minions march east
markers["KW.MinionGoal.Blue"] = (-37.0, 0.0)  # blue minions march west
for n, (x, z) in enumerate(((-9.5, -9.5), (9.5, -9.5), (-9.5, 9.5), (9.5, 9.5)), start=1):
    markers[f"KW.Pillar.{n}"] = (x, z)
for cid, (x, z) in {"NW_T1": (-24, -18), "SW_T1": (-24, 18), "NE_T1": (24, -18), "SE_T1": (24, 18),
                    "N_T2": (-14, -25), "S_T2": (14, 25), "W_T3": (-32, 24), "E_T3": (32, -24)}.items():
    markers[f"KW.Camp.{cid}"] = (x, z)
markers["KW.Boss.NorthTitan"] = (0.0, -33.0)
markers["KW.Boss.SouthWarlord"] = (0.0, 33.0)
markers["KW.Boss.Calamity"] = (0.0, 0.0)
markers["KW.Rune.North"] = (0.0, -24.0)
markers["KW.Rune.South"] = (0.0, 24.0)
markers["KW.SecretShop.West"] = (-24.0, -30.0)
markers["KW.SecretShop.East"] = (24.0, 30.0)
markers["KW.CameraBounds.Min"] = (-52.0, -38.0)
markers["KW.CameraBounds.Max"] = (52.0, 38.0)


def ground_z(x, z):
    if abs(x) <= 12.0 and abs(z) <= 12.0:
        return 21.0
    if 31.0 <= abs(x) <= 53.0 and abs(z) <= 13.0:
        return 22.0
    return 0.0


for tag, (x, z) in markers.items():
    tp = actor_sub.spawn_actor_from_class(unreal.TargetPoint, unreal.Vector(x * M, z * M, ground_z(x, z)), unreal.Rotator(0, 0, 0))
    tp.set_actor_label(tag)
    tp.set_editor_property("tags", [unreal.Name(tag)])
    tp.set_folder_path("Markers")
log("markers", len(markers))

# ---------------------------------------------------------------- save
level_sub.save_current_level()
log("saved", MAP_PATH, "actors", len(actor_sub.get_all_level_actors()))
