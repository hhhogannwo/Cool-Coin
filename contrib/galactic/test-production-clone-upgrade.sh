#!/usr/bin/env bash
# Validate a copied production data directory with the old and new daemon, offline.
set -Eeuo pipefail
umask 077
OLD="$(realpath "${1:?Path to old wallet application folder required}")"
NEW="$(realpath "${2:?Path to RC4 application folder required}")"
SNAP="$(realpath "${3:?Path to clean pre-upgrade backup required}")"
test -s "$SNAP/wallet.dat"
test -d "$SNAP/original-data"
test -z "$(find "$SNAP/original-data" -type l -print -quit)"
test -x "$OLD/bin/coolcoind"
test -x "$NEW/bin/coolcoind"
test "$(cat "$NEW/RELEASE-SOURCE-COMMIT")" = f47ec70162e7ea772068861baf55f00d65218495
TMP="$(mktemp -d "${TMPDIR:-/tmp}/coolwallet-upgrade-test.XXXXXX")"
PID=""
CLI=()
stop_node() {
    if [[ -n "$PID" ]]; then
        "${CLI[@]}" stop >/dev/null 2>&1 || kill -TERM "$PID" 2>/dev/null || true
        wait "$PID" || true
        PID=""
    fi
}
cleanup() {
    stop_node
    rm -rf -- "$TMP"
}
trap cleanup EXIT
DATA="$TMP/data"
cp -a -- "$SNAP/original-data" "$DATA"
CONF="$DATA/coolcoin.conf"
# Replace only the private test copy of the original configuration.
# The live data folder and retained snapshot are never edited.
rm -f -- "$CONF"
PORT="$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1]); s.close()')"
PASS="$(od -An -N24 -tx1 /dev/urandom | tr -d ' \n')"
cat > "$CONF" <<EOF
server=1
listen=0
networkactive=0
dnsseed=0
walletbroadcast=0
rpcport=$PORT
rpcuser=rc4clone
rpcpassword=$PASS
EOF
CLI=("$NEW/bin/coolcoin-cli" "-datadir=$DATA" "-conf=$CONF" "-rpcclienttimeout=0")
start_node() {
    local exe="$1" version="$2"
    "$exe" "-datadir=$DATA" "-conf=$CONF" -nosettings -wallet=coolwallet -daemon=0 > "$TMP/node.log" 2>&1 &
    PID=$!
    if ! "${CLI[@]}" -rpcwait -rpcwaittimeout=120 getnetworkinfo |
        jq -e --argjson v "$version" '.networkactive == false and .connections == 0 and .version == $v' >/dev/null; then
        tail -n 20 "$TMP/node.log" >&2
        return 1
    fi
    "${CLI[@]}" getblockchaininfo | jq -e '.chain == "main"' >/dev/null
    "${CLI[@]}" -rpcwallet=coolwallet getwalletinfo | jq -e '.scanning == false' >/dev/null
}
record() {
    local label="$1"
    "${CLI[@]}" getblockchaininfo | jq -S '{chain,blocks,headers,bestblockhash}' > "$TMP/$label.chain.json"
    "${CLI[@]}" -rpcwallet=coolwallet getwalletinfo |
        jq -S '{walletname,format,balance,unconfirmed_balance,immature_balance,txcount,private_keys_enabled,descriptors}' > "$TMP/$label.wallet.json"
    "${CLI[@]}" -rpcwallet=coolwallet getbalances | jq -S '.mine' > "$TMP/$label.balances.json"
}
start_node "$OLD/bin/coolcoind" 270202
record before
echo "PASS: production snapshot opens under v27.2.2 with networking disabled"
stop_node
start_node "$NEW/bin/coolcoind" 270303
record after
for k in chain wallet balances; do
    diff -u "$TMP/before.$k.json" "$TMP/after.$k.json"
done
echo "PASS: chain tip, wallet metadata, transaction count and balances unchanged"
cat "$TMP/after.chain.json" "$TMP/after.wallet.json" "$TMP/after.balances.json"
echo "Verifying full copied chain (offline)..."
"${CLI[@]}" verifychain 3 0 | jq -e '. == true' >/dev/null
echo "PASS: full offline verifychain check"
stop_node
echo "PRODUCTION DATA COPY UPGRADE VALIDATION PASSED"
echo "Original production node and retained pre-upgrade backup were not modified."
