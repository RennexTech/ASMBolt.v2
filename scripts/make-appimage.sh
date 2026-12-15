#!/usr/bin/env bash
# Builds ASMBolt-<version>-<arch>.AppImage from an already compiled build tree.
# Called by build.sh (env: BUILD DIST VERSION ARCH QT_PREFIX). Downloads linuxdeploy, its Qt plugin and
# appimagetool once into .cache/appimage-tools (all from their official GitHub releases).
set -euo pipefail
: "${BUILD:?}" "${DIST:?}" "${VERSION:?}" "${ARCH:?}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOOLS="$ROOT/.cache/appimage-tools"
APPDIR="$BUILD/AppDir"
mkdir -p "$TOOLS"

fetch() {  # fetch <url> <file>
    [ -x "$2" ] && return 0
    echo "  downloading $(basename "$2") ..."
    curl -fsSL --retry 3 -o "$2.part" "$1" && mv "$2.part" "$2" && chmod +x "$2" \
        || { rm -f "$2.part"; echo "[!] download failed: $1" >&2; return 1; }
}
GH=https://github.com
fetch "$GH/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-$ARCH.AppImage"                      "$TOOLS/linuxdeploy-$ARCH.AppImage"
fetch "$GH/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-$ARCH.AppImage"  "$TOOLS/linuxdeploy-plugin-qt-$ARCH.AppImage"
fetch "$GH/AppImage/appimagetool/releases/download/continuous/appimagetool-$ARCH.AppImage"                       "$TOOLS/appimagetool-$ARCH.AppImage"

# Work without FUSE (containers, CI, some desktops).
export APPIMAGE_EXTRACT_AND_RUN=1
export PATH="$TOOLS:$PATH"
if [ -n "${QMAKE:-}" ] && [ -x "$QMAKE" ]; then export QMAKE                      # build.sh already found a working one
elif [ -n "${QT_PREFIX:-}" ] && [ -x "$QT_PREFIX/bin/qmake" ]; then export QMAKE="$QT_PREFIX/bin/qmake"
else export QMAKE="$(command -v qmake6 || command -v qmake || true)"; fi
[ -n "$QMAKE" ] || { echo "[!] qmake not found (needed by the Qt plugin). Install qt6-base-dev or pass --qt <Qt dir>." >&2; exit 1; }
export LD_LIBRARY_PATH="${QT_PREFIX:+$QT_PREFIX/lib:}${LD_LIBRARY_PATH:-}"

rm -rf "$APPDIR"
DESTDIR="$APPDIR" cmake --install "$BUILD" --prefix /usr >/dev/null

echo "  collecting Qt libraries and plugins ..."
"$TOOLS/linuxdeploy-$ARCH.AppImage" --appdir "$APPDIR" \
    --executable "$APPDIR/usr/lib/asmbolt/ASMBolt" \
    --desktop-file "$APPDIR/usr/share/applications/asmbolt.desktop" \
    --icon-file "$APPDIR/usr/share/icons/hicolor/256x256/apps/asmbolt.png" \
    --plugin qt >"$BUILD/linuxdeploy.log" 2>&1 || { tail -30 "$BUILD/linuxdeploy.log"; echo "[!] linuxdeploy failed" >&2; exit 1; }

# AppRun must start the real binary (it looks for fonts/ beside itself).
rm -f "$APPDIR/AppRun"
cat > "$APPDIR/AppRun" <<'RUN'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
export LD_LIBRARY_PATH="$HERE/usr/lib:${LD_LIBRARY_PATH:-}"
export QT_PLUGIN_PATH="$HERE/usr/plugins"
exec "$HERE/usr/lib/asmbolt/ASMBolt" "$@"
RUN
chmod +x "$APPDIR/AppRun"

OUT="$DIST/ASMBolt-$VERSION-$ARCH.AppImage"
rm -f "$OUT"
echo "  squashing into $(basename "$OUT") ..."
ARCH="$ARCH" "$TOOLS/appimagetool-$ARCH.AppImage" --no-appstream "$APPDIR" "$OUT" >"$BUILD/appimagetool.log" 2>&1 \
    || { tail -20 "$BUILD/appimagetool.log"; echo "[!] appimagetool failed" >&2; exit 1; }
chmod +x "$OUT"
echo "  $OUT"
