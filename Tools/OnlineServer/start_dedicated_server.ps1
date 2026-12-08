<#
.SYNOPSIS
  Launch a headless Kachi Wars UE Dedicated Server on Windows and register it with the Online Lobby API.
.USAGE
  powershell -ExecutionPolicy Bypass -File Tools\OnlineServer\start_dedicated_server.ps1
  powershell -ExecutionPolicy Bypass -File Tools\OnlineServer\start_dedicated_server.ps1 `
    -ApiUrl http://100.67.151.48:8090 `
    -PublicEndpoint 100.67.151.48:7777 `
    -RoomName "Official Arena #1" `
    -MapName L_Arena -TeamSize 4 -KillLimit 50
#>
param(
  [string]$ServerBin = '',
  [string]$MapName = 'L_Arena',
  [int]$Port = 7777,
  [string]$ApiUrl = 'http://127.0.0.1:8090',
  [string]$RoomId = '',
  [string]$RoomName = 'Kachi Wars Dedicated Arena',
  [string]$PublicEndpoint = '',
  [ValidateRange(1,5)][int]$TeamSize = 4,
  [ValidateRange(5,500)][int]$KillLimit = 50,
  [switch]$NoBots,
  [string]$EngineRoot = '',
  [switch]$UseEditorServerFallback
)

$ErrorActionPreference = 'Stop'
$ScriptDir  = $PSScriptRoot
$ProjectDir = Split-Path -Parent (Split-Path -Parent $ScriptDir)
$UProject   = Join-Path $ProjectDir 'KachiWarsUE.uproject'

$ApiUrl = $ApiUrl.TrimEnd('/')
if (-not $RoomId) {
  $RoomId = "kw-ded-$Port"
}
if (-not $PublicEndpoint) {
  try {
    $apiHost = ([Uri]$ApiUrl).Host
    $PublicEndpoint = "${apiHost}:${Port}"
  } catch {
    $PublicEndpoint = "127.0.0.1:${Port}"
  }
}

$MapPath = if ($MapName.StartsWith('/Game/')) { $MapName } else { "/Game/KachiWars/Maps/$MapName" }
$FillBotsVal = if ($NoBots) { 0 } else { 1 }

# Locate packaged KachiWarsServer.exe or headless UE 5.9 KachiWars.exe if not explicitly provided
$UseEditorMode = $false
$UseHeadlessGameMode = $false
if (-not $ServerBin) {
  $candidates = @(
    (Join-Path $ProjectDir 'Builds\WindowsServer\KachiWarsServer.exe'),
    (Join-Path $ProjectDir 'Builds\WindowsServer\KachiWars\Binaries\Win64\KachiWarsServer.exe'),
    (Join-Path $ProjectDir 'Binaries\Win64\KachiWarsServer.exe'),
    (Join-Path $ProjectDir 'Saved\StagedBuilds\WindowsServer\KachiWarsServer.exe'),
    (Join-Path $ProjectDir 'Builds\Windows\KachiWars.exe'),
    (Join-Path $ProjectDir 'Builds\Windows\KachiWarsUE\Binaries\Win64\KachiWars.exe')
  )
  foreach ($c in $candidates) {
    if (Test-Path $c) {
      $ServerBin = $c
      if ([System.IO.Path]::GetFileNameWithoutExtension($c) -notmatch 'Server$') {
        $UseHeadlessGameMode = $true
      }
      break
    }
  }
} elseif ([System.IO.Path]::GetFileNameWithoutExtension($ServerBin) -notmatch 'Server$|UnrealEditor-Cmd$') {
  $UseHeadlessGameMode = $true
}

if (-not $ServerBin -or -not (Test-Path $ServerBin)) {
  if ($UseEditorServerFallback -or (Test-Path $UProject)) {
    # Locate UE 5.9 or UE 5.8 UnrealEditor-Cmd.exe for local dev dedicated server testing
    $engineCandidates = @()
    if ($EngineRoot) { $engineCandidates += $EngineRoot }
    $engineCandidates += @(
      (Join-Path $env:USERPROFILE 'Epic Games\UE_5.9'),
      'C:\Program Files\Epic Games\UE_5.9',
      'C:\Program Files\Epic Games\UE_5.8'
    )
    foreach ($er in $engineCandidates) {
      $editorCmd = Join-Path $er 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
      if (Test-Path $editorCmd) {
        $ServerBin = $editorCmd
        $UseEditorMode = $true
        break
      }
    }
  }
}

if (-not $ServerBin -or -not (Test-Path $ServerBin)) {
  throw @"
Could not find KachiWarsServer.exe (or UnrealEditor-Cmd.exe fallback).
Build the WindowsServer target first or pass -ServerBin "C:\path\to\KachiWarsServer.exe".
"@
}

# Pre-register room with Lobby API (non-fatal if API starts after server)
try {
  $regBody = @{
    roomId          = $RoomId
    roomName        = $RoomName
    hostName        = 'Dedicated Server'
    connectEndpoint = $PublicEndpoint
    port            = $Port
    mapName         = $MapName
    teamSize        = $TeamSize
    killLimit       = $KillLimit
    playerCount     = 0
    maxPlayers      = ($TeamSize * 2)
    phase           = 'LOBBY'
    isDedicated     = $true
    fillBots        = (-not $NoBots)
    protocolVersion = 3
  } | ConvertTo-Json -Compress
  Invoke-RestMethod -Method Post -Uri "$ApiUrl/api/rooms/register" -ContentType 'application/json' -Body $regBody -TimeoutSec 5 | Out-Null
  Write-Host "[dedicated] Pre-registered room '$RoomId' at $ApiUrl/api/rooms/register" -ForegroundColor Green
} catch {
  Write-Host "[dedicated] Warning: Could not pre-register with $ApiUrl ($($_.Exception.Message)). Server will heartbeat once online." -ForegroundColor Yellow
}

$argList = @()
if ($UseEditorMode) {
  $argList += $UProject
  $argList += $MapPath
  $argList += '-server'
} elseif ($UseHeadlessGameMode) {
  $argList += "${MapPath}?listen?KWDedicated=1"
  $argList += '-KWDedicatedServer'
  $argList += '-nullrhi'
  $argList += '-nosound'
} else {
  $argList += $MapPath
}

$argList += @(
  '-log',
  '-unattended',
  '-nop4',
  "-Port=$Port",
  '-KWOnline=1',
  '-KWLobby=1',
  '-KWDedicatedLobby',
  "-KWTeamSize=$TeamSize",
  "-KWKillLimit=$KillLimit",
  "-KWFillBots=$FillBotsVal",
  "-KWOnlineApi=$ApiUrl",
  "-KWApiUrl=$ApiUrl",
  "-KWRoomId=$RoomId",
  "-KWRoomName=$RoomName",
  "-KWPublicEndpoint=$PublicEndpoint"
)

Write-Host "================================================================" -ForegroundColor Cyan
Write-Host " Launching Kachi Wars Dedicated Server (Windows)" -ForegroundColor Cyan
Write-Host " Binary   : $ServerBin" -ForegroundColor Gray
Write-Host " Mode     : $(if ($UseEditorMode) { 'UnrealEditor-Cmd -server (dev)' } elseif ($UseHeadlessGameMode) { 'Packaged UE 5.9 KachiWars.exe (Headless Dedicated -nullrhi)' } else { 'Packaged KachiWarsServer' })" -ForegroundColor Gray
Write-Host " Map      : $MapPath" -ForegroundColor Gray
Write-Host " UDP Port : $Port  |  Endpoint: $PublicEndpoint" -ForegroundColor Gray
Write-Host " Lobby API: $ApiUrl  |  RoomId: $RoomId" -ForegroundColor Gray
Write-Host "================================================================" -ForegroundColor Cyan

try {
  & $ServerBin @argList
  $exitCode = $LASTEXITCODE
} finally {
  # Best-effort unregister on exit so room clears immediately
  try {
    Invoke-RestMethod -Method Delete -Uri "$ApiUrl/api/rooms/$RoomId" -TimeoutSec 3 | Out-Null
    Write-Host "[dedicated] Unregistered room '$RoomId' from $ApiUrl" -ForegroundColor DarkGray
  } catch { }
}

exit $exitCode
