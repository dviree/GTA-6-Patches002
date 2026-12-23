/* max_stats: Strength, Cardio and Focus at 4/4 for Jason and Lucia, where the game's story script keeps them (the
 * levels in the stats menu, stored in the save). Only data is read and written; no game code is called or changed.
 * Where the levels lie: found by GronedWaffel (Caminos GTA VI Story Trainer). Own code.
 *
 * script thread table -> story thread -> its globals -> the 1 MiB script heaps they point into -> one record per
 * character: +0 type, +8 character, +0x1c three times {level 0..3, xp, stage}, +0x48 six list pointers 0x18 apart.
 * A record is only used when all of that fits and there is exactly one for the character. */
/* u32 slots; the table's pointer follows at +8. Newer build: matched between both builds' code (tools/match_builds.py);
 * the layout below is assumed unchanged there and checked before every write. */
#define ST_CAP_RVA (B3 ? 0x0e4629d0u : 0x0e546310u)
#define ST_STORY   0x5b5eeffeu
#define ST_GLOBALS 50168u
#define ST_ARENA   0x100000u
#define ST_CHUNK   0x10000u

static const struct { uint32_t h; const char *name; } ST_WHO[2] = { { 0x072b3ff4u, "Lucia" }, { 0xd058819fu, "Jason" } };
static struct {
    uint32_t pid;
    int stop, said, idx, n;         /* idx < n: a search runs, one heap per tick */
    unsigned long next;
    uint64_t arena[16];
    uint64_t at[2];                 /* the records in use, 0 = none */
    uint64_t hit[2]; int hits[2];   /* found by the running search */
    uint64_t undone[2]; int did[2]; unsigned long low[2]; /* st_undo */
} sts;

static int st_heap(uint64_t p) { return p >= 0x1000000000ull && p < 0x2000000000ull && !(p & 7); }
static int st_gc(uint64_t p) { return p >= 0xf000000000ull && p < 0xf100000000ull && !(p & 7); }

/* The whole record at p, checked; lv = its first level field */
static int st_record(uint32_t pid, uint64_t p, int who, uint32_t lv[9]) {
    uint8_t b[0x78];
    uint32_t h;
    uint64_t type, l0, l;
    if (rd(pid, p, b, sizeof(b))) return 0;
    memcpy(&type, b, 8);
    memcpy(&h, b + 8, 4);
    if (h != ST_WHO[who].h || type >> 40 != 8) return 0;
    memcpy(lv, b + 0x1c, 36);
    if (lv[0] > 3 || lv[3] > 3 || lv[6] > 3) return 0;
    memcpy(&l0, b + 0x48, 8);
    if (!st_gc(l0)) return 0;
    for (unsigned k = 1; k < 6; k++) {
        memcpy(&l, b + 0x48 + k * 8, 8);
        if (l != l0 + k * 0x18u) return 0;
    }
    return 1;
}

/* The script heaps the story script points into; 0 = the story is not loaded */
static int st_arenas(uint32_t pid, uint64_t base) {
    static uint64_t g[ST_GLOBALS / 8];
    static uint8_t slot[4096 * 16];
    uint32_t cap = 0, id;
    uint64_t tbl = 0, thr, glob = 0;
    int n = 0;
    if (rd(pid, base + ST_CAP_RVA, &cap, 4) || !cap || cap > 4096 || rd(pid, base + ST_CAP_RVA + 8, &tbl, 8) ||
        !st_heap(tbl) || rd(pid, tbl, slot, cap * 16u)) return 0;
    for (uint32_t i = 0; i < cap && !glob; i++) {
        memcpy(&id, slot + i * 16u, 4);
        memcpy(&thr, slot + i * 16u + 8, 8);
        if (!id || !st_heap(thr) || rd(pid, thr + 0x2b8, &id, 4) || id != ST_STORY) continue;
        if (rd(pid, thr + 0x2c0, &glob, 8) || !st_heap(glob)) return 0;
    }
    if (!glob) return 0;
    uint32_t got = 0;               /* the block may be shorter on another build */
    while (got < ST_GLOBALS) {
        uint32_t k = ST_GLOBALS - got < 4096 ? ST_GLOBALS - got : 4096;
        if (rd(pid, glob + got, (uint8_t *)g + got, k)) break;
        got += k;
    }
    for (unsigned i = 0; i < got / 8 && n < 16; i++) {
        uint64_t a = g[i] & ~(uint64_t)(ST_ARENA - 1);
        int k = 0;
        if (!st_gc(g[i])) continue;
        while (k < n && sts.arena[k] != a) k++;
        if (k == n) sts.arena[n++] = a;
    }
    return n;
}

static void st_scan(uint32_t pid, uint64_t arena) {
    static uint8_t b[ST_CHUNK];
    uint32_t h, lv[9];
    for (uint32_t o = 0; o < ST_ARENA; o += ST_CHUNK) {
        if (rd(pid, arena + o, b, ST_CHUNK)) continue;
        for (uint32_t i = 0; i < ST_CHUNK; i += 8) {
            memcpy(&h, b + i, 4);
            for (int w = 0; w < 2; w++)
                if (h == ST_WHO[w].h && o + i >= 8 && st_record(pid, arena + o + i - 8, w, lv)) {
                    sts.hit[w] = arena + o + i - 8;
                    sts.hits[w]++;
                }
        }
    }
}

/* ---- the player's own levels, kept in a file before anything is raised, so that turning max_stats off undoes it */
#ifndef XP_STATS_BK
#define XP_STATS_BK "/data/gtavi_xml/max_stats_backup.txt"
#endif
static struct { int have[2]; uint32_t lv[2][9]; } st_bk;

static int st_bk_read(int have[2], uint32_t lv[2][9]) {
    char line[200];
    FILE *f = fopen(XP_STATS_BK, "r");
    have[0] = have[1] = 0;
    if (!f) return 0;
    while (fgets(line, sizeof(line), f)) {
        uint32_t h, v[9];
        if (sscanf(line, "%x %u %u %u %u %u %u %u %u %u", &h, &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7], &v[8]) != 10 ||
            v[0] > 3 || v[3] > 3 || v[6] > 3) continue;
        for (int w = 0; w < 2; w++) if (h == ST_WHO[w].h) { have[w] = 1; memcpy(lv[w], v, sizeof(v)); }
    }
    fclose(f);
    return have[0] || have[1];
}

/* 0 = on disk and read back the same */
static int st_bk_write(void) {
    int have[2];
    uint32_t lv[2][9];
    FILE *f = fopen(XP_STATS_BK ".tmp", "w");
    if (!f) return -1;
    fprintf(f, "# your own levels before max_stats: character, then level (0 = 1/4), xp, stage for Strength, Cardio, Focus\n");
    for (int w = 0; w < 2; w++) {
        const uint32_t *v = st_bk.lv[w];
        if (st_bk.have[w])
            fprintf(f, "%08x %u %u %u %u %u %u %u %u %u\n", ST_WHO[w].h, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8]);
    }
    int bad = fflush(f) || fsync(fileno(f));
    if (fclose(f) || bad || rename(XP_STATS_BK ".tmp", XP_STATS_BK)) return -1;
    st_bk_read(have, lv);
    for (int w = 0; w < 2; w++)
        if (have[w] != st_bk.have[w] || (have[w] && memcmp(lv[w], st_bk.lv[w], sizeof(lv[w])))) return -1;
    return 0;
}

/* Levels below 4/4 go to 4/4; the old ones go to the file first. -1 = failed */
static int st_raise(uint32_t pid, int w) {
    static const uint32_t top[3] = { 3, 0, 0 };
    uint32_t lv[9], back[9], *own = st_bk.lv[w];
    if (!st_record(pid, sts.at[w], w, lv)) { sts.at[w] = 0; return 0; }
    if (lv[0] == 3 && lv[3] == 3 && lv[6] == 3) return 0;
    for (int s = 0; s < 9; s += 3) {
        if (st_bk.have[w] && (lv[s] == 3 || (own[s] < 3 && own[s] > lv[s]))) continue; /* 4/4 by us, or an older save */
        memcpy(own + s, lv + s, 12);
    }
    st_bk.have[w] = 1;
    if (st_bk_write()) { logmsg("WARN", "max_stats: cannot keep your own levels in %s: nothing changed", XP_STATS_BK); return -1; }
    logmsg("INFO", "max_stats: %s has Strength %u/4, Cardio %u/4, Focus %u/4 (kept for undo)", ST_WHO[w].name, lv[0] + 1, lv[3] + 1, lv[6] + 1);
    for (int s = 0; s < 3; s++)
        if (lv[s * 3] != 3 && wr(pid, sts.at[w] + 0x1c + (unsigned)s * 12u, top, 12)) return -1;
    if (!st_record(pid, sts.at[w], w, back) || back[0] != 3 || back[3] != 3 || back[6] != 3) return -1;
    logmsg("OK", "max_stats: %s set to 4/4", ST_WHO[w].name);
    return 0;
}

/* max_stats=0 with levels in the file: put them back where the save still has our 4/4. The file stays until a later
 * game start finds a save without them (5 minutes long); then it is renamed, so that levels earned by playing are
 * never lowered. */
static int st_undo(uint32_t pid, int w, unsigned long now) {
    uint32_t lv[9], back[9], *own = st_bk.lv[w];
    int ours = 0, still = 0;
    if (!st_record(pid, sts.at[w], w, lv)) { sts.at[w] = 0; return 0; }
    if (sts.undone[w] == sts.at[w]) return 0;
    for (int s = 0; s < 9; s += 3) if (own[s] < 3) { ours++; still += lv[s] == 3; }
    if (ours && still == ours) {
        for (int s = 0; s < 9; s += 3)
            if (own[s] < 3 && wr(pid, sts.at[w] + 0x1c + (unsigned)s * 4u, own + s, 12)) return -1;
        if (!st_record(pid, sts.at[w], w, back)) return -1;
        for (int s = 0; s < 9; s += 3) if (own[s] < 3 && back[s] != own[s]) return -1;
        sts.undone[w] = sts.at[w];
        sts.did[w] = 1;
        logmsg("OK", "max_stats: off: %s back to Strength %u/4, Cardio %u/4, Focus %u/4 (save the game to keep it)",
               ST_WHO[w].name, back[0] + 1, back[3] + 1, back[6] + 1);
        return 0;
    }
    if (sts.did[w]) return 0;
    if (!sts.low[w]) { sts.low[w] = now ? now : 1; return 0; }
    if (now - sts.low[w] < 300000ul) return 0;
    st_bk.have[w] = 0;
    logmsg("INFO", "max_stats: %s has own levels in this save: nothing left to undo", ST_WHO[w].name);
    if (st_bk.have[!w]) return st_bk_write();
    rename(XP_STATS_BK, XP_STATS_BK ".old");
    return 0;
}

static void stats_tick(uint32_t pid, uint64_t base, unsigned long now) {
    if (sts.pid != pid) {
        memset(&sts, 0, sizeof(sts));
        st_bk_read(st_bk.have, st_bk.lv);
        sts.pid = pid;
        sts.next = now + 60000ul;    /* the save must be loaded first */
        return;
    }
    if (sts.stop || (!g_max_stats && !st_bk.have[0] && !st_bk.have[1])) return;
    if (sts.idx < sts.n) {            /* searching */
        st_scan(pid, sts.arena[sts.idx++]);
        if (sts.idx < sts.n) return;
        for (int w = 0; w < 2; w++) sts.at[w] = sts.hits[w] == 1 ? sts.hit[w] : 0;
        if (!sts.at[0] || !sts.at[1]) {
            if (!(sts.said & 2)) logmsg("WARN", "max_stats: %d record(s) for Lucia, %d for Jason in %d script heaps (1 each needed)", sts.hits[0], sts.hits[1], sts.n);
            sts.said |= 2;
        }
    } else {
        if ((long)(now - sts.next) < 0) return;
        sts.next = now + 15000ul;
        uint32_t lv[9];
        for (int w = 0; w < 2; w++) if (sts.at[w] && !st_record(pid, sts.at[w], w, lv)) sts.at[w] = 0;
        if (!sts.at[0] || !sts.at[1]) {   /* first time, or another save was loaded */
            sts.idx = 0;
            memset(sts.hits, 0, sizeof(sts.hits));
            sts.n = st_arenas(pid, base);
            if (!sts.n && !(sts.said & 1)) { sts.said |= 1; logmsg("INFO", "max_stats: waiting for the story to load"); }
            if (sts.n) return;
        }
    }
    for (int w = 0; w < 2; w++)
        if (sts.at[w] && (g_max_stats ? st_raise(pid, w) : st_bk.have[w] ? st_undo(pid, w, now) : 0)) {
            sts.stop = 1;
            logmsg("WARN", "max_stats: failed for %s: off until the next game start", ST_WHO[w].name);
            return;
        }
}
