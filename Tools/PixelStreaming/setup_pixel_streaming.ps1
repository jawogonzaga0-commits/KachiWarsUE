<#
Kachi Wars — One-time setup for Unreal Engine 5.8 Pixel Streaming 2 Signaling Server & Web Frontend.
Downloads EpicGamesExt/PixelStreamingInfrastructure (UE5.8), applies Kachi Wars MOBA client defaults
(HoveringMouse, right-click menu suppression, Tab/Space key capture), and builds both server & frontend.
#>
$ErrorActionPreference = 'Stop'
$PsDir   = $PSScriptRoot
$WebDir  = Join-Path $PsDir 'WebServers'
$PlayerSrc = Join-Path $PsDir 'player_moba.ts'

if (-not (Get-Command node -ErrorAction SilentlyContinue)) {
  throw "Node.js is required to run the Pixel Streaming 2 Signaling Server. Install Node.js LTS from https://nodejs.org/"
}

if (-not (Test-Path (Join-Path $WebDir 'SignallingWebServer\package.json'))) {
  Write-Host "Cloning official UE 5.8 PixelStreamingInfrastructure..." -ForegroundColor Cyan
  if (Test-Path $WebDir) { Remove-Item $WebDir -Recurse -Force }
  git -c http.sslbackend=openssl clone --depth 1 --branch UE5.8 https://github.com/EpicGamesExt/PixelStreamingInfrastructure.git $WebDir
  Remove-Item (Join-Path $WebDir '.git') -Recurse -Force -ErrorAction SilentlyContinue
}

# Apply Kachi Wars MOBA player config (HoveringMouse + contextmenu block + AutoConnect)
$targetPlayerTs = Join-Path $WebDir 'Frontend\implementations\typescript\src\player.ts'
if (Test-Path $PlayerSrc) {
  Copy-Item $PlayerSrc $targetPlayerTs -Force
}

Write-Host "Installing npm dependencies (this may take 1-2 minutes on first run)..." -ForegroundColor Cyan
Push-Location $WebDir
try {
  npm install --no-audit --no-fund
  if ($LASTEXITCODE -ne 0) { throw "npm install failed with exit code $LASTEXITCODE" }

  Write-Host "Building Common, Signalling, SignallingWebServer, and Web Frontend..." -ForegroundColor Cyan
  npm run build:all:cjs
  if ($LASTEXITCODE -ne 0) { throw "npm run build:all:cjs failed with exit code $LASTEXITCODE" }
}
finally { Pop-Location }

# Write clean portable SignallingWebServer config (port 8080 HTTP + port 8888 streamer WebSocket)
$cfgPath = Join-Path $WebDir 'SignallingWebServer\config.json'
$cfg = @{
  log_folder        = 'logs'
  log_level_console = 'info'
  log_level_file    = 'info'
  streamer_port     = '8888'
  player_port       = '8085'
  sfu_port          = '8889'
  serve             = $true
  http_root         = 'www'
  homepage          = 'player.html'
  https             = $false
  https_port        = 443
  https_redirect    = $false
  rest_api          = $false
  cors              = $true
  cors_allowed_origins = '*'
  log_config        = $true
  stdin             = $false
  console_messages  = 'verbose'
} | ConvertTo-Json -Depth 4
Set-Content -Path $cfgPath -Value $cfg -Encoding UTF8

Write-Host "Pixel Streaming 2 Signaling Server & Frontend ready!" -ForegroundColor Green
