/* games/gta6/patches.c - which of the game's patches a start wants (ps5-mvfg's rules), and what players' XML patches
 * may not touch. SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The table itself is games/gta6/patches_gen.c (tools/gen_patches.py). The rules are ps5-mvfg's one_patch_game
 * (native/one/patches.inc) with his switch files turned into NG's settings:
 *   - a Pro keeps PSSR; in the modes above 30 FPS it runs at 35 % with the PS5 preset, his default, which is how
 *     the game reaches 40 FPS there. 35 % brings bsk's jitter and texture bias patches, 50 % the jitter only.
 *   - "game TAA" on a Pro: PSSR's check answers "no PSSR", the TAA preset (with the Pro's own graphics: without
 *     the PSSR preset's 22 places) and the effect image fix; none of them unless PSSR's check is really off.
 *   - a base PS5: the GPU memory cut, lighter shadows and the effect image fix go on by themselves.
 *   - the close game fix is always on. One weather patch and one field of view at a time (one setting each).
 *   - the field of view (setting `fov`) is NG's own: it scales the gameplay camera's field of view where the camera
 *     makes it (tools/gen_patches.py camera_fov). VI-Patch's ultrawide is not applied with it: the field of view wins.
 *   - the launch render size (setting `render`): two patches made at the start (render_size below).
 * The frame rate patches stay in the table for the XML checks only: NG lifts the frame limit itself (game.c unlock).
 *
 * VI-Patch's game patches NG does not have in this table are its optional table (games/gta6/patches_vipatch.c,
 * tools/gen_vipatch.py, docs/PATCHES.md): each one by its setting vi_* (the table `switches` below; a row of FGNG's tab
 * in the game's menu) or, while settings.txt has no line for that setting, by its older line patch_<id>=1
 * (loader/patch.c). The rule here adds one: weather = 3 is VI-Patch's Weather fix Classic.
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "../../common/ng_patch.h"
#include "../../common/ng_switch.h"
#include "patches_gen.h"
#include "patches_vipatch.h"

extern const struct ng_patch_def ng_gta6_patch[];
extern const unsigned ng_gta6_patch_count;
extern const struct ng_patch_def ng_gta6_vipatch[];
extern const struct ng_patch_need ng_gta6_vipatch_need[];

/* the PSSR availability check's import stub as the game ships it: jmp [slot]; push; jmp to the lazy binder */
#define PSSR_CHECK 0x8f67550u
static const uint8_t pssr_stock[16] = { 0xff, 0x25, 0x0a, 0x33, 0x48, 0x01, 0x68, 0x06,
                                        0x01, 0x00, 0x00, 0xe9, 0x80, 0xef, 0xff, 0xff };
static const uint8_t pssr_off[3] = { 0x31, 0xc0, 0xc3 }; /* xor eax, eax; ret */

enum { PSSR_NO, PSSR_LIVE };

/* Can PSSR be live at this start? Read only. A copy whose check answers "no" (the PS Patch System's "PSSR off", a
 * backport's: xor eax, eax; ret) is a game another tool told "base PS5": the loader takes the base PS5's side for that
 * start (loader/screen.c ng_console_told_base; the owner's rule of 2026-12-09) and the rules never get here with it. Should
 * they, the check is left as it is: ps5-mvfg's keep-pssr put its first bytes back (pssr-on), NG writes nothing there */
static int pssr_state(const struct ng_patch_env *env, const char **said)
{
    uint8_t cur[16];
    if (env->rd(env->pid, env->base + PSSR_CHECK, cur, sizeof cur) != 0) {
        *said = "PSSR check cannot be read";
        return PSSR_NO;
    }
    if (!memcmp(cur, pssr_stock, sizeof cur)) {
        *said = "PSSR check as the game ships it";
        return PSSR_LIVE;
    }
    *said = memcmp(cur, pssr_off, 3) ? "PSSR check holds unknown bytes: left as it is"
                                     : "PSSR check answers \"no\" (another tool's): left as it is";
    return PSSR_NO;
}

static int find(const struct ng_patch_set *set, const char *id)
{
    const int i = ng_patch_find(set, id);
    return i < NG_PATCH_MAX ? i : -1;
}

static void want(const struct ng_patch_set *set, struct ng_patch_plan *p, const char *id, const char *note)
{
    const int i = find(set, id);
    if (i >= 0)
        p->want[i] = 1, p->note[i] = note;
}

/* asked for, but not for this console or copy: shown as refused */
static void refuse(const struct ng_patch_set *set, struct ng_patch_plan *p, const char *id, const char *note)
{
    const int i = find(set, id);
    if (i >= 0)
        p->want[i] = 0, p->note[i] = note;
}

static void needs(const struct ng_patch_set *set, struct ng_patch_plan *p, const char *id, const char *first)
{
    const int i = find(set, id), j = find(set, first);
    if (i >= 0 && j >= 0)
        p->needs[i] = (int8_t)j;
}

/* --- the launch render size: ps5-mvfg's render profiles (native/one/patches.inc gp_apply_res_profile, profile-s<NN>);
 * the two sites and the rule that keeps both sides a multiple of 4 are HSgod's (ps5-fpsunlocker-gta6) and Lilpez's
 * (LPZ Framegen), as he credits them. The share of 4K is NN/60 and a hair ((NN + 0.002) / 60 as a float: 31/60 alone is
 * 0.51666665, and 3840 times that 1983.9999), so the game's sizes come out whole: 64 NN x 36 NN. NN 27 to 40, his test
 * range: 40 is the size the game ships, 35, 33 and 31 his Balanced, Fast and Perf (his Fast is 0.55 itself: the same
 * 2112 x 1188). Made at the start, as data:
 *   TAA2U::Update (the game's own upscaler: a base PS5, game TAA, a copy without PSSR)
 *     vbroadcastss xmm0, [rip + d32]; vmovups [rdi + 0x90], xmm0; ret
 *     -> mov eax, share; mov [rdi + 0x90], eax; mov [rdi + 0x94], eax; ret   (18 bytes, his GP_TAA2U_ORIG / _TAIL)
 *   PSSR::GetRenderDimensions (a Pro whose PSSR runs at the share the game ships): the same 11 bytes as PSSR 35 %, with
 *     this share: mov eax, share; vmovd xmm0, eax; jmp. Its shipped and patched bytes come from the table's pssr-35.
 * Each is written only over the bytes the game ships (or its own), as every built-in patch (loader/patch.c).
 * With the game's TAA both scales get the share, as the game's own function gives both its 2/3: the render and the
 * post chain (the TAA's output, which the game's last passes take into its 4K display buffers) are the same size, and
 * the TAA does not upscale. This is not the live TAA Render row (loader/live.c), which lowers the render scale only and
 * keeps the post chain at the size the game started with, so the TAA upscales to it. The two differ on purpose: with
 * the render below the post chain from the game's first frame, the game draws its L3+R3 effect into its render-size
 * images while its tonemap samples the output-size ones, which nothing draws (ps5-mvfg's finding of 2026-12-04: garbage
 * after a live change, never after a launch at that size); NG fixes that only while a live render is applied
 * (core/fx.h). His launch sizes, HSgod's and VI-Patch's write both scales too. Texture Detail (lod_bias) acts only
 * where the render is below the output: never at a launch size alone, where the game's own bias is the right one for
 * the picture's size. */
#define RENDER_TAA 0x62eadc0u
#define RENDER_MIN 27
#define RENDER_MAX 40
static const uint8_t taa_stock[18] = { 0xc4, 0xe2, 0x79, 0x18, 0x05, 0x23, 0x0c, 0x99, 0x03,
                                       0xc5, 0xf8, 0x13, 0x87, 0x90, 0x00, 0x00, 0x00, 0xc3 };
static const uint8_t taa_tail[13] = { 0x89, 0x87, 0x90, 0x00, 0x00, 0x00, 0x89, 0x87, 0x94, 0x00, 0x00, 0x00, 0xc3 };
static uint8_t taa_now[sizeof taa_stock], pssr_now[11];
static struct ng_patch_line render_line[NG_PATCH_MADE];
static struct ng_patch_def render_def[NG_PATCH_MADE];
static char render_name[NG_PATCH_MADE][64];
_Static_assert(NG_GTA6_PATCH_COUNT + NG_GTA6_VIPATCH_COUNT + NG_PATCH_MADE <= NG_PATCH_MAX,
               "no room for the patches made at the start");
_Static_assert(sizeof taa_tail + 5 == sizeof taa_stock, "mov eax, imm32 and the tail fill the function");

static uint32_t render_share(int nn)
{
    const float share = (float)(((double)nn + 0.002) / 60.0); /* his Balanced and Perf bits exactly (0x3f155785, 0x3f044674) */
    uint32_t bits;
    memcpy(&bits, &share, 4);
    return bits;
}

/* the index of the made patch k: after the table's and the optional ones */
static unsigned made_at(const struct ng_patch_set *set, int k)
{
    return set->count + set->opt_count + (unsigned)k;
}

/* the made patch k: wanted, with its note */
static void made(const struct ng_patch_set *set, struct ng_patch_plan *p, int k, const char *note)
{
    p->made[k] = &render_def[k];
    p->want[made_at(set, k)] = 1;
    p->note[made_at(set, k)] = note;
}

/* pssr: a Pro whose PSSR runs at the share the game ships (PSSR 35 % and 50 % keep theirs, as his rule: a size there
 * would be slower). Returns the text for the plan's line */
static const char *render_size(const struct ng_patch_set *set, const struct ng_patch_env *env, struct ng_patch_plan *p,
                               int pssr, char *said, size_t cap)
{
    const int nn = NG_SW(env->cfg, render);
    if (!nn)
        return "";
    if (nn < RENDER_MIN || nn > RENDER_MAX) {
        snprintf(said, cap, "; render %d is not %d to %d: as the game ships it", nn, RENDER_MIN, RENDER_MAX);
        return said;
    }
    const uint32_t bits = render_share(nn);
    const int w = 64 * nn, h = 36 * nn;
    taa_now[0] = 0xb8;
    memcpy(taa_now + 1, &bits, 4);
    memcpy(taa_now + 5, taa_tail, sizeof taa_tail);
    render_line[0] = (struct ng_patch_line){ RENDER_TAA, sizeof taa_stock, taa_stock, taa_now };
    snprintf(render_name[0], sizeof render_name[0], "Render size %d/60 of 4K (%d x %d)", nn, w, h);
    render_def[0] = (struct ng_patch_def){ "render", render_name[0], "HSgod, Lilpez (LPZ Framegen); sizes by ps5-mvfg", 0, 1, 1,
                                           &render_line[0] };
    made(set, p, 0, "setting render");
    const int k = find(set, "pssr-35");
    const struct ng_patch_line *l = k >= 0 && set->patch[k].lines == 1 ? &set->patch[k].line[0] : NULL;
    if (pssr && l && l->bytes == sizeof pssr_now && l->now[0] == 0xb8) {
        memcpy(pssr_now, l->now, sizeof pssr_now);
        memcpy(pssr_now + 1, &bits, 4);
        render_line[1] = (struct ng_patch_line){ l->at, l->bytes, l->was, pssr_now };
        snprintf(render_name[1], sizeof render_name[1], "PSSR render share %d/60 (%d x %d at 4K)", nn, w, h);
        render_def[1] = (struct ng_patch_def){ "render-pssr", render_name[1], set->patch[k].credit, set->patch[k].group, 1, 1,
                                               &render_line[1] };
        made(set, p, 1, "setting render, PSSR at the share the game ships");
    }
    snprintf(said, cap, "; render %d/60 (%d x %d), with the game's TAA its output the same size%s", nn, w, h,
             pssr ? "; PSSR's share too" : "");
    return said;
}

static void rules(const struct ng_patch_set *set, const struct ng_patch_env *env, struct ng_patch_plan *p)
{
    static const char *const up_name[] = { "auto", "PSSR as the game ships it", "PSSR 35 %", "PSSR 50 %", "game TAA" };
    const struct ng_cfg *c = env->cfg;
    const int pro = env->model == NG_MODEL_PRO, base_ps5 = env->model == NG_MODEL_BASE;
    const int fast = NG_SW(c, mode) != 0;
    int up = NG_SW(c, upscaler), gfx = NG_SW(c, graphics);
    const int up_asked = up, gfx_asked = gfx;
    if (!up) /* ps5-mvfg's default on a Pro: PSSR at 35 % with the PS5 preset; NG keeps the game's own at 30 -> 60 */
        up = pro && fast ? 2 : 1;
    if (!gfx)
        gfx = pro && fast ? 1 : 2;
    const char *pssr_said = env->told_base ? "PSSR check answers \"no\" (another tool told the game base PS5): left as it is"
                                           : "PSSR: not a PS5 Pro";
    int pssr = PSSR_NO;

    if (!pro) {
        static const char *const ids[] = { "", "", "pssr-35", "pssr-50", "pssr-off" };
        if (up_asked >= 2 && up_asked <= 4)
            refuse(set, p, ids[up_asked], env->model == NG_MODEL_UNKNOWN ? "the console model is not known" : "not a PS5 Pro");
        if (gfx_asked == 1)
            refuse(set, p, "ps5-preset", env->model == NG_MODEL_UNKNOWN ? "the console model is not known" : "not a PS5 Pro");
        up = 1;
    } else if (up <= 3) {
        pssr = pssr_state(env, &pssr_said);
        if (pssr == PSSR_NO) {
            if (up >= 2)
                refuse(set, p, up == 2 ? "pssr-35" : "pssr-50", "PSSR cannot be live in this copy");
            if (gfx == 1)
                refuse(set, p, "ps5-preset", "PSSR cannot be live in this copy (game TAA takes the PS5 graphics)");
        } else {
            if (up == 2) {
                want(set, p, "pssr-35", "upscaler PSSR 35 %");
                want(set, p, "pssr-jitter", "with PSSR 35 %: 128 jitter phases");
                want(set, p, "pssr-lodbias", "with PSSR 35 %: texture bias");
            } else if (up == 3) {
                want(set, p, "pssr-50", "upscaler PSSR 50 %");
                want(set, p, "pssr-jitter", "with PSSR 50 %: 128 jitter phases");
            }
            if (gfx == 1)
                want(set, p, "ps5-preset", "graphics PS5 with PSSR");
        }
    } else { /* game TAA: the game's own upscaler, never with PSSR still live */
        pssr_said = "PSSR check: switched off for game TAA";
        want(set, p, "pssr-off", "upscaler game TAA");
        want(set, p, gfx == 1 ? "ps5-preset-taa" : "ps5-preset-taa-pro",
             gfx == 1 ? "graphics PS5 with game TAA" : "graphics PS5 Pro with game TAA");
        want(set, p, "fx-lifetime", "game TAA: the render is below the output");
        needs(set, p, "ps5-preset-taa", "pssr-off");
        needs(set, p, "ps5-preset-taa-pro", "pssr-off");
        needs(set, p, "fx-lifetime", "pssr-off");
    }

    /* the game's GPU budget less 1 GiB: NG's launch does it whenever it takes its memory; ps5-mvfg's rule (a base
     * PS5, or a Pro with PSSR live) is kept for a start where the launch did not */
    if (env->budget_places)
        want(set, p, "gpumem", "lowered by NG's launch for its memory");
    else if (base_ps5)
        want(set, p, "gpumem", "base PS5: the game does not start with frame generation without it");
    else if (pro && up <= 3 && pssr != PSSR_NO)
        want(set, p, "gpumem", "PSSR live on a Pro: its memory and NG's do not both fit otherwise");
    if (base_ps5)
        want(set, p, "fx-lifetime", "base PS5: the render can be below the output");

    const int shadows = NG_SW(c, shadows);
    if (shadows == 1)
        want(set, p, "lightgfx", "setting shadows = 1");
    else if (shadows == 0 && base_ps5)
        want(set, p, "lightgfx", "base PS5: GPU time for frame generation");

    want(set, p, "closefix", "always on");
    if (NG_SW(c, no_blur))
        want(set, p, "noblur", "setting no_blur = 1");
    if (NG_SW(c, skip_intro))
        want(set, p, "skipintro", "setting skip_intro = 1");
    if (NG_SW(c, game_fps))
        want(set, p, "fpscounter", "setting game_fps = 1");
    if (NG_SW(c, weather) == 1)
        want(set, p, "weather", "setting weather = 1");
    else if (NG_SW(c, weather) == 2)
        want(set, p, "weather-story", "setting weather = 2");
    else if (NG_SW(c, weather) == 3)
        want(set, p, "vi-weather-fix-classic", "setting weather = 3");

    char render_said[96];
    const char *rs = render_size(set, env, p, pro && up == 1 && pssr != PSSR_NO, render_said, sizeof render_said);

    const int fov = NG_SW(c, fov);
    char fov_said[48] = "";
    if (fov == 110 || fov == 120 || fov == 130 || fov == 140) {
        char id[8];
        snprintf(id, sizeof id, "fov-%d", fov);
        want(set, p, id, "setting fov");
        /* the ultrawide patches make the projection at another shape (21:9 or 32:9 for the game's 16:9), which shows
         * more at the sides already, and VI-Patch's own field of view did nothing at any shape but 16:9: one of them at
         * a time, as when both hooked the same place */
        static const char *const wide[] = { "vi-ultrawide-21-9", "vi-ultrawide-32-9" };
        for (unsigned k = 0; k < sizeof wide / sizeof wide[0]; k++) {
            const int i = find(set, wide[k]);
            if (i >= 0 && p->want[i])
                refuse(set, p, wide[k], "not with fov: the field of view wins");
        }
    } else if (fov)
        snprintf(fov_said, sizeof fov_said, "; fov %d is not 110, 120, 130 or 140: none", fov);

    snprintf(p->summary, sizeof p->summary, "%s, direct memory %lld MiB; %s; upscaler %s%s; graphics %s%s",
             pro ? "PS5 Pro" : env->told_base ? "base PS5's side (the game was told base PS5)" : base_ps5 ? "base PS5"
                                                                                                  : "console not known",
             env->direct_mib, pssr_said, up_name[up],
             up_asked ? "" : " (auto)", !pro ? "as the game picks" : gfx == 1 ? "PS5" : "PS5 Pro",
             gfx_asked || !pro ? "" : " (auto)");
    if (rs[0] && strlen(p->summary) + strlen(rs) < sizeof p->summary)
        strcat(p->summary, rs);
    if (fov_said[0] && strlen(p->summary) + strlen(fov_said) < sizeof p->summary)
        strcat(p->summary, fov_said);
}

/* the settings vi_* (switches/switches.def): which optional patch each value wants (ids: docs/PATCHES.md). One
 * setting per group that takes one patch at a time (ultrawide, Dismemberment) */
#define SW(field, v, id) { #field, (uint16_t)offsetof(struct ng_cfg, field), v, id }
static const struct ng_patch_switch switches[] = {
    SW(vi_no_bloom, 1, "vi-no-bloom"),
    SW(vi_no_lens_flare, 1, "vi-no-lens-flare"),
    SW(vi_no_camera_shake, 1, "vi-no-camera-shake"),
    SW(vi_no_vignette, 1, "vi-no-vignette"),
    SW(vi_no_dark_edges, 1, "vi-no-dark-edges"),
    SW(vi_no_dof, 1, "vi-no-depth-of-field"),
    SW(vi_no_motion_blur, 1, "vi-no-motion-blur"),
    SW(vi_ultrawide, 1, "vi-ultrawide-21-9"),
    SW(vi_ultrawide, 2, "vi-ultrawide-32-9"),
    SW(vi_720p, 1, "vi-720p"),
    SW(vi_uncensored, 1, "vi-uncensored"),
    SW(vi_gore, 1, "vi-gore-dead-bodies"),
    SW(vi_dismember, 1, "vi-dismemberment-25"),
    SW(vi_dismember, 2, "vi-dismemberment-50"),
    SW(vi_dismember, 3, "vi-dismemberment-100"),
    SW(vi_explosion_dismember, 1, "vi-explosion-dismemberment"),
    SW(vi_no_criminal_profile, 1, "vi-no-criminal-profile"),
};
#undef SW

/* The patches that go in and out while the game runs (loader/patch.c ng_patch_live: the game held, every line checked,
 * all or none). Each one checked against the game's code on 01.002.001 (objdump over the dump, the shipped bytes and the
 * patch's):
 *   - fov-110 .. fov-140: the hook at 0x4b95cae, the camera function's epilogue `add rsp, 0x118` (7 bytes), becomes
 *     `jmp cave; int3; int3`; the pops and the ret after it are the game's. Every start of the game's bytes is one of the
 *     patch's (0x4b95cae, 0x4b95cb5 on); the two int3 are reached by nothing: the cave at 0x8f6a270 ends with the add and
 *     a jmp to 0x4b95cb5. Taken out, the cave stays where it is (a thread may be in it; nothing jumps there once the hook
 *     is the game's again) and the next field of view writes over it: the four caves differ only in the imm32 of
 *     `mov eax, <factor>` at cave + 0x2a, the same instruction starts. The cave scales the field of view the function
 *     has just written at 0x1d0 of the gameplay camera (it compares rbx with the camera at 0xadb8a30), at each call: the
 *     next frame has the new one. Not while VI-Patch's ultrawide is in: the start's rule (the field of view wins) is kept
 *     by waiting for the next start
 *   - vi-no-dark-edges: five rip-relative loads of constants (0x64b7466 .. 0x64b7562) that the function at 0x64b3f50
 *     (a 0x9ae0-byte frame, called by 0x61ee790) copies into its block at 0x330(r13) on, at each call: only the
 *     displacement changes, the same instruction starts. How often the game calls it is not proven (a console check)
 *   - vi-gore-dead-bodies: the imm32 of `cmp ecx, 10000` at 0x603702c (a body's age, compared at each check): the same
 *     instruction starts
 *   - vi-explosion-dismemberment: `jae` to `jmp` at 0x5d7a657 (one byte, the same instruction starts), the roll at
 *     each explosion
 * A thread the hold stopped inside a line is at one of its instruction starts, which the other bytes have too, so it
 * goes on with either. Not here, with why (they wait for the next start, the row says so):
 *   - vi-no-depth-of-field: its byte is in the depth of field's set-up (0x40252bb, the imm of `mov rax, 0x200000002`),
 *     which only the constructor at 0x40250a0 runs, once
 *   - vi-no-vignette and vi-no-camera-shake: they skip the code that writes the effect's value; a value written before
 *     the patch went in stays (not proven to be reset), and `jne` to `jmp; nop` or `ret; nop` adds starts
 *   - vi-no-lens-flare and vi-no-bloom: both need vi-shared-a727e9, whose line at 0xa727e9 drops the game's instruction
 *     start 0xa727f2 (in) and adds 0xa727f1 inside the game's first instruction (out)
 *   - vi-ultrawide-*: the hooks keep the starts, but the aspect goes into an object at 0x6dc (0x196c03c), not proven to
 *     be written again
 *   - the rest: their lines change the game's instruction starts, or what they change is made once at the start
 *     (upscaler, graphics preset, render size, GPU budget) */
#define LIVE(field, v, id, apart) { #field, (uint16_t)offsetof(struct ng_cfg, field), v, id, apart }
static const struct ng_patch_live live[] = {
    LIVE(fov, 110, "fov-110", "vi-ultrawide-"),
    LIVE(fov, 120, "fov-120", "vi-ultrawide-"),
    LIVE(fov, 130, "fov-130", "vi-ultrawide-"),
    LIVE(fov, 140, "fov-140", "vi-ultrawide-"),
    LIVE(vi_no_dark_edges, 1, "vi-no-dark-edges", NULL),
    LIVE(vi_gore, 1, "vi-gore-dead-bodies", NULL),
    LIVE(vi_explosion_dismember, 1, "vi-explosion-dismemberment", NULL),
};
#undef LIVE

/* what a player's XML patch may not change, besides NG's own hooks (loader/patch.c takes those from game.c) */
static const struct ng_patch_keep keep[] = {
    { 0x8f67550, 0x10, "the PSSR check (NG's upscaler setting sets it)" },
    { 0xa3ea860, 8, "the PSSR check (NG's upscaler setting sets it)" },
    { 0x2afbfc0, 0x100, "the upscaler the motion vectors come from" },
    { 0x62e8200, 0xe00, "the upscaler the motion vectors come from" },
    { 0x62eae60, 0x800, "the upscaler the motion vectors come from" },
    { 0xe7c5500, 0xe7c8000 - 0xe7c5500, "frame generation's shared data" },
};

/* ps5-mvfg's UP_RES_SITES: every frame rate, "1080p" and "PSSR scale" entry seen writes one of these, and NG sets
 * them itself (frame limit, upscaler setting) */
static const uint32_t blocked[] = {
    0x3f73db4, 0x3f73dc9, 0x3f73dd7,            /* output size */
    0x3f73e51, 0x3f73e57, 0x3f73ecd, 0x3f73ef3, /* frame rate limit */
    0x40d2bc8, 0x40d2be1, 0x41ec831,            /* frame rate limit */
    0xabab49c, 0xabab4a0,                       /* the game's frame step */
    0x44a3300, 0x851c8a8, 0x8522321,            /* flip interval */
    0x62eadc0,                                  /* the TAA upscaler's render size */
    0x62e6bc5,                                  /* PSSR's render share */
};

/* ps5-mvfg's fingerprint (fingerprint.h) less the PSSR check, which settings, backports and the PS Patch System change */
static const struct ng_patch_keep print[] = {
    { 0x8f678e0, 0x10, "the register import" },
    { 0x8f69210, 0x10, "the flip import" },
    { 0x2afbfc0, 0x100, "the fallback upscaler's constructor" },
    { 0x62e8200, 0xe00, "the upscaler's shader set-up" },
    { 0x62eae60, 0x800, "the upscaler's apply" },
};
static const uint64_t print_sum[] = { 0x67e83ac8ec94c69full, 0x98ae345bbab3a60full, 0x28d428654a87a242ull,
                                      0xa68698685bec133full, 0x8cebdd6ee94c9d7eull };

/* status.txt weather= (loader/patch.c ng_patch_watch), read only: what the weather patches work on, at the places the
 * patches themselves use on 01.002.001 (the Story fix's cave, weather-story at 0x8f6a400, disassembled): the three
 * guards that keep a forced weather (the flag, the hold word, the last type set: the Story fix steps aside unless 0,
 * -1 and below 0), the previous and the next weather type, the season the game's cycle is at (its set list, the set's
 * index and the step in that set, read as the cave's own lookup at 0x8f6a594 reads them, two pointers into the game's
 * heap, each bounded), and with the Story fix in, its 8 bytes of state at +0xf00 of the spare data (key, tries, hold,
 * the last season it saw) */
#define WX_FLAG    0xd796d50u /* u8 */
#define WX_HOLD    0xd796d68u /* s32, -1 = no hold */
#define WX_FORCED  0xd796d4cu /* s32, the last type set; below 0 = the game's own schedule */
#define WX_PREV    0xd796d10u /* s32 */
#define WX_NEXT    0xd796d14u /* s32 */
#define WX_SETS    0xd7970b8u /* u64, the season sets (24 bytes each: +8 the steps, +0x10 u16 their count) */
#define WX_SET_N   0xd7970c0u /* u16 */
#define WX_SET     0xd7970c8u /* u32 */
#define WX_STEP    0xd7970ccu /* u32; a step is 40 bytes, its season the first u32 */
#define WX_FIX     0xe7c7f00u /* the Story fix's state */

static int wx_rd(const struct ng_patch_env *env, uint64_t at, void *buf, size_t n)
{
    return env->rd(env->pid, at, buf, n);
}

static int watch(const struct ng_patch_set *set, const struct ng_patch_env *env, const uint8_t *result, const char *gate,
                 char *out, size_t cap)
{
    static const char *const ids[] = { NULL, "weather", "weather-story", "vi-weather-fix-classic" };
    static const char *const said[] = { "not written", "applied", "already in place", "refused" };
    const int w = NG_SW(env->cfg, weather);
    const int i = w >= 1 && w <= 3 ? ng_patch_find(set, ids[w]) : -1;
    const int state = i >= 0 && i < NG_PATCH_MAX && result[i] <= 3 ? result[i] : 0;
    char setting[96];
    if (w >= 1 && w <= 3)
        snprintf(setting, sizeof setting, "setting %d (%s %s)", w, ids[w], said[state]);
    else
        snprintf(setting, sizeof setting, "setting %d (as shipped)", w);
    if (gate)
        return snprintf(out, cap, "weather=%s; not read (%s)", setting, gate);
    const uint64_t b = env->base;
    uint8_t flag = 0;
    int32_t hold = 0, forced = 0, prev = 0, next = 0;
    if (wx_rd(env, b + WX_FLAG, &flag, 1) || wx_rd(env, b + WX_HOLD, &hold, 4) || wx_rd(env, b + WX_FORCED, &forced, 4) ||
        wx_rd(env, b + WX_PREV, &prev, 4) || wx_rd(env, b + WX_NEXT, &next, 4))
        return snprintf(out, cap, "weather=%s; not read (the game's data could not be read)", setting);
    int n = snprintf(out, cap, "weather=%s; forced type %d flag %u hold %d (%s); types %d -> %d", setting, (int)forced,
                     flag, (int)hold, flag || hold != -1 || forced >= 0 ? "a weather is forced: the Story fix steps aside"
                                                                         : "the game's own schedule", (int)prev, (int)next);
    /* the season, as the cave's lookup: set < count, sets not 0, step < the set's count, then the step's first word */
    uint64_t sets = 0, steps = 0;
    uint32_t set_i = 0, step = 0, season = 0;
    uint16_t set_n = 0, step_n = 0;
    const char *season_why = NULL;
    if (wx_rd(env, b + WX_SET, &set_i, 4) || wx_rd(env, b + WX_SET_N, &set_n, 2) || wx_rd(env, b + WX_SETS, &sets, 8) ||
        wx_rd(env, b + WX_STEP, &step, 4))
        season_why = "its words could not be read";
    else if (set_i >= set_n || !sets)
        season_why = "no season set";
    else if (wx_rd(env, sets + 24ull * set_i + 0x10, &step_n, 2) || wx_rd(env, sets + 24ull * set_i + 8, &steps, 8))
        season_why = "the set could not be read";
    else if (step >= step_n || !steps)
        season_why = "no step";
    else if (wx_rd(env, steps + 40ull * step, &season, 4))
        season_why = "the step could not be read";
    if (n > 0 && (size_t)n < cap) {
        if (season_why)
            n += snprintf(out + n, cap - (size_t)n, "; season not read (%s)", season_why);
        else
            n += snprintf(out + n, cap - (size_t)n, "; season %08x (set %u of %u, step %u of %u)", season, set_i,
                          (unsigned)set_n, step, (unsigned)step_n);
    }
    if (w == 2 && (state == 1 || state == 2) && n > 0 && (size_t)n < cap) {
        uint8_t fix[8];
        if (wx_rd(env, b + WX_FIX, fix, sizeof fix))
            n += snprintf(out + n, cap - (size_t)n, "; Story fix state not read");
        else {
            uint32_t last;
            memcpy(&last, fix + 4, 4);
            n += snprintf(out + n, cap - (size_t)n, "; Story fix key %02x tries %u hold %u last season %08x%s", fix[0],
                          fix[1] >> 5, (unsigned)(fix[2] | fix[3] << 8), last,
                          !fix[0] ? " (no story key found yet, or none on this save: the game's own seasons)" : "");
        }
    }
    return n > 0 && (size_t)n < cap ? n : 0;
}

const struct ng_patch_set ng_patch_set_gta6 = {
    .title_id = "PPSA38500",
    .version = "01.002.001",
    .patch = ng_gta6_patch,
    .count = NG_GTA6_PATCH_COUNT,
    .rules = rules,
    .opt = ng_gta6_vipatch,
    .opt_count = NG_GTA6_VIPATCH_COUNT,
    .need = ng_gta6_vipatch_need,
    .need_count = NG_GTA6_VIPATCH_NEED_COUNT,
    .sw = switches,
    .sw_count = sizeof switches / sizeof switches[0],
    .xml_base = 0x400000,
    .xml_elf = "eboot.bin",
    .keep = keep,
    .keep_count = sizeof keep / sizeof keep[0],
    .blocked = blocked,
    .blocked_count = sizeof blocked / sizeof blocked[0],
    .blocked_why = "NG sets resolution and frame rate itself",
    /* every Weather fix seen hooks here; with frame generation the game crashed while loading (ps5-mvfg v0.6) */
    .crash_at = 0x151bf25,
    .crash_bytes = 7,
    .crash_why = "built in as the Story Mode Weather Fix (setting weather = 2)",
    .print = print,
    .print_sum = print_sum,
    .print_count = sizeof print / sizeof print[0],
    .watch = watch,
    .alone = "closefix",
    .live = live,
    .live_count = sizeof live / sizeof live[0],
};
