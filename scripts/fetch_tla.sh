#!/usr/bin/env bash
# Fetch the TLA+ tools (TLC model checker) without root.
#
# Downloads tla2tools.jar from the official tlaplus GitHub release into
# vendor/tla/.  TLC 1.8 needs Java 11+; if the system java is older (or
# absent) a portable Temurin JDK 17 is unpacked into vendor/tla/jdk.
# scripts/raft_tlc.sh finds both automatically.  Nothing here is committed
# (vendor/ is in .gitignore).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEST="$ROOT/vendor/tla"
TLA_VERSION="${TLA_VERSION:-1.8.0}"
JAR="$DEST/tla2tools.jar"
mkdir -p "$DEST"

if [[ ! -s "$JAR" ]]; then
  curl -fL --retry 3 -o "$JAR.part" \
    "https://github.com/tlaplus/tlaplus/releases/download/v$TLA_VERSION/tla2tools.jar"
  mv "$JAR.part" "$JAR"
fi
echo "tla2tools.jar: $JAR"

java_major() {
  "$1" -version 2>&1 | awk -F'"' '/version/ {split($2,a,"."); if (a[1]=="1") print a[2]; else print a[1]; exit}'
}

if command -v java >/dev/null 2>&1 && [[ "$(java_major java)" -ge 11 ]]; then
  echo "system java is new enough: $(command -v java)"
elif [[ -x "$DEST/jdk/bin/java" ]]; then
  echo "portable JDK already present: $DEST/jdk"
else
  arch="$(uname -m)"; case "$arch" in x86_64) arch=x64;; aarch64) arch=aarch64;; esac
  url="https://api.adoptium.net/v3/binary/latest/17/ga/linux/$arch/jdk/hotspot/normal/eclipse"
  tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
  curl -fL --retry 3 -o "$tmp/jdk.tar.gz" "$url"
  mkdir -p "$tmp/x"; tar -xzf "$tmp/jdk.tar.gz" -C "$tmp/x"
  rm -rf "$DEST/jdk"; mv "$tmp/x"/* "$DEST/jdk"
  echo "portable JDK: $DEST/jdk"
fi
