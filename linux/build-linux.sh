#!/usr/bin/env bash
# Build the CoolWallet Linux package from source, with the libraries it needs.
set -Eeuo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VERSION=27.3.4
NAME="CoolWallet-v$VERSION-linux-x86_64"
DIST="$ROOT/dist"
PKG="$DIST/$NAME"
BUILD="$ROOT/build-linux"
GUI_SRC="$ROOT/contrib/galactic-wallet"
MATERIALS="$ROOT/contrib/galactic/miner-release-materials"
rm -rf "$PKG" "$BUILD"
mkdir -p "$PKG"/{bin,lib,plugins,config,icons,styles} "$BUILD"

echo "== Node and command-line client =="
cd "$ROOT"
bash autogen.sh
LIBS="-lsodium" ./configure --without-gui --without-bdb --with-sqlite=yes --with-zmq \
    --disable-tests --disable-bench --disable-fuzz-binary --without-miniupnpc --without-natpmp
make -j"$(nproc)"
DAEMON=src/coolcoind; [[ -x "$DAEMON" ]] || DAEMON=src/bitcoind
CLI=src/coolcoin-cli; [[ -x "$CLI" ]] || CLI=src/bitcoin-cli
install -m 755 "$DAEMON" "$PKG/bin/coolcoind"
install -m 755 "$CLI" "$PKG/bin/coolcoin-cli"

echo "== Miners =="
(cd "$MATERIALS/sources" && sha256sum -c - <<'SUMS'
659ed2e39a6de14f2971f8c2bd3d666e11e92e421571a2d4b7b81a75c00be33d  ckpool-1.1.1-e700ca0be486.tar.gz
88f855cfc8c4f6f55f7f1aa1522e27606be0a57060ffb319c9f9f7e05cf7a711  cpuminer-2.5.1-8da0556cec32.tar.gz
SUMS
)
cp -r "$MATERIALS" "$BUILD/miners"
bash "$BUILD/miners/BUILD-MINERS.sh"
install -m 755 "$BUILD/miners/rebuilt-miners/"{ckpool,minerd} "$PKG/bin/"
cp -r "$MATERIALS" "$PKG/third-party"

echo "== Wallet app =="
cmake -S "$GUI_SRC" -B "$BUILD/gui" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD/gui" --parallel
install -m 755 "$BUILD/gui/CoolWallet" "$PKG/CoolWallet"
install -m 755 "$(command -v jq)" "$PKG/bin/jq"
strip "$PKG/CoolWallet" "$PKG/bin/coolcoind" "$PKG/bin/coolcoin-cli"

echo "== Libraries =="
QT_PLUGINS="$(qmake -query QT_INSTALL_PLUGINS)"
mkdir -p "$PKG/plugins/platforms" "$PKG/plugins/imageformats"
cp "$QT_PLUGINS"/platforms/{libqxcb,libqoffscreen}.so "$PKG/plugins/platforms/"
cp "$QT_PLUGINS"/imageformats/{libqico,libqjpeg,libqgif}.so "$PKG/plugins/imageformats/"
for d in xcbglintegrations platforminputcontexts bearer; do
    [[ ! -d "$QT_PLUGINS/$d" ]] || cp -r "$QT_PLUGINS/$d" "$PKG/plugins/"
done
printf '[Paths]\nPrefix = .\nPlugins = plugins\n' > "$PKG/qt.conf"
# These must come from the user's system: C/C++ runtime, graphics driver,
# display server and font configuration.
SYSTEM='^(ld-linux.*|lib(c|m|dl|rt|pthread|resolv|util|nsl|anl|stdc\+\+|gcc_s|GL|EGL|GLX|GLdispatch|OpenGL|drm|gbm|X11|X11-xcb|xcb|fontconfig|freetype|expat|z|uuid)\.so.*)$'
mapfile -t targets < <(find "$PKG/CoolWallet" "$PKG/bin" "$PKG/plugins" -type f)
mkdir -p "$PKG/third-party/library-licenses"
for f in "${targets[@]}"; do
    # Capture first so a failing ldd or unresolved library stops the build.
    deps="$(ldd "$f" 2>&1)" || { grep -Eq 'not a dynamic|statically linked' <<<"$deps" && continue; echo "$f: $deps"; exit 1; }
    ! grep -F 'not found' <<<"$deps" || exit 1
    while read -r lib; do
        base="$(basename "$lib")"
        [[ ! "$base" =~ $SYSTEM && ! -e "$PKG/lib/$base" ]] || continue
        cp -L "$lib" "$PKG/lib/$base"
        owner="$(dpkg -S "$(realpath "$lib")" 2>/dev/null || dpkg -S "*/$(basename "$(realpath "$lib")")" | head -n1)"
        owner="${owner%%:*}"
        cp -L "/usr/share/doc/$owner/copyright" "$PKG/third-party/library-licenses/$owner.txt"
    done < <(awk '$2=="=>" && $3 ~ /^\// {print $3}' <<<"$deps")
done
chmod 644 "$PKG"/lib/*
patchelf --force-rpath --set-rpath '$ORIGIN/lib' "$PKG/CoolWallet"
for f in coolcoind coolcoin-cli jq ckpool minerd; do patchelf --force-rpath --set-rpath '$ORIGIN/../lib' "$PKG/bin/$f"; done
for f in "$PKG"/lib/*; do patchelf --force-rpath --set-rpath '$ORIGIN' "$f"; done
find "$PKG/plugins" -name '*.so' -exec patchelf --force-rpath --set-rpath '$ORIGIN/../../lib' {} +

echo "== Package =="
install -m 755 "$ROOT/linux/"{START-COOLWALLET.sh,STOP-COOLWALLET.sh,PREPARE-MINING.sh} "$GUI_SRC/INSTALL-DESKTOP-SHORTCUT.sh" "$PKG/"
install -m 644 "$GUI_SRC/icons/CoolCoin-Icon.png" "$PKG/icons/"
install -m 644 "$GUI_SRC/styles/galactic.qss" "$PKG/styles/"
install -m 644 "$ROOT/linux/README.txt" "$ROOT/COPYING" "$PKG/"
git -C "$ROOT" rev-parse HEAD > "$PKG/SOURCE-COMMIT"
test ! -e "$PKG/data"
test ! -e "$PKG/config/ckpool.conf"
cd "$DIST"
tar --owner=0 --group=0 -czf "$NAME.tar.gz" "$NAME"
sha256sum "$NAME.tar.gz" > SHA256SUMS-Linux.txt
ls -lh "$NAME.tar.gz"
