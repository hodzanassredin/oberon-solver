#!/usr/bin/env bash
# Fetch Apalache and TLAPS (tlapm) without root into vendor/ (not committed).
#   vendor/apalache/       Apalache release (bin/apalache-mc)
#   vendor/jdk21/          portable JDK 21 (Apalache needs Java 21)
#   vendor/tlapm/          TLAPS binary release (bin/tlapm, with bundled backends)
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
APA_VERSION="${APA_VERSION:-0.63.0}"
TLAPM_VERSION="${TLAPM_VERSION:-1.6.0-pre}"
V="$ROOT/vendor"; mkdir -p "$V"

# Apalache 0.5x+ is built for Java 21: portable Temurin JDK 21 -> vendor/jdk21
if [[ ! -x "$V/jdk21/bin/java" ]]; then
  arch="$(uname -m)"; case "$arch" in x86_64) arch=x64;; esac
  t="$(mktemp -d)"
  curl -fL --retry 3 -o "$t/jdk.tgz" "https://api.adoptium.net/v3/binary/latest/21/ga/linux/$arch/jdk/hotspot/normal/eclipse"
  mkdir -p "$t/x"; tar -xzf "$t/jdk.tgz" -C "$t/x"; rm -rf "$V/jdk21"; mv "$t/x"/* "$V/jdk21"; rm -rf "$t"
fi
echo "jdk21: $V/jdk21"

if [[ ! -x "$V/apalache/bin/apalache-mc" ]]; then
  tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
  curl -fL --retry 3 -o "$tmp/apa.tgz" \
    "https://github.com/apalache-mc/apalache/releases/download/v$APA_VERSION/apalache-$APA_VERSION.tgz"
  mkdir -p "$tmp/x"; tar -xzf "$tmp/apa.tgz" -C "$tmp/x"
  rm -rf "$V/apalache"; mv "$tmp/x"/apalache* "$V/apalache"
fi
echo "apalache: $V/apalache/bin/apalache-mc"

if [[ ! -x "$V/tlapm/bin/tlapm" ]]; then
  tmp2="$(mktemp -d)"
  curl -fL --retry 3 -o "$tmp2/tlapm.tgz" \
    "https://github.com/tlaplus/tlapm/releases/download/$TLAPM_VERSION/tlapm-$TLAPM_VERSION-$(uname -m)-linux-gnu.tar.gz"
  mkdir -p "$tmp2/x"; tar -xzf "$tmp2/tlapm.tgz" -C "$tmp2/x"
  rm -rf "$V/tlapm"; mv "$tmp2/x"/tlapm* "$V/tlapm"; rm -rf "$tmp2"
fi
echo "tlapm: $V/tlapm/bin/tlapm"
