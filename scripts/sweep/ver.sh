#!/bin/bash
# ver.sh ./Sub/Mod/X.cp — режим безопасности; вывод в $SWEEP_OUT/out/<ключ>.txt,
# строка TSV: путь, код, Total, число SKIPPED, секунды, первая ошибка [, Trust — при VER_FLAGS=--trust-report,
# TASK.md 14.5: необязательный седьмой столбец]. Тайм-аут — TMO (с).
. "$(dirname "$0")/common.sh"
f="$1"; key=$(echo "$f" | tr '/.' '__'); o="$SWEEP_OUT/out/$key.txt"; t0=$(date +%s)
sel=$(cat "$SWEEP_OUT/sel/$key" 2>/dev/null || echo gen)
timeout "${TMO:-180}" "$REPO/bin/obv" verify "$ACTIVE_BB/$f" --dialect cp ${SWEEP_ANN:+--annotations "$SWEEP_ANN"} --stubs "$REPO/tests/cp_real/stubs" \
	--stubs "$SWEEP_OUT/$sel" --safety --keep-going $VER_FLAGS >"$o" 2>&1; rc=$?
t1=$(date +%s); tot=$(grep -m1 '^Total:' "$o"); sk=$(grep -c 'SKIPPED' "$o"); err=$(grep -m1 'error' "$o" | cut -c1-200)
tr=$(grep -m1 '^Trust:' "$o")
printf '%s\trc=%s\t%s\tskipped=%s\t%ss\t%s%s\n' "$f" "$rc" "${tot:-none}" "$sk" "$((t1-t0))" "$err" "${tr:+	$tr}"
