#!/usr/bin/env bash
# Сверка WP в режиме безопасности (TASK.md 13.6, docs/discussion/ivl.md, этап 4): verify --safety с движком WP
# (одно условие на процедуру, затем запросы по обязательствам) против запросов по обязательствам (--no-ivl-wp).
# По каждому случаю — строки вердиктов (PASS/FAIL/UNKNOWN, SKIPPED, Total) и время обоих прогонов.
#   scripts/safety_wp.sh                      # корпус ворот: случаи --safety манифеста, CP-файлы раздела cp, frames, alias
#   scripts/safety_wp.sh FILE[|FLAGS]...      # только эти случаи (раздел ворот safety-wp)
#   SAFETY_WP_BB=LIST scripts/safety_wp.sh    # модули active_bb (пути из LIST относительно $ACTIVE_BB) с флагами
#                                             # scripts/sweep/ver.sh (заглушки $SWEEP_OUT/gen, слой corpus_layer/active_bb)
# SAFETY_WP_J=N — случаев параллельно (1). Вывод: «same|DIFF  t_sym t_wp  путь», затем итог. Код 1 — есть расхождение.
set -u
export LC_ALL=C
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT" || exit 2
OBV="$ROOT/bin/obv"
G="$ROOT/tests/golden"
VZ3="$ROOT/vendor/z3-root/usr/bin/z3"
if [ -z "${OBV_Z3:-}" ] && [ -x "$VZ3" ]; then export OBV_Z3="$VZ3"; fi
T="$(mktemp -d "${TMPDIR:-/tmp}/obv-safetywp.XXXXXX")"
trap 'rm -rf "$T"' EXIT
CPSTUBS="--stubs $ROOT/tests/cp_real/stubs"
declare -a CASES
if [ $# -gt 0 ]; then
	for c in "$@"; do CASES+=("$c"); done
elif [ -n "${SAFETY_WP_BB:-}" ]; then
	BB="$(cd "${ACTIVE_BB:-$ROOT/../active_bb}" && pwd)" || exit 2
	SW="${SWEEP_OUT:-$ROOT/.work/sweep}"
	ANN="${SWEEP_ANN-$ROOT/corpus_layer/active_bb}"
	while read -r f; do
		[ -n "$f" ] || continue
		CASES+=("$BB/$f|--dialect cp ${ANN:+--annotations $ANN} $CPSTUBS --stubs $SW/gen --keep-going")
	done <"$SAFETY_WP_BB"
else
	while IFS=$'\t' read -r kind key path flags; do
		case " $flags " in *" --safety "*) ;; *) continue;; esac
		CASES+=("$path|${flags/--safety/}")
	done <"$G/manifest.tsv"
	for f in examples/cp/Dialect.cp examples/cp/Narrow.cp examples/cp/Hooks.cp tests/cp_real/CryptoBase64.cp tests/cp_real/CryptoARC4.cp \
		tests/cp_real/CasStore.cp tests/cp_real/CommV24__Lin.cp examples/cp/AnyPtr.cp tests/cp_real/slice/CasHashRound.cp examples/cp/SysArgs.cp \
		examples/cp/MethodBind.cp examples/cp/SysOwn.cp examples/cp/OpenOpen.cp examples/cp/Unblock.cp examples/cp/UnblockLast.cp \
		tests/cp_real/ComUnblock.cp examples/cp/LoopInv.cp examples/cp/StrCopy.cp examples/cp/SysValRec.cp; do
		CASES+=("$f|$CPSTUBS --keep-going")
	done
	for f in tests/cp_thisarray/ThisArr.cp tests/cp_initonce/InitOnce.cp tests/cp_initonce/VarDeref.cp tests/cp_modinv/ModInv.cp \
		tests/cp_varglobal/VarGlob.cp tests/cp_variants/DynClass.cp tests/frames/spec/SpecFrame.cp tests/frames/spec/SpecFrameBad.cp \
		tests/frames/alias/VarAlias.cp tests/formal_rec/PureMutual.cp tests/formal_rec/PureMutualBad.cp tests/formal_ovr/OwnOverrideBad.cp \
		tests/cp_imeth/OwnOpen.cp examples/formal/Pixels.cp tests/formal_rng/More.cp tests/for_bound/ModifyBoundCp.cp; do
		[ -f "$f" ] && CASES+=("$f|--keep-going")
	done
fi
one() {	# k «путь|флаги» -> строка T/r.k: «same|DIFF t_sym t_wp путь», вердикты в T/{s,w}.k
	local k="$1" c="$2" path flags t0 t1 t2
	path="${c%%|*}"; flags=""; [ "$path" != "$c" ] && flags="${c#*|}"
	t0=$(date +%s.%N); timeout "${SAFETY_WP_TMO:-900}" "$OBV" verify "$path" --safety $flags --no-ivl-wp >"$T/s.$k" 2>&1; t1=$(date +%s.%N)
	timeout "${SAFETY_WP_TMO:-900}" "$OBV" verify "$path" --safety $flags >"$T/w.$k" 2>&1; t2=$(date +%s.%N)
	grep -E '^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total|error' "$T/s.$k" | sed 's/ (counterexample.*//' >"$T/s.$k.v"
	grep -E '^    (PASS|FAIL|UNKNOWN)|^  SKIPPED|^Total|error' "$T/w.$k" | sed 's/ (counterexample.*//' >"$T/w.$k.v"
	if cmp -s "$T/s.$k.v" "$T/w.$k.v"; then st=same; else st=DIFF; fi
	printf '%s\t%s\t%s\t%s\t%s\n' "$st" "$(echo "$t1 - $t0" | bc)" "$(echo "$t2 - $t1" | bc)" "$path" "$(grep -m1 '^Total' "$T/w.$k")" >"$T/r.$k"
}
export -f one; export OBV T
n=${#CASES[@]}
for ((k = 0; k < n; k++)); do printf '%s\0%s\0' "$k" "${CASES[$k]}"; done | xargs -0 -n2 -P "${SAFETY_WP_J:-1}" bash -c 'one "$0" "$1"'
same=0; diff=0; ts=0; tw=0
for ((k = 0; k < n; k++)); do
	IFS=$'\t' read -r st a b path tot <"$T/r.$k"
	printf '%-4s  %7.2f %7.2f  %s  %s\n' "$st" "$a" "$b" "$path" "$tot"
	ts=$(echo "$ts + $a" | bc); tw=$(echo "$tw + $b" | bc)
	if [ "$st" = same ]; then same=$((same + 1)); else diff=$((diff + 1)); diff "$T/s.$k.v" "$T/w.$k.v" | sed 's/^/      /' | head -20; fi
done
printf 'safety_wp: %d cases, %d same, %d differ; time per-obligation %.1f s, wp %.1f s\n' "$n" "$same" "$diff" "$ts" "$tw"
[ "$diff" -eq 0 ]
