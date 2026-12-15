#!/usr/bin/env bash
# ===================================================================================
#  ASMBolt build + packaging for Linux and macOS   (Windows: see build.bat)
#
#    ./build.sh                 build everything for this OS
#    ./build.sh <target>...     build the given targets
#
#  With no arguments:  Linux builds everything (AppImage + .deb + .tar.gz), macOS builds dmg + zip + app.
#  Missing build tools (compiler, CMake, Qt 6 dev files, ...) are installed for you on Debian/Ubuntu/Kali,
#  Fedora, Arch and openSUSE. Just run:   ./build.sh      (it asks for sudo only when it must install)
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
#    --yes           never ask questions (installs dependencies, creates swap if memory is tight)
#    --menu          show the interactive target menu instead of building everything
#    --no-deps       do not install anything, only check
#    --deps-only     install/check the build dependencies, then stop
#    --no-swap       never offer to create a swap file on low-memory machines
#    --no-test       skip the headless start-up check of the finished binary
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

CLEAN=0; UNIVERSAL=0; YES=0; MENU=0; NODEPS=0; DEPSONLY=0; NOSWAP=0; NOTEST=0; JOBS_SET=0
QT_PREFIX="${QT_PREFIX:-}"
JOBS="$( (nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4) )"
TARGETS=()

say()  { printf '\033[1;36m%s\033[0m\n' "$*"; }
ok()   { printf '\033[1;32m%s\033[0m\n' "$*"; }
warn() { printf '\033[1;33m%s\033[0m\n' "$*"; }
die()  { printf '\033[1;31m[!] %s\033[0m\n' "$*" >&2; exit 1; }

usage() { sed -n '2,31p' "$0" | sed 's/^# \{0,1\}//'; }

while [ $# -gt 0 ]; do
    case "$1" in
        -h|--help) usage; exit 0 ;;
        --clean) CLEAN=1 ;;
        --universal) UNIVERSAL=1 ;;
        --yes|-y) YES=1 ;;
        --qt) shift; QT_PREFIX="${1:-}" ;;
        --jobs) shift; JOBS="${1:-4}"; JOBS_SET=1 ;;
        --menu) MENU=1 ;;
        --no-deps) NODEPS=1 ;;
        --deps-only) DEPSONLY=1 ;;
        --no-swap) NOSWAP=1 ;;
        --no-test) NOTEST=1 ;;
        appimage|deb|tgz|app|dmg|zip|all) TARGETS+=("$1") ;;
        *) die "Unknown argument: $1  (try --help)" ;;
    esac
    shift
done

# ---- menu only when asked for; otherwise build everything --------------------------------------
if [ ${#TARGETS[@]} -eq 0 ] && [ "$MENU" = 0 ] && [ "$DEPSONLY" = 0 ]; then TARGETS=(all); fi
if [ ${#TARGETS[@]} -eq 0 ] && [ "$DEPSONLY" = 0 ]; then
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

# ---- small helpers ------------------------------------------------------------------------------------
IS_TTY=0; [ -t 0 ] && IS_TTY=1
ask() {  # ask "question" -> 0 for yes. Default yes; with --yes or without a terminal it never waits.
    [ "$YES" = 1 ] && return 0
    [ "$IS_TTY" = 1 ] || return 0
    local a; read -rp "  $1 [Y/n] " a; case "${a:-Y}" in n|N) return 1 ;; *) return 0 ;; esac
}
have() { command -v "$1" >/dev/null 2>&1; }

SUDO=""
if [ "$(id -u)" -ne 0 ]; then have sudo && SUDO="sudo"; fi
as_root() {  # run a command with root rights, or explain what is missing
    if [ "$(id -u)" -eq 0 ]; then "$@"; elif [ -n "$SUDO" ]; then $SUDO "$@"
    else die "Need root rights for:  $*   (run this script with sudo, or install sudo)"; fi
}

# ---- Linux: install whatever is missing ------------------------------------------------------------------
PM=""
detect_pm() {
    if have apt-get; then PM=apt; elif have dnf; then PM=dnf; elif have pacman; then PM=pacman
    elif have zypper; then PM=zypper; else PM=""; fi
}
pkg_installed() {
    case "$PM" in
        apt)    dpkg -s "$1" >/dev/null 2>&1 ;;
        dnf|zypper) rpm -q "$1" >/dev/null 2>&1 ;;
        pacman) pacman -Qi "$1" >/dev/null 2>&1 ;;
    esac
}
pkg_exists() {
    case "$PM" in
        apt)    [ -n "$(apt-cache policy "$1" 2>/dev/null | sed -n 's/^ *Candidate: *//p' | grep -v '(none)')" ] ;;
        *)      return 0 ;;
    esac
}
pkg_install() {
    case "$PM" in
        apt)
            export DEBIAN_FRONTEND=noninteractive
            as_root apt-get update -qq || warn "apt-get update reported problems, continuing."
            if ! as_root apt-get install -y --no-install-recommends "$@"; then
                warn "apt could not install everything. Trying to repair the package state first..."
                as_root dpkg --configure -a || true
                as_root apt-get install -f -y || true
                as_root apt-get install -y --no-install-recommends "$@" \
                    || die "Package install failed. On Kali/Debian-rolling this usually means the system is half-updated:
   sudo apt update && sudo apt full-upgrade     then run ./build.sh again."
            fi ;;
        dnf)    as_root dnf install -y "$@" ;;
        pacman) as_root pacman -S --needed --noconfirm "$@" ;;
        zypper) as_root zypper --non-interactive install "$@" ;;
    esac
}

linux_package_list() {
    case "$PM" in
        apt)    echo build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools qmake6-bin \
                     libgl1-mesa-dev libxkbcommon-dev dpkg-dev curl unzip file desktop-file-utils ca-certificates ;;
        dnf)    echo gcc-c++ make cmake ninja-build qt6-qtbase-devel qt6-qtbase-private-devel mesa-libGL-devel \
                     libxkbcommon-devel rpm-build curl unzip file desktop-file-utils ;;
        pacman) echo base-devel cmake ninja qt6-base curl unzip file desktop-file-utils ;;
        zypper) echo gcc-c++ make cmake ninja qt6-base-devel qt6-base-private-devel Mesa-libGL-devel \
                     libxkbcommon-devel rpm-build curl unzip file desktop-file-utils ;;
    esac
}

version_ge() { [ "$(printf '%s\n%s\n' "$2" "$1" | sort -V | head -1)" = "$2" ]; }   # version_ge have need

ensure_linux_deps() {
    [ "$NODEPS" = 1 ] && return
    detect_pm
    [ -n "$PM" ] || { warn "No supported package manager (apt/dnf/pacman/zypper) found - skipping dependency install."; return; }
    local missing=() p
    for p in $(linux_package_list); do
        pkg_exists "$p" || continue
        pkg_installed "$p" || missing+=("$p")
    done
    if [ ${#missing[@]} -gt 0 ]; then
        say "Installing build dependencies (${#missing[@]}): ${missing[*]}"
        ask "Install them now?" || die "Cannot continue without: ${missing[*]}"
        pkg_install "${missing[@]}"
        ok "Dependencies installed."
    else
        ok "Build dependencies already present."
    fi
}

# Qt's qmake lives in odd places (Debian: /usr/lib/qt6/bin or /usr/lib/<arch>/qt6/bin) and the /usr/bin/qmake6
# link can be dangling. We never depend on that link: find the real binary and hand it to the AppImage step.
qmake_is_qt6() { [ -x "$1" ] && "$1" -query QT_VERSION 2>/dev/null | grep -q '^6\.'; }
find_qmake() {
    local c
    if [ -n "$QT_PREFIX" ]; then
        for c in "$QT_PREFIX/bin/qmake6" "$QT_PREFIX/bin/qmake"; do qmake_is_qt6 "$c" && { echo "$c"; return 0; }; done
    fi
    for c in "$(command -v qmake6 2>/dev/null || true)" "$(command -v qmake 2>/dev/null || true)" \
             /usr/lib/qt6/bin/qmake6 /usr/lib/qt6/bin/qmake /usr/lib/*/qt6/bin/qmake6 /usr/lib/*/qt6/bin/qmake \
             /usr/lib64/qt6/bin/qmake6 /usr/lib64/qt6/bin/qmake /usr/lib/qt/bin/qmake6 /usr/lib/qt/bin/qmake; do
        [ -n "$c" ] && qmake_is_qt6 "$c" && { echo "$c"; return 0; }
    done
    # last resort: look for any executable called qmake/qmake6 on the system
    while IFS= read -r c; do qmake_is_qt6 "$c" && { echo "$c"; return 0; }; done < <(
        find /usr /opt "$HOME" -xdev -maxdepth 7 -type f \( -name qmake -o -name qmake6 \) -perm -u+x 2>/dev/null | head -20)
    return 1
}

QMAKE_BIN=""
locate_qmake() {
    QMAKE_BIN="$(find_qmake || true)"
    if [ -z "$QMAKE_BIN" ] && [ "$OS" = Linux ] && [ "$PM" = apt ] && [ "$NODEPS" = 0 ]; then
        warn "qmake6 not found - reinstalling its package (the /usr/bin/qmake6 link may be dangling)..."
        pkg_install --reinstall qmake6-bin qt6-base-dev-tools >/dev/null 2>&1 || true
        QMAKE_BIN="$(find_qmake || true)"
    fi
    if [ -z "$QMAKE_BIN" ] && [ "$PM" = apt ]; then
        warn "No working qmake found. What the package installed (send me this if the AppImage gets skipped):"
        dpkg -L qmake6-bin 2>/dev/null | grep -E '/bin/' | sed 's/^/     /' || true
        ls -la /usr/bin/qmake6 2>/dev/null | sed 's/^/     /' || true
    fi
    if [ -n "$QMAKE_BIN" ]; then
        say "Qt: $("$QMAKE_BIN" -query QT_VERSION) via $QMAKE_BIN"
        # repair a dangling /usr/bin/qmake6 so that plain 'qmake6' works in your shell too
        if [ -L /usr/bin/qmake6 ] && [ ! -e /usr/bin/qmake6 ] && { [ "$(id -u)" -eq 0 ] || [ -n "$SUDO" ]; }; then
            as_root ln -sf "$QMAKE_BIN" /usr/bin/qmake6 && ok "Repaired the broken /usr/bin/qmake6 link."
        fi
    fi
}

# Low-memory machines (small VMs): pick a safe number of compile jobs, offer a swap file.
mem_kb()  { awk '/^MemAvailable:/ {print $2}' /proc/meminfo 2>/dev/null || echo 4000000; }
swap_kb() { awk '/^SwapFree:/ {print $2}' /proc/meminfo 2>/dev/null || echo 0; }
tune_for_memory() {
    [ "$OS" = Linux ] || return 0
    local total=$(( $(mem_kb) + $(swap_kb) ))                 # KB we can actually use
    if [ "$total" -lt 3000000 ] && [ "$NOSWAP" = 0 ] && [ ! -e /swapfile-asmbolt ] && have swapon \
       && { [ "$(id -u)" -eq 0 ] || [ -n "$SUDO" ]; }; then
        warn "Only $(( total / 1024 )) MB of memory is free. Compiling Qt code can run out of it."
        if ask "Create a temporary 2 GB swap file (/swapfile-asmbolt) to be safe?"; then
            if as_root sh -c 'fallocate -l 2G /swapfile-asmbolt 2>/dev/null || dd if=/dev/zero of=/swapfile-asmbolt bs=1M count=2048 status=none
                              chmod 600 /swapfile-asmbolt && mkswap /swapfile-asmbolt >/dev/null && swapon /swapfile-asmbolt'; then
                ok "Swap enabled. Remove later with:  sudo swapoff /swapfile-asmbolt && sudo rm /swapfile-asmbolt"
                total=$(( $(mem_kb) + $(swap_kb) ))
            else warn "Could not create swap, continuing without it."; as_root rm -f /swapfile-asmbolt 2>/dev/null || true; fi
        fi
    fi
    if [ "$JOBS_SET" = 0 ]; then
        local by_mem=$(( total / 1200000 ))
        if [ "$by_mem" -lt 1 ]; then by_mem=1; fi
        if [ "$JOBS" -gt "$by_mem" ]; then JOBS="$by_mem"; fi
    fi
    return 0
}

# ---- run the dependency step ---------------------------------------------------------------------------------
if [ "$OS" = Linux ]; then
    ensure_linux_deps
    locate_qmake
fi
have cmake || die "CMake is missing.  Linux: sudo apt install cmake   macOS: brew install cmake"
CMAKE_VER="$(cmake --version | sed -n '1s/[^0-9]*\([0-9][0-9.]*\).*/\1/p')"
version_ge "$CMAKE_VER" 3.21 || die "CMake $CMAKE_VER is too old, ASMBolt needs 3.21 or newer.
   pip install --user cmake     (or use the Kitware apt repository / the Qt installer's CMake)"
have g++ || have clang++ || [ "$OS" = Darwin ] || die "No C++ compiler found (install build-essential / gcc-c++)."
[ "$DEPSONLY" = 1 ] && { ok "Dependencies are ready (CMake $CMAKE_VER, ${QMAKE_BIN:+Qt found})."; exit 0; }
tune_for_memory
GEN=(); have ninja && GEN=(-G Ninja)

if [ -z "$QT_PREFIX" ] && [ "$OS" = Darwin ] && have brew; then
    for f in qt qt@6; do p="$(brew --prefix "$f" 2>/dev/null || true)"; [ -n "$p" ] && [ -d "$p/lib/cmake/Qt6" ] && { QT_PREFIX="$p"; break; }; done
fi
CMAKE_QT=(); [ -n "$QT_PREFIX" ] && CMAKE_QT=(-DCMAKE_PREFIX_PATH="$QT_PREFIX")

if [ "$OS" = Darwin ]; then BUILD="$ROOT/build-mac"; else BUILD="$ROOT/build-linux"; fi
[ "$CLEAN" = 1 ] && rm -rf "$BUILD"
mkdir -p "$DIST"

# A zip made on another machine can carry timestamps in the future, which makes Ninja re-run CMake forever.
cmake -DROOT="$ROOT" -P "$ROOT/scripts/fix-timestamps.cmake" 2>/dev/null || true

# ---- fonts: the app loads fonts/ beside the program; fetch Lilex when none are there ------------
ensure_fonts() {
    mkdir -p "$ROOT/fonts"
    if find "$ROOT/fonts" \( -name '*.ttf' -o -name '*.otf' \) 2>/dev/null | grep -q .; then return 0; fi
    warn "No fonts in fonts/ - the editor would fall back to a system font."
    ask "Download Lilex (open-source coding font, ~5 MB)?" || return 0
    have curl && have unzip || { warn "curl/unzip missing, skipping fonts."; return 0; }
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
    BUILD="$BUILD" DIST="$DIST" VERSION="$VERSION" ARCH="$ARCH" QT_PREFIX="$QT_PREFIX" QMAKE="$QMAKE_BIN" bash "$ROOT/scripts/make-appimage.sh"
    smoke "AppImage" "$DIST/ASMBolt-$VERSION-$ARCH.AppImage"
}

# ---- start-up check: launch the finished program headless and make sure a window renders -----------------
smoke() {  # smoke <label> <command...>
    [ "$NOTEST" = 1 ] && return 0
    local label="$1"; shift
    local t; t="$(mktemp -d)"
    if HOME="$t" XDG_RUNTIME_DIR="$t" QT_QPA_PLATFORM=offscreen APPIMAGE_EXTRACT_AND_RUN=1 timeout 60 "$@" --screenshot "$t/shot.png" >"$t/log" 2>&1 \
       && [ -s "$t/shot.png" ]; then
        ok "  start-up check passed: $label"
    else
        warn "  start-up check FAILED: $label"; tail -5 "$t/log" | sed 's/^/     /'
        warn "  (the build exists, but it did not open a window headless - send me the lines above)"
    fi
    rm -rf "$t"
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
WANT_ALL=0
if [ "${TARGETS[0]}" = all ]; then
    WANT_ALL=1
    if [ "$OS" = Darwin ]; then TARGETS=(dmg zip app); else TARGETS=(appimage deb tgz); fi
fi
for t in "${TARGETS[@]}"; do
    case "$OS:$t" in
        Linux:appimage|Linux:deb|Linux:tgz|Darwin:app|Darwin:dmg|Darwin:zip) ;;
        *) die "Target '$t' is not available on $OS." ;;
    esac
done
if [ "$OS" = Linux ]; then      # drop what this machine cannot make (when building "all"), otherwise explain
    keep=()
    for t in "${TARGETS[@]}"; do
        case "$t" in
            appimage) if [ -z "$QMAKE_BIN" ] || { [ "$ARCH" != x86_64 ] && [ "$ARCH" != aarch64 ]; }; then
                          [ "$WANT_ALL" = 1 ] && { warn "Skipping AppImage: no working qmake (or unsupported CPU)."; continue; }
                          die "AppImage needs qmake (Qt 6). Run:  sudo apt install qmake6-bin qt6-base-dev-tools   or pass --qt <dir>"; fi ;;
            deb)      if ! have dpkg-deb; then
                          [ "$WANT_ALL" = 1 ] && { warn "Skipping .deb: this is not a Debian-family system."; continue; }
                          die ".deb can only be built on Debian/Ubuntu/Kali."; fi ;;
        esac
        keep+=("$t")
    done
    TARGETS=("${keep[@]}")
fi

ensure_fonts
rm -f "$BUILD/.bundled"
compile
[ "$OS" = Linux ] && smoke "build tree" "$BUILD/ASMBolt"
for t in "${TARGETS[@]}"; do "pack_$t"; done
checksums

echo; ok "DONE - results in $DIST"
ls -1 "$DIST" | grep -E '\.(AppImage|deb|tar\.gz|dmg|zip)$|^ASMBolt\.app$' | sed 's/^/   /'
if [ "$OS" = Linux ]; then
    echo
    echo "  Run it:"
    ls "$DIST"/*.AppImage >/dev/null 2>&1 && echo "    AppImage : chmod +x dist/*.AppImage && ./dist/ASMBolt-*.AppImage      (no FUSE? add  --appimage-extract-and-run)"
    ls "$DIST"/*.deb      >/dev/null 2>&1 && echo "    .deb     : sudo apt install ./dist/*.deb   then run  asmbolt"
    ls "$DIST"/*.tar.gz   >/dev/null 2>&1 && echo "    .tar.gz  : tar xzf dist/*.tar.gz && ./ASMBolt-*/bin/asmbolt"
    echo "    straight from the build folder:  $BUILD/ASMBolt"
fi