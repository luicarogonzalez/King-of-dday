# =====================================================
# Kings of Normandy - Sube una version del cliente (y, con -Launcher, el launcher)
# =====================================================
# Lo que descarga el launcher: gs://quake2cl-downloads/dday/. Nunca reemplaza un archivo publicado: cada version tiene
# su nombre. Al final sube launcher.json, que es lo que la anuncia: los jugadores la reciben en uno o dos minutos.
#
# Uso:
#   python tools\client\release.py 0.1.0     (arma los zip y launcher.json)
#   .\deploy-client.ps1 -Version 0.1.0
#   .\deploy-client.ps1 -Launcher C:\ruta\VortexLauncher.exe -LauncherVersion 1.2.0
# =====================================================
param([string]$Version = "", [string]$Launcher = "", [string]$LauncherVersion = "")

$ErrorActionPreference = "Continue"
$env:PATH = "C:\Users\l\AppData\Local\Google\Cloud SDK\google-cloud-sdk\bin;$env:PATH"
$env:CLOUDSDK_ACTIVE_CONFIG_NAME = "vortex"
. "$PSScriptRoot\target.ps1"      # $PROJECT, $ZONE, $VM...: see target.example.ps1
$BUCKET  = "gs://quake2cl-downloads"

function Stop-Upload($text) {
    Write-Host "ERROR: $text" -ForegroundColor Red
    exit 1
}

# a file that is already there with the same content is fine; with another one, it stops
function Send-File($from, $to) {
    $local = (Get-Item $from).Length
    $there = gcloud storage objects describe $to --project=$PROJECT --format="value(size)" 2>$null
    if ($LASTEXITCODE -eq 0 -and $there) {
        if ([long]$there -ne $local) { Stop-Upload "$to is already published with another content. Raise the version." }
        Write-Host "already there: $to"
        return
    }
    gcloud storage cp $from $to --no-clobber --cache-control="public, max-age=31536000, immutable" --project=$PROJECT
    if ($LASTEXITCODE -ne 0) { Stop-Upload "$to could not be uploaded." }
}

if (-not $Version -and -not $Launcher) { Stop-Upload "say -Version or -Launcher." }

if ($Version) {
    $dir  = "D:\2022\dday-release\$Version"
    if (-not (Test-Path "$dir\latest.json")) { Stop-Upload "there is no package in $dir. Run tools\client\release.py first." }
    if (-not (Test-Path "$dir\launcher.json")) { Stop-Upload "there is no launcher.json in $dir. Run tools\client\release.py first." }
    $info = Get-Content "$dir\latest.json" -Raw | ConvertFrom-Json
    $card = Get-Content "$dir\launcher.json" -Raw | ConvertFrom-Json
    foreach ($z in $info.full, $info.update) {
        if ((Get-FileHash "$dir\$($z.name)" -Algorithm SHA256).Hash.ToLower() -ne $z.sha256) { Stop-Upload "$($z.name) is not the one of latest.json." }
    }
    # the launcher checks these numbers: with a wrong one nobody could install
    if ($card.latestVersion -ne $Version -or $card.sha256 -ne $info.full.sha256 -or $card.updateSha256 -ne $info.update.sha256) { Stop-Upload "launcher.json is not the one of these packages. Run tools\client\release.py again." }
    foreach ($z in $info.full, $info.update) { Send-File "$dir\$($z.name)" "$BUCKET/dday/$($z.name)" }
    gcloud storage cp "$dir\latest.json" "$BUCKET/dday/latest.json" --cache-control="no-cache" --project=$PROJECT
    if ($LASTEXITCODE -ne 0) { Stop-Upload "latest.json could not be uploaded." }
    # the last one: from here on the launcher offers this version
    gcloud storage cp "$dir\launcher.json" "$BUCKET/dday/launcher.json" --cache-control="no-cache" --content-type="application/json" --project=$PROJECT
    if ($LASTEXITCODE -ne 0) { Stop-Upload "launcher.json could not be uploaded: the launcher goes on with the version before." }
}

if ($Launcher) {
    if (-not (Test-Path $Launcher)) { Stop-Upload "there is no $Launcher." }
    $real = (Get-Item $Launcher).VersionInfo.FileVersion
    if (-not $LauncherVersion -or -not $real.StartsWith($LauncherVersion)) { Stop-Upload "the launcher says it is $real, not '$LauncherVersion'." }
    Send-File $Launcher "$BUCKET/vortex/VortexLauncher-$LauncherVersion.exe"
}
Write-Host "`nUPLOAD OK`n" -ForegroundColor Green
