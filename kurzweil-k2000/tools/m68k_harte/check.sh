#!/usr/bin/env bash
# Runs all vectors made by convert_singlestep.py, in parts at the same time, and compares with what is known and explained in
# HARDWARE_ACCURACY_REPORT.md: everything passes but parts of CHK, LINK and STOP.
#   tools/m68k_harte/check.sh <m68k_harte> <folder with .m68t>
set -uo pipefail
program=$1 folder=$2 parts=$(mktemp -d)
ls "$folder"/*.m68t | xargs -n1 basename | sed 's/\.m68t$//' | split -n r/4 - "$parts/list"
for list in "$parts"/list??; do "$program" "$folder" --only "$(paste -sd, "$list")" --max-fail 2 > "$list.out" 2>&1 & done
wait
cat "$parts"/*.out | grep -E '^total'
grep -hE '^[A-Za-z0-9._]+: [0-9]+/[0-9]+' "$parts"/*.out | grep -v '^total' | sed 's/ (.*//' | awk '{split($2, n, "/"); if (n[1] != n[2]) print}' | sort > "$parts/left"
cat "$parts/left"
files=$(cat "$parts"/*.out | grep -E '^[A-Za-z0-9._]+: [0-9]+/[0-9]+' | grep -vc '^total')
if [ "$files" != "$(ls "$folder"/*.m68t | wc -l)" ]; then echo "only $files files were compared"; exit 1; fi
if diff "$parts/left" - <<'KNOWN'; then echo "as known: $files files"; else echo "differs from what is known"; exit 1; fi
CHK: 1217/1523
LINK: 2174/2500
STOP: 1270/2500
KNOWN
