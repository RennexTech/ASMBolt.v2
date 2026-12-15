; @c int mul_numbers(int a, int b)
default rel
global mul_numbers
section .text
mul_numbers:            ; Win64: a=ecx, b=edx
    mov eax, ecx
    imul eax, edx
    ret
