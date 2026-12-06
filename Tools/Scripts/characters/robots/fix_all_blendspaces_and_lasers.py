"""Single headless session:
1. Rebuild & ResampleData() on ALL 3 locomotion BlendSpaces (Kachi, MinionRobot, GpuMonster) so their
   BlendSpaceData triangulation / 1D segment tables are freshly baked and valid.
2. Recompile & save NS_GpuLaserCharge and NS_GpuLaser cleanly with compiled scripts.
"""
import os
import sys
import runpy
import unreal

SCRIPTS = os.path.dirname(os.path.abspath(__file__))
EAL = unreal.EditorAssetLibrary

# 1. Rebuild & resample Kachi BS_Idle_Walk_Run + verify ABP_Kachi
print("=== STEP 1: Kachi locomotion BlendSpace + ResampleData ===")
kachi_walk = os.path.normpath(os.path.join(SCRIPTS, "..", "kachi", "walk", "w10_fix_kachi_locomotion.py"))
sys.argv = [kachi_walk]
runpy.run_path(kachi_walk, run_name="__main__")

# 2. ResampleData on MinionRobot & GpuMonster 1D locomotion BlendSpaces
print("=== STEP 2: Robot locomotion BlendSpaces ResampleData ===")
for bs_path in (
    "/Game/KachiWars/Characters/Kachi/Anims/Retargeted/BS_Idle_Walk_Run",
    "/Game/KachiWars/Characters/MinionRobot/Anims/BS_MinionRobot_Locomotion",
    "/Game/KachiWars/Characters/GpuMonster/Anims/BS_GpuMonster_Locomotion",
):
    bs = unreal.load_asset(bs_path)
    if not bs:
        print("ERROR missing blendspace:", bs_path)
        continue
    info = unreal.KWKachiAnimLibrary.resample_blend_space(bs)
    ok = EAL.save_asset(bs_path)
    print(f"KW_RESAMPLE {bs_path} -> {info} saved={ok}")

# 3. Finish Three.js 10-class gear import + DT_KachiClassGear if missing
dt_path = "/Game/KachiWars/Characters/Kachi/Gear/DT_KachiClassGear"
if not EAL.does_asset_exist(dt_path):
    print("=== STEP 3: Finish 10-class Three.js gear import + DT_KachiClassGear ===")
    g10 = os.path.normpath(os.path.join(SCRIPTS, "..", "kachi", "gear", "g10_import_gear.py"))
    if os.path.exists(g10):
        sys.argv = [g10, "meshes", "table"]
        runpy.run_path(g10, run_name="__main__")
    g20 = os.path.normpath(os.path.join(SCRIPTS, "..", "kachi", "gear", "g20_classes_map.py"))
    if os.path.exists(g20) and EAL.does_asset_exist(dt_path):
        sys.argv = [g20]
        runpy.run_path(g20, run_name="__main__")
else:
    print("=== STEP 3: DT_KachiClassGear already exists, skipping gear import ===")

# 4. Compile & resave GPU laser Niagara systems using save_compiled.py
print("=== STEP 4: Save compiled GPU laser Niagara systems ===")
save_comp = os.path.normpath(os.path.join(SCRIPTS, "..", "..", "vfx", "save_compiled.py"))
if os.path.exists(save_comp):
    sys.argv = [save_comp, "NS_GpuLaserCharge", "NS_GpuLaser"]
    runpy.run_path(save_comp, run_name="__main__")
else:
    print("WARNING missing save_compiled.py:", save_comp)

print("=== ALL BLENDSPACE + GEAR + LASER FIXES DONE ===")
