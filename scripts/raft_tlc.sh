#!/usr/bin/env bash
# Run TLC on the Raft model (models/raft).  Usage:
#   scripts/raft_tlc.sh [MODEL ...]     MODEL: MC (default), MCMembers, MCSnap
# Env: TLC_SIM=SECONDS -> random simulation (depth 100) for that long instead of
#      exhaustive search; TLC_WORKERS (default 8), TLC_SKIP_MISSING=1 -> exit 0 if TLC is absent.
# Fetch the tools first with scripts/fetch_tla.sh.
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
JAR="$ROOT/vendor/tla/tla2tools.jar"
JAVA=""
if [[ -x "$ROOT/vendor/tla/jdk/bin/java" ]]; then JAVA="$ROOT/vendor/tla/jdk/bin/java"
elif command -v java >/dev/null 2>&1; then JAVA=java; fi
if [[ ! -s "$JAR" || -z "$JAVA" ]]; then
  echo "raft_tlc: TLC not found (run scripts/fetch_tla.sh)" >&2
  [[ "${TLC_SKIP_MISSING:-0}" == 1 ]] && exit 0 || exit 2
fi
models=("$@"); [[ ${#models[@]} -eq 0 ]] && models=(MC)
cd "$ROOT/models/raft"
rc=0
for m in "${models[@]}"; do
  out="$ROOT/.work/tlc/$m"; mkdir -p "$out"
  echo "== TLC $m"
  mode=(); pre=()
  if [[ -n "${TLC_SIM:-}" ]]; then mode=(-simulate -depth 100); pre=(timeout "$TLC_SIM"); fi
  "${pre[@]}" "$JAVA" -XX:+UseParallelGC -cp "$JAR" tlc2.TLC "${mode[@]}" -workers "${TLC_WORKERS:-8}" \
       -metadir "$out/meta" -cleanup -config "$m.cfg" "$m.tla" >"$out/tlc.log" 2>&1; st=$?
  if [[ -n "${TLC_SIM:-}" && $st -eq 124 ]] && ! grep -q "is violated\|^Error" "$out/tlc.log"; then
    echo "simulation, no violation: $(grep Progress "$out/tlc.log" | tail -1)"
  elif [[ $st -eq 0 ]]; then
    grep -E "states generated|depth of the complete|Finished in" "$out/tlc.log"
  else
    # (no model is expected to fail)
    grep -E "is violated|Error:|states generated" "$out/tlc.log" | head -5
    rc=1
  fi
done
exit $rc
