<#
.SYNOPSIS
  Build, cook, stage, and package KachiWarsUE for Windows (UE 5.9 Win64) and create Builds\KachiWars_Win64_UE59.zip
  (supports both interactive PC play and headless dedicated server mode via -KWDedicatedServer -nullrhi -nosound).
.USAGE
  powershell -ExecutionPolicy Bypass -File Tools\Build_Windows_ZIP.ps1
  powershell -ExecutionPolicy Bypass -File Tools\Build_Windows_ZIP.ps1 -Config Shipping
  powershell -ExecutionPolicy Bypass -File Tools\Build_Windows_ZIP.ps1 -ZipOnly
#>
param(
  [switch]$ZipOnly,
  # Release version (e.g. 1.3.3). Written to Config\DefaultGame.ini AppVersion BEFORE building so the
  # packaged game's OTA knows its own version; a build that under-reports it re-downloads the same update forever.
  [string]$Version = '',
  [ValidateSet('Development','Shipping')][string]$Config = 'Shipping',
  [string]$EngineRoot = '',
  [string]$Maps = '/Game/KachiWars/Maps/L_Arena+/Game/KachiWars/Maps/L_Arena_3Lane+/Game/KachiWars/Maps/L_Arena_Skybridge+/Game/KachiWars/Maps/L_Arena_Tropical'
)

$ErrorActionPreference = 'Stop'
$ProjectDir = Split-Path -Parent $PSScriptRoot
$UProject   = Join-Path $ProjectDir 'KachiWarsUE.uproject'
if (-not $EngineRoot) {
  $candidates = @(
    (Join-Path $env:USERPROFILE 'Epic Games\UE_5.9'),
    'C:\Program Files\Epic Games\UE_5.9',
    'C:\Program Files\Epic Games\UE_5.8'
  )
  $EngineRoot = $candidates | Where-Object { Test-Path (Join-Path $_ 'Engine\Build\BatchFiles\RunUAT.bat') } | Select-Object -First 1
}
$RunUAT     = Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
$ArchiveDir = Join-Path $ProjectDir 'Builds'
$WinOutDir  = Join-Path $ArchiveDir 'Windows'
$ZipOutPath = Join-Path $ArchiveDir 'KachiWars_Win64_UE59.zip'

# Keep the OTA AppVersion in step with the release being built
$IniPath = Join-Path $ProjectDir 'Config\DefaultGame.ini'
$IniText = [System.IO.File]::ReadAllText($IniPath)
if ($Version) {
  $Version = $Version.TrimStart('v', 'V')
  if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw "-Version must look like 1.3.3 (got '$Version')" }
  if ($ZipOnly) { Write-Host "WARNING: -ZipOnly re-zips the existing build; its baked AppVersion is not changed by -Version." -ForegroundColor Yellow }
  $NewIni = [regex]::Replace($IniText, '(?m)^AppVersion\s*=.*$', "AppVersion=$Version")
  if ($NewIni -ne $IniText) {
    [System.IO.File]::WriteAllText($IniPath, $NewIni, (New-Object System.Text.UTF8Encoding($false)))
    Write-Host "Set Config\DefaultGame.ini AppVersion=$Version" -ForegroundColor Cyan
  }
} else {
  $m = [regex]::Match($IniText, '(?m)^AppVersion\s*=\s*(\S+)')
  Write-Host ("OTA AppVersion baked into this build: {0} (pass -Version to change it; the GitHub release tag must match)" -f $m.Groups[1].Value) -ForegroundColor Yellow
}

if (-not $ZipOnly) {
  if (-not (Test-Path $RunUAT)) {
    throw "RunUAT.bat not found at $RunUAT"
  }
  $BuildBat = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
  Write-Host "=== Packaging KachiWarsUE (UE 5.9 Win64 $Config) ===" -ForegroundColor Cyan
  Write-Host "  Engine : $EngineRoot" -ForegroundColor DarkCyan
  Write-Host "  Maps   : $Maps" -ForegroundColor DarkCyan

  # Build Win64 binary via UBT first so RunUAT -skipbuild avoids UE 5.9's AutoSDK UBT mutex race
  Write-Host "[build] Building KachiWars Win64 $Config via Build.bat..." -ForegroundColor Cyan
  & $BuildBat KachiWars Win64 $Config "-Project=$UProject" -NoHotReload -WaitMutex -NoUBA -MaxParallelActions=3   # the distributed build hangs when the project sits on a slow disk
  if ($LASTEXITCODE -ne 0) {
    throw "KachiWars Win64 $Config build failed with exit code $LASTEXITCODE"
  }
  for ($i = 0; $i -lt 15; $i++) {
    if (-not (Get-Process -Name 'UnrealBuildTool' -ErrorAction SilentlyContinue)) { break }
    Start-Sleep -Seconds 1
  }
  Start-Sleep -Seconds 2

  # The Effekseer effects are cooked for Windows only: the setting is put in place just for this cook
  $CookIni = Join-Path $ProjectDir 'Config\Windows\WindowsGame.ini'
  if (Test-Path $CookIni) { throw "$CookIni already exists; it would be overwritten" }
  New-Item -ItemType Directory -Force (Split-Path -Parent $CookIni) | Out-Null
  Copy-Item (Join-Path $ProjectDir 'Tools\WindowsCook_Effekseer.ini') $CookIni
  try {
    & $RunUAT BuildCookRun `
      "-project=$UProject" `
      -noP4 `
      -platform=Win64 `
      "-clientconfig=$Config" `
      "-serverconfig=$Config" `
      "-map=$Maps" `
      -skipbuild `
      -cook `
      -stage `
      -pak `
      -iostore `
      -archive `
      "-archivedirectory=$ArchiveDir" `
      -utf8output `
      -unattended
  } finally {
    Remove-Item $CookIni -Force
  }
  if ($LASTEXITCODE -ne 0) {
    throw "RunUAT BuildCookRun failed with exit code $LASTEXITCODE"
  }
}

if (-not (Test-Path (Join-Path $WinOutDir 'KachiWars.exe'))) {
  throw "Packaged executable missing at $WinOutDir\KachiWars.exe"
}

# Remove runtime Saved logs/crashes before zipping so the archive is clean
$SavedInPkg = Join-Path $WinOutDir 'KachiWarsUE\Saved'
if (Test-Path $SavedInPkg) {
  Remove-Item -Path $SavedInPkg -Recurse -Force -ErrorAction SilentlyContinue
}

# Drop a LAN + Headless Dedicated Server README and helper script next to KachiWars.exe
$ReadmeText = @"
KACHI WARS (UE 5.9 - Windows 64-bit Client & Headless Dedicated Server)
=======================================================================
1. Extract this ENTIRE folder before playing or hosting.
2. INTERACTIVE PC CLIENT (Cross-play compatible with UE 5.9 WebGPU browser build):
   - Double-click KachiWars.exe to launch.
   - Includes all 3 maps: Classic Coliseum v2, 3-Lane Cyber Rift, and Skybridge ARAM.
3. HEADLESS DEDICATED GAME SERVER (registers automatically to Online Lobby API):
   - Run start_headless_server.ps1 (defaults: UDP 7777, https://game.pcworth.com, PublicEndpoint 222.127.105.14:7777):
       powershell -ExecutionPolicy Bypass -File .\start_headless_server.ps1 ^
         -ApiUrl https://game.pcworth.com ^
         -PublicEndpoint 222.127.105.14:7777 ^
         -MapName L_Arena -Port 7777
   - Or invoke KachiWars.exe directly:
       KachiWars.exe "/Game/KachiWars/Maps/L_Arena?listen?KWDedicated=1" -KWDedicatedServer -nullrhi -nosound -unattended -nop4 -log -Port=7777 -KWOnline=1 -KWLobby=1 -KWOnlineApi=https://game.pcworth.com -KWRoomId=kw-ded-7777 -KWRoomName="Kachi_Wars_Dedicated_Arena" -KWPublicEndpoint=222.127.105.14:7777 -KWTeamSize=4 -KWKillLimit=50 -KWFillBots=1
   - Windows .exe clients connect directly via UDP 7777 (222.127.105.14:7777); Browser Wasm clients tunnel through /udp (and /ws-relay).
"@
Set-Content -Path (Join-Path $WinOutDir 'README_LAN.txt') -Value $ReadmeText -Encoding UTF8

$HeadlessScript = @'
param(
  [string]$MapName = 'L_Arena',
  [int]$Port = 7777,
  [string]$ApiUrl = 'https://game.pcworth.com',
  [string]$RoomId = '',
  [string]$RoomName = 'Kachi_Wars_Dedicated_Arena',
  [string]$PublicEndpoint = '',
  [ValidateRange(1,5)][int]$TeamSize = 4,
  [ValidateRange(5,500)][int]$KillLimit = 50,
  [switch]$NoBots
)
$ErrorActionPreference = 'Stop'
$ApiUrl = $ApiUrl.TrimEnd('/')
if (-not $RoomId) { $RoomId = "kw-ded-$Port" }
if (-not $PublicEndpoint) { $PublicEndpoint = "222.127.105.14:$Port" }
$MapPath = if ($MapName.StartsWith('/Game/')) { $MapName } else { "/Game/KachiWars/Maps/$MapName" }
$FillBots = if ($NoBots) { 0 } else { 1 }
$Exe = Join-Path $PSScriptRoot 'KachiWars.exe'
if (-not (Test-Path $Exe)) { throw "KachiWars.exe not found next to script ($Exe)" }

Write-Host "Starting Kachi Wars UE 5.9 Headless Dedicated Server on UDP $Port -> $ApiUrl (Room=$RoomId, Map=$MapPath)" -ForegroundColor Cyan
& $Exe `
  "${MapPath}?listen?KWDedicated=1" `
  -KWDedicatedServer `
  -nullrhi `
  -nosound `
  -unattended `
  -nop4 `
  -log `
  "-Port=$Port" `
  -KWOnline=1 `
  -KWLobby=1 `
  "-KWTeamSize=$TeamSize" `
  "-KWKillLimit=$KillLimit" `
  "-KWFillBots=$FillBots" `
  "-KWOnlineApi=$ApiUrl" `
  "-KWApiUrl=$ApiUrl" `
  "-KWRoomId=$RoomId" `
  "-KWRoomName=$RoomName" `
  "-KWPublicEndpoint=$PublicEndpoint"
'@
Set-Content -Path (Join-Path $WinOutDir 'start_headless_server.ps1') -Value $HeadlessScript -Encoding UTF8

# Create clean ZIP archive directly via .NET ZipArchive (zero temp dirs, zero junctions, handles >2GB cleanly)
if (Test-Path $ZipOutPath) {
  Remove-Item -LiteralPath $ZipOutPath -Force
}
Write-Host "=== Creating $ZipOutPath ===" -ForegroundColor Cyan
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$BaseFull = (Resolve-Path -LiteralPath $WinOutDir).Path.TrimEnd('\')
$Files = Get-ChildItem -LiteralPath $BaseFull -Recurse -File | Where-Object { $_.Extension -ine '.pdb' }
$Zip = [System.IO.Compression.ZipFile]::Open($ZipOutPath, [System.IO.Compression.ZipArchiveMode]::Create)
try {
  foreach ($F in $Files) {
    $Rel = $F.FullName.Substring($BaseFull.Length + 1).Replace('\', '/')
    $EntryName = "KachiWars_Win64/$Rel"
    # .pak files are already Oodle-compressed; Fastest avoids wasting CPU while everything else uses Optimal
    $Level = if ($F.Extension -ieq '.pak') {
      [System.IO.Compression.CompressionLevel]::Fastest
    } else {
      [System.IO.Compression.CompressionLevel]::Optimal
    }
    [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($Zip, $F.FullName, $EntryName, $Level) | Out-Null
  }
} finally {
  $Zip.Dispose()
}

$Info = Get-Item $ZipOutPath
Write-Host ("DONE: {0} ({1:N1} MB)" -f $Info.FullName, ($Info.Length / 1MB)) -ForegroundColor Green
