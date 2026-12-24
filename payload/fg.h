/* fg.h -- running beside FGNG (FrameGen NextGeneration, ps5-fg-ng.elf, Swordpdf; after LPZ Framegen by HSgod and
 * Lilpez), sent as its own payload. This ELF has no frame generation of its own and hands nothing to FGNG. When a
 * process ps5-fg-ng.elf runs, this ELF
 *  - leaves 120 Hz to FGNG (refresh_hz not applied, the game not frozen at launch),
 *  - keeps out of the game for 45 s after it appears (FGNG stops the game at its launch and writes its code then), and
 *    writes its own patches after that (a cave FGNG holds is skipped, never written over),
 *  - but goes in at once, 120 Hz too, when FGNG says it leaves this start alone (g_fg_left_pid),
 *  - mirrors FGNG's log into ours.
 * Included by main.c after radio.h. */

#ifndef XP_FG_DIR
#define XP_FG_DIR "/data/ps5-fg-ng"
#endif
#define XP_FG_PROC "ps5-fg-ng.elf"

/* g_fg_on (main.c): its process runs (looked at while no game is attached) */

#ifdef HOST_TEST
static int xp_test_fgng_running;
static int fgng_running(void) { return xp_test_fgng_running; }
#else
static int fgng_running(void) { return ps5_proc_named(XP_FG_PROC); }
#endif

static void fg_look(void) {
    int on = fgng_running();
    if (on != g_fg_on)
        logmsg("INFO", on ? "FGNG (" XP_FG_PROC ") runs: 120 Hz left to it, our patches written 45 s after the "
                            "game appears"
                          : "FGNG not running: our 120 Hz patch as usual");
    g_fg_on = on;
}

/* the console: 1 = PS5 Pro, 0 = base PS5, -1 = not known. The direct memory (FGNG's test: 12438 MiB on a base PS5,
 * 13654 MiB on a Pro) is the console's only while a game runs; else what FGNG kept (state/console.txt: pro / base) */
#ifdef HOST_TEST
static long long xp_test_direct_mem = 12438ll << 20; /* base PS5 unless a test says otherwise */
static long long xp_direct_mem(void) { return xp_test_direct_mem; }
#else
int64_t sceKernelGetDirectMemorySize(void);
static long long xp_direct_mem(void) { return (long long)sceKernelGetDirectMemorySize(); }
#endif
static int xp_is_pro(void) {
    long long b = xp_direct_mem();
    if (b >= (8ll << 30)) return b >= (13056ll << 20);
    char w[16] = "";
    FILE *f = fopen(XP_FG_DIR "/state/console.txt", "r");
    if (f) {
        if (!fgets(w, sizeof w, f)) w[0] = 0;
        fclose(f);
    }
    return !strncmp(w, "pro", 3) ? 1 : !strncmp(w, "base", 4) ? 0 : -1;
}

/* Earlier versions handed our cave patches to FGNG as an XML file in its patches folder; no more: removed if there */
#ifndef XP_FG_XML_DIR
#define XP_FG_XML_DIR XP_FG_DIR "/patches"
#endif
#define XP_FG_XML XP_FG_XML_DIR "/gtavi_xml_patch.xml"

static void fg_remove_old_xml(void) {
    if (!unlink(XP_FG_XML)) logmsg("INFO", "FGNG: our old patch file " XP_FG_XML " removed (no hand-over any more)");
}

/* FGNG's own log (its black box, /data/ps5-fg-ng/blackbox.txt) into ours, line by line as "FGNG" lines: one log tells
 * what both did, in order. Only lines written after this ELF started; its "<ms> ms <date> <time> " head is left out
 * (our lines have the time). Called once a second from the main loop. */
#ifndef XP_FG_BB
#define XP_FG_BB XP_FG_DIR "/blackbox.txt"
#endif
static long g_fg_bb_off = -1;
static char g_fg_bb_part[512];
static size_t g_fg_bb_plen;

/* The game start FGNG leaves alone (its launch code 11 = nothing touched: Auto-Launch Off, or the start after one that
 * went wrong): no reason to wait, and FGNG's own Close game fix and 120 Hz are not in that game. Not when ps5-mvfg is
 * the reason: that one hooks the same start. */
static uint32_t g_fg_left_pid;
static uint32_t fg_left_pid(const char *l) {
    int code = 0, hooked = 1;
    unsigned p = 0;
    if (sscanf(l, "launch ended: code %d, pid %u, hooked %d", &code, &p, &hooked) != 3) return 0;
    return code == 11 && !hooked && !strstr(l, "mvfg") ? p : 0;
}

static void fg_bb_line(char *l) {
    char *p = strstr(l, " ms ");
    if (p && p - l < 14) { /* "<ms> ms YYYY-MM-DD HH:MM:SS " */
        p += 4;
        for (int sp = 0; *p && sp < 2; p++) if (*p == ' ') sp++;
        l = p;
    }
    if (*l) logmsg("FGNG", "%s", l);
    uint32_t lp = fg_left_pid(l);
    if (lp) g_fg_left_pid = lp;
}

static void fg_bb_tick(void) {
    struct stat st;
    if (stat(XP_FG_BB, &st) != 0) return;
    if (g_fg_bb_off < 0 || st.st_size < g_fg_bb_off) { /* first look: from its end; shorter: started anew */
        g_fg_bb_off = g_fg_bb_off < 0 ? (long)st.st_size : 0;
        g_fg_bb_plen = 0;
        if (g_fg_bb_off) return;
    }
    if (st.st_size == g_fg_bb_off) return;
    FILE *f = fopen(XP_FG_BB, "r");
    if (!f) return;
    char buf[2048];
    size_t n;
    fseek(f, g_fg_bb_off, SEEK_SET);
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
        g_fg_bb_off += (long)n;
        for (size_t i = 0; i < n; i++) {
            if (buf[i] == '\n') {
                g_fg_bb_part[g_fg_bb_plen] = 0;
                fg_bb_line(g_fg_bb_part);
                g_fg_bb_plen = 0;
            } else if (g_fg_bb_plen < sizeof g_fg_bb_part - 1) {
                g_fg_bb_part[g_fg_bb_plen++] = buf[i];
            }
        }
    }
    fclose(f);
}
