# Kachi Wars UE - Import the per-hero active skill icons (27 heroes x 6 active slots Q/W/E/D/R/F)
# into /Game/KachiWars/UI/SkillIcons/HeroSkills/T_Skill_<classId>_<slot>.
# Re-runnable / idempotent.
# Pass class ids as script args to import only those heroes: -ScriptArgs "reaper jade"
# Run: & "<project>\Tools\kw_run.ps1" py "<project>\Tools\Scripts\ui_icons\import_hero_skill_icons.py"
import os
import sys
import unreal

SRC_DIR = os.path.normpath(os.path.join(unreal.Paths.project_dir(), "SourceArt", "SkillIcons", "HeroSkills"))
DEST_DIR = "/Game/KachiWars/UI/SkillIcons/HeroSkills"

ALL_CLASS_IDS = [
    "kachi",
    "ryuji",
    "aegis",
    "seraphina",
    "vex",
    "nova",
    "kage",
    "freya",
    "ignis",
    "volt",
    "titan",
    "brutus",
    # 2026-12: painted by ui_icons/new_heroes/build_icons.py
    "reaper", "vanguard", "havoc", "azure", "shogun", "sylvan", "glacia", "nightshade", "tigra",
    "maverick", "pulsar", "stella", "ember", "jade", "raven",
]
args = [a for a in sys.argv[1:] if a in ALL_CLASS_IDS]
CLASS_IDS = args or ALL_CLASS_IDS

SLOTS = ["q", "w", "e", "d", "r", "f"]

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_one(class_id, slot):
    asset_name = f"T_Skill_{class_id}_{slot}"
    src_file = os.path.join(SRC_DIR, f"{asset_name}.png")
    if not os.path.exists(src_file):
        print(f"KWUI MISSING {src_file}")
        return False
    asset_path = f"{DEST_DIR}/{asset_name}"
    if eal.does_asset_exist(asset_path):
        eal.delete_asset(asset_path)
    task = unreal.AssetImportTask()
    task.filename = src_file
    task.destination_path = DEST_DIR
    task.destination_name = asset_name
    task.automated = True
    task.replace_existing = True
    task.save = False
    tools.import_asset_tasks([task])
    tex = unreal.load_asset(asset_path)
    if not tex:
        print(f"KWUI FAIL import {src_file}")
        return False
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
    pot = getattr(unreal.TexturePowerOfTwoSetting, "STRETCH_TO_SQUARE_POWER_OF_TWO", None)
    if pot is not None:
        tex.set_editor_property("power_of_two_mode", pot)
    tex.set_editor_property("max_texture_size", 256)
    tex.set_editor_property("never_stream", True)
    tex.set_editor_property("srgb", True)
    eal.save_asset(asset_path)
    print(f"KWUI imported {asset_path} ({tex.blueprint_get_size_x()}x{tex.blueprint_get_size_y()})")
    return True


total = len(CLASS_IDS) * len(SLOTS)
ok = 0
for class_id in CLASS_IDS:
    for slot in SLOTS:
        ok += 1 if import_one(class_id, slot) else 0
print(f"KWUI DONE hero skill icons ok={ok}/{total}")
