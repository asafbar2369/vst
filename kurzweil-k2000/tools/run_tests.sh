#!/bin/sh
# run_tests.sh PROGRAM OUT [JOBS] [TEXT]: every test of a test program (those with TEXT in their name) in a process of its own, JOBS
# at a time. Leaves a log for each in the folder OUT, and OUT/results.tsv: name, result, what a BLOCKED one needs, seconds.
set -eu
program=$1; out=$2; jobs=${3:-4}; text=${4:-}
mkdir -p "$out"
K2_SAVED_RAM=${K2_SAVED_RAM:-$out/saved}; export K2_SAVED_RAM program out
"$program" --list | grep -e "$text" > "$out/names"
one='name=$1; t=$(date +%s.%N); "$program" "=$name" > "$out/$name.log" 2>&1 || true
r=$(sed -n "s/^\[ \(PASS\|FAIL\|SKIPPED\|BLOCKED\) *\] .*/\1/p" "$out/$name.log" | tail -1)
w=$(sed -n "s/^  blocked: needs //p" "$out/$name.log" | tail -1)
printf "%s\t%s\t%s\t%.1f\n" "$name" "${r:-FAIL}" "$w" "$(echo "$(date +%s.%N) - $t" | bc)" > "$out/$name.tsv"'
# the shared memory file first, so that it is made once
"$program" =fw387_options > /dev/null 2>&1 || true
xargs -P "$jobs" -I{} sh -c "$one" sh {} < "$out/names"
while read -r name; do cat "$out/$name.tsv"; done < "$out/names" > "$out/results.tsv"
cut -f2 "$out/results.tsv" | sort | uniq -c
! grep -q "	FAIL	" "$out/results.tsv"
