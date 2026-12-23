#!/bin/bash
# chk.sh ./Sub/Mod/X.cp — первая ошибка `obv check` (или OK), строка TSV.
. "$(dirname "$0")/common.sh"
f="$1"
r=$(timeout "${CHK_TMO:-60}" "$REPO/bin/obv" check "$ACTIVE_BB/$f" --dialect cp --stubs "$REPO/tests/cp_real/stubs" \
	--stubs "$SWEEP_OUT/gen" 2>&1 >/dev/null | grep -m1 error)
printf '%s\t%s\n' "$f" "${r:-OK}"
