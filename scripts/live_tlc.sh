#!/usr/bin/env bash
# TLC on the liveness models of bin/obv extract-tla (TASK.md 16.5, docs/discussion/state-machines.md, 10), outside the gate:
# tests/golden/statemachine/{SmLive,SmLiveMulti}.cp.tla under SPECIFICATION LiveSpec, PROPERTY Live, INVARIANT Inv
# (no CONSTRAINT: the models are finite by their guards; -deadlock: a final state stutters) must hold; a mutant of SmLiveMulti without Finish in the fair set
# of goal 1 (WF_vars(Work \/ Refill)) must violate Live (the verifier rejects it too: enabledness fails at batch = todo = 0).
# Env: TLC_WORKERS (default 2), TLC_SKIP_MISSING=1 -> exit 0 if TLC is absent. Tools: scripts/fetch_tla.sh.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
JAR="$ROOT/vendor/tla/tla2tools.jar"
JAVA=""
if [[ -x "$ROOT/vendor/tla/jdk/bin/java" ]]; then JAVA="$ROOT/vendor/tla/jdk/bin/java"
elif [[ -x "$ROOT/vendor/jdk21/bin/java" ]]; then JAVA="$ROOT/vendor/jdk21/bin/java"
elif command -v java >/dev/null 2>&1; then JAVA=java; fi
if [[ ! -s "$JAR" || -z "$JAVA" ]]; then
  echo "live_tlc: TLC not found (run scripts/fetch_tla.sh)" >&2
  [[ "${TLC_SKIP_MISSING:-0}" == 1 ]] && exit 0 || exit 2
fi
W="$ROOT/.work/tlc/live"; rm -rf "$W"; mkdir -p "$W"
printf 'SPECIFICATION LiveSpec\nINVARIANT Inv\nPROPERTY Live\n' >"$W/Live.cfg"
rc=0
tlc() {	# tlc NAME DIR EXPECT(ok|violated)
  local out
  out="$(cd "$2" && "$JAVA" -XX:+UseParallelGC -cp "$JAR" tlc2.TLC -noGenerateSpecTE -deadlock -workers "${TLC_WORKERS:-2}" \
    -metadir "$2/meta" -config "$W/Live.cfg" "$1.tla" 2>&1)"
  if [[ "$3" == ok ]] && grep -q "No error has been found" <<<"$out"; then echo "ok   $1 ($2): Live holds"
  elif [[ "$3" == violated ]] && grep -q "Temporal property Live was violated" <<<"$out"; then echo "ok   $1 ($2): Live violated, as expected"
  else echo "FAIL $1 ($2): expected $3"; tail -20 <<<"$out"; rc=1
  fi
}
for m in SmLive SmLiveMulti; do
  mkdir -p "$W/$m"; cp "$ROOT/tests/golden/statemachine/$m.cp.tla" "$W/$m/$m.tla"; tlc "$m" "$W/$m" ok
done
mkdir -p "$W/mutant"
sed 's/WF_vars(Work \\\/ Refill \\\/ Finish)/WF_vars(Work \\\/ Refill)/' "$ROOT/tests/golden/statemachine/SmLiveMulti.cp.tla" >"$W/mutant/SmLiveMulti.tla"
grep -q 'WF_vars(Work \\/ Refill)' "$W/mutant/SmLiveMulti.tla" || { echo "FAIL mutant not built"; rc=1; }
tlc SmLiveMulti "$W/mutant" violated
exit $rc
