# Skybridge ARAM verification screenshots through the shared lock helper.
# Usage: & shots_skybridge.ps1 [-Names iso_ref,centre,red_base,blue_base,overview] [-Seconds 6] [-Tag v1] [-Clean]
param([string[]]$Names = @(), [double]$Seconds = 6, [string]$Tag = 'v1', [string]$Res = '1600x900', [switch]$Clean)
$kw = 'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\kw_run.ps1'
$outDir = 'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Saved\KWShots'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$shots = [ordered]@{
  'iso_ref'   = '6200,-4800,3600,-29,138'
  'overview'  = '0,6500,5600,-42,-90'
  'centre'    = '0,1700,2200,-52,-90'
  'red_base'  = '-5200,1700,2100,-50,-90'
  'blue_base' = '5200,1700,2100,-50,-90'
}
foreach ($k in $shots.Keys) {
  if ($Names.Count -gt 0 -and -not ($Names -contains $k)) { continue }
  $out = Join-Path $outDir ("arena_sky_{0}_{1}.png" -f $Tag, $k)
  $map = if ($Clean) { '/Game/KachiWars/Maps/L_Arena_Skybridge?game=/Script/Engine.GameModeBase' } else { '/Game/KachiWars/Maps/L_Arena_Skybridge' }
  $r = & $kw shot $map $out -Seconds $Seconds -Cam $shots[$k] -Res $Res
  $r | Select-String 'KW_RESULT|Error:|Fatal' | Select-Object -Last 4 | ForEach-Object { "[$k] " + $_.Line }
}
