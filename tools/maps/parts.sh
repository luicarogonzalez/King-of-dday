#!/bin/bash
# What each part of a map costs, all at once: parts.sh <map script> <folder> <part> ...
s=$1; d=$2; shift 2; mkdir -p "$d"
for p in "$@"; do (python $s "$(cygpath -m "$d")/$p" only=$p,spots fast dark > "$d/$p.txt" 2>&1) & done; wait
for p in "$@"; do printf '%-8s ' $p; grep -h "faces\|failed\|LEAK\|Error\|MAX_" "$d/$p.txt" | tr '\n' ' '; echo; done
