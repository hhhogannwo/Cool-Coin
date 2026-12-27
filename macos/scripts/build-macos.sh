#!/usr/bin/env bash
set -Eeuo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SOURCE="$ROOT/contrib/galactic-wallet"
BUILD="$ROOT/build-macos"
DIST="$ROOT/dist"
case "$(uname -m)" in
  x86_64) ARCH=Intel ;;
  arm64) ARCH=AppleSilicon ;;
  *) echo "Unsupported macOS architecture"; exit 1 ;;
esac
NAME="CoolWallet-macOS-$ARCH"
PACKAGE="$DIST/$NAME"
rm -rf "$BUILD" "$PACKAGE"
mkdir -p "$BUILD" "$PACKAGE" "$DIST"
QT_PREFIX="$(brew --prefix qt@5)"
for dep in boost libevent sqlite libsodium openssl@3 curl; do
    prefix="$(brew --prefix "$dep")"
    export CPPFLAGS="${CPPFLAGS:-} -I$prefix/include"
    export LDFLAGS="${LDFLAGS:-} -L$prefix/lib"
    export PKG_CONFIG_PATH="$prefix/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
done
export LDFLAGS="$LDFLAGS -Wl,-headerpad_max_install_names"

echo "== Building native Cool Coin daemon and CLI =="
cd "$ROOT"
bash autogen.sh
LIBS="-lsodium" ./configure --without-gui --without-bdb --with-sqlite=yes \
    --disable-tests --disable-bench --disable-fuzz-binary --without-miniupnpc --without-natpmp \
    --with-boost="$(brew --prefix boost)"
make -j"$(sysctl -n hw.ncpu)"
test -x src/bitcoind || test -x src/coolcoind
test -x src/bitcoin-cli || test -x src/coolcoin-cli
DAEMON="$ROOT/src/coolcoind"; [[ -x "$DAEMON" ]] || DAEMON="$ROOT/src/bitcoind"
CLI="$ROOT/src/coolcoin-cli"; [[ -x "$CLI" ]] || CLI="$ROOT/src/bitcoin-cli"

echo "== Building native CPUminer =="
MATERIALS="$ROOT/contrib/galactic/miner-release-materials"
ARCHIVE="$MATERIALS/sources/cpuminer-2.5.1-8da0556cec32.tar.gz"
printf '%s  %s\n' 88f855cfc8c4f6f55f7f1aa1522e27606be0a57060ffb319c9f9f7e05cf7a711 "$ARCHIVE" | shasum -a 256 -c -
MINER_WORK="$(mktemp -d "$BUILD/miner.XXXXXX")"
tar -xzf "$ARCHIVE" -C "$MINER_WORK"
(
    cd "$MINER_WORK/cpuminer-2.5.1-8da0556cec32"
    patch -p1 < "$ROOT/macos/scripts/cpuminer-pkgconfig.patch"
    bash autogen.sh
    ./configure --disable-assembly CFLAGS="-O3 -std=gnu11"
    make -j2
)
echo "== Building native Galactic GUI =="
cmake -S "$SOURCE" -B "$BUILD/gui" -G Ninja \
    -DCMAKE_MACOSX_BUNDLE=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_PREFIX"
cmake --build "$BUILD/gui" --parallel
APP="$BUILD/gui/CoolWallet.app"
test -d "$APP"
mkdir -p "$APP/Contents/MacOS/styles" "$APP/Contents/MacOS/bin"
cp "$SOURCE/styles/galactic.qss" "$APP/Contents/MacOS/styles/"
"$QT_PREFIX/bin/macdeployqt" "$APP" -verbose=2
# Normalize framework/plugin load commands against the relocated application bundle.
python3 "$ROOT/macos/scripts/fix-qt-bundle-links.py" "$APP"
install -m 755 "$DAEMON" "$APP/Contents/MacOS/bin/coolcoind"
install -m 755 "$CLI" "$APP/Contents/MacOS/bin/coolcoin-cli"
install -m 755 "$MINER_WORK/cpuminer-2.5.1-8da0556cec32/minerd" "$APP/Contents/MacOS/bin/minerd"
python3 "$ROOT/macos/scripts/bundle-native-dylibs.py" "$APP/Contents/MacOS/bin"
codesign --force --deep --sign - "$APP"
codesign --verify --deep --strict "$APP"
"$APP/Contents/MacOS/bin/coolcoind" --version
"$APP/Contents/MacOS/bin/coolcoin-cli" --version
"$APP/Contents/MacOS/bin/minerd" --version
cp -R "$APP" "$PACKAGE/"
cp "$ROOT/COPYING" "$PACKAGE/"
git -C "$ROOT" rev-parse HEAD > "$PACKAGE/SOURCE-COMMIT"
mkdir "$PACKAGE/miner-source"
cp "$ARCHIVE" "$ROOT/macos/scripts/cpuminer-pkgconfig.patch" "$ROOT/macos/scripts/build-macos.sh" "$PACKAGE/miner-source/"
cp -R "$MATERIALS/licenses/cpuminer" "$PACKAGE/miner-source/"
cat > "$PACKAGE/README.txt" <<'README'
CoolWallet v27.3.3 RC4 — native macOS testing candidate

Move CoolWallet.app to a user-writable permanent location and open it.
A new local node and descriptor wallet are initialized if none exists in
the app's Application Support folder. Do not transplant live wallet data.
Native daemon, RPC client, Qt GUI, official icon and CPUminer are included.
CPUminer is compiled without assembly for portability. Pool mining is opt-in.
Local solo mining requires a compatible external CKPool service on
127.0.0.1:3334; native CKPool is not bundled.
This package is ad-hoc signed, not Developer ID signed or notarized.
macOS may block unnotarized apps; no Gatekeeper settings should be disabled.
Independent audit and physical-machine mining validation remain pending.
Do not use with real funds.
README
(
    cd "$DIST"
    ditto -c -k --sequesterRsrc --keepParent "$NAME" "$NAME.zip"
    shasum -a 256 "$NAME.zip" > "SHA256SUMS-macOS-$ARCH.txt"
)
echo "Created $DIST/$NAME.zip"
