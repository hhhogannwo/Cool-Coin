#!/usr/bin/env bash
set -Eeuo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/home" "$tmp/runtime"
chmod 700 "$tmp/runtime"
export HOME="$tmp/home" XDG_CONFIG_HOME="$tmp/home/config" XDG_RUNTIME_DIR="$tmp/runtime" QT_QPA_PLATFORM=offscreen
g++ -fPIC -std=c++17 -O1 -I"$root/src" "$root/tests/hashrate_test.cpp" "$root/src/miningdialog.cpp" -o "$tmp/test-hashrate" $(pkg-config --cflags --libs Qt5Widgets Qt5Network)
"$tmp/test-hashrate"
