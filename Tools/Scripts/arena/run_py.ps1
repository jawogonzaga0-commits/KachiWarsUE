# Runs one arena Python step through the shared lock helper and prints only the relevant lines.
# Usage: & run_py.ps1 <script.py> [-ScriptArgs "..."]
param([Parameter(Mandatory=$true, Position=0)][string]$Script, [string]$ScriptArgs = '')
$kw = 'C:\Users\My PC\Documents\Unreal Projects\KachiWarsUE\Tools\kw_run.ps1'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not [System.IO.Path]::IsPathRooted($Script)) { $Script = Join-Path $here $Script }
$out = if ($ScriptArgs) { & $kw py $Script -ScriptArgs $ScriptArgs } else { & $kw py $Script }
$log = ($out | Select-String 'KW_RESULT').Line -replace '^.*\(log (.*)\)$', '$1'
if ($log -and (Test-Path $log)) {
  Select-String -Path $log -Pattern 'KWARENA|Traceback|Error:|error:|Exception|script executed' |
    Where-Object { $_.Line -notmatch 'GameFeatureData|aqProf|Vtune|WinPix' } |
    ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]LogPython: ', '' }
}
$out | Select-String 'KW_RESULT|waiting'
