/* station.h -- your music as a station on the car radio's wheel (config radio_station, on by default; needs songs).
 *
 * From Leonida Enhanced Edition 1.2.0 / 2.1.1 by lowbit (https://github.com/lowbit/leonida-enhanced-edition),
 * built on VI-Patch by ZiZc3 (https://github.com/ZiZc3/VI-Patch): its "radio inject". The game has a hidden station
 * (hash 0xFD094486, "Thrillbilly Mud Club Radio") that is unlocked onto the wheel; the player (vi-radio.elf) writes
 * the music into a ring in the game's memory and asm/station.c gives it to the game's own wave player, so the
 * game's volume, muffling and radio buttons act on it like on any station.
 *
 * Before anything is written every place must hold the game's own code (or ours from an earlier copy of this ELF).
 * Turned off, or when this ELF ends, the places get the game's code back and the station is hidden again; our code
 * stays where it is, unused, because a game thread may still be in it.
 * If the station cannot be set up the player is started the usual way (its own sound output). Included by radio.h. */
#include "station_code.h"

#ifndef XP_ST_GUARD_PATH
#define XP_ST_GUARD_PATH XP_DATA_DIR "/station.guard"
#endif
#define ST_SEL(o, n) (B3 ? (n) : (o))
#define ST_RS     ST_SEL(0x0e7c6e00u, 0x0e6e2e00u) /* struct RS in asm/station.c */
#define ST_RADIO  ST_SEL(0x0dcec6c0u, 0x0dc08a10u) /* ptr: the game's radio */
#define ST_PED    ST_SEL(0x0dcdbcb0u, 0x0dbf8000u) /* ptr: player character, 0 while loading */
#define ST_PAD_LO ST_SEL(0x08f692e0u, 0x08ec92e0u) /* free code area */
#define ST_PAD_HI ST_SEL(0x08f6c000u, 0x08ecc000u)
#define ST_PLACE  ST_SEL(0x08f6b000u, 0x08ecb900u) /* our first choice in it */
#define ST_MAGIC  0x44415249u
#define ST_HASH   0xfd094486u
#define ST_DONOR  0x914c61b6u /* hidden station whose icon is borrowed */
#define ST_FX     0x0020283cu /* the station's effect: plays the left side on both */
#define ST_TRIES  30 /* one every 10 s: a long loading screen shows only part of the list */

/* the four places in the game: pointers in tables (8 bytes) or the first bytes of a function */
struct st_hook { const char *name; uint32_t at[2]; uint32_t orig_fn[2]; uint32_t len, code; uint8_t orig[8]; int must; };
static const struct st_hook ST_HOOKS[4] = {
    { "wave player", { 0x0a395598u, 0x0a2f1688u }, { 0x006049f0u, 0x005cc5e0u }, 8, ST_AT_GEN, { 0 }, 1 },
    { "car radio", { 0x0a350fc0u, 0x0a2ad0b0u }, { 0x01715b40u, 0x0189ca20u }, 8, ST_AT_STAY, { 0 }, 0 },
    { "song line", { 0x01b482b0u, 0x00f9c0b0u }, { 0, 0 }, 7, ST_AT_TRACK, { 0x55,0x48,0x89,0xe5,0x41,0x56,0x53 }, 0 },
    { "name", { 0x01f6b340u, 0x01e19c40u }, { 0, 0 }, 8, ST_AT_NAME, { 0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56 }, 0 },
};

enum { ST_OFF, ST_WAIT, ST_ON, ST_FAIL };
static struct {
    uint32_t pid;
    volatile int state;
    const char *volatile why;
    uint32_t cave, in;                    /* RVA of our code; bit per hook that is in */
    uint64_t obj, station, asset, own;    /* the game's radio, our station, its settings; own: whose values are kept below */
    uint32_t cnt, wheel, stable, tries, fixes;
    uint32_t badw, badh, found;           /* last search: entries not readable (on the wheel, hidden), ours found */
    uint32_t fl, ord, fx;                 /* the station's own values */
    uint64_t icon_at, icon;
    uint16_t sid;
    int have, heard, guard, nomusic;
    unsigned long t1, tguard, tlog;
} st;

static int st_rd(uint64_t a, void *o, uint32_t n) { return proc_read(st.pid, a, (uint8_t *)o, n); }
static int st_wr(uint64_t a, const void *d, uint32_t n) { return proc_write(st.pid, a, (const uint8_t *)d, n); }
/* any address: the stations' settings are packed records at odd addresses (console 2026-12-24: 141 stations, none accepted) */
static int st_ptr(uint64_t p) { return p >= 0x10000u && p < 0x800000000000ull; }
static int st_rdp(uint64_t a, uint64_t *p) { return st_rd(a, p, 8) || !st_ptr(*p); }

static int rd_music(void);

/* the station is wanted and has not failed in this game */
static int st_wanted(void) { return g_station && st.state != ST_FAIL; }

static const char *st_text(void) {
    return !g_station ? "off" : st.state == ST_FAIL ? st.why : st.state == ST_ON ? (st.heard ? "playing" : "ready") : st.nomusic ? "nomusic" : "waiting";
}

static void st_code(uint32_t cave, uint8_t out[ST_CODE_LEN]) {
    memcpy(out, ST_CODE, ST_CODE_LEN);
    for (size_t i = 0; i < sizeof(ST_FIX) / sizeof(ST_FIX[0]); i++) put32(out + ST_FIX[i].off, ST_FIX[i].to[B3] - (cave + ST_FIX[i].off));
}

/* what a place holds with the game's own code (ours = 0) or with ours */
static void st_hook_bytes(uint64_t base, const struct st_hook *h, int ours, uint8_t b[8]) {
    if (h->len == 8 && h->orig_fn[0]) {
        uint64_t v = base + (ours ? st.cave + h->code : h->orig_fn[B3]);
        memcpy(b, &v, 8);
        return;
    }
    memcpy(b, h->orig, 8);
    if (!ours) return;
    b[0] = 0xe9;
    put32(b + 1, st.cave + h->code - (h->at[B3] + 5));
    memset(b + 5, 0x90, 3);
}

/* One place, written while the game stands still. 0 = it holds what it should. */
static int st_hook_put(uint64_t base, const struct st_hook *h, int ours) {
    uint8_t want[8], cur[8];
    st_hook_bytes(base, h, ours, want);
    if (st_wr(base + h->at[B3], want, h->len) || st_rd(base + h->at[B3], cur, h->len)) return -1;
    return memcmp(cur, want, h->len) ? -1 : 0;
}

/* A clean spot for our code: the first choice, else the first in the free area (frame generation and other mods take
 * theirs when the game starts). An earlier copy of this ELF may have left our code: the same spot again. */
static int st_find_place(uint64_t base) {
    static uint8_t pad[0x2d20], code[ST_CODE_LEN];
    uint32_t n = ST_PAD_HI - ST_PAD_LO, need = ST_CODE_LEN + 32, run = 0;
    if (n > sizeof(pad) || st_rd(base + ST_PAD_LO, pad, n)) return -1;
    uint32_t a = ST_PLACE - ST_PAD_LO;
    st_code(ST_PLACE, code);
    if (!memcmp(pad + a, code, ST_CODE_LEN) || all_byte(pad + a, need, 0) || all_byte(pad + a, need, 0xcc)) { st.cave = ST_PLACE; return 0; }
    for (a = 0; a + ST_CODE_LEN <= n; a += 16) { /* our own code elsewhere */
        if (memcmp(pad + a, ST_CODE, 8)) continue;
        st_code(ST_PAD_LO + a, code);
        if (!memcmp(pad + a, code, ST_CODE_LEN)) { st.cave = ST_PAD_LO + a; return 0; }
    }
    for (uint32_t i = 0; i < n; i++) {
        run = pad[i] ? 0 : run + 1;
        if (run < need + 32) continue;
        a = (i + 1 - run + 16 + 15) & ~15u;
        st.cave = ST_PAD_LO + a;
        return 0;
    }
    return -1;
}

static int st_fail(const char *why) {
    st.state = ST_FAIL;
    st.why = why;
    logmsg("WARN", "radio station: %s: off in this game, the music plays the usual way", why);
    return -1;
}

/* The game's own code back, the station hidden again. */
static void st_undo(uint64_t base) {
    uint32_t none = 0xffff, h = 0;
    uint64_t zero = 0, as = 0;
    uint8_t one = 1;
    if (st.in) {
        int stop = !xp_kill(st.pid, SIGSTOP);
        if (stop) usleep(10000);
        for (int i = 0; i < 4; i++)
            if ((st.in >> i & 1) && st_hook_put(base, &ST_HOOKS[i], 0)) logmsg("WARN", "radio station: %s not put back", ST_HOOKS[i].name);
        st_wr(base + ST_RS + 0x18, &none, 4);
        st_wr(base + ST_RS + 0x78, &zero, 8);
        if (stop) xp_kill(st.pid, SIGCONT);
        st.in = 0;
    }
    if (st.have && !st_rdp(st.station + 0x368, &as) && as == st.own && !st_rd(as + 8, &h, 4) && h == ST_HASH) {
        st_wr(as + 1, &st.fl, 4);
        st_wr(as + 0xc, &st.ord, 4);
        st_wr(as + 0x2c, &st.fx, 4);
        if (st.icon_at) st_wr(st.icon_at, &st.icon, 8);
        if (st.obj) st_wr(st.obj + 0x978, &one, 1);
    }
    st.have = 0; st.station = 0; st.icon_at = 0;
    if (st.guard) { remove(XP_ST_GUARD_PATH); st.guard = 0; }
}

/* Finds the hidden station in the game's list. 0 = found, -1 = not (yet). */
static int st_find(uint32_t cnt, uint32_t wheel, uint32_t *maxo) {
    static uint64_t list[256];
    uint32_t found = 0, c2 = 0, w2 = 0;
    st.badw = st.badh = st.found = 0;
    uint64_t sta = 0, ast = 0;
    *maxo = 0;
    if (st_rd(st.obj + 0x40, list, 8 * cnt)) return -1;
    for (uint32_t i = 0; i < cnt; i++) {
        uint64_t a = 0;
        uint32_t h = 0, o = 0;
        if (!st_ptr(list[i]) || st_rdp(list[i] + 0x368, &a) || st_rd(a + 8, &h, 4)) { if (i < wheel) st.badw++; else st.badh++; continue; }
        if (h == ST_HASH) { found++; sta = list[i]; ast = a; continue; }
        if (i >= wheel) continue;
        if (st_rd(a + 0xc, &o, 4)) { st.badw++; continue; }
        if (o > *maxo && o < 1000000u) *maxo = o;
    }
    if (st_rd(st.obj + 0x840, &c2, 4) || st_rd(st.obj + 0x964, &w2, 4) || c2 != cnt || w2 != wheel) return -1;
    st.found = found;
    if (st.badw || found != 1) return -1;
    st.station = sta;
    st.asset = ast;
    return 0;
}

/* The station onto the wheel: last, neither hidden nor locked, stereo, with a borrowed icon. */
static int st_unlock(uint32_t maxo) {
    uint32_t fl, ord, fx, v, nofx = 0xffffffffu;
    uint64_t tab = 0, mine = 0, key = 0, donor = 0;
    uint16_t n = 0;
    uint8_t one = 1;
    if (st_rd(st.asset + 1, &fl, 4) || st_rd(st.asset + 0xc, &ord, 4) || st_rd(st.asset + 0x2c, &fx, 4)) return -1;
    if (!st.have || st.own != st.asset) {
        st.fl = fl & 0x3cu ? fl : fl | 0x10u; /* already unlocked: an earlier copy of this ELF was closed hard */
        st.ord = ord; st.fx = fx;
        st.have = 1; st.own = st.asset;
    }
    v = ord > maxo ? ord : maxo + 1000u;
    if (v != ord && st_wr(st.asset + 0xc, &v, 4)) return -1;
    if (fx == ST_FX) st_wr(st.asset + 0x2c, &nofx, 4);
    v = fl & ~0x3cu;
    if (v != fl && st_wr(st.asset + 1, &v, 4)) return -1;
    if (st_wr(st.obj + 0x978, &one, 1)) return -1; /* the game sorts the wheel again */
    if (!st_rdp(st.obj + 8, &tab) && !st_rd(st.obj + 0x10, &n, 2))
        for (uint32_t i = 0; i < n && i < 64; i++) {
            uint32_t h = 0;
            if (st_rd(tab + i * 0x18ull, &h, 4)) continue;
            if (h == ST_HASH) { mine = tab + i * 0x18ull + 8; st_rd(mine, &key, 8); }
            else if (h == ST_DONOR) st_rd(tab + i * 0x18ull + 8, &donor, 8);
        }
    if (mine && donor && key != donor && !st.icon_at) { st.icon_at = mine; st.icon = key; st_wr(mine, &donor, 8); }
    return 0;
}

static int st_install(uint64_t base) {
    static uint8_t code[ST_CODE_LEN], cur[ST_CODE_LEN];
    uint64_t slot = 0, mal = 0;
    uint32_t v = 0, none = 0xffff, magic = ST_MAGIC, ok = 0;
    float gain = 0.7f / 32768.0f;
    /* an earlier copy of this ELF that was closed hard: its code is still in use, take it over */
    if (!st_rd(base + ST_HOOKS[0].at[B3], &slot, 8) && slot >= base + ST_PAD_LO + ST_AT_GEN && slot < base + ST_PAD_HI - ST_CODE_LEN) {
        st.cave = (uint32_t)(slot - base) - ST_AT_GEN;
        st_code(st.cave, code);
        if (st_rd(base + st.cave, cur, ST_CODE_LEN) || memcmp(cur, code, ST_CODE_LEN)) return st_fail("another mod has the game's radio player");
    } else if (st_find_place(base)) return st_fail("no free place in the game (other mods)");
    for (int i = 0; i < 4; i++) {
        uint8_t a[8], b[8], c[8];
        const struct st_hook *h = &ST_HOOKS[i];
        st_hook_bytes(base, h, 0, a);
        st_hook_bytes(base, h, 1, b);
        if (!st_rd(base + h->at[B3], c, h->len) && (!memcmp(c, a, h->len) || !memcmp(c, b, h->len))) { ok |= 1u << i; continue; }
        if (h->must) return st_fail("another mod has the game's radio player");
        logmsg("WARN", "radio station: %s (0x%08x) is used by another mod: without that part", h->name, h->at[B3]);
    }
    if (xp_malloc_of(st.pid, &mal) || !mal) return st_fail("the game's malloc was not found");
    st_code(st.cave, code);
    if (st_rd(base + st.cave, cur, ST_CODE_LEN)) return st_fail("the game's memory cannot be read");
    if (memcmp(cur, code, ST_CODE_LEN) &&
        (st_wr(base + st.cave, code, ST_CODE_LEN) || st_rd(base + st.cave, cur, ST_CODE_LEN) || memcmp(cur, code, ST_CODE_LEN)))
        return st_fail("the code could not be written");
    if (st_rd(base + ST_RS + 0x2c, &v, 4)) return st_fail("the game's memory cannot be read");
    if (v != ST_MAGIC) {
        static const uint8_t z[0xa0];
        if (st_wr(base + ST_RS, z, sizeof(z))) return st_fail("the game's memory cannot be written");
        st_wr(base + ST_RS + 0x20, &gain, 4);
    }
    st_wr(base + ST_RS + 0x18, &none, 4);
    st_wr(base + ST_RS + 0x78, &st.station, 8);
    if (st_wr(base + ST_RS, &mal, 8) || st_wr(base + ST_RS + 0x2c, &magic, 4)) return st_fail("the game's memory cannot be written");
    int stop = !xp_kill(st.pid, SIGSTOP);
    if (stop) usleep(10000);
    for (int i = 0; i < 4; i++)
        if (ok >> i & 1) { st.in |= 1u << i; if (st_hook_put(base, &ST_HOOKS[i], 1) && ST_HOOKS[i].must) ok = 0; }
    if (stop) xp_kill(st.pid, SIGCONT);
    if (!ok) { st_undo(base); return st_fail("the game's radio player could not be changed"); }
    return 0;
}

static void st_guard_arm(unsigned long now, const char *what) {
    FILE *f = fopen(XP_ST_GUARD_PATH, "w");
    if (f) { fputs(what, f); fclose(f); st.guard = 1; }
    st.tguard = now;
}

/* Every loop turn. 1 = the player must be started again, the other way (station on or off, or given up). */
static int st_tick(uint32_t pid, uint64_t base, unsigned long now) {
    uint32_t cnt = 0, wheel = 0, v = 0;
    uint64_t obj = 0, p = 0;
    int again = 0;
    if (st.pid != pid) {
        memset(&st, 0, sizeof(st));
        st.pid = pid;
        st.sid = 0xffff;
        if (!access(XP_ST_GUARD_PATH, F_OK)) {
            remove(XP_ST_GUARD_PATH);
            if (g_station) {
                g_station = 0;
                config_save();
                logmsg("WARN", "radio station: the game ended within 60 s of its start or first song last time -> radio_station=0 (set it to 1 to try again)");
                notify_raw("VIREE VI | the game closed right after the radio station came on: station turned off");
            }
        }
    }
    if (!g_build) return 0;
    if (!g_station || !g_radio) {
        int was = st.state;
        if (st.in || st.have) { st_undo(base); logmsg("INFO", "radio station: off, the game's own code is back"); }
        st.state = ST_OFF; st.nomusic = 0; st.tries = st.stable = 0; st.heard = 0; st.sid = 0xffff;
        return was == ST_ON || was == ST_WAIT;
    }
    if (st.state == ST_FAIL) return 0;
    if (st.state == ST_OFF) {
        if (now - g_attach_ms < XP_RADIO_DELAY_MS) return 0;
        if (base != 0x400000u && !XP_ST_ANY_BASE) { st_fail("the game is at an unusual address"); return 1; }
        /* no songs: the wheel is left alone (looked at again every 10 s) */
        if (st.nomusic && now - st.t1 < 10000ul) return 0;
        st.t1 = now;
        if (!rd_music()) {
            if (!st.nomusic) logmsg("INFO", "radio station: no music in " XP_RADIO_DIR " or USB:/radio: not put on the wheel");
            st.nomusic = 1;
            return 0;
        }
        again = st.nomusic; /* songs came while the game runs: the player starts now */
        st.nomusic = 0;
        st.state = ST_WAIT;
        logmsg("INFO", "radio station: waiting for the game's station list");
        if (again) return 1;
    }
    if (st.guard && now - st.tguard >= 60000ul) { remove(XP_ST_GUARD_PATH); st.guard = 0; logmsg("OK", "radio station: 60 s without trouble"); }
    if (st.state == ST_ON) {
        uint16_t id = 0xffff;
        float play = 1.0f, one = 1.0f;
        uint32_t c[8] = { 0 };
        uint64_t as = 0;
        /* still our station? (the game builds the list again now and then) */
        if (st_rdp(st.station + 0x368, &as) || as != st.asset || st_rd(as + 8, &v, 4) || v != ST_HASH) goto lost;
        if (!st_rd(st.station + 8, &id, 2) && id != st.sid) {
            v = id;
            if (!st_wr(base + ST_RS + 0x18, &v, 4)) st.sid = id;
            logmsg("INFO", "radio station: sound id %u", id);
        }
        if (!st_rd(st.station + 0x64c, &play, 4) && !(play > 0.0f)) st_wr(st.station + 0x64c, &one, 4); /* 0 = a car leaves it */
        if (now - st.t1 < 1000ul) return 0;
        st.t1 = now;
        if (!st_rd(base + ST_RS + 0x30, c, 32)) {
            if (c[6] && !st.heard) {
                st.heard = 1;
                logmsg("OK", "radio station: the game plays your music");
                st_guard_arm(now, "first song\n");
            }
            if (now - st.tlog >= 300000ul) {
                uint32_t s2[2] = { 0, 0 };
                st.tlog = now;
                st_rd(base + ST_RS + 0x98, s2, 8);
                logmsg("INFO", "radio station: calls %u, ours %u, no music queued %u, blocks %u, kept in cars %u, name written %u, back on the wheel %u",
                       c[0], c[1], c[2], c[6], s2[0], s2[1], st.fixes);
            }
        }
    } else {
        if (now - st.t1 < 1000ul) return 0;
        st.t1 = now;
    }
    if (st_rdp(base + ST_RADIO, &obj) || st_rd(obj + 0x840, &cnt, 4) || st_rd(obj + 0x964, &wheel, 4) || !cnt || cnt > 256 || !wheel || wheel > cnt) {
        if (st.state == ST_ON) goto lost;
        st.stable = 0;
        return 0;
    }
    if (st.state == ST_ON) {
        static uint64_t list[256];
        int there = 0;
        uint32_t fl = 0;
        uint8_t one = 1;
        if (obj != st.obj) goto lost;
        if (st_rd(obj + 0x40, list, 8 * cnt)) return 0;
        for (uint32_t i = 0; i < cnt; i++) there |= list[i] == st.station;
        if (!there) goto lost;
        if (!st_rd(st.asset + 1, &fl, 4) && ((fl & 0x30u) == 0x10u || (fl & 0xcu) == 4u)) { /* the game hid or locked it */
            fl &= ~0x3cu;
            st_wr(st.asset + 1, &fl, 4);
            st_wr(obj + 0x978, &one, 1);
            if (!st.fixes++) logmsg("INFO", "radio station: the game took it off the wheel: put back");
        }
        return 0;
    }
    /* waiting: the same list for 10 s with a player character in the game */
    if (obj != st.obj || cnt != st.cnt || wheel != st.wheel || st_rdp(base + ST_PED, &p)) {
        st.obj = obj; st.cnt = cnt; st.wheel = wheel; st.stable = 0;
        return 0;
    }
    if (++st.stable < 10) return 0;
    st.stable = 0;
    if (st_find(cnt, wheel, &v)) {
        if (st.tries % 5 == 0) logmsg("INFO", "radio station: hidden station not found in %u stations (%u on the wheel), try %u: found %u, not readable %u + %u",
                                       cnt, wheel, st.tries + 1, st.found, st.badw, st.badh);
        if (++st.tries >= ST_TRIES) { st_fail("the hidden station was not found"); return 1; }
        return 0;
    }
    st_guard_arm(now, "start\n");
    if (!st.in && st_install(base)) { if (st.guard) { remove(XP_ST_GUARD_PATH); st.guard = 0; } return 1; }
    st_wr(base + ST_RS + 0x78, &st.station, 8);
    if (st_unlock(v)) { st_undo(base); st_fail("the station could not be unlocked"); return 1; }
    st.state = ST_ON; st.tlog = now;
    logmsg("OK", "radio station: VIREE VI is last on the radio wheel (code at 0x%08x, %u stations, %u on the wheel)", st.cave, cnt, wheel + 1);
    notify_raw("VIREE VI | your radio station is on the wheel");
    return 0;
lost: {
        uint32_t none = 0xffff;
        uint64_t zero = 0;
        st_wr(base + ST_RS + 0x18, &none, 4);
        st_wr(base + ST_RS + 0x78, &zero, 8);
        st.state = ST_WAIT; st.station = 0; st.stable = 0; st.sid = 0xffff;
        logmsg("INFO", "radio station: the game built its station list again: waiting for it");
        return 0;
    }
}

/* The player knows the older build's addresses only: a copy with the newer build's (22 places, each checked). */
static const struct { uint32_t off, from, to; } ST_PLAYER3[] = {
#define A(o, d) { o, 0x0e7c6e00u + (d), 0x0e6e2e00u + (d) }
    A(0x9b7d, 0), A(0x9ddd, 0x10), A(0xa2c7, 0x10), A(0xba60, 0x10), A(0x6105, 0x20), A(0x9e41, 0x20), A(0xb7f5, 0x20),
    A(0xb8fc, 0x20), A(0x9fd4, 0x30), A(0xa7db, 0x40), A(0xa894, 0x40), A(0xa91a, 0x40), A(0xb095, 0x40), A(0xb994, 0x40),
#undef A
    { 0x8666, 0x0e7c6cc0u, 0x0e6e2cc0u }, { 0x9ea4, 0x0e7c6cc0u, 0x0e6e2cc0u }, { 0x9f9b, 0x0e7c6cc0u, 0x0e6e2cc0u }, /* song name */
    { 0x980d, 0x0dcdbcb0u, 0x0dbf8000u }, { 0x989d, 0x0dcece4cu, 0x0dc0927cu },                                      /* vehicles */
    { 0x98d2, 0x0dcece58u, 0x0dc09288u }, { 0x996c, 0x0dcece68u, 0x0dc09298u },
    { 0xa2f9, 0x0ad9857cu, 0x0acef23cu },                                                                            /* game time */
};
static int st_player3(uint8_t *b, size_t n) {
    for (size_t i = 0; i < sizeof(ST_PLAYER3) / sizeof(ST_PLAYER3[0]); i++) {
        uint32_t v;
        if (ST_PLAYER3[i].off + 4 > n) return -1;
        memcpy(&v, b + ST_PLAYER3[i].off, 4);
        if (v != ST_PLAYER3[i].from) return -1;
        put32(b + ST_PLAYER3[i].off, ST_PLAYER3[i].to);
    }
    return 0;
}
