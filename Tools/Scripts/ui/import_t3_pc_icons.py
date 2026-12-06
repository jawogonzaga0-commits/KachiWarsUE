import os, unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary
SRC_DIR = r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\SourceArt\UI\ItemIcons"
DEST = "/Game/KachiWars/UI/ItemIcons"

NAMES = [
    "T_Item_pcworth_juggernaut_rig",
    "T_Item_pcworth_warlord_rig",
    "T_Item_pcworth_esports_apex",
    "T_Item_pcworth_overdrive_rig",
    "T_Item_pcworth_quantum_cluster",
    "T_Item_pcworth_cyber_datacenter",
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
    EAL.save_asset(ap, only_if_is_dirty=False)
    ok += 1
    unreal.log(f"KW_T3_ICON ok: {ap}")

unreal.log(f"KW_T3_ICONS_DONE ok={ok}/{len(NAMES)}")
