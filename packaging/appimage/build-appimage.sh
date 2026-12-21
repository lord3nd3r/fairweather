#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD_DIR="$ROOT_DIR/build"
VERSION="1.2.1"
ARCH="$(uname -m)"
APPDIR="$BUILD_DIR/AppDir"

if ! command -v linuxdeploy >/dev/null 2>&1; then
    echo "Error: linuxdeploy (and linuxdeploy-plugin-qt) are required to build an AppImage." >&2
    echo "Download from https://github.com/linuxdeploy/linuxdeploy/releases and https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases" >&2
    exit 1
fi

cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build "$BUILD_DIR"

rm -rf "$APPDIR"
DESTDIR="$APPDIR" cmake --install "$BUILD_DIR"
QT_QPA_PLATFORM=offscreen "$BUILD_DIR/fairweather" --export-icons "$APPDIR/usr/share/icons/hicolor"

export QMAKE="$(command -v qmake6 || command -v qmake)"
export OUTPUT="$ROOT_DIR/Fairweather-${VERSION}-${ARCH}.AppImage"

linuxdeploy --appdir "$APPDIR" \
    --desktop-file "$APPDIR/usr/share/applications/fairweather.desktop" \
    --icon-file "$APPDIR/usr/share/icons/hicolor/256x256/apps/fairweather.png" \
    --plugin qt \
    --output appimage

echo "Created AppImage: $OUTPUT"
