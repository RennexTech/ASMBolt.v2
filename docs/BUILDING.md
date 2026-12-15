# Building ASMBolt

One project, three ways to ship it on Windows, plus Linux and macOS packages.
Everything lands in `dist/` together with a `SHA256SUMS-<os>.txt` file, ready to attach to a GitHub release.

| Platform | Form | Output |
|---|---|---|
| Windows | **1. Portable** - folder with `ASMBolt.exe`, Qt DLLs, `fonts\`, `examples\`, `tools\` | `ASMBolt-X.Y.Z-win64-portable.zip` (and `dist\ASMBolt\`) |
| Windows | **2. Single exe** - Qt, C++ runtime and Lilex fonts are inside; nothing to unpack or install | `ASMBolt-X.Y.Z-win64-single.exe` |
| Windows | **3. Installer** - wizard with install-folder choice, Start Menu / desktop shortcut, uninstaller | `ASMBolt-X.Y.Z-win64-setup.exe` |
| Linux | AppImage (single file, Qt inside) / `.deb` / `.tar.gz` | `ASMBolt-X.Y.Z-x86_64.AppImage`, `asmbolt_X.Y.Z_amd64.deb`, `ASMBolt-X.Y.Z-linux-x86_64.tar.gz` |
| macOS | `.dmg` / `.zip` / `.app` | `ASMBolt-X.Y.Z-macos.dmg`, `.zip` |

---

## Windows: `build.bat`

Double-click it for a menu, or from a terminal:

```
build.bat                 menu
build.bat portable        form 1
build.bat single          form 2
build.bat installer       form 3
build.bat all             all three
build.bat qt              build the static Qt that form 2 needs (one time)
build.bat debug           debug build of the portable folder
```

Options (combine freely): `clean` (wipe build folders), `nozip`, `nopause` (CI), `yes` (answer every question with Yes).

### What you need installed
Qt Maintenance Tool components: **Qt 6.x > MinGW 64-bit**, **Developer and Designer Tools > MinGW**, **CMake**, **Ninja**.
The newest Qt kit and MinGW are picked automatically. Override with `set QT_ROOT=D:\Qt`, `set QT_KIT=...`, `set MINGW=...`.

### Form 1 - portable
Builds, runs `windeployqt`, copies the MinGW runtime, checks nothing essential is missing, zips it.
The exe is small (about 0.5 MB) because Qt stays in DLLs next to it.

### Form 2 - single exe
Needs a **static Qt**. The Qt installer only ships DLL builds, so this is built once from source:

```
build.bat qt
```

It uses the "Sources" component of your Qt if you installed it, otherwise it offers to download just `qtbase` (about 50 MB) from download.qt.io.
It takes roughly 20-60 minutes and about 6 GB of temporary disk space, then installs to `<Qt>\static\<version>` and removes the build tree.
After that, `build.bat single` takes about as long as a normal build.
The script then checks the exe imports no Qt or MinGW DLL, so you know it really is self-contained.

Fonts: the single exe has no `fonts\` folder beside it, so the `.ttf` files in `fonts\` are compiled into it
(`ASMBOLT_EMBED_FONTS`). If `fonts\` is empty, `build.bat` offers to run `install-lilex.ps1` first.
Assemblers are not bundled: ASMBolt finds or installs them at run time (a `tools\` folder beside the exe, or `%APPDATA%`, is used when it exists).

Licence note: Qt is LGPL. Static linking is fine for personal use and for open-source projects; for closed-source distribution read the LGPL terms or use a Qt commercial licence.

### Form 3 - installer
`build.bat installer` builds the portable folder, then compiles `installer\ASMBolt.iss` with **Inno Setup** (free).
If Inno Setup is missing, the script offers to download it from jrsoftware.org and install it for the current user (no admin rights).
The person who runs the resulting `setup.exe` does **not** need Inno Setup. They choose the install folder, and by default it installs per-user
(no admin prompt); the first page also offers "install for all users". Re-running a newer setup upgrades in place, and the uninstaller removes the app and any tools it downloaded.

### Troubleshooting
* **`Re-running CMake...` forever / `manifest 'build.ninja' still dirty`** - files dated in the future (a zip made on a PC with a clock ahead of yours). `build.bat` repairs this automatically.
* **"ASMBolt.exe is still running"** - close the program, it locks its own exe.
* **Odd errors after upgrading Qt / MinGW** - `build.bat clean`.
* **`Could NOT find WrapVulkanHeaders`** - harmless Qt status line; ASMBolt does not use Vulkan.
* **Static Qt build stopped half way** - delete `<Qt>\static\_b` and run `build.bat qt` again.
* **Single exe: "no Qt platform plugin could be initialized"** - the exe was linked against a shared Qt. Check `QT_STATIC` and run `build.bat single clean`.

---

## Linux and macOS: `build.sh`

```
./build.sh                 menu
./build.sh appimage        Linux: one file, carries its own Qt
./build.sh deb             Linux: Debian / Ubuntu installer
./build.sh tgz             Linux: tarball (uses the system Qt)
./build.sh dmg             macOS: disk image
./build.sh all
```
Options: `--clean`, `--qt <dir>` (or `QT_PREFIX=`), `--universal` (macOS arm64 + x86_64), `--jobs N`, `--yes`.

Install the build dependencies first:

* Ubuntu / Debian: `sudo apt install build-essential cmake ninja-build qt6-base-dev`
* Fedora: `sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel`
* macOS: `brew install qt cmake ninja` (or the Qt online installer and `--qt ~/Qt/6.x.y/macos`)

Notes:
* **AppImage** downloads `linuxdeploy`, its Qt plugin and `appimagetool` once into `.cache/` (official GitHub releases).
  An AppImage runs on distributions at least as new as the one that built it, so build on the oldest one you want to support (Ubuntu 22.04 is a good choice).
* **.deb** declares its Qt / libc dependencies automatically and recommends `nasm`, `binutils`, `gcc`.
* **macOS** builds are ad-hoc signed so Apple Silicon will run them. They are not notarised: the first launch of a downloaded copy needs right-click > Open
  (or `xattr -dr com.apple.quarantine ASMBolt.app`).

---

## Layout of the build system

| File | Role |
|---|---|
| `build.bat` | Windows entry point: menu, portable / single / installer / static-Qt |
| `scripts/detect-qt.cmake` | picks the newest Qt kit, MinGW, Ninja; reads Qt and app versions |
| `scripts/build-static-qt.bat` | one-time static Qt build (called by `build.bat qt`) |
| `scripts/fix-timestamps.cmake` | repairs future-dated files after unzipping |
| `installer/ASMBolt.iss` | Inno Setup script |
| `build.sh` | Linux / macOS entry point |
| `scripts/make-appimage.sh` | AppImage creation |
| `packaging/linux/asmbolt.desktop` | menu entry for the `.deb` / AppImage |
| `CMakeLists.txt` | `ASMBOLT_STATIC`, `ASMBOLT_EMBED_FONTS`, macOS bundle, Linux install layout, CPack |
| `.gitattributes` | keeps `.bat` / `.iss` as CRLF and `.sh` as LF so Git does not break them |

Bump the version in one place: the `project(ASMBolt VERSION x.y.z)` line in `CMakeLists.txt`. File names, the installer and the exe's properties follow it.

---

# Building on Linux (Kali, Debian, Ubuntu, Fedora, Arch, openSUSE)

```
cd ASMBolt_v2
./build.sh
```
That is all. The script:
1. installs what is missing (compiler, CMake, Ninja, Qt 6 dev files, qmake, dpkg-dev, curl ...) with `apt`, `dnf`, `pacman` or `zypper`
   (asks for sudo only if it has to install something; run it as root and it just goes),
2. finds `qmake` wherever the distro hid it and repairs a dangling `/usr/bin/qmake6` link,
3. on a small VM (low free RAM) picks fewer compile jobs and offers a temporary 2 GB swap file,
4. downloads the Lilex font if `fonts/` is empty,
5. builds, starts the program headless once to prove it opens a window, then makes the packages,
6. writes `dist/` with an AppImage, a `.deb`, a `.tar.gz` and `SHA256SUMS-linux.txt`.

Options: `./build.sh appimage|deb|tgz` for one format, `--clean`, `--jobs N`, `--yes` (no questions),
`--no-deps` (never install), `--deps-only`, `--menu`, `--no-test`, `--help`.

Run the results:
```
chmod +x dist/ASMBolt-*.AppImage && ./dist/ASMBolt-*.AppImage       # add --appimage-extract-and-run if FUSE is missing
sudo apt install ./dist/asmbolt_*.deb && asmbolt
tar xzf dist/ASMBolt-*.tar.gz && ./ASMBolt-*/bin/asmbolt
```
No `qmake6` needed on your PATH: CMake finds Qt through `qt6-base-dev`. If the AppImage is skipped with
"no working qmake", the script prints what the package installed; send me that output.
