<# Batch of shots for the sig_* keys with a long lock wait (same cameras as ref/shot.ps1).
  & shots.ps1 -Tag v1 -List "sig_reaper:0,3,4;sig_shogun:0,2"   #>
param([string]$Tag = 'v1', [string]$List = '', [double]$Spacing = 1600)
$proj = "C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE"
foreach ($grp in $List.Split(';')) {
  $key, $pads = $grp.Split(':')
  foreach ($pad in $pads.Split(',')) {
    $Pad = [int]$pad
    $out = Join-Path $proj "Saved\KWShots\ref_${key}_${Tag}_p${Pad}.png"
    if ($Pad -eq 0) { $cam = "0,{0},{1},-52,-90" -f ($Spacing * 2.0), ($Spacing * 2.0) }
    else {
      $r = [math]::Floor(($Pad - 1) / 3); $c = ($Pad - 1) % 3
      $cam = "{0},{1},{2},-24,-90" -f (($c - 1) * $Spacing), (($r - 1) * $Spacing + $Spacing * 0.6), ($Spacing * 0.36)
    }
    $res = & (Join-Path $proj 'Tools\kw_run.ps1') shot "/Game/KachiWars/VFX/Test/Ref/L_Ref_$key" $out -Seconds 12 -Cam $cam -LockWaitMinutes 240 *>&1 | Select-String 'KW_RESULT' | ForEach-Object { $_.Line }
    Write-Output "SHOT $key p$Pad $res $out"
  }
}
