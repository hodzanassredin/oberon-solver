#!/usr/bin/env bash
# Доля доказанных обязательств, закрытых сертификатом Фаркаша с проверкой на CP (TASK.md 14.1).
#   scripts/farkas_coverage.sh                 # корпус gate: случаи verdict из манифеста + examples/cp, tests/cp_real (JSON)
#   scripts/farkas_coverage.sh --safety F...   # --safety --certify-lin по файлам CP (заглушки tests/cp_real/stubs и $FARKAS_STUBS)
# Печатает по строке на файл и итог «checked of proved».
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OBV="$ROOT/bin/obv"
VZ3="$ROOT/vendor/z3-root/usr/bin/z3"
if [ -z "${OBV_Z3:-}" ] && [ -x "$VZ3" ]; then export OBV_Z3="$VZ3"; fi
tc=0; tp=0
count() {	# $1 — имя, $2 — строка «farkas-cp: X of Y ...»
	local x y
	x="$(printf '%s' "$2" | sed -n 's/.*farkas-cp: \([0-9]*\) of \([0-9]*\).*/\1/p' | head -1)"
	y="$(printf '%s' "$2" | sed -n 's/.*farkas-cp: \([0-9]*\) of \([0-9]*\).*/\2/p' | head -1)"
	[ -n "$x" ] || { echo "$1: no result"; return; }
	echo "$1: $x of $y"; tc=$((tc + x)); tp=$((tp + y))
}
if [ "${1:-}" = "--safety" ]; then
	shift
	for f in "$@"; do
		st=(--stubs "$ROOT/tests/cp_real/stubs"); [ -n "${FARKAS_STUBS:-}" ] && st+=(--stubs "$FARKAS_STUBS")
		r="$("$OBV" verify "$f" "${st[@]}" --safety --keep-going --certify-lin ${FARKAS_FLAGS:-} 2>/dev/null | grep '^Certify-lin:')"
		count "$f" "$r"
	done
else
	cd "$ROOT" || exit 2
	while IFS=$'\t' read -r kind key path flags; do
		[ "$kind" = verdict ] || continue
		af=""; prev=""
		for g in $flags; do case "$prev" in --stubs|--annotations) g="$ROOT/$g";; esac; af="$af $g"; prev="$g"; done
		r="$("$OBV" verify "$path" $af --certify-lin ${FARKAS_FLAGS:-} 2>/dev/null | grep '"certify_lin"')"
		count "$path" "$r"
	done <tests/golden/manifest.tsv
	for f in examples/cp/*.cp tests/cp_real/*.cp; do
		st=(); case "$f" in tests/cp_real/*) st=(--stubs tests/cp_real/stubs);; esac
		r="$("$OBV" verify "$f" "${st[@]}" --certify-lin ${FARKAS_FLAGS:-} 2>/dev/null | grep '"certify_lin"')"
		count "$f" "$r"
	done
fi
pct=0; [ $tp -gt 0 ] && pct=$((100 * tc / tp))
echo "TOTAL farkas-cp: $tc of $tp proved obligation(s) checked ($pct%)"
