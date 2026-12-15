# GAS (Intel syntax) - hello world, Windows x64 via the C runtime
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
