<#
.SYNOPSIS
  Automates Epic Games' official UE 5.9 Wasm setup guide (k8z03) on Windows:
    1. Clones emsdk to C:\emsdk (configurable via -EmsdkDir)
    2. Installs & activates exact Emscripten 6.0.10 required by UE 5.9
    3. Sets User environment variables WASM_EMSDK_ROOT and Wasm_EMSDK_ROOT
    4. Detects UE 5.9 and runs RunUAT.bat Turnkey -command=VerifySdk -platform=Wasm
       (or prints clear Epic Games Launcher instructions if only UE 5.8 is installed)

.USAGE
  powershell -ExecutionPolicy Bypass -File Tools\Wasm\setup_emsdk_6_0_10.ps1
  powershell -ExecutionPolicy Bypass -File Tools\Wasm\setup_emsdk_6_0_10.ps1 -EmsdkDir D:\emsdk
#>
param(
  [string]$EmsdkDir = 'C:\emsdk',
  [string]$EmsdkVersion = '6.0.10',
  [string]$UE59Root = '',
  [switch]$SkipVerifySdk
)

$ErrorActionPreference = 'Stop'

function Find-UE59Install {
  param([string]$ExplicitRoot)

  if ($ExplicitRoot) {
    if (Test-Path (Join-Path $ExplicitRoot 'Engine\Build\BatchFiles\RunUAT.bat')) {
      return $ExplicitRoot
    }
    throw "Specified -UE59Root does not contain Engine\Build\BatchFiles\RunUAT.bat: $ExplicitRoot"
  }

  $candidates = @()

  # Check standard Epic Games Launcher v1 & v2 install directories
  $epicBases = @(
    'C:\Program Files\Epic Games',
    (Join-Path $env:USERPROFILE 'Epic Games')
  )
  foreach ($epicBase in $epicBases) {
    if (Test-Path $epicBase) {
      $dirs = Get-ChildItem -Path $epicBase -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^UE_5\.9' } |
        Sort-Object Name -Descending
      foreach ($d in $dirs) {
        $candidates += $d.FullName
      }
    }
  }

  # Check Epic Games Launcher v2 installations.jsonl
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

  # Check Epic Games registry entries for 5.9
  $regPaths = @(
    'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9',
    'HKCU:\SOFTWARE\EpicGames\Unreal Engine\5.9'
  )
  foreach ($rp in $regPaths) {
    if (Test-Path $rp) {
      $val = (Get-ItemProperty -Path $rp -ErrorAction SilentlyContinue).InstalledDirectory
      if ($val) { $candidates += $val }
    }
  }

  foreach ($c in ($candidates | Select-Object -Unique)) {
    if (Test-Path (Join-Path $c 'Engine\Build\BatchFiles\RunUAT.bat')) {
      return $c
    }
  }

  return $null
}

Write-Host "=================================================================" -ForegroundColor Cyan
Write-Host " Kachi Wars UE — Emscripten $EmsdkVersion & UE 5.9 Wasm SDK Setup" -ForegroundColor Cyan
Write-Host " Guide: dev.epicgames.com/community/learning/tutorials/k8z03" -ForegroundColor DarkGray
Write-Host "=================================================================" -ForegroundColor Cyan

# 1. Verify git is available
if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
  throw "Git is required to clone emsdk. Install Git for Windows from https://git-scm.com/download/win"
}

$EmsdkDir = [System.IO.Path]::GetFullPath($EmsdkDir)
$EmsdkBat = Join-Path $EmsdkDir 'emsdk.bat'

# 2. Clone or update emsdk
if (-not (Test-Path $EmsdkBat)) {
  Write-Host "`n[1/4] Cloning emscripten-core/emsdk into $EmsdkDir..." -ForegroundColor Cyan
  $parentDir = Split-Path -Parent $EmsdkDir
  if ($parentDir -and -not (Test-Path $parentDir)) {
    New-Item -ItemType Directory -Force -Path $parentDir | Out-Null
  }
  & git -c http.sslBackend=openssl clone https://github.com/emscripten-core/emsdk.git $EmsdkDir
  if ($LASTEXITCODE -ne 0) {
    throw "git clone emsdk failed with exit code $LASTEXITCODE"
  }
} else {
  Write-Host "`n[1/4] Existing emsdk detected at $EmsdkDir; updating repository..." -ForegroundColor Cyan
  Push-Location $EmsdkDir
  try {
    & git -c http.sslBackend=openssl pull --ff-only
    if ($LASTEXITCODE -ne 0) {
      Write-Host "Warning: git pull returned $LASTEXITCODE; continuing with existing emsdk checkout." -ForegroundColor Yellow
    }
  } finally {
    Pop-Location
  }
}

# 3. Install & activate exact Emscripten 6.0.10
Write-Host "`n[2/4] Installing and activating Emscripten $EmsdkVersion (exact UE 5.9 requirement)..." -ForegroundColor Cyan
Push-Location $EmsdkDir
try {
  & $EmsdkBat install $EmsdkVersion
  if ($LASTEXITCODE -ne 0) {
    throw "emsdk install $EmsdkVersion failed with exit code $LASTEXITCODE"
  }

  & $EmsdkBat activate $EmsdkVersion --permanent
  if ($LASTEXITCODE -ne 0) {
    throw "emsdk activate $EmsdkVersion failed with exit code $LASTEXITCODE"
  }
} finally {
  Pop-Location
}

# Verify emcc reports 6.0.10 (Emscripten 6.x ships emcc.exe on Windows; older builds use emcc.bat)
$EmccBin = @(
  (Join-Path $EmsdkDir 'upstream\emscripten\emcc.exe'),
  (Join-Path $EmsdkDir 'upstream\emscripten\emcc.bat')
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if ($EmccBin) {
  $emccVer = (& $EmccBin --version 2>&1 | Select-Object -First 1)
  Write-Host "  Verified emcc: $emccVer" -ForegroundColor Green
  if ($emccVer -notmatch [regex]::Escape($EmsdkVersion)) {
    Write-Host "  Warning: Expected Emscripten $EmsdkVersion in emcc --version output." -ForegroundColor Yellow
  }
} else {
  Write-Host "  Warning: Could not locate emcc.exe or emcc.bat under $EmsdkDir\upstream\emscripten." -ForegroundColor Yellow
}

# 4. Set both WASM_EMSDK_ROOT and Wasm_EMSDK_ROOT user environment variables
Write-Host "`n[3/4] Setting User environment variables WASM_EMSDK_ROOT and Wasm_EMSDK_ROOT..." -ForegroundColor Cyan
[Environment]::SetEnvironmentVariable('WASM_EMSDK_ROOT', $EmsdkDir, 'User')
[Environment]::SetEnvironmentVariable('Wasm_EMSDK_ROOT', $EmsdkDir, 'User')
$env:WASM_EMSDK_ROOT = $EmsdkDir
$env:Wasm_EMSDK_ROOT = $EmsdkDir
Write-Host "  WASM_EMSDK_ROOT = $EmsdkDir" -ForegroundColor Green
Write-Host "  Wasm_EMSDK_ROOT = $EmsdkDir" -ForegroundColor Green
Write-Host "  (Restart Unreal Editor / open terminals to pick up new User env vars.)" -ForegroundColor DarkGray

# 5. Detect UE 5.9 and run Turnkey VerifySdk
Write-Host "`n[4/4] Checking for Unreal Engine 5.9 installation..." -ForegroundColor Cyan
$ue59 = Find-UE59Install -ExplicitRoot $UE59Root

if ($ue59) {
  Write-Host "  Found Unreal Engine 5.9 at: $ue59" -ForegroundColor Green
  if (-not $SkipVerifySdk) {
    $runUat = Join-Path $ue59 'Engine\Build\BatchFiles\RunUAT.bat'
    Write-Host "  Running: RunUAT.bat Turnkey -command=VerifySdk -platform=Wasm" -ForegroundColor Cyan
    & $runUat Turnkey -command=VerifySdk -platform=Wasm
    if ($LASTEXITCODE -ne 0) {
      Write-Host "`nTurnkey VerifySdk reported exit code $LASTEXITCODE." -ForegroundColor Yellow
      Write-Host "Ensure the Wasm target platform is installed in UE 5.9 via Epic Games Launcher -> Options." -ForegroundColor Yellow
      exit $LASTEXITCODE
    }
    Write-Host "`n[OK] Emscripten $EmsdkVersion and UE 5.9 Wasm SDK verified successfully!" -ForegroundColor Green
    Write-Host "Next step: Run Tools\Wasm\package_wasm.ps1 to package KachiWarsUE for the browser." -ForegroundColor Cyan
  } else {
    Write-Host "  Skipped Turnkey VerifySdk (-SkipVerifySdk)." -ForegroundColor DarkGray
  }
} else {
  $has58 = Test-Path 'C:\Program Files\Epic Games\UE_5.8'
  Write-Host ""
  Write-Host "=================================================================" -ForegroundColor Yellow
  Write-Host " Emscripten $EmsdkVersion is installed and WASM_EMSDK_ROOT is configured!" -ForegroundColor Green
  if ($has58) {
    Write-Host " However, only UE 5.8 was detected — UE 5.9 is REQUIRED for Web/Wasm." -ForegroundColor Yellow
  } else {
    Write-Host " Unreal Engine 5.9 was not detected in C:\Program Files\Epic Games\." -ForegroundColor Yellow
  }
  Write-Host "=================================================================" -ForegroundColor Yellow
  Write-Host ""
  Write-Host "How to install Unreal Engine 5.9 (Preview / Release):" -ForegroundColor Cyan
  Write-Host "  1. Open the Epic Games Launcher -> Unreal Engine -> Library."
  Write-Host "  2. Click '+' next to Engine Versions and choose 5.9 (Preview or Release)."
  Write-Host "  3. Click Options on the 5.9 install and ensure 'Target Platforms -> Wasm' is checked."
  Write-Host "  4. Once installed, re-run this script to verify the SDK:"
  Write-Host "       powershell -ExecutionPolicy Bypass -File Tools\Wasm\setup_emsdk_6_0_10.ps1" -ForegroundColor White
  Write-Host "  5. Then package KachiWarsUE for Wasm:"
  Write-Host "       powershell -ExecutionPolicy Bypass -File Tools\Wasm\package_wasm.ps1" -ForegroundColor White
  Write-Host ""
}
