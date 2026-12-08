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

  # E) frozen client (crash / network loss where the host still thinks the connection is open), then a second login
  Add-Type -Namespace Nt -Name Proc -MemberDefinition '[DllImport("ntdll.dll")] public static extern int NtSuspendProcess(IntPtr h);'
  $c1 = Client 'E1' @('-KWAutoReconnect'); $procs += $c1
  Step "E) first client joined: $(WaitLog "$D\host.log" 'KWAuth: verified playerId=rc-tester' 120)"
  Start-Sleep -Seconds 15
  [Nt.Proc]::NtSuspendProcess($c1.Handle) | Out-Null; Step 'E) first client frozen (its connection stays open on the host)'
  Start-Sleep -Seconds 5
  $c2 = Client 'E2' @('-KWAutoReconnect', '-KWAutoShot=40', "-KWShotOut=`"$D\E_takeover.png`"", '-KWShotRes=1280x720'); $procs += $c2
  Step "E) host took the hero over from the stale connection: $(WaitLog "$D\host.log" 'logged in again while the old connection was still open' 120)"
  Step "E) returning player got the exact hero back: $(WaitLog "$D\host.log" 'reconnected key=rc-tester to exact hero' 30)"
  Start-Sleep -Seconds 20
  $lines = Select-String -Path "$D\host.log" -Pattern 'rc-tester|AI took over' | ForEach-Object { $_.Line }
  $idx = ($lines | Select-String -Pattern 'reconnected key=rc-tester to exact hero' | Select-Object -Last 1).LineNumber
  $after = if ($idx) { $lines[$idx..($lines.Count - 1)] } else { @() }
  Step "E) hero NOT handed back to the AI when the stale connection closed: $(-not ($after -match 'AI took over'))"
  $c2 | Wait-Process -Timeout 60 -ErrorAction SilentlyContinue
  '--- host log (reconnect lines)'; Select-String -Path "$D\host.log" -Pattern 'rc-tester|KWAuth|reconnect|disconnected|AI took over' | ForEach-Object { $_.Line.Substring([Math]::Min(30, $_.Line.Length)) } | Select-Object -Last 22
} finally {
  foreach ($p in $procs) { try { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue } catch {} }
  Get-Process UnrealEditor, UnrealEditor-Cmd, CrashReportClientEditor -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
  Remove-Item $Lock -Recurse -Force -ErrorAction SilentlyContinue; Step 'cleanup done, lock released'
}
