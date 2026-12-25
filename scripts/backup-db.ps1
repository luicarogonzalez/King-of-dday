# Backup of the database of the mod (container dday-pg) to a dated file, keeping the last ones.
#   powershell -ExecutionPolicy Bypass -File scripts\backup-db.ps1 -Folder D:\backups\dday [-Keep 14]
# It has the names of the players and the hashes of their passwords: keep the folder private.
#
# To restore one (it does not touch the database in use; <file> is the one of the backup):
#   docker cp <file> dday-pg:/tmp/restore.dump
#   docker exec dday-pg createdb -U postgres dday_restored
#   docker exec dday-pg pg_restore -U postgres -d dday_restored --exit-on-error /tmp/restore.dump
# On another machine, first create the role of the game: scripts\setup-db.ps1

param(
    [string]$Folder = "",
    [int]$Keep = 14
)

$ErrorActionPreference = "Continue"

$Container = "dday-pg"
$Database  = "dday"

function Stop-Backup($text) {
    Write-Host "ERROR: $text" -ForegroundColor Red
    exit 1
}

if (-not $Folder) { Stop-Backup "say where: -Folder <path>" }
if ($Keep -lt 1) { Stop-Backup "-Keep has to be 1 or more." }

New-Item -ItemType Directory -Force $Folder | Out-Null
if (-not (Test-Path $Folder -PathType Container)) { Stop-Backup "cannot create the folder $Folder" }
$Folder = (Resolve-Path $Folder).ProviderPath

$name   = "dday-" + (Get-Date -Format "yyyyMMdd-HHmmss") + ".dump"
$inside = "/tmp/$name"
$part   = Join-Path $Folder "$name.part"
$file   = Join-Path $Folder $name

# written and read again inside the container: PowerShell 5.1 breaks a binary file that goes through a pipe
docker exec $Container pg_dump -U postgres -d $Database -Fc -f $inside
$failed = ($LASTEXITCODE -ne 0)
if (-not $failed) {
    docker exec $Container pg_restore --list $inside | Out-Null
    $failed = ($LASTEXITCODE -ne 0)
}
if (-not $failed) {
    docker cp "${Container}:$inside" $part | Out-Null
    $failed = ($LASTEXITCODE -ne 0)
}
docker exec $Container rm -f $inside | Out-Null
if ($failed -or -not (Test-Path $part) -or (Get-Item $part).Length -eq 0) {
    if (Test-Path $part) { Remove-Item $part -Confirm:$false }
    Stop-Backup "the backup failed. The ones of before are still there."
}

Move-Item $part $file
if (-not (Test-Path $file)) { Stop-Backup "cannot write $file" }

# only the files of this script, and only after a good one
$old = Get-ChildItem $Folder -File | Where-Object { $_.Name -match "^dday-\d{8}-\d{6}\.dump$" } | Sort-Object Name -Descending | Select-Object -Skip $Keep
foreach ($f in $old) {
    Remove-Item $f.FullName -Confirm:$false
    Write-Host "Removed $($f.Name)"
}

Write-Host ("Ready: {0} ({1:N0} KB)" -f $file, ((Get-Item $file).Length / 1KB)) -ForegroundColor Green
exit 0
