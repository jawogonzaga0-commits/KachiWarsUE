<#
.SYNOPSIS
  Build, cook, stage, and package KachiWarsUE for Linux (`kachiwars-dedi`) as either:
    - Headless Linux Game (`-Mode HeadlessGame`, default on Epic Launcher UE 5.9 Installed Builds)
    - True Linux Dedicated Server (`-Mode DedicatedServer`, requires UE 5.9 GitHub source build)

.DESCRIPTION
  1. Auto-detects Unreal Engine 5.9 (%USERPROFILE%\Epic Games\UE_5.9, C:\Program Files\Epic Games\UE_5.9,
     EGL v2 manifest, Registry) and reads Engine\Config\Linux\Linux_SDK.json (v26_clang-20.1.8-rockylinux8).
  2. Auto-detects Engine\Build\InstalledBuild.txt:
       - Installed Build -> defaults to `-Mode HeadlessGame` (`KachiWars` Linux Development,
         launched by Tools\DedicatedServer\Dockerfile with `?listen?KWDedicated=1 -KWDedicatedServer -nullrhi -nosound`)
         and packages `Builds\KachiWars_LinuxHeadless_UE59.tar.gz`.
       - Source Build    -> defaults to `-Mode DedicatedServer` (`KachiWarsServer` Linux Development)
         and packages `Builds\KachiWars_LinuxServer_UE59.tar.gz`.
  3. Verifies Linux Target Platform binaries (`platform_Linux`) and the UE 5.9 Linux cross-compile
     toolchain (`v26_clang-20.1.8-rockylinux8` via `LINUX_MULTIARCH_ROOT` + RunUAT Turnkey).
  4. Splits UBT compile (`Build.bat`) before `RunUAT.bat BuildCookRun -skipbuild` to avoid UE 5.9's
     `Global\UnrealBuildTool_Mutex` AutoSDK race, cooking all 4 maps (L_Arena, L_Arena_3Lane, L_Arena_Skybridge, L_Arena_Tropical).
  5. Packages the staged Linux output into a ready-to-upload `.tar.gz` archive for `kachiwars-dedi`.

.USAGE
  # Auto mode (HeadlessGame on Epic Launcher UE 5.9, DedicatedServer on source build):
  powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1

  # Explicit Headless Linux Game Server (works with Epic Launcher UE 5.9 + platform_Linux + v26 clang):
  powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1 -Mode HeadlessGame -Config Development

  # True Linux Dedicated Server (requires UE 5.9 source build):
  powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1 -Mode DedicatedServer -EngineRoot "D:\UE_5.9_Source" -Config Development
#>
param(
  [ValidateSet('Auto', 'HeadlessGame', 'DedicatedServer')][string]$Mode = 'Auto',
  # Default to Development: UE 5.9 Linux Shipping headless builds hang before opening
  # UDP 7777 and suppress -log stdout diagnostics; Development opens UDP 7777 reliably.
  [ValidateSet('Shipping', 'Development', 'Test')][string]$Config = 'Development',
  [string]$EngineRoot = '',
  [string]$ArchiveDir = '',
  [string]$TarOutPath = '',
  [string]$Maps = '/Game/KachiWars/Maps/L_Arena+/Game/KachiWars/Maps/L_Arena_3Lane+/Game/KachiWars/Maps/L_Arena_Skybridge+/Game/KachiWars/Maps/L_Arena_Tropical',
  [switch]$HeadlessGame,
  [switch]$SkipSdkCheck,
  [switch]$SkipCook,
  [switch]$SkipTar,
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

$DefaultLinuxToolchain = 'v26_clang-20.1.8-rockylinux8'

# ==============================================================================
# 1. Auto-detect Unreal Engine 5.9 Installation
# ==============================================================================
function Find-UE59Root {
  param(
    [string]$Explicit,
    [bool]$PreferSourceBuild = $false
  )

  if ($Explicit) {
    $uat = Join-Path $Explicit 'Engine\Build\BatchFiles\RunUAT.bat'
    if (Test-Path $uat) {
      return (Resolve-Path $Explicit).Path
    }
    throw "RunUAT.bat not found under -EngineRoot '$Explicit'"
  }

  $candidates = @()

  if ($env:UE_5_9_ROOT) { $candidates += $env:UE_5_9_ROOT }
  if ($env:UE_ROOT)     { $candidates += $env:UE_ROOT }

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

  $validRoots = @()
  foreach ($c in ($candidates | Where-Object { $_ } | Select-Object -Unique)) {
    if (Test-Path (Join-Path $c 'Engine\Build\BatchFiles\RunUAT.bat')) {
      $validRoots += $c
    }
  }

  if ($validRoots.Count -eq 0) {
    return $null
  }

  if ($PreferSourceBuild) {
    $sourceBuild = $validRoots | Where-Object { -not (Test-Path (Join-Path $_ 'Engine\Build\InstalledBuild.txt')) } | Select-Object -First 1
    if ($sourceBuild) {
      return $sourceBuild
    }
  }
  return ($validRoots | Select-Object -First 1)
}

$PreferSource = ($Mode -eq 'DedicatedServer') -and (-not $HeadlessGame)
$UE59 = Find-UE59Root -Explicit $EngineRoot -PreferSourceBuild:$PreferSource
if (-not $UE59) {
  Write-Host "ERROR: Unreal Engine 5.9 installation not found!" -ForegroundColor Red
  Write-Host "Searched: %USERPROFILE%\Epic Games\UE_5.9, C:\Program Files\Epic Games\UE_5.9, EGL manifest, Registry." -ForegroundColor Yellow
  Write-Host "Pass -EngineRoot `"C:\Path\To\UE_5.9`" explicitly or set `$env:UE_5_9_ROOT." -ForegroundColor Yellow
  exit 1
}

$RunUAT           = Join-Path $UE59 'Engine\Build\BatchFiles\RunUAT.bat'
$BuildBat         = Join-Path $UE59 'Engine\Build\BatchFiles\Build.bat'
$IsInstalledBuild = Test-Path (Join-Path $UE59 'Engine\Build\InstalledBuild.txt')

# Resolve exact required Linux cross-compile toolchain from Engine\Config\Linux\Linux_SDK.json
$RequiredLinuxToolchain = $DefaultLinuxToolchain
$LinuxSdkJsonPath = Join-Path $UE59 'Engine\Config\Linux\Linux_SDK.json'
if (Test-Path $LinuxSdkJsonPath) {
  try {
    $sdkJson = Get-Content -LiteralPath $LinuxSdkJsonPath -Raw | ConvertFrom-Json
    if ($sdkJson.MainVersion) {
      $RequiredLinuxToolchain = $sdkJson.MainVersion
    }
  } catch {}
}
$ToolchainDownloadUrl = "https://cdn.unrealengine.com/CrossToolchain_Linux/${RequiredLinuxToolchain}.exe"

# Resolve effective build mode (Installed Build defaults to HeadlessGame; Source Build defaults to DedicatedServer)
$EffectiveMode = $Mode
if ($HeadlessGame) {
  $EffectiveMode = 'HeadlessGame'
} elseif ($Mode -eq 'Auto') {
  $EffectiveMode = if ($IsInstalledBuild) { 'HeadlessGame' } else { 'DedicatedServer' }
}
$IsHeadlessGame = ($EffectiveMode -eq 'HeadlessGame')

if (-not $ArchiveDir) {
  $ArchiveDir = if ($IsHeadlessGame) {
    Join-Path $ProjectDir 'Builds\LinuxHeadless'
  } else {
    Join-Path $ProjectDir 'Builds\LinuxServer'
  }
}

if (-not $TarOutPath) {
  $TarOutPath = if ($IsHeadlessGame) {
    Join-Path $ProjectDir 'Builds\KachiWars_LinuxHeadless_UE59.tar.gz'
  } else {
    Join-Path $ProjectDir 'Builds\KachiWars_LinuxServer_UE59.tar.gz'
  }
}

$RequiredTargetFile = if ($Config -eq 'Shipping') {
  Join-Path $UE59 'Engine\Binaries\Linux\UnrealGame-Linux-Shipping.target'
} else {
  Join-Path $UE59 'Engine\Binaries\Linux\UnrealGame.target'
}
# UE 5.9 Launcher builds put platform-extension editor modules in Binaries\Win64\<Platform>\; older builds used Binaries\Win64\
$LinuxTargetPlatformDll = @(
  (Join-Path $UE59 'Engine\Binaries\Win64\Linux\UnrealEditor-LinuxTargetPlatform.dll'),
  (Join-Path $UE59 'Engine\Binaries\Win64\UnrealEditor-LinuxTargetPlatform.dll')
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $LinuxTargetPlatformDll) { $LinuxTargetPlatformDll = Join-Path $UE59 'Engine\Binaries\Win64\Linux\UnrealEditor-LinuxTargetPlatform.dll' }
$HasLinuxPlatform = (Test-Path $RequiredTargetFile) -and (Test-Path $LinuxTargetPlatformDll)

Write-Host "=================================================================" -ForegroundColor Cyan
Write-Host " KachiWarsUE Linux Dedicated Server Builder (UE 5.9)" -ForegroundColor Cyan
Write-Host " Engine Root     : $UE59" -ForegroundColor Gray
Write-Host " Engine Type     : $(if ($IsInstalledBuild) { 'Epic Launcher Installed Build (InstalledBuild.txt)' } else { 'Source Build (TargetType.Server Supported)' })" -ForegroundColor Gray
Write-Host " Build Mode      : $(if ($IsHeadlessGame) { 'HeadlessGame (KachiWars -KWDedicatedServer -nullrhi)' } else { 'DedicatedServer (KachiWarsServer / TargetType.Server)' })" -ForegroundColor Gray
Write-Host " Configuration   : $Config" -ForegroundColor Gray
Write-Host " Linux Toolchain : $RequiredLinuxToolchain" -ForegroundColor Gray
Write-Host " Maps            : $Maps" -ForegroundColor Gray
Write-Host " Archive Dir     : $ArchiveDir" -ForegroundColor Gray
Write-Host " Tarball Output  : $(if ($SkipTar) { '<skipped>' } else { $TarOutPath })" -ForegroundColor Gray
Write-Host "=================================================================" -ForegroundColor Cyan

# ==============================================================================
# 2. Installed Build & Linux Target Platform Pre-Flight Checks
# ==============================================================================
if ($IsInstalledBuild -and -not $IsHeadlessGame -and -not $Force) {
  Write-Host ""
  Write-Host "ERROR: -Mode DedicatedServer requested on an Epic Games Launcher Installed Build:" -ForegroundColor Red
  Write-Host "  $UE59" -ForegroundColor White
  Write-Host ""
  Write-Host "Epic Launcher installed builds do NOT include precompiled Server targets (TargetType.Server)." -ForegroundColor Yellow
  Write-Host ""
  Write-Host "  OPTION A — Headless Linux Game Server (Works with Epic Launcher UE 5.9!)" -ForegroundColor Green
  Write-Host "    1) Epic Games Launcher -> Library -> UE 5.9 -> Options -> check 'Linux' (platform_Linux)." -ForegroundColor White
  Write-Host "    2) Install UE 5.9 Linux Cross-Compile Toolchain ($RequiredLinuxToolchain):" -ForegroundColor White
  Write-Host "         $ToolchainDownloadUrl" -ForegroundColor Cyan
  Write-Host "    3) Run:" -ForegroundColor White
  Write-Host "         powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1 -Mode HeadlessGame -Config $Config" -ForegroundColor Cyan
  Write-Host ""
  Write-Host "  OPTION B — True Linux Dedicated Server (KachiWarsServer.sh, requires UE 5.9 source build)" -ForegroundColor Green
  Write-Host "    1) On Windows with UE 5.9 source tree (~300 GB free):" -ForegroundColor White
  Write-Host "         powershell -ExecutionPolicy Bypass -File Tools\DedicatedServer\build_linux_server.ps1 -Mode DedicatedServer -EngineRoot D:\UE_5.9_Source -Config $Config" -ForegroundColor Gray
  Write-Host "    2) OR on a Linux build host (e.g. pcw-ai-web) using Tools\DedicatedServer\build_on_pcw_linux.sh" -ForegroundColor White
  Write-Host "    3) OR via Epic's Linux dev container (requires GHCR login with read:packages PAT):" -ForegroundColor White
  Write-Host "         docker run --rm -v `"${ProjectDir}:/workspace`" ghcr.io/epicgames/unreal-engine:dev-5.9 \" -ForegroundColor Gray
  Write-Host "           /home/ue4/UnrealEngine/Engine/Build/BatchFiles/RunUAT.sh BuildCookRun \" -ForegroundColor Gray
  Write-Host "           -project=/workspace/KachiWarsUE.uproject -noP4 -platform=Linux -server -noclient \" -ForegroundColor Gray
  Write-Host "           -serverconfig=$Config -map=$Maps -cook -build -stage -pak -iostore -archive \" -ForegroundColor Gray
  Write-Host "           -archivedirectory=/workspace/Builds/LinuxServer -utf8output -unattended" -ForegroundColor Gray
  Write-Host ""
  Write-Host "  (Pass -Force to ignore this guard.)" -ForegroundColor DarkGray
  exit 2
}

if ($IsInstalledBuild -and $IsHeadlessGame -and -not $HasLinuxPlatform -and -not $Force) {
  Write-Host ""
  Write-Host "ERROR: UE 5.9 Linux Target Platform component ('platform_Linux') is not installed." -ForegroundColor Red
  if (-not (Test-Path $RequiredTargetFile)) {
    Write-Host "  Missing: $RequiredTargetFile" -ForegroundColor Yellow
  }
  if (-not (Test-Path $LinuxTargetPlatformDll)) {
    Write-Host "  Missing: $LinuxTargetPlatformDll" -ForegroundColor Yellow
  }
  Write-Host ""
  Write-Host "Install it in Epic Games Launcher:" -ForegroundColor Cyan
  Write-Host "  Epic Games Launcher -> Library -> UE 5.9 -> Options -> check 'Target Platforms: Linux' -> Apply" -ForegroundColor White
  Write-Host "Then install the UE 5.9 Linux cross-compile toolchain ($RequiredLinuxToolchain):" -ForegroundColor Cyan
  Write-Host "  $ToolchainDownloadUrl" -ForegroundColor White
  Write-Host "(Pass -Force to bypass this check.)" -ForegroundColor DarkGray
  exit 3
}

# ==============================================================================
# 3. Verify Linux Cross-Compile SDK (v26_clang-20.1.8-rockylinux8)
# ==============================================================================
if (-not $SkipSdkCheck) {
  Write-Host "`n[1/4] Verifying Linux Cross-Compile SDK ($RequiredLinuxToolchain)..." -ForegroundColor Cyan

  $sdkRoot = $env:LINUX_MULTIARCH_ROOT
  if (-not $sdkRoot) {
    $inTreeSdk = Join-Path $UE59 "Engine\Extras\ThirdPartyNotUE\SDKs\HostWin64\Linux_x64\$RequiredLinuxToolchain"
    if (Test-Path $inTreeSdk) {
      $sdkRoot = $inTreeSdk
    }
  }

  if (-not $sdkRoot -or -not (Test-Path $sdkRoot)) {
    Write-Host "ERROR: LINUX_MULTIARCH_ROOT is not set and no in-tree Linux SDK was found." -ForegroundColor Red
    Write-Host "Download & install the exact UE 5.9 Linux cross-compile toolchain ($RequiredLinuxToolchain):" -ForegroundColor Yellow
    Write-Host "  $ToolchainDownloadUrl" -ForegroundColor Cyan
    Write-Host "After installing, restart your terminal (or set `$env:LINUX_MULTIARCH_ROOT) and re-run." -ForegroundColor Yellow
    Write-Host "(Pass -SkipSdkCheck to bypass SDK verification.)" -ForegroundColor DarkGray
    exit 4
  }

  $verFile = Join-Path $sdkRoot 'ToolchainVersion.txt'
  if (Test-Path $verFile) {
    $installedVer = (Get-Content -LiteralPath $verFile -TotalCount 1).Trim()
    if ($installedVer -and ($installedVer -ne $RequiredLinuxToolchain)) {
      Write-Host "WARNING: Found Linux toolchain '$installedVer' at '$sdkRoot', but UE 5.9 requires '$RequiredLinuxToolchain'." -ForegroundColor Yellow
      Write-Host "  Download: $ToolchainDownloadUrl" -ForegroundColor Cyan
    } else {
      Write-Host "[sdk] Detected $installedVer at $sdkRoot" -ForegroundColor Gray
    }
  }

  & $RunUAT Turnkey -command=VerifySdk -platform=Linux -unattended -utf8output
  if ($LASTEXITCODE -ne 0) {
    Write-Host ""
    Write-Host "ERROR: Linux SDK verification failed (exit code $LASTEXITCODE)." -ForegroundColor Red
    Write-Host "Install the exact UE 5.9 Linux cross-compile toolchain ($RequiredLinuxToolchain):" -ForegroundColor Yellow
    Write-Host "  $ToolchainDownloadUrl" -ForegroundColor Cyan
    Write-Host "Or run Turnkey auto-install:" -ForegroundColor Yellow
    Write-Host "  `"$RunUAT`" Turnkey -command=VerifySdk -platform=Linux -UpdateIfNeeded" -ForegroundColor Cyan
    Write-Host "(Pass -SkipSdkCheck to bypass SDK verification.)" -ForegroundColor DarkGray
    exit $LASTEXITCODE
  }
  Write-Host "[sdk] Linux SDK verified successfully." -ForegroundColor Green
} else {
  Write-Host "`n[1/4] Skipping Linux SDK verification (-SkipSdkCheck)." -ForegroundColor DarkGray
}

# ==============================================================================
# 4. Split UBT Compile via Build.bat (Avoids UE 5.9 AutoSDK UBT Mutex Race)
# ==============================================================================
if (-not (Test-Path $BuildBat)) {
  throw "Build.bat not found at $BuildBat"
}

$UbtTarget = if ($IsHeadlessGame) { 'KachiWars' } else { 'KachiWarsServer' }
$ubtArgs = @($UbtTarget, 'Linux', $Config, "-Project=$UProject", '-NoHotReload', '-WaitMutex')
if ($Clean) {
  $ubtArgs += '-Clean'
}

Write-Host "`n[2/4] Building $UbtTarget Linux $Config via Build.bat..." -ForegroundColor Cyan
& $BuildBat @ubtArgs
if ($LASTEXITCODE -ne 0) {
  throw "$UbtTarget Linux $Config build failed with exit code $LASTEXITCODE"
}

# Ensure UnrealBuildTool releases Global\UnrealBuildTool_Mutex before RunUAT starts
for ($i = 0; $i -lt 15; $i++) {
  if (-not (Get-Process -Name 'UnrealBuildTool' -ErrorAction SilentlyContinue)) { break }
  Start-Sleep -Seconds 1
}
Start-Sleep -Seconds 2

# ==============================================================================
# 5. Cook, Stage, Pak, and Archive via RunUAT BuildCookRun -skipbuild
# ==============================================================================
if ($Clean -and (Test-Path $ArchiveDir)) {
  Write-Host "[clean] Removing previous archive directory: $ArchiveDir" -ForegroundColor DarkGray
  Remove-Item -Path $ArchiveDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $ArchiveDir | Out-Null

$cookFlag = if ($SkipCook) { '-skipcook' } else { '-cook' }

if ($IsHeadlessGame) {
  $uatArgs = @(
    'BuildCookRun',
    "-project=$UProject",
    '-noP4',
    '-platform=Linux',
    "-clientconfig=$Config",
    "-map=$Maps",
    '-skipbuild',
    $cookFlag,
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
    '-skipbuild',
    $cookFlag,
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
  $uatArgs += '-cleanstage'
}

Write-Host "`n[3/4] Running RunUAT.bat BuildCookRun -skipbuild for Linux ($EffectiveMode / $Config)..." -ForegroundColor Cyan
& $RunUAT @uatArgs
if ($LASTEXITCODE -ne 0) {
  throw "RunUAT BuildCookRun failed with exit code $LASTEXITCODE"
}

# ==============================================================================
# 6. Locate Staged Output & Package Tarball Ready for kachiwars-dedi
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

# Clean any transient runtime Saved logs from staged directory before archiving
$savedInStage = Join-Path $stagedSubDir 'KachiWarsUE\Saved'
if (Test-Path $savedInStage) {
  Remove-Item -Path $savedInStage -Recurse -Force -ErrorAction SilentlyContinue
}

$tarSummary = '<skipped>'
if (-not $SkipTar) {
  Write-Host "`n[4/4] Packaging $TarOutPath from $stagedSubDir..." -ForegroundColor Cyan
  $tarExe = Get-Command 'tar.exe' -ErrorAction SilentlyContinue
  if (-not $tarExe) {
    throw "tar.exe not found on PATH; cannot create $TarOutPath (re-run with -SkipTar to keep staged folder only)."
  }
  $tarParent = Split-Path -Parent $TarOutPath
  if ($tarParent) { New-Item -ItemType Directory -Force -Path $tarParent | Out-Null }
  if (Test-Path $TarOutPath) { Remove-Item -LiteralPath $TarOutPath -Force }

  & $tarExe.Source -czf $TarOutPath `
    --exclude='*.debug' `
    --exclude='*.sym' `
    --exclude='KachiWarsUE/Saved' `
    --exclude='Engine/Content/SlateDebug' `
    --exclude='*libVkLayer_*.so*' `
    -C $stagedSubDir .
  if ($LASTEXITCODE -ne 0) {
    throw "tar.exe failed with exit code $LASTEXITCODE while creating $TarOutPath"
  }

  $tarInfo = Get-Item -LiteralPath $TarOutPath
  $tarHash = (Get-FileHash -LiteralPath $TarOutPath -Algorithm SHA256).Hash.ToLowerInvariant()
  $tarSummary = "{0} ({1:N1} MB, sha256:{2})" -f $tarInfo.FullName, ($tarInfo.Length / 1MB), $tarHash
} else {
  Write-Host "`n[4/4] Skipping tarball creation (-SkipTar)." -ForegroundColor DarkGray
}

Write-Host ""
Write-Host "=================================================================" -ForegroundColor Green
Write-Host " KachiWarsUE Linux Build Complete ($EffectiveMode / $Config)" -ForegroundColor Green
Write-Host " Staged Output : $stagedSubDir" -ForegroundColor White
Write-Host " Tarball       : $tarSummary" -ForegroundColor White
Write-Host ""
Write-Host " Next Step — Build the kachiwars-dedi Docker Image:" -ForegroundColor Cyan
Write-Host "   docker build -f `"$ProjectDir\Tools\DedicatedServer\Dockerfile`" `"$stagedSubDir`" -t kachiwars-dedi:latest" -ForegroundColor White
Write-Host ""
Write-Host " Run Production kachiwars-dedi (Open Room Browser + Cross-Play on UDP 7777):" -ForegroundColor Cyan
Write-Host "   docker run -d --name kachiwars-dedi --restart unless-stopped -p 7777:7777/udp \" -ForegroundColor Gray
Write-Host "     -e GAME_PORT=7777 -e MAP_PATH=/Game/KachiWars/Maps/L_Arena \" -ForegroundColor Gray
Write-Host "     -e KW_ONLINE_API=https://game.pcworth.com -e KW_PUBLIC_ENDPOINT=222.127.105.14:7777 \" -ForegroundColor Gray
Write-Host "     -e KW_ROOM_ID=kw-ded-7777 -e KW_ROOM_NAME=PC_Worth_Dedicated_Arena \" -ForegroundColor Gray
Write-Host "     -e KW_AUTH_SECRET=<same-secret-as-kachiwars-web> kachiwars-dedi:latest" -ForegroundColor Gray
Write-Host "=================================================================" -ForegroundColor Green
