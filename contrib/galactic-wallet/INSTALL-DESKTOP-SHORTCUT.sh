#!/usr/bin/env bash
set -euo pipefail

APP="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
case "$APP" in
  *'"'*|*'%'*|*'\'*|*'$'*|*'`'*|*$'\n'*|*$'\r'*|*$'\t'*)
    echo "Move CoolWallet to a folder with a simpler path first." >&2
    exit 1 ;;
esac

test -x "$APP/START-COOLWALLET.sh"
test -r "$APP/icons/CoolCoin-Icon.png"

DESKTOP="$(xdg-user-dir DESKTOP 2>/dev/null || true)"
DESKTOP="${DESKTOP:-$HOME/Desktop}"
test -d "$DESKTOP" || mkdir -p -- "$DESKTOP"
SHORTCUT="$DESKTOP/CoolWallet-v27.3.3-RC4.desktop"

(
  set -o noclobber
  cat > "$SHORTCUT" <<EOF
[Desktop Entry]
Type=Application
Name=CoolWallet 27.3.3 RC4 - Galactic
Exec="$APP/START-COOLWALLET.sh"
Path=$APP
Icon=$APP/icons/CoolCoin-Icon.png
Terminal=true
Categories=Finance;
EOF
)
chmod +x "$SHORTCUT"
echo "Shortcut created: $SHORTCUT"
echo 'On Ubuntu, right-click the shortcut and choose "Allow Launching" if required.'
echo 'Keep this extracted package in its current location.'
