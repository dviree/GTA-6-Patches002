/* fg.h -- frame generation: FGNG (ps5-fg-ng.elf by HSgod and Lilpez, LPZ Framegen; GPL), embedded unchanged
 * (fgng_blob.S) and sent to the ELF loader on 127.0.0.1:9021 when this ELF starts, before the game: FGNG puts
 * its hook in at the game's start. Its settings: /data/ps5-fg-ng/settings.txt and its page on port 8111.
 * With frame_gen=1 this ELF leaves FPS, resolution and 120 Hz to FGNG (fps / res_pct / refresh_hz not applied,
 * the game is not frozen at launch: FGNG stops when another payload holds the game while it starts).
 * Included by main.c after radio.h. */
#ifdef HOST_TEST
static const unsigned char fgng_elf[] = { 0x7f, 'E', 'L', 'F' };
static const unsigned char *const fgng_elf_end = fgng_elf + sizeof(fgng_elf);
#else
extern const unsigned char fgng_elf[], fgng_elf_end[];
#endif

static int g_fg_sent;

/* 0 = sent, -1 = not (off, or no loader: then the file is left in /data/gtavi_xml for you to send). */
static int fg_start(void) {
    size_t n = (size_t)(fgng_elf_end - fgng_elf);
    if (!g_fg || g_fg_sent) return -1;
    g_fg_sent = 1;
    if (xp_to_loader(fgng_elf, n)) {
        FILE *f = fopen(XP_DATA_DIR "/ps5-fg-ng.elf", "wb");
        if (f) { fwrite(fgng_elf, 1, n, f); fclose(f); }
        logmsg("WARN", "frame_gen: ELF loader 127.0.0.1:%u not reachable: send " XP_DATA_DIR "/ps5-fg-ng.elf yourself",
               XP_LOADER_PORT);
        return -1;
    }
    logmsg("OK", "frame_gen: FGNG started (%lu bytes); settings on http://<PS5 IP>:8111/, our FPS / 120 Hz patches stay off",
           (unsigned long)n);
    return 0;
}
