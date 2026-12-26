#!/usr/bin/env bash
# Inductive invariant of the Raft log fragment with Apalache
# (models/raft/inductive/RaftLog.tla, harness MCLogApa.tla).
#   scripts/raft_apalache_log.sh [-j JOBS] [CONFIG [ACTION ...]]
# CONFIG = S (default: 3 servers, MaxTerm 3, MaxLog 2, K 3) or 3 (MaxLog 3, K 4).
# Initiation (LInit => LIndInv), vacuity (IndInit has a rich state), the
# properties (LIndInv => LogMatching /\ LeaderCompleteness /\ StateMachineSafety) and
# consecution (LIndInv /\ N_ACTION => LIndInvLog') for every action of LNext
# (IndInv' of the election part is proved by TLAPS, RaftLogProofs.tla; for
# BecomeLeader one run per group of conjuncts, ElectedLInv' by TLAPS),
# JOBS Apalache processes at a time (default 6, about 4 GB each).
# ACTION: Campaign BecomeLeader Propose Demote AdoptTerm Commit Send VoteReq
# VoteResp AppReq AppResp (default: all; none = no consecution).  Needs vendor/apalache; exit 2 = SKIP.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APA="$ROOT/vendor/apalache/bin/apalache-mc"
[[ -x "$APA" ]] || { echo "SKIP: no $APA (scripts/fetch_apalache_tlaps.sh)"; exit 2; }
if [[ -x "$ROOT/vendor/jdk21/bin/java" ]]; then
  export JAVA_HOME="$ROOT/vendor/jdk21"; export PATH="$JAVA_HOME/bin:$PATH"
fi
JOBS=6
if [[ "${1:-}" == "-j" ]]; then JOBS="$2"; shift 2; fi
C="${1:-S}"; shift || true
acts=("$@")
[[ ${#acts[@]} -gt 0 ]] || acts=(Campaign BecomeLeader Propose Demote AdoptTerm Commit Send VoteReq VoteResp AppReq AppResp)
[[ "${acts[0]}" == none ]] && acts=()
DIR="$ROOT/models/raft/inductive"
WORK="$ROOT/.work/apalache-log"; mkdir -p "$WORK"
export APA DIR WORK C
one() { # name expect args...
  local name="$1" expect="$2"; shift 2
  local log="$WORK/$name.log" t0=$SECONDS
  ( cd "$DIR" && "$APA" check --out-dir="$WORK/out-$name" --cinit="ConstInit$C" "$@" MCLogApa.tla ) >"$log" 2>&1
  if grep -q "The outcome is: $expect\b" "$log"; then
    echo "OK   $name ($((SECONDS - t0)) s)"
  else
    echo "FAIL $name (see $log)"
  fi
}
export -f one
{
  echo "init$C NoError --init=LInit --next=LNext --inv=LIndInv --length=0"
  echo "vac$C Error --init=IndInit --next=LNext --inv=NotRich --length=0"
  echo "props$C NoError --init=IndInit --next=LNext --inv=Props --length=0"
  for a in "${acts[@]+"${acts[@]}"}"; do
    if [[ "$a" == BecomeLeader ]]; then
      # one run per group (ElectedLInv': TLAPS, RaftLogCommitProofs.tla BecomeLeaderElectedL)
      for g in BLG1 BLG2 BLG3 MatchInv AppRespInv LeaderCompleteT CommitQ; do
        echo "step$C-$a-$g NoError --init=IndInit --next=N_$a --inv=$g --length=1 --no-deadlock --tuning-options=search.invariantFilter=1->.*"
      done
    else
      echo "step$C-$a NoError --init=IndInit --next=N_$a --inv=LIndInvLog --length=1 --no-deadlock --tuning-options=search.invariantFilter=1->.*"
    fi
  done
} | xargs -P "$JOBS" -L 1 bash -c 'one "$@"' _ | tee "$WORK/summary$C.txt"
! grep -q '^FAIL' "$WORK/summary$C.txt"
