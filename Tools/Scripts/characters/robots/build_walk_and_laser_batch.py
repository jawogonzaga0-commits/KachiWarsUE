"""Single headless-editor batch runner for:
  1. MinionRobot + GpuMonster animations & montages (including AM_GpuMonster_Laser)
  2. MinionRobot + GpuMonster ABPs
  3. NS_GpuLaserCharge + NS_GpuLaser Niagara VFX (compiled & saved)
  4. Kachi BS_Idle_Walk_Run + ABP_Kachi scale-aware locomotion fix
  5. L_KachiLocomotion test map
Run via: kw_run.ps1 py "C:/Users/My PC/Documents/Unreal Projects/KachiWarsUE/Tools/Scripts/characters/robots/build_walk_and_laser_batch.py"
"""
import os
import sys
import runpy

ROBOTS_DIR = os.path.dirname(os.path.abspath(__file__))
KACHI_WALK_DIR = os.path.abspath(os.path.join(ROBOTS_DIR, "..", "kachi", "walk"))


def run_step(script_path, args=()):
    print(f"=== KWBATCH START: {os.path.basename(script_path)} {args} ===")
    saved_argv = list(sys.argv)
    try:
        sys.argv = [script_path] + list(args)
        runpy.run_path(script_path, run_name="__main__")
    finally:
        sys.argv = saved_argv
    print(f"=== KWBATCH END: {os.path.basename(script_path)} {args} ===")


if "--skip-robots" not in sys.argv:
    run_step(os.path.join(ROBOTS_DIR, "build_robot_anims.py"), ["MinionRobot"])
    run_step(os.path.join(ROBOTS_DIR, "build_robot_anims.py"), ["GpuMonster"])
    run_step(os.path.join(ROBOTS_DIR, "build_robot_abp.py"), ["MinionRobot"])
    run_step(os.path.join(ROBOTS_DIR, "build_robot_abp.py"), ["GpuMonster"])
run_step(os.path.join(ROBOTS_DIR, "build_gpu_laser_vfx.py"))
run_step(os.path.join(KACHI_WALK_DIR, "w10_fix_kachi_locomotion.py"))
run_step(os.path.join(KACHI_WALK_DIR, "w20_locomotion_map.py"), ["nogear"])
print("=== KWBATCH ALL DONE ===")
