"""Hero portraits of the Godot version -> /Game/KachiWars/UI/Portraits/T_Portrait_<id>.
kw_run.ps1 py Tools/Scripts/godot_port/g16_portraits.py"""
import glob, os, unreal
P = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()); SRC = P + '../KachiWar Godo/match/icons/portraits/'; DST = '/Game/KachiWars/UI/Portraits'
at, eal = unreal.AssetToolsHelpers.get_asset_tools(), unreal.EditorAssetLibrary; n = 0
for f in sorted(glob.glob(SRC + '*.png')):
    name = 'T_Portrait_' + os.path.basename(f)[:-4]; t = unreal.AssetImportTask()
    for k, v in dict(filename=f, destination_path=DST, destination_name=name, automated=True, replace_existing=True, save=False).items(): t.set_editor_property(k, v)
    at.import_asset_tasks([t]); x = unreal.load_asset(DST + '/' + name); assert x, name
    for k, v in dict(lod_group=unreal.TextureGroup.TEXTUREGROUP_UI, compression_settings=unreal.TextureCompressionSettings.TC_EDITOR_ICON, mip_gen_settings=unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
                     filter=unreal.TextureFilter.TF_TRILINEAR, max_texture_size=512, never_stream=True, srgb=True).items(): x.set_editor_property(k, v)
    assert eal.save_asset(DST + '/' + name, False), name; n += 1
print('KWG portraits', n)
