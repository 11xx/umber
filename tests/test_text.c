/* Standalone core and text tests (linked against sanitized libumber.a).
 * Usage: test_text REGULAR.ttf BOLD.ttf FALLBACK.ttf */
#define _POSIX_C_SOURCE 199309L
#include "backend.h"
#include "umber.h"

#include <assert.h>
#include <hb.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static unsigned fail_hb_check;
static bool fail_hb_shape;
static bool collide_run_keys;
static uint32_t unicode_script_calls;

hb_script_t __real_hb_unicode_script(hb_unicode_funcs_t *ufuncs, hb_codepoint_t unicode);
hb_script_t __wrap_hb_unicode_script(hb_unicode_funcs_t *ufuncs, hb_codepoint_t unicode) {
    unicode_script_calls++;
    return __real_hb_unicode_script(ufuncs, unicode);
}

uint64_t umber_test_run_hash(uint64_t hash);
uint64_t umber_test_run_hash(uint64_t hash) {
    return collide_run_keys ? 1 : hash;
}

hb_bool_t __real_hb_buffer_allocation_successful(hb_buffer_t *buffer);
hb_bool_t __wrap_hb_buffer_allocation_successful(hb_buffer_t *buffer) {
    if (fail_hb_check != 0 && --fail_hb_check == 0) {
        return false;
    }
    return __real_hb_buffer_allocation_successful(buffer);
}

hb_bool_t __real_hb_shape_full(hb_font_t *font, hb_buffer_t *buffer, const hb_feature_t *features,
                             unsigned count, const char *const *shapers);
hb_bool_t __wrap_hb_shape_full(hb_font_t *font, hb_buffer_t *buffer, const hb_feature_t *features,
                             unsigned count, const char *const *shapers) {
    hb_bool_t shaped = __real_hb_shape_full(font, buffer, features, count, shapers);
    if (fail_hb_shape) {
        fail_hb_shape = false;
        assert(shaped && __real_hb_buffer_allocation_successful(buffer));
        return false;
    }
    return shaped;
}

typedef struct mock_backend {
    umber_backend base;
    uint32_t last_instances;
    uint32_t last_ops;
    uint32_t last_takes;
    float first_quad[4];
    float first_uv[4];
    uint32_t first_flags;
} mock_backend;

static int mock_image(umber_backend *b, uint32_t slot, int w, int h, const uint8_t *rgba) { return 1; }
static void mock_drop(umber_backend *b, uint32_t slot) {}
static umber_target *mock_offscreen(umber_backend *b, int w, int h, int bg, char *why, size_t n) {
    umber_target *t = calloc(1, sizeof *t);
    t->backend = b;
    t->background = bg;
    return t;
}
static int mock_resize(umber_target *t, int w, int h) { return 1; }
static void mock_size(const umber_target *t, int *w, int *h) {
    *w = 256;
    *h = 256;
}
static void mock_capture(umber_target *t) {}
static int mock_captured(const umber_target *t, int *w, int *h) { return 0; }
static int mock_read(umber_target *t, uint8_t *rgba, size_t cap) { return 0; }
static int mock_done(umber_target *t) { return 0; }
static void mock_close_target(umber_target *t) { free(t); }
static int mock_frame(umber_backend *b, umber_target *t, const umber_plan *plan, umber_record *rec) {
    mock_backend *m = (mock_backend *)b;
    m->last_instances = plan->instance_count;
    if (plan->instance_count > 0) {
        memcpy(m->first_quad, plan->instances[0].quad, sizeof m->first_quad);
        memcpy(m->first_uv, plan->instances[0].p1, sizeof m->first_uv);
        m->first_flags = plan->instances[0].meta[3];
    }
    rec->glyph_bytes = (uint64_t)plan->atlas_dirty[2] * (uint64_t)plan->atlas_dirty[3];
    m->last_ops = plan->op_count;
    m->last_takes = 0;
    for (uint32_t i = 0; i < plan->op_count; i++) {
        if (plan->ops[i].kind == UMBER_OP_TAKE) {
            m->last_takes++;
        }
    }
    return UMBER_FRAME_DRAWN;
}
static int mock_apart(umber_backend *b) { return 0; }
static int mock_lost(umber_backend *b) { return 0; }
static int mock_ready(umber_target *t) { return 1; }
static int mock_finish(umber_backend *b, umber_record *rec) { return 1; }
static uint64_t mock_memory(umber_backend *b) { return 0; }
static const char *mock_error(umber_backend *b) { return ""; }
static void mock_destroy(umber_backend *b) {}

static const umber_backend_ops MOCK_OPS = {
    .image = mock_image,
    .drop_image = mock_drop,
    .offscreen = mock_offscreen,
    .resize = mock_resize,
    .size = mock_size,
    .capture = mock_capture,
    .captured = mock_captured,
    .read = mock_read,
    .done = mock_done,
    .close_target = mock_close_target,
    .frame = mock_frame,
    .apart = mock_apart,
    .lost = mock_lost,
    .ready = mock_ready,
    .finish = mock_finish,
    .memory = mock_memory,
    .error = mock_error,
    .destroy = mock_destroy,
};

static void test_face_limit_and_measure(const char *regular, const char *bold, const char *fallback) {
    char why[256] = "";
    umber_face too_many[UMBER_MAX_FACES + 1];
    for (int i = 0; i <= UMBER_MAX_FACES; i++) {
        too_many[i] = (umber_face){.path = regular, .family = 0, .weight = 400};
    }
    assert(umber_open(NULL, too_many, UMBER_MAX_FACES + 1, why, sizeof why) == NULL);
    assert(strstr(why, "at most") != NULL);

    umber_face faces[] = {
        {.path = regular, .family = 0, .weight = 400, .group = 0},
        {.path = fallback, .family = 1, .weight = 400, .group = 0},
        {.path = bold, .family = 2, .weight = 700, .group = 1},
    };
    umber *g = umber_open(NULL, faces, 3, why, sizeof why);
    assert(g != NULL);

    const char *sample = "hello world from umber";
    uint32_t breaks[16];
    umber_extent single = umber_measure(g, sample, (uint32_t)strlen(sample), 16.0f, 400, 0, 0.0f, breaks, 16);
    assert(single.lines == 1 && single.breaks == 0 && single.width > 50.0f && single.line > 10.0f);

    umber_extent wrapped = umber_measure(g, sample, (uint32_t)strlen(sample), 16.0f, 400, 0, 70.0f, breaks, 16);
    assert(wrapped.lines >= 2 && wrapped.breaks == wrapped.lines - 1);

    /* Synthetic bold on family 0 (regular-only) widens glyphs vs regular weight. */
    umber_extent synth_bold = umber_measure(g, sample, (uint32_t)strlen(sample), 20.0f, 700, 0, 0.0f, NULL, 0);
    umber_extent reg20 = umber_measure(g, sample, (uint32_t)strlen(sample), 20.0f, 400, 0, 0.0f, NULL, 0);
    assert(synth_bold.width > reg20.width);

    /* Hot-swap failure leaves existing faces intact. */
    umber_face bad = {.path = "/nonexistent/umber-missing-font.ttf"};
    assert(umber_faces(g, &bad, 1) == 0);
    assert(umber_error(g)[0] != '\0');
    umber_extent still_ok = umber_measure(g, sample, (uint32_t)strlen(sample), 16.0f, 400, 0, 0.0f, NULL, 0);
    assert(still_ok.width == single.width);

    /* Measurements can keep opening faces after the sized cache fills. */
    for (int px = 8; px < 280; px++) {
        umber_extent e = umber_measure(g, "A", 1, (float)px, 400, 0, 0.0f, NULL, 0);
        assert(e.width > 0.0f);
    }

    umber_close(g);
}

static umber_extent measure_line(umber *g, const char *text) {
    return umber_measure(g, text, (uint32_t)strlen(text), 19.5f, 700, 1, 0, NULL, 0);
}

static void expect_fit(umber *g, const char *text, float width, umber_ellipsize_mode mode, const char *expected) {
    char out[64];
    size_t capacity = strlen(expected) + 1;
    assert(capacity < sizeof out);
    memset(out, '!', sizeof out);
    umber_extent extent;
    assert(umber_ellipsize(g, text, (uint32_t)strlen(text), 19.5f, 700, 1, width, mode, out, sizeof out, &extent));
    assert(strcmp(out, expected) == 0 && out[capacity] == '!');
    umber_extent measured = measure_line(g, out);
    assert(extent.width == measured.width && extent.width <= width);
    assert(extent.line == measured.line && extent.lines == 1 && extent.breaks == 0);
}

static void test_ellipsize(const char *regular, const char *fallback) {
    char why[256] = "";
    umber_face faces[] = {
        {.path = regular, .family = 1, .weight = 400},
        {.path = fallback, .family = 2, .weight = 400},
    };
    umber *g = umber_open(NULL, faces, 2, why, sizeof why);
    assert(g != NULL);

    const struct {
        const char *text;
        const char *end;
        const char *start;
    } cases[] = {
        {"abcdef", "abc…", "…def"},   {"éabcdñ", "éa…", "…dñ"},
        {"字abcd界", "字a…", "…d界"}, {"🙂abcd😎", "🙂a…", "…d😎"},
        {"éabcdefñ", "é…", "…ñ"},     {"👩🏽‍💻abcdef🇵🇱", "👩🏽‍💻…", "…🇵🇱"},
    };
    const umber_ellipsize_mode modes[] = {UMBER_ELLIPSIZE_START, UMBER_ELLIPSIZE_END};
    float ellipsis = measure_line(g, "…").width;
    for (size_t m = 0; m < sizeof modes / sizeof *modes; m++) {
        umber_ellipsize_mode mode = modes[m];
        expect_fit(g, "", 0, mode, "");
        expect_fit(g, "abcdef", ellipsis - 0.5f, mode, "");
        expect_fit(g, "abcdef", ellipsis, mode, "…");
        expect_fit(g, "a👩🏽‍💻b", measure_line(g, "a…👩").width, mode,
                   mode == UMBER_ELLIPSIZE_END ? "a…" : "…b");
        expect_fit(g, "ab🇵🇱cd", measure_line(g, "ab🇵…").width, mode, mode == UMBER_ELLIPSIZE_END ? "ab…" : "…cd");
        for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
            const char *text = cases[i].text;
            const char *truncated = mode == UMBER_ELLIPSIZE_END ? cases[i].end : cases[i].start;
            expect_fit(g, text, measure_line(g, text).width, mode, text);
            expect_fit(g, text, measure_line(g, truncated).width, mode, truncated);
        }

        char out[8] = "untouch";
        umber_extent extent = {17, 42, 5, 4};
        assert(!umber_ellipsize(g, "abcdef", 6, 19.5f, 700, 1, ellipsis, mode, out, 3, &extent));
        assert(!umber_ellipsize(g, "abcdef", 6, 19.5f, 700, 1, 200, mode, out, 6, &extent));
        assert(!umber_ellipsize(g, "", 0, 19.5f, 700, 1, 0, mode, out, 0, &extent));
        assert(!umber_ellipsize(g, "a\nb", 3, 19.5f, 700, 1, 200, mode, out, sizeof out, &extent));
        assert(!umber_ellipsize(g, "a\0b", 3, 19.5f, 700, 1, 200, mode, out, sizeof out, &extent));
        assert(strcmp(out, "untouch") == 0);
        assert(extent.width == 17 && extent.line == 42 && extent.lines == 5 && extent.breaks == 4);

        const char span[] = {'a', 'b', 'c'};
        assert(umber_ellipsize(g, span, sizeof span, 19.5f, 700, 1, 200, mode, out, 4, NULL));
        assert(strcmp(out, "abc") == 0);
        assert(umber_ellipsize(g, "abcdef", 6, 19.5f, 700, 1, ellipsis, mode, out, 4, NULL));
        assert(strcmp(out, "…") == 0);
        assert(umber_ellipsize(g, NULL, 0, 19.5f, 700, 1, 0, mode, out, 1, &extent));
        assert(out[0] == '\0' && extent.width == 0 && extent.lines == 1);
        char long_line[512];
        memset(long_line, 'a', sizeof long_line);
        const char *expected = mode == UMBER_ELLIPSIZE_END ? "aaa…" : "…aaa";
        assert(umber_ellipsize(g, long_line, sizeof long_line, 19.5f, 700, 1, measure_line(g, expected).width, mode,
                               long_line, sizeof long_line, NULL));
        assert(strcmp(long_line, expected) == 0);
    }
    umber_close(g);
}

static void expect_fit_failure(umber *g, const char *text, uint32_t length, float size, float width) {
    char out[1024] = "untouched";
    const char expected[sizeof out] = "untouched";
    umber_extent extent = {17, 42, 5, 4};
    assert(!umber_ellipsize(g, text, length, size, 400, 0, width, UMBER_ELLIPSIZE_END, out, sizeof out, &extent));
    assert(memcmp(out, expected, sizeof out) == 0);
    assert(extent.width == 17 && extent.line == 42 && extent.lines == 5 && extent.breaks == 4);
}

static void test_ellipsize_shaping_failures(const char *regular) {
    const umber_face face = {.path = regular};
    char input[512];
    memset(input, 'a', sizeof input);
    /* Whole line, ellipsis and first binary-search candidate each shape a new run. */
    for (unsigned step = 1; step <= 3; step++) {
        char why[256] = "";
        umber *g = umber_open(NULL, &face, 1, why, sizeof why);
        assert(g != NULL);
        fail_hb_check = step;
        const char *text = step == 1 ? "aa" : input;
        uint32_t length = step == 1 ? 2 : sizeof input;
        expect_fit_failure(g, text, length, 20, 40);
        assert(fail_hb_check == 0 && strstr(umber_error(g), "shaping a run: no memory") != NULL);
        expect_fit_failure(g, text, length, 20, 40);
        expect_fit_failure(g, "", 0, 20, 40);
        assert(umber_measure(g, "x", 1, 20, 400, 0, 0, NULL, 0).lines == 0);
        umber_close(g);
    }
    char why[256] = "";
    umber *g = umber_open(NULL, &face, 1, why, sizeof why);
    assert(g != NULL);
    fail_hb_shape = true;
    expect_fit_failure(g, "aa", 2, 20, 40);
    assert(!fail_hb_shape && strstr(umber_error(g), "HarfBuzz could not shape a run") != NULL);
    umber_close(g);
}

static void test_text_numeric_domain(const char *regular, const char *bold) {
    char why[256] = "";
    const umber_face faces[] = {{.path = bold, .weight = 700}, {.path = regular, .weight = 400}};
    umber *g = umber_open(NULL, faces, 2, why, sizeof why);
    assert(g != NULL);
    const float bad_sizes[] = {NAN, INFINITY, -INFINITY, -1, 0, (float)((double)INT_MAX + 1)};
    for (size_t i = 0; i < sizeof bad_sizes / sizeof *bad_sizes; i++) {
        expect_fit_failure(g, "A", 1, bad_sizes[i], 40);
        assert(umber_measure(g, "A", 1, bad_sizes[i], 400, 0, 0, NULL, 0).lines == 0);
    }
    const float bad_widths[] = {NAN, INFINITY, -INFINITY, -1};
    for (size_t i = 0; i < sizeof bad_widths / sizeof *bad_widths; i++) {
        expect_fit_failure(g, "A", 1, 20, bad_widths[i]);
    }
    assert(umber_measure(g, "A", 1, 20, 400, 0, NAN, NULL, 0).lines == 0);
    assert(umber_measure(g, "A", 1, 20, 400, 0, INFINITY, NULL, 0).lines == 0);
    char out[2];
    umber_extent extent;
    assert(umber_ellipsize(g, "A", 1, 20, INT_MIN, 0, 40, UMBER_ELLIPSIZE_END, out, sizeof out, &extent));
    assert(strcmp(out, "A") == 0 && extent.width == umber_measure(g, "A", 1, 20, 400, 0, 0, NULL, 0).width);

    /* Individual glyphs fit, but their accumulated pen exceeds the pixel range. */
    const uint32_t length = 140000;
    char *long_line = malloc(length);
    assert(long_line != NULL);
    assert(umber_measure(g, "a", 1, 30000, 400, 0, 0, NULL, 0).width > (double)INT_MAX / length);
    memset(long_line, 'a', length);
    expect_fit_failure(g, long_line, length, 30000, 40);
    assert(strstr(umber_error(g), "text extent exceeds") != NULL);
    free(long_line);
    umber_close(g);
}

static void test_mock_lenses_and_clipped_glyph_pixels(const char *regular) {
    mock_backend mb = {.base = {.ops = &MOCK_OPS, .no_lenses = true}};
    char why[256] = "";
    umber_face face = {.path = regular, .family = 0, .weight = 400};
    umber *g = umber_open(&mb.base, &face, 1, why, sizeof why);
    assert(g != NULL);
    umber_target *t = umber_offscreen_target(&mb.base, 256, 256, why, sizeof why);
    assert(t != NULL);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_LENSES);

    umber_lens lens = {.deviation = 4.0f, .opacity = 1.0f, .backdrop = 0, .fallbacks = 1};
    int32_t clips[4] = {10, 10, 4, 20};
    const char *word = "MMMM";
    umber_command cmds[] = {
        {.kind = UMBER_LENS, .element = 10, .x = 0, .y = 0, .w = 40, .h = 40, .ref = 0},
        {.kind = UMBER_FILL, .element = 11, .x = 0, .y = 0, .w = 40, .h = 40, .colour = 0xffffffffu},
        {.kind = UMBER_TEXT, .element = 20, .clip = 1, .x = 10, .y = 10, .w = 100, .h = 20,
         .colour = 0xffffffffu, .p = {16.0f, 400.0f, 0.0f}, .ref = 0, .length = 4, .text = word},
    };
    umber_frame frame = {.commands = cmds, .count = 3, .clips = clips, .clip_count = 1, .lenses = &lens, .lens_count = 1};
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    assert(umber_draw(g, t, &frame, rec) == 1);
    assert(mb.last_takes == 0);
    assert(rec->lenses == 0 && rec->lens_fallbacks == 1);
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_NO_BACKDROPS);

    /* Clipped glyph pixels must not exceed clip area (4 * 20 = 80). */
    bool found_text = false;
    for (uint32_t i = 0; i < rec->element_count; i++) {
        if (rec->elements[i].element == 20) {
            found_text = true;
            assert(rec->elements[i].glyphs > 0);
            assert(rec->elements[i].pixels > 0 && rec->elements[i].pixels <= 4 * 20);
        }
    }
    assert(found_text);

    /* Fractional clipped glyph (< 1 px wide strip) must count outward-rounded pixels, not truncate to 0. */
    umber_command frac_cmd = {.kind = UMBER_TEXT, .element = 25, .x = 10.25f, .y = 10.0f, .w = 40, .h = 20,
                              .colour = 0xffffffffu, .p = {12.5f, 400.0f, 0.0f}, .ref = 0, .length = 1, .text = "M"};
    umber_frame frac_unclipped = {.commands = &frac_cmd, .count = 1};
    assert(umber_draw(g, t, &frac_unclipped, rec) == 1);
    float qx1 = mb.first_quad[2];
    float frac_tail = qx1 - floorf(qx1);
    if (frac_tail < 0.05f || frac_tail > 0.5f) {
        frac_cmd.x += 0.2f - frac_tail;
        assert(umber_draw(g, t, &frac_unclipped, rec) == 1);
        qx1 = mb.first_quad[2];
    }
    int32_t strip_clip[4] = {(int32_t)floorf(qx1), (int32_t)floorf(mb.first_quad[1]) + 1, 1, 4};
    frac_cmd.clip = 1;
    umber_frame frac_clipped = {.commands = &frac_cmd, .count = 1, .clips = strip_clip, .clip_count = 1};
    assert(umber_draw(g, t, &frac_clipped, rec) == 1);
    assert(mb.first_quad[2] - mb.first_quad[0] > 0.0f && mb.first_quad[2] - mb.first_quad[0] < 1.0f);
    assert(rec->element_count == 1 && rec->elements[0].element == 25);
    assert(rec->elements[0].pixels == 4);

    /* Evict atlas regions under pressure without clearing or uploading the whole atlas. */
    uint32_t evicted = 0;
    char big[64];
    for (int i = 0; i < 63; i++) {
        big[i] = (char)('!' + i);
    }
    big[63] = '\0';
    for (int px = 90; px <= 140; px += 2) {
        umber_command tc = {.kind = UMBER_TEXT, .element = 30, .x = 0, .y = 0, .w = 2000, .h = 200,
                            .colour = 0xffffffffu, .p = {(float)px, 400.0f, 0.0f}, .ref = 0, .length = 63, .text = big};
        umber_frame tf = {.commands = &tc, .count = 1};
        assert(umber_draw(g, t, &tf, rec) == 1);
        assert(rec->glyph_bytes < (uint64_t)UMBER_ATLAS_SIDE * UMBER_ATLAS_SIDE);
        evicted += rec->atlas_evictions;
    }
    assert(evicted > 0);

    free(rec);
    umber_target_close(t);
    umber_close(g);
}

static void test_atlas_pinned_region_retry(const char *regular) {
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face face = {.path = regular};
    umber *g = umber_open(&mb.base, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 256, 256, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    /* These glyphs need the large region, which fits two at a time. */
    umber_command c = {.kind = UMBER_TEXT, .w = 2000, .h = 1200, .colour = 0xffffffffu,
                       .text = "HM", .length = 2, .p = {800, 400}};
    umber_frame frame = {.commands = &c, .count = 1};
    assert(umber_draw(g, t, &frame, rec) && rec->glyphs_drawn == 2);
    c.text = "MA";
    assert(umber_draw(g, t, &frame, rec) && rec->glyphs_drawn == 2 && rec->atlas_evictions == 2);
    assert(rec->glyph_bytes < (uint64_t)UMBER_ATLAS_SIDE * UMBER_ATLAS_SIDE);
    c.text = "MAW";
    c.length = 3;
    assert(!umber_draw(g, t, &frame, rec));
    assert(strstr(umber_error(g), "do not fit the atlas regions") != NULL);
    c.length = 2;
    assert(umber_draw(g, t, &frame, rec) && rec->glyphs_drawn == 2);
    free(rec);
    umber_target_close(t);
    umber_close(g);
}

static void test_fractional_scale(const char *regular) {
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face face = {.path = regular};
    umber *g = umber_open(&mb.base, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 256, 256, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_command c = {.kind = UMBER_TEXT, .x = 10.25f, .y = 10.25f, .h = 40,
                       .colour = 0xffffffffu, .length = 4, .text = "MMMM", .p = {12, 400}};
    umber_frame frame = {.commands = &c, .count = 1};
    umber_extent prior = {0};
    float prior_width = 0;
    for (int step = 0; step < 120; step++) {
        c.p[0] = 12.05f + 0.1f * step;
        umber_extent e = umber_measure(g, c.text, c.length, c.p[0], 400, 0, 0, NULL, 0);
        assert(e.line > prior.line && e.width > prior.width);
        if (step > 0) {
            assert(e.line - prior.line < 0.2f && e.width - prior.width < 0.3f);
        }
        prior = e;
        c.w = e.width;
        char fit[5];
        umber_extent fitted;
        assert(umber_ellipsize(g, c.text, c.length, c.p[0], 400, 0, c.w, UMBER_ELLIPSIZE_END,
                               fit, sizeof fit, &fitted));
        assert(strcmp(fit, c.text) == 0 && fitted.width == c.w && fitted.line == e.line);
        assert(umber_draw(g, t, &frame, rec));
        assert(rec->texts_past_box == 0 && rec->glyphs_drawn == 4 && rec->atlas_evictions == 0);
        assert(rec->atlas_misses == (step == 0 ? 1u : 0u));
        assert(step == 0 ? rec->glyph_bytes > 0 && rec->glyph_bytes < 4096 : rec->glyph_bytes == 0);
        assert(rec->measure_runs_shaped == (step == 0 ? 1u : 0u));
        float width = mb.first_quad[2] - mb.first_quad[0];
        assert(width > prior_width && (step == 0 || width - prior_width < 0.2f));
        prior_width = width;
    }

    c.p[0] = 16;
    c.w = 256;
    assert(umber_draw(g, t, &frame, rec));
    for (int i = 0; i < 4; i++) {
        assert(mb.first_quad[i] == floorf(mb.first_quad[i]));
    }
    free(rec);
    umber_target_close(t);
    umber_close(g);
}

static void test_shared_atlas_index(const char *regular, const char *emoji) {
    enum { FAMILIES = 88, MONO_GLYPHS = 94, INDEX_LIMIT = 16384 };
    umber_face faces[FAMILIES + 1];
    for (int i = 0; i < FAMILIES; i++) {
        faces[i] = (umber_face){.path = regular, .family = i};
    }
    faces[FAMILIES] = (umber_face){.path = emoji, .family = FAMILIES};
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber *g = umber_open(&mb.base, faces, FAMILIES + 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 1024, 64, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    char mono[MONO_GLYPHS];
    for (int i = 0; i < MONO_GLYPHS; i++) {
        mono[i] = (char)('!' + i);
    }
    umber_command c = {.kind = UMBER_TEXT, .w = 1024, .h = 32, .colour = 0xffffffffu,
                       .text = mono, .p = {9, 400}};
    umber_frame frame = {.commands = &c, .count = 1};
    uint32_t filled = 0;
    for (uint32_t k = 0; filled < INDEX_LIMIT; k++) {
        c.ref = k % FAMILIES;
        c.p[0] = (float)(9 + k / FAMILIES);
        c.length = INDEX_LIMIT - filled < MONO_GLYPHS ? INDEX_LIMIT - filled : MONO_GLYPHS;
        assert(umber_draw(g, t, &frame, rec));
        assert(rec->glyphs_drawn == c.length && rec->atlas_misses == c.length && rec->atlas_evictions == 0);
        filled += c.length;
    }
    c.ref = FAMILIES;
    c.text = "😀";
    c.length = 4;
    c.p[0] = 24;
    assert(umber_draw(g, t, &frame, rec));
    assert(rec->glyphs_drawn == 1 && rec->atlas_misses == 1 && rec->atlas_evictions > 0);
    assert(mb.first_flags & UMBER_COLOUR_GLYPH);
    free(rec);
    umber_target_close(t);
    umber_close(g);
}

static void test_strike_scale(const char *emoji) {
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face face = {.path = emoji};
    umber *g = umber_open(&mb.base, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 256, 256, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_command c = {.kind = UMBER_TEXT, .w = 200, .h = 120, .colour = 0xffffffffu,
                       .text = "😀", .length = 4, .p = {47.99f, 400}};
    umber_frame frame = {.commands = &c, .count = 1};
    umber_extent prior = {0};
    float width = 0, height = 0;
    for (int i = 0; i < 2; i++) {
        c.p[0] = i == 0 ? 47.99f : 48.01f;
        umber_extent e = umber_measure(g, c.text, c.length, c.p[0], 400, 0, 0, NULL, 0);
        assert(e.width > prior.width && e.line > prior.line);
        assert(i == 0 || (e.width - prior.width < 0.1f && e.line - prior.line < 0.1f));
        prior = e;
        c.w = e.width;
        char fit[5];
        umber_extent fitted;
        assert(umber_ellipsize(g, c.text, c.length, c.p[0], 400, 0, c.w, UMBER_ELLIPSIZE_END,
                               fit, sizeof fit, &fitted));
        assert(strcmp(fit, c.text) == 0 && fitted.width == c.w && fitted.line == e.line);
        assert(umber_draw(g, t, &frame, rec) && rec->glyphs_drawn == 1 && rec->texts_past_box == 0);
        float w = mb.first_quad[2] - mb.first_quad[0], h = mb.first_quad[3] - mb.first_quad[1];
        assert(w > width && h > height);
        assert(i == 0 || (w - width < 0.1f && h - height < 0.1f));
        width = w;
        height = h;
    }
    free(rec);
    umber_target_close(t);
    umber_close(g);
}

static float bitmap_ink(const mock_backend *mb, int axis) {
    float texels = (mb->first_uv[axis + 2] - mb->first_uv[axis]) * UMBER_ATLAS_SIDE;
    return (mb->first_quad[axis + 2] - mb->first_quad[axis]) * ((texels - 2) / texels);
}

static void test_fractional_emoji_pack(const char *regular, const char *emoji) {
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    mock_backend native_mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face faces[] = {{.path = regular}, {.path = emoji, .family = 1}};
    umber *g = umber_open(&mb.base, faces, 2, why, sizeof why);
    umber_face native_face = {.path = emoji};
    umber *native = umber_open(&native_mb.base, &native_face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 1024, 160, why, sizeof why);
    umber_target *native_target = umber_offscreen_target(&native_mb.base, 1024, 160, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && native != NULL && t != NULL && native_target != NULL && rec != NULL);
    const char text[] = "😀😁😂😃😄😅😆😇😈😉";
    umber_command c = {.kind = UMBER_TEXT, .w = 1024, .h = 160, .colour = 0xffffffffu,
                       .text = text, .length = sizeof text - 1, .p = {23.5f, 400}};
    umber_frame frame = {.commands = &c, .count = 1};

    assert(umber_draw(g, t, &frame, rec));
    assert(rec->glyphs_drawn == 10 && rec->atlas_misses == 10 && rec->atlas_evictions == 0);
    assert(mb.first_flags & UMBER_COLOUR_GLYPH);
    assert((mb.first_uv[2] - mb.first_uv[0]) * UMBER_ATLAS_SIDE < 64);
    c.length = 4;
    const float sizes[] = {23.5f, 47.99f, 48.01f};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        c.p[0] = sizes[i];
        umber_extent e = umber_measure(g, c.text, c.length, c.p[0], 400, 0, 0, NULL, 0);
        umber_extent expected = umber_measure(native, c.text, c.length, c.p[0], 400, 0, 0, NULL, 0);
        assert(e.width == expected.width && e.width > 0);
        assert(umber_draw(g, t, &frame, rec) && rec->glyphs_drawn == 1);
        float width = bitmap_ink(&mb, 0), height = bitmap_ink(&mb, 1);
        assert(umber_draw(native, native_target, &frame, rec) && rec->glyphs_drawn == 1);
        assert(fabsf(width - bitmap_ink(&native_mb, 0)) < 0.001f);
        assert(fabsf(height - bitmap_ink(&native_mb, 1)) < 0.001f);
    }
    free(rec);
    umber_target_close(native_target);
    umber_target_close(t);
    umber_close(native);
    umber_close(g);
}

static void test_sized_lru_and_long_text(const char *regular) {
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face face = {.path = regular};
    umber *g = umber_open(&mb.base, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 256, 256, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);

    char line[5000];
    memset(line, 'A', sizeof line);
    umber_command c = {.kind = UMBER_TEXT, .w = 100000, .h = 32, .colour = 0xffffffffu,
                       .length = sizeof line, .text = line, .p = {16, 400}};
    umber_frame frame = {.commands = &c, .count = 1};
    assert(umber_draw(g, t, &frame, rec));
    assert(rec->glyphs_drawn == sizeof line && mb.last_instances == sizeof line && rec->atlas_misses == 1);
    c.text = "A";
    c.length = 1;
    assert(umber_draw(g, t, &frame, rec) && rec->atlas_hits == 1);
    umber_command pair[] = {c, c};
    pair[1].text = " ";
    umber_frame churn = {.commands = pair, .count = 2};
    for (int size = 17; size < 290; size++) {
        pair[1].p[0] = (float)size;
        assert(umber_draw(g, t, &churn, rec));
        assert(rec->glyphs_drawn == 1 && rec->atlas_hits == 1);
        assert(rec->atlas_evictions == 0 && rec->glyph_bytes == 0);
    }

    umber_command many[257];
    for (int i = 0; i < 257; i++) {
        many[i] = c;
        many[i].text = " ";
        many[i].p[0] = (float)(i + 8);
    }
    /* Keep the recovery glyph pinned while the failed frame incurs cold misses. */
    many[0] = c;
    many[8].p[0] = 300;
    many[8].text = "A";
    umber_frame overflow = {.commands = many, .count = 257};
    assert(!umber_draw(g, t, &overflow, rec));
    assert(strstr(umber_error(g), "more than 256 sized text faces") != NULL);
    assert(umber_draw(g, t, &frame, rec));
    assert(rec->atlas_hits == 1 && rec->atlas_misses == 0 && rec->atlas_evictions == 0);
    assert(rec->runs_shaped == 0 && rec->run_hits == 1 && rec->glyphs_shaped == 0 && rec->glyphs_drawn == 1);
    assert(rec->glyph_bytes > 0); /* Pending texels from the failed frame still upload. */
    free(rec);
    umber_target_close(t);
    umber_close(g);
}

static void test_run_keys(const char *regular) {
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face face = {.path = regular};
    umber *g = umber_open(&mb.base, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 256, 256, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    collide_run_keys = true;
    char bytes[] = "AAAA";
    umber_command c = {.kind = UMBER_TEXT, .w = 100, .h = 32, .colour = 0xffffffffu,
                       .length = 4, .text = bytes, .p = {16, 400}};
    umber_frame frame = {.commands = &c, .count = 1};
    unicode_script_calls = 0;
    assert(umber_draw(g, t, &frame, rec) && rec->glyphs_drawn == 4 && unicode_script_calls == 4);
    memcpy(bytes, "A   ", sizeof bytes);
    unicode_script_calls = 0;
    assert(umber_draw(g, t, &frame, rec) && rec->glyphs_drawn == 1 && unicode_script_calls == 4);
    memcpy(bytes, "AAAA", sizeof bytes);
    unicode_script_calls = 0;
    assert(umber_draw(g, t, &frame, rec) && rec->glyphs_drawn == 4 && rec->run_hits == 1);
    assert(unicode_script_calls == 0);
    memcpy(bytes, "A   ", sizeof bytes);
    unicode_script_calls = 0;
    assert(umber_draw(g, t, &frame, rec) && rec->glyphs_drawn == 1 && rec->run_hits == 1);
    assert(unicode_script_calls == 0);
    unicode_script_calls = 0;
    umber_extent e_spaces = umber_measure(g, "A   ", 4, 16, 400, 0, 0, NULL, 0);
    umber_extent e_full = umber_measure(g, "AAAA", 4, 16, 400, 0, 0, NULL, 0);
    assert(unicode_script_calls == 0);
    assert(e_spaces.width > 0 && e_full.width > 0);
    collide_run_keys = false;
    free(rec);
    umber_target_close(t);
    umber_close(g);
}

static void test_run_cache_fallback_weight(const char *regular, const char *fallback) {
    mock_backend mb_warm = {.base = {.ops = &MOCK_OPS}};
    mock_backend mb_cold = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face faces[] = {
        {.path = regular, .family = 0, .weight = 400, .group = 0},
        {.path = regular, .family = 1, .weight = 400, .group = 0},
        {.path = fallback, .family = 1, .weight = 500, .group = 0},
    };
    umber *warm = umber_open(&mb_warm.base, faces, 3, why, sizeof why);
    umber *cold = umber_open(&mb_cold.base, faces, 3, why, sizeof why);
    umber_target *tw = umber_offscreen_target(&mb_warm.base, 256, 64, why, sizeof why);
    umber_target *tc = umber_offscreen_target(&mb_cold.base, 256, 64, why, sizeof why);
    umber_record *rw = calloc(1, sizeof *rw);
    umber_record *rc = calloc(1, sizeof *rc);
    assert(warm != NULL && cold != NULL && tw != NULL && tc != NULL && rw != NULL && rc != NULL);

    /* U+2023 is absent from Liberation Mono (400) and present in Noto Sans Mono (500). */
    const char text[] = "A\xe2\x80\xa3";
    umber_command c = {.kind = UMBER_TEXT, .w = 200, .h = 32, .colour = 0xffffffffu,
                       .length = sizeof text - 1, .text = text, .p = {16.0f, 400.0f}};
    umber_frame frame = {.commands = &c, .count = 1};
    assert(umber_draw(warm, tw, &frame, rw) && rw->runs_shaped == 1);

    /* Requesting weight 500 keeps primary family 0 on the same sized face but changes fallback family 1. */
    c.p[1] = 500.0f;
    unicode_script_calls = 0;
    assert(umber_draw(warm, tw, &frame, rw));
    assert(unicode_script_calls > 0);
    assert(umber_draw(cold, tc, &frame, rc));
    assert(rw->runs_shaped == 2 && rc->runs_shaped == 2);
    assert(rw->glyphs_drawn == rc->glyphs_drawn);
    umber_extent ew = umber_measure(warm, text, sizeof text - 1, 16.0f, 500, 0, 0, NULL, 0);
    umber_extent ec = umber_measure(cold, text, sizeof text - 1, 16.0f, 500, 0, 0, NULL, 0);
    assert(ew.width == ec.width && ew.line == ec.line);

    free(rw);
    free(rc);
    umber_target_close(tw);
    umber_target_close(tc);
    umber_close(warm);
    umber_close(cold);
}

static void test_clear_fill_culling_linear(void) {
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber *g = umber_open(&mb.base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 256, 256, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);

    enum { N = 50000 };
    const uint32_t clear_rgba = 0xff222222u;
    umber_command *cmds = calloc(N + 1, sizeof *cmds);
    assert(cmds != NULL);
    for (uint32_t i = 0; i < N; i++) {
        cmds[i] = (umber_command){
            .kind = UMBER_FILL,
            .x = (float)((i % 60u) * 4u),
            .y = (float)(((i / 60u) % 60u) * 4u),
            .w = 4.0f,
            .h = 4.0f,
            .colour = clear_rgba,
        };
    }
    umber_frame clear_only = {.commands = cmds, .count = N, .clear = clear_rgba};
    struct timespec t0, t1;
    assert(clock_gettime(CLOCK_MONOTONIC, &t0) == 0);
    assert(umber_draw(g, t, &clear_only, rec) == 1);
    assert(clock_gettime(CLOCK_MONOTONIC, &t1) == 0);
    double elapsed_s = (double)(t1.tv_sec - t0.tv_sec) + (double)(t1.tv_nsec - t0.tv_nsec) * 1e-9;
    assert(rec->instances == 0 && mb.last_instances == 0 && mb.last_ops == 0);
    assert(elapsed_s < 2.0);

    /* A clear-colour fill overlapping a surviving non-clear draw is preserved; disjoint ones still cull. */
    cmds[0] = (umber_command){.kind = UMBER_FILL, .x = 10, .y = 10, .w = 20, .h = 20, .colour = 0xff0000ffu};
    cmds[1] = (umber_command){.kind = UMBER_FILL, .x = 12, .y = 12, .w = 16, .h = 16, .colour = clear_rgba};
    for (uint32_t i = 2; i < N + 1; i++) {
        cmds[i] = (umber_command){.kind = UMBER_FILL, .x = 60, .y = 60, .w = 4, .h = 4, .colour = clear_rgba};
    }
    umber_frame with_survivor = {.commands = cmds, .count = N + 1, .clear = clear_rgba};
    assert(umber_draw(g, t, &with_survivor, rec) == 1);
    assert(rec->instances == 2 && mb.last_instances == 2);

    /* Beyond the exact survivor cap (>256 survivors), overlapping clear fills stay preserved and disjoint ones cull. */
    enum { MANY_SURV = 300 };
    for (uint32_t i = 0; i < MANY_SURV; i++) {
        cmds[i] = (umber_command){
            .kind = UMBER_FILL,
            .x = (float)((i % 20u) * 2u),
            .y = (float)((i / 20u) * 2u),
            .w = 2.0f,
            .h = 2.0f,
            .colour = 0xff0080ffu,
        };
    }
    cmds[MANY_SURV] = (umber_command){.kind = UMBER_FILL, .x = 5, .y = 5, .w = 2, .h = 2, .colour = clear_rgba};
    cmds[MANY_SURV + 1] = (umber_command){.kind = UMBER_FILL, .x = 200, .y = 200, .w = 8, .h = 8, .colour = clear_rgba};
    umber_frame many_fr = {.commands = cmds, .count = MANY_SURV + 2, .clear = clear_rgba};
    assert(umber_draw(g, t, &many_fr, rec) == 1);
    assert(rec->instances == MANY_SURV + 1 && mb.last_instances == MANY_SURV + 1);

    free(cmds);
    free(rec);
    umber_target_close(t);
    umber_close(g);
}

int main(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "usage: %s REGULAR.ttf BOLD.ttf FALLBACK.ttf\n", argv[0]);
        return 2;
    }
    test_face_limit_and_measure(argv[1], argv[2], argv[3]);
    test_ellipsize(argv[1], argv[3]);
    test_ellipsize_shaping_failures(argv[1]);
    test_text_numeric_domain(argv[1], argv[2]);
    test_mock_lenses_and_clipped_glyph_pixels(argv[1]);
    test_atlas_pinned_region_retry(argv[1]);
    test_fractional_scale(argv[1]);
    test_sized_lru_and_long_text(argv[1]);
    test_run_keys(argv[1]);
    test_run_cache_fallback_weight(argv[1], argv[3]);
    test_clear_fill_culling_linear();
    const char *emoji = getenv("UMBER_TEST_COLOUR_FONT");
    if (emoji != NULL) {
        test_shared_atlas_index(argv[1], emoji);
        test_strike_scale(emoji);
        test_fractional_emoji_pack(argv[1], emoji);
    }
    printf("test_text OK\n");
    return 0;
}
