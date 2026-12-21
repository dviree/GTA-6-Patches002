/* games/gta6/gametab_caves.S - NG's code for FGNG's rows in GTA VI's Settings menu (01.002.001).
 *
 * DERIVED FROM VI-Patch by ZiZc3 (no licence file): what these pieces do, and the game functions and registers they
 * use, follow VI-Patch's caves at 0x8F6B880, 0x8F6B8D0, 0x8F6B954 and 0x8F6954C (src/patches.h, array g_names).
 * Written again for NG; not published before VI-Patch's author agrees. tools/gen_gametab.py puts the numbers in front
 * of this file (.set lines), links it with the addresses, and writes the bytes into games/gta6/gametab_gen.c. The
 * loader moves the bytes to the place it finds in the game's code padding: every address outside this file is
 * reached rip-relative or by rel32, so only those fields change (the generator lists them and proves it).
 *
 * Differences from VI-Patch's caves: the texts are NG's static data (nothing is allocated for them; the only
 * allocation is the tab object's, in the tab piece, as VI-Patch and the game's own tab code make it); the register
 * piece adds the rows only to FGNG's own page (the page being built is [r12 + 0x22c]) and counts those builds, and
 * keeps the original call's rax, and counts the builds of the game's Graphics page; the tab piece keeps the argument
 * registers, calls the allocator as the game's own tab code does (edi = 0x40, nothing else set) and clears the
 * object's first 0x18 bytes before the constructor as it does, and can add a second tab of NG's (the game's Graphics
 * page, "FGNG Graphics") the same way; NG's rows sit in one run of blocks, so no pointer table.
 *
 * NG's own, not in VI-Patch's caves: the rows after the first NROWS live in NG's menu block (MROWS of them, in one run
 * of blocks from M_BLOCKS; their texts one run of keys MKEY0 .. MKEY0 + MKEYS - 1, text objects from M_OBJECTS). The
 * code reaches the block only through the word MENU, which the loader sets last, after it filled the block and read it
 * back: while MENU is 0 the pieces do what they did without the block. The generator refuses a rip-relative M_ operand.
 * The block also holds the descriptions of the rows of the tab "FGNG Graphics": GKEYS keys, lowest first, at M_GKEYS,
 * their text objects at M_GOBJECTS; the text piece bisects that list as it does the image's.
 *
 * Also NG's own: the pieces img_hook and qm_hook at the end, for the pause menu's image (pause_image). img_hook is
 * reached only by a hook at the game's texture lookup that the loader writes apart from the others, and only with
 * pause_image = 1 or 2; qm_hook only by a hook at the game's quad maker, written with img_hook's only with
 * pause_image = 2 and the scale armed (200 % in a release build; pause_image_scale above 100 in the debug build).
 */
    .intel_syntax noprefix
    .text

/* The game's text lookup, entered by a jump at its first byte; esi = the key. NG's keys get NG's text object; every
 * other key goes to the game's own code. The image's keys are one list of NKEYS, lowest first, with no padding. NKEYS_P2
 * is the largest power of two not above NKEYS: a first step picks the window of NKEYS_P2 keys to search, the first ones
 * (key NKEYS_P2 - 1 not below esi) or the last ones (start NKEYS - NKEYS_P2); then a bisection in log2(NKEYS_P2) steps
 * finds in it the first key not below esi, or the window's last key (each step looks at the last key of the lower half
 * it may skip), then one compare. Every key looked at is one of the list's. Only r10 and r11 change before the game's
 * code. The menu block's keys are one run: one compare, only while MENU is set; then, also only while MENU is set,
 * the block's list of the Graphics rows' descriptions (GKEYS keys from M_GKEYS, GKEYS_P2 the largest power of two not
 * above GKEYS), the same way as the image's list */
.macro bisect step
.if \step
    cmp     esi, dword ptr [r10 + r11 * 4 + (\step - 1) * 4]
    jbe     .Lbisect\@
    add     r11d, \step
.Lbisect\@:
    bisect  (\step / 2)
.endif
.endm
    .globl text_hook
text_hook:
    lea     r10, [rip + TEXT_KEYS]
    xor     r11d, r11d
.if NKEYS > NKEYS_P2
    cmp     esi, dword ptr [r10 + (NKEYS_P2 - 1) * 4]
    jbe     1f
    add     r11d, NKEYS - NKEYS_P2          /* the window of the last NKEYS_P2 keys */
1:
.endif
    bisect  (NKEYS_P2 / 2)
    cmp     esi, dword ptr [r10 + r11 * 4]
    je      2f
7:
.if MROWS
    mov     r10, qword ptr [rip + MENU]     /* the menu block: 0 = not filled yet */
    test    r10, r10
    jz      8f
    mov     r11d, esi
    sub     r11d, MKEY0
    cmp     r11d, MKEYS
    jae     3f
    shl     r11, 4
    lea     rax, [r10 + r11 + M_OBJECTS]
    ret
3:
.if GKEYS
    add     r10, M_GKEYS                    /* the block's list of the Graphics rows' descriptions */
    xor     r11d, r11d
.if GKEYS > GKEYS_P2
    cmp     esi, dword ptr [r10 + (GKEYS_P2 - 1) * 4]
    jbe     4f
    add     r11d, GKEYS - GKEYS_P2          /* the window of the last GKEYS_P2 keys */
4:
.endif
    bisect  (GKEYS_P2 / 2)
    cmp     esi, dword ptr [r10 + r11 * 4]
    jne     8f
    shl     r11d, 4
    lea     rax, [r10 + r11 + M_GOBJECTS - M_GKEYS]
    ret
.endif
8:
.endif
    push    rbp                             /* the game's first 8 bytes, then on in the game */
    mov     rbp, rsp
    push    r15
    push    r14
    jmp     GAME_TEXT_BACK
2:  shl     r11d, 4
    lea     rax, [rip + TEXT_OBJECTS]
    add     rax, r11
    ret

/* the text objects' functions: entry 2 hands the text over, the other seven answer 0 */
    .globl text_get
text_get:
    mov     rax, qword ptr [rdi + 8]
    mov     qword ptr [rdx + 0x18], rax
    mov     eax, 1
    ret
    .globl text_none
text_none:
    xor     eax, eax
    ret

/* the attribute object {table, row record}: has(this, esi = name) and get(this, esi = name) -> the field (the table's
 * get is attr_note below, which ends in attr_get) */
    .globl attr_has
attr_has:
    call    attr_get
    test    rax, rax
    setne   al
    ret
    .globl attr_get
attr_get:
    lea     rcx, [rip + FIELDS]
1:  mov     rdx, qword ptr [rcx]
    test    rdx, rdx
    jz      2f
    cmp     esi, dword ptr [rdx]
    je      3f
    add     rcx, 16
    jmp     1b
2:  xor     eax, eax
    ret
3:  mov     rax, qword ptr [rdi + 8]
    add     rax, qword ptr [rcx + 8]
    ret

/* NG's own, not in VI-Patch's caves: get of FGNG's rows, which notes the game's reset visit. Restore Default and Restore
 * All on the Settings screen reach the game's reset of a member (0x8C42830, then 0x8D4B090), which asks the member's
 * attribute object for the word GAME_RESET_NAME and writes nothing when the answer is not 0 (the call returns to
 * GAME_RESET_BACK). NG's field table leaves that word out, so attr_get answers 0 and the game resets the row to its
 * record's default (but for a row whose record has flag bit 4). That question, from that call alone, adds 1 to the
 * row's byte in RESETS (row i: its record's order is ROW_ORDER_FIRST - i); the loader reads them (loader/gametab.c
 * restores). Every question gets attr_get's answer */
    .globl attr_note
attr_note:
    cmp     esi, dword ptr [rip + GAME_RESET_NAME]
    jne     attr_get
    lea     rax, [rip + GAME_RESET_BACK]
    cmp     rax, qword ptr [rsp]
    jne     attr_get
    mov     rax, qword ptr [rdi + 8]
    mov     eax, dword ptr [rax + ROW_ORDER_AT]
    neg     eax
    add     eax, ROW_ORDER_FIRST
    cmp     eax, NROWS_ALL
    jae     attr_get
    lea     rcx, [rip + RESETS]
    inc     byte ptr [rcx + rax]
    jmp     attr_get

/* NG's own, not in VI-Patch's caves. The attribute object NG puts in place of the game's on a row of the tab "FGNG
 * Graphics": {this table, the game's object or 0, NG's answers}. NG's answers are a list of {the game's word with the
 * attribute's name, the answer, 0 or the one return address the answer is for}, ended by a 0 word. A question NG
 * answers gets NG's answer; every other question goes on to the game's own object, with every argument register as it
 * came (only rax, r10 and r11 change). So every reader sees the row as the game ships it, except for NG's answers. An
 * answer with a return address is given only to a call that returns there (the page question of the member add): no
 * other reader sees it. NG's answers: a hidden row's page, Anisotropic Filtering's u32 bound, and the description key of
 * a shown row whose member has none (graphics_titles.py GRAPHICS_DESC_ATTR). The game's table: 0 has, 8 get, 16 how
 * many attributes. */
    .globl ovr_has
ovr_has:
    xor     eax, eax                        /* the entry of the game's table: 0 has */
    jmp     1f
    .globl ovr_get
ovr_get:
    mov     eax, 8                          /* 8 get */
1:  mov     r10, qword ptr [rdi + 16]
2:  mov     r11, qword ptr [r10]
    test    r11, r11
    jz      5f
    cmp     esi, dword ptr [r11]
    jne     3f
    mov     r11, qword ptr [r10 + 16]
    test    r11, r11
    jz      4f
    cmp     r11, qword ptr [rsp]
    je      4f
3:  add     r10, 24
    jmp     2b
4:  test    eax, eax                        /* NG's answer: get gives it, has says 1 */
    mov     rax, qword ptr [r10 + 8]
    jnz     6f
    mov     eax, 1
6:  ret
5:  mov     rdi, qword ptr [rdi + 8]        /* not NG's: the game's object, or none */
    test    rdi, rdi
    jz      7f
    mov     r10, qword ptr [rdi]
    jmp     qword ptr [r10 + rax]
7:  xor     eax, eax
    ret
    .globl ovr_count
ovr_count:
    mov     rdi, qword ptr [rdi + 8]
    test    rdi, rdi
    jz      7b
    mov     rax, qword ptr [rdi]
    jmp     qword ptr [rax + 16]

/* Where the Settings tab list is built (called in place of mov rax,[r13]; mov rdi,r13, which it does at its end):
 * one tab object more, made as the game makes its own, and a second one, "FGNG Graphics" with the game's Graphics
 * page, while the loader has set GTAB. Only with FGNG's own tab (the loader leaves the site alone otherwise). */
    .globl tab_hook
tab_hook:
    push    rbx
    push    r12
    push    r14
    push    r15
    push    rsi
    push    rdx
    push    rcx
    push    r8
    push    r9
    push    r10
    push    r11                             /* 11 pushes: the stack is 16-byte aligned for the calls */
    mov     rax, qword ptr [rbp + TAB_FRAME_REMEMBERED]
    mov     ebx, dword ptr [rax]
    lea     r14, [rip + TABDEF]
    call    tab_one
    add     dword ptr [rip + TABS], eax
    cmp     dword ptr [rip + GTAB], 1            /* 1: the tab; 0 or 2 (turned off): none */
    jne     9f
    lea     r14, [rip + TABDEF2]
    call    tab_one
    add     dword ptr [rip + GTABS], eax
9:  pop     r11
    pop     r10
    pop     r9
    pop     r8
    pop     rcx
    pop     rdx
    pop     rsi
    pop     r15
    pop     r14
    pop     r12
    pop     rbx
    mov     rax, qword ptr [r13]
    mov     rdi, r13
    ret

/* one tab: r14 = its definition, ebx = the tab the menu remembers, r13 = the tab list; eax = 1 when it was added */
tab_one:
    sub     rsp, 8                          /* 16-byte stack for the calls */
    mov     r15d, dword ptr [r13 + TAB_LIST_CURRENT]
    mov     edi, TAB_OBJECT_BYTES
    call    GAME_ALLOC
    test    rax, rax
    jz      9f
    mov     r12, rax
    xor     ecx, ecx                        /* +0x00..+0x18 zero before the constructor, as the game's own tab code */
    mov     qword ptr [rax], rcx
    mov     qword ptr [rax + 8], rcx
    mov     qword ptr [rax + 0x10], rcx
    mov     rdi, rax
    call    GAME_TAB_CTOR
    lea     rax, [rip + GAME_TAB_VTABLE]
    mov     qword ptr [r12], rax
    mov     rsi, r14                        /* the definition into the object at +0x10 */
    lea     rdi, [r12 + 0x10]
    mov     ecx, TABDEF_BYTES / 8
    cld
    rep movsq
    cmp     ebx, r15d
    sete    byte ptr [r12 + 0x38]
    mov     rdi, r13
    mov     rsi, r12
    call    GAME_TAB_APPEND
    mov     eax, 1
9:  add     rsp, 8
    ret

/* Where a settings page takes its members (called in place of the game's call there, which it makes first): when
 * the page being built is FGNG's, FGNG's rows go in too, and the build is counted. Every page built is kept in
 * LAST_PAGE, and builds of the Graphics page are counted in GCALLS (the loader reads the row pool after them). */
    .globl reg_hook
reg_hook:
    push    rbx
    push    r14
    push    r15
    call    GAME_SETTINGS_INIT
    mov     r15, rax                        /* the original call's answer, given back at the end */
    mov     eax, dword ptr [r12 + CTX_R12_WORD]
    mov     dword ptr [rip + LAST_PAGE], eax
    cmp     eax, GRAPHICS_PAGE
    jne     3f
    inc     dword ptr [rip + GCALLS]
3:  cmp     eax, dword ptr [rip + PAGE]
    jne     2f
    mov     dword ptr [rip + CTX + 0x10], eax
    mov     qword ptr [rip + CTX + 0x18], r12
    lea     rbx, [rip + BLOCKS]
    mov     r14d, NROWS
1:  lea     rdi, [rip + CTX]
    mov     rsi, rbx
    call    GAME_MEMBER_ADD
    add     rbx, BLOCK_BYTES
    dec     r14d
    jnz     1b
.if MROWS
    mov     rbx, qword ptr [rip + MENU]     /* the menu block's rows, after the image's: 0 = not filled yet */
    test    rbx, rbx
    jz      4f
    add     rbx, M_BLOCKS
    mov     r14d, MROWS
5:  lea     rdi, [rip + CTX]
    mov     rsi, rbx
    call    GAME_MEMBER_ADD
    add     rbx, BLOCK_BYTES
    dec     r14d
    jnz     5b
    inc     dword ptr [rip + MCALLS]
4:
.endif
    inc     dword ptr [rip + CALLS]
2:  mov     rax, r15
    pop     r15
    pop     r14
    pop     rbx
    ret

/* NG's own, not in VI-Patch's caves. The game's texture lookup 0x8CF0D10 (rdx = a dictionary's u64 key, ecx = a
 * texture's u32 hash, esi = flags, rdi = the image maker's object, xmm0 = the rectangle), entered by a jump at its
 * first byte that the loader writes only with pause_image = 1 or 2 (loader/gametab.c). Only the pause menu's VI (the
 * key IMG_KEY with the hash IMG_HASH) is NG's; every other request goes on into the game's own code with every
 * register as it came, but r10 (which the game's third instruction sets at once) and the flags (which the game sets
 * before it reads them). IMG_SEEN counts NG's requests, and IMG_FROM keeps the return address of the last one (which
 * of the lookup's calls asked). IMG_MODE 1, the proof: the hash becomes IMG_ICON, one of the same dictionary's icons,
 * and the game's own lookup goes on with it. IMG_MODE 2: NG's texture object (IMG_OBJ; 0 = not ready) goes to the
 * game's image maker as the game's own tail at 0x8CF0DF2 sends a texture it found (the same two instructions first),
 * with no store slot (0x3FFFFF), so no reference of the game's dictionary is taken. IMG_MODE 3 (the quad's scale,
 * every release build; pause_image_scale in the debug build): the same answer, and every request for the VI first sets IMG_FILL to 0; when a request it answers
 * returns to GAME_QUAD_BACK (the draw command's quad, path D) it keeps path D's fill style from that caller's own frame
 * in IMG_FILL, the gate of qm_hook below, and for the line pause_image_trace= the caller's return address in IMG_CALLER
 * and a copy of the frame's 0x30 bytes from [rbp - IMG_FRAME_UNDER] in IMG_FRAME (rbp is still the caller's: the
 * jump at the lookup's first byte comes before its push rbp). It scales nothing itself: every build of the quad goes
 * through the quad maker, where qm_hook scales it. That part uses r11 and ymm1 only: r11 the image maker never names,
 * ymm1 the next instruction sets whole (a VEX instruction on xmm1 clears its upper half). Mode 2 runs the same
 * instructions as before the scale was made. Any other IMG_MODE, or no object yet: the game's own
 * lookup. IMG_ANSWERED counts the answers. The game's first three instructions are made again here: the mov names the
 * store's bucket count by its address, so its displacement is made for the place the code is put (the same bytes
 * elsewhere would read another word) */
    .globl img_hook
img_hook:
    cmp     ecx, IMG_HASH
    jne     8f
    movabs  r10, IMG_KEY
    cmp     rdx, r10
    jne     8f
    lock inc dword ptr [rip + IMG_SEEN]
    mov     r10, qword ptr [rsp]            /* who asked: the return address */
    mov     qword ptr [rip + IMG_FROM], r10
    mov     r10d, dword ptr [rip + IMG_MODE]
    cmp     r10d, 1
    jne     2f
    mov     ecx, IMG_ICON
    lock inc dword ptr [rip + IMG_ANSWERED]
    jmp     8f
2:  cmp     r10d, 2
    jne     3f
    mov     r10, qword ptr [rip + IMG_OBJ]
    test    r10, r10
    jz      8f
5:  lock inc dword ptr [rip + IMG_ANSWERED]
    mov     ecx, esi                        /* the game's tail from 0x8CF0DF2 */
    vshufpd xmm1, xmm0, xmm0, 1
    mov     rsi, r10
    xor     edx, edx
    xor     r9d, r9d
    mov     r8d, 0x3FFFFF                   /* no store slot: NG's object is no dictionary's */
    jmp     GAME_IMG_MAKE
8:  push    rbp                             /* the game's first 9 bytes, then on in the game */
    push    rbx
    mov     r10d, dword ptr [rip + GAME_TXD_COUNT]
    jmp     GAME_IMG_BACK
/* IMG_MODE 3, after the way back so that the jumps of modes 0 to 2 stay as short as they were */
3:  cmp     r10d, 3
    jne     8b
    and     qword ptr [rip + IMG_FILL], 0   /* no fill for qm_hook until this request is answered on path D */
    mov     r10, qword ptr [rip + IMG_OBJ]
    test    r10, r10
    jz      8b
    lea     r11, [rip + GAME_QUAD_BACK]
    cmp     qword ptr [rsp], r11
    jne     5b                              /* another path: answered, nothing kept */
    mov     r11, qword ptr [rbp + 8]        /* path D's caller */
    mov     qword ptr [rip + IMG_CALLER], r11
    vmovups ymm1, ymmword ptr [rbp - IMG_FRAME_UNDER]
    vmovups ymmword ptr [rip + IMG_FRAME], ymm1
    vmovups xmm1, xmmword ptr [rbp - IMG_FRAME_UNDER + 0x20]
    vmovups xmmword ptr [rip + IMG_FRAME + 0x20], xmm1
    mov     r11, qword ptr [rbp - IMG_FILL_UNDER]
    mov     qword ptr [rip + IMG_FILL], r11
    jmp     5b

/* NG's own, not in VI-Patch's caves. The game's quad maker 0x137C420 (rdi the heap's owner, rsi = &{u32, fill style},
 * rdx = &(width, height), two f32 the caller owns and reads no more), entered by a jump at its first byte that the
 * loader writes only with pause_image = 2 and the scale armed (IMG_MODE 3). A call passes the gate when IMG_MODE
 * is 3, its fill is the one img_hook kept from path D's answer (IMG_FILL), and that fill's image is of the class the
 * image maker makes for a whole texture (GAME_IMG_VTABLE) with NG's texture's size (IMG_WH_TEXELS at +IMG_SIZE_AT): then
 * the width and height are multiplied by IMG_SCALE in place, so the quad and the image fitted onto it grow together, and
 * it is counted in IMG_SCALED with its return address (QM_FROM) and its size before the scale (QM_WH). A call with that
 * fill and another image is counted in QM_MISS. The reads are the game's own next reads ([rsi + 8], the fill's +0x10, the
 * image's table) and the image's size, which its class's slot 6 reads. Every call then goes on into the game's code
 * with the game's first three instructions made here. Only rax, r11, xmm0, xmm1 and the flags change, which the game
 * sets before it reads them (and the image's slot 7, which it calls first, reads no xmm register) */
    .globl qm_hook
qm_hook:
    cmp     dword ptr [rip + IMG_MODE], 3
    jne     9f
    mov     rax, qword ptr [rsi + 8]
    cmp     rax, qword ptr [rip + IMG_FILL]
    jne     9f
    mov     rax, qword ptr [rax + 0x10]
    test    rax, rax
    jz      9f
    lea     r11, [rip + GAME_IMG_VTABLE]
    cmp     qword ptr [rax], r11
    jne     7f
    movabs  r11, IMG_WH_TEXELS
    cmp     qword ptr [rax + IMG_SIZE_AT], r11
    jne     7f
    lock inc dword ptr [rip + IMG_SCALED]
    mov     r11, qword ptr [rsp]
    mov     qword ptr [rip + QM_FROM], r11
    vmovq   xmm0, qword ptr [rdx]
    vmovq   qword ptr [rip + QM_WH], xmm0
    vbroadcastss xmm1, dword ptr [rip + IMG_SCALE]
    vmulps  xmm0, xmm0, xmm1
    vmovq   qword ptr [rdx], xmm0
    jmp     9f
7:  lock inc dword ptr [rip + QM_MISS]
9:  push    rbp                             /* the game's first 6 bytes, then on in the game */
    mov     rbp, rsp
    push    r15
    jmp     GAME_QM_BACK
