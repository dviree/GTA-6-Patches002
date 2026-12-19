# Weather mailbox cave for the payload's Markov weather (payload/main.c).
# Same mechanism as ViceTuner's weather_fix hook (hardware-confirmed with
# weather_fix=Storm): entered from a jmp at 0x0191bf25. When the payload has
# posted a request (MBOX != 0), the game thread takes the weather lock, calls
# the native set-weather-cycle function with (set_hash, cycle_hash) and
# unlocks. Then the overwritten `cmp dword [FLAGV], 0` is replayed and the
# game resumes at 0x0191bf2c.
# Mailbox layout: { u32 pending, u32 set_hash, u32 cycle_hash }.
        .intel_syntax noprefix
        .text
        .globl _start
_start:
        cmp  dword ptr [rip + MBOX], 0
        je   .Ldone
        push rbp
        mov  rbp, rsp
        and  rsp, -16
        push rax
        push rcx
        push rdx
        push rsi
        push rdi
        push r8
        push r9
        push r10
        push r11
        push r11                        # keep rsp 16-byte aligned (10 pushes)
        sub  rsp, 512
        fxsave64 [rsp]

        mov  dword ptr [rip + MBOX], 0
        lea  rdi, [rip + LOCKOBJ]
        call LOCK
        mov  edi, dword ptr [rip + MBOX + 4]
        mov  esi, dword ptr [rip + MBOX + 8]
        call SETW
        lea  rdi, [rip + LOCKOBJ]
        call UNLOCK

        fxrstor64 [rsp]
        add  rsp, 512
        pop  r11
        pop  r11
        pop  r10
        pop  r9
        pop  r8
        pop  rdi
        pop  rsi
        pop  rdx
        pop  rcx
        pop  rax
        mov  rsp, rbp
        pop  rbp
.Ldone:
        cmp  dword ptr [rip + FLAGV], 0
        jmp  RESUME
