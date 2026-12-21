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
static int xp_is_pro(void) {
    long long b = (long long)sceKernelGetDirectMemorySize();
#endif
    if (b < (8ll << 30)) return -1;
    return b >= (13056ll << 20);
}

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
