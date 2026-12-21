# The owner's song "PC Worth Master" (SourceArt/Audio/Music): SW_BGM_PCWorthMaster = whole song, looping match music; SW_BGM_TitanUlt = first 17 s, +4.5 dB with a limiter, played once by Titan's ultimate.
# Run via: Tools/kw_run.ps1 py <this file>
import os
import unreal

DEST = "/Game/KachiWars/Audio/Music"
menu = unreal.load_asset(DEST + "/SW_BGM_Menu")
for name, loop in (("SW_BGM_PCWorthMaster", True), ("SW_BGM_TitanUlt", False)):
    t = unreal.AssetImportTask()
    for k, v in (("filename", os.path.join(unreal.Paths.project_dir(), "SourceArt", "Audio", "Music", name + ".wav")), ("destination_path", DEST),
                 ("destination_name", name), ("replace_existing", True), ("automated", True), ("save", False)):
        t.set_editor_property(k, v)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    sw = unreal.load_asset(DEST + "/" + name)
    for p in ("sound_asset_compression_type", "loading_behavior", "sound_class_object"):  # same settings as the other music
        try:
            sw.set_editor_property(p, menu.get_editor_property(p))
        except Exception as exc:
            print("PCWORTH_WARN", p, exc)
    sw.set_editor_property("looping", loop)
    assert unreal.EditorAssetLibrary.save_loaded_asset(sw)
    print("PCWORTH_IMPORTED", name, sw.get_editor_property("duration"), sw.get_editor_property("looping"))
