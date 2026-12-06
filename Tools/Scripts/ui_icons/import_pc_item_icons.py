# Imports all 25 PC Worth PC Parts & Custom Build icons from SourceArt/ItemIcons/*.png
# into /Game/KachiWars/UI/ItemIcons/T_Item_<id> as crisp UI textures.
# Run via: Tools/kw_run.ps1 py <this file>
import os
import unreal

ROOT = os.path.join(unreal.Paths.project_dir(), "SourceArt", "ItemIcons")
DEST = "/Game/KachiWars/UI/ItemIcons"

tools = unreal.AssetToolsHelpers.get_asset_tools()
tasks = []
for f in sorted(os.listdir(ROOT)):
    if not f.lower().endswith(".png"):
        continue
    t = unreal.AssetImportTask()
    t.filename = os.path.join(ROOT, f)
    t.destination_path = DEST
    t.destination_name = os.path.splitext(f)[0]
    t.replace_existing = True
    t.automated = True
    t.save = False
    tasks.append(t)

tools.import_asset_tasks(tasks)
ok = 0
failed = 0
for t in tasks:
    if not t.imported_object_paths:
        failed += 1
        print("PC_ICON_FAIL", t.filename)
        continue
    for p in t.imported_object_paths:
        tex = unreal.load_asset(p)
        if not tex:
            failed += 1
            continue
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("srgb", True)
        tex.set_editor_property("never_stream", True)
        unreal.EditorAssetLibrary.save_loaded_asset(tex)
        ok += 1
print(f"PC_ICONS_IMPORT_DONE ok={ok} failed={failed}")
