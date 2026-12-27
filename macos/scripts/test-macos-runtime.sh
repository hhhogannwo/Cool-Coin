#!/usr/bin/env bash
set -Eeuo pipefail
umask 077
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
case "$(uname -m)" in x86_64) ARCH=Intel;; arm64) ARCH=AppleSilicon;; *) exit 1;; esac
NAME="CoolWallet-macOS-$ARCH"
JQ="$(command -v jq)"
(cd "$ROOT/dist"; shasum -a 256 -c "SHA256SUMS-macOS-$ARCH.txt")
TMP="$(mktemp -d "${RUNNER_TEMP:-/tmp}/CoolWallet macOS RC4.XXXXXX")"
NODE=""
GUI=""
CLI=()
cleanup() {
    if [[ -n "$GUI" ]]; then kill -TERM "$GUI" 2>/dev/null || true; wait "$GUI" || true; fi
    if [[ -n "$NODE" ]]; then
        "${CLI[@]}" stop >/dev/null 2>&1 || kill -TERM "$NODE" 2>/dev/null || true
        wait "$NODE" || true
    fi
    if [[ -f "$TMP/node.log" ]]; then tail -n 15 "$TMP/node.log"; fi
    rm -rf -- "$TMP"
}
trap cleanup EXIT
ditto -x -k "$ROOT/dist/$NAME.zip" "$TMP"
APP="$TMP/$NAME/CoolWallet.app"
BIN="$APP/Contents/MacOS"
test -f "$APP/Contents/Resources/CoolCoin.icns"
codesign --verify --deep --strict "$APP"
DATA="$TMP/isolated data"
mkdir -p "$DATA"
CONF="$DATA/coolcoin.conf"
PORT="$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1]); s.close()')"
cat > "$CONF" <<EOF
regtest=1
server=1
listen=0
networkactive=0
dnsseed=0
fallbackfee=0.001
[regtest]
rpcport=$PORT
EOF
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
CLI=("$BIN/bin/coolcoin-cli" "-datadir=$DATA" "-conf=$CONF" "-rpcclienttimeout=180")
"$BIN/bin/minerd" --version
"$BIN/bin/coolcoind" "-datadir=$DATA" "-conf=$CONF" -daemon=0 > "$TMP/node.log" 2>&1 &
NODE=$!
"${CLI[@]}" -rpcwait -rpcwaittimeout=120 getblockchaininfo | "$JQ" -e '.chain == "regtest"' >/dev/null
"${CLI[@]}" getnetworkinfo | "$JQ" -e '.version == 270303 and .networkactive == false and .connections == 0' >/dev/null
"${CLI[@]}" createwallet coolwallet >/dev/null
ADDR="$("${CLI[@]}" -rpcwallet=coolwallet getnewaddress "" legacy)"
"${CLI[@]}" generatetoaddress 101 "$ADDR" | "$JQ" -e 'length == 101' >/dev/null
DEST="$("${CLI[@]}" -rpcwallet=coolwallet getnewaddress)"
TX="$("${CLI[@]}" -rpcwallet=coolwallet sendtoaddress "$DEST" 1)"
"${CLI[@]}" getmempoolentry "$TX" >/dev/null
"${CLI[@]}" generatetoaddress 1 "$ADDR" >/dev/null
"${CLI[@]}" -rpcwallet=coolwallet gettransaction "$TX" | "$JQ" -e '.confirmations >= 1' >/dev/null
"${CLI[@]}" -rpcwallet=coolwallet backupwallet "$TMP/test-wallet.dat" >/dev/null
"${CLI[@]}" restorewallet restored "$TMP/test-wallet.dat" >/dev/null
"${CLI[@]}" -rpcwallet=restored getwalletinfo | "$JQ" -e '.format == "sqlite" and .txcount > 0' >/dev/null
unset QT_PLUGIN_PATH QT_QPA_PLATFORM_PLUGIN_PATH DYLD_LIBRARY_PATH DYLD_FRAMEWORK_PATH
# Exercise the real Cocoa plugin, not an offscreen substitute.
QT_DEBUG_PLUGINS=1 QT_QPA_PLATFORM=cocoa \
 COOLCOIN_CLI="$BIN/bin/coolcoin-cli" COOLCOIN_DATADIR="$DATA" COOLCOIN_CONF="$CONF" \
 COOLCOIN_WALLET=coolwallet "$BIN/CoolWallet" > "$TMP/gui.log" 2>&1 &
GUI=$!
sleep 20
if ! kill -0 "$GUI" 2>/dev/null; then cat "$TMP/gui.log"; exit 1; fi
echo "MACOS RC4 NATIVE PACKAGE RUNTIME PASS: $ARCH regtest block generation, confirmation, wallet restoration, GUI startup and CPUminer executable"
