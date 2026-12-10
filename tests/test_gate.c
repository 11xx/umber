/* Tests for libumber_gate: material quality gate, lens backdrop charge, and GPU budget governor.
 * Usage: test_gate [VULKAN_DRIVER_SO] */
#include "gate.h"
#include "material_ref.h"
#include "umber.h"
#include "umber_vulkan.h"

#include <assert.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t clamp_u8(double v) {
    double c = fmin(255.0, fmax(0.0, v));
    return (uint8_t)lround(c);
}

static double ign_noise(int x, int y) {
    double d = (double)x * 0.06711056 + (double)y * 0.00583715;
    double f = d - floor(d);
    double v = 52.9829189 * f;
    return v - floor(v);
}

static void quantize_ref(const double *ref_rgb, const umber_gate_layout *l, bool dither, double bias, uint8_t *out) {
    for (int y = 0; y < l->h; y++) {
        for (int x = 0; x < l->w; x++) {
            size_t i = (size_t)y * (size_t)l->w + (size_t)x;
            double n = dither ? (ign_noise(l->x + x, l->y + y) - 0.5) : 0.0;
            for (int c = 0; c < 3; c++) {
                out[4u * i + (size_t)c] = clamp_u8(ref_rgb[3u * i + (size_t)c] + n + bias);
            }
            out[4u * i + 3u] = 255u;
        }
    }
}

static void test_gate_layout_and_metrics(void) {
    umber_gate_layout def_l = umber_gate_layout_for(NULL, 0.0f, 0.0f, 0.0f);
    assert(def_l.w == 96 && def_l.h == 48 && def_l.x == 16 && def_l.y == 16);
    assert(def_l.width == 128 && def_l.height == 80);

    umber_ref_material mat = umber_ref_default_material();
    mat.transmission = 1.0f;
    mat.frost = 6.0f;
    mat.refraction = -4.0f;
    mat.rim_band = 8.0f;
    mat.rim_scatter = 1.0f;
    mat.tint[0] = 0.9f;
    mat.tint[1] = 0.95f;
    mat.tint[2] = 1.0f;
    mat.tint[3] = 0.15f;
    mat.studio_gain = 0.0f;

    umber_gate_layout l = umber_gate_layout_for(&mat, 0.0f, 0.0f, 0.0f);
    assert(l.w == 96 && l.h == 48 && l.x >= 46 && l.width == l.w + 2 * l.x && l.height == l.h + 2 * l.y);

    umber_gate_layout folded = umber_gate_layout_for(&mat, 0.0f, 8.0f, 32.0f);
    assert(folded.w == 96 && folded.h == 72);

    size_t canvas_bytes = (size_t)l.width * (size_t)l.height * 4u;
    size_t surf_px = (size_t)l.w * (size_t)l.h;
    uint8_t *bg = malloc(canvas_bytes);
    uint8_t *bg1 = malloc(canvas_bytes);
    uint8_t *drawn = malloc(surf_px * 4u * UMBER_GATE_SHIMMER_FRAMES);
    double *ref = malloc(surf_px * 3u * UMBER_GATE_SHIMMER_FRAMES * sizeof *ref);
    assert(bg && bg1 && drawn && ref);

    /* Banding backdrop monotonicity and reference check. */
    umber_gate_backdrop(UMBER_GATE_TEST_BANDING, 0, &l, bg);
    assert(bg[3] == 255u);
    assert(bg[4u * (size_t)(l.width - 1) + 0u] > bg[0u]);
    assert(bg[4u * (size_t)(l.width - 1) + 2u] < bg[2u]);
    assert(bg[4u * (size_t)(l.height - 1) * (size_t)l.width + 1u] > bg[1u]);

    umber_ref_studio studio = umber_ref_default_studio();
    assert(umber_gate_reference(bg, &l, &mat, &studio, 0.0f, ref));
    quantize_ref(ref, &l, true, 0.0, drawn);
    double b_good = umber_gate_banding(drawn, ref, &l);
    assert(b_good <= UMBER_GATE_BANDING_MAX);

    quantize_ref(ref, &l, false, 0.45, drawn);
    double b_bad = umber_gate_banding(drawn, ref, &l);
    assert(b_bad > UMBER_GATE_BANDING_MAX);

    /* Blockiness backdrop checkerboard and metric check. */
    umber_gate_backdrop(UMBER_GATE_TEST_BLOCKINESS, 0, &l, bg);
    assert(bg[0] == 24u && bg[4u * 24u] == 232u);
    assert(umber_gate_reference(bg, &l, &mat, &studio, 0.0f, ref));
    quantize_ref(ref, &l, true, 0.0, drawn);
    double k_good = umber_gate_blockiness(drawn, ref, &l);
    assert(k_good <= UMBER_GATE_BLOCKINESS_MAX);

    quantize_ref(ref, &l, false, 2.0, drawn);
    double k_bad = umber_gate_blockiness(drawn, ref, &l);
    assert(k_bad > UMBER_GATE_BLOCKINESS_MAX);

    /* Shimmer moving chirp across 8 frames. */
    umber_gate_backdrop(UMBER_GATE_TEST_SHIMMER, 0, &l, bg);
    umber_gate_backdrop(UMBER_GATE_TEST_SHIMMER, 1, &l, bg1);
    assert(memcmp(bg, bg1, canvas_bytes) != 0);
    for (int f = 0; f < UMBER_GATE_SHIMMER_FRAMES; f++) {
        umber_gate_backdrop(UMBER_GATE_TEST_SHIMMER, f, &l, bg);
        double *rf = ref + 3u * surf_px * (size_t)f;
        uint8_t *df = drawn + 4u * surf_px * (size_t)f;
        assert(umber_gate_reference(bg, &l, &mat, &studio, 0.0f, rf));
        quantize_ref(rf, &l, true, 0.0, df);
    }
    double s_good = umber_gate_shimmer(drawn, ref, &l, UMBER_GATE_SHIMMER_FRAMES);
    assert(s_good <= UMBER_GATE_SHIMMER_MAX);

    for (int f = 0; f < UMBER_GATE_SHIMMER_FRAMES; f++) {
        double *rf = ref + 3u * surf_px * (size_t)f;
        uint8_t *df = drawn + 4u * surf_px * (size_t)f;
        quantize_ref(rf, &l, false, (f & 1) != 0 ? 1.5 : -1.5, df);
    }
    double s_bad = umber_gate_shimmer(drawn, ref, &l, UMBER_GATE_SHIMMER_FRAMES);
    assert(s_bad > UMBER_GATE_SHIMMER_MAX);

    umber_gate_result ok_res = umber_gate_judge(b_good, k_good, s_good);
    assert(ok_res.banding_ok && ok_res.blockiness_ok && ok_res.shimmer_ok && ok_res.pass);
    umber_gate_result fail_res = umber_gate_judge(b_bad, k_good, s_good);
    assert(!fail_res.banding_ok && fail_res.blockiness_ok && fail_res.shimmer_ok && !fail_res.pass);
    umber_gate_result nan_res = umber_gate_judge(NAN, 0.0, 0.0);
    assert(!nan_res.banding_ok && !nan_res.pass);

    assert(!umber_gate_reference(NULL, &l, &mat, &studio, 0.0f, ref));
    assert(umber_gate_banding(NULL, ref, &l) > UMBER_GATE_BANDING_MAX);
    assert(umber_gate_blockiness(NULL, ref, &l) > UMBER_GATE_BLOCKINESS_MAX);
    assert(umber_gate_shimmer(NULL, ref, &l, UMBER_GATE_SHIMMER_FRAMES) > UMBER_GATE_SHIMMER_MAX);

    free(ref);
    free(drawn);
    free(bg1);
    free(bg);
}

static void test_lens_charge_estimator(void) {
    umber_gate_lens_summary s = {.candidate_count = 99u};
    assert(!umber_gate_lens_charge_frame(NULL, 800, 600, UMBER_GLASS_FULL, 0u, 0u, &s));
    assert(s.candidate_count == 99u);
    assert(!umber_gate_lens_charge_frame(&(umber_frame){0}, -1, 600, UMBER_GLASS_FULL, 0u, 0u, &s));
    assert(!umber_gate_lens_charge_frame(&(umber_frame){0}, 800, 600, 99, 0u, 0u, &s));

    umber_frame empty = {0};
    assert(umber_gate_lens_charge_frame(&empty, 800, 600, UMBER_GLASS_FULL, 0u, 0u, &s));
    assert(s.candidate_count == 0u && s.admitted_count == 0u && s.dropped_count == 0u);
    assert(s.total_bytes == 0u && s.admitted_bytes == 0u && !s.over_count && !s.over_budget);

    /* Mixed frame: 1 UMBER_LENS, 1 transmissive UMBER_MATERIAL, 1 opaque UMBER_MATERIAL, 1 unseen. */
    umber_lens lens = {.deviation = 8.0f, .reach = 4.0f, .band = 6.0f, .opacity = 1.0f, .backdrop = 1u};
    umber_material mats[2] = {umber_default_material(), umber_default_material()};
    mats[0].transmission = 1.0f;
    mats[0].frost = 8.0f;
    mats[0].refraction = -4.0f;
    mats[0].rim_band = 6.0f;
    mats[0].rim_softness = 2.0f;
    mats[1].transmission = 0.0f;
    umber_material_placement pls[3] = {
        umber_default_placement(0u),
        umber_default_placement(1u),
        umber_default_placement(0u),
    };
    pls[0].backdrop = 1u;
    pls[1].backdrop = 1u;
    pls[2].backdrop = 1u;
    pls[2].opacity = 0.0f;
    umber_command cmds[5] = {
        {.kind = UMBER_FILL, .x = 0.0f, .y = 0.0f, .w = 400.0f, .h = 300.0f, .colour = 0xFF334455u},
        {.kind = UMBER_LENS, .x = 20.0f, .y = 20.0f, .w = 100.0f, .h = 60.0f, .ref = 0u},
        {.kind = UMBER_MATERIAL, .x = 140.0f, .y = 20.0f, .w = 100.0f, .h = 60.0f, .ref = 0u},
        {.kind = UMBER_MATERIAL, .x = 260.0f, .y = 20.0f, .w = 80.0f, .h = 60.0f, .ref = 1u},
        {.kind = UMBER_MATERIAL, .x = 20.0f, .y = 100.0f, .w = 80.0f, .h = 60.0f, .ref = 2u},
    };
    umber_frame fr = {
        .commands = cmds,
        .count = 5u,
        .lenses = &lens,
        .lens_count = 1u,
        .materials = mats,
        .material_count = 2u,
        .placements = pls,
        .placement_count = 3u,
    };
    umber_gate_lens_summary s_full = {0};
    umber_gate_lens_summary s_red = {0};
    umber_gate_lens_summary s_fb = {0};
    assert(umber_gate_lens_charge_frame(&fr, 400, 300, UMBER_GLASS_FULL, 0u, 0u, &s_full));
    assert(umber_gate_lens_charge_frame(&fr, 400, 300, UMBER_GLASS_REDUCED, 0u, 0u, &s_red));
    assert(umber_gate_lens_charge_frame(&fr, 400, 300, UMBER_GLASS_FALLBACK, 0u, 0u, &s_fb));
    assert(s_full.candidate_count == 2u && s_full.admitted_count == 2u && s_full.dropped_count == 0u);
    assert(s_full.total_bytes > 0u && s_full.admitted_bytes == s_full.total_bytes);
    assert(!s_full.over_count && !s_full.over_budget);
    assert(s_red.candidate_count == 2u && s_red.admitted_count == 2u && s_red.total_bytes <= s_full.total_bytes);
    assert(s_fb.candidate_count == 2u && s_fb.admitted_count == 0u && s_fb.total_bytes == 0u);

    /* Render-side limit drops oversized lenses. */
    umber_gate_lens_summary s_lim = {0};
    assert(umber_gate_lens_charge_frame(&fr, 400, 300, UMBER_GLASS_FULL, 32u, 32u, &s_lim));
    assert(s_lim.candidate_count == 2u && s_lim.admitted_count == 0u && s_lim.dropped_count == 2u);
    assert(s_lim.over_budget);

    /* 70-lens count cap test (64 admitted, 6 dropped). */
    umber_command many_cmds[71];
    memset(many_cmds, 0, sizeof many_cmds);
    many_cmds[0] = cmds[0];
    for (uint32_t i = 0u; i < 70u; i++) {
        many_cmds[i + 1u] = (umber_command){
            .kind = UMBER_LENS,
            .x = 10.0f,
            .y = 10.0f,
            .w = 32.0f,
            .h = 32.0f,
            .ref = 0u,
        };
    }
    umber_frame many_fr = {.commands = many_cmds, .count = 71u, .lenses = &lens, .lens_count = 1u};
    umber_gate_lens_summary s_many = {0};
    assert(umber_gate_lens_charge_frame(&many_fr, 400, 300, UMBER_GLASS_FULL, 0u, 0u, &s_many));
    assert(s_many.candidate_count == 70u && s_many.admitted_count == 64u && s_many.dropped_count == 6u);
    assert(s_many.over_count && !s_many.over_budget);

    /* 128 MiB budget exhaustion test with large 1x-factor lenses. */
    umber_lens huge_lens = {.deviation = 2.0f, .opacity = 1.0f, .backdrop = 1u};
    umber_command big_cmds[4] = {
        cmds[0],
        {.kind = UMBER_LENS, .x = 0.0f, .y = 0.0f, .w = 2400.0f, .h = 2400.0f, .ref = 0u},
        {.kind = UMBER_LENS, .x = 0.0f, .y = 0.0f, .w = 2400.0f, .h = 2400.0f, .ref = 0u},
        {.kind = UMBER_LENS, .x = 0.0f, .y = 0.0f, .w = 2400.0f, .h = 2400.0f, .ref = 0u},
    };
    umber_frame big_fr = {.commands = big_cmds, .count = 4u, .lenses = &huge_lens, .lens_count = 1u};
    umber_gate_lens_summary s_big = {0};
    assert(umber_gate_lens_charge_frame(&big_fr, 2400, 2400, UMBER_GLASS_FULL, 0u, 0u, &s_big));
    assert(s_big.candidate_count == 3u && s_big.admitted_count == 1u && s_big.dropped_count == 2u);
    assert(!s_big.over_count && s_big.over_budget && s_big.admitted_bytes <= UMBER_GATE_LENS_BUDGET_BYTES);
}

static void test_gpu_governor(void) {
    umber_gate_governor_config def = umber_gate_governor_default_config();
    assert(def.budget_ns == 1000000u && def.demote_ns == 850000u && def.promote_ns == 550000u);
    assert(def.demote_frames == 3u && def.promote_frames == 60u);

    umber_gate_governor gov;
    umber_gate_governor_init(&gov, NULL);
    assert(gov.mode == UMBER_GLASS_FULL);

    /* Untimed frames and zero-lens frames do not demote FULL. */
    assert(umber_gate_governor_observe(&gov, 0u, 4u) == UMBER_GLASS_FULL);
    for (int i = 0; i < 10; i++) {
        assert(umber_gate_governor_observe(&gov, 2000000u, 0u) == UMBER_GLASS_FULL);
    }

    /* Two over-threshold frames followed by one deadband frame reset streak without demotion. */
    assert(umber_gate_governor_observe(&gov, 900000u, 2u) == UMBER_GLASS_FULL);
    assert(umber_gate_governor_observe(&gov, 950000u, 2u) == UMBER_GLASS_FULL);
    assert(umber_gate_governor_observe(&gov, 700000u, 2u) == UMBER_GLASS_FULL);
    assert(gov.over_streak == 0u);

    /* Three consecutive frames >= 850 us demote FULL -> REDUCED. */
    assert(umber_gate_governor_observe(&gov, 850000u, 2u) == UMBER_GLASS_FULL);
    assert(umber_gate_governor_observe(&gov, 920000u, 2u) == UMBER_GLASS_FULL);
    assert(umber_gate_governor_observe(&gov, 1050000u, 2u) == UMBER_GLASS_REDUCED);

    /* Deadband holds REDUCED without oscillation. */
    for (int i = 0; i < 80; i++) {
        assert(umber_gate_governor_observe(&gov, 700000u, 2u) == UMBER_GLASS_REDUCED);
    }

    /* Three consecutive frames >= 850 us demote REDUCED -> FALLBACK. */
    assert(umber_gate_governor_observe(&gov, 900000u, 2u) == UMBER_GLASS_REDUCED);
    assert(umber_gate_governor_observe(&gov, 900000u, 2u) == UMBER_GLASS_REDUCED);
    assert(umber_gate_governor_observe(&gov, 900000u, 2u) == UMBER_GLASS_FALLBACK);

    /* Recovery from FALLBACK works even with lens_count == 0 after 60 frames <= 550 us. */
    for (int i = 0; i < 59; i++) {
        assert(umber_gate_governor_observe(&gov, 400000u, 0u) == UMBER_GLASS_FALLBACK);
    }
    assert(umber_gate_governor_observe(&gov, 400000u, 0u) == UMBER_GLASS_REDUCED);

    /* Recovery REDUCED -> FULL requires 60 consecutive frames <= 550 us with active lenses. */
    for (int i = 0; i < 59; i++) {
        assert(umber_gate_governor_observe(&gov, 500000u, 2u) == UMBER_GLASS_REDUCED);
    }
    assert(umber_gate_governor_observe(&gov, 550000u, 2u) == UMBER_GLASS_FULL);
    assert(gov.transitions == 4u);

    /* Immediate re-demotion after promotion triggers exponential promotion backoff to prevent oscillation. */
    assert(umber_gate_governor_observe(&gov, 900000u, 2u) == UMBER_GLASS_FULL);
    assert(umber_gate_governor_observe(&gov, 900000u, 2u) == UMBER_GLASS_FULL);
    assert(umber_gate_governor_observe(&gov, 900000u, 2u) == UMBER_GLASS_REDUCED);
    assert(gov.promote_backoff == 2u);
    for (int i = 0; i < 119; i++) {
        assert(umber_gate_governor_observe(&gov, 400000u, 2u) == UMBER_GLASS_REDUCED);
    }
    assert(umber_gate_governor_observe(&gov, 400000u, 2u) == UMBER_GLASS_FULL);
    /* Holding stably past promote_frames resets backoff back to 1x. */
    for (int i = 0; i < 61; i++) {
        assert(umber_gate_governor_observe(&gov, 600000u, 2u) == UMBER_GLASS_FULL);
    }
    assert(gov.promote_backoff == 1u);
}

static void test_vulkan_verify_material_and_charge_parity(void) {
    char why[256] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .cpu = true,
        .cpu_lenses = true,
        .validation = true,
    };
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *core = umber_open(b, NULL, 0, why, sizeof why);
    assert(core != NULL);
    umber_target *bg_target = umber_background_target(b, 64, 64, why, sizeof why);
    assert(bg_target != NULL);

    umber_material glass = umber_default_material();
    glass.transmission = 1.0f;
    glass.frost = 6.0f;
    glass.refraction = -4.0f;
    glass.rim_band = 8.0f;
    glass.rim_scatter = 1.0f;
    glass.tint[0] = 0.9f;
    glass.tint[1] = 0.95f;
    glass.tint[2] = 1.0f;
    glass.tint[3] = 0.15f;
    glass.studio_gain = 0.0f;
    glass.elevation = 0.0f;

    umber_studio studio = umber_default_studio();
    umber_gate_result res = {0};
    assert(umber_gate_verify_material(core, bg_target, &glass, &studio, 0.0f, &res));
    assert(res.banding_ok && res.blockiness_ok && res.shimmer_ok && res.pass);

    /* Rounded glass with elevation shadow and specular rim light also passes quality gate. */
    umber_material rich_glass = glass;
    rich_glass.elevation = 4.0f;
    rich_glass.rim_light_width = 1.5f;
    rich_glass.rim_light_colour[0] = 1.0f;
    rich_glass.rim_light_colour[1] = 1.0f;
    rich_glass.rim_light_colour[2] = 1.0f;
    rich_glass.rim_light_colour[3] = 0.35f;
    umber_gate_result rich_res = {0};
    assert(umber_gate_verify_material(core, bg_target, &rich_glass, &studio, 10.0f, &rich_res));
    assert(rich_res.banding_ok && rich_res.blockiness_ok && rich_res.shimmer_ok && rich_res.pass);

    /* Deliberate undithered fault must fail banding gate; coarse fault must fail gate. */
    umber_faults(core, UMBER_FAULT_UNDITHERED);
    umber_gate_result fault_res = {0};
    assert(umber_gate_verify_material(core, bg_target, &glass, &studio, 0.0f, &fault_res));
    assert(!fault_res.banding_ok && !fault_res.pass);
    umber_faults(core, UMBER_FAULT_COARSE);
    umber_gate_result coarse_res = {0};
    assert(umber_gate_verify_material(core, bg_target, &glass, &studio, 0.0f, &coarse_res));
    assert(!coarse_res.pass);
    umber_faults(core, 0u);
    assert(!umber_has_image(core, (uint32_t)UMBER_MAX_IMAGES));

    /* Parity between umber_gate_lens_charge_frame and real Vulkan umber_draw lens admission. */
    umber_lens lens = {.deviation = 4.0f, .reach = 2.0f, .band = 4.0f, .opacity = 1.0f, .backdrop = 1u};
    umber_command cmds[69];
    memset(cmds, 0, sizeof cmds);
    cmds[0] =
        (umber_command){.kind = UMBER_FILL, .x = 0.0f, .y = 0.0f, .w = 256.0f, .h = 256.0f, .colour = 0xFF223344u};
    for (uint32_t i = 0u; i < 68u; i++) {
        cmds[i + 1u] = (umber_command){
            .kind = UMBER_LENS,
            .x = (float)((i % 8u) * 28u),
            .y = (float)((i / 8u) * 24u),
            .w = 24.0f,
            .h = 20.0f,
            .ref = 0u,
        };
    }
    umber_frame fr = {.commands = cmds, .count = 69u, .lenses = &lens, .lens_count = 1u, .clear = 0xFF000000u};
    umber_gate_lens_summary est = {0};
    assert(umber_gate_lens_charge_frame(&fr, 256, 256, UMBER_GLASS_FULL, 0u, 0u, &est));
    assert(umber_target_resize(bg_target, 256, 256));
    umber_record *rec = calloc(1u, sizeof *rec);
    assert(rec != NULL);
    umber_recording(core, UMBER_RECORD_LENSES);
    assert(umber_draw(core, bg_target, &fr, rec) && umber_finish(core, rec));
    assert(est.admitted_count == rec->lenses && est.dropped_count == rec->lens_fallbacks);
    umber_forget_record(core, rec);
    free(rec);

    uint32_t vk_err = 0u;
    uint32_t vk_warn = 0u;
    umber_vulkan_validation(b, &vk_err, &vk_warn);
    assert(vk_err == 0u && vk_warn == 0u);

    umber_target_close(bg_target);
    umber_close(core);
    umber_backend_close(b);
}

int main(int argc, char **argv) {
    if (argc > 1 && argv[1][0] != '\0') {
        void *icd = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
        assert(icd != NULL && dlclose(icd) == 0);
    }
    test_gate_layout_and_metrics();
    test_lens_charge_estimator();
    test_gpu_governor();
    if (argc > 1 && argv[1][0] != '\0') {
        test_vulkan_verify_material_and_charge_parity();
    }
    printf("test_gate OK\n");
    return 0;
}
