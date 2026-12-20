#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
VERSION="1.0.0"
OUT_TAR="$ROOT_DIR/fairweather-${VERSION}-src.tar.gz"

cd "$ROOT_DIR"
git archive --format=tar.gz --prefix="fairweather-${VERSION}/" -o "$OUT_TAR" HEAD
echo "Created source tarball: $OUT_TAR"
