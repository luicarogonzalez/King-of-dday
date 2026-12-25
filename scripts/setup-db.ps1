# Local database of the mod: PostgreSQL 15 in Docker (container dday-pg, 127.0.0.1:5435, database dday).
#   powershell -ExecutionPolicy Bypass -File scripts\setup-db.ps1
# It can be run again at any time: it creates what is missing, starts the container if it is stopped and applies
# sql\schema.sql. It never deletes anything.
# The password of the game (role dday) is in secrets\db_password, which git ignores. To change it, delete that file
# and run this again.

$ErrorActionPreference = "Continue"

$Container = "dday-pg"
$Volume    = "dday-pgdata"
$Image     = "postgres:15"
$Port      = 5435
$Database  = "dday"
$Role      = "dday"

$Root       = Split-Path -Parent $PSScriptRoot
$SecretDir  = Join-Path $Root "secrets"
$SecretFile = Join-Path $SecretDir "db_password"
$Schema     = Join-Path $Root "sql\schema.sql"

function Stop-Setup($text) {
    Write-Host "ERROR: $text" -ForegroundColor Red
    exit 1
}

function New-Password {
    $bytes = New-Object byte[] 24
    $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    $rng.GetBytes($bytes)
    $rng.Dispose()
    return ([System.BitConverter]::ToString($bytes) -replace "-", "").ToLower()
}

docker version --format "{{.Server.Version}}" | Out-Null
if ($LASTEXITCODE -ne 0) { Stop-Setup "Docker is not running." }

# ---- container
$found = docker ps -a --filter "name=^/$Container$" --format "{{.Image}}"
if ($LASTEXITCODE -ne 0) { Stop-Setup "docker ps failed." }

if (-not $found) {
    $busy = Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue
    if ($busy) { Stop-Setup "port $Port is in use by another program." }

    Write-Host "Creating the container $Container..."
    # The superuser only gets in from inside the container (docker exec): this password is removed below
    $throwaway = New-Password
    docker run -d --name $Container --restart unless-stopped --memory 256m -p "127.0.0.1:${Port}:5432" -v "${Volume}:/var/lib/postgresql/data" -e "POSTGRES_PASSWORD=$throwaway" -e "POSTGRES_DB=$Database" $Image -c shared_buffers=32MB -c max_connections=30 | Out-Null
    if ($LASTEXITCODE -ne 0) { Stop-Setup "docker run failed." }
}
elseif ($found -ne $Image) {
    Stop-Setup "there is another container called $Container (image $found)."
}
else {
    docker start $Container | Out-Null
    if ($LASTEXITCODE -ne 0) { Stop-Setup "docker start $Container failed." }
}

# by TCP: while the image creates the database it only listens on its internal socket
$ready = $false
for ($i = 0; $i -lt 60; $i++) {
    docker exec $Container pg_isready -q -h 127.0.0.1 -U postgres
    if ($LASTEXITCODE -eq 0) { $ready = $true; break }
    Start-Sleep -Seconds 1
}
if (-not $ready) { Stop-Setup "PostgreSQL does not answer. Look at: docker logs $Container" }

# ---- tables
Write-Host "Applying sql\schema.sql..."
docker cp $Schema "${Container}:/tmp/schema.sql" | Out-Null
if ($LASTEXITCODE -ne 0) { Stop-Setup "docker cp failed." }
docker exec -e PGOPTIONS=--client-min-messages=warning $Container psql -U postgres -d $Database -X -q -1 -v ON_ERROR_STOP=1 -f /tmp/schema.sql
if ($LASTEXITCODE -ne 0) { Stop-Setup "schema.sql failed: nothing was changed." }

# ---- password of the game
if (-not (Test-Path $SecretFile)) {
    New-Item -ItemType Directory -Force $SecretDir | Out-Null
    [System.IO.File]::WriteAllText($SecretFile, (New-Password))
}
$password = [System.IO.File]::ReadAllText($SecretFile).Trim()
if ($password -notmatch "^[A-Za-z0-9]{12,}$") { Stop-Setup "secrets\db_password has to be 12 or more letters and numbers." }

# by the input of psql, so that it is not in the list of processes
$sql = "ALTER ROLE $Role PASSWORD '$password'; ALTER ROLE postgres PASSWORD NULL;"
$sql | docker exec -i $Container psql -U postgres -d $Database -X -q -v ON_ERROR_STOP=1
if ($LASTEXITCODE -ne 0) { Stop-Setup "could not set the password of the role $Role." }

$version = docker exec $Container psql -U postgres -d $Database -X -A -t -c "SELECT max(version) FROM schema_version"
if ($LASTEXITCODE -ne 0) { Stop-Setup "could not read the version of the schema." }

Write-Host ""
Write-Host "Ready: 127.0.0.1:$Port, database $Database, schema version $version." -ForegroundColor Green
Write-Host "Password of the role ${Role}: secrets\db_password"
Write-Host "Test server with the database: DDAY_DB=1 tools/test/server.sh ..."
Write-Host "Ranking: docker exec $Container psql -U postgres -d $Database -c 'SELECT * FROM ranking'"
