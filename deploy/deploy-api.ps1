# =====================================================
# Kings of Normandy - API de la web (carpeta api/)
# =====================================================
# La sube a Cloud Run como kon-api, aparte de la API de Vortex. Necesita el secreto DDAY_PVP_DATABASE_URL
# (create-dday-secret.ps1). La primera vez va ANTES de deploy-web.ps1, que manda hacia ella las direcciones
# https://api.quake2.cl/api/v1/dday-pvp/...
#
# Uso:
#   .\deploy-api.ps1
# =====================================================
$ErrorActionPreference = "Continue"
$env:PATH = "C:\Users\l\AppData\Local\Google\Cloud SDK\google-cloud-sdk\bin;$env:PATH"
$env:CLOUDSDK_ACTIVE_CONFIG_NAME = "vortex"
. "$PSScriptRoot\target.ps1"      # $PROJECT, $ZONE, $VM...: see target.example.ps1
$API   = (Resolve-Path "$PSScriptRoot\..\api").Path
$IMAGE = "$REGION-docker.pkg.dev/$PROJECT/$REGISTRY/kon-api"

function Stop-Deploy($text) {
    Write-Host "ERROR: $text" -ForegroundColor Red
    exit 1
}

Write-Host "`n=== KINGS OF NORMANDY: API ===" -ForegroundColor Cyan
Push-Location $API
npm run build
if ($LASTEXITCODE -ne 0) { Pop-Location; Stop-Deploy "it does not compile." }
gcloud builds submit --tag $IMAGE --project $PROJECT --quiet
$code = $LASTEXITCODE
Pop-Location
if ($code -ne 0) { Stop-Deploy "the image could not be made." }

gcloud run deploy kon-api `
    --image $IMAGE `
    --region $REGION `
    --allow-unauthenticated `
    --memory 256Mi --cpu 1 `
    --min-instances 0 --max-instances 3 `
    --timeout 30 `
    --network default --subnet default --vpc-egress private-ranges-only `
    --set-env-vars "GAME_HOST=$HOSTIP,GAME_PORT=27950" `
    --set-secrets "DDAY_PVP_DATABASE_URL=DDAY_PVP_DATABASE_URL:latest" `
    --project $PROJECT --quiet
if ($LASTEXITCODE -ne 0) { Stop-Deploy "Cloud Run did not take it." }

foreach ($path in "server", "rankings/stats") {
    $answer = curl.exe -s -m 30 -o NUL -w "%{http_code}" "https://$APIHOST/api/v1/dday-pvp/$path"
    if ($answer -ne "200") { Stop-Deploy "it is up, but /$path answers $answer." }
}
Write-Host "`nAPI deployed OK: https://$APIHOST`n" -ForegroundColor Green
