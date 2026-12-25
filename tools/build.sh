#!/bin/bash
# Compiles src/ in the vrx-builder Docker image (Debian 12 with libpq, for p_store.c) and leaves gamex86_64.so in the folder given (a new or existing one).
#   tools/build.sh <out folder>
set -e
here="$(cd "$(dirname "$0")/.." && pwd)"; out="$1"; mkdir -p "$out"
w() { cygpath -m "$1" 2>/dev/null || echo "$1"; }
MSYS_NO_PATHCONV=1 docker run --rm --cpus 3 -v "$(w "$here"):/s:ro" -v "$(w "$(cd "$out" && pwd)"):/out" --entrypoint bash "${DDAY_IMAGE:-vrx-builder:latest}" -c \
 "cp -r /s/src /b && cd /b && sed -i 's/\r\$//' Makefile && make -j4 build_release > /out/build.log 2>&1; e=\$?; [ \$e = 0 ] && cp gamex86_64.real.so /out/gamex86_64.so; exit \$e" || { grep -E "error|undefined" -A3 "$out/build.log" | head -40; exit 1; }
grep -E "p_(soldier|store|traps|talents|moneybag).*warning" -A3 "$out/build.log" || true
echo "ok $(ls -la "$out/gamex86_64.so" | awk '{print $5}') bytes"
