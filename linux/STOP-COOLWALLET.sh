#!/usr/bin/env bash
# Stop the node that START-COOLWALLET.sh started.
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
DATA="${COOLCOIN_DATADIR:-$ROOT/data}"
exec "$ROOT/bin/coolcoin-cli" "-datadir=$DATA" "-conf=${COOLCOIN_CONF:-$DATA/coolcoin.conf}" stop
