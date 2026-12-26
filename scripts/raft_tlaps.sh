#!/usr/bin/env bash
# TLAPS proof of ElectionSafety for the Raft election fragment, no bounds
# (models/raft/inductive/RaftElectionProofs.tla).  Needs vendor/tlapm
# (scripts/fetch_apalache_tlaps.sh); exit 2 = SKIP.  Runs in .work/tlaps
# (tlapm writes its .tlacache next to the sources), from scratch (--cleanfp).
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
T="$ROOT/vendor/tlapm/bin/tlapm"
[[ -x "$T" ]] || { echo "SKIP: no $T (scripts/fetch_apalache_tlaps.sh)"; exit 2; }
W="$ROOT/.work/tlaps"; mkdir -p "$W"
cp "$ROOT"/models/raft/inductive/RaftElection.tla "$ROOT"/models/raft/inductive/RaftElectionProofs.tla "$W/"
( cd "$W" && "$T" --cleanfp -I . RaftElectionProofs.tla ) >"$W/tlapm.log" 2>&1
rc=$?
if [[ $rc -eq 0 ]] && grep -q "All [0-9]* obligations proved" "$W/tlapm.log" \
   && ! grep -q "OMITTED" "$W/RaftElectionProofs.tla"; then
  echo "OK   $(grep -o 'All [0-9]* obligations proved' "$W/tlapm.log")"
else
  echo "FAIL (see $W/tlapm.log)"; grep -o '[0-9]*/[0-9]* obligations failed' "$W/tlapm.log"; exit 1
fi
