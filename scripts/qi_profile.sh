#!/usr/bin/env bash
# Сводка срабатываний кванторов z3 по :qid (TASK.md 13.7, docs/qi_profile.md).
#
#   scripts/qi_profile.sh [-n N] FILE...
#
# FILE — вывод bin/obv verify ... --qi-trace DIR:
#   *.qi  — stderr z3 со smt.qi.profile=true: строки «[quantifier_instances] qid : count : ...»
#           (z3 печатает их при каждом сбросе контекста, нарастающим итогом — берётся максимум);
#   *.log — журнал trace=true (формат Axiom Profiler): считаются [new-match] по [mk-quant] #id qid.
# Печать: N (по умолчанию 20) самых частых qid, затем суммы по виду — средняя часть имени
# <ctx>/<вид>/<n> (spec, objinv, frame, lemma.L, ...) или ax.<f> для аксиом преамбул.
set -u
N=20
if [ "${1:-}" = "-n" ]; then N="$2"; shift 2; fi
[ $# -gt 0 ] || { sed -n '2,12p' "$0"; exit 2; }
for f in "$@"; do
	case "$f" in
		*.log)
			awk '
				$1 == "[mk-quant]" { q[$2] = $3 }
				$1 == "[new-match]" { id = $3; c[(id in q) ? q[id] : id]++ }
				END { for (k in c) printf "%d\t%s\n", c[k], k }' "$f";;
		*)
			awk -F' : ' '
				/^\[quantifier_instances\]/ {
					k = $1; sub(/^\[quantifier_instances\] */, "", k); gsub(/ +$/, "", k)
					n = $2 + 0; if (n > c[k]) c[k] = n }
				END { for (k in c) printf "%d\t%s\n", c[k], k }' "$f";;
	esac >"${TMPDIR:-/tmp}/qi_profile.$$"
	total=$(awk -F'\t' '{ s += $1 } END { print s + 0 }' "${TMPDIR:-/tmp}/qi_profile.$$")
	echo "== $f: $total instances"
	sort -t$'\t' -k1,1nr "${TMPDIR:-/tmp}/qi_profile.$$" | head -n "$N" | awk -F'\t' '{ printf "%10d  %s\n", $1, $2 }'
	echo "-- by kind"
	awk -F'\t' '{
		k = $2; n = split(k, p, "/")
		if (k ~ /^ax\./) kind = p[1]; else if (n >= 3) kind = p[n - 1]; else kind = k
		s[kind] += $1 }
		END { for (k in s) printf "%d\t%s\n", s[k], k }' "${TMPDIR:-/tmp}/qi_profile.$$" \
		| sort -t$'\t' -k1,1nr | awk -F'\t' '{ printf "%10d  %s\n", $1, $2 }'
	rm -f "${TMPDIR:-/tmp}/qi_profile.$$"
done
