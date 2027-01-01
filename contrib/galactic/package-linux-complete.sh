#!/usr/bin/env bash
# Repackage the exact verified RC1 build with its previously committed mining tools.
# Usage: bash package-linux-complete.sh RC1.tar.gz [miner-bin-dir] [output-dir]
set -Eeuo pipefail
umask 077

archive="$(realpath "${1:?RC1 archive required}")"
script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
miner_dir="$(realpath "${2:-$script_dir/../../bin}")"
out="${3:-$PWD/dist-galactic}"
mkdir -p "$out"
out="$(realpath "$out")"
[[ "$(uname -s)" == Linux && "$(uname -m)" == x86_64 ]]
printf '%s  %s\n' 1587810ed4de6f0940fc0e4120a20b054d01caf87da4751acec803c2a1b6a361 "$archive" | sha256sum -c -
# Pin the exact binaries from the rc1 Git tree, not arbitrary local executables.
[[ "$(git hash-object "$miner_dir/ckpool")" == 2e6d798666ab4509947bab657411af50fda31fe9 ]]
[[ "$(git hash-object "$miner_dir/minerd")" == c6e512f444312c309b9fb69437087f05d691c15f ]]
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
tar -xzf "$archive" -C "$stage"
name=CoolWallet-v27.3.3-rc2-linux-x86_64-mining-test
mv "$stage/CoolWallet-v27.3.3-rc1-linux-x86_64" "$stage/$name"
pkg="$stage/$name"
mkdir -p "$pkg/config"
install -m 0755 "$miner_dir/ckpool" "$pkg/bin/ckpool"
install -m 0755 "$miner_dir/minerd" "$pkg/bin/minerd"
cat > "$pkg/PREPARE-MINING.sh" <<'HELPER'
#!/usr/bin/env bash
# Generate CKPool credentials locally from the selected, running node.
# Never print credentials and never alter coolcoin.conf or wallet data.
set -Eeuo pipefail
umask 077
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
data="${COOLCOIN_DATADIR:?}"
conf="${COOLCOIN_CONF:?}"
target="$root/config/ckpool.conf"
mkdir -p "$root/config" "$root/mining-runtime/logs"
# Respect a previously supplied custom CKPool configuration.
if [[ -f "$target" && ! -f "$root/config/.generated" ]]; then
  jq -e 'type == "object"' "$target" >/dev/null
  exit 0
fi
read_conf() {
  awk -v key="$1" '
    /^[[:space:]]*[#;]/ {next}
    {p=index($0,"="); if (!p) next
     k=substr($0,1,p-1); gsub(/^[[:space:]]+|[[:space:]]+$/,"",k)
     if (k==key) {v=substr($0,p+1); gsub(/^[[:space:]]+|[[:space:]]+$/,"",v); last=v}}
    END {print last}' "$conf"
}
port="$(read_conf rpcport)"; port="${port:-6463}"
[[ "$port" =~ ^[0-9]{1,5}$ ]] && (( 10#$port > 0 && 10#$port <= 65535 ))
host="$(read_conf rpcconnect)"
[[ -z "$host" || "$host" == 127.0.0.1 || "$host" == localhost ]] || {
  echo "Mining auto-config requires a local RPC node." >&2; exit 1;
}
user="$(read_conf rpcuser)"
pass="$(read_conf rpcpassword)"
if [[ -z "$user" || -z "$pass" ]]; then
  cookiefile="$(read_conf rpccookiefile)"
  cookiefile="${cookiefile:-.cookie}"
  [[ "$cookiefile" == /* ]] || cookiefile="$data/$cookiefile"
  [[ -r "$cookiefile" ]] || { echo "No usable local RPC credentials found." >&2; exit 1; }
  cookie="$(<"$cookiefile")"
  [[ "$cookie" == *:* ]] || exit 1
  user="${cookie%%:*}"; pass="${cookie#*:}"
fi
[[ -n "$user" && -n "$pass" ]]
tmp="$(mktemp "$root/config/.ckpool.XXXXXX")"
trap 'rm -f "$tmp"' EXIT
# Pass secrets through stdin, not command-line arguments.
printf '%s\0%s\0%s\0%s' "$user" "$pass" "$port" "$root/mining-runtime/logs" |
  jq -Rs 'split("\u0000") as $v | {
    btcd: [{url: ("127.0.0.1:" + $v[2]), auth: $v[0], pass: $v[1], notify: true}],
    btcaddress: "", serverurl: ["127.0.0.1:3334"],
    mindiff: 1, startdiff: 1, logdir: $v[3]
  }' > "$tmp"
chmod 600 "$tmp"
touch "$root/config/.generated"
mv -f "$tmp" "$target"
HELPER
chmod 0755 "$pkg/PREPARE-MINING.sh"
# Preserve all of the original RC1 launcher checks and only add mining preparation.
grep -Fxq 'exec "$ROOT/CoolWallet"' "$pkg/START-COOLWALLET.sh"
sed -i '/^exec "\$ROOT\/CoolWallet"$/i\
if ! "$ROOT/PREPARE-MINING.sh"; then\
    echo "Mining configuration needs attention; the wallet can still start." >&2\
fi' "$pkg/START-COOLWALLET.sh"
for s in "$pkg/START-COOLWALLET.sh" "$pkg/PREPARE-MINING.sh"; do bash -n "$s"; done
cat > "$pkg/README.txt" <<'README'
CoolWallet v27.3.3 — Galactic Edition mining-bundle test build
Based on the verified RC1 core and GUI. Includes CKPool and minerd.
Start with ./START-COOLWALLET.sh. Mining tools are included; no separate download.
Requires compatible Ubuntu x86-64 system libraries, Qt5, jq and Bash.
The launcher uses the selected node and generates a private local mining
configuration; no wallet files or RPC credentials are distributed.
Do not use with production funds until independently validated. Mining
will not start until a user selects a valid address and requests mining.
Hybrid activation at block 50,000 remains under validation.
INTERNAL TEST ONLY: Before public redistribution, record exact corresponding
source, build instructions, patches and license notices for CKPool and minerd.
README
printf '%s\n' 'RC1 core/GUI unchanged; miners pinned to the RC1 Git tree.' > "$pkg/MINING-BUNDLE-NOTICE.txt"
for f in CoolWallet bin/coolcoind bin/coolcoin-cli bin/minerd bin/ckpool START-COOLWALLET.sh PREPARE-MINING.sh; do
  [[ -x "$pkg/$f" ]]
done
[[ ! -e "$pkg/config/ckpool.conf" && ! -e "$pkg/data" ]]
tar -C "$stage" -czf "$out/$name.tar.gz" "$name"
(cd "$out"; sha256sum "$name.tar.gz" > SHA256SUMS)
echo "Created internal test archive: $out/$name.tar.gz"
