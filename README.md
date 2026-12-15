# ASM Bolt — Assembly Workbench (Qt 6 / C++17)

ASM Bolt is a small multi-dialect assembly IDE for **NASM, MASM, GNU as, FASM and ARM GNU assembly**. It combines a source editor, project/file explorer, assembler detection, syntax checking, build/run workflow and toolchain setup.

## New in 0.2.1 (build system + fixes)
- **`build.bat` rewritten.** Fixes the endless `Re-running CMake...` loop (zip files unpacked with timestamps in the
  future), picks the newest Qt 6 MinGW kit and MinGW compiler by version number, wipes a stale build folder when the
  compiler or Qt changed, packages `dist\ASMBolt` (+ Qt DLLs + MinGW runtime), checks the package is complete and
  creates `dist\ASMBolt-win64.zip`. See [docs/BUILDING.md](docs/BUILDING.md).
- Exe now carries version info and a stripped (smaller) Release binary.
- GNU as Linux template no longer prints a stray NUL byte.
- Project dialog recognises `int WINAPI WinMain(` / `wWinMain` as entry points.
- Spawned workspace windows no longer leave stale session records or overwrite the last-used folder.
- Building a project no longer pops a Save As dialog for an unrelated untitled tab.
- Renaming a file also updates the project's "ignored" list; Qt/MinGW folders are chosen by numeric version.

## New in 0.2
- Tabs (Ctrl+W, Ctrl+Tab, middle-click, tab menu) and session restore.
- Explorer right-click menu: new file/folder, open folder, rename, move to trash, build selection, and open folders or selected files in independent ASMBolt windows.
- Multi-file projects, C / C++ / Rust mixed with assembly. See [docs/INTEROP.md](docs/INTEROP.md).
- Independent workspace windows with per-window editor-session records; the original window and its tabs remain open.
- Right-click selection behavior preserves a multi-selection when the clicked row is already selected.
- Automatic WinMain/wWinMain subsystem selection and common Windows API library inference for C/C++ project links.
- Reproducible C++ + NASM Win32 project: [examples/cpp_nasm_win32](examples/cpp_nasm_win32).
- Separate output folder per file (`build/<file>/`) and per project (`build/<project>/`).
- Find/replace (Ctrl+F), go to line (Ctrl+G), toggle comment (Ctrl+/).
- Fixes: `puts`/`printf` unresolved with MSVC link; CRLF and BOM preserved on save; atomic saves;
  binary files are no longer opened as text; FASM ELF output is runnable on Linux.

## Multi-workspace and automatic Windows linking
- Right-click a folder and choose **Open folder in new workspace** to launch an independent ASMBolt window.
- Select several files, right-click one of the selected rows, and choose **Open selection in new workspace**. The files are opened from their existing paths; they are not physically moved.
- Each spawned window receives a unique session key, preventing its editor-tab save from overwriting the original window session.
- C/C++ project builds detect `WinMain`/`wWinMain`, select the Windows subsystem, and infer common system libraries from recognizable API calls. This is best-effort source analysis; unusual or indirect dependencies can still be added through project libraries.
- DLL/static-library output targets, a complete dependency graph, and Zig support are not part of this revision yet.

## Editor and toolchain details

### Editor and workspace
- VS Code-style **Explorer** dock on the left. Open a folder and browse its tree; click a source file to open it.
- Explorer remains visible by default. The **Toolchains** panel is now hidden until requested from the toolbar, so the workspace tree gets the space.
- Workspace folder is remembered between launches by default. Disable **Remember the last workspace folder** in Settings to start from the home folder instead.
- Lilex is the preferred editor font. The editor falls back to Consolas if Lilex is not installed; the font family and point size are configurable in Settings.
- A bundled-font loader checks the app's `fonts/` directory at startup. Run `install-lilex.ps1` on Windows to fetch the official Lilex 2.630 release into that directory, then restart ASM Bolt. The font binaries are not embedded in this source archive because the build environment could not retrieve the release asset.
- Configurable font size and indentation width, automatic indentation on Enter, Tab/Shift+Tab indentation, smart Backspace in leading whitespace, and subtle vertical indentation guides.
- The gutter flags mixed tabs/spaces in red and indentation widths that do not match the configured step in amber.

### Toolchains
- Toolchain panel is opt-in and has a Rescan action.
- One-click WinGet installation is offered for NASM, FASM, ARM GNU Embedded Toolchain and LLVM/Clang on Windows when their package IDs are known. Installation output is streamed to Output, a progress indicator is shown, and ASM Bolt rescans afterward.
- Every missing tool still has its official download/homepage link. Visual Studio Build Tools and UASM remain guided/manual installs because they require workload choices or project-specific setup.
- WinGet IDs used: `NASM.NASM`, `fasm.fasm`, `Arm.GnuArmEmbeddedToolchain` (ARM32), `Arm.ArmGnuToolchain` (AArch64), `LLVM.LLVM`.

### Syntax checks
- **Check Syntax** (`Ctrl+Shift+B`) validates the current file using the selected assembler and a temporary output path.
- NASM, Microsoft MASM, UASM, GNU as, ARM GNU as and FASM routes are implemented where a matching tool is detected.
- Line-aware diagnostics are added to Problems and marked in the editor gutter when the assembler reports a source line.
- See [docs/ASSEMBLER_SYNTAX_CHECKS.md](docs/ASSEMBLER_SYNTAX_CHECKS.md) for exact behavior and limitations.

## Build

Requirements: Qt 6 (Widgets), CMake 3.21+, and a C++17 compiler.

### Windows, one click
Double-click **`build.bat`**. It finds Qt (C: to H:), builds a Release exe and produces
`dist\ASMBolt\ASMBolt.exe` plus `dist\ASMBolt-win64.zip`. Options: `debug`, `clean`, `nozip`, `nopause`.
Details and troubleshooting: [docs/BUILDING.md](docs/BUILDING.md).

### Qt Creator
1. Open `CMakeLists.txt`.
2. Select a Qt 6 Desktop kit.
3. Configure and build the `ASMBolt` target.

### Command line

```powershell
cmake -S . -B build
cmake --build build --config Release
```

## Keys

| Shortcut | Action |
|---|---|
| Ctrl+N / Ctrl+O / Ctrl+S | New / Open File / Save |
| Ctrl+Shift+B | Check Syntax |
| F7 / Ctrl+F7 | Build / current file only |
| F5 / Ctrl+F5 | Build & Run / current file only |
| Ctrl+Shift+P | Project files |
| Shift+F5 | Stop |
| Ctrl+, | Settings |
| Ctrl+K, Ctrl+O | Open Workspace Folder |

## Notes

- Build/Run behavior remains driven by the selected dialect and target. Syntax checking only validates assembly; it does not prove successful linking or runtime behavior.
- The toolchain registry is `resources/toolchains.json`.
- Lilex official release: https://github.com/mishamyrt/Lilex/releases/download/2.630/Lilex.zip
- Lilex project and license information: https://github.com/mishamyrt/Lilex
- NASM documentation: https://www.nasm.us/doc/
- MASM `/Zs` syntax-check documentation: https://learn.microsoft.com/cpp/assembler/masm/ml-and-ml64-command-line-reference
