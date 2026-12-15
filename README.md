# ASM Bolt — Assembly Workbench (Qt 6 / C++17)

**ASMBolt** is back and now its fully functional...💥😈🤘

<img width="1680" height="979" alt="image" src="https://github.com/user-attachments/assets/2f93c8df-3945-447f-abbd-207da07da767" />

If you want to work with multiple assembly language variants, syntax highlight them automatically, and compile them, use ASMBolt IDE.

**NASM, MASM, GNU as, FASM and ARM GNU assembly**. 

You launch the app and get a source code editor with a syntax highlighter and a detection for the major assembly variants.

<img width="1680" height="979" alt="image" src="https://github.com/user-attachments/assets/04025009-6784-4e91-beca-8149da531723" />

Project/file explorer/file tree etc etc.

You can launch a project folder into a new workspace and compile multiple files into one project eg C with ASM, Rust with ASM.

You can also compile individual assemlby language project files. 

Every source file builds into its own folder, named after the file. So rust.asm compiles to rust/ folder. 

- Line-aware diagnostics are added to Problems and marked in the editor gutter when the assembler reports a source line.
- See [docs/ASSEMBLER_SYNTAX_CHECKS.md](docs/ASSEMBLER_SYNTAX_CHECKS.md) for exact behavior and limitations.
- Requirements: Qt 6 (Widgets), CMake 3.21+, and a C++17 compiler.
- Double-click **`build.bat`**. It finds Qt (C: to H:), builds a Release exe and produces `dist\ASMBolt\ASMBolt.exe` plus `dist\ASMBolt-win64.zip`. Options: `debug`, `clean`, `nozip`, `nopause`.
- Details and troubleshooting: [docs/BUILDING.md](docs/BUILDING.md).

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

