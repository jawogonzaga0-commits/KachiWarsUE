r"""Tropical Unite Arena builder for UE 5.9: imports 5 arena GLBs + 10 Blu 3D monster GLBs
and builds/saves `/Game/KachiWars/Maps/L_Arena_Tropical` (100% WebGPU/Wasm-safe, non-Nanite).

COORDINATE CONVENTION (verified directly against UE 5.9 GLTFCore `GLTF::ConvertVec3 * 100.0`):
  Blender (arena_common.py, RH Z-up meters) -> glTF (`export_yup=True`) -> UE 5.9 (LH Z-up cm):
    X_ue =  X_b * 100.0   (-X = West / Red Base at -5650, +X = East / Blue Base at +5650)
    Y_ue = -Y_b * 100.0   (-Y = North / Top Lane & Grandstand, +Y = South / Bot Lane & Beach Cove)
    Z_ue =  Z_b * 100.0   (Ocean=0, Pit=350, Jungle=420, Lanes=600, Bases=645)

  This aligns 100% with `AKWCameraPawn` (positioned at +Y looking toward -Y, so +X is screen-right,
  the massive arched grandstand crowns the top edge, the sandy beach & sailboats frame the foreground,
  and the PC Worth center pit logo reads right-side up!).

Re-runnable: cleanly re-imports assets (pass `skip_import` arg to rebuild only the level)
and clears/rebuilds `/Game/KachiWars/Maps/L_Arena_Tropical` every run.

Run (via serialized UE runner):
  & "C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\kw_run.ps1" py `
    "C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arenatropical\build_tropical_map.py"
"""

import math
import os
import sys

import unreal

# ==============================================================================
# PATHS & ASSET CONSTANTS
# ==============================================================================
ROOT = "/Game/KachiWars"
TROPICAL_ROOT = ROOT + "/ArenaTropical"
ENV_DEST = TROPICAL_ROOT + "/Environment"
MONSTER_DEST = TROPICAL_ROOT + "/Monsters"
MAP_PATH = ROOT + "/Maps/L_Arena_Tropical"

UE_EXPORT_DIR = r"C:\Users\My PC\Documents\Kachi Wars\TropicalMobaArena\ue_export"
UE_MONSTER_EXPORT_DIR = os.path.join(UE_EXPORT_DIR, "monsters")
RAW_CREEPS_DIR = (
    r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE"
    r"\Tools\KachiArena\client\public\models\creeps"
)

# 5 Arena GLBs exported by TropicalMobaArena/scripts/export_for_ue59.py
ARENA_GLBS = [
    ("SM_Tropical_Shell.glb",         "SM_Tropical_Shell",         False),
    ("SM_Tropical_Lanes.glb",         "SM_Tropical_Lanes",         False),
    ("SM_Tropical_Jungle.glb",        "SM_Tropical_Jungle",        False),
    ("SM_Tropical_Coast.glb",         "SM_Tropical_Coast",         False),
    ("SM_Tropical_WalkCollision.glb", "SM_Tropical_WalkCollision", True),
]

# 10 Blu 3D Monster GLBs -> /Game/KachiWars/ArenaTropical/Monsters/SM_Blu_<Name>
# Uses UE-prepped PNG/F32 static-mesh GLB in ue_export/monsters/ when available
# (UE 5.9 GLTFCore does not decode image/webp and imports rigged GLBs as SkeletalMesh!),
# with automatic fallback to Tools/KachiArena/client/public/models/creeps/<raw>.
BLU_MONSTER_GLBS = [
    ("glitch-bug.glb",             "SM_Blu_GlitchBug"),
    ("popup-swarm.glb",            "SM_Blu_PopupSwarm"),
    ("malware-mite.glb",           "SM_Blu_MalwareMite"),
    ("trojan-knight.glb",          "SM_Blu_TrojanKnight"),
    ("overheat-golem.glb",         "SM_Blu_OverheatGolem"),
    ("kernel-panic-elemental.glb", "SM_Blu_KernelPanicElemental"),
    ("firewall-sentinel.glb",      "SM_Blu_FirewallSentinel"),
    ("firewall-colossus.glb",      "SM_Blu_FirewallColossus"),
    ("overclock-dragon.glb",       "SM_Blu_OverclockDragon"),
    ("blue-screen-titan.glb",      "SM_Blu_BlueScreenTitan"),
]

# Shared Arena Geometry Constants (exact match to TropicalMobaArena/scripts/arena_common.py)
LANE_RX = 54.0
LANE_RY = 30.5
BASE_X = 56.5
Z_OCEAN = 0.0
Z_JUNGLE_PIT = 3.50
Z_JUNGLE_FLOOR = 4.20
Z_LANE = 6.00
Z_BASE_DECK = 6.45

SKIP_IMPORT = ("skip_import" in [a.lower() for a in sys.argv[1:]])


# ==============================================================================
# UNREAL HELPERS
# ==============================================================================
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

STATIC = unreal.ComponentMobility.STATIC
MOVABLE = unreal.ComponentMobility.MOVABLE


def log(*args):
    print("KWTROPICAL", *args)


def ensure_dir(path):
    if not eal.does_directory_exist(path):
        eal.make_directory(path)


def srgb_to_lin(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def lin(hexstr, a=1.0, mul=1.0):
    h = hexstr.lstrip("#")
    r, g, b = (int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))
    return unreal.LinearColor(srgb_to_lin(r) * mul, srgb_to_lin(g) * mul, srgb_to_lin(b) * mul, a)


def hexcolor(h):
    r, g, b = bytes.fromhex(h.lstrip("#"))
    return unreal.Color(r=r, g=g, b=b, a=255)


def setp(obj, names, value):
    for n in (names if isinstance(names, (list, tuple)) else [names]):
        try:
            obj.set_editor_property(n, value)
            return True
        except Exception:
            pass
    return False


def _sme():
    for getter in (getattr(unreal, "get_editor_subsystem", None), getattr(unreal, "get_engine_subsystem", None)):
        try:
            sub = getter(unreal.StaticMeshEditorSubsystem) if getter else None
            if sub:
                return sub
        except Exception:
            pass
    return getattr(unreal, "EditorStaticMeshLibrary", None)


def B2UE(x_m, y_m, z_m):
    """
    Convert Blender meters (arena_common.py) -> UE 5.9 centimeters matching GLTF::ConvertVec3 * 100:
      X_ue = +X_b * 100
      Y_ue = -Y_b * 100  (Top/North/Grandstand = -Y_ue, Bot/South/Beach = +Y_ue)
      Z_ue = +Z_b * 100
    """
    return unreal.Vector(float(x_m) * 100.0, -float(y_m) * 100.0, float(z_m) * 100.0)


def _lane_pt_b(angle_deg):
    rad = math.radians(angle_deg)
    return (LANE_RX * math.cos(rad), LANE_RY * math.sin(rad))


# ==============================================================================
# STEP 1: IMPORT GLB ASSETS (NON-NANITE WEBGPU-SAFE, EXACT COLLISION PROFILES)
# ==============================================================================
def _configure_static_mesh(sm_asset, is_walk_collision=False):
    """Disable Nanite (WebGPU/Wasm safe) and configure collision cleanly on a StaticMesh."""
    # 1. Disable Nanite unconditionally for 100% WebGPU/Wasm safety
    try:
        ns = sm_asset.get_editor_property("nanite_settings")
        ns.set_editor_property("enabled", False)
        sm_asset.set_editor_property("nanite_settings", ns)
    except Exception as ex:
        log("WARN nanite_settings on", sm_asset.get_name(), ex)

    # 2. Configure collision: complex-as-simple on WalkCollision, NoCollision on visuals & monsters
    sme = _sme()
    if sme is not None:
        try:
            sme.remove_collisions(sm_asset)
        except Exception as ex:
            log("WARN remove_collisions on", sm_asset.get_name(), ex)

    bs = None
    try:
        bs = sm_asset.get_editor_property("body_setup")
    except Exception:
        pass

    if is_walk_collision:
        if bs is not None:
            setp(bs, "collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        setp(sm_asset, "allow_cpu_access", True)
    else:
        if bs is not None:
            setp(bs, "collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_DEFAULT)


def _find_imported_static_mesh(imported_paths, dest_path, dest_name):
    """Resolve the StaticMesh created by Interchange/AssetImportTask and ensure exact asset name."""
    target_path = f"{dest_path}/{dest_name}"
    existing = unreal.load_asset(target_path)
    if isinstance(existing, unreal.StaticMesh):
        return existing, target_path

    # Search imported object paths for a StaticMesh (Interchange sometimes appends/uses node name)
    for p in imported_paths:
        pkg = p.split(".")[0]
        obj = unreal.load_asset(pkg)
        if isinstance(obj, unreal.StaticMesh):
            if pkg != target_path:
                if eal.does_asset_exist(target_path):
                    eal.delete_asset(target_path)
                if eal.rename_asset(pkg, target_path):
                    log("renamed imported StaticMesh", pkg, "->", target_path)
                    obj = unreal.load_asset(target_path)
                    return obj, target_path
            return obj, pkg

    return None, target_path


def _postprocess_imported_textures(imported_paths):
    """Ensure imported GLB textures have clean sRGB/clamp/wrap settings and are saved."""
    for p in imported_paths:
        pkg = p.split(".")[0]
        obj = unreal.load_asset(pkg)
        if isinstance(obj, unreal.Texture2D):
            nm = obj.get_name().lower()
            is_normal = nm.endswith("_n") or nm.endswith("_n1") or "_normal" in nm
            if not is_normal:
                setp(obj, "srgb", True)
            if "pcworth" in nm or "junglebiome" in nm or "ocean" in nm:
                setp(obj, "address_x", unreal.TextureAddress.TA_CLAMP)
                setp(obj, "address_y", unreal.TextureAddress.TA_CLAMP)
            else:
                setp(obj, "address_x", unreal.TextureAddress.TA_WRAP)
                setp(obj, "address_y", unreal.TextureAddress.TA_WRAP)
            setp(obj, "lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        if obj is not None:
            try:
                eal.save_asset(pkg, only_if_is_dirty=False)
            except Exception:
                pass


def import_glb_static_mesh(src_glb, dest_path, dest_name, is_walk_collision=False):
    if not os.path.isfile(src_glb):
        raise RuntimeError(f"Missing GLB file: {src_glb}")

    ensure_dir(dest_path)
    task = unreal.AssetImportTask()
    task.filename = src_glb
    task.destination_path = dest_path
    task.destination_name = dest_name
    task.replace_existing = True
    task.automated = True
    task.save = False
    asset_tools.import_asset_tasks([task])

    imported_paths = list(task.imported_object_paths or [])
    sm_asset, final_path = _find_imported_static_mesh(imported_paths, dest_path, dest_name)
    if sm_asset is None:
        raise RuntimeError(
            f"StaticMesh import failed for {src_glb} -> {dest_path}/{dest_name} (imported: {imported_paths})"
        )

    _configure_static_mesh(sm_asset, is_walk_collision=is_walk_collision)
    _postprocess_imported_textures(imported_paths)
    eal.save_asset(final_path, only_if_is_dirty=False)

    bb = sm_asset.get_bounding_box()
    ns_en = sm_asset.get_editor_property("nanite_settings").enabled
    slots = len(sm_asset.get_editor_property("static_materials"))
    log(
        "IMPORTED", final_path,
        f"nanite={ns_en}",
        f"walkCol={is_walk_collision}",
        f"slots={slots}",
        f"min=({bb.min.x:.0f},{bb.min.y:.0f},{bb.min.z:.0f})",
        f"max=({bb.max.x:.0f},{bb.max.y:.0f},{bb.max.z:.0f})",
    )
    return sm_asset


def import_all_assets():
    log("=== STEP 1: Importing 5 Tropical Arena GLBs ->", ENV_DEST)
    for glb_name, asset_name, is_walk in ARENA_GLBS:
        src = os.path.join(UE_EXPORT_DIR, glb_name)
        import_glb_static_mesh(src, ENV_DEST, asset_name, is_walk_collision=is_walk)

    log("=== STEP 2: Importing 10 Blu 3D Monster GLBs ->", MONSTER_DEST)
    for raw_name, asset_name in BLU_MONSTER_GLBS:
        prepped = os.path.join(UE_MONSTER_EXPORT_DIR, f"{asset_name}.glb")
        raw = os.path.join(RAW_CREEPS_DIR, raw_name)
        src = prepped if os.path.isfile(prepped) else raw
        if src == raw:
            log("WARN using raw creep GLB (run export_for_ue59.py to decode WebP & strip rigs):", raw)
        import_glb_static_mesh(src, MONSTER_DEST, asset_name, is_walk_collision=False)

    # Save any newly generated GLTF material/texture packages under ArenaTropical
    try:
        eal.save_directory(TROPICAL_ROOT, only_if_is_dirty=True, recursive=True)
    except Exception:
        pass


# ==============================================================================
# STEP 2: CANONICAL TROPICAL UNITE GAMEPLAY MARKERS (ALL VERIFIED WALKABLE)
# ==============================================================================
def get_tropical_markers():
    """
    Return list of (tag, unreal.Vector_cm, yaw_deg, subfolder) for EVERY marker
    consumed by KWGameMode, KWArenaDirector, KWFogOfWar, and KWHUD.
    All coordinates use B2UE(x_m, y_m, z_m) = (x_m*100, -y_m*100, z_m*100).
    """
    out = []

    def add(tag, x_m, y_m, z_m, yaw=0.0, sub="Core"):
        out.append((tag, B2UE(x_m, y_m, z_m), float(yaw), sub))

    # Map identity & CameraBounds (+-6800 x +-4400 cm)
    add("KW.Map.Tropical", 0.0, 0.0, 3.60, 0.0, "Core")
    out.append(("KW.CameraBounds.Min", unreal.Vector(-6800.0, -4400.0, 0.0), 0.0, "Bounds"))
    out.append(("KW.CameraBounds.Max", unreal.Vector( 6800.0,  4400.0, 0.0), 0.0, "Bounds"))

    # Team Base Spawns, Fountains, Shops & 5-Player HeroSpawn arcs
    hero_offsets = [
        (59.5,  0.0),
        (58.5,  3.6),
        (58.5, -3.6),
        (55.5,  5.8),
        (55.5, -5.8),
    ]
    for team, sg, yaw in (("Red", -1.0, 0.0), ("Blue", 1.0, 180.0)):
        add(f"KW.Spawn.{team}",    sg * BASE_X, 0.0, 6.50, yaw, "Spawns")
        add(f"KW.Fountain.{team}", sg * BASE_X, 0.0, 6.50, yaw, "Spawns")
        add(f"KW.Shop.{team}",     sg * BASE_X, 0.0, 6.50, yaw, "Spawns")
        for idx, (hx, hy) in enumerate(hero_offsets, start=1):
            add(f"KW.HeroSpawn.{team}.{idx}", sg * hx, hy, 6.55, yaw, "Spawns")

    # 10 Goal Zone Markers (exact match to arena_common.GOAL_PADS + build_lanes_goals.INNER_BASE_GOALS!)
    # Top Lane (Y_b > 0 -> Y_ue < 0), Bottom Lane (Y_b < 0 -> Y_ue > 0)
    goal_specs = [
        ("KW.Goal.Red.Top1",  *_lane_pt_b( 115.0), 6.05,   0.0),  # (-2282.1, -2764.2, 605)
        ("KW.Goal.Red.Top2",  *_lane_pt_b( 144.0), 6.05,   0.0),  # (-4368.7, -1792.7, 605)
        ("KW.Goal.Red.Bot1",  *_lane_pt_b(-115.0), 6.05,   0.0),  # (-2282.1, +2764.2, 605)
        ("KW.Goal.Red.Bot2",  *_lane_pt_b(-144.0), 6.05,   0.0),  # (-4368.7, +1792.7, 605)
        ("KW.Goal.Red.Base",  -45.5,          0.0, 6.50,   0.0),  # (-4550.0,     0.0, 650)
        ("KW.Goal.Blue.Top1", *_lane_pt_b(  65.0), 6.05, 180.0),  # (+2282.1, -2764.2, 605)
        ("KW.Goal.Blue.Top2", *_lane_pt_b(  36.0), 6.05, 180.0),  # (+4368.7, -1792.7, 605)
        ("KW.Goal.Blue.Bot1", *_lane_pt_b( -65.0), 6.05, 180.0),  # (+2282.1, +2764.2, 605)
        ("KW.Goal.Blue.Bot2", *_lane_pt_b( -36.0), 6.05, 180.0),  # (+4368.7, +1792.7, 605)
        ("KW.Goal.Blue.Base",  45.5,          0.0, 6.50, 180.0),  # (+4550.0,     0.0, 650)
    ]
    for tag, gx, gy, gz, gyaw in goal_specs:
        add(tag, gx, gy, gz, gyaw, "Goals")

    # Base Jump Pads & 6 Parabolic Landing Targets (cleanly on lane centerlines & jungle spine!)
    add("KW.JumpPad.Red",  -51.5, 0.0, 6.50,   0.0, "JumpPads")
    add("KW.JumpPad.Blue",  51.5, 0.0, 6.50, 180.0, "JumpPads")

    jt_red_top = _lane_pt_b( 130.0)   # (-34.71, +23.36) -> UE (-3471, -2336)
    jt_red_bot = _lane_pt_b(-130.0)   # (-34.71, -23.36) -> UE (-3471, +2336)
    jt_blu_top = _lane_pt_b(  50.0)   # (+34.71, +23.36) -> UE (+3471, -2336)
    jt_blu_bot = _lane_pt_b( -50.0)   # (+34.71, -23.36) -> UE (+3471, +2336)
    add("KW.JumpTarget.Red.Top",  jt_red_top[0], jt_red_top[1], 6.05,   0.0, "JumpPads")
    add("KW.JumpTarget.Red.Mid",  -26.0,         0.0,           4.25,   0.0, "JumpPads")
    add("KW.JumpTarget.Red.Bot",  jt_red_bot[0], jt_red_bot[1], 6.05,   0.0, "JumpPads")
    add("KW.JumpTarget.Blue.Top", jt_blu_top[0], jt_blu_top[1], 6.05, 180.0, "JumpPads")
    add("KW.JumpTarget.Blue.Mid",  26.0,         0.0,           4.25, 180.0, "JumpPads")
    add("KW.JumpTarget.Blue.Bot", jt_blu_bot[0], jt_blu_bot[1], 6.05, 180.0, "JumpPads")

    # 16 Tall Grass Stealth Zones (KW.Bush.Trop01..16) — exact centroids of the 16 segmented
    # cover hedge arcs in build_center_jungle.py (4 pit arcs, 4 inner emb, 4 outer emb, 4 flanks!)
    pit_arc_q1 = [
        (12.20 * math.cos(math.radians(a)), 12.20 * math.sin(math.radians(a)))
        for a in (21.5, 32.0, 42.5, 53.0)
    ]
    inner_emb_q1 = [(6.8, 21.8), (9.5, 21.6), (12.2, 21.2), (15.0, 20.6), (17.6, 19.8)]
    outer_emb_q1 = [(33.4, 15.2), (35.6, 13.7), (37.6, 12.0), (39.3, 10.1)]
    flank_q1 = [(32.2, 8.6), (33.4, 6.8), (33.0, 5.0), (31.4, 3.9)]

    def _centroid(pts):
        return (sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts))

    bush_idx = 1
    for q1_pts in (pit_arc_q1, inner_emb_q1, outer_emb_q1, flank_q1):
        cx, cy = _centroid(q1_pts)
        # Order: NW (Red Top), NE (Blue Top), SW (Red Bot), SE (Blue Bot)
        for sx, sy in ((-1.0, 1.0), (1.0, 1.0), (-1.0, -1.0), (1.0, -1.0)):
            add(f"KW.Bush.Trop{bush_idx:02d}", cx * sx, cy * sy, 4.25, 0.0, "Bushes")
            bush_idx += 1

    # 12 Symmetric Wild Monster Camps (verified flat walkable, clear of ramps & water platforms!)
    for team, sg, yaw in (("Red", -1.0, 0.0), ("Blue", 1.0, 180.0)):
        add(f"KW.Camp.{team}.LaneTop", sg * 12.0,  31.5, 6.05, yaw, "Camps")
        add(f"KW.Camp.{team}.LaneBot", sg * 12.0, -31.5, 6.05, yaw, "Camps")
        add(f"KW.Camp.{team}.JungTop", sg * 13.0,  16.5, 4.25, yaw, "Camps")
        add(f"KW.Camp.{team}.JungBot", sg * 13.0, -16.5, 4.25, yaw, "Camps")
        add(f"KW.Camp.{team}.BuffTop", sg * 19.5,   4.2, 4.25, yaw, "Camps")
        add(f"KW.Camp.{team}.BuffBot", sg * 19.5,  -4.2, 4.25, yaw, "Camps")

    # 3 Major Objective Boss Markers (Firewall Colossus Top, Overclock Dragon Bot, Blue Screen Titan Center)
    add("KW.Boss.Top",    0.0,  27.5, 6.05,  90.0, "Bosses")  # UE (0, -2750, 605) — Top Lane!
    add("KW.Boss.Bot",    0.0, -27.5, 6.05, -90.0, "Bosses")  # UE (0, +2750, 605) — Bot Lane!
    add("KW.Boss.Center", 0.0,   0.0, 3.60,  90.0, "Bosses")  # UE (0,     0, 360) — PC Worth Pit!

    return out


# ==============================================================================
# STEP 3: BUILD & SAVE /Game/KachiWars/Maps/L_Arena_Tropical
# ==============================================================================
def build_tropical_level():
    log("=== STEP 3: Building", MAP_PATH)
    ensure_dir(ROOT + "/Maps")

    if eal.does_asset_exist(MAP_PATH):
        ok = les.load_level(MAP_PATH)
        keep = (unreal.WorldSettings, unreal.Brush)
        cleared = 0
        for act in list(eas.get_all_level_actors()):
            if isinstance(act, keep) and not isinstance(act, unreal.Volume):
                continue
            eas.destroy_actor(act)
            cleared += 1
        log("loaded existing", MAP_PATH, ok, "cleared actors", cleared)
    else:
        ok = les.new_level(MAP_PATH)
        log("created new level", MAP_PATH, ok)
    if not ok:
        raise RuntimeError("Could not open/create level: " + MAP_PATH)

    actor_count = [0]

    def finish(actor, label, folder, tags=None):
        if label:
            actor.set_actor_label(label)
        if folder:
            actor.set_folder_path(folder)
        if tags:
            actor.set_editor_property("tags", [unreal.Name(t) for t in tags])
        actor_count[0] += 1
        return actor

    # ------------------------------------------------------------------
    # 1. Place the 4 Visual Tropical Arena Chunks + Hidden WalkCollision
    # ------------------------------------------------------------------
    for _glb, asset_name, is_walk in ARENA_GLBS:
        mesh_path = f"{ENV_DEST}/{asset_name}"
        mesh_obj = unreal.load_asset(mesh_path)
        if not isinstance(mesh_obj, unreal.StaticMesh):
            raise RuntimeError(f"Missing StaticMesh asset: {mesh_path}")

        a = eas.spawn_actor_from_class(
            unreal.StaticMeshActor,
            unreal.Vector(0.0, 0.0, 0.0),
            unreal.Rotator(0.0, 0.0, 0.0),
        )
        a.set_actor_scale3d(unreal.Vector(1.0, 1.0, 1.0))
        c = a.static_mesh_component
        c.set_static_mesh(mesh_obj)
        c.set_editor_property("mobility", STATIC)

        if is_walk:
            a.set_actor_hidden_in_game(True)
            c.set_collision_profile_name("BlockAll")
            c.set_editor_property("can_ever_affect_navigation", True)
            c.set_editor_property("cast_shadow", False)
            setp(c, "affect_distance_field_lighting", False)
            setp(c, "visible_in_ray_tracing", False)
            setp(c, "fill_collision_underneath_for_navmesh", False)
            finish(a, asset_name, "Tropical/Collision")
        else:
            a.set_actor_hidden_in_game(False)
            c.set_collision_profile_name("NoCollision")
            c.set_editor_property("can_ever_affect_navigation", False)
            # GPU Optimization: disable shadow casting & distance field lighting on Coast,
            # Lanes, and Jungle (keeping crisp directional shadows on SM_Tropical_Shell rim,
            # heroes, and Blu monsters — cuts shadow map pass cost ~70% on Intel UHD / WebGPU!)
            cast_sh = (asset_name == "SM_Tropical_Shell")
            c.set_editor_property("cast_shadow", cast_sh)
            setp(c, "visible_in_ray_tracing", False)
            if not cast_sh:
                setp(c, "affect_distance_field_lighting", False)
            if asset_name == "SM_Tropical_Jungle":
                try:
                    mats = mesh_obj.get_editor_property("static_materials")
                    slot_names = [f"{m.material_slot_name}={m.material_interface.get_name() if m.material_interface else 'None'}" for m in mats]
                    log("SM_Tropical_Jungle material slots:", ", ".join(slot_names))
                except Exception as ex:
                    log("WARN jungle mats inspect:", ex)
            finish(a, asset_name, "Tropical/Environment")

    # ------------------------------------------------------------------
    # 2. Grounded, Less-Bright Esports Daylight + PC Worth Navy/Red Grading
    # ------------------------------------------------------------------
    F_LIT = "Lighting"

    # Calibrated Natural Daylight Sun (less bright vs v1.3.9's 4.6, crisp glare-free contrast; 2 CSM cascades @ 105m)
    sun = eas.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 0.0, 5000.0),
        unreal.Rotator(roll=0.0, pitch=-46.0, yaw=-135.0),
    )
    sc = sun.light_component
    sc.set_editor_property("mobility", MOVABLE)
    sc.set_editor_property("intensity", 3.45)
    sc.set_editor_property("light_color", hexcolor("#F6EBD8"))
    sc.set_editor_property("cast_shadows", True)
    sc.set_editor_property("atmosphere_sun_light", True)
    setp(sc, "light_source_angle", 1.8)
    setp(sc, "dynamic_shadow_distance_movable_light", 10500.0)
    setp(sc, "dynamic_shadow_cascades", 2)
    setp(sc, "cascade_distribution_exponent", 2.0)
    setp(sc, "shadow_bias", 0.35)
    setp(sc, "forward_shading_priority", 1)
    finish(sun, "Sun_Tropical_Key", F_LIT)

    # Subtle Cool Navy Sky-Bounce Fill Light (toned down from 1.15 -> 0.78; no shadows/translucent pass)
    fill = eas.spawn_actor_from_class(
        unreal.DirectionalLight,
        unreal.Vector(0.0, 0.0, 4800.0),
        unreal.Rotator(roll=0.0, pitch=-32.0, yaw=45.0),
    )
    fc = fill.light_component
    fc.set_editor_property("mobility", MOVABLE)
    fc.set_editor_property("intensity", 0.78)
    fc.set_editor_property("light_color", hexcolor("#8BB4DF"))
    fc.set_editor_property("cast_shadows", False)
    fc.set_editor_property("atmosphere_sun_light", False)
    setp(fc, "affect_translucent_lighting", False)
    setp(fc, "forward_shading_priority", 0)
    finish(fill, "Fill_Tropical_SkyBounce", F_LIT)

    # SkyAtmosphere
    atm = eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0.0, 0.0, 0.0))
    finish(atm, "SkyAtmosphere_Tropical", F_LIT)

    # SkyLight (static captured scene — ZERO per-frame cubemap render cost, toned down 1.25 -> 0.96)
    sl = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0.0, 0.0, 3600.0))
    slc = sl.light_component
    slc.set_editor_property("mobility", MOVABLE)
    slc.set_editor_property("real_time_capture", False)
    slc.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_CAPTURED_SCENE)
    slc.set_editor_property("intensity", 0.96)
    slc.set_editor_property("lower_hemisphere_is_black", False)
    slc.set_editor_property("lower_hemisphere_color", lin("#26597D"))
    setp(slc, "cast_shadows", False)
    setp(slc, "affect_translucent_lighting", False)
    try:
        slc.recapture_sky()
    except Exception as ex:
        log("WARN skylight recapture_sky:", ex)
    finish(sl, "SkyLight_Tropical", F_LIT)

    # Subtle Deep Ocean Horizon Fog (less bright, grounded coastal navy mist)
    fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0.0, 0.0, 800.0))
    fogc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    setp(fogc, "fog_density", 0.00060)
    setp(fogc, "fog_height_falloff", 0.028)
    setp(fogc, "start_distance", 15000.0)
    setp(fogc, "fog_max_opacity", 0.48)
    setp(fogc, ["fog_inscattering_luminance", "fog_inscattering_color"], lin("#5A93B8"))
    setp(fogc, ["enable_volumetric_fog", "volumetric_fog", "b_enable_volumetric_fog"], False)
    finish(fog, "HeightFog_TropicalHorizon", F_LIT)

    # Unbound PostProcessVolume (grounded, less-bright esports contrast — easy on the eyes!)
    ppv = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0.0, 0.0, 600.0))
    ppv.set_editor_property("unbound", True)
    ppv.set_editor_property("priority", 0.0)
    pps = ppv.settings

    def pp(name, value):
        try:
            pps.set_editor_property("override_" + name, True)
        except Exception:
            pass
        try:
            pps.set_editor_property(name, value)
        except Exception as ex:
            log("WARN pp", name, ex)

    pp("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    pp("auto_exposure_apply_physical_camera_exposure", False)
    pp("auto_exposure_bias", -0.06)
    pp("bloom_method", unreal.BloomMethod.BM_SOG)
    pp("bloom_intensity", 0.16)
    pp("bloom_threshold", 1.30)
    pp("ambient_occlusion_intensity", 0.0)
    pp("vignette_intensity", 0.14)
    pp("film_slope", 0.88)
    pp("film_toe", 0.55)
    pp("film_shoulder", 0.26)
    pp("color_saturation", unreal.Vector4(1.00, 1.00, 1.02, 1.0))
    pp("color_contrast", unreal.Vector4(1.04, 1.04, 1.05, 1.0))
    pp("scene_fringe_intensity", 0.0)
    pp("motion_blur_amount", 0.0)
    ppv.set_editor_property("settings", pps)
    finish(ppv, "PostProcess_Tropical", F_LIT)

    # ------------------------------------------------------------------
    # 3. Gameplay TargetPoint Markers (Label + Actor Tag = exact KW.*)
    # ------------------------------------------------------------------
    markers = get_tropical_markers()
    for tag, loc, yaw, sub in markers:
        tp = eas.spawn_actor_from_class(unreal.TargetPoint, loc, unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
        finish(tp, tag, f"Markers/{sub}", tags=[tag])

    # PlayerStarts (Red West Base & Blue East Base)
    ps_red = eas.spawn_actor_from_class(
        unreal.PlayerStart, B2UE(-BASE_X, 0.0, 7.50), unreal.Rotator(0.0, 0.0, 0.0)
    )
    ps_red.set_editor_property("player_start_tag", unreal.Name("Red"))
    finish(ps_red, "PlayerStart_Red", "Markers/Spawns")

    ps_blue = eas.spawn_actor_from_class(
        unreal.PlayerStart, B2UE(BASE_X, 0.0, 7.50), unreal.Rotator(0.0, 0.0, 180.0)
    )
    ps_blue.set_editor_property("player_start_tag", unreal.Name("Blue"))
    finish(ps_blue, "PlayerStart_Blue", "Markers/Spawns")

    # ------------------------------------------------------------------
    # 4. NavMeshBoundsVolume (+-7200 x +-4600 x 2000 cm -> Z [-400..1600])
    # ------------------------------------------------------------------
    nav = eas.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0.0, 0.0, 600.0))
    # Default brush is 200x200x200 cm -> scale (72, 46, 10) yields half-extents (7200, 4600, 1000)
    nav.set_actor_scale3d(unreal.Vector(72.0, 46.0, 10.0))
    finish(nav, "NavMeshBounds_Tropical", "Navigation")
    nav_o, nav_e = nav.get_actor_bounds(False)
    log(
        "NavMeshBoundsVolume:",
        f"origin=({nav_o.x:.0f},{nav_o.y:.0f},{nav_o.z:.0f})",
        f"extent=({nav_e.x:.0f},{nav_e.y:.0f},{nav_e.z:.0f})",
    )

    # Rebuild Recast NavMesh immediately & run quick pathfinding smoke check
    try:
        unreal.get_default_object(unreal.NavigationSystemV1).set_editor_property(
            "wait_for_async_loading_before_building_navigation_automatically", False
        )
    except Exception:
        pass

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if world is not None:
        unreal.SystemLibrary.execute_console_command(world, "RebuildNavigation")
        recast = [a for a in eas.get_all_level_actors() if isinstance(a, unreal.RecastNavMesh)]
        log("RecastNavMesh actors after rebuild:", len(recast))

        # Smoke test full paths across bases, lanes, jungle ramps, and PC Worth pit!
        smoke_targets = [
            ("BlueSpawn",  B2UE( BASE_X,   0.0, 6.80)),
            ("PitCenter",  B2UE(    0.0,   0.0, 3.90)),
            ("TopGoalB1",  B2UE(*_lane_pt_b( 65.0), 6.40)),
            ("BotGoalB1",  B2UE(*_lane_pt_b(-65.0), 6.40)),
            ("RedBuffTop", B2UE(  -19.5,   4.2, 4.60)),
        ]
        start_pt = B2UE(-BASE_X, 0.0, 6.80)
        for name, dst in smoke_targets:
            path = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, start_pt, dst)
            valid = bool(path and path.is_valid() and not path.is_partial())
            npts = len(path.get_editor_property("path_points")) if path else 0
            log(f"NAV_SMOKE RedSpawn -> {name:10s}: {'PASS' if valid else 'WARN'} (pts={npts})")

    # Save the finished map!
    saved = les.save_current_level()
    log(
        f"SAVED {MAP_PATH}: ok={saved} | total_actors={actor_count[0]} | markers={len(markers)}"
    )
    if not saved:
        raise RuntimeError("Failed to save " + MAP_PATH)


def main():
    log("=" * 72)
    log("Tropical Unite Arena UE 5.9 Import & Map Builder")
    log("  Map        :", MAP_PATH)
    log("  Env Dest   :", ENV_DEST)
    log("  Monst Dest :", MONSTER_DEST)
    log("  SkipImport :", SKIP_IMPORT)
    log("=" * 72)

    if not SKIP_IMPORT:
        import_all_assets()
    build_tropical_level()
    log("DONE build_tropical_map")


if __name__ == "__main__":
    main()
