/* Standalone zero-dependency unit tests and full core.c parity tests for umber's lens-charge estimator.
 * Compile standalone: cc -std=c11 -Iinclude -Isrc -DUMBER_TEST_LENS_PLAN_STANDALONE tests/test_lens_plan.c src/lens_plan.c -lm
 * Compile full parity: link with libumber.a (verifies byte-exact agreement with umber_draw / plan_frame_lenses). */
#include "umber.h"

#ifndef UMBER_TEST_LENS_PLAN_STANDALONE
#include "backend.h"
#endif

#include <assert.h>
#include <errno.h>
#include <fenv.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t expected_region_bytes(const int32_t region[4], int factor, uint64_t bpt) {
    assert(factor > 0 && region[2] > 0 && region[3] > 0);
    assert(region[2] % factor == 0 && region[3] % factor == 0);
    return (uint64_t)(region[2] / factor) * (uint64_t)(region[3] / factor) * bpt;
}

static void test_constants_and_single_lens(void) {
    _Static_assert(UMBER_LENS_MAX_COUNT == 64, "max lens count must be 64");
    _Static_assert(UMBER_LENS_LARGEST_FACTOR == 16, "largest downsample factor must be 16");
    assert(UMBER_LENS_BUDGET_BYTES == (UINT64_C(128) << 20));

    /* NULL input -> UNNAMED, zero bytes. */
    umber_lens_estimate nil = umber_estimate_lens(NULL);
    assert(nil.outcome == UMBER_LENS_UNNAMED && nil.bytes == 0u);

    /* Unseen via opacity <= 0, NaN opacity, or explicit unseen flag. */
    umber_lens_estimate_input in = {
        .x = 10.0f,
        .y = 20.0f,
        .w = 120.0f,
        .h = 80.0f,
        .radii = {8.0f, 8.0f, 8.0f, 8.0f},
        .lens = {.deviation = 8.0f, .reach = -4.0f, .band = 6.0f, .scatter = 1.5f, .opacity = 0.0f},
        .glass = UMBER_GLASS_FULL,
    };
    umber_lens_estimate e0 = umber_estimate_lens(&in);
    assert(e0.outcome == UMBER_LENS_UNSEEN && e0.bytes == 0u);

    in.lens.opacity = NAN;
    assert(umber_estimate_lens(&in).outcome == UMBER_LENS_UNSEEN);

    in.lens.opacity = 1.0f;
    in.unseen = true;
    assert(umber_estimate_lens(&in).outcome == UMBER_LENS_UNSEEN);

    /* Fallback tier takes precedence over unseen flag (matching core.c plan_one_take). */
    in.glass = UMBER_GLASS_FALLBACK;
    assert(umber_estimate_lens(&in).outcome == UMBER_LENS_DISABLED);

    /* Clear copy-only material (frost == 0, legacy_sizing == false): 8 B/texel, factor 1, sigma 0. */
    in.unseen = false;
    in.glass = UMBER_GLASS_FULL;
    in.lens.deviation = 0.0f;
    umber_lens_estimate e_clear = umber_estimate_lens(&in);
    assert(e_clear.outcome == UMBER_LENS_GLASS && e_clear.copy_only);
    assert(e_clear.factor == 1 && e_clear.sigma == 0.0f && e_clear.radius == 0.0f && !e_clear.has_rim);
    assert(e_clear.bytes == expected_region_bytes(e_clear.region, 1, 8u));

    /* Clear material WITH rim_softness > 0 plans dedicated 16 B/texel rim blur take on top of 8 B/texel body. */
    in.rim_softness = 3.0f;
    umber_lens_estimate e_rim = umber_estimate_lens(&in);
    assert(e_rim.outcome == UMBER_LENS_GLASS && e_rim.copy_only && e_rim.has_rim);
    assert(e_rim.rim_factor >= 1 && e_rim.rim_sigma > 0.0f && e_rim.rim_radius > 0.0f);
    assert(e_rim.bytes == expected_region_bytes(e_rim.region, e_rim.factor, 8u) +
                              expected_region_bytes(e_rim.rim_region, e_rim.rim_factor, 16u));

    /* Reduced tier shrinks Gaussian truncation radius and byte charge. */
    in.lens.deviation = 12.0f;
    in.rim_softness = 2.5f;
    umber_lens_estimate e_full = umber_estimate_lens(&in);
    in.glass = UMBER_GLASS_REDUCED;
    umber_lens_estimate e_red = umber_estimate_lens(&in);
    assert(e_full.outcome == UMBER_LENS_GLASS && e_red.outcome == UMBER_LENS_GLASS);
    assert(e_red.radius < e_full.radius && e_red.bytes <= e_full.bytes);

    /* Tight corner vs mitred corner: tight corners (r < band) need wider margin than mitred corners. */
    umber_lens_estimate_input tight = {
        .x = 40.0f,
        .y = 40.0f,
        .w = 100.0f,
        .h = 80.0f,
        .radii = {2.0f, 2.0f, 2.0f, 2.0f},
        .lens = {.deviation = 0.0f, .reach = -16.0f, .band = 20.0f, .scatter = 6.0f, .opacity = 1.0f},
        .glass = UMBER_GLASS_FULL,
    };
    umber_lens_estimate e_tight = umber_estimate_lens(&tight);
    tight.mitred = true;
    umber_lens_estimate e_mitred = umber_estimate_lens(&tight);
    assert(e_tight.outcome == UMBER_LENS_GLASS && e_mitred.outcome == UMBER_LENS_GLASS);
    assert(e_tight.bytes > e_mitred.bytes);

    /* Dome bulge + fold expands margin; non-finite / negative / overflow inputs return UINT64_MAX & PAST_BUDGET. */
    umber_lens_estimate_input dome = tight;
    dome.mitred = false;
    dome.bulge = 1.5f;
    umber_lens_estimate e_dome = umber_estimate_lens(&dome);
    assert(e_dome.bytes > e_tight.bytes);
    dome.lens.waist = 10.0f;
    dome.lens.span = 30.0f;
    umber_lens_estimate e_fold = umber_estimate_lens(&dome);
    assert(e_fold.bytes > e_dome.bytes);

    /* Turn (45 deg) expands axis-aligned capture bounds; identity turn matches unturned. */
    umber_lens_estimate_input turned = dome;
    turned.turn = (umber_lens_turn){.active = true, .cosine = 1.0f, .sine = 0.0f, .cx = 90.0f, .cy = 80.0f};
    umber_lens_estimate e_id_turn = umber_estimate_lens(&turned);
    assert(e_id_turn.bytes == e_fold.bytes && memcmp(e_id_turn.region, e_fold.region, sizeof e_fold.region) == 0);
    turned.turn.cosine = cosf(45.0f * 3.14159265358979f / 180.0f);
    turned.turn.sine = sinf(45.0f * 3.14159265358979f / 180.0f);
    umber_lens_estimate e_rot = umber_estimate_lens(&turned);
    assert(e_rot.outcome == UMBER_LENS_GLASS && e_rot.bytes > e_fold.bytes);

    /* max_render_width / max_render_height cap triggers PAST_BUDGET. */
    umber_lens_estimate_input capped = in;
    capped.glass = UMBER_GLASS_FULL;
    capped.max_render_width = 16u;
    capped.max_render_height = 16u;
    umber_lens_estimate e_cap = umber_estimate_lens(&capped);
    assert(e_cap.outcome == UMBER_LENS_PAST_BUDGET && e_cap.bytes == UINT64_MAX);

    /* Non-finite or non-positive rect geometry is unseen (0 bytes), matching frame/core visibility. */
    umber_lens_estimate_input bad = in;
    bad.x = NAN;
    assert(umber_estimate_lens(&bad).outcome == UMBER_LENS_UNSEEN && umber_estimate_lens(&bad).bytes == 0u);
    bad = in;
    bad.w = -5.0f;
    assert(umber_estimate_lens(&bad).outcome == UMBER_LENS_UNSEEN && umber_estimate_lens(&bad).bytes == 0u);
    bad = in;
    bad.w = INFINITY;
    assert(umber_estimate_lens(&bad).outcome == UMBER_LENS_UNSEEN && umber_estimate_lens(&bad).bytes == 0u);
    /* Finite rect with overflowing reach/bulge or non-finite rim must never admit. */
    bad = in;
    bad.bulge = 1e30f;
    bad.lens.reach = -1e30f;
    assert(umber_estimate_lens(&bad).outcome == UMBER_LENS_PAST_BUDGET);
    bad = in;
    bad.rim_softness = INFINITY;
    assert(umber_estimate_lens(&bad).outcome == UMBER_LENS_GLASS); /* non-finite rim_softness treated as no rim blur */
}

static void test_batch_limits(void) {
    /* >64 lenses triggers UMBER_LENS_TOO_MANY on items 64..69. */
    umber_lens_estimate_input many[70];
    memset(many, 0, sizeof many);
    for (uint32_t i = 0; i < 70u; i++) {
        many[i] = (umber_lens_estimate_input){
            .x = 10.0f,
            .y = 10.0f,
            .w = 32.0f,
            .h = 32.0f,
            .lens = {.deviation = 4.0f, .opacity = 1.0f},
            .legacy_sizing = true,
            .glass = UMBER_GLASS_FULL,
        };
    }
    umber_lens_estimate out[70];
    uint32_t out_n = 0;
    umber_frame_lens_summary s = umber_estimate_lenses(many, 70u, out, 70u, &out_n);
    assert(out_n == 70u && s.candidate_count == 70u && s.admitted_count == 64u && s.dropped_count == 6u);
    assert(s.over_count && !s.over_budget);
    for (uint32_t i = 0; i < 64u; i++) {
        assert(out[i].command_index == i && out[i].outcome == UMBER_LENS_GLASS);
    }
    for (uint32_t i = 64u; i < 70u; i++) {
        assert(out[i].command_index == i && out[i].outcome == UMBER_LENS_TOO_MANY);
    }

    /* >128 MiB budget drops subsequent lenses with UMBER_LENS_PAST_BUDGET. */
    umber_lens_estimate_input big[3];
    memset(big, 0, sizeof big);
    for (uint32_t i = 0; i < 3u; i++) {
        big[i] = (umber_lens_estimate_input){
            .w = 2400.0f,
            .h = 2400.0f,
            .lens = {.deviation = 2.0f, .opacity = 1.0f},
            .legacy_sizing = true,
            .glass = UMBER_GLASS_FULL,
        };
    }
    umber_lens_estimate big_out[3];
    umber_frame_lens_summary sb = umber_estimate_lenses(big, 3u, big_out, 3u, &out_n);
    assert(out_n == 3u && sb.candidate_count == 3u && sb.admitted_count == 1u && sb.dropped_count == 2u);
    assert(!sb.over_count && sb.over_budget && sb.admitted_bytes <= UMBER_LENS_BUDGET_BYTES);
    assert(big_out[0].outcome == UMBER_LENS_GLASS && big_out[1].outcome == UMBER_LENS_PAST_BUDGET &&
           big_out[2].outcome == UMBER_LENS_PAST_BUDGET);
}

#ifndef UMBER_TEST_LENS_PLAN_STANDALONE

typedef struct mock_lens_backend {
    umber_backend base;
    umber_take takes[UMBER_MAX_LENSES];
    uint32_t take_count;
} mock_lens_backend;

typedef struct mock_lens_target {
    umber_target base;
    int w, h;
} mock_lens_target;

static umber_target *ml_offscreen(umber_backend *b, int w, int h, int bg, char *why, size_t why_size) {
    (void)why;
    (void)why_size;
    mock_lens_target *t = calloc(1, sizeof *t);
    assert(t != NULL);
    t->base.backend = b;
    t->base.background = bg;
    t->w = w;
    t->h = h;
    return &t->base;
}

static void ml_size(const umber_target *t, int *w, int *h) {
    const mock_lens_target *mt = (const mock_lens_target *)t;
    *w = mt->w;
    *h = mt->h;
}

static void ml_close_target(umber_target *t) {
    free(t);
}

static int ml_frame(umber_backend *b, umber_target *t, const umber_plan *plan, umber_record *record) {
    (void)t;
    (void)record;
    mock_lens_backend *mb = (mock_lens_backend *)b;
    mb->take_count = 0;
    memset(mb->takes, 0, sizeof mb->takes);
    for (uint32_t i = 0; i < plan->op_count; i++) {
        if (plan->ops[i].kind == UMBER_OP_TAKE) {
            const umber_take *tk = &plan->ops[i].take;
            assert(tk->lens < UMBER_MAX_LENSES);
            mb->takes[tk->lens] = *tk;
            mb->take_count++;
        }
    }
    return UMBER_FRAME_DRAWN;
}

static int ml_finish(umber_backend *b, umber_record *record) {
    (void)b;
    (void)record;
    return 1;
}

static uint64_t ml_memory(umber_backend *b) {
    (void)b;
    return 0u;
}

static const char *ml_error(umber_backend *b) {
    (void)b;
    return "";
}

static const umber_backend_ops MOCK_LENS_OPS = {
    .offscreen = ml_offscreen,
    .size = ml_size,
    .close_target = ml_close_target,
    .frame = ml_frame,
    .finish = ml_finish,
    .memory = ml_memory,
    .error = ml_error,
};

static void verify_frame_parity(const umber_frame *fr, umber_glass glass, uint32_t max_w, uint32_t max_h, int target_w,
                                int target_h) {
    mock_lens_backend mb = {.base = {.ops = &MOCK_LENS_OPS, .max_render_width = max_w, .max_render_height = max_h}};
    char why[128] = "";
    umber *g = umber_open(&mb.base, NULL, 0, why, sizeof why);
    assert(g != NULL);
    umber_target *t = umber_offscreen_target(&mb.base, target_w, target_h, why, sizeof why);
    assert(t != NULL);
    umber_glass_mode(g, glass);
    umber_recording(g, UMBER_RECORD_LENSES);

    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    assert(umber_draw(g, t, fr, rec) == 1);

    umber_lens_estimate items[UMBER_MAX_LENS_ROWS];
    uint32_t item_count = 0;
    umber_frame_lens_summary sum =
        umber_estimate_frame_lenses(fr, glass, max_w, max_h, items, UMBER_MAX_LENS_ROWS, &item_count);

    assert(sum.admitted_count == rec->lenses);
    assert(sum.admitted_count == mb.take_count);
    assert(item_count == rec->lens_row_count);

    uint32_t take_i = 0;
    uint32_t est_fallbacks = 0;
    for (uint32_t i = 0; i < item_count; i++) {
        assert(items[i].command_index == rec->lens_rows[i].command);
        assert(items[i].outcome == rec->lens_rows[i].outcome);
        if (items[i].outcome == UMBER_LENS_GLASS) {
            const umber_take *tk = &mb.takes[take_i++];
            assert(memcmp(items[i].region, tk->region, sizeof tk->region) == 0);
            int32_t expected_union[4];
            memcpy(expected_union, items[i].region, sizeof expected_union);
            if (items[i].has_rim) {
                int64_t x0 = expected_union[0] < items[i].rim_region[0] ? expected_union[0] : items[i].rim_region[0];
                int64_t y0 = expected_union[1] < items[i].rim_region[1] ? expected_union[1] : items[i].rim_region[1];
                int64_t x1a = (int64_t)expected_union[0] + expected_union[2];
                int64_t x1b = (int64_t)items[i].rim_region[0] + items[i].rim_region[2];
                int64_t y1a = (int64_t)expected_union[1] + expected_union[3];
                int64_t y1b = (int64_t)items[i].rim_region[1] + items[i].rim_region[3];
                int64_t x1 = x1a > x1b ? x1a : x1b;
                int64_t y1 = y1a > y1b ? y1a : y1b;
                expected_union[0] = (int32_t)x0;
                expected_union[1] = (int32_t)y0;
                expected_union[2] = (int32_t)(x1 - x0);
                expected_union[3] = (int32_t)(y1 - y0);
            }
            assert(memcmp(expected_union, rec->lens_rows[i].region, sizeof expected_union) == 0);
            assert(items[i].factor == tk->factor);
            assert(items[i].sigma == tk->sigma);
            assert(items[i].radius == tk->radius);
            assert(items[i].copy_only == tk->copy_only);
            assert(items[i].has_rim == tk->has_rim);
            assert(memcmp(items[i].rim_region, tk->rim_region, sizeof tk->rim_region) == 0);
            assert(items[i].rim_factor == tk->rim_factor);
            assert(items[i].rim_sigma == tk->rim_sigma);
            assert(items[i].rim_radius == tk->rim_radius);
        } else if (items[i].outcome != UMBER_LENS_UNSEEN && items[i].outcome != UMBER_LENS_UNNAMED) {
            est_fallbacks++;
        }
    }
    assert(take_i == mb.take_count);
    assert(est_fallbacks == rec->lens_fallbacks);

    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
}

static void test_core_frame_parity(void) {
    /* Rich mixed frame: legacy lens, folded legacy lens, turned legacy lens, clear material,
     * rim-softness material, dome+fold tight-corner material, mitred material, opaque material with fallback,
     * clipped-out unseen material, backdrop-after lens, unnamed lens. */
    int32_t clips[8] = {
        0,   0,   800, 600, /* clip 1: visible */
        900, 900, 50,  50, /* clip 2: disjoint from [20, 20, 60, 40] */
    };
    umber_lens lenses[4] = {
        {.deviation = 8.0f, .reach = 6.0f, .band = 10.0f, .scatter = 2.0f, .opacity = 1.0f, .backdrop = 1u},
        {.deviation = 14.0f,
         .reach = -8.0f,
         .band = 12.0f,
         .scatter = 3.0f,
         .opacity = 1.0f,
         .fold = 80.0f,
         .waist = 10.0f,
         .span = 30.0f,
         .backdrop = 1u},
        {.deviation = 6.0f, .reach = 4.0f, .band = 8.0f, .scatter = 1.0f, .opacity = 1.0f, .backdrop = 99u},
        {.deviation = 6.0f,
         .reach = 4.0f,
         .band = 8.0f,
         .scatter = 1.0f,
         .opacity = 1.0f,
         .backdrop = UMBER_BACKDROP_SCREEN},
    };
    umber_material mats[5];
    for (int i = 0; i < 5; i++) {
        mats[i] = umber_default_material();
    }
    mats[0].transmission = 1.0f;
    mats[0].frost = 0.0f;
    mats[0].refraction = -8.0f;
    mats[0].rim_band = 12.0f;
    mats[0].rim_scatter = 2.0f;

    mats[1] = mats[0];
    mats[1].rim_softness = 3.5f;
    mats[1].bulge = 0.8f;

    mats[2] = mats[1];
    mats[2].frost = 10.0f;
    mats[2].flags = UMBER_MATERIAL_FLAG_MITRED_CORNERS;

    mats[3].transmission = 0.0f; /* opaque with fallback */

    mats[4] = mats[2];
    mats[4].frost = 24.0f;
    mats[4].rim_softness = 4.0f;

    umber_material_placement pls[6] = {
        umber_default_placement(0u), umber_default_placement(1u), umber_default_placement(2u),
        umber_default_placement(3u), umber_default_placement(1u), umber_default_placement(4u),
    };
    pls[0].backdrop = 1u;
    pls[1].backdrop = 1u;
    pls[1].fold = 100.0f;
    pls[1].waist = 8.0f;
    pls[1].span = 28.0f;
    pls[2].backdrop = UMBER_BACKDROP_SCREEN;
    pls[3].backdrop = 1u;
    pls[3].fallbacks = 1u;
    pls[4].backdrop = 1u;
    pls[4].fallbacks = 1u;
    pls[5].backdrop = 1u;

    umber_command cmds[15] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 800, .h = 600, .colour = 0xFF203040u},
        {.kind = UMBER_LENS, .clip = 1, .x = 20, .y = 20, .w = 120, .h = 80, .ref = 0u},
        {.kind = UMBER_LENS, .clip = 1, .x = 160, .y = 20, .w = 140, .h = 100, .ref = 1u},
        {.kind = UMBER_TURN, .x = 320, .y = 20, .w = 100, .h = 80, .ref = 2u, .p = {30.0f}},
        {.kind = UMBER_LENS, .clip = 1, .x = 320, .y = 20, .w = 100, .h = 80, .ref = 3u},
        {.kind = UMBER_MATERIAL, .clip = 1, .x = 440, .y = 20, .w = 100, .h = 80, .radii = {4, 4, 4, 4}, .ref = 0u},
        {.kind = UMBER_MATERIAL, .clip = 1, .x = 20, .y = 140, .w = 120, .h = 90, .radii = {2, 2, 2, 2}, .ref = 1u},
        {.kind = UMBER_MATERIAL, .clip = 1, .x = 160, .y = 140, .w = 120, .h = 90, .radii = {2, 2, 2, 2}, .ref = 2u},
        {.kind = UMBER_MATERIAL, .clip = 1, .x = 300, .y = 140, .w = 80, .h = 60, .ref = 3u},
        {.kind = UMBER_LENS, .clip = 1, .x = 300, .y = 140, .w = 80, .h = 60, .ref = 0u}, /* skipped opaque fallback */
        {.kind = UMBER_MATERIAL, .clip = 2, .x = 20, .y = 20, .w = 60, .h = 40, .ref = 4u}, /* clipped unseen */
        {.kind = UMBER_LENS, .clip = 1, .x = 20, .y = 20, .w = 60, .h = 40, .ref = 0u}, /* skipped unseen fallback */
        {.kind = UMBER_LENS, .clip = 1, .x = 400, .y = 140, .w = 80, .h = 60, .ref = 2u}, /* backdrop_after */
        {.kind = UMBER_LENS, .clip = 1, .x = 500, .y = 140, .w = 80, .h = 60, .ref = 99u}, /* unnamed */
        {.kind = UMBER_MATERIAL,
         .clip = 1,
         .x = 600,
         .y = 140,
         .w = 120,
         .h = 80,
         .radii = {16, 16, 16, 16},
         .ref = 5u},
    };
    umber_frame fr = {
        .commands = cmds,
        .count = 15u,
        .clips = clips,
        .clip_count = 2u,
        .lenses = lenses,
        .lens_count = 4u,
        .materials = mats,
        .material_count = 5u,
        .placements = pls,
        .placement_count = 6u,
    };

    verify_frame_parity(&fr, UMBER_GLASS_FULL, 0u, 0u, 800, 600);
    verify_frame_parity(&fr, UMBER_GLASS_REDUCED, 0u, 0u, 800, 600);
    verify_frame_parity(&fr, UMBER_GLASS_FALLBACK, 0u, 0u, 800, 600);
    verify_frame_parity(&fr, UMBER_GLASS_FULL, 64u, 64u, 800, 600);

    /* >64 lenses parity against core.c. */
    umber_command many_cmds[71];
    memset(many_cmds, 0, sizeof many_cmds);
    many_cmds[0] = cmds[0];
    for (uint32_t i = 0; i < 70u; i++) {
        many_cmds[i + 1u] = (umber_command){
            .kind = UMBER_LENS,
            .x = (float)((i % 10u) * 20u),
            .y = (float)((i / 10u) * 20u),
            .w = 24.0f,
            .h = 24.0f,
            .ref = 0u,
        };
    }
    umber_frame many_fr = {.commands = many_cmds, .count = 71u, .lenses = lenses, .lens_count = 4u};
    verify_frame_parity(&many_fr, UMBER_GLASS_FULL, 0u, 0u, 800, 600);

    /* >128 MiB budget parity against core.c. */
    umber_lens big_lens = {.deviation = 2.0f, .opacity = 1.0f, .backdrop = 1u};
    umber_command big_cmds[4] = {
        cmds[0],
        {.kind = UMBER_LENS, .x = 0.0f, .y = 0.0f, .w = 2400.0f, .h = 2400.0f, .ref = 0u},
        {.kind = UMBER_LENS, .x = 0.0f, .y = 0.0f, .w = 2400.0f, .h = 2400.0f, .ref = 0u},
        {.kind = UMBER_LENS, .x = 0.0f, .y = 0.0f, .w = 2400.0f, .h = 2400.0f, .ref = 0u},
    };
    umber_frame big_fr = {.commands = big_cmds, .count = 4u, .lenses = &big_lens, .lens_count = 1u};
    verify_frame_parity(&big_fr, UMBER_GLASS_FULL, 0u, 0u, 2400, 2400);
}
#endif

static void test_turn_conversion_and_edge_purity(void) {
    /* Zero-area lenses in single/batch queries report UNSEEN with zero charge. */
    umber_lens_estimate_input zero_w = {
        .x = 10.0f,
        .y = 10.0f,
        .w = 0.0f,
        .h = 60.0f,
        .lens = {.deviation = 2.0f, .opacity = 1.0f, .backdrop = 1u},
        .legacy_sizing = true,
        .glass = UMBER_GLASS_FULL,
    };
    umber_lens_estimate z_est = umber_estimate_lens(&zero_w);
    assert(z_est.outcome == UMBER_LENS_UNSEEN && z_est.bytes == 0u);

    /* Non-finite turn angles (INFINITY, -INFINITY, FLT_MAX) must not set errno or FE_INVALID. */
    umber_lens l = {.deviation = 2.0f, .opacity = 1.0f, .backdrop = 1u};
    const float bad_angles[3] = {INFINITY, -INFINITY, FLT_MAX};
    for (int i = 0; i < 3; i++) {
        umber_command cmds[3] = {
            {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 400, .h = 400, .colour = 0xFF203040u},
            {.kind = UMBER_TURN, .x = 0, .y = 0, .w = 0, .h = 0, .ref = 1u, .p = {bad_angles[i]}},
            {.kind = UMBER_LENS, .x = 100.0f, .y = 100.0f, .w = 100.0f, .h = 60.0f, .ref = 0u},
        };
        umber_frame fr = {.commands = cmds, .count = 3u, .lenses = &l, .lens_count = 1u};
        errno = 0;
        feclearexcept(FE_ALL_EXCEPT);
        umber_lens_estimate out = {0};
        uint32_t out_n = 0u;
        umber_frame_lens_summary s = umber_estimate_frame_lenses(&fr, UMBER_GLASS_FULL, 0u, 0u, &out, 1u, &out_n);
        assert(errno == 0);
        assert(fetestexcept(FE_INVALID) == 0);
        assert(s.admitted_count == 1u && out_n == 1u && out.outcome == UMBER_LENS_GLASS);
    }

    /* 17-degree turned lens matches core's exact pi/180 conversion (132x105 = 221760 bytes) and
     * admits at max_render_width == 132. */
    umber_command turn17[3] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 400, .h = 400, .colour = 0xFF203040u},
        {.kind = UMBER_TURN, .x = 0, .y = 0, .w = 0, .h = 0, .ref = 1u, .p = {17.0f}},
        {.kind = UMBER_LENS, .x = 134.0f, .y = 95.0f, .w = 100.0f, .h = 60.0f, .ref = 0u},
    };
    umber_frame fr17 = {.commands = turn17, .count = 3u, .lenses = &l, .lens_count = 1u};
    umber_lens_estimate est17 = {0};
    uint32_t est17_n = 0u;
    umber_frame_lens_summary s17 =
        umber_estimate_frame_lenses(&fr17, UMBER_GLASS_FULL, 132u, 400u, &est17, 1u, &est17_n);
    assert(s17.admitted_count == 1u && est17_n == 1u && est17.outcome == UMBER_LENS_GLASS);
    assert(est17.region[0] == 73 && est17.region[1] == 121 && est17.region[2] == 132 && est17.region[3] == 105);
    assert(est17.bytes == UINT64_C(221760));
}

int main(void) {
    test_constants_and_single_lens();
    test_batch_limits();
    test_turn_conversion_and_edge_purity();
#ifndef UMBER_TEST_LENS_PLAN_STANDALONE
    test_core_frame_parity();
    /* Verify 17-degree turned lens admission boundary directly against core.c. */
    {
        umber_lens l17 = {.deviation = 2.0f, .opacity = 1.0f, .backdrop = 1u};
        umber_command c17[3] = {
            {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 400, .h = 400, .colour = 0xFF203040u},
            {.kind = UMBER_TURN, .x = 0, .y = 0, .w = 0, .h = 0, .ref = 1u, .p = {17.0f}},
            {.kind = UMBER_LENS, .x = 134.0f, .y = 95.0f, .w = 100.0f, .h = 60.0f, .ref = 0u},
        };
        umber_frame f17 = {.commands = c17, .count = 3u, .lenses = &l17, .lens_count = 1u};
        verify_frame_parity(&f17, UMBER_GLASS_FULL, 132u, 400u, 400, 400);
        verify_frame_parity(&f17, UMBER_GLASS_FULL, 131u, 400u, 400, 400);
    }
    printf("test_lens_plan parity OK\n");
#else
    printf("test_lens_plan standalone OK\n");
#endif
    return 0;
}
