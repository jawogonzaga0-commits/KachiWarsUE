<#
Kachi Wars VFX — screenshot the VFX test map in groups (through kw_run.ps1).
  & shots.ps1 [-Groups "r0a,r1b"] [-Seconds 6] [-Tag iter1] [-Dist near|far]
Pads: column c -> X = c*1600, row r -> Y = r*2080 (see build_testmap.py). Camera looks -Y (yaw -90), pitch -55.
#>
param([string]$Groups = 'all', [double]$Seconds = 6, [string]$Tag = 'v', [string]$Dist = 'near')
$proj = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$run = Join-Path $proj 'Tools\kw_run.ps1'
$out = Join-Path $proj 'Saved\KWShots'
# group -> (row, firstCol, lastCol)
$all = [ordered]@{
  r0a = @(0, 0, 2); r0b = @(0, 3, 6)
  r1a = @(1, 0, 2); r1b = @(1, 3, 6)
  r2a = @(2, 0, 2); r2b = @(2, 3, 6)
  r3a = @(3, 0, 2); r3b = @(3, 3, 4)
}
$sel = if ($Groups -eq 'all') { $all.Keys } else { $Groups.Split(',') }
foreach ($g in $sel) {
  $row, $c0, $c1 = $all[$g]
  $cx = ($c0 + $c1) / 2.0 * 1600
  $ry = $row * 2080
  $n = $c1 - $c0 + 1
  if ($Dist -eq 'far') { $back = 2200; $h = 2600 } else { $back = 900 + 300 * $n; $h = 1200 + 380 * $n }
  $cam = "{0},{1},{2},-55,-90" -f $cx, ($ry + $back), $h
  $png = Join-Path $out ("vfx_{0}_{1}_{2}s.png" -f $Tag, $g, $Seconds)
  & $run shot /Game/KachiWars/VFX/Test/L_VFXTest $png -Seconds $Seconds -Cam $cam | Select-Object -Last 1
}
