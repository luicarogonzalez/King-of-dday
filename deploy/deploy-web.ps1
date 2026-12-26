# =====================================================
# Kings of Normandy - Pagina web (carpeta web/)
# =====================================================
# La sube a la VM, a /var/www/kings-of-normandy, y le dice a nginx que https://quake2.cl/kings-of-normandy/ es esa carpeta
# y que https://api.quake2.cl/api/v1/dday-pvp/ es la API del mod (deploy-api.ps1). No toca la pagina de Vortex.
#
# Uso:
#   .\deploy-web.ps1
# =====================================================
$ErrorActionPreference = "Continue"
$env:PATH = "C:\Users\l\AppData\Local\Google\Cloud SDK\google-cloud-sdk\bin;$env:PATH"
$env:CLOUDSDK_ACTIVE_CONFIG_NAME = "vortex"
. "$PSScriptRoot\target.ps1"      # $PROJECT, $ZONE, $VM...: see target.example.ps1
$WEB  = (Resolve-Path "$PSScriptRoot\..\web").Path
$OPTS = "--zone=$ZONE", "--project=$PROJECT"

function Stop-Deploy($text) {
    Write-Host "ERROR: $text" -ForegroundColor Red
    exit 1
}

Write-Host "`n=== KINGS OF NORMANDY: WEB ===" -ForegroundColor Cyan
$answer = curl.exe -s -m 30 -o NUL -w "%{http_code}" "https://$APIHOST/api/v1/dday-pvp/rankings/stats"
if ($answer -ne "200") { Stop-Deploy "its API is not up (it answers $answer): deploy-api.ps1 goes first." }

Push-Location $WEB
npm run build
$code = $LASTEXITCODE
Pop-Location
if ($code -ne 0) { Stop-Deploy "it does not compile." }
if (-not (Select-String -Path "$WEB\dist\assets\index-*.js" -Pattern "api.quake2.cl/api/v1/dday-pvp" -SimpleMatch -Quiet)) { Stop-Deploy "the page does not have the address of its API." }

$work = "$env:TEMP\kon-web-$(Get-Date -Format 'yyyyMMdd-HHmmss')"
New-Item -ItemType Directory -Force "$work\kon-web" | Out-Null
Copy-Item "$WEB\dist" "$work\kon-web\dist" -Recurse
foreach ($f in "nginx\web.conf", "nginx\api.conf", "web-install.sh") {
    $text = [System.IO.File]::ReadAllText("$PSScriptRoot\$f") -replace "`r`n", "`n" -replace "__API_HOST__", $APIHOST
    [System.IO.File]::WriteAllText("$work\kon-web\$(Split-Path -Leaf $f)", $text)
}
& "$env:SystemRoot\System32\tar.exe" -czf "$work\kon-web.tgz" -C $work kon-web     # the one of Windows: the one of Git takes C: for a machine
if ($LASTEXITCODE -ne 0) { Stop-Deploy "tar failed." }

gcloud compute scp "$work\kon-web.tgz" "${VM}:/tmp/kon-web.tgz" @OPTS
if ($LASTEXITCODE -ne 0) { Stop-Deploy "the upload failed. Nothing changed." }
gcloud compute ssh $VM @OPTS --command="rm -rf /tmp/kon-web && tar -xzf /tmp/kon-web.tgz -C /tmp && sudo bash /tmp/kon-web/web-install.sh /tmp/kon-web; e=`$?; rm -rf /tmp/kon-web /tmp/kon-web.tgz; exit `$e"
if ($LASTEXITCODE -ne 0) { Stop-Deploy "it was not installed: see above." }
Write-Host "`nWEB deployed OK: https://quake2.cl/kings-of-normandy/`n" -ForegroundColor Green
