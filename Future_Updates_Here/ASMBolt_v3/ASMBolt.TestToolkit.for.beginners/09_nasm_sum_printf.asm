; NASM Win64 - sums 1..10 and prints it with printf (links through gcc / MinGW C runtime)
; Expected output:  Sum 1..10 = 55
default rel
extern printf
global main

section .data
fmt: db "Sum 1..10 = %d", 10, 0

section .text
main:
    sub  rsp, 40            ; shadow space + alignment
    mov  ecx, 1
    xor  edx, edx
.loop:
    add  edx, ecx
    inc  ecx
    cmp  ecx, 10
    jle  .loop
    lea  rcx, [fmt]         ; arg1 = format, arg2 (edx) = sum
    call printf
    xor  eax, eax
    add  rsp, 40
    ret
