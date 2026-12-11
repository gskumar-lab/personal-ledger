#!/usr/bin/env bash
set -euo pipefail

# Helper to build a Debian package (.deb) directly
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PKG_VER="0.5.1"
ARCH=$(dpkg --print-architecture 2>/dev/null || uname -m)
if [ "$ARCH" = "x86_64" ]; then ARCH="amd64"; fi

TARGET_DIR="$ROOT_DIR/build/debian/ledger-app_${PKG_VER}_${ARCH}"
rm -rf "$TARGET_DIR"
mkdir -p "$TARGET_DIR/DEBIAN"
mkdir -p "$TARGET_DIR/usr/bin"
mkdir -p "$TARGET_DIR/usr/share/applications"
mkdir -p "$TARGET_DIR/usr/share/icons/hicolor/scalable/apps"
mkdir -p "$TARGET_DIR/usr/share/doc/ledger-app"

# Ensure binary is built
"$ROOT_DIR/bin/build"

# Copy files
install -m755 "$ROOT_DIR/build/ledger-app" "$TARGET_DIR/usr/bin/ledger-app"
install -m644 "$ROOT_DIR/pkgbuild/ledger-app.desktop" "$TARGET_DIR/usr/share/applications/ledger-app.desktop"
install -m644 "$ROOT_DIR/pkgbuild/ledger-app.svg" "$TARGET_DIR/usr/share/icons/hicolor/scalable/apps/ledger-app.svg"
install -m644 "$ROOT_DIR/LICENSE" "$TARGET_DIR/usr/share/doc/ledger-app/copyright"

# Write control file
cat <<EOF > "$TARGET_DIR/DEBIAN/control"
Package: ledger-app
Version: ${PKG_VER}
Section: utils
Priority: optional
Architecture: ${ARCH}
Maintainer: SanthoshKumar G <gskumar25792@gmail.com>
Depends: libc6, libqt6core6t64 | libqt6core6, libqt6gui6t64 | libqt6gui6, libqt6dbus6t64 | libqt6dbus6, libqt6quick6, libqt6quickcontrols2-6, qml6-module-qtquick, qml6-module-qtquick-window, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-templates, qml6-module-qtqml-models, qml6-module-qtqml-workerscript
Recommends: git, xdg-desktop-portal
Description: Keyboard-driven desktop Khata and personal ledger app
 Track who owes you and who you owe with You Gave / You Got entries,
 passbook running balances, reminders, WhatsApp drafts, CSV/PDF export,
 and Git cloud sync.
EOF

dpkg-deb --build --root-owner-group "$TARGET_DIR" "$ROOT_DIR/build/ledger-app_${PKG_VER}_${ARCH}.deb"
echo "Generated: $ROOT_DIR/build/ledger-app_${PKG_VER}_${ARCH}.deb"
