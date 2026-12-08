<#
.SYNOPSIS
  Build, cook, stage, and package KachiWarsUE for Unreal Engine 5.9 Wasm (WebGPU)
  and copy the packaged output into Tools\OnlineServer\wasm-dist\.

.USAGE
  powershell -ExecutionPolicy Bypass -File Tools\Wasm\package_wasm.ps1
  powershell -ExecutionPolicy Bypass -File Tools\Wasm\package_wasm.ps1 -Config Development
  powershell -ExecutionPolicy Bypass -File Tools\Wasm\package_wasm.ps1 -EngineRoot "C:\Program Files\Epic Games\UE_5.9"
#>
param(
  [ValidateSet('Shipping', 'Development')][string]$Config = 'Shipping',
  [string]$EngineRoot = '',
  [string]$EmsdkDir = '',
  [string]$ArchiveDir = '',
  [string]$DeployDir = '',
  [int]$ServerPort = 8090,
  [switch]$SkipBuild,
  [switch]$SkipCook,
  [switch]$Clean
)

$ErrorActionPreference = 'Stop'

$ScriptDir  = $PSScriptRoot
$ProjectDir = Split-Path -Parent (Split-Path -Parent $ScriptDir)
$UProject   = Join-Path $ProjectDir 'KachiWarsUE.uproject'

if (-not (Test-Path $UProject)) {
  throw "Could not locate KachiWarsUE.uproject at $UProject"
}

if (-not $ArchiveDir) {
  $ArchiveDir = Join-Path $ProjectDir 'Builds\WasmArchive'
}
if (-not $DeployDir) {
  $DeployDir = Join-Path $ProjectDir 'Tools\OnlineServer\wasm-dist'
}

# 1. Detect Unreal Engine 5.9 installation
function Find-UE59Root {
  param([string]$Explicit)
  if ($Explicit) {
    if (Test-Path (Join-Path $Explicit 'Engine\Build\BatchFiles\RunUAT.bat')) {
      return $Explicit
    }
    throw "RunUAT.bat not found under -EngineRoot '$Explicit'"
  }

  $candidates = @()
  $epicBases = @(
    'C:\Program Files\Epic Games',
    (Join-Path $env:USERPROFILE 'Epic Games')
  )
  foreach ($epicBase in $epicBases) {
    if (Test-Path $epicBase) {
      $dirs = Get-ChildItem -Path $epicBase -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^UE_5\.9' } |
        Sort-Object Name -Descending
      foreach ($d in $dirs) { $candidates += $d.FullName }
    }
  }
  $eglv2 = Join-Path $env:LOCALAPPDATA 'com.epicgames.eglv2\installations.jsonl'
  if (Test-Path $eglv2) {
    Get-Content $eglv2 -ErrorAction SilentlyContinue | ForEach-Object {
      try {
        $row = $_ | ConvertFrom-Json
        if ($row.artifactId -match '^UE_5\.9' -and $row.complete -eq $true -and $row.dir) {
          $candidates += $row.dir
        }
      } catch {}
    }
  }
  foreach ($rp in @('HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9', 'HKCU:\SOFTWARE\EpicGames\Unreal Engine\5.9')) {
    if (Test-Path $rp) {
      $v = (Get-ItemProperty -Path $rp -ErrorAction SilentlyContinue).InstalledDirectory
      if ($v) { $candidates += $v }
    }
  }
  foreach ($c in ($candidates | Select-Object -Unique)) {
    if (Test-Path (Join-Path $c 'Engine\Build\BatchFiles\RunUAT.bat')) {
      return $c
    }
  }
  return $null
}

$UE59 = Find-UE59Root -Explicit $EngineRoot
if (-not $UE59) {
  $has58 = Test-Path 'C:\Program Files\Epic Games\UE_5.8'
  Write-Host "ERROR: Unreal Engine 5.9 installation not found!" -ForegroundColor Red
  if ($has58) {
    Write-Host "Detected UE 5.8, which does not include the Wasm target platform." -ForegroundColor Yellow
  }
  Write-Host "Install UE 5.9 Preview/Release via Epic Games Launcher (with Wasm platform selected)," -ForegroundColor Yellow
  Write-Host "or pass -EngineRoot `"C:\Path\To\UE_5.9`" explicitly." -ForegroundColor Yellow
  exit 1
}

$RunUAT = Join-Path $UE59 'Engine\Build\BatchFiles\RunUAT.bat'

# 2. Verify Emscripten SDK 6.0.10
if (-not $EmsdkDir) {
  if ($env:WASM_EMSDK_ROOT) {
    $EmsdkDir = $env:WASM_EMSDK_ROOT
  } elseif ($env:Wasm_EMSDK_ROOT) {
    $EmsdkDir = $env:Wasm_EMSDK_ROOT
  } elseif (Test-Path 'C:\emsdk\emsdk.bat') {
    $EmsdkDir = 'C:\emsdk'
  }
}

if (-not $EmsdkDir -or -not (Test-Path (Join-Path $EmsdkDir 'emsdk.bat'))) {
  Write-Host "ERROR: Emscripten SDK (emsdk 6.0.10) not found!" -ForegroundColor Red
  Write-Host "Run Tools\Wasm\setup_emsdk_6_0_10.ps1 first to install emsdk 6.0.10 and set WASM_EMSDK_ROOT." -ForegroundColor Yellow
  exit 1
}

$env:WASM_EMSDK_ROOT = $EmsdkDir
$env:Wasm_EMSDK_ROOT = $EmsdkDir

$EmccBin = @(
  (Join-Path $EmsdkDir 'upstream\emscripten\emcc.exe'),
  (Join-Path $EmsdkDir 'upstream\emscripten\emcc.bat')
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $EmccBin) {
  Write-Host "ERROR: emcc.exe / emcc.bat not found under $EmsdkDir\upstream\emscripten." -ForegroundColor Red
  Write-Host "Run Tools\Wasm\setup_emsdk_6_0_10.ps1 to install & activate Emscripten 6.0.10." -ForegroundColor Yellow
  exit 1
}

$emccVer = (& $EmccBin --version 2>&1 | Select-Object -First 1)
if ($emccVer -notmatch '6\.0\.10') {
  Write-Host "WARNING: Detected emcc version does not report 6.0.10: $emccVer" -ForegroundColor Yellow
  Write-Host "UE 5.9 requires exact Emscripten 6.0.10. Run Tools\Wasm\setup_emsdk_6_0_10.ps1 if build fails." -ForegroundColor Yellow
} else {
  Write-Host "[check] Emscripten verified: $emccVer" -ForegroundColor Green
}

Write-Host "=================================================================" -ForegroundColor Cyan
Write-Host " Packaging KachiWarsUE for UE 5.9 Wasm ($Config)" -ForegroundColor Cyan
Write-Host " Engine     : $UE59" -ForegroundColor Gray
Write-Host " EMSDK Root : $EmsdkDir" -ForegroundColor Gray
Write-Host " Project    : $UProject" -ForegroundColor Gray
Write-Host " ArchiveDir : $ArchiveDir" -ForegroundColor Gray
Write-Host " DeployDir  : $DeployDir" -ForegroundColor Gray
Write-Host "=================================================================" -ForegroundColor Cyan

if ($Clean -and (Test-Path $ArchiveDir)) {
  Write-Host "[clean] Removing previous archive directory: $ArchiveDir" -ForegroundColor DarkGray
  Remove-Item -Path $ArchiveDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $ArchiveDir | Out-Null

# 3. Build Editor + Wasm binaries via UBT BEFORE RunUAT BuildCookRun.
# Splitting UBT from RunUAT avoids UE 5.9's Global\UnrealBuildTool_Mutex race
# during AutoSDKInfo ValidatePlatforms when -build and -cook run in one UAT call.
$BuildBat = Join-Path $UE59 'Engine\Build\BatchFiles\Build.bat'
function Wait-NoUnrealBuildTool {
  param([int]$MaxSeconds = 15)
  for ($i = 0; $i -lt $MaxSeconds; $i++) {
    $ubt = Get-Process -Name 'UnrealBuildTool' -ErrorAction SilentlyContinue
    if (-not $ubt) { return }
    Start-Sleep -Seconds 1
  }
}

if (-not $SkipBuild) {
  if (-not (Test-Path $BuildBat)) {
    throw "Build.bat not found at $BuildBat"
  }
  $cleanFlag = @()
  if ($Clean) { $cleanFlag += '-Clean' }

  Write-Host "`n[build 1/2] Building KachiWarsEditor (Win64 Development)..." -ForegroundColor Cyan
  & $BuildBat KachiWarsEditor Win64 Development "-Project=$UProject" -NoHotReload -WaitMutex -FromMsBuild @cleanFlag
  if ($LASTEXITCODE -ne 0) {
    throw "KachiWarsEditor Win64 Development build failed with exit code $LASTEXITCODE"
  }
  Wait-NoUnrealBuildTool

  Write-Host "`n[build 2/2] Building KachiWars (Wasm $Config)..." -ForegroundColor Cyan
  & $BuildBat KachiWars Wasm $Config "-Project=$UProject" -NoHotReload -WaitMutex @cleanFlag
  if ($LASTEXITCODE -ne 0) {
    throw "KachiWars Wasm $Config build failed with exit code $LASTEXITCODE"
  }
  Wait-NoUnrealBuildTool
  Start-Sleep -Seconds 2
}

# 4. Run RunUAT.bat BuildCookRun with -skipbuild for Wasm (official UE 5.9 web-deploy flags)
$uatArgs = @(
  'BuildCookRun',
  "-project=$UProject",
  '-noP4',
  '-platform=Wasm',
  "-clientconfig=$Config",
  '-map=/Game/KachiWars/Maps/L_Arena+/Game/KachiWars/Maps/L_Arena_3Lane+/Game/KachiWars/Maps/L_Arena_Skybridge+/Game/KachiWars/Maps/L_Arena_Tropical',
  '-skipbuild',
  ($(if ($SkipCook) { '-skipcook' } else { '-cook' })),
  '-stage',
  '-pak',
  '-iostore',
  '-package',
  '-archive',
  "-archivedirectory=$ArchiveDir",
  '-utf8output',
  '-unattended',
  '-AdditionalCookerOptions=-unattended -nopause -nosplash -nullrhi'
)
if ($Clean) {
  $uatArgs += '-clean'
}

Write-Host "`n[cook/package] Running RunUAT.bat BuildCookRun (-skipbuild)..." -ForegroundColor Cyan
& $RunUAT @uatArgs
if ($LASTEXITCODE -ne 0) {
  throw "RunUAT BuildCookRun failed with exit code $LASTEXITCODE"
}

# 4. Locate packaged Wasm directory inside ArchiveDir
$wasmSourceDir = $null
$searchDirs = @(
  (Join-Path $ArchiveDir 'Wasm'),
  (Join-Path $ArchiveDir 'WasmClient'),
  $ArchiveDir
)
foreach ($sd in $searchDirs) {
  if (Test-Path $sd) {
    $hasWasm = Get-ChildItem -Path $sd -Filter '*.wasm*' -File -ErrorAction SilentlyContinue
    $hasHtml = Get-ChildItem -Path $sd -Filter '*.html' -File -ErrorAction SilentlyContinue
    if ($hasWasm -or $hasHtml) {
      $wasmSourceDir = $sd
      break
    }
  }
}

if (-not $wasmSourceDir) {
  throw "Build succeeded, but no packaged Wasm output (*.html / *.wasm) was found under $ArchiveDir"
}

# 5. Copy packaged output cleanly into Tools\OnlineServer\wasm-dist\
Write-Host "`n[deploy] Copying packaged Wasm build from $wasmSourceDir -> $DeployDir" -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path $DeployDir | Out-Null

# Clean old build artifacts while keeping .gitkeep
Get-ChildItem -Path $DeployDir -Force | Where-Object { $_.Name -ne '.gitkeep' } | Remove-Item -Recurse -Force
Copy-Item -Path (Join-Path $wasmSourceDir '*') -Destination $DeployDir -Recurse -Force

# Ensure index.html exists (UE may emit KachiWars.html or KachiWarsUE.html)
$indexHtml = Join-Path $DeployDir 'index.html'
if (-not (Test-Path $indexHtml)) {
  $firstHtml = Get-ChildItem -Path $DeployDir -Filter '*.html' -File | Select-Object -First 1
  if ($firstHtml) {
    Copy-Item -Path $firstHtml.FullName -Destination $indexHtml -Force
    Write-Host "  Created index.html alias from $($firstHtml.Name)" -ForegroundColor DarkGray
  } else {
    Write-Host "  WARNING: No .html entry point found in $DeployDir!" -ForegroundColor Yellow
  }
}

# Print artifact sizes
Write-Host "`n[summary] Deployed Wasm files in $DeployDir`:" -ForegroundColor Green
Get-ChildItem -Path $DeployDir -File | Where-Object { $_.Name -ne '.gitkeep' } | ForEach-Object {
  $mb = [Math]::Round($_.Length / 1MB, 2)
  Write-Host ("  {0,-42} {1,8} MB" -f $_.Name, $mb) -ForegroundColor Gray
}

Write-Host ""
Write-Host "=================================================================" -ForegroundColor Green
Write-Host " Kachi Wars UE 5.9 Wasm package ready!" -ForegroundColor Green
Write-Host " 1. Start the Online + Wasm server:" -ForegroundColor White
Write-Host "      node `"$ProjectDir\Tools\OnlineServer\server.mjs`"" -ForegroundColor Cyan
Write-Host " 2. Open in a WebGPU-enabled browser (Chrome/Edge/Firefox):" -ForegroundColor White
Write-Host "      http://127.0.0.1:$ServerPort/kachiwar/  (Production: https://www.pcworth.com/kachiwar/)" -ForegroundColor Cyan
Write-Host "=================================================================" -ForegroundColor Green
