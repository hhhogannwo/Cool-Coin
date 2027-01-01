#!/usr/bin/env bash
# Generate CKPool credentials locally from the selected, running node.
# Never print credentials and never alter coolcoin.conf or wallet data.
set -Eeuo pipefail
umask 077
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
export PATH="$root/bin:$PATH"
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
