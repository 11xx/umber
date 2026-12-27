/* Tests for libumber_cpu: shape rasterization, dynamic image slots, text optics parity,
 * and multi-script text hit/caret/selection geometry.
 * Usage: test_cpu REGULAR.ttf BOLD.ttf FALLBACK.ttf */
#define _POSIX_C_SOURCE 199309L
#include "cpu.h"
#include "umber.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define RGBA(r, g, b, a) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))

static const uint8_t *px_at(const uint8_t *buf, int w, int x, int y) {
    return buf + ((size_t)y * (size_t)w + (size_t)x) * 4u;
}

static uint8_t *read_file_bytes(const char *path, size_t *out_size) {
    FILE *fp = fopen(path, "rb");
    assert(fp != NULL);
    assert(fseek(fp, 0, SEEK_END) == 0);
    long sz = ftell(fp);
    assert(sz > 0);
    rewind(fp);
    uint8_t *buf = malloc((size_t)sz);
    assert(buf != NULL);
    assert(fread(buf, 1u, (size_t)sz, fp) == (size_t)sz);
    fclose(fp);
    *out_size = (size_t)sz;
    return buf;
}

static void test_open_close_and_shapes(void) {
    char why[128] = "";
    assert(umber_cpu_open(NULL, -1, why, sizeof why) == NULL && why[0] != '\0');
    why[0] = '\0';
    assert(umber_cpu_open(NULL, 1, why, sizeof why) == NULL && why[0] != '\0');
    umber_cpu_close(NULL);

    umber_cpu *c = umber_cpu_open(NULL, 0, why, sizeof why);
    assert(c != NULL);

    enum { W = 120, H = 96 };
    /* Intentionally offset buffer by +1 byte to prove strict-aliasing and alignment safety under UBSan. */
    uint8_t *raw = calloc(1u, (size_t)W * (size_t)H * 4u + 8u);
    assert(raw != NULL);
    uint8_t *buf = raw + 1;

    int32_t clips[4] = {0, 0, 110, 90};
    umber_material mats[2] = {umber_default_material(), umber_default_material()};
    mats[0].base_colour[0] = 0.0f;
    mats[0].base_colour[1] = 1.0f;
    mats[0].base_colour[2] = 0.0f;
    mats[0].base_colour[3] = 1.0f;
    mats[1].transmission = 1.0f;
    mats[1].fallback_colour[0] = 0.0f;
    mats[1].fallback_colour[1] = 0.0f;
    mats[1].fallback_colour[2] = 1.0f;
    mats[1].fallback_colour[3] = 1.0f;
    umber_material_placement pls[2] = {umber_default_placement(0u), umber_default_placement(1u)};
    pls[0].fallbacks = 1u;

    umber_command cmds[] = {
        {.kind = UMBER_FILL, .x = 4.0f, .y = 4.0f, .w = 24.0f, .h = 20.0f, .colour = RGBA(220, 40, 20, 255)},
        {.kind = UMBER_GRADIENT,
         .x = 34.0f,
         .y = 4.0f,
         .w = 32.0f,
         .h = 20.0f,
         .colour = RGBA(10, 20, 30, 255),
         .colour2 = RGBA(250, 200, 100, 255),
         .p = {0.0f}},
        {.kind = UMBER_BORDER,
         .x = 72.0f,
         .y = 4.0f,
         .w = 24.0f,
         .h = 24.0f,
         .colour = RGBA(255, 255, 255, 255),
         .colour2 = RGBA(0, 128, 255, 255),
         .p = {3.0f, 0.0f, (float)UMBER_BORDER_SPECULAR, 0.5f}},
        {.kind = UMBER_ARC,
         .x = 4.0f,
         .y = 34.0f,
         .w = 32.0f,
         .h = 32.0f,
         .colour = RGBA(255, 220, 0, 255),
         .p = {5.0f, 0.0f, 0.25f}},
        {.kind = UMBER_SHADOW,
         .x = 46.0f,
         .y = 40.0f,
         .w = 20.0f,
         .h = 20.0f,
         .colour = RGBA(0, 0, 0, 200),
         .p = {10.0f}},
        {.kind = UMBER_PUNCH, .x = 8.0f, .y = 8.0f, .w = 8.0f, .h = 8.0f},
        {.kind = UMBER_MATERIAL, .x = 76.0f, .y = 38.0f, .w = 16.0f, .h = 16.0f, .ref = 0u},
        /* Skipped fallback for opaque material above. */
        {.kind = UMBER_FILL, .x = 76.0f, .y = 38.0f, .w = 16.0f, .h = 16.0f, .colour = RGBA(255, 0, 255, 255)},
        {.kind = UMBER_MATERIAL, .x = 96.0f, .y = 38.0f, .w = 12.0f, .h = 16.0f, .ref = 1u},
        /* Clipped fill extending past clip x=110. */
        {.kind = UMBER_FILL,
         .clip = 1u,
         .x = 104.0f,
         .y = 66.0f,
         .w = 14.0f,
         .h = 14.0f,
         .colour = RGBA(80, 90, 100, 255)},
        /* Non-finite coordinates must safely no-op. */
        {.kind = UMBER_FILL, .x = NAN, .y = 0.0f, .w = 10.0f, .h = 10.0f, .colour = RGBA(255, 0, 0, 255)},
    };
    umber_frame fr = {
        .commands = cmds,
        .count = (uint32_t)(sizeof cmds / sizeof *cmds),
        .clips = clips,
        .clip_count = 1u,
        .clear = RGBA(20, 30, 40, 255),
        .materials = mats,
        .material_count = 2u,
        .placements = pls,
        .placement_count = 2u,
    };
    assert(umber_cpu_draw(c, &fr, buf, W, H));

    /* Clear pixel. */
    const uint8_t *bg = px_at(buf, W, 0, 0);
    assert(bg[0] == 20 && bg[1] == 30 && bg[2] == 40 && bg[3] == 255);
    /* Fill + Punch hole inside fill. */
    const uint8_t *fill_p = px_at(buf, W, 20, 12);
    assert(fill_p[0] == 220 && fill_p[1] == 40 && fill_p[2] == 20 && fill_p[3] == 255);
    const uint8_t *punch_p = px_at(buf, W, 12, 12);
    assert(punch_p[0] == 0 && punch_p[1] == 0 && punch_p[2] == 0 && punch_p[3] == 0);
    /* Gradient left vs right. */
    const uint8_t *gl = px_at(buf, W, 35, 14);
    const uint8_t *gr = px_at(buf, W, 64, 14);
    assert(gr[0] > gl[0] + 150 && gr[1] > gl[1] + 100);
    /* Border edge lit, center untouched. */
    const uint8_t *be = px_at(buf, W, 73, 16);
    const uint8_t *bc = px_at(buf, W, 84, 16);
    assert(be[0] > 100 && bc[0] == 20 && bc[1] == 30 && bc[2] == 40);
    /* Arc top-right quadrant (0..0.25 turn from 12 o'clock clockwise) lit; bottom-left unlit. */
    const uint8_t *arc_on = px_at(buf, W, 29, 41);
    const uint8_t *arc_off = px_at(buf, W, 11, 59);
    assert(arc_on[0] > 200 && arc_on[1] > 180);
    assert(arc_off[0] == 20 && arc_off[1] == 30 && arc_off[2] == 40);
    /* Shadow darkens outside its box. */
    const uint8_t *sh = px_at(buf, W, 44, 50);
    assert(sh[2] < 40);
    /* Opaque material drew green (not magenta fallback); transmissive drew blue fallback. */
    const uint8_t *om = px_at(buf, W, 82, 46);
    assert(om[0] == 0 && om[1] == 255 && om[2] == 0);
    const uint8_t *tm = px_at(buf, W, 102, 46);
    assert(tm[0] == 0 && tm[1] == 0 && tm[2] == 255);
    /* Clip boundary at x=110 respected. */
    const uint8_t *cl_in = px_at(buf, W, 108, 72);
    const uint8_t *cl_out = px_at(buf, W, 112, 72);
    assert(cl_in[0] == 80 && cl_out[0] == 20);

    free(raw);
    umber_cpu_close(c);
}

static void test_dynamic_image_slots(void) {
    char why[128] = "";
    umber_cpu *c = umber_cpu_open(NULL, 0, why, sizeof why);
    assert(c != NULL);

    uint8_t img_a[4 * 4 * 4];
    uint8_t img_b[4 * 4 * 4];
    for (int i = 0; i < 16; i++) {
        img_a[4 * i + 0] = 240u;
        img_a[4 * i + 1] = 60u;
        img_a[4 * i + 2] = 20u;
        img_a[4 * i + 3] = 255u;
        img_b[4 * i + 0] = 20u;
        img_b[4 * i + 1] = 210u;
        img_b[4 * i + 2] = 230u;
        img_b[4 * i + 3] = 255u;
    }

    /* Slot bounds and dynamic growth past 256 up to UMBER_MAX_IMAGES. */
    assert(!umber_cpu_set_image(c, 0u, 4, 4, img_a));
    assert(!umber_cpu_set_image(c, (uint32_t)UMBER_MAX_IMAGES + 1u, 4, 4, img_a));
    assert(umber_cpu_set_image(c, 300u, 4, 4, img_a));
    assert(umber_cpu_set_image(c, (uint32_t)UMBER_MAX_IMAGES, 4, 4, img_b));

    uint8_t buf[32 * 16 * 4];
    umber_command cmds[2] = {
        {.kind = UMBER_IMAGE,
         .x = 2.0f,
         .y = 2.0f,
         .w = 10.0f,
         .h = 10.0f,
         .colour = RGBA(255, 255, 255, 255),
         .ref = 300u},
        {.kind = UMBER_IMAGE,
         .x = 16.0f,
         .y = 2.0f,
         .w = 10.0f,
         .h = 10.0f,
         .colour = RGBA(255, 255, 255, 255),
         .ref = (uint32_t)UMBER_MAX_IMAGES},
    };
    umber_frame fr = {.commands = cmds, .count = 2u, .clear = RGBA(0, 0, 0, 255)};
    assert(umber_cpu_draw(c, &fr, buf, 32, 16));
    const uint8_t *pa = px_at(buf, 32, 7, 7);
    const uint8_t *pb = px_at(buf, 32, 21, 7);
    assert(pa[0] == 240u && pa[1] == 60u && pa[2] == 20u);
    assert(pb[0] == 20u && pb[1] == 210u && pb[2] == 230u);

    /* Dropping slot 300 leaves it empty while slot UMBER_MAX_IMAGES remains intact. */
    umber_cpu_drop_image(c, 300u);
    assert(umber_cpu_draw(c, &fr, buf, 32, 16));
    assert(px_at(buf, 32, 7, 7)[0] == 0u);
    assert(px_at(buf, 32, 21, 7)[1] == 210u);

    umber_cpu_close(c);
}

typedef struct cpu_take_ctx {
    int frees;
    uint8_t *last_ptr;
} cpu_take_ctx;

static void cpu_take_free(void *ctx, uint8_t *rgba) {
    cpu_take_ctx *t = (cpu_take_ctx *)ctx;
    t->frees++;
    t->last_ptr = rgba;
    free(rgba);
}

static void fill_solid(uint8_t *dst, int pixels, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    for (int i = 0; i < pixels; i++) {
        dst[4 * i + 0] = r;
        dst[4 * i + 1] = g;
        dst[4 * i + 2] = b;
        dst[4 * i + 3] = a;
    }
}

static void test_dynamic_images_phase_b(void) {
    char why[128] = "";
    umber_cpu *c = umber_cpu_open(NULL, 0, why, sizeof why);
    assert(c != NULL);

    /* 1. umber_cpu_set_image_ex flags, same-size overwrite, and invalid flags. */
    uint8_t atlas[16 * 16 * 4];
    fill_solid(atlas, 16 * 16, 10u, 20u, 30u, 255u);
    assert(!umber_cpu_set_image_ex(c, 1u, 16, 16, atlas, 1u << 10));
    assert(umber_cpu_set_image_ex(c, 1u, 16, 16, atlas, UMBER_IMAGE_OPAQUE | UMBER_IMAGE_VOLATILE));

    /* 2. Sub-image atlas patching + bounds validation + UV crop rendering. */
    uint8_t tile_tl[8 * 8 * 4];
    uint8_t tile_br[8 * 8 * 4];
    fill_solid(tile_tl, 8 * 8, 220u, 40u, 30u, 255u);
    fill_solid(tile_br, 8 * 8, 30u, 210u, 90u, 255u);
    assert(umber_cpu_set_image_subrect(c, 1u, 0, 0, 8, 8, tile_tl, UMBER_IMAGE_OPAQUE));
    assert(umber_cpu_set_image_subrect(c, 1u, 8, 8, 8, 8, tile_br, UMBER_IMAGE_OPAQUE));
    /* Out-of-bounds, empty slot, and unknown flag must fail without corrupting slot 1. */
    assert(!umber_cpu_set_image_subrect(c, 1u, -1, 0, 4, 4, tile_tl, 0u));
    assert(!umber_cpu_set_image_subrect(c, 1u, 12, 0, 8, 8, tile_tl, 0u));
    assert(!umber_cpu_set_image_subrect(c, 1u, 0, 12, 8, 8, tile_tl, 0u));
    assert(!umber_cpu_set_image_subrect(c, 1u, 0, 0, 0, 4, tile_tl, 0u));
    assert(!umber_cpu_set_image_subrect(c, 1u, 0, 0, 4, 4, tile_tl, 1u << 8));
    assert(!umber_cpu_set_image_subrect(c, 2u, 0, 0, 4, 4, tile_tl, 0u));

    uint8_t fb[32 * 16 * 4];
    umber_command cmds[3] = {
        {.kind = UMBER_IMAGE,
         .x = 0.0f,
         .y = 0.0f,
         .w = 16.0f,
         .h = 16.0f,
         .colour = RGBA(255, 255, 255, 255),
         .ref = 1u},
        {.kind = UMBER_IMAGE,
         .x = 16.0f,
         .y = 0.0f,
         .w = 8.0f,
         .h = 8.0f,
         .colour = RGBA(255, 255, 255, 255),
         .p = {0.0f, 0.0f, 0.5f, 0.5f},
         .ref = 1u},
        {.kind = UMBER_IMAGE,
         .x = 24.0f,
         .y = 8.0f,
         .w = 8.0f,
         .h = 8.0f,
         .colour = RGBA(255, 255, 255, 255),
         .p = {0.5f, 0.5f, 1.0f, 1.0f},
         .ref = 1u},
    };
    umber_frame fr = {.commands = cmds, .count = 3u, .clear = RGBA(0, 0, 0, 255)};
    assert(umber_cpu_draw(c, &fr, fb, 32, 16));
    assert(px_at(fb, 32, 3, 3)[0] == 220u && px_at(fb, 32, 3, 3)[1] == 40u);
    assert(px_at(fb, 32, 12, 3)[0] == 10u && px_at(fb, 32, 12, 3)[2] == 30u);
    assert(px_at(fb, 32, 12, 12)[1] == 210u && px_at(fb, 32, 12, 12)[2] == 90u);
    assert(px_at(fb, 32, 20, 4)[0] == 220u && px_at(fb, 32, 20, 4)[1] == 40u);
    assert(px_at(fb, 32, 28, 12)[1] == 210u && px_at(fb, 32, 28, 12)[2] == 90u);

    /* 3. Ownership-transfer upload helper (custom free_fn on adopt/drop/close/error + NULL free_fn). */
    cpu_take_ctx ctx = {0};
    uint8_t *owned1 = malloc(4u * 4u * 4u);
    assert(owned1 != NULL);
    fill_solid(owned1, 16, 100u, 150u, 200u, 255u);
    assert(umber_cpu_set_image_take(c, 5u, 4, 4, owned1, cpu_take_free, &ctx, UMBER_IMAGE_OPAQUE));
    assert(ctx.frees == 0);
    umber_cpu_drop_image(c, 5u);
    assert(ctx.frees == 1 && ctx.last_ptr == owned1);

    uint8_t *owned_err = malloc(4u * 4u * 4u);
    assert(owned_err != NULL);
    assert(!umber_cpu_set_image_take(c, 0u, 4, 4, owned_err, cpu_take_free, &ctx, 0u));
    assert(ctx.frees == 2 && ctx.last_ptr == owned_err);
    assert(!umber_cpu_set_image_take(c, 5u, 4, 4, NULL, cpu_take_free, &ctx, 0u));
    assert(ctx.frees == 2);

    uint8_t *owned2 = malloc(4u * 4u * 4u);
    assert(owned2 != NULL);
    fill_solid(owned2, 16, 12u, 34u, 56u, 255u);
    assert(umber_cpu_set_image_take(c, 6u, 4, 4, owned2, cpu_take_free, &ctx, 0u));
    uint8_t *owned_std = malloc(4u * 4u * 4u);
    assert(owned_std != NULL);
    fill_solid(owned_std, 16, 78u, 90u, 12u, 255u);
    assert(umber_cpu_set_image_take(c, 7u, 4, 4, owned_std, NULL, NULL, 0u));
    umber_cpu_close(c);
    assert(ctx.frees == 3 && ctx.last_ptr == owned2);
}

static void test_text_optics_and_geometry(const char *regular_path, const char *bold_path, const char *fallback_path) {
    size_t mem_sz = 0u;
    uint8_t *mem_font = read_file_bytes(regular_path, &mem_sz);

    umber_face faces[3] = {
        {.data = mem_font, .size = mem_sz, .family = 0, .weight = 400, .group = 0},
        {.path = bold_path, .family = 0, .weight = 700, .group = 0},
        {.path = fallback_path, .family = 1, .weight = 400, .group = 0},
    };
    char why[128] = "";
    umber_cpu *c = umber_cpu_open(faces, 3, why, sizeof why);
    free(mem_font); /* prove umber_cpu_open copied memory font bytes */
    assert(c != NULL);

    /* Text optics default and clamping parity with umber core. */
    umber_text_optics def = umber_text_optics_default();
    umber_text_optics cur = umber_cpu_text_optics_get(c);
    assert(cur.gamma == def.gamma && cur.contrast == def.contrast);
    umber_cpu_set_text_optics(c, (umber_text_optics){.gamma = 9.0f, .contrast = -2.0f});
    cur = umber_cpu_text_optics_get(c);
    assert(cur.gamma == 3.0f && cur.contrast == 0.0f);
    umber_cpu_set_text_optics(c, (umber_text_optics){.gamma = NAN, .contrast = NAN});
    cur = umber_cpu_text_optics_get(c);
    assert(cur.gamma == def.gamma && cur.contrast == def.contrast);

    /* Verify glyph_gamma_cover invariants matching Vulkan/WebGPU:
     * 1) Dark-on-light: default is lighter/less bloated than linear {1,0} and denser than {def.gamma,0}.
     * 2) Light-on-dark: default lifts mid-coverage above linear; pure white is invariant to contrast. */
    enum { TW = 160, TH = 48 };
    uint8_t *buf_lin = malloc((size_t)TW * (size_t)TH * 4u);
    uint8_t *buf_noc = malloc((size_t)TW * (size_t)TH * 4u);
    uint8_t *buf_opt = malloc((size_t)TW * (size_t)TH * 4u);
    uint8_t *buf_lgt_lin = malloc((size_t)TW * (size_t)TH * 4u);
    uint8_t *buf_lgt_noc = malloc((size_t)TW * (size_t)TH * 4u);
    uint8_t *buf_lgt_opt = malloc((size_t)TW * (size_t)TH * 4u);
    assert(buf_lin && buf_noc && buf_opt && buf_lgt_lin && buf_lgt_noc && buf_lgt_opt);

    const char *sample = "AgO0Q";
    umber_command tcmd = {
        .kind = UMBER_TEXT,
        .x = 8.0f,
        .y = 4.0f,
        .w = 144.0f,
        .h = 40.0f,
        .colour = RGBA(16, 16, 16, 255),
        .p = {24.0f, 400.0f},
        .ref = 0u,
        .length = (uint32_t)strlen(sample),
        .text = sample,
    };
    umber_frame tfr = {.commands = &tcmd, .count = 1u, .clear = RGBA(255, 255, 255, 255)};

    umber_cpu_set_text_optics(c, (umber_text_optics){.gamma = 1.0f, .contrast = 0.0f});
    assert(umber_cpu_draw(c, &tfr, buf_lin, TW, TH));
    umber_cpu_set_text_optics(c, (umber_text_optics){.gamma = def.gamma, .contrast = 0.0f});
    assert(umber_cpu_draw(c, &tfr, buf_noc, TW, TH));
    umber_cpu_set_text_optics(c, def);
    assert(umber_cpu_draw(c, &tfr, buf_opt, TW, TH));

    int aa_lighter_than_lin = 0;
    int aa_denser_than_noc = 0;
    int aa_wrong = 0;
    for (int i = 0; i < TW * TH; i++) {
        uint8_t gl = buf_lin[4 * i];
        uint8_t gn = buf_noc[4 * i];
        uint8_t go = buf_opt[4 * i];
        if (gl > 32u && gl < 224u) {
            if (go > gl) {
                aa_lighter_than_lin++;
            } else if (go < gl) {
                aa_wrong++;
            }
            if (go < gn) {
                aa_denser_than_noc++;
            } else if (go > gn) {
                aa_wrong++;
            }
        }
    }
    assert(aa_lighter_than_lin > 20 && aa_denser_than_noc > 20 && aa_wrong == 0);

    /* Pure white on dark: brighter than linear and bit-exact invariant to contrast at equal gamma. */
    tcmd.colour = RGBA(255, 255, 255, 255);
    tfr.clear = RGBA(16, 16, 16, 255);
    umber_cpu_set_text_optics(c, (umber_text_optics){.gamma = 1.0f, .contrast = 0.0f});
    assert(umber_cpu_draw(c, &tfr, buf_lgt_lin, TW, TH));
    umber_cpu_set_text_optics(c, (umber_text_optics){.gamma = def.gamma, .contrast = 0.0f});
    assert(umber_cpu_draw(c, &tfr, buf_lgt_noc, TW, TH));
    umber_cpu_set_text_optics(c, def);
    assert(umber_cpu_draw(c, &tfr, buf_lgt_opt, TW, TH));

    assert(memcmp(buf_lgt_noc, buf_lgt_opt, (size_t)TW * (size_t)TH * 4u) == 0);
    int aa_brighter = 0;
    int aa_lgt_wrong = 0;
    for (int i = 0; i < TW * TH; i++) {
        uint8_t gl = buf_lgt_lin[4 * i];
        uint8_t go = buf_lgt_opt[4 * i];
        if (gl > 32u && gl < 224u) {
            if (go > gl) {
                aa_brighter++;
            } else if (go < gl) {
                aa_lgt_wrong++;
            }
        }
    }
    assert(aa_brighter > 20 && aa_lgt_wrong == 0);

    /* Single-line text hit, caret, and selection geometry (ASCII + multi-script UTF-8 fallback). */
    const char *ascii = "Hello world";
    uint32_t alen = (uint32_t)strlen(ascii);
    float prev_x = -1.0f;
    for (uint32_t off = 0u; off <= alen; off++) {
        umber_text_caret_rect cr = {0};
        assert(umber_cpu_text_caret(c, ascii, alen, 16.0f, 400, 0u, off, &cr));
        assert(cr.height > 10.0f && cr.x > prev_x);
        prev_x = cr.x;
    }

    umber_text_caret_rect c2 = {0};
    umber_text_caret_rect c7 = {0};
    assert(umber_cpu_text_caret(c, ascii, alen, 16.0f, 400, 0u, 2u, &c2));
    assert(umber_cpu_text_caret(c, ascii, alen, 16.0f, 400, 0u, 7u, &c7));
    umber_text_hit_result hit = {0};
    assert(umber_cpu_text_hit(c, ascii, alen, 16.0f, 400, 0u, c2.x + 1.0f, &hit));
    assert(hit.byte_offset == 2u && !hit.trailing);
    assert(umber_cpu_text_hit(c, ascii, alen, 16.0f, 400, 0u, -10.0f, &hit));
    assert(hit.byte_offset == 0u && hit.caret_x == 0.0f);
    assert(umber_cpu_text_hit(c, ascii, alen, 16.0f, 400, 0u, 9999.0f, &hit));
    assert(hit.byte_offset == alen && hit.caret_x > c7.x);

    umber_text_sel_rect sels[4];
    uint32_t nsel = umber_cpu_text_selection_rects(c, ascii, alen, 16.0f, 400, 0u, 7u, 2u, sels, 4u);
    assert(nsel == 1u);
    assert(fabsf(sels[0].x - c2.x) < 0.5f && fabsf(sels[0].width - (c7.x - c2.x)) < 0.5f);
    assert(umber_cpu_text_selection_rects(c, ascii, alen, 16.0f, 400, 0u, 2u, 7u, NULL, 0u) == 1u);

    /* Multi-script UTF-8 (Latin + Greek + box drawing via fallback face). */
    const char *multi = "Ab \xce\xb1\xce\xb2 \xe2\x94\x80z";
    uint32_t mlen = (uint32_t)strlen(multi);
    umber_text_caret_rect mend = {0};
    assert(umber_cpu_text_caret(c, multi, mlen, 16.0f, 400, 0u, mlen, &mend));
    assert(mend.x > 30.0f);
    assert(umber_cpu_text_selection_rects(c, multi, mlen, 16.0f, 400, 0u, 0u, mlen, sels, 4u) >= 1u);

    /* Invalid inputs preserve out-parameters. */
    umber_text_hit_result keep_hit = {.byte_offset = 42u};
    assert(!umber_cpu_text_hit(c, ascii, alen, NAN, 400, 0u, 5.0f, &keep_hit));
    assert(keep_hit.byte_offset == 42u);

    free(buf_lgt_opt);
    free(buf_lgt_noc);
    free(buf_lgt_lin);
    free(buf_opt);
    free(buf_noc);
    free(buf_lin);
    umber_cpu_close(c);
}

static void test_quarter_phases(umber_cpu *c) {
    /* At 12 px Liberation Mono advances by 7.203125 px. Cancel the integer part of each space
     * to compare the same O at quarter phases 0, 1, 2, 2, 3 and 0 (with a carry). */
    enum { W = 56, H = 26 };
    uint8_t images[6][W * H * 4];
    umber_command cmd = {.kind = UMBER_TEXT, .w = W, .h = H, .colour = 0xffffffff, .p = {12, 400, 1}};
    umber_frame f = {.commands = &cmd, .count = 1};
    for (int i = 0; i < 6; i++) {
        cmd.text = &"     O"[5 - i];
        cmd.length = (uint32_t)i + 1;
        cmd.x = 40 - 7 * i - (i == 5);
        assert(umber_cpu_draw(c, &f, images[i], W, H));
    }
    assert(memcmp(images[0], images[5], sizeof images[0]) == 0);
    assert(memcmp(images[2], images[3], sizeof images[0]) == 0);
    const int distinct[] = {0, 1, 2, 4};
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < i; j++) {
            assert(memcmp(images[distinct[i]], images[distinct[j]], sizeof images[0]) != 0);
        }
    }
}

static void test_quarter_alignment(umber_cpu *c) {
    enum { W = 64, H = 32 };
    uint8_t ink[W * H * 4], pen[W * H * 4], clipped[W * H * 4];
    umber_command cmd = {.kind = UMBER_TEXT,
                         .x = 7.625f,
                         .w = 1,
                         .h = H,
                         .colour = 0xffffffff,
                         .p = {12, 400},
                         .text = "_OOOO",
                         .length = 5};
    int32_t clip[] = {8, 12, 17, 7};
    umber_frame f = {.commands = &cmd, .count = 1, .clips = clip, .clip_count = 1};
    assert(umber_cpu_draw(c, &f, ink, W, H));
    cmd.p[2] = 1;
    assert(umber_cpu_draw(c, &f, pen, W, H));
    cmd.clip = 1;
    assert(umber_cpu_draw(c, &f, clipped, W, H));
    unsigned overhang = 0, visible = 0;
    for (int y = 0; y < H; y++) {
        overhang += px_at(pen, W, 7, y)[3];
        assert(px_at(ink, W, 7, y)[3] == 0);
        for (int x = 0; x < W; x++) {
            uint8_t a = px_at(pen, W, x, y)[3];
            if (x + 1 < W) {
                assert(a == px_at(ink, W, x + 1, y)[3]);
            }
            bool inside = x >= 8 && x < 25 && y >= 12 && y < 19;
            assert(px_at(clipped, W, x, y)[3] == (inside ? a : 0));
            if (x >= 10 && inside) {
                visible += a;
            }
        }
    }
    assert(overhang && visible);
}

static void test_quarter_text(const char *regular) {
    _Static_assert(UMBER_CPU_HAS_TEXT_QUARTER == 1, "quarter text feature macro");
    enum { W = 56, H = 24 };
    uint8_t stock[W * H * 4], quarter[W * H * 4], again[W * H * 4];
    umber_face face = {.path = regular, .weight = 400};
    char why[128] = "";
    umber_cpu *c = umber_cpu_open(&face, 1, why, sizeof why);
    umber_cpu *other = umber_cpu_open(&face, 1, why, sizeof why);
    assert(c && other);
    umber_command cmd = {.kind = UMBER_TEXT,
                         .x = 5,
                         .y = 4,
                         .w = 29,
                         .h = 14,
                         .colour = 0xffffffff,
                         .p = {12, 400},
                         .text = "OOOO",
                         .length = 4};
    int32_t clip[] = {5, 4, 29, 14};
    umber_frame f = {.commands = &cmd, .count = 1, .clips = clip, .clip_count = 1};
    assert(umber_cpu_draw(c, &f, stock, W, H));
    umber_cpu_set_text_quarter(NULL, true);
    umber_cpu_set_text_quarter(c, true);
    assert(umber_cpu_draw(c, &f, quarter, W, H));
    assert(memcmp(stock, quarter, sizeof stock) != 0);
    assert(umber_cpu_draw(other, &f, again, W, H));
    assert(memcmp(stock, again, sizeof stock) == 0);
    umber_cpu_set_text_quarter(other, true);
    assert(umber_cpu_draw(other, &f, again, W, H));
    assert(memcmp(quarter, again, sizeof quarter) == 0);
    umber_cpu_close(other);

    /* The fourth O needs the 29th pixel. The exact clip keeps all ink. */
    cmd.clip = 1;
    assert(umber_cpu_draw(c, &f, again, W, H));
    assert(memcmp(quarter, again, sizeof quarter) == 0);
    clip[2]--;
    assert(umber_cpu_draw(c, &f, again, W, H));
    assert(memcmp(quarter, again, sizeof quarter) != 0);
    cmd.clip = 0;

    umber_text_caret_rect a, b;
    assert(umber_cpu_text_caret(c, cmd.text, 4, 12, 400, 0, 1, &a));
    assert(umber_cpu_text_caret(c, cmd.text, 4, 12, 400, 0, 4, &b));
    assert(a.x == 7.203125f && b.x == 4 * a.x && a.height == 14);
    umber_text_hit_result hit;
    assert(umber_cpu_text_hit(c, cmd.text, 4, 12, 400, 0, a.x + 1, &hit));
    assert(hit.byte_offset == 1 && hit.caret_x == a.x);
    umber_text_sel_rect sel;
    assert(umber_cpu_text_selection_rects(c, cmd.text, 4, 12, 400, 0, 1, 4, &sel, 1) == 1);
    assert(sel.x == a.x && sel.width == b.x - a.x && sel.height == a.height);
    assert(umber_cpu_text_caret(c, cmd.text, 4, 12, 700, 0, 4, &a));
    assert(a.x == b.x + 4);
    cmd.p[1] = 700;
    assert(umber_cpu_draw(c, &f, again, W, H));
    assert(memcmp(quarter, again, sizeof quarter) != 0);
    cmd.p[1] = 400;
    test_quarter_phases(c);
    test_quarter_alignment(c);
    umber_cpu_set_text_quarter(c, false);
    assert(umber_cpu_draw(c, &f, again, W, H));
    assert(memcmp(stock, again, sizeof stock) == 0);
    umber_cpu_set_text_quarter(c, true);
    assert(umber_cpu_draw(c, &f, again, W, H));
    assert(memcmp(quarter, again, sizeof quarter) == 0);
    umber_cpu_close(c);
}

static double cpu_monotonic_us(void) {
    struct timespec ts = {0};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
}

static bool cpu_float_bits_eq(float a, float b) {
    uint32_t ba = 0, bb = 0;
    memcpy(&ba, &a, sizeof ba);
    memcpy(&bb, &b, sizeof bb);
    return ba == bb;
}

static void assert_cpu_query_parity(umber_cpu *warm, const umber_face *faces, int face_count, const char *text,
                                    uint32_t len, float size, int weight, uint32_t family, bool quarter) {
    char why[128] = "";
    umber_cpu *cold = umber_cpu_open(faces, face_count, why, sizeof why);
    assert(cold != NULL);
    umber_cpu_set_text_quarter(cold, quarter);
    umber_cpu_set_text_quarter(warm, quarter);

    umber_text_caret_rect cw_end = {0}, cc_end = {0};
    assert(umber_cpu_text_caret(warm, text, len, size, weight, family, len, &cw_end));
    assert(umber_cpu_text_caret(cold, text, len, size, weight, family, len, &cc_end));
    assert(cpu_float_bits_eq(cw_end.x, cc_end.x) && cpu_float_bits_eq(cw_end.height, cc_end.height));

    float max_x = cc_end.x;
    for (uint32_t b = 0u; b <= len; b++) {
        umber_text_caret_rect cw = {0}, cc = {0};
        assert(umber_cpu_text_caret(warm, text, len, size, weight, family, b, &cw));
        assert(umber_cpu_text_caret(cold, text, len, size, weight, family, b, &cc));
        assert(cpu_float_bits_eq(cw.x, cc.x) && cpu_float_bits_eq(cw.y, cc.y) &&
               cpu_float_bits_eq(cw.height, cc.height));
        if (cc.x > max_x) {
            max_x = cc.x;
        }
    }

    float span = max_x > 1.0f ? max_x : 16.0f;
    for (int step = -2; step <= 42; step++) {
        float x = (float)step * (span / 40.0f);
        umber_text_hit_result hw = {0}, hc = {0};
        assert(umber_cpu_text_hit(warm, text, len, size, weight, family, x, &hw));
        assert(umber_cpu_text_hit(cold, text, len, size, weight, family, x, &hc));
        assert(hw.byte_offset == hc.byte_offset && hw.trailing == hc.trailing &&
               cpu_float_bits_eq(hw.caret_x, hc.caret_x));
    }

    const uint32_t pts[5] = {0u, len > 1u ? 1u : len, len / 3u, (len * 2u) / 3u, len};
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 5; j++) {
            umber_text_sel_rect sw[8] = {0}, sc[8] = {0};
            uint32_t nw = umber_cpu_text_selection_rects(warm, text, len, size, weight, family, pts[i], pts[j], sw, 8u);
            uint32_t nc = umber_cpu_text_selection_rects(cold, text, len, size, weight, family, pts[i], pts[j], sc, 8u);
            assert(nw == nc);
            uint32_t cap = nw < 8u ? nw : 8u;
            for (uint32_t k = 0u; k < cap; k++) {
                assert(cpu_float_bits_eq(sw[k].x, sc[k].x) && cpu_float_bits_eq(sw[k].y, sc[k].y) &&
                       cpu_float_bits_eq(sw[k].width, sc[k].width) && cpu_float_bits_eq(sw[k].height, sc[k].height));
            }
        }
    }
    umber_cpu_close(cold);
}

static void test_cpu_cluster_cache_parity_and_bench(const char *regular, const char *bold, const char *fallback) {
    char why[128] = "";
    umber_face faces[3] = {
        {.path = regular, .family = 0, .weight = 400, .group = 0},
        {.path = bold, .family = 0, .weight = 700, .group = 0},
        {.path = fallback, .family = 1, .weight = 400, .group = 0},
    };
    umber_cpu *warm = umber_cpu_open(faces, 3, why, sizeof why);
    assert(warm != NULL);

    const char *samples[] = {
        "The quick brown fox jumps over 1234567890!",
        "caf\xC3\xA9 \xCE\xB1\xCE\xB2 \xE2\x94\x80z",
        "cafe\xCC\x81 a\xCC\x80\xCC\x81!",
        "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7 ok",
    };
    for (size_t i = 0; i < sizeof samples / sizeof *samples; i++) {
        uint32_t slen = (uint32_t)strlen(samples[i]);
        assert_cpu_query_parity(warm, faces, 3, samples[i], slen, 16.0f, 400, 0u, false);
        assert_cpu_query_parity(warm, faces, 3, samples[i], slen, 22.0f, 700, 0u, false);
        assert_cpu_query_parity(warm, faces, 3, samples[i], slen, 16.0f, 400, 0u, true);
        assert_cpu_query_parity(warm, faces, 3, samples[i], slen, 16.0f, 400, 1u, false);
    }

    /* RTL Hebrew & mixed BiDi parity on CPU backend. */
    umber_face bidi_faces[2] = {
        {.path = fallback, .family = 0, .weight = 400, .group = 0},
        {.path = regular, .family = 1, .weight = 400, .group = 0},
    };
    umber_cpu *bwarm = umber_cpu_open(bidi_faces, 2, why, sizeof why);
    assert(bwarm != NULL);
    const char *heb = "\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D";
    const char *bidi = "abc \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D def";
    assert_cpu_query_parity(bwarm, bidi_faces, 2, heb, (uint32_t)strlen(heb), 18.0f, 400, 0u, false);
    assert_cpu_query_parity(bwarm, bidi_faces, 2, bidi, (uint32_t)strlen(bidi), 18.0f, 400, 0u, false);
    assert_cpu_query_parity(bwarm, bidi_faces, 2, bidi, (uint32_t)strlen(bidi), 18.0f, 400, 0u, true);
    umber_cpu_close(bwarm);

    /* Eviction past 128 slots and giant outlier (>64 KiB) uncached fallback. */
    umber_cpu_set_text_quarter(warm, false);
    char key[64];
    for (int i = 0; i < 160; i++) {
        int n = snprintf(key, sizeof key, "cpu-lru-entry-%04d", i);
        assert(n > 0);
        umber_text_caret_rect cr = {0};
        assert(umber_cpu_text_caret(warm, key, (uint32_t)n, 16.0f, 400, 0u, (uint32_t)n, &cr));
        assert(cr.x > 0.0f);
    }
    size_t giant_len = 70000u;
    char *giant = malloc(giant_len);
    assert(giant != NULL);
    memset(giant, 'M', giant_len);
    umber_text_caret_rect g_mid = {0};
    umber_text_hit_result g_hit = {0};
    umber_text_sel_rect g_sel = {0};
    assert(umber_cpu_text_caret(warm, giant, (uint32_t)giant_len, 16.0f, 400, 0u, 35000u, &g_mid));
    assert(umber_cpu_text_hit(warm, giant, (uint32_t)giant_len, 16.0f, 400, 0u, g_mid.x + 1.0f, &g_hit));
    assert(g_hit.byte_offset == 35000u);
    assert(umber_cpu_text_selection_rects(warm, giant, (uint32_t)giant_len, 16.0f, 400, 0u, 1000u, 2000u, &g_sel, 1u) ==
           1u);
    free(giant);

    /* Drag-selection sweep microbenchmark on 4 KiB line (5 queries/event). */
    enum { LINE_LEN = 4096, MOTION_EVENTS = 200, COLD_EVENTS = 4 };
    char line[LINE_LEN + 1];
    const char *pat = "static bool cpu_drag_bench(uint32_t idx, float x) { return idx > 0 && x >= 0.0f; }  ";
    size_t pat_len = strlen(pat);
    for (size_t i = 0; i < LINE_LEN; i++) {
        line[i] = pat[i % pat_len];
    }
    line[LINE_LEN] = '\0';

    umber_text_caret_rect end_c = {0};
    assert(umber_cpu_text_caret(warm, line, LINE_LEN, 16.0f, 400, 0u, LINE_LEN, &end_c));
    float total_w = end_c.x;
    uint32_t anchor = LINE_LEN / 4u;

    double cold_us = 0.0;
    for (int e = 0; e < COLD_EVENTS; e++) {
        float x_focus = total_w * ((float)(e + 1) / (float)(COLD_EVENTS + 1));
        umber_text_hit_result h1 = {0}, h2 = {0};
        umber_text_caret_rect ca = {0}, cf = {0};
        umber_text_sel_rect sr[4] = {0};
        for (int q = 0; q < 5; q++) {
            umber_cpu *ct = umber_cpu_open(faces, 3, why, sizeof why);
            assert(ct != NULL);
            umber_text_caret_rect prime = {0};
            assert(umber_cpu_text_caret(ct, "x", 1u, 16.0f, 400, 0u, 1u, &prime));
            double t0 = cpu_monotonic_us();
            if (q == 0) {
                assert(umber_cpu_text_hit(ct, line, LINE_LEN, 16.0f, 400, 0u, x_focus, &h1));
            } else if (q == 1) {
                assert(umber_cpu_text_caret(ct, line, LINE_LEN, 16.0f, 400, 0u, anchor, &ca));
            } else if (q == 2) {
                assert(umber_cpu_text_caret(ct, line, LINE_LEN, 16.0f, 400, 0u, h1.byte_offset, &cf));
            } else if (q == 3) {
                assert(umber_cpu_text_selection_rects(ct, line, LINE_LEN, 16.0f, 400, 0u, anchor, h1.byte_offset, sr,
                                                      4u) >= 1u);
            } else {
                assert(umber_cpu_text_hit(ct, line, LINE_LEN, 16.0f, 400, 0u, x_focus + 2.0f, &h2));
            }
            cold_us += cpu_monotonic_us() - t0;
            umber_cpu_close(ct);
        }
    }
    double cold_per_event_us = cold_us / COLD_EVENTS;

    double warm_t0 = cpu_monotonic_us();
    for (int e = 0; e < MOTION_EVENTS; e++) {
        float x_focus = total_w * ((float)(e + 1) / (float)(MOTION_EVENTS + 1));
        umber_text_hit_result h1 = {0}, h2 = {0};
        umber_text_caret_rect ca = {0}, cf = {0};
        umber_text_sel_rect sr[4] = {0};
        assert(umber_cpu_text_hit(warm, line, LINE_LEN, 16.0f, 400, 0u, x_focus, &h1));
        assert(umber_cpu_text_caret(warm, line, LINE_LEN, 16.0f, 400, 0u, anchor, &ca));
        assert(umber_cpu_text_caret(warm, line, LINE_LEN, 16.0f, 400, 0u, h1.byte_offset, &cf));
        uint32_t nsel =
            umber_cpu_text_selection_rects(warm, line, LINE_LEN, 16.0f, 400, 0u, anchor, h1.byte_offset, sr, 4u);
        assert(h1.byte_offset == anchor ? nsel == 0u : nsel == 1u);
        assert(umber_cpu_text_hit(warm, line, LINE_LEN, 16.0f, 400, 0u, x_focus + 2.0f, &h2));
    }
    double warm_per_event_us = (cpu_monotonic_us() - warm_t0) / MOTION_EVENTS;
    if (getenv("UMBER_TEXT_BENCH") != NULL) {
        printf("bench cpu_drag_selection (len=%d, 5q/event, %d events): cold_event_us=%.2f warm_event_us=%.3f "
               "speedup=%.1fx\n",
               LINE_LEN, MOTION_EVENTS, cold_per_event_us, warm_per_event_us,
               warm_per_event_us > 0.0 ? cold_per_event_us / warm_per_event_us : 0.0);
    }
    umber_cpu_close(warm);
}

static uint32_t read_u32_pixel(const uint8_t *buf, size_t stride, int x, int y) {
    uint32_t v = 0u;
    memcpy(&v, buf + (size_t)y * stride + (size_t)x * 4u, 4u);
    return v;
}

static bool point_in_any_rect(int x, int y, const umber_cpu_rect *rects, uint32_t count) {
    for (uint32_t i = 0u; i < count; i++) {
        int64_t x0 = (int64_t)rects[i].x;
        int64_t y0 = (int64_t)rects[i].y;
        int64_t x1 = x0 + (int64_t)rects[i].w;
        int64_t y1 = y0 + (int64_t)rects[i].h;
        if (rects[i].w > 0 && rects[i].h > 0 && (int64_t)x >= x0 && (int64_t)x < x1 && (int64_t)y >= y0 &&
            (int64_t)y < y1) {
            return true;
        }
    }
    return false;
}

static void test_native_formats_and_damage(const char *regular_font, const char *bold_font, const char *fallback_font) {
    umber_face faces[3] = {
        {.path = regular_font, .family = 0, .weight = 400},
        {.path = bold_font, .family = 0, .weight = 700},
        {.path = fallback_font, .family = 1, .weight = 400},
    };
    char why[128] = "";
    umber_cpu *c = umber_cpu_open(faces, 3, why, sizeof why);
    assert(c != NULL);

    uint8_t img_rgba[4 * 4 * 4];
    for (int i = 0; i < 16; i++) {
        img_rgba[i * 4 + 0] = (uint8_t)(40 + i * 12);
        img_rgba[i * 4 + 1] = (uint8_t)(200 - i * 8);
        img_rgba[i * 4 + 2] = (uint8_t)(80 + (i & 3) * 40);
        img_rgba[i * 4 + 3] = (i % 3 == 0) ? 180u : 255u;
    }
    assert(umber_cpu_set_image(c, 1u, 4, 4, img_rgba));

    enum { W = 128, H = 96, STRIDE = W * 4 + 28 };
    /* Validation checks */
    uint8_t small[16] = {0};
    umber_frame empty_fr = {.clear = RGBA(10, 20, 30, 255)};
    umber_cpu_target bad_t = {.pixels = small, .width = 2, .height = 2, .stride = 4u, .format = UMBER_CPU_FORMAT_RGBA8};
    assert(!umber_cpu_draw_target(c, &empty_fr, &bad_t));
    bad_t.stride = 8u;
    bad_t.format = (umber_cpu_format)99;
    assert(!umber_cpu_draw_target(c, &empty_fr, &bad_t));
    bad_t.format = UMBER_CPU_FORMAT_ARGB8888;
    assert(!umber_cpu_draw_damaged(c, &empty_fr, &bad_t, NULL, 1u));
    memset(small, 0x5Au, sizeof small);
    assert(umber_cpu_draw_damaged(c, &empty_fr, &bad_t, NULL, 0u));
    for (size_t i = 0u; i < sizeof small; i++) {
        assert(small[i] == 0x5Au);
    }

    /* Check exact premultiplied ARGB8888 and opaque XRGB8888 values */
    uint8_t pbuf[4 * 4 * 4];
    umber_command premul_cmds[] = {
        {.kind = UMBER_FILL, .x = 0.0f, .y = 0.0f, .w = 2.0f, .h = 2.0f, .colour = RGBA(200, 100, 50, 128)},
        {.kind = UMBER_FILL, .x = 1.0f, .y = 0.0f, .w = 2.0f, .h = 2.0f, .colour = RGBA(255, 255, 255, 128)},
        {.kind = UMBER_PUNCH, .x = 2.0f, .y = 1.0f, .w = 1.0f, .h = 1.0f},
    };
    umber_frame premul_fr = {.commands = premul_cmds, .count = 3u, .clear = RGBA(0, 0, 0, 0)};
    umber_cpu_target argb_t = {
        .pixels = pbuf, .width = 4, .height = 4, .stride = 16u, .format = UMBER_CPU_FORMAT_ARGB8888};
    assert(umber_cpu_draw_target(c, &premul_fr, &argb_t));
    uint32_t p00 = read_u32_pixel(pbuf, 16u, 0, 0);
    assert(p00 == ((UINT32_C(128) << 24) | (UINT32_C(100) << 16) | (UINT32_C(50) << 8) | UINT32_C(25)));
    uint32_t p10 = read_u32_pixel(pbuf, 16u, 1, 0);
    assert(((p10 >> 24) & 0xFFu) == 192u && ((p10 >> 16) & 0xFFu) == 178u);
    assert(read_u32_pixel(pbuf, 16u, 2, 1) == 0u);
    assert(read_u32_pixel(pbuf, 16u, 3, 3) == 0u);

    umber_cpu_target xrgb_t = {
        .pixels = pbuf, .width = 4, .height = 4, .stride = 16u, .format = UMBER_CPU_FORMAT_XRGB8888};
    assert(umber_cpu_draw_target(c, &premul_fr, &xrgb_t));
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            assert((read_u32_pixel(pbuf, 16u, x, y) >> 24) == 0xFFu);
        }
    }
    assert((read_u32_pixel(pbuf, 16u, 0, 0) & 0xFFFFFFu) == (p00 & 0xFFFFFFu));
    assert(read_u32_pixel(pbuf, 16u, 2, 1) == UINT32_C(0xFF000000));

    /* Full scene with every primitive kind + stock & quarter text + clips + padding stride */
    int32_t clips[4] = {6, 6, 114, 82};
    umber_material mats[1] = {umber_default_material()};
    mats[0].base_colour[0] = 0.2f;
    mats[0].base_colour[1] = 0.6f;
    mats[0].base_colour[2] = 0.9f;
    mats[0].base_colour[3] = 0.85f;
    umber_material_placement pls[1] = {umber_default_placement(0u)};

    const char *label = "Damage Parity 123";
    umber_command cmds[] = {
        {.kind = UMBER_FILL,
         .x = 2.0f,
         .y = 2.0f,
         .w = 124.0f,
         .h = 92.0f,
         .radii = {12.0f, 12.0f, 12.0f, 12.0f},
         .colour = RGBA(28, 32, 42, 235)},
        {.kind = UMBER_SHADOW,
         .x = 12.0f,
         .y = 14.0f,
         .w = 48.0f,
         .h = 30.0f,
         .radii = {6.0f, 6.0f, 6.0f, 6.0f},
         .colour = RGBA(0, 0, 0, 180),
         .p = {10.0f}},
        {.kind = UMBER_GRADIENT,
         .x = 12.0f,
         .y = 14.0f,
         .w = 48.0f,
         .h = 30.0f,
         .radii = {6.0f, 6.0f, 6.0f, 6.0f},
         .colour = RGBA(40, 90, 220, 220),
         .colour2 = RGBA(220, 80, 120, 240),
         .p = {35.0f}},
        {.kind = UMBER_BORDER,
         .x = 12.0f,
         .y = 14.0f,
         .w = 48.0f,
         .h = 30.0f,
         .radii = {6.0f, 6.0f, 6.0f, 6.0f},
         .colour = RGBA(255, 255, 255, 220),
         .colour2 = RGBA(100, 200, 255, 255),
         .p = {2.0f, 45.0f, (float)UMBER_BORDER_SPECULAR, 0.4f}},
        {.kind = UMBER_ARC,
         .x = 70.0f,
         .y = 12.0f,
         .w = 34.0f,
         .h = 34.0f,
         .colour = RGBA(255, 200, 40, 255),
         .p = {4.0f, 0.1f, 0.65f}},
        {.kind = UMBER_IMAGE,
         .x = 104.0f,
         .y = 16.0f,
         .w = 18.0f,
         .h = 18.0f,
         .radii = {4.0f, 4.0f, 4.0f, 4.0f},
         .colour = RGBA(255, 255, 255, 255),
         .ref = 1u},
        {.kind = UMBER_MATERIAL, .x = 74.0f, .y = 50.0f, .w = 36.0f, .h = 16.0f, .ref = 0u},
        {.kind = UMBER_PUNCH, .x = 20.0f, .y = 22.0f, .w = 8.0f, .h = 8.0f, .radii = {2.0f, 2.0f, 2.0f, 2.0f}},
        {.kind = UMBER_TEXT,
         .clip = 1u,
         .x = 10.0f,
         .y = 56.0f,
         .w = 108.0f,
         .h = 26.0f,
         .colour = RGBA(240, 244, 248, 255),
         .p = {15.0f, 400.0f, 0.0f},
         .text = label,
         .length = (uint32_t)strlen(label)},
    };
    umber_frame fr = {
        .commands = cmds,
        .count = (uint32_t)(sizeof cmds / sizeof *cmds),
        .clips = clips,
        .clip_count = 1u,
        .clear = RGBA(0, 0, 0, 0),
        .materials = mats,
        .material_count = 1u,
        .placements = pls,
        .placement_count = 1u,
    };

    const umber_cpu_rect dmg[] = {
        {.x = -10, .y = -5, .w = 42, .h = 40}, /* crosses top-left border */
        {.x = 22, .y = 18, .w = 30, .h = 25}, /* overlaps rect 0 */
        {.x = 68, .y = 10, .w = 56, .h = 28}, /* disjoint top-right */
        {.x = 14, .y = 52, .w = 96, .h = 34}, /* text + material band */
        {.x = 200, .y = 200, .w = 20, .h = 20}, /* completely out of bounds */
        {.x = 10, .y = 10, .w = 0, .h = 10}, /* empty */
        {.x = INT32_MAX - 2, .y = 10, .w = 10, .h = 10}, /* signed overflow guard */
    };
    const uint32_t dmg_count = (uint32_t)(sizeof dmg / sizeof *dmg);
    const umber_cpu_format fmts[3] = {UMBER_CPU_FORMAT_RGBA8, UMBER_CPU_FORMAT_ARGB8888, UMBER_CPU_FORMAT_XRGB8888};

    uint8_t *full_raw = malloc((size_t)H * (size_t)STRIDE + 8u);
    uint8_t *part_raw = malloc((size_t)H * (size_t)STRIDE + 8u);
    assert(full_raw != NULL && part_raw != NULL);
    /* Unaligned +1 offset verifies zero alignment UB across all formats. */
    uint8_t *full_buf = full_raw + 1;
    uint8_t *part_buf = part_raw + 1;

    for (int quarter = 0; quarter <= 1; quarter++) {
        umber_cpu_set_text_quarter(c, quarter != 0);
        for (int fi = 0; fi < 3; fi++) {
            memset(full_buf, 0xA5, (size_t)H * (size_t)STRIDE);
            memset(part_buf, 0x3C, (size_t)H * (size_t)STRIDE);
            umber_cpu_target full_t = {
                .pixels = full_buf, .width = W, .height = H, .stride = STRIDE, .format = fmts[fi]};
            umber_cpu_target part_t = {
                .pixels = part_buf, .width = W, .height = H, .stride = STRIDE, .format = fmts[fi]};

            assert(umber_cpu_draw_target(c, &fr, &full_t));
            assert(umber_cpu_draw_damaged(c, &fr, &part_t, dmg, dmg_count));

            int inside_checked = 0;
            int outside_checked = 0;
            for (int y = 0; y < H; y++) {
                const uint8_t *frow = full_buf + (size_t)y * (size_t)STRIDE;
                const uint8_t *prow = part_buf + (size_t)y * (size_t)STRIDE;
                for (int x = 0; x < W; x++) {
                    if (point_in_any_rect(x, y, dmg, dmg_count)) {
                        assert(memcmp(frow + (size_t)x * 4u, prow + (size_t)x * 4u, 4u) == 0);
                        inside_checked++;
                    } else {
                        for (int k = 0; k < 4; k++) {
                            assert(prow[(size_t)x * 4u + (size_t)k] == 0x3Cu);
                        }
                        outside_checked++;
                    }
                }
                /* Row stride padding bytes must remain completely untouched. */
                for (size_t pad = (size_t)W * 4u; pad < (size_t)STRIDE; pad++) {
                    assert(frow[pad] == 0xA5u);
                    assert(prow[pad] == 0x3Cu);
                }
            }
            assert(inside_checked > 0 && outside_checked > 0);
        }
    }

    /* Confirm umber_cpu_draw matches UMBER_CPU_FORMAT_RGBA8 draw_target byte-for-byte. */
    uint8_t *legacy_buf = calloc((size_t)W * (size_t)H, 4u);
    uint8_t *target_buf = calloc((size_t)W * (size_t)H, 4u);
    assert(legacy_buf != NULL && target_buf != NULL);
    assert(umber_cpu_draw(c, &fr, legacy_buf, W, H));
    umber_cpu_target tight_rgba = {
        .pixels = target_buf, .width = W, .height = H, .stride = (size_t)W * 4u, .format = UMBER_CPU_FORMAT_RGBA8};
    assert(umber_cpu_draw_target(c, &fr, &tight_rgba));
    assert(memcmp(legacy_buf, target_buf, (size_t)W * (size_t)H * 4u) == 0);

    free(legacy_buf);
    free(target_buf);
    free(full_raw);
    free(part_raw);
    umber_cpu_close(c);
}

static void test_draw_stats_and_text_cull_cache(const char *regular_ttf) {
    umber_cpu_draw_stats st = {.draws = 77u};
    umber_cpu_draw_stats_get(NULL, &st);
    assert(st.draws == 0u && st.total_draw_ns == 0u);
    umber_cpu_draw_stats_reset(NULL);

    umber_face face = {.path = regular_ttf, .weight = 400, .family = 0};
    char why[128] = "";
    umber_cpu *c = umber_cpu_open(&face, 1, why, sizeof why);
    assert(c != NULL);
    umber_cpu_set_text_quarter(c, true);

    enum { W = 320, H = 240 };
    uint8_t *buf = calloc((size_t)W * (size_t)H, 4u);
    assert(buf != NULL);
    umber_cpu_target tgt = {
        .pixels = buf, .width = W, .height = H, .stride = (size_t)W * 4u, .format = UMBER_CPU_FORMAT_ARGB8888};

    const char *top_txt = "Top header row";
    const char *bot_txt = "Bottom footer row";
    umber_command cmds[] = {
        {.kind = UMBER_SHADOW,
         .x = 20.0f,
         .y = 20.0f,
         .w = 280.0f,
         .h = 200.0f,
         .radii = {16.0f, 12.0f, 8.0f, 4.0f},
         .colour = RGBA(0, 0, 0, 96),
         .p = {18.0f}},
        {.kind = UMBER_FILL,
         .x = 20.0f,
         .y = 20.0f,
         .w = 280.0f,
         .h = 200.0f,
         .radii = {16.0f, 12.0f, 8.0f, 4.0f},
         .colour = RGBA(32, 36, 48, 220)},
        {.kind = UMBER_GRADIENT,
         .x = 20.0f,
         .y = 20.0f,
         .w = 280.0f,
         .h = 60.0f,
         .radii = {16.0f, 12.0f, 0.0f, 0.0f},
         .colour = RGBA(255, 255, 255, 40),
         .colour2 = RGBA(255, 255, 255, 0),
         .p = {90.0f}},
        {.kind = UMBER_TEXT,
         .x = 32.0f,
         .y = 28.0f,
         .w = 240.0f,
         .h = 24.0f,
         .colour = RGBA(240, 244, 248, 255),
         .p = {15.0f, 400.0f, 0.0f},
         .text = top_txt,
         .length = (uint32_t)strlen(top_txt)},
        {.kind = UMBER_TEXT,
         .x = 32.0f,
         .y = 188.0f,
         .w = 240.0f,
         .h = 24.0f,
         .colour = RGBA(240, 244, 248, 255),
         .p = {15.0f, 400.0f, 0.0f},
         .text = bot_txt,
         .length = (uint32_t)strlen(bot_txt)},
    };
    umber_frame fr = {.commands = cmds, .count = (uint32_t)(sizeof cmds / sizeof *cmds), .clear = RGBA(0, 0, 0, 0)};

    /* First full draw populates shaped cache (2 misses, 0 hits). */
    assert(umber_cpu_draw_target(c, &fr, &tgt));
    umber_cpu_draw_stats_get(c, &st);
    assert(st.draws == 1u && st.damage_rects == 1u && st.pixels == (uint64_t)W * (uint64_t)H);
    assert(st.commands == fr.count && st.last_draw_ns > 0u && st.total_draw_ns >= st.last_draw_ns);
    assert(st.text_drawn == 2u && st.text_culled == 0u && st.text_cache_misses == 2u && st.text_cache_hits == 0u);

    /* Second full draw hits shaped cache for both strings. */
    assert(umber_cpu_draw_target(c, &fr, &tgt));
    umber_cpu_draw_stats_get(c, &st);
    assert(st.draws == 2u && st.text_drawn == 4u && st.text_cache_hits == 2u && st.text_cache_misses == 2u);

    /* Partial draw covering only the top band must cull the bottom text command before shaping. */
    umber_cpu_draw_stats_reset(c);
    umber_cpu_rect top_dmg = {.x = 0, .y = 0, .w = W, .h = 64};
    assert(umber_cpu_draw_damaged(c, &fr, &tgt, &top_dmg, 1u));
    umber_cpu_draw_stats_get(c, &st);
    assert(st.draws == 1u && st.pixels == (uint64_t)W * 64u);
    assert(st.text_drawn == 1u && st.text_culled == 1u && st.text_cache_hits == 1u && st.text_cache_misses == 0u);

    free(buf);
    umber_cpu_close(c);
}

static void test_fallback_eviction_and_parity_regressions(const char *regular_ttf, const char *fallback_ttf) {
    /* 1. Fallback face (.family=1) must restore px size on glyph cache miss during shaped-cache hit. */
    umber_face faces[2] = {
        {.path = regular_ttf, .weight = 400, .family = 0},
        {.path = fallback_ttf, .weight = 400, .family = 1},
    };
    char why[128] = "";
    umber_cpu *c = umber_cpu_open(faces, 2, why, sizeof why);
    umber_cpu *ref = umber_cpu_open(faces, 2, why, sizeof why);
    assert(c != NULL && ref != NULL);
    for (int quarter = 0; quarter <= 1; quarter++) {
        umber_cpu_set_text_quarter(c, quarter != 0);
        umber_cpu_set_text_quarter(ref, quarter != 0);
        enum { W = 160, H = 48 };
        uint8_t *got = calloc((size_t)W * (size_t)H, 4u);
        uint8_t *exp = calloc((size_t)W * (size_t)H, 4u);
        assert(got != NULL && exp != NULL);
        /* U+25C6 BLACK DIAMOND is absent from LiberationMono-Regular and served by NotoSansMono fallback. */
        const char *sample = "Ab \xE2\x97\x86\xE2\x97\x86";
        umber_command cmd14 = {
            .kind = UMBER_TEXT,
            .x = 6.0f,
            .y = 8.0f,
            .w = 148.0f,
            .h = 28.0f,
            .colour = RGBA(240, 244, 248, 255),
            .p = {14.0f, 400.0f, 0.0f},
            .text = sample,
            .length = (uint32_t)strlen(sample),
        };
        umber_frame f14 = {.commands = &cmd14, .count = 1u, .clear = RGBA(12, 14, 18, 255)};
        assert(umber_cpu_draw(ref, &f14, exp, W, H));
        assert(umber_cpu_draw(c, &f14, got, W, H));
        /* Evict the 2048-slot glyph cache and leave the fallback face parked at 40px. */
        for (int sz = 16; sz <= 40; sz++) {
            for (int rep = 0; rep < 4; rep++) {
                char line[128];
                snprintf(line, sizeof line,
                         "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 \xE2\x97\x86 %d %d", sz, rep);
                umber_command flood = {
                    .kind = UMBER_TEXT,
                    .x = 0.0f,
                    .y = 0.0f,
                    .w = (float)W,
                    .h = (float)H,
                    .colour = RGBA(255, 255, 255, 255),
                    .p = {(float)sz, 400.0f, 0.0f},
                    .text = line,
                    .length = (uint32_t)strlen(line),
                };
                umber_frame ff = {.commands = &flood, .count = 1u, .clear = RGBA(0, 0, 0, 255)};
                assert(umber_cpu_draw(c, &ff, got, W, H));
            }
        }
        /* Redraw 14px sample: hits shaped cache while fallback glyphs miss and must reload at 14px. */
        assert(umber_cpu_draw(c, &f14, got, W, H));
        assert(memcmp(got, exp, (size_t)W * (size_t)H * 4u) == 0);
        free(got);
        free(exp);
    }

    /* 2. Stacked combining marks on NotoSansMono: ink rises >70px above box; partial draw must match full. */
    umber_face noto_face = {.path = fallback_ttf, .weight = 400, .family = 0};
    umber_cpu *cn = umber_cpu_open(&noto_face, 1, why, sizeof why);
    assert(cn != NULL);
    umber_cpu_set_text_quarter(cn, true);
    char stacked[64];
    stacked[0] = 'A';
    size_t slen = 1u;
    for (int i = 0; i < 25; i++) {
        stacked[slen++] = (char)0xCC;
        stacked[slen++] = (char)0x81;
    }
    stacked[slen] = '\0';
    enum { SW = 80, SH = 140 };
    uint8_t *s_full = calloc((size_t)SW * (size_t)SH, 4u);
    uint8_t *s_part = calloc((size_t)SW * (size_t)SH, 4u);
    assert(s_full != NULL && s_part != NULL);
    umber_command scmd = {
        .kind = UMBER_TEXT,
        .x = 20.0f,
        .y = 110.0f,
        .w = 40.0f,
        .h = 20.0f,
        .colour = RGBA(255, 255, 255, 255),
        .p = {14.0f, 400.0f, 0.0f},
        .text = stacked,
        .length = (uint32_t)slen,
    };
    umber_frame sfr = {.commands = &scmd, .count = 1u, .clear = RGBA(10, 12, 16, 255)};
    umber_cpu_target st_full = {
        .pixels = s_full, .width = SW, .height = SH, .stride = (size_t)SW * 4u, .format = UMBER_CPU_FORMAT_ARGB8888};
    umber_cpu_target st_part = {
        .pixels = s_part, .width = SW, .height = SH, .stride = (size_t)SW * 4u, .format = UMBER_CPU_FORMAT_ARGB8888};
    assert(umber_cpu_draw_target(cn, &sfr, &st_full));
    memcpy(s_part, s_full, (size_t)SW * (size_t)SH * 4u);
    /* Damage rect strictly above the old 2*px+8 heuristic band (y=0..65 vs box y=110). */
    umber_cpu_rect upper = {.x = 0, .y = 0, .w = SW, .h = 65};
    assert(umber_cpu_draw_damaged(cn, &sfr, &st_part, &upper, 1u));
    assert(memcmp(s_full, s_part, (size_t)SW * (size_t)SH * 4u) == 0);
    free(s_full);
    free(s_part);
    umber_cpu_close(cn);

    /* 3. Angled gradient sweep: partial vs full must match bit-for-bit across angles and x0 offsets,
     * plus huge-coord float-cast-overflow guard. */
    enum { GW = 200, GH = 140 };
    uint8_t *g_full = calloc((size_t)GW * (size_t)GH, 4u);
    uint8_t *g_part = calloc((size_t)GW * (size_t)GH, 4u);
    assert(g_full != NULL && g_part != NULL);
    const float angles[] = {13.0f, 27.0f, 37.0f, 53.0f, 67.0f, 123.0f};
    const int xoffs[] = {17, 29, 43, 61, 79, 97};
    umber_cpu_target gt_full = {
        .pixels = g_full, .width = GW, .height = GH, .stride = (size_t)GW * 4u, .format = UMBER_CPU_FORMAT_ARGB8888};
    umber_cpu_target gt_part = {
        .pixels = g_part, .width = GW, .height = GH, .stride = (size_t)GW * 4u, .format = UMBER_CPU_FORMAT_ARGB8888};
    for (size_t ai = 0u; ai < sizeof angles / sizeof *angles; ai++) {
        umber_command gcmds[] = {
            {.kind = UMBER_GRADIENT,
             .x = 6.0f,
             .y = 6.0f,
             .w = 188.0f,
             .h = 128.0f,
             .radii = {14.0f, 10.0f, 18.0f, 6.0f},
             .colour = RGBA(12, 70, 230, 240),
             .colour2 = RGBA(250, 140, 20, 200),
             .p = {angles[ai]}},
            {.kind = UMBER_FILL, .x = -1e12f, .y = -1e12f, .w = 2e12f, .h = 2e12f, .colour = RGBA(20, 30, 40, 20)},
            {.kind = UMBER_SHADOW,
             .x = -1e12f,
             .y = -1e12f,
             .w = 2e12f,
             .h = 2e12f,
             .colour = RGBA(0, 0, 0, 40),
             .p = {16.0f}},
        };
        umber_frame gfr = {.commands = gcmds, .count = 3u, .clear = RGBA(0, 0, 0, 0)};
        assert(umber_cpu_draw_target(c, &gfr, &gt_full));
        for (size_t xi = 0u; xi < sizeof xoffs / sizeof *xoffs; xi++) {
            memcpy(g_part, g_full, (size_t)GW * (size_t)GH * 4u);
            umber_cpu_rect gdmg = {.x = xoffs[xi], .y = 19, .w = 83, .h = 91};
            assert(umber_cpu_draw_damaged(c, &gfr, &gt_part, &gdmg, 1u));
            assert(memcmp(g_full, g_part, (size_t)GW * (size_t)GH * 4u) == 0);
        }
    }
    free(g_full);
    free(g_part);
    umber_cpu_close(ref);
    umber_cpu_close(c);
}

/* A border thicker than its corner radius keeps its full width beside and between the corners. */
static void test_thick_border_corners(void) {
    enum { S = 40 };
    char why[256] = "";
    umber_cpu *c = umber_cpu_open(NULL, 0, why, sizeof why);
    assert(c != NULL);
    for (int flat = 0; flat < 2; flat++) {
        umber_command cmd = {.kind = UMBER_BORDER, .x = 5, .y = 5, .w = 30, .h = 30, .radii = {2, 0, 2, 0},
                             .colour = 0xFF2060C0u, .colour2 = flat ? 0xFF2060C0u : 0xFE2060C0u,
                             .p = {4.0f, 0.0f, flat ? 0.0f : 1.0f, 0.0f}};
        umber_frame fr = {.commands = &cmd, .count = 1};
        static uint32_t px[S * S];
        umber_cpu_target t = {.pixels = (uint8_t *)px, .width = S, .height = S, .stride = S * 4u,
                              .format = UMBER_CPU_FORMAT_ARGB8888};
        assert(umber_cpu_draw_target(c, &fr, &t));
        for (int y = 5; y < 35; y++) {
            for (int x = 5; x < 35; x++) {
                bool corner = (x < 8 || x >= 32) && (y < 8 || y >= 32);
                bool border = x < 9 || x >= 31 || y < 9 || y >= 31;
                assert(corner || (px[y * S + x] >> 24 >= 250u) == border);
            }
        }
    }
    umber_cpu_close(c);
}

static void test_turn_quarter(umber_cpu *cpu) {
    enum { S = 96 };
    uint8_t got[S * S * 4], expected[S * S * 4];
    const umber_command shapes[] = {
        {.kind = UMBER_FILL, .colour = RGBA(250, 70, 120, 200)},
        {.kind = UMBER_GRADIENT, .colour = RGBA(10, 30, 255, 180), .colour2 = RGBA(220, 255, 30, 255), .p = {27}},
        {.kind = UMBER_BORDER, .colour = 0xffffffffu, .colour2 = RGBA(20, 40, 100, 130), .p = {2.5f, 34, 2, 0.4f}},
        {.kind = UMBER_ARC, .colour = 0xffffffffu, .p = {2.5f, 0.1f, 0.7f}},
        {.kind = UMBER_SHADOW, .colour = RGBA(20, 10, 80, 200), .p = {6}},
        {.kind = UMBER_IMAGE, .colour = RGBA(200, 230, 250, 190), .ref = 1, .p = {0.15f, 0.2f, 0.75f, 0.9f}},
        {.kind = UMBER_PUNCH},
    };
    for (size_t i = 0; i < sizeof shapes / sizeof *shapes; i++) {
        umber_command cmds[] = {
            {.kind = UMBER_TURN, .x = 16, .y = 24, .w = 64, .h = 48, .ref = 1},
            shapes[i],
        };
        umber_command *shape = &cmds[1];
        shape->x = 5;
        shape->y = 16;
        shape->w = 50;
        shape->h = 28;
        for (int k = 0; k < 4; k++) {
            shape->radii[k] = shape->kind == UMBER_SHADOW ? 4.0f : (float)(2 * k);
        }
        umber_frame frame = {.commands = cmds, .count = 2, .clear = RGBA(55, 80, 120, 210)};
        umber_frame plain = {.commands = shape, .count = 1, .clear = frame.clear};
        assert(umber_cpu_draw(cpu, &plain, expected, S, S));
        assert(umber_cpu_draw(cpu, &frame, got, S, S));
        assert(memcmp(got, expected, sizeof got) == 0);
        cmds[0].p[0] = 90;
        assert(umber_cpu_draw(cpu, &frame, got, S, S));
        /* One channel unit for rounding and one for truncating the unturned Gaussian tail. */
        for (int y = 0; y < S; y++) {
            for (int x = 0; x < S; x++) {
                for (int k = 0; k < 4; k++) {
                    assert(abs(px_at(got, S, S - 1 - y, x)[k] - px_at(expected, S, x, y)[k]) <= 2);
                }
            }
        }
    }
}

/* The 2 x 2 texture ramps from black to red along u and to green along v, with constant blue. */
static void test_turn_reference(umber_cpu *cpu, bool shadow) {
    enum { W = 96, H = 64, N = 16 };
    uint8_t pixels[W * H * 4];
    umber_command cmds[] = {
        {.kind = UMBER_TURN, .x = 3, .y = 2, .w = 64, .h = 44, .p = {6}, .ref = 1},
        {.kind = UMBER_IMAGE,
         .x = -6,
         .y = 13,
         .w = 84,
         .h = 38,
         .radii = {6, 6, 6, 6},
         .colour = 0xffffffffu,
         .ref = 1},
    };
    if (shadow) {
        cmds[1].kind = UMBER_SHADOW;
        cmds[1].p[0] = 8;
    }
    umber_frame frame = {.commands = cmds, .count = 2};
    assert(umber_cpu_draw(cpu, &frame, pixels, W, H));
    double angle = 6.0 * 3.141592653589793 / 180.0;
    double worst = 0.0;
    double total = 0.0;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            double sum[4] = {0};
            for (int j = 0; j < N; j++) {
                for (int i = 0; i < N; i++) {
                    double dx = x + (i + 0.5) / N - 35.0;
                    double dy = y + (j + 0.5) / N - 24.0;
                    double u = cos(angle) * dx + sin(angle) * dy - 1.0;
                    double v = cos(angle) * dy - sin(angle) * dx - 8.0;
                    double qx = fabs(u) - 36.0;
                    double qy = fabs(v) - 13.0;
                    double d = hypot(fmax(qx, 0), fmax(qy, 0)) + fmin(fmax(qx, qy), 0) - 6.0;
                    double a = shadow ? 0.5 * erfc(d / sqrt(32.0)) : (d < 0.0);
                    sum[0] += a * (shadow ? 255 : 255 * fmin(1, fmax(0, 0.5 + u / 42)));
                    sum[1] += a * (shadow ? 255 : 255 * fmin(1, fmax(0, 0.5 + v / 19)));
                    sum[2] += a * (shadow ? 255 : 80);
                    sum[3] += a * 255;
                }
            }
            for (int k = 0; k < 4; k++) {
                double reference = sum[k] / (N * N);
                double actual = px_at(pixels, W, x, y)[k];
                worst = fmax(worst, fabs(round(reference) - actual));
                total += fabs(reference - actual);
            }
        }
    }
    printf("cpu turn %s 8-bit max %.0f mean %.3f\n", shadow ? "shadow" : "image", worst, total / sizeof pixels);
    /* The shader's one-pixel distance ramp approximates area coverage at curved edges. */
    assert(worst <= (shadow ? 1.0 : 16.0) && total / sizeof pixels < 0.3);
}

static void test_turn_damage(umber_cpu *cpu) {
    enum { W = 128, H = 96 };
    uint8_t full[W * H * 4], partial[W * H * 4];
    const int32_t clips[] = {5, 4, 103, 84, 0, 0, 0, 0};
    umber_command cmds[] = {
        {.kind = UMBER_TURN, .x = 1, .y = 8, .w = 64, .h = 48, .p = {-28}, .ref = UINT32_MAX},
        {.kind = UMBER_SHADOW, .x = -12, .y = 9, .w = 90, .h = 42, .colour = 0xaa202020u, .p = {8}},
        {.kind = UMBER_IMAGE, .x = -13, .y = 7, .w = 90, .h = 42, .colour = 0xffffffffu, .ref = 1},
    };
    umber_frame frame = {.commands = cmds, .count = 3, .clips = clips, .clip_count = 2};
    umber_cpu_target target = {.pixels = partial, .width = W, .height = H, .stride = W * 4u};
    assert(umber_cpu_draw(cpu, &frame, full, W, H));
    assert(px_at(full, W, 0, 55)[3] > 0 && px_at(full, W, 61, 0)[3] > 0);
    cmds[1].clip = cmds[2].clip = 1;
    memset(partial, 0xff, sizeof partial);
    for (int y = 0; y < H; y += 32) {
        for (int x = 0; x < W; x += 32) {
            umber_cpu_rect tile = {.x = x, .y = y, .w = 32, .h = 32};
            assert(umber_cpu_draw_damaged(cpu, &frame, &target, &tile, 1));
        }
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            const uint8_t *pixel = px_at(partial, W, x, y);
            if (x >= 5 && x < 108 && y >= 4 && y < 88) {
                assert(memcmp(pixel, px_at(full, W, x, y), 4) == 0);
            } else {
                assert(pixel[3] == 0);
            }
        }
    }
    for (int k = 0; k < 3; k++) {
        cmds[k].x += 59;
        cmds[k].y += 28;
    }
    cmds[0].p[0] = 21;
    umber_cpu_rect damage[] = {{5, 4, 97, 81}, {30, 15, 78, 73}};
    assert(umber_cpu_draw_damaged(cpu, &frame, &target, damage, 2));
    assert(umber_cpu_draw(cpu, &frame, full, W, H));
    assert(memcmp(partial, full, sizeof full) == 0);
    cmds[1].clip = cmds[2].clip = 2;
    assert(umber_cpu_draw(cpu, &frame, full, W, H));
    memset(partial, 0, sizeof partial);
    assert(memcmp(partial, full, sizeof full) == 0);
}

static void test_turn_spans(const char *font) {
    char why[128] = "";
    umber_face face = {.path = font, .weight = 400};
    umber_cpu *cpu = umber_cpu_open(&face, 1, why, sizeof why);
    const uint8_t image[] = {0, 0, 80, 255, 255, 0, 80, 255, 0, 255, 80, 255, 255, 255, 80, 255};
    assert(cpu && umber_cpu_set_image(cpu, 1, 2, 2, image));
    test_turn_quarter(cpu);
    test_turn_reference(cpu, false);
    test_turn_reference(cpu, true);
    test_turn_damage(cpu);

    enum { S = 96 };
    uint8_t got[S * S * 4], expected[S * S * 4];
    umber_lens lens = {.fallbacks = 2, .opacity = 1};
    umber_command cmds[] = {
        {.kind = UMBER_TURN, .w = S, .h = S, .p = {90}, .ref = UINT32_MAX},
        {.kind = UMBER_FILL, .x = 10, .y = 20, .w = 12, .h = 6, .colour = 0xff00ffffu},
        {.kind = UMBER_LENS, .w = S, .h = S},
        {.kind = UMBER_TURN, .w = S, .h = S, .p = {-90}, .ref = 3},
        {.kind = UMBER_FILL, .x = 3, .y = 6, .w = 9, .h = 4, .colour = 0xffffffffu},
        {.kind = UMBER_TEXT,
         .x = 14,
         .y = 20,
         .w = 66,
         .h = 20,
         .colour = 0xffffffffu,
         .text = "Text",
         .length = 4,
         .p = {15, 400}},
        {.kind = UMBER_FILL, .x = 20, .y = 9, .w = 17, .h = 3, .colour = 0xff00ff00u},
        {.kind = UMBER_FILL, .x = 32, .y = 42, .w = 16, .h = 9, .colour = 0xff0000ffu},
    };
    umber_frame frame = {.commands = cmds, .count = 8, .lenses = &lens, .lens_count = 1};
    umber_command upright[] = {
        {.kind = UMBER_FILL, .x = 70, .y = 10, .w = 6, .h = 12, .colour = 0xff00ffffu}, cmds[4], cmds[5],
        {.kind = UMBER_FILL, .x = 9, .y = 59, .w = 3, .h = 17, .colour = 0xff00ff00u},  cmds[7],
    };
    umber_frame plain = {.commands = upright, .count = 5};
    assert(umber_cpu_draw(cpu, &frame, got, S, S));
    assert(umber_cpu_draw(cpu, &plain, expected, S, S));
    assert(memcmp(got, expected, sizeof got) == 0);
    umber_cpu_close(cpu);
}

int main(int argc, char **argv) {
    assert(argc >= 4);
    test_open_close_and_shapes();
    test_thick_border_corners();
    test_turn_spans(argv[1]);
    test_dynamic_image_slots();
    test_dynamic_images_phase_b();
    test_text_optics_and_geometry(argv[1], argv[2], argv[3]);
    test_quarter_text(argv[1]);
    test_cpu_cluster_cache_parity_and_bench(argv[1], argv[2], argv[3]);
    test_native_formats_and_damage(argv[1], argv[2], argv[3]);
    test_draw_stats_and_text_cull_cache(argv[1]);
    test_fallback_eviction_and_parity_regressions(argv[1], argv[3]);
    printf("test_cpu OK\n");
    return 0;
}
