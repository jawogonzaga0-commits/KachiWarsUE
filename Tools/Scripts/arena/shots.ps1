# Arena verification screenshots through the shared lock helper.
# Gameplay-like camera: focus F (three.js metres x,z), zoom Zm -> camera at F + (0, 0.70*Zm, 0.94*Zm) (spec engine.js),
# i.e. pitch -53.3 deg looking north (-Y). The shot camera has a 90 deg horizontal FOV (game uses 45 deg vertical),
# so zoom values here are ~0.74x the in-game zoom for the same framing.
# Usage: & shots.ps1 [-Names centre,red,...] [-Seconds 14] [-Tag v1]
# -Clean: run with the engine's plain GameModeBase (no match / heroes / VFX) to judge the environment alone.
param([string[]]$Names = @(), [double]$Seconds = 14, [string]$Tag = 'v1', [string]$Res = '1600x900', [switch]$Clean)
$kw = 'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\kw_run.ps1'
$outDir = 'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Saved\KWShots'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
function Cam([double]$fx, [double]$fz, [double]$zoom) {
  $x = $fx * 100; $y = ($fz + 0.70 * $zoom) * 100; $z = 0.94 * $zoom * 100
  return ('{0},{1},{2},-53.3,-90' -f $x, $y, $z)
}
$shots = [ordered]@{
  'centre'   = (Cam 0 0 17)
  'red'      = (Cam -41 0 17)
  'blue'     = (Cam 41 0 17)
  'campnw'   = (Cam -22 -20 16)
  'bossn'    = (Cam 0 -30 16)
  'gate_n'   = '600,-2200,950,-24,-90'
  'corner'   = (Cam -44 -28 16)
  'overview' = '0,9000,8200,-44,-90'
  'low'      = '-2600,1800,900,-18,-35'
}
foreach ($k in $shots.Keys) {
  if ($Names.Count -gt 0 -and -not ($Names -contains $k)) { continue }
  $out = Join-Path $outDir ("arena_{0}_{1}.png" -f $Tag, $k)
  $map = if ($Clean) { '/Game/KachiWars/Maps/L_Arena?game=/Script/Engine.GameModeBase' } else { '/Game/KachiWars/Maps/L_Arena' }
  $r = & $kw shot $map $out -Seconds $Seconds -Cam $shots[$k] -Res $Res
  $r | Select-String 'KW_RESULT|Error:|Fatal' | Select-Object -Last 4 | ForEach-Object { "[$k] " + $_.Line }
}
