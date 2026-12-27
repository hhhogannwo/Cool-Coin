#!/usr/bin/env bash
# RC4 isolated package integration checks. Never uses the live node or live wallet.
set -Eeuo pipefail
umask 077
ARCHIVE="$(realpath "${1:?RC4 archive required}")"
BACKUP="$(realpath "${2:?Existing offline wallet backup required}")"
ROOT="$(git -C "$(dirname "${BASH_SOURCE[0]}")" rev-parse --show-toplevel)"
NAME=CoolWallet-v27.3.3-rc4-linux-x86_64
test "$(basename "$ARCHIVE")" = "$NAME.tar.gz"
test -s "$BACKUP"
(cd "$(dirname "$ARCHIVE")"; sha256sum -c SHA256SUMS)
TMP="$(mktemp -d "${TMPDIR:-/tmp}/coolwallet-rc4-test.XXXXXX")"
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
tar -xzf "$ARCHIVE" -C "$TMP"
APP="$TMP/$NAME"
test "$(cat "$APP/RELEASE-SOURCE-COMMIT")" = f47ec70162e7ea772068861baf55f00d65218495
cmp "$APP/icons/CoolCoin-Icon.png" "$ROOT/contrib/galactic-wallet/icons/CoolCoin-Icon.png"
test ! -e "$APP/data"
test ! -e "$APP/config/ckpool.conf"
test -z "$(find "$APP" -type f -name wallet.dat -print -quit)"
for b in CoolWallet bin/coolcoind bin/coolcoin-cli bin/minerd bin/ckpool; do
    test -x "$APP/$b"
    if ! ldd "$APP/$b" > "$TMP/ldd.txt" 2>&1; then
        grep -Eq "not a dynamic executable|statically linked" "$TMP/ldd.txt" || { cat "$TMP/ldd.txt" >&2; exit 1; }
    fi
    if grep -F 'not found' "$TMP/ldd.txt"; then exit 1; fi
done
"$APP/bin/minerd" --version
echo "PASS: archive, branding and dynamic dependencies"

mkdir -p "$TMP/home/Desktop" "$TMP/home/.config" "$TMP/runtime"
chmod 700 "$TMP/runtime"
printf '%s\n' 'XDG_DESKTOP_DIR="$HOME/Desktop"' > "$TMP/home/.config/user-dirs.dirs"
HOME="$TMP/home" XDG_CONFIG_HOME="$TMP/home/.config" bash "$APP/INSTALL-DESKTOP-SHORTCUT.sh"
test -x "$TMP/home/Desktop/CoolWallet-v27.3.3-RC4.desktop"
grep -Fx "Icon=$APP/icons/CoolCoin-Icon.png" "$TMP/home/Desktop/CoolWallet-v27.3.3-RC4.desktop"
echo "PASS: desktop installer"

start_node() {
    local chain="$1"
    local broadcast="$2"
    local port pass section
    DATA="$TMP/$chain"
    mkdir -p "$DATA"
    CONF="$DATA/coolcoin.conf"
    port="$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1]); s.close()')"
    pass="$(od -An -N24 -tx1 /dev/urandom | tr -d ' \n')"
    section=main
    [[ "$chain" == regtest ]] && section=regtest
    {
        if [[ "$chain" == regtest ]]; then
            printf 'regtest=1\nfallbackfee=0.001\n'
        fi
        printf 'server=1\nlisten=0\nnetworkactive=0\ndnsseed=0\nwalletbroadcast=%s\n' "$broadcast"
        printf 'rpcuser=rc4test\nrpcpassword=%s\n[%s]\nrpcport=%s\n' "$pass" "$section" "$port"
    } > "$CONF"
    CLI=("$APP/bin/coolcoin-cli" "-datadir=$DATA" "-conf=$CONF" "-rpcclienttimeout=180")
    "$APP/bin/coolcoind" "-datadir=$DATA" "-conf=$CONF" -daemon=0 > "$DATA/node.log" 2>&1 &
    PID=$!
    if ! "${CLI[@]}" -rpcwait -rpcwaittimeout=90 getblockchaininfo | jq -e --arg c "$chain" '.chain == $c' >/dev/null; then
        tail -n 20 "$DATA/node.log" >&2
        return 1
    fi
    "${CLI[@]}" getnetworkinfo | jq -e '.networkactive == false and .connections == 0' >/dev/null
}
start_node regtest 1
"${CLI[@]}" createwallet coolwallet >/dev/null
WCLI=("${CLI[@]}" -rpcwallet=coolwallet)
ADDR="$("${WCLI[@]}" getnewaddress "" legacy)"
"${CLI[@]}" generatetoaddress 101 "$ADDR" | jq -e 'length == 101' >/dev/null
"${WCLI[@]}" getbalances | jq -e '.mine.trusted > 1' >/dev/null
DEST="$("${WCLI[@]}" getnewaddress "" legacy)"
TX="$("${WCLI[@]}" sendtoaddress "$DEST" 1)"
"${CLI[@]}" getmempoolentry "$TX" >/dev/null
"${CLI[@]}" generatetoaddress 1 "$ADDR" >/dev/null
"${WCLI[@]}" gettransaction "$TX" | jq -e '.confirmations >= 1' >/dev/null
echo "PASS: isolated regtest wallet, block generation, transaction and confirmation"

env COOLCOIN_DATADIR="$DATA" COOLCOIN_CONF="$CONF" bash "$APP/PREPARE-MINING.sh"
test "$(stat -c %a "$APP/config/ckpool.conf")" = 600
jq -e '.btcd[0].url | startswith("127.0.0.1:")' "$APP/config/ckpool.conf" >/dev/null
echo "PASS: private local mining configuration (no mining started)"

rc=0
env HOME="$TMP/home" XDG_CONFIG_HOME="$TMP/home/.config" XDG_RUNTIME_DIR="$TMP/runtime" \
 QT_QPA_PLATFORM=offscreen COOLCOIN_CLI="$APP/bin/coolcoin-cli" \
 COOLCOIN_DATADIR="$DATA" COOLCOIN_CONF="$CONF" COOLCOIN_WALLET=coolwallet \
 timeout -k 5s 25s "$APP/CoolWallet" > "$TMP/gui.log" 2>&1 || rc=$?
if [[ "$rc" != 124 ]]; then
    cat "$TMP/gui.log" >&2
    echo "GUI smoke test failed (exit $rc)" >&2
    exit 1
fi
echo "PASS: graphical application stayed running for 25 seconds offscreen"
stop_node

start_node main 0
"${CLI[@]}" restorewallet rc4-backup-test "$BACKUP" >/dev/null
"${CLI[@]}" -rpcwallet=rc4-backup-test getwalletinfo |
 jq -e '{walletname,format,txcount,private_keys_enabled} | select(.format == "sqlite" and .txcount > 0 and .private_keys_enabled == true)'
echo "PASS: existing wallet backup restored on an offline mainnet node"
stop_node

bash "$ROOT/contrib/galactic-wallet/tests/test-hashrate.sh"
echo "PASS: individual mining hashrate tests"
echo "RC4 ISOLATED INTEGRATION TESTS PASSED"
echo "Separate checks still required: real Stratum mining, live mainnet sync, production data-directory upgrade and independent security audit."
