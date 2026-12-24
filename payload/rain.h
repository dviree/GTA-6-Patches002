/* rain.h -- Rain fix, ported from Leonida Enhanced Edition (lowbit, github.com/lowbit/leonida-enhanced-edition,
 * GPL-3.0), src/weather_runtime.h at 976b991; the addresses for the older build are from its version 1.2.0.
 *
 * The seasons' rain types have a rain level (in their modifier), but they point at a cloud record without clouds,
 * and without clouds the game gives no rain. Each such type gets the cloud record of RAIN (rain level 0.8 or more)
 * or OVERCAST (below). Data writes only: that one pointer in each type. Nothing is written until RAIN and OVERCAST
 * are found by name, with the right clouds and a real rain level. Turned off, every pointer gets its own value back.
 * Included by main.c after snow.h. */
#define RF_BLK        (B3 ? 0x0d6b2440u : 0x0d796a00u) /* u32 weather types, u32 cloud records at +4 */
#define RF_TYPES      (RF_BLK + 0x38u)                 /* ptr: weather types, 56 B each */
#define RF_RECS       (RF_BLK + 0x18u)                 /* ptr: cloud records, 0x170 B each */
#define RF_REMAP      (RF_BLK + 0x54u)                 /* u32 count, ptr at +4: {base name, type name} */
#define RF_MOD_MAP    (B3 ? 0x0d6b2b98u : 0x0d797148u) /* {from, to} modifier names */
#define RF_MOD_N      (B3 ? 0x0d6b2bb8u : 0x0d797168u) /* u32 */
#define RF_DICT       (B3 ? 0x0d6b2bd8u : 0x0d797188u) /* ptr: {u32 name, u32, u64 modifier}, sorted; u16 count at +8 */
#define RF_RAIN_VAR   (B3 ? 504u : 500u)               /* the modifier variable that holds the rain level */
#define RF_RAIN_NAME      0x54a69840u
#define RF_OVERCAST_NAME  0xbb898d2du
#define RF_RAIN_CLOUD     0xd1171f87u
#define RF_OVERCAST_CLOUD 0x147a144fu
#define RF_MAXT 512u

struct rf_name { uint32_t from, to; };
struct rf_key {
    uint64_t types, clouds, names, dict;
    uint32_t nt, nc, nn, redirects, count;
    struct rf_name mods[4];
};
struct rf_type { uint32_t name, unused[2], modifier; uint8_t other[24]; uint64_t cloud, rest; };
struct rf_var { uint32_t var; float a, b; };
_Static_assert(sizeof(struct rf_type) == 0x38 && sizeof(struct rf_var) == 12, "weather type layout");

static struct {
    uint32_t pid;
    int      reported, on;       /* on = the plan has been written (or there was nothing to change) */
    unsigned nundo;
    unsigned long next, review;
    struct rf_key key;
    struct rf_type seen[RF_MAXT];
    struct { uint64_t at, orig, ours; } undo[RF_MAXT];
} rf;

static int rf_rd(uint64_t a, void *o, uint32_t n) { return proc_read(rf.pid, a, (uint8_t *)o, n); }
static int rf_wr8(uint64_t a, uint64_t v) {
    uint64_t back = ~v;
    return proc_write(rf.pid, a, (const uint8_t *)&v, 8) || rf_rd(a, &back, 8) || back != v ? -1 : 0;
}

static int rf_dry(uint32_t cloud) {
    return cloud == 0xa2db479fu || cloud == 0x6c98f28eu || cloud == 0x40ef5bd1u || cloud == 0x591dc3dau;
}
static uint32_t rf_cloud(uint32_t from, float rain) {
    if (!rf_dry(from) || !(rain > 0 && rain <= 1)) return from;
    return rain >= 0.8f ? RF_RAIN_CLOUD : RF_OVERCAST_CLOUD;
}

/* Every pointer that still holds our record gets its own value back. */
static int rf_undo(uint32_t pid) {
    int back = 0, gone = 0, failed = 0;
    if (rf.pid != pid) return 0;
    for (unsigned i = 0; i < rf.nundo; i++) {
        uint64_t cur = 0;
        /* snow holds this type right now: it puts back what it saved, so give it the game's value */
        for (int s = 0; s < 3; s++)
            if (sn.pid == pid && sn.vs[s].ent + 40 == rf.undo[i].at && sn.vs[s].has_p40 && sn.vs[s].p40 == rf.undo[i].ours)
                sn.vs[s].p40 = rf.undo[i].orig;
        if (rf_rd(rf.undo[i].at, &cur, 8)) failed++;
        else if (cur != rf.undo[i].ours) gone++; /* loaded again by the game */
        else if (rf_wr8(rf.undo[i].at, rf.undo[i].orig)) failed++;
        else back++;
    }
    if (rf.nundo) logmsg(failed ? "WARN" : "INFO", "rain_fix: off: %d weather types put back, %d already the game's, %d failed", back, gone, failed);
    memset(&rf, 0, sizeof(rf));
    return failed ? -1 : 0;
}

static int rf_tables(uint64_t base, struct rf_key *k) {
    uint16_t n = 0;
    memset(k, 0, sizeof(*k));
    if (rf_rd(base + RF_BLK, &k->nt, 4) || !k->nt || k->nt > RF_MAXT ||
        rf_rd(base + RF_BLK + 4, &k->nc, 4) || !k->nc || k->nc > 64 ||
        rf_rd(base + RF_TYPES, &k->types, 8) || !sn_ptr(k->types) ||
        rf_rd(base + RF_RECS, &k->clouds, 8) || !sn_ptr(k->clouds) ||
        rf_rd(base + RF_REMAP, &k->nn, 4) || !k->nn || k->nn > 64 ||
        rf_rd(base + RF_REMAP + 4, &k->names, 8) || !k->names ||
        rf_rd(base + RF_DICT, &k->dict, 8) || !k->dict ||
        rf_rd(base + RF_DICT + 8, &n, 2) || !n ||
        rf_rd(base + RF_MOD_N, &k->redirects, 4) || k->redirects > 4) return -1;
    k->count = n;
    return k->redirects && rf_rd(base + RF_MOD_MAP, k->mods, k->redirects * (uint32_t)sizeof(k->mods[0])) ? -1 : 0;
}

/* Rain level of a modifier: 0 = no rain, return -1 = not readable (yet). */
static int rf_level(const struct rf_key *k, uint32_t h, float *level) {
    static struct rf_var v[256];
    struct { uint32_t cap, count; uint64_t list; } head;
    uint32_t lo = 0, hi = k->count, x = 0;
    uint64_t obj = 0;
    uint8_t flags = 0;
    *level = 0;
    if (!h) return 0;
    for (uint32_t i = 0; i < k->redirects; i++) /* as the game: the first match, once */
        if (k->mods[i].from == h) { h = k->mods[i].to; break; }
    while (lo < hi) {
        uint32_t mid = (lo + hi) / 2;
        if (rf_rd(k->dict + (uint64_t)mid * 16u, &x, 4)) return -1;
        if (x < h) lo = mid + 1; else hi = mid;
    }
    if (!h || lo >= k->count || rf_rd(k->dict + (uint64_t)lo * 16u, &x, 4) || x != h ||
        rf_rd(k->dict + (uint64_t)lo * 16u + 8, &obj, 8) || !obj || rf_rd(obj + 0x48, &flags, 1)) return -1;
    if (flags & 0x80) return 0; /* disabled: the game skips it */
    if (rf_rd(obj, &head, sizeof(head)) || !head.count || !head.list || head.count > 256 ||
        rf_rd(head.list, v, head.count * (uint32_t)sizeof(*v))) return -1;
    for (uint32_t i = 0; i < head.count; i++)
        if (v[i].var == RF_RAIN_VAR) {
            if (!(v[i].a >= 0 && v[i].a <= 1)) return -1;
            *level = v[i].a;
            break;
        }
    return 0;
}

static int rf_index(const struct rf_key *k, uint64_t p) {
    uint64_t rel = p - k->clouds;
    return p >= k->clouds && rel < k->nc * 0x170ull && !(rel % 0x170u) ? (int)(rel / 0x170u) : -1;
}

/* Cloud record of the type a base name stands for, or -1 when anything about it is not as expected. */
static int rf_donor(const struct rf_key *k, const struct rf_name *names, const struct rf_type *t,
                    const uint32_t *cloud, uint32_t name, uint32_t expected) {
    uint32_t key = 0;
    int donor = -1;
    for (uint32_t i = 0; i < k->nn; i++) if (names[i].from == name) {
        if (key || !names[i].to) return -1;
        key = names[i].to;
    }
    if (!key) return -1;
    for (uint32_t i = 0; i < k->nt; i++) if (t[i].name == key) {
        int r = rf_index(k, t[i].cloud);
        float level;
        if (donor >= 0 || r < 0 || cloud[r] != expected) return -1;
        if (name == RF_RAIN_NAME && (rf_level(k, t[i].modifier, &level) || level < 0.8f)) return -1;
        donor = r;
    }
    return donor;
}

static void rain_tick(uint32_t pid, uint64_t base, int on, unsigned long now) {
    static struct rf_type t[RF_MAXT];
    static int target[RF_MAXT];
    struct rf_key k, check;
    struct rf_name names[64];
    uint32_t cloud[64];
    int planned = 0, missing = 0, changed = 0, failed = 0, held = 0;
    int32_t cur[3] = { -1, -1, -1 };

    if (rf.pid != pid) { memset(&rf, 0, sizeof(rf)); rf.pid = pid; }
    if (!on) { if (rf.nundo || rf.on || rf.next) rf_undo(pid); return; }
    if (now < rf.next) return;
    rf.next = now + 5000ul;
    if (rf_tables(base, &k)) {
        if (!rf.reported) logmsg("INFO", "rain_fix: waiting for the weather tables");
        rf.reported = 1; rf.on = 0;
        memset(&rf.key, 0, sizeof(rf.key));
        return;
    }
    if (memcmp(&rf.key, &k, sizeof(k))) { /* the same tables twice in a row before anything is planned */
        rf.key = k; rf.reported = 0; rf.review = 0; rf.on = 0;
        return;
    }
    if (rf_rd(k.types, t, k.nt * (uint32_t)sizeof(*t))) return;
    if (now < rf.review && !memcmp(t, rf.seen, k.nt * sizeof(*t))) return;
    if (rf_rd(k.names, names, k.nn * (uint32_t)sizeof(*names))) return;
    for (uint32_t i = 0; i < k.nc; i++) if (rf_rd(k.clouds + i * 0x170ull, &cloud[i], 4)) return;

    int rr = rf_donor(&k, names, t, cloud, RF_RAIN_NAME, RF_RAIN_CLOUD);
    int ro = rf_donor(&k, names, t, cloud, RF_OVERCAST_NAME, RF_OVERCAST_CLOUD);
    if (rr < 0 || ro < 0 || rr == ro) {
        if (rf.reported != 2) logmsg("INFO", "rain_fix: waiting: the game's RAIN / OVERCAST not verified (%d/%d)", rr, ro);
        rf.reported = 2;
        return;
    }
    /* snow on: the types in use now stay as they are (a weather change under snow crashed the game once) */
    if (g_snow_live) { rf_rd(base + SN_WCUR0, &cur[0], 4); rf_rd(base + SN_WCUR1, &cur[1], 4); rf_rd(base + SN_WCUR2, &cur[2], 4); }
    for (uint32_t i = 0; i < k.nt; i++) {
        float rain;
        uint32_t want;
        int from = rf_index(&k, t[i].cloud);
        target[i] = -1;
        if (from < 0 || !rf_dry(cloud[from]) || !t[i].name) continue;
        if (rf_level(&k, t[i].modifier, &rain)) { missing++; continue; }
        want = rf_cloud(cloud[from], rain);
        if (want == cloud[from]) continue;
        if ((int32_t)i == cur[0] || (int32_t)i == cur[1] || (int32_t)i == cur[2]) { held++; continue; }
        target[i] = want == RF_RAIN_CLOUD ? rr : ro;
        planned++;
    }
    if (rf_tables(base, &check) || memcmp(&check, &k, sizeof(k))) { memset(&rf.key, 0, sizeof(rf.key)); return; }
    for (uint32_t i = 0; i < k.nt; i++) {
        struct rf_type c;
        uint64_t at = k.types + i * sizeof(*t) + 0x28u, to;
        uint32_t after = 0;
        unsigned u = 0;
        if (target[i] < 0) continue;
        to = k.clouds + (uint64_t)target[i] * 0x170u;
        while (u < rf.nundo && rf.undo[u].at != at) u++;
        if (u == RF_MAXT || rf_rd(at - 0x28u, &c, sizeof(c)) || c.name != t[i].name || c.modifier != t[i].modifier ||
            c.cloud != t[i].cloud || rf_rd(to, &after, 4) || after != cloud[target[i]]) { failed++; continue; }
        /* noted before the write, so that a half failed one is put back too */
        rf.undo[u].at = at; rf.undo[u].orig = c.cloud; rf.undo[u].ours = to;
        if (u == rf.nundo) rf.nundo++;
        if (rf_wr8(at, to)) { failed++; continue; }
        t[i].cloud = to;
        changed++;
    }
    if (rf.reported != 3 || changed || failed)
        logmsg(failed ? "WARN" : "OK", "rain_fix: %u weather types, %d dry rain types: %d changed, %d failed, %d not readable yet, %d in use under snow",
               k.nt, planned, changed, failed, missing, held);
    rf.reported = 3;
    rf.on = !failed;
    memcpy(rf.seen, t, k.nt * sizeof(*t));
    /* a save load can fill the same tables again */
    rf.review = now + (missing || failed || held ? 15000ul : 60000ul);
}
