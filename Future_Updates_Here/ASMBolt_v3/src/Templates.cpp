#include "Templates.h"

namespace Templates {

QString hello(Dialect d, Target t)
{
    const bool win = DialectUtil::targetIsWindows(t);
    switch (d) {
    case Dialect::C:
        return R"SRC(/* C with inline assembly (GCC syntax, x86-64) */
#include <stdio.h>

int add_asm(int a, int b)
{
    int result;
    __asm__ volatile("addl %2, %0" : "=r"(result) : "0"(a), "r"(b) : "cc");
    return result;
}

int main(void)
{
    printf("2 + 3 = %d\n", add_asm(2, 3));
    return 0;
}
)SRC";

    case Dialect::Cpp:
        return R"SRC(// C++ with inline assembly (GCC syntax, x86-64)
#include <iostream>

int main()
{
    int value = 41;
    __asm__ volatile("incl %0" : "+r"(value) :: "cc");
    std::cout << "value = " << value << '\n';
}
)SRC";

    case Dialect::Rust:
        return R"SRC(// Rust with inline assembly (x86-64)
use std::arch::asm;

fn main() {
    let mut value: u64 = 41;
    unsafe {
        asm!("inc {0}", inout(reg) value);
    }
    println!("value = {value}");
}
)SRC";

    case Dialect::Masm:
        return R"ASM(; MASM x64 - hello world (Windows, WriteFile)
; Build: ml64 + link.exe (Visual Studio Build Tools) or UASM
extrn GetStdHandle:proc
extrn WriteFile:proc
extrn ExitProcess:proc

.data
msg     db "Hello from ASMBolt (MASM x64)!", 13, 10
msglen  = $ - msg
written dq 0

.code
main proc
    sub   rsp, 40              ; shadow space + alignment
    mov   ecx, -11             ; STD_OUTPUT_HANDLE
    call  GetStdHandle
    mov   rcx, rax
    lea   rdx, msg
    mov   r8d, msglen
    lea   r9, written
    mov   qword ptr [rsp+32], 0
    call  WriteFile
    xor   ecx, ecx
    call  ExitProcess
main endp
end
)ASM";

    case Dialect::Gas:
        if (win)
            return R"ASM(# GAS (Intel syntax) - hello world, Windows x64 via the C runtime
.intel_syntax noprefix
.globl main
.extern puts

.text
main:
    sub  rsp, 40
    lea  rcx, [rip + msg]
    call puts
    xor  eax, eax
    add  rsp, 40
    ret

.data
msg: .asciz "Hello from ASMBolt (GAS)!"
)ASM";
        return R"ASM(# GAS (Intel syntax) - hello world, Linux x64 (raw syscalls)
.intel_syntax noprefix
.globl _start

.text
_start:
    mov  eax, 1            # sys_write
    mov  edi, 1            # stdout
    lea  rsi, [rip + msg]
    mov  edx, offset msglen
    syscall
    mov  eax, 60           # sys_exit
    xor  edi, edi
    syscall

.data
msg: .ascii "Hello from ASMBolt (GAS)!\n"
.set msglen, . - msg
)ASM";

    case Dialect::Fasm:
        if (win)
            return R"ASM(; FASM - hello world, Windows x64
format PE64 console
entry start
include 'win64a.inc'

section '.data' data readable writeable
    msg db 'Hello from ASMBolt (FASM)!', 0

section '.code' code readable executable
start:
    sub   rsp, 8
    cinvoke puts, msg
    invoke  ExitProcess, 0

section '.idata' import data readable writeable
    library kernel32, 'KERNEL32.DLL', msvcrt, 'MSVCRT.DLL'
    import kernel32, ExitProcess, 'ExitProcess'
    import msvcrt, puts, 'puts'
)ASM";
        return R"ASM(; FASM - hello world, Linux x64
format ELF64 executable 3
entry start

segment readable executable
start:
    mov   eax, 1
    mov   edi, 1
    lea   rsi, [msg]
    mov   edx, msg_len
    syscall
    mov   eax, 60
    xor   edi, edi
    syscall

segment readable writeable
msg db 'Hello from ASMBolt (FASM)!', 10
msg_len = $ - msg
)ASM";

    case Dialect::Arm:
        return R"ASM(// AArch64 (GNU syntax) - hello world, Linux syscalls
// ARM output is assemble-only in ASMBolt for now.
.global _start

.data
msg:    .ascii "Hello from ASMBolt (ARM64)!\n"
.equ    len, . - msg

.text
_start:
    mov   x0, #1            // stdout
    ldr   x1, =msg
    mov   x2, #len
    mov   x8, #64           // sys_write
    svc   #0
    mov   x0, #0
    mov   x8, #93           // sys_exit
    svc   #0
)ASM";

    case Dialect::Nasm:
    case Dialect::Auto:
    default:
        if (win)
            return R"ASM(; NASM x64 - hello world, Windows (links against the C runtime)
default rel
global main
extern puts

section .text
main:
    sub   rsp, 40               ; shadow space + alignment
    lea   rcx, [msg]
    call  puts
    xor   eax, eax
    add   rsp, 40
    ret

section .data
msg db "Hello from ASMBolt (NASM)!", 0
)ASM";
        return R"ASM(; NASM x64 - hello world, Linux (raw syscalls)
global _start

section .data
msg     db "Hello from ASMBolt (NASM)!", 10
msglen  equ $ - msg

section .text
_start:
    mov   eax, 1                ; sys_write
    mov   edi, 1                ; stdout
    lea   rsi, [rel msg]
    mov   edx, msglen
    syscall
    mov   eax, 60               ; sys_exit
    xor   edi, edi
    syscall
)ASM";
    }
}

} // namespace Templates
