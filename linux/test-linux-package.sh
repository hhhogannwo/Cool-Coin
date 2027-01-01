#!/usr/bin/env bash
# Test the finished package on a clean machine. Needs xvfb and iproute2.
set -Eeuo pipefail
ARCHIVE="$(realpath "${1:?package required}")"
(cd "$(dirname "$ARCHIVE")" && sha256sum -c SHA256SUMS-Linux.txt)
TMP="$(mktemp -d)"; export HOME="$TMP/home"; mkdir -p "$HOME/Desktop"
APP=""; CLI=()
cleanup() { rc=$?; [[ -z "$APP" ]] || "${CLI[@]}" stop >/dev/null 2>&1 || true; sleep 3; rm -rf "$TMP"; exit $rc; }
trap cleanup EXIT
tar -xzf "$ARCHIVE" -C "$TMP"
APP="$(echo "$TMP"/CoolWallet-v*)"
for f in "$APP/CoolWallet" "$APP"/bin/* "$APP"/plugins/*/*.so; do
    if ldd "$f" 2>&1 | grep 'not found'; then echo "missing library for $f"; exit 1; fi
done
"$APP/bin/minerd" --version | head -n1
bash "$APP/INSTALL-DESKTOP-SHORTCUT.sh" >/dev/null
JQ="$APP/bin/jq"

echo "== Wallet functions on a private test chain =="
D="$TMP/reg"; mkdir "$D"
CLI=("$APP/bin/coolcoin-cli" -regtest "-datadir=$D")
"$APP/bin/coolcoind" -regtest "-datadir=$D" -networkactive=0 -listen=0 -fallbackfee=0.001 -daemonwait
"${CLI[@]}" createwallet w >/dev/null
A="$("${CLI[@]}" getnewaddress)"
"${CLI[@]}" generatetoaddress 101 "$A" >/dev/null
TX="$("${CLI[@]}" sendtoaddress "$("${CLI[@]}" getnewaddress)" 1)"
"${CLI[@]}" generatetoaddress 1 "$A" >/dev/null
"${CLI[@]}" gettransaction "$TX" | "$JQ" -e '.confirmations >= 1' >/dev/null
"${CLI[@]}" backupwallet "$TMP/b.dat"
"${CLI[@]}" restorewallet r "$TMP/b.dat" >/dev/null
"${CLI[@]}" -rpcwallet=r getwalletinfo | "$JQ" -e '.txcount > 0' >/dev/null
"${CLI[@]}" stop; sleep 3
echo PASS

echo "== First start as a new user, real network =="
CLI=("$APP/bin/coolcoin-cli" "-datadir=$APP/data")
echo y | xvfb-run -a bash "$APP/START-COOLWALLET.sh" > "$TMP/start.log" 2>&1 &
# Chain values known when this test was written.
for _ in $(seq 1 240); do
    sleep 5
    H="$("${CLI[@]}" getblockcount 2>/dev/null || echo 0)"
    [[ "$H" -lt 41212 ]] || break
done
echo "height $H"
[[ "$H" -ge 41212 ]] || { cat "$TMP/start.log"; tail -n 30 "$APP/data/debug.log"; exit 1; }
[[ "$("${CLI[@]}" getblockhash 41212)" == 00000000017f8e9b22db2088936f1bb9e10c34a8a05e2a4e243f648a1adf12c2 ]]
"${CLI[@]}" getnetworkinfo | "$JQ" -e '.version == 270304' >/dev/null
"${CLI[@]}" listwallets | "$JQ" -e 'index("coolwallet") != null' >/dev/null
pgrep -x CoolWallet >/dev/null || { cat "$TMP/start.log"; exit 1; }
test "$(stat -c %a "$APP/config/ckpool.conf")" = 600
pkill -x CoolWallet
bash "$APP/STOP-COOLWALLET.sh"
echo "LINUX PACKAGE PASS"
