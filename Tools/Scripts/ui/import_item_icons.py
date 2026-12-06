# Kachi Wars UE - Import generated artistic item icons into /Game/KachiWars/UI/ItemIcons/T_Item_<id>.
# Re-runnable / idempotent.
# Run: & "<project>\Tools\kw_run.ps1" py "<project>\Tools\Scripts\ui\import_item_icons.py"
import os
import unreal

SRC_DIR = r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\SourceArt\ItemIcons"
DEST_DIR = "/Game/KachiWars/UI/ItemIcons"

ITEM_IDS = [
    "boots_of_speed",
    "stone_of_health",
    "mana_crystal",
    "warriors_axe",
    "mithril_shield",
    "champion_belt",
    "titan_gauntlet",
    "colossus_heart",
    "blade_of_alacrity",
    "zephyr_butterfly",
    "staff_of_wizardry",
    "arcane_codex",
    "ethereal_scepter",
    "void_aegis_grimoire",
    "crimson_claws",
    "spellweaver_cloak",
    "chrono_gem",
    "gloves_of_haste",
    "blink_charm",
    "greater_healing_potion",
    "town_portal_scroll",
    "imperial_sword",
    "phantom_demon_edge",
]

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_one(item_id):
    asset_name = f"T_Item_{item_id}"
    src_file = os.path.join(SRC_DIR, f"{asset_name}.png")
    if not os.path.exists(src_file):
        print(f"KWUI MISSING {src_file}")
        return False
    asset_path = f"{DEST_DIR}/{asset_name}"
    if eal.does_asset_exist(asset_path):
        eal.delete_asset(asset_path)
    task = unreal.AssetImportTask()
    task.filename = src_file
    task.destination_path = DEST_DIR
    task.destination_name = asset_name
    task.automated = True
    task.replace_existing = True
    task.save = False
    tools.import_asset_tasks([task])
    tex = unreal.load_asset(asset_path)
    if not tex:
        print(f"KWUI FAIL import {src_file}")
        return False
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
    pot = getattr(unreal.TexturePowerOfTwoSetting, "STRETCH_TO_SQUARE_POWER_OF_TWO", None)
    if pot is not None:
        tex.set_editor_property("power_of_two_mode", pot)
    tex.set_editor_property("max_texture_size", 256)
    tex.set_editor_property("never_stream", True)
    tex.set_editor_property("srgb", True)
    eal.save_asset(asset_path)
    print(f"KWUI imported {asset_path} ({tex.blueprint_get_size_x()}x{tex.blueprint_get_size_y()})")
    return True


ok = 0
for item_id in ITEM_IDS:
    ok += 1 if import_one(item_id) else 0
print(f"KWUI DONE item icons ok={ok}/{len(ITEM_IDS)}")
