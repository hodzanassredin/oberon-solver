#!/bin/bash
f="$1"; r=$(timeout 60 /home/hodza/sources/oberon-solver/bin/obv check "/home/hodza/sources/active_bb/$f" --dialect cp --stubs /home/hodza/sources/oberon-solver/tests/cp_real/stubs --stubs /tmp/claude-1000/-home-hodza-sources-oberon-solver/bc98c600-c233-424f-b5d3-fc147d08762e/scratchpad/gen2 2>&1 >/dev/null | grep -m1 error); echo "$f	${r:-OK}"
