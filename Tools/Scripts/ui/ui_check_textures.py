# Kachi Wars UE - UI area: read-only check of the imported UI textures (size, mips, filter, power-of-two mode).
# Run:  & "<project>\Tools\kw_run.ps1" py "<project>\Tools\Scripts\ui\ui_check_textures.py"
import unreal

for path in unreal.EditorAssetLibrary.list_assets("/Game/KachiWars/UI", recursive=True, include_folder=False):
    tex = unreal.load_asset(path)
    if not isinstance(tex, unreal.Texture2D):
        continue
    mips = "?"
    try:
        mips = tex.get_editor_property("platform_data") and "pd"
    except Exception:
        pass
    try:
        mips = unreal.TextureEditorLibrary.get_num_mips(tex) if hasattr(unreal, "TextureEditorLibrary") else mips
    except Exception:
        pass
    print("KWUI TEX %s size=%dx%d mipgen=%s filter=%s pot=%s mips=%s" % (
        path.split(".")[0], tex.blueprint_get_size_x(), tex.blueprint_get_size_y(),
        tex.get_editor_property("mip_gen_settings"), tex.get_editor_property("filter"),
        tex.get_editor_property("power_of_two_mode"), mips))
