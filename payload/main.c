/* main.c -- GTAVI XML Patch: the patches of src/PPSA38500.xml as a PS5 payload,
 * plus a Markov weather controller.
 *
 * - Waits for PPSA38500, reads /data/gtavi_xml/config.txt (created with
 *   defaults on first run) and writes the enabled XML patches into the game.
 * - Markov weather (weather_markov=1): installs a small mailbox cave on the
 *   weather update (same mechanism as ViceTuner's weather_fix, hardware-
 *   confirmed) and every weather_interval_min minutes moves to the next weather
 *   cycle (Sunny, Rain, Fog, Storm) by a Markov chain. It respects mission and
 *   script weather, and re-asserts the cycle (3 tries, 15 s apart) if the game
 *   overrides it.
 * - FPS patches taken from ViceTuner v1.32 (HSgod): FPS cap (fps=60), internal
 *   resolution (res_pct=55, TAA2U/PSSR scale) and motion blur off. Plain byte
 *   patches with a stock-byte check; no ViceTuner code runs. Its 120 Hz mode is
 *   not included (it needs a runtime hook on sceVideoOutOpen at boot).
 * Core I/O (core/) is from GTAVI CustomPatch by Pouyatalebian (GPL-3.0). */
#define _DEFAULT_SOURCE
#include "core/ps5_sys.h"
#include "core/proc_io.h"
#include "patches.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define XP_VERSION     "1.0.0"
#define XP_TITLE       "PPSA38500"
#define XP_DATA_DIR    "/data/gtavi_xml"
#define XP_LOG_PATH    XP_DATA_DIR "/xmlpatch.log"
#ifndef XP_CONFIG_PATH
#define XP_CONFIG_PATH XP_DATA_DIR "/config.txt"
#endif
#define XP_LOCK_PORT   47981

/* Cave area of the XML (RVA): a cave line is only written over 0x00/0xCC. */
#define XP_CAVE_LO 0x08f692dcu
#define XP_CAVE_HI 0x08f6c000u

static volatile sig_atomic_t g_running = 1;
static void on_sig(int sig) { (void)sig; g_running = 0; }

/* ------------------------------------------------------------------ config */

static uint8_t  g_on[XP_GROUP_COUNT];
static uint32_t g_markov = 1, g_interval_min = 10, g_seed = 0;
/* ViceTuner FPS patches: the user's ViceTuner settings (fps 60, res 55 %, motion blur off). */
static uint32_t g_fps = 60, g_res_pct = 55, g_vt_mb_off = 1;

/* Default on: the user's own PS Patch System settings (screenshots 2026-12-19). */
static const char *const DEFAULT_ON[] = {
    "remove_regional_censorship", "autosave_every_5_minutes",
    "max_focus", "close_game_fix", "skip_intro_logos",
    "no_dark_edges", "no_motion_blur", "no_depth_of_field", "no_vignette",
    "max_relationship", "max_criminal_profile", NULL
};

/* Pairs that must not be on together (shared bytes or shared hook). */
static const char *const EXCLUSIVE[][2] = {
    { "weather_fix", "weather_fix_classic" },
    { "weather_fix", "full_weather_fix_181_days" },
    { "weather_fix_classic", "full_weather_fix_181_days" },
    { "sky_and_side_lighting_fix", "no_dark_edges" },
};

static int group_index(const char *key) {
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++)
        if (!strcmp(XP_GROUPS[i].key, key))
            return (int)i;
    return -1;
}

static void config_defaults(void) {
    memset(g_on, 0, sizeof(g_on));
    for (int i = 0; DEFAULT_ON[i]; i++) {
        int g = group_index(DEFAULT_ON[i]);
        if (g >= 0) g_on[g] = 1;
    }
    g_markov = 1; g_interval_min = 10; g_seed = 0;
    g_fps = 60; g_res_pct = 55; g_vt_mb_off = 1;
}

static int config_save(void) {
    FILE *f = fopen(XP_CONFIG_PATH, "w");
    if (!f) return -1;
    fprintf(f, "# GTAVI XML Patch v" XP_VERSION " -- 1 = on, 0 = off. Restart the game after a change.\n"
               "# Use only one of: weather_fix / weather_fix_classic / full_weather_fix_181_days.\n"
               "# weather_markov uses the same hook as weather_fix: with it on, weather_fix is skipped.\n"
               "# sky_and_side_lighting_fix or no_dark_edges, not both.\n\n");
    fprintf(f, "# --- Markov weather ---\nweather_markov=%u\nweather_interval_min=%u\n"
               "# 0 = random seed every game start\nweather_seed=%u\n\n# --- XML patches ---\n",
            g_markov, g_interval_min, g_seed);
    fprintf(f, "# --- FPS patches from ViceTuner v1.32 (don't run ViceTuner at the same time) ---\n"
               "# fps: frame cap, 30..60, 0 = off (game default)\nfps=%u\n"
               "# res_pct: internal resolution in %% of 4K, 25..66, 0 = off (game default 66)\nres_pct=%u\n"
               "# ViceTuner motion blur off (two more sites than no_motion_blur)\nvt_motion_blur_off=%u\n\n",
            g_fps, g_res_pct, g_vt_mb_off);
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++)
        fprintf(f, "# %s\n%s=%u\n", XP_GROUPS[i].name, XP_GROUPS[i].key, g_on[i]);
    fclose(f);
    return 0;
}

static int config_load(void) {
    char line[256];
    FILE *f = fopen(XP_CONFIG_PATH, "r");
    int missing = (int)XP_GROUP_COUNT + 6;
    if (!f) return -1;
    config_defaults();
    while (fgets(line, sizeof(line), f)) {
        char *eq, *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || !(eq = strchr(p, '='))) continue;
        *eq = 0;
        for (char *e = eq - 1; e >= p && (*e == ' ' || *e == '\t'); e--) *e = 0;
        uint32_t v = (uint32_t)strtoul(eq + 1, NULL, 10);
        if (!strcmp(p, "weather_markov")) { g_markov = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "weather_interval_min")) { g_interval_min = v < 1 ? 1 : (v > 120 ? 120 : v); missing--; }
        else if (!strcmp(p, "weather_seed")) { g_seed = v; missing--; }
        else if (!strcmp(p, "fps")) { g_fps = v == 0 ? 0 : (v < 30 ? 30 : (v > 60 ? 60 : v)); missing--; }
        else if (!strcmp(p, "res_pct")) { g_res_pct = v == 0 ? 0 : (v < 25 ? 25 : (v > 66 ? 66 : v)); missing--; }
        else if (!strcmp(p, "vt_motion_blur_off")) { g_vt_mb_off = v ? 1 : 0; missing--; }
        else { int g = group_index(p); if (g >= 0) { g_on[g] = v ? 1 : 0; missing--; } }
    }
    fclose(f);
    if (missing > 0) config_save(); /* add keys of new patches */
    return 0;
}

/* ----------------------------------------------------------------- patches */

static int all_byte(const uint8_t *b, uint32_t n, uint8_t v) {
    for (uint32_t i = 0; i < n; i++) if (b[i] != v) return 0;
    return 1;
}

/* 1 applied, 2 already, 0 skipped */
static int apply_group(uint32_t pid, uint64_t base, const struct xp_group *g) {
    uint8_t cur[2048];
    int already = 1;
    for (uint32_t i = 0; i < g->count; i++) {
        const struct xp_line *l = &g->lines[i];
        if (l->len > sizeof(cur) || proc_read(pid, base + l->rva, cur, l->len)) {
            logmsg("WARN", "patch=%s RVA=0x%08x read failed: SKIPPED", g->key, l->rva);
            return 0;
        }
        if (!memcmp(cur, l->data, l->len)) continue;
        already = 0;
        if (l->rva >= XP_CAVE_LO && l->rva < XP_CAVE_HI &&
            !all_byte(cur, l->len, 0x00) && !all_byte(cur, l->len, 0xcc)) {
            logmsg("WARN", "patch=%s cave 0x%08x busy (another mod?): SKIPPED", g->key, l->rva);
            return 0;
        }
    }
    if (already) return 2;
    for (uint32_t i = 0; i < g->count; i++) {
        const struct xp_line *l = &g->lines[i];
        if (proc_write(pid, base + l->rva, l->data, l->len) ||
            proc_read(pid, base + l->rva, cur, l->len) || memcmp(cur, l->data, l->len)) {
            logmsg("WARN", "patch=%s RVA=0x%08x write failed", g->key, l->rva);
            return 0;
        }
    }
    return 1;
}

static int apply_all(uint32_t pid, uint64_t base) {
    int n = 0;
    uint8_t on[XP_GROUP_COUNT];
    memcpy(on, g_on, sizeof(on));
    for (unsigned e = 0; e < sizeof(EXCLUSIVE) / sizeof(EXCLUSIVE[0]); e++) {
        int a = group_index(EXCLUSIVE[e][0]), b = group_index(EXCLUSIVE[e][1]);
        if (a >= 0 && b >= 0 && on[a] && on[b]) {
            logmsg("WARN", "%s and %s are both on: %s SKIPPED", EXCLUSIVE[e][0], EXCLUSIVE[e][1], EXCLUSIVE[e][1]);
            on[b] = 0;
        }
    }
    int wf = group_index("weather_fix");
    if (g_markov && wf >= 0 && on[wf]) {
        logmsg("WARN", "weather_fix uses the weather_markov hook: weather_fix SKIPPED");
        on[wf] = 0;
    }
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++) {
        if (!on[i]) continue;
        int r = apply_group(pid, base, &XP_GROUPS[i]);
        logmsg(r ? "OK" : "WARN", "patch=%s %s", XP_GROUPS[i].key,
               r == 1 ? "APPLIED" : r == 2 ? "APPLIED(already)" : "SKIPPED");
        if (r) n++;
    }
    return n;
}

/* ------------------------------------------------- FPS patches (ViceTuner) */

/* From ViceTuner v1.32 (HSgod/ViceTuner, tag v1.32): RVAs, stock bytes and
 * replacements of its fps / res_pct / motion_blur sites. */
struct vt_site { const char *name; uint32_t rva, len; uint8_t stock[18], patch[18]; };

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

/* FPS cap writers + fwTimer floor (game speed stays 1.0x above 30 FPS). */
static struct vt_site VT_FPS[] = {
    { "fps_writer1", 0x03f73e51u, 6, { 0x8b,0x83,0x1c,0x0e,0x00,0x00 }, { 0xb8,0,0,0,0,0x90 } },
    { "fps_writer2", 0x040d2be1u, 7, { 0x41,0x8b,0x86,0x04,0x02,0x00,0x00 }, { 0xb8,0,0,0,0,0x66,0x90 } },
    { "fwtimer_floor", 0x03f73ecdu, 6, { 0x8b,0x80,0x14,0x06,0x00,0x00 }, { 0xb8,0xb8,0x0b,0x00,0x00,0x90 } },
    { "fwtimer_floor2", 0x041ec831u, 8, { 0xc5,0xfa,0x11,0x05,0x67,0xec,0x9b,0x06 }, { 0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90 } },
};
/* TAA2U::Update (mov eax, scale; store to [rdi+0x90]/[rdi+0x94]; ret) and
 * PSSR::GetRenderDimensions (PS5 Pro: mov eax, scale; vmovd xmm0, eax; jmp +0x37). */
static struct vt_site VT_RES[] = {
    { "taa2u_scale", 0x062eadc0u, 18,
      { 0xc4,0xe2,0x79,0x18,0x05,0x23,0x0c,0x99,0x03,0xc5,0xf8,0x13,0x87,0x90,0x00,0x00,0x00,0xc3 },
      { 0xb8,0,0,0,0,0x89,0x87,0x90,0x00,0x00,0x00,0x89,0x87,0x94,0x00,0x00,0x00,0xc3 } },
    { "pssr_scale", 0x062e6bc5u, 11,
      { 0x41,0x81,0xf8,0x70,0x08,0x00,0x00,0x75,0x1a,0x81,0xf9 },
      { 0xb8,0,0,0,0,0xc5,0xf9,0x6e,0xc0,0xeb,0x37 } },
};
/* MotionBlur loads (mov al, [rax+0x528] -> xor al, al). */
static struct vt_site VT_MB[] = {
    { "motion_blur1", 0x04067792u, 6, { 0x8a,0x80,0x28,0x05,0x00,0x00 }, { 0x30,0xc0,0x90,0x90,0x90,0x90 } },
    { "motion_blur2", 0x064bbf36u, 6, { 0x8a,0x80,0x28,0x05,0x00,0x00 }, { 0x30,0xc0,0x90,0x90,0x90,0x90 } },
};
#define VT_N(a) (sizeof(a) / sizeof((a)[0]))

#define VT_G_TARGET_FRAMETIME_US 0x0e3be220u /* uint32: 1000000 / fps */
#define VT_G_REQUESTED_FRAMELOCK 0x0e7bbb08u /* uint8: 0xff = auto */
#define VT_G_MIN_FRAME_SEC       0x0abab49cu /* float: fwTimer min dt */
#define VT_G_TARGET_FRAME_SEC    0x0abab4a0u /* float: fwTimer floor dt */
#define VT_G_MOTION_BLUR         0x0c62c3ecu /* uint8: MotionBlur */

/* ViceTuner's compute_resolution for 4K output: closest scale to pct whose width
 * and height are divisible by 4, with the game's single-precision math. */
static float vt_scale(uint32_t pct, uint32_t *w, uint32_t *h) {
    const uint32_t ow = 3840u, oh = 2160u;
    int h0 = (int)(oh * pct / 100u) & ~3;
    for (int k = 0; k <= 40; k++) {
        int d = k ? (((k + 1) / 2) * 4 * ((k & 1) ? 1 : -1)) : 0, hh = h0 + d;
        volatile float s, fw, fh;
        if (hh < 64) continue;
        s = ((float)hh + 0.25f) / (float)oh;
        fw = (float)ow * s; fh = (float)oh * s;
        if (((uint32_t)fw & 3u) || (uint32_t)fh != (uint32_t)hh) continue;
        *w = (uint32_t)fw; *h = (uint32_t)fh;
        return s;
    }
    *w = ow * pct / 100u; *h = oh * pct / 100u;
    return (float)pct / 100.0f;
}

/* 1 applied, 2 already, 0 skipped. All sites must hold stock or patched bytes. */
static int vt_apply(uint32_t pid, uint64_t base, const char *key, struct vt_site *s, unsigned n) {
    uint8_t cur[18];
    int already = 1;
    for (unsigned i = 0; i < n; i++) {
        if (proc_read(pid, base + s[i].rva, cur, s[i].len)) {
            logmsg("WARN", "patch=%s %s read failed: SKIPPED", key, s[i].name);
            return 0;
        }
        if (!memcmp(cur, s[i].patch, s[i].len)) continue;
        already = 0;
        if (memcmp(cur, s[i].stock, s[i].len)) {
            logmsg("WARN", "patch=%s %s (0x%08x) not stock (ViceTuner running?): SKIPPED", key, s[i].name, s[i].rva);
            return 0;
        }
    }
    if (already) return 2;
    for (unsigned i = 0; i < n; i++)
        if (proc_write(pid, base + s[i].rva, s[i].patch, s[i].len) ||
            proc_read(pid, base + s[i].rva, cur, s[i].len) || memcmp(cur, s[i].patch, s[i].len)) {
            logmsg("WARN", "patch=%s %s write failed", key, s[i].name);
            return 0;
        }
    return 1;
}

static int vt_log(const char *key, int r) {
    logmsg(r ? "OK" : "WARN", "patch=%s %s", key, r == 1 ? "APPLIED" : r == 2 ? "APPLIED(already)" : "SKIPPED");
    return r ? 1 : 0;
}

static int vt_apply_all(uint32_t pid, uint64_t base) {
    int n = 0;
    if (g_res_pct) {
        uint32_t w = 0, h = 0, bits;
        float sc = vt_scale(g_res_pct, &w, &h);
        memcpy(&bits, &sc, 4);
        for (unsigned i = 0; i < VT_N(VT_RES); i++) put32(VT_RES[i].patch + 1, bits);
        logmsg("INFO", "res_pct=%u: internal resolution %ux%u (scale %.5f)", g_res_pct, w, h, (double)sc);
        n += vt_log("res_pct", vt_apply(pid, base, "res_pct", VT_RES, VT_N(VT_RES)));
    }
    if (g_vt_mb_off) {
        int r = vt_apply(pid, base, "vt_motion_blur_off", VT_MB, VT_N(VT_MB));
        uint8_t zero = 0;
        if (r) proc_write(pid, base + VT_G_MOTION_BLUR, &zero, 1);
        n += vt_log("vt_motion_blur_off", r);
    }
    if (g_fps) {
        put32(VT_FPS[0].patch + 1, g_fps);
        put32(VT_FPS[1].patch + 1, g_fps);
        int r = vt_apply(pid, base, "fps", VT_FPS, VT_N(VT_FPS));
        if (r) {
            /* live globals, as ViceTuner does, so it also takes effect mid-session */
            uint8_t fl[4], lock = 0xffu;
            uint32_t cur_us = 0, want_us = 1000000u / g_fps;
            put32(fl, 0x39aec33eu); /* 1/3000 s */
            proc_write(pid, base + VT_G_MIN_FRAME_SEC, fl, 4);
            proc_write(pid, base + VT_G_TARGET_FRAME_SEC, fl, 4);
            if (!proc_read(pid, base + VT_G_TARGET_FRAMETIME_US, (uint8_t *)&cur_us, 4) &&
                cur_us != 0 && cur_us != want_us) {
                put32(fl, want_us);
                proc_write(pid, base + VT_G_TARGET_FRAMETIME_US, fl, 4);
                proc_write(pid, base + VT_G_REQUESTED_FRAMELOCK, &lock, 1);
            }
        }
        n += vt_log("fps", r);
    }
    return n;
}

/* ------------------------------------------------------------ Markov weather */

/* Weather cycles (set hash, cycle hash), as used by ViceTuner's weather_fix. */
enum { WX_SUNNY, WX_RAIN, WX_FOG, WX_STORM, WX_N };
static const struct { uint32_t set_h, cyc_h; const char *name; } WX[WX_N] = {
    { 0x91f6d955u, 0xe402eeeau, "Sunny" },
    { 0x6a4fdbc9u, 0x6f9d6d8au, "Rain"  },
    { 0x3eac282au, 0xd74c17e3u, "Fog"   },
    { 0x6c51f409u, 0xb0f34e0cu, "Storm" },
};
/* Transition weights out of 256 (row = current weather). */
static const uint8_t WX_P[WX_N][WX_N] = {
    /*            Sunny Rain Fog Storm */
    /* Sunny */ {  64,   96,  48,  48 },
    /* Rain  */ {  96,   48,  48,  64 },
    /* Fog   */ { 112,   80,  32,  32 },
    /* Storm */ {  80,  112,  32,  32 },
};

static struct {
    uint32_t pid;
    int      hooked;
    int      state;
    uint32_t rng;
    unsigned long next_switch, next_try;
    unsigned retries;
    int      started;
} wx;

static uint32_t wx_rand(void) {
    wx.rng ^= wx.rng << 13; wx.rng ^= wx.rng >> 17; wx.rng ^= wx.rng << 5;
    return wx.rng;
}

static int wx_next(int cur) {
    uint32_t r = wx_rand() & 0xffu, acc = 0;
    for (int i = 0; i < WX_N; i++) { acc += WX_P[cur][i]; if (r < acc) return i; }
    return WX_N - 1;
}

static int wx_install(uint32_t pid, uint64_t base) {
    uint8_t cur[sizeof(XP_WX_CAVE)], site[sizeof(XP_WX_HOOK)], zero[12] = {0};
    if (proc_read(pid, base + XP_WX_HOOK_RVA, site, sizeof(site))) return 0;
    if (!memcmp(site, XP_WX_HOOK, sizeof(site)) &&
        !proc_read(pid, base + XP_WX_CAVE_RVA, cur, sizeof(cur)) && !memcmp(cur, XP_WX_CAVE, sizeof(cur)))
        return 1;
    if (memcmp(site, XP_WX_STOCK, sizeof(site))) {
        logmsg("WARN", "weather_markov: hook 0x%08x is not stock (ViceTuner weather_fix or VI-Patch Weather fix on?): off",
               XP_WX_HOOK_RVA);
        return -1;
    }
    if (proc_read(pid, base + XP_WX_CAVE_RVA, cur, sizeof(cur)) ||
        (!all_byte(cur, sizeof(cur), 0) && !all_byte(cur, sizeof(cur), 0xcc))) {
        logmsg("WARN", "weather_markov: cave 0x%08x busy: off", XP_WX_CAVE_RVA);
        return -1;
    }
    if (proc_write(pid, base + XP_WX_MBOX_RVA, zero, sizeof(zero)) ||
        proc_write(pid, base + XP_WX_CAVE_RVA, XP_WX_CAVE, sizeof(XP_WX_CAVE)) ||
        proc_write(pid, base + XP_WX_HOOK_RVA, XP_WX_HOOK, sizeof(XP_WX_HOOK)) ||
        proc_read(pid, base + XP_WX_HOOK_RVA, site, sizeof(site)) || memcmp(site, XP_WX_HOOK, sizeof(site))) {
        logmsg("WARN", "weather_markov: hook write failed: off");
        return -1;
    }
    logmsg("OK", "weather_markov: mailbox hook installed (cave 0x%08x)", XP_WX_CAVE_RVA);
    return 1;
}

static int rd(uint32_t pid, uint64_t a, void *o, uint32_t n) { return proc_read(pid, a, (uint8_t *)o, n); }

/* Current weather cycle hash, or 0 if it cannot be read. */
static uint32_t wx_current_cycle(uint32_t pid, uint64_t base) {
    uint32_t idx0 = 0, idx1 = 0, cyc = 0;
    uint16_t cnt0 = 0, cnt1 = 0;
    uint64_t arr0 = 0, arr1 = 0;
    if (rd(pid, base + 0xd7970c8u, &idx0, 4) || rd(pid, base + 0xd7970c0u, &cnt0, 2) ||
        rd(pid, base + 0xd7970b8u, &arr0, 8) || idx0 >= cnt0 || !arr0) return 0;
    uint64_t e0 = arr0 + (uint64_t)idx0 * 24u;
    if (rd(pid, base + 0xd7970ccu, &idx1, 4) || rd(pid, e0 + 0x10u, &cnt1, 2) ||
        rd(pid, e0 + 0x08u, &arr1, 8) || idx1 >= cnt1 || !arr1) return 0;
    if (rd(pid, arr1 + (uint64_t)idx1 * 40u, &cyc, 4)) return 0;
    return cyc;
}

static void wx_tick(uint32_t pid, uint64_t base, unsigned long now) {
    if (!g_markov) return;
    if (wx.pid != pid) {
        memset(&wx, 0, sizeof(wx));
        wx.pid = pid;
        wx.rng = g_seed ? g_seed : ((uint32_t)now * 2654435761u) | 1u;
        wx.state = (int)(wx_rand() % WX_N);
        wx.next_switch = now + 30000ul;      /* first weather 30 s after attach */
    }
    if (wx.hooked < 0) return;
    if (!wx.hooked) {
        wx.hooked = wx_install(pid, base);
        if (wx.hooked <= 0) { if (!wx.hooked) wx.hooked = 0; return; }
    }
    if ((long)(now - wx.next_try) < 0) return;
    wx.next_try = now + 1000ul;

    /* Respect mission / script weather */
    uint8_t ovr = 0; int32_t force_w = -1, script_w = -1;
    if (rd(pid, base + 0xd796d50u, &ovr, 1) || ovr) return;
    if (rd(pid, base + 0xd796d68u, &force_w, 4) || force_w != -1) return;
    if (rd(pid, base + 0xd796d4cu, &script_w, 4) || script_w >= 0) return;

    if ((long)(now - wx.next_switch) >= 0) {
        if (!wx.started) {
            wx.started = 1;
            logmsg("INFO", "weather_markov: start with %s", WX[wx.state].name);
        } else {
            int nxt = wx_next(wx.state);
            logmsg("INFO", "weather_markov: %s -> %s", WX[wx.state].name, WX[nxt].name);
            wx.state = nxt;
        }
        wx.retries = 0;
        wx.next_switch = now + (unsigned long)g_interval_min * 60000ul;
    }
    if (!wx.started) return;
    if (wx_current_cycle(pid, base) == WX[wx.state].cyc_h) return;
    if (wx.retries >= 3) return;

    uint32_t req[2] = { WX[wx.state].set_h, WX[wx.state].cyc_h }, pending = 1;
    if (!proc_write(pid, base + XP_WX_MBOX_RVA + 4u, (const uint8_t *)req, 8) &&
        !proc_write(pid, base + XP_WX_MBOX_RVA, (const uint8_t *)&pending, 4)) {
        wx.retries++;
        wx.next_try = now + 15000ul;
        logmsg("INFO", "weather_markov: requested %s (try %u/3)", WX[wx.state].name, wx.retries);
    }
}

/* -------------------------------------------------------------------- main */

static uint32_t find_gtavi(void) {
    struct eboot_proc procs[MAX_EBOOTS];
    unsigned count = 0;
    if (list_eboot_procs(procs, &count) != 0) return 0;
    for (unsigned i = 0; i < count; i++)
        if (!strcmp(procs[i].titleid, XP_TITLE)) return procs[i].pid;
    return 0;
}

int main(void) {
    uint32_t pid = 0;
    uint64_t base = 0;
    int done = 0, replaced = 0;
    unsigned long last_scan = 0;

    ps5_sys_init_clock();
    ps5_log_open(XP_DATA_DIR, XP_LOG_PATH);
    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);
    signal(SIGPIPE, SIG_IGN);

    if (lock_instance("GTAVI_XML", (uint16_t)XP_LOCK_PORT, &replaced) != 0) {
        logmsg("ERR", "lock port %u busy; exiting", XP_LOCK_PORT);
        ps5_sys_cleanup();
        return 1;
    }
    if (config_load() != 0) {
        config_defaults();
        if (config_save() == 0) logmsg("INFO", "created default config at %s", XP_CONFIG_PATH);
    }
    notify_raw("GTAVI XML Patch v" XP_VERSION " | ready");
    logmsg("INFO", "daemon started (%u patches, replaced=%d)", XP_GROUP_COUNT, replaced);

    while (g_running) {
        unsigned long now = elapsed_ms();
        if (now - last_scan >= (pid ? 500ul : 1000ul)) {
            uint32_t p = find_gtavi();
            last_scan = now;
            if (p != pid) {
                if (pid) logmsg("INFO", "GTA VI pid %u exited", pid);
                pid = 0; base = 0; done = 0;
                if (p && eboot_base(p, &base) == 0 && base) {
                    pid = p;
                    if (config_load() != 0) { config_defaults(); config_save(); }
                    logmsg("INFO", "attached PPSA38500 pid=%u base=0x%llx", pid, (unsigned long long)base);
                }
            }
        }
        if (pid && !done) {
            int n = apply_all(pid, base) + vt_apply_all(pid, base);
            logmsg("INFO", "patch pass complete: %d patch(es) active", n);
            notify_raw("GTAVI XML Patch | %d patch(es) active%s", n, g_markov ? " + Markov weather" : "");
            done = 1;
        }
        if (pid && done) wx_tick(pid, base, now);
        usleep(200000);
    }
    logmsg("INFO", "daemon shutting down");
    ps5_sys_cleanup();
    return 0;
}
