# ASM Bolt syntax checks

ASM Bolt's **Check Syntax** command runs the detected assembler against a temporary output path so it does not overwrite the project's normal build artifacts.

| Dialect | Validation path | Notes |
|---|---|---|
| NASM | `nasm -f <format> -o <temporary-object> source.asm` | Uses the selected target's Win32/Win64/ELF32/ELF64 object format. NASM reports syntax errors and warnings itself. |
| MASM (Microsoft) | `ml.exe` / `ml64.exe` with `/Zs` | Microsoft's documented syntax-only mode. Requires the Visual Studio C++ build environment. |
| MASM (UASM) | UASM `-Zs` mode | Availability and exact behavior depend on the installed UASM build. |
| GNU as | `as --32/--64 -o <temporary-object> source.s` | Assembles to a temporary object; GNU `as` does not expose a general syntax-only flag. |
| ARM GNU as | `arm-none-eabi-as` / AArch64 assembler with a temporary object | Uses the detected ARM32 or ARM64 assembler. |
| FASM | `fasm source.asm <temporary-output>` | FASM emits its normal diagnostics while output is redirected to a temporary file. |

Where diagnostics include a source line, ASM Bolt sends them to the Problems list and marks the corresponding editor line. A clean exit is reported as a successful syntax check. Syntax checking is assembler validation, not a proof that the program links, runs, or behaves correctly.

## References

- NASM manual: https://www.nasm.us/doc/ and https://nasm.us/doc/nasm02.html
- Microsoft ML/ML64 command-line reference: https://learn.microsoft.com/cpp/assembler/masm/ml-and-ml64-command-line-reference
- Arm GNU Toolchain: https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads
- Arm assembler guide: https://documentation-service.arm.com/static/63e67f458e13d11599a9264a
- Lilex font project: https://github.com/mishamyrt/Lilex
