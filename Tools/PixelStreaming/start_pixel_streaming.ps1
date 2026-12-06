<#
Kachi Wars — Start Pixel Streaming 2 (Signaling Web Server + UE 5.8 Game Streamer).

Usage:
  .\Tools\PixelStreaming\start_pixel_streaming.ps1
  .\Tools\PixelStreaming\start_pixel_streaming.ps1 -HttpPort 8080 -StreamerPort 8888 -Res 1920x1080 -Offscreen
  .\Tools\PixelStreaming\start_pixel_streaming.ps1 -Map /Game/KachiWars/Maps/L_Arena_3Lane -UseEditor
#>
param(
  [int]$HttpPort = 8085,
  [int]$StreamerPort = 8888,
  [string]$Res = '1600x900',
  [string]$Map = '/Game/KachiWars/Maps/L_Arena',
  [switch]$Offscreen,
  [switch]$UseEditor,
  [switch]$NoBrowser,
  [string]$ExtraGameArgs = ''
)

$ErrorActionPreference = 'Stop'
$PsDir     = $PSScriptRoot
$Project   = Split-Path -Parent (Split-Path -Parent $PsDir)
$UProject  = Join-Path $Project 'KachiWarsUE.uproject'
$WebDir    = Join-Path $PsDir 'WebServers'
$ServerDir = Join-Path $WebDir 'SignallingWebServer'
$ServerJs  = Join-Path $ServerDir 'dist\index.js'
$WwwDir    = Join-Path $ServerDir 'www'
$EngineExe = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
$PkgExe    = Join-Path $Project 'Builds\Windows\KachiWars.exe'

# Auto-run setup if SignallingWebServer isn't built yet
if (-not (Test-Path $ServerJs) -or -not (Test-Path (Join-Path $WwwDir 'player.html'))) {
  & (Join-Path $PsDir 'setup_pixel_streaming.ps1')
}

# Detect local LAN IPv4 so friends on the same Wi-Fi/LAN can also play in their browser
$lanIp = (Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue |
  Where-Object { $_.IPAddress -notlike '127.*' -and $_.IPAddress -notlike '169.254.*' -and $_.PrefixOrigin -ne 'WellKnown' } |
  Select-Object -First 1 -ExpandProperty IPAddress)

$resParts = $Res.Split('x')
$resX = $resParts[0]
$resY = $resParts[1]

Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "  KACHI WARS — PIXEL STREAMING 2 WEB SERVER" -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "  Local Browser URL : http://localhost:$HttpPort" -ForegroundColor Green
if ($lanIp) {
  Write-Host "  LAN Browser URL   : http://$lanIp`:$HttpPort" -ForegroundColor Green
}
Write-Host "  Streamer WS Port  : ws://127.0.0.1:$StreamerPort" -ForegroundColor Gray
Write-Host "  Resolution        : ${resX}x${resY} (H.264 Ultra-Low Latency, Hovering Mouse)" -ForegroundColor Gray
Write-Host "  Press Ctrl+C in this window to stop both Server and Game." -ForegroundColor Yellow
Write-Host "============================================================" -ForegroundColor Cyan

# Start Signaling Web Server (relative paths inside WorkingDirectory avoid space-splitting in Start-Process)
$nodeArgs = @(
  'dist\index.js',
  '--serve',
  '--http_root', 'www',
  '--homepage', 'player.html',
  '--player_port', "$HttpPort",
  '--streamer_port', "$StreamerPort",
  '--console_messages', 'basic',
  '--log_config'
)
$serverProc = Start-Process -FilePath 'node' -ArgumentList $nodeArgs -WorkingDirectory $ServerDir -NoNewWindow -PassThru
Start-Sleep -Seconds 2

# Launch UE 5.8 Kachi Wars with PixelStreaming2 auto-streaming enabled
# (-httpproxy="" prevents UE WindowsPlatformHttp from routing loopback 127.0.0.1 through any OS HTTP proxy)
$psArgs = @(
  '-AudioMixer',
  "-ResX=$resX",
  "-ResY=$resY",
  '-httpproxy=""',
  '-PixelStreamingAutoStartStream=true',
  "-PixelStreamingConnectionURL=ws://127.0.0.1:$StreamerPort",
  '-PixelStreamingID=KachiWars',
  '-PixelStreamingEncoderCodec=H264'
)
if ($Offscreen) {
  $psArgs += '-RenderOffScreen'
} else {
  $psArgs += '-windowed'
}
if ($ExtraGameArgs) {
  $psArgs += ($ExtraGameArgs -split '\s+' | Where-Object { $_ })
}

$usePkg = (-not $UseEditor) -and (Test-Path $PkgExe)
if ($usePkg) {
  Write-Host "Launching packaged KachiWars.exe with Pixel Streaming 2..." -ForegroundColor Cyan
  $gameArgs = @($Map) + $psArgs
  $gameProc = Start-Process -FilePath $PkgExe -ArgumentList $gameArgs -PassThru
} else {
  Write-Host "Launching UE 5.8 (-game) with Pixel Streaming 2..." -ForegroundColor Cyan
  $gameArgs = @("`"$UProject`"", $Map, '-game', '-nosplash') + $psArgs
  $gameProc = Start-Process -FilePath $EngineExe -ArgumentList $gameArgs -PassThru
}

if (-not $NoBrowser) {
  Start-Sleep -Seconds 5
  Start-Process "http://localhost:$HttpPort/?HoveringMouse=true&AutoConnect=true&AutoPlayVideo=true&MatchViewportRes=false"
}

try {
  Wait-Process -Id $gameProc.Id
}
finally {
  Write-Host "Stopping Pixel Streaming 2 Signaling Server & Game..." -ForegroundColor Yellow
  if ($serverProc -and -not $serverProc.HasExited) { Stop-Process -Id $serverProc.Id -Force -ErrorAction SilentlyContinue }
  if ($gameProc -and -not $gameProc.HasExited) { Stop-Process -Id $gameProc.Id -Force -ErrorAction SilentlyContinue }
}
