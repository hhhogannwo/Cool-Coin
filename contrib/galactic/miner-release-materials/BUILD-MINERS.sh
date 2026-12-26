#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$ROOT/rebuilt-miners"
tar -xzf "$ROOT/sources/ckpool-1.1.1-e700ca0be486.tar.gz" -C "$WORK"
tar -xzf "$ROOT/sources/cpuminer-2.5.1-8da0556cec32.tar.gz" -C "$WORK"
(
 cd "$WORK/ckpool-1.1.1-e700ca0be486"
 ./autogen.sh
 CFLAGS="-g -O2" LDFLAGS="-Wl,--as-needed" ./configure
 make -j2
 strip -o "$ROOT/rebuilt-miners/ckpool" src/ckpool
)
(
 cd "$WORK/cpuminer-2.5.1-8da0556cec32"
 ./autogen.sh
 ./configure CFLAGS="-O3 -std=gnu11"
 make -j2
 strip -o "$ROOT/rebuilt-miners/minerd" minerd
)
sha256sum "$ROOT/rebuilt-miners/"*
