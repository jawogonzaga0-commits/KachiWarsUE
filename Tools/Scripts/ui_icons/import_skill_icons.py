# Imports the owner's skill icons (Cosmic & Arcane RPG Spell Icons Pack, 256 px) as UI textures.
# Re-runnable: replaces existing assets. Run via: kw_run.ps1 py <this file>
import unreal, os
ROOT = os.path.join(unreal.Paths.project_dir(), "SourceArt", "SkillIcons")
JOBS = [("Kachi", "/Game/KachiWars/UI/SkillIcons/Kachi"), ("Spare", "/Game/KachiWars/UI/SkillIcons/Arcane")]
tools = unreal.AssetToolsHelpers.get_asset_tools()
for sub, dest in JOBS:
    folder = os.path.join(ROOT, sub)
    tasks = []
    for f in sorted(os.listdir(folder)):
        if not f.lower().endswith(".png"): continue
        t = unreal.AssetImportTask()
        t.filename = os.path.join(folder, f); t.destination_path = dest
        t.destination_name = os.path.splitext(f)[0]; t.replace_existing = True; t.automated = True; t.save = False
        tasks.append(t)
    tools.import_asset_tasks(tasks)
    for t in tasks:
        for p in t.imported_object_paths:
            tex = unreal.load_asset(p)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
            tex.set_editor_property("srgb", True)
            tex.set_editor_property("never_stream", True)
            unreal.EditorAssetLibrary.save_loaded_asset(tex)
            print("ICON", p, tex.blueprint_get_size_x(), "x", tex.blueprint_get_size_y())
