<# Like ref/shot.ps1 but waits up to 240 min for the lock and has a game-camera view.
  -View sheet (pad 0 contact sheet) | close (low close view of -Pad) | game (25 m, 55 deg down, on -Pad) #>
param([Parameter(Mandatory=$true)][string]$Key, [string]$Tag = 'v', [double]$Spacing = 1600, [int]$Pad = 0, [string]$View = 'sheet')
$proj = 'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE'
$out = Join-Path $proj "Saved\KWShots\ref_${Key}_${Tag}_${View}${Pad}.png"
$r = [math]::Floor(([math]::Max($Pad,1) - 1) / 3); $c = ([math]::Max($Pad,1) - 1) % 3
$px = ($c - 1) * $Spacing; $py = ($r - 1) * $Spacing
if ($View -eq 'sheet') { $cam = "0,{0},{1},-52,-90" -f ($Spacing * 2.0), ($Spacing * 2.0) }
elseif ($View -eq 'game') { $cam = "{0},{1},{2},-55,-90" -f $px, ($py + 1430), 2050 }
else { $cam = "{0},{1},{2},-24,-90" -f $px, ($py + $Spacing * 0.6), ($Spacing * 0.36) }
& (Join-Path $proj 'Tools\kw_run.ps1') shot "/Game/KachiWars/VFX/Test/Ref/L_Ref_$Key" $out -Seconds 12 -Cam $cam -LockWaitMinutes 240
Write-Output "PNG $out"
