#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build"
VERSION="1.2.6"
ARCH="$(dpkg --print-architecture)"
PKG_NAME="fairweather"
STAGE_DIR="$BUILD_DIR/deb-stage"
OUT_DEB="$ROOT_DIR/${PKG_NAME}_${VERSION}_${ARCH}.deb"

if [[ ! -x "$BUILD_DIR/fairweather" ]]; then
    echo "Building fairweather first..."
    cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release
fi
cmake --build "$BUILD_DIR" --target fairweather

rm -rf "$STAGE_DIR"
mkdir -p "$STAGE_DIR/DEBIAN"          "$STAGE_DIR/usr/bin"          "$STAGE_DIR/usr/share/applications"          "$STAGE_DIR/usr/share/icons/hicolor/scalable/apps"          "$STAGE_DIR/usr/share/metainfo" \
         "$STAGE_DIR/usr/share/doc/${PKG_NAME}"

install -m 755 "$BUILD_DIR/fairweather" "$STAGE_DIR/usr/bin/fairweather"
install -m 644 "$ROOT_DIR/data/fairweather.desktop" "$STAGE_DIR/usr/share/applications/fairweather.desktop"
install -m 644 "$ROOT_DIR/data/fairweather.svg" "$STAGE_DIR/usr/share/icons/hicolor/scalable/apps/fairweather.svg"
install -m 644 "$ROOT_DIR/packaging/linux/io.github.fairweather.Fairweather.metainfo.xml" "$STAGE_DIR/usr/share/metainfo/io.github.fairweather.Fairweather.metainfo.xml"
install -m 644 "$ROOT_DIR/README.md" "$STAGE_DIR/usr/share/doc/${PKG_NAME}/README.md"
install -m 644 "$ROOT_DIR/LICENSE" "$STAGE_DIR/usr/share/doc/${PKG_NAME}/copyright"

QT_QPA_PLATFORM=offscreen "$BUILD_DIR/fairweather" --export-icons "$STAGE_DIR/usr/share/icons/hicolor"

INSTALLED_SIZE="$(du -sk "$STAGE_DIR/usr" | awk '{print $1}')"

cat > "$STAGE_DIR/DEBIAN/control" <<CTRL
Package: ${PKG_NAME}
Version: ${VERSION}
Section: utils
Priority: optional
Architecture: ${ARCH}
Installed-Size: ${INSTALLED_SIZE}
Depends: libqt6openglwidgets6t64 | libqt6openglwidgets6, libbz2-1.0, libqt6concurrent6t64 | libqt6concurrent6, libqt6core6t64 | libqt6core6, libqt6gui6t64 | libqt6gui6, libqt6widgets6t64 | libqt6widgets6, libqt6network6t64 | libqt6network6
Recommends: libnotify-bin
Maintainer: Kristopher Craig <lord3nd3r@gmail.com>
Description: Native Linux desktop weather client
 Fairweather is a native Qt6 desktop weather application featuring current
 conditions, up to 20 saved favorite locations viewable together, plain-language
 multi-day forecasts, an interactive zoomable weather map with IEM NEXRAD
 animated radar, GOES satellite tiles, and hurricane/tornado/ice storm trackers,
 US NWS severe weather alerts with desktop notifications, sun and moon astronomy,
 system tray temperature readout, and daily CSV weather observation logs.
CTRL

dpkg-deb --build --root-owner-group "$STAGE_DIR" "$OUT_DEB"
echo "Created package: $OUT_DEB"
