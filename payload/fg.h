/* fg.h -- frame generation: FGNG (FrameGen NextGeneration 1.0.0, Swordpdf/ps5-fgng, after LPZ Framegen by HSgod
 * and Lilpez; GPL-3.0-or-later) built into this ELF from its source (third_party/fgng, Makefile FG_*): its loader
 * code runs here as a thread (its main() renamed fgng_main), not as a second payload. It puts its hook in at each
 * game start. Its settings: /data/ps5-fg-ng/settings.txt and its page on port 8111. Its AUTO preset reads the
 * console: on a PS5 Pro 40 -> 120 with PSSR 35 %, on a base PS5 30 -> 60.
 * With frame_gen=1 this ELF leaves FPS, resolution and 120 Hz to FGNG (fps / res_pct / refresh_hz not applied,
 * the game is not frozen at launch: FGNG stops the game itself while it starts).
 * Included by main.c after radio.h. */

/* the console: 1 = PS5 Pro, 0 = base PS5, -1 = not known (FGNG's test: 12438 MiB direct memory on a base PS5,
 * 13654 MiB on a Pro) */
#ifdef HOST_TEST
static long long xp_test_direct_mem = 12438ll << 20; /* base PS5 unless a test says otherwise */
static int xp_is_pro(void) {
    long long b = xp_test_direct_mem;
#else
int64_t sceKernelGetDirectMemorySize(void);
int fgng_main(void);
int ng_console_read(const char *path); /* FGNG loader/screen.c: 0 not known, 1 base PS5, 2 PS5 Pro */
static int xp_is_pro(void) {
    long long b = (long long)sceKernelGetDirectMemorySize();
    /* before a game runs this process's reading is not the console's (seen on hardware: "console not known"):
     * then what FGNG kept from its last launch stop */
    if (b < (8ll << 30)) {
        int m = ng_console_read("/data/ps5-fg-ng/state/console.txt");
        return m == 2 ? 1 : m == 1 ? 0 : -1;
    }
    return b >= (13056ll << 20);
}
#endif
#ifdef HOST_TEST
    if (b < (8ll << 30)) return -1;
    return b >= (13056ll << 20);
}
#endif

static int g_fg_started;

#ifndef HOST_TEST
static void *fg_thread(void *arg) {
    (void)arg;
    int rc = fgng_main();
    logmsg(rc ? "WARN" : "INFO", "frame_gen: FGNG ended (%d)%s", rc,
           rc == 1 ? ": another FGNG is already with the game (a separate ps5-fg-ng.elf?)" : "");
    return NULL;
}
#endif

/* 0 = started, -1 = not (off, already started, or the thread could not be made). */
static int fg_start(void) {
    if (!g_fg || g_fg_started) return -1;
    g_fg_started = 1;
#ifndef HOST_TEST
    pthread_attr_t a;
    pthread_t t;
    pthread_attr_init(&a);
    pthread_attr_setstacksize(&a, 4u << 20);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    int e = pthread_create(&t, &a, fg_thread, NULL);
    pthread_attr_destroy(&a);
    if (e) {
        logmsg("WARN", "frame_gen: FGNG thread not started (%d)", e);
        return -1;
    }
#endif
    int pro = xp_is_pro();
    logmsg("OK", "frame_gen: FGNG 1.0.0 built in, running (%s: AUTO = %s); settings on http://<PS5 IP>:8111/, "
           "our FPS / 120 Hz patches stay off",
           pro == 1 ? "PS5 Pro" : pro == 0 ? "base PS5" : "console not known",
           pro == 1 ? "40 -> 120, PSSR 35 %" : "30 -> 60");
    return 0;
}

/* Our patches for FGNG: with frame_gen=1 FGNG puts its own code in the same .text padding as our caves, at the game's
 * launch stop, before this ELF writes anything (seen on hardware: its pieces at 0x8f69300.. took the places of
 * smooth steering and the others). So the patches that are on go to FGNG as XML entries in its patches folder
 * (only those with code in the padding; third_party/fgng/CHANGES.txt: that file's entries are always wanted): FGNG writes them at the launch stop and
 * plans its pieces clear of them. apply_all later finds them in (APPLIED(already)). Written at start and after each
 * change of config.txt while no game runs; removed with frame_gen=0. */
#ifndef XP_FG_XML_DIR
#define XP_FG_XML_DIR "/data/ps5-fg-ng/patches"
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
    mkdir("/data/ps5-fg-ng", 0777);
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
        int cave = 0;
        for (uint32_t i = 0; i < XP_GROUPS[g].count; i++)
            cave |= XP_GROUPS[g].lines[i].rva >= XP_CAVE_LO && XP_GROUPS[g].lines[i].rva < XP_CAVE_HI;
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
