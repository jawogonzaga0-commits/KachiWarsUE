"""Skybridge ARAM step 1: import all 8 seamless 1024x1024 PBR + VFX textures into UE.

Destination:
  /Game/KachiWars/ArenaSkybridge/Textures/

Re-runnable: replaces existing assets cleanly and verifies dimensions + compression/sRGB/wrap settings.

Run via PowerShell:
  & "C:\\Users\\My PC\\Documents\\Unreal Projects\\KachiWarsUE\\Tools\\kw_run.ps1" py ^
    "C:\\Users\\My PC\\Documents\\Unreal Projects\\KachiWarsUE\\Tools\\Scripts\\arenaskybridge\\s01_import_textures.py"
"""
import os
import sys
import unreal

HERE = (
    os.path.dirname(os.path.abspath(__file__))
    if "__file__" in globals()
    else r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Scripts\arenaskybridge"
)
SRC_DIR = os.path.abspath(os.path.join(HERE, "..", "..", "Assets", "SkybridgeTextures"))
DEST_DIR = "/Game/KachiWars/ArenaSkybridge/Textures"

# (filename, asset_name, kind: 'D' | 'N' | 'R' | 'A')
SKY_TEXTURES = [
    ("T_KW_SkyDeck_D.png", "T_KW_SkyDeck_D", "D"),
    ("T_KW_SkyDeck_N.png", "T_KW_SkyDeck_N", "N"),
    ("T_KW_SkyDeck_R.png", "T_KW_SkyDeck_R", "R"),
    ("T_KW_SkyHull_D.png", "T_KW_SkyHull_D", "D"),
    ("T_KW_SkyHull_N.png", "T_KW_SkyHull_N", "N"),
    ("T_KW_SkyHull_R.png", "T_KW_SkyHull_R", "R"),
    ("T_KW_SkyWaterfall_A.png", "T_KW_SkyWaterfall_A", "A"),
    ("T_KW_SkyCloud_A.png", "T_KW_SkyCloud_A", "A"),
]

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(*args):
    print("KWSKY_TEX", *args)


def ensure_dir(path):
    if not eal.does_directory_exist(path):
        eal.make_directory(path)


def import_png(src_file, dest_path, dest_name):
    task = unreal.AssetImportTask()
    task.filename = src_file
    task.destination_path = dest_path
    task.destination_name = dest_name
    task.replace_existing = True
    task.automated = True
    task.save = True
    asset_tools.import_asset_tasks([task])
    return list(task.imported_object_paths or [])


def main():
    ensure_dir("/Game/KachiWars/ArenaSkybridge")
    ensure_dir(DEST_DIR)

    ok_count = 0
    for fname, aname, kind in SKY_TEXTURES:
        src = os.path.join(SRC_DIR, fname)
        if not os.path.exists(src):
            raise RuntimeError(f"Missing Skybridge texture PNG: {src} (run s00_gen_textures.py first)")

        paths = import_png(src, DEST_DIR, aname)
        log("imported", fname, "->", paths)

        tpath = f"{DEST_DIR}/{aname}"
        tex = unreal.load_asset(tpath)
        if tex is None:
            raise RuntimeError(f"Texture failed to load after import: {tpath}")

        if kind == "D":
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
            tex.set_editor_property("srgb", True)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        elif kind == "N":
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("flip_green_channel", False)  # DirectX tangent-space Y-down
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        elif kind in ("R", "A"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
        else:
            raise ValueError(f"Unknown texture kind: {kind}")

        tex.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP)
        tex.set_editor_property("address_y", unreal.TextureAddress.TA_WRAP)

        saved = eal.save_asset(tpath, only_if_is_dirty=False)
        if not saved:
            raise RuntimeError(f"Failed to save texture asset: {tpath}")

        sx = tex.blueprint_get_size_x()
        sy = tex.blueprint_get_size_y()
        if sx != 1024 or sy != 1024:
            raise RuntimeError(f"Unexpected dimensions for {tpath}: {sx}x{sy} (expected 1024x1024)")

        log(
            "VERIFIED",
            tpath,
            f"{sx}x{sy}",
            "comp=", tex.get_editor_property("compression_settings"),
            "srgb=", tex.get_editor_property("srgb"),
            "flipG=", tex.get_editor_property("flip_green_channel"),
            "addr=", tex.get_editor_property("address_x"), tex.get_editor_property("address_y"),
            "lod=", tex.get_editor_property("lod_group"),
        )
        ok_count += 1

    has_lin_gray = hasattr(unreal.MaterialSamplerType, "SAMPLERTYPE_LINEAR_GRAYSCALE")
    log(
        "SAMPLERS",
        "D=SAMPLERTYPE_COLOR",
        "N=SAMPLERTYPE_NORMAL",
        f"R/A={'SAMPLERTYPE_LINEAR_GRAYSCALE' if has_lin_gray else 'MISSING_LINEAR_GRAYSCALE'}",
    )
    log(f"SKYBRIDGE_IMPORT_COMPLETE {ok_count}/{len(SKY_TEXTURES)}")


if __name__ == "__main__":
    main()
