# Runs all v1.3.20 asset imports (Titan/Brutus 3D gear, 8 melee anims/montages, 4 Niagara VFX,
# 16 Support/Tank item icons, 12 hero skill icons, 12-hero Portrait Studio level) in ONE UE Editor boot.
import os
import sys
import runpy
import unreal

PROJ = os.path.normpath(unreal.Paths.project_dir())

STEPS = [
    ("1/6 GEAR IMPORT (titan, brutus)",
     os.path.join(PROJ, "Tools", "Scripts", "characters", "kachi", "gear", "g10_import_gear.py"),
     ["materials", "meshes", "table", "titan", "brutus"]),
    ("2/6 MELEE ANIM & MONTAGE IMPORT (titan, brutus)",
     os.path.join(PROJ, "Tools", "Scripts", "characters", "kachi", "k62_build_str_melee_anims.py"),
     []),
    ("3/6 NIAGARA VFX BUILD (4 STR melee VFX)",
     os.path.join(PROJ, "Tools", "Scripts", "vfx", "build_systems.py"),
     ["NS_TitanSeismicSlam", "NS_TitanPistonRush", "NS_BrutusCrimsonCleave", "NS_BrutusBloodWhirlwind"]),
    ("4/6 SUPPORT & TANK ITEM ICONS (16)",
     os.path.join(PROJ, "Tools", "Scripts", "ui", "import_support_tank_icons.py"),
     []),
    ("5/6 HERO SKILL ICONS (titan, brutus)",
     os.path.join(PROJ, "Tools", "Scripts", "ui_icons", "import_hero_skill_icons.py"),
     ["titan", "brutus"]),
    ("6/6 PORTRAIT STUDIO (12 HEROES)",
     os.path.join(PROJ, "Tools", "Scripts", "ui", "build_portrait_studio.py"),
     []),
]

for label, script_path, args in STEPS:
    print(f"=== {label} ===", flush=True)
    assert os.path.isfile(script_path), f"Missing script: {script_path}"
    saved_argv = list(sys.argv)
    saved_path = list(sys.path)
    try:
        sys.argv = [script_path] + args
        d = os.path.dirname(script_path)
        if d not in sys.path:
            sys.path.insert(0, d)
        runpy.run_path(script_path, run_name="__main__")
    finally:
        sys.argv = saved_argv
        sys.path[:] = saved_path

print("=== KW_V1320_BUNDLE_ALL_OK ===", flush=True)
