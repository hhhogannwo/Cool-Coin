#!/usr/bin/env bash
set -Eeuo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DIST="$ROOT/dist"
STAGE="$DIST/CoolWallet-Windows-x86_64"
GUI_SRC="$ROOT/contrib/galactic-wallet"
GUI_BUILD="$GUI_SRC/build-windows"

rm -rf "$DIST" "$GUI_BUILD"
mkdir -p "$STAGE/bin" "$STAGE/data" "$STAGE/platforms"

echo "== Building Cool Coin daemon and CLI =="

cd "$ROOT"

if [[ -x ./autogen.sh ]]; then
  ./autogen.sh
fi

if [[ ! -x ./configure ]]; then
  echo "ERROR: ./configure is missing."
  exit 1
fi

LIBS="-lsodium" \
./configure \
  --disable-tests \
  --disable-bench \
  --disable-fuzz-binary \
  --without-miniupnpc \
  --without-natpmp

make -j"$(nproc)"

DAEMON="$(find "$ROOT" -type f \( -name 'coolcoind.exe' -o -name 'bitcoind.exe' \) | head -n1 || true)"
CLI="$(find "$ROOT" -type f \( -name 'coolcoin-cli.exe' -o -name 'bitcoin-cli.exe' \) | head -n1 || true)"

[[ -f "$DAEMON" ]] || { echo "ERROR: daemon executable not found"; exit 1; }
[[ -f "$CLI" ]] || { echo "ERROR: CLI executable not found"; exit 1; }

echo "Daemon source: $DAEMON"
echo "CLI source: $CLI"

cp -f "$DAEMON" "$STAGE/bin/coolcoind.exe"
cp -f "$CLI" "$STAGE/bin/coolcoin-cli.exe"


echo "== Building native Windows CPUminer =="

MATERIALS="$ROOT/contrib/galactic/miner-release-materials"
ARCHIVE="$MATERIALS/sources/cpuminer-2.5.1-8da0556cec32.tar.gz"

printf '%s  %s\n' \
88f855cfc8c4f6f55f7f1aa1522e27606be0a57060ffb319c9f9f7e05cf7a711 \
"$ARCHIVE" | sha256sum -c -

MINER_WORK=$(mktemp -d "$DIST/miner-src.XXXXXX")
tar -xzf "$ARCHIVE" -C "$MINER_WORK"

(
  cd "$MINER_WORK/cpuminer-2.5.1-8da0556cec32"
  patch -p1 < "$ROOT/windows/cpuminer-pkgconfig.patch"
  bash autogen.sh
  ./configure CFLAGS="-O3 -std=gnu11"
  make -j2
)

cp "$MINER_WORK/cpuminer-2.5.1-8da0556cec32/minerd.exe" \
   "$STAGE/bin/minerd.exe"

mkdir -p "$STAGE/miner-source"
cp "$ARCHIVE" "$STAGE/miner-source/"
cp "$ROOT/windows/cpuminer-pkgconfig.patch" "$STAGE/miner-source/"
cp -a "$MATERIALS/licenses/cpuminer" "$STAGE/miner-source/"
cp "$ROOT/windows/build-windows.sh" "$STAGE/miner-source/"

echo "== Building CoolWallet GUI =="


[[ -f "$GUI_SRC/CMakeLists.txt" ]] || {
  echo "ERROR: Expected GUI source at $GUI_SRC"
  exit 1
}

cmake -S "$GUI_SRC" -B "$GUI_BUILD" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/ucrt64

cmake --build "$GUI_BUILD" --parallel

GUI="$(find "$GUI_BUILD" -type f -name 'CoolWallet.exe' | head -n1 || true)"
[[ -f "$GUI" ]] || { echo "ERROR: CoolWallet.exe not found"; exit 1; }

cp -f "$GUI" "$STAGE/CoolWallet.exe"
mkdir -p "$STAGE/styles"
cp -f "$GUI_SRC/styles/galactic.qss" "$STAGE/styles/"

echo "== Installing Qt ANGLE runtime =="
pacman -S --noconfirm --needed mingw-w64-ucrt-x86_64-angleproject

test -f /ucrt64/bin/libGLESv2.dll || {
  echo "ERROR: /ucrt64/bin/libGLESv2.dll is still missing"
  exit 1
}

test -f /ucrt64/bin/libEGL.dll || {
  echo "ERROR: /ucrt64/bin/libEGL.dll is still missing"
  exit 1
}

ls -lh /ucrt64/bin/libGLESv2.dll /ucrt64/bin/libEGL.dll

echo "== Deploying Qt runtime =="
WINDEPLOYQT="$(command -v windeployqt-qt5.exe 2>/dev/null || true)"
[[ -n "$WINDEPLOYQT" ]] || WINDEPLOYQT="$(command -v windeployqt.exe 2>/dev/null || true)"
[[ -n "$WINDEPLOYQT" ]] || WINDEPLOYQT="/ucrt64/bin/windeployqt-qt5.exe"

[[ -x "$WINDEPLOYQT" ]] || {
  echo "ERROR: Qt deployment tool not found"
  find /ucrt64/bin -maxdepth 1 -iname '*deployqt*' -print || true
  exit 1
}

"$WINDEPLOYQT" \
  --release \
  --no-translations \
  --compiler-runtime \
  "$STAGE/CoolWallet.exe"

cp -f "$ROOT/windows/START-COOLWALLET.bat" "$STAGE/START-COOLWALLET.bat"
cp -f "$ROOT/windows/STOP-COOLWALLET.bat" "$STAGE/STOP-COOLWALLET.bat"
cp -f "$ROOT/windows/README-WINDOWS.txt" "$STAGE/README-WINDOWS.txt"

cat > "$STAGE/data/coolcoin.conf" <<'EOF'
server=1
listen=1
daemon=0
txindex=1
discover=1
fallbackfee=0.00001000
rpcbind=127.0.0.1
rpcallowip=127.0.0.1
rpcport=6463
port=6464
EOF


echo "== Collecting native Windows runtime DLLs =="

copy_dlls() {
    local dest="$1"
    shift
    local -a queue=("$@")
    local -A seen=()
    local f dll key i

    for ((i=0; i<${#queue[@]}; i++)); do
        f="${queue[$i]}"
        while IFS= read -r dll; do
            key="${dll,,}"
            [[ ${seen[$key]+yes} ]] && continue
            seen[$key]=1

            if [[ -f "/ucrt64/bin/$dll" ]]; then
                cp -f "/ucrt64/bin/$dll" "$dest/"
                queue+=("$dest/$dll")
            fi
        done < <(objdump -p "$f" | awk '/DLL Name:/ {print $3}')
    done
}

copy_dlls "$STAGE/bin" \
  "$STAGE/bin/coolcoind.exe" \
  "$STAGE/bin/coolcoin-cli.exe" \
  "$STAGE/bin/minerd.exe"

# windeployqt does not include all transitive MSYS2 Qt dependencies.
# Collect dependencies of the GUI, Qt DLLs and all deployed plugins into
# the application directory, where the native loader can find them.
mapfile -d '' -t gui_runtime < <(find "$STAGE" -path "$STAGE/bin" -prune -o -type f -iname '*.dll' -print0)
copy_dlls "$STAGE" "$STAGE/CoolWallet.exe" "${gui_runtime[@]}"

"$STAGE/bin/coolcoind.exe" --version
"$STAGE/bin/coolcoin-cli.exe" --version
"$STAGE/bin/minerd.exe" --version

echo "== Validating Windows binaries =="


for f in \
  "$STAGE/CoolWallet.exe" \
  "$STAGE/bin/coolcoind.exe" \
  "$STAGE/bin/coolcoin-cli.exe"
do
  file "$f"
  if file "$f" | grep -qi ELF; then
    echo "ERROR: $f is a Linux binary."
    exit 1
  fi
done

echo "== Packaging =="

cd "$DIST"
zip -r -9 CoolWallet-Windows-x86_64.zip CoolWallet-Windows-x86_64
sha256sum CoolWallet-Windows-x86_64.zip > SHA256SUMS-Windows.txt

echo
echo "Created:"
ls -lh CoolWallet-Windows-x86_64.zip SHA256SUMS-Windows.txt
