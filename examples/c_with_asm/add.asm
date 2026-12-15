; NASM, Windows x64.  First two integer arguments arrive in ECX and EDX.
; (On Linux x64 they arrive in EDI and ESI instead.)
; @c int add_numbers(int a, int b)
global add_numbers

section .text
add_numbers:
    mov   eax, ecx
    add   eax, edx
    ret
