default rel
bits 64

section .text
    global asm_heavy_collatz
    global asm_read_tsc

; uint64_t asm_read_tsc(void)
asm_read_tsc:
    lfence
    rdtsc
    shl rdx, 32
    or rax, rdx
    lfence
    ret

; uint64_t asm_heavy_collatz(uint64_t limit)
; Windows x64 ABI: RCX = limit, RAX = total steps
asm_heavy_collatz:
    xor rax, rax
    cmp rcx, 1
    jbe .done
    mov r8, 2
.outer_loop:
    cmp r8, rcx
    ja .done
    mov r9, r8
.collatz_step:
    cmp r9, 1
    je .next_n
    inc rax
    test r9, 1
    jnz .is_odd
    shr r9, 1
    jmp .collatz_step
.is_odd:
    lea r9, [r9 + r9*2 + 1]
    jmp .collatz_step
.next_n:
    inc r8
    jmp .outer_loop
.done:
    ret
