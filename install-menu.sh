#!/bin/sh
set -eu
cd "$(dirname "$0")"
base="${XDG_DATA_HOME:-$HOME/.local/share}"
mkdir -p "$base/applications" "$base/icons/hicolor/256x256/apps" "$HOME/.local/bin"
install -m755 wireline "$HOME/.local/bin/wireline"
install -m644 Wireline.png "$base/icons/hicolor/256x256/apps/wireline.png"
cat > "$base/applications/wireline.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Wireline
Exec="$HOME/.local/bin/wireline"
Icon=wireline
Terminal=false
Categories=Network;Chat;
DESKTOP
