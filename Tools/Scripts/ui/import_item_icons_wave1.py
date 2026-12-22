# Imports the Wave 1 effect-part item icons and the 5 Core items that had none (painted by Tools/Scripts/ui_icons/item_icons_wave1.py)
# from SourceArt/UI/ItemIcons/T_Item_<id>.png into /Game/KachiWars/UI/ItemIcons/T_Item_<id>.
# Run via: Tools/kw_run.ps1 py Tools/Scripts/ui/import_item_icons_wave1.py
import os
import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
SRC_DIR = os.path.join(unreal.Paths.project_dir(), "SourceArt", "UI", "ItemIcons")
DEST = "/Game/KachiWars/UI/ItemIcons"

NAMES = [
    "T_Item_core_dust_filter",
    "T_Item_core_thermal_throttler",
    "T_Item_tank_core_subambient_chiller",
    "T_Item_core_chassis_toolkit",
    "T_Item_core_root_access_key",
    "T_Item_tank_core_voltage_regulator",
    "T_Item_core_thermal_failsafe",
    "T_Item_core_sleep_mode",
    "T_Item_core_macro_pad",
    "T_Item_core_blue_screen",
    "T_Item_sup_core_hotswap_battery",
    "T_Item_core_quickboot_chip",
    "T_Item_core_blood_loop_gpu",
    "T_Item_core_soul_drain_chip",
    "T_Item_tank_core_arcane_firewall",
    "T_Item_tank_core_blast_plate",
    "T_Item_core_breach_leech",
]

tasks = []
for name in NAMES:
    p = os.path.join(SRC_DIR, name + ".png")
    assert os.path.isfile(p), f"Missing icon PNG: {p}"
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", p)
    t.set_editor_property("destination_path", DEST)
    t.set_editor_property("destination_name", name)
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", False)
    tasks.append(t)

AT.import_asset_tasks(tasks)
ok = 0
for name in NAMES:
    ap = f"{DEST}/{name}"
    tex = unreal.load_asset(ap)
    assert tex, f"Failed to load {ap}"
    tex.set_editor_property("srgb", True)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property("never_stream", True)
    EAL.save_asset(ap, only_if_is_dirty=False)
    ok += 1
    unreal.log(f"KW_ITEM_ICON ok: {ap}")

unreal.log(f"KW_WAVE1_ITEM_ICONS_DONE ok={ok}/{len(NAMES)}")
