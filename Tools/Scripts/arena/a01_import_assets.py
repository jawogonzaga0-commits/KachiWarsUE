"""Arena step 1: import the web build's arena textures + (Blender-prepped) perimeter models.
Re-runnable: replaces existing assets in /Game/KachiWars/Environment/{Textures,Models}.
Run: kw_run.ps1 py <this file>
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena')
import unreal
from kw_arena_common import *

ensure_dir(TEX)
ensure_dir(MODELS)

TEXTURES = [
    # (file, asset name, is_normal)
    ('tex_tech_floor_albedo.png', 'T_KW_TechFloor_D', False),
    ('tex_tech_floor_normal.png', 'T_KW_TechFloor_N', True),
    ('tex_tech_plaza_albedo.png', 'T_KW_TechPlaza_D', False),
    ('tex_tech_plaza_normal.png', 'T_KW_TechPlaza_N', True),
    ('tex_tech_base_albedo.png', 'T_KW_TechBase_D', False),
    ('tex_tech_base_normal.png', 'T_KW_TechBase_N', True),
    ('tex_pcw_medallion.png', 'T_KW_PCW_Medallion', False),
    ('pcw_logo.png', 'T_KW_PCW_Logo', False),
    ('pcw_mark.png', 'T_KW_PCW_Mark', False),
]

MODELS_TO_IMPORT = [
    ('wall_modern_tech.glb', 'SM_KW_WallModernTech'),
    ('corner_modern_neon.glb', 'SM_KW_CornerModernNeon'),
    ('prop_tech_pylon.glb', 'SM_KW_TechPylon'),
]


def import_file(filename, dest_path, dest_name):
    task = unreal.AssetImportTask()
    task.filename = filename
    task.destination_path = dest_path
    task.destination_name = dest_name
    task.replace_existing = True
    task.automated = True
    task.save = True
    asset_tools.import_asset_tasks([task])
    return list(task.imported_object_paths or [])


BRAND_OVERRIDE = r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Assets\Brand'
BRAND_MAP = {
    'T_KW_PCW_Medallion': 'pcw_center_arena.png',
    'T_KW_PCW_Logo': 'pcw_logo_dark.png',
    'T_KW_PCW_Mark': 'pcw_mark.png',
}

# ---------- textures ----------
for fname, aname, is_normal in TEXTURES:
    override = os.path.join(BRAND_OVERRIDE, BRAND_MAP[aname]) if aname in BRAND_MAP else None
    src = override if (override and os.path.exists(override)) else os.path.join(WEB_ASSETS, 'textures', fname)
    paths = import_file(src, TEX, aname)
    log('imported', fname, '->', paths)
    tpath = TEX + '/' + aname
    tex = unreal.load_asset(tpath)
    if tex is None:
        log('ERROR texture missing after import', tpath)
        continue
    if is_normal:
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('flip_green_channel', True)  # three.js/OpenGL normal maps -> DirectX
        tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
    else:
        tex.set_editor_property('srgb', True)
        tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD)
    if aname.startswith('T_KW_PCW'):
        tex.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
        tex.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    eal.save_asset(tpath)

# ---------- models (single-mesh GLBs written by blender_prep_models.py) ----------
for fname, aname in MODELS_TO_IMPORT:
    src = os.path.join(HERE, 'source_models', fname)
    if not os.path.exists(src):
        log('ERROR missing prepped model (run blender_prep_models.py first):', src)
        continue
    paths = import_file(src, MODELS, aname)
    log('imported', fname, '->', paths)

# report what landed in Models (the glTF importer may also create materials/textures)
for p in eal.list_assets(MODELS, recursive=True):
    a = unreal.load_asset(p)
    if isinstance(a, unreal.StaticMesh):
        bb = a.get_bounding_box()
        mats = [(m.material_slot_name, m.material_interface.get_path_name() if m.material_interface else None) for m in a.static_materials]
        log('MESH', p, 'min', bb.min, 'max', bb.max, 'slots', mats)
    else:
        log('ASSET', p, type(a).__name__)
log('DONE a01_import_assets')
