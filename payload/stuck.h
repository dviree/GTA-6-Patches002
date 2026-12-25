/* stuck.h -- Weather fix, ported from Leonida Enhanced Edition (lowbit, github.com/lowbit/leonida-enhanced-edition,
 * GPL-3.0), src/weather.h and src/weather_runtime.h at c893b45 / f4df1c1; the addresses for the older build are from
 * its author's ps5-gta6-weather (GPL-3.0). The story flags were found by ZiZc3, TaPiOn- and idarius (VI-Patch).
 *
 * Data writes only, no code hook:
 *   - weather a mission or script left locked is let go: 10 game minutes after a save that came while it was locked
 *     (the game never saves in a mission), or after a whole game day;
 *   - a timed weather whose end has passed is cleared;
 *   - the season is set to the one the furthest story flag gives, after a load or a new story step.
 * It rests while Markov weather or weather_lock choose the weather. Included by main.c after rain.h. */
#include <dirent.h>
#include <sys/stat.h>

#define WF_CLOCK  WX_CLOCK_RVA
#define WF_TYPES  WX_TCNT_RVA
#define WF_DAYOFS (B3 ? 0x0d6b2700u : 0x0d796cc0u) /* i32 days, float */
#define WF_TARGET (B3 ? 0x0d6b2770u : 0x0d796d30u) /* weather type a script is changing to, -1 none */
#define WF_HOLD   (B3 ? 0x0d6b2788u : 0x0d796d48u) /* end time of a scripted weather, 0 none */
#define WF_PINNED (B3 ? 0x0d6b278cu : 0x0d796d4cu) /* weather type a script locked, -1 none */
#define WF_SETS   (B3 ? 0x0d6b2af8u : 0x0d7970b8u) /* ptr: season sets, u16 count at +8; u16 day patterns at -8 */
#define WF_ACTIVE (B3 ? 0x0d6b2b08u : 0x0d7970c8u) /* u32 set, u32 cycle */
#define WF_FLAGS  (B3 ? 0x0c2bd318u : 0x0c3546b8u) /* story flags: u32 slots, ptr at +8, 12 B each */

#define WF_STALE (24 * 60)
#define WF_SAVE_GRACE 10
#define WF_JUMP 15
#define WF_SEASONS 4
#define WF_STEPS 5
#ifndef XP_SAVE_HOME
#define XP_SAVE_HOME "/user/home"
#endif

/* furthest in the story first */
static const struct { uint32_t flag, set, cycle; const char *name; } wf_story[WF_STEPS] = {
    { 0x98175b29u, 0x6c51f409u, 0xb0f34e0cu, "autumn" },
    { 0x47b03a5cu, 0x91f6d955u, 0xe402eeeau, "summer" },
    { 0x35c1167eu, 0x6a4fdbc9u, 0x6f9d6d8au, "spring, second half" },
    { 0x63f7f2ebu, 0x6a4fdbc9u, 0x011cfbc6u, "spring" },
    { 0x01612dbbu, 0x3eac282au, 0xd74c17e3u, "winter, second half" },
};

struct wf_clock { int32_t weekday, day, month, year, hour, minute, second, ms; };
struct wf_pair { uint32_t set, cycle; };
struct wf_sample {
    struct wf_clock clock;
    struct wf_pair active, want;
    int32_t step, pin, target, hold, offset;
    float fraction;
    uint32_t types;
};
struct wf_state {
    struct wf_sample prev;
    int have, pending, keep, released;
    int64_t last_save, saved_at, pin_at, release_at, loaded_at;
};
struct wf_set { uint32_t name, pad; uint64_t cycles; uint16_t n, cap; uint32_t pad2; };
struct wf_cycle { uint32_t name, start; uint64_t days; uint16_t n, cap; uint8_t rest[20]; };
_Static_assert(sizeof(struct wf_set) == 24 && sizeof(struct wf_cycle) == 40, "season layout");

static struct { uint32_t pid; int reported, on, no_home; unsigned long next; struct wf_state s; } wf;

static int wf_rd(uint64_t a, void *o, uint32_t n) { return proc_read(wf.pid, a, (uint8_t *)o, n); }
/* no alignment asked for: the game packs some of its tables */
static int wf_ptr(uint64_t p) { return p >= 0x10000u && p < 0x800000000000ull; }

static void wf_init(struct wf_state *s) {
    memset(s, 0, sizeof(*s));
    s->keep = s->released = -1;
    s->last_save = s->saved_at = -1;
}
static int wf_same(struct wf_pair a, struct wf_pair b) { return a.set == b.set && a.cycle == b.cycle; }

static int wf_valid(const struct wf_sample *w) {
    static const int days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    const struct wf_clock *c = &w->clock;
    if (c->year < 1970 || c->year > 2038 || c->month < 0 || c->month >= 12) return 0;
    int leap = c->month == 1 && c->year % 4 == 0 && (c->year % 100 != 0 || c->year % 400 == 0);
    return c->day >= 1 && c->day <= days[c->month] + leap && c->hour >= 0 && c->hour < 24 &&
           c->minute >= 0 && c->minute < 60 && c->second >= 0 && c->second < 60 && c->ms >= 0 && c->ms < 1000 &&
           w->types && w->types <= 512 && w->pin >= -1 && w->pin < (int32_t)w->types &&
           w->target >= -1 && w->target < (int32_t)w->types && w->hold >= 0 && w->step >= 0 && w->step <= WF_STEPS &&
           w->active.set < WF_SEASONS && w->want.set < WF_SEASONS && w->offset >= -366 && w->offset <= 366 &&
           w->fraction >= -1.0f && w->fraction <= 1.0f;
}

static int64_t wf_seconds(const struct wf_clock *c) {
    int64_t y = c->year - (c->month < 2), m = c->month + 1, era = y / 400;
    int64_t yoe = y - era * 400, doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + c->day - 1;
    int64_t days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    return days * 86400 + c->hour * 3600 + c->minute * 60 + c->second;
}

enum wf_action { WF_WAIT, WF_EXPIRED, WF_AFTER_SAVE, WF_AFTER_DAY, WF_SEASON };

/* Waits for a running clock and a settled story before the season is changed. What a script is doing right now, a
 * timed weather and a day offset come first. */
static enum wf_action wf_decide(struct wf_state *s, const struct wf_sample *w, int64_t save) {
    if (!wf_valid(w)) { wf_init(s); return WF_WAIT; }
    int64_t sec = wf_seconds(&w->clock), min = sec / 60;
    struct wf_sample p = s->prev;
    int64_t dt = s->have ? sec - wf_seconds(&p.clock) : 0;
    int load = !s->have || dt < 0 || dt > WF_JUMP * 60;
    int changed = load || p.step != w->step || !wf_same(p.want, w->want);
    int saved = !load && s->last_save > 0 && save > s->last_save;
    if (load || save > s->last_save) s->last_save = save;
    if (load) s->keep = s->released = -1;
    if (changed) {
        s->pending = w->step < WF_STEPS;
        s->loaded_at = sec;
    } else if (!wf_same(p.active, w->active)) {
        s->pending = 0; /* the game changed the season itself after the story settled */
    }
    s->prev = *w;
    s->have = 1;
    if (wf_same(w->active, w->want)) s->pending = 0;

    int held = w->hold != 0 || w->target >= 0;
    int fresh_pin = changed || p.pin != w->pin || p.target >= 0 || p.hold != 0;
    if (held || w->pin < 0 || fresh_pin) {
        s->keep = -1;
        s->pin_at = min;
        s->saved_at = -1;
    }
    /* a save from the menu comes while the clock stands still: only game minutes after it count */
    if (!held && w->pin >= 0) {
        if (w->pin == s->released && min - s->release_at < WF_STALE) s->keep = w->pin;
        if (s->keep != w->pin && saved && !fresh_pin) s->saved_at = min;
    }
    if (changed || dt <= 0 || w->target >= 0) return WF_WAIT;
    if (w->hold > 0) { /* the game gets to clear it first */
        return p.hold == w->hold && p.offset == w->offset && p.target < 0 &&
               w->hold < wf_seconds(&p.clock) + 86400LL * p.offset ? WF_EXPIRED : WF_WAIT;
    }
    if (w->pin < 0)
        return s->pending && sec - s->loaded_at >= 60 && !w->offset && w->fraction == 0.0f ? WF_SEASON : WF_WAIT;
    if (s->saved_at >= 0 && min - s->saved_at >= WF_SAVE_GRACE) return WF_AFTER_SAVE;
    return min - s->pin_at >= WF_STALE ? WF_AFTER_DAY : WF_WAIT;
}

/* Locked again soon after we let go is on purpose: then the rule after a save stays off until that lock ends. */
static void wf_applied(struct wf_state *s, enum wf_action a) {
    if (a == WF_SEASON) s->pending = 0;
    if (a == WF_AFTER_SAVE || a == WF_AFTER_DAY) {
        s->released = s->keep == s->prev.pin ? -1 : s->prev.pin;
        s->release_at = wf_seconds(&s->prev.clock) / 60;
        s->prev.pin = s->keep = -1;
    }
}

/* 1 the story flag is set, 0 not, -1 not readable. The game's own table walk: 0 ends a chain. */
static int wf_flag(uint32_t name, uint32_t count, uint64_t entries) {
    for (uint32_t n = 0; n < count && n < 128; n++) {
        uint32_t hash = 1;
        if (wf_rd(entries + ((name + n) & (count - 1)) * 12ull, &hash, 4)) return -1;
        if (hash == name) return 1;
        if (!hash) return 0;
    }
    return -1;
}

static int wf_step(uint64_t base) {
    uint32_t count = 0;
    uint64_t entries = 0;
    if (wf_rd(base + WF_FLAGS, &count, 4) || !count || count > 65536 || (count & (count - 1)) ||
        wf_rd(base + WF_FLAGS + 8, &entries, 8) || !wf_ptr(entries)) return -1;
    for (int i = 0; i < WF_STEPS; i++) {
        int f = wf_flag(wf_story[i].flag, count, entries);
        if (f < 0) return -1;
        if (f) return i;
    }
    return WF_STEPS;
}

/* Everything one decision needs. -1 when anything about the tables is not as expected: then nothing is written. */
static int wf_sample_read(uint64_t base, struct wf_sample *w) {
    struct wf_set sets[WF_SEASONS];
    uint64_t table = 0;
    uint16_t n = 0, patterns = 0;
    int found = 0;
    memset(w, 0, sizeof(*w));
    if (wf_rd(base + WF_CLOCK, &w->clock, sizeof(w->clock)) || wf_rd(base + WF_TYPES, &w->types, 4) ||
        wf_rd(base + WF_TARGET, &w->target, 4) || wf_rd(base + WF_HOLD, &w->hold, 4) ||
        wf_rd(base + WF_PINNED, &w->pin, 4) || wf_rd(base + WF_DAYOFS, &w->offset, 4) ||
        wf_rd(base + WF_DAYOFS + 4, &w->fraction, 4) || wf_rd(base + WF_ACTIVE, &w->active, sizeof(w->active)) ||
        wf_rd(base + WF_SETS - 8, &patterns, 2) || !patterns || wf_rd(base + WF_SETS + 8, &n, 2) || n != WF_SEASONS ||
        wf_rd(base + WF_SETS, &table, 8) || !wf_ptr(table) || wf_rd(table, sets, sizeof(sets))) return -1;
    w->step = wf_step(base);
    if (!wf_valid(w)) return -1;
    for (uint32_t i = 0; i < n; i++) {
        struct wf_cycle c[8];
        int known = 0;
        for (int k = 0; k < WF_STEPS; k++) known |= wf_story[k].set == sets[i].name;
        for (uint32_t k = 0; k < i; k++) if (sets[k].name == sets[i].name) return -1;
        if (!known || !wf_ptr(sets[i].cycles) || !sets[i].n || sets[i].n > 8 ||
            (i == w->active.set && w->active.cycle >= sets[i].n) ||
            wf_rd(sets[i].cycles, c, sets[i].n * (uint32_t)sizeof(c[0]))) return -1;
        for (uint32_t j = 0; j < sets[i].n; j++) {
            if (!c[j].days || !c[j].n || c[j].n > 4u * patterns) return -1;
            if (w->step < WF_STEPS && sets[i].name == wf_story[w->step].set && c[j].name == wf_story[w->step].cycle) {
                w->want = (struct wf_pair){ i, j };
                found++;
            }
        }
    }
    return found == (w->step < WF_STEPS) ? 0 : -1;
}

/* Time of the newest save file of the game, any user; 0 = none seen (then only the whole-day rule is left). */
static int64_t wf_latest_save(void) {
    int64_t newest = 0;
    struct dirent *u, *e;
    DIR *home = opendir(XP_SAVE_HOME), *d;
    if (!home) {
        if (!wf.no_home) logmsg("INFO", "leonida_weather_fix: saves not readable: a lock is only let go after a whole game day");
        wf.no_home = 1;
        return 0;
    }
    while ((u = readdir(home))) {
        char dir[400], path[700];
        if (u->d_name[0] == '.') continue;
        snprintf(dir, sizeof(dir), XP_SAVE_HOME "/%s/savedata_prospero/" XP_TITLE, u->d_name);
        if (!(d = opendir(dir))) continue;
        while ((e = readdir(d))) {
            struct stat sb;
            if (strncmp(e->d_name, "sdimg_SAVEDATASARC", 18)) continue;
            snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
            if (!stat(path, &sb) && (int64_t)sb.st_mtime > newest) newest = (int64_t)sb.st_mtime;
        }
        closedir(d);
    }
    closedir(home);
    return newest;
}

static void stuck_tick(uint32_t pid, uint64_t base, int on, unsigned long now) {
    static const char *const why[] = { "", "a timed weather that was over", "weather still locked after a save",
                                       "weather locked for a whole game day", "the season follows the story" };
    struct wf_sample w, c;
    if (wf.pid != pid) { memset(&wf, 0, sizeof(wf)); wf.pid = pid; wf_init(&wf.s); }
    if (!on) { if (wf.s.have || wf.on) wf_init(&wf.s); wf.on = 0; wf.reported = 0; wf.next = 0; return; }
    if (now < wf.next) return;
    wf.next = now + 3000ul;
    if (wf_sample_read(base, &w)) {
        if (!wf.reported) logmsg("INFO", "leonida_weather_fix: waiting for the clock, the story and the seasons");
        wf.reported = 1; wf.on = 0;
        wf_init(&wf.s);
        return;
    }
    wf.on = 1;
    const struct wf_sample *p = &wf.s.prev;
    if (!wf.s.have || w.step != p->step || !wf_same(w.active, p->active) || w.pin != p->pin)
        logmsg("INFO", "leonida_weather_fix: %02d:%02d season %u/%u, story: %s (%u/%u), lock %d, to %d, until %d, day offset %d",
               w.clock.hour, w.clock.minute, w.active.set, w.active.cycle,
               w.step < WF_STEPS ? wf_story[w.step].name : "no season yet", w.want.set, w.want.cycle,
               w.pin, w.target, w.hold, w.offset);
    enum wf_action a = wf_decide(&wf.s, &w, wf_latest_save());
    if (a == WF_WAIT) return;
    /* looked at once more right before the write */
    if (wf_sample_read(base, &c) || c.step != w.step || c.pin != w.pin || c.target != w.target || c.hold != w.hold ||
        c.types != w.types || c.offset != w.offset || memcmp(&c.fraction, &w.fraction, 4) || !wf_same(w.active, c.active) ||
        !wf_same(w.want, c.want) || wf_seconds(&c.clock) < wf_seconds(&w.clock) ||
        wf_seconds(&c.clock) - wf_seconds(&w.clock) > 15) return;
    int32_t v = a == WF_EXPIRED ? 0 : -1;
    uint32_t site = a == WF_SEASON ? WF_ACTIVE : a == WF_EXPIRED ? WF_HOLD : WF_PINNED;
    uint32_t len = a == WF_SEASON ? (uint32_t)sizeof(w.want) : 4u;
    const void *val = a == WF_SEASON ? (const void *)&w.want : (const void *)&v;
    uint64_t back = 0;
    if (proc_write(pid, base + site, (const uint8_t *)val, len) || wf_rd(base + site, &back, len) || memcmp(&back, val, len)) {
        logmsg("WARN", "leonida_weather_fix: write failed (%s)", why[a]);
        wf.next = now + 60000ul;
        return;
    }
    wf_applied(&wf.s, a);
    logmsg("OK", "leonida_weather_fix: %02d:%02d corrected: %s", w.clock.hour, w.clock.minute, why[a]);
}
