#!/bin/bash
# Kings of Normandy database, on the production machine. deploy/setup-dday-db.ps1 uploads it with the schema and runs it.
#   bash dday-db-setup.sh <schema.sql> <folder of the server>
# It can be run again: it creates what is missing and never deletes. Passwords are made here and stay here:
#   <folder>/db_password    role dday, of the game (read and write)
#   <folder>/web_db_url     role dday_web, of the API: it can only read the two views of the ranking
set -e
schema=$1; dir=$2; hba=${HBA:-/etc/postgresql/16/main/pg_hba.conf}; host=${DB_HOST:-10.194.0.2}
sql() { ${PSQL:-sudo -u postgres psql} -X -q -v ON_ERROR_STOP=1 "$@"; }
secret() { head -c 32 /dev/urandom | od -An -tx1 | tr -d ' \n' | cut -c1-40; }
umask 077; mkdir -p "$dir"

[ "$(sql -Atc "SELECT 1 FROM pg_database WHERE datname = 'dday'")" = 1 ] || { sql -c "CREATE DATABASE dday"; echo "database dday created"; }
sql -d dday -1 < "$schema"
# nobody else comes in: by default any role could
sql -c "REVOKE CONNECT ON DATABASE dday FROM PUBLIC; GRANT CONNECT ON DATABASE dday TO dday, dday_web;"

if [ ! -s "$dir/db_password" ]; then
	pw=$(secret); echo "ALTER ROLE dday PASSWORD '$pw'" | sql; printf '%s' "$pw" > "$dir/db_password"; echo "password of dday made"
fi
if [ ! -s "$dir/web_db_url" ]; then
	pw=$(secret); echo "ALTER ROLE dday_web PASSWORD '$pw'" | sql; printf 'postgres://dday_web:%s@%s:5432/dday' "$pw" "$host" > "$dir/web_db_url"; echo "password of dday_web made"
fi

# the API comes from Cloud Run by the internal network, as the one of Vortex
line="host    dday      dday_web    10.128.0.0/9     scram-sha-256"
if [ -z "$NO_HBA" ] && ! sudo grep -q "dday_web" "$hba"; then
	sudo cp -p "$hba" "$hba.before-dday"; echo "$line" | sudo tee -a "$hba" > /dev/null; sql -c "SELECT pg_reload_conf()" > /dev/null; echo "pg_hba: dday_web"
fi

# a copy each day, seven days, like the one of Vortex
if [ -z "$NO_CRON" ] && ! sudo crontab -u postgres -l 2>/dev/null | grep -q "dday-"; then
	{ sudo crontab -u postgres -l 2>/dev/null; echo '40 7 * * * pg_dump -Fc dday > /var/lib/postgresql/backups/dday-$(date +\%F).dump && find /var/lib/postgresql/backups -name "dday-*.dump" -mtime +7 -delete'; } | sudo crontab -u postgres -
	echo "daily backup added"
fi
echo "ready: schema version $(sql -d dday -Atc 'SELECT max(version) FROM schema_version'), $(sql -d dday -Atc 'SELECT count(*) FROM soldiers') soldiers"
