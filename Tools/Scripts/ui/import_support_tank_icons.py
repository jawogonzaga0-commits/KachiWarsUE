# Imports all 16 new Support & Tank PC Worth item icons from SourceArt/UI/ItemIcons/T_Item_<id>.png
# into /Game/KachiWars/UI/ItemIcons/T_Item_<id>.
# Run via: Tools/kw_run.ps1 py Tools/Scripts/ui/import_support_tank_icons.py
import os
import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
SRC_DIR = os.path.join(unreal.Paths.project_dir(), "SourceArt", "UI", "ItemIcons")
DEST = "/Game/KachiWars/UI/ItemIcons"

NAMES = [
    "T_Item_sup_t1_med_ups",
    "T_Item_sup_t1_aegis_link",
    "T_Item_sup_core_sanctuary_hub",
    "T_Item_sup_t2_prism_beacon",
    "T_Item_sup_t3_cleanse_router",
    "T_Item_sup_t4_valkyrie_rack",
    "T_Item_sup_t5_seraph_mainframe",
    "T_Item_sup_t6_genesis_sanctuary",
    "T_Item_tank_t1_thorn_heatsink",
    "T_Item_tank_t1_cryo_bulkhead",
    "T_Item_tank_core_fortress_module",
    "T_Item_tank_t2_thornmail_chassis",
    "T_Item_tank_t3_cryo_bulwark",
    "T_Item_tank_t4_obsidian_bastion",
    "T_Item_tank_t5_leviathan_hull",
    "T_Item_tank_t6_immortal_colossus",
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
    unreal.log(f"KW_SUP_TANK_ICON ok: {ap}")

unreal.log(f"KW_SUPPORT_TANK_ICONS_DONE ok={ok}/{len(NAMES)}")
