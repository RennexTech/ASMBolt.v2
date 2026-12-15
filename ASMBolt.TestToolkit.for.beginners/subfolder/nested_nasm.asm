; Lives in a subfolder: Explorer tree + build output folder test
default rel
extern puts
global main
section .data
msg: db "Hello from subfolder/nested_nasm.asm", 0
section .text
main:
    sub rsp, 40
    lea rcx, [msg]
    call puts
    xor eax, eax
    add rsp, 40
    ret
