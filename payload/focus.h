/* max_focus_save: Focus at 4/4 for Jason and Lucia where the game's story script keeps it (the level in the stats menu,
 * stored in the save), and the way back: the player's own levels go to a file before anything is raised, and turning the
 * option off puts them back. Strength and Cardio are never written. Only data is read and written; no game code is
 * called or changed. Nothing is written until a record has stayed the same for 30 s: while a save loads, the game may
 * still move or fill it.
 * Where the levels lie: found by GronedWaffel (Caminos GTA VI Story Trainer). Own code.
 *
 * script thread table -> story thread -> its globals -> the 1 MiB script heaps they point into -> one record per
 * character: +0 type, +8 character, +0x1c three times {level 0..3, xp, stage} (Strength, Cardio, Focus), +0x48 six list
 * pointers 0x18 apart. A record is only used when all of that fits and there is exactly one for the character. */
/* u32 slots; the table's pointer follows at +8. Newer build: matched between both builds' code (tools/match_builds.py);
 * the layout below is assumed unchanged there and checked before every write. */
#define FS_CAP_RVA (B3 ? 0x0e4629d0u : 0x0e546310u)
#define FS_STORY   0x5b5eeffeu
#define FS_GLOBALS 50168u
#define FS_ARENA   0x100000u
#define FS_CHUNK   0x10000u

static const struct { uint32_t h; const char *name; } FS_WHO[2] = { { 0x072b3ff4u, "Lucia" }, { 0xd058819fu, "Jason" } };
static struct {
    uint32_t pid;
    int stop, said, idx, n;         /* idx < n: a search runs, one heap per tick */
    unsigned long next;
    uint64_t arena[16];
    uint64_t at[2];                 /* the records in use, 0 = none */
    uint64_t hit[2]; int hits[2];   /* found by the running search */
    uint32_t last[2][9]; int calm[2]; /* looks in a row with the same record */
    unsigned long wrote;            /* time of the last write, 0 = none */
    uint64_t undone[2]; int did[2]; unsigned long low[2]; /* fs_undo */
    int top[2];                     /* seen at 4/4 */
} fs;

static int fs_heap(uint64_t p) { return p >= 0x1000000000ull && p < 0x2000000000ull && !(p & 7); }
static int fs_gc(uint64_t p) { return p >= 0xf000000000ull && p < 0xf100000000ull && !(p & 7); }

/* The whole record at p, checked; lv = its first level field */
static int fs_record(uint32_t pid, uint64_t p, int who, uint32_t lv[9]) {
    uint8_t b[0x78];
    uint32_t h;
    uint64_t type, l0, l;
    if (rd(pid, p, b, sizeof(b))) return 0;
    memcpy(&type, b, 8);
    memcpy(&h, b + 8, 4);
    if (h != FS_WHO[who].h || type >> 40 != 8) return 0;
    memcpy(lv, b + 0x1c, 36);
    if (lv[0] > 3 || lv[3] > 3 || lv[6] > 3) return 0;
    memcpy(&l0, b + 0x48, 8);
    if (!fs_gc(l0)) return 0;
    for (unsigned k = 1; k < 6; k++) {
        memcpy(&l, b + 0x48 + k * 8, 8);
        if (l != l0 + k * 0x18u) return 0;
    }
    return 1;
}

/* The script heaps the story script points into; 0 = the story is not loaded */
static int fs_arenas(uint32_t pid, uint64_t base) {
    static uint64_t g[FS_GLOBALS / 8];
    static uint8_t slot[4096 * 16];
    uint32_t cap = 0, id;
    uint64_t tbl = 0, thr, glob = 0;
    int n = 0;
    if (rd(pid, base + FS_CAP_RVA, &cap, 4) || !cap || cap > 4096 || rd(pid, base + FS_CAP_RVA + 8, &tbl, 8) ||
        !fs_heap(tbl) || rd(pid, tbl, slot, cap * 16u)) return 0;
    for (uint32_t i = 0; i < cap && !glob; i++) {
        memcpy(&id, slot + i * 16u, 4);
        memcpy(&thr, slot + i * 16u + 8, 8);
        if (!id || !fs_heap(thr) || rd(pid, thr + 0x2b8, &id, 4) || id != FS_STORY) continue;
        if (rd(pid, thr + 0x2c0, &glob, 8) || !fs_heap(glob)) return 0;
    }
    if (!glob) return 0;
    uint32_t got = 0;               /* the block may be shorter on another build */
    while (got < FS_GLOBALS) {
        uint32_t k = FS_GLOBALS - got < 4096 ? FS_GLOBALS - got : 4096;
        if (rd(pid, glob + got, (uint8_t *)g + got, k)) break;
        got += k;
    }
    for (unsigned i = 0; i < got / 8 && n < 16; i++) {
        uint64_t a = g[i] & ~(uint64_t)(FS_ARENA - 1);
        int k = 0;
        if (!fs_gc(g[i])) continue;
        while (k < n && fs.arena[k] != a) k++;
        if (k == n) fs.arena[n++] = a;
    }
    return n;
}

static void fs_scan(uint32_t pid, uint64_t arena) {
    static uint8_t b[FS_CHUNK];
    uint32_t h, lv[9];
    for (uint32_t o = 0; o < FS_ARENA; o += FS_CHUNK) {
        if (rd(pid, arena + o, b, FS_CHUNK)) continue;
        for (uint32_t i = 0; i < FS_CHUNK; i += 8) {
            memcpy(&h, b + i, 4);
            for (int w = 0; w < 2; w++)
                if (h == FS_WHO[w].h && o + i >= 8 && fs_record(pid, arena + o + i - 8, w, lv)) {
                    fs.hit[w] = arena + o + i - 8;
                    fs.hits[w]++;
                }
        }
    }
}

#ifndef XP_FOCUS_BK
#define XP_FOCUS_BK XP_DATA_DIR "/max_focus_backup.txt"
#endif
#define FS_CALM  2              /* looks 15 s apart */
#define FS_GUARD_MS 60000ul
static int fs_hold;             /* the game ended right after a write: hands off until switched off and on, or a new start */

/* 12 bytes, only if the record is still what was read. proc_write, as every other patch: the plain write (proc_write_rw)
 * was refused on the console (user's log 2026-12-26, v2.0.10).
 * 1 = the game changed it meanwhile: later */
static int fs_put(uint32_t pid, int w, const uint32_t was[9], const uint32_t v[3], unsigned long now) {
    uint32_t lv[9], want[9];
    memcpy(want, was, sizeof(want));
    memcpy(want + 6, v, 12);
    if (!fs_record(pid, fs.at[w], w, lv) || memcmp(lv, was, sizeof(lv))) { fs.calm[w] = 0; return 1; }
    if (proc_write(pid, fs.at[w] + 0x34u, (const uint8_t *)v, 12)) {
        logmsg("WARN", "max_focus_save: the game's memory at 0x%llx refused the write", (unsigned long long)fs.at[w] + 0x34u);
        return -1;
    }
    if (!fs_record(pid, fs.at[w], w, lv) || memcmp(lv, want, 12 * 3)) {
        logmsg("WARN", "max_focus_save: written, but reads back as %u %u %u (wanted %u %u %u)", lv[6], lv[7], lv[8], v[0], v[1], v[2]);
        return -1;
    }
    memcpy(fs.last[w], want, sizeof(want));
    fs.wrote = now ? now : 1;
    return 0;
}

#define FS_FOCUS 6              /* lv[6..8], 12 bytes at +0x34 */
static struct { int have[2]; uint32_t lv[2][3]; } fs_bk;

static int fs_bk_read(int have[2], uint32_t lv[2][3]) {
    char line[200];
    FILE *f = fopen(XP_FOCUS_BK, "r");
    have[0] = have[1] = 0;
    if (!f) return 0;
    while (fgets(line, sizeof(line), f)) {
        uint32_t h, v[3];
        if (sscanf(line, "%x %u %u %u", &h, &v[0], &v[1], &v[2]) != 4 || v[0] > 2) continue;
        for (int w = 0; w < 2; w++) if (h == FS_WHO[w].h) { have[w] = 1; memcpy(lv[w], v, sizeof(v)); }
    }
    fclose(f);
    return have[0] || have[1];
}

/* 0 = on disk and read back the same */
static int fs_bk_write(void) {
    int have[2];
    uint32_t lv[2][3];
    FILE *f = fopen(XP_FOCUS_BK ".tmp", "w");
    if (!f) return -1;
    fprintf(f, "# your own Focus before max_focus_save: character, level (0 = 1/4), xp, stage. Needed to put it back: keep this file\n");
    for (int w = 0; w < 2; w++)
        if (fs_bk.have[w]) fprintf(f, "%08x %u %u %u\n", FS_WHO[w].h, fs_bk.lv[w][0], fs_bk.lv[w][1], fs_bk.lv[w][2]);
    int bad = fflush(f) || fsync(fileno(f));
    if (fclose(f) || bad || rename(XP_FOCUS_BK ".tmp", XP_FOCUS_BK)) return -1;
    fs_bk_read(have, lv);
    for (int w = 0; w < 2; w++)
        if (have[w] != fs_bk.have[w] || (have[w] && memcmp(lv[w], fs_bk.lv[w], sizeof(lv[w])))) return -1;
    return 0;
}

/* Below 4/4: to 4/4; the old level goes to the file first. -1 = failed */
static int fs_raise(uint32_t pid, int w, unsigned long now) {
    static const uint32_t top[3] = { 3, 0, 0 };
    uint32_t lv[9], *own = fs_bk.lv[w];
    fs.undone[w] = 0; fs.did[w] = 0; fs.low[w] = 0; /* turned on again: the next off is an undo of its own */
    if (!fs_record(pid, fs.at[w], w, lv)) { fs.at[w] = 0; return 0; }
    if (lv[FS_FOCUS] == 3) {
        if (!fs.top[w]) logmsg("OK", "max_focus_save: %s already has Focus 4/4 in the story data (xp %u, stage %u): nothing to write", FS_WHO[w].name, lv[7], lv[8]);
        fs.top[w] = 1;
        return 0;
    }
    if (!fs_bk.have[w] || lv[FS_FOCUS] >= own[0]) memcpy(own, lv + FS_FOCUS, 12); /* lower: an older save, the higher is kept */
    fs_bk.have[w] = 1;
    if (fs_bk_write()) { logmsg("WARN", "max_focus_save: cannot keep your own level in %s: nothing changed", XP_FOCUS_BK); return -1; }
    logmsg("INFO", "max_focus_save: %s has Focus %u/4 (kept for undo)", FS_WHO[w].name, lv[FS_FOCUS] + 1);
    int r = fs_put(pid, w, lv, top, now);
    if (r) return r < 0 ? -1 : 0;
    fs.top[w] = 1;
    logmsg("OK", "max_focus_save: %s set to Focus 4/4", FS_WHO[w].name);
    notify_raw("VIREE VI | Max Focus 4/4: %s", FS_WHO[w].name);
    return 0;
}

/* Turned off with a level in the file: put it back where the save still has our 4/4. The file stays until a later look
 * finds the save without it for 5 minutes; then it is renamed, so that a level earned by playing is never lowered. */
static int fs_undo(uint32_t pid, int w, unsigned long now) {
    uint32_t lv[9], *own = fs_bk.lv[w];
    fs.top[w] = 0;
    if (!fs_record(pid, fs.at[w], w, lv)) { fs.at[w] = 0; return 0; }
    if (fs.undone[w] == fs.at[w]) return 0;
    if (lv[FS_FOCUS] == 3) {
        int r = fs_put(pid, w, lv, own, now);
        if (r) return r < 0 ? -1 : 0;
        fs.undone[w] = fs.at[w];
        fs.did[w] = 1;
        logmsg("OK", "max_focus_save: off: %s back to Focus %u/4 (save the game to keep it)", FS_WHO[w].name, own[0] + 1);
        notify_raw("VIREE VI | Focus %u/4 back: %s. Save the game", own[0] + 1, FS_WHO[w].name);
        return 0;
    }
    if (fs.did[w]) return 0;
    if (!fs.low[w]) { fs.low[w] = now ? now : 1; return 0; }
    if (now - fs.low[w] < 300000ul) return 0;
    fs_bk.have[w] = 0;
    logmsg("INFO", "max_focus_save: %s has an own level in this save: nothing left to undo", FS_WHO[w].name);
    if (fs_bk.have[!w]) return fs_bk_write();
    rename(XP_FOCUS_BK, XP_FOCUS_BK ".old");
    return 0;
}

/* on = max_focus_save; may change while playing */
static void focus_tick(uint32_t pid, uint64_t base, int on, unsigned long now) {
    if (fs.pid != pid) {
        memset(&fs, 0, sizeof(fs));
        fs_bk_read(fs_bk.have, fs_bk.lv);
        fs.pid = pid;
        fs.next = now + 60000ul;    /* the save must be loaded first */
        return;
    }
    static int was_on;
    if (on != was_on) { was_on = on; fs_hold = 0; }
    if (fs.stop || fs_hold || (!on && !fs_bk.have[0] && !fs_bk.have[1])) return;
    if (fs.idx < fs.n) {            /* searching */
        fs_scan(pid, fs.arena[fs.idx++]);
        if (fs.idx < fs.n) return;
        for (int w = 0; w < 2; w++) {
            uint64_t a = fs.hits[w] == 1 ? fs.hit[w] : 0;
            if (a != fs.at[w]) fs.calm[w] = 0;
            fs.at[w] = a;
        }
        if (!fs.at[0] || !fs.at[1]) {
            if (!(fs.said & 2)) logmsg("WARN", "max_focus_save: %d record(s) for Lucia, %d for Jason in %d script heaps (1 each needed)", fs.hits[0], fs.hits[1], fs.n);
            fs.said |= 2;
        }
    } else {
        if ((long)(now - fs.next) < 0) return;
        fs.next = now + 15000ul;
        uint32_t lv[9];
        for (int w = 0; w < 2; w++) {
            if (fs.at[w] && !fs_record(pid, fs.at[w], w, lv)) fs.at[w] = 0;
            if (!fs.at[w]) fs.calm[w] = 0;
            else if (fs.calm[w] && !memcmp(lv, fs.last[w], sizeof(lv))) fs.calm[w]++;
            else { fs.calm[w] = 1; memcpy(fs.last[w], lv, sizeof(lv)); }
        }
        if (!fs.at[0] || !fs.at[1]) {   /* first time, or another save was loaded */
            fs.idx = 0;
            memset(fs.hits, 0, sizeof(fs.hits));
            fs.n = fs_arenas(pid, base);
            if (!fs.n && !(fs.said & 1)) { fs.said |= 1; logmsg("INFO", "max_focus_save: waiting for the story to load"); }
            if (fs.n && !(fs.said & 4)) { fs.said |= 4; logmsg("INFO", "max_focus_save: story loaded, looking through %d script heaps", fs.n); }
            if (fs.n) return;
        }
    }
    for (int w = 0; w < 2; w++)
        if (fs.at[w] && fs.calm[w] > FS_CALM && (on ? fs_raise(pid, w, now) : fs_bk.have[w] ? fs_undo(pid, w, now) : 0)) {
            fs.stop = 1;
            logmsg("WARN", "max_focus_save: failed for %s: off until the next game start", FS_WHO[w].name);
            return;
        }
}

/* The game is gone: right after a write of ours, the next start stays untouched */
static void focus_gone(uint32_t pid, unsigned long now) {
    if (fs.pid != pid || !fs.wrote || now - fs.wrote >= FS_GUARD_MS) return;
    fs_hold = 1;
    logmsg("WARN", "max_focus_save: the game ended %lu s after the write: rests now (switch it off and on to try again)", (now - fs.wrote) / 1000ul);
    notify_raw("VIREE VI | Max Focus rests: the game closed right after it");
}
