# Kachi Wars UE - UI area: non-destructive sampling settings for UI textures that are imported by other scripts
# (the owner's skill icons, Tools\Scripts\ui_icons\import_skill_icons.py). The HUD draws the 256 px icons at ~40-85 px,
# so they need a mip chain + trilinear filtering (the UI texture group has no mips by default -> shimmering).
# Re-runnable; touches only /Game/KachiWars/UI/SkillIcons. Run after (re)importing the icons:
#   & "<project>\Tools\kw_run.ps1" py "<project>\Tools\Scripts\ui\ui_texture_settings.py"
import unreal

eal = unreal.EditorAssetLibrary
n = 0
for path in eal.list_assets("/Game/KachiWars/UI/SkillIcons", recursive=True, include_folder=False):
    tex = unreal.load_asset(path)
    if not isinstance(tex, unreal.Texture2D):
        continue
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
    tex.set_editor_property("never_stream", True)
    eal.save_loaded_asset(tex)
    n += 1
print("KWUI icon settings applied to %d textures" % n)
