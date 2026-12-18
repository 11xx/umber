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

hb_bool_t __real_hb_shape_full(hb_font_t *font, hb_buffer_t *buffer, const hb_feature_t *features, unsigned count,
                               const char *const *shapers);
hb_bool_t __wrap_hb_shape_full(hb_font_t *font, hb_buffer_t *buffer, const hb_feature_t *features, unsigned count,
                               const char *const *shapers) {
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
    float last_text_inv_gamma;
    float last_text_contrast;
} mock_backend;

static int mock_image(umber_backend *b, uint32_t slot, int w, int h, const uint8_t *rgba) {
    return 1;
}
static void mock_drop(umber_backend *b, uint32_t slot) {}
static umber_target *mock_offscreen(umber_backend *b, int w, int h, int bg, char *why, size_t n) {
    umber_target *t = calloc(1, sizeof *t);
    t->backend = b;
    t->background = bg;
    return t;
}
static int mock_resize(umber_target *t, int w, int h) {
    return 1;
}
static void mock_size(const umber_target *t, int *w, int *h) {
    *w = 256;
    *h = 256;
}
static void mock_capture(umber_target *t) {}
static int mock_captured(const umber_target *t, int *w, int *h) {
    return 0;
}
static int mock_read(umber_target *t, uint8_t *rgba, size_t cap) {
    return 0;
}
static int mock_done(umber_target *t) {
    return 0;
}
static void mock_close_target(umber_target *t) {
    free(t);
}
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
    m->last_text_inv_gamma = plan->text_inv_gamma;
    m->last_text_contrast = plan->text_contrast;
    m->last_takes = 0;
    for (uint32_t i = 0; i < plan->op_count; i++) {
        if (plan->ops[i].kind == UMBER_OP_TAKE) {
            m->last_takes++;
        }
    }
    return UMBER_FRAME_DRAWN;
}
static int mock_apart(umber_backend *b) {
    return 0;
}
static int mock_lost(umber_backend *b) {
    return 0;
}
static int mock_ready(umber_target *t) {
    return 1;
}
static int mock_finish(umber_backend *b, umber_record *rec) {
    return 1;
}
static uint64_t mock_memory(umber_backend *b) {
    return 0;
}
static const char *mock_error(umber_backend *b) {
    return "";
}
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
        {.kind = UMBER_TEXT,
         .element = 20,
         .clip = 1,
         .x = 10,
         .y = 10,
         .w = 100,
         .h = 20,
         .colour = 0xffffffffu,
         .p = {16.0f, 400.0f, 0.0f},
         .ref = 0,
         .length = 4,
         .text = word},
    };
    umber_frame frame = {
        .commands = cmds, .count = 3, .clips = clips, .clip_count = 1, .lenses = &lens, .lens_count = 1};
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
    umber_command frac_cmd = {.kind = UMBER_TEXT,
                              .element = 25,
                              .x = 10.25f,
                              .y = 10.0f,
                              .w = 40,
                              .h = 20,
                              .colour = 0xffffffffu,
                              .p = {12.5f, 400.0f, 0.0f},
                              .ref = 0,
                              .length = 1,
                              .text = "M"};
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
        umber_command tc = {.kind = UMBER_TEXT,
                            .element = 30,
                            .x = 0,
                            .y = 0,
                            .w = 2000,
                            .h = 200,
                            .colour = 0xffffffffu,
                            .p = {(float)px, 400.0f, 0.0f},
                            .ref = 0,
                            .length = 63,
                            .text = big};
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

static void test_atlas_pinned_region_retry(const char *regular, bool quarter) {
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face face = {.path = regular};
    umber *g = umber_open(&mb.base, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 256, 256, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_set_text_quarter(g, quarter);
    /* These glyphs need the large region, which fits two at a time. */
    umber_command c = {
        .kind = UMBER_TEXT, .w = 2000, .h = 1200, .colour = 0xffffffffu, .text = "HM", .length = 2, .p = {800, 400}};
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
    umber_command c = {.kind = UMBER_TEXT,
                       .x = 10.25f,
                       .y = 10.25f,
                       .h = 40,
                       .colour = 0xffffffffu,
                       .length = 4,
                       .text = "MMMM",
                       .p = {12, 400}};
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
        assert(
            umber_ellipsize(g, c.text, c.length, c.p[0], 400, 0, c.w, UMBER_ELLIPSIZE_END, fit, sizeof fit, &fitted));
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
    umber_command c = {.kind = UMBER_TEXT, .w = 1024, .h = 32, .colour = 0xffffffffu, .text = mono, .p = {9, 400}};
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
    umber_command c = {
        .kind = UMBER_TEXT, .w = 200, .h = 120, .colour = 0xffffffffu, .text = "😀", .length = 4, .p = {47.99f, 400}};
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
        assert(
            umber_ellipsize(g, c.text, c.length, c.p[0], 400, 0, c.w, UMBER_ELLIPSIZE_END, fit, sizeof fit, &fitted));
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
    umber_command c = {.kind = UMBER_TEXT,
                       .w = 1024,
                       .h = 160,
                       .colour = 0xffffffffu,
                       .text = text,
                       .length = sizeof text - 1,
                       .p = {23.5f, 400}};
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
    umber_command c = {.kind = UMBER_TEXT,
                       .w = 100000,
                       .h = 32,
                       .colour = 0xffffffffu,
                       .length = sizeof line,
                       .text = line,
                       .p = {16, 400}};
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
    umber_command c = {
        .kind = UMBER_TEXT, .w = 100, .h = 32, .colour = 0xffffffffu, .length = 4, .text = bytes, .p = {16, 400}};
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
    umber_command c = {.kind = UMBER_TEXT,
                       .w = 200,
                       .h = 32,
                       .colour = 0xffffffffu,
                       .length = sizeof text - 1,
                       .text = text,
                       .p = {16.0f, 400.0f}};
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

static void check_uax29_grapheme_breaks(const char *utf8, size_t len, const size_t *breaks, size_t break_count) {
    assert(break_count >= 1u && breaks[0] == 0u && breaks[break_count - 1u] == len);
    char *buf = len > 0u ? malloc(len) : NULL;
    assert(len == 0u || buf != NULL);
    if (len > 0u) {
        memcpy(buf, utf8, len);
    }
    const char *s = len > 0u ? buf : "";

    size_t pos = 0u;
    for (size_t i = 1u; i < break_count; i++) {
        size_t nxt = umber_grapheme_next(s, len, pos);
        assert(nxt == breaks[i]);
        pos = nxt;
    }
    assert(umber_grapheme_next(s, len, len) == len);
    assert(umber_grapheme_next(s, len, len + 5u) == len);

    pos = len;
    for (size_t i = break_count - 1u; i > 0u; i--) {
        size_t prv = umber_grapheme_prev(s, len, pos);
        assert(prv == breaks[i - 1u]);
        pos = prv;
    }
    assert(umber_grapheme_prev(s, len, 0u) == 0u);
    if (break_count > 1u) {
        assert(umber_grapheme_prev(s, len, len + 7u) == breaks[break_count - 2u]);
    }

    for (size_t i = 0u; i + 1u < break_count; i++) {
        size_t cs = breaks[i];
        size_t ce = breaks[i + 1u];
        for (size_t b = cs; b < ce; b++) {
            assert(umber_grapheme_snap(s, len, b) == cs);
            assert(umber_grapheme_snap(s, len, umber_grapheme_snap(s, len, b)) == cs);
            assert(umber_grapheme_next(s, len, b) == ce);
            if (b > cs) {
                assert(umber_grapheme_prev(s, len, b) == cs);
            } else if (i > 0u) {
                assert(umber_grapheme_prev(s, len, b) == breaks[i - 1u]);
            } else {
                assert(umber_grapheme_prev(s, len, b) == 0u);
            }
            size_t ws = SIZE_MAX, we = SIZE_MAX;
            umber_word_bounds(s, len, b, &ws, &we);
            assert(ws <= cs && ce <= we && we <= len);
            assert(umber_grapheme_snap(s, len, ws) == ws);
            assert(umber_grapheme_snap(s, len, we) == we);
            size_t wn = umber_word_next(s, len, b);
            assert(wn > b && wn <= len && umber_grapheme_snap(s, len, wn) == wn);
            size_t wp = umber_word_prev(s, len, b);
            assert(b == 0u ? wp == 0u : (wp < b && umber_grapheme_snap(s, len, wp) == wp));
        }
    }
    assert(umber_grapheme_snap(s, len, len) == len);
    assert(umber_grapheme_snap(s, len, len + 3u) == len);
    free(buf);
}

static void check_uax29_word_runs(const char *utf8, size_t len, const size_t *starts, const size_t *ends,
                                  const bool *is_space, size_t run_count) {
    char *buf = malloc(len);
    assert(buf != NULL);
    memcpy(buf, utf8, len);

    for (size_t i = 0u; i < run_count; i++) {
        size_t rs = starts[i];
        size_t re = ends[i];
        size_t exp_next = (is_space[i] && i + 1u < run_count) ? ends[i + 1u] : re;
        for (size_t b = rs; b < re; b++) {
            size_t s = SIZE_MAX, e = SIZE_MAX;
            umber_word_bounds(buf, len, b, &s, &e);
            assert(s == rs && e == re);
            assert(umber_word_next(buf, len, b) == exp_next);

            size_t snapped = umber_grapheme_snap(buf, len, b);
            size_t exp_prev = 0u;
            if (b == 0u) {
                exp_prev = 0u;
            } else if (snapped > rs || b > snapped) {
                if (is_space[i] && i > 0u) {
                    exp_prev = starts[i - 1u];
                } else {
                    exp_prev = rs;
                }
            } else {
                assert(i > 0u);
                if (is_space[i - 1u] && i >= 2u) {
                    exp_prev = starts[i - 2u];
                } else {
                    exp_prev = starts[i - 1u];
                }
            }
            assert(umber_word_prev(buf, len, b) == exp_prev);
        }
    }

    size_t s = 99u, e = 99u;
    umber_word_bounds(buf, len, len, &s, &e);
    assert(s == len && e == len);
    umber_word_bounds(buf, len, len + 9u, &s, &e);
    assert(s == len && e == len);
    assert(umber_word_next(buf, len, len) == len);
    assert(umber_word_next(buf, len, len + 4u) == len);
    size_t exp_end_prev =
        (run_count >= 2u && is_space[run_count - 1u]) ? starts[run_count - 2u] : starts[run_count - 1u];
    assert(umber_word_prev(buf, len, len) == exp_end_prev);
    assert(umber_word_prev(buf, len, len + 4u) == exp_end_prev);
    free(buf);
}

static void test_uax29_grapheme_and_word_boundaries(void) {
    /* NULL, empty, and optional out-pointer edge cases. */
    assert(umber_grapheme_next(NULL, 0u, 0u) == 0u);
    assert(umber_grapheme_next(NULL, 8u, 2u) == 8u);
    assert(umber_grapheme_prev(NULL, 8u, 2u) == 0u);
    assert(umber_grapheme_snap(NULL, 8u, 2u) == 0u);
    assert(umber_word_next(NULL, 0u, 0u) == 0u);
    assert(umber_word_next(NULL, 8u, 2u) == 8u);
    assert(umber_word_prev(NULL, 8u, 2u) == 0u);
    assert(umber_grapheme_next("", 0u, 0u) == 0u);
    assert(umber_grapheme_prev("", 0u, 0u) == 0u);
    assert(umber_grapheme_snap("", 0u, 0u) == 0u);
    assert(umber_word_next("", 0u, 0u) == 0u);
    assert(umber_word_prev("", 0u, 0u) == 0u);

    size_t ws = 99u, we = 99u;
    umber_word_bounds(NULL, 0u, 0u, &ws, &we);
    assert(ws == 0u && we == 0u);
    umber_word_bounds(NULL, 5u, 1u, &ws, &we);
    assert(ws == 0u && we == 0u);
    umber_word_bounds("hi", 2u, 2u, &ws, &we);
    assert(ws == 2u && we == 2u);
    umber_word_bounds("hi", 2u, 0u, NULL, &we);
    assert(we == 2u);
    umber_word_bounds("hi", 2u, 0u, &ws, NULL);
    assert(ws == 0u);

    /* ASCII and CRLF / control breaks. */
    const char ascii[] = "abc";
    const size_t b_ascii[] = {0u, 1u, 2u, 3u};
    check_uax29_grapheme_breaks(ascii, 3u, b_ascii, 4u);

    const char crlf[] = "a\r\nb\n\r\r\xCC\x81";
    const size_t b_crlf[] = {0u, 1u, 3u, 4u, 5u, 6u, 7u, 9u};
    check_uax29_grapheme_breaks(crlf, sizeof crlf - 1u, b_crlf, sizeof b_crlf / sizeof *b_crlf);

    /* Latin combining accents (single and stacked marks). */
    const char accents[] = "cafe\xCC\x81"
                           "a\xCC\x81\xCC\x82";
    const size_t b_accents[] = {0u, 1u, 2u, 3u, 6u, 11u};
    check_uax29_grapheme_breaks(accents, sizeof accents - 1u, b_accents, sizeof b_accents / sizeof *b_accents);

    /* ZWJ family emoji, rainbow flag, skin-tone astronaut, heart on fire, and non-ExtPict ZWJ break. */
    const char zwj[] = "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7\xE2\x80\x8D\xF0\x9F"
                       "\x91\xA6"
                       "\xF0\x9F\x8F\xB3\xEF\xB8\x8F\xE2\x80\x8D\xF0\x9F\x8C\x88"
                       "\xF0\x9F\x91\xA9\xF0\x9F\x8F\xBD\xE2\x80\x8D\xF0\x9F\x9A\x80"
                       "\xE2\x9D\xA4\xEF\xB8\x8F\xE2\x80\x8D\xF0\x9F\x94\xA5";
    const size_t b_zwj[] = {0u, 25u, 39u, 54u, 67u};
    check_uax29_grapheme_breaks(zwj, sizeof zwj - 1u, b_zwj, sizeof b_zwj / sizeof *b_zwj);

    const char non_pic_zwj[] = "a\xE2\x80\x8D\xF0\x9F\x98\x80";
    const size_t b_non_pic[] = {0u, 4u, 8u};
    check_uax29_grapheme_breaks(non_pic_zwj, sizeof non_pic_zwj - 1u, b_non_pic, sizeof b_non_pic / sizeof *b_non_pic);

    /* Regional flag pairs (BR + US + trailing lone RI). */
    const char flags[] = "\xF0\x9F\x87\xA7\xF0\x9F\x87\xB7\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8\xF0\x9F\x87\xA7";
    const size_t b_flags[] = {0u, 8u, 16u, 20u};
    check_uax29_grapheme_breaks(flags, sizeof flags - 1u, b_flags, sizeof b_flags / sizeof *b_flags);

    /* Hangul Jamo L+V+T, LV+T, and precomposed syllables. */
    const char hangul[] = "\xE1\x84\x80\xE1\x85\xA1\xE1\x86\xA8"
                          "\xEA\xB0\x80\xE1\x86\xA8"
                          "\xED\x95\x9C\xEA\xB8\x80";
    const size_t b_hangul[] = {0u, 9u, 15u, 18u, 21u};
    check_uax29_grapheme_breaks(hangul, sizeof hangul - 1u, b_hangul, sizeof b_hangul / sizeof *b_hangul);

    /* Thai combining marks: ก็ (1), ผู้ (1), ไทย (3), กรุงเทพฯ (7), คำ (1 via U+0E33 SpacingMark). */
    const char thai_ko[] = "\xE0\xB8\x81\xE0\xB9\x87";
    const size_t b_thai_ko[] = {0u, 6u};
    check_uax29_grapheme_breaks(thai_ko, sizeof thai_ko - 1u, b_thai_ko, 2u);

    const char thai_phu[] = "\xE0\xB8\x9C\xE0\xB8\xB9\xE0\xB9\x89";
    const size_t b_thai_phu[] = {0u, 9u};
    check_uax29_grapheme_breaks(thai_phu, sizeof thai_phu - 1u, b_thai_phu, 2u);

    const char thai_word[] = "\xE0\xB9\x84\xE0\xB8\x97\xE0\xB8\xA2";
    const size_t b_thai_word[] = {0u, 3u, 6u, 9u};
    check_uax29_grapheme_breaks(thai_word, sizeof thai_word - 1u, b_thai_word, 4u);

    const char thai_bkk[] = "\xE0\xB8\x81\xE0\xB8\xA3\xE0\xB8\xB8\xE0\xB8\x87\xE0\xB9\x80\xE0\xB8\x97\xE0\xB8\x9E"
                            "\xE0\xB8\xAF";
    const size_t b_thai_bkk[] = {0u, 3u, 9u, 12u, 15u, 18u, 21u, 24u};
    check_uax29_grapheme_breaks(thai_bkk, sizeof thai_bkk - 1u, b_thai_bkk, sizeof b_thai_bkk / sizeof *b_thai_bkk);

    const char thai_kham[] = "\xE0\xB8\x84\xE0\xB8\xB3";
    const size_t b_thai_kham[] = {0u, 6u};
    check_uax29_grapheme_breaks(thai_kham, sizeof thai_kham - 1u, b_thai_kham, 2u);

    /* Devanagari GB9c conjunct (नमस्ते = न + म + स्ते) and SpacingMark (का). */
    const char devanagari[] = "\xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D\xE0\xA4\xA4\xE0\xA5\x87"
                              "\xE0\xA4\x95\xE0\xA4\xBE";
    const size_t b_dev[] = {0u, 3u, 6u, 18u, 24u};
    check_uax29_grapheme_breaks(devanagari, sizeof devanagari - 1u, b_dev, sizeof b_dev / sizeof *b_dev);

    /* Arabic harakat + Prepend (U+0600 + Arabic digit 1). */
    const char arabic[] = "\xD9\x85\xD9\x8E\xD8\xB1\xD9\x92\xD8\x80\xD9\xA1";
    const size_t b_arabic[] = {0u, 4u, 8u, 12u};
    check_uax29_grapheme_breaks(arabic, sizeof arabic - 1u, b_arabic, sizeof b_arabic / sizeof *b_arabic);

    /* Japanese/CJK graphemes including NFD voiced kana mark (か + U+3099). */
    const char jp[] = "\xE6\x9D\xB1\xE4\xBA\xAC\xE3\x80\x81\xE3\x81\x8B\xE3\x82\x99\xE3\x82\xAB\xE3\x82\xBF";
    const size_t b_jp[] = {0u, 3u, 6u, 9u, 15u, 18u, 21u};
    check_uax29_grapheme_breaks(jp, sizeof jp - 1u, b_jp, sizeof b_jp / sizeof *b_jp);
    const size_t jp_ws[] = {0u, 6u, 9u, 15u};
    const size_t jp_we[] = {6u, 9u, 15u, 21u};
    const bool jp_sp[] = {false, false, false, false};
    check_uax29_word_runs(jp, sizeof jp - 1u, jp_ws, jp_we, jp_sp, 4u);

    /* Valid 3-byte U+FFFD alongside invalid/overlong/surrogate/truncated UTF-8 bytes. */
    const char bad[] = "A\xEF\xBF\xBD\x80\xFF\xC0\xAF\xED\xA0\x80\xF0\x9F\x80"
                       "B\xCC\x81";
    const size_t b_bad[] = {0u, 1u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 17u};
    check_uax29_grapheme_breaks(bad, sizeof bad - 1u, b_bad, sizeof b_bad / sizeof *b_bad);

    /* Prose word boundaries: contractions (ASCII ' and U+2019), decimals, ellipsis, identifiers, leading/trailing spaces. */
    const char prose[] = "  don't can\xE2\x80\x99t 3.14 foo...bar foo_bar  ";
    const size_t p_starts[] = {0u, 2u, 7u, 8u, 15u, 16u, 20u, 21u, 24u, 27u, 30u, 31u, 38u};
    const size_t p_ends[] = {2u, 7u, 8u, 15u, 16u, 20u, 21u, 24u, 27u, 30u, 31u, 38u, 40u};
    const bool p_space[] = {true, false, true, false, true, false, true, false, false, false, true, false, true};
    assert(sizeof prose - 1u == 40u);
    check_uax29_word_runs(prose, sizeof prose - 1u, p_starts, p_ends, p_space, sizeof p_starts / sizeof *p_starts);

    /* Edge apostrophes/dots do not join across spaces or string ends. */
    const char edge_punct[] = "'a b' .5 5.";
    const size_t ep_starts[] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u};
    const size_t ep_ends[] = {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u};
    const bool ep_space[] = {false, false, true, false, false, true, false, false, true, false, false};
    check_uax29_word_runs(edge_punct, sizeof edge_punct - 1u, ep_starts, ep_ends, ep_space,
                          sizeof ep_starts / sizeof *ep_starts);

    /* Multilingual word runs: accented Latin, Thai, CJK + punctuation, Cyrillic, Arabic, emoji flags + ZWJ family. */
    const char multi[] = "cafe\xCC\x81 "
                         "\xE0\xB8\x81\xE0\xB8\xA3\xE0\xB8\xB8\xE0\xB8\x87\xE0\xB9\x80\xE0\xB8\x97\xE0\xB8\x9E\xE0\xB8"
                         "\xAF "
                         "\xE6\x9D\xB1\xE4\xBA\xAC\xE3\x80\x81\xE5\xA4\xA7\xE9\x98\xAA "
                         "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 "
                         "\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 "
                         "\xF0\x9F\x87\xA7\xF0\x9F\x87\xB7\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8"
                         "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7\xE2\x80\x8D\xF0\x9F"
                         "\x91\xA6";
    const size_t m_starts[] = {0u, 6u, 7u, 31u, 32u, 38u, 41u, 47u, 48u, 60u, 61u, 71u, 72u, 80u, 88u};
    const size_t m_ends[] = {6u, 7u, 31u, 32u, 38u, 41u, 47u, 48u, 60u, 61u, 71u, 72u, 80u, 88u, 113u};
    const bool m_space[] = {false, true, false, true, false, false, false, true,
                            false, true, false, true, false, false, false};
    assert(sizeof multi - 1u == 113u);
    check_uax29_word_runs(multi, sizeof multi - 1u, m_starts, m_ends, m_space, sizeof m_starts / sizeof *m_starts);

    /* Long string > 100 KB (O(1) stack, no arbitrary cap) + 5,001-byte single grapheme cluster. */
    const char unit[] = "e\xCC\x81 \xE0\xB8\x81\xE0\xB9\x87 ";
    size_t unit_len = sizeof unit - 1u;
    size_t reps = 11000u;
    size_t total = reps * unit_len;
    assert(total > 100000u);
    char *big = malloc(total);
    assert(big != NULL);
    for (size_t i = 0u; i < reps; i++) {
        memcpy(big + i * unit_len, unit, unit_len);
    }
    size_t pos = 0u, gcount = 0u;
    while (pos < total) {
        size_t nxt = umber_grapheme_next(big, total, pos);
        assert(nxt > pos && nxt <= total);
        pos = nxt;
        gcount++;
    }
    assert(gcount == reps * 4u);
    size_t gback = 0u;
    while (pos > 0u) {
        size_t prv = umber_grapheme_prev(big, total, pos);
        assert(prv < pos);
        pos = prv;
        gback++;
    }
    assert(gback == gcount);
    size_t wfwd = 0u;
    while (pos < total) {
        size_t nxt = umber_word_next(big, total, pos);
        assert(nxt > pos && nxt <= total);
        pos = nxt;
        wfwd++;
    }
    assert(wfwd == reps * 2u + 1u);
    size_t wbwd = 0u;
    while (pos > 0u) {
        size_t prv = umber_word_prev(big, total, pos);
        assert(prv < pos);
        pos = prv;
        wbwd++;
    }
    assert(wbwd == reps * 2u);
    free(big);

    size_t huge_cluster_len = 1u + 2500u * 2u;
    char *huge_cluster = malloc(huge_cluster_len);
    assert(huge_cluster != NULL);
    huge_cluster[0] = 'a';
    for (size_t i = 0u; i < 2500u; i++) {
        huge_cluster[1u + i * 2u] = (char)0xCC;
        huge_cluster[2u + i * 2u] = (char)0x81;
    }
    assert(umber_grapheme_next(huge_cluster, huge_cluster_len, 0u) == huge_cluster_len);
    assert(umber_grapheme_snap(huge_cluster, huge_cluster_len, 2500u) == 0u);
    assert(umber_grapheme_prev(huge_cluster, huge_cluster_len, huge_cluster_len) == 0u);
    umber_word_bounds(huge_cluster, huge_cluster_len, 2500u, &ws, &we);
    assert(ws == 0u && we == huge_cluster_len);
    free(huge_cluster);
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
        {"\x80"
         "A",
         2u},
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
        umber_command cmd = {.kind = UMBER_TEXT,
                             .w = 200,
                             .h = 32,
                             .colour = 0xffffffffu,
                             .length = samples[i].len,
                             .text = buf,
                             .p = {16.0f, 400.0f}};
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
        umber_command kc = {.kind = UMBER_TEXT,
                            .w = kl.width,
                            .h = 40.0f,
                            .colour = 0xffffffffu,
                            .length = (uint32_t)strlen(kern_line),
                            .text = kern_line,
                            .p = {20.5f, 400.0f}};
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
            int n = snprintf(transient, sizeof transient, "stream[%05d] transient payload token-%d delta-%d value=%d",
                             seq, seq * 3, seq % 97, seq * 7);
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
               (unsigned long long)st_phase_a.run_nursery_resets, (unsigned long long)st_phase_a.measure_nursery_resets,
               (unsigned long long)st_phase_a.run_cache_resets);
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
        {.kind = UMBER_TEXT,
         .x = 4,
         .y = 4,
         .w = 64,
         .h = 32,
         .colour = 0xffffffffu,
         .text = "A",
         .length = 1,
         .p = {16.0f, 400.0f}},
        {.kind = UMBER_TEXT,
         .x = 4,
         .y = 40,
         .w = 900,
         .h = 900,
         .colour = 0xffffffffu,
         .text = "|",
         .length = 1,
         .p = {700.0f, 400.0f}},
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
    umber_command warm_cmd = {.kind = UMBER_TEXT,
                              .x = 0,
                              .y = 0,
                              .w = 4000,
                              .h = 200,
                              .colour = 0xffffffffu,
                              .text = "WWWWWWWWWWWWWWWWWWWW",
                              .length = 20,
                              .p = {110.0f, 400.0f}};
    umber_frame warm_fr = {.commands = &warm_cmd, .count = 1};
    assert(umber_draw(g, t, &warm_fr, rec) == 1);
    for (int i = 0; i < 24; i++) {
        cap_cmds[i] = (umber_command){.kind = UMBER_TEXT,
                                      .x = 0,
                                      .y = 0,
                                      .w = 200,
                                      .h = 200,
                                      .colour = 0xffffffffu,
                                      .text = cap_glyphs[i],
                                      .length = 1,
                                      .p = {(float)(80 + i * 2), 400.0f}};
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
        {.kind = UMBER_TEXT,
         .x = -300,
         .y = 100,
         .w = 10,
         .h = 32,
         .clip = 1,
         .colour = 0xffffffffu,
         .text = long_str,
         .length = (uint32_t)strlen(long_str),
         .p = {16.0f, 400.0f}},
        {.kind = UMBER_TEXT,
         .x = 400,
         .y = 100,
         .w = 400,
         .h = 32,
         .clip = 1,
         .colour = 0xffffffffu,
         .text = short_str,
         .length = (uint32_t)strlen(short_str),
         .p = {17.5f, 400.0f, 1.0f}},
        {.kind = UMBER_TEXT,
         .x = 100,
         .y = -80,
         .w = 300,
         .h = 32,
         .clip = 1,
         .colour = 0xffffffffu,
         .text = "Hello\xe2\x80\xa3World",
         .length = 13,
         .p = {18.0f, 400.0f}},
        {.kind = UMBER_TEXT,
         .x = 100,
         .y = 400,
         .w = 300,
         .h = 32,
         .clip = 1,
         .colour = 0xffffffffu,
         .text = "pqrstuvwxyz",
         .length = 11,
         .p = {20.0f, 400.0f}},
        {.kind = UMBER_TEXT,
         .x = 100,
         .y = 100,
         .w = 5,
         .h = 32,
         .clip = 2,
         .colour = 0xffffffffu,
         .text = "EmptyClip",
         .length = 9,
         .p = {16.0f, 400.0f}},
        {.kind = UMBER_TEXT,
         .x = 100,
         .y = 0,
         .w = 500,
         .h = 24,
         .clip = 1,
         .colour = 0xffffffffu,
         .text = "FractionalAbove",
         .length = 15,
         .p = {14.25f, 400.0f}},
    };
    umber_frame culled_fr = {.commands = culled_cmds, .count = 6, .clips = &clips[0][0], .clip_count = 2};
    assert(umber_draw(g, t, &culled_fr, rec) == 1);
    assert(rec->atlas_misses == 0 && rec->atlas_hits == 0 && rec->glyph_bytes == 0);
    assert(rec->glyphs_drawn == 0 && mb.last_instances == 0);
    assert(rec->texts_past_box == 2);

    /* Partially visible line: only glyphs near/inside clip rasterize; distant suffix stays unrasterized. */
    const char *partial = "abcdeFGHIJKLMNOPQRSTUVWXYZ";
    int32_t left_clip[4] = {0, 0, 26, 40};
    umber_command part_cmd = {.kind = UMBER_TEXT,
                              .x = 0,
                              .y = 0,
                              .w = 400,
                              .h = 32,
                              .clip = 1,
                              .colour = 0xffffffffu,
                              .text = partial,
                              .length = (uint32_t)strlen(partial),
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

static const char *find_first_font(const char *env_name, const char *const *candidates, size_t count) {
    const char *env = env_name != NULL ? getenv(env_name) : NULL;
    if (env != NULL && env[0] != '\0') {
        FILE *f = fopen(env, "rb");
        if (f != NULL) {
            fclose(f);
            return env;
        }
    }
    for (size_t i = 0; i < count; i++) {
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

static const char *find_thai_font(void) {
    static const char *const candidates[] = {
        "/usr/share/fonts/noto/NotoSansThai-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSansThai-Regular.ttf",
        "/usr/share/fonts/google-noto/NotoSansThai-Regular.ttf",
        "/usr/share/fonts/noto/NotoSerifThai-Regular.ttf",
        "/usr/share/fonts/truetype/tlwg/Garuda.ttf",
    };
    return find_first_font("UMBER_TEST_THAI_FONT", candidates, sizeof candidates / sizeof *candidates);
}

static const char *find_cjk_font(void) {
    static const char *const candidates[] = {
        "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/noto-cjk/NotoSerifCJK-Regular.ttc",
    };
    return find_first_font("UMBER_TEST_CJK_FONT", candidates, sizeof candidates / sizeof *candidates);
}

static const char *find_arabic_font(void) {
    static const char *const candidates[] = {
        "/usr/share/fonts/noto/NotoSansArabic-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSansArabic-Regular.ttf",
        "/usr/share/fonts/noto/NotoNaskhArabic-Regular.ttf",
    };
    return find_first_font("UMBER_TEST_ARABIC_FONT", candidates, sizeof candidates / sizeof *candidates);
}

static const char *find_hebrew_font(void) {
    static const char *const candidates[] = {
        "/usr/share/fonts/noto/NotoSansHebrew-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSansHebrew-Regular.ttf",
        "/usr/share/fonts/noto/NotoSerifHebrew-Regular.ttf",
    };
    return find_first_font("UMBER_TEST_HEBREW_FONT", candidates, sizeof candidates / sizeof *candidates);
}

static const char *find_devanagari_font(void) {
    static const char *const candidates[] = {
        "/usr/share/fonts/noto/NotoSansDevanagari-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSansDevanagari-Regular.ttf",
        "/usr/share/fonts/noto/NotoSerifDevanagari-Regular.ttf",
    };
    return find_first_font("UMBER_TEST_DEVANAGARI_FONT", candidates, sizeof candidates / sizeof *candidates);
}

static const char *find_symbols_font(void) {
    static const char *const candidates[] = {
        "/usr/share/fonts/noto/NotoSansSymbols2-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSansSymbols2-Regular.ttf",
        "/usr/share/fonts/noto/NotoSansSymbols-Regular.ttf",
    };
    return find_first_font("UMBER_TEST_SYMBOLS_FONT", candidates, sizeof candidates / sizeof *candidates);
}

static const char *find_emoji_font(void) {
    static const char *const candidates[] = {
        "/usr/share/fonts/noto/NotoColorEmoji.ttf",
        "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf",
    };
    return find_first_font("UMBER_TEST_COLOUR_FONT", candidates, sizeof candidates / sizeof *candidates);
}

static void assert_ltr_geometry_roundtrip(umber *g, const char *text, uint32_t len, float size, int weight,
                                          uint32_t family, const uint32_t *bounds, size_t nbounds, float width_tol) {
    assert(nbounds >= 2 && bounds[0] == 0 && bounds[nbounds - 1] == len);
    umber_extent ext = umber_measure(g, text, len, size, weight, family, 0.0f, NULL, 0);
    assert(ext.lines == 1 && ext.line > 0.0f);

    float prev_x = -1.0f;
    for (size_t i = 0; i < nbounds; i++) {
        umber_text_caret_rect cr = {-1.0f, -1.0f, -1.0f};
        assert(umber_text_caret(g, text, len, size, weight, family, bounds[i], &cr));
        assert(cr.y == 0.0f && fabsf(cr.height - ext.line) < 1e-4f);
        if (i == 0) {
            assert(cr.x == 0.0f);
        } else {
            assert(cr.x > prev_x);
        }
        umber_text_hit_result hr = {UINT32_MAX, -1.0f, false};
        assert(umber_text_hit(g, text, len, size, weight, family, cr.x, &hr));
        assert(hr.byte_offset == bounds[i] && fabsf(hr.caret_x - cr.x) < 1e-4f);
        if (i > 0) {
            float x0 = prev_x;
            float x1 = cr.x;
            umber_text_hit_result hl = {UINT32_MAX, -1.0f, true};
            umber_text_hit_result ht = {UINT32_MAX, -1.0f, false};
            assert(umber_text_hit(g, text, len, size, weight, family, x0 + 0.25f * (x1 - x0), &hl));
            assert(hl.byte_offset == bounds[i - 1] && !hl.trailing && fabsf(hl.caret_x - x0) < 1e-4f);
            assert(umber_text_hit(g, text, len, size, weight, family, x0 + 0.75f * (x1 - x0), &ht));
            assert(ht.byte_offset == bounds[i] && ht.trailing && fabsf(ht.caret_x - x1) < 1e-4f);
        }
        prev_x = cr.x;
    }
    assert(fabsf(prev_x - ext.width) <= width_tol);

    umber_text_hit_result h_left = {UINT32_MAX, -1.0f, true};
    umber_text_hit_result h_right = {UINT32_MAX, -1.0f, false};
    assert(umber_text_hit(g, text, len, size, weight, family, -25.0f, &h_left));
    assert(h_left.byte_offset == 0 && h_left.caret_x == 0.0f && !h_left.trailing);
    assert(umber_text_hit(g, text, len, size, weight, family, prev_x + 25.0f, &h_right));
    assert(h_right.byte_offset == len && fabsf(h_right.caret_x - prev_x) < 1e-4f && h_right.trailing);

    umber_text_sel_rect full[4];
    uint32_t nfull = umber_text_selection_rects(g, text, len, size, weight, family, 0, len, full, 4);
    assert(nfull == 1);
    assert(full[0].x == 0.0f && full[0].y == 0.0f && fabsf(full[0].width - prev_x) < 1e-3f &&
           fabsf(full[0].height - ext.line) < 1e-4f);
    assert(fabsf(full[0].width - ext.width) <= width_tol);
}

static void test_text_geometry_queries(const char *regular, const char *bold, const char *fallback) {
    char why[256] = "";
    umber_face faces[] = {
        {.path = regular, .family = 0, .weight = 400, .group = 0},
        {.path = bold, .family = 0, .weight = 700, .group = 0},
        {.path = fallback, .family = 1, .weight = 400, .group = 0},
    };
    umber *g = umber_open(NULL, faces, 3, why, sizeof why);
    assert(g != NULL);

    /* Invalid arguments and domain guards. */
    umber_text_hit_result hr = {0};
    umber_text_caret_rect cr = {0};
    umber_text_sel_rect sr[4];
    assert(!umber_text_hit(NULL, "a", 1, 16.0f, 400, 0, 0.0f, &hr));
    assert(!umber_text_hit(g, "a", 1, 16.0f, 400, 0, 0.0f, NULL));
    assert(!umber_text_hit(g, NULL, 1, 16.0f, 400, 0, 0.0f, &hr));
    assert(!umber_text_hit(g, "a", 1, 0.0f, 400, 0, 0.0f, &hr));
    assert(!umber_text_hit(g, "a", 1, -4.0f, 400, 0, 0.0f, &hr));
    assert(!umber_text_hit(g, "a", 1, NAN, 400, 0, 0.0f, &hr));
    assert(!umber_text_hit(g, "a", 1, INFINITY, 400, 0, 0.0f, &hr));
    assert(!umber_text_hit(g, "a", 1, 16.0f, 400, 0, NAN, &hr));
    assert(!umber_text_hit(g, "a", 1, 16.0f, 400, 0, INFINITY, &hr));
    assert(!umber_text_hit(g, "a", 1, 16.0f, 400, 0, -INFINITY, &hr));
    assert(!umber_text_caret(NULL, "a", 1, 16.0f, 400, 0, 0, &cr));
    assert(!umber_text_caret(g, "a", 1, 16.0f, 400, 0, 0, NULL));
    assert(!umber_text_caret(g, NULL, 1, 16.0f, 400, 0, 0, &cr));
    assert(!umber_text_caret(g, "a", 1, 0.0f, 400, 0, 0, &cr));
    assert(!umber_text_caret(g, "a", 1, NAN, 400, 0, 0, &cr));
    assert(umber_text_selection_rects(NULL, "a", 1, 16.0f, 400, 0, 0, 1, sr, 4) == 0);
    assert(umber_text_selection_rects(g, NULL, 1, 16.0f, 400, 0, 0, 1, sr, 4) == 0);
    assert(umber_text_selection_rects(g, "a", 1, -1.0f, 400, 0, 0, 1, sr, 4) == 0);

    /* Empty string and NULL with length == 0. */
    umber_extent empty_ext = umber_measure(g, "", 0, 16.0f, 400, 0, 0.0f, NULL, 0);
    assert(umber_text_hit(g, "", 0, 16.0f, 400, 0, 10.0f, &hr));
    assert(hr.byte_offset == 0 && hr.caret_x == 0.0f && !hr.trailing);
    assert(umber_text_hit(g, NULL, 0, 16.0f, 400, 0, -5.0f, &hr));
    assert(hr.byte_offset == 0 && hr.caret_x == 0.0f && !hr.trailing);
    assert(umber_text_caret(g, "", 0, 16.0f, 400, 0, 0, &cr));
    assert(cr.x == 0.0f && cr.y == 0.0f && cr.height == empty_ext.line);
    assert(umber_text_caret(g, NULL, 0, 16.0f, 400, 0, 99, &cr));
    assert(cr.x == 0.0f && cr.y == 0.0f && cr.height == empty_ext.line);
    assert(umber_text_selection_rects(g, "", 0, 16.0f, 400, 0, 0, 0, sr, 4) == 0);
    assert(umber_text_selection_rects(g, "abc", 3, 16.0f, 400, 0, 2, 2, sr, 4) == 0);

    /* ASCII across integer/fractional sizes and regular/bold weights. */
    const char *ascii = "Hello, world!";
    const uint32_t ascii_len = (uint32_t)strlen(ascii);
    uint32_t ascii_bounds[14];
    for (uint32_t i = 0; i <= ascii_len; i++) {
        ascii_bounds[i] = i;
    }
    const float sizes[] = {16.0f, 19.5f, 24.0f};
    const int weights[] = {400, 700};
    for (size_t si = 0; si < sizeof sizes / sizeof *sizes; si++) {
        for (size_t wi = 0; wi < sizeof weights / sizeof *weights; wi++) {
            assert_ltr_geometry_roundtrip(g, ascii, ascii_len, sizes[si], weights[wi], 0, ascii_bounds, ascii_len + 1u,
                                          1.5f);
        }
    }

    /* Swapped and clamped selection bounds + capacity probing. */
    umber_text_caret_rect c2 = {0}, c7 = {0};
    assert(umber_text_caret(g, ascii, ascii_len, 16.0f, 400, 0, 2, &c2));
    assert(umber_text_caret(g, ascii, ascii_len, 16.0f, 400, 0, 7, &c7));
    umber_text_sel_rect fwd = {0}, rev = {0};
    assert(umber_text_selection_rects(g, ascii, ascii_len, 16.0f, 400, 0, 2, 7, &fwd, 1) == 1);
    assert(umber_text_selection_rects(g, ascii, ascii_len, 16.0f, 400, 0, 7, 2, &rev, 1) == 1);
    assert(fabsf(fwd.x - c2.x) < 1e-4f && fabsf(fwd.width - (c7.x - c2.x)) < 1e-4f);
    assert(fwd.x == rev.x && fwd.width == rev.width && fwd.height == rev.height);
    assert(umber_text_selection_rects(g, ascii, ascii_len, 16.0f, 400, 0, 2, 7, NULL, 0) == 1);
    assert(umber_text_selection_rects(g, ascii, ascii_len, 16.0f, 400, 0, 0, 999, &fwd, 1) == 1);
    assert(umber_text_caret(g, ascii, ascii_len, 16.0f, 400, 0, 999, &cr));
    assert(fabsf(fwd.width - cr.x) < 1e-4f);

    /* UTF-8 accented Latin and decomposed combining marks (single cluster for base + mark). */
    const char *cafe = "caf\xC3\xA9";
    const uint32_t cafe_bounds[] = {0, 1, 2, 3, 5};
    assert_ltr_geometry_roundtrip(g, cafe, 5, 18.0f, 400, 0, cafe_bounds, 5, 1.5f);
    umber_text_caret_rect c_e_start = {0}, c_e_mid = {0};
    assert(umber_text_caret(g, cafe, 5, 18.0f, 400, 0, 3, &c_e_start));
    assert(umber_text_caret(g, cafe, 5, 18.0f, 400, 0, 4, &c_e_mid));
    assert(c_e_mid.x == c_e_start.x);

    const char *decomp = "cafe\xCC\x81!";
    const uint32_t decomp_bounds[] = {0, 1, 2, 3, 6, 7};
    assert_ltr_geometry_roundtrip(g, decomp, 7, 18.0f, 400, 0, decomp_bounds, 6, 1.5f);
    umber_text_caret_rect c_d3 = {0}, c_d4 = {0}, c_d5 = {0}, c_d6 = {0};
    assert(umber_text_caret(g, decomp, 7, 18.0f, 400, 0, 3, &c_d3));
    assert(umber_text_caret(g, decomp, 7, 18.0f, 400, 0, 4, &c_d4));
    assert(umber_text_caret(g, decomp, 7, 18.0f, 400, 0, 5, &c_d5));
    assert(umber_text_caret(g, decomp, 7, 18.0f, 400, 0, 6, &c_d6));
    assert(c_d4.x == c_d3.x && c_d5.x == c_d3.x && c_d6.x > c_d3.x);

    /* Long run (> 256 clusters) grows dynamically without truncation. */
    char long_buf[400];
    memset(long_buf, 'M', sizeof long_buf);
    umber_text_caret_rect cl0 = {0}, cl_end = {0};
    assert(umber_text_caret(g, long_buf, sizeof long_buf, 16.0f, 400, 0, 0, &cl0));
    assert(umber_text_caret(g, long_buf, sizeof long_buf, 16.0f, 400, 0, sizeof long_buf, &cl_end));
    umber_extent long_ext = umber_measure(g, long_buf, sizeof long_buf, 16.0f, 400, 0, 0.0f, NULL, 0);
    assert(cl0.x == 0.0f && fabsf(cl_end.x - long_ext.width) <= 2.0f);
    assert(umber_text_hit(g, long_buf, sizeof long_buf, 16.0f, 400, 0, cl_end.x, &hr));
    assert(hr.byte_offset == sizeof long_buf);

    /* Malformed UTF-8 in exact-sized heap buffers must remain memory-safe under ASan. */
    const char bad_utf8[] = {'A', '\x80', '\xE2', '\x82', 'B'};
    char *heap_bad = malloc(sizeof bad_utf8);
    assert(heap_bad != NULL);
    memcpy(heap_bad, bad_utf8, sizeof bad_utf8);
    assert(umber_text_hit(g, heap_bad, sizeof bad_utf8, 16.0f, 400, 0, 12.0f, &hr));
    assert(hr.byte_offset <= sizeof bad_utf8);
    assert(umber_text_caret(g, heap_bad, sizeof bad_utf8, 16.0f, 400, 0, 2, &cr));
    assert(umber_text_selection_rects(g, heap_bad, sizeof bad_utf8, 16.0f, 400, 0, 0, sizeof bad_utf8, sr, 4) >= 1);
    free(heap_bad);

    /* Unregistered family and 0-face core stay safe. */
    assert(umber_text_caret(g, "ab", 2, 16.0f, 400, 99, 1, &cr));
    assert(cr.x == 0.0f);
    assert(umber_text_hit(g, "ab", 2, 16.0f, 400, 99, 5.0f, &hr));
    assert(umber_text_selection_rects(g, "ab", 2, 16.0f, 400, 99, 0, 2, sr, 4) == 0);
    umber *nofaces = umber_open(NULL, NULL, 0, why, sizeof why);
    assert(nofaces != NULL);
    assert(umber_text_caret(nofaces, "ab", 2, 16.0f, 400, 0, 1, &cr) && cr.x == 0.0f && cr.height == 0.0f);
    assert(umber_text_hit(nofaces, "ab", 2, 16.0f, 400, 0, 0.0f, &hr) && hr.byte_offset == 0);
    umber_close(nofaces);

    /* Sticky HarfBuzz failure propagates into umber_error and fails cleanly. */
    umber *fail_g = umber_open(NULL, faces, 1, why, sizeof why);
    assert(fail_g != NULL);
    fail_hb_shape = true;
    assert(!umber_text_caret(fail_g, "ab", 2, 16.0f, 400, 0, 1, &cr));
    assert(!fail_hb_shape && strstr(umber_error(fail_g), "HarfBuzz could not shape") != NULL);
    assert(!umber_text_hit(fail_g, "ab", 2, 16.0f, 400, 0, 0.0f, &hr));
    assert(umber_text_selection_rects(fail_g, "ab", 2, 16.0f, 400, 0, 0, 2, sr, 4) == 0);
    umber_close(fail_g);

    umber_close(g);

    /* Proportional font kerning (AV) and ligature (fi) proportional cluster division. */
    const char *propo = find_proportional_font();
    if (propo != NULL) {
        umber_face pfaces[] = {
            {.path = propo, .family = 0, .weight = 400, .group = 0},
            {.path = fallback, .family = 1, .weight = 400, .group = 0},
        };
        umber *pg = umber_open(NULL, pfaces, 2, why, sizeof why);
        assert(pg != NULL);
        const uint32_t b2[] = {0, 1, 2};
        assert_ltr_geometry_roundtrip(pg, "AV", 2, 24.0f, 400, 0, b2, 3, 2.5f);
        assert_ltr_geometry_roundtrip(pg, "fi", 2, 24.0f, 400, 0, b2, 3, 2.5f);
        umber_text_caret_rect c_fi1 = {0}, c_fi2 = {0};
        assert(umber_text_caret(pg, "fi", 2, 24.0f, 400, 0, 1, &c_fi1));
        assert(umber_text_caret(pg, "fi", 2, 24.0f, 400, 0, 2, &c_fi2));
        assert(c_fi1.x > 0.0f && c_fi1.x < c_fi2.x);
        umber_text_sel_rect s_f = {0}, s_i = {0}, s_fi = {0};
        assert(umber_text_selection_rects(pg, "fi", 2, 24.0f, 400, 0, 0, 1, &s_f, 1) == 1);
        assert(umber_text_selection_rects(pg, "fi", 2, 24.0f, 400, 0, 1, 2, &s_i, 1) == 1);
        assert(umber_text_selection_rects(pg, "fi", 2, 24.0f, 400, 0, 0, 2, &s_fi, 1) == 1);
        assert(fabsf(s_f.x) < 1e-4f && fabsf(s_f.width - c_fi1.x) < 1e-4f);
        assert(fabsf(s_i.x - c_fi1.x) < 1e-4f && fabsf(s_i.width - (c_fi2.x - c_fi1.x)) < 1e-4f);
        assert(fabsf(s_fi.width - c_fi2.x) < 1e-4f);
        umber_close(pg);
    }
}

static void test_text_geometry_rtl_and_bidi(const char *regular, const char *fallback) {
    char why[256] = "";
    /* NotoSansMono (family 0, no Hebrew) + LiberationMono (family 1, has Hebrew) guarantees offline BiDi coverage. */
    umber_face faces[] = {
        {.path = fallback, .family = 0, .weight = 400, .group = 0},
        {.path = regular, .family = 1, .weight = 400, .group = 0},
    };
    umber *g = umber_open(NULL, faces, 2, why, sizeof why);
    assert(g != NULL);

    /* Pure RTL Hebrew word: carets advance right-to-left and round-trip through hit-testing. */
    const char *heb = "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D"; /* שלום */
    const uint32_t heb_len = 8;
    umber_extent heb_ext = umber_measure(g, heb, heb_len, 18.0f, 400, 0, 0.0f, NULL, 0);
    assert(heb_ext.lines == 1 && heb_ext.width > 10.0f);
    float prev_x = 1e9f;
    for (uint32_t b = 0; b <= heb_len; b += 2) {
        umber_text_caret_rect cr = {0};
        assert(umber_text_caret(g, heb, heb_len, 18.0f, 400, 0, b, &cr));
        assert(cr.x < prev_x);
        if (b == 0) {
            assert(fabsf(cr.x - heb_ext.width) <= 2.0f);
        }
        if (b == heb_len) {
            assert(cr.x == 0.0f);
        }
        umber_text_hit_result hr = {UINT32_MAX, -1.0f, false};
        assert(umber_text_hit(g, heb, heb_len, 18.0f, 400, 0, cr.x, &hr));
        assert(hr.byte_offset == b && fabsf(hr.caret_x - cr.x) < 1e-4f);
        prev_x = cr.x;
    }
    umber_text_hit_result h_far_l = {0}, h_far_r = {0};
    assert(umber_text_hit(g, heb, heb_len, 18.0f, 400, 0, -20.0f, &h_far_l));
    assert(h_far_l.byte_offset == heb_len && h_far_l.caret_x == 0.0f && h_far_l.trailing);
    assert(umber_text_hit(g, heb, heb_len, 18.0f, 400, 0, heb_ext.width + 20.0f, &h_far_r));
    assert(h_far_r.byte_offset == 0 && !h_far_r.trailing);
    umber_text_sel_rect heb_sel[2];
    assert(umber_text_selection_rects(g, heb, heb_len, 18.0f, 400, 0, 0, heb_len, heb_sel, 2) == 1);
    assert(heb_sel[0].x == 0.0f && fabsf(heb_sel[0].width - heb_ext.width) <= 2.0f);

    /* Mixed LTR + RTL + LTR ("abc שלום def"): cross-direction slices produce 2 disjoint visual rects. */
    const char *bidi = "abc \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D def";
    const uint32_t bidi_len = (uint32_t)strlen(bidi);
    assert(bidi_len == 16);
    umber_extent bidi_ext = umber_measure(g, bidi, bidi_len, 18.0f, 400, 0, 0.0f, NULL, 0);
    umber_text_caret_rect c0 = {0}, c_end = {0};
    assert(umber_text_caret(g, bidi, bidi_len, 18.0f, 400, 0, 0, &c0) && c0.x == 0.0f);
    assert(umber_text_caret(g, bidi, bidi_len, 18.0f, 400, 0, bidi_len, &c_end));
    assert(fabsf(c_end.x - bidi_ext.width) <= 2.0f);

    umber_text_sel_rect all_rect[4];
    assert(umber_text_selection_rects(g, bidi, bidi_len, 18.0f, 400, 0, 0, bidi_len, all_rect, 4) == 1);
    assert(all_rect[0].x == 0.0f && fabsf(all_rect[0].width - c_end.x) < 1e-3f);
    assert(umber_text_selection_rects(g, bidi, bidi_len, 18.0f, 400, 0, 4, 12, all_rect, 4) == 1);

    /* Logical [2, 8) = "c של" splits into 2 non-adjacent visual rects ("c " left, "לש" right side of Hebrew). */
    assert(umber_text_selection_rects(g, bidi, bidi_len, 18.0f, 400, 0, 2, 8, NULL, 0) == 2);
    umber_text_sel_rect cap1[2] = {{0}, {999.0f, 999.0f, 999.0f, 999.0f}};
    assert(umber_text_selection_rects(g, bidi, bidi_len, 18.0f, 400, 0, 2, 8, cap1, 1) == 2);
    assert(cap1[1].x == 999.0f);
    umber_text_sel_rect split1[4];
    assert(umber_text_selection_rects(g, bidi, bidi_len, 18.0f, 400, 0, 2, 8, split1, 4) == 2);
    assert(split1[0].width > 0.0f && split1[1].width > 0.0f);
    assert(split1[0].x + split1[0].width + 1.0f < split1[1].x);

    /* Logical [8, 14) = "ום d" splits into 2 non-adjacent visual rects ("םו" left side of Hebrew, " d" right). */
    umber_text_sel_rect split2[4];
    assert(umber_text_selection_rects(g, bidi, bidi_len, 18.0f, 400, 0, 8, 14, split2, 4) == 2);
    assert(split2[0].width > 0.0f && split2[1].width > 0.0f);
    assert(split2[0].x + split2[0].width + 1.0f < split2[1].x);
    umber_close(g);

    /* Arabic RTL + ligature ("لا") + Persian ZWNJ ("می‌خواهم") when an Arabic font is installed. */
    const char *arabic = find_arabic_font();
    if (arabic != NULL) {
        umber_face afaces[] = {
            {.path = regular, .family = 0, .weight = 400, .group = 0},
            {.path = arabic, .family = 1, .weight = 400, .group = 0},
        };
        umber *ag = umber_open(NULL, afaces, 2, why, sizeof why);
        assert(ag != NULL);
        const char *mix_ar = "hi \xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 ok"; /* hi مرحبا ok */
        uint32_t mix_len = (uint32_t)strlen(mix_ar);
        umber_text_sel_rect ar_rects[4];
        /* Cross from LTR "i " into first 2 Arabic letters "مر" (bytes 3..7). */
        uint32_t n_ar = umber_text_selection_rects(ag, mix_ar, mix_len, 18.0f, 400, 0, 1, 7, ar_rects, 4);
        assert(n_ar == 2 && ar_rects[0].x + ar_rects[0].width + 1.0f < ar_rects[1].x);

        /* Lam-alef ligature ("لا", 4 bytes, RTL) subdivides proportionally at byte 2. */
        const char *lam_alef = "\xD9\x84\xD8\xA7";
        umber_text_caret_rect ca0 = {0}, ca2 = {0}, ca4 = {0};
        assert(umber_text_caret(ag, lam_alef, 4, 24.0f, 400, 0, 0, &ca0));
        assert(umber_text_caret(ag, lam_alef, 4, 24.0f, 400, 0, 2, &ca2));
        assert(umber_text_caret(ag, lam_alef, 4, 24.0f, 400, 0, 4, &ca4));
        assert(ca0.x > ca2.x && ca2.x > ca4.x && ca4.x == 0.0f);

        /* ZWNJ stays inside the Arabic fallback run (1 single HarfBuzz shaping call). */
        const char *zwnj_fa =
            "\xD9\x85\xDB\x8C\xE2\x80\x8C\xD8\xAE\xD9\x88\xD8\xA7\xD9\x87\xD9\x85"; /* می‌خواهم */
        uint32_t zwnj_len = (uint32_t)strlen(zwnj_fa);
        hb_shape_calls = 0;
        umber_extent ez_fb = umber_measure(ag, zwnj_fa, zwnj_len, 18.0f, 400, 0, 0.0f, NULL, 0);
        assert(hb_shape_calls == 1 && ez_fb.width > 0.0f);
        umber_extent ez_dir = umber_measure(ag, zwnj_fa, zwnj_len, 18.0f, 400, 1, 0.0f, NULL, 0);
        assert(ez_fb.width == ez_dir.width);
        umber_close(ag);
    }
}

static void test_multiscript_fallback_and_thai(const char *regular, const char *bold, const char *fallback) {
    char why[256] = "";
    const char *thai = find_thai_font();
    const char *cjk = find_cjk_font();
    const char *arabic = find_arabic_font();
    const char *hebrew = find_hebrew_font();
    const char *devanagari = find_devanagari_font();
    const char *symbols = find_symbols_font();
    const char *emoji = find_emoji_font();

    /* Group isolation: a fallback face in group 1 must never resolve glyphs for group 0. */
    {
        umber_face iso_faces[] = {
            {.path = regular, .family = 0, .weight = 400, .group = 0},
            {.path = fallback, .family = 1, .weight = 400, .group = 1},
        };
        umber *ig = umber_open(NULL, iso_faces, 2, why, sizeof why);
        assert(ig != NULL);
        hb_shape_calls = 0;
        umber_extent e_iso = umber_measure(ig, "A\xE2\x80\xA3", 4, 16.0f, 400, 0, 0.0f, NULL, 0);
        assert(hb_shape_calls == 1 && e_iso.lines == 1);
        umber_close(ig);
    }

    /* Partial-coverage combining mark stays attached to its fallback base's face (1 HarfBuzz run).
     * LiberationMono (family 0) has Hebrew mark U+05B8 but lacks U+05EF; NotoSansHebrew (family 1) has both. */
    if (hebrew != NULL) {
        umber_face hfaces[] = {
            {.path = regular, .family = 0, .weight = 400, .group = 0},
            {.path = hebrew, .family = 1, .weight = 400, .group = 0},
        };
        umber *hg = umber_open(NULL, hfaces, 2, why, sizeof why);
        assert(hg != NULL);
        const char *yod_qamats = "\xD7\xAF\xD6\xB8"; /* U+05EF + U+05B8 */
        hb_shape_calls = 0;
        umber_extent e_fb = umber_measure(hg, yod_qamats, 4, 20.0f, 400, 0, 0.0f, NULL, 0);
        assert(hb_shape_calls == 1 && e_fb.width > 0.0f);
        umber_extent e_direct = umber_measure(hg, yod_qamats, 4, 20.0f, 400, 1, 0.0f, NULL, 0);
        assert(e_fb.width == e_direct.width);
        umber_close(hg);
    }

    /* Multi-face fallback group with 4+ families in group 0 + isolated group 1. */
    umber_face faces[12];
    int nfaces = 0;
    faces[nfaces++] = (umber_face){.path = regular, .family = 0, .weight = 400, .group = 0};
    faces[nfaces++] = (umber_face){.path = bold, .family = 0, .weight = 700, .group = 0};
    faces[nfaces++] = (umber_face){.path = fallback, .family = 1, .weight = 400, .group = 0};
    int thai_fam = -1, cjk_fam = -1, arabic_fam = -1, deva_fam = -1, sym_fam = -1, emoji_fam = -1;
    if (thai != NULL) {
        thai_fam = 2;
        faces[nfaces++] = (umber_face){.path = thai, .family = thai_fam, .weight = 400, .group = 0};
    }
    if (cjk != NULL) {
        cjk_fam = 3;
        faces[nfaces++] = (umber_face){.path = cjk, .family = cjk_fam, .weight = 400, .group = 0};
    }
    if (arabic != NULL) {
        arabic_fam = 4;
        faces[nfaces++] = (umber_face){.path = arabic, .family = arabic_fam, .weight = 400, .group = 0};
    }
    if (devanagari != NULL) {
        deva_fam = 5;
        faces[nfaces++] = (umber_face){.path = devanagari, .family = deva_fam, .weight = 400, .group = 0};
    }
    if (symbols != NULL) {
        sym_fam = 6;
        faces[nfaces++] = (umber_face){.path = symbols, .family = sym_fam, .weight = 400, .group = 0};
    }
    if (emoji != NULL) {
        emoji_fam = 7;
        faces[nfaces++] = (umber_face){.path = emoji, .family = emoji_fam, .weight = 400, .group = 0};
    }
    /* Family in group 1 must not hijack fallback for group 0. */
    faces[nfaces++] = (umber_face){.path = fallback, .family = 8, .weight = 400, .group = 1};

    umber *g = umber_open(NULL, faces, nfaces, why, sizeof why);
    assert(g != NULL);

    /* Bundled fallback (family 1) + Cyrillic/Greek/musical note (bundled in family 0). */
    const char *tri = "A\xE2\x80\xA3"
                      "B";
    const uint32_t tri_bounds[] = {0, 1, 4, 5};
    assert_ltr_geometry_roundtrip(g, tri, 5, 16.0f, 400, 0, tri_bounds, 4, 1.5f);
    const char *cyr_grk = "\xD0\x9F\xD1\x80 \xCE\xA9 \xE2\x99\xAA"; /* Пр Ω ♪ */
    const uint32_t cg_bounds[] = {0, 2, 4, 5, 7, 8, 11};
    assert(strlen(cyr_grk) == 11);
    assert_ltr_geometry_roundtrip(g, cyr_grk, 11, 16.0f, 400, 0, cg_bounds, 7, 1.5f);

    if (thai_fam >= 0) {
        const char *bangkok = "\xE0\xB8\x81\xE0\xB8\xA3\xE0\xB8\xB8\xE0\xB8\x87\xE0\xB9\x80\xE0\xB8\x97\xE0\xB8\x9E";
        const char *phuu = "\xE0\xB8\x9C\xE0\xB8\xB9\xE0\xB9\x89"; /* ผู้: ผ + ู + ้ */
        const char *phuu_base = "\xE0\xB8\x9C"; /* ผ */
        const char *ko = "\xE0\xB8\x81\xE0\xB9\x87"; /* ก็: ก + ็ */
        const char *ko_base = "\xE0\xB8\x81"; /* ก */
        const char *nam = "\xE0\xB8\x99\xE0\xB9\x89\xE0\xB8\xB3"; /* น้ำ: น + ้ + ำ */

        /* Entire contiguous Thai words stay in 1 HarfBuzz run on the Thai fallback face with exact parity. */
        const char *thai_words[] = {bangkok, phuu, ko, nam};
        for (size_t i = 0; i < sizeof thai_words / sizeof *thai_words; i++) {
            uint32_t wlen = (uint32_t)strlen(thai_words[i]);
            hb_shape_calls = 0;
            umber_extent e_fb = umber_measure(g, thai_words[i], wlen, 20.0f, 400, 0, 0.0f, NULL, 0);
            assert(hb_shape_calls == 1 && e_fb.width > 0.0f);
            umber_extent e_dir = umber_measure(g, thai_words[i], wlen, 20.0f, 400, (uint32_t)thai_fam, 0.0f, NULL, 0);
            assert(e_fb.width == e_dir.width);
        }

        /* Synthetic bold on regular-only Thai face must not add phantom advance to zero-width combining marks. */
        umber_text_caret_rect cb_phuu = {0}, cb_base = {0}, cb_ko = {0}, cb_ko_base = {0};
        assert(umber_text_caret(g, phuu, 9, 20.0f, 700, 0, 9, &cb_phuu));
        assert(umber_text_caret(g, phuu_base, 3, 20.0f, 700, 0, 3, &cb_base));
        assert(fabsf(cb_phuu.x - cb_base.x) < 1e-4f);
        assert(umber_text_caret(g, ko, 6, 20.0f, 700, 0, 6, &cb_ko));
        assert(umber_text_caret(g, ko_base, 3, 20.0f, 700, 0, 3, &cb_ko_base));
        assert(fabsf(cb_ko.x - cb_ko_base.x) < 1e-4f);

        /* Cluster boundaries and round-trip geometry on Thai combining clusters. */
        const uint32_t phuu_bounds[] = {0, 9};
        assert_ltr_geometry_roundtrip(g, phuu, 9, 20.0f, 400, 0, phuu_bounds, 2, 2.5f);
        umber_text_caret_rect cp0 = {0}, cp3 = {0}, cp6 = {0};
        assert(umber_text_caret(g, phuu, 9, 20.0f, 400, 0, 0, &cp0));
        assert(umber_text_caret(g, phuu, 9, 20.0f, 400, 0, 3, &cp3));
        assert(umber_text_caret(g, phuu, 9, 20.0f, 400, 0, 6, &cp6));
        assert(cp0.x == 0.0f && cp3.x == 0.0f && cp6.x == 0.0f);

        /* กรุงเทพ: ก[0..3), รุ[3..9), ง[9..12), เ[12..15), ท[15..18), พ[18..21). */
        const uint32_t bkk_bounds[] = {0, 3, 9, 12, 15, 18, 21};
        assert_ltr_geometry_roundtrip(g, bangkok, 21, 20.0f, 400, 0, bkk_bounds, 7, 2.5f);
        umber_text_caret_rect cb3 = {0}, cb6 = {0};
        assert(umber_text_caret(g, bangkok, 21, 20.0f, 400, 0, 3, &cb3));
        assert(umber_text_caret(g, bangkok, 21, 20.0f, 400, 0, 6, &cb6));
        assert(cb6.x == cb3.x);

        /* Mixed Latin + Thai ("BNK48 กรุงเทพ ผู้ ก็"). */
        const char *mixed_th =
            "BNK48 \xE0\xB8\x81\xE0\xB8\xA3\xE0\xB8\xB8\xE0\xB8\x87\xE0\xB9\x80\xE0\xB8\x97\xE0\xB8\x9E "
            "\xE0\xB8\x9C\xE0\xB8\xB9\xE0\xB9\x89 \xE0\xB8\x81\xE0\xB9\x87";
        uint32_t mixed_len = (uint32_t)strlen(mixed_th);
        const uint32_t mixed_bounds[] = {0, 1, 2, 3, 4, 5, 6, 9, 15, 18, 21, 24, 27, 28, 37, 38, 44};
        assert(mixed_len == 44);
        assert_ltr_geometry_roundtrip(g, mixed_th, mixed_len, 18.0f, 400, 0, mixed_bounds, 17, 2.5f);
    }

    if (cjk_fam >= 0) {
        const char *jp = "\xE6\x9D\xB1\xE4\xBA\xAC\xE9\x9F\xB3\xE6\xA5\xBD"; /* 東京音楽 */
        hb_shape_calls = 0;
        umber_extent ec_fb = umber_measure(g, jp, 12, 18.0f, 400, 0, 0.0f, NULL, 0);
        assert(hb_shape_calls == 1 && ec_fb.width > 0.0f);
        umber_extent ec_dir = umber_measure(g, jp, 12, 18.0f, 400, (uint32_t)cjk_fam, 0.0f, NULL, 0);
        assert(ec_fb.width == ec_dir.width);
        const uint32_t jp_bounds[] = {0, 3, 6, 9, 12};
        assert_ltr_geometry_roundtrip(g, jp, 12, 18.0f, 400, 0, jp_bounds, 5, 2.5f);
    }

    if (deva_fam >= 0) {
        const char *namaste = "\xE0\xA4\xA8\xE0\xA4\xAE\xE0\xA4\xB8\xE0\xA5\x8D\xE0\xA4\xA4\xE0\xA5\x87"; /* नमस्ते */
        uint32_t dlen = (uint32_t)strlen(namaste);
        hb_shape_calls = 0;
        umber_extent ed_fb = umber_measure(g, namaste, dlen, 20.0f, 400, 0, 0.0f, NULL, 0);
        assert(hb_shape_calls == 1 && ed_fb.width > 0.0f);
        umber_extent ed_dir = umber_measure(g, namaste, dlen, 20.0f, 400, (uint32_t)deva_fam, 0.0f, NULL, 0);
        assert(ed_fb.width == ed_dir.width);
        umber_text_caret_rect dc0 = {0}, dc_end = {0};
        assert(umber_text_caret(g, namaste, dlen, 20.0f, 400, 0, 0, &dc0) && dc0.x == 0.0f);
        assert(umber_text_caret(g, namaste, dlen, 20.0f, 400, 0, dlen, &dc_end));
        assert(fabsf(dc_end.x - ed_fb.width) <= 2.5f);
        umber_text_sel_rect ds[2];
        assert(umber_text_selection_rects(g, namaste, dlen, 20.0f, 400, 0, 0, dlen, ds, 2) == 1);
    }

    if (sym_fam >= 0 || cjk_fam >= 0) {
        /* ★ (U+2605, fallback) + ♪ (U+266A, base) round-trip cleanly. */
        const char *syms = "\xE2\x98\x85 \xE2\x99\xAA";
        const uint32_t sym_bounds[] = {0, 3, 4, 7};
        assert(strlen(syms) == 7);
        assert_ltr_geometry_roundtrip(g, syms, 7, 18.0f, 400, 0, sym_bounds, 4, 2.5f);
    }

    if (emoji_fam >= 0) {
        /* ZWJ emoji sequence stays in 1 HarfBuzz run on the emoji fallback face and forms 1 indivisible cluster. */
        const char *zwj_emoji = "\xF0\x9F\x98\x80\xF0\x9F\x91\xA9\xF0\x9F\x8F\xBD\xE2\x80\x8D\xF0\x9F\x92\xBB";
        uint32_t elen = (uint32_t)strlen(zwj_emoji);
        assert(elen == 19);
        hb_shape_calls = 0;
        umber_extent ee_fb = umber_measure(g, zwj_emoji, elen, 24.0f, 400, 0, 0.0f, NULL, 0);
        assert(hb_shape_calls == 1 && ee_fb.width > 0.0f);
        const uint32_t emoji_bounds[] = {0, 4, 19};
        assert_ltr_geometry_roundtrip(g, zwj_emoji, elen, 24.0f, 400, 0, emoji_bounds, 3, 3.0f);
        umber_text_caret_rect ec4 = {0}, ec8 = {0}, ec12 = {0}, ec15 = {0};
        assert(umber_text_caret(g, zwj_emoji, elen, 24.0f, 400, 0, 4, &ec4));
        assert(umber_text_caret(g, zwj_emoji, elen, 24.0f, 400, 0, 8, &ec8));
        assert(umber_text_caret(g, zwj_emoji, elen, 24.0f, 400, 0, 12, &ec12));
        assert(umber_text_caret(g, zwj_emoji, elen, 24.0f, 400, 0, 15, &ec15));
        assert(ec8.x == ec4.x && ec12.x == ec4.x && ec15.x == ec4.x);
    }

    if (thai_fam >= 0 && cjk_fam >= 0) {
        /* Single string exercising 4 families in group 0: family 0 (Latin), 1 (U+2023), 2 (Thai), 3 (CJK). */
        const char *poly = "Hi \xE2\x80\xA3 \xE0\xB8\x81\xE0\xB9\x87 \xE6\x9D\xB1\xE4\xBA\xAC";
        uint32_t poly_len = (uint32_t)strlen(poly);
        const uint32_t poly_bounds[] = {0, 1, 2, 3, 6, 7, 13, 14, 17, 20};
        assert(poly_len == 20);
        assert_ltr_geometry_roundtrip(g, poly, poly_len, 18.0f, 400, 0, poly_bounds, 10, 2.5f);
    }

    umber_close(g);
}

static void test_quarter_layout(const char *regular) {
    _Static_assert(UMBER_HAS_TEXT_QUARTER == 1, "quarter positioning feature flag");
    umber_set_text_quarter(NULL, true);
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face face = {.path = regular, .weight = 400};
    umber *g = umber_open(&mb.base, &face, 1, why, sizeof why);
    umber_target *target = umber_offscreen_target(&mb.base, 256, 256, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g && target && rec);

    /* The second A in Liberation Mono at 11 px reaches into column 13 at the rounded phase. */
    int32_t strip[] = {13, 0, 1, 24};
    umber_command cmd = {.kind = UMBER_TEXT,
                         .clip = 1,
                         .w = 13,
                         .h = 24,
                         .colour = 0xffffffffu,
                         .p = {11, 400},
                         .length = 2,
                         .text = "AA"};
    umber_frame frame = {.commands = &cmd, .count = 1, .clips = strip, .clip_count = 1};
    umber_text_caret_rect caret;
    assert(umber_text_caret(g, "AA", 2, 11, 400, 0, 2, &caret));
    umber_extent frac = umber_measure(g, "AA", 2, 11.5f, 400, 0, 0, NULL, 0);
    for (int i = 0; i < 4; i++) {
        bool quarter = i % 2 != 0;
        if (i > 0) {
            umber_set_text_quarter(g, quarter);
        }
        umber_extent e = umber_measure(g, "AA", 2, 11, 400, 0, 0, NULL, 0);
        assert(e.width == (quarter ? 14 : 13));
        assert(extents_bitwise_equal(frac, umber_measure(g, "AA", 2, 11.5f, 400, 0, 0, NULL, 0)));
        umber_text_caret_rect end;
        assert(umber_text_caret(g, "AA", 2, 11, 400, 0, 2, &end));
        assert(end.x == caret.x && end.height == caret.height);
        uint32_t at = 0;
        e = umber_measure(g, "AAA AA", 6, 11, 400, 0, 39, &at, 1);
        assert(e.lines == (quarter ? 2u : 1u) && (!quarter || at == 4));
        char fit[16];
        assert(umber_ellipsize(g, "AAA AA", 6, 11, 400, 0, 39, UMBER_ELLIPSIZE_END, fit, sizeof fit, &e));
        assert(!strcmp(fit, quarter ? "AAA A…" : "AAA AA") && e.width == 39);
        assert(umber_ellipsize(g, "AAA AA", 6, 11, 400, 0, 40, UMBER_ELLIPSIZE_END, fit, sizeof fit, &e));
        assert(!strcmp(fit, "AAA AA") && e.width == (quarter ? 40 : 39));
        for (int draw = 0; draw < 2; draw++) {
            assert(umber_draw(g, target, &frame, rec));
            assert(rec->texts_past_box == quarter && rec->glyphs_drawn == quarter);
            if (quarter) {
                assert(mb.first_quad[0] == 13 && mb.first_quad[2] == 14);
                const uint8_t *atlas = umber_atlas_pixels(&mb.base, NULL, NULL, NULL);
                int col = (int)(mb.first_uv[2] * UMBER_ATLAS_SIDE) - 1;
                int row = (int)(mb.first_uv[1] * UMBER_ATLAS_SIDE);
                bool ink = false;
                for (; row < (int)(mb.first_uv[3] * UMBER_ATLAS_SIDE); row++) {
                    ink |= atlas[row * UMBER_ATLAS_SIDE + col] != 0;
                }
                assert(ink);
            }
        }
    }

    assert(umber_faces(g, &face, 1));
    assert(umber_measure(g, "AA", 2, 11, 400, 0, 0, NULL, 0).width == 14);
    umber_set_text_continuous(g, true);
    umber_extent continuous = umber_measure(g, "AA", 2, 11, 400, 0, 0, NULL, 0);
    umber_set_text_quarter(g, false);
    assert(extents_bitwise_equal(continuous, umber_measure(g, "AA", 2, 11, 400, 0, 0, NULL, 0)));
    free(rec);
    umber_target_close(target);
    umber_close(g);
}

static void test_quarter_run_phases(const char *regular, const char *fallback) {
    char why[256] = "";
    umber_face faces[] = {{.path = regular, .weight = 400}, {.path = fallback, .family = 1, .weight = 400}};
    umber_text *t = umber_text_open(faces, 2, why, sizeof why);
    assert(t);
    umber_text_set_quarter(t, true);
    umber_placed *out = NULL;
    int capacity = 0;
    float right = 0;
    const float box[] = {0, 0, 64, 24};
    const float clip[] = {13, 0, 14, 24};
    umber_text_begin(t, true);
    assert(umber_text_place(t, "AAAA", 4, 11, 400, 0, box, NULL, false, &out, &capacity, &right) == 4);
    for (int i = 1; i < 4; i++) {
        for (int j = 0; j < i; j++) {
            assert(memcmp(out[i].uv, out[j].uv, sizeof out[i].uv) != 0);
        }
    }
    umber_placed first = out[0], second = out[1];
    /* U+2023 selects the fallback family. Its advance changes the phase of a cached single A. */
    for (int i = 0; i < 4; i++) {
        const float *partial = i % 2 ? clip : NULL;
        int n = umber_text_place(t, "A", 1, 11, 400, 0, box, NULL, false, &out, &capacity, &right);
        assert(n == 1 && right == 7 && !memcmp(out[0].uv, first.uv, sizeof first.uv));
        n = umber_text_place(t, "‣A", 4, 11, 400, 0, box, partial, false, &out, &capacity, &right);
        assert(n >= 1 && right == 14 && out[n - 1].quad[2] == right);
        assert(!memcmp(out[n - 1].uv, second.uv, sizeof second.uv));
    }
    umber_text_end(t);
    free(out);
    umber_text_close(t);
}

static void test_text_optics_api(const char *regular) {
    umber_text_optics def = umber_text_optics_default();
    assert(def.gamma >= 1.0f && def.gamma <= 3.0f && def.contrast >= 0.0f && def.contrast <= 1.0f);
    assert(def.gamma == 1.6f && def.contrast == 0.35f);

    /* NULL safety */
    umber_text_optics null_got = umber_text_optics_get(NULL);
    assert(null_got.gamma == def.gamma && null_got.contrast == def.contrast);
    umber_set_text_optics(NULL, (umber_text_optics){.gamma = 2.0f, .contrast = 0.5f});

    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    umber_face face = {.path = regular};
    umber *g = umber_open(&mb.base, &face, 1, why, sizeof why);
    assert(g != NULL);
    umber_target *t = umber_offscreen_target(&mb.base, 256, 256, why, sizeof why);
    assert(t != NULL);

    /* Initial state matches calibrated default. */
    umber_text_optics cur = umber_text_optics_get(g);
    assert(cur.gamma == def.gamma && cur.contrast == def.contrast);

    /* Clamping below, above, non-finite, and -0.0f normalisation. */
    umber_set_text_optics(g, (umber_text_optics){.gamma = 0.25f, .contrast = -0.5f});
    cur = umber_text_optics_get(g);
    assert(cur.gamma == 1.0f && cur.contrast == 0.0f && !signbit(cur.contrast));

    umber_set_text_optics(g, (umber_text_optics){.gamma = -4.0f, .contrast = -0.0f});
    cur = umber_text_optics_get(g);
    assert(cur.gamma == 1.0f && cur.contrast == 0.0f && !signbit(cur.contrast));

    umber_set_text_optics(g, (umber_text_optics){.gamma = 9.0f, .contrast = 3.5f});
    cur = umber_text_optics_get(g);
    assert(cur.gamma == 3.0f && cur.contrast == 1.0f);

    umber_set_text_optics(g, (umber_text_optics){.gamma = NAN, .contrast = INFINITY});
    cur = umber_text_optics_get(g);
    assert(cur.gamma == def.gamma && cur.contrast == def.contrast);

    umber_set_text_optics(g, (umber_text_optics){.gamma = -INFINITY, .contrast = NAN});
    cur = umber_text_optics_get(g);
    assert(cur.gamma == def.gamma && cur.contrast == def.contrast);

    /* Round-trip and plan_cache invalidation when optics change across identical frames. */
    umber_command cmd = {
        .kind = UMBER_TEXT,
        .x = 8,
        .y = 8,
        .w = 120,
        .h = 24,
        .colour = 0xFFFFFFFFu,
        .p = {14.0f, 400.0f, 0.0f, 0.0f},
        .length = 5,
        .text = "Hello",
    };
    umber_frame frame = {.commands = &cmd, .count = 1, .clear = 0xFF101010u};
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    umber_set_text_optics(g, (umber_text_optics){.gamma = 1.0f, .contrast = 0.0f});
    assert(umber_draw(g, t, &frame, rec));
    assert(mb.last_text_inv_gamma == 1.0f && mb.last_text_contrast == 0.0f);

    umber_set_text_optics(g, (umber_text_optics){.gamma = 2.0f, .contrast = 0.45f});
    cur = umber_text_optics_get(g);
    assert(cur.gamma == 2.0f && cur.contrast == 0.45f);
    assert(umber_draw(g, t, &frame, rec));
    assert(fabsf(mb.last_text_inv_gamma - 0.5f) < 1e-6f && mb.last_text_contrast == 0.45f);

    free(rec);
    umber_target_close(t);
    umber_close(g);
}

static void test_glyph_ink_cache_parity(const char *regular_path, const char *bold_path, const char *fallback_path) {
    umber_face faces[3] = {
        {.path = regular_path, .family = 0, .weight = 400},
        {.path = bold_path, .family = 0, .weight = 700},
        {.path = fallback_path, .family = 1, .weight = 400},
    };
    char why[256] = "";
    umber_text *warm = umber_text_open(faces, 3, why, sizeof why);
    assert(warm != NULL);

    /* Prime ink cache with repeated long runs and distinct prefixes so run/measure caches miss. */
    const float sizes[3] = {14.0f, 17.5f, 21.25f};
    const int weights[2] = {400, 700};
    for (int s = 0; s < 3; s++) {
        for (int w = 0; w < 2; w++) {
            for (int i = 0; i < 12; i++) {
                char buf[768];
                int n = snprintf(buf, sizeof buf,
                                 "Item %02d Antidisestablishmentarianism Incomprehensibilities "
                                 "Counterrevolutionaries Honorificabilitudinitatibus "
                                 "Antidisestablishmentarianism Incomprehensibilities %02d",
                                 i, i * 7 + s);
                assert(n > 0 && (size_t)n < sizeof buf);
                umber_extent ext_warm = {0}, ext_cold = {0};
                assert(umber_text_measure(warm, buf, (uint32_t)n, sizes[s], weights[w], 0, 0.0f, NULL, 0, &ext_warm));

                umber_text *cold = umber_text_open(faces, 3, why, sizeof why);
                assert(cold != NULL);
                assert(umber_text_measure(cold, buf, (uint32_t)n, sizes[s], weights[w], 0, 0.0f, NULL, 0, &ext_cold));
                assert(ext_warm.width == ext_cold.width);
                assert(ext_warm.line == ext_cold.line);
                assert(ext_warm.lines == ext_cold.lines);
                umber_text_close(cold);
            }
        }
    }

    /* Churn past MAX_SIZED (256) sized faces to verify fresh serials never collide with evicted ink entries. */
    for (int px = 10; px < 290; px++) {
        umber_extent e = {0};
        assert(
            umber_text_measure(warm, "Resize churn parity check 0123456789", 36, (float)px, 400, 0, 0.0f, NULL, 0, &e));
        assert(e.width > 0.0f && e.line > 0.0f);
    }
    umber_extent after_evict = {0}, cold_ref = {0};
    assert(umber_text_measure(warm, "Post-eviction exact ink parity check", 36, 14.0f, 400, 0, 0.0f, NULL, 0,
                              &after_evict));
    umber_text *cold = umber_text_open(faces, 3, why, sizeof why);
    assert(cold != NULL);
    assert(
        umber_text_measure(cold, "Post-eviction exact ink parity check", 36, 14.0f, 400, 0, 0.0f, NULL, 0, &cold_ref));
    assert(after_evict.width == cold_ref.width && after_evict.line == cold_ref.line);
    umber_text_close(cold);
    umber_text_close(warm);
}

static void assert_continuous_triple(umber *g, umber_target *t, mock_backend *mb, const char *sample, int weight,
                                     uint32_t family, const float sz[3]) {
    uint32_t len = (uint32_t)strlen(sample);
    umber_extent ext[3];
    umber_text_caret_rect carets[3];
    umber_text_sel_rect sels[3];
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    for (int i = 0; i < 3; i++) {
        ext[i] = umber_measure(g, sample, len, sz[i], weight, family, 0.0f, NULL, 0);
        assert(ext[i].width > 0.0f && ext[i].line > 0.0f);
        assert(umber_text_caret(g, sample, len, sz[i], weight, family, len / 2u, &carets[i]));
        assert(carets[i].x > 0.0f && carets[i].height == ext[i].line);
        assert(umber_text_selection_rects(g, sample, len, sz[i], weight, family, 2u, len - 2u, &sels[i], 1u) == 1u);
        assert(sels[i].width > 0.0f && sels[i].height == ext[i].line);

        umber_command c = {
            .kind = UMBER_TEXT,
            .x = 10.25f,
            .y = 10.25f,
            .w = ext[i].width,
            .h = ext[i].line + 8.0f,
            .colour = 0xffffffffu,
            .ref = family,
            .length = len,
            .text = sample,
            .p = {sz[i], (float)weight},
        };
        umber_frame fr = {.commands = &c, .count = 1};
        assert(umber_draw(g, t, &fr, rec) == 1);
        assert(rec->texts_past_box == 0 && rec->glyphs_drawn > 0);
        assert(mb->first_quad[2] > mb->first_quad[0] && mb->first_quad[3] > mb->first_quad[1]);
    }
    for (int i = 1; i < 3; i++) {
        assert(ext[i].width > ext[i - 1].width);
        assert(ext[i].line > ext[i - 1].line);
        assert(carets[i].x > carets[i - 1].x);
        assert(sels[i].width > sels[i - 1].width);
        float w_per_em0 = ext[0].width / sz[0];
        float w_per_em = ext[i].width / sz[i];
        float l_per_em0 = ext[0].line / sz[0];
        float l_per_em = ext[i].line / sz[i];
        float c_per_em0 = carets[0].x / sz[0];
        float c_per_em = carets[i].x / sz[i];
        float s_per_em0 = sels[0].width / sz[0];
        float s_per_em = sels[i].width / sz[i];
        assert(fabsf(w_per_em - w_per_em0) < 1e-4f * w_per_em0 + 1e-5f);
        assert(fabsf(l_per_em - l_per_em0) < 1e-4f * l_per_em0 + 1e-5f);
        assert(fabsf(c_per_em - c_per_em0) < 1e-4f * c_per_em0 + 1e-5f);
        assert(fabsf(s_per_em - s_per_em0) < 1e-4f * s_per_em0 + 1e-5f);
    }
    free(rec);
}

static void test_continuous_scale_continuity(const char *regular, const char *bold) {
    mock_backend mb = {.base = {.ops = &MOCK_OPS}};
    char why[256] = "";
    /* Family 0 has regular + real bold; family 1 has regular only (exercises synthetic bold). */
    const umber_face faces[3] = {
        {.path = regular, .family = 0, .weight = 400},
        {.path = bold, .family = 0, .weight = 700},
        {.path = regular, .family = 1, .weight = 400},
    };
    umber *g = umber_open(&mb.base, faces, 3, why, sizeof why);
    umber_target *t = umber_offscreen_target(&mb.base, 4096, 512, why, sizeof why);
    assert(g != NULL && t != NULL);
    assert(!umber_text_continuous(NULL));
    assert(!umber_text_continuous(g));

    const char *sample = "Sphinx of black quartz 0123456789";

    /* Even in default mode, fractional sizes across reference-strike boundaries (8/48/128) are continuous. */
    const float ref_pairs[3][2] = {{7.99f, 8.01f}, {47.99f, 48.01f}, {127.99f, 128.01f}};
    for (int p = 0; p < 3; p++) {
        for (int mode = 0; mode < 3; mode++) {
            int wt = mode == 0 ? 400 : 700;
            uint32_t fam = mode == 2 ? 1u : 0u;
            umber_extent a = umber_measure(g, sample, (uint32_t)strlen(sample), ref_pairs[p][0], wt, fam, 0, NULL, 0);
            umber_extent b = umber_measure(g, sample, (uint32_t)strlen(sample), ref_pairs[p][1], wt, fam, 0, NULL, 0);
            assert(b.width > a.width && b.line > a.line);
            assert(fabsf(b.width / ref_pairs[p][1] - a.width / ref_pairs[p][0]) < 1e-4f * (a.width / ref_pairs[p][0]));
            assert(fabsf(b.line / ref_pairs[p][1] - a.line / ref_pairs[p][0]) < 1e-4f * (a.line / ref_pairs[p][0]));
        }
    }

    /* Prime hinted integer cache at 14.0f, then enable continuous mode and verify cache isolation. */
    umber_extent hinted14 = umber_measure(g, sample, (uint32_t)strlen(sample), 14.0f, 400, 0, 0.0f, NULL, 0);
    umber_set_text_continuous(g, true);
    assert(umber_text_continuous(g));

    const float boundaries[5][3] = {
        {7.99f, 8.00f, 8.01f},    {13.99f, 14.00f, 14.01f},    {15.99f, 16.00f, 16.01f},
        {47.99f, 48.00f, 48.01f}, {127.99f, 128.00f, 128.01f},
    };
    for (int b = 0; b < 5; b++) {
        assert_continuous_triple(g, t, &mb, sample, 400, 0u, boundaries[b]); /* regular */
        assert_continuous_triple(g, t, &mb, sample, 700, 0u, boundaries[b]); /* real bold */
        assert_continuous_triple(g, t, &mb, sample, 700, 1u, boundaries[b]); /* synthetic bold */
    }

    /* Synthetic bold remains strictly wider than regular at every continuous size including 7.99 px. */
    umber_extent reg799 = umber_measure(g, sample, (uint32_t)strlen(sample), 7.99f, 400, 1u, 0.0f, NULL, 0);
    umber_extent sb799 = umber_measure(g, sample, (uint32_t)strlen(sample), 7.99f, 700, 1u, 0.0f, NULL, 0);
    assert(sb799.width > reg799.width + 10.0f);

    /* If a native Type 1 (.pfb) font is available on the host, verify continuous scaling is also
     * strike-independent and monotonic for non-SFNT scalable faces. */
    const char *pfb_path = "/usr/share/texmf-dist/fonts/type1/SIL/andika/andk-Regular.pfb";
    FILE *pfb_probe = fopen(pfb_path, "rb");
    if (pfb_probe != NULL) {
        fclose(pfb_probe);
        umber_face pfb_faces[1] = {{.path = pfb_path, .weight = 400, .family = 0}};
        assert(umber_faces(g, pfb_faces, 1) == 1);
        umber_set_text_continuous(g, true);
        const char *pfb_sample = "jAV office ffij";
        const float pfb_triples[3][3] = {
            {nextafterf(8.0f, 0.0f), 8.0f, nextafterf(8.0f, INFINITY)},
            {47.99f, 48.00f, 48.01f},
            {127.99f, 128.00f, 128.01f},
        };
        for (int b = 0; b < 3; b++) {
            assert_continuous_triple(g, t, &mb, pfb_sample, 400, 0u, pfb_triples[b]);
            assert_continuous_triple(g, t, &mb, pfb_sample, 700, 0u, pfb_triples[b]);
        }
        assert(umber_faces(g, faces, 3) == 1);
    }

    /* umber_faces() preserves continuous mode, and disabling restores hinted integer metrics cleanly. */
    assert(umber_faces(g, faces, 3) == 1);
    assert(umber_text_continuous(g));
    umber_set_text_continuous(g, false);
    assert(!umber_text_continuous(g));
    umber_extent hinted14_again = umber_measure(g, sample, (uint32_t)strlen(sample), 14.0f, 400, 0, 0.0f, NULL, 0);
    assert(extents_bitwise_equal(hinted14, hinted14_again));

    umber_target_close(t);
    umber_close(g);
}

static bool float_bits_equal(float a, float b) {
    uint32_t ba = 0, bb = 0;
    memcpy(&ba, &a, sizeof ba);
    memcpy(&bb, &b, sizeof bb);
    return ba == bb;
}

static void assert_hit_bitwise_equal(umber_text_hit_result a, umber_text_hit_result b) {
    assert(a.byte_offset == b.byte_offset);
    assert(float_bits_equal(a.caret_x, b.caret_x));
    assert(a.trailing == b.trailing);
}

static void assert_caret_bitwise_equal(umber_text_caret_rect a, umber_text_caret_rect b) {
    assert(float_bits_equal(a.x, b.x));
    assert(float_bits_equal(a.y, b.y));
    assert(float_bits_equal(a.height, b.height));
}

static void assert_sel_bitwise_equal(const umber_text_sel_rect *a, uint32_t na, const umber_text_sel_rect *b,
                                     uint32_t nb) {
    assert(na == nb);
    for (uint32_t i = 0; i < na; i++) {
        assert(float_bits_equal(a[i].x, b[i].x));
        assert(float_bits_equal(a[i].y, b[i].y));
        assert(float_bits_equal(a[i].width, b[i].width));
        assert(float_bits_equal(a[i].height, b[i].height));
    }
}

static void assert_query_cold_warm_parity(umber *warm, const umber_face *faces, int face_count, const char *text,
                                          uint32_t len, float size, int weight, uint32_t family, bool continuous,
                                          bool quarter) {
    char why[256] = "";
    umber *cold = umber_open(NULL, faces, face_count, why, sizeof why);
    assert(cold != NULL);
    umber_set_text_continuous(cold, continuous);
    umber_set_text_quarter(cold, quarter);
    umber_set_text_continuous(warm, continuous);
    umber_set_text_quarter(warm, quarter);

    /* Prime warm cache on the first query, then verify subsequent warm queries perform zero shaping. */
    umber_text_caret_rect c_end_warm = {0}, c_end_cold = {0};
    assert(umber_text_caret(warm, text, len, size, weight, family, len, &c_end_warm));
    assert(umber_text_caret(cold, text, len, size, weight, family, len, &c_end_cold));
    assert_caret_bitwise_equal(c_end_warm, c_end_cold);

    uint32_t saved_shapes = hb_shape_calls;
    float max_x = c_end_cold.x;
    for (uint32_t b = 0; b <= len; b++) {
        umber_text_caret_rect cw = {0}, cc = {0};
        assert(umber_text_caret(warm, text, len, size, weight, family, b, &cw));
        uint32_t shapes_after_warm = hb_shape_calls;
        assert(shapes_after_warm == saved_shapes);
        assert(umber_text_caret(cold, text, len, size, weight, family, b, &cc));
        saved_shapes = hb_shape_calls;
        assert_caret_bitwise_equal(cw, cc);
        if (cc.x > max_x) {
            max_x = cc.x;
        }
    }
    umber_text_caret_rect cw_clamp = {0}, cc_clamp = {0};
    assert(umber_text_caret(warm, text, len, size, weight, family, len + 77u, &cw_clamp));
    assert(hb_shape_calls == saved_shapes);
    assert(umber_text_caret(cold, text, len, size, weight, family, len + 77u, &cc_clamp));
    saved_shapes = hb_shape_calls;
    assert_caret_bitwise_equal(cw_clamp, cc_clamp);

    /* Hit-test sweep from before start to past end, including exact caret boundaries and midpoints. */
    float span = max_x > 1.0f ? max_x : 16.0f;
    for (int step = -2; step <= 42; step++) {
        float x = (float)step * (span / 40.0f);
        umber_text_hit_result hw = {0}, hc = {0};
        assert(umber_text_hit(warm, text, len, size, weight, family, x, &hw));
        assert(hb_shape_calls == saved_shapes);
        assert(umber_text_hit(cold, text, len, size, weight, family, x, &hc));
        saved_shapes = hb_shape_calls;
        assert_hit_bitwise_equal(hw, hc);
    }

    /* Selection rects across forward, reversed, mid-cluster, partial, full, and truncated-capacity queries. */
    const uint32_t pts[6] = {0u, len > 1u ? 1u : len, len / 3u, len / 2u, (len * 3u) / 4u, len};
    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 6; j++) {
            umber_text_sel_rect sw[8] = {0}, sc[8] = {0};
            uint32_t nw = umber_text_selection_rects(warm, text, len, size, weight, family, pts[i], pts[j], sw, 8);
            assert(hb_shape_calls == saved_shapes);
            uint32_t nc = umber_text_selection_rects(cold, text, len, size, weight, family, pts[i], pts[j], sc, 8);
            saved_shapes = hb_shape_calls;
            assert(nw == nc);
            uint32_t cap = nw < 8u ? nw : 8u;
            assert_sel_bitwise_equal(sw, cap, sc, cap);
            uint32_t nw0 = umber_text_selection_rects(warm, text, len, size, weight, family, pts[i], pts[j], NULL, 0);
            assert(hb_shape_calls == saved_shapes && nw0 == nc);
        }
    }

    umber_close(cold);
}

static void test_cluster_cache_parity_and_eviction(const char *regular, const char *bold, const char *fallback) {
    char why[256] = "";
    umber_face faces[3] = {
        {.path = regular, .family = 0, .weight = 400, .group = 0},
        {.path = bold, .family = 0, .weight = 700, .group = 0},
        {.path = fallback, .family = 1, .weight = 400, .group = 0},
    };
    umber *warm = umber_open(NULL, faces, 3, why, sizeof why);
    assert(warm != NULL);

    /* 1. Bit-for-bit cold vs warm parity across ASCII, UTF-8, combining marks, ZWJ emoji, and BiDi. */
    const char *ascii = "The quick brown fox jumps over 1234567890!";
    const char *utf8 = "caf\xC3\xA9 \xCE\xB1\xCE\xB2\xCE\xB3 \xE2\x94\x80\xE2\x94\x82 ok";
    const char *combining = "cafe\xCC\x81 a\xCC\x80\xCC\x81 e\xCC\x82!";
    const char *zwj_emoji = "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7 "
                            "\xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD \xF0\x9F\x87\xBA\xF0\x9F\x87\xB8 ok";
    const char *samples[] = {ascii, utf8, combining, zwj_emoji, ""};
    for (size_t i = 0; i < sizeof samples / sizeof *samples; i++) {
        uint32_t slen = (uint32_t)strlen(samples[i]);
        assert_query_cold_warm_parity(warm, faces, 3, samples[i], slen, 16.0f, 400, 0, false, false);
        assert_query_cold_warm_parity(warm, faces, 3, samples[i], slen, 19.5f, 700, 0, false, false);
        assert_query_cold_warm_parity(warm, faces, 3, samples[i], slen, 16.0f, 400, 0, true, false);
        assert_query_cold_warm_parity(warm, faces, 3, samples[i], slen, 16.0f, 400, 0, false, true);
        assert_query_cold_warm_parity(warm, faces, 3, samples[i], slen, 16.0f, 400, 1, false, false);
    }

    /* Unregistered family stays safe and bit-identical between cold and warm. */
    assert_query_cold_warm_parity(warm, faces, 3, "fallback", 8, 16.0f, 400, 99, false, false);

    /* Proportional ligatures & kerning parity when a proportional font is installed. */
    const char *propo = find_proportional_font();
    if (propo != NULL) {
        umber_face pfaces[2] = {
            {.path = propo, .family = 0, .weight = 400, .group = 0},
            {.path = fallback, .family = 1, .weight = 400, .group = 0},
        };
        umber *pwarm = umber_open(NULL, pfaces, 2, why, sizeof why);
        assert(pwarm != NULL);
        const char *ligs = "fi fl ffi AV office";
        assert_query_cold_warm_parity(pwarm, pfaces, 2, ligs, (uint32_t)strlen(ligs), 24.0f, 400, 0, false, false);
        assert_query_cold_warm_parity(pwarm, pfaces, 2, ligs, (uint32_t)strlen(ligs), 24.0f, 400, 0, true, false);
        umber_close(pwarm);
    }

    /* RTL Hebrew & mixed BiDi parity (non-monotonic fallback still hits cache with zero re-shaping). */
    umber_face bidi_faces[2] = {
        {.path = fallback, .family = 0, .weight = 400, .group = 0},
        {.path = regular, .family = 1, .weight = 400, .group = 0},
    };
    umber *bwarm = umber_open(NULL, bidi_faces, 2, why, sizeof why);
    assert(bwarm != NULL);
    const char *heb = "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D";
    const char *bidi = "abc \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D def";
    assert_query_cold_warm_parity(bwarm, bidi_faces, 2, heb, (uint32_t)strlen(heb), 18.0f, 400, 0, false, false);
    assert_query_cold_warm_parity(bwarm, bidi_faces, 2, bidi, (uint32_t)strlen(bidi), 18.0f, 400, 0, false, false);
    umber_close(bwarm);

    const char *arabic = find_arabic_font();
    if (arabic != NULL) {
        umber_face afaces[2] = {
            {.path = regular, .family = 0, .weight = 400, .group = 0},
            {.path = arabic, .family = 1, .weight = 400, .group = 0},
        };
        umber *awarm = umber_open(NULL, afaces, 2, why, sizeof why);
        assert(awarm != NULL);
        const char *mix_ar = "hi \xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7 \xD9\x84\xD8\xA7 ok";
        assert_query_cold_warm_parity(awarm, afaces, 2, mix_ar, (uint32_t)strlen(mix_ar), 18.0f, 400, 0, false, false);
        umber_close(awarm);
    }

    /* 2. Font replacement via umber_faces() cleanly invalidates cached cluster layouts. */
    umber_face swapped_faces[2] = {
        {.path = fallback, .family = 0, .weight = 400, .group = 0},
        {.path = bold, .family = 0, .weight = 700, .group = 0},
    };
    assert(umber_faces(warm, swapped_faces, 2) == 1);
    assert_query_cold_warm_parity(warm, swapped_faces, 2, ascii, (uint32_t)strlen(ascii), 16.0f, 400, 0, false, false);
    umber_close(warm);

    /* 3. Hash collision safety: forced same hash distinguishes equal-length strings by exact bytes. */
    umber_text *t = umber_text_open(faces, 3, why, sizeof why);
    assert(t != NULL);
    collide_run_keys = true;
    const char *col_a = "AlphaBeta0001";
    const char *col_b = "WWWWWiiii0002";
    umber_text_caret_rect ca1 = {0}, cb1 = {0}, ca2 = {0}, cb2 = {0};
    assert(umber_text_query_caret(t, col_a, 13, 16.0f, 400, 0, 5, &ca1));
    assert(umber_text_query_caret(t, col_b, 13, 16.0f, 400, 0, 5, &cb1));
    hb_shape_calls = 0;
    assert(umber_text_query_caret(t, col_a, 13, 16.0f, 400, 0, 5, &ca2));
    assert(umber_text_query_caret(t, col_b, 13, 16.0f, 400, 0, 5, &cb2));
    assert(hb_shape_calls == 0);
    assert_caret_bitwise_equal(ca1, ca2);
    assert_caret_bitwise_equal(cb1, cb2);
    collide_run_keys = false;
    umber_text_close(t);

    /* 4. LRU slot eviction (128 slots): MRU promoted entry survives while true LRU is evicted. */
    t = umber_text_open(faces, 3, why, sizeof why);
    assert(t != NULL);
    umber_text_caret_rect c0 = {0}, c1 = {0}, cr = {0};
    char key[64];
    for (int i = 0; i < 128; i++) {
        int n = snprintf(key, sizeof key, "lru-slot-entry-%04d", i);
        assert(n > 0);
        assert(umber_text_query_caret(t, key, (uint32_t)n, 16.0f, 400, 0, (uint32_t)n, &cr));
        if (i == 0) {
            c0 = cr;
        } else if (i == 1) {
            c1 = cr;
        }
    }
    umber_text_stats st0 = {0}, st1 = {0}, st2 = {0};
    umber_text_stats_get(t, &st0);
    assert(st0.cluster_misses == 128u && st0.cluster_hits == 0u && st0.cluster_evictions == 0u);

    /* Promote entry 0 to MRU; entry 1 becomes the LRU victim. */
    hb_shape_calls = 0;
    assert(umber_text_query_caret(t, "lru-slot-entry-0000", 19, 16.0f, 400, 0, 19, &cr));
    assert(hb_shape_calls == 0);
    assert_caret_bitwise_equal(cr, c0);

    /* Insert entry 128 -> evicts entry 1, keeping entry 0 warm. */
    assert(umber_text_query_caret(t, "lru-slot-entry-0128", 19, 16.0f, 400, 0, 19, &cr));
    umber_text_stats_get(t, &st1);
    assert(st1.cluster_evictions == 1u);

    hb_shape_calls = 0;
    assert(umber_text_query_caret(t, "lru-slot-entry-0000", 19, 16.0f, 400, 0, 19, &cr));
    assert(hb_shape_calls == 0);
    assert_caret_bitwise_equal(cr, c0);

    /* Entry 1 was evicted, so querying it must miss and re-shape, still matching c1 bit-for-bit. */
    hb_shape_calls = 0;
    assert(umber_text_query_caret(t, "lru-slot-entry-0001", 19, 16.0f, 400, 0, 19, &cr));
    assert(hb_shape_calls > 0);
    assert_caret_bitwise_equal(cr, c1);
    umber_text_stats_get(t, &st2);
    assert(st2.cluster_misses == st1.cluster_misses + 1u);

    /* 5. Byte-budget eviction (4 MiB cap reached with <128 entries) & giant outlier (>64 KiB) uncached fallback. */
    size_t chunk_len = 16384u;
    char *chunk = malloc(chunk_len);
    assert(chunk != NULL);
    memset(chunk, 'A', chunk_len);
    umber_text_stats sb0 = {0}, sb1 = {0};
    umber_text_stats_get(t, &sb0);
    for (int i = 0; i < 20; i++) {
        chunk[0] = (char)('A' + i);
        assert(umber_text_query_caret(t, chunk, (uint32_t)chunk_len, 16.0f, 400, 0, (uint32_t)chunk_len, &cr));
        assert(cr.x > 10000.0f);
    }
    umber_text_stats_get(t, &sb1);
    assert(sb1.cluster_evictions > sb0.cluster_evictions);
    free(chunk);

    /* Keep a warm sentinel, then query a >64 KiB outlier string: sentinel must NOT be evicted. */
    assert(umber_text_query_caret(t, "outlier-sentinel", 16, 16.0f, 400, 0, 16, &cr));
    size_t giant_len = 70000u;
    char *giant = malloc(giant_len);
    assert(giant != NULL);
    memset(giant, 'M', giant_len);
    umber_text_caret_rect g_end = {0}, g_mid = {0};
    umber_text_hit_result g_hit = {0};
    umber_text_sel_rect g_sel = {0};
    assert(umber_text_query_caret(t, giant, (uint32_t)giant_len, 16.0f, 400, 0, (uint32_t)giant_len, &g_end));
    assert(umber_text_query_caret(t, giant, (uint32_t)giant_len, 16.0f, 400, 0, 35000u, &g_mid));
    assert(g_mid.x > 0.0f && g_mid.x < g_end.x);
    assert(umber_text_query_hit(t, giant, (uint32_t)giant_len, 16.0f, 400, 0, g_mid.x + 1.0f, &g_hit));
    assert(g_hit.byte_offset == 35000u);
    assert(umber_text_query_selection(t, giant, (uint32_t)giant_len, 16.0f, 400, 0, 1000u, 2000u, &g_sel, 1) == 1u);
    assert(g_sel.width > 0.0f);
    free(giant);

    hb_shape_calls = 0;
    umber_text_caret_rect sent_again = {0};
    assert(umber_text_query_caret(t, "outlier-sentinel", 16, 16.0f, 400, 0, 16, &sent_again));
    assert(hb_shape_calls == 0);
    assert_caret_bitwise_equal(sent_again, cr);
    umber_text_close(t);
}

static void test_drag_selection_benchmark(const char *regular, const char *bold, const char *fallback) {
    char why[256] = "";
    umber_face faces[3] = {
        {.path = regular, .family = 0, .weight = 400, .group = 0},
        {.path = bold, .family = 0, .weight = 700, .group = 0},
        {.path = fallback, .family = 1, .weight = 400, .group = 0},
    };
    enum { LINE_LEN = 4096, MOTION_EVENTS = 200 };
    char line[LINE_LEN + 1];
    const char *pat =
        "static bool umber_drag_selection_bench(uint32_t idx, float x) { return idx > 0 && x >= 0.0f; }  ";
    size_t pat_len = strlen(pat);
    for (size_t i = 0; i < LINE_LEN; i++) {
        line[i] = pat[i % pat_len];
    }
    line[LINE_LEN] = '\0';

    /* Reference caret bounds and cold baseline (uncached per-query shaping). */
    umber_text *cold_t = umber_text_open(faces, 3, why, sizeof why);
    assert(cold_t != NULL);
    umber_text_caret_rect end_c = {0};
    assert(umber_text_query_caret(cold_t, line, LINE_LEN, 16.0f, 400, 0, LINE_LEN, &end_c));
    float total_w = end_c.x;
    assert(total_w > 10000.0f);
    umber_text_close(cold_t);

    /* Measure uncached cost: 10 fresh cold queries (5 queries/event * 2 events) scaled to MOTION_EVENTS. */
    enum { COLD_EVENTS = 4 };
    double cold_us = 0.0;
    for (int e = 0; e < COLD_EVENTS; e++) {
        float x_focus = total_w * ((float)(e + 1) / (float)(COLD_EVENTS + 1));
        uint32_t anchor = LINE_LEN / 4u;
        umber_text_hit_result h1 = {0}, h2 = {0};
        umber_text_caret_rect ca = {0}, cf = {0};
        umber_text_sel_rect sr[4] = {0};
        for (int q = 0; q < 5; q++) {
            umber_text *ct = umber_text_open(faces, 3, why, sizeof why);
            assert(ct != NULL);
            /* Warm sized face so timing reflects shaping + cluster layout, not FT_New_Face. */
            umber_text_caret_rect prime = {0};
            assert(umber_text_query_caret(ct, "x", 1, 16.0f, 400, 0, 1, &prime));
            double t0 = monotonic_us();
            if (q == 0) {
                assert(umber_text_query_hit(ct, line, LINE_LEN, 16.0f, 400, 0, x_focus, &h1));
            } else if (q == 1) {
                assert(umber_text_query_caret(ct, line, LINE_LEN, 16.0f, 400, 0, anchor, &ca));
            } else if (q == 2) {
                assert(umber_text_query_caret(ct, line, LINE_LEN, 16.0f, 400, 0, h1.byte_offset, &cf));
            } else if (q == 3) {
                assert(umber_text_query_selection(ct, line, LINE_LEN, 16.0f, 400, 0, anchor, h1.byte_offset, sr, 4) >=
                       1u);
            } else {
                assert(umber_text_query_hit(ct, line, LINE_LEN, 16.0f, 400, 0, x_focus + 2.0f, &h2));
            }
            cold_us += monotonic_us() - t0;
            umber_text_close(ct);
        }
    }
    double cold_per_event_us = cold_us / COLD_EVENTS;

    /* Warm cached drag-selection sweep: 200 motion events x 5 queries/event = 1,000 queries. */
    umber_text *warm_t = umber_text_open(faces, 3, why, sizeof why);
    assert(warm_t != NULL);
    umber_text_caret_rect seed_c = {0};
    assert(umber_text_query_caret(warm_t, line, LINE_LEN, 16.0f, 400, 0, 0, &seed_c));
    hb_shape_calls = 0;
    uint32_t anchor = LINE_LEN / 4u;
    double warm_t0 = monotonic_us();
    for (int e = 0; e < MOTION_EVENTS; e++) {
        float x_focus = total_w * ((float)(e + 1) / (float)(MOTION_EVENTS + 1));
        umber_text_hit_result h1 = {0}, h2 = {0};
        umber_text_caret_rect ca = {0}, cf = {0};
        umber_text_sel_rect sr[4] = {0};
        assert(umber_text_query_hit(warm_t, line, LINE_LEN, 16.0f, 400, 0, x_focus, &h1));
        assert(umber_text_query_caret(warm_t, line, LINE_LEN, 16.0f, 400, 0, anchor, &ca));
        assert(umber_text_query_caret(warm_t, line, LINE_LEN, 16.0f, 400, 0, h1.byte_offset, &cf));
        uint32_t nsel =
            umber_text_query_selection(warm_t, line, LINE_LEN, 16.0f, 400, 0, anchor, h1.byte_offset, sr, 4);
        assert(h1.byte_offset == anchor ? nsel == 0u : nsel == 1u);
        assert(umber_text_query_hit(warm_t, line, LINE_LEN, 16.0f, 400, 0, x_focus + 2.0f, &h2));
    }
    double warm_total_us = monotonic_us() - warm_t0;
    double warm_per_event_us = warm_total_us / MOTION_EVENTS;
    assert(hb_shape_calls == 0);

    umber_text_stats st = {0};
    umber_text_stats_get(warm_t, &st);
    assert(st.cluster_misses == 1u);
    assert(st.cluster_hits == (uint64_t)MOTION_EVENTS * 5u);

    if (getenv("UMBER_TEXT_BENCH") != NULL) {
        printf("bench drag_selection (len=%d, 5q/event, %d events): cold_event_us=%.2f warm_event_us=%.3f "
               "speedup=%.1fx\n",
               LINE_LEN, MOTION_EVENTS, cold_per_event_us, warm_per_event_us,
               warm_per_event_us > 0.0 ? cold_per_event_us / warm_per_event_us : 0.0);
    }
    umber_text_close(warm_t);
}

int main(int argc, char **argv) {
    if (argc != 4) {
        fprintf(stderr, "usage: %s REGULAR.ttf BOLD.ttf FALLBACK.ttf\n", argv[0]);
        return 2;
    }
    test_umber_base_arithmetic();
    test_umber_base_utf8();
    test_uax29_grapheme_and_word_boundaries();
    test_face_limit_and_measure(argv[1], argv[2], argv[3]);
    test_ellipsize(argv[1], argv[3]);
    test_malformed_utf8_text(argv[1], argv[3]);
    test_ellipsize_shaping_failures(argv[1]);
    test_text_numeric_domain(argv[1], argv[2]);
    test_mock_lenses_and_clipped_glyph_pixels(argv[1]);
    test_atlas_pinned_region_retry(argv[1], false);
    test_atlas_pinned_region_retry(argv[1], true);
    test_fractional_scale(argv[1]);
    test_continuous_scale_continuity(argv[1], argv[2]);
    test_sized_lru_and_long_text(argv[1]);
    test_run_keys(argv[1]);
    test_run_cache_fallback_weight(argv[1], argv[3]);
    test_measure_cache_parity_and_truncation(argv[1], argv[2], argv[3]);
    test_sparse_atlas_dirty_and_clip_cull(argv[1], argv[3]);
    test_generational_cache_pressure_and_benchmark(argv[1], argv[3]);
    test_clear_fill_culling_linear();
    test_text_geometry_queries(argv[1], argv[2], argv[3]);
    test_text_geometry_rtl_and_bidi(argv[1], argv[3]);
    test_cluster_cache_parity_and_eviction(argv[1], argv[2], argv[3]);
    test_drag_selection_benchmark(argv[1], argv[2], argv[3]);
    test_multiscript_fallback_and_thai(argv[1], argv[2], argv[3]);
    test_quarter_layout(argv[1]);
    test_quarter_run_phases(argv[1], argv[3]);
    test_text_optics_api(argv[1]);
    test_glyph_ink_cache_parity(argv[1], argv[2], argv[3]);
    const char *emoji = getenv("UMBER_TEST_COLOUR_FONT");
    if (emoji != NULL) {
        test_shared_atlas_index(argv[1], emoji);
        test_strike_scale(emoji);
        test_fractional_emoji_pack(argv[1], emoji);
    }
    printf("test_text OK\n");
    return 0;
}
