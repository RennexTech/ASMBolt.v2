; Dialect "Auto" test. This is GNU as (Intel syntax) written in a plain .asm file.
; The dialect box should detect GNU as from the directives below.
.intel_syntax noprefix
.globl main
.text
main:
    xor eax, eax
    ret
