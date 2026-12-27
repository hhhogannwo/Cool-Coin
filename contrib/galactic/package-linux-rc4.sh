#!/usr/bin/env bash
# Assemble a branded Linux RC4 testing archive from verified RC3.
set -euo pipefail
umask 077

RC3="$(realpath "${1:?Path to original RC3 archive required}")"
GUI="$(realpath "${2:?Path to branded GUI binary required}")"
OUT="$(realpath -m "${3:?New output folder required}")"
ROOT="$(git -C "$(dirname "${BASH_SOURCE[0]}")" rev-parse --show-toplevel)"
COMMIT="$(git -C "$ROOT" rev-parse HEAD)"
GUI_COMMIT=ce75cde22159ecc4e204282a68f9e83fe072086a
OLD=CoolWallet-v27.3.3-rc3-linux-x86_64-review
NAME=CoolWallet-v27.3.3-rc4-linux-x86_64
SRC="$ROOT/contrib/galactic-wallet"

test "$(basename "$RC3")" = "$OLD.tar.gz"
test -x "$GUI"
test -z "$(git -C "$ROOT" status --porcelain --untracked-files=no)"
git -C "$ROOT" merge-base --is-ancestor "$GUI_COMMIT" "$COMMIT"
(cd "$(dirname "$RC3")"; sha256sum -c SHA256SUMS)

STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT
tar -xzf "$RC3" -C "$STAGE"
mv "$STAGE/$OLD" "$STAGE/$NAME"
PKG="$STAGE/$NAME"
test "$(cat "$PKG/RELEASE-SOURCE-COMMIT")" = a825233372939e2d9e680bba6ffcd742f24ebbab
(
  cd "$PKG"
  sha256sum -c <<'SUMS'
e005ca8037fdbd00a0c95092350bedc8f55c11571dba006bb0b28e1573f71473  bin/coolcoind
c1dbcd955ff055600771fd1751a115454cac5263295fe0984cdbadae89bbf14b  bin/coolcoin-cli
9688843ab4795d3900b189f292a6de070a580e1301b1cbd01e1ea1db022f9ff1  bin/ckpool
91fe426b6700344b95afe60e3e7e7792c32004c52106c64e55b687a0368bc5fa  bin/minerd
SUMS
)

install -m 755 "$GUI" "$PKG/CoolWallet"
install -Dm 644 "$SRC/icons/CoolCoin-Icon.png" "$PKG/icons/CoolCoin-Icon.png"
install -m 755 "$SRC/INSTALL-DESKTOP-SHORTCUT.sh" "$PKG/INSTALL-DESKTOP-SHORTCUT.sh"
bash -n "$PKG/INSTALL-DESKTOP-SHORTCUT.sh"
printf '%s\n' "$GUI_COMMIT" > "$PKG/GUI-SOURCE-COMMIT"
printf '%s\n' "$COMMIT" > "$PKG/RELEASE-SOURCE-COMMIT"
cat > "$PKG/README.txt" <<'README'
CoolWallet v27.3.3 RC4 — Galactic Edition (Linux x86-64 testing release)
Includes the RC3 core and miners, independent solo/pool hashrate display,
the official gold Cool Coin icon, and a desktop shortcut installer.
Install compatible Qt5 and system libraries and jq.
Extract the package to a permanent folder. Run ./START-COOLWALLET.sh
or ./INSTALL-DESKTOP-SHORTCUT.sh to create a branded desktop shortcut.
On Ubuntu, right-click the new shortcut and choose Allow Launching if needed.
Installing the shortcut does not start the wallet or change other shortcuts.
Mining requires an explicit user request, valid payout address and thread selection.
Miner source, notices and build instructions are in third-party/.
Core hybrid PoW/PoS activation target: block 50,000.
Independent security audit and full production backend upgrade validation are pending.
Do not use this testing release with real funds.
README
printf '%s\n' 'SOURCE-COMMIT records core source; GUI-SOURCE-COMMIT records branded GUI source; RELEASE-SOURCE-COMMIT records packaging and corresponding release source.' > "$PKG/MINING-BUNDLE-NOTICE.txt"
test ! -e "$PKG/data"
test ! -e "$PKG/config/ckpool.conf"
test -z "$(find "$PKG" -type f -name wallet.dat -print -quit)"
mkdir -p "$OUT"
test ! -e "$OUT/$NAME.tar.gz"
tar -C "$STAGE" -czf "$OUT/$NAME.tar.gz" "$NAME"
(cd "$OUT"; sha256sum "$NAME.tar.gz" > SHA256SUMS; sha256sum -c SHA256SUMS)
echo "RC4 BRANDED PACKAGE READY: $OUT/$NAME.tar.gz"
