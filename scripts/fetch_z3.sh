#!/usr/bin/env bash
# Fetch a local Z3 binary without needing root.
#
# On Debian/Ubuntu this downloads the distribution's z3 and libz3-4 packages
# with `apt-get download` and extracts them under vendor/z3-root.  The CLI
# finds that binary automatically (see oberon_verifier/smt.py).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEST="$ROOT/vendor/z3-root"
Z3="$DEST/usr/bin/z3"
LIBDIR="$DEST/usr/lib/x86_64-linux-gnu"

if [[ -x "$Z3" ]]; then
  echo "Z3 already present at $Z3"
  LD_LIBRARY_PATH="$LIBDIR${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" "$Z3" --version
  exit 0
fi

if ! command -v apt-get >/dev/null 2>&1 || ! command -v dpkg-deb >/dev/null 2>&1; then
  echo "This script uses apt-get/dpkg-deb (Debian/Ubuntu)." >&2
  echo "Install Z3 by another means and put it on PATH or set Z3=/path/to/z3." >&2
  exit 1
fi

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
mkdir -p "$ROOT/vendor"
cd "$TMP"
apt-get download z3 libz3-4
for deb in ./*.deb; do
  dpkg-deb -x "$deb" "$DEST"
done

LD_LIBRARY_PATH="$LIBDIR${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" "$Z3" --version
echo "Installed Z3 under $DEST"
