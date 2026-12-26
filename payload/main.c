/* main.c -- VIREE VI: the patches of src/PPSA38500.xml as a PS5 payload,
 * plus a Markov weather controller.
 *
 * - Waits for PPSA38500, reads /data/viree_vi/config.txt (created with
 *   defaults on first run) and writes the enabled XML patches into the game.
 * - Markov weather (weather_markov=1): installs a small mailbox cave on the
 *   weather update (same mechanism as ViceTuner's weather_fix, hardware-
 *   confirmed) and every weather_interval_min minutes moves to the next weather
 *   cycle (Sunny, Rain, Fog, Storm) by a Markov chain. It respects mission and
 *   script weather, and re-asserts the cycle (3 tries, 15 s apart) if the game
 *   overrides it.
 * - 120 Hz output taken from ViceTuner v1.32 (HSgod): refresh_hz=auto, 120 Hz when the TV supports it.
 *   Byte patches with a stock-byte check; no ViceTuner program runs. For 120 Hz
 *   the game is frozen for a moment at launch while ViceTuner's 111-byte
 *   sceVideoOutOpen wrapper is put in place; once HDMI 120 Hz is negotiated the
 *   flip-rate dividers are patched. Start the ELF before the game.
 * - Real Snow (weather_snow=1, snow_intensity 1..3): snowfall, snow on the ground
 *   and snow weather FX, ported from GTAVI CustomPatch v1.6.0-test (snow.h).
 * - Crash Guard: a guard file is written when the patches go in and removed after
 *   60 s of game uptime. If the game died before that, the next start turns
 *   weather_snow off in the config (as in GTAVI CustomPatch).
 * - Auto update (auto_update=1) through itsPLK's PS5 Payload Manager Payload API (update.h).
 * Core I/O (core/) is from GTAVI CustomPatch by Pouyatalebian (GPL-3.0). */
#define _DEFAULT_SOURCE
#include "core/ps5_sys.h"
#include "core/logrot.h"
#include "core/proc_io.h"
#include "patches.h"
#include "patches_b3.h"

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#ifndef HOST_TEST
#include <ps5/kernel.h>
#endif

#ifndef XP_VERSION
#define XP_VERSION     "dev" /* set by the release build: make XP_VERSION=1.0.5 */
#endif
#define XP_TITLE       "PPSA38500"
#define XP_DATA_DIR    "/data/viree_vi"
#define XP_OLD_DIR     "/data/gtavi_xml" /* the name up to v2.0.1 */
#define XP_LOG_PATH    XP_DATA_DIR "/viree_vi.log"
#ifndef XP_CONFIG_PATH
#define XP_CONFIG_PATH XP_DATA_DIR "/config.txt"
#endif
#define XP_LOCK_PORT   47981
#ifndef XP_GUARD_PATH
#define XP_GUARD_PATH  XP_DATA_DIR "/applying.guard"
#endif
#define XP_GUARD_MS    60000ul
#ifndef XP_FG_WAIT_MS
#define XP_FG_WAIT_MS  45000ul
#endif
#define XP_SNOW_DELAY_MS 20000ul

/* Cave area of the XML (RVA): a cave line is only written over 0x00/0xCC. */
#define XP_CAVE_LO 0x08f692dcu
#define XP_CAVE_HI 0x08f6c000u

static volatile sig_atomic_t g_running = 1;
static void on_sig(int sig) { (void)sig; g_running = 0; }

/* ------------------------------------------------------------------ config */

static uint8_t  g_on[XP_GROUP_COUNT];
static uint32_t g_markov = 0, g_interval_min = 10, g_seed = 0;
/* Weather presets (name, weather-type hash), as in GTAVI CustomPatch v1.6.0-test. */
#define WXP_N 13
static const struct { const char *name; uint32_t hash; } WXP[WXP_N] = {
    { "sunny",         0x614a1f91u }, { "clouds",       0x30fdaf5cu }, { "overcast",  0xbb898d2du },
    { "dark_overcast", 0x19d4f1d9u }, { "misty",        0x5974e8e5u }, { "fog",       0xd61bde01u },
    { "drizzle",       0x995c7f44u }, { "shower",       0xe72679d5u }, { "rain",      0x54a69840u },
    { "thunder",       0xb677829fu }, { "thunderstorm", 0x7c1c4a13u }, { "hurricane", 0x320d0951u },
    { "sandstorm",     0xb17f6111u },
};
enum { WXP_SUNNY = 0, WXP_FOG = 5, WXP_RAIN = 8, WXP_THUNDERSTORM = 10 };
/* weather_lock: 0 = off (Markov chooses), 1..13 = WXP[lock - 1] */
static uint32_t g_wx_lock = 0;
/* weather_hold_hours: game hours each weather lasts (game clock); 0 = use weather_interval_min (real minutes) */
static uint32_t g_hold_h = 48;
/* u32 0..23, the game clock hour (from GTAVI CustomPatch). Newer build: worked out from the data around it, which
 * moved by the same amount on both sides; only read, and a value above 23 falls back to real minutes */
#define WX_CLOCK_STILL_MS 600000ul /* no hour change for this long = the clock can't be trusted */
/* game clock: i32 weekday, day, month 0-11, year, hour, minute, second, ms (address and layout: Leonida Enhanced Edition) */
#define WX_CLOCK_RVA (B3 ? 0x0dc08a20u : 0x0dcec6d0u)
static const char *wx_lock_name(uint32_t l) { return l && l <= WXP_N ? WXP[l - 1].name : "off"; }
static uint32_t wx_lock_parse(const char *q) {
    char w[24]; size_t n = 0;
    while (*q == ' ' || *q == '\t') q++;
    while (n < sizeof(w) - 1 && q[n] && q[n] != ' ' && q[n] != '\t' && q[n] != '\r' && q[n] != '\n' && q[n] != '#') {
        w[n] = (char)(q[n] >= 'A' && q[n] <= 'Z' ? q[n] + 32 : q[n]); n++;
    }
    w[n] = 0;
    if (!strcmp(w, "storm")) return WXP_THUNDERSTORM + 1;
    for (uint32_t i = 0; i < WXP_N; i++) if (!strcmp(w, WXP[i].name)) return i + 1;
    uint32_t v = (uint32_t)strtoul(w, NULL, 10);
    return v <= WXP_N ? v : 0;
}
/* refresh_hz: HZ_AUTO (default) and 120 both try HDMI 120 Hz and fall back to 60 Hz, as in ViceTuner; 60 = off. */
#define HZ_AUTO 0u
static uint32_t g_refresh_hz = HZ_AUTO;
/* Real Snow: on, level 3 (heavy) */
static uint32_t g_snow = 1, g_snow_lv = 3;
/* rain_fix (rain.h) on, water_sun_fix (water_sun.h) off */
static uint32_t g_focus; /* max_focus_save (focus.h): writes the level in the save, so off by default */
static uint32_t g_rain = 1, g_water = 0, g_stuck = 1; /* g_stuck: leonida_weather_fix (stuck.h) */
/* auto update through Payload Manager */
static uint32_t g_auto_update = 1;
/* Custom radio (radio.h): on, volume 0..100, mode 0 = in vehicles only, 1 = always */
static uint32_t g_radio = 1, g_radio_vol = 70, g_radio_mode = 0;
/* radio_station: the music as a station on the radio wheel (station.h), on */
static uint32_t g_station = 1;
/* pro_auto: on a PS5 Pro the PSSR sky flash fix is applied too (fg.h xp_is_pro) */
static uint32_t g_pro_auto = 1;
static int xp_is_pro(void);
/* 1 while FGNG (ps5-fg-ng.elf) runs beside this ELF (fg.h) */
static int g_fg_on;
/* web UI (web.h) */
static uint32_t g_web = 1;
/* config.txt is also written by the web UI thread */
static pthread_mutex_t g_cfg_mx = PTHREAD_MUTEX_INITIALIZER;
/* 1 while snow is written into the game: Markov weather waits (a weather change then crashed the game) */
static int g_snow_live;
/* Game build of the attached game (xp_build_detect): 2 = the build this ELF was made for, 3 = the newer update,
 * 0 = not known (nothing is written). */
static int g_build;
#define B3 (g_build == 3)
/* Full version of the running game from its param.json, for the log and the web UI only; "" = not readable */
static char g_game_ver[16];

/* Default on: the user's own PS Patch System settings (screenshots 2026-12-19). */
static const char *const DEFAULT_ON[] = {
    "remove_regional_censorship", "autosave_every_5_minutes",
    "close_game_fix", "remote_play_vibration_fix", "skip_intro_logos",
    "no_dark_edges", "no_motion_blur", "no_depth_of_field", "no_vignette",
    "max_relationship", "max_criminal_profile", "smooth_steering", NULL
};

/* Pairs that must not be on together (shared bytes or shared hook). */
static const char *const EXCLUSIVE[][2] = {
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
    g_markov = 0; g_interval_min = 10; g_seed = 0; g_wx_lock = 0; g_hold_h = 48;
    g_refresh_hz = HZ_AUTO;
    g_snow = 1; g_snow_lv = 3;
    g_focus = 0;
    g_rain = 1; g_water = 0; g_stuck = 1;
    g_auto_update = 1;
    g_radio = 1; g_radio_vol = 70; g_radio_mode = 0; g_station = 1;
    g_web = 1;
    g_pro_auto = 1;
}

static int config_save(void) {
    pthread_mutex_lock(&g_cfg_mx);
    FILE *f = fopen(XP_CONFIG_PATH, "w");
    if (!f) { pthread_mutex_unlock(&g_cfg_mx); return -1; }
    fprintf(f, "# VIREE VI v" XP_VERSION " -- 1 = on, 0 = off. Restart the game after a change.\n"
               "# sky_and_side_lighting_fix or no_dark_edges, not both.\n\n");
    fprintf(f, "# --- Markov weather: this ELF chooses the weather instead of the game ---\nweather_markov=%u\nweather_interval_min=%u\n"
               "# 0 = random seed every game start\nweather_seed=%u\n"
               "# weather_lock: off = Markov chooses; or always one weather: sunny clouds overcast dark_overcast misty fog\n"
               "#   drizzle shower rain thunder thunderstorm (storm) hurricane sandstorm. Can be changed while playing.\n"
               "weather_lock=%s\n"
               "# weather_hold_hours: each weather lasts this many hours on the game clock (1..240); 0 = weather_interval_min real minutes\n"
               "weather_hold_hours=%u\n\n# --- XML patches ---\n",
            g_markov, g_interval_min, g_seed, wx_lock_name(g_wx_lock), g_hold_h);
    fprintf(f, "# --- Real Snow (from GTAVI CustomPatch v1.6.0-test) ---\n"
               "# weather_snow: snowfall, snow on the ground and snow weather FX; 1 = on, 0 = off (can be changed while playing)\n"
               "weather_snow=%u\n# snow_intensity: 1 = light, 2 = normal, 3 = heavy\nsnow_intensity=%u\n\n",
            g_snow, g_snow_lv);
    fprintf(f, "# --- Weather fix and Rain fix (Leonida Enhanced Edition), Water Sun Fix (Diner0l); can be changed while playing ---\n"
               "# leonida_weather_fix: 1 = weather a mission left stuck is let go, the season follows the story (rests while\n"
               "# weather_markov or weather_lock choose the weather)\nleonida_weather_fix=%u\n"
               "# rain_fix: 1 = rain days really rain (the seasons' rain weather has no rain clouds in the game)\n"
               "rain_fix=%u\n# water_sun_fix: 1 = the sun's path on water dims when clouds cover the sun (takes a minute or so to show)\n"
               "water_sun_fix=%u\n\n", g_stuck, g_rain, g_water);
    fprintf(f, "# auto_update: 1 = update this ELF through Payload Manager (Payload API) when it was installed from our source\n"
               "auto_update=%u\n\n", g_auto_update);
    fprintf(f, "# --- Custom radio (VI-Patch's radio player): your music from /data/vi-patch/radio/ or USB:/radio/ ---\n"
               "# custom_radio: 1 = play it (starts 15 s after the game); set the game radio to Off while it plays\n"
               "custom_radio=%u\n# radio_volume: 0..100\nradio_volume=%u\n"
               "# radio_mode: car = only in vehicles, always = everywhere\nradio_mode=%s\n"
               "# radio_station: 1 = your music as a station on the car radio's wheel (test; needs custom_radio=1, radio_mode is not used)\n"
               "radio_station=%u\n"
               "# web_ui: 1 = settings, radio and log on http://<PS5 IP>:8095/\nweb_ui=%u\n\n",
            g_radio, g_radio_vol, g_radio_mode ? "always" : "car", g_station, g_web);
    fprintf(f, "# --- FGNG (ps5-fg-ng.elf), its own payload: while it runs, our patches go in through it at the\n"
               "# game's start and refresh_hz below is left to it ---\n"
               "# pro_auto: 1 = on a PS5 Pro the PSSR sky flash fix is applied too\n"
               "pro_auto=%u\n\n", g_pro_auto);
    fprintf(f, "# --- 120 Hz output from ViceTuner v1.32 ---\n"
               "# refresh_hz: auto = HDMI 120 Hz if the TV supports it, else 60 Hz (start this ELF before the game);\n"
               "# 120 = the same; 60 = off. Beside FGNG too (newer game update, FGNG at 30 to 60)\n"
               "refresh_hz=%s\n\n",
            g_refresh_hz == HZ_AUTO ? "auto" : g_refresh_hz == 120 ? "120" : "60");
    fprintf(f, "# max_focus_save: 1 = Focus 4/4 for Jason and Lucia in the stats menu; the game saves it. 0 = your own level (kept\n"
               "# in max_focus_backup.txt) is put back, while playing or about two minutes after the next game start; then save\nmax_focus_save=%u\n\n", g_focus);
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++)
        fprintf(f, "# %s\n%s=%u\n", XP_GROUPS[i].name, XP_GROUPS[i].key, g_on[i]);
    fclose(f);
    pthread_mutex_unlock(&g_cfg_mx);
    return 0;
}

static int config_load(void) {
    char line[256];
    FILE *f = fopen(XP_CONFIG_PATH, "r");
    int missing = (int)XP_GROUP_COUNT + 19, old_keys = 0, seen_wf = 0;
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
        else if (!strcmp(p, "weather_hold_hours")) { g_hold_h = v > 240 ? 240 : v; missing--; }
        else if (!strcmp(p, "weather_lock")) { g_wx_lock = wx_lock_parse(eq + 1); missing--; }
        else if (!strcmp(p, "auto_update")) { g_auto_update = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "custom_radio")) { g_radio = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "radio_volume")) { g_radio_vol = v > 100 ? 100 : v; missing--; }
        else if (!strcmp(p, "radio_mode")) { g_radio_mode = strstr(eq + 1, "always") != NULL; missing--; }
        else if (!strcmp(p, "radio_station")) { g_station = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "web_ui")) { g_web = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "frame_gen")) { } /* old key: no frame generation in this ELF any more */
        else if (!strcmp(p, "pro_auto")) { g_pro_auto = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "weather_snow")) { g_snow = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "snow_intensity")) { g_snow_lv = v >= 1 && v <= 3 ? v : 2; missing--; }
        else if (!strcmp(p, "rain_fix")) { g_rain = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "water_sun_fix")) { g_water = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "fps") || !strcmp(p, "res_pct") || !strcmp(p, "max_stats") ||
                 !strcmp(p, "max_strength") || !strcmp(p, "max_cardio") ||
                 !strcmp(p, "weather_fix") || !strcmp(p, "weather_fix_classic")) old_keys = 1; /* gone: the file is written again without them */
        else if (!strcmp(p, "max_focus_save")) { g_focus = v ? 1 : 0; missing--; }
        else if (!strcmp(p, "leonida_weather_fix")) { g_stuck = v ? 1 : 0; seen_wf = 1; missing--; }
        else if (!strcmp(p, "refresh_hz")) {
            const char *q = eq + 1;
            while (*q == ' ' || *q == '\t') q++;
            g_refresh_hz = !strncmp(q, "auto", 4) ? HZ_AUTO : v == 120 ? 120 : 60; /* 0 / 60 = off */
            missing--;
        }
        else { int g = group_index(p); if (g >= 0) { g_on[g] = v ? 1 : 0; missing--; } }
    }
    fclose(f);
    /* a config from before leonida_weather_fix: Markov was on by default there and would keep the fix resting */
    if (!seen_wf && g_markov) { g_markov = 0; logmsg("INFO", "weather_markov=0: Leonida's weather fix is the default now (set it to 1 again if you want it)"); }
    if (missing > 0 || old_keys) config_save(); /* add keys of new patches */
    return 0;
}

/* ----------------------------------------------------------------- patches */

static int all_byte(const uint8_t *b, uint32_t n, uint8_t v) {
    for (uint32_t i = 0; i < n; i++) if (b[i] != v) return 0;
    return 1;
}

/* What became of each patch at the last attach, for the web UI (/api/patches). */
enum { PS_OFF, PS_ON, PS_SKIP };
struct patch_state { uint8_t st; const char *why, *with; }; /* why: read busy code write unmapped conflict pro */
static struct patch_state g_ps[XP_GROUP_COUNT];
static const char *g_why = ""; /* set where apply_group / apply_group3 give up */

/* 1 applied, 2 already, 0 skipped */
static int apply_group(uint32_t pid, uint64_t base, const struct xp_group *g) {
    uint8_t cur[2048];
    int already = 1;
    for (uint32_t i = 0; i < g->count; i++) {
        const struct xp_line *l = &g->lines[i];
        if (l->len > sizeof(cur) || proc_read(pid, base + l->rva, cur, l->len)) {
            logmsg("WARN", "patch=%s RVA=0x%08x read failed: SKIPPED", g->key, l->rva);
            g_why = "read";
            return 0;
        }
        if (!memcmp(cur, l->data, l->len)) continue;
        already = 0;
        if (l->rva >= XP_CAVE_LO && l->rva < XP_CAVE_HI &&
            !all_byte(cur, l->len, 0x00) && !all_byte(cur, l->len, 0xcc)) {
            logmsg("WARN", "patch=%s cave 0x%08x busy (another mod? there: %02x%02x%02x%02x%02x%02x%02x%02x): SKIPPED", g->key, l->rva,
                   cur[0], cur[1], cur[2], cur[3], cur[4], cur[5], cur[6], cur[7]);
            g_why = "busy";
            return 0;
        }
    }
    if (already) return 2;
    for (uint32_t i = 0; i < g->count; i++) {
        const struct xp_line *l = &g->lines[i];
        if (proc_write(pid, base + l->rva, l->data, l->len) ||
            proc_read(pid, base + l->rva, cur, l->len) || memcmp(cur, l->data, l->len)) {
            logmsg("WARN", "patch=%s RVA=0x%08x write failed", g->key, l->rva);
            g_why = "write";
            return 0;
        }
    }
    return 1;
}

/* the patches that go in: g_on, then the exclusive pairs and pro_auto; log = say why; ps (may be NULL) =
 * the same for the web UI */
static void effective_from(const uint8_t *cfg_on, int pro_auto, uint8_t on[XP_GROUP_COUNT], int log, struct patch_state *ps) {
    if (ps) memset(ps, 0, sizeof(*ps) * XP_GROUP_COUNT);
    memcpy(on, cfg_on, XP_GROUP_COUNT);
    for (unsigned e = 0; e < sizeof(EXCLUSIVE) / sizeof(EXCLUSIVE[0]); e++) {
        int a = group_index(EXCLUSIVE[e][0]), b = group_index(EXCLUSIVE[e][1]);
        if (a >= 0 && b >= 0 && on[a] && on[b]) {
            if (log) logmsg("WARN", "%s and %s are both on: %s SKIPPED", EXCLUSIVE[e][0], EXCLUSIVE[e][1], EXCLUSIVE[e][1]);
            on[b] = 0;
            if (ps) ps[b] = (struct patch_state){ PS_SKIP, "conflict", EXCLUSIVE[e][0] };
        }
    }
    int sky = group_index("pssr_sky_flash_fix_ps5_pro");
    if (pro_auto && sky >= 0 && !on[sky] && xp_is_pro() == 1) {
        if (log) logmsg("INFO", "PS5 Pro: pssr_sky_flash_fix_ps5_pro on (pro_auto=1)");
        on[sky] = 1;
        if (ps) ps[sky].why = "pro";
    }
}

static void effective_on(uint8_t on[XP_GROUP_COUNT], int log, struct patch_state *ps) {
    effective_from(g_on, (int)g_pro_auto, on, log, ps);
}

/* ------------------------------------------------------------ game build */

/* mov [r15+0x130],1.0f / mov [rbp-0x48],FLAGS / mov qword [rbp-0x5c],0: immediates only, the same bytes in both
 * builds (Maksio2019/gta6-sky-fix-pssr); byte 14 is the PSSR flag a patch may have set to 03 */
static const uint8_t XP_SITE[26] = { 0x41,0xc7,0x87,0x30,0x01,0x00,0x00,0x00,0x00,0x80,0x3f, 0xc7,0x45,0xb8,0x01,0x00,
                                     0x00,0x00, 0x48,0xc7,0x45,0xa4,0x00,0x00,0x00,0x00 };
/* the newer build: unpatched code at the entry path, weather update and profile update (Leonida Enhanced Edition) */
static const struct { uint32_t rva; uint8_t b[16]; } XP_SIG3[] = {
    { 0x0421af88u, { 0xe8,0x53,0xb5,0xca,0x04,0xe8,0x7e,0x50,0xde,0xfb,0x44,0x89,0xf7,0x4c,0x89,0xfe } },
    { 0x014ca532u, { 0x80,0x3d,0xe7,0xb8,0x1e,0x0d,0x00,0x75,0x16,0x80,0x3d,0x70,0xa8,0x1a,0x0d,0x00 } },
    { 0x05d32e7au, { 0x48,0x8b,0x05,0xaf,0xfc,0x54,0x06,0x48,0x85,0xc0,0x0f,0x84,0x35,0x0a,0x00,0x00 } },
};
/* the older build: Skip intro logos' place, stock or patched */
static const uint8_t XP_SIG2_STOCK[16] = { 0xe9,0x4b,0xe8,0xff,0xff,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc };
static const uint8_t XP_SIG2_PATCH[16] = { 0x81,0x7f,0x04,0xa4,0x5f,0x0e,0x05,0x75,0x02,0xeb,0xe8,0xe9,0x40,0xe8,0xff,0xff };

static int xp_site_at(uint32_t pid, uint64_t base, uint32_t rva) {
    uint8_t b[sizeof XP_SITE];
    if (proc_read(pid, base + rva, b, sizeof b)) return 0;
    if (b[14] == 0x03) b[14] = 0x01;
    return !memcmp(b, XP_SITE, sizeof b);
}

/* 3 when all of the newer build's windows match; 2 when the older build's PSSR site or its Skip intro logos place
 * (stock or patched) is there (either: another mod may have changed one); 0 = neither (another update: nothing is
 * written) */
static int xp_build_detect(uint32_t pid, uint64_t base) {
    uint8_t b[16];
    unsigned m3 = 0;
    for (unsigned i = 0; i < sizeof XP_SIG3 / sizeof XP_SIG3[0]; i++)
        if (!proc_read(pid, base + XP_SIG3[i].rva, b, 16) && !memcmp(b, XP_SIG3[i].b, 16)) m3++;
    if (m3 == sizeof XP_SIG3 / sizeof XP_SIG3[0]) return 3;
    if (xp_site_at(pid, base, 0x062e6fb5u)) return 2;
    if (!proc_read(pid, base + 0x04477f50u, b, 16) && (!memcmp(b, XP_SIG2_STOCK, 16) || !memcmp(b, XP_SIG2_PATCH, 16)))
        return 2;
    return 0;
}

#ifndef XP_PARAM_ROOT
#define XP_PARAM_ROOT ""
#endif
/* "contentVersion" of one param.json (NN.NNN.NNN); it must belong to the build the code was recognised as */
static int xp_param_version(const char *path, int build, char out[16]) {
    static char b[65536];
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    size_t n = fread(b, 1, sizeof(b) - 1, f);
    fclose(f);
    b[n] = 0;
    const char *p = strstr(b, "\"contentVersion\"");
    if (!p) return 0;
    p += 16;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == ':') p++;
    if (*p++ != '"') return 0;
    for (int i = 0; i < 10; i++)
        if (i == 2 || i == 6 ? p[i] != '.' : p[i] < '0' || p[i] > '9') return 0;
    if (p[10] != '"') return 0;
    if (build && (p[3] != '0' || p[4] != '0' || p[5] != '0' + build)) return 0;
    memcpy(out, p, 10);
    out[10] = 0;
    return 1;
}

/* The mounted game first, then the console's own copies. */
static void xp_game_version(int build, char out[16]) {
    static const char *const at[] = {
        "/user/appmeta/" XP_TITLE "/param.json", "/system_data/priv/appmeta/" XP_TITLE "/param.json",
        "/user/patch/" XP_TITLE "/sce_sys/param.json", "/user/app/" XP_TITLE "/sce_sys/param.json",
    };
    char path[160];
    out[0] = 0;
    for (int i = 0; i < 10; i++) {
        snprintf(path, sizeof(path), XP_PARAM_ROOT "/mnt/sandbox/" XP_TITLE "_%03d/app0/sce_sys/param.json", i);
        if (xp_param_version(path, build, out)) return;
    }
    for (unsigned i = 0; i < sizeof(at) / sizeof(at[0]); i++) {
        snprintf(path, sizeof(path), XP_PARAM_ROOT "%s", at[i]);
        if (xp_param_version(path, build, out)) return;
    }
}

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static const struct xp3_group *xp3_find(const char *key) {
    for (uint32_t i = 0; i < XP3_GROUP_COUNT; i++)
        if (!strcmp(XP3_GROUPS[i].key, key)) return &XP3_GROUPS[i];
    return NULL;
}

/* Newer build: these go in 45 s after the game's start, not at it. Up to v2.0.8 FGNG had their places and they were
 * left out: no start of 4 died. In from the start: 3 of 7 with FGNG died about 5 s in (user's logs 2026-12-26), with
 * 120 Hz off too. Which of them, if any, is not known; none does anything before a story is loaded. */
#define XP_LATE_MS 45000ul
static int xp_kill(uint32_t pid, int sig);
static int g_late_hold; /* 1 = apply_all leaves them for later */
static int g_late_n;    /* how many wait */
static int xp3_late(const char *key) {
    static const char *const k[] = { "remove_regional_censorship", "autosave_every_5_minutes", "first_person", "max_criminal_profile" };
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) if (!strcmp(k[i], key)) return 1;
    return 0;
}

/* newer build: every line must hold orig (a cave: all 00 or all CC) or patch, else nothing is written.
 * 1 applied, 2 already, 0 skipped */
static int apply_group3(uint32_t pid, uint64_t base, const struct xp3_group *g) {
    uint8_t cur[2048];
    int already = 1;
    for (uint32_t i = 0; i < g->count; i++) {
        const struct xp3_line *l = &g->lines[i];
        if (l->len > sizeof cur || proc_read(pid, base + l->rva, cur, l->len)) {
            logmsg("WARN", "patch=%s 0x%08x read failed: SKIPPED", g->key, l->rva);
            g_why = "read";
            return 0;
        }
        if (!memcmp(cur, l->patch, l->len)) continue;
        already = 0;
        int cave = all_byte(l->orig, l->len, 0x00);
        if (cave ? !(all_byte(cur, l->len, 0x00) || all_byte(cur, l->len, 0xcc)) : memcmp(cur, l->orig, l->len) != 0) {
            logmsg("WARN", "patch=%s 0x%08x %s: SKIPPED", g->key, l->rva,
                   cave ? "cave busy (another mod?)" : "not the expected game code (another mod, or not this build)");
            g_why = cave ? "busy" : "code";
            return 0;
        }
    }
    if (already) return 2;
    for (uint32_t i = 0; i < g->count; i++) {
        const struct xp3_line *l = &g->lines[i];
        if (proc_write(pid, base + l->rva, l->patch, l->len) ||
            proc_read(pid, base + l->rva, cur, l->len) || memcmp(cur, l->patch, l->len)) {
            logmsg("WARN", "patch=%s 0x%08x write failed", g->key, l->rva);
            g_why = "write";
            return 0;
        }
    }
    return 1;
}

/* The game mounts its save test slot about 8 s after it starts (Leonida's console test): Close game fix written later
 * than this has no effect on that start. g_close_wrote: this ELF wrote it now (0 = it was in already, from FGNG) */
#define XP_SAVE_MOUNT_MS 6000ul
static int g_close_wrote;

static int apply_all(uint32_t pid, uint64_t base) {
    int n = 0;
    uint8_t on[XP_GROUP_COUNT];
    struct patch_state ps[XP_GROUP_COUNT];
    effective_on(on, 1, ps);
    int want = 0;
    g_late_n = 0;
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++) want += on[i];
    logmsg("INFO", "patches: writing %d into the game (pid %u); each line below once it is in", want, pid);
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++) {
        if (!on[i]) continue;
        int r;
        g_why = "";
        if (B3) {
            const struct xp3_group *g3 = xp3_find(XP_GROUPS[i].key);
            if (!g3) {
                logmsg("WARN", "patch=%s not mapped on this game update yet: SKIPPED", XP_GROUPS[i].key);
                ps[i].st = PS_SKIP; ps[i].why = "unmapped";
                continue;
            }
            if (g_late_hold && xp3_late(g3->key)) {
                g_late_n++;
                ps[i].st = PS_SKIP; ps[i].why = "later";
                continue;
            }
            r = apply_group3(pid, base, g3);
            logmsg(r ? "OK" : "WARN", "patch=%s %s%s%s", XP_GROUPS[i].key,
                   r == 1 ? "APPLIED" : r == 2 ? "APPLIED(already)" : "SKIPPED", g3->note[0] ? ": " : "", g3->note);
            ps[i].st = r ? PS_ON : PS_SKIP;
            if (!r) ps[i].why = g_why;
            if (r) n++;
            if (r == 1 && !strcmp(XP_GROUPS[i].key, "close_game_fix")) g_close_wrote = 1;
            continue;
        }
        r = apply_group(pid, base, &XP_GROUPS[i]);
        logmsg(r ? "OK" : "WARN", "patch=%s %s", XP_GROUPS[i].key,
               r == 1 ? "APPLIED" : r == 2 ? "APPLIED(already)" : "SKIPPED");
        ps[i].st = r ? PS_ON : PS_SKIP;
        if (!r) ps[i].why = g_why;
        if (r) n++;
        if (r == 1 && !strcmp(XP_GROUPS[i].key, "close_game_fix")) g_close_wrote = 1;
    }
    memcpy(g_ps, ps, sizeof(g_ps)); /* read by the web thread only once g_st_pid is set */
    return n;
}

/* The ones that waited, with the game stopped for a few ms. Returns how many went in. */
static int apply_late(uint32_t pid, uint64_t base) {
    int n = 0, stop = !xp_kill(pid, SIGSTOP);
    for (uint32_t i = 0; i < XP_GROUP_COUNT; i++) {
        const struct xp3_group *g3 = xp3_find(XP_GROUPS[i].key);
        if (!g3 || g_ps[i].st != PS_SKIP || !g_ps[i].why || strcmp(g_ps[i].why, "later")) continue;
        g_why = "";
        int r = apply_group3(pid, base, g3);
        g_ps[i].why = r ? NULL : g_why;
        g_ps[i].st = r ? PS_ON : PS_SKIP;
        logmsg(r ? "OK" : "WARN", "patch=%s %s", g3->key, r ? "APPLIED (45 s after the start)" : "SKIPPED");
        n += !!r;
    }
    if (stop) xp_kill(pid, SIGCONT);
    g_late_n = 0;
    return n;
}

/* ------------------------------------------------- 120 Hz sites (ViceTuner) */

/* From ViceTuner v1.32 (HSgod/ViceTuner, tag v1.32): RVAs, stock bytes and
 * replacements of its sceVideoOutSetFlipRate sites. */
struct vt_site { const char *name; uint32_t rva, len; uint8_t stock[18], patch[18]; };


/* 60 Hz constants of the sceVideoOutSetFlipRate divider: mov eax, 60 -> 120 and
 * cmp esi, 61 -> 121 (3 places). Only applied once HDMI 120 Hz is active. */
static struct vt_site VT_HZ[] = {
    { "hz1_div", 0x044a326du, 5, { 0xb8,0x3c,0x00,0x00,0x00 }, { 0xb8,0x78,0x00,0x00,0x00 } },
    { "hz1_cmp", 0x044a3286u, 4, { 0x83,0xfe,0x3d,0x0f }, { 0x83,0xfe,0x79,0x0f } },
    { "hz2_div", 0x0851c81du, 5, { 0xb8,0x3c,0x00,0x00,0x00 }, { 0xb8,0x78,0x00,0x00,0x00 } },
    { "hz2_cmp", 0x0851c836u, 4, { 0x83,0xfe,0x3d,0x0f }, { 0x83,0xfe,0x79,0x0f } },
    { "hz3_div", 0x0852228bu, 5, { 0xb8,0x3c,0x00,0x00,0x00 }, { 0xb8,0x78,0x00,0x00,0x00 } },
    { "hz3_cmp", 0x085222a5u, 4, { 0x83,0xfe,0x3d,0x44 }, { 0x83,0xfe,0x79,0x44 } },
};
/* The same sites on the newer build (HSgod/ViceTuner v2.4.1 build profile, Leonida Enhanced Edition). Each is
 * written only where the game holds the stock bytes. */
static struct vt_site VT_HZ3[] = {
    { "hz1_div", 0x043581adu, 5, { 0xb8,0x3c,0x00,0x00,0x00 }, { 0xb8,0x78,0x00,0x00,0x00 } },
    { "hz1_cmp", 0x043581c6u, 4, { 0x83,0xfe,0x3d,0x0f }, { 0x83,0xfe,0x79,0x0f } },
    { "hz2_div", 0x084915cdu, 5, { 0xb8,0x3c,0x00,0x00,0x00 }, { 0xb8,0x78,0x00,0x00,0x00 } },
    { "hz2_cmp", 0x084915e6u, 4, { 0x83,0xfe,0x3d,0x0f }, { 0x83,0xfe,0x79,0x0f } },
    { "hz3_div", 0x0849703bu, 5, { 0xb8,0x3c,0x00,0x00,0x00 }, { 0xb8,0x78,0x00,0x00,0x00 } },
    { "hz3_cmp", 0x08497055u, 4, { 0x83,0xfe,0x3d,0x44 }, { 0x83,0xfe,0x79,0x44 } },
};
#define VT_N(a) (sizeof(a) / sizeof((a)[0]))
#define VT_SEL(a) (B3 ? a##3 : a)
#define VT_SELN(a) (B3 ? VT_N(a##3) : VT_N(a))

#define VT_G_TARGET_FRAMETIME_US (B3 ? 0x0e2da8a0u : 0x0e3be220u) /* uint32: 1000000 / fps */
#define VT_G_REQUESTED_FRAMELOCK (B3 ? 0x0e6d8228u : 0x0e7bbb08u) /* uint8: 0xff = auto */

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

/* ----------------------------------------------------- 120 Hz (ViceTuner) */

/* second value: the newer build (HSgod/ViceTuner v2.4.1 build profile) */
#define HZ_CAVE_RVA    (B3 ? 0x08ec9500u : 0x08f69500u) /* .text tail padding (reserved in tools/build.py) */
#define HZ_CAVE_START  (B3 ? 0x08ec9300u : 0x08f68000u)
#define HZ_CAVE_END    (B3 ? 0x08eca000u : 0x08f6a000u)
#define HZ_SYM_RVA     (B3 ? 0x0a349ba0u : 0x0a3eda00u) /* 24 B in RELRO padding: open / is_supported / configure */
#define HZ_STATUS_RVA  (B3 ? 0x0dba2c80u : 0x0dc86600u) /* .bss: 0 pending, 1 = 120 Hz active, 2 = 60 Hz fallback */
#define HZ_GOT_RVA     (B3 ? 0x0a346af8u : 0x0a3eaa00u) /* sceVideoOutOpen GOT slot */
#define HZ_GOT_START   (B3 ? 0x0a346000u : 0x09ecc000u)
#define HZ_GOT_END     (B3 ? 0x0a348000u : 0x0a3ed000u)

/* ViceTuner's wrapper:
 *   h = sceVideoOutOpen(...);
 *   if (h >= 0) {
 *       if (sceVideoOutIsOutputSupported(h, 15, 0, 0, 0) > 0 &&
 *           sceVideoOutConfigureOutput(h, 15, 0, 0, 0) >= 0) status = 1;
 *       else if (status == 0) status = 2;
 *   }
 *   return h; */
static const uint8_t HZ_CAVE[111] = {
    0x53,0x41,0x54,0x48,0x83,0xec,0x08, 0x4c,0x8d,0x25,0xf2,0x44,0x48,0x01, 0x41,0xff,0x14,0x24,
    0x89,0xc3, 0x85,0xdb, 0x78,0x4d, 0x89,0xdf, 0xbe,0x0f,0x00,0x00,0x00,
    0x31,0xd2,0x31,0xc9,0x45,0x31,0xc0, 0x41,0xff,0x54,0x24,0x08, 0x85,0xc0, 0x7e,0x23,
    0x89,0xdf, 0xbe,0x0f,0x00,0x00,0x00, 0x31,0xd2,0x31,0xc9,0x45,0x31,0xc0, 0x41,0xff,0x54,0x24,0x10,
    0x85,0xc0, 0x78,0x0c, 0xc7,0x05,0xb0,0xd0,0xd1,0x04,0x01,0x00,0x00,0x00, 0xeb,0x13,
    0x83,0x3d,0xa7,0xd0,0xd1,0x04,0x00, 0x75,0x0a, 0xc7,0x05,0x9b,0xd0,0xd1,0x04,0x02,0x00,0x00,0x00,
    0x89,0xd8, 0x48,0x83,0xc4,0x08, 0x41,0x5c,0x5b,0xc3
};

static void hz_build_cave(uint8_t out[sizeof(HZ_CAVE)], uint32_t rva) {
    memcpy(out, HZ_CAVE, sizeof(HZ_CAVE));
    put32(out + 10,   (uint32_t)((int32_t)HZ_SYM_RVA    - (int32_t)(rva + 14u)));
    put32(out + 0x48, (uint32_t)((int32_t)HZ_STATUS_RVA - (int32_t)(rva + 0x50u)));
    put32(out + 0x54, (uint32_t)((int32_t)HZ_STATUS_RVA - (int32_t)(rva + 0x59u)));
    put32(out + 0x5d, (uint32_t)((int32_t)HZ_STATUS_RVA - (int32_t)(rva + 0x65u)));
}

#ifdef HOST_TEST
static int xp_test_gone;
#endif
static int xp_kill(uint32_t pid, int sig) {
#ifndef HOST_TEST
    return kill((pid_t)pid, sig);
#else
    (void)pid; (void)sig;
    return xp_test_gone;
#endif
}

#ifndef HOST_TEST
static int vo_syms(uint32_t pid, uint64_t s[3]) {
    uint32_t h = 0;
    if (kernel_dynlib_handle((pid_t)pid, "libSceVideoOut.sprx", &h) || !h) return -1;
    s[0] = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, h, "sceVideoOutOpen");
    s[1] = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, h, "sceVideoOutIsOutputSupported");
    s[2] = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, h, "sceVideoOutConfigureOutput");
    return (s[0] && s[1] && s[2]) ? 0 : -1;
}
/* the game's malloc */
static int xp_malloc_of(uint32_t pid, uint64_t *fn) {
    static const char *const libs[] = { "libSceLibcInternal.sprx", "libc.prx", "libSceLibcInternal.prx" };
    *fn = 0;
    for (int i = 0; i < 3 && !*fn; i++) {
        uint32_t h = 0;
        if (kernel_dynlib_handle((pid_t)pid, libs[i], &h) || !h) continue;
        *fn = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, h, "malloc");
        if ((int64_t)*fn < 0x10000) *fn = 0;
    }
    return *fn ? 0 : -1;
}
#else
int xp_malloc_of(uint32_t pid, uint64_t *fn);
int vo_syms(uint32_t pid, uint64_t s[3]);
#endif

/* 1 = matches want, 0 = clean (all 00 or all CC), -1 = foreign bytes */
static int clean_or_match(const uint8_t *cur, const uint8_t *want, uint32_t n) {
    if (!memcmp(cur, want, n)) return 1;
    return (all_byte(cur, n, 0) || all_byte(cur, n, 0xcc)) ? 0 : -1;
}

static int g_hz_beside; /* 1 = FGNG is in this game: only the place it never plans for */
#define HZ_CAVE3_FG 0x08ecb200u
#ifdef HOST_TEST
static const int g_hz_need_base = 0;
#else
static const int g_hz_need_base = 1;
#endif

/* Does [rva, rva+n) overlap a line of an XML patch? */
static int hz_hits_xml(uint32_t rva, uint32_t n) {
    if (B3) {
        for (uint32_t g = 0; g < XP3_GROUP_COUNT; g++)
            for (uint32_t i = 0; i < XP3_GROUPS[g].count; i++) {
                const struct xp3_line *l = &XP3_GROUPS[g].lines[i];
                if (rva < l->rva + l->len && l->rva < rva + n) return 1;
            }
        return 0;
    }
    for (uint32_t g = 0; g < XP_GROUP_COUNT; g++)
        for (uint32_t i = 0; i < XP_GROUPS[g].count; i++) {
            const struct xp_line *l = &XP_GROUPS[g].lines[i];
            if (rva < l->rva + l->len && l->rva < rva + n) return 1;
        }
    return 0;
}

/* ViceTuner's cave first, else a clean spot in the .text tail that no XML patch uses. */
static int hz_find_cave(uint32_t pid, uint64_t base, uint32_t *rva, uint8_t want[sizeof(HZ_CAVE)], int *st) {
    uint8_t cur[sizeof(HZ_CAVE)];
    uint32_t r = HZ_CAVE_RVA;
    if (g_hz_beside) {
        if (!B3 || proc_read(pid, base + HZ_CAVE3_FG, cur, sizeof(cur))) return -1;
        hz_build_cave(want, HZ_CAVE3_FG);
        *rva = HZ_CAVE3_FG;
        return (*st = clean_or_match(cur, want, sizeof(cur))) >= 0 ? 0 : -1;
    }
    for (int first = 1; r + sizeof(cur) <= HZ_CAVE_END; r = first ? HZ_CAVE_START : r + 16u, first = 0) {
        if (!first && (r == HZ_CAVE_RVA || hz_hits_xml(r, sizeof(cur)))) continue;
        if (proc_read(pid, base + r, cur, sizeof(cur))) continue;
        hz_build_cave(want, r);
        if ((*st = clean_or_match(cur, want, sizeof(cur))) >= 0) { *rva = r; return 0; }
    }
    return -1;
}

static int hz_patch_got(uint32_t pid, uint64_t base, uint64_t fn_open, uint64_t cave_va) {
    uint64_t v = 0, rb = 0, page[512];
    int n = 0;
    if (!proc_read(pid, base + HZ_GOT_RVA, (uint8_t *)&v, 8)) {
        if (v == cave_va) return 1;
        if (v == fn_open)
            return (!proc_write(pid, base + HZ_GOT_RVA, (const uint8_t *)&cave_va, 8) &&
                    !proc_read(pid, base + HZ_GOT_RVA, (uint8_t *)&rb, 8) && rb == cave_va) ? 1 : -1;
    }
    for (uint32_t off = HZ_GOT_START; off < HZ_GOT_END; off += sizeof(page)) {
        if (proc_read(pid, base + off, (uint8_t *)page, sizeof(page))) continue;
        for (unsigned i = 0; i < 512; i++) {
            uint64_t a = base + off + i * 8u;
            if (page[i] == cave_va) n++;
            else if (page[i] == fn_open && !proc_write(pid, a, (const uint8_t *)&cave_va, 8) &&
                     !proc_read(pid, a, (uint8_t *)&rb, 8) && rb == cave_va) n++;
        }
    }
    return n;
}

/* Put the wrapper on sceVideoOutOpen. Runs while the game is frozen at launch;
 * thaws it while ld-elf loads libSceVideoOut and fills the GOT. */
static int hz_install(uint32_t pid, uint64_t base, int *frozen) {
    uint64_t syms[3] = { 0, 0, 0 }, slot = 0;
    uint8_t cur_syms[24], want[sizeof(HZ_CAVE)], cur[sizeof(HZ_CAVE)], zero4[4] = { 0, 0, 0, 0 };
    unsigned tries, ready = 0;
    int thawed = 0, have = 0, sym_st = -1, cave_st = -1;
    uint32_t cave_rva = HZ_CAVE_RVA;

    for (tries = 0; tries < 800u; tries++) {           /* 800 x 5 ms */
        if (vo_syms(pid, syms) == 0) {
            have = 1;
            if (!ready) ready = tries + 1u;
            if ((!proc_read(pid, base + HZ_GOT_RVA, (uint8_t *)&slot, 8) && slot) || tries + 1u - ready >= 60u)
                break;
        }
        if (*frozen) { xp_kill(pid, SIGCONT); *frozen = 0; thawed = 1; }
        if (xp_kill(pid, 0)) return 0;
        usleep(5000);
    }
    if (thawed && !xp_kill(pid, SIGSTOP)) *frozen = 1;
    if (!have) { logmsg("WARN", "refresh_hz: libSceVideoOut not ready after 4 s: 60 Hz"); return 0; }

    if (proc_read(pid, base + HZ_SYM_RVA, cur_syms, 24) ||
        (sym_st = clean_or_match(cur_syms, (const uint8_t *)syms, 24)) < 0) {
        logmsg("WARN", "refresh_hz: RELRO padding 0x%08x not free: 60 Hz", HZ_SYM_RVA);
        return 0;
    }
    if (hz_find_cave(pid, base, &cave_rva, want, &cave_st)) {
        logmsg("WARN", "refresh_hz: no free cave for the wrapper: 60 Hz");
        return 0;
    }
    if (!sym_st && (proc_write(pid, base + HZ_SYM_RVA, (const uint8_t *)syms, 24) ||
                    proc_read(pid, base + HZ_SYM_RVA, cur_syms, 24) || memcmp(cur_syms, syms, 24))) {
        logmsg("WARN", "refresh_hz: symbol table write failed: 60 Hz");
        return 0;
    }
    if (!cave_st && (proc_write(pid, base + cave_rva, want, sizeof(want)) ||
                     proc_read(pid, base + cave_rva, cur, sizeof(cur)) || memcmp(cur, want, sizeof(want)))) {
        logmsg("WARN", "refresh_hz: cave write failed at 0x%08x: 60 Hz", cave_rva);
        return 0;
    }
    if (!sym_st || !cave_st) proc_write(pid, base + HZ_STATUS_RVA, zero4, 4);
    if (hz_patch_got(pid, base, syms[0], base + cave_rva) <= 0) {
        logmsg("WARN", "refresh_hz: sceVideoOutOpen GOT slot not found: 60 Hz");
        return 0;
    }
    logmsg("OK", "refresh_hz: sceVideoOutOpen wrapper at 0x%08x", cave_rva);
    return 1;
}

static struct { int pending; unsigned long deadline; } hz;
static const char *volatile g_hz_why = "wait"; /* web UI: wait on tv late fail fg off */

static int hz_apply(uint32_t pid, uint64_t base) {
    uint8_t lock = 0xffu;
    int r = vt_apply(pid, base, "refresh_hz", VT_SEL(VT_HZ), VT_SELN(VT_HZ));
    if (r) proc_write(pid, base + VT_G_REQUESTED_FRAMELOCK, &lock, 1); /* SetFlipRate recalculates */
    g_hz_why = r ? "on" : "fail";
    return vt_log("refresh_hz", r);
}

/* At launch, game frozen. */
static void hz_boot(uint32_t pid, uint64_t base, int *frozen) {
    uint32_t st = 0, cur_us = 0;
    hz.pending = 0;
    g_hz_why = g_refresh_hz == 60 ? "off" : "wait";
    if (g_refresh_hz == 60) return;
    proc_read(pid, base + HZ_STATUS_RVA, (uint8_t *)&st, 4);
    proc_read(pid, base + VT_G_TARGET_FRAMETIME_US, (uint8_t *)&cur_us, 4);
    if (st == 1u) { hz_apply(pid, base); return; }
    if (st == 2u) { g_hz_why = "tv"; logmsg("INFO", "refresh_hz: the TV has no 120 Hz: 60 Hz"); return; }
    if (cur_us != 0) {
        g_hz_why = "late";
        logmsg("WARN", "refresh_hz: game was already running; start this ELF before the game for 120 Hz");
        return;
    }
    if (hz_install(pid, base, frozen) > 0) { hz.pending = 1; hz.deadline = elapsed_ms() + 15000ul; }
    else g_hz_why = "fail";
}

/* After launch: wait for sceVideoOutOpen to report the result. */
static void hz_tick(uint32_t pid, uint64_t base, unsigned long now) {
    uint32_t st = 0;
    if (!hz.pending) return;
    proc_read(pid, base + HZ_STATUS_RVA, (uint8_t *)&st, 4);
    if (st == 1u) {
        hz.pending = 0;
        logmsg("OK", "refresh_hz: HDMI 120 Hz active");
        if (hz_apply(pid, base)) notify_raw("VIREE VI | 120 Hz on");
    } else if (st == 2u) {
        hz.pending = 0;
        g_hz_why = "tv";
        logmsg("INFO", "refresh_hz: the TV has no 120 Hz: 60 Hz");
    } else if ((long)(now - hz.deadline) >= 0) {
        hz.pending = 0;
        g_hz_why = "fail";
        logmsg("WARN", "refresh_hz: no sceVideoOutOpen within 15 s: 60 Hz");
    }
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
    int      last_hour;  /* -1 = unknown */
    uint32_t hours;      /* game hours on the current weather */
    unsigned long hour_ms; /* real time of the last hour change */
    unsigned long tick_ms; /* real time of the last counted hour (clock or fallback) */
    unsigned long seen_ms; /* last look at the clock */
    int      clk;        /* 0 = not seen moving yet, 1 = moves, 2 = stands still: fallback */
    unsigned long wait_ms; /* last "waiting" log; 0 = not waiting */
    int      cur;        /* WXP preset in force */
    int      res;        /* 1 = weather-type indices resolved: direct method (no mailbox) */
    int32_t  tidx[WXP_N];
    unsigned long res_ms;
    int      applied;    /* WXP preset last logged as set; -1 = none */
    unsigned fights;     /* times the game changed the weather back (logged every 100) */
} wx;

/* Markov state -> preset, preset -> mailbox state (fallback) */
static const uint8_t WX_MK2P[WX_N] = { WXP_SUNNY, WXP_RAIN, WXP_FOG, WXP_THUNDERSTORM };
static const uint8_t WX_P2MK[WXP_N] = { WX_SUNNY, WX_SUNNY, WX_SUNNY, WX_RAIN, WX_FOG, WX_FOG, WX_RAIN,
                                        WX_RAIN, WX_RAIN, WX_STORM, WX_STORM, WX_STORM, WX_STORM };

/* The weather block. Newer build: CWeather state at 0x0d6b2750 (HSgod/ViceTuner v2.4.1), the block around it
 * assumed unchanged (wx_resolve must find the weather table there before anything is written). */
#define WX_B        (B3 ? 0x0d6b2440u : 0x0d796a00u)
#define WX_TCNT_RVA (WX_B + 0x000u) /* u32: weather types */
#define WX_TTBL_RVA (WX_B + 0x038u) /* ptr: weather types, 56 B each, u32 hash at +0 */
#define WX_TCUR_RVA (WX_B + 0x310u) /* {prev idx, next idx, float blend} */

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
        !proc_read(pid, base + XP_WX_CAVE_RVA, cur, sizeof(cur)) && !memcmp(cur, XP_WX_CAVE, sizeof(cur))) {
        logmsg("OK", "weather_markov: mailbox hook already in place");
        return 1;
    }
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

static int wr(uint32_t pid, uint64_t a, const void *v, uint32_t n) { return proc_write(pid, a, (const uint8_t *)v, n); }

/* Find the weather-type index of every preset (GTAVI CustomPatch method). */
static int wx_resolve(uint32_t pid, uint64_t base) {
    static uint8_t buf[0x100 * 56];
    uint32_t cnt = 0; uint64_t tbl = 0;
    if (rd(pid, base + WX_TCNT_RVA, &cnt, 4) || !cnt || cnt > 0x100) return 0;
    if (rd(pid, base + WX_TTBL_RVA, &tbl, 8) || !tbl || rd(pid, tbl, buf, cnt * 56u)) return 0;
    int found = 0;
    for (int p = 0; p < WXP_N; p++) {
        wx.tidx[p] = -1;
        for (uint32_t i = 0; i < cnt; i++) {
            uint32_t h; memcpy(&h, buf + i * 56u, 4);
            if (h == WXP[p].hash) { wx.tidx[p] = (int32_t)i; found++; break; }
        }
    }
    if (wx.tidx[WXP_SUNNY] < 0 || found < 4) return 0;
    logmsg("OK", "weather: %d of %d weathers found in the game's weather table (%u types): direct method", found, WXP_N, cnt);
    return 1;
}

/* Hold one weather type, every tick (as GTAVI CustomPatch): clear the game's own
 * transition / forced / script weather and set {idx, idx, 0.0}. */
static void wx_hold(uint32_t pid, uint64_t base) {
    int p = wx.cur;
    if (wx.tidx[p] < 0) p = WX_MK2P[WX_P2MK[p]];   /* preset missing in this game build */
    if (wx.tidx[p] < 0) p = WXP_SUNNY;
    int32_t idx = wx.tidx[p], v = 0, m1 = -1;
    uint8_t b = 0, one = 1;
    if (!rd(pid, base + WX_B + 0x368u, &v, 4) && v != -1) {
        uint8_t z[20]; int32_t a[2] = { -1, -1 }; float f[2] = { 0.0f, 45.0f }; uint32_t zero = 0;
        memcpy(z, a, 8); memcpy(z + 8, f, 8); memcpy(z + 16, &zero, 4);
        wr(pid, base + WX_B + 0x368u, z, 20);
    }
    if (!rd(pid, base + WX_B + 0x330u, &v, 4) && v != -1) wr(pid, base + WX_B + 0x330u, &m1, 4);
    if (!rd(pid, base + WX_B + 0x34cu, &v, 4) && v != -1) wr(pid, base + WX_B + 0x34cu, &m1, 4);
    if (!rd(pid, base + WX_B + 0x598u, &v, 4) && v != -1) wr(pid, base + WX_B + 0x598u, &m1, 4);
    if (!rd(pid, base + WX_B + 0x350u, &b, 1) && b != 1) wr(pid, base + WX_B + 0x350u, &one, 1);
    uint8_t cur[12], want[12]; float zf = 0.0f;
    memcpy(want, &idx, 4); memcpy(want + 4, &idx, 4); memcpy(want + 8, &zf, 4);
    int rf = rd(pid, base + WX_TCUR_RVA, cur, 12);
    if (rf || memcmp(cur, want, 12)) {
        if (wr(pid, base + WX_TCUR_RVA, want, 12)) {
            if (wx.applied != -2) { wx.applied = -2; logmsg("WARN", "weather: write failed"); }
            return;
        }
        if (wx.applied == wx.cur && ++wx.fights % 100 == 1)
            logmsg("INFO", "weather: the game changed the weather, %s set again (%u times)", WXP[wx.cur].name, wx.fights);
    }
    if (wx.applied != wx.cur) {
        wx.applied = wx.cur; wx.fights = 0;
        logmsg("OK", "weather: %s set (weather type %d)%s", WXP[wx.cur].name, idx, p != wx.cur ? ", not in this game: nearest used" : "");
    }
}

static void wx_tick(uint32_t pid, uint64_t base, unsigned long now) {
    static int paused_logged;
    if (!g_markov && !g_wx_lock) return;
    if (g_snow_live) {
        if (!paused_logged) { paused_logged = 1; logmsg("INFO", "weather_markov: paused while snow is on"); }
        return;
    }
    paused_logged = 0;
    if (wx.pid != pid) {
        memset(&wx, 0, sizeof(wx));
        wx.pid = pid;
        wx.rng = g_seed ? g_seed : ((uint32_t)now * 2654435761u) | 1u;
        wx.state = (int)(wx_rand() % WX_N);
        wx.cur = g_wx_lock ? (int)g_wx_lock - 1 : WX_MK2P[wx.state];
        wx.next_switch = now + 30000ul;      /* first weather 30 s after attach */
        wx.last_hour = -1;
        wx.hour_ms = wx.tick_ms = wx.seen_ms = now;
        wx.clk = 0;
        wx.applied = -1;
        wx.res_ms = now - 5000ul;
    }
    if (!wx.res && now - wx.res_ms >= 5000ul) { wx.res_ms = now; wx.res = wx_resolve(pid, base); }
    if (!wx.res) { /* mailbox fallback until the weather table is readable (older build only) */
        if (B3) return;
        if (wx.hooked < 0) return;
        if (!wx.hooked) {
            wx.hooked = wx_install(pid, base);
            if (wx.hooked <= 0) { if (!wx.hooked) wx.hooked = 0; return; }
        }
    }
    /* game clock: count hours on the current weather (also during missions) */
    {
        uint32_t h = 99;
        unsigned long gap = now - wx.seen_ms;
        wx.seen_ms = now;
        if (gap > 60000ul) { wx.hour_ms += gap; wx.tick_ms += gap; } /* rest mode: that time does not count */
        int32_t c[8];
        int ok = !rd(pid, base + WX_CLOCK_RVA, c, sizeof(c)) && c[0] >= 0 && c[0] <= 7 && c[1] >= 1 && c[1] <= 31 &&
                 c[2] >= 0 && c[2] <= 11 && c[3] >= 1970 && c[3] <= 2038 && c[4] >= 0 && c[4] <= 23 &&
                 c[5] >= 0 && c[5] <= 59 && c[6] >= 0 && c[6] <= 59;
        if (ok) h = (uint32_t)c[4];
        if (ok && (int)h != wx.last_hour) {
            if (wx.last_hour >= 0) {
                if (wx.clk != 1) logmsg("INFO", "game clock: moves (hour %d -> %u, %04d-%02d-%02d)", wx.last_hour, h, c[3], c[2] + 1, c[1]);
                wx.clk = 1;
                wx.hours += (uint32_t)((h + 24 - (uint32_t)wx.last_hour) % 24); /* also a jump (sleep, skip) */
                wx.retries = 0; /* re-assert at most 3 times per game hour */
            }
            wx.last_hour = (int)h;
            wx.hour_ms = wx.tick_ms = now;
        } else if (ok && wx.clk != 2 && now - wx.hour_ms >= WX_CLOCK_STILL_MS) {
            wx.clk = 2;
            logmsg("WARN", "game clock: hour %u has not changed for 10 minutes (paused, or wrong address): counting 2 real minutes per game hour", h);
        }
        if ((!ok || wx.clk == 2) && now - wx.tick_ms >= 120000ul) { /* no clock: 1 game hour = 2 real minutes */
            wx.hours++;
            wx.tick_ms = now;
            wx.retries = 0;
        }
    }
    if ((long)(now - wx.next_try) < 0) return;
    wx.next_try = now + 1000ul;

    /* Mailbox method: respect mission / script weather (the direct method overrides it, as GTAVI CustomPatch) */
    uint8_t ovr = 0; int32_t force_w = -1, script_w = -1;
    int rf = rd(pid, base + WX_B + 0x350u, &ovr, 1) | rd(pid, base + WX_B + 0x368u, &force_w, 4) |
             rd(pid, base + WX_B + 0x34cu, &script_w, 4);
    if (!wx.res && (rf || ovr || force_w != -1 || script_w >= 0)) {
        if (!wx.wait_ms || now - wx.wait_ms >= 300000ul) {
            wx.wait_ms = now ? now : 1;
            logmsg("INFO", "weather_markov: waiting, game weather is set by a mission/script (override=%u forced=%d script=%d%s, game hour %d)",
                   ovr, force_w, script_w, rf ? ", read failed" : "", wx.last_hour);
        }
        return;
    }
    if (wx.wait_ms) { wx.wait_ms = 0; logmsg("INFO", "weather_markov: mission/script weather ended"); }

    int due = g_hold_h ? (wx.started ? wx.hours >= g_hold_h : (long)(now - wx.next_switch) >= 0)
                       : (long)(now - wx.next_switch) >= 0;
    if (!wx.started && g_wx_lock) wx.cur = (int)g_wx_lock - 1;
    if (due) {
        wx.hours = 0;
        if (!wx.started) {
            wx.started = 1;
            logmsg("INFO", "weather_markov: start with %s (holds %u %s)", WXP[wx.cur].name,
                   g_hold_h ? g_hold_h : g_interval_min, g_hold_h ? "game hours" : "minutes");
        } else {
            int nxt;
            if (g_wx_lock) nxt = (int)g_wx_lock - 1;
            else { wx.state = wx_next(wx.state); nxt = WX_MK2P[wx.state]; }
            if (g_hold_h) logmsg("INFO", "weather_markov: %s -> %s (after %u game hours)", WXP[wx.cur].name, WXP[nxt].name, g_hold_h);
            else logmsg("INFO", "weather_markov: %s -> %s", WXP[wx.cur].name, WXP[nxt].name);
            wx.cur = nxt;
        }
        wx.retries = 0;
        wx.next_switch = now + (unsigned long)g_interval_min * 60000ul;
    }
    if (!wx.started) return;
    if (wx.res) { wx_hold(pid, base); return; }
    int mk = WX_P2MK[wx.cur];
    if (wx_current_cycle(pid, base) == WX[mk].cyc_h) return;
    if (wx.retries >= 3) return;

    uint32_t req[2] = { WX[mk].set_h, WX[mk].cyc_h }, pending = 1;
    if (!proc_write(pid, base + XP_WX_MBOX_RVA + 4u, (const uint8_t *)req, 8) &&
        !proc_write(pid, base + XP_WX_MBOX_RVA, (const uint8_t *)&pending, 4)) {
        wx.retries++;
        wx.next_try = now + 15000ul;
        logmsg("INFO", "weather_markov: requested %s (mailbox, try %u/3)", WX[mk].name, wx.retries);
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

/* -------------------------------------------------------------- real snow */

#include "snow.h"
#include "rain.h"
#include "stuck.h"
#include "focus.h"
#include "relation.h"
#include "water_sun.h"
#include "update.h"

static unsigned long g_attach_ms, g_snow_ms, g_cfg_ms;

static int g_guard_armed;
static void guard_arm(unsigned long now);

static void snow_tick(uint32_t pid, uint64_t base, unsigned long now) {
    if (!g_build) return;
    if (now - g_attach_ms < XP_SNOW_DELAY_MS || now - g_snow_ms < 500ul) return;
    g_snow_ms = now;
    /* weather_snow and snow_intensity can be changed in the config while playing */
    if (now - g_cfg_ms >= 5000ul) {
        char line[128];
        FILE *f = fopen(XP_CONFIG_PATH, "r");
        g_cfg_ms = now;
        while (f && fgets(line, sizeof(line), f)) {
            if (!strncmp(line, "weather_snow=", 13)) g_snow = strtoul(line + 13, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "rain_fix=", 9)) g_rain = strtoul(line + 9, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "leonida_weather_fix=", 20)) g_stuck = strtoul(line + 20, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "max_focus_save=", 15)) g_focus = strtoul(line + 15, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "water_sun_fix=", 14)) g_water = strtoul(line + 14, NULL, 10) ? 1 : 0;
            else if (!strncmp(line, "weather_lock=", 13)) {
                uint32_t l = wx_lock_parse(line + 13);
                if (l != g_wx_lock) { /* apply now */
                    g_wx_lock = l;
                    if (l && wx.started) { wx.cur = (int)l - 1; wx.retries = 0; wx.hours = 0; wx.next_switch = now + (unsigned long)g_interval_min * 60000ul; }
                    logmsg("INFO", "weather_lock=%s", wx_lock_name(l));
                }
            }
            else if (!strncmp(line, "snow_intensity=", 15)) {
                uint32_t v = (uint32_t)strtoul(line + 15, NULL, 10);
                g_snow_lv = v >= 1 && v <= 3 ? v : 2;
            }
        }
        if (f) fclose(f);
    }
    {
        int was = sn.pid == pid && sn.active;
        sn_tick(pid, base, (int)g_snow, g_snow_lv, now);
        if (sn.active && !was) guard_arm(now);
        if (!sn.active && was) { remove(XP_GUARD_PATH); g_guard_armed = 0; } /* snow turned off */
        g_snow_live = sn.active;
    }
}

#include "radio.h"
#include "fg.h"
#include "web.h"
#include "tile.h"

/* ------------------------------------------------------------- crash guard */

static int g_guard_armed;

static unsigned long g_guard_ms;

/* At attach: a guard left from the last run means the game died within 60 s
 * after snow went on -> turn snow off. */
static void guard_check(void) {
    FILE *f = fopen(XP_GUARD_PATH, "r");
    if (f) {
        fclose(f);
        remove(XP_GUARD_PATH);
        if (g_snow) {
            g_snow = 0;
            config_save();
            logmsg("WARN", "CrashGuard 60s: game died within 60 s last time -> weather_snow=0 (set it back to 1 in config.txt to retry)");
            notify_raw("VIREE VI | CrashGuard: game crashed last time, snow turned off");
        } else {
            logmsg("WARN", "CrashGuard 60s: game died within 60 s last time (snow already off)");
        }
    }
    g_guard_armed = 0;
    if (!g_snow) logmsg("INFO", "snow: weather_snow=0 in config.txt (off)");
}

/* Armed when snow goes on (not at attach: a game closed before snow started is not a snow crash). */
static void guard_arm(unsigned long now) {
    FILE *f = fopen(XP_GUARD_PATH, "w");
    if (!f) { logmsg("WARN", "CrashGuard: cannot write %s", XP_GUARD_PATH); return; }
    fprintf(f, "applying\n");
    fclose(f);
    g_guard_armed = 1;
    g_guard_ms = now;
    logmsg("INFO", "CrashGuard 60s armed (snow on)");
}

static void guard_tick(unsigned long now) {
    if (!g_guard_armed || now - g_guard_ms < XP_GUARD_MS) return;
    remove(XP_GUARD_PATH);
    g_guard_armed = 0;
    logmsg("OK", "CrashGuard 60s: cleared cleanly after 60 s healthy uptime");
}

int main(void) {
    uint32_t pid = 0;
    uint64_t base = 0;
    int replaced = 0;
    unsigned long last_scan = 0, last_update = 0;
    time_t cfg_mtime = 0;
    uint32_t fg_wait_pid = 0;
    unsigned long fg_wait_since = 0;
    uint32_t seen_pid = 0;          /* the game process and when it was first seen; running = already there at our first look */
    unsigned long seen_at = 0;
    int seen_running = 0, first_scan = 1;
    int update_checked = 0;

    ps5_set_name(XP_PROC_NAME);
    ps5_sys_init_clock();
    int moved = xp_move_old_data(XP_OLD_DIR, XP_DATA_DIR, "/xmlpatch.log", "/viree_vi.log"); /* before the log opens */
    ps5_log_open(XP_DATA_DIR, XP_LOG_PATH);
    if (moved) logmsg(moved > 0 ? "OK" : "WARN", moved > 0 ? "settings moved from %s to %s" : "cannot move %s to %s: default settings", XP_OLD_DIR, XP_DATA_DIR);
    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);
    signal(SIGPIPE, SIG_IGN);

    if (lock_instance("VIREE_VI", (uint16_t)XP_LOCK_PORT, &replaced) != 0) {
        logmsg("ERR", "lock port %u busy; exiting", XP_LOCK_PORT);
        ps5_sys_cleanup();
        return 1;
    }
    if (config_load() != 0) {
        config_defaults();
        if (config_save() == 0) logmsg("INFO", "created default config at %s", XP_CONFIG_PATH);
    }
    if (g_web && !web_start()) tile_setup();
    {
        uint8_t on[XP_GROUP_COUNT];
        char list[1024];
        size_t L = 0;
        effective_on(on, 0, NULL);
        list[0] = 0;
        for (uint32_t i = 0; i < XP_GROUP_COUNT; i++)
            if (on[i] && L < sizeof list - 64) L += (size_t)snprintf(list + L, sizeof list - L, "%s%s", L ? " " : "", XP_GROUPS[i].key);
        int pro = xp_is_pro();
        logmsg("INFO", "start: v" XP_VERSION ", console %s, weather_markov=%u lock=%s, snow=%u, radio=%u, station=%u, web=%u",
               pro == 1 ? "PS5 Pro" : pro == 0 ? "base PS5" : "not known", g_markov, wx_lock_name(g_wx_lock), g_snow,
               g_radio, g_station, g_web);
        logmsg("INFO", "start: patches on: %s", L ? list : "none");
    }
    fg_look();
    fg_hand();
    notify_raw("VIREE VI v" XP_VERSION " | ready%s", g_web && g_web_fd >= 0 ? " | web UI port 8095" : "");
    logmsg("INFO", "daemon started (%u patches, replaced=%d)", XP_GROUP_COUNT, replaced);

    while (g_running) {
        unsigned long now = elapsed_ms();
        /* FGNG starts the game: its "launch: resumed" must be seen at once */
        if (g_fg_on && fg_wait_pid && now - fg_wait_since < 5000ul) fg_bb_tick();
        fg_hz_tick(now);
        /* auto update only while no game is attached: at start, then every 6 hours */
        if (!pid && g_auto_update && (!update_checked || now - last_update >= XP_UPDATE_EVERY_MS)) {
            update_checked = 1;
            last_update = now;
            if (!find_gtavi() && pm_self_update()) break;
            now = elapsed_ms();
        }
        /* 50 ms while waiting for the game when 120 Hz is on: the hook must be in before sceVideoOutOpen */
        if (now - last_scan >= (pid ? 500ul : (g_fg_on ? 100ul : g_refresh_hz != 60 ? 50ul : 1000ul))) {
            uint32_t p = find_gtavi();
            last_scan = now;
            if (!pid) {
                int was = g_fg_on;
                fg_look();
                if (g_fg_on != was && !p) fg_hand();
            }
            if (g_fg_on) fg_bb_tick();
            /* FGNG runs: it stops the game at its launch and writes its code then; this ELF
             * keeps out of the game until that is long done (test3 on hardware: both in the game at once at its
             * start, then the console went down). 45 s, as the ELF attached when FGNG ran beside it without trouble */
            int fg_in = g_fg_on && !(p && p == g_fg_left_pid); /* FGNG is, or may come, in this game */
            if (p && p != pid && p != seen_pid) { seen_pid = p; seen_at = now; seen_running = first_scan; }
            first_scan = 0;
            if (g_fg_on && !fg_in && p != pid) logmsg("INFO", "FGNG leaves this start alone: patches and 120 Hz go in now");
            if (fg_in && p && p != pid) {
                if (p != fg_wait_pid) {
                    fg_wait_pid = p; fg_wait_since = now;
                    if (fhz.pid != p) g_hz_why = g_refresh_hz == 60 ? "off" : "wait";
                    logmsg("INFO", "FGNG runs: GTA VI pid %u seen; waiting %lu s for FGNG's start before attaching",
                           p, XP_FG_WAIT_MS / 1000ul);
                }
                if (now - fg_wait_since < XP_FG_WAIT_MS) p = 0;
            }
            /* config.txt changed while no game runs: read again for the next start */
            struct stat cst;
            if (!pid && !p && !stat(XP_CONFIG_PATH, &cst) && cst.st_mtime != cfg_mtime) {
                if (cfg_mtime) {
                    if (config_load() != 0) { config_defaults(); config_save(); }
                    if (g_fg_on) fg_hand();
                }
                if (!stat(XP_CONFIG_PATH, &cst)) cfg_mtime = cst.st_mtime;
            }
            if (p != pid) {
                if (pid) {
                    logmsg("INFO", "GTA VI pid %u exited %lu s after its start%s", pid, (now - seen_at) / 1000ul,
                           g_late_n ? ", before the patches that wait 45 s" : "");
                    focus_gone(pid, now);
                }
                g_late_n = 0;
                pid = 0; base = 0; hz.pending = 0;
                g_st_pid = 0; g_st_patches = 0;
                if (p) {
                    int frozen = 0, close_late = 0;
                    if (config_load() != 0) { config_defaults(); config_save(); }
                    if (!fg_in && g_refresh_hz != 60 && !xp_kill(p, SIGSTOP)) frozen = 1;
                    if (eboot_base(p, &base) == 0 && base) {
                        pid = p;
                        g_attach_ms = now;
                        g_guard_armed = 0;
                        guard_check();
                        logmsg("INFO", "attached PPSA38500 pid=%u base=0x%llx%s", pid, (unsigned long long)base,
                               frozen ? " (frozen for 120 Hz)" : "");
                        g_build = xp_build_detect(pid, base);
                        logmsg(g_build ? "INFO" : "WARN", "game build: %s", g_build == 3 ? "newer update (003): its own patch table"
                               : g_build == 2 ? "the build the patches were made for (002)"
                               : "not known (another game update?): no patch is written");
                        xp_game_version(g_build, g_game_ver);
                        logmsg("INFO", "game version: %s", g_game_ver[0] ? g_game_ver : "param.json not readable");
                        int n = 0;
                        if (!g_build) notify_raw("VIREE VI | unknown game update: patches off");
                        else {
                            g_close_wrote = 0;
                            g_late_hold = B3;
                            n = apply_all(pid, base);
                            if (g_late_n) logmsg("INFO", "patches: %d more go in 45 s after the game's start", g_late_n);
                            close_late = g_close_wrote && (seen_running || elapsed_ms() - seen_at >= XP_SAVE_MOUNT_MS);
                        }
                        if (!g_build) ;
                        else if (fg_in) { /* 120 Hz went in at the launch or not at all (fg_hz_go) */
                            if (!strcmp(g_hz_why, "wait") && fhz.pid != pid) g_hz_why = "late";
                        }
                        else hz_boot(pid, base, &frozen);
                        logmsg("INFO", "patch pass complete: %d patch(es) active", n);
                        g_st_pid = pid; g_st_patches = n;
                        notify_raw("VIREE VI | %d patch(es) active%s", n, g_markov ? " + Markov weather" : "");
                        if (close_late) {
                            logmsg("WARN", "close_game_fix came too late for this start (it must be in within about 6 s): closing the game may hang or end in CE-108255-1. Save first; the next start is covered when this ELF runs before the game");
                            notify_raw("VIREE VI | Close game fix came too late this time: save before you close the game");
                        }
                    }
                    if (frozen) xp_kill(p, SIGCONT);
                }
            }
        }
        if (pid && g_late_n && now - seen_at >= XP_LATE_MS) {
            g_st_patches += apply_late(pid, base);
            notify_raw("VIREE VI | %d patch(es) active", g_st_patches);
        }
        if (pid && g_build) {
            hz_tick(pid, base, now);
            wx_tick(pid, base, now);
            snow_tick(pid, base, now);
            rain_tick(pid, base, (int)g_rain, now);
            stuck_tick(pid, base, g_stuck && !g_markov && !g_wx_lock, now);
            focus_tick(pid, base, (int)g_focus, now);
            ws_tick(pid, now);
            relation_tick(pid, base, now);
        }
        if (pid) {
            guard_tick(now);
            radio_tick(pid, base, now);
        }
        usleep(pid ? 200000 : 20000);
    }
    if (pid && sn.active) sn_off(pid, base);
    if (pid && st.pid == pid && (st.in || st.have)) st_undo(base);
    if (pid && rf.nundo) rf_undo(pid); /* a new copy of this ELF plans it again */
    logmsg("INFO", "daemon shutting down");
    ps5_sys_cleanup();
    return 0;
}
