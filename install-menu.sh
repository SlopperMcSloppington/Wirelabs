#!/bin/sh
set -eu
cd "$(dirname "$0")"
base="${XDG_DATA_HOME:-$HOME/.local/share}"
mkdir -p "$base/applications" "$base/icons/hicolor/256x256/apps" "$HOME/.local/bin"
install -m755 wirelabs "$HOME/.local/bin/wirelabs"
install -m644 Wirelabs.png "$base/icons/hicolor/256x256/apps/wirelabs.png"
cat > "$base/applications/wirelabs.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Wirelabs
Exec="$HOME/.local/bin/wirelabs"
Icon=wirelabs
Terminal=false
Categories=Network;Chat;
DESKTOP
