#!/bin/bash
# $1 = relative path; prints path \t status \t totals \t seconds
S=/tmp/claude-1000/-home-hodza-sources-oberon-solver/bc98c600-c233-424f-b5d3-fc147d08762e/scratchpad
f="$1"; key=$(echo "$f" | tr '/.' '__'); t0=$(date +%s)
timeout ${TMO:-90} /home/hodza/sources/oberon-solver/bin/obv verify "/home/hodza/sources/active_bb/$f" --dialect cp --stubs /home/hodza/sources/oberon-solver/tests/cp_real/stubs --stubs $S/gen2 --safety --keep-going > $S/out2/$key.txt 2>&1; rc=$?
t1=$(date +%s); tot=$(grep -m1 '^Total:' $S/out2/$key.txt); sk=$(grep -c 'SKIPPED' $S/out2/$key.txt); err=$(grep -m1 'error' $S/out2/$key.txt | cut -c1-200)
echo "$f	rc=$rc	${tot:-none}	skipped=$sk	$((t1-t0))s	${err}"
