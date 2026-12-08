<#
.SYNOPSIS
  End-to-end Kachi Wars Windows Release Packager (UE 5.9 Win64 Cross-Play):
  1. Packages UE 5.9 Win64 build (unless -SkipBuild)
  2. Creates Builds\KachiWars_Win64_UE59.zip (used by GitHub OTA Auto-Updater)
  3. Compiles full Windows Setup EXE with Install Path Browser (Builds\KachiWars_Setup_v<Version>.exe) via Inno Setup 6
  4. Computes SHA-256 checksums and updates ota-manifest.json
  5. Optionally publishes GitHub Release + uploads ZIP & Setup EXE (-PublishRelease) so all installed games auto-download!
.USAGE
  powershell -ExecutionPolicy Bypass -File Tools\Build_Windows_Installer.ps1 -Version 1.3.3
  powershell -ExecutionPolicy Bypass -File Tools\Build_Windows_Installer.ps1 -Version 1.3.3 -SkipBuild
  powershell -ExecutionPolicy Bypass -File Tools\Build_Windows_Installer.ps1 -Version 1.3.3 -Notes "UE 5.9 cross-play release" -PublishRelease
#>
param(
  [string]$Version = '',
  [string]$Notes = 'UE 5.9 Windows <-> Website Cross-Play + Built-In GitHub OTA Auto-Updater',
  [switch]$SkipBuild,
  [switch]$SkipZip,
  [switch]$PublishRelease,
  [ValidateSet('Development','Shipping')][string]$Config = 'Shipping',
  [string]$EngineRoot = ''
)

$ErrorActionPreference = 'Stop'
$ProjectDir  = Split-Path -Parent $PSScriptRoot
$DefaultIni  = Join-Path $ProjectDir 'Config\DefaultGame.ini'
$BuildsDir   = Join-Path $ProjectDir 'Builds'
$WinOutDir   = Join-Path $BuildsDir 'Windows'
$ZipOutPath  = Join-Path $BuildsDir 'KachiWars_Win64_UE59.zip'
$IssPath     = Join-Path $PSScriptRoot 'KachiWars_Installer.iss'
$ManifestPath = Join-Path $ProjectDir 'ota-manifest.json'

if (-not $EngineRoot) {
  $candidates = @(
    (Join-Path $env:USERPROFILE 'Epic Games\UE_5.9'),
    'C:\Program Files\Epic Games\UE_5.9',
    'C:\Program Files\Epic Games\UE_5.8'
  )
  $EngineRoot = $candidates | Where-Object { Test-Path (Join-Path $_ 'Engine\Build\BatchFiles\RunUAT.bat') } | Select-Object -First 1
}

# Read AppVersion from Config\DefaultGame.ini if -Version was not passed
if ([string]::IsNullOrWhiteSpace($Version)) {
  $iniText = Get-Content -LiteralPath $DefaultIni -Raw
  $m = [regex]::Match($iniText, '(?m)^AppVersion\s*=\s*([0-9]+\.[0-9]+\.[0-9]+)')
  $Version = if ($m.Success) { $m.Groups[1].Value } else { '1.1.0' }
} else {
  # Sync AppVersion in Config\DefaultGame.ini so the compiled build matches the release version!
  $iniText = Get-Content -LiteralPath $DefaultIni -Raw
  $updatedIni = [regex]::Replace($iniText, '(?m)^AppVersion\s*=\s*.*$', "AppVersion=$Version")
  if ($updatedIni -ne $iniText) {
    Set-Content -LiteralPath $DefaultIni -Value $updatedIni -NoNewline -Encoding UTF8
    Write-Host "Updated Config\DefaultGame.ini AppVersion=$Version" -ForegroundColor Cyan
  }
}

Write-Host "=== Kachi Wars Windows Release Builder (v$Version) ===" -ForegroundColor Cyan

# Step 1 & 2: Build/Cook/Package + ZIP (via Build_Windows_ZIP.ps1)
if (-not $SkipZip) {
  $zipArgs = @('-ExecutionPolicy', 'Bypass', '-File', (Join-Path $PSScriptRoot 'Build_Windows_ZIP.ps1'), '-Config', $Config, '-Version', $Version)
  if ($EngineRoot) { $zipArgs += @('-EngineRoot', $EngineRoot) }
  if ($SkipBuild) { $zipArgs += '-ZipOnly' }
  & powershell.exe @zipArgs
  if ($LASTEXITCODE -ne 0) {
    throw "Build_Windows_ZIP.ps1 failed with exit code $LASTEXITCODE"
  }
}

if (-not (Test-Path (Join-Path $WinOutDir 'KachiWars.exe'))) {
  throw "Packaged executable missing at $WinOutDir\KachiWars.exe"
}

# Clean Saved folder inside packaged output before compiling installer
$SavedInPkg = Join-Path $WinOutDir 'KachiWarsUE\Saved'
if (Test-Path $SavedInPkg) {
  Remove-Item -LiteralPath $SavedInPkg -Recurse -Force -ErrorAction SilentlyContinue
}

# Locate Inno Setup 6 compiler (ISCC.exe)
$IsccCandidates = @(
  'C:\Program Files (x86)\Inno Setup 6\ISCC.exe',
  'C:\Program Files\Inno Setup 6\ISCC.exe',
  (Join-Path $env:LOCALAPPDATA 'Programs\Inno Setup 6\ISCC.exe')
)
$IsccPath = $IsccCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $IsccPath) {
  $cmd = Get-Command ISCC.exe -ErrorAction SilentlyContinue
  if ($cmd) { $IsccPath = $cmd.Source }
}
if (-not $IsccPath) {
  throw "Inno Setup 6 (ISCC.exe) not found! Install via: winget install JRSoftware.InnoSetup"
}

# Step 3: Compile Full Windows Setup EXE with Install Path Browser
$SetupBaseName = "KachiWars_Setup_v$Version"
$SetupExePath  = Join-Path $BuildsDir "$SetupBaseName.exe"
$IconPath      = Join-Path $ProjectDir 'Build\Windows\Application.ico'
$ReadmePath    = Join-Path $WinOutDir 'README_LAN.txt'

$IsccArgs = @(
  "/DAppVersion=$Version",
  "/DSourceDir=$WinOutDir",
  "/DOutputDir=$BuildsDir",
  "/DOutputBaseName=$SetupBaseName"
)
if (Test-Path $IconPath) {
  $IsccArgs += "/DSetupIconPath=$IconPath"
}
if (Test-Path $ReadmePath) {
  $IsccArgs += "/DLicenseFilePath=$ReadmePath"
}
$IsccArgs += $IssPath

Write-Host "=== Compiling Windows Installer EXE via Inno Setup 6 ===" -ForegroundColor Cyan
& $IsccPath @IsccArgs
if ($LASTEXITCODE -ne 0) {
  throw "ISCC.exe failed with exit code $LASTEXITCODE"
}

$SetupInfo = Get-Item -LiteralPath $SetupExePath
Write-Host ("INSTALLER READY: {0} ({1:N1} MB)" -f $SetupInfo.FullName, ($SetupInfo.Length / 1MB)) -ForegroundColor Green

# Step 4: Update ota-manifest.json with exact Win64 ZIP size + SHA-256
$Tag = "v$Version"
$Repo = 'jawogonzaga0-commits/KachiWarsUE'
$ZipSha = ''
$ZipSize = 0
if (Test-Path $ZipOutPath) {
  $ZipInfo = Get-Item -LiteralPath $ZipOutPath
  $ZipSize = [int64]$ZipInfo.Length
  $ZipSha  = (Get-FileHash -LiteralPath $ZipOutPath -Algorithm SHA256).Hash.ToLower()
}

$PrevManifest = $null
if (Test-Path $ManifestPath) {
  try { $PrevManifest = Get-Content -LiteralPath $ManifestPath -Raw | ConvertFrom-Json } catch {}
}

$ManifestObj = [ordered]@{
  version           = $Version
  tag               = $Tag
  published_at      = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
  notes             = $Notes
  release_url       = "https://github.com/$Repo/releases/tag/$Tag"
  win64_url         = "https://github.com/$Repo/releases/download/$Tag/KachiWars_Win64_UE59.zip"
  win64_size        = $ZipSize
  sha256_win64      = $ZipSha
  win64_installer_url = "https://github.com/$Repo/releases/download/$Tag/$SetupBaseName.exe"
  mac_url           = if ($PrevManifest -and $PrevManifest.mac_url) { $PrevManifest.mac_url } else { "https://github.com/$Repo/releases/download/$Tag/KachiWars_macOS.dmg" }
  mac_size          = if ($PrevManifest -and $PrevManifest.mac_size) { [int64]$PrevManifest.mac_size } else { 0 }
  sha256_mac        = if ($PrevManifest -and $PrevManifest.sha256_mac) { $PrevManifest.sha256_mac } else { '' }
}
$ManifestJson = $ManifestObj | ConvertTo-Json -Depth 4
[System.IO.File]::WriteAllText($ManifestPath, $ManifestJson + "`n", (New-Object System.Text.UTF8Encoding($false)))
Write-Host "Updated $ManifestPath (v$Version, SHA-256=$ZipSha)" -ForegroundColor Green

# Step 5: Optional GitHub Release Publish
if ($PublishRelease) {
  Write-Host "=== Publishing GitHub Release $Tag ===" -ForegroundColor Cyan
  Push-Location $ProjectDir
  try {
    $exists = $false
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    gh release view $Tag 2>$null | Out-Null
    if ($LASTEXITCODE -eq 0) { $exists = $true }
    $ErrorActionPreference = $prevEap

    $Assets = @()
    if (Test-Path $ZipOutPath) { $Assets += $ZipOutPath }
    if (Test-Path $SetupExePath) { $Assets += $SetupExePath }

    if ($exists) {
      gh release upload $Tag @Assets --clobber
      if ($LASTEXITCODE -ne 0) { throw "gh release upload failed" }
    } else {
      gh release create $Tag @Assets --title "Kachi Wars $Tag" --notes $Notes --latest
      if ($LASTEXITCODE -ne 0) { throw "gh release create failed" }
    }
    Write-Host "Published GitHub Release $Tag with assets!" -ForegroundColor Green
  } finally {
    Pop-Location
  }
}
