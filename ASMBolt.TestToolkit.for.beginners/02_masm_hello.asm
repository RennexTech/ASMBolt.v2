; MASM x64 - hello world (Windows, WriteFile)
; Build: ml64 + link.exe (Visual Studio Build Tools) or UASM
extrn GetStdHandle:proc
extrn WriteFile:proc
extrn ExitProcess:proc

.data
msg     db "Hello from ASMBolt (MASM x64)!", 13, 10
msglen  = $ - msg
written dq 0

.code
main proc
    sub   rsp, 40              ; shadow space + alignment
    mov   ecx, -11             ; STD_OUTPUT_HANDLE
    call  GetStdHandle
    mov   rcx, rax
    lea   rdx, msg
    mov   r8d, msglen
    lea   r9, written
    mov   qword ptr [rsp+32], 0
    call  WriteFile
    xor   ecx, ecx
    call  ExitProcess
main endp
end
