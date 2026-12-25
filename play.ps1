# Plays the mod on this PC: starts a local server with bots, opens the client and stops the server when it is closed.
#   powershell -ExecutionPolicy Bypass -File D:\2022\dday-poc\play.ps1
#   ... -Tdm                    team deathmatch (the bots count as players); without it, free for all
#   ... -Bots 0 -Map dday1
#   ... -Lan                    other PCs of the network can join
#   ... -Server 1.2.3.4:27910   no local server: enters that one
#   ... -NoDatabase             progress in text files, without passwords
#   ... -NoCover                the maps as they are, without the sandbags, crates... of the mod
# In the main menu: Soldier (name and password, so that the progress is kept) and then Play.
# It uses the last version published with tools\client\publish.ps1, and compiles nothing.

param(
    [switch]$Tdm,
    [string]$Map = "ffa_juno",
    [int]$Bots = 6,
    [switch]$Lan,
    [string]$Server = "",
    [switch]$NoDatabase,
    [switch]$NoCover,
    [int]$Port = 27950
)

$ErrorActionPreference = "Continue"
$Root   = $PSScriptRoot
$Client = "D:\2022\dday-client"
$Run    = "D:\2022\dday-poc-server"
$Game   = "$Run\build\gamex86_64.so"
$Bash   = "C:\Program Files\Git\bin\bash.exe"

function Stop-Play($text) {
    Write-Host "ERROR: $text" -ForegroundColor Red
    exit 1
}

if (-not (Test-Path "$Client\r1q2.exe")) { Stop-Play "there is no client in $Client. Run tools\client\publish.ps1 first." }

$local = ($Server -eq "")
$clientArgs = ""
if ($local) {
    if (-not (Test-Path $Game)) { Stop-Play "there is no game in $Game. Run tools\client\publish.ps1 first." }
    docker version --format "{{.Server.Version}}" | Out-Null
    if ($LASTEXITCODE -ne 0) { Stop-Play "Docker is not running. Open Docker Desktop and try again." }

    if ($NoDatabase) { $env:DDAY_DB = "" }
    else {
        docker start dday-pg | Out-Null
        if ($LASTEXITCODE -ne 0) { Stop-Play "the database is not there: run scripts\setup-db.ps1, or play with -NoDatabase." }
        $env:DDAY_DB = "1"
    }
    if ($Lan) { $env:DDAY_BIND = "0.0.0.0" } else { $env:DDAY_BIND = "" }
    # the rotation: our own six first, then the maps with streets and hedges, that have all their textures and routes for the bots
    if ($Tdm) { $maps = @("ffa_juno", "ffa_jungle", "ffa_reactor", "ffa_stcroix", "ffa_omaha", "ffa_bocage", "dday2", "toujane", "poldday5", "inland2", "dday1") }
    else { $maps = @("ffa_juno", "ffa_jungle", "ffa_reactor", "ffa_stcroix", "ffa_omaha", "ffa_bocage", "dday2", "inland4", "toujane", "inland2", "poldday5", "soviet7", "inland7", "desert7") }
    if ($maps -notcontains $Map) { $maps = @($Map) + $maps }
    $env:MAP = $Map
    $env:MAPS = $maps -join " "

    # a server left from another time
    if (docker ps -q --filter "name=^/dd-test-$Port$") { docker stop -t 5 "dd-test-$Port" | Out-Null }

    # in a file: the engine takes 50 words at most in the command line. Without sv_allow_map it stays in the last map
    $allied = [math]::Ceiling($Bots / 2)
    New-Item -ItemType Directory -Force "$Run\dday" | Out-Null
    $cfg = @(
        "set hostname `"Kings of Normandy local`"",
        "set ffa $([int](-not $Tdm))", "set tdm $([int][bool]$Tdm)", "set tdm_count_bots 1",
        "set bots $([int]($Bots -gt 0))", "set alliedlevel $allied", "set axislevel $($Bots - $allied)",
        "set sv_allow_map 1", "set constant_play 1", "set vote_enable 1", "set sv_maplist `"$($maps -join ',')`"", "set cover $([int](-not $NoCover))"
    )
    [System.IO.File]::WriteAllText("$Run\dday\local.cfg", ($cfg -join "`n") + "`n")
    # at most four hours, in case this window is closed before the game
    $serverArgs = "`"$Root\tools\test\server.sh`" $Port 14400 `"$Game`" `"$Run`" +exec local.cfg"
    Start-Process $Bash -ArgumentList $serverArgs -WindowStyle Hidden

    Write-Host "Starting the server..."
    $up = $false
    for ($i = 0; $i -lt 30 -and -not $up; $i++) {
        Start-Sleep -Seconds 1
        $up = [bool](docker ps -q --filter "name=^/dd-test-$Port$")
    }
    if (-not $up) { Stop-Play "the server did not start: see $Run\server.log" }
    if ($Lan) {
        $ip = (Get-NetIPConfiguration | Where-Object { $_.IPv4DefaultGateway } | Select-Object -First 1).IPv4Address.IPAddress
        Write-Host "The others: Play, add the server ${ip}:$Port (Windows may ask to allow Docker in the firewall)."
    }
}
else { $clientArgs = "+connect $Server" }

# the client knows the server of quake2.cl; this list takes its place, with the one of this PC first
$list = @("34.0.63.141:27950")
if ($local) { $list = @("127.0.0.1:$Port") + $list }
[System.IO.File]::WriteAllText("$Client\dday\servers.txt", ($list -join "`r`n") + "`r`n")

Write-Host "Opening the game. Close it to finish."
if ($clientArgs) { Start-Process "$Client\r1q2.exe" -ArgumentList $clientArgs -WorkingDirectory $Client -Wait }
else { Start-Process "$Client\r1q2.exe" -WorkingDirectory $Client -Wait }

if ($local) {
    docker stop -t 10 "dd-test-$Port" | Out-Null
    Write-Host "Server stopped."
}
