<#
Kachi Wars UE — serialized access to the project.

Several agents work on this project at once. Anything that loads the project (headless
editor, game) or compiles it MUST go through this script, which holds a project-wide lock
(Saved\kw.lock, created atomically) so builds never collide with a running process that
has the game DLL loaded.

Usage (PowerShell):
  & "<project>\Tools\kw_run.ps1" build [-BuildArgs "-NoUBA"]   ("-NoUBA -MaxParallelActions=3": many compilers at once thrash a slow disk)
  & "<project>\Tools\kw_run.ps1" py   <absolute path to script.py> [-ScriptArgs "a b c"]
  & "<project>\Tools\kw_run.ps1" shot <map e.g. /Game/KachiWars/Maps/L_Arena> <absolute out.png> [-Seconds 8] [-Cam "X,Y,Z,Pitch,Yaw"] [-Res 1600x900] [-GameArgs "-KWAutoPlay -KWTimeScale=2"]

Output: the tail of the log and "KW_RESULT: OK|FAIL <detail>". Full logs go to Saved\KWLogs\.
Python scripts run inside the editor (unreal module), with no window and no rendering (-NullRHI);
print() lines appear in the log as "LogPython: ...". Save assets explicitly (unreal.EditorAssetLibrary.save_asset).
#>
param(
  [Parameter(Mandatory=$true, Position=0)][ValidateSet('build','py','shot')][string]$Mode,
  [Parameter(Position=1)][string]$Target,
  [Parameter(Position=2)][string]$Out,
  [string]$ScriptArgs = '',
  [double]$Seconds = 8,
  [string]$Cam = '',
  [string]$Res = '1600x900',
  [string]$GameArgs = '',
  [string]$BuildArgs = '',
  [int]$LockWaitMinutes = 30,
  [switch]$AllowRender
)
$ErrorActionPreference = 'Stop'
$Project = Split-Path -Parent $PSScriptRoot
$UProject = Join-Path $Project 'KachiWarsUE.uproject'
$EngineCandidates = @(
  'C:\Users\My PC\Epic Games\UE_5.9\Engine',
  'C:\Program Files\Epic Games\UE_5.9\Engine',
  'C:\Program Files\Epic Games\UE_5.8\Engine'
)
$Engine = $EngineCandidates | Where-Object { Test-Path (Join-Path $_ 'Binaries\Win64\UnrealEditor-Cmd.exe') } | Select-Object -First 1
if (-not $Engine) { throw "Could not find Unreal Engine installation (checked UE_5.9 / UE_5.8)." }
$Lock = Join-Path $Project 'Saved\kw.lock'
$LogDir = Join-Path $Project 'Saved\KWLogs'
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null
$Stamp = Get-Date -Format 'yyyyMMdd_HHmmss_fff'
$Log = Join-Path $LogDir "$Mode`_$Stamp.log"

# ---- acquire lock (mkdir is atomic) ----
$deadline = (Get-Date).AddMinutes($LockWaitMinutes)
$announced = $false
while ($true) {
  try { New-Item -ItemType Directory -Path $Lock -ErrorAction Stop | Out-Null; break }
  catch {
    # break stale locks (holder died) after 45 minutes
    $age = (Get-Date) - (Get-Item $Lock -ErrorAction SilentlyContinue).CreationTime
    if ($age -and $age.TotalMinutes -gt 45) { Remove-Item $Lock -Force -Recurse -ErrorAction SilentlyContinue; continue }
    if (-not $announced) { Write-Output "waiting for project lock held by: $(Get-Content (Join-Path $Lock 'owner.txt') -ErrorAction SilentlyContinue)"; $announced = $true }
    if ((Get-Date) -gt $deadline) { Write-Output "KW_RESULT: FAIL lock wait timed out"; exit 3 }
    Start-Sleep -Seconds 5
  }
}
Set-Content -Path (Join-Path $Lock 'owner.txt') -Value "$Mode $Target pid=$PID since $(Get-Date -Format s)"

$code = 1
try {
  switch ($Mode) {
    'build' {
      $ubt = Join-Path $Engine 'Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe'
      & $ubt KachiWarsEditor Win64 Development "-Project=$UProject" -WaitMutex @($BuildArgs -split '\s+' | Where-Object { $_ }) *> $Log
      $code = $LASTEXITCODE
      Select-String -Path $Log -Pattern 'error C\d+|error LNK|: error|Result:' | Select-Object -First 40 | ForEach-Object { $_.Line }
    }
    'py' {
      if (-not (Test-Path $Target)) { throw "script not found: $Target" }
      $cmd = Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
      $scriptArg = if ($ScriptArgs) { "-script=`"$Target $ScriptArgs`"" } else { "-script=`"$Target`"" }
      $rhiArg = if ($AllowRender) { '-AllowCommandletRendering' } else { '-NullRHI' }
      & $cmd $UProject -run=pythonscript $scriptArg -unattended -nop4 -nosplash $rhiArg -stdout -FullStdOutLogOutput *> $Log
      $code = $LASTEXITCODE
      if (Select-String -Path $Log -Pattern 'Python script executed with errors' -Quiet) { $code = 2 }
      Select-String -Path $Log -Pattern 'LogPython|Error:' | Where-Object { $_.Line -notmatch 'GameFeatureData' } | Select-Object -Last 60 | ForEach-Object { $_.Line }
    }
    'shot' {
      if (-not $Out) { throw "shot needs an output .png path" }
      if (Test-Path $Out) { Remove-Item $Out -Force }
      $exe = Join-Path $Engine 'Binaries\Win64\UnrealEditor.exe'
      $gargs = @($UProject, $Target, '-game', '-windowed', "-ResX=$($Res.Split('x')[0])", "-ResY=$($Res.Split('x')[1])", '-nosplash', '-unattended', '-nop4', '-NoSound',
                "-KWAutoShot=$Seconds", "-KWShotOut=$Out", "-KWShotRes=$Res", "-log=$(Split-Path -Leaf $Log)")
      if ($Cam) { $gargs += "-KWShotCam=$Cam" }
      if ($GameArgs) { $gargs += ($GameArgs -split '\s+' | Where-Object { $_ }) }
      $p = Start-Process -FilePath $exe -ArgumentList ($gargs | ForEach-Object { if ($_ -match '\s') { "`"$_`"" } else { $_ } }) -PassThru
      if (-not $p.WaitForExit([int](($Seconds + 240) * 1000))) { Stop-Process -Id $p.Id -Force; Write-Output "game timed out, killed" }
      $code = if (Test-Path $Out) { 0 } else { 1 }
      $gl = Join-Path $Project ("Saved\Logs\" + (Split-Path -Leaf $Log))
      if (Test-Path $gl) { Copy-Item $gl $Log -Force; Select-String -Path $Log -Pattern 'Error:|KWAutoShot|Fatal' | Select-Object -Last 30 | ForEach-Object { $_.Line } }
    }
  }
}
catch { Write-Output "exception: $_"; $code = 1 }
finally { Remove-Item $Lock -Force -Recurse -ErrorAction SilentlyContinue }

if ($code -eq 0) { Write-Output "KW_RESULT: OK (log $Log)" } else { Write-Output "KW_RESULT: FAIL exit=$code (log $Log)" }
exit $code
