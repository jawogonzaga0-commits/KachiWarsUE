"""3-Lane Arena Step 0: Import WebGPU-optimized Pure Nature textures (soil, moss, water, bark, leaves)
and 4 single-LOD Pure Nature tree StaticMeshes into /Game/KachiWars/Arena3Lane/{Textures,Meshes}/.

All imported StaticMeshes have Nanite disabled (100% WebGPU/Wasm safe) and clean Trunk/Leaves slots.
All Unity OpenGL normal maps have flip_green_channel=True for UE DirectX tangent-space lighting.

Run: .\\Tools\\kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/arena3lane/m00_import_pure_nature.py"
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else
                r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena3lane')
import unreal
from kw3l_common import *

PN_ROOT = os.path.abspath(os.path.join(HERE, '..', '..', 'Assets', 'Arena3LanePureNature'))
PN_TEX_DIR = os.path.join(PN_ROOT, 'Textures')
PN_MOD_DIR = os.path.join(PN_ROOT, 'Models')

ensure_dir(A3L)
ensure_dir(TEX3L)
ensure_dir(MESH3L)

# (filename, asset_name, kind: 'D' color | 'N' unity-normal | 'G' grayscale, clamp_uv)
TEXTURES = [
    # Soil, Moss, Path Earth & Rock Detail
    ('T_KW3L_Soil_D.png',        'T_KW3L_Soil_D',        'D', False),
    ('T_KW3L_Soil_N.png',        'T_KW3L_Soil_N',        'N', False),
    ('T_KW3L_Moss_D.png',        'T_KW3L_Moss_D',        'D', False),
    ('T_KW3L_Moss_N.png',        'T_KW3L_Moss_N',        'N', False),
    ('T_KW3L_PathSoil_D.png',    'T_KW3L_PathSoil_D',    'D', False),
    ('T_KW3L_PathSoil_N.png',    'T_KW3L_PathSoil_N',    'N', False),
    ('T_KW3L_RockDetail_N.png',  'T_KW3L_RockDetail_N',  'N', False),
    # Water Normal & Foam/Caustic Mask
    ('T_KW3L_Water_N.png',       'T_KW3L_Water_N',       'N', False),
    ('T_KW3L_Water_Foam.png',    'T_KW3L_Water_Foam',    'G', False),
    # Pure Nature Tree Bark & Leaf Atlases
    ('T_KW3L_PineTrunk_D.png',   'T_KW3L_PineTrunk_D',   'D', False),
    ('T_KW3L_PineTrunk_N.png',   'T_KW3L_PineTrunk_N',   'N', False),
    ('T_KW3L_PineLeaves_D.png',  'T_KW3L_PineLeaves_D',  'D', True),
    ('T_KW3L_PineLeaves_N.png',  'T_KW3L_PineLeaves_N',  'N', True),
    ('T_KW3L_OakTrunk_D.png',    'T_KW3L_OakTrunk_D',    'D', False),
    ('T_KW3L_OakTrunk_N.png',    'T_KW3L_OakTrunk_N',    'N', False),
    ('T_KW3L_OakLeaves_D.png',   'T_KW3L_OakLeaves_D',   'D', True),
    ('T_KW3L_OakLeaves_N.png',   'T_KW3L_OakLeaves_N',   'N', True),
    ('T_KW3L_BirchTrunk_D.png',  'T_KW3L_BirchTrunk_D',  'D', False),
    ('T_KW3L_BirchLeaves_D.png', 'T_KW3L_BirchLeaves_D', 'D', True),
    ('T_KW3L_BirchLeaves_N.png', 'T_KW3L_BirchLeaves_N', 'N', True),
]

TREE_GLBS = [
    ('SM_KW3L_Tree_PineA.glb', 'SM_KW3L_Tree_PineA'),
    ('SM_KW3L_Tree_PineB.glb', 'SM_KW3L_Tree_PineB'),
    ('SM_KW3L_Tree_Oak.glb',   'SM_KW3L_Tree_Oak'),
    ('SM_KW3L_Tree_Birch.glb', 'SM_KW3L_Tree_Birch'),
]


def _sme():
    for getter in (getattr(unreal, 'get_editor_subsystem', None), getattr(unreal, 'get_engine_subsystem', None)):
        try:
            sub = getter(unreal.StaticMeshEditorSubsystem) if getter else None
            if sub:
                return sub
        except Exception:
            pass
    return getattr(unreal, 'EditorStaticMeshLibrary', None)


def import_asset(src_file, dest_path, dest_name):
    task = unreal.AssetImportTask()
    task.filename = src_file
    task.destination_path = dest_path
    task.destination_name = dest_name
    task.replace_existing = True
    task.automated = True
    task.save = True
    asset_tools.import_asset_tasks([task])
    return list(task.imported_object_paths or [])


# 1. Import all 20 WebGPU-sized Pure Nature textures
for fname, aname, kind, clamp_uv in TEXTURES:
    src = os.path.join(PN_TEX_DIR, fname)
    if not os.path.isfile(src):
        raise RuntimeError(f'Missing Pure Nature texture: {src}')
    import_asset(src, TEX3L, aname)
    tpath = TEX3L + '/' + aname
    tex = unreal.load_asset(tpath)
    if tex is None:
        raise RuntimeError(f'Failed to load imported texture: {tpath}')

    if kind == 'D':
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_DEFAULT)
        tex.set_editor_property('srgb', True)
        tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD)
    elif kind == 'N':
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('flip_green_channel', True)  # Unity OpenGL Y+ normal -> UE DirectX Y-
        tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
    elif kind == 'G':
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_GRAYSCALE)
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD)

    addr = unreal.TextureAddress.TA_CLAMP if clamp_uv else unreal.TextureAddress.TA_WRAP
    tex.set_editor_property('address_x', addr)
    tex.set_editor_property('address_y', addr)
    eal.save_asset(tpath, only_if_is_dirty=False)
    log('PN_TEX', aname, f'{tex.blueprint_get_size_x()}x{tex.blueprint_get_size_y()}', kind, 'clamp' if clamp_uv else 'wrap')

# 2. Import 4 single-LOD Pure Nature tree GLBs into /Game/KachiWars/Arena3Lane/Meshes/
# Import into a temp subfolder first so Interchange auto-generated placeholder materials stay isolated and get cleaned!
TEMP_IMPORT = MESH3L + '/_PNImportTmp'
ensure_dir(TEMP_IMPORT)
sme = _sme()

for fname, aname in TREE_GLBS:
    src = os.path.join(PN_MOD_DIR, fname)
    if not os.path.isfile(src):
        raise RuntimeError(f'Missing Pure Nature tree GLB: {src}')

    # Clear temp subfolder before each import
    for existing_asset in list(eal.list_assets(TEMP_IMPORT, recursive=True, include_folder=False) or []):
        eal.delete_asset(existing_asset.split('.')[0])

    imported = import_asset(src, TEMP_IMPORT, aname)
    sm_pkg = None
    for p in imported:
        pkg = p.split('.')[0]
        obj = unreal.load_asset(pkg)
        if isinstance(obj, unreal.StaticMesh):
            sm_pkg = pkg
            break
    if sm_pkg is None:
        for cand in list(eal.list_assets(TEMP_IMPORT, recursive=True, include_folder=False) or []):
            pkg = cand.split('.')[0]
            if isinstance(unreal.load_asset(pkg), unreal.StaticMesh):
                sm_pkg = pkg
                break
    if sm_pkg is None:
        raise RuntimeError(f'No StaticMesh imported from {src} (paths={imported})')

    target_path = MESH3L + '/' + aname
    if eal.does_asset_exist(target_path):
        eal.delete_asset(target_path)
    ok_mv = eal.rename_asset(sm_pkg, target_path)
    if not ok_mv:
        raise RuntimeError(f'Failed to move {sm_pkg} -> {target_path}')

    sm = unreal.load_asset(target_path)
    # Disable Nanite unconditionally (WebGPU/Wasm safe!)
    ns = sm.get_editor_property('nanite_settings')
    ns.set_editor_property('enabled', False)
    sm.set_editor_property('nanite_settings', ns)

    if sme is not None:
        try:
            sme.remove_collisions(sm)
        except Exception:
            pass

    # Clear references to temp placeholder materials before deleting temp folder
    slots = list(sm.get_editor_property('static_materials') or [])
    slot_names = []
    for s in slots:
        slot_names.append(str(s.material_slot_name))
        s.material_interface = None
    sm.set_editor_property('static_materials', slots)
    eal.save_asset(target_path, only_if_is_dirty=False)

    # Delete leftover placeholder materials from temp folder
    for leftover in list(eal.list_assets(TEMP_IMPORT, recursive=True, include_folder=False) or []):
        eal.delete_asset(leftover.split('.')[0])

    bounds = sm.get_bounds()
    log('PN_TREE', aname, 'slots=', slot_names,
        f'extent=({bounds.box_extent.x*2:.0f},{bounds.box_extent.y*2:.0f},{bounds.box_extent.z*2:.0f})cm',
        f'originZ={bounds.origin.z:.0f}')

# Remove temp folder if empty
try:
    eal.delete_directory(TEMP_IMPORT)
except Exception:
    pass

log('DONE m00_import_pure_nature')
