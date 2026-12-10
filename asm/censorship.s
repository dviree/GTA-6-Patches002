# Remove Regional Censorship cave for PPSA38500 01.002.001 (eboot.bin), by exploitizm.
# Entered from the hook at 0x0887b8a4; clears the regional NoDrugs flag on the ANZ build.
# Built into src/PPSA38500.xml by tools/build.py.
        .intel_syntax noprefix
        .text
        .globl _start
_start:
        mov  ecx, edi
        or   ecx, 0x1000
        and  ecx, 0xfffbffff
        jmp  RET
