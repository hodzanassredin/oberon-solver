#!/bin/bash
# chk.sh ./Sub/Mod/X.cp — первая ошибка `obv check` (или OK), строка TSV.
# Заглушки по вариантам (sweep.sh stubs): gen (Mod64, Mod, Mod64Active, ModActive), genMod, genModActive,
# genMod64Active, genModWin (свой вариант первым). Модуль пробует сначала заглушки своего каталога варианта (Sub/Mod64Active/ —
# genMod64Active; не вариант — gen), затем остальные; первый набор без ошибки — выбор, иначе ошибка первого.
# Выбор пишется в $SWEEP_OUT/sel/<ключ> (его читает ver.sh).
. "$(dirname "$0")/common.sh"
f="$1"; key=$(echo "$f" | tr '/.' '__')
one() {
	timeout "${CHK_TMO:-60}" "$REPO/bin/obv" check "$ACTIVE_BB/$f" --dialect cp ${SWEEP_ANN:+--annotations "$SWEEP_ANN"} --stubs "$REPO/tests/cp_real/stubs" \
		--stubs "$SWEEP_OUT/$1" 2>&1 >/dev/null | grep -m1 error
}
case "$f" in
	*/Mod64Active/*) order="genMod64Active gen genModActive genMod";;
	*/ModActive/*) order="genModActive genMod64Active genMod gen";;
	*/Mod/*) order="genMod gen genModActive genMod64Active";;
	*/ModWin/*) order="genModWin gen genMod genMod64Active genModActive";;
	*) order="gen genMod genMod64Active genModActive";;
esac
sel=""; first=""
for g in $order; do
	[ -d "$SWEEP_OUT/$g" ] || continue
	r=$(one $g)
	[ -z "$sel" ] && { sel=$g; first="$r"; }
	if [ -z "$r" ]; then sel=$g; first=""; break; fi
done
mkdir -p "$SWEEP_OUT/sel"; echo "$sel" >"$SWEEP_OUT/sel/$key"
printf '%s\t%s\n' "$f" "${first:-OK}"
