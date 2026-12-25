# =====================================================
# Kings of Normandy - Base de datos de produccion
# =====================================================
# Crea en la VM la base 'dday' (aparte de la de Vortex, en el mismo PostgreSQL), con las tablas del mod, el rol del
# juego (dday), el de la API (dday_web, solo lee el ranking) y un respaldo diario. Se puede repetir: no borra nada.
# Las claves se inventan en la VM y no pasan por esta pantalla.
#
# Uso:
#   .\setup-dday-db.ps1
# Despues, una sola vez: .\create-dday-secret.ps1 (la clave de la API en Secret Manager)
# =====================================================
$ErrorActionPreference = "Continue"
$env:PATH = "C:\Users\l\AppData\Local\Google\Cloud SDK\google-cloud-sdk\bin;$env:PATH"
$env:CLOUDSDK_ACTIVE_CONFIG_NAME = "vortex"
$SCHEMA = (Resolve-Path "$PSScriptRoot\..\sql\schema.sql").Path
. "$PSScriptRoot\target.ps1"      # $PROJECT, $ZONE, $VM...: see target.example.ps1
$OPTS   = "--zone=$ZONE", "--project=$PROJECT"

Write-Host "`n=== KINGS OF NORMANDY: DATABASE ===" -ForegroundColor Cyan
$work = "$env:TEMP\dday-db"
New-Item -ItemType Directory -Force $work | Out-Null
foreach ($f in $SCHEMA, "$PSScriptRoot\dday-db-setup.sh") {
    $text = [System.IO.File]::ReadAllText($f) -replace "`r`n", "`n"
    [System.IO.File]::WriteAllText("$work\$(Split-Path -Leaf $f)", $text)
}
gcloud compute scp "$work\schema.sql" "$work\dday-db-setup.sh" "${VM}:/tmp/" @OPTS
if ($LASTEXITCODE -ne 0) { Write-Host "ERROR: the upload failed." -ForegroundColor Red; exit 1 }
gcloud compute ssh $VM @OPTS --command="bash /tmp/dday-db-setup.sh /tmp/schema.sql /home/l/ddayserver; e=`$?; rm -f /tmp/dday-db-setup.sh /tmp/schema.sql; exit `$e"
if ($LASTEXITCODE -ne 0) { Write-Host "ERROR: the database was not finished: see above. It can be run again." -ForegroundColor Red; exit 1 }
Write-Host "`nDATABASE OK`n" -ForegroundColor Green
