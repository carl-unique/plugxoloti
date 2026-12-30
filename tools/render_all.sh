#!/bin/bash
# render_all.sh <plxtest.exe> <roots.txt> <log dir> <patch folder>...  - one process per patch, 5 at a time
X="$1"; ROOTS="$2"; LOG="$3"; shift 3; export X ROOTS LOG; mkdir -p "$LOG"; rm -f "$LOG"/*.log
find "$@" -name '*.axp' -print0 | xargs -0 -P 5 -I{} bash -c 'n=$(basename "$1" .axp); timeout 40 "$X" render "$ROOTS" - "$1" > "$LOG/$n.log" 2>&1; c=$?; [ $c -ne 0 ] && echo "CRASH($c) $n" >> "$LOG/$n.log"' _ {}
echo "OK $(cat "$LOG"/*.log | grep -c '^OK')  PART $(cat "$LOG"/*.log | grep -c '^PART')  CRASH $(cat "$LOG"/*.log | grep -c '^CRASH')"
echo "silent:"; cat "$LOG"/*.log | tr -d '\r' | grep 'peak 0.000' | sed 's/  modules.*errors/ errors/;s/build.*//' | paste -sd';'
echo "remaining errors:"; cat "$LOG"/*.log | tr -d '\r' | grep '^       ' | sed 's/^ *[^:]*: //' | sort | uniq -c | sort -rn | head -40 | cut -c1-130
echo "slowest builds:"; cat "$LOG"/*.log | tr -d '\r' | grep -oE '^(OK|PART) .*rebuild [0-9.]+ ms/[0-9]+' | sed -E 's/(.*) build ([0-9]+) ms(.*)/\2 ms build |\1|\3/' | sort -rn | head -5
