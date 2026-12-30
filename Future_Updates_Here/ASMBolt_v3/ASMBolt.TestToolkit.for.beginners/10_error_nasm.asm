section .text
global main
main:
    mov eax, ebx, ecx      ; <-- ERROR is on this line (4)
    ret
