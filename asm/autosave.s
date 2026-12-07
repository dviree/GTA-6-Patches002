# Autosave cave for PPSA38500 01.002.001 (eboot.bin).
# Build: as --64 -o a.o autosave.s && ld -Ttext=0x936a020 -e _start \
#   --defsym G_STATE=0xc442f20 --defsym G_TIME=0xeb99610 --defsym B1=0xc443071 \
#   --defsym B2=0xc742d72 --defsym D1=0xc45d778 --defsym D2=0xc759740 --defsym P=0xeb6f510 \
#   --defsym F_SLOT=0x6975940 --defsym F_SAVE=0x6974ef0 --defsym RESUME=0x6974f76 -o a.elf a.o \
#   && objcopy -O binary -j .text a.elf a.bin
        .intel_syntax noprefix
        .text
        .globl _start
_start:                                 # cave @ 0x0936a020, entered from hook @ 0x06974f70
        push rbp
        mov  rbp, rsp
        push rbx
        push r14
        # preserve the hooked function's integer argument registers
        push rdi
        push rsi
        push rdx
        push rcx
        push r8
        push r9                         # rsp is 16-byte aligned here

        mov  r14, qword ptr [rip + G_STATE]
        test r14, r14
        jz   .Lexit
        mov  ebx, dword ptr [rip + G_TIME]
        mov  eax, dword ptr [r14 + 0x1c]
        test eax, eax
        jz   .Lsched5m
        mov  ecx, ebx
        sub  ecx, eax
        cmp  ecx, -300000
        jl   .Lsched5m
        cmp  ecx, 60000
        jg   .Lsched5m
        test ecx, ecx
        js   .Lexit
        lea  eax, [rbx + 30000]
        mov  dword ptr [r14 + 0x1c], eax
        cmp  byte ptr [rip + B1], 0
        jne  .Lexit
        cmp  byte ptr [rip + B2], 0
        jne  .Lexit
        mov  eax, dword ptr [rip + D1]
        or   eax, dword ptr [rip + D2]
        jnz  .Lexit
        cmp  dword ptr [r14 + 8], 1
        je   .Lexit

        # slow path: calls into the game clobber xmm0-15, so save the xmm argument registers
        sub  rsp, 0x80
        movaps xmmword ptr [rsp + 0x00], xmm0
        movaps xmmword ptr [rsp + 0x10], xmm1
        movaps xmmword ptr [rsp + 0x20], xmm2
        movaps xmmword ptr [rsp + 0x30], xmm3
        movaps xmmword ptr [rsp + 0x40], xmm4
        movaps xmmword ptr [rsp + 0x50], xmm5
        movaps xmmword ptr [rsp + 0x60], xmm6
        movaps xmmword ptr [rsp + 0x70], xmm7

        mov  rax, qword ptr [rip + P]
        test rax, rax
        jz   .Lrestore
        mov  rdi, qword ptr [rax + 8]
        test rdi, rdi
        jz   .Lrestore
        mov  rax, qword ptr [rdi]
        call qword ptr [rax + 0x50]
        test rax, rax
        jz   .Lrestore
        cmp  byte ptr [rax + 0x3d4], 1
        jne  .Lrestore
        mov  dword ptr [r14 + 0x10], 0
        call F_SLOT
        mov  dword ptr [r14 + 0x14], eax
        mov  dword ptr [r14 + 0x18], 1
        mov  rdi, r14
        call F_SAVE
        test al, al
        jz   .Lrestore
        lea  eax, [rbx + 300000]
        mov  dword ptr [r14 + 0x1c], eax
.Lrestore:
        movaps xmm0, xmmword ptr [rsp + 0x00]
        movaps xmm1, xmmword ptr [rsp + 0x10]
        movaps xmm2, xmmword ptr [rsp + 0x20]
        movaps xmm3, xmmword ptr [rsp + 0x30]
        movaps xmm4, xmmword ptr [rsp + 0x40]
        movaps xmm5, xmmword ptr [rsp + 0x50]
        movaps xmm6, xmmword ptr [rsp + 0x60]
        movaps xmm7, xmmword ptr [rsp + 0x70]
        add  rsp, 0x80
        jmp  .Lexit
.Lsched5m:
        lea  eax, [rbx + 300000]
        mov  dword ptr [r14 + 0x1c], eax
.Lexit:
        pop  r9
        pop  r8
        pop  rcx
        pop  rdx
        pop  rsi
        pop  rdi
        pop  r14
        pop  rbx
        pop  rbp
        # replay the 6 overwritten prologue bytes and resume the original function
        push rbp
        mov  rbp, rsp
        push rbx
        push rax
        jmp  RESUME
