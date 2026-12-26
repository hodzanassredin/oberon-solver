#!/usr/bin/env bash
# Inductive invariant of the Raft election fragment with Apalache
# (models/raft/inductive/RaftElection.tla, harness MCElectionApa.tla).
#   scripts/raft_apalache.sh [3|5|7 ...]     default: 3 5
# For each server count N: initiation (Init => IndInv) and consecution
# (IndInv /\ Next => IndInv') -- both must report "NoError".
# Needs vendor/apalache (scripts/fetch_apalache_tlaps.sh); exit 2 = SKIP.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APA="$ROOT/vendor/apalache/bin/apalache-mc"
[[ -x "$APA" ]] || { echo "SKIP: no $APA (scripts/fetch_apalache_tlaps.sh)"; exit 2; }
if [[ -x "$ROOT/vendor/jdk21/bin/java" ]]; then
  export JAVA_HOME="$ROOT/vendor/jdk21"; export PATH="$JAVA_HOME/bin:$PATH"
fi
DIR="$ROOT/models/raft/inductive"
WORK="$ROOT/.work/apalache"; mkdir -p "$WORK"
sizes=("$@"); [[ ${#sizes[@]} -gt 0 ]] || sizes=(3 5)
fail=0
run() { # name args...
  local name="$1"; shift
  local log="$WORK/$name.log"
  ( cd "$DIR" && "$APA" check --out-dir="$WORK/out-$name" --cinit="ConstInit$N" "$@" MCElectionApa.tla ) >"$log" 2>&1
  if grep -q "The outcome is: NoError" "$log"; then
    echo "OK   $name ($(grep -o 'It took me [^.]*' "$log" | tail -1))"
  else
    echo "FAIL $name (see $log)"; fail=1
  fi
}
for N in "${sizes[@]}"; do
  run "init$N" --init=Init --inv=IndInv --length=0
  run "step$N" --init=IndInit --inv=IndInv --length=1 --no-deadlock
  # vacuity: IndInit is satisfiable by a non-trivial state
  log="$WORK/vac$N.log"
  ( cd "$DIR" && "$APA" check --out-dir="$WORK/out-vac$N" --cinit="ConstInit$N" --init=IndInit --inv=NotRich --length=0 MCElectionApa.tla ) >"$log" 2>&1
  if grep -q "The outcome is: Error" "$log"; then echo "OK   vac$N (IndInit non-vacuous)"; else echo "FAIL vac$N (see $log)"; fail=1; fi
done
exit $fail
