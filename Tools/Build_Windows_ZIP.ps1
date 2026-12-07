<#
.SYNOPSIS
  Build, cook, stage, and package KachiWarsUE for Windows (Win64 Development) and create Builds\KachiWars_Win64.zip.
.USAGE
  powershell -ExecutionPolicy Bypass -File Tools\Build_Windows_ZIP.ps1
  powershell -ExecutionPolicy Bypass -File Tools\Build_Windows_ZIP.ps1 -ZipOnly
#>
param(
  [switch]$ZipOnly,
  [ValidateSet('Development','Shipping')][string]$Config = 'Development',
  [string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.8'
)

$ErrorActionPreference = 'Stop'
$ProjectDir = Split-Path -Parent $PSScriptRoot
$UProject   = Join-Path $ProjectDir 'KachiWarsUE.uproject'
$RunUAT     = Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
$ArchiveDir = Join-Path $ProjectDir 'Builds'
$WinOutDir  = Join-Path $ArchiveDir 'Windows'
$ZipOutPath = Join-Path $ArchiveDir 'KachiWars_Win64.zip'

if (-not $ZipOnly) {
  if (-not (Test-Path $RunUAT)) {
    throw "RunUAT.bat not found at $RunUAT"
  }
  Write-Host "=== Packaging KachiWarsUE (Win64 $Config) ===" -ForegroundColor Cyan
  & $RunUAT BuildCookRun `
    "-project=$UProject" `
    -noP4 `
    -platform=Win64 `
    "-clientconfig=$Config" `
    "-serverconfig=$Config" `
    -build `
    -cook `
    -stage `
    -pak `
    -archive `
    "-archivedirectory=$ArchiveDir" `
    -utf8output `
    -unattended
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

# Drop a short LAN setup README next to KachiWars.exe
$ReadmeText = @"
KACHI WARS (UE 5.8 - Windows 64-bit)
====================================
1. Extract this ENTIRE folder (or use KachiWars_Setup.exe) before playing.
2. Double-click KachiWars.exe to launch.
3. AUTOMATIC GITHUB OTA UPDATES:
   - On launch, Kachi Wars automatically checks GitHub for new versions.
   - When a new version is pushed to GitHub, it auto-downloads in the background
     in the top-right corner of the Main Menu.
   - Click "INSTALL & RESTART" when ready — the game updates itself and relaunches!
4. LAN Multiplayer (Windows <-> Windows or Windows <-> Mac):
   - Make sure ALL computers are on the same Wi-Fi/LAN and running the same version.
   - Allow KachiWars.exe through Windows Defender Firewall when prompted (UDP ports 7777 and 17777).
   - Host: LAN LOBBY -> HOST LAN LOBBY -> share the IP shown in the lobby.
   - Joiner: LAN LOBBY -> click the discovered room OR type the Host IP and click JOIN.
"@
Set-Content -Path (Join-Path $WinOutDir 'README_LAN.txt') -Value $ReadmeText -Encoding UTF8

# Create clean ZIP archive directly via .NET ZipArchive (zero temp dirs, zero junctions, handles >2GB cleanly)
if (Test-Path $ZipOutPath) {
  Remove-Item -LiteralPath $ZipOutPath -Force
}
Write-Host "=== Creating $ZipOutPath ===" -ForegroundColor Cyan
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$BaseFull = (Resolve-Path -LiteralPath $WinOutDir).Path.TrimEnd('\')
$Files = Get-ChildItem -LiteralPath $BaseFull -Recurse -File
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
