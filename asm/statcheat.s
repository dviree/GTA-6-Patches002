# Max Strength / Max Focus caves for PPSA38500 01.002.001 (eboot.bin).
# Logic from GeeOhGee & TeeKay87's HEN Cheats Collection, rewritten so the hook
# leaves the game's state untouched: skips the red zone, saves flags, all
# caller-saved GPRs and the full x87/SSE/AVX state (XSAVE), and aligns the stack
# itself instead of assuming an aligned rsp at the hook.
# Build one cave:  as --64 --defsym STRENGTH=1 (or FOCUS=1) -o s.o statcheat.s
#   ld -Ttext=<cave> -e _start --defsym SETSTAT=0x1e4aa80 --defsym RET=<hook+7> -o s.elf s.o
#   objcopy -O binary -j .text s.elf s.bin
        .intel_syntax noprefix
        .text
        .globl _start
.ifdef STRENGTH
        .set VAL, 100
.else
        .set VAL, 75
.endif
_start:
        lea  rsp, [rsp - 128]           # stay clear of the red zone
        pushfq
        push rbp
        mov  rbp, rsp
        push rax
        push rcx
        push rdx
        push rsi
        push rdi
        push r8
        push r9
        push r10
        push r11
        push rbx
        push r12
        push r13
        and  rsp, -64
        sub  rsp, 1024
        cld                             # (flags are restored by popfq)
        lea  rdi, [rsp + 512]           # XSAVE header must be zero for XRSTOR
        xor  eax, eax
        mov  ecx, 8
        rep  stosq
        mov  eax, 7                     # x87 | SSE | AVX
        xor  edx, edx
        xsave64 [rsp]

        movabs rax, 0xb543d30           # player-character table (absolute, as in the original)
        mov  rax, qword ptr [rax]
        test rax, rax
        jz   .Ldone
        mov  rbx, qword ptr [rax]
        test rbx, rbx
        jz   .Ldone
        mov  r12d, dword ptr [rax + 8]  # entry stride
        mov  r13d, 2                    # Jason, Lucia
.Lloop:
        cmp  qword ptr [rbx + 8], 0
        je   .Lnext
.ifdef STRENGTH
        mov  rdi, qword ptr [rbx + 0x30]
        call .Lset
        mov  rdi, qword ptr [rbx + 0x120]
        call .Lset
        mov  rdi, qword ptr [rbx + 0x118]
        call .Lset
.else
        mov  rdi, qword ptr [rbx + 0x40]
        call .Lset
        mov  rdi, qword ptr [rbx + 0x130]
        call .Lset
.endif
.Lnext:
        add  rbx, r12
        dec  r13d
        jnz  .Lloop
.Ldone:
        mov  eax, 7
        xor  edx, edx
        xrstor64 [rsp]
        lea  rsp, [rbp - 96]
        pop  r13
        pop  r12
        pop  rbx
        pop  r11
        pop  r10
        pop  r9
        pop  r8
        pop  rdi
        pop  rsi
        pop  rdx
        pop  rcx
        pop  rax
        pop  rbp
        popfq
        lea  rsp, [rsp + 128]
        # replay the 7 overwritten bytes, then resume
.ifdef STRENGTH
        sub  rsp, 0x10
        mov  rdx, rsi
.else
        mov  rcx, rsi
        vxorps xmm5, xmm5, xmm5
.endif
        jmp  RET

.Lset:                                  # rdi = stat object; tail-calls the game's setter
        test rdi, rdi
        jz   .Lret
        cmp  dword ptr [rdi + 0x2c], VAL
        je   .Lret
        mov  esi, VAL
        jmp  SETSTAT                    # rsp % 16 == 8 here, as at any call target
.Lret:
        ret
