# Kachi Wars UE - UI area: verification screenshots of the HUD (all through kw_run.ps1).
# Usage: & "<project>\Tools\Scripts\ui\ui_shots.ps1" [-Tag v1] [-Names match,early,shop,scoreboard,1440,end,endshow,dead,boss] [-Map /Game/...]
# Output: Saved\KWShots\ui_<Tag>_<name>.png  (Read them; the HUD has to look right, not just compile)
param(
  [string]$Tag = 'v1',
  [string[]]$Names = @('match', 'shop', 'scoreboard', '1440', 'end'),
  [string]$Map = '/Game/KachiWars/Maps/L_Arena'
)
$Project = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$Run = Join-Path $Project 'Tools\kw_run.ps1'
$Shots = Join-Path $Project 'Saved\KWShots'
$Auto = '-KWAutoPlay -KWTimeScale=2'

$cases = @{
  'match'      = @{ Seconds = 60;  Res = '1600x900';  Args = "$Auto -KWCamZoom=22" }
  'early'      = @{ Seconds = 12;  Res = '1600x900';  Args = "$Auto" }
  'shop'       = @{ Seconds = 10;  Res = '1600x900';  Args = "$Auto -KWUIShow=shop" }
  'scoreboard' = @{ Seconds = 90;  Res = '1600x900';  Args = "$Auto -KWUIShow=scoreboard" }
  '1440'       = @{ Seconds = 75;  Res = '2560x1440'; Args = "$Auto" }
  'end'        = @{ Seconds = 160; Res = '1600x900';  Args = "$Auto -KWKillLimit=4" }
  'endshow'    = @{ Seconds = 30;  Res = '1600x900';  Args = "$Auto -KWUIShow=end" }
  'dead'       = @{ Seconds = 30;  Res = '1600x900';  Args = "$Auto -KWUIShow=dead" }
  'boss'       = @{ Seconds = 40;  Res = '1600x900';  Args = "$Auto -KWUIShow=boss"; Cam = '0,1500,2400,-50,90' }
}
foreach ($n in $Names) {
  $c = $cases[$n]
  if (-not $c) { Write-Output "unknown shot '$n'"; continue }
  $out = Join-Path $Shots "ui_${Tag}_$n.png"
  if ($c.Cam) {
    & $Run shot $Map $out -Seconds $c.Seconds -Res $c.Res -Cam $c.Cam -GameArgs $c.Args | Select-Object -Last 2
  } else {
    & $Run shot $Map $out -Seconds $c.Seconds -Res $c.Res -GameArgs $c.Args | Select-Object -Last 2
  }
}
