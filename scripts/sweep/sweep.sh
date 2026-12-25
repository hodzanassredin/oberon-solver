#!/bin/bash
# Прогон всего active_bb: scripts/sweep/README.md.
#   scripts/sweep/sweep.sh [stage...]   stage: snapshot list stubs check verify rerun report (по умолчанию все)
set -eu
. "$(dirname "$0")/common.sh"
S="$REPO/scripts/sweep"
JOBS="${JOBS:-10}"; TMO="${TMO:-2400}"; TMO2="${TMO2:-3600}"
# ADR 0012 п. 54: итог модуля определяют только детерминированные бюджеты — запросы z3 на процедуру
# (--query-budget) и мера работы (--work-budget на процедуру, --module-work-budget на модуль: символы новых строк,
# операции ObvMap/ObvAst, :rlimit z3 — в секундах «ненагруженной машины»). --deadline по часам — лишь страховка
# (строка «Budget: … N emergency caps» вывода; цель — 0 у всех модулей), TMO — внешний тайм-аут. SWEEP_BUDGET=0 — без них
budget() { [ "${SWEEP_BUDGET:-1}" = 0 ] && return
	echo "--query-budget ${SWEEP_QUERIES:-4000} --work-budget ${SWEEP_WORK:-60} --module-work-budget ${SWEEP_MWORK:-360} --deadline $(( $1 * 90 / 100 ))"; }
mkdir -p "$SWEEP_OUT/out"
stages="${*:-snapshot list stubs check verify rerun report}"
for st in $stages; do
	echo "== $st $(date +%T)" >&2
	case "$st" in
	snapshot)  # копия .work/bb, чтобы пересборка не мешала прогону
		rm -rf "$SWEEP_OUT/bb"; cp -a "$REPO/.work/bb" "$SWEEP_OUT/bb"; export OBV_WORK="$SWEEP_OUT/bb";;
	list)
		(cd "$ACTIVE_BB" && find . -name '*.cp' -not -path '*/.work/*' | LC_ALL=C sort) >"$SWEEP_OUT/cps.txt"
		wc -l <"$SWEEP_OUT/cps.txt" >&2;;
	stubs)  # заглушки всех модулей дерева (ручные tests/cp_real/stubs приоритетнее при проверке)
		rm -rf "$SWEEP_OUT/gen"; mkdir -p "$SWEEP_OUT/gen"
		mods=$(cd "$ACTIVE_BB" && xargs -a "$SWEEP_OUT/cps.txt" grep -a -h -m1 -oP '^\s*MODULE\s+\K\w+' | sort -u)
		"$REPO/bin/obv" stubgen "$ACTIVE_BB" "$SWEEP_OUT/gen" ${SWEEP_ANN:+"--annotations=$SWEEP_ANN"} $mods 2>"$SWEEP_OUT/stubgen.log" || true
		# по каталогу варианта модуля (chk.sh): genMod, genModActive, genMod64Active, genModWin — свой вариант первым
		for v in Mod:Mod,Mod64,ModActive,Mod64Active ModActive:ModActive,Mod,Mod64Active,Mod64 \
			Mod64Active:Mod64Active,Mod64,ModActive,Mod ModWin:ModWin,Mod64,Mod,Mod64Active,ModActive; do
			d="$SWEEP_OUT/gen${v%%:*}"; rm -rf "$d"; mkdir -p "$d"
			"$REPO/bin/obv" stubgen "$ACTIVE_BB" "$d" "--order=${v#*:}" ${SWEEP_ANN:+"--annotations=$SWEEP_ANN"} $mods 2>>"$SWEEP_OUT/stubgen.log" || true
		done
		ls "$SWEEP_OUT/gen" | wc -l >&2;;
	check)
		xargs -a "$SWEEP_OUT/cps.txt" -P "$JOBS" -n1 "$S/chk.sh" >"$SWEEP_OUT/check.tsv";;
	verify)
		awk -F'\t' '$2=="OK"{print $1}' "$SWEEP_OUT/check.tsv" | TMO="$TMO" VER_FLAGS="${VER_FLAGS:-} $(budget "$TMO")" xargs -P "$JOBS" -n1 "$S/ver.sh" >"$SWEEP_OUT/ver1.tsv";;
	rerun)  # тайм-ауты первого прохода — с TMO2
		awk -F'\t' '$2=="rc=124"{print $1}' "$SWEEP_OUT/ver1.tsv" | TMO="$TMO2" VER_FLAGS="${VER_FLAGS:-} $(budget "$TMO2")" xargs -r -P "$JOBS" -n1 "$S/ver.sh" >"$SWEEP_OUT/ver2.tsv";;
	report)
		python3 -I "$S/report.py" && python3 -I "$S/fails.py" && python3 -I "$S/doc.py";;
	*) echo "неизвестный этап $st" >&2; exit 2;;
	esac
done
