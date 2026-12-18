<# Contact-sheet picture of one reference-study effect (nine moments in one game launch).
  & shot.ps1 -Key blizzard [-Tag v1] [-Spacing 1600] [-Pad 0]   Pad 1-9 = close, low-angle view of that pad. #>
param([Parameter(Mandatory=$true)][string]$Key, [string]$Tag = 'v', [double]$Spacing = 1600, [int]$Pad = 0)
$proj = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot)))
$out = Join-Path $proj "Saved\KWShots\ref_${Key}_${Tag}_p${Pad}.png"
if ($Pad -eq 0) { $cam = "0,{0},{1},-52,-90" -f ($Spacing * 2.0), ($Spacing * 2.0) }
else {
  $r = [math]::Floor(($Pad - 1) / 3); $c = ($Pad - 1) % 3
  $cam = "{0},{1},{2},-24,-90" -f (($c - 1) * $Spacing), (($r - 1) * $Spacing + $Spacing * 0.6), ($Spacing * 0.36)
}
& (Join-Path $proj 'Tools\kw_run.ps1') shot "/Game/KachiWars/VFX/Test/Ref/L_Ref_$Key" $out -Seconds 12 -Cam $cam
Write-Output "PNG $out"
