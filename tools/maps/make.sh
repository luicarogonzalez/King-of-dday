#!/bin/bash
# A map of the mod from its script to maps/ and navigation/: make.sh <map> <work folder> <gamex86_64.so> [fast]      (some 90 seconds)
cd "$(dirname "$0")"; m=$1; d="$(cygpath -m "$2")"; so="$(cygpath -m "$3")"; shift 3
python $m.py "$d" "$@" 2>&1 | grep "faces\|light\|Error\|failed\|line \|\*\*\|LEAK\|brushes" ; [ "${PIPESTATUS[0]}" = 0 ] || exit 1
mkdir -p ../../maps; cp "$d/quake2/ddmap/maps/$m.bsp" ../../maps/$m.bsp.new && mv ../../maps/$m.bsp.new ../../maps/$m.bsp
python spots.py $m write; python routes.py ${PORT:-27964} "$so" "$d/run$RANDOM" $m "sv cover measure" | grep -v "^$"; python navclean.py $m; python navview.py ../../navigation/$m.nav "$d/$m-nav.png"; python camps.py $m
