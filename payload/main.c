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
#include <sys/stat.h>
#ifndef HOST_TEST
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#endif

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

/* Built-in ViceTuner v1.32 (vt/vt_thread.c). vicetuner=1 starts it; the vt_* keys are
 * written to its /data/gtavi-unlockfps/fps.txt. Defaults are the user's ViceTuner settings.
 * vt_refresh_hz: 0 = auto. close_fix stays 0 (this ELF's Close game fix) and daemon 1. */
static uint32_t g_vicetuner = 1;
static struct { const char *key; uint32_t def, val; } VT_KEYS[] = {
    { "fps", 60, 0 }, { "res_pct", 55, 0 }, { "refresh_hz", 120, 0 }, { "pro_rt_half", 0, 0 },
    { "pro_highres", 0, 0 }, { "pro_taa2u", 0, 0 }, { "low_bvh", 0, 0 }, { "low_shadows", 0, 0 },
    { "low_reflections", 0, 0 }, { "output_res", 0, 0 }, { "weather_fix", 0, 0 },
    { "motion_blur", 0, 0 }, { "low_volumetric", 0, 0 }, { "lod_scale", 0, 0 },
    { "base_highres", 0, 0 }, { "fg", 0, 0 },
};
#define VT_NKEYS (sizeof(VT_KEYS) / sizeof(VT_KEYS[0]))

int      xp_vt_start(void);
uint32_t xp_vt_done_pid(void);

static void vt_write_conf(void) {
    FILE *f;
    mkdir("/data/gtavi-unlockfps", 0777);
    if (!(f = fopen("/data/gtavi-unlockfps/fps.txt.tmp", "w"))) return;
    fprintf(f, "# Written by GTAVI XML Patch from the vt_* keys in " XP_CONFIG_PATH ".\n");
    for (unsigned i = 0; i < VT_NKEYS; i++) {
        if (!strcmp(VT_KEYS[i].key, "refresh_hz") && !VT_KEYS[i].val) fprintf(f, "refresh_hz=auto\n");
        else fprintf(f, "%s=%u\n", VT_KEYS[i].key, VT_KEYS[i].val);
        if (!strcmp(VT_KEYS[i].key, "low_reflections")) fprintf(f, "close_fix=0\ndaemon=1\n");
    }
    fclose(f);
    rename("/data/gtavi-unlockfps/fps.txt.tmp", "/data/gtavi-unlockfps/fps.txt");
}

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
    g_vicetuner = 1;
    for (unsigned i = 0; i < VT_NKEYS; i++) VT_KEYS[i].val = VT_KEYS[i].def;
}

static int config_save(void) {
    FILE *f = fopen(XP_CONFIG_PATH, "w");
    if (!f) return -1;
    fprintf(f, "# GTAVI XML Patch v" XP_VERSION " -- 1 = on, 0 = off. Restart the game after a change.\n"
               "# Use only one of: weather_fix / weather_fix_classic / full_weather_fix_181_days.\n"
               "# weather_markov uses the same hook as weather_fix: with it on, weather_fix is skipped.\n"
               "# sky_and_side_lighting_fix or no_dark_edges, not both.\n\n");
    fprintf(f, "# --- Built-in ViceTuner v1.32 (FPS unlock); written to /data/gtavi-unlockfps/fps.txt ---\n"
               "# Don't start the separate ViceTuner ELF too. vt_refresh_hz: 0 = auto.\nvicetuner=%u\n", g_vicetuner);
    for (unsigned i = 0; i < VT_NKEYS; i++) fprintf(f, "vt_%s=%u\n", VT_KEYS[i].key, VT_KEYS[i].val);
    fprintf(f, "\n# --- Markov weather ---\nweather_markov=%u\nweather_interval_min=%u\n"
               "# 0 = random seed every game start\nweather_seed=%u\n\n# --- XML patches ---\n",
            g_markov, g_interval_min, g_seed);
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++)
        fprintf(f, "# %s\n%s=%u\n", XP_GROUPS[i].name, XP_GROUPS[i].key, g_on[i]);
    fclose(f);
    return 0;
}

static int config_load(void) {
    char line[256];
    FILE *f = fopen(XP_CONFIG_PATH, "r");
    int missing = (int)XP_GROUP_COUNT + 4 + (int)VT_NKEYS;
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
        else if (!strcmp(p, "vicetuner")) { g_vicetuner = v ? 1 : 0; missing--; }
        else if (!strncmp(p, "vt_", 3)) {
            for (unsigned i = 0; i < VT_NKEYS; i++)
                if (!strcmp(p + 3, VT_KEYS[i].key)) {
                    VT_KEYS[i].val = (!strcmp(VT_KEYS[i].key, "refresh_hz") && !strncmp(eq + 1, "auto", 4)) ? 0 : v;
                    missing--;
                }
        }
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

/* --------------------------------------------------------------- ViceTuner */
/* ViceTuner freezes GTA VI at boot (SIGSTOP) for its own patches. Writing at the
 * same time crashed the game (hardware, ViceTuner 1.32), so when ViceTuner runs
 * the patch pass waits until its log says it is done with this launch. */
static const char *const VT_PROCS[] = { "gtavi_fps.elf", "ViceTuner.elf", NULL };
static const char *VT_LOGS[] = { "/data/gtavi-unlockfps/gtavi-unlockfps.log",
                                       "/data/vicetuner/vicetuner.log", NULL };

static int vt_running(void) {
#ifndef HOST_TEST
    int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0 };
    size_t size = 0;
    uint8_t *buf, *p;
    int found = 0;
    if (sysctl(mib, 4, NULL, &size, NULL, 0) || !size || !(buf = malloc(size))) return 0;
    if (!sysctl(mib, 4, buf, &size, NULL, 0)) {
        for (p = buf; p < buf + size && !found;) {
            struct kinfo_proc *ki = (struct kinfo_proc *)p;
            if (ki->ki_structsize <= 0) break;
            p += ki->ki_structsize;
            for (int i = 0; VT_PROCS[i]; i++)
                if (!strcmp(ki->ki_comm, VT_PROCS[i]) || !strcmp(ki->ki_tdname, VT_PROCS[i])) found = 1;
        }
    }
    free(buf);
    return found;
#else
    return 0;
#endif
}

/* 1 if a ViceTuner log has "found PPSA38500 pid <pid>" followed by "boot patches applied". */
static int vt_done_for(uint32_t pid) {
    static char buf[65536];
    char needle[64];
    snprintf(needle, sizeof(needle), "found " XP_TITLE " pid %u", pid);
    for (int i = 0; VT_LOGS[i]; i++) {
        FILE *f = fopen(VT_LOGS[i], "r");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        long sz = ftell(f), off = sz > (long)sizeof(buf) - 1 ? sz - (long)sizeof(buf) + 1 : 0;
        fseek(f, off, SEEK_SET);
        size_t n = fread(buf, 1, sizeof(buf) - 1, f);
        fclose(f);
        buf[n] = 0;
        char *a = NULL, *q = buf;
        while ((q = strstr(q, needle))) { a = q; q++; }
        if (a && strstr(a, "boot patches applied")) return 1;
    }
    return 0;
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
    unsigned long last_scan = 0, attach_ms = 0, vt_done_ms = 0;
    int vt = 0, vt_logged = 0;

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
    int vt_builtin = 0;
    if (g_vicetuner) {
        vt_write_conf();
        vt_builtin = (xp_vt_start() == 0);
        logmsg(vt_builtin ? "INFO" : "WARN", "built-in ViceTuner v1.32 %s", vt_builtin ? "started" : "failed to start");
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
                    attach_ms = now;
                    if (g_vicetuner) vt_write_conf(); /* ViceTuner reloads it at this launch */
                    vt = vt_builtin || vt_running();
                    vt_logged = 0;
                    if (vt) logmsg("INFO", "ViceTuner is running: waiting until it is done with pid %u (max 30 s)", pid);
                }
            }
        }
        if (pid && !done && vt) {
            if ((vt_builtin && xp_vt_done_pid() == pid) || vt_done_for(pid)) {
                if (!vt_logged) {
                    logmsg("INFO", "ViceTuner done with pid %u after %lu ms", pid, now - attach_ms);
                    vt_logged = 1;
                    vt_done_ms = now;
                }
                if (now - vt_done_ms < 500ul) { usleep(100000); continue; } /* let it resume the game */
                vt = 0;
            } else if (now - attach_ms >= 30000ul) {
                logmsg("WARN", "ViceTuner did not report done within 30 s: patching anyway");
                vt = 0;
            } else {
                usleep(50000);
                continue;
            }
        }
        if (pid && !done) {
            int n = apply_all(pid, base);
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
