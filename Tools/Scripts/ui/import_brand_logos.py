"""Import updated PC Worth brand logos:
- Dark-background horizontal logo (Image 2) -> T_UI_PCW_Logo (UI) and T_KW_PCW_Logo (Arena screens & dark floor decals)
- Center arena emblem (Image 3) -> T_KW_PCW_Medallion (Center Dais), T_KW_PCW_Mark, and T_UI_PCW_Mark
Run via: kw_run.ps1 py Tools/Scripts/ui/import_brand_logos.py
"""
import os
import unreal

BRAND_DIR = r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Assets\Brand"

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_tex(src_name, dest_dir, asset_name, *, ui=False, clamp=True, pot_mode=None, max_size=1024, mips=True):
    src = os.path.join(BRAND_DIR, src_name)
    if not os.path.exists(src):
        raise FileNotFoundError(src)
    path = f"{dest_dir}/{asset_name}"
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = dest_dir
    task.destination_name = asset_name
    task.automated = True
    task.replace_existing = True
    task.save = False
    tools.import_asset_tasks([task])

    tex = unreal.load_asset(path)
    if not tex:
        raise RuntimeError(f"Failed to load imported texture {path}")

    tex.set_editor_property("srgb", True)
    if ui:
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("never_stream", True)
    else:
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        tex.set_editor_property("never_stream", False)

    if mips:
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
        tex.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
    else:
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("filter", unreal.TextureFilter.TF_BILINEAR)

    if pot_mode is not None:
        pot_val = getattr(unreal.TexturePowerOfTwoSetting, pot_mode, None)
        if pot_val is not None:
            tex.set_editor_property("power_of_two_mode", pot_val)

    tex.set_editor_property("max_texture_size", max_size)
    if clamp:
        tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
        tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)

    eal.save_asset(path)
    print(f"KWBRAND imported {path} ({tex.blueprint_get_size_x()}x{tex.blueprint_get_size_y()}) from {src_name}")


# 1. UI dark-background horizontal logo (1024x256 POT -> exact 4:1 aspect + full trilinear mips)
import_tex(
    "pcw_logo_dark_ui.png",
    "/Game/KachiWars/UI/Brand",
    "T_UI_PCW_Logo",
    ui=True,
    clamp=True,
    pot_mode="NONE",
    max_size=1024,
    mips=True,
)

# 2. UI emblem mark (Image 3)
import_tex(
    "pcw_mark.png",
    "/Game/KachiWars/UI/Brand",
    "T_UI_PCW_Mark",
    ui=True,
    clamp=True,
    pot_mode="STRETCH_TO_SQUARE_POWER_OF_TWO",
    max_size=512,
    mips=True,
)

# 3. Arena dark-background horizontal logo (SideBay screens + dark floor decals)
import_tex(
    "pcw_logo_dark.png",
    "/Game/KachiWars/Environment/Textures",
    "T_KW_PCW_Logo",
    ui=False,
    clamp=True,
    pot_mode="STRETCH_TO_POWER_OF_TWO",
    max_size=1024,
    mips=True,
)

# 4. Center arena dais logo (Image 3 centered on 1024x1024 transparent canvas)
import_tex(
    "pcw_center_arena.png",
    "/Game/KachiWars/Environment/Textures",
    "T_KW_PCW_Medallion",
    ui=False,
    clamp=True,
    pot_mode="NONE",
    max_size=1024,
    mips=True,
)

# 5. Arena emblem mark (Gateway + NE/SW floor marks)
import_tex(
    "pcw_mark.png",
    "/Game/KachiWars/Environment/Textures",
    "T_KW_PCW_Mark",
    ui=False,
    clamp=True,
    pot_mode="STRETCH_TO_POWER_OF_TWO",
    max_size=1024,
    mips=True,
)

print("KWBRAND DONE all 5 brand logo textures updated")
