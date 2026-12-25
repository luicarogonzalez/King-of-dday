# The OLD client (plain r1q2, text menus), to check that it still works. To play, use play.ps1.
# Starts the client and enters a server. Without -Server it also starts a local one with bots, and stops it at the end.
#   powershell -ExecutionPolicy Bypass -File D:\2022\dday-poc\tools\test\client.ps1
#   ... -Server 1.2.3.4:27910             another server
#   ... -Map dday1 -Bots 0 -Name Pepe     local server without bots
#   ... -Tdm                              team deathmatch (the bots count as players); without it, free for all
#   ... -Size 1920x1080 -Fullscreen
#   ... -Database                         progress in PostgreSQL (needs soldier_pw, see DISENO.md) and not in text files
# Keys: 6 mine, 7 wire, 8 mud, 9 hedgehog, C bandage, N skills, K talents, TAB scores, [ ] and ENTER in the menus.
# The client is in D:\2022\dday-poc-client (made by make_client.py) and the local server in D:\2022\dday-poc-server.

param(
    [string]$Server = "",
    [string]$Map = "dday2",
    [int]$Bots = 6,
    [string]$Name = "",
    [switch]$Tdm,
    [ValidateSet("640x480", "1280x720", "1366x768", "1600x900", "1920x1080", "2560x1440")][string]$Size = "1280x720",
    [switch]$Fullscreen,
    [switch]$Database,
    [switch]$KeepBuild,       # does not compile again
    [switch]$NoSound,
    [int]$Port = 27950
)

$ErrorActionPreference = "Continue"
$Root   = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Client = "D:\2022\dday-poc-client"
$Run    = "D:\2022\dday-poc-server"
$Bash   = "C:\Program Files\Git\bin\bash.exe"

function Stop-Client($text) {
    Write-Host "ERROR: $text" -ForegroundColor Red
    exit 1
}

if (-not (Test-Path "$Client\r1q2.exe")) {
    python "$PSScriptRoot\make_client.py" $Client
    if ($LASTEXITCODE -ne 0) { Stop-Client "the folder of the client could not be made." }
}

# what the mod adds, always the last version
foreach ($folder in "models", "pics", "sound") {
    Copy-Item "$Root\$folder\*" "$Client\dday\$folder" -Recurse -Force
}

$local = ($Server -eq "")
if ($local) {
    docker version --format "{{.Server.Version}}" | Out-Null
    if ($LASTEXITCODE -ne 0) { Stop-Client "Docker is not running." }

    $build = "$Run\build"
    if (-not $KeepBuild -or -not (Test-Path "$build\gamex86_64.so")) {
        Write-Host "Compiling the mod..."
        & $Bash "$Root\tools\build.sh" $build
        if ($LASTEXITCODE -ne 0) { Stop-Client "the mod does not compile." }
    }

    # at most four hours, in case this window is closed before the game
    docker stop -t 2 "dd-test-$Port" 2>$null | Out-Null
    $env:MAP = $Map
    if ($Database) { $env:DDAY_DB = "1" } else { $env:DDAY_DB = "" }
    $allied = [math]::Ceiling($Bots / 2)
    # in a file: the engine takes 50 words at most in the command line. Without sv_allow_map it stays in the last map
    New-Item -ItemType Directory -Force "$Run\dday" | Out-Null
    $cfg = @(
        "set ffa $([int](-not $Tdm))", "set tdm $([int][bool]$Tdm)", "set tdm_count_bots 1",
        "set bots $([int]($Bots -gt 0))", "set alliedlevel $allied", "set axislevel $($Bots - $allied)",
        "set sv_allow_map 1", "set sv_maplist `"dday2,dday1`""
    )
    [System.IO.File]::WriteAllText("$Run\dday\local.cfg", ($cfg -join "`n") + "`n")
    $serverArgs = "`"$Root\tools\test\server.sh`" $Port 14400 `"$build\gamex86_64.so`" `"$Run`" +exec local.cfg"
    Start-Process $Bash -ArgumentList $serverArgs -WindowStyle Hidden
    $Server = "127.0.0.1:$Port"

    Write-Host "Starting the server..."
    $up = $false
    for ($i = 0; $i -lt 20 -and -not $up; $i++) {
        Start-Sleep -Seconds 1
        $up = [bool](docker ps -q --filter "name=^/dd-test-$Port$")
    }
    if (-not $up) { Stop-Client "the server did not start: see $Run\server.log" }
    Start-Sleep -Seconds 3
}

# numbers of gl_mode of this r1q2. The texts of D-Day are 8 pixels high: bigger on a big screen
$mode  = @{ "640x480" = 3; "1280x720" = 16; "1366x768" = 17; "1600x900" = 18; "1920x1080" = 19; "2560x1440" = 21 }[$Size]
$lines = [int]($Size.Split("x")[1])
$scale = 1
if ($lines -ge 720)  { $scale = 2 }
if ($lines -ge 1440) { $scale = 3 }

$clientArgs = "+set game dday +set vid_fullscreen $([int][bool]$Fullscreen) +set gl_mode $mode +set gl_hudscale $scale"
if ($NoSound) { $clientArgs += " +set s_initsound 0" }
if ($Name) { $clientArgs += " +set name `"$Name`"" }
Write-Host "Entering $Server. Close the game to finish."
Start-Process "$Client\r1q2.exe" -ArgumentList "$clientArgs +connect $Server" -WorkingDirectory $Client -Wait

if ($local) {
    docker stop -t 5 "dd-test-$Port" | Out-Null
    Write-Host "Server stopped."
}
