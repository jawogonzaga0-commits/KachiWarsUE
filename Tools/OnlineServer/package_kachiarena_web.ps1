<#
.SYNOPSIS
  Build Blu's Kachi Arena Three.js client (Tools/KachiArena/client) and zip it for the website deploy.
.DESCRIPTION
  Runs `npm ci` (only when Tools/KachiArena/node_modules is missing) and `npm run build -w client`
  in Tools/KachiArena, verifies client/dist (index.html + assets/index-*.js, Vite base './'),
  and zips the CONTENTS of client/dist to Builds/KachiArena_Web_v<Version>.zip with forward-slash
  entry names (so `unzip` on Linux recreates assets/... folders).

  Upload the zip to the same GitHub release as the Wasm bundle (tag v<Version>-wasm). Then
  Tools/OnlineServer/update_pcworth_kachiwar.sh deploys it to <webroot>/arena
  (https://www.pcworth.com/kachiwar/arena/) and writes arena/ka-config.js with the WebSocket URL.
.USAGE
  powershell -ExecutionPolicy Bypass -File Tools\OnlineServer\package_kachiarena_web.ps1
  powershell -ExecutionPolicy Bypass -File Tools\OnlineServer\package_kachiarena_web.ps1 -Version 1.3.3
  powershell -ExecutionPolicy Bypass -File Tools\OnlineServer\package_kachiarena_web.ps1 -SkipBuild   # re-zip existing dist
#>
param(
  # Release version (e.g. 1.3.3). Default: AppVersion from Config\DefaultGame.ini.
  [string]$Version = '',
  # Zip the existing client/dist without running npm.
  [switch]$SkipBuild
)

$ErrorActionPreference = 'Stop'
$ProjectDir = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$ArenaDir   = Join-Path $ProjectDir 'Tools\KachiArena'
$DistDir    = Join-Path $ArenaDir 'client\dist'
$BuildsDir  = Join-Path $ProjectDir 'Builds'

if (-not $Version) {
  $IniPath = Join-Path $ProjectDir 'Config\DefaultGame.ini'
  if (-not (Test-Path $IniPath)) { throw "Config\DefaultGame.ini not found at $IniPath; pass -Version" }
  $m = [regex]::Match([System.IO.File]::ReadAllText($IniPath), '(?m)^AppVersion\s*=\s*(\S+)')
  if (-not $m.Success) { throw "AppVersion not found in $IniPath; pass -Version" }
  $Version = $m.Groups[1].Value
  Write-Warning ("Using AppVersion {0} from DefaultGame.ini. The zip name must match the Wasm release tag (v<ver>-wasm) that update_pcworth_kachiwar.sh deploys; pass -Version if they differ." -f $Version.Trim())
}
$Version = $Version.Trim().TrimStart('v', 'V')
if ($Version -notmatch '^\d+(\.\d+)+$') { throw "-Version must look like 1.3.3 (got '$Version')" }

if (-not (Test-Path (Join-Path $ArenaDir 'package.json'))) { throw "Kachi Arena workspace not found at $ArenaDir" }

if (-not $SkipBuild) {
  if (-not (Get-Command npm -ErrorAction SilentlyContinue)) { throw "npm not found on PATH (install Node.js 20+)" }
  Push-Location $ArenaDir
  try {
    if (-not (Test-Path (Join-Path $ArenaDir 'node_modules'))) {
      Write-Host "=== npm ci (Tools/KachiArena) ===" -ForegroundColor Cyan
      & npm ci
      if ($LASTEXITCODE -ne 0) { throw "npm ci failed (exit $LASTEXITCODE)" }
    }
    Write-Host "=== npm run build -w client ===" -ForegroundColor Cyan
    & npm run build -w client
    if ($LASTEXITCODE -ne 0) { throw "npm run build -w client failed (exit $LASTEXITCODE)" }
  } finally {
    Pop-Location
  }
}

# Verify the Vite output
$IndexHtml = Join-Path $DistDir 'index.html'
if (-not (Test-Path $IndexHtml)) { throw "Build output missing: $IndexHtml" }
$EntryJs = @(Get-ChildItem -Path (Join-Path $DistDir 'assets') -Filter 'index-*.js' -File -ErrorAction SilentlyContinue)
if ($EntryJs.Count -eq 0) { throw "Build output missing: $DistDir\assets\index-*.js" }
$IndexText = [System.IO.File]::ReadAllText($IndexHtml)
if ($IndexText -match 'src="/src/main\.js"') { throw "$IndexHtml is the unbuilt source page (still references /src/main.js)" }
if ($IndexText -notmatch 'src="\./assets/index-[^"]+\.js"') {
  throw "$IndexHtml does not load ./assets/index-*.js; the Vite base must be './' so the client works under /kachiwar/arena/"
}

# Zip the CONTENTS of dist (no wrapping folder) with '/' separators
if (-not (Test-Path $BuildsDir)) { New-Item -ItemType Directory -Path $BuildsDir | Out-Null }
$ZipPath = Join-Path $BuildsDir ("KachiArena_Web_v{0}.zip" -f $Version)
if (Test-Path $ZipPath) { Remove-Item -LiteralPath $ZipPath -Force }

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$DistFull = (Resolve-Path -LiteralPath $DistDir).ProviderPath.TrimEnd('\', '/')
$Files = @(Get-ChildItem -LiteralPath $DistFull -Recurse -File -Force)
Write-Host ("=== Zipping {0} files from {1} ===" -f $Files.Count, $DistFull) -ForegroundColor Cyan
$Zip = [System.IO.Compression.ZipFile]::Open($ZipPath, [System.IO.Compression.ZipArchiveMode]::Create)
try {
  foreach ($File in $Files) {
    $Rel = $File.FullName.Substring($DistFull.Length).TrimStart('\', '/') -replace '\\', '/'
    [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
      $Zip, $File.FullName, $Rel, [System.IO.Compression.CompressionLevel]::Optimal)
  }
} finally {
  $Zip.Dispose()
}

$ZipItem = Get-Item -LiteralPath $ZipPath
$Hash = (Get-FileHash -LiteralPath $ZipPath -Algorithm SHA256).Hash
Write-Host ""
Write-Host "Kachi Arena web zip : $ZipPath" -ForegroundColor Green
Write-Host ("Size                : {0:N1} MB ({1} bytes)" -f ($ZipItem.Length / 1MB), $ZipItem.Length)
Write-Host "SHA256              : $Hash"
Write-Host ("Entry bundle        : assets/{0}" -f $EntryJs[0].Name)
Write-Host ""
Write-Host ("Upload it to the GitHub release v{0}-wasm next to KachiWars_Wasm_v{0}.zip, then on the web host:" -f $Version) -ForegroundColor Yellow
Write-Host ("  bash update_pcworth_kachiwar.sh <kachiwar_webroot> <KachiWars_Wasm_v{0}.zip> [KachiArena_Web_v{0}.zip]" -f $Version)
