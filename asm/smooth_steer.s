# Smooth steering: GTA6-Car-Smooth-Control 1.0 by Diner0l (MIT), with the hot-wiring fix of Leonida Enhanced Edition
# (lowbit, GPL-3.0, src/asm/smooth_steer.asm). Built for both game builds: tools/build.py and tools/b3.py.
#
# Hook in CPad::Update at the left stick store (vmovlps [rbx+0x38], xmm8). The cave does that store, then for pad 0
# only, while the player sits in a vehicle, curves the stick's X: x * (0.4 + 0.6 * x * x). Full lock stays 1.0.
# Hot-wiring and the game's other stick games keep the plain stick: they want it at the rim (length 0.9375) in any
# direction, and the curve pulls every slanted direction inside that. Each runs under a kind (1 to 10) with its state
# at component 0x47 +0x790 + 4 * kind: 1 or 2 while it runs.
# STATE: +0 float linear share (0 = 0.4), +4 u32 off, +8 u32 frames curved.
# Flags, rax, rcx, rdx, rsi and ymm14/15 are saved and restored.
        .intel_syntax noprefix
        .text
        .globl _start
_start:
        vmovlps qword ptr [rbx + 0x38], xmm8
        pushfq
        push rax
        push rcx
        push rdx
        push rsi
        lea  rax, [rip + PAD0]
        cmp  rbx, rax
        jne  .Ldone
        lea  rsi, [rip + STATE]
        cmp  dword ptr [rsi + 4], 0
        jne  .Ldone
        mov  rax, qword ptr [rip + PED]
        test rax, rax
        jz   .Ldone
        mov  ecx, dword ptr [rax + 0x9c]
        mov  edx, ecx
        and  edx, 0x3e0000
        cmp  edx, 0x60000
        jne  .Ldone
        and  ecx, 0x1ffff
        lea  rdx, [rip + POOL]
        imul ecx, dword ptr [rdx]
        add  ecx, 0x47
        mov  rax, qword ptr [rdx + 0xc]
        test rax, rax
        jz   .Ldone
        movzx ecx, word ptr [rax + rcx*2]
        cmp  ecx, 0xffff
        je   .Ldone
        mov  rdx, qword ptr [rdx + 0x1c]
        test rdx, rdx
        jz   .Ldone
        imul rcx, qword ptr [rdx + 0x478]
        add  rcx, qword ptr [rdx + 0x470]
        test rcx, rcx
        jz   .Ldone
        mov  eax, 10
.Lstick_game:
        mov  edx, dword ptr [rcx + rax*4 + 0x790]
        dec  edx
        cmp  edx, 2
        jb   .Ldone                     # a stick game runs: plain stick
        dec  eax
        jnz  .Lstick_game
        mov  edx, dword ptr [rcx + 0x10]
        mov  rax, qword ptr [rcx + 0x8a8]
        test dl, 0x20
        jnz  .Lgotveh
        mov  rax, qword ptr [rcx + 0x8f8]
        bt   edx, 11
        jnc  .Ldone
.Lgotveh:
        test rax, rax
        jz   .Ldone
        mov  dl, byte ptr [rax + 0x30]
        and  dl, 0xfe
        cmp  dl, 2
        jne  .Ldone
        sub  rsp, 64
        vmovdqu ymmword ptr [rsp], ymm14
        vmovdqu ymmword ptr [rsp + 32], ymm15
        mov  eax, dword ptr [rsi]
        test eax, eax
        jnz  .Lhave_a
        mov  eax, 0x3ecccccd            # 0.4f
.Lhave_a:
        lea  rcx, [rbx + 0x38]
        call .Lcurve
        inc  dword ptr [rsi + 8]
        vmovdqu ymm14, ymmword ptr [rsp]
        vmovdqu ymm15, ymmword ptr [rsp + 32]
        add  rsp, 64
.Ldone:
        pop  rsi
        pop  rdx
        pop  rcx
        pop  rax
        popfq
        jmp  RET
.Lcurve:                                # [rcx] = x * (a + (1 - a) * x * x), a in eax
        vmovd xmm15, eax
        mov  eax, 0x3f800000
        vmovd xmm14, eax
        vsubss xmm14, xmm14, xmm15
        vmulss xmm14, xmm14, dword ptr [rcx]
        vmulss xmm14, xmm14, dword ptr [rcx]
        vaddss xmm14, xmm14, xmm15
        vmulss xmm14, xmm14, dword ptr [rcx]
        vmovss dword ptr [rcx], xmm14
        ret
