<#
Gameplay content-layer verification: runs an unattended autoplay match through kw_run.ps1 and summarises the
objective log lines (camps, boss, runes, shop, teleports, kills).

  & "<project>\Tools\Scripts\gameplay\content_check.ps1" -Name content_long -Seconds 420 [-Map /Game/KachiWars/Maps/L_Arena]
     [-Cam "X,Y,Z,Pitch,Yaw"] [-Extra "-KWCamZoom=16"] [-KillLimit 300]
Screenshot -> Saved\KWShots\gameplay_<Name>.png ; summary printed (full log path in the KW_RESULT line).
#>
param(
  [string]$Name = 'content_check',
  [double]$Seconds = 300,
  [string]$Map = '/Game/KachiWars/Maps/L_Arena',
  [string]$Cam = '',
  [string]$Extra = '',
  [int]$KillLimit = 300,
  [string]$TimeScale = '2'
)
$Project = 'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE'
$Out = Join-Path $Project "Saved\KWShots\gameplay_$Name.png"
$GameArgs = "-KWAutoPlay -KWTimeScale=$TimeScale -KWKillLimit=$KillLimit $Extra".Trim()
$named = @{ Seconds = $Seconds; GameArgs = $GameArgs }
if ($Cam -ne '') { $named['Cam'] = $Cam }
$res = & (Join-Path $Project 'Tools\kw_run.ps1') 'shot' $Map $Out @named 2>&1
$last = ($res | Select-String 'KW_RESULT' | Select-Object -Last 1).Line
Write-Output $last
if ($last -match 'log (.+?)\)?$') {
  $log = $Matches[1].Trim(' )')
  if (Test-Path $log) {
    $lines = Get-Content $log
    foreach ($tag in 'KWShop: .* bought','KWShop: .* used','KWCamp: .* cleared','KWCamp: escalation','KWBoss:','KWRune:','KWTeleport:','KWKill:') {
      $m = $lines | Select-String $tag
      Write-Output ("{0,-28} {1}" -f $tag, $m.Count)
    }
    $lines | Select-String 'KWBoss:|KWRune: .*picked|KWTeleport:' | Select-Object -First 12 | ForEach-Object { $_.Line -replace '^.*?LogKachiWars: (Display: )?','  ' }
    $lines | Select-String 'KWShop: .* bought' | Select-Object -First 8 | ForEach-Object { $_.Line -replace '^.*?LogKachiWars: (Display: )?','  ' }
    $lines | Select-String 'KWMatch: t=|KWObjectives:|KWHeroes:|KWMatch: END' | Select-Object -Last 6 | ForEach-Object { $_.Line -replace '^.*?LogKachiWars: (Display: )?','  ' }
    $lines | Select-String 'Error:|Assertion|Fatal|Ensure' | Where-Object { $_.Line -notmatch 'GameFeature|init_unreal|Toolset' } | Select-Object -First 8 | ForEach-Object { '  ERR ' + $_.Line }
  }
}
