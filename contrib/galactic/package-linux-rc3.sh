#!/usr/bin/env bash
# Assemble the staged RC3 review candidate; does not publish or install.
set -Eeuo pipefail
umask 077
rc2="$(realpath "${1:?Verified RC2 tar.gz required}")"
gui="$(realpath "${2:?Built RC3 GUI required}")"
out="$(realpath -m "${3:?Output folder required}")"
root="$(git -C "$(dirname "${BASH_SOURCE[0]}")" rev-parse --show-toplevel)"
commit="$(git -C "$root" rev-parse HEAD)"
test -z "$(git -C "$root" status --porcelain --untracked-files=no)"
materials="$root/contrib/galactic/miner-release-materials"
git -C "$root" ls-files --error-unmatch contrib/galactic/miner-release-materials/sources/ckpool-1.1.1-e700ca0be486.tar.gz contrib/galactic/miner-release-materials/sources/cpuminer-2.5.1-8da0556cec32.tar.gz >/dev/null
printf '%s  %s\n' 659ed2e39a6de14f2971f8c2bd3d666e11e92e421571a2d4b7b81a75c00be33d "$materials/sources/ckpool-1.1.1-e700ca0be486.tar.gz" | sha256sum -c -
printf '%s  %s\n' 88f855cfc8c4f6f55f7f1aa1522e27606be0a57060ffb319c9f9f7e05cf7a711 "$materials/sources/cpuminer-2.5.1-8da0556cec32.tar.gz" | sha256sum -c -
printf '%s  %s\n' 2163bbd8bed9dfe58186f9144e91fe67dc5eea18cbf9c40bece146c0d99ba0b9 "$gui" | sha256sum -c -

printf '%s  %s\n' 46d41e1570a7b2949b76b32b12079d783e66409ac470ddd537e0bcd00ae69ecc "$rc2" | sha256sum -c -
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
tar -xzf "$rc2" -C "$stage"
name=CoolWallet-v27.3.3-rc3-linux-x86_64-review
mv "$stage/CoolWallet-v27.3.3-rc2-linux-x86_64-mining-test" "$stage/$name"
pkg="$stage/$name"
test "$(cat "$pkg/SOURCE-COMMIT")" = cfd8b9a0997a756f306f3da7aac6b6538b94537e
printf '%s  %s\n' e005ca8037fdbd00a0c95092350bedc8f55c11571dba006bb0b28e1573f71473 "$pkg/bin/coolcoind" | sha256sum -c -
printf '%s  %s\n' c1dbcd955ff055600771fd1751a115454cac5263295fe0984cdbadae89bbf14b "$pkg/bin/coolcoin-cli" | sha256sum -c -
printf '%s  %s\n' 9688843ab4795d3900b189f292a6de070a580e1301b1cbd01e1ea1db022f9ff1 "$pkg/bin/ckpool" | sha256sum -c -
printf '%s  %s\n' 91fe426b6700344b95afe60e3e7e7792c32004c52106c64e55b687a0368bc5fa "$root/bin/minerd" | sha256sum -c -
install -m 755 "$gui" "$pkg/CoolWallet"
install -m 755 "$root/bin/minerd" "$pkg/bin/minerd"
cp -r "$root/contrib/galactic/miner-release-materials" "$pkg/third-party"
printf '%s\n' "$commit" > "$pkg/RELEASE-SOURCE-COMMIT"
printf '%s\n' "Core source commit is recorded in SOURCE-COMMIT; GUI, packaging, tests and miner material are recorded in RELEASE-SOURCE-COMMIT." > "$pkg/MINING-BUNDLE-NOTICE.txt"
cat > "$pkg/README.txt" <<'README'
CoolWallet v27.3.3 RC3 — Galactic Edition (review candidate)
Linux x86-64. Includes the patched independent solo/pool hashrate display,
the original verified CoolCoin core, CKPool 1.1.1 and rebuilt CPUminer 2.5.1.
Install compatible Qt5 and system libraries and jq. Start with ./START-COOLWALLET.sh.
Automatic configuration prepares a private local CKPool configuration; mining
requires an explicit user request, valid payout address, and thread selection.
Miner source, notices, and build instructions are in third-party/.
Core hybrid PoW/PoS activation target: block 50,000.
INTERNAL REVIEW ONLY: production upgrade, cross-machine verification,
and independent security review are pending. Do not use with real funds.
README
test ! -e "$pkg/data"
test ! -e "$pkg/config/ckpool.conf"
mkdir -p "$out"
tar -C "$stage" -czf "$out/$name.tar.gz" "$name"
(cd "$out"; sha256sum "$name.tar.gz" > SHA256SUMS)
echo "Prepared RC3 review archive: $out/$name.tar.gz"
