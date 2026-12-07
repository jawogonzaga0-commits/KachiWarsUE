"""Arena step 1: import the web build's arena textures + (Blender-prepped) perimeter models + Classic Coliseum PBR textures.
Re-runnable: replaces existing assets in /Game/KachiWars/Environment/{Textures,Models}.
Run:
  kw_run.ps1 py <this file>                         # full import (legacy + tactical PBR + models)
  kw_run.ps1 py <this file> -ScriptArgs "tac_only"  # import ONLY the 9 Classic Coliseum PBR textures
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arena')
import unreal
from kw_arena_common import *

TAC_ONLY = ('tac_only' in sys.argv[1:])

ensure_dir(TEX)
if not TAC_ONLY:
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

TAC_TEX_DIR = os.path.abspath(os.path.join(HERE, '..', '..', 'Assets', 'TacticalTextures'))
TAC_TEXTURES = [
    # (file, asset name, kind: 'D' | 'N' | 'R')
    ('T_KW_TacFloor_D.png', 'T_KW_TacFloor_D', 'D'),
    ('T_KW_TacFloor_N.png', 'T_KW_TacFloor_N', 'N'),
    ('T_KW_TacFloor_R.png', 'T_KW_TacFloor_R', 'R'),
    ('T_KW_TacWall_D.png', 'T_KW_TacWall_D', 'D'),
    ('T_KW_TacWall_N.png', 'T_KW_TacWall_N', 'N'),
    ('T_KW_TacWall_R.png', 'T_KW_TacWall_R', 'R'),
    ('T_KW_TacPillar_D.png', 'T_KW_TacPillar_D', 'D'),
    ('T_KW_TacPillar_N.png', 'T_KW_TacPillar_N', 'N'),
    ('T_KW_TacPillar_R.png', 'T_KW_TacPillar_R', 'R'),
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


def import_tac_textures():
    """Import the 9 seamless 1024x1024 Classic Coliseum PBR textures into /Game/KachiWars/Environment/Textures/."""
    ok_count = 0
    for fname, aname, kind in TAC_TEXTURES:
        src = os.path.join(TAC_TEX_DIR, fname)
        if not os.path.exists(src):
            raise RuntimeError(f'Missing tactical texture source PNG: {src} (run gen_tac_textures.py first)')
        paths = import_file(src, TEX, aname)
        log('imported tac', fname, '->', paths)
        tpath = TEX + '/' + aname
        tex = unreal.load_asset(tpath)
        if tex is None:
            raise RuntimeError(f'Texture missing after import: {tpath}')

        if kind == 'D':
            tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_DEFAULT)
            tex.set_editor_property('srgb', True)
            tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD)
        elif kind == 'N':
            tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property('srgb', False)
            tex.set_editor_property('flip_green_channel', False)  # Already DirectX Y-down normals
            tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        elif kind == 'R':
            tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_GRAYSCALE)
            tex.set_editor_property('srgb', False)
            tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD)
        else:
            raise ValueError(f'Unknown texture kind: {kind}')

        tex.set_editor_property('address_x', unreal.TextureAddress.TA_WRAP)
        tex.set_editor_property('address_y', unreal.TextureAddress.TA_WRAP)
        eal.save_asset(tpath)
        log(
            'TAC_TEX',
            tpath,
            f"{tex.blueprint_get_size_x()}x{tex.blueprint_get_size_y()}",
            'comp=', tex.get_editor_property('compression_settings'),
            'srgb=', tex.get_editor_property('srgb'),
            'flipG=', tex.get_editor_property('flip_green_channel'),
            'addr=', tex.get_editor_property('address_x'), tex.get_editor_property('address_y'),
            'lod=', tex.get_editor_property('lod_group'),
        )
        ok_count += 1
    log(
        'TAC_SAMPLERS',
        'D=SAMPLERTYPE_COLOR',
        'N=SAMPLERTYPE_NORMAL',
        'R=SAMPLERTYPE_LINEAR_GRAYSCALE' if hasattr(unreal.MaterialSamplerType, 'SAMPLERTYPE_LINEAR_GRAYSCALE') else 'R=MISSING_ENUM',
    )
    log(f'TAC_IMPORT_COMPLETE {ok_count}/{len(TAC_TEXTURES)}')


BRAND_OVERRIDE = r'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Assets\Brand'
BRAND_MAP = {
    'T_KW_PCW_Medallion': 'pcw_center_arena.png',
    'T_KW_PCW_Logo': 'pcw_logo_dark.png',
    'T_KW_PCW_Mark': 'pcw_mark.png',
}

if TAC_ONLY:
    import_tac_textures()
    log('DONE a01_import_assets (tac_only)')
else:
    # ---------- legacy textures ----------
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

    # ---------- tactical PBR textures ----------
    if os.path.isdir(TAC_TEX_DIR):
        import_tac_textures()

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
