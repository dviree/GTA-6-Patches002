/* station.c -- code that runs in the game for the Custom radio station (payload/station.h installs it).
 *
 * From Leonida Enhanced Edition (lowbit, https://github.com/lowbit/leonida-enhanced-edition): src/radioinject/ri.c,
 * src/asm/ri_stay.asm, blank2.asm and the name capture, built on VI-Patch's radio inject (ZiZc3,
 * https://github.com/ZiZc3/VI-Patch). Changed here: one station only, all of it in one piece that can be put anywhere
 * in the free code area (tools/station.py keeps a list of what to adjust), the name hook stays in and works without
 * the LEONIDA tab.
 *
 *   st_gen    the game's wave player vtable, slot 0: runs the game's own GenerateFrame, then puts 256 frames of our
 *             music over the channels of the player that carries our station
 *   st_stay   vehicle radio vtable, slot 0x20 "must this radio leave its station?": never for ours
 *   st_track  "current track of a station": none for ours, so the hidden station's own songs are not shown
 *   st_name   the game's text lookup: the name of our station becomes "VIREE VI"
 *
 * The code area can only be executed, not read: no constants in memory (K() = immediates). */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
typedef short s16;

#define NFR  65536u                 /* ring frames (stereo int16), 1.36 s; the player knows this layout */
#define BLK  0xC00u                 /* block: 256 float L, 256 float R, 256 float mono */
#define MAGIC 0x44415249u           /* "IRAD" */

struct RS {                         /* the first 0x50 bytes are shared with the player (vi-radio.elf) */
    u64 mallocfn, ring;             /* +00 the game's malloc; +08 block + NFR frames, made by the first call */
    u32 wpos, rpos;                 /* +10 frames written (player); +14 frames played */
    u32 target, clock;              /* +18 our station's sound id, 0xFFFF = none; +1c last mixer tick */
    float gain;                     /* +20 player: volume / 32768 */
    u32 hr, lock, ver;              /* +24 headroom of the wave last used; +28 malloc done once; +2c MAGIC */
    u32 calls, hits, under, allocs; /* +30 */
    u32 flushreq, flushseen;        /* +40 player: ++ = drop what is queued (next / previous) */
    u32 frames, lastch;             /* +48 */
    u8  pad[0x28];
    u64 station;                    /* +78 our station object, 0 = none */
    u32 key, seen, cand, since, prev, pseen;   /* +80 which wave player has the music */
    u32 stays, names;               /* +98 */
};
extern volatile struct RS RIST __attribute__((visibility("hidden")));
extern u64 AUDG __attribute__((visibility("hidden")));     /* audio globals, +0x1548 = mixer tick */
extern u64 OUTG __attribute__((visibility("hidden")));     /* +0x28 = mixer channel buffers */
extern u8 GENF(void *wp) __attribute__((visibility("hidden")));
#define HOLD 64u                    /* ticks (0.34 s) a new player renders before it takes over from a live old one */

static inline float K(u32 bits) { float f; __asm__("movd %1, %0" : "=x"(f) : "r"(bits)); return f; }

/* 10^(h / 20): each game track has its own level (headroom h in dB, wave player +0xEC) and the game plays the voice at
 * the inverse. Outside -8..+8 dB: 1. */
static inline float hr_gain(u32 hb) {
    if ((hb & 0x7fffffffu) > 0x41000000u) hb = 0;
    float y = K(hb) * K(0x3bebc8e3u), one = K(0x3f800000u), p = (y * K(0x3f000000u) + one) * y + one;
    p *= p; p *= p; p *= p;
    return p * p;
}

u8 st_gen(u8 *wp) {
    u8 r = GENF(wp);
    volatile struct RS *s = &RIST;
    if (s->ver != MAGIC) return r;
    s->calls++;
    u8 *ring = (u8 *)s->ring;
    if (!ring) {
        if (s->mallocfn && !__atomic_exchange_n(&s->lock, 1u, __ATOMIC_ACQ_REL)) {
            void *p = ((void *(*)(u64))s->mallocfn)(BLK + NFR * 4u);
            s->allocs++;
            if (p) s->ring = (u64)p;
        }
        return r;
    }
    u32 id = *(const u16 *)(wp + 0x34);
    if (!r || id == 0xFFFFu || id != (u16)s->target) return r;
    u64 g = AUDG, o = OUTG;
    if (!g || !o) return r;
    u64 ob = *(const u64 *)(o + 0x28);
    if (!ob) return r;
    u32 clk = *(const volatile u32 *)(g + 0x1548), old = s->clock;
    float *blk = (float *)ring;
    if (clk != old && __atomic_compare_exchange_n(&s->clock, &old, clk, 0, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {
        u32 w = s->wpos, rp = s->rpos;
        if (s->flushreq != s->flushseen) { s->flushseen = s->flushreq; rp = w; }
        u32 avail = w - rp;
        if (avail > NFR) { rp = w; avail = 0; }             /* the player restarted: start fresh */
        float gn = s->gain, half = K(0x3f000000u);
        int ok = avail >= 256;
        if (!ok) gn = K(0);                                 /* nothing queued: silence, never the game's song */
        const s16 *src = (const s16 *)(ring + BLK);
        for (u32 k = 0; k < 256; k++) {
            u32 j = ((rp + k) & (NFR - 1)) * 2;
            float l = (float)src[j] * gn, rr = (float)src[j + 1] * gn;
            blk[k] = l; blk[256 + k] = rr; blk[512 + k] = (l + rr) * half;
        }
        if (ok) { rp += 256; s->frames++; } else s->under++;
        s->rpos = rp;
    }
    /* At a song change of its own the station runs two wave players for about a second: only one gets the music */
    int silent = 0;
    u32 hb = *(const u32 *)(wp + 0xEC), key = (u32)(u64)wp, alive = s->key && clk - s->seen <= 1;
    if (key == s->key) {
        s->seen = clk;
        if (s->prev && clk - s->pseen > 1) s->prev = 0;
    } else if (!alive) {
        s->key = key; s->seen = clk; s->cand = 0; s->prev = 0;
    } else if (key == s->prev) {
        s->pseen = clk; silent = 1;
    } else {
        if (key != s->cand) { s->cand = key; s->since = clk; }
        if (clk - s->since < HOLD || s->seen == clk) silent = 1;
        else { s->prev = s->key; s->pseen = s->seen; s->key = key; s->seen = clk; s->cand = 0; }
    }
    if (!silent) s->hr = hb;
    float hg = silent ? K(0) : hr_gain(hb);
    u32 ch = *(const u16 *)(wp + 0x78);
    if (ch > 8) ch = 8;
    for (u32 i = 0; i < ch; i++) {
        u32 slot = *(const u16 *)(wp + 8 + 2 * i);
        if (slot == 0xFFFF) continue;
        const float *c = blk + (ch == 1 ? 512 : (i & 1) * 256);
        float *out = (float *)(ob + (u64)slot * 0x400);
        for (u32 k = 0; k < 256; k++) out[k] = c[k] * hg;
    }
    s->lastch = ch;
    s->hits++;
    return r;
}

__asm__(
".globl st_stay, st_track, st_name\n"
".hidden RIST, STAYF, TRACK_BACK, NAME_BACK, GTEXT\n"
".balign 16\n"
"st_stay:\n"                         /* rsi = station */
"    push %rbp\n    mov %rsp, %rbp\n    push %rbx\n    push %rax\n"
"    mov %rsi, %rbx\n"
"    call STAYF\n"
"    test %al, %al\n    jz 1f\n"
"    mov RIST+0x78(%rip), %rcx\n"
"    test %rcx, %rcx\n    jz 1f\n"
"    cmp %rcx, %rbx\n    jne 1f\n"
"    incl RIST+0x98(%rip)\n"
"    xor %eax, %eax\n"
"1:  add $8, %rsp\n    pop %rbx\n    pop %rbp\n    ret\n"
".balign 16\n"
"st_track:\n"                        /* rdi = station */
"    mov RIST+0x78(%rip), %rax\n"
"    test %rax, %rax\n    jz 1f\n"
"    cmp %rax, %rdi\n    jne 1f\n"
"    xor %eax, %eax\n    ret\n"
"1:  push %rbp\n    mov %rsp, %rbp\n    push %r14\n    push %rbx\n"   /* the 7 bytes that were there */
"    jmp TRACK_BACK\n"
".balign 16\n"
"st_name:\n"                         /* esi = text key; returns the text object {vtable, char *} */
"    cmp $0xfd094486, %esi\n    jne 9f\n"
"    sub $8, %rsp\n    call 9f\n    add $8, %rsp\n"
"    test %rax, %rax\n    jz 3f\n"
"    push %rcx\n    push %rdx\n"
"    lea GTEXT(%rip), %rcx\n"
"    cmp %rcx, (%rax)\n    jne 2f\n"
"    mov 8(%rax), %rdx\n"
"    test %rdx, %rdx\n    jz 2f\n"
"    xor %ecx, %ecx\n"
"1:  cmpb $0, (%rdx,%rcx)\n    je 2f\n"         /* room for 8 letters */
"    inc %ecx\n    cmp $8, %ecx\n    jb 1b\n"
"    movabs $0x4956204545524956, %rcx\n"        /* "VIREE VI" */
"    cmp %rcx, (%rdx)\n    je 2f\n"
"    movb $0, 8(%rdx)\n"
"    mov %rcx, (%rdx)\n"
"    incl RIST+0x9c(%rip)\n"
"2:  pop %rdx\n    pop %rcx\n"
"3:  ret\n"
"9:  push %rbp\n    mov %rsp, %rbp\n    push %r15\n    push %r14\n"   /* the 8 bytes that were there */
"    jmp NAME_BACK\n");
