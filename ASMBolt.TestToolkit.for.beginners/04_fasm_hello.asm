; FASM - hello world, Windows x64
format PE64 console
entry start
include 'win64a.inc'

section '.data' data readable writeable
    msg db 'Hello from ASMBolt (FASM)!', 0

section '.code' code readable executable
start:
    sub   rsp, 8
    cinvoke puts, msg
    invoke  ExitProcess, 0

section '.idata' import data readable writeable
    library kernel32, 'KERNEL32.DLL', msvcrt, 'MSVCRT.DLL'
    import kernel32, ExitProcess, 'ExitProcess'
    import msvcrt, puts, 'puts'
