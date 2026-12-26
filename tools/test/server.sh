#!/bin/bash
# Scratch server in Docker for the tests; it removes itself after <seconds>.
#   tools/test/server.sh <port> <seconds> <gamex86_64.so> <run folder> [+set x y ...]
# DDAY_DB=1 before the command: with the local database (scripts/setup-db.ps1) and not with text files.
# MAP=<map> before the command: that map and not dday2. MAPS="a b": more maps to have at hand.
# DDAY_BIND=0.0.0.0: other PCs can join; without it, only this one.
# DDAY_DOCKER="--dns 192.0.2.1": more options for docker run.
# The run folder keeps the data between runs (soldiers/, logs). rcon password: pocpoc. Log: <run folder>/server.log
port=$1; secs=$2; so=$3; run=$4; shift 4
here="$(cd "$(dirname "$0")/../.." && pwd)"; inst="/d/2022/ddaychile/installer/Dday Normandy/dday"; mkdir -p "$run/dday/maps" "$run/dday/navigation" "$run/dday/stats" "$run/dday/ents" "$run/dday/cover"
cp "${DDAY_ENGINE:-/d/2022/dday-poc-server/r1q2ded}" "$run/"; cp "$so" "$run/dday/gamex86_64.so"
for m in dday1 dday2 ${MAP:-dday2} $MAPS; do cp -u "$inst/maps/$m.bsp" "$run/dday/maps/" 2>/dev/null; cp -u "$inst/navigation/$m".* "$run/dday/navigation/" 2>/dev/null; cp -u "$inst/ents/$m".* "$run/dday/ents/" 2>/dev/null; cp -u "$here/maps/$m.bsp" "$run/dday/maps/" 2>/dev/null; cp -u "$here/navigation/$m".* "$run/dday/navigation/" 2>/dev/null; done; cp -ru "$here/ents" "$here/models" "$run/dday/"
[ -n "$DDAY_DB" ] && { cp "$here/secrets/db_password" "$run/" || exit 1; set -- +set db_host host.docker.internal +set db_port 5435 "$@"; }
w="$(cygpath -m "$(cd "$run" && pwd)")"
MSYS_NO_PATHCONV=1 timeout "$secs" docker run --rm $DDAY_DOCKER --user 1000:1000 -e HOME=/tmp --cpus 0.7 --memory 300m --add-host host.docker.internal:host-gateway --name "dd-test-$port" \
 -p ${DDAY_BIND:-127.0.0.1}:$port:27910/udp -v "$w:/q2" -v "D:/Quake 2/baseq2:/q2/baseq2:ro" "${DDAY_RUN_IMAGE:-vrx-builder:latest}" bash -c \
 "cd /q2 && exec ./r1q2ded +set dedicated 1 +set game dday +set deathmatch 1 +set maxclients 16 +set public 0 +set death_msg 3 +set ffa 1 +set motd_time 1 +set rcon_password pocpoc $* +map ${MAP:-dday2}" > "$run/server.log" 2>&1
docker rm -f "dd-test-$port" >/dev/null 2>&1; exit 0
