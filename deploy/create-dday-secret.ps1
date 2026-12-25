# =====================================================
# Kings of Normandy - Clave de la API en Secret Manager
# =====================================================
# Lo corre el dueno, una sola vez, despues de setup-dday-db.ps1 y antes de deploy-api.ps1.
# Copia la direccion de la base (con la clave del rol dday_web, que solo puede leer el ranking) desde la VM al secreto
# DDAY_PVP_DATABASE_URL y deja que la API lo lea. No la muestra en pantalla.
#
# Uso:
#   .\create-dday-secret.ps1
# =====================================================
$ErrorActionPreference = "Continue"
$env:PATH = "C:\Users\l\AppData\Local\Google\Cloud SDK\google-cloud-sdk\bin;$env:PATH"
$env:CLOUDSDK_ACTIVE_CONFIG_NAME = "vortex"
. "$PSScriptRoot\target.ps1"      # $PROJECT, $ZONE, $VM...: see target.example.ps1
$SECRET  = "DDAY_PVP_DATABASE_URL"

function Stop-Secret($text) {
    Write-Host "ERROR: $text" -ForegroundColor Red
    exit 1
}

$file = Join-Path $env:TEMP ("dday-" + [guid]::NewGuid().ToString("N"))
try {
    gcloud compute scp "${VM}:/home/l/ddayserver/web_db_url" $file --zone=$ZONE --project=$PROJECT
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path $file)) { Stop-Secret "it is not on the machine. Run setup-dday-db.ps1 first." }

    gcloud secrets describe $SECRET --project=$PROJECT --format="value(name)" 2>$null | Out-Null
    if ($LASTEXITCODE -eq 0) {
        gcloud secrets versions add $SECRET --data-file=$file --project=$PROJECT
    } else {
        gcloud secrets create $SECRET --replication-policy=automatic --data-file=$file --project=$PROJECT
    }
    if ($LASTEXITCODE -ne 0) { Stop-Secret "the secret could not be written." }
}
finally {
    Remove-Item $file -Force -ErrorAction SilentlyContinue
}

gcloud secrets add-iam-policy-binding $SECRET --member="serviceAccount:$ACCOUNT" --role="roles/secretmanager.secretAccessor" --project=$PROJECT --format="value(etag)" | Out-Null
if ($LASTEXITCODE -ne 0) { Stop-Secret "the API could not be allowed to read it." }
Write-Host "`nSECRET OK: $SECRET. Now deploy-api.ps1 can use it.`n" -ForegroundColor Green
