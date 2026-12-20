#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_BIN="$ROOT_DIR/build/fairweather"

if [[ ! -x "$BUILD_BIN" ]]; then
    echo "Error: $BUILD_BIN not found. Build Fairweather first." >&2
    exit 1
fi

mkdir -p "$HOME/.local/share/applications" "$HOME/.local/share/icons/hicolor/scalable/apps"
QT_QPA_PLATFORM=offscreen "$BUILD_BIN" --export-icons "$HOME/.local/share/icons/hicolor"
install -m 644 "$ROOT_DIR/data/fairweather.svg" "$HOME/.local/share/icons/hicolor/scalable/apps/fairweather.svg"

sed "s|^Exec=fairweather|Exec=$BUILD_BIN|" "$ROOT_DIR/data/fairweather.desktop" > "$HOME/.local/share/applications/fairweather.desktop"
chmod 644 "$HOME/.local/share/applications/fairweather.desktop"

if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache -f -t "$HOME/.local/share/icons/hicolor" 2>/dev/null || true
fi
if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$HOME/.local/share/applications" 2>/dev/null || true
fi

echo "Installed Fairweather launcher and hicolor icons to ~/.local/share (no sudo required)."
