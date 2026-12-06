# Regenerates the whole arena area in order (each step goes through Tools\kw_run.ps1 and its project lock).
#   -Blender   also re-run the Blender prep of the web build's perimeter GLBs (only needed if they change)
#   -Shots     take the verification screenshot set afterwards (Saved\KWShots\arena_<Tag>_*.png)
param([switch]$Blender, [switch]$Shots, [string]$Tag = 'rebuild')
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
if ($Blender) {
  & 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' -b --factory-startup --python-exit-code 1 -P (Join-Path $here 'blender_prep_models.py') |
    Select-String 'PREP|Error'
}
foreach ($s in 'a01_import_assets.py', 'a02_materials.py', 'a03_meshes.py', 'a04_build_level.py', 'a05_validate.py') {
  Write-Output "=== $s"
  & (Join-Path $here 'run_py.ps1') $s | Select-String 'WARN|ERROR|Error:|DONE|CHECK FAIL|SUMMARY'
}
if ($Shots) { & (Join-Path $here 'shots.ps1') -Tag $Tag }
