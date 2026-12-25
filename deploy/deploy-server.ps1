# =====================================================
# Kings of Normandy - Deploy del servidor de juego
# =====================================================
# Sube el juego (gamex86_64.so), mapas, rutas de bots y config a /home/l/ddayserver y lo reinicia.
# No toca el servidor de Vortex: otra carpeta, otro puerto (27950), otra sesion de screen (dday) y otro
# nombre de programa (ddayded).
#
# Uso:
#   .\deploy-server.ps1              # todo
#   .\deploy-server.ps1 -PackOnly    # solo arma el paquete en esta maquina, no sube nada
#   .\deploy-server.ps1 -NoRestart   # sube y deja el servidor apagado
#
# El .so es el publicado con tools\client\publish.ps1: lo mismo que se probo.
# La primera vez, antes: deploy\setup-dday-db.ps1
# =====================================================
param([switch]$PackOnly, [switch]$NoRestart)

$ErrorActionPreference = "Continue"
$env:PATH = "C:\Users\l\AppData\Local\Google\Cloud SDK\google-cloud-sdk\bin;$env:PATH"
$env:CLOUDSDK_ACTIVE_CONFIG_NAME = "vortex"  # the Vortex account, whatever config this terminal has active
$MOD     = (Resolve-Path "$PSScriptRoot\..").Path
$GAME    = "D:\2022\dday-poc-server\build\gamex86_64.so"
$DDAY    = "D:\2022\ddaychile\installer\Dday Normandy\dday"
. "$PSScriptRoot\target.ps1"      # $PROJECT, $ZONE, $VM...: see target.example.ps1
$OPTS    = "--zone=$ZONE", "--project=$PROJECT"
$PORT    = 27950
# the rotation of deploy\server.cfg and the classics that people ask for in a vote: the same ones of the client's package
$MAPS    = "ffa_juno", "ffa_jungle", "ffa_reactor", "ffa_stcroix", "ffa_omaha", "ffa_bocage", "dday1", "dday2", "dday3", "dday4", "dday5", "inland2", "inland4", "inland7", "toujane", "poldday5", "soviet7", "desert7"

function Stop-Deploy($text) {
    Write-Host "ERROR: $text" -ForegroundColor Red
    exit 1
}

# ---- the package, in a folder of its own
Write-Host "`n=== DEPLOY KINGS OF NORMANDY ===" -ForegroundColor Cyan
if (-not (Test-Path $GAME)) { Stop-Deploy "there is no game in $GAME. Run tools\client\publish.ps1 first." }
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$work  = "$env:TEMP\dday-deploy-$stamp"
$pack  = "$work\ddayserver"
foreach ($d in "maps", "navigation", "stats", "cover") { New-Item -ItemType Directory -Force "$pack\dday\$d" | Out-Null }
Copy-Item $GAME "$pack\dday\gamex86_64.so"
Copy-Item "$PSScriptRoot\server.cfg" "$pack\dday\server.cfg"
foreach ($s in "start", "run", "stop") {
    $text = [System.IO.File]::ReadAllText("$PSScriptRoot\$s.sh") -replace "`r`n", "`n"
    [System.IO.File]::WriteAllText("$pack\$s.sh", $text)
}
$text = [System.IO.File]::ReadAllText("$pack\dday\server.cfg") -replace "`r`n", "`n"
[System.IO.File]::WriteAllText("$pack\dday\server.cfg", $text)
foreach ($m in $MAPS) {
    # ours go over the ones of D-Day, as in tools\test\server.sh of the mod
    $bsp = "$MOD\maps\$m.bsp"
    if (-not (Test-Path $bsp)) { $bsp = "$DDAY\maps\$m.bsp" }
    if (-not (Test-Path $bsp)) { Stop-Deploy "the map $m is not there." }
    Copy-Item $bsp "$pack\dday\maps\"
    foreach ($folder in $DDAY, $MOD) {
        Get-ChildItem "$folder\navigation\$m.*" -ErrorAction SilentlyContinue | Copy-Item -Destination "$pack\dday\navigation\" -Force
    }
}
Copy-Item "$MOD\ents" "$pack\dday\ents" -Recurse
foreach ($m in $MAPS) { Get-ChildItem "$DDAY\ents\$m.*" -ErrorAction SilentlyContinue | Where-Object { -not (Test-Path "$pack\dday\ents\$($_.Name)") } | Copy-Item -Destination "$pack\dday\ents\" }
Copy-Item "$MOD\models" "$pack\dday\models" -Recurse

$tar = "$work\ddayserver.tgz"
& "$env:SystemRoot\System32\tar.exe" -czf $tar -C $work ddayserver     # the one of Windows: the one of Git takes C: for a machine
if ($LASTEXITCODE -ne 0) { Stop-Deploy "tar failed." }
$md5 = (Get-FileHash $GAME -Algorithm MD5).Hash.ToLower()
Write-Host ("Package: {0} ({1} MB), game {2}" -f $tar, [math]::Round((Get-Item $tar).Length / 1MB, 1), $md5)

# ---- what the machine does with it: stop, change, start. What the server writes (stats, logs, rcon.cfg, db_password) stays
$restart = if ($NoRestart) { 0 } else { 1 }
$lines = @(
    "#!/bin/bash",
    "set -e",
    "S=/home/l/ddayserver",
    "rm -rf /tmp/dday-new; mkdir -p /tmp/dday-new `$S/dday",
    "tar -xzf /tmp/ddayserver.tgz -C /tmp/dday-new",
    "[ -f `$S/db_password ] || { echo 'there is no db_password: run deploy/setup-dday-db.ps1 first'; exit 1; }",
    "[ -f `$S/stop.sh ] && bash `$S/stop.sh",
    "[ -f `$S/dday/gamex86_64.so ] && cp -p `$S/dday/gamex86_64.so `$S/gamex86_64.previous.so",
    "cp -r /tmp/dday-new/ddayserver/. `$S/",
    "cp -p /home/l/q2server/r1q2ded `$S/ddayded",
    "chmod +x `$S/ddayded `$S/*.sh",
    "[ -e `$S/baseq2 ] || ln -s /home/l/q2server/baseq2 `$S/baseq2",
    "if [ ! -f `$S/dday/rcon.cfg ]; then umask 077; echo `"set rcon_password `$(head -c 18 /dev/urandom | base64 | tr -dc A-Za-z0-9)`" > `$S/dday/rcon.cfg; fi",
    "crontab -l 2>/dev/null | grep -q ddayserver/start.sh || { crontab -l 2>/dev/null; echo '@reboot /home/l/ddayserver/start.sh'; } | crontab -",
    "rm -rf /tmp/dday-new /tmp/ddayserver.tgz",
    "md5sum `$S/dday/gamex86_64.so",
    "if [ $restart = 1 ]; then",
    "  bash `$S/start.sh; sleep 8",
    "  pgrep -x ddayded > /dev/null || { echo 'ddayded is not running'; tail -30 /tmp/dday.log; exit 1; }",
    "  grep -iE 'database|error|password' /tmp/dday.log | grep -vi rcon | tail -8 || true",
    "  ss -lunp | grep $PORT",
    "fi",
    "pgrep -x r1q2ded > /dev/null && echo 'Vortex goes on running' || echo 'WARNING: r1q2ded (Vortex) is not running'"
)
$sh = "$work\install.sh"
[System.IO.File]::WriteAllText($sh, ($lines -join "`n") + "`n")
if ($PackOnly) { exit 0 }

# ---- the port
gcloud compute firewall-rules describe allow-q2-dday --project=$PROJECT --format="value(name)" 2>$null | Out-Null
if ($LASTEXITCODE -ne 0) {
    Write-Host "Opening udp $PORT..."
    gcloud compute firewall-rules create allow-q2-dday --project=$PROJECT --direction=INGRESS --allow="udp:$PORT" --source-ranges=0.0.0.0/0 --description="Kings of Normandy"
    if ($LASTEXITCODE -ne 0) { Stop-Deploy "the firewall rule could not be made." }
}

# ---- upload
Write-Host "Uploading..."
gcloud compute scp $tar "${VM}:/tmp/ddayserver.tgz" @OPTS
if ($LASTEXITCODE -ne 0) { Stop-Deploy "the upload failed. Nothing changed on the server." }

gcloud compute scp $sh "${VM}:/tmp/dday-install.sh" @OPTS
if ($LASTEXITCODE -ne 0) { Stop-Deploy "the upload failed. Nothing changed on the server." }
gcloud compute ssh $VM @OPTS --command="bash /tmp/dday-install.sh; e=`$?; rm -f /tmp/dday-install.sh; exit `$e"
if ($LASTEXITCODE -ne 0) { Stop-Deploy "the installation failed: see above. To go back: gamex86_64.previous.so in /home/l/ddayserver." }
Write-Host "`nKings of Normandy deployed OK: ${HOSTIP}:$PORT`n" -ForegroundColor Green
