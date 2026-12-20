#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD_DIR="$ROOT_DIR/build-macos"
VERSION="1.0.1"
ARCH="$(uname -m)"

cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$BUILD_DIR"
QT_QPA_PLATFORM=offscreen ctest --test-dir "$BUILD_DIR" --output-on-failure

APP_BUNDLE="$BUILD_DIR/Fairweather.app"
if [[ ! -d "$APP_BUNDLE" ]]; then
    echo "Error: $APP_BUNDLE not found." >&2
    exit 1
fi

macdeployqt "$APP_BUNDLE" -always-overwrite

DMG_STAGE="$BUILD_DIR/dmg-stage"
rm -rf "$DMG_STAGE"
mkdir -p "$DMG_STAGE"
cp -R "$APP_BUNDLE" "$DMG_STAGE/"
ln -s /Applications "$DMG_STAGE/Applications"

OUT_DMG="$ROOT_DIR/Fairweather-${VERSION}-macos-${ARCH}.dmg"
rm -f "$OUT_DMG"
hdiutil create -volname "Fairweather ${VERSION}" -srcfolder "$DMG_STAGE" -ov -format UDZO "$OUT_DMG"
echo "Created macOS disk image: $OUT_DMG"
