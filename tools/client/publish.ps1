# Compiles the game and the client, and leaves them where play.ps1 takes them. Nothing goes out of this PC.
#   powershell -ExecutionPolicy Bypass -File D:\2022\dday-poc\tools\client\publish.ps1 [-Full]
# -Full makes the whole folder of the client again (new files of D-Day), not only what the mod adds.

param([switch]$Full)

$ErrorActionPreference = "Continue"
$Root    = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Engine  = "$Root\engine"
$Client  = "D:\2022\dday-client"
$Run     = "D:\2022\dday-poc-server"
$Bash    = "C:\Program Files\Git\bin\bash.exe"
$MSBuild = "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\MSBuild\Current\Bin\amd64\MSBuild.exe"

function Stop-Publish($text) {
    Write-Host "ERROR: $text" -ForegroundColor Red
    exit 1
}

# a server or a client in use would stop, or keep the old files
if (docker ps -q --filter "name=^/dd-test-27950$") { Stop-Publish "the local server is running. Close the game first." }
if (Get-Process r1q2 -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$Client\*" }) { Stop-Publish "the game is open. Close it first." }

Write-Host "Compiling the game..."
& $Bash "$Root\tools\build.sh" "$Run\build"
if ($LASTEXITCODE -ne 0) { Stop-Publish "the game does not compile." }

foreach ($project in "quake2", "ref_gl") {
    Write-Host "Compiling $project..."
    & $MSBuild "$Engine\$project.vcxproj" /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 "/p:OutDir=$Engine\publish\" "/p:IntDir=$Engine\publish\obj-$project\" /t:Build /m /v:quiet /nologo /clp:ErrorsOnly
    if ($LASTEXITCODE -ne 0) { Stop-Publish "$project does not compile." }
}

$options = @("$PSScriptRoot\make_client.py", $Client, "--engine", "$Engine\publish")
if (-not $Full -and (Test-Path "$Client\dday\pak0.pak")) { $options += "--mod-only" }
python @options
if ($LASTEXITCODE -ne 0) { Stop-Publish "the folder of the client could not be made." }
Write-Host "Published. To play: $Root\play.ps1"
