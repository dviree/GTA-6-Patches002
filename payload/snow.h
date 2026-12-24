/* snow.h -- Real Snow, ported from the WeatherDirector of GTAVI CustomPatch v1.6.0-test
 * (Pouya, GPL-3.0). Only data writes into the game (no code hooks), every write
 * checks the game's own value first and everything is put back when snow goes off.
 *
 * Three parts, as in the original:
 *   1. Snowfall: the precipitation type is switched to the game's snow type
 *      (hash 0x0B98D9AA in the precipitation table) with an intensity per level,
 *      plus the snow cover amount and three particle tuning values.
 *   2. Ground: the game's SnowManager is switched to mode 2, the snow texture is
 *      bound and the ground/grass/road cover table gets full cover (stages 1-3).
 *   3. Weather types: the current weather types get the snow FX hashes and a snow
 *      amount pair (Pouya's "SnowVeh").
 * snow_intensity 1..3 (light, normal, heavy). Included by main.c.
 *
 * Four things are from Dynamic Weather & Seasons 0.9.1 (kGierek, GPL-3.0, a PC mod):
 *   - the pictures of the snow type are not among those the game loads, and then nothing
 *     is drawn: it borrows those of the hail (sn_flakes);
 *   - the hail jumps where it lands, a flake is to be gone there (sn_flakes);
 *   - the ground cover is asked for again each second until the game has built it (sn_built);
 *   - more cover on grass, slopes, trees and roofs (sn_fuller). */

/* Newer build: from the code of both builds side by side (tools/match_builds.py and a second,
 * separate match). The offsets inside the game's objects are assumed unchanged. */
#define SN_COVER   (B3 ? 0x0d6b29c8u : 0x0d796f88u) /* float: snow cover */
#define SN_A4      (B3 ? 0x0d34763cu : 0x0d42bcfcu)
#define SN_A8      (B3 ? 0x0d347970u : 0x0d42c030u)
#define SN_AC      (B3 ? 0x0d347974u : 0x0d42c034u)
#define SN_INT     (B3 ? 0x0d34797cu : 0x0d42c03cu) /* float: precipitation intensity */
#define SN_B4      (B3 ? 0x0d347980u : 0x0d42c040u)
#define SN_B8      (B3 ? 0x0d347984u : 0x0d42c044u)
#define SN_PIDX    (B3 ? 0x0d347988u : 0x0d42c048u) /* int: precipitation type override */
#define SN_PCNT    (B3 ? 0x0d3475fcu : 0x0d42bcbcu) /* u32: precipitation types */
#define SN_PTBL    (B3 ? 0x0d347600u : 0x0d42bcc0u) /* ptr: precipitation table, 0x240 per entry */
#define SN_PTBL2   (B3 ? 0x0d346a88u : 0x0d42b148u) /* ptr: precipitation particle settings */
#define SN_MGR     (B3 ? 0x0d581d28u : 0x0d6663e8u) /* ptr: SnowManager */
#define SN_TEXSLOT (B3 ? 0x0cc45958u : 0x0cd2a1b8u) /* ptr: bound snow texture (0 = none) */
#define SN_TEXSRC  (B3 ? 0x0e45c350u : 0x0e53fcd0u) /* ptr: the snow texture */
#define SN_GTPL    (B3 ? 0x0cc459d0u : 0x0cd2a230u) /* 0x68 B: stock ground cover settings */
#define SN_GALT    (B3 ? 0x0cc45960u : 0x0cd2a1c0u) /* 0x68 B: alternative ground cover settings */
#define SN_WCNT    (B3 ? 0x0d6b2440u : 0x0d796a00u) /* u32: weather types */
#define SN_WOBJN   (B3 ? 0x0d6b2444u : 0x0d796a04u)
#define SN_WOBJ    (B3 ? 0x0d6b2458u : 0x0d796a18u)
#define SN_WTBL    (B3 ? 0x0d6b2478u : 0x0d796a38u) /* ptr: weather types, 56 B each */
#define SN_WCUR0   (B3 ? 0x0d6b2750u : 0x0d796d10u) /* int: current weather type indices */
#define SN_WCUR1   (B3 ? 0x0d6b2754u : 0x0d796d14u)
#define SN_WCUR2   (B3 ? 0x0d6b278cu : 0x0d796d4cu)
#define SN_H_SNOW  0x0b98d9aau
#define SN_H_ALT   0xfa37e4e2u
#define SN_H_HAIL  0x62f8544cu /* "hail_drop" */
#define SN_KINDS   26u    /* precipitation types in the builds this is known for */
#define SN_REC     0x110u /* one type in the particle settings (the shaders' copy) */
#define SN_FX1     0x4da6041bu
#define SN_FX2     0x1882400bu

static struct {
    uint32_t pid;
    int      backed, active, tuned, ground, stale_done;
    uint32_t act_lv;
    int32_t  pidx, bk_pidx;
    float    bk_cover, bk_a4, bk_a8, bk_ac, bk_int, bk_b4, bk_b8;
    uint32_t sm_220;
    uint8_t  sm_810;
    uint64_t g3_ptr, sm_ptr;
    unsigned long diag_ms;
    uint8_t  g3_bak[0x68], g3_new[0x68];
    int      ticks, rechecks, built, sm_said;
    int      fl_said;                      /* sn_flakes: why it does not apply was logged */
    uint64_t fl_rec, fl_ent;               /* where our flakes are: settings record, table entry */
    uint8_t  fl_rec_bak[SN_REC], fl_rec_new[SN_REC];
    uint8_t  fl_ent_bak[0x5c], fl_ent_new[0x5c];
    uint64_t t_rate, t_cap, t_gate;
    float    t_rate_v[2], t_cap_v[2], t_gate_v, cap_orig1;
    uint64_t v_obj, v_tbl, v_have_ptr;
    struct { uint64_t ent; uint32_t h4, h20; uint64_t p40; int has_p40; } vs[3];
    struct { uint64_t p; float orig[2], want[2]; } vp[3];
} sn;

static int sn_rd(uint32_t pid, uint64_t a, void *o, uint32_t n) { return proc_read(pid, a, (uint8_t *)o, n); }
static int sn_wr(uint32_t pid, uint64_t a, const void *d, uint32_t n) { return proc_write(pid, a, (const uint8_t *)d, n); }
static int sn_ptr(uint64_t p) { return p >= 0x10000u && p < 0x800000000000ull && !(p & 7u); }
static float sn_f(uint32_t bits) { float f; memcpy(&f, &bits, 4); return f; }

/* Pouya's write_float_if_different */
static void sn_wf(uint32_t pid, uint64_t a, float v) {
    float cur = 0.0f;
    if (!sn_rd(pid, a, &cur, 4) && cur == v) return;
    sn_wr(pid, a, &v, 4);
}

/* Index of an enabled precipitation type with this hash, or -1. */
static int sn_find(uint32_t pid, uint64_t tbl, uint32_t cnt, uint32_t hash) {
    if (!sn_ptr(tbl) || cnt < 1 || cnt > 64) return -1;
    for (uint32_t i = 0; i < cnt; i++) {
        uint8_t e[8];
        uint32_t h;
        if (sn_rd(pid, tbl + (uint64_t)i * 0x240u, e, 8)) continue;
        memcpy(&h, e, 4);
        if (h == hash && e[4] == 1) return (int)i;
    }
    return -1;
}

/* Address of the data behind the pointer at entry+off of the snow type, if no
 * other precipitation type shares it; 0 otherwise. */
static uint64_t sn_field(uint32_t pid, uint64_t tbl, uint32_t cnt, int idx, uint32_t off) {
    uint64_t base_e = tbl + (uint64_t)idx * 0x240u, p = 0, q;
    uint32_t h = 0;
    uint16_t one = 0;
    if (!sn_ptr(tbl) || idx < 0 || (uint32_t)idx >= cnt || cnt < 1 || cnt > 64) return 0;
    if (sn_rd(pid, base_e, &h, 4) || h != SN_H_SNOW) return 0;
    if (sn_rd(pid, base_e + off, &p, 8) || sn_rd(pid, base_e + off + 8, &one, 2) || one != 1 || !sn_ptr(p)) return 0;
    for (uint32_t i = 0; i < cnt; i++) {
        if (i == (uint32_t)idx) continue;
        if (!sn_rd(pid, tbl + (uint64_t)i * 0x240u + off, &q, 8) && q == p) return 0;
    }
    return p + 16;
}

static void sn_levels(uint32_t lv, float *cover, float *inten, float rate[2], float cap[2], float *gate, float veh[2]) {
    if (lv == 1) {
        *cover = 0.75f; *inten = 12.0f;
        rate[0] = sn_f(0x3eb33333u); rate[1] = sn_f(0x3f333333u);
        cap[0] = sn_f(0x3e4ccccdu); cap[1] = sn_f(0x3e8f5c29u); *gate = sn_f(0x3e23d70au);
        veh[0] = 0.25f; veh[1] = 0.65f;
    } else if (lv == 3) {
        *cover = 1.0f; *inten = 40.0f;
        rate[0] = sn_f(0x3f8ccccdu); rate[1] = sn_f(0x3ff9999au);
        cap[0] = sn_f(0x3ea3d70au); cap[1] = sn_f(0x3ed70a3du); *gate = sn_f(0x3e8f5c29u);
        veh[0] = 0.6f; veh[1] = 1.0f;
    } else {
        *cover = 1.0f; *inten = 28.0f;
        rate[0] = sn_f(0x3f0ccccdu); rate[1] = sn_f(0x3f866666u);
        cap[0] = sn_f(0x3e800000u); cap[1] = sn_f(0x3eaaaaabu); *gate = sn_f(0x3e4ccccdu);
        veh[0] = 0.4f; veh[1] = 0.9f;
    }
}

/* Put back the snow amount pairs of weather types not in keep[]. */
static void sn_vp_restore(uint32_t pid, const uint64_t *keep, int nkeep) {
    for (int s = 0; s < 3; s++) {
        float cur[2];
        int kept = 0;
        if (!sn.vp[s].p) continue;
        for (int k = 0; k < nkeep; k++) if (keep[k] == sn.vp[s].p) kept = 1;
        if (kept) continue;
        if (!sn_rd(pid, sn.vp[s].p + 0x128u, cur, 8) && cur[0] == sn.vp[s].want[0] && cur[1] == sn.vp[s].want[1])
            sn_wr(pid, sn.vp[s].p + 0x128u, sn.vp[s].orig, 8);
        memset(&sn.vp[s], 0, sizeof(sn.vp[s]));
    }
}

/* Part 3: weather types (Pouya's SnowVeh). on = 0 puts everything back. */
static void sn_weather_types(uint32_t pid, uint64_t base, int on, uint32_t lv) {
    float cover, inten, rate[2], cap[2], gate, want[2];
    uint32_t cnt = 0, n = 0, m = 0;
    uint64_t tbl = 0, obj = 0, v11 = 0, tgt;
    int have = 0;
    int32_t cur[3] = { -1, -1, -1 };
    uint64_t keep[3];
    int nkeep = 0;

    sn_levels(lv, &cover, &inten, rate, cap, &gate, want);
    if (sn_rd(pid, base + SN_WCNT, &cnt, 4) || !cnt || cnt > 0x100) return;
    if (sn_rd(pid, base + SN_WTBL, &tbl, 8) || !sn_ptr(tbl)) return;
    if (!sn_rd(pid, base + SN_WOBJ, &obj, 8) && sn_ptr(obj)) {
        if (obj != sn.v_obj) {
            sn.v_obj = obj; sn.v_have_ptr = 0;
            memset(sn.vp, 0, sizeof(sn.vp));
        }
        v11 = obj + 0x2110u;
        if (!sn_rd(pid, base + SN_WOBJN, &n, 4) && n == 25) {
            float a = 0, b = 0;
            if (!sn_rd(pid, obj + 0x12b0u, &m, 4) && m == 0x75a9e268u &&
                !sn_rd(pid, obj + 0x13d8u, &a, 4) && a == 0.01f &&
                !sn_rd(pid, obj + 0x13dcu, &b, 4) && b == 0.5f)
                have = 1;
        }
    }
    if (tbl != sn.v_tbl) {
        sn.v_tbl = tbl;
        memset(sn.vs, 0, sizeof(sn.vs));
        memset(sn.vp, 0, sizeof(sn.vp));
    }
    tgt = (have && on) ? v11 + 0x128u : 0;
    if (sn.v_have_ptr && sn.v_have_ptr != tgt) {
        uint64_t z = 0;
        sn_wr(pid, sn.v_have_ptr, &z, 8);
        sn.v_have_ptr = 0;
    }
    if (tgt) {
        float c[2] = { -1.0f, -1.0f };
        if (!sn_rd(pid, tgt, c, 8) && ((c[0] == want[0] && c[1] == want[1]) || !sn_wr(pid, tgt, want, 8)))
            sn.v_have_ptr = tgt;
    }
    sn_rd(pid, base + SN_WCUR0, &cur[0], 4);
    sn_rd(pid, base + SN_WCUR1, &cur[1], 4);
    sn_rd(pid, base + SN_WCUR2, &cur[2], 4);

    /* put back the types that are no longer current */
    for (int s = 0; s < 3; s++) {
        uint64_t e = sn.vs[s].ent;
        int kept = 0;
        uint32_t h;
        uint64_t p;
        if (!e) continue;
        if (on)
            for (int k = 0; k < 3; k++)
                if (cur[k] >= 0 && (uint32_t)cur[k] < cnt && tbl + (uint64_t)cur[k] * 56u == e) kept = 1;
        if (kept) continue;
        if (e >= tbl && e < tbl + (uint64_t)cnt * 56u) {
            if (!sn_rd(pid, e + 4, &h, 4) && h == SN_FX1) sn_wr(pid, e + 4, &sn.vs[s].h4, 4);
            if (!sn_rd(pid, e + 20, &h, 4) && h == SN_FX2) sn_wr(pid, e + 20, &sn.vs[s].h20, 4);
            if (sn.vs[s].has_p40 && !sn_rd(pid, e + 40, &p, 8) && p == v11) sn_wr(pid, e + 40, &sn.vs[s].p40, 8);
        }
        memset(&sn.vs[s], 0, sizeof(sn.vs[s]));
    }
    if (!on) { sn_vp_restore(pid, keep, 0); return; }

    for (int k = 0; k < 3; k++) {
        uint64_t e, p = 0;
        int slot = -1, freeslot = -1;
        if (cur[k] < 0 || (uint32_t)cur[k] >= cnt) continue;
        e = tbl + (uint64_t)cur[k] * 56u;
        for (int s = 0; s < 3; s++) {
            if (sn.vs[s].ent == e) { slot = s; break; }
            if (!sn.vs[s].ent && freeslot < 0) freeslot = s;
        }
        if (slot < 0 && freeslot >= 0) {
            uint32_t h4, h20, f1 = SN_FX1, f2 = SN_FX2;
            if (!sn_rd(pid, e + 4, &h4, 4) && !sn_rd(pid, e + 20, &h20, 4)) {
                sn.vs[freeslot].ent = e; sn.vs[freeslot].h4 = h4; sn.vs[freeslot].h20 = h20; sn.vs[freeslot].has_p40 = 0;
                sn_wr(pid, e + 4, &f1, 4);
                sn_wr(pid, e + 20, &f2, 4);
                slot = freeslot;
            }
        }
        if (have) {
            if (slot >= 0 && !sn_rd(pid, e + 40, &p, 8) && p && p != v11) {
                if (!sn.vs[slot].has_p40) { sn.vs[slot].p40 = p; sn.vs[slot].has_p40 = 1; }
                sn_wr(pid, e + 40, &v11, 8);
            }
            continue;
        }
        /* no shared snow object: set the snow amount pair of the type's own settings */
        if (sn_rd(pid, e + 40, &p, 8) || !sn_ptr(p)) continue;
        {
            int dup = 0, vs_i = -1, vfree = -1;
            float c[2];
            for (int i = 0; i < nkeep; i++) if (keep[i] == p) dup = 1;
            if (!dup && nkeep < 3) keep[nkeep++] = p;
            for (int s = 0; s < 3; s++) {
                if (sn.vp[s].p == p) { vs_i = s; break; }
                if (!sn.vp[s].p && vfree < 0) vfree = s;
            }
            if (vs_i < 0) {
                float o[2];
                if (vfree < 0 || sn_rd(pid, p + 0x128u, o, 8)) continue;
                vs_i = vfree;
                sn.vp[vs_i].p = p;
                sn.vp[vs_i].orig[0] = o[0] < 0.05f ? o[0] : 0.0f;
                sn.vp[vs_i].orig[1] = o[1] < 0.05f ? o[1] : 0.0f;
                sn.vp[vs_i].want[0] = sn.vp[vs_i].want[1] = -1.0f;
            }
            if (sn_rd(pid, p + 0x128u, c, 8)) continue;
            if ((c[0] == want[0] && c[1] == want[1]) || !sn_wr(pid, p + 0x128u, want, 8)) {
                sn.vp[vs_i].want[0] = want[0];
                sn.vp[vs_i].want[1] = want[1];
            }
        }
    }
    sn_vp_restore(pid, keep, nkeep);
}

/* The ground cover's look: 13 numbers for the terrain, then the same 13 for all else. With the
 * game's own only what is almost level gets white. 0 if the numbers are not as known. */
static int sn_fuller(uint8_t *look) {
    float f[26];
    memcpy(f, look, sizeof(f));
    if (!(f[0] == 1.0f && f[6] > 0.0f && f[6] <= 1.0f && f[10] > 0.0f && f[10] < 100.0f &&
          f[19] > 0.0f && f[19] <= 1.0f && f[23] > 0.0f && f[23] < 100.0f)) return 0;
    f[5] = -0.25f; f[6] = 2.0f / 0.75f; f[10] = 4.0f / 0.75f; f[12] = 0.075f; /* terrain */
    if (f[19] < 0.9f) f[19] = 0.9f;                                           /* trees, roofs, objects */
    if (f[23] < 4.0f) f[23] = 4.0f;
    f[25] = 0.075f;
    memcpy(look, f, sizeof(f));
    return 1;
}

/* The game looks at the snow mode again only once the camera is more than 1 m from the spot kept
 * at +0x3f0. Until the cover is built (+0x218) that spot is moved away each second. */
static void sn_built(uint32_t pid, uint64_t sm) {
    uint32_t b = 0;
    float x;
    if (sn.built || sn.rechecks >= 120 || (sn.ticks & 1)) return;
    if (sn_rd(pid, sm + 0x218, &b, 4)) return;
    if (b) {
        sn.built = 1;
        logmsg("OK", "snow: ground cover built by the game (%d re-checks)", sn.rechecks);
        return;
    }
    if (sn_rd(pid, sm + 0x3f0, &x, 4) || !(x > -1.0e6f && x < 1.0e6f)) return;
    x += 100.0f;
    if (sn_wr(pid, sm + 0x3f0, &x, 4)) return;
    if (++sn.rechecks == 120) logmsg("WARN", "snow: the game has not built the ground cover after 120 re-checks");
}

/* Part 2: ground snow, stage machine 0 -> 1 -> 2 -> 3 (can run through in one tick). */
static void sn_ground(uint32_t pid, uint64_t base) {
    uint64_t sm = 0;
    if (sn_rd(pid, base + SN_MGR, &sm, 8) || !sn_ptr(sm)) return;
    if (sn.ground > 0 && sm != sn.sm_ptr) {
        /* starting over on a new one was in the build that crashed (test2): only say so */
        if (!sn.sm_said) { sn.sm_said = 1; logmsg("WARN", "snow: the game made a new SnowManager; ground snow is left as it is"); }
        return;
    }
    if (sn.ground == 0) {
        uint8_t a = 0xff, b = 0xff, old810 = 0, one = 1;
        uint32_t m = 0, two = 2;
        uint8_t z16[16] = { 0 };
        if (sn_rd(pid, sm + 0x31f, &a, 1) || a == 0xff || sn_rd(pid, sm + 0x320, &b, 1) || b == 0xff ||
            sn_rd(pid, sm + 0x220, &m, 4) || m > 1 || sn_rd(pid, sm + 0x810, &old810, 1))
            return;
        sn.sm_220 = m;
        sn.sm_810 = old810;
        if (sn_wr(pid, sm + 0x810, &one, 1) || sn_wr(pid, sm + 0x220, &two, 4) || sn_wr(pid, sm + 0x3f0, z16, 16))
            return;
        sn.ground = 1;
        sn.sm_ptr = sm;
        sn.rechecks = sn.built = sn.sm_said = 0;
        logmsg("INFO", "snow: ground stage 1 (SnowManager mode 2)");
    }
    if (sn.ground == 1) {
        uint64_t a = 0, slot = 1, tex = 0;
        if (!sn_rd(pid, sm + 0x840, &a, 8) && a &&
            !sn_rd(pid, base + SN_TEXSLOT, &slot, 8) && !slot &&
            !sn_rd(pid, base + SN_TEXSRC, &tex, 8) && sn_ptr(tex) &&
            !sn_wr(pid, base + SN_TEXSLOT, &tex, 8)) {
            sn.ground = 2;
            logmsg("INFO", "snow: ground stage 2 (snow texture bound)");
        }
    }
    if (sn.ground == 2) {
        uint64_t a = 0, p = 0, q = 0;
        uint8_t cur[0x68], tpl[0x68], alt[0x68], nw[0x68];
        const uint8_t *src = cur;
        float f;
        uint64_t mark = 0x3f7d70a400000000ull; /* 0.0, 0.99 */
        if (sn_rd(pid, sm + 0x240, &a, 8) || !a || sn_rd(pid, sm + 0x2b0, &p, 8) || !sn_ptr(p) ||
            sn_rd(pid, p + 0x18, &q, 8) || q < 0x100000001ull || q > 0x7fffffffffffull ||
            sn_rd(pid, q, cur, 0x68) || sn_rd(pid, base + SN_GTPL, tpl, 0x68) || memcmp(cur, tpl, 0x68))
            return;
        memcpy(sn.g3_bak, cur, 0x68);
        if (!sn_rd(pid, base + SN_GALT, alt, 0x68)) {
            float a0, a3;
            memcpy(&a0, alt, 4); memcpy(&a3, alt + 12, 4);
            if (a0 == 1.0f && a3 == 482.0f) src = alt;
        }
        memcpy(nw, src, 0x68);
        memcpy(nw + 4, &mark, 8);
        memcpy(nw + 0x38, &mark, 8);
        {
            float c, d, e;
            memcpy(&c, nw + 12, 4); memcpy(&d, nw + 0x18, 4); memcpy(&e, nw + 0x4c, 4);
            if (c == 482.0f && d == sn_f(0x3ee66666u) && e == 1.0f) { f = 1.0f; memcpy(nw + 0x18, &f, 4); }
        }
        {
            int full = sn_fuller(nw);
            if (sn_wr(pid, q, nw, 0x68)) return;
            memcpy(sn.g3_new, nw, 0x68);
            sn.ground = 3;
            sn.g3_ptr = q;
            logmsg("OK", "snow: ground stage 3 (ground, grass and roads covered%s)", full ? ", slopes, trees and roofs too" : "");
        }
    }
    sn_built(pid, sm);
}

static void sn_ground_restore(uint32_t pid, uint64_t base) {
    uint64_t sm = 0, z = 0;
    uint8_t z16[16] = { 0 };
    uint8_t cur[0x68];
    if (sn.ground == 3 && sn.g3_ptr) {
        /* only where ours still is: the game may have made its buffers anew */
        if (!sn_rd(pid, sn.g3_ptr, cur, 0x68) && !memcmp(cur, sn.g3_new, 0x68)) sn_wr(pid, sn.g3_ptr, sn.g3_bak, 0x68);
        sn.g3_ptr = 0;
    }
    if (sn.ground >= 2) sn_wr(pid, base + SN_TEXSLOT, &z, 8);
    if (sn.ground > 0 && !sn_rd(pid, base + SN_MGR, &sm, 8) && sn_ptr(sm) && sm == sn.sm_ptr) {
        sn_wr(pid, sm + 0x220, &sn.sm_220, 4);
        sn_wr(pid, sm + 0x810, &sn.sm_810, 1);
        sn_wr(pid, sm + 0x3f0, z16, 16);
    }
    sn.ground = 0;
}

/* Part 1 tuning: particle rate, cap and gate of the snow precipitation type. */
static void sn_tune(uint32_t pid, uint64_t base, uint64_t tbl, uint32_t cnt, int idx, uint32_t lv) {
    float cover, inten, rate[2], cap[2], gate, veh[2], c[2];
    uint64_t a, t2 = 0, t3 = 0;
    sn_levels(lv, &cover, &inten, rate, cap, &gate, veh);
    if (sn.t_rate) {
        if (!sn_wr(pid, sn.t_rate, rate, 8)) { sn.t_rate_v[0] = rate[0]; sn.t_rate_v[1] = rate[1]; }
    } else if ((a = sn_field(pid, tbl, cnt, idx, 0x60)) && !sn_rd(pid, a, c, 8) &&
               c[0] == 5.0f && c[1] == 6.0f && !sn_wr(pid, a, rate, 8)) {
        sn.t_rate = a; sn.t_rate_v[0] = rate[0]; sn.t_rate_v[1] = rate[1];
    }
    if (sn.t_gate) {
        if (!sn_wr(pid, sn.t_gate, &gate, 4)) sn.t_gate_v = gate;
    } else if ((a = sn_field(pid, tbl, cnt, idx, 0x1f0)) && !sn_rd(pid, a, c, 4) &&
               c[0] == 1.0f && !sn_wr(pid, a, &gate, 4)) {
        sn.t_gate = a; sn.t_gate_v = gate;
    }
    if (sn.t_cap) {
        if (!sn_wr(pid, sn.t_cap, cap, 8)) { sn.t_cap_v[0] = cap[0]; sn.t_cap_v[1] = cap[1]; }
    } else if (!sn_rd(pid, base + SN_PTBL2, &t2, 8) && sn_ptr(t2) && !sn_rd(pid, t2 + 24, &t3, 8) &&
               t3 >= 0x100000001ull && sn_ptr(t3)) {
        a = (uint64_t)idx * 272u + t3 + 24u;
        if (!sn_rd(pid, a, c, 8) && c[0] == 1.0f) {
            sn.cap_orig1 = c[1];
            if (!sn_wr(pid, a, cap, 8)) { sn.t_cap = a; sn.t_cap_v[0] = cap[0]; sn.t_cap_v[1] = cap[1]; }
        }
    }
    sn.tuned = 1;
}

static void sn_tune_restore(uint32_t pid) {
    float c[2];
    if (sn.t_rate) {
        float st[2] = { 5.0f, 6.0f };
        if (!sn_rd(pid, sn.t_rate, c, 8) && c[0] == sn.t_rate_v[0] && c[1] == sn.t_rate_v[1]) sn_wr(pid, sn.t_rate, st, 8);
        sn.t_rate = 0;
    }
    if (sn.t_cap) {
        float st[2] = { 1.0f, sn.cap_orig1 };
        if (!sn_rd(pid, sn.t_cap, c, 8) && c[0] == sn.t_cap_v[0] && c[1] == sn.t_cap_v[1]) sn_wr(pid, sn.t_cap, st, 8);
        sn.t_cap = 0;
    }
    if (sn.t_gate) {
        float one = 1.0f;
        if (!sn_rd(pid, sn.t_gate, c, 4) && c[0] == sn.t_gate_v) sn_wr(pid, sn.t_gate, &one, 4);
        sn.t_gate = 0;
    }
    sn.tuned = 0;
}

/* The words of a table entry the flakes borrow from the hail: pictures and what is read with them. */
static const uint16_t sn_like[5][2] = { { 0x08, 0x38 }, { 0x50, 0x60 }, { 0xe4, 0xe8 }, { 0xf0, 0xfc }, { 0x21c, 0x228 } };

/* All of sn_like of one entry into / out of one buffer (0x5c B). */
static int sn_like_rd(uint32_t pid, uint64_t ent, uint8_t *b) {
    for (int i = 0; i < 5; b += sn_like[i][1] - sn_like[i][0], i++)
        if (sn_rd(pid, ent + sn_like[i][0], b, sn_like[i][1] - sn_like[i][0])) return -1;
    return 0;
}
static int sn_like_wr(uint32_t pid, uint64_t ent, const uint8_t *b) {
    int bad = 0;
    for (int i = 0; i < 5; b += sn_like[i][1] - sn_like[i][0], i++)
        if (sn_wr(pid, ent + sn_like[i][0], b, sn_like[i][1] - sn_like[i][0])) bad = -1;
    return bad;
}

/* The particle settings: SN_REC bytes per type, only if the buffer says so itself. */
static uint64_t sn_recs(uint32_t pid, uint64_t base) {
    uint64_t t2 = 0, t3 = 0;
    uint32_t n[2] = { 0, 0 };
    if (sn_rd(pid, base + SN_PTBL2, &t2, 8) || !sn_ptr(t2) || sn_rd(pid, t2 + 8, n, 8) || n[0] != SN_KINDS ||
        (n[1] & 0xffffu) != SN_REC || sn_rd(pid, t2 + 24, &t3, 8) || t3 < 0x100000001ull || !sn_ptr(t3)) return 0;
    return t3;
}

static void sn_flakes_no(const char *why) {
    if (!sn.fl_said) { sn.fl_said = 1; logmsg("WARN", "snow: flakes left as the game has them (%s)", why); }
}

/* Makes the snow type fall as flakes that can be seen: the hail's pictures and look, but gone
 * where they land. Its own amount, size pair, depth and life stay. */
static void sn_flakes(uint32_t pid, uint64_t base, uint64_t tbl, uint32_t cnt, int idx) {
    uint64_t recs, ent, rec;
    uint8_t own[SN_REC], nw[SN_REC], like[0x5c], cur[0x5c];
    uint32_t does, none = 0xffffffffu, eight = 8;
    float jump[3];
    int hail;
    if (cnt != SN_KINDS) { sn_flakes_no("another number of types"); return; }
    if (!(recs = sn_recs(pid, base))) { sn_flakes_no("particle settings not as known"); return; }
    ent = tbl + (uint64_t)idx * 0x240u;
    rec = recs + (uint64_t)idx * SN_REC;
    if (sn.fl_ent == ent && sn.fl_rec == rec) return;
    sn.fl_ent = sn.fl_rec = 0; /* a new world has new ones */
    if ((hail = sn_find(pid, tbl, cnt, SN_H_HAIL)) < 0 || hail == idx) { sn_flakes_no("no hail type"); return; }
    if (sn_rd(pid, rec, own, SN_REC) || sn_rd(pid, recs + (uint64_t)hail * SN_REC, nw, SN_REC) ||
        sn_like_rd(pid, ent, cur) || sn_like_rd(pid, tbl + (uint64_t)hail * 0x240u, like)) { sn_flakes_no("read failed"); return; }
    memcpy(&does, nw + 0xe4, 4);
    memcpy(jump, nw + 0xfc, 12);
    if (does != 0x18u || !(jump[0] > 0.149f && jump[0] < 0.151f && jump[1] > 0.299f && jump[1] < 0.301f &&
                           jump[2] > 0.359f && jump[2] < 0.361f)) { sn_flakes_no("hail not as known"); return; }
    memcpy(nw + 0xe4, &eight, 4);       /* without 0x10: jumps where it lands */
    memcpy(nw, &none, 4);               /* and nothing comes of it */
    memcpy(nw + 0x18, own + 0x18, 8);   /* the pair sn_tune sets */
    memcpy(nw + 0x24, own + 0x24, 4);   /* the longest one is there */
    memcpy(nw + 0x40, own + 0x40, 4);   /* how deep the box is, as in the table */
    memcpy(sn.fl_rec_bak, own, SN_REC); memcpy(sn.fl_rec_new, nw, SN_REC);
    memcpy(sn.fl_ent_bak, cur, 0x5c); memcpy(sn.fl_ent_new, like, 0x5c);
    if (sn_wr(pid, rec, nw, SN_REC) || sn_rd(pid, rec, own, SN_REC) || memcmp(own, nw, SN_REC)) {
        sn_wr(pid, rec, sn.fl_rec_bak, SN_REC);
        sn_flakes_no("particle settings cannot be written");
        return;
    }
    if (sn_like_wr(pid, ent, like)) {
        sn_like_wr(pid, ent, cur);
        sn_wr(pid, rec, sn.fl_rec_bak, SN_REC);
        sn_flakes_no("table cannot be written");
        return;
    }
    sn.fl_ent = ent; sn.fl_rec = rec;
    logmsg("OK", "snow: flakes use the hail's pictures and do not bounce (type %d from %d, pictures %s)",
           idx, hail, memcmp(like, cur, 0x30) ? "were others" : "were the same");
}

/* Before sn_tune_restore. Only where ours still are. */
static void sn_flakes_restore(uint32_t pid, uint64_t base) {
    uint8_t cur[SN_REC];
    uint64_t tbl = 0, recs = sn_recs(pid, base);
    if (sn.fl_rec && recs && sn.fl_rec >= recs && sn.fl_rec < recs + SN_KINDS * SN_REC && !sn_rd(pid, sn.fl_rec, cur, SN_REC)) {
        memcpy(sn.fl_rec_new + 0x18, cur + 0x18, 8); /* sn_tune's pair, which it puts back itself */
        memcpy(sn.fl_rec_bak + 0x18, cur + 0x18, 8);
        if (!memcmp(cur, sn.fl_rec_new, SN_REC)) sn_wr(pid, sn.fl_rec, sn.fl_rec_bak, SN_REC);
    }
    if (sn.fl_ent && !sn_rd(pid, base + SN_PTBL, &tbl, 8) && sn_ptr(tbl) && sn.fl_ent >= tbl && sn.fl_ent < tbl + SN_KINDS * 0x240u &&
        !sn_like_rd(pid, sn.fl_ent, cur) && !memcmp(cur, sn.fl_ent_new, 0x5c))
        sn_like_wr(pid, sn.fl_ent, sn.fl_ent_bak);
    sn.fl_ent = sn.fl_rec = 0;
}

/* Snow on. lv 1..3. */
static void sn_on(uint32_t pid, uint64_t base, uint32_t lv) {
    float cover, inten, rate[2], cap[2], gate, veh[2], zero = 0.0f, one = 1.0f;
    uint32_t cnt = 0;
    uint64_t tbl = 0;
    int32_t curidx = -1;
    sn_levels(lv, &cover, &inten, rate, cap, &gate, veh);

    if (!sn.backed) {
        if (sn_rd(pid, base + SN_COVER, &sn.bk_cover, 4) || sn_rd(pid, base + SN_A4, &sn.bk_a4, 4) ||
            sn_rd(pid, base + SN_A8, &sn.bk_a8, 4) || sn_rd(pid, base + SN_AC, &sn.bk_ac, 4) ||
            sn_rd(pid, base + SN_INT, &sn.bk_int, 4) || sn_rd(pid, base + SN_B4, &sn.bk_b4, 4) ||
            sn_rd(pid, base + SN_B8, &sn.bk_b8, 4) || sn_rd(pid, base + SN_PIDX, &sn.bk_pidx, 4)) {
            logmsg("WARN", "snow: backup read failed; skipped");
            return;
        }
        /* a leftover from an earlier session is not a stock value */
        if (sn.bk_cover >= 0.05f) sn.bk_cover = sn_f(0xbc23d70au); /* -0.01 */
        if (sn.bk_a4 >= 0.05f) sn.bk_a4 = 0.0f;
        if (sn.bk_a8 >= 0.05f) sn.bk_a8 = 0.0f;
        if (sn.bk_ac >= 0.5f) sn.bk_ac = 0.0f;
        if (sn.bk_int >= 0.5f) sn.bk_int = 0.0f;
        if (sn.bk_b4 >= 0.5f) sn.bk_b4 = 0.0f;
        if (sn.bk_b8 >= 0.5f) sn.bk_b8 = 0.0f;
        sn.backed = 1;
    }

    /* part 1: snowfall */
    if (!sn_rd(pid, base + SN_PCNT, &cnt, 4) && cnt && cnt <= 64 && !sn_rd(pid, base + SN_PTBL, &tbl, 8) && sn_ptr(tbl)) {
        int idx = sn_find(pid, tbl, cnt, SN_H_SNOW);
        if (idx >= 0) {
            sn_flakes(pid, base, tbl, cnt, idx); /* before the type is switched on */
            if (!sn.tuned || sn.act_lv != lv) sn_tune(pid, base, tbl, cnt, idx, lv);
        } else {
            idx = sn_find(pid, tbl, cnt, SN_H_ALT);
        }
        if (idx >= 0) {
            sn.pidx = idx;
            if (sn.bk_pidx == idx) sn.bk_pidx = -1;
        }
    }
    sn_wf(pid, base + SN_COVER, cover);
    sn_wf(pid, base + SN_A8, zero);
    sn_wf(pid, base + SN_A4, zero);
    if (sn.pidx >= 0) {
        if (!sn.active) sn_wr(pid, base + SN_AC, &one, 4); /* once, as in Pouya's code */
        if (!sn_rd(pid, base + SN_PIDX, &curidx, 4) && curidx == sn.pidx) {
            sn_wf(pid, base + SN_INT, inten);
        } else {
            sn_wr(pid, base + SN_INT, &zero, 4);
            sn_wr(pid, base + SN_PIDX, &sn.pidx, 4);
            sn_wr(pid, base + SN_INT, &inten, 4);
        }
    }
    /* part 2 and 3 */
    sn.ticks++;
    sn_ground(pid, base);
    sn_weather_types(pid, base, 1, lv);

    if (!sn.active || sn.act_lv != lv) {
        sn.active = 1;
        sn.act_lv = lv;
        logmsg("OK", "snow: ON (level %u, intensity %.0f, cover %.2f, precipitation type %d)",
               lv, (double)inten, (double)cover, sn.pidx);
    }
}

/* Snow off: put everything back. */
static void sn_off(uint32_t pid, uint64_t base) {
    int32_t cur = -1;
    float c = 0.0f;
    if (!sn.active) return;
    sn_weather_types(pid, base, 0, sn.act_lv);
    sn_flakes_restore(pid, base);
    sn_tune_restore(pid);
    sn_ground_restore(pid, base);
    if (sn.backed) {
        sn_wr(pid, base + SN_INT, &sn.bk_int, 4);
        sn_wr(pid, base + SN_A4, &sn.bk_a4, 4);
        sn_wr(pid, base + SN_A8, &sn.bk_a8, 4);
        sn_wr(pid, base + SN_AC, &sn.bk_ac, 4);
        sn_wr(pid, base + SN_B4, &sn.bk_b4, 4);
        sn_wr(pid, base + SN_B8, &sn.bk_b8, 4);
        if (sn.pidx >= 0 && !sn_rd(pid, base + SN_PIDX, &cur, 4) && cur == sn.pidx) sn_wr(pid, base + SN_PIDX, &sn.bk_pidx, 4);
        if (!sn_rd(pid, base + SN_COVER, &c, 4) && c >= 0.5f) sn_wr(pid, base + SN_COVER, &sn.bk_cover, 4);
    }
    sn.pidx = -1;
    sn.active = 0;
    sn.act_lv = 0;
    logmsg("OK", "snow: OFF, everything put back");
}

/* Snow off in the config but a snow override left behind (this ELF was restarted). */
static void sn_stale(uint32_t pid, uint64_t base) {
    float c = -1.0f, i = 0.0f, zero = 0.0f, neg = sn_f(0xbc23d70au);
    int32_t m1 = -1;
    if (sn_rd(pid, base + SN_COVER, &c, 4) || c < 0.5f) return;
    sn_wr(pid, base + SN_COVER, &neg, 4);
    if (!sn_rd(pid, base + SN_INT, &i, 4) && i >= 0.5f) {
        sn_wr(pid, base + SN_A4, &zero, 4);
        sn_wr(pid, base + SN_A8, &zero, 4);
        sn_wr(pid, base + SN_AC, &zero, 4);
        sn_wr(pid, base + SN_INT, &zero, 4);
        sn_wr(pid, base + SN_PIDX, &m1, 4);
    }
    logmsg("OK", "snow: cleared a snow override left from an earlier run");
}

static void sn_diag(uint32_t pid, uint64_t base) {
    float c = -9, i = -9, ac = -9;
    int32_t idx = -9;
    uint32_t cnt = 0;
    sn_rd(pid, base + SN_COVER, &c, 4);
    sn_rd(pid, base + SN_INT, &i, 4);
    sn_rd(pid, base + SN_AC, &ac, 4);
    sn_rd(pid, base + SN_PIDX, &idx, 4);
    sn_rd(pid, base + SN_PCNT, &cnt, 4);
    logmsg("INFO", "snow: status type=%d (game %d, %u types) active=%.2f intensity=%.1f cover=%.2f ground=%d built=%d flakes=%d tuned=%d",
           sn.pidx, idx, cnt, (double)ac, (double)i, (double)c, sn.ground, sn.built, sn.fl_rec ? 1 : 0, sn.tuned);
}

static void sn_tick(uint32_t pid, uint64_t base, int want, uint32_t lv, unsigned long now) {
    if (sn.pid != pid) {
        memset(&sn, 0, sizeof(sn));
        sn.pid = pid;
        sn.pidx = -1;
        sn.bk_pidx = -1;
    }
    if (want) {
        sn_on(pid, base, lv < 1 ? 2 : lv > 3 ? 3 : lv);
        if (!sn.diag_ms || now - sn.diag_ms >= 60000ul) { sn.diag_ms = now ? now : 1; sn_diag(pid, base); }
    } else if (sn.active) {
        sn_off(pid, base);
    } else if (!sn.stale_done) {
        sn.stale_done = 1;
        sn_stale(pid, base);
    }
}
