#!/usr/bin/env bash
# Trace validation of one Raft_devSim run against models/raft/Raft.tla (RaftTrace.tla).
#   scripts/raft_trace_check.sh LOG [NAME] [--max-events N]
#   scripts/raft_trace_check.sh DIR [NAME]     DIR holds TraceData.tla and RaftTrace.cfg already
#                                             (models/raft/traces/*: no python needed)
# LOG: output of Raft_devSim.TraceRun (active_bb); scripts/raft_trace.py converts it.
# Result in .work/trace/NAME/tlc.log.  Exit 0: the trace is a behaviour of the model;
# 1: it is not (the last event reached is printed); 2: tools missing.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
src="$1"; name="${2:-$(basename "$src" .log)}"; shift; [[ $# -gt 0 ]] && shift
JAR="$ROOT/vendor/tla/tla2tools.jar"; JAVA="$ROOT/vendor/tla/jdk/bin/java"
[[ -x "$JAVA" ]] || JAVA=java
[[ -s "$JAR" ]] || { echo "raft_trace_check: TLC not found (scripts/fetch_tla.sh)" >&2; exit 2; }
out="$ROOT/.work/trace/$name"; mkdir -p "$out"
if [[ -d "$src" ]]; then cp "$src/TraceData.tla" "$src/RaftTrace.cfg" "$out/"
else python3 "$ROOT/scripts/raft_trace.py" "$src" "$out" "$@" || exit 2
fi
cd "$out"
cp "$ROOT/models/raft/RaftTrace.tla" .
"$JAVA" -XX:+UseParallelGC -DTLA-Library="$ROOT/models/raft" -cp "$JAR" tlc2.TLC -noGenerateSpecTE -workers 1 \
  -metadir "$out/meta" -cleanup -config "$out/RaftTrace.cfg" RaftTrace.tla >tlc.log 2>&1
if grep -q "Invariant TraceNotAccepted is violated" tlc.log; then
  echo "$name: trace ACCEPTED ($(grep -E 'states generated' tlc.log | tail -1))"; exit 0
fi
echo "$name: trace NOT accepted; last event reached: $(grep '"event"' tlc.log | tail -1)"
grep -E "^Error|error|Exception" tlc.log | head -5
exit 1
