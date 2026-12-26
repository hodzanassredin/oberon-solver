#!/usr/bin/env bash
# TLAPS proofs for the Raft fragments, no bounds on servers, terms or messages:
#   RaftElectionProofs.tla  ElectionSafety of the election fragment
#   RaftLogProofs.tla       LogMatching of the log fragment (any MaxTerm, MaxLog)
#   RaftLogCommitProofs.tla LIndInv => LeaderCompleteness /\ StateMachineSafety, LInit => LIndInv,
#                           and safety if LIndInv is inductive (consecution: Apalache)
#   scripts/raft_tlaps.sh [election|log|commit ...]  default: all three
# Needs vendor/tlapm (scripts/fetch_apalache_tlaps.sh); exit 2 = SKIP.  Runs in
# .work/tlaps (tlapm writes its .tlacache next to the sources), from scratch (--cleanfp);
# RAFT_TLAPS_KEEPFP=1 (the gate) reuses the fingerprints of obligations proved before
# (changed obligations are proved again): about 50 s instead of 3 min when nothing changed.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
T="$ROOT/vendor/tlapm/bin/tlapm"
[[ -x "$T" ]] || { echo "SKIP: no $T (scripts/fetch_apalache_tlaps.sh)"; exit 2; }
W="$ROOT/.work/tlaps"; mkdir -p "$W"
cp "$ROOT"/models/raft/inductive/{RaftElection,RaftElectionProofs,RaftLog,RaftLogProofs,RaftLogCommitProofs}.tla "$W/"
what=("$@"); [[ ${#what[@]} -gt 0 ]] || what=(election log commit)
fail=0
for w in "${what[@]}"; do
  case "$w" in election) M=RaftElectionProofs;; log) M=RaftLogProofs;; commit) M=RaftLogCommitProofs;; *) echo "unknown: $w"; exit 1;; esac
  FP=--cleanfp; [[ "${RAFT_TLAPS_KEEPFP:-}" == 1 ]] && FP=""
  ( cd "$W" && "$T" $FP -I . "$M.tla" ) >"$W/$M.log" 2>&1
  rc=$?
  if [[ $rc -eq 0 ]] && grep -q "All [0-9]* obligations proved" "$W/$M.log" \
     && ! grep -q "OMITTED" "$W/$M.tla"; then
    echo "OK   $M: $(grep -o 'All [0-9]* obligations proved' "$W/$M.log")"
  else
    echo "FAIL $M (see $W/$M.log) $(grep -o '[0-9]*/[0-9]* obligations failed' "$W/$M.log")"; fail=1
  fi
done
exit $fail
