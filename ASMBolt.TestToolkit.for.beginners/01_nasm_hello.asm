; NASM x64 - hello world, Windows (links against the C runtime)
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
