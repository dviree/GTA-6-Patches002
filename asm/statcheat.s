# Max Strength / Max Cardio / Max Focus caves for PPSA38500 01.002.001 (eboot.bin).
# Logic from GeeOhGee & TeeKay87's HEN Cheats Collection, rewritten so the hook
# leaves the game's state untouched: skips the red zone, saves flags, all
# caller-saved GPRs and the full x87/SSE/AVX state (XSAVE), and aligns the stack
# itself instead of assuming an aligned rsp at the hook.
# Built into src/PPSA38500.xml by tools/build.py.
        .intel_syntax noprefix
        .text
        .globl _start
.ifdef FOCUS
        .set VAL, 75
.else
        .set VAL, 100                   # Strength, Cardio
.endif
_start:
.ifdef TRAP_ENTRY
        ud2                             # diagnostics only: crash if this hook is ever reached
.endif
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
        push 8
        pop  rcx
        rep  stosq
        push 7                          # x87 | SSE | AVX
        pop  rax
        xor  edx, edx
        xsave64 [rsp]

        mov  rax, qword ptr [rip + CHARTAB]   # player-character table; rip-relative so it works
                                        # wherever the game is loaded (the original used an absolute address)
        test rax, rax
        jz   .Ldone
        mov  rbx, qword ptr [rax]
        test rbx, rbx
        jz   .Ldone
        mov  r12d, dword ptr [rax + 8]  # entry stride
        push 2                          # Jason, Lucia
        pop  r13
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
.endif
.ifdef CARDIO
        mov  rdi, qword ptr [rbx + 0x38]
        call .Lset
        mov  rdi, qword ptr [rbx + 0x128]
        call .Lset
.endif
.ifdef FOCUS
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
        push 7
        pop  rax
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
.endif
.ifdef CARDIO
        mov  rax, qword ptr [rdi + 8]
        mov  esi, dword ptr [rdi + 4]
.endif
.ifdef FOCUS
        mov  rcx, rsi
        vxorps xmm5, xmm5, xmm5
.endif
        jmp  RET

.Lset:                                  # rdi = stat object; tail-calls the game's setter
.ifdef TRAP_SET
        ud2                             # diagnostics only: crash if a character was found
.endif
        test rdi, rdi
        jz   .Lret
        cmp  dword ptr [rdi + 0x2c], VAL
        je   .Lret
        mov  esi, VAL
        jmp  SETSTAT                    # rsp % 16 == 8 here, as at any call target
.Lret:
        ret
