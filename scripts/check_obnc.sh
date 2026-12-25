#!/usr/bin/env bash
# Check that every examples/*.obn is valid Oberon-07 by building it with OBNC.
# Usage: scripts/check_obnc.sh [files...]   (default: examples/*.obn examples/rattle/*.obn examples/pure/*.obn examples/formal/*.obn)
# A module that imports Formal is built with examples/formal/Formal.obn (contract DSL, TASK.md 15).
# Env: OBNC=path/to/obnc (default: obnc on PATH, else ~/.local/bin/obnc)
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OBNC="${OBNC:-$(command -v obnc || echo "$HOME/.local/bin/obnc")}"
# OBNC invokes the C compiler at build time; point it at a local Boehm GC if present.
if [ -f "$HOME/.local/include/gc.h" ]; then
  export CFLAGS="${CFLAGS:-} -I$HOME/.local/include"
  export LDFLAGS="${LDFLAGS:-} -L$HOME/.local/lib -Wl,-rpath,$HOME/.local/lib"
fi
[ $# -gt 0 ] || set -- "$ROOT"/examples/*.obn "$ROOT"/examples/rattle/*.obn "$ROOT"/examples/pure/*.obn "$ROOT"/examples/formal/*.obn
fail=0
for f in "$@"; do
  name="$(basename "$f")"
  mod="$(grep -oE '^[[:space:]]*MODULE[[:space:]]+[A-Za-z][A-Za-z0-9]*' "$f" | head -1 | awk '{print $2}')"
  if [ -z "$mod" ]; then echo "FAIL $name: no MODULE header"; fail=1; continue; fi
  tmp="$(mktemp -d)"
  cp "$f" "$tmp/$mod.obn"
  if [ "$mod" != Formal ] && grep -qE '(IMPORT|,)[[:space:]]*([A-Za-z0-9]+[[:space:]]*:=[[:space:]]*)?Formal\b' "$f"; then
    cp "$ROOT/examples/formal/Formal.obn" "$tmp/Formal.obn"
  fi
  if out="$(cd "$tmp" && "$OBNC" "$mod.obn" 2>&1)"; then
    echo "PASS $name"
  else
    echo "FAIL $name"; printf '%s\n' "$out" | sed 's/^/    /'; fail=1
  fi
  rm -rf "$tmp"
done
exit $fail
