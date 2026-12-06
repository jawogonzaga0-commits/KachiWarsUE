# Rebuilds the whole robot set (MinionRobot + GpuMonster) in the right order through the shared lock helper.
# Blender stage (only if the source GLBs or segmentation change):
#   bash "C:\Users\My PC\Documents\Kachi Wars\UnrealRig\Robots\build_all.sh"
# Usage: powershell -File build_all.ps1 [-From mesh|materials|anims|abp|perf|testmap]
param([string]$From = 'mesh')
$KW = 'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\kw_run.ps1'
# forward slashes: Unreal's -script= parsing turns a backslash-r (as in .../robots) into a carriage return
$S = (Split-Path -Parent $MyInvocation.MyCommand.Path) -replace '\\', '/'
$steps = @(
  @('mesh', 'build_robot_mesh.py', @('MinionRobot', 'GpuMonster')),
  @('materials', 'build_robot_materials.py', @('')),
  @('anims', 'build_robot_anims.py', @('MinionRobot', 'GpuMonster')),
  @('abp', 'build_robot_abp.py', @('MinionRobot', 'GpuMonster')),
  @('perf', 'build_robot_perf.py', @('MinionRobot', 'GpuMonster')),
  @('testmap', 'build_robot_testmap.py', @(''))
)
$started = $false
foreach ($st in $steps) {
  if ($st[0] -eq $From) { $started = $true }
  if (-not $started) { continue }
  foreach ($arg in $st[2]) {
    Write-Output "=== $($st[0]) $arg"
    # note: the headless editor exits 1 because of unrelated GameFeatureData log errors; check for 'KWROBOT DONE'
    if ($arg) { $out = & $KW py "$S/$($st[1])" -ScriptArgs $arg } else { $out = & $KW py "$S/$($st[1])" }
    $lines = @($out | ForEach-Object { "$_" })
    $lines | Where-Object { $_ -match 'KWROBOT|Traceback|KW_RESULT' }
    if (-not ($lines | Where-Object { $_ -match 'KWROBOT DONE' })) { Write-Output "STEP FAILED: $($st[0]) $arg"; exit 1 }
  }
}
Write-Output 'ROBOTS BUILD OK'
