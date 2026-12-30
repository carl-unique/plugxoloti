#!/bin/bash
# render_batch.sh <plxtest.exe> <roots.txt> <patch list> <log dir> [jobs=6] [batch=25]
# Plays every patch in the list for 2 s. A batch shares one process; after a crash or hang the batch goes on behind the patch that caused it.
X="$1"; ROOTS="$2"; LIST="$3"; LOG="$4"; J="${5:-6}"; N="${6:-25}"; export X ROOTS LOG; mkdir -p "$LOG"; rm -f "$LOG"/b_*
split -l "$N" -d -a 4 "$LIST" "$LOG/b_"
one() { l="$1"; : > "$l.log"
  while [ -s "$l" ]; do
    timeout 75 "$X" render "$ROOTS" - "@$l" > "$l.out" 2>&1; c=$?; tr -d '\r' < "$l.out" >> "$l.log"; [ $c -eq 0 ] && break
    k=$(grep -c '^START' "$l.out"); [ "$k" -eq 0 ] && { echo "CRASH($c) before first patch" >> "$l.log"; break; }
    if [ $c -eq 124 ] && [ "$k" -gt 3 ]; then k=$((k-1)); else echo "CRASH($c) $(sed -n "${k}p" "$l")" >> "$l.log"; fi   # 124 late in a batch = just out of time: retry that patch
    tail -n +$((k+1)) "$l" > "$l.rest"; mv "$l.rest" "$l"
  done; }
export -f one; ls "$LOG"/b_???? | xargs -P "$J" -I{} bash -c 'one {}'
cat "$LOG"/b_*.log > "$LOG/all.txt"; a="$LOG/all.txt"
echo "OK $(grep -c '^OK' "$a")  PART $(grep -c '^PART' "$a")  UNREADABLE $(grep -c '^UNREADABLE' "$a")  CRASH/HANG $(grep -c '^CRASH' "$a")"
echo "OK and audible: $(grep '^OK' "$a" | grep -vc 'peak 0.000')"; grep '^CRASH' "$a" | sed 's/ .*\// /' | head -12
echo "remaining errors:"; grep '^       ' "$a" | sed 's/^ *[^:]*: //' | sort | uniq -c | sort -rn | head -${TOP:-30} | cut -c1-150
