/* fg.h -- running beside FGNG (FrameGen NextGeneration, ps5-fg-ng.elf, Swordpdf; after LPZ Framegen by HSgod and
 * Lilpez), sent as its own payload. frame_gen=1 (default): when a process ps5-fg-ng.elf runs, this ELF
 *  - leaves FPS, resolution and 120 Hz to FGNG (fps / res_pct / refresh_hz not applied, the game not frozen at launch),
 *  - keeps out of the game for 45 s after it appears (FGNG stops the game at its launch and writes then),
 *  - hands its cave patches to FGNG (below) and does not write them itself: FGNG writes them at its launch stop and
 *    plans its own code in the .text padding around them,
 *  - mirrors FGNG's log into ours.
 * Included by main.c after radio.h. */

#ifndef XP_FG_DIR
#define XP_FG_DIR "/data/ps5-fg-ng"
#endif
#define XP_FG_PROC "ps5-fg-ng.elf"

/* g_fg_on (main.c): frame_gen=1 and its process runs (looked at while no game is attached) */

#ifdef HOST_TEST
static int xp_test_fgng_running;
static int fgng_running(void) { return xp_test_fgng_running; }
#else
static int fgng_running(void) { return ps5_proc_named(XP_FG_PROC); }
#endif

static void fg_look(void) {
    int on = g_fg && fgng_running();
    if (on != g_fg_on)
        logmsg("INFO", on ? "FGNG (" XP_FG_PROC ") runs: FPS / 120 Hz left to it, our cave patches go in through it, "
                            "attach 45 s after the game appears"
                          : "FGNG not running (or frame_gen=0): our FPS / 120 Hz patches and caves as usual");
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

/* a patch with code in the .text padding: FGNG's room too */
static int xp_has_cave(const struct xp_group *g) {
    for (uint32_t i = 0; i < g->count; i++)
        if (g->lines[i].rva >= XP_CAVE_LO && g->lines[i].rva < XP_CAVE_HI) return 1;
    return 0;
}

/* FGNG applies the XML files of its patches folder only with xml_patches 1 or 2 in its settings.txt (default 0). Set
 * to 1 when it is 0 or not there; a file it has not made yet is left alone (FGNG makes it at its first start). */
static int fg_settings_xml(void) {
    char text[8192], out[8400];
    FILE *f = fopen(XP_FG_DIR "/settings.txt", "r");
    if (!f) return -1;
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    int found = 0, changed = 0;
    size_t o = 0;
    for (char *l = text; *l && o < sizeof out - 64;) {
        char *e = strchr(l, '\n');
        size_t len = e ? (size_t)(e - l) + 1 : strlen(l);
        if (!strncmp(l, "xml_patches", 11) && (l[11] == '=' || l[11] == ' ')) {
            char *v = strchr(l, '=');
            int val = v ? atoi(v + 1) : 0;
            found = 1;
            if (val < 1) { o += (size_t)snprintf(out + o, sizeof out - o, "xml_patches=1\n"); changed = 1; l += len; continue; }
        }
        memcpy(out + o, l, len);
        o += len;
        l += len;
    }
    if (!found) { o += (size_t)snprintf(out + o, sizeof out - o, "%sxml_patches=1\n", o && out[o - 1] != '\n' ? "\n" : ""); changed = 1; }
    if (!changed) return 0;
    f = fopen(XP_FG_DIR "/settings.txt.tmp", "w");
    if (!f) return -1;
    fwrite(out, 1, o, f);
    if (fclose(f) != 0 || rename(XP_FG_DIR "/settings.txt.tmp", XP_FG_DIR "/settings.txt") != 0) return -1;
    logmsg("INFO", "FGNG: xml_patches=1 set in " XP_FG_DIR "/settings.txt (so it applies our cave patches)");
    return 1;
}

/* Our cave patches for FGNG: FGNG puts its own code in the same .text padding as our caves, at the game's launch stop,
 * before this ELF attaches (seen on hardware: its launch blob at 0x8f69300 over smooth steering). The cave patches that
 * are on go to FGNG as XML entries in its patches folder (with xml_patches=1 in its settings, fg_settings_xml): FGNG
 * writes them at the launch stop and plans its pieces clear of them (when it has room: not with Max Strength and Max
 * Cardio both on as well, FGNG's planner on the host). Written at start and after each change of config.txt while no
 * game runs; removed with frame_gen=0. */
#ifndef XP_FG_XML_DIR
#define XP_FG_XML_DIR XP_FG_DIR "/patches"
#endif
#define XP_FG_XML XP_FG_XML_DIR "/gtavi_xml_patch.xml"

static int fg_write_xml(void) {
    uint8_t on[XP_GROUP_COUNT];
    int n = 0;
    if (!g_fg) {
        unlink(XP_FG_XML);
        return 0;
    }
    effective_on(on, 0);
    mkdir(XP_FG_DIR, 0777);
    mkdir(XP_FG_XML_DIR, 0777);
    FILE *f = fopen(XP_FG_XML ".tmp", "w");
    if (!f) {
        logmsg("WARN", "frame_gen: " XP_FG_XML " not written");
        return -1;
    }
    fprintf(f, "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
               "<!-- written by GTAVI XML Patch v" XP_VERSION " at each start and config change: the patches it has on,"
               " for FGNG. Do not edit: change config.txt or the web UI. -->\n<Patch>\n");
    for (uint32_t g = 0; g < XP_GROUP_COUNT; g++) {
        int cave = xp_has_cave(&XP_GROUPS[g]);
        /* only the patches with code in the padding: the rest needs no room kept, and several are FGNG's own
         * built-in patches too (close game fix, no motion blur, ...) */
        if (!on[g] || !cave) continue;
        fprintf(f, "  <Metadata Name=\"GTAVI XML Patch: %s\" Author=\"GTAVI XML Patch\">\n    <PatchList>\n",
                XP_GROUPS[g].name);
        for (uint32_t i = 0; i < XP_GROUPS[g].count; i++) {
            const struct xp_line *l = &XP_GROUPS[g].lines[i];
            fprintf(f, "      <Line Type=\"bytes\" Address=\"0x%08x\" Value=\"", l->rva + 0x400000u);
            for (uint32_t k = 0; k < l->len; k++) fprintf(f, "%02x", l->data[k]);
            fprintf(f, "\"/>\n");
        }
        fprintf(f, "    </PatchList>\n  </Metadata>\n");
        n++;
    }
    fprintf(f, "</Patch>\n");
    if (fclose(f) != 0 || rename(XP_FG_XML ".tmp", XP_FG_XML) != 0) {
        logmsg("WARN", "frame_gen: " XP_FG_XML " not written");
        return -1;
    }
    logmsg("INFO", "frame_gen: %d patches handed to FGNG (" XP_FG_XML "): it writes them at the game's start", n);
    return n;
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

static void fg_bb_line(char *l) {
    char *p = strstr(l, " ms ");
    if (p && p - l < 14) { /* "<ms> ms YYYY-MM-DD HH:MM:SS " */
        p += 4;
        for (int sp = 0; *p && sp < 2; p++) if (*p == ' ') sp++;
        l = p;
    }
    if (*l) logmsg("FGNG", "%s", l);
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
