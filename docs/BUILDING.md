# Building ASMBolt on Windows

## One click
Double-click `build.bat`. Output:

| Path | What |
|---|---|
| `dist\ASMBolt\ASMBolt.exe` | the program, with Qt DLLs, MinGW runtime, `fonts\`, `examples\`, `tools\` beside it |
| `dist\ASMBolt-win64.zip` | the same folder zipped, ready to share |
| `build-win\` | CMake / Ninja build tree (safe to delete) |

Needs the Qt Maintenance Tool components: **Qt 6.x > MinGW 64-bit**, **Developer and Designer Tools > MinGW**,
**CMake** and **Ninja** (CMake is also picked up from `PATH`; without Ninja it falls back to MinGW Makefiles).

## Options
```
build.bat                Release build + zip
build.bat debug          Debug build into build-win-debug and dist\ASMBolt-debug
build.bat clean          delete the build folder first
build.bat nozip          skip the .zip
build.bat nopause        do not wait for a key at the end (scripts / CI)
```
Options can be combined (`build.bat clean nozip`).

## Choosing a specific Qt or compiler
By default the newest Qt 6 `mingw_64` kit and the newest `Tools\mingw*_64` are used (version-number sort, so
`6.12.1` beats `6.9.0`). Override before running:
```
set QT_ROOT=D:\Qt
set QT_KIT=D:\Qt\6.12.1\mingw_64
set MINGW=D:\Qt\Tools\mingw1310_64
build.bat
```

## What the script does
1. `scripts\detect-qt.cmake` picks the Qt kit, MinGW and Ninja.
2. `scripts\fix-timestamps.cmake` resets files dated in the future (see below).
3. If the compiler, Qt kit or generator changed since the last build, the build folder is wiped automatically.
4. Configure, build, then `windeployqt` into `dist\ASMBolt`; the MinGW runtime DLLs are added if windeployqt skipped them.
5. Verifies `ASMBolt.exe`, `Qt6Core/Gui/Widgets.dll`, `platforms\qwindows.dll` and the MinGW runtime are present.
6. Zips the folder.

## Troubleshooting
**`Re-running CMake...` repeating, then `manifest 'build.ninja' still dirty after 100 tries`.**
The source files carry a modification time in the future (a zip made on a PC whose clock or time zone is ahead
unpacks that way), so Ninja thinks `CMakeLists.txt` is always newer than the generated build files.
`build.bat` repairs this automatically. If you build by hand, run once:
`cmake -DROOT=. -P scripts\fix-timestamps.cmake`.

**`Could NOT find WrapVulkanHeaders (missing: Vulkan_INCLUDE_DIR)`.** A harmless status line from Qt's optional
Vulkan support. ASMBolt does not use Vulkan.

**"ASMBolt.exe is still running".** Close the program (it locks its own exe), then run `build.bat` again.

**Something odd after upgrading Qt / MinGW.** Run `build.bat clean`.

**The exe starts on your PC but not on another.** Ship the whole `dist\ASMBolt` folder (or the zip), not only the exe.
