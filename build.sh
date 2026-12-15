#!/usr/bin/env bash
# ===================================================================================
#  ASMBolt build + packaging for Linux and macOS   (Windows: see build.bat)
#
#    ./build.sh                 show the menu
#    ./build.sh <target>...     build the given targets
#
#  Linux targets                          macOS targets
#    appimage  single-file app, Qt inside   app   ASMBolt.app (Qt inside)
#    deb       .deb installer               dmg   .dmg disk image (drag to Applications)
#    tgz       .tar.gz (uses system Qt)     zip   .zip of the .app
#    all       everything above             all   everything above
#
#  Options
#    --clean         wipe the build folder first
#    --qt <dir>      Qt install to use, e.g. ~/Qt/6.12.1/gcc_64  (or  QT_PREFIX=...)
#    --universal     macOS: arm64 + x86_64 (needs a universal Qt, the official installer's is)
#    --jobs <n>      parallel compile jobs
#    --yes           never ask questions
#
#  Results land in dist/ together with SHA256SUMS-<os>.txt
# ===================================================================================
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
ROOT="$PWD"
OS="$(uname -s)"
ARCH="$(uname -m)"
DIST="$ROOT/dist"
VERSION="$(sed -n 's/^project(ASMBolt VERSION \([0-9][0-9.]*\).*/\1/p' CMakeLists.txt | head -1)"
[ -n "$VERSION" ] || { echo "Could not read the version from CMakeLists.txt"; exit 1; }

CLEAN=0; UNIVERSAL=0; YES=0
QT_PREFIX="${QT_PREFIX:-}"
JOBS="$( (nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4) )"
TARGETS=()

say()  { printf '\033[1;36m%s\033[0m\n' "$*"; }
ok()   { printf '\033[1;32m%s\033[0m\n' "$*"; }
warn() { printf '\033[1;33m%s\033[0m\n' "$*"; }
die()  { printf '\033[1;31m[!] %s\033[0m\n' "$*" >&2; exit 1; }

usage() { sed -n '2,24p' "$0" | sed 's/^# \{0,1\}//'; }

while [ $# -gt 0 ]; do
    case "$1" in
        -h|--help) usage; exit 0 ;;
        --clean) CLEAN=1 ;;
        --universal) UNIVERSAL=1 ;;
        --yes|-y) YES=1 ;;
        --qt) shift; QT_PREFIX="${1:-}" ;;
        --jobs) shift; JOBS="${1:-4}" ;;
        appimage|deb|tgz|app|dmg|zip|all) TARGETS+=("$1") ;;
        *) die "Unknown argument: $1  (try --help)" ;;
    esac
    shift
done

# ---- menu when nothing was asked for ----------------------------------------------------
if [ ${#TARGETS[@]} -eq 0 ]; then
    echo; echo "  ==== ASMBolt $VERSION  ($OS $ARCH) ===="; echo
    if [ "$OS" = Darwin ]; then
        echo "  1) .app bundle      2) .dmg disk image      3) .zip      4) all      q) quit"
        read -rp "  Choose: " c
        case "$c" in 1) TARGETS=(app);; 2) TARGETS=(dmg);; 3) TARGETS=(zip);; 4) TARGETS=(all);; *) exit 0;; esac
    else
        echo "  1) AppImage (single file)     2) .deb installer     3) .tar.gz     4) all     q) quit"
        read -rp "  Choose: " c
        case "$c" in 1) TARGETS=(appimage);; 2) TARGETS=(deb);; 3) TARGETS=(tgz);; 4) TARGETS=(all);; *) exit 0;; esac
    fi
fi

# ---- tools ----------------------------------------------------------------------------------
command -v cmake >/dev/null || die "CMake is missing.  Linux: sudo apt install cmake   macOS: brew install cmake"
GEN=(); command -v ninja >/dev/null && GEN=(-G Ninja)

if [ -z "$QT_PREFIX" ] && [ "$OS" = Darwin ] && command -v brew >/dev/null; then
    for f in qt qt@6; do p="$(brew --prefix "$f" 2>/dev/null || true)"; [ -n "$p" ] && [ -d "$p/lib/cmake/Qt6" ] && { QT_PREFIX="$p"; break; }; done
fi
CMAKE_QT=(); [ -n "$QT_PREFIX" ] && CMAKE_QT=(-DCMAKE_PREFIX_PATH="$QT_PREFIX")

if [ "$OS" = Darwin ]; then BUILD="$ROOT/build-mac"; else BUILD="$ROOT/build-linux"; fi
[ "$CLEAN" = 1 ] && rm -rf "$BUILD"
mkdir -p "$DIST"

# ---- fonts: the app loads fonts/ beside the program; fetch Lilex when none are there ------------
ensure_fonts() {
    if find "$ROOT/fonts" \( -name '*.ttf' -o -name '*.otf' \) 2>/dev/null | grep -q .; then return; fi
    warn "No fonts in fonts/ - the editor would fall back to a system font."
    if [ "$YES" = 0 ]; then read -rp "  Download Lilex (open-source coding font, ~5 MB)? [Y/n] " a; [ "${a:-Y}" = n ] || [ "${a:-Y}" = N ] && return; fi
    command -v curl >/dev/null && command -v unzip >/dev/null || { warn "curl/unzip missing, skipping fonts."; return; }
    tmp="$(mktemp -d)"
    if curl -fsSL -o "$tmp/Lilex.zip" https://github.com/mishamyrt/Lilex/releases/download/2.630/Lilex.zip \
       && unzip -q "$tmp/Lilex.zip" -d "$tmp/x"; then
        find "$tmp/x" -name '*.ttf' ! -name '*\[*' -exec cp {} "$ROOT/fonts/" \;
        ok "Lilex installed into fonts/"
    else
        warn "Could not download Lilex, continuing without it."
    fi
    rm -rf "$tmp"
}

compile() {
    say "[1/3] Configuring..."
    local extra=()
    if [ "$OS" = Darwin ] && [ "$UNIVERSAL" = 1 ]; then extra+=(-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"); fi
    cmake -S . -B "$BUILD" "${GEN[@]}" -DCMAKE_BUILD_TYPE=Release "${CMAKE_QT[@]}" "${extra[@]}" >"$BUILD.configure.log" 2>&1 \
        || { cat "$BUILD.configure.log"; die "Configure failed. Qt 6 Widgets dev files are required.
   Ubuntu/Debian: sudo apt install qt6-base-dev build-essential cmake ninja-build
   Fedora:        sudo dnf install qt6-qtbase-devel gcc-c++ cmake ninja-build
   macOS:         brew install qt cmake ninja     (or pass --qt ~/Qt/6.x.y/macos)"; }
    rm -f "$BUILD.configure.log"
    say "[2/3] Compiling..."
    cmake --build "$BUILD" --parallel "$JOBS"
}

checksums() {
    ( cd "$DIST" && files=$(ls -1 | grep -E '\.(AppImage|deb|tar\.gz|dmg|zip)$' || true)
      [ -z "$files" ] && return
      if command -v sha256sum >/dev/null; then sha256sum $files; else shasum -a 256 $files; fi > "SHA256SUMS-$(echo "$OS" | tr 'A-Z' 'a-z').txt" )
}

# ---- Linux packages -------------------------------------------------------------------------------------
pack_tgz() {
    say "[3/3] .tar.gz"
    local name="ASMBolt-$VERSION-linux-$ARCH" stage="$DIST/ASMBolt-$VERSION-linux-$ARCH"
    rm -rf "$stage"; cmake --install "$BUILD" --prefix "$stage" >/dev/null
    cat > "$stage/INSTALL.txt" <<TXT
ASMBolt $VERSION - run  ./bin/asmbolt
This archive uses the Qt 6 of your system:
  Ubuntu/Debian: sudo apt install libqt6widgets6
  Fedora:        sudo dnf install qt6-qtbase-gui
For a build that carries its own Qt, use the AppImage.
Assemblers (NASM, binutils, gcc) are found automatically; ASMBolt can install missing ones for you.
TXT
    tar -C "$DIST" -czf "$DIST/$name.tar.gz" "$name"; rm -rf "$stage"
    ok "  $DIST/$name.tar.gz"
}

pack_deb() {
    say "[3/3] .deb"
    command -v dpkg-deb >/dev/null || die "dpkg-deb not found (this target is for Debian/Ubuntu systems)."
    rm -rf "$BUILD/_CPack_Packages" "$BUILD"/*.deb
    ( cd "$BUILD" && cpack -G DEB >/dev/null ) || die "cpack failed"
    cp "$BUILD"/*.deb "$DIST/"
    ok "  $(ls "$DIST"/*.deb | tail -1)"
}

pack_appimage() {
    say "[3/3] AppImage"
    [ "$ARCH" = x86_64 ] || [ "$ARCH" = aarch64 ] || die "AppImage tooling supports x86_64 and aarch64 only."
    BUILD="$BUILD" DIST="$DIST" VERSION="$VERSION" ARCH="$ARCH" QT_PREFIX="$QT_PREFIX" "$ROOT/scripts/make-appimage.sh"
}

# ---- macOS packages ------------------------------------------------------------------------------------------
find_macdeployqt() {
    if [ -n "$QT_PREFIX" ] && [ -x "$QT_PREFIX/bin/macdeployqt" ]; then echo "$QT_PREFIX/bin/macdeployqt"; return; fi
    command -v macdeployqt || die "macdeployqt not found. Install Qt (brew install qt) or pass --qt <Qt dir>."
}

mac_bundle() {
    local app="$BUILD/ASMBolt.app"
    [ -d "$app" ] || die "$app was not produced."
    say "[3/3] Bundling Qt into the app..."
    "$(find_macdeployqt)" "$app" >/dev/null
    # Apple Silicon refuses unsigned code; an ad-hoc signature is free and enough to run locally.
    codesign --force --deep --sign - "$app" || warn "codesign failed - the app may be reported as damaged."
}
pack_app() { mac_bundle; rm -rf "$DIST/ASMBolt.app"; cp -R "$BUILD/ASMBolt.app" "$DIST/"; ok "  $DIST/ASMBolt.app"; }
pack_zip() { [ -d "$BUILD/ASMBolt.app" ] && [ -f "$BUILD/.bundled" ] || mac_bundle; touch "$BUILD/.bundled"
             ditto -c -k --sequesterRsrc --keepParent "$BUILD/ASMBolt.app" "$DIST/ASMBolt-$VERSION-macos.zip"; ok "  $DIST/ASMBolt-$VERSION-macos.zip"; }
pack_dmg() { [ -f "$BUILD/.bundled" ] || mac_bundle; touch "$BUILD/.bundled"
             local st; st="$(mktemp -d)"; cp -R "$BUILD/ASMBolt.app" "$st/"; ln -s /Applications "$st/Applications"
             rm -f "$DIST/ASMBolt-$VERSION-macos.dmg"
             hdiutil create -volname "ASMBolt $VERSION" -srcfolder "$st" -ov -format UDZO "$DIST/ASMBolt-$VERSION-macos.dmg" >/dev/null
             rm -rf "$st"; ok "  $DIST/ASMBolt-$VERSION-macos.dmg"; }

# ---- go ------------------------------------------------------------------------------------------------------------
if [ "${TARGETS[0]}" = all ]; then
    if [ "$OS" = Darwin ]; then TARGETS=(dmg zip app); else TARGETS=(appimage deb tgz); fi
fi
for t in "${TARGETS[@]}"; do
    case "$OS:$t" in
        Linux:appimage|Linux:deb|Linux:tgz|Darwin:app|Darwin:dmg|Darwin:zip) ;;
        *) die "Target '$t' is not available on $OS." ;;
    esac
done

ensure_fonts
rm -f "$BUILD/.bundled"
compile
for t in "${TARGETS[@]}"; do "pack_$t"; done
checksums
echo; ok "DONE - results in $DIST"; ls -1 "$DIST" | grep -E '\.(AppImage|deb|tar\.gz|dmg|zip)$|^ASMBolt\.app$' | sed 's/^/   /'
