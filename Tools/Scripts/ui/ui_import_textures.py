# Kachi Wars UE - UI area: import the owner's Kachi expression portraits + PC Worth brand mark as UI textures.
# Re-runnable / idempotent: deletes and re-imports only assets under /Game/KachiWars/UI/.
# Run:  & "<project>\Tools\kw_run.ps1" py "<project>\Tools\Scripts\ui\ui_import_textures.py"
import os
import unreal

SRC = r"C:\Users\My PC\Documents\Simso Project\PCWorthMobaArena\public\assets"
PORTRAITS = {
    "kachi-normal.png": "T_Kachi_Normal",
    "kachi-angry.png": "T_Kachi_Angry",
    "kachi-happy.png": "T_Kachi_Happy",
    "kachi-laughing.png": "T_Kachi_Laughing",
    "kachi-playful-wink.png": "T_Kachi_PlayfulWink",
    "kachi-smiling.png": "T_Kachi_Smiling",
    "kachi-smug-grin.png": "T_Kachi_SmugGrin",
    "kachi-stink-eye.png": "T_Kachi_StinkEye",
    "kachi-surprise.png": "T_Kachi_Surprise",
}
BRAND_OVERRIDE = r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Assets\Brand"
BRAND = {
    "pcw_mark.png": ("T_UI_PCW_Mark", 512, "STRETCH_TO_SQUARE_POWER_OF_TWO"),
    "pcw_logo_dark_ui.png": ("T_UI_PCW_Logo", 1024, "NONE"),
}

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_one(src_file, dest_dir, name, max_size, pot_name="STRETCH_TO_SQUARE_POWER_OF_TWO"):
    path = f"{dest_dir}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    task = unreal.AssetImportTask()
    task.filename = src_file
    task.destination_path = dest_dir
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    tools.import_asset_tasks([task])
    tex = unreal.load_asset(path)
    if not tex:
        print(f"KWUI FAIL import {src_file}")
        return False
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    # portraits / brand mark are drawn from ~20 px (kill feed, minimap) to ~200 px (MVP card): full mip chain +
    # trilinear filtering keeps the small draws clean instead of aliasing (the UI texture group has no mips by default)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
    # non-square logos keep their true aspect ratio (pot_name="NONE" on pre-padded POT) while square portraits stretch to POT
    pot = getattr(unreal.TexturePowerOfTwoSetting, pot_name, None) if pot_name else None
    if pot is not None:
        tex.set_editor_property("power_of_two_mode", pot)
    tex.set_editor_property("max_texture_size", max_size)
    tex.set_editor_property("never_stream", True)
    tex.set_editor_property("srgb", True)
    eal.save_asset(path)
    print(f"KWUI imported {path} ({tex.blueprint_get_size_x()}x{tex.blueprint_get_size_y()})")
    return True


ok = 0
for f, n in PORTRAITS.items():
    ok += import_one(os.path.join(SRC, "portraits", f), "/Game/KachiWars/UI/Portraits", n, 512)
for f, (n, sz, pot_name) in BRAND.items():
    src_path = os.path.join(BRAND_OVERRIDE, f)
    if not os.path.exists(src_path):
        src_path = os.path.join(SRC, "textures", f.replace("_dark_ui", ""))
    ok += import_one(src_path, "/Game/KachiWars/UI/Brand", n, sz, pot_name)
print(f"KWUI DONE textures ok={ok}/{len(PORTRAITS) + len(BRAND)}")
