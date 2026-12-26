/* fg.h -- running beside FGNG (FrameGen NextGeneration, ps5-fg-ng.elf, Swordpdf; after LPZ Framegen by HSgod and
 * Lilpez), sent as its own payload. This ELF has no frame generation of its own. When a
 * process ps5-fg-ng.elf runs, this ELF
 *  - puts its own 120 Hz (sceVideoOutOpen; FGNG hooks the buffer registration, the flip and the controller, not that one)
 *    in right after FGNG's launch stop, before the game opens its screen (fg_hz_go), unless FGNG asks for 120 Hz itself,
 *  - hands the patches that are on to FGNG as an XML file (fg_hand): FGNG writes them while the game is stopped at its
 *    launch, before the game runs, so ours are in from the first moment,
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
        logmsg("INFO", on ? "FGNG (" XP_FG_PROC ") runs: our patches go in through it at the "
                            "game's start, the rest 45 s later"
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

/* Our patches first: FGNG holds the game at its launch and then writes the XML files of its patches folder, each entry
 * all or none. An entry on a place FGNG needs itself is refused there; this ELF writes that one 45 s later. Two of us
 * writing at the launch took the console down (test3), so FGNG does the writing. Entries carry no AppVer: FGNG refuses
 * every one but its own version's, and checks the game's code itself. */
#ifndef XP_FG_XML_DIR
#define XP_FG_XML_DIR XP_FG_DIR "/patches"
#endif
#define XP_FG_XML XP_FG_XML_DIR "/viree_vi.xml"
#define XP_FG_XML_OLD XP_FG_XML_DIR "/gtavi_xml_patch.xml"
#define XP_FG_SET XP_FG_DIR "/settings.txt"
#ifndef XP_FG_HZ_GUARD
#define XP_FG_HZ_GUARD XP_DATA_DIR "/hz_beside_fgng.trying"
#endif

static int fg_other_xml(void) {
    DIR *d = opendir(XP_FG_XML_DIR);
    struct dirent *e;
    int n = 0;
    if (!d) return 0;
    while ((e = readdir(d))) {
        size_t l = strlen(e->d_name);
        if (l > 4 && !strcasecmp(e->d_name + l - 4, ".xml") && strcmp(e->d_name, "viree_vi.xml") && e->d_name[0] != '.') n++;
    }
    closedir(d);
    return n;
}

/* FGNG reads its patches folder only with xml_patches 1 or 2 (default 0). 0 -> 1, unless the folder has the player's own
 * XML files: those would come on too. 1 = on (already or now), 0 = left off, -1 = no settings file yet / not written */
static int fg_settings_xml(void) {
    static char text[32768], out[32900];
    FILE *f = fopen(XP_FG_SET, "r");
    if (!f) return -1;
    size_t n = fread(text, 1, sizeof text - 1, f), o = 0;
    fclose(f);
    if (n >= sizeof text - 1) return -1;
    text[n] = 0;
    int found = 0;
    for (char *l = text; *l;) {
        char *e = strchr(l, '\n');
        size_t len = e ? (size_t)(e - l) + 1 : strlen(l);
        const char *v = l + 11;
        if (!strncmp(l, "xml_patches", 11)) {
            while (*v == ' ') v++;
            if (*v == '=') {
                if (atoi(v + 1) >= 1) return 1;
                found = 1;
                memcpy(out + o, "xml_patches=1\n", 14);
                o += 14; l += len;
                continue;
            }
        }
        memcpy(out + o, l, len);
        o += len; l += len;
    }
    if (fg_other_xml()) return 0;
    if (!found) o += (size_t)snprintf(out + o, sizeof out - o, "%sxml_patches=1\n", o && out[o - 1] != '\n' ? "\n" : "");
    if (!(f = fopen(XP_FG_SET ".viree", "w"))) return -1;
    size_t w = fwrite(out, 1, o, f);
    if (fclose(f) != 0 || w != o || rename(XP_FG_SET ".viree", XP_FG_SET) != 0) { remove(XP_FG_SET ".viree"); return -1; }
    logmsg("INFO", "FGNG: xml_patches=1 set in " XP_FG_SET " (so it puts our patches in)");
    return 1;
}

/* v2.0.9 and v2.0.10 set FGNG's Frame Rates from 30 to 60 to 40 to 120 (mode=1); started like that the game closed 3 s
 * after FGNG's start on the newer update (user's logs 2026-12-26, 2 of 2). Put back once; a choice made after that is
 * the player's own. 1 = set back now, 0 = nothing to do, -1 = not written */
#ifndef XP_FG_MODE_DONE
#define XP_FG_MODE_DONE XP_DATA_DIR "/fgng_mode_back.done"
#endif
static int fg_mode_back(void) {
    static char text[32768], out[32900];
    if (access(XP_FG_MODE_DONE, F_OK) == 0) return 0;
    FILE *f = fopen(XP_FG_SET, "r");
    if (!f) return 0;
    size_t n = fread(text, 1, sizeof text - 1, f), o = 0;
    fclose(f);
    if (n >= sizeof text - 1) return -1;
    text[n] = 0;
    int back = 0;
    for (char *l = text; *l;) {
        char *e = strchr(l, '\n'), *v = l;
        size_t len = e ? (size_t)(e - l) + 1 : strlen(l), k;
        while (*v == ' ' || *v == '\t') v++;
        k = strcspn(v, " \t=\r\n");
        const char *q = v + k + strspn(v + k, " \t");
        if (*q == '=' && k == 4 && !strncmp(v, "mode", 4) && atoi(q + 1) == 1) {
            back = 1;
            memcpy(out + o, "mode=0\n", 7);
            o += 7;
        } else {
            memcpy(out + o, l, len);
            o += len;
        }
        l += len;
    }
    if (back) {
        if (!(f = fopen(XP_FG_SET ".viree", "w"))) return -1;
        size_t w = fwrite(out, 1, o, f);
        if (fclose(f) != 0 || w != o || rename(XP_FG_SET ".viree", XP_FG_SET) != 0) { remove(XP_FG_SET ".viree"); return -1; }
        logmsg("INFO", "FGNG set back from 40 to 120 to 30 to 60: the game closed at the start with it. 120 Hz comes from our own patch");
    }
    if ((f = fopen(XP_FG_MODE_DONE, "w"))) fclose(f);
    return back;
}

static void fg_xml_line(FILE *f, uint32_t rva, const uint8_t *b, uint32_t len) {
    fprintf(f, "      <Line Type=\"bytes\" Address=\"0x%08x\" Value=\"", rva + 0x400000u);
    for (uint32_t k = 0; k < len; k++) fprintf(f, "%02x", b[k]);
    fprintf(f, "\"/>\n");
}

/* Written while no game runs, at start and after a config change. Returns the patches handed over, -1 = not written. */
static int fg_hand(void) {
    uint8_t on[XP_GROUP_COUNT];
    char ver[16];
    int n = 0, b3;
    unlink(XP_FG_XML_OLD);
    if (!g_fg_on) { unlink(XP_FG_XML); return 0; }
    if (g_refresh_hz == 60) unlink(XP_FG_HZ_GUARD); /* off and on again = another try */
    xp_game_version(0, ver); /* the game does not run yet: the build from its param.json, "01.002.002" */
    if (strncmp(ver + 3, "002", 3) && strncmp(ver + 3, "003", 3)) {
        unlink(XP_FG_XML);
        logmsg("WARN", "FGNG: game version not known: our patches go in 45 s after the start");
        return -1;
    }
    b3 = ver[5] == '3';
    if (b3 && fg_mode_back() < 0) logmsg("WARN", "FGNG: " XP_FG_SET " not written: choose 30 to 60 in its Frame Rates");
    effective_on(on, 0, NULL);
    mkdir(XP_FG_XML_DIR, 0777);
    FILE *f = fopen(XP_FG_XML ".tmp", "w");
    if (!f) { logmsg("WARN", "FGNG: " XP_FG_XML " not written"); return -1; }
    fprintf(f, "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<!-- written by VIREE VI v" XP_VERSION ": the patches it has on. "
               "Change them in its config.txt or web UI, not here. -->\n<Patch>\n"
               /* an FGNG with tables for more than one game version reads only files that name the game */
               "  <TitleID>\n    <ID>" XP_TITLE "</ID>\n  </TitleID>\n");
    for (uint32_t g = 0; g < XP_GROUP_COUNT; g++) {
        const struct xp3_group *g3 = b3 ? xp3_find(XP_GROUPS[g].key) : NULL;
        if (!on[g] || (b3 && (!g3 || xp3_late(g3->key)))) continue; /* the late ones: this ELF writes them after 45 s */
        fprintf(f, "  <Metadata Title=\"VIREE VI\" Name=\"VIREE VI: %s\" Author=\"VIREE VI\" AppElf=\"eboot.bin\">\n    <PatchList>\n", XP_GROUPS[g].name);
        if (b3) for (uint32_t i = 0; i < g3->count; i++) fg_xml_line(f, g3->lines[i].rva, g3->lines[i].patch, g3->lines[i].len);
        else for (uint32_t i = 0; i < XP_GROUPS[g].count; i++) fg_xml_line(f, XP_GROUPS[g].lines[i].rva, XP_GROUPS[g].lines[i].data, XP_GROUPS[g].lines[i].len);
        fprintf(f, "    </PatchList>\n  </Metadata>\n");
        n++;
    }
    fprintf(f, "</Patch>\n");
    int bad = ferror(f);
    if (fclose(f) != 0 || bad || rename(XP_FG_XML ".tmp", XP_FG_XML) != 0) {
        remove(XP_FG_XML ".tmp");
        logmsg("WARN", "FGNG: " XP_FG_XML " not written");
        return -1;
    }
    int s = fg_settings_xml();
    if (s == 1) logmsg("OK", "FGNG: %d patches handed over: it puts them in at the game's start, before the game runs", n);
    else if (s == 0) logmsg("WARN", "FGNG: xml_patches=0 left as it is (your own XML files are in " XP_FG_XML_DIR "): ours go in 45 s after the start. Set XML Patches on in FGNG for the start");
    else logmsg("WARN", "FGNG: " XP_FG_SET " not there or not written: our patches go in 45 s after the start");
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

/* Our 120 Hz beside FGNG, newer update only. FGNG's log says when its launch stop is over; it then only reads until the
 * game registers its buffers, about 0.3 s later, and the game opens its screen before that. The game is stopped a few ms
 * for our writes. The guard file is there from the write until the game has run 60 s: found at a start = the last one
 * closed (or the console went down) and 120 Hz rests until refresh_hz is switched to 60 and back. */
static struct { uint32_t pid; int wait; unsigned long at; } fhz;
static int g_fg_hz_asked; /* FGNG asks for 120 Hz itself at this start */

static int fg_hz_sites(uint32_t pid, uint64_t base, int put) {
    struct vt_site *s = VT_SEL(VT_HZ);
    int bad = 0;
    if (put) return vt_apply(pid, base, "refresh_hz", s, VT_SELN(VT_HZ));
    for (unsigned i = 0; i < VT_SELN(VT_HZ); i++) bad |= proc_write(pid, base + s[i].rva, s[i].stock, s[i].len);
    return !bad;
}

static void fg_hz_go(uint32_t pid, unsigned long now) {
    uint64_t base = 0, sy[3], slot = 0;
    uint32_t us = 0;
    int frozen = 0, ok = 0;
    memset(&fhz, 0, sizeof fhz);
    if (g_refresh_hz == 60) { g_hz_why = "off"; return; }
    if (g_fg_hz_asked) { g_hz_why = "fg"; logmsg("INFO", "refresh_hz: FGNG asks for 120 Hz itself at this start"); return; }
    if (access(XP_FG_HZ_GUARD, F_OK) == 0) {
        g_hz_why = "rest";
        logmsg("WARN", "refresh_hz: the game closed within a minute the last time: 120 Hz rests. Set it to 60, start the game once, then auto to try again");
        return;
    }
    g_hz_why = "fail";
    if (xp_kill(pid, SIGSTOP)) return;
    frozen = 1;
    if (eboot_base(pid, &base) == 0 && (base || !g_hz_need_base) && (g_build = xp_build_detect(pid, base)) == 3 &&
        !proc_read(pid, base + VT_G_TARGET_FRAMETIME_US, (uint8_t *)&us, 4) && vo_syms(pid, sy) == 0 &&
        !proc_read(pid, base + HZ_GOT_RVA, (uint8_t *)&slot, 8)) {
        FILE *f;
        if (us) { g_hz_why = "late"; logmsg("WARN", "refresh_hz: the game had opened its screen already: 60 Hz this time"); }
        else if (slot != sy[0]) logmsg("WARN", "refresh_hz: sceVideoOutOpen is not the system's own in this game: 60 Hz");
        else if (!(f = fopen(XP_FG_HZ_GUARD, "w"))) logmsg("WARN", "refresh_hz: guard file not written: 60 Hz");
        else {
            fclose(f);
            g_hz_beside = 1;
            if (fg_hz_sites(pid, base, 1)) {
                ok = hz_install(pid, base, &frozen) > 0;
                if (!ok) fg_hz_sites(pid, base, 0);
            }
            g_hz_beside = 0;
            if (!ok) unlink(XP_FG_HZ_GUARD);
        }
    } else logmsg("INFO", "refresh_hz: beside FGNG only on the newer game update, and the game's screen functions must be there: 60 Hz");
    if (frozen) xp_kill(pid, SIGCONT);
    if (!ok) return;
    fhz.pid = pid; fhz.wait = 1; fhz.at = now;
    g_hz_why = "wait";
}

static void fg_hz_tick(unsigned long now) {
    uint64_t base = 0;
    uint32_t st = 0;
    uint8_t lock = 0xffu;
    if (!fhz.pid) return;
    if (xp_kill(fhz.pid, 0)) {
        logmsg("WARN", "refresh_hz: the game closed %lu s after our 120 Hz went in: it rests from the next start", (now - fhz.at) / 1000ul);
        notify_raw("VIREE VI | the game closed right after 120 Hz: it rests now");
        fhz.pid = 0; g_hz_why = "rest";
        return;
    }
    if (fhz.wait && eboot_base(fhz.pid, &base) == 0 && !proc_read(fhz.pid, base + HZ_STATUS_RVA, (uint8_t *)&st, 4)) {
        if (st == 1u) {
            proc_write(fhz.pid, base + VT_G_REQUESTED_FRAMELOCK, &lock, 1);
            fhz.wait = 0; g_hz_why = "on";
            logmsg("OK", "refresh_hz: HDMI 120 Hz active (our patch, FGNG at 30 to 60)");
            notify_raw("VIREE VI | 120 Hz on");
        } else if (st == 2u || now - fhz.at >= 15000ul) {
            fg_hz_sites(fhz.pid, base, 0);
            fhz.wait = 0; g_hz_why = st == 2u ? "tv" : "late";
            logmsg("WARN", st == 2u ? "refresh_hz: the TV has no 120 Hz: 60 Hz" : "refresh_hz: our patch came after the game opened its screen: 60 Hz this time");
        }
    }
    if (!fhz.wait && now - fhz.at >= 60000ul) { unlink(XP_FG_HZ_GUARD); fhz.pid = 0; }
}

static void fg_bb_line(char *l) {
    char *p = strstr(l, " ms ");
    if (p && p - l < 14) { /* "<ms> ms YYYY-MM-DD HH:MM:SS " */
        p += 4;
        for (int sp = 0; *p && sp < 2; p++) if (*p == ' ') sp++;
        l = p;
    }
    unsigned rp = 0;
    if (!strncmp(l, "launch: stopped;", 16)) g_fg_hz_asked = !strstr(l, "120 Hz not asked");
    else if (sscanf(l, "launch: resumed pid %u", &rp) == 1 && rp) fg_hz_go(rp, elapsed_ms()); /* before the log: every ms counts */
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
