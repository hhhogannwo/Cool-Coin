#!/usr/bin/env bash
set -e
umask 077

ROOT="$(cd "$(dirname "$0")" && pwd)"

# Use the bundled jq first.
export PATH="$ROOT/bin:$PATH"
export COOLCOIN_CLI="$ROOT/bin/coolcoin-cli"
export COOLCOIN_DATADIR="${COOLCOIN_DATADIR:-$ROOT/data}"
export COOLCOIN_CONF="${COOLCOIN_CONF:-$COOLCOIN_DATADIR/coolcoin.conf}"
export COOLCOIN_WALLET="${COOLCOIN_WALLET:-coolwallet}"

if [[ "${1:-}" == "--check" ]]; then
    "$ROOT/bin/coolcoind" --version
    "$COOLCOIN_CLI" --version
    exit 0
fi

if [[ ! -f "$COOLCOIN_CONF" ]]; then
    if [[ "$COOLCOIN_DATADIR" != "$ROOT/data" ]]; then
        echo "Existing node configuration not found."
        exit 1
    fi

    mkdir -p "$COOLCOIN_DATADIR"

    if [[ -n "$(ls -A "$COOLCOIN_DATADIR")" ]]; then
        echo "Data directory is not empty. Configure it manually."
        exit 1
    fi

    cat > "$COOLCOIN_CONF" <<'CONF'
server=1
rpcport=6463
port=6464
rpcbind=127.0.0.1
rpcallowip=127.0.0.1
fallbackfee=0.00001
addnode=pool.cool-coin.us.com:6464
addnode=70.187.121.249:6464
CONF
fi

CLI=("$COOLCOIN_CLI" "-datadir=$COOLCOIN_DATADIR" "-conf=$COOLCOIN_CONF")

if ! "${CLI[@]}" getblockchaininfo >/dev/null 2>&1; then
    if [[ "$COOLCOIN_DATADIR" != "$ROOT/data" ]] ||
       ss -H -ltn 'sport = :6463' | grep -q .; then
        echo "Cannot connect to the selected node. Check RPC configuration."
        exit 1
    fi

    "$ROOT/bin/coolcoind" \
      -datadir="$COOLCOIN_DATADIR" \
      -conf="$COOLCOIN_CONF" -daemonwait
fi

if ! "${CLI[@]}" getnetworkinfo | jq -e '.version >= 270304' >/dev/null; then
    echo "WARNING: this node is older than v27.3.4. Old nodes turn staking on at"
    echo "block 50,000 and may split from the network. Update the node soon."
fi

if ! "${CLI[@]}" listwallets |
    jq -e --arg w "$COOLCOIN_WALLET" 'index($w) != null' >/dev/null; then

    if "${CLI[@]}" listwalletdir |
        jq -e --arg w "$COOLCOIN_WALLET" \
        '.wallets | any(.name == $w)' >/dev/null; then

        "${CLI[@]}" loadwallet "$COOLCOIN_WALLET"
    elif [[ "$COOLCOIN_DATADIR" == "$ROOT/data" ]]; then
        read -rp "Create a new wallet? [y/N] " answer
        [[ "$answer" =~ ^[Yy]$ ]] || exit 1
        "${CLI[@]}" createwallet "$COOLCOIN_WALLET"
    else
        echo "Selected wallet is not loaded."
        exit 1
    fi
fi

if ! "$ROOT/PREPARE-MINING.sh"; then
    echo "Mining configuration needs attention; the wallet can still start." >&2
fi
exec "$ROOT/CoolWallet"
