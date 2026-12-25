#!/bin/bash
# TASK.md 16.6 stage 1: typestate of the BlackBox framework on its clients (docs/findings/bbfw_typestate.md).
#   scripts/bbfw/run.sh [Sub/Mod/X.cp ...]     default: clients in Text/ Std/ Form/ Dev/ that call
#       Models./Views. Begin/End Script/Modification or connect a Stores.Reader/Writer themselves
#       (VAR rd: Stores.Reader + .ConnectTo); smallest first.  Internalize/Externalize-only clients are left
#       out: their reader comes connected from the framework and the base contract is not inherited (doc).
# GEN  -- stubgen output for all of active_bb (default ../.work/sweep/gen of the main checkout, else .work/sweep/gen);
# OUT  -- .work/bbfw; WORK -- --work-budget (60); VER_FLAGS -- extra verify flags (e.g. --module-work-budget 900).  ACTIVE_BB is read only: instrumented copies go to $OUT/src.
set -u
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
ACTIVE_BB="$(cd "${ACTIVE_BB:-$REPO/../active_bb}" && pwd)" || exit 2
OUT="${OUT:-$REPO/.work/bbfw}"
GEN="${GEN:-$OUT/gen}"
JOBS="${JOBS:-8}"
DIRS="Text/Mod/*.cp Std/Mod/*.cp Form/Mod/*.cp Dev/Mod/*.cp"
mkdir -p "$OUT/src" "$OUT/out"
[ -d "$GEN" ] || { echo "no stubs $GEN (scripts/sweep/sweep.sh stubs, then GEN=.../gen)"; exit 2; }
rm -rf "$OUT/spec"; python3 "$REPO/scripts/bbfw/specstubs.py" "$GEN" "$OUT/spec" || exit 2
if [ $# -eq 0 ]; then
	set -- $(cd "$ACTIVE_BB" && { grep -lE "(Models|Views)\.(BeginScript|EndScript|BeginModification|EndModification)" $DIRS;
		for f in $(grep -lE "Stores\.(Reader|Writer)" $DIRS); do
			grep -v PROCEDURE "$f" | grep -qE "[A-Za-z0-9]: Stores\.(Reader|Writer);" && grep -q "\.ConnectTo(" "$f" && echo "$f"; done; } | sort -u | xargs ls -S -r)
fi
one() {
	f="$1"; key=$(echo "$f" | tr '/.' '__')
	mkdir -p "$OUT/src/$(dirname "$f")"
	python3 "$REPO/scripts/bbfw/instrument.py" "$ACTIVE_BB/$f" "$OUT/src/$f" >"$OUT/out/$key.keys"
	timeout "${TMO:-3000}" "$REPO/bin/obv" verify "$OUT/src/$f" --dialect cp --stubs "$REPO/tests/cp_real/stubs" --stubs "$OUT/spec" \
		--safety --keep-going --query-budget 4000 --work-budget "${WORK:-60}" ${VER_FLAGS:-} >"$OUT/out/$key.txt" 2>&1
	printf '%s\t%s\t%s\n' "$f" "$?" "$(grep -m1 '^Total:' "$OUT/out/$key.txt")"
}
export -f one; export REPO ACTIVE_BB OUT VER_FLAGS
printf '%s\n' "$@" | xargs -P "$JOBS" -I{} bash -c 'one {}' | sort >"$OUT/runs.tsv"
python3 "$REPO/scripts/bbfw/report.py" "$OUT"
