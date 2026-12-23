#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
VERSION="1.2.4"
RPM_TOP="$ROOT_DIR/build/rpmbuild"

if ! command -v rpmbuild >/dev/null 2>&1; then
    echo "Error: rpmbuild is not installed." >&2
    exit 1
fi

rm -rf "$RPM_TOP"
mkdir -p "$RPM_TOP"/{BUILD,RPMS,SOURCES,SPECS,SRPMS}

STAGE_SRC="$RPM_TOP/SOURCES/fairweather-${VERSION}"
mkdir -p "$STAGE_SRC"
cp -a "$ROOT_DIR/CMakeLists.txt" "$ROOT_DIR/LICENSE" "$ROOT_DIR/README.md"       "$ROOT_DIR/src" "$ROOT_DIR/tests" "$ROOT_DIR/data" "$ROOT_DIR/packaging"       "$STAGE_SRC/"

cp "$ROOT_DIR/packaging/rpm/fairweather.spec" "$RPM_TOP/SPECS/fairweather.spec"

rpmbuild --define "_topdir $RPM_TOP" --nodeps -bb "$RPM_TOP/SPECS/fairweather.spec"

RPM_FILE="$(find "$RPM_TOP/RPMS" -name "fairweather-${VERSION}-*.rpm" | head -n 1)"
if [[ -z "$RPM_FILE" ]]; then
    echo "Error: RPM build completed but no .rpm file was found." >&2
    exit 1
fi

OUT_RPM="$ROOT_DIR/$(basename "$RPM_FILE")"
cp "$RPM_FILE" "$OUT_RPM"
echo "Created package: $OUT_RPM"
