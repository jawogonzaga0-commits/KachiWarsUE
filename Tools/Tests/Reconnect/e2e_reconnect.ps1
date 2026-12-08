$ErrorActionPreference = 'Continue'
$P = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path; $U = "$P\KachiWarsUE.uproject"
$E = Join-Path $env:USERPROFILE 'Epic Games\UE_5.9\Engine\Binaries\Win64'
$D = Join-Path $env:TEMP 'kw_reconnect_e2e'; New-Item -ItemType Directory -Force -Path $D | Out-Null; $Api = 'http://127.0.0.1:18190'
$Lock = "$P\Saved\kw.lock"
if (Get-Process | Where-Object { $_.ProcessName -match 'UnrealEditor|dotnet' }) { 'ENGINE BUSY'; exit 1 }
New-Item -ItemType Directory -Path $Lock -ErrorAction Stop | Out-Null; Set-Content "$Lock\owner.txt" "claude reconnect e2e test since $(Get-Date -Format s)"
$procs = @()
function Step($m) { "[{0}] {1}" -f (Get-Date -Format HH:mm:ss), $m }
function WaitLog($file, $pattern, $sec) { $t = (Get-Date).AddSeconds($sec); while ((Get-Date) -lt $t) { if ((Test-Path $file) -and (Select-String -Path $file -Pattern $pattern -Quiet)) { return $true }; Start-Sleep -Milliseconds 800 }; return $false }
function Post($path, $body) { Invoke-RestMethod -Uri "$Api$path" -Method Post -ContentType 'application/json' -Body ($body | ConvertTo-Json -Compress) }
function Client($tag, $extra) {
  $a = @("`"$U`"", '"/Game/KachiWars/Maps/L_Arena?KWMenu=1"', '-game', '-windowed', '-ResX=1280', '-ResY=720', '-nosplash', '-unattended', '-nop4', '-NoSound', '-KWPlayerId=rc-tester', '-KWName=RcTester', "-KWApiUrl=$Api", '-KWDisableOta', "-abslog=`"$D\client_$tag.log`"") + $extra
  Start-Process -FilePath "$E\UnrealEditor.exe" -ArgumentList $a -PassThru
}
try {
  Remove-Item "$D\*.log", "$D\*.png" -ErrorAction SilentlyContinue; Remove-Item "$D\data" -Recurse -Force -ErrorAction SilentlyContinue
  $env:http_proxy = ''; $env:https_proxy = ''; $env:HTTP_PROXY = ''; $env:HTTPS_PROXY = ''; $env:NO_PROXY = '127.0.0.1,localhost'
  $env:PORT = '18190'; $env:HOST = '127.0.0.1'; $env:DATA_DIR = "$D\data"; $env:KW_AUTH_SECRET = 'test-secret'; $env:BASE_PATH = ''; $env:ORCHESTRATOR_MODE = 'none'
  $srv = Start-Process node -ArgumentList "`"$P\Tools\OnlineServer\server.mjs`"" -PassThru -WindowStyle Hidden -RedirectStandardOutput "$D\server.log" -RedirectStandardError "$D\server_err.log"; $procs += $srv
  $up = $false; 1..40 | ForEach-Object { if (-not $up) { try { Invoke-RestMethod "$Api/api/health" | Out-Null; $up = $true } catch { Start-Sleep -Milliseconds 300 } } }
  Step "lobby server up: $up"
  Post '/api/rooms/register' @{ roomId = 'kw-ded-test'; roomName = 'Reconnect Test'; hostName = 'Dedicated Server'; connectEndpoint = '127.0.0.1:7790'; port = 7790; mapName = 'L_Arena'; teamSize = 1; killLimit = 50; playerCount = 0; maxPlayers = 2; phase = 'LOBBY'; isDedicated = $true; fillBots = $true; protocolVersion = 3; requireAuthToken = $true } | Out-Null
  Post '/api/matchmaking/join' @{ playerId = 'rc-tester'; playerName = 'RcTester'; classId = 'kachi'; teamSize = 1; killLimit = 50; fillBots = $true; mapName = 'L_Arena'; platform = 'win64'; protocolVersion = 3 } | Out-Null
  $st = $null; 1..30 | ForEach-Object { if (-not $st -or $st.status -ne 'matched') { $st = Invoke-RestMethod "$Api/api/matchmaking/status?playerId=rc-tester"; Start-Sleep -Milliseconds 400 } }
  Step "queue result: $($st.status) team=$($st.team) hero=$($st.heroId)"

  $ha = @("`"$U`"", '"/Game/KachiWars/Maps/L_Arena?listen?KWDedicated=1?KWAutoPlay=1"', '-game', '-KWDedicatedServer', '-KWAutoPlay', '-nullrhi', '-nosound', '-unattended', '-nop4', '-Port=7790', '-KWOnline=1', "-KWOnlineApi=$Api", "-KWApiUrl=$Api", '-KWRoomId=kw-ded-test', '-KWRoomName=Reconnect_Test', '-KWPublicEndpoint=127.0.0.1:7790', '-KWTeamSize=1', '-KWKillLimit=50', '-KWFillBots=1', '-KWAuthSecret=test-secret', '-KWRequireAuthToken=1', '-KWDisableOta', "-abslog=`"$D\host.log`"")
  $hostP = Start-Process -FilePath "$E\UnrealEditor-Cmd.exe" -ArgumentList $ha -PassThru -WindowStyle Hidden; $procs += $hostP
  Step "match host listening: $(WaitLog "$D\host.log" 'IpNetDriver listening on port 7790' 150)"
  $live = $false; 1..40 | ForEach-Object { if (-not $live) { $a = Invoke-RestMethod "$Api/api/matchmaking/active?playerId=rc-tester"; $live = [bool]($a.active -and $a.handoff.live); if (-not $live) { Start-Sleep -Seconds 1 } } }
  Step "server reports rc-tester in a LIVE match: $live (room phase $($a.handoff.phase))"

  # A) fresh start of the game: banner must appear (no auto reconnect)
  $c = Client 'A' @('-KWAutoShot=14', "-KWShotOut=`"$D\A_menu.png`"", '-KWShotRes=1280x720'); $procs += $c
  $c | Wait-Process -Timeout 150 -ErrorAction SilentlyContinue
  Step "A) fresh client found the match: $(Select-String -Path "$D\client_A.log" -Pattern 'Server reports a match to rejoin' -Quiet)  screenshot: $(Test-Path "$D\A_menu.png")"

  # B) first connection, plays, then leaves cleanly
  $c = Client 'B' @('-KWAutoReconnect', '-KWAutoShot=40', "-KWShotOut=`"$D\B_ingame.png`"", '-KWShotRes=1280x720'); $procs += $c
  Step "B) host verified token + player joined: $(WaitLog "$D\host.log" 'KWAuth: verified playerId=rc-tester' 120)"
  $c | Wait-Process -Timeout 150 -ErrorAction SilentlyContinue
  Step "B) host saw disconnect and reserved the hero: $(WaitLog "$D\host.log" 'player disconnected \(key=rc-tester\)' 90)"

  # C) restart and rejoin: exact hero back
  $c = Client 'C' @('-KWAutoReconnect', '-KWAutoShot=40', "-KWShotOut=`"$D\C_rejoined.png`"", '-KWShotRes=1280x720'); $procs += $c
  Step "C) host restored exact hero: $(WaitLog "$D\host.log" 'reconnected key=rc-tester to exact hero' 120)"
  Start-Sleep -Seconds 12

  # D) crash (hard kill) and immediate restart
  Stop-Process -Id $c.Id -Force -ErrorAction SilentlyContinue; Step 'D) client C killed hard (simulated crash)'
  $before = (Select-String -Path "$D\host.log" -Pattern 'reconnected key=rc-tester to exact hero').Count
  Start-Sleep -Seconds 3
  $c = Client 'D' @('-KWAutoReconnect', '-KWAutoShot=45', "-KWShotOut=`"$D\D_aftercrash.png`"", '-KWShotRes=1280x720'); $procs += $c
  $ok = $false; $t = (Get-Date).AddSeconds(120); while ((Get-Date) -lt $t -and -not $ok) { $ok = ((Select-String -Path "$D\host.log" -Pattern 'reconnected key=rc-tester to exact hero').Count -gt $before); Start-Sleep 1 }
  Step "D) rejoined exact hero right after a crash: $ok"
  $c | Wait-Process -Timeout 120 -ErrorAction SilentlyContinue
  '--- host log (reconnect lines)'; Select-String -Path "$D\host.log" -Pattern 'rc-tester|KWAuth|reconnect|disconnected|AI took over' | ForEach-Object { $_.Line.Substring([Math]::Min(30, $_.Line.Length)) } | Select-Object -Last 22
} finally {
  foreach ($p in $procs) { try { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue } catch {} }
  Get-Process UnrealEditor, UnrealEditor-Cmd, CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
  Remove-Item $Lock -Recurse -Force -ErrorAction SilentlyContinue; Step 'cleanup done, lock released'
}
