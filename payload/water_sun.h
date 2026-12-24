/* SPDX-License-Identifier: GPL-3.0-or-later
 * water_sun.h -- Water Sun Fix: the sun's path on water dims when clouds cover the sun. The fix is GTA6-Water-Sun-Fix
 * 1.0.0 by Diner0l (github.com/Diner0l/GTA6-Water-Sun-Fix): its four shader sites, write order and checks. The sliced
 * search and the clean-up follow the port in Leonida Enhanced Edition (lowbit), src/water_sun.h at 976b991.
 *
 * The four water shaders get the sun's shadow and how much of the sun the clouds leave; the game uses the second only
 * to widen the highlight. One 8-byte instruction becomes its 4-byte form and the freed 4 bytes hold
 * shadow = shadow * cloud. The shaders are game data in the GPU's memory, so they are found by their exact 32 bytes;
 * nothing is written until all four are found. Searched in slices from the main loop.
 *
 * XP_WS_MARK_PATH holds "<game pid> <1 = patched less than 60 s ago>" while shaders may be patched: a restarted ELF
 * then knows, and a game that died within the 60 s turns the fix off (it crashed the game on one console once). */
#include "core/ptwalk.h"

#ifndef XP_WS_MARK_PATH
#define XP_WS_MARK_PATH XP_DATA_DIR "/water_sun.mark"
#endif
#define WS_N       4
#define WS_CHUNK   0x40000u
#define WS_PAGE    0x4000u    /* the game's smallest mapping */
#define WS_SLICE   60ul       /* ms of searching per round of the main loop (200 ms) */
#define WS_START   30000ul    /* ms after the attach: the shaders are loaded by then */
#define WS_CHECK   15000ul    /* ms between two looks at the patched sites */
#define WS_TELL    6          /* full searches without a result before it is called not found */
#define WS_GUARD   60000ul

/* 16 bytes before the site, the site (8), 8 after; the site's new bytes */
static const struct { uint8_t sig[32], fixed[8]; } WS_DEF[WS_N] = {
    {{0x6a,0x06,0x86,0x86,0x03,0x00,0x41,0xd5,0x12,0x07,0xae,0x01,0x24,0x04,0xea,0xbe,0xf9,0x00,0x39,0x7c,0x03,0x00,0x06,0x86,0x1e,0x00,0x88,0xbf,0x3f,0x07,0x08,0x06}, {0x11,0x25,0x22,0x10,0x80,0x06,0x32,0x7c}},
    {{0x6a,0x06,0x86,0x86,0x00,0x00,0x41,0xd5,0x21,0x01,0xae,0x01,0x0c,0x04,0xea,0xbe,0xf9,0x00,0x39,0x7c,0x00,0x00,0x06,0x86,0x1e,0x00,0x88,0xbf,0x23,0x01,0x02,0x06}, {0x20,0x43,0x40,0x10,0x80,0x00,0x32,0x7c}},
    {{0x6a,0x06,0x86,0x86,0x05,0x00,0x41,0xd5,0x0f,0x0b,0xae,0x01,0x32,0x04,0xea,0xbe,0xf9,0x00,0x39,0x7c,0x05,0x00,0x06,0x86,0x1e,0x00,0x88,0xbf,0x0d,0x0b,0x0c,0x06}, {0x0e,0x1f,0x1c,0x10,0x80,0x0a,0x32,0x7c}},
    {{0x6a,0x06,0x86,0x86,0x00,0x00,0x41,0xd5,0x11,0x01,0xae,0x01,0x06,0x04,0xea,0xbe,0xf9,0x00,0x39,0x7c,0x00,0x00,0x06,0x86,0x1e,0x00,0x88,0xbf,0x20,0x01,0x02,0x06}, {0x10,0x23,0x20,0x10,0x80,0x00,0x32,0x7c}},
};
/* the game's GPU heaps: the part the shaders were found in first, then all of it */
static const uint64_t WS_RANGE[2][2] = { {0x1068000000ull, 0x1076000000ull}, {0x1060000000ull, 0x10f4c00000ull} };

static struct {
    uint32_t pid;
    uint64_t space;                /* the game's page tables at the attach */
    int on, done, mark, armed;     /* mark: shaders may be patched (file on disk) */
    int n, more, range, tries, seen, back, bad;
    uint64_t at;                   /* where the search goes on, 0 = start a new one */
    unsigned long since, next, t0, armed_ms;
    struct { int k; uint64_t at; } site[32];
} ws;

/* Never through the page tables of a game that closed. */
static int ws_gone(void) { return !g_running || !ws.space || ptwalk_space(ws.pid) != ws.space; }
static int ws_rd(uint64_t a, void *o, uint32_t n) { return ptwalk_read_in(ws.space, a, o, n); }

/* 0 = the game's bytes, 1 = ours, 2 = halfway between the two writes, -1 = anything else */
static int ws_form(int k, const uint8_t *b) {
    const uint8_t *orig = WS_DEF[k].sig + 16, *fixed = WS_DEF[k].fixed;
    if (!memcmp(b, fixed, 8)) return 1;
    if (memcmp(b, orig, 4)) return -1;
    return !memcmp(b + 4, orig + 4, 4) ? 0 : !memcmp(b + 4, fixed + 4, 4) ? 2 : -1;
}
static int ws_state(int k, uint64_t at) {
    uint8_t b[8];
    return ws_gone() || ws_rd(at, b, sizeof(b)) ? -1 : ws_form(k, b);
}
static int ws_put(uint64_t at, const uint8_t *v) {
    uint8_t c[4];
    return ws_gone() || ptwalk_write(ws.pid, at, v, 4) != PTWALK_OK || ws_rd(at, c, 4) || memcmp(c, v, 4) ? -1 : 0;
}
/* The GPU can run the shader between the two writes: second half first on the way in, last on the way out (the other
 * order would leave an instruction that overwrites the shader's saved exec mask). */
static int ws_set(int k, uint64_t at, int on) {
    const uint8_t *orig = WS_DEF[k].sig + 16, *fixed = WS_DEF[k].fixed;
    int st = ws_state(k, at);
    if (st < 0) return -1;
    if (st == on) return 0;
    return on ? ws_put(at + 4, fixed + 4) || ws_put(at, fixed) : ws_put(at, orig) || ws_put(at + 4, orig + 4);
}
static int ws_all(int on) {
    int bad = 0;
    for (int i = 0; i < ws.n; i++) bad |= ws_set(ws.site[i].k, ws.site[i].at, on);
    return bad ? -1 : 0;
}

static int ws_mark(int armed) {
    FILE *f = fopen(XP_WS_MARK_PATH, "w");
    if (!f) return -1;
    int bad = fprintf(f, "%u %d\n", ws.pid, armed) < 0;
    if (fclose(f) || bad) return -1;
    ws.mark = 1;
    return 0;
}

static void ws_look(const uint8_t *buf, uint64_t base) { /* one chunk plus the 32 bytes after it */
    for (uint32_t o = 0; o < WS_CHUNK; o += 4) {
        const uint8_t *b = buf + o;
        int k = 0, st;
        uint64_t at = base + o + 16;
        if (b[0] != 0x6a || b[1] != 0x06 || b[2] != 0x86 || b[3] != 0x86) continue;
        for (; k < WS_N; k++)
            if (!memcmp(b, WS_DEF[k].sig, 16) && !memcmp(b + 24, WS_DEF[k].sig + 24, 8) && ws_form(k, b + 16) >= 0) break;
        if (k == WS_N || (st = ws_state(k, at)) < 0) continue;
        if (!ws.on) { if (st) { if (ws_set(k, at, 0)) ws.bad++; else ws.back++; } continue; }
        if (ws.n == (int)(sizeof(ws.site) / sizeof(ws.site[0]))) { ws.more++; continue; }
        ws.site[ws.n].k = k; ws.site[ws.n++].at = at;
        ws.seen |= 1 << k;
        logmsg("INFO", "water_sun_fix: shader %d at 0x%llx", k, (unsigned long long)at);
    }
}

static int ws_search(void) { /* 1 = a whole search is finished */
    static uint8_t buf[WS_CHUNK + 32];
    unsigned long t0 = elapsed_ms();
    if (!ws.at) { ws.n = ws.more = ws.seen = ws.range = ws.back = ws.bad = 0; ws.at = WS_RANGE[0][0]; ws.t0 = t0; }
    do {
        int any;
        if (ws.at >= WS_RANGE[ws.range][1]) {
            if (ws.range || (ws.on && ws.seen == (1 << WS_N) - 1)) { ws.at = 0; return 1; }
            ws.at = WS_RANGE[++ws.range][0];
        }
        if (ws.range && ws.at == WS_RANGE[0][0]) ws.at = WS_RANGE[0][1]; /* looked at first */
        if (ws_gone()) return 0;
        any = !ws_rd(ws.at, buf, sizeof(buf));
        if (!any)
            for (uint32_t o = 0, c; o < sizeof(buf); o += c) { /* page by page, zeros where nothing is mapped */
                c = sizeof(buf) - o < WS_PAGE ? (uint32_t)sizeof(buf) - o : WS_PAGE;
                if (ws_rd(ws.at + o, buf + o, c)) memset(buf + o, 0, c); else any = 1;
            }
        if (any) ws_look(buf, ws.at);
        ws.at += WS_CHUNK;
    } while (elapsed_ms() - t0 < WS_SLICE);
    return 0;
}

static void ws_attach(uint32_t pid, unsigned long now) {
    unsigned p = 0;
    int armed = 0;
    FILE *f = fopen(XP_WS_MARK_PATH, "r");
    memset(&ws, 0, sizeof(ws));
    ws.pid = pid; ws.since = now;
    if (!f) return;
    if (fscanf(f, "%u %d", &p, &armed) != 2) p = 0;
    fclose(f);
    if (p == pid) { ws.mark = 1; return; } /* this ELF was started again: the same game */
    remove(XP_WS_MARK_PATH);
    if (!armed || !g_water) return;
    g_water = 0;
    config_save();
    logmsg("WARN", "CrashGuard 60s: game died within 60 s of water_sun_fix last time -> water_sun_fix=0 (set it back to 1 in config.txt to retry)");
    notify_raw("VIREE VI | CrashGuard: game crashed last time, Water Sun Fix turned off");
}

static void ws_tick(uint32_t pid, unsigned long now) {
    if (ws.pid != pid) ws_attach(pid, now);
    if ((int)g_water != ws.on) {
        int all = 0;
        if (ws.on) all = !ws.at && ws.done && !ws_all(0);
        if (ws.mark) ws_mark(0); /* turned off by hand: no crash to blame */
        if (all) logmsg("INFO", "water_sun_fix: off, %d place(s) put back", ws.n);
        ws.on = (int)g_water;
        ws.done = ws.armed = ws.n = ws.tries = ws.seen = 0;
        ws.at = 0; ws.next = 0;
    }
    if (ws.armed && now - ws.armed_ms >= WS_GUARD) { ws_mark(0); ws.armed = 0; }
    if ((!ws.on && !ws.mark) || now < ws.next || now - ws.since < WS_START) return;
    if (!ws.space && !(ws.space = ptwalk_space(pid))) { ws.next = now + 5000ul; return; }
    if (!ws.on) {
        /* off, but a shader the game moved, or one an earlier run of this ELF patched, can still have our bytes:
         * done after one whole search without any */
        if (!ws_search()) return;
        ws.tries++;
        logmsg("INFO", "water_sun_fix: off, search %d: %d put back, %d not", ws.tries, ws.back, ws.bad);
        if (!ws.back && !ws.bad) { remove(XP_WS_MARK_PATH); ws.mark = 0; }
        else ws.next = now + (ws.tries < WS_TELL ? 5000ul : 300000ul);
        return;
    }
    if (ws.done) {
        ws.next = now + WS_CHECK;
        if (!ws_all(1) || ws_gone()) return;
        logmsg("INFO", "water_sun_fix: a shader moved: searching again");
        ws.done = ws.tries = 0; ws.next = now + 5000ul;
        return;
    }
    if (!ws_search()) return;
    ws.tries++;
    int n = 0;
    for (int k = 0; k < WS_N; k++) n += ws.seen >> k & 1;
    logmsg("INFO", "water_sun_fix: search %d: %d of %d shaders, %d place(s), %d more left alone, %lu ms", ws.tries, n, WS_N, ws.n,
           ws.more, elapsed_ms() - ws.t0);
    if (n == WS_N && !ws_mark(1)) {
        ws.armed = 1; ws.armed_ms = now;
        if (!ws_all(1)) {
            ws.done = 1; ws.next = now + WS_CHECK;
            logmsg("OK", "water_sun_fix: on");
            return;
        }
        ws_all(0); /* never only some of them */
    }
    ws.next = now + (ws.tries < WS_TELL ? 20000ul : 300000ul);
    if (ws.tries == WS_TELL) logmsg("WARN", "water_sun_fix: could not be put in this game (%d of %d shaders)", n, WS_N);
}
