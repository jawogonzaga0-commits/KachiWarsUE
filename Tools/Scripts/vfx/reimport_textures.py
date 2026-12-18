"""Re-import regenerated PNGs over existing VFX textures, keeping each texture's settings (sRGB, LOD group, addressing,
compression). Every material that samples them updates without rebuilding effects.
kw_run.ps1 py <this file> -ScriptArgs "<png path>=<asset path> ..."   (paths with forward slashes, no spaces in the arg list;
use | for spaces in the png path)."""
import sys
import unreal

PROPS = ("srgb", "lod_group", "address_x", "address_y", "compression_settings", "mip_gen_settings")
ok = 0
for pair in sys.argv[1:]:
    if "=" not in pair:
        continue
    png, dest = pair.split("=", 1)
    png = png.replace("|", " ")
    old = unreal.load_asset(dest)
    keep = {p: old.get_editor_property(p) for p in PROPS} if old else {}
    folder, name = dest.rsplit("/", 1)
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", png)
    t.set_editor_property("destination_path", folder)
    t.set_editor_property("destination_name", name)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    tex = unreal.load_asset(dest)
    if not tex:
        print("[kwreimport] FAILED", dest)
        continue
    for p, v in keep.items():
        tex.set_editor_property(p, v)
    unreal.EditorAssetLibrary.save_asset(dest)
    ok += 1
    print("[kwreimport] ok", dest, tex.blueprint_get_size_x(), "kept" if keep else "new")
print("[kwreimport] done", ok)
