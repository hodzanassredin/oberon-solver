#!/usr/bin/env bash
# Сверка движка WP (--ivl-wp, TASK.md 13.6 этап 3, docs/discussion/ivl.md) с символьным исполнением:
# по каждому случаю — вердикты обязательств (proc, строка, столбец, метка -> статус) и время verify.
#   scripts/ivl_wp.sh                 # весь корпус: случаи verdict/bitvec манифеста, examples/cp, tests/cp_real, tests/*/ CP
#   scripts/ivl_wp.sh FILE[|FLAGS]... # только эти случаи (раздел ворот ivl-wp)
# Вывод: строка на случай «same|DIFF  t_sym t_wp  путь», затем итог; DIFF перечисляет обязательства.
# Код 1 — есть обязательство, FAIL/UNKNOWN символьного движка, которое WP объявил PROVED при FAIL (недопустимо),
# или иное расхождение; IVL_WP_ALLOW_DIFF=1 — расхождения UNKNOWN<->PROVED только печатаются.
set -u
export LC_ALL=C
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2
OBV="$ROOT/bin/obv"
G="$ROOT/tests/golden"
VZ3="$ROOT/vendor/z3-root/usr/bin/z3"
if [ -z "${OBV_Z3:-}" ] && [ -x "$VZ3" ]; then export OBV_Z3="$VZ3"; fi
T="$(mktemp -d "${TMPDIR:-/tmp}/obv-ivlwp.XXXXXX")"
trap 'rm -rf "$T"' EXIT
CPSTUBS="--stubs $ROOT/tests/cp_real/stubs"
declare -a CASES
absflags() {
	local out="" prev=""
	for f in $1; do
		case "$prev" in --stubs|--annotations) f="$ROOT/$f";; esac
		out="$out $f"; prev="$f"
	done
	printf '%s' "$out"
}
if [ $# -gt 0 ]; then
	for c in "$@"; do CASES+=("$c"); done
else
	while IFS=$'\t' read -r kind key path flags; do
		case "$kind" in verdict|bitvec) ;; *) continue;; esac
		case " $flags " in *" --safety "*) continue;; esac
		CASES+=("$path|$(absflags "$flags")")
	done <"$G/manifest.tsv"
	for f in examples/cp/*.cp tests/cp_real/*.cp tests/cp_real/slice/*.cp tests/cp_imeth/*.cp tests/formal_*/*.cp tests/frames/*.cp; do
		[ -f "$f" ] && CASES+=("$f|$CPSTUBS")
	done
fi
verdicts() {	# JSON verify -> строки «proc line col label status»
	awk '
		/"proc":/ { p=$0; sub(/.*"proc": "/,"",p); sub(/".*/,"",p) }
		/"status":/ { s=$0; sub(/.*"status": "/,"",s); sub(/".*/,"",s) }
		/"line":/ && p!="" { l=$0; gsub(/[^0-9]/,"",l) }
		/"col":/ && p!="" { c=$0; gsub(/[^0-9]/,"",c) }
		/"label":/ && p!="" { b=$0; sub(/.*"label": "/,"",b); sub(/",?$/,"",b); print p "\t" l "\t" c "\t" b "\t" s; p="" }
	' "$1"
}
now() { date +%s.%N; }
n=0; same=0; diff=0; unsound=0; other=0; ts=0; tw=0; k=0
for c in "${CASES[@]}"; do
	path="${c%%|*}"; flags=""; [ "$path" != "$c" ] && flags="${c#*|}"
	k=$((k + 1)); n=$((n + 1))
	t0=$(now); "$OBV" verify "$path" $flags >"$T/s$k.json" 2>/dev/null; t1=$(now)
	"$OBV" verify "$path" $flags --ivl-wp >"$T/w$k.json" 2>/dev/null; t2=$(now)
	a=$(echo "$t1 - $t0" | bc); b=$(echo "$t2 - $t1" | bc)
	ts=$(echo "$ts + $a" | bc); tw=$(echo "$tw + $b" | bc)
	verdicts "$T/s$k.json" >"$T/s$k.v"; verdicts "$T/w$k.json" >"$T/w$k.v"
	if cmp -s "$T/s$k.v" "$T/w$k.v"; then
		same=$((same + 1)); printf 'same  %7.2f %7.2f  %s\n' "$a" "$b" "$path"
	else
		diff=$((diff + 1)); printf 'DIFF  %7.2f %7.2f  %s\n' "$a" "$b" "$path"
		paste "$T/s$k.v" "$T/w$k.v" | awk -F'\t' '$5 != $10 { print "      " $1 " " $2 ":" $3 " " $4 ": " $5 " -> " $10 }'
		if paste "$T/s$k.v" "$T/w$k.v" | awk -F'\t' '$5 == "failed" && $10 == "proved" { bad=1 } END { exit !bad }'; then
			unsound=$((unsound + 1)); echo "      UNSOUND: FAIL -> PROVED"
		elif [ -z "${IVL_WP_ALLOW_DIFF:-}" ] || [ "$(wc -l <"$T/s$k.v")" != "$(wc -l <"$T/w$k.v")" ]; then
			other=$((other + 1))
		fi
	fi
done
printf 'ivl_wp: %d cases, %d same, %d differ (%d FAIL->PROVED); time symbolic %.1f s, wp %.1f s\n' "$n" "$same" "$diff" "$unsound" "$ts" "$tw"
[ "$unsound" -eq 0 ] && [ "$other" -eq 0 ]
