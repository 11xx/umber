/* Standalone core and text tests (linked against sanitized libumber.a).
 * Usage: test_text REGULAR.ttf BOLD.ttf FALLBACK.ttf */
#define _POSIX_C_SOURCE 199309L
#include "backend.h"
#include "text.h"
#include "umber.h"
#include "umber_base.h"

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
static uint32_t hb_shape_calls;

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
    hb_shape_calls++;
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
    int32_t last_dirty_bounds[4];
    int32_t last_dirty_rects[UMBER_ATLAS_DIRTY_MAX][4];
    uint32_t last_dirty_count;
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
    uint64_t gbytes = 0;
    if (plan->atlas_dirty_count > 0) {
        for (uint32_t di = 0; di < plan->atlas_dirty_count; di++) {
            gbytes += (uint64_t)plan->atlas_dirty_rects[di][2] * (uint64_t)plan->atlas_dirty_rects[di][3];
        }
    } else {
        gbytes = (uint64_t)plan->atlas_dirty[2] * (uint64_t)plan->atlas_dirty[3];
    }
    rec->glyph_bytes = gbytes;
    memcpy(m->last_dirty_bounds, plan->atlas_dirty, sizeof m->last_dirty_bounds);
    m->last_dirty_count = plan->atlas_dirty_count;
    if (plan->atlas_dirty_count > 0) {
        memcpy(m->last_dirty_rects, plan->atlas_dirty_rects,
               (size_t)plan->atlas_dirty_count * sizeof m->last_dirty_rects[0]);
    }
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

static void test_umber_base_arithmetic(void) {
    size_t sz = 0x5555u;
    assert(umber_base_add_size(0u, 0u, &sz) && sz == 0u);
    assert(umber_base_add_size(10u, 20u, &sz) && sz == 30u);
    assert(umber_base_add_size(SIZE_MAX, 0u, &sz) && sz == SIZE_MAX);
    assert(umber_base_add_size(SIZE_MAX - 1u, 1u, &sz) && sz == SIZE_MAX);
    sz = 0x1234u;
    assert(!umber_base_add_size(SIZE_MAX, 1u, &sz) && sz == 0x1234u);
    assert(!umber_base_add_size(SIZE_MAX / 2u + 1u, SIZE_MAX / 2u + 1u, &sz) && sz == 0x1234u);

    assert(umber_base_mul_size(0u, SIZE_MAX, &sz) && sz == 0u);
    assert(umber_base_mul_size(SIZE_MAX, 0u, &sz) && sz == 0u);
    assert(umber_base_mul_size(1u, SIZE_MAX, &sz) && sz == SIZE_MAX);
    assert(umber_base_mul_size(64u, 160u, &sz) && sz == 10240u);
    sz = 0x5678u;
    assert(!umber_base_mul_size(SIZE_MAX / 2u + 1u, 2u, &sz) && sz == 0x5678u);
    assert(!umber_base_mul_size(SIZE_MAX, 2u, &sz) && sz == 0x5678u);

    uint32_t u32 = 0xAAu;
    assert(umber_base_add_u32(UINT32_MAX, 0u, &u32) && u32 == UINT32_MAX);
    assert(umber_base_add_u32(UINT32_MAX - 5u, 5u, &u32) && u32 == UINT32_MAX);
    u32 = 0x77u;
    assert(!umber_base_add_u32(UINT32_MAX, 1u, &u32) && u32 == 0x77u);
    assert(!umber_base_add_u32(0x80000000u, 0x80000000u, &u32) && u32 == 0x77u);

    assert(umber_base_mul_u32(0u, UINT32_MAX, &u32) && u32 == 0u);
    assert(umber_base_mul_u32(UINT32_MAX, 0u, &u32) && u32 == 0u);
    assert(umber_base_mul_u32(65535u, 65537u, &u32) && u32 == UINT32_MAX);
    u32 = 0x88u;
    assert(!umber_base_mul_u32(65536u, 65536u, &u32) && u32 == 0x88u);
    assert(!umber_base_mul_u32(0x80000000u, 2u, &u32) && u32 == 0x88u);

    uint64_t u64 = 0x99u;
    assert(umber_base_add_u64(UINT64_MAX, 0u, &u64) && u64 == UINT64_MAX);
    assert(umber_base_add_u64(UINT64_MAX - 1u, 1u, &u64) && u64 == UINT64_MAX);
    u64 = 0x42u;
    assert(!umber_base_add_u64(UINT64_MAX, 1u, &u64) && u64 == 0x42u);
    assert(umber_base_mul_u64(0u, UINT64_MAX, &u64) && u64 == 0u);
    assert(umber_base_mul_u64(UINT64_MAX, 1u, &u64) && u64 == UINT64_MAX);
    assert(umber_base_mul_u64(UINT64_C(1) << 32, UINT64_C(1) << 31, &u64) && u64 == (UINT64_C(1) << 63));
    u64 = 0x43u;
    assert(!umber_base_mul_u64(UINT64_C(1) << 63, 2u, &u64) && u64 == 0x43u);
    assert(!umber_base_mul_u64(UINT64_MAX, 2u, &u64) && u64 == 0x43u);

    u64 = 0x111u;
    assert(!umber_base_align_up_u64(0u, 0u, &u64) && u64 == 0x111u);
    assert(!umber_base_align_up_u64(0u, 3u, &u64) && u64 == 0x111u);
    assert(!umber_base_align_up_u64(16u, 6u, &u64) && u64 == 0x111u);
    assert(!umber_base_align_up_u64(0u, UINT64_MAX, &u64) && u64 == 0x111u);
    assert(umber_base_align_up_u64(0u, 1u, &u64) && u64 == 0u);
    assert(umber_base_align_up_u64(UINT64_MAX, 1u, &u64) && u64 == UINT64_MAX);
    assert(umber_base_align_up_u64(0u, 16u, &u64) && u64 == 0u);
    assert(umber_base_align_up_u64(1u, 16u, &u64) && u64 == 16u);
    assert(umber_base_align_up_u64(16u, 16u, &u64) && u64 == 16u);
    assert(umber_base_align_up_u64(17u, 16u, &u64) && u64 == 32u);
    assert(umber_base_align_up_u64(UINT64_MAX - 15u, 16u, &u64) && u64 == UINT64_MAX - 15u);
    u64 = 0x222u;
    assert(!umber_base_align_up_u64(UINT64_MAX - 14u, 16u, &u64) && u64 == 0x222u);
    assert(!umber_base_align_up_u64(UINT64_MAX, 16u, &u64) && u64 == 0x222u);
    assert(umber_base_align_up_u64(1u, UINT64_C(1) << 63, &u64) && u64 == (UINT64_C(1) << 63));
    u64 = 0x333u;
    assert(!umber_base_align_up_u64((UINT64_C(1) << 63) + 1u, UINT64_C(1) << 63, &u64) && u64 == 0x333u);

    u32 = 0x999u;
    assert(!umber_base_grow_cap_u32(0u, 1u, 0u, 1024u, &u32) && u32 == 0x999u);
    assert(!umber_base_grow_cap_u32(0u, 1u, 2048u, 1024u, &u32) && u32 == 0x999u);
    assert(!umber_base_grow_cap_u32(64u, 1025u, 64u, 1024u, &u32) && u32 == 0x999u);
    assert(umber_base_grow_cap_u32(0u, 0u, 64u, 1024u, &u32) && u32 == 0u);
    assert(umber_base_grow_cap_u32(128u, 64u, 64u, 1024u, &u32) && u32 == 128u);
    assert(umber_base_grow_cap_u32(0u, 1u, 64u, UINT32_MAX, &u32) && u32 == 64u);
    assert(umber_base_grow_cap_u32(64u, 65u, 64u, UINT32_MAX, &u32) && u32 == 128u);
    assert(umber_base_grow_cap_u32(64u, 100u, 64u, 100u, &u32) && u32 == 100u);
    assert(umber_base_grow_cap_u32(0u, 0x90000000u, 64u, UINT32_MAX, &u32) && u32 == UINT32_MAX);
    assert(umber_base_grow_cap_u32(0x80000000u, 0x80000001u, 64u, UINT32_MAX, &u32) && u32 == UINT32_MAX);

    assert(umber_base_ctz64(0u) == 64u);
    for (uint32_t bit = 0; bit < 64u; bit++) {
        assert(umber_base_ctz64(UINT64_C(1) << bit) == bit);
    }
    assert(umber_base_ctz64(UINT64_MAX) == 0u);
    assert(umber_base_ctz64(UINT64_C(0xFF00)) == 8u);
}

static void test_umber_base_utf8(void) {
    uint32_t cp = 0x1234u;
    assert(umber_base_utf8_decode(NULL, 0u, &cp) == 0u && cp == 0x1234u);
    assert(umber_base_utf8_decode("A", 0u, &cp) == 0u && cp == 0x1234u);
    assert(umber_base_utf8_decode("A", 1u, NULL) == 1u);
    assert(umber_base_utf8_valid(NULL, 0u));
    assert(!umber_base_utf8_valid(NULL, 1u));
    assert(umber_base_utf8_valid("", 0u));

    const struct {
        const char *bytes;
        size_t len;
        uint32_t cp;
    } valid_cases[] = {
        {"\x00", 1u, 0x0000u},
        {"\x7F", 1u, 0x007Fu},
        {"\xC2\x80", 2u, 0x0080u},
        {"\xDF\xBF", 2u, 0x07FFu},
        {"\xE0\xA0\x80", 3u, 0x0800u},
        {"\xED\x9F\xBF", 3u, 0xD7FFu},
        {"\xEE\x80\x80", 3u, 0xE000u},
        {"\xEF\xBF\xBD", 3u, 0xFFFDu},
        {"\xEF\xBF\xBF", 3u, 0xFFFFu},
        {"\xF0\x90\x80\x80", 4u, 0x10000u},
        {"\xF4\x8F\xBF\xBF", 4u, 0x10FFFFu},
    };
    for (size_t i = 0; i < sizeof valid_cases / sizeof *valid_cases; i++) {
        char *buf = malloc(valid_cases[i].len);
        assert(buf != NULL);
        memcpy(buf, valid_cases[i].bytes, valid_cases[i].len);
        assert(umber_base_utf8_valid(buf, valid_cases[i].len));
        cp = 0u;
        assert(umber_base_utf8_decode(buf, valid_cases[i].len, &cp) == valid_cases[i].len);
        assert(cp == valid_cases[i].cp);
        free(buf);
    }

    const struct {
        const char *bytes;
        size_t len;
    } invalid_cases[] = {
        {"\x80", 1u},
        {"\xBF", 1u},
        {"\xC0\x80", 2u},
        {"\xC0\xAF", 2u},
        {"\xC1\xBF", 2u},
        {"\xE0\x80\x80", 3u},
        {"\xE0\x80\xAF", 3u},
        {"\xE0\x9F\xBF", 3u},
        {"\xED\xA0\x80", 3u},
        {"\xED\xAD\xBF", 3u},
        {"\xED\xB0\x80", 3u},
        {"\xED\xBF\xBF", 3u},
        {"\xF0\x80\x80\x80", 4u},
        {"\xF0\x80\x80\xAF", 4u},
        {"\xF0\x8F\xBF\xBF", 4u},
        {"\xF4\x90\x80\x80", 4u},
        {"\xF5\x80\x80\x80", 4u},
        {"\xF7\xBF\xBF\xBF", 4u},
        {"\xFE", 1u},
        {"\xFF", 1u},
        {"\xC2", 1u},
        {"\xE2", 1u},
        {"\xE2\x82", 2u},
        {"\xF0", 1u},
        {"\xF0\x9F", 2u},
        {"\xF0\x9F\x98", 3u},
    };
    for (size_t i = 0; i < sizeof invalid_cases / sizeof *invalid_cases; i++) {
        char *buf = malloc(invalid_cases[i].len);
        assert(buf != NULL);
        memcpy(buf, invalid_cases[i].bytes, invalid_cases[i].len);
        assert(!umber_base_utf8_valid(buf, invalid_cases[i].len));
        cp = 0u;
        assert(umber_base_utf8_decode(buf, invalid_cases[i].len, &cp) == 1u);
        assert(cp == 0xFFFDu);
        free(buf);
    }

    /* Stray continuation and broken lead bytes must not swallow a following valid byte. */
    const char stray_ascii[] = {'\x80', 'A'};
    assert(!umber_base_utf8_valid(stray_ascii, sizeof stray_ascii));
    assert(umber_base_utf8_decode(stray_ascii, sizeof stray_ascii, &cp) == 1u && cp == 0xFFFDu);
    assert(umber_base_utf8_decode(stray_ascii + 1, sizeof stray_ascii - 1u, &cp) == 1u && cp == 'A');

    const char broken_lead[] = {'\xE2', '(', '\xA1'};
    assert(!umber_base_utf8_valid(broken_lead, sizeof broken_lead));
    assert(umber_base_utf8_decode(broken_lead, sizeof broken_lead, &cp) == 1u && cp == 0xFFFDu);
    assert(umber_base_utf8_decode(broken_lead + 1, sizeof broken_lead - 1u, &cp) == 1u && cp == '(');
}

static void test_malformed_utf8_text(const char *regular, const char *fallback) {
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face faces[] = {
        {.path = regular, .family = 0, .weight = 400},
        {.path = fallback, .family = 1, .weight = 400},
    };
    umber *g = umber_open(&mb.base, faces, 2, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 256, 64, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);

    /* Stray continuation bytes before ASCII must remain 1-byte cuts so following ASCII is never swallowed. */
    const char stray[] = {'X', '\x80', 'A', 'B', 'C', 'D'};
    umber_extent e_stray = umber_measure(g, stray, sizeof stray, 16.0f, 400, 0, 0.0f, NULL, 0);
    umber_extent e_abcd = umber_measure(g, "ABCD", 4, 16.0f, 400, 0, 0.0f, NULL, 0);
    umber_extent e_start = umber_measure(g, "…ABCD", (uint32_t)strlen("…ABCD"), 16.0f, 400, 0, 0.0f, NULL, 0);
    assert(e_stray.lines == 1 && e_stray.width > e_abcd.width && e_stray.width > e_start.width);
    char out[64];
    umber_extent ell_ext;
    assert(umber_ellipsize(g, stray, sizeof stray, 16.0f, 400, 0, e_start.width, UMBER_ELLIPSIZE_START, out, sizeof out,
                           &ell_ext));
    assert(strcmp(out, "…ABCD") == 0);
    assert(ell_ext.width == e_start.width);

    const char mid_stray[] = {'A', '\x80', 'B', 'C', 'D'};
    const char mid_expect[] = "A\x80…";
    umber_extent e_mid_fit = umber_measure(g, mid_expect, (uint32_t)strlen(mid_expect), 16.0f, 400, 0, 0.0f, NULL, 0);
    umber_extent e_mid_full = umber_measure(g, mid_stray, sizeof mid_stray, 16.0f, 400, 0, 0.0f, NULL, 0);
    assert(e_mid_full.width > e_mid_fit.width);
    assert(umber_ellipsize(g, mid_stray, sizeof mid_stray, 16.0f, 400, 0, e_mid_fit.width, UMBER_ELLIPSIZE_END, out,
                           sizeof out, &ell_ext));
    assert(strcmp(out, mid_expect) == 0);
    assert(ell_ext.width == e_mid_fit.width);

    /* Exact-sized heap buffers ensure ASan catches any out-of-bounds read past length. */
    const struct {
        const char *bytes;
        uint32_t len;
    } samples[] = {
        {"\x80" "A", 2u},
        {"\xC0\xAF", 2u},
        {"\xE0\x80\xAF", 3u},
        {"\xF0\x80\x80\xAF", 4u},
        {"\xED\xA0\x80", 3u},
        {"\xF4\x90\x80\x80", 4u},
        {"\xF5\x80\x80\x80", 4u},
        {"\xFF", 1u},
        {"\xE2\x82", 2u},
        {"\xF0\x9F\x98", 3u},
    };
    const umber_ellipsize_mode modes[] = {UMBER_ELLIPSIZE_START, UMBER_ELLIPSIZE_END};
    float ellipsis_w = umber_measure(g, "…", (uint32_t)strlen("…"), 16.0f, 400, 0, 0.0f, NULL, 0).width;
    for (size_t i = 0; i < sizeof samples / sizeof *samples; i++) {
        char *buf = malloc(samples[i].len);
        assert(buf != NULL);
        memcpy(buf, samples[i].bytes, samples[i].len);
        umber_extent m = umber_measure(g, buf, samples[i].len, 16.0f, 400, 0, 0.0f, NULL, 0);
        assert(m.lines == 1 && isfinite(m.width) && m.width >= 0.0f);
        for (size_t mi = 0; mi < sizeof modes / sizeof *modes; mi++) {
            assert(umber_ellipsize(g, buf, samples[i].len, 16.0f, 400, 0, ellipsis_w, modes[mi], out, sizeof out,
                                   &ell_ext));
            assert(ell_ext.width <= ellipsis_w);
            assert(umber_ellipsize(g, buf, samples[i].len, 16.0f, 400, 0, m.width + 10.0f, modes[mi], out, sizeof out,
                                   &ell_ext));
            assert(strlen(out) == samples[i].len && memcmp(out, buf, samples[i].len) == 0);
        }
        umber_command cmd = {.kind = UMBER_TEXT, .w = 200, .h = 32, .colour = 0xffffffffu, .length = samples[i].len,
                             .text = buf, .p = {16.0f, 400.0f}};
        umber_frame fr = {.commands = &cmd, .count = 1};
        assert(umber_draw(g, t, &fr, rec) == 1);
        free(buf);
    }

    assert(umber_measure(g, NULL, 0, 16.0f, 400, 0, 0.0f, NULL, 0).lines == 1);
    free(rec);
    umber_target_close(t);
    umber_close(g);
}

static double monotonic_us(void) {
    struct timespec ts;
    assert(clock_gettime(CLOCK_MONOTONIC, &ts) == 0);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
}

static int cmp_double(const void *a, const void *b) {
    double da = *(const double *)a;
    double db = *(const double *)b;
    return (da > db) - (da < db);
}

static double percentile_sorted(const double *vals, size_t n, double p) {
    assert(n > 0);
    double idx = p * (double)(n - 1);
    size_t lo = (size_t)idx;
    size_t hi = lo + 1 < n ? lo + 1 : lo;
    double frac = idx - (double)lo;
    return vals[lo] * (1.0 - frac) + vals[hi] * frac;
}

static bool extents_bitwise_equal(umber_extent a, umber_extent b) {
    uint32_t aw, bw, al, bl;
    memcpy(&aw, &a.width, sizeof aw);
    memcpy(&bw, &b.width, sizeof bw);
    memcpy(&al, &a.line, sizeof al);
    memcpy(&bl, &b.line, sizeof bl);
    return aw == bw && al == bl && a.lines == b.lines && a.breaks == b.breaks;
}

static const char *find_proportional_font(void) {
    const char *env = getenv("UMBER_TEST_PROPORTIONAL_FONT");
    const char *candidates[] = {
        env,
        "/usr/share/fonts/TTF/DejaVuSerif.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf",
        "/usr/share/fonts/liberation/LiberationSerif-Regular.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
    };
    for (size_t i = 0; i < sizeof candidates / sizeof *candidates; i++) {
        if (candidates[i] == NULL || candidates[i][0] == '\0') {
            continue;
        }
        FILE *f = fopen(candidates[i], "rb");
        if (f != NULL) {
            fclose(f);
            return candidates[i];
        }
    }
    return NULL;
}

static void assert_measure_parity(umber_text *warm, const umber_face *faces, int face_count, const char *text,
                                  uint32_t length, float size, int weight, uint32_t family, float wrap) {
    char why[256] = "";
    umber_text *cold = umber_text_open(faces, face_count, why, sizeof why);
    assert(cold != NULL);
    uint32_t cold_breaks[256];
    uint32_t warm_breaks[256];
    memset(cold_breaks, 0xA5, sizeof cold_breaks);
    memset(warm_breaks, 0x5A, sizeof warm_breaks);
    umber_extent cold_ext = {0};
    umber_extent warm1 = {0}, warm2 = {0}, warm3 = {0};

    assert(umber_text_measure(cold, text, length, size, weight, family, wrap, cold_breaks, 256, &cold_ext));
    assert(cold_ext.breaks <= 256);

    umber_text_stats st0, st1, st2;
    umber_text_stats_get(warm, &st0);
    assert(umber_text_measure(warm, text, length, size, weight, family, wrap, warm_breaks, 256, &warm1));
    assert(extents_bitwise_equal(cold_ext, warm1));
    if (cold_ext.breaks > 0) {
        assert(memcmp(cold_breaks, warm_breaks, (size_t)cold_ext.breaks * sizeof *cold_breaks) == 0);
    }
    for (uint32_t i = cold_ext.breaks; i < 256; i++) {
        assert(warm_breaks[i] == 0x5A5A5A5Au);
    }

    /* Second call promotes nursery -> hot; third call hits hot directly with zero shaping. */
    memset(warm_breaks, 0x3C, sizeof warm_breaks);
    hb_shape_calls = 0;
    unicode_script_calls = 0;
    umber_text_stats_get(warm, &st1);
    assert(umber_text_measure(warm, text, length, size, weight, family, wrap, warm_breaks, 256, &warm2));
    umber_text_stats_get(warm, &st2);
    assert(hb_shape_calls == 0 && unicode_script_calls == 0);
    assert(st2.measure_hits == st1.measure_hits + 1);
    assert(extents_bitwise_equal(cold_ext, warm2));
    if (cold_ext.breaks > 0) {
        assert(memcmp(cold_breaks, warm_breaks, (size_t)cold_ext.breaks * sizeof *cold_breaks) == 0);
    }
    for (uint32_t i = cold_ext.breaks; i < 256; i++) {
        assert(warm_breaks[i] == 0x3C3C3C3Cu);
    }

    memset(warm_breaks, 0x7E, sizeof warm_breaks);
    hb_shape_calls = 0;
    unicode_script_calls = 0;
    assert(umber_text_measure(warm, text, length, size, weight, family, wrap, warm_breaks, 256, &warm3));
    assert(hb_shape_calls == 0 && unicode_script_calls == 0);
    assert(extents_bitwise_equal(cold_ext, warm3));
    if (cold_ext.breaks > 0) {
        assert(memcmp(cold_breaks, warm_breaks, (size_t)cold_ext.breaks * sizeof *cold_breaks) == 0);
    }
    for (uint32_t i = cold_ext.breaks; i < 256; i++) {
        assert(warm_breaks[i] == 0x7E7E7E7Eu);
    }
    (void)st0;
    umber_text_close(cold);
}

static void test_measure_cache_parity_and_truncation(const char *regular, const char *bold, const char *fallback) {
    char why[256] = "";
    umber_face faces[] = {
        {.path = regular, .family = 0, .weight = 400, .group = 0},
        {.path = bold, .family = 0, .weight = 700, .group = 0},
        {.path = fallback, .family = 1, .weight = 400, .group = 0},
    };
    umber_text *warm = umber_text_open(faces, 3, why, sizeof why);
    assert(warm != NULL);

    /* Multi-line wrapped paragraph with explicit newlines, multiple spaces, combining marks, and fallback glyphs. */
    const char *para = "Alpha beta   gamma e\xcc\x81"
                       "clair delta \xe2\x80\xa3 epsilon zeta eta theta iota.\n\n"
                       "Second paragraph wraps across several lines with fallback \xe2\x80\xa3 symbols and "
                       "longwordwithoutspaces plus trailing words.";
    uint32_t para_len = (uint32_t)strlen(para);
    const float sizes[] = {16.0f, 24.0f, 15.5f, 19.25f, 48.25f};
    const int weights[] = {400, 700};
    const float wraps[] = {0.0f, 80.0f, 140.0f, 220.0f};
    for (size_t si = 0; si < sizeof sizes / sizeof *sizes; si++) {
        for (size_t wi = 0; wi < sizeof weights / sizeof *weights; wi++) {
            for (size_t ri = 0; ri < sizeof wraps / sizeof *wraps; ri++) {
                assert_measure_parity(warm, faces, 3, para, para_len, sizes[si], weights[wi], 0, wraps[ri]);
            }
        }
    }

    /* Negative wrap width normalizes to 0 and shares the unwrapped cache entry. */
    umber_text_stats st_before, st_after;
    umber_extent ext_neg = {0}, ext_zero = {0};
    umber_text_stats_get(warm, &st_before);
    hb_shape_calls = 0;
    assert(umber_text_measure(warm, para, para_len, 16.0f, 400, 0, -5.0f, NULL, 0, &ext_neg));
    umber_text_stats_get(warm, &st_after);
    assert(hb_shape_calls == 0);
    assert(st_after.measure_hits == st_before.measure_hits + 1);
    assert(st_after.measure_misses == st_before.measure_misses);
    assert(umber_text_measure(warm, para, para_len, 16.0f, 400, 0, 0.0f, NULL, 0, &ext_zero));
    assert(extents_bitwise_equal(ext_neg, ext_zero));

    /* Break array truncation when capacity < out.breaks, seeded via capacity == 0. */
    const char *trunc_text = "one two three four five six seven eight nine ten eleven twelve thirteen fourteen";
    uint32_t trunc_len = (uint32_t)strlen(trunc_text);
    uint32_t full_breaks[32];
    umber_text *cold = umber_text_open(faces, 3, why, sizeof why);
    assert(cold != NULL);
    umber_extent ref_ext = {0};
    assert(umber_text_measure(cold, trunc_text, trunc_len, 16.0f, 400, 0, 65.0f, full_breaks, 32, &ref_ext));
    assert(ref_ext.breaks >= 6 && ref_ext.breaks < 32);
    umber_text_close(cold);

    umber_extent seeded = {0};
    assert(umber_text_measure(warm, trunc_text, trunc_len, 16.0f, 400, 0, 65.0f, NULL, 0, &seeded));
    assert(extents_bitwise_equal(seeded, ref_ext));

    uint32_t small_buf[16];
    for (size_t i = 0; i < 16; i++) {
        small_buf[i] = 0xDEADBEEFu;
    }
    umber_text_stats_get(warm, &st_before);
    hb_shape_calls = 0;
    umber_extent trunc_ext = {0};
    assert(umber_text_measure(warm, trunc_text, trunc_len, 16.0f, 400, 0, 65.0f, small_buf, 3, &trunc_ext));
    umber_text_stats_get(warm, &st_after);
    assert(hb_shape_calls == 0 && st_after.measure_hits == st_before.measure_hits + 1);
    assert(extents_bitwise_equal(trunc_ext, ref_ext));
    assert(memcmp(small_buf, full_breaks, 3 * sizeof *small_buf) == 0);
    for (size_t i = 3; i < 16; i++) {
        assert(small_buf[i] == 0xDEADBEEFu);
    }

    uint32_t full_buf[32];
    for (size_t i = 0; i < 32; i++) {
        full_buf[i] = 0xCAFEBABEu;
    }
    hb_shape_calls = 0;
    umber_extent full_ext = {0};
    assert(umber_text_measure(warm, trunc_text, trunc_len, 16.0f, 400, 0, 65.0f, full_buf, 32, &full_ext));
    assert(hb_shape_calls == 0);
    assert(extents_bitwise_equal(full_ext, ref_ext));
    assert(memcmp(full_buf, full_breaks, (size_t)ref_ext.breaks * sizeof *full_buf) == 0);
    for (uint32_t i = ref_ext.breaks; i < 32; i++) {
        assert(full_buf[i] == 0xCAFEBABEu);
    }

    /* Beyond MEASURE_MAX_ENTRY_BREAKS (1,024): <=1024 break queries still hit, >1024 falls back cleanly. */
    enum { MANY_LINES = 1100 };
    char *many = malloc(MANY_LINES * 2u);
    assert(many != NULL);
    for (uint32_t i = 0; i < MANY_LINES; i++) {
        many[2u * i] = 'a';
        many[2u * i + 1u] = '\n';
    }
    umber_extent many0 = {0}, many16 = {0}, many1024 = {0}, many_all = {0};
    assert(umber_text_measure(warm, many, MANY_LINES * 2u, 16.0f, 400, 0, 0.0f, NULL, 0, &many0));
    assert(many0.breaks == MANY_LINES && many0.lines == MANY_LINES + 1u);

    uint32_t b16[20];
    for (size_t i = 0; i < 20; i++) {
        b16[i] = 0x11111111u;
    }
    umber_text_stats_get(warm, &st_before);
    hb_shape_calls = 0;
    assert(umber_text_measure(warm, many, MANY_LINES * 2u, 16.0f, 400, 0, 0.0f, b16, 16, &many16));
    umber_text_stats_get(warm, &st_after);
    assert(hb_shape_calls == 0 && st_after.measure_hits == st_before.measure_hits + 1);
    assert(extents_bitwise_equal(many16, many0));
    for (uint32_t i = 0; i < 16; i++) {
        assert(b16[i] == (i + 1u) * 2u);
    }
    for (uint32_t i = 16; i < 20; i++) {
        assert(b16[i] == 0x11111111u);
    }

    uint32_t *b_all = malloc((MANY_LINES + 4u) * sizeof *b_all);
    assert(b_all != NULL);
    for (uint32_t i = 0; i < MANY_LINES + 4u; i++) {
        b_all[i] = 0x22222222u;
    }
    umber_text_stats_get(warm, &st_before);
    hb_shape_calls = 0;
    assert(umber_text_measure(warm, many, MANY_LINES * 2u, 16.0f, 400, 0, 0.0f, b_all, 1024, &many1024));
    umber_text_stats_get(warm, &st_after);
    assert(hb_shape_calls == 0 && st_after.measure_hits == st_before.measure_hits + 1);
    assert(extents_bitwise_equal(many1024, many0));
    for (uint32_t i = 0; i < 1024; i++) {
        assert(b_all[i] == (i + 1u) * 2u);
    }
    assert(b_all[1024] == 0x22222222u);

    umber_text_stats_get(warm, &st_before);
    assert(umber_text_measure(warm, many, MANY_LINES * 2u, 16.0f, 400, 0, 0.0f, b_all, MANY_LINES + 4u, &many_all));
    umber_text_stats_get(warm, &st_after);
    assert(st_after.measure_misses == st_before.measure_misses + 1);
    assert(extents_bitwise_equal(many_all, many0));
    for (uint32_t i = 0; i < MANY_LINES; i++) {
        assert(b_all[i] == (i + 1u) * 2u);
    }
    for (uint32_t i = MANY_LINES; i < MANY_LINES + 4u; i++) {
        assert(b_all[i] == 0x22222222u);
    }

    /* Subsequent <=1024 query still hits cache after the >1024 uncached fallback. */
    umber_text_stats_get(warm, &st_before);
    hb_shape_calls = 0;
    assert(umber_text_measure(warm, many, MANY_LINES * 2u, 16.0f, 400, 0, 0.0f, b16, 16, &many16));
    umber_text_stats_get(warm, &st_after);
    assert(hb_shape_calls == 0 && st_after.measure_hits == st_before.measure_hits + 1);
    free(b_all);
    free(many);

    /* Hash-collision disambiguation in the measure cache across size, wrap, family, weight and bytes. */
    collide_run_keys = true;
    assert_measure_parity(warm, faces, 3, "collision alpha beta gamma", 26, 16.0f, 400, 0, 75.0f);
    assert_measure_parity(warm, faces, 3, "collision alpha beta gamma", 26, 16.5f, 400, 0, 75.0f);
    assert_measure_parity(warm, faces, 3, "collision alpha beta gamma", 26, 16.0f, 700, 0, 75.0f);
    assert_measure_parity(warm, faces, 3, "collision alpha beta gamma", 26, 16.0f, 400, 0, 120.0f);
    assert_measure_parity(warm, faces, 3, "collision alpha beta gamma", 26, 16.0f, 400, 1, 75.0f);
    assert_measure_parity(warm, faces, 3, "collision XXXXX YYYYY ZZZZ", 26, 16.0f, 400, 0, 75.0f);
    collide_run_keys = false;

    umber_text_close(warm);

    /* Ligature and kerning parity with a proportional OpenType font when installed. */
    const char *propo = find_proportional_font();
    if (propo != NULL) {
        umber_face pfaces[] = {
            {.path = propo, .family = 0, .weight = 400, .group = 0},
            {.path = fallback, .family = 1, .weight = 400, .group = 0},
        };
        umber_text *pwarm = umber_text_open(pfaces, 2, why, sizeof why);
        assert(pwarm != NULL);
        umber_extent e_fi = {0}, e_f = {0}, e_i = {0}, e_av = {0}, e_a = {0}, e_v = {0};
        assert(umber_text_measure(pwarm, "fi", 2, 24.0f, 400, 0, 0.0f, NULL, 0, &e_fi));
        assert(umber_text_measure(pwarm, "f", 1, 24.0f, 400, 0, 0.0f, NULL, 0, &e_f));
        assert(umber_text_measure(pwarm, "i", 1, 24.0f, 400, 0, 0.0f, NULL, 0, &e_i));
        assert(umber_text_measure(pwarm, "AV", 2, 24.0f, 400, 0, 0.0f, NULL, 0, &e_av));
        assert(umber_text_measure(pwarm, "A", 1, 24.0f, 400, 0, 0.0f, NULL, 0, &e_a));
        assert(umber_text_measure(pwarm, "V", 1, 24.0f, 400, 0, 0.0f, NULL, 0, &e_v));
        /* Confirm the proportional font actually exercises ligature or kerning shaping. */
        assert(e_fi.width < e_f.width + e_i.width || e_av.width < e_a.width + e_v.width);

        const char *lig_para = "office waffle fjord AVATAR WAVE To-do offline affluent\n"
                               "final flourish VAV AVA To-morrow \xe2\x80\xa3 difficult baffle";
        uint32_t lig_len = (uint32_t)strlen(lig_para);
        const float psizes[] = {16.0f, 24.0f, 16.5f, 21.25f};
        const float pwraps[] = {0.0f, 95.0f, 160.0f};
        for (size_t si = 0; si < sizeof psizes / sizeof *psizes; si++) {
            for (size_t ri = 0; ri < sizeof pwraps / sizeof *pwraps; ri++) {
                assert_measure_parity(pwarm, pfaces, 2, lig_para, lig_len, psizes[si], 400, 0, pwraps[ri]);
            }
        }
        umber_text_close(pwarm);

        mock_backend mb = {.base = {.ops = &MOCK_OPS}};
        umber *pg = umber_open(&mb.base, pfaces, 2, why, sizeof why);
        umber_target *pt = umber_offscreen_target(&mb.base, 512, 128, why, sizeof why);
        umber_record *prec = calloc(1, sizeof *prec);
        assert(pg != NULL && pt != NULL && prec != NULL);
        const char *kern_line = "office waffle AVATAR WAVE To-do";
        umber_extent kl = umber_measure(pg, kern_line, (uint32_t)strlen(kern_line), 20.5f, 400, 0, 0.0f, NULL, 0);
        umber_command kc = {.kind = UMBER_TEXT, .w = kl.width, .h = 40.0f, .colour = 0xffffffffu,
                            .length = (uint32_t)strlen(kern_line), .text = kern_line, .p = {20.5f, 400.0f}};
        umber_frame kf = {.commands = &kc, .count = 1};
        assert(umber_draw(pg, pt, &kf, prec) == 1 && prec->texts_past_box == 0 && prec->glyphs_drawn > 0);
        free(prec);
        umber_target_close(pt);
        umber_close(pg);
    }

    /* Font additions via umber_faces must invalidate previously cached measurements. */
    umber_face initial_face = {.path = regular, .family = 0, .weight = 400, .group = 0};
    umber *g = umber_open(NULL, &initial_face, 1, why, sizeof why);
    assert(g != NULL);
    const char *swap_text = "hello \xe2\x80\xa3 world \xe2\x80\xa3 bold wrap check";
    uint32_t swap_len = (uint32_t)strlen(swap_text);
    uint32_t breaks_before[16], breaks_after[16], breaks_fresh[16];
    /* Touch twice to promote into hot measure cache before swapping faces. */
    umber_extent before_bold = umber_measure(g, swap_text, swap_len, 20.0f, 700, 0, 120.0f, breaks_before, 16);
    umber_extent before_bold2 = umber_measure(g, swap_text, swap_len, 20.0f, 700, 0, 120.0f, breaks_before, 16);
    assert(extents_bitwise_equal(before_bold, before_bold2));
    umber_extent before_reg = umber_measure(g, swap_text, swap_len, 16.0f, 400, 0, 95.0f, NULL, 0);
    (void)umber_measure(g, swap_text, swap_len, 16.0f, 400, 0, 95.0f, NULL, 0);

    assert(umber_faces(g, faces, 3) == 1);
    umber *fresh = umber_open(NULL, faces, 3, why, sizeof why);
    assert(fresh != NULL);
    umber_extent after_bold = umber_measure(g, swap_text, swap_len, 20.0f, 700, 0, 120.0f, breaks_after, 16);
    umber_extent fresh_bold = umber_measure(fresh, swap_text, swap_len, 20.0f, 700, 0, 120.0f, breaks_fresh, 16);
    assert(extents_bitwise_equal(after_bold, fresh_bold));
    assert(after_bold.breaks == fresh_bold.breaks);
    if (fresh_bold.breaks > 0) {
        assert(memcmp(breaks_after, breaks_fresh, (size_t)fresh_bold.breaks * sizeof *breaks_after) == 0);
    }
    /* Replacing synthetic bold with real bold face changes measured width. */
    assert(after_bold.width != before_bold.width);
    umber_extent after_reg = umber_measure(g, swap_text, swap_len, 16.0f, 400, 0, 95.0f, NULL, 0);
    umber_extent fresh_reg = umber_measure(fresh, swap_text, swap_len, 16.0f, 400, 0, 95.0f, NULL, 0);
    assert(extents_bitwise_equal(after_reg, fresh_reg));
    (void)before_reg;

    /* Failed umber_faces leaves post-swap cached measurements valid. */
    umber_face bad = {.path = "/nonexistent/umber-swap-fail.ttf"};
    assert(umber_faces(g, &bad, 1) == 0);
    umber_extent still_after = umber_measure(g, swap_text, swap_len, 20.0f, 700, 0, 120.0f, NULL, 0);
    assert(extents_bitwise_equal(still_after, fresh_bold));

    umber_close(fresh);
    umber_close(g);
}

static void test_generational_cache_pressure_and_benchmark(const char *regular, const char *fallback) {
    char why[256] = "";
    umber_face faces[] = {
        {.path = regular, .family = 0, .weight = 400, .group = 0},
        {.path = fallback, .family = 1, .weight = 400, .group = 0},
    };
    umber_text *t = umber_text_open(faces, 2, why, sizeof why);
    assert(t != NULL);

    enum { HOT_COUNT = 100, ONESHOT_ROUNDS = 60, ONESHOT_PER_ROUND = 100, ROTATE_ROUNDS = 80, ROTATE_PER_ROUND = 80 };
    char hot_labels[HOT_COUNT][96];
    uint32_t hot_lens[HOT_COUNT];
    float hot_wraps[HOT_COUNT];
    umber_extent hot_expected[HOT_COUNT];
    uint32_t hot_breaks[HOT_COUNT][16];

    for (int i = 0; i < HOT_COUNT; i++) {
        if (i < HOT_COUNT / 2) {
            snprintf(hot_labels[i], sizeof hot_labels[i], "UI chrome label #%02d status OK", i);
            hot_wraps[i] = 0.0f;
        } else {
            snprintf(hot_labels[i], sizeof hot_labels[i],
                     "Inspector panel item %02d description wraps cleanly across lines", i);
            hot_wraps[i] = 140.0f;
        }
        hot_lens[i] = (uint32_t)strlen(hot_labels[i]);
    }

    const float box[4] = {0.0f, 0.0f, 400.0f, 32.0f};
    umber_placed *placed = NULL;
    int placed_cap = 0;
    float right = 0.0f;

    /* Warm up all 100 hot strings twice (measure + place) so they promote into hot segments. */
    for (int pass = 0; pass < 2; pass++) {
        umber_text_begin(t, true);
        for (int i = 0; i < HOT_COUNT; i++) {
            umber_extent ext = {0};
            uint32_t b[16];
            assert(umber_text_measure(t, hot_labels[i], hot_lens[i], 16.0f, 400, 0, hot_wraps[i], b, 16, &ext));
            if (pass == 0) {
                hot_expected[i] = ext;
                assert(ext.breaks <= 16);
                if (ext.breaks > 0) {
                    memcpy(hot_breaks[i], b, (size_t)ext.breaks * sizeof *b);
                }
            } else {
                assert(extents_bitwise_equal(ext, hot_expected[i]));
            }
            if (hot_wraps[i] == 0.0f) {
                assert(umber_text_place(t, hot_labels[i], hot_lens[i], 16.0f, 400, 0, box, NULL, false, &placed,
                                        &placed_cap, &right) >= 0);
            }
        }
        umber_text_end(t);
    }

    /* Phase A: 6,000 one-shot transient strings mixed with 100 persistent hot strings. */
    double oneshot_hot_us[ONESHOT_ROUNDS];
    char transient[128];
    for (int r = 0; r < ONESHOT_ROUNDS; r++) {
        umber_text_begin(t, true);
        for (int j = 0; j < ONESHOT_PER_ROUND; j++) {
            int seq = r * ONESHOT_PER_ROUND + j;
            int n = snprintf(transient, sizeof transient,
                             "stream[%05d] transient payload token-%d delta-%d value=%d", seq, seq * 3, seq % 97,
                             seq * 7);
            assert(n > 0 && (size_t)n < sizeof transient);
            if ((j & 1) == 0) {
                umber_extent te = {0};
                assert(umber_text_measure(t, transient, (uint32_t)n, 16.0f, 400, 0, 150.0f, NULL, 0, &te));
                assert(te.lines >= 2);
            } else {
                assert(umber_text_place(t, transient, (uint32_t)n, 16.0f, 400, 0, box, NULL, false, &placed,
                                        &placed_cap, &right) >= 0);
            }
        }

        umber_text_stats st0, st1;
        umber_text_stats_get(t, &st0);
        hb_shape_calls = 0;
        double t0 = monotonic_us();
        for (int i = 0; i < HOT_COUNT; i++) {
            umber_extent ext = {0};
            uint32_t b[16];
            assert(umber_text_measure(t, hot_labels[i], hot_lens[i], 16.0f, 400, 0, hot_wraps[i], b, 16, &ext));
            assert(extents_bitwise_equal(ext, hot_expected[i]));
            if (ext.breaks > 0) {
                assert(memcmp(b, hot_breaks[i], (size_t)ext.breaks * sizeof *b) == 0);
            }
            if (hot_wraps[i] == 0.0f) {
                assert(umber_text_place(t, hot_labels[i], hot_lens[i], 16.0f, 400, 0, box, NULL, false, &placed,
                                        &placed_cap, &right) >= 0);
            }
        }
        oneshot_hot_us[r] = monotonic_us() - t0;
        umber_text_stats_get(t, &st1);
        umber_text_end(t);

        assert(hb_shape_calls == 0);
        assert(st1.measure_misses == st0.measure_misses);
        assert(st1.measure_hits == st0.measure_hits + HOT_COUNT);
    }

    umber_text_stats st_phase_a;
    umber_text_stats_get(t, &st_phase_a);
    assert(st_phase_a.run_cache_resets == 0);
    assert(st_phase_a.measure_nursery_resets >= 4);
    assert(st_phase_a.run_nursery_resets >= 2);
    assert(st_phase_a.measure_hot_rotations == 0);
    assert(st_phase_a.run_hot_rotations == 0);

    /* Phase B: 6,400 measure+place transients force run_hot rotations while hot labels keep 100% hit rate. */
    double rotate_hot_us[ROTATE_ROUNDS];
    for (int r = 0; r < ROTATE_ROUNDS; r++) {
        umber_text_begin(t, true);
        for (int j = 0; j < ROTATE_PER_ROUND; j++) {
            int seq = r * ROTATE_PER_ROUND + j;
            int n = snprintf(transient, sizeof transient, "row-%05d metric=%d", seq, seq * 13);
            assert(n > 0 && (size_t)n < sizeof transient);
            umber_extent te = {0};
            assert(umber_text_measure(t, transient, (uint32_t)n, 16.0f, 400, 0, 0.0f, NULL, 0, &te));
            assert(umber_text_place(t, transient, (uint32_t)n, 16.0f, 400, 0, box, NULL, false, &placed, &placed_cap,
                                    &right) >= 0);
        }

        umber_text_stats st0, st1;
        umber_text_stats_get(t, &st0);
        hb_shape_calls = 0;
        double t0 = monotonic_us();
        for (int i = 0; i < HOT_COUNT; i++) {
            umber_extent ext = {0};
            uint32_t b[16];
            assert(umber_text_measure(t, hot_labels[i], hot_lens[i], 16.0f, 400, 0, hot_wraps[i], b, 16, &ext));
            assert(extents_bitwise_equal(ext, hot_expected[i]));
            if (hot_wraps[i] == 0.0f) {
                assert(umber_text_place(t, hot_labels[i], hot_lens[i], 16.0f, 400, 0, box, NULL, false, &placed,
                                        &placed_cap, &right) >= 0);
            }
        }
        rotate_hot_us[r] = monotonic_us() - t0;
        umber_text_stats_get(t, &st1);
        umber_text_end(t);

        assert(hb_shape_calls == 0);
        assert(st1.measure_misses == st0.measure_misses);
        assert(st1.measure_hits == st0.measure_hits + HOT_COUNT);
    }

    umber_text_stats st_phase_b;
    umber_text_stats_get(t, &st_phase_b);
    assert(st_phase_b.run_cache_resets == 0);
    assert(st_phase_b.run_hot_rotations >= 2);
    assert(st_phase_b.run_evictions > 0);
    assert(st_phase_b.run_promotions > 0);

    /* Directly exercise run_hot preserving rotation when active is full and prev holds the hit. */
    umber_text *rt = umber_text_open(faces, 2, why, sizeof why);
    assert(rt != NULL);
    const char *rsent = "run-sentinel-preserve";
    uint32_t rsent_len = (uint32_t)strlen(rsent);
    float rsent_right = 0.0f, rsent_got_right = 0.0f;
    umber_text_begin(rt, true);
    int rsent_n =
        umber_text_place(rt, rsent, rsent_len, 16.0f, 400, 0, box, NULL, false, &placed, &placed_cap, &rsent_right);
    assert(rsent_n > 0);
    assert(umber_text_place(rt, rsent, rsent_len, 16.0f, 400, 0, box, NULL, false, &placed, &placed_cap,
                            &rsent_got_right) == rsent_n);
    assert(rsent_got_right == rsent_right);
    for (int i = 0; i < 4095; i++) {
        char rkey[32];
        int n = snprintf(rkey, sizeof rkey, "rh-%04d", i);
        assert(umber_text_place(rt, rkey, (uint32_t)n, 16.0f, 400, 0, box, NULL, false, &placed, &placed_cap, &right) >
               0);
        assert(umber_text_place(rt, rkey, (uint32_t)n, 16.0f, 400, 0, box, NULL, false, &placed, &placed_cap, &right) >
               0);
    }
    umber_text_stats rst0, rst1;
    umber_text_stats_get(rt, &rst0);
    hb_shape_calls = 0;
    assert(umber_text_place(rt, rsent, rsent_len, 16.0f, 400, 0, box, NULL, false, &placed, &placed_cap,
                            &rsent_got_right) == rsent_n);
    umber_text_stats_get(rt, &rst1);
    assert(hb_shape_calls == 0 && rsent_got_right == rsent_right);
    assert(rst1.run_hot_rotations == rst0.run_hot_rotations + 1);
    assert(rst1.run_evictions > rst0.run_evictions && rst1.run_cache_resets == 0);
    hb_shape_calls = 0;
    assert(umber_text_place(rt, rsent, rsent_len, 16.0f, 400, 0, box, NULL, false, &placed, &placed_cap,
                            &rsent_got_right) == rsent_n);
    assert(hb_shape_calls == 0 && rsent_got_right == rsent_right);
    umber_text_end(rt);
    umber_text_close(rt);

    /* Directly exercise measure_hot rotation and rotate_measure_hot_preserving. */
    umber_text *mt = umber_text_open(faces, 2, why, sizeof why);
    assert(mt != NULL);
    const char *sentinel_txt = "sentinel preserved wrapped text alpha beta gamma delta";
    uint32_t sentinel_len = (uint32_t)strlen(sentinel_txt);
    uint32_t sentinel_ref_b[16];
    umber_extent sentinel_ref = {0};
    assert(umber_text_measure(mt, sentinel_txt, sentinel_len, 16.0f, 400, 0, 90.0f, sentinel_ref_b, 16, &sentinel_ref));
    assert(sentinel_ref.breaks >= 2);
    assert(umber_text_measure(mt, sentinel_txt, sentinel_len, 16.0f, 400, 0, 90.0f, NULL, 0, &sentinel_ref));
    for (int i = 0; i < 1023; i++) {
        char key[64];
        int n = snprintf(key, sizeof key, "mhot-%04d alpha beta gamma", i);
        umber_extent e = {0};
        assert(umber_text_measure(mt, key, (uint32_t)n, 16.0f, 400, 0, 90.0f, NULL, 0, &e));
        assert(umber_text_measure(mt, key, (uint32_t)n, 16.0f, 400, 0, 90.0f, NULL, 0, &e));
    }
    /* Now active measure_hot is full (512 entries) and sentinel is in prev -> triggers preserving rotation. */
    uint32_t sentinel_got_b[16];
    umber_extent sentinel_got = {0};
    hb_shape_calls = 0;
    umber_text_stats mst0, mst1;
    umber_text_stats_get(mt, &mst0);
    assert(umber_text_measure(mt, sentinel_txt, sentinel_len, 16.0f, 400, 0, 90.0f, sentinel_got_b, 16, &sentinel_got));
    umber_text_stats_get(mt, &mst1);
    assert(hb_shape_calls == 0);
    assert(mst1.measure_hot_rotations == mst0.measure_hot_rotations + 1);
    assert(mst1.measure_evictions > mst0.measure_evictions);
    assert(extents_bitwise_equal(sentinel_got, sentinel_ref));
    assert(memcmp(sentinel_got_b, sentinel_ref_b, (size_t)sentinel_ref.breaks * sizeof *sentinel_got_b) == 0);
    /* Re-verify preserved entry stays valid in the newly active measure_hot segment. */
    memset(sentinel_got_b, 0, sizeof sentinel_got_b);
    hb_shape_calls = 0;
    assert(umber_text_measure(mt, sentinel_txt, sentinel_len, 16.0f, 400, 0, 90.0f, sentinel_got_b, 16, &sentinel_got));
    assert(hb_shape_calls == 0 && extents_bitwise_equal(sentinel_got, sentinel_ref));
    assert(memcmp(sentinel_got_b, sentinel_ref_b, (size_t)sentinel_ref.breaks * sizeof *sentinel_got_b) == 0);

    /* Stale sized-face eviction (>256 sizes) and oversized key (>64 KiB) handling. */
    for (int px = 8; px < 280; px++) {
        umber_extent e = {0};
        assert(umber_text_measure(mt, "sized-churn", 11, (float)px, 400, 0, 0.0f, NULL, 0, &e));
        assert(e.width > 0.0f);
    }
    size_t big_len = 70000;
    char *big_str = malloc(big_len);
    assert(big_str != NULL);
    memset(big_str, 'x', big_len);
    umber_extent big_ext = {0};
    assert(umber_text_measure(mt, big_str, (uint32_t)big_len, 16.0f, 400, 0, 0.0f, NULL, 0, &big_ext));
    assert(big_ext.lines == 1 && big_ext.width > 10000.0f);
    free(big_str);
    umber_text_stats mst_end;
    umber_text_stats_get(mt, &mst_end);
    assert(mst_end.run_cache_resets == 0);
    umber_text_close(mt);

    /* Phase C: Wrapped-paragraph cold vs warm benchmark witness. */
    const char *bench_para =
        "Umber renders user interfaces with tight glyph atlases, exact HarfBuzz shaping, and bounded generational "
        "caches so steady chrome labels remain warm while transient streaming text flows through the nursery without "
        "evicting persistent layout measurements. Wrapping long paragraphs across narrow columns tests prefix probing "
        "on cold calls and full-result break-offset replay on warm calls, preserving bitwise metric parity across "
        "integer and fractional display scales while keeping frame times flat under sustained churn. Every line break "
        "offset, glyph advance, and kerning pair matches the uncached shaping baseline exactly even when callers pass "
        "truncated break buffers or switch font families at runtime.";
    uint32_t bench_len = (uint32_t)strlen(bench_para);
    uint32_t bench_cold_b[64], bench_warm_b[64];
    umber_extent bench_cold_ext = {0}, bench_warm_ext = {0};

    enum { COLD_RUNS = 5, WARM_RUNS = 1000 };
    double cold_total_us = 0.0;
    for (int i = 0; i < COLD_RUNS; i++) {
        umber_text *ct = umber_text_open(faces, 2, why, sizeof why);
        assert(ct != NULL);
        double t0 = monotonic_us();
        assert(umber_text_measure(ct, bench_para, bench_len, 16.0f, 400, 0, 240.0f, bench_cold_b, 64, &bench_cold_ext));
        cold_total_us += monotonic_us() - t0;
        umber_text_close(ct);
    }
    double cold_avg_us = cold_total_us / COLD_RUNS;
    assert(bench_cold_ext.lines >= 8 && bench_cold_ext.breaks == bench_cold_ext.lines - 1u);

    umber_text *wt = umber_text_open(faces, 2, why, sizeof why);
    assert(wt != NULL);
    /* Seed and promote to hot before timing warm loop. */
    assert(umber_text_measure(wt, bench_para, bench_len, 16.0f, 400, 0, 240.0f, bench_warm_b, 64, &bench_warm_ext));
    assert(umber_text_measure(wt, bench_para, bench_len, 16.0f, 400, 0, 240.0f, bench_warm_b, 64, &bench_warm_ext));
    hb_shape_calls = 0;
    double warm_t0 = monotonic_us();
    for (int i = 0; i < WARM_RUNS; i++) {
        assert(umber_text_measure(wt, bench_para, bench_len, 16.0f, 400, 0, 240.0f, bench_warm_b, 64, &bench_warm_ext));
    }
    double warm_avg_us = (monotonic_us() - warm_t0) / WARM_RUNS;
    assert(hb_shape_calls == 0);
    assert(extents_bitwise_equal(bench_cold_ext, bench_warm_ext));
    assert(memcmp(bench_cold_b, bench_warm_b, (size_t)bench_cold_ext.breaks * sizeof *bench_cold_b) == 0);
    umber_text_close(wt);

    qsort(oneshot_hot_us, ONESHOT_ROUNDS, sizeof *oneshot_hot_us, cmp_double);
    qsort(rotate_hot_us, ROTATE_ROUNDS, sizeof *rotate_hot_us, cmp_double);
    if (getenv("UMBER_TEXT_BENCH") != NULL) {
        printf("bench wrapped_paragraph: lines=%u breaks=%u cold_us=%.2f warm_us=%.3f speedup=%.1fx\n",
               bench_cold_ext.lines, bench_cold_ext.breaks, cold_avg_us, warm_avg_us,
               warm_avg_us > 0.0 ? cold_avg_us / warm_avg_us : 0.0);
        printf("bench oneshot_pressure (100_hot, 6000_transient): p50_us=%.2f p95_us=%.2f p99_us=%.2f max_us=%.2f "
               "run_nursery_resets=%llu measure_nursery_resets=%llu run_resets=%llu\n",
               percentile_sorted(oneshot_hot_us, ONESHOT_ROUNDS, 0.50),
               percentile_sorted(oneshot_hot_us, ONESHOT_ROUNDS, 0.95),
               percentile_sorted(oneshot_hot_us, ONESHOT_ROUNDS, 0.99), oneshot_hot_us[ONESHOT_ROUNDS - 1],
               (unsigned long long)st_phase_a.run_nursery_resets,
               (unsigned long long)st_phase_a.measure_nursery_resets, (unsigned long long)st_phase_a.run_cache_resets);
        printf("bench rotating_pressure (100_hot, 6400_transient): p50_us=%.2f p95_us=%.2f p99_us=%.2f max_us=%.2f "
               "run_hot_rotations=%llu run_evictions=%llu run_resets=%llu\n",
               percentile_sorted(rotate_hot_us, ROTATE_ROUNDS, 0.50),
               percentile_sorted(rotate_hot_us, ROTATE_ROUNDS, 0.95),
               percentile_sorted(rotate_hot_us, ROTATE_ROUNDS, 0.99), rotate_hot_us[ROTATE_ROUNDS - 1],
               (unsigned long long)st_phase_b.run_hot_rotations, (unsigned long long)st_phase_b.run_evictions,
               (unsigned long long)st_phase_b.run_cache_resets);
    }

    free(placed);
    umber_text_close(t);
}

static void test_sparse_atlas_dirty_and_clip_cull(const char *regular, const char *fallback) {
    /* 1. Multi-rect sparse atlas dirty bounds: distant small tile (0,0) + large tile (y>=1024) in one frame. */
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face faces[2] = {{.path = regular, .family = 0, .weight = 400},
                           {.path = fallback, .family = 1, .weight = 400}};
    umber *g = umber_open(&mb.base, faces, 2, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 1200, 1200, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_recording(g, UMBER_RECORD_DIAGNOSTICS);

    umber_command sparse_cmds[2] = {
        {.kind = UMBER_TEXT, .x = 4, .y = 4, .w = 64, .h = 32, .colour = 0xffffffffu,
         .text = "A", .length = 1, .p = {16.0f, 400.0f}},
        {.kind = UMBER_TEXT, .x = 4, .y = 40, .w = 900, .h = 900, .colour = 0xffffffffu,
         .text = "|", .length = 1, .p = {700.0f, 400.0f}},
    };
    umber_frame sparse_fr = {.commands = sparse_cmds, .count = 2};
    assert(umber_draw(g, t, &sparse_fr, rec) == 1);
    assert(mb.last_dirty_count == 2);
    for (uint32_t i = 0; i < mb.last_dirty_count; i++) {
        const int32_t *a = mb.last_dirty_rects[i];
        assert(a[2] > 0 && a[3] > 0);
        for (uint32_t j = i + 1; j < mb.last_dirty_count; j++) {
            const int32_t *b = mb.last_dirty_rects[j];
            assert(!(a[0] < b[0] + b[2] && b[0] < a[0] + a[2] && a[1] < b[1] + b[3] && b[1] < a[1] + a[3]));
        }
    }
    uint64_t bbox_bytes = (uint64_t)mb.last_dirty_bounds[2] * (uint64_t)mb.last_dirty_bounds[3];
    umber_diagnostics diag = {0};
    assert(umber_frame_diagnostics(g, rec, &diag) == 1);
    assert(diag.atlas_dirty_texels == rec->glyph_bytes);
    assert(bbox_bytes > 100000u && rec->glyph_bytes * 2u < bbox_bytes);
    printf("witness sparse_atlas_dirty: rects=%u multi_bytes=%llu bbox_bytes=%llu\n", mb.last_dirty_count,
           (unsigned long long)rec->glyph_bytes, (unsigned long long)bbox_bytes);

    /* Capacity stress: > UMBER_ATLAS_DIRTY_MAX distant shelf writes stay bounded and pairwise disjoint. */
    umber_command cap_cmds[24];
    const char *cap_glyphs[24] = {".", ",", ":", ";", "'", "`", "-", "_", "!", "|", "i", "l",
                                  "I", "1", "j", "t", "r", "f", "c", "e", "o", "a", "s", "z"};
    /* Warm wide glyphs first, then trigger distant shelf wraps in one frame to exceed UMBER_ATLAS_DIRTY_MAX. */
    umber_command warm_cmd = {.kind = UMBER_TEXT, .x = 0, .y = 0, .w = 4000, .h = 200, .colour = 0xffffffffu,
                              .text = "WWWWWWWWWWWWWWWWWWWW", .length = 20, .p = {110.0f, 400.0f}};
    umber_frame warm_fr = {.commands = &warm_cmd, .count = 1};
    assert(umber_draw(g, t, &warm_fr, rec) == 1);
    for (int i = 0; i < 24; i++) {
        cap_cmds[i] = (umber_command){
            .kind = UMBER_TEXT, .x = 0, .y = 0, .w = 200, .h = 200, .colour = 0xffffffffu,
            .text = cap_glyphs[i], .length = 1, .p = {(float)(80 + i * 2), 400.0f}};
    }
    umber_frame cap_fr = {.commands = cap_cmds, .count = 24};
    assert(umber_draw(g, t, &cap_fr, rec) == 1);
    assert(mb.last_dirty_count > 1 && mb.last_dirty_count <= UMBER_ATLAS_DIRTY_MAX);
    for (uint32_t i = 0; i < mb.last_dirty_count; i++) {
        const int32_t *a = mb.last_dirty_rects[i];
        assert(a[2] > 0 && a[3] > 0);
        for (uint32_t j = i + 1; j < mb.last_dirty_count; j++) {
            const int32_t *b = mb.last_dirty_rects[j];
            assert(!(a[0] < b[0] + b[2] && b[0] < a[0] + a[2] && a[1] < b[1] + b[3] && b[1] < a[1] + a[3]));
        }
    }

    /* 2. Clip-before-rasterize invisible glyphs: 0 atlas misses/insertions while preserving measured extents. */
    umber_target_close(t);
    umber_close(g);
    g = umber_open(&mb.base, faces, 2, why, sizeof why);
    t = umber_offscreen_target(&mb.base, 256, 256, why, sizeof why);
    assert(g != NULL && t != NULL);
    int32_t clips[2][4] = {
        {100, 100, 80, 32},
        {100, 100, 0, 32},
    };
    const char *long_str = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    const char *short_str = "ab";
    umber_command culled_cmds[6] = {
        {.kind = UMBER_TEXT, .x = -300, .y = 100, .w = 10, .h = 32, .clip = 1, .colour = 0xffffffffu,
         .text = long_str, .length = (uint32_t)strlen(long_str), .p = {16.0f, 400.0f}},
        {.kind = UMBER_TEXT, .x = 400, .y = 100, .w = 400, .h = 32, .clip = 1, .colour = 0xffffffffu,
         .text = short_str, .length = (uint32_t)strlen(short_str), .p = {17.5f, 400.0f, 1.0f}},
        {.kind = UMBER_TEXT, .x = 100, .y = -80, .w = 300, .h = 32, .clip = 1, .colour = 0xffffffffu,
         .text = "Hello\xe2\x80\xa3World", .length = 13, .p = {18.0f, 400.0f}},
        {.kind = UMBER_TEXT, .x = 100, .y = 400, .w = 300, .h = 32, .clip = 1, .colour = 0xffffffffu,
         .text = "pqrstuvwxyz", .length = 11, .p = {20.0f, 400.0f}},
        {.kind = UMBER_TEXT, .x = 100, .y = 100, .w = 5, .h = 32, .clip = 2, .colour = 0xffffffffu,
         .text = "EmptyClip", .length = 9, .p = {16.0f, 400.0f}},
        {.kind = UMBER_TEXT, .x = 100, .y = 0, .w = 500, .h = 24, .clip = 1, .colour = 0xffffffffu,
         .text = "FractionalAbove", .length = 15, .p = {14.25f, 400.0f}},
    };
    umber_frame culled_fr = {.commands = culled_cmds, .count = 6, .clips = &clips[0][0], .clip_count = 2};
    assert(umber_draw(g, t, &culled_fr, rec) == 1);
    assert(rec->atlas_misses == 0 && rec->atlas_hits == 0 && rec->glyph_bytes == 0);
    assert(rec->glyphs_drawn == 0 && mb.last_instances == 0);
    assert(rec->texts_past_box == 2);

    /* Partially visible line: only glyphs near/inside clip rasterize; distant suffix stays unrasterized. */
    const char *partial = "abcdeFGHIJKLMNOPQRSTUVWXYZ";
    int32_t left_clip[4] = {0, 0, 26, 40};
    umber_command part_cmd = {.kind = UMBER_TEXT, .x = 0, .y = 0, .w = 400, .h = 32, .clip = 1,
                              .colour = 0xffffffffu, .text = partial, .length = (uint32_t)strlen(partial),
                              .p = {16.0f, 400.0f}};
    umber_frame part_fr = {.commands = &part_cmd, .count = 1, .clips = left_clip, .clip_count = 1};
    assert(umber_draw(g, t, &part_fr, rec) == 1);
    assert(rec->glyphs_drawn >= 2 && rec->glyphs_drawn <= 4);
    assert(rec->atlas_misses >= rec->glyphs_drawn && rec->atlas_misses <= 6);
    printf("witness clip_before_rasterize: offscreen_misses=0 partial_drawn=%u partial_misses=%u/%zu\n",
           rec->glyphs_drawn, rec->atlas_misses, strlen(partial));

    free(rec);
    umber_target_close(t);
    umber_close(g);
}

int main(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "usage: %s REGULAR.ttf BOLD.ttf FALLBACK.ttf\n", argv[0]);
        return 2;
    }
    test_umber_base_arithmetic();
    test_umber_base_utf8();
    test_face_limit_and_measure(argv[1], argv[2], argv[3]);
    test_ellipsize(argv[1], argv[3]);
    test_malformed_utf8_text(argv[1], argv[3]);
    test_ellipsize_shaping_failures(argv[1]);
    test_text_numeric_domain(argv[1], argv[2]);
    test_mock_lenses_and_clipped_glyph_pixels(argv[1]);
    test_atlas_pinned_region_retry(argv[1]);
    test_fractional_scale(argv[1]);
    test_sized_lru_and_long_text(argv[1]);
    test_run_keys(argv[1]);
    test_run_cache_fallback_weight(argv[1], argv[3]);
    test_measure_cache_parity_and_truncation(argv[1], argv[2], argv[3]);
    test_sparse_atlas_dirty_and_clip_cull(argv[1], argv[3]);
    test_generational_cache_pressure_and_benchmark(argv[1], argv[3]);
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
