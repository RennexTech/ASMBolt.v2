# Linking assembly with C, C++ and Rust

## How ASM Bolt builds a project
`asmbolt.project.json` lists the files of one program. Each is compiled or assembled to its own
object in `build/<project>/`, then everything is linked once. A file outside a project builds into
`build/<file name>/`.

Open a folder with two or more source files and ASM Bolt asks whether to link them. New files are
offered at the next build. Change the list any time with **Project** (Ctrl+Shift+P).
F5 builds the project; Ctrl+F5 builds only the current file.

There is no `import` statement between the languages: the linker matches **symbol names**.

## Calling assembly from C / C++
1. Export the label: `global name` (NASM), `public name` (MASM, FASM), `.globl name` (GAS).
2. Add the prototype as a comment in the assembly: `; @c int add_numbers(int a, int b)`.
3. Right-click the `.asm` file, **Generate C header**, then `#include "asm_exports.h"`.

See `examples/c_with_asm`.

## Calling C from assembly
NASM: `extern name`. MASM: `extern name:proc`. In C++, declare the function `extern "C"`.

## Calling assembly from Rust
```rust
extern "C" { fn add_numbers(a: i32, b: i32) -> i32; }
fn main() { println!("{}", unsafe { add_numbers(2, 3) }); }
```
The crate root is `main.rs` (or the only `.rs` file); other `.rs` files are reached with `mod`.
Cargo projects and external crates are not supported.

## x64 calling conventions
| | Windows x64 | Linux x64 |
|---|---|---|
| Integer arguments | RCX, RDX, R8, R9 | RDI, RSI, RDX, RCX, R8, R9 |
| Return value | RAX | RAX |
| Shadow space before a call | 32 bytes | none |

Keep RSP 16-byte aligned at every `call`.

## Inline assembly
- GCC / G++: `__asm__` (AT&T syntax; add `-masm=intel` to the project's flags for Intel syntax).
- Rust: `asm!` / `global_asm!`.
- MSVC: `__asm` exists for 32-bit x86 only. On x64 put the code in a `.asm` file.

## Which toolchain links
MinGW is used when available. MSVC is used when there is no GCC, or when the program contains MASM
files (and no GAS files). With MSVC in use, GCC-style inline assembly will not compile; install UASM
and remove Visual Studio from the equation, or move that code into `.asm` files.

FASM sources in a multi-file project need `format MS64 COFF` (Windows) or `format ELF64` (Linux).
