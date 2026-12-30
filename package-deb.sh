#!/bin/sh
set -eu
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
mkdir -p "$d/DEBIAN" "$d/usr/share/applications" "$d/usr/share/doc/wirelabs"
install -Dm755 "${1:-wirelabs}" "$d/usr/bin/wirelabs"
install -Dm644 Wirelabs.png "$d/usr/share/icons/hicolor/256x256/apps/wirelabs.png"
install -m644 README.md LICENSE *-LICENSE.txt THIRD-PARTY.txt "$d/usr/share/doc/wirelabs/"
cp LICENSE "$d/usr/share/doc/wirelabs/copyright"
cat > "$d/usr/share/applications/wirelabs.desktop" <<DESKTOP
[Desktop Entry]
Type=Application
Name=Wirelabs
Comment=Encrypted LAN messenger
Exec=/usr/bin/wirelabs
Icon=wirelabs
Terminal=false
Categories=Network;Chat;
DESKTOP
cat > "$d/DEBIAN/control" <<CONTROL
Package: wirelabs
Version: 0.2.2
Architecture: amd64
Section: net
Priority: optional
Maintainer: Wirelabs <wirelabs@localhost.invalid>
Depends: libc6 (>= 2.39), libstdc++6 (>= 14), libgcc-s1, libx11-6, libxext6, libxft2, libfontconfig1, libxrender1, libxinerama1, libxcursor1, libxfixes3
Description: Wirelabs encrypted LAN messenger (0.2.2)
 Direct chats and hosted groups for up to fifteen people.
CONTROL
chmod 755 "$d"
dpkg-deb --root-owner-group --build "$d" "${2:-wirelabs_0.2.2_amd64.deb}"
