<#
.SYNOPSIS
  Build, cook, stage, and archive KachiWarsUE as a Linux Dedicated Server
  (TargetType.Server) or Headless Linux Game Server (-HeadlessGame) for Docker / Agones.

.DESCRIPTION
  1. Auto-detects Unreal Engine 5.9 (including %USERPROFILE%\Epic Games\UE_5.9,
     C:\Program Files\Epic Games\UE_5.9, EGL v2 manifest, and Windows Registry).
  2. Checks whether the detected UE 5.9 installation is an Epic Games Launcher
     binary build (Engine\Build\InstalledBuild.txt) vs. a GitHub source build.
     If Launcher binary build is detected in default Server mode, prints clear
     instructions for:
       - Option A: UE 5.9 GitHub source build or Linux Docker build (`KachiWarsServer.sh`)
       - Option B: Immediate headless Linux Game build (`-HeadlessGame` -> `KachiWars.sh`
         with `-KWDedicatedServer -nullrhi -nosound`, auto-detected by Tools\DedicatedServer\Dockerfile)
  3. Verifies the Linux Cross-Compile Toolchain via:
       RunUAT.bat Turnkey -command=VerifySdk -platform=Linux
  4. Runs RunUAT.bat BuildCookRun with `-platform=Linux -server -noclient
     -serverconfig=Shipping -cook -build -stage -pak -iostore -archive`
     (or `-HeadlessGame` equivalent for Epic Launcher installs).

.USAGE
  # True Linux Dedicated Server (requires UE 5.9 source build):
  powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1
  powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1 -EngineRoot "D:\UE_5.9_Source" -Config Shipping

  # Headless Linux Game Server (works with Epic Games Launcher UE 5.9 + Linux platform):
  powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1 -HeadlessGame -Config Shipping
#>
param(
  [ValidateSet('Shipping', 'Development', 'Test')][string]$Config = 'Shipping',
  [string]$EngineRoot = '',
  [string]$ArchiveDir = '',
  [string]$Maps = '/Game/KachiWars/Maps/L_Arena+/Game/KachiWars/Maps/L_Arena_3Lane+/Game/KachiWars/Maps/L_Arena_Skybridge',
  [switch]$HeadlessGame,
  [switch]$SkipSdkCheck,
  [switch]$SkipCook,
  [switch]$Clean,
  [switch]$Force
)

$ErrorActionPreference = 'Stop'

$ScriptDir  = $PSScriptRoot
$ProjectDir = Split-Path -Parent (Split-Path -Parent $ScriptDir)
$UProject   = Join-Path $ProjectDir 'KachiWarsUE.uproject'

if (-not (Test-Path $UProject)) {
  throw "Could not locate KachiWarsUE.uproject at $UProject"
}

if (-not $ArchiveDir) {
  if ($HeadlessGame) {
    $ArchiveDir = Join-Path $ProjectDir 'Builds\LinuxHeadless'
  } else {
    $ArchiveDir = Join-Path $ProjectDir 'Builds\LinuxServer'
  }
}

# ==============================================================================
# 1. Auto-detect Unreal Engine 5.9 Installation
# ==============================================================================
function Find-UE59Root {
  param([string]$Explicit)

  if ($Explicit) {
    $uat = Join-Path $Explicit 'Engine\Build\BatchFiles\RunUAT.bat'
    if (Test-Path $uat) {
      return (Resolve-Path $Explicit).Path
    }
    throw "RunUAT.bat not found under -EngineRoot '$Explicit'"
  }

  $candidates = @()

  # Optional environment override
  if ($env:UE_5_9_ROOT) { $candidates += $env:UE_5_9_ROOT }
  if ($env:UE_ROOT)     { $candidates += $env:UE_ROOT }

  # Common Epic Games install roots (including %USERPROFILE%\Epic Games\UE_5.9)
  $epicBases = @(
    (Join-Path $env:USERPROFILE 'Epic Games'),
    'C:\Program Files\Epic Games',
    'D:\Epic Games',
    'D:\UnrealEngine'
  )
  foreach ($epicBase in $epicBases) {
    if ($epicBase -and (Test-Path $epicBase)) {
      $dirs = Get-ChildItem -Path $epicBase -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^UE_5\.9' -or $_.Name -match '^UnrealEngine[-_]?5\.9' } |
        Sort-Object Name -Descending
      foreach ($d in $dirs) { $candidates += $d.FullName }
    }
  }

  # Epic Games Launcher v2 manifest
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

  # Windows Registry
  foreach ($rp in @('HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9', 'HKCU:\SOFTWARE\EpicGames\Unreal Engine\5.9')) {
    if (Test-Path $rp) {
      $v = (Get-ItemProperty -Path $rp -ErrorAction SilentlyContinue).InstalledDirectory
      if ($v) { $candidates += $v }
    }
  }

  # Prefer source builds (no InstalledBuild.txt) when multiple UE 5.9 installs exist
  $validRoots = @()
  foreach ($c in ($candidates | Where-Object { $_ } | Select-Object -Unique)) {
    if (Test-Path (Join-Path $c 'Engine\Build\BatchFiles\RunUAT.bat')) {
      $validRoots += $c
    }
  }

  if ($validRoots.Count -eq 0) {
    return $null
  }

  $sourceBuild = $validRoots | Where-Object { -not (Test-Path (Join-Path $_ 'Engine\Build\InstalledBuild.txt')) } | Select-Object -First 1
  if ($sourceBuild -and -not $HeadlessGame) {
    return $sourceBuild
  }
  return ($validRoots | Select-Object -First 1)
}

$UE59 = Find-UE59Root -Explicit $EngineRoot
if (-not $UE59) {
  Write-Host "ERROR: Unreal Engine 5.9 installation not found!" -ForegroundColor Red
  Write-Host "Searched: %USERPROFILE%\Epic Games\UE_5.9, C:\Program Files\Epic Games\UE_5.9, EGL manifest, Registry." -ForegroundColor Yellow
  Write-Host "Pass -EngineRoot `"C:\Path\To\UE_5.9`" explicitly or set `$env:UE_5_9_ROOT." -ForegroundColor Yellow
  exit 1
}

$RunUAT           = Join-Path $UE59 'Engine\Build\BatchFiles\RunUAT.bat'
$IsInstalledBuild = Test-Path (Join-Path $UE59 'Engine\Build\InstalledBuild.txt')
$HasLinuxPlatform = (Test-Path (Join-Path $UE59 'Engine\Binaries\Linux')) -or (Test-Path (Join-Path $UE59 'Engine\Platforms\Linux'))

Write-Host "=================================================================" -ForegroundColor Cyan
Write-Host " KachiWarsUE Linux Dedicated Server Builder (UE 5.9)" -ForegroundColor Cyan
Write-Host " Engine Root     : $UE59" -ForegroundColor Gray
Write-Host " Engine Type     : $(if ($IsInstalledBuild) { 'Epic Launcher Binary Build (InstalledBuild.txt)' } else { 'Source Build (TargetType.Server Supported)' })" -ForegroundColor Gray
Write-Host " Build Mode      : $(if ($HeadlessGame) { 'Headless Linux Game (-KWDedicatedServer -nullrhi)' } else { 'True Linux Dedicated Server (TargetType.Server)' })" -ForegroundColor Gray
Write-Host " Configuration   : $Config" -ForegroundColor Gray
Write-Host " Maps            : $Maps" -ForegroundColor Gray
Write-Host " Archive Dir     : $ArchiveDir" -ForegroundColor Gray
Write-Host "=================================================================" -ForegroundColor Cyan

# ==============================================================================
# 2. Epic Games Launcher Binary Build Guard & Actionable Guidance
# ==============================================================================
if ($IsInstalledBuild -and -not $HeadlessGame -and -not $Force) {
  Write-Host ""
  Write-Host "WARNING: Epic Games Launcher binary build detected at:" -ForegroundColor Yellow
  Write-Host "  $UE59" -ForegroundColor White
  Write-Host ""
  Write-Host "Epic Launcher installed builds do NOT include precompiled Engine Server targets" -ForegroundColor Yellow
  Write-Host "(`TargetType.Server`), so `BuildCookRun -server -noclient` will fail with:" -ForegroundColor Yellow
  Write-Host "  'BuildException: Installed Engine does not support TargetType.Server'" -ForegroundColor DarkYellow
  Write-Host ""
  Write-Host "Choose ONE of these two supported paths for Simso / Kubernetes Agones:" -ForegroundColor Cyan
  Write-Host ""
  Write-Host "  OPTION A — True Linux Dedicated Server (`KachiWarsServer.sh`, Lowest RAM/CPU)" -ForegroundColor Green
  Write-Host "    1) Source Build on Windows (with Linux Cross-Compile Toolchain):" -ForegroundColor White
  Write-Host "         git clone -b 5.9 https://github.com/EpicGames/UnrealEngine.git D:\UE_5.9_Source" -ForegroundColor Gray
  Write-Host "         cd D:\UE_5.9_Source; .\Setup.bat; .\GenerateProjectFiles.bat" -ForegroundColor Gray
  Write-Host "         powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1 -EngineRoot D:\UE_5.9_Source" -ForegroundColor Gray
  Write-Host "    2) OR Linux Docker Source Build (zero local Windows cross-compile setup):" -ForegroundColor White
  Write-Host "         docker run --rm -v `"${ProjectDir}:/workspace`" ghcr.io/epicgames/unreal-engine:dev-5.9 \" -ForegroundColor Gray
  Write-Host "           /home/ue4/UnrealEngine/Engine/Build/BatchFiles/RunUAT.sh BuildCookRun \" -ForegroundColor Gray
  Write-Host "           -project=/workspace/KachiWarsUE.uproject -noP4 -platform=Linux -server -noclient \" -ForegroundColor Gray
  Write-Host "           -serverconfig=$Config -map=$Maps -cook -build -stage -pak -iostore -archive \" -ForegroundColor Gray
  Write-Host "           -archivedirectory=/workspace/Builds/LinuxServer -utf8output -unattended" -ForegroundColor Gray
  Write-Host ""
  Write-Host "  OPTION B — Immediate Headless Linux Game Server (Works with Epic Launcher UE 5.9!)" -ForegroundColor Green
  Write-Host "    1) In Epic Games Launcher -> UE 5.9 -> Options -> enable 'Target Platforms: Linux'." -ForegroundColor White
  Write-Host "    2) Re-run this script with -HeadlessGame:" -ForegroundColor White
  Write-Host "         powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1 -HeadlessGame -Config $Config" -ForegroundColor Cyan
  Write-Host "    3) Package into Docker (Tools\DedicatedServer\Dockerfile auto-detects KachiWars.sh and" -ForegroundColor White
  Write-Host "       runs it with '?listen?KWDedicated=1 -KWDedicatedServer -nullrhi -nosound'!):" -ForegroundColor White
  Write-Host "         docker build -f Tools\DedicatedServer\Dockerfile Builds\LinuxHeadless\Linux -t kachiwars-dedi:latest" -ForegroundColor Cyan
  Write-Host ""
  Write-Host "  (Pass -Force to ignore this check and invoke RunUAT.bat directly.)" -ForegroundColor DarkGray
  exit 2
}

if ($HeadlessGame -and -not $HasLinuxPlatform) {
  Write-Host "WARNING: Linux Target Platform binaries were not found under $UE59\Engine\Binaries\Linux." -ForegroundColor Yellow
  Write-Host "Open Epic Games Launcher -> Library -> UE 5.9 -> Options -> check 'Linux' under Target Platforms." -ForegroundColor Yellow
}

# ==============================================================================
# 3. Verify Linux Cross-Compile SDK via RunUAT Turnkey
# ==============================================================================
if (-not $SkipSdkCheck) {
  Write-Host "`n[1/2] Verifying Linux Cross-Compile SDK via Turnkey..." -ForegroundColor Cyan
  & $RunUAT Turnkey -command=VerifySdk -platform=Linux -unattended -utf8output
  if ($LASTEXITCODE -ne 0) {
    Write-Host ""
    Write-Host "ERROR: Linux SDK verification failed (exit code $LASTEXITCODE)." -ForegroundColor Red
    Write-Host "To install the UE 5.9 Linux Cross-Compile Toolchain automatically, run:" -ForegroundColor Yellow
    Write-Host "  `"$RunUAT`" Turnkey -command=VerifySdk -platform=Linux -UpdateIfNeeded" -ForegroundColor Cyan
    Write-Host "Or download the Linux v25 clang toolchain from Epic Docs and set LINUX_MULTIARCH_ROOT." -ForegroundColor Yellow
    Write-Host "(Pass -SkipSdkCheck to bypass SDK verification.)" -ForegroundColor DarkGray
    exit $LASTEXITCODE
  }
  Write-Host "[check] Linux SDK verified successfully." -ForegroundColor Green
} else {
  Write-Host "`n[1/2] Skipping Linux SDK verification (-SkipSdkCheck)." -ForegroundColor DarkGray
}

# ==============================================================================
# 4. Run RunUAT.bat BuildCookRun for Linux
# ==============================================================================
if ($Clean -and (Test-Path $ArchiveDir)) {
  Write-Host "[clean] Removing previous archive directory: $ArchiveDir" -ForegroundColor DarkGray
  Remove-Item -Path $ArchiveDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $ArchiveDir | Out-Null

$cookFlag = if ($SkipCook) { '-skipcook' } else { '-cook' }

if ($HeadlessGame) {
  $uatArgs = @(
    'BuildCookRun',
    "-project=$UProject",
    '-noP4',
    '-platform=Linux',
    "-clientconfig=$Config",
    "-map=$Maps",
    $cookFlag,
    '-build',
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
} else {
  $uatArgs = @(
    'BuildCookRun',
    "-project=$UProject",
    '-noP4',
    '-platform=Linux',
    '-server',
    '-noclient',
    "-serverconfig=$Config",
    "-map=$Maps",
    $cookFlag,
    '-build',
    '-stage',
    '-pak',
    '-iostore',
    '-archive',
    "-archivedirectory=$ArchiveDir",
    '-utf8output',
    '-unattended',
    '-AdditionalCookerOptions=-unattended -nopause -nosplash -nullrhi'
  )
}

if ($Clean) {
  $uatArgs += '-clean'
}

Write-Host "`n[2/2] Running RunUAT.bat BuildCookRun for Linux ($Config)..." -ForegroundColor Cyan
& $RunUAT @uatArgs
if ($LASTEXITCODE -ne 0) {
  throw "RunUAT BuildCookRun failed with exit code $LASTEXITCODE"
}

# ==============================================================================
# 5. Locate Staged Output & Print Docker Containerization Instructions
# ==============================================================================
$stagedSubDir = $ArchiveDir
foreach ($candidate in @(
  (Join-Path $ArchiveDir 'LinuxServer'),
  (Join-Path $ArchiveDir 'Linux'),
  $ArchiveDir
)) {
  if (Test-Path $candidate) {
    $hasSh = Get-ChildItem -Path $candidate -Filter '*.sh' -File -ErrorAction SilentlyContinue
    if ($hasSh) {
      $stagedSubDir = $candidate
      break
    }
  }
}

Write-Host ""
Write-Host "=================================================================" -ForegroundColor Green
Write-Host " KachiWarsUE Linux Dedicated Server Build Complete!" -ForegroundColor Green
Write-Host " Staged Output : $stagedSubDir" -ForegroundColor White
Write-Host ""
Write-Host " Next Step — Build the Dedicated Server Docker Image:" -ForegroundColor Cyan
Write-Host "   docker build -f `"$ProjectDir\Tools\DedicatedServer\Dockerfile`" `"$stagedSubDir`" -t kachiwars-dedi:latest" -ForegroundColor White
Write-Host ""
Write-Host " Test Locally (with HMAC Auth + Online API):" -ForegroundColor Cyan
Write-Host "   docker run --rm -p 7777:7777/udp -e GAME_PORT=7777 -e KW_ONLINE_API=http://host.docker.internal:8090/kachiwar -e KW_AUTH_SECRET=kachiwars-simso-dev-secret-change-me kachiwars-dedi:latest" -ForegroundColor Gray
Write-Host "=================================================================" -ForegroundColor Green
