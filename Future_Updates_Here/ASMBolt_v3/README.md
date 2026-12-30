# ASM Bolt: Assembly Workbench (Qt 6 / C++17)

<img width="1680" height="1002" alt="image" src="https://github.com/user-attachments/assets/a060c205-2405-4c51-a04d-48338bd2d3e3" />

**ASMBolt** is back and now its fully functional...💥😈🤘

If you want to work with assembly, syntax highlight it, use this IDE.

**NASM, MASM, GNU as, FASM and ARM GNU assembly**. 

You launch the app and get a source code editor with a syntax highlighter and a detection for the major assembly variants.

<img width="1680" height="979" alt="image" src="https://github.com/user-attachments/assets/04025009-6784-4e91-beca-8149da531723" />

Project/file explorer/file tree etc etc.

You can launch a project folder into a new workspace and compile multiple files into one project eg C with ASM, Rust with ASM.

You can also compile individual assemlby language project files. 

My NASM compiles well on Linux: 

<img width="1678" height="890" alt="image" src="https://github.com/user-attachments/assets/149e0a22-f876-4ba4-a10f-0132d1d72320" />

Separation of projects instead of compiling everything into a single confused folder. 

First.c compiles to First/ folder. 

Rust_is_been_stolen_by_vibe_coders.rs compiles to Rust_is_been_stolen_by_vibe_coders/ folder. 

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

