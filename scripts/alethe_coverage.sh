#!/usr/bin/env bash
# Проверка доказательств cvc5 (Alethe) на CP вместо carcara (TASK.md 14.2): замер на корпусе gate.
#   scripts/alethe_coverage.sh          # случаи certify из манифеста
#   scripts/alethe_coverage.sh --all    # и все случаи verdict (долго: cvc5 на каждом доказанном обязательстве)
# По файлу: статусы CP (checked/holey/unchecked/rejected/unconfirmed/kernel) и таблица согласия с carcara
# (если он установлен); в конце — итог и правила Alethe, не закрытые CP (шаги-дыры), с числами.
# Нужен cvc5 (иначе выход 0 с SKIP). Файлы доказательств — в .work/alethe-coverage.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OBV="$ROOT/bin/obv"
VZ3="$ROOT/vendor/z3-root/usr/bin/z3"
if [ -z "${OBV_Z3:-}" ] && [ -x "$VZ3" ]; then export OBV_Z3="$VZ3"; fi
command -v cvc5 >/dev/null 2>&1 || [ -x "$HOME/.local/bin/cvc5" ] || [ -n "${CVC5:-}" ] || { echo "SKIP: cvc5 is not installed"; exit 0; }
W="${ALETHE_WORK:-$ROOT/.work/alethe-coverage}"; rm -rf "$W"; mkdir -p "$W"
cd "$ROOT" || exit 2
kinds="certify"; [ "${1:-}" = "--all" ] && kinds="certify verdict"
n=0; : >"$W/summary.txt"; : >"$W/agree.txt"
while IFS=$'\t' read -r kind key path flags; do
	case " $kinds " in *" $kind "*) ;; *) continue;; esac
	af=""; prev=""
	for g in $flags; do case "$prev" in --stubs|--annotations) g="$ROOT/$g";; esac; af="$af $g"; prev="$g"; done
	n=$((n + 1)); d="$W/$n"; mkdir -p "$d"
	out="$("$OBV" verify "$path" $af --certify --certify-out "$d" 2>/dev/null)"
	s="$(printf '%s\n' "$out" | sed -n 's/^ *"certify": "\(.*\)",\{0,1\}$/\1/p')"
	a="$(printf '%s\n' "$out" | sed -n 's/^ *"certify_agreement": "\(.*\)",\{0,1\}$/\1/p')"
	echo "$kind $path: ${s:-no result}"; [ -z "$a" ] || echo "    $a"
	printf '%s\n' "$s" >>"$W/summary.txt"; [ -z "$a" ] || printf '%s\n' "$a" >>"$W/agree.txt"
done <tests/golden/manifest.tsv
sum() { sed -n "s/.*$1 \([0-9]*\).*/\1/p" "$W/summary.txt" | awk '{s+=$1} END {print s+0}'; }
num() { sed -n "s/.*$1/\1/p" "$W/summary.txt" | awk '{s+=$1} END {print s+0}'; }
echo "TOTAL proved: $(num 'certify: \([0-9]*\) proved.*') ; CP checked: $(num 'checked in CP: \([0-9]*\) valid.*') ; holey: $(num ' \([0-9]*\) valid with unchecked steps.*') ; unchecked: $(num 'unchecked: \([0-9]*\)\].*') ; rejected: $(num 'CP rejected: \([0-9]*\);.*') ; unconfirmed: $(num 'not confirmed by cvc5: \([0-9]*\);.*') ; kernel: $(num 'not re-run): \([0-9]*\).*')"
if [ -s "$W/agree.txt" ]; then
	echo "AGREEMENT CP/carcara (obligations):"
	sed 's/^CP\/carcara://; s/; same status.*//' "$W/agree.txt" | tr ',' '\n' | sed 's/^ *//' | grep -v '^none$' \
		| awk '{c[$1]+=$2} END {for (k in c) print "    " k, c[k]}' | sort
fi
echo "RULES not closed by CP (rule: hole steps / all steps):"
cat "$W"/*/cp-rules.tsv 2>/dev/null | awk -F'\t' '{t[$1]+=$2; h[$1]+=$4; b[$1]+=$5} END {for (k in t) if (h[k] + b[k] > 0) printf "    %s: %d / %d%s\n", k, h[k], t[k], (b[k] ? " (rejected " b[k] ")" : "")}' | sort -t: -k2 -rn
echo "RULES closed by CP: $(cat "$W"/*/cp-rules.tsv 2>/dev/null | awk -F'\t' '{t[$1]+=$2; o[$1]+=$3} END {for (k in t) if (o[k] == t[k]) n++; print n+0}') rule kinds, all steps checked"
