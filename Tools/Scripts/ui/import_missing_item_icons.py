# Imports all 26 newly completed PC Worth item icons (T4-T6, Unite Core Lv.1-5, Ward Cam, Secret Shop)
# from SourceArt/UI/ItemIcons/T_Item_<id>.png into /Game/KachiWars/UI/ItemIcons/T_Item_<id>.
# Run via: Tools/kw_run.ps1 py Tools/Scripts/ui/import_missing_item_icons.py
import os
import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
SRC_DIR = os.path.join(unreal.Paths.project_dir(), "SourceArt", "UI", "ItemIcons")
DEST = "/Game/KachiWars/UI/ItemIcons"

NAMES = [
    "T_Item_pcworth_t4_behemoth_rack",
    "T_Item_pcworth_t4_liquid_titan",
    "T_Item_pcworth_t5_aegis_fortress",
    "T_Item_pcworth_t5_omega_warframe",
    "T_Item_pcworth_t6_singularity_monolith",
    "T_Item_pcworth_t6_sovereign_colossus",
    "T_Item_pcworth_t4_hyperion_720hz",
    "T_Item_pcworth_t4_nvme_phantom",
    "T_Item_pcworth_t5_lightspeed_apex",
    "T_Item_pcworth_t5_chronos_overdrive",
    "T_Item_pcworth_t6_infinity_esports",
    "T_Item_pcworth_t6_tachyon_striker",
    "T_Item_pcworth_t4_tensor_superpod",
    "T_Item_pcworth_t4_zero_trust_core",
    "T_Item_pcworth_t5_neural_nexus",
    "T_Item_pcworth_t5_quantum_citadel",
    "T_Item_pcworth_t6_asi_mainframe",
    "T_Item_pcworth_t6_eternal_protocol",
    "T_Item_core_score_shield",
    "T_Item_core_energy_amp",
    "T_Item_core_focus_band",
    "T_Item_ward_cam",
    "T_Item_secret_rtx_6090",
    "T_Item_secret_liquid_metal",
    "T_Item_secret_zeroday_chip",
    "T_Item_secret_ghost_router",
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

unreal.log(f"KW_MISSING_ITEM_ICONS_DONE ok={ok}/{len(NAMES)}")
