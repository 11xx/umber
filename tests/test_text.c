/* Standalone core and text tests (linked against sanitized libumber.a).
 * Usage: test_text REGULAR.ttf BOLD.ttf FALLBACK.ttf */
#include "backend.h"
#include "umber.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct mock_backend {
    umber_backend base;
    uint32_t last_instances;
    uint32_t last_ops;
    uint32_t last_takes;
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

    /* Exceeding MAX_SIZED (256) sized faces resets cleanly without OOB writes. */
    for (int px = 8; px < 280; px++) {
        umber_extent e = umber_measure(g, "A", 1, (float)px, 400, 0, 0.0f, NULL, 0);
        assert(e.width > 0.0f);
    }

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

    /* Exercise atlas refill by drawing many large glyph sizes in one backend. */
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
    }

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
    test_mock_lenses_and_clipped_glyph_pixels(argv[1]);
    printf("test_text OK\n");
    return 0;
}
