"""Import the captured 512x512 3D-model Kachi class portraits into /Game/KachiWars/UI/Portraits/T_Portrait_<cid>.
Run: kw_run.ps1 py Tools/Scripts/ui/import_class_portraits.py
"""
import os
import sys
import unreal

SRC_DIR = r"C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\Assets\Portraits"
DEST_DIR = "/Game/KachiWars/UI/Portraits"
CLASSES = ["kachi", "ryuji", "aegis", "seraphina", "vex", "nova", "kage", "freya", "ignis", "volt", "titan", "brutus",
           "reaper", "vanguard", "havoc", "azure", "shogun", "sylvan", "glacia", "nightshade", "tigra", "maverick", "pulsar", "stella", "ember", "jade", "raven"]
CLASSES = [a for a in sys.argv[1:] if a in CLASSES] or CLASSES      # -ScriptArgs "reaper jade" imports only those

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

ok = 0
for cid in CLASSES:
    src = os.path.join(SRC_DIR, f"portrait_{cid}.png")
    if not os.path.exists(src):
        print(f"KWPORTRAIT MISSING {src}")
        continue
    name = f"T_Portrait_{cid}"
    path = f"{DEST_DIR}/{name}"
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = DEST_DIR
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    tools.import_asset_tasks([task])

    tex = unreal.load_asset(path)
    if not tex:
        print(f"KWPORTRAIT FAIL load {path}")
        continue
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
    pot = getattr(unreal.TexturePowerOfTwoSetting, "NONE", None)
    if pot is not None:
        tex.set_editor_property("power_of_two_mode", pot)
    tex.set_editor_property("max_texture_size", 512)
    tex.set_editor_property("never_stream", True)
    tex.set_editor_property("srgb", True)
    if not eal.save_asset(path, False):
        print(f"KWPORTRAIT FAIL save {path} (open in a running game or editor? close it and run again)")
        continue
    print(f"KWPORTRAIT imported {path} ({tex.blueprint_get_size_x()}x{tex.blueprint_get_size_y()})")
    ok += 1

print(f"KWPORTRAIT DONE imported {ok}/{len(CLASSES)} class 3D portraits")
