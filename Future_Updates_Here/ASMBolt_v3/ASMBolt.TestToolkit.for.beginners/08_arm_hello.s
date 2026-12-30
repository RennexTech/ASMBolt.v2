// AArch64 (GNU syntax) - hello world, Linux syscalls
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
