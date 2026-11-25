/* Standalone Vulkan rendering, inspector, background target and pipeline cache tests.
 * Usage: test_vulkan FONT.ttf CACHE_DIR */
#include "interpose.h"
#include "backend.h"
#include "inspector.h"
#include "shaders.h"
#include "umber.h"
#include "umber_vulkan.h"

#include <assert.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RGBA(r, g, b, a) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | (uint32_t)(a) << 24)

static const uint8_t *px(const uint8_t *buf, int w, int x, int y) { return buf + ((size_t)y * (size_t)w + (size_t)x) * 4; }

static bool lose_capture_device;

VkResult vkGetFenceStatus(VkDevice device, VkFence fence) {
    if (lose_capture_device) {
        lose_capture_device = false;
        assert(REAL(vkWaitForFences)(device, 1, &fence, VK_TRUE, UINT64_MAX) == VK_SUCCESS);
        return VK_ERROR_DEVICE_LOST;
    }
    return REAL(vkGetFenceStatus)(device, fence);
}

static int max_channel_delta;

static void compare_reference(uint8_t *reference, const uint8_t *pixels, size_t bytes) {
    if (test_profile == NATIVE) {
        memcpy(reference, pixels, bytes);
        return;
    }
    for (size_t i = 0; i < bytes; i++) {
        int delta = abs((int)reference[i] - pixels[i]);
        if (delta > max_channel_delta) {
            max_channel_delta = delta;
        }
        if (delta > 1) {
            fprintf(stderr, "reference mismatch at byte %zu: %u vs %u\n", i, reference[i], pixels[i]);
            abort();
        }
    }
}

static void test_render_and_inspector(const char *font_path, const char *cache_dir) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 2,
                                 .cpu = test_profile == NATIVE,
                                 .cpu_lenses = true,
                                 .pipeline_cache_dir = cache_dir,
                                 .get_instance_proc_addr = test_vk_proc,
                                 .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    if (b == NULL) {
        fprintf(stderr, "umber_vulkan_open failed: %s\n", why);
        exit(1);
    }
    const char *desc = umber_vulkan_describe(b);
    assert(strstr(desc, cache_dir ? "pipeline_cache=absent" : "pipeline_cache=none"));
    const char *path = "rendering=dynamic sync=sync2 textures=bindless lens_descriptors=push";
    if (test_profile == NOTE_10 || test_profile == NO_HOST_RESET) {
        path = "rendering=renderpass sync=legacy textures=paged lens_descriptors=sets";
    }
    if (test_profile == MIXED_12) {
        path = "rendering=renderpass sync=sync2 textures=paged lens_descriptors=push";
    }
    if (test_profile == NO_PUSH_13) {
        path = "rendering=dynamic sync=sync2 textures=bindless lens_descriptors=sets";
    }
    assert(strstr(desc, path));
    static uint8_t reference[3][200 * 120 * 4];
    static uint32_t reference_draws;

    umber_face face = {.path = font_path, .family = 0, .weight = 400};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    assert(g != NULL);
    umber_target *t = umber_offscreen_target(b, 200, 120, why, sizeof why);
    assert(t != NULL);

    /* Upload a solid cyan 8x8 image into slot 1. */
    uint8_t img[8 * 8 * 4];
    for (int i = 0; i < 64; i++) {
        img[4 * i + 0] = 0;
        img[4 * i + 1] = 200;
        img[4 * i + 2] = 240;
        img[4 * i + 3] = 255;
    }
    assert(umber_image(g, 1, 8, 8, img) == 1);
    assert(umber_has_image(g, 1) == 1);

    umber_lens lens = {
        .deviation = 4.0f,
        .reach = 6.0f,
        .band = 8.0f,
        .scatter = 1.0f,
        .vivid = 0.1f,
        .opacity = 1.0f,
        .tint = {1.0f, 1.0f, 1.0f, 0.25f},
        .backdrop = 3,
        .fallbacks = 1,
    };
    const char *txt = "Hi";
    enum { SHAPES = 11, IMAGES = 19 };
    umber_command cmds[SHAPES + IMAGES] = {
        {.kind = UMBER_FILL, .element = 1, .x = 10, .y = 10, .w = 40, .h = 40, .colour = RGBA(220, 40, 40, 255)},
        {.kind = UMBER_IMAGE, .element = 2, .x = 60, .y = 10, .w = 30, .h = 30, .colour = RGBA(255, 255, 255, 255), .ref = 1},
        {.kind = UMBER_GRADIENT, .element = 3, .x = 100, .y = 10, .w = 80, .h = 40,
         .colour = RGBA(20, 60, 200, 255), .colour2 = RGBA(240, 200, 20, 255), .p = {0.0f}},
        {.kind = UMBER_LENS, .element = 4, .x = 110, .y = 16, .w = 60, .h = 28, .radii = {6, 6, 6, 6}, .ref = 0},
        {.kind = UMBER_FILL, .element = 4, .x = 110, .y = 16, .w = 60, .h = 28, .colour = RGBA(255, 0, 255, 255)},
        {.kind = UMBER_BORDER, .element = 5, .x = 10, .y = 60, .w = 40, .h = 40, .colour = RGBA(255, 255, 255, 255), .p = {4.0f}},
        {.kind = UMBER_ARC, .element = 6, .x = 60, .y = 60, .w = 40, .h = 40, .colour = RGBA(40, 220, 80, 255), .p = {6.0f, 0.0f, 0.75f}},
        {.kind = UMBER_TEXT, .element = 7, .x = 110, .y = 66, .w = 70, .h = 28, .colour = RGBA(255, 255, 255, 255),
         .p = {20.0f, 400.0f, 0.0f}, .ref = 0, .length = 2, .text = txt},
        {.kind = UMBER_PUNCH, .element = 8, .x = 175, .y = 95, .w = 20, .h = 20},
        {.kind = UMBER_TURN, .x = 80, .y = 78, .w = 25, .h = 16, .p = {27}, .ref = 1},
        {.kind = UMBER_SHADOW,
         .x = 80,
         .y = 78,
         .w = 25,
         .h = 16,
         .p = {4, 2},
         .clip = 1,
         .colour = RGBA(200, 120, 10, 180)},
    };
    const int32_t clip[] = {75, 72, 24, 34};
    for (int i = 0; i < IMAGES; i++) {
        uint8_t texel[] = {(uint8_t)(20 + i), (uint8_t)(200 - i), 45, 255};
        assert(umber_image(g, i + 2, 1, 1, texel));
        cmds[SHAPES + i] = (umber_command){
            .kind = UMBER_IMAGE, .x = i * 8, .y = 110, .w = 8, .h = 8, .colour = UINT32_MAX, .ref = i + 2};
    }
    umber_frame frame = {
        .commands = cmds,
        .clips = clip,
        .clip_count = 1,
        .count = (uint32_t)(sizeof cmds / sizeof *cmds),
        .lenses = &lens,
        .lens_count = 1,
        .clear = RGBA(10, 20, 30, 255),
    };

    assert(umber_prepare(g, &frame) == 1);

    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_PASSES | UMBER_RECORD_LENSES | UMBER_RECORD_KINDS);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, rec) == 1);
    assert(umber_finish(g, rec) == 1);
    assert((rec->flags & UMBER_RECORD_GPU_TIMED) != 0);
    assert(rec->lenses == 1 && rec->lens_fallbacks == 0);
    assert(rec->pass_count > 0);
    bool saw_down = false, saw_bx = false, saw_by = false;
    for (uint32_t i = 0; i < rec->pass_count; i++) {
        if (rec->passes[i].element == 4) {
            saw_down |= strcmp(rec->passes[i].name, "lens-down") == 0;
            saw_bx |= strcmp(rec->passes[i].name, "lens-blur-x") == 0;
            saw_by |= strcmp(rec->passes[i].name, "lens-blur-y") == 0;
        }
    }
    assert(saw_down && saw_bx && saw_by);
    assert(rec->kind_instances[UMBER_STAT_FILL] == 1 && rec->kind_pixels[UMBER_STAT_FILL] > 0);
    assert(rec->kind_instances[UMBER_STAT_GRADIENT] == 1 && rec->kind_pixels[UMBER_STAT_GRADIENT] > 0);
    assert(rec->kind_instances[UMBER_STAT_BORDER] == 1 && rec->kind_pixels[UMBER_STAT_BORDER] > 0);
    assert(rec->kind_instances[UMBER_STAT_ARC] == 1 && rec->kind_pixels[UMBER_STAT_ARC] > 0);
    assert(rec->kind_instances[UMBER_STAT_SHADOW] == 1 && rec->kind_pixels[UMBER_STAT_SHADOW] > 0);
    assert(rec->kind_instances[UMBER_STAT_IMAGE] == 1 + IMAGES && rec->kind_pixels[UMBER_STAT_IMAGE] > 0);
    assert(rec->kind_instances[UMBER_STAT_GLYPH] == 2 && rec->kind_pixels[UMBER_STAT_GLYPH] > 0);
    assert(rec->kind_instances[UMBER_STAT_LENS] == 1 && rec->kind_pixels[UMBER_STAT_LENS] > 0);
    assert(rec->kind_instances[UMBER_STAT_PUNCH] == 1 && rec->kind_pixels[UMBER_STAT_PUNCH] > 0);
    uint32_t kind_sum = 0;
    for (int k = 0; k < UMBER_STAT_KINDS; k++) {
        kind_sum += rec->kind_instances[k];
    }
    assert(kind_sum == rec->instances);

    /* Calling umber_finish a second time must be idempotent for element gpu_ns. */
    uint64_t lens_gpu_first = 0;
    for (uint32_t i = 0; i < rec->element_count; i++) {
        if (rec->elements[i].element == 4) {
            lens_gpu_first = rec->elements[i].gpu_ns;
        }
    }
    assert(umber_finish(g, rec) == 1);
    for (uint32_t i = 0; i < rec->element_count; i++) {
        if (rec->elements[i].element == 4) {
            assert(rec->elements[i].gpu_ns == lens_gpu_first);
        }
    }

    char json[16384];
    size_t jlen = umber_record_json(rec, json, sizeof json);
    assert(jlen > 50 && jlen < sizeof json && json[0] == '{' && json[jlen - 1] == '}');
    assert(strstr(json, "\"kinds\":{\"fill\":") != NULL);
    assert(strstr(json, "\"lens-down\"") != NULL);
    assert(strstr(json, "\"lens-blur-x\"") != NULL);
    assert(strstr(json, "\"lens-blur-y\"") != NULL);

    int cw = 0;
    int ch = 0;
    assert(umber_target_captured(t, &cw, &ch) == 1 && cw == 200 && ch == 120);
    uint8_t *rgba = calloc((size_t)cw * (size_t)ch * 4, 1);
    assert(rgba != NULL);
    assert(umber_target_read(t, rgba, (size_t)cw * (size_t)ch * 4) == 1);

    compare_reference(reference[0], rgba, sizeof reference[0]);
    if (test_profile == NATIVE) {
        reference_draws = rec->draws;
    }
    if (test_profile == NOTE_10) {
        assert(rec->draws > reference_draws);
    }
    for (int i = 0; i < IMAGES; i++) {
        assert(px(rgba, cw, i * 8 + 4, 114)[0] == 20 + i);
    }

    /* Clear pixel at (2, 2). */
    const uint8_t *c0 = px(rgba, cw, 2, 2);
    assert(c0[0] == 10 && c0[1] == 20 && c0[2] == 30 && c0[3] == 255);
    /* Red fill at (30, 30). */
    const uint8_t *c1 = px(rgba, cw, 30, 30);
    assert(c1[0] == 220 && c1[1] == 40 && c1[2] == 40 && c1[3] == 255);
    /* Cyan image at (75, 25). */
    const uint8_t *c2 = px(rgba, cw, 75, 25);
    assert(c2[0] == 0 && c2[1] == 200 && c2[2] == 240 && c2[3] == 255);
    assert(px(rgba, cw, 104, 14)[0] < px(rgba, cw, 176, 14)[0]);
    assert(memcmp(px(rgba, cw, 12, 78), (uint8_t[]){255, 255, 255, 255}, 4) == 0);
    assert(memcmp(px(rgba, cw, 80, 63), (uint8_t[]){40, 220, 80, 255}, 4) == 0);
    assert(px(rgba, cw, 92, 85)[0] > 70);
    assert(memcmp(px(rgba, cw, 101, 86), c0, 4) == 0);
    /* Punched region at (185, 105) cleared to transparent black. */
    const uint8_t *cp = px(rgba, cw, 185, 105);
    assert(cp[0] == 0 && cp[1] == 0 && cp[2] == 0 && cp[3] == 0);
    /* Text region (110..180, 66..94) contains lit white pixels. */
    int text_lit = 0;
    for (int y = 66; y < 94; y++) {
        for (int x = 110; x < 180; x++) {
            const uint8_t *p = px(rgba, cw, x, y);
            if (p[0] > 180 && p[1] > 180 && p[2] > 180) {
                text_lit++;
            }
        }
    }
    assert(text_lit > 10);

    /* Both glass tiers read the gradient, with a tighter footprint in Reduced. */
    assert(rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
    int32_t full_width = rec->lens_rows[0].region[2];
    assert(memcmp(px(rgba, cw, 140, 25), (uint8_t[]){255, 0, 255, 255}, 4) != 0);
    umber_glass_mode(g, UMBER_GLASS_REDUCED);
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, rec) && umber_finish(g, rec));
    assert(rec->lenses == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
    assert(rec->lens_rows[0].region[2] < full_width);
    assert(umber_target_read(t, rgba, (size_t)cw * (size_t)ch * 4));
    compare_reference(reference[1], rgba, sizeof reference[1]);
    assert(memcmp(px(rgba, cw, 140, 25), (uint8_t[]){255, 0, 255, 255}, 4) != 0);

    umber_glass_mode(g, UMBER_GLASS_FALLBACK);
    umber_target_capture(t);
    assert(umber_draw(g, t, &frame, rec) && umber_finish(g, rec));
    assert(rec->lenses == 0 && rec->lens_fallbacks == 1);
    assert(rec->lens_rows[0].outcome == UMBER_LENS_DISABLED);
    for (uint32_t i = 0; i < rec->pass_count; i++) {
        assert(strcmp(rec->passes[i].name, "lens") != 0 && strncmp(rec->passes[i].name, "lens-", 5) != 0);
    }
    assert(umber_target_read(t, rgba, (size_t)cw * (size_t)ch * 4));
    compare_reference(reference[2], rgba, sizeof reference[2]);
    assert(memcmp(px(rgba, cw, 140, 25), (uint8_t[]){255, 0, 255, 255}, 4) == 0);
    assert(umber_record_json(rec, json, sizeof json) < sizeof json && strstr(json, "\"disabled\"") != NULL);
    umber_glass_mode(g, UMBER_GLASS_FULL);

    if (test_profile == NOTE_10) {
        umber_target_capture(t);
        assert(umber_draw(g, t, &frame, rec));
        lose_capture_device = true;
        assert(umber_target_read(t, rgba, sizeof reference[0]) && !lose_capture_device);
        compare_reference(reference[0], rgba, sizeof reference[0]);
        puts("Note 10+ device loss: recovered glass, glyph and multi-page image capture OK");
    }

    /* Inspector overlay integration. */
    umber_inspector *ins = umber_inspector_open(g, 0, 1.0f);
    assert(ins != NULL);
    assert(umber_overlay(g, umber_inspector_draw, ins) == 1);
    assert(umber_draw(g, t, &frame, rec) == 1);
    assert(umber_finish(g, rec) == 1);
    assert(rec->overlay_commands > 0 && rec->overlay_instances > 0);
    size_t ijlen = umber_inspector_json(ins, json, sizeof json);
    assert(ijlen > 40 && ijlen < sizeof json && strstr(json, "\"elements\"") != NULL);
    assert(umber_overlay(g, NULL, NULL) == 1);
    umber_inspector_close(ins);

    /* Background target renders non-text scene cleanly. */
    umber_target *bg = umber_background_target(b, 32, 32, why, sizeof why);
    assert(bg != NULL);
    umber_command bg_cmd = {.kind = UMBER_FILL, .x = 4, .y = 4, .w = 24, .h = 24, .colour = RGBA(12, 180, 90, 255)};
    umber_frame bg_frame = {.commands = &bg_cmd, .count = 1, .clear = RGBA(0, 0, 0, 255)};
    umber_target_capture(bg);
    assert(umber_draw(g, bg, &bg_frame, NULL) == 1);
    uint8_t bg_px[32 * 32 * 4];
    assert(umber_target_read(bg, bg_px, sizeof bg_px) == 1);
    const uint8_t *bp = px(bg_px, 32, 16, 16);
    assert(bp[0] == 12 && bp[1] == 180 && bp[2] == 90 && bp[3] == 255);
    umber_target_close(bg);

    free(rgba);
    free(rec);
    umber_image_drop(g, 1);
    assert(umber_has_image(g, 1) == 0);
    umber_target_close(t);
    umber_close(g);
    uint32_t errors, warnings;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(!errors && !warnings);
    umber_backend_close(b);
}

static void test_pipeline_cache_reload_and_preserve(const char *cache_dir) {
    /* Second open in the same cache dir must load the written cache (if driver gave >= 32 bytes). */
    char cache_file[512] = "";
    DIR *d = opendir(cache_dir);
    assert(d != NULL);
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strncmp(ent->d_name, "umber-pipelines-", 16) == 0) {
            snprintf(cache_file, sizeof cache_file, "%s/%s", cache_dir, ent->d_name);
            break;
        }
    }
    closedir(d);

    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .pipeline_cache_dir = cache_dir};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    if (cache_file[0] != '\0') {
        assert(strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    }
    umber_backend_close(b);

    /* A foreign file placed at the cache path must neither be read nor overwritten. */
    if (cache_file[0] != '\0') {
        FILE *f = fopen(cache_file, "wb");
        assert(f != NULL);
        const char *foreign = "not-an-umber-pipeline-cache";
        fwrite(foreign, 1, strlen(foreign), f);
        fclose(f);

        b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        assert(strstr(umber_vulkan_describe(b), "pipeline_cache=foreign") != NULL);
        umber_backend_close(b);

        char check[64] = "";
        f = fopen(cache_file, "rb");
        assert(f != NULL);
        size_t got = fread(check, 1, sizeof check - 1, f);
        fclose(f);
        assert(got == strlen(foreign) && strcmp(check, foreign) == 0);
    }
}

static void test_colour_atlas(const char *regular, const char *emoji) {
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 2, .cpu = test_profile == NATIVE};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_face faces[] = {{.path = regular}, {.path = emoji, .family = 1}};
    umber *g = umber_open(b, faces, 2, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 64, 48, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    const char text[] = "A😀";
    umber_command c = {.kind = UMBER_TEXT, .x = 4, .w = 60, .h = 48, .colour = RGBA(255, 255, 255, 128),
                       .p = {24, 400}, .length = sizeof text - 1, .text = text};
    umber_frame frame = {.commands = &c, .count = 1};
    const float sizes[] = {24, 23.5f, 23.5f};
    for (size_t k = 0; k < sizeof sizes / sizeof *sizes; k++) {
        c.p[0] = sizes[k];
        umber_target_capture(t);
        assert(umber_draw(g, t, &frame, rec));
        assert(umber_finish(g, rec));
        assert(rec->glyphs_drawn == 2);
        assert(k == 2 ? rec->glyph_bytes == 0 : rec->glyph_bytes > 0);
        uint8_t rgba[64 * 48 * 4];
        assert(umber_target_read(t, rgba, sizeof rgba));
        static uint8_t reference[3][64 * 48 * 4];
        compare_reference(reference[k], rgba, sizeof rgba);
        int coloured = 0, white = 0;
        for (size_t i = 0; i < sizeof rgba; i += 4) {
            const uint8_t *p = rgba + i;
            assert(p[0] <= p[3] && p[1] <= p[3] && p[2] <= p[3] && p[3] <= 128);
            coloured += p[0] > p[2] + 10 && p[1] > p[2] + 10;
            white += p[0] == p[1] && p[1] == p[2] && p[2] > 64;
        }
        assert(coloured > 20 && white > 10);
    }
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_reused_atlas_padding(void) {
    enum { SIDE = UMBER_ATLAS_SIDE, PLANE = SIDE / 4, IMAGE = 8 };
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 2, .cpu = test_profile == NATIVE};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_target *t = umber_offscreen_target(b, IMAGE, IMAGE, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    uint8_t *atlas = calloc(SIDE, SIDE);
    assert(t != NULL && rec != NULL && atlas != NULL);

    umber_instance glyph = {.quad = {0.75f, 0.75f, 6.75f, 6.75f}, .clip = {0, 0, IMAGE, IMAGE},
                            .c0 = {1, 1, 1, 1}, .meta = {UMBER_I_GLYPH, UMBER_ATLAS}};
    umber_op op = {.kind = UMBER_OP_DRAW, .count = 1};
    umber_plan plan = {.instances = &glyph, .instance_count = 1, .ops = &op, .op_count = 1, .atlas = atlas, .no_lenses = b->no_lenses};
    for (int colour = 0; colour <= 1; colour++) {
        int x = colour ? 2 * PLANE : 0, y = x;
        int planes = colour ? 4 : 1;
        glyph.meta[3] = colour ? UMBER_COLOUR_GLYPH : 0;
        for (int side = 6; side >= 3; side -= 3) {
            for (int k = 0; k < planes; k++) {
                int dx = k % 2 * PLANE, dy = k / 2 * PLANE;
                uint8_t *start = atlas + (size_t)(y + dy) * SIDE + x + dx;
                for (int row = 0; row < side; row++) {
                    memset(start + row * SIDE, side == 6 ? 255 : 0, (size_t)side);
                }
                start[SIDE + 1] = 255;
            }
            // The smaller glyph reuses the tile origin, overwriting only its padded rectangle.
            float uv[4] = {(float)x / SIDE, (float)y / SIDE, (float)(x + side) / SIDE,
                           (float)(y + side) / SIDE};
            memcpy(glyph.p1, uv, sizeof uv);
            int span = colour ? PLANE + side : side;
            int32_t dirty[4] = {x, y, span, span};
            memcpy(plan.atlas_dirty, dirty, sizeof dirty);
            plan.frame++;
            umber_target_capture(t);
            assert(b->ops->frame(b, t, &plan, rec) == UMBER_FRAME_DRAWN);
            assert(b->ops->finish(b, rec));
            uint8_t rgba[IMAGE * IMAGE * 4];
            assert(umber_target_read(t, rgba, sizeof rgba));
            assert(px(rgba, IMAGE, 3, 3)[3] > 0);
            if (side == 3) {
                assert(px(rgba, IMAGE, 6, 3)[3] == 0);
            }
        }
    }

    free(atlas);
    free(rec);
    umber_target_close(t);
    umber_backend_close(b);
}

static void test_clipped_glyph_parity_and_no_opkill(const char *font_path) {
    /* Verify compiled shapes SPIR-V has no OpKill (252), OpTerminateInvocation (4416), or OpDemoteToHelperInvocation (5380). */
    const size_t words = sizeof umber_shapes_spv / sizeof *umber_shapes_spv;
    assert(words > 5 && umber_shapes_spv[0] == 0x07230203u);
    for (size_t i = 5; i < words;) {
        uint32_t word = umber_shapes_spv[i];
        uint32_t wc = word >> 16;
        uint32_t op = word & 0xffffu;
        assert(wc >= 1 && i + wc <= words);
        assert(op != 252u && op != 4416u && op != 5380u);
        i += wc;
    }

    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 2, .cpu = test_profile == NATIVE, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_face face = {.path = font_path, .family = 0, .weight = 400};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    const int W = 128, H = 96;
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);

    const uint32_t clear_rgba = RGBA(12, 24, 36, 255);
    const uint8_t clear_px[4] = {12, 24, 36, 255};
    const int32_t clip[4] = {21, 17, 43, 39};
    const char *word = "MWQg8";
    const float sizes[] = {24.0f, 13.5f, 23.5f};

    uint8_t *full_buf = calloc((size_t)W * H * 4, 1);
    uint8_t *clip_buf = calloc((size_t)W * H * 4, 1);
    assert(full_buf != NULL && clip_buf != NULL);

    for (size_t s = 0; s < sizeof sizes / sizeof *sizes; s++) {
        umber_command cmds[] = {
            {.kind = UMBER_TURN, .x = 12, .y = 10, .w = 80, .h = 60, .p = {27.0f}, .ref = 1},
            {.kind = UMBER_FILL, .x = 12, .y = 10, .w = 80, .h = 60, .radii = {8, 8, 8, 8},
             .colour = RGBA(40, 120, 200, 220)},
            {.kind = UMBER_TEXT, .x = 14, .y = 14, .w = 100, .h = 50, .colour = RGBA(255, 240, 220, 255),
             .p = {sizes[s], 400.0f, 0.0f}, .ref = 0, .length = (uint32_t)strlen(word), .text = word},
        };
        umber_frame unclipped = {.commands = cmds, .count = 3, .clear = clear_rgba};
        umber_target_capture(t);
        assert(umber_draw(g, t, &unclipped, NULL) && umber_target_read(t, full_buf, (size_t)W * H * 4));

        cmds[1].clip = 1;
        cmds[2].clip = 1;
        umber_frame clipped = {.commands = cmds, .count = 3, .clips = clip, .clip_count = 1, .clear = clear_rgba};
        umber_target_capture(t);
        assert(umber_draw(g, t, &clipped, NULL) && umber_target_read(t, clip_buf, (size_t)W * H * 4));

        int lit_inside = 0;
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                bool inside = x >= clip[0] && x < clip[0] + clip[2] && y >= clip[1] && y < clip[1] + clip[3];
                const uint8_t *got = px(clip_buf, W, x, y);
                const uint8_t *want = inside ? px(full_buf, W, x, y) : clear_px;
                assert(memcmp(got, want, 4) == 0);
                if (inside && memcmp(got, clear_px, 4) != 0) {
                    lit_inside++;
                }
            }
        }
        assert(lit_inside > 100);
    }

    /* Clipped 4-plane colour glyph parity: clipped quad with full box/p1 matches unclipped inside clip. */
    enum { SIDE = UMBER_ATLAS_SIDE, PLANE = SIDE / 4 };
    uint8_t *atlas = calloc(SIDE, SIDE);
    assert(atlas != NULL);
    int gx = 2 * PLANE + 4, gy = 2 * PLANE + 4;
    for (int r = 0; r < 12; r++) {
        for (int c = 0; c < 12; c++) {
            atlas[(size_t)(gy + r) * SIDE + (gx + c)] = (uint8_t)(40 + c * 15);
            atlas[(size_t)(gy + r) * SIDE + (gx + PLANE + c)] = (uint8_t)(40 + r * 15);
            atlas[(size_t)(gy + PLANE + r) * SIDE + (gx + c)] = 160;
            atlas[(size_t)(gy + PLANE + r) * SIDE + (gx + PLANE + c)] = 255;
        }
    }
    float uv[4] = {(float)gx / SIDE, (float)gy / SIDE, (float)(gx + 12) / SIDE, (float)(gy + 12) / SIDE};
    umber_instance full_emoji = {
        .quad = {10.25f, 10.25f, 34.25f, 34.25f},
        .box = {10.25f, 10.25f, 24.0f, 24.0f},
        .clip = {0, 0, (float)W, (float)H},
        .c0 = {1, 1, 1, 1},
        .meta = {UMBER_I_GLYPH, UMBER_ATLAS, 0, UMBER_COLOUR_GLYPH},
    };
    memcpy(full_emoji.p1, uv, sizeof uv);
    umber_op draw_op = {.kind = UMBER_OP_DRAW, .count = 1};
    umber_plan plan = {
        .frame = 100,
        .no_lenses = b->no_lenses,
        .instances = &full_emoji,
        .instance_count = 1,
        .ops = &draw_op,
        .op_count = 1,
        .atlas = atlas,
        .atlas_dirty = {gx - 1, gy - 1, PLANE + 14, PLANE + 14},
    };
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    umber_target_capture(t);
    assert(b->ops->frame(b, t, &plan, rec) == UMBER_FRAME_DRAWN && b->ops->finish(b, rec));
    assert(umber_target_read(t, full_buf, (size_t)W * H * 4));

    umber_instance clipped_emoji = full_emoji;
    clipped_emoji.quad[0] = 16.0f;
    clipped_emoji.quad[1] = 15.0f;
    clipped_emoji.quad[2] = 28.0f;
    clipped_emoji.quad[3] = 27.0f;
    plan.frame = 101;
    plan.instances = &clipped_emoji;
    memset(plan.atlas_dirty, 0, sizeof plan.atlas_dirty);
    umber_target_capture(t);
    assert(b->ops->frame(b, t, &plan, rec) == UMBER_FRAME_DRAWN && b->ops->finish(b, rec));
    assert(umber_target_read(t, clip_buf, (size_t)W * H * 4));

    const uint8_t zero_px[4] = {0, 0, 0, 0};
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            bool inside = x >= 16 && x < 28 && y >= 15 && y < 27;
            assert(memcmp(px(clip_buf, W, x, y), inside ? px(full_buf, W, x, y) : zero_px, 4) == 0);
        }
    }

    static uint8_t reference[128 * 96 * 4];
    compare_reference(reference, clip_buf, sizeof reference);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);

    free(rec);
    free(atlas);
    free(full_buf);
    free(clip_buf);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_coalesced_takes_and_lens_parity(void) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    const int W = 127, H = 96;
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_recording(g, UMBER_RECORD_PASSES | UMBER_RECORD_LENSES | UMBER_RECORD_ELEMENTS);

    /* Overlapping lenses sharing backdrop=1 (one active rim, one inactive rim) vs non-coalesced reference. */
    umber_lens coal_lenses[] = {
        {.deviation = 8.0f, .reach = 4.0f, .band = 8.0f, .scatter = 1.0f, .vivid = 0.1f, .opacity = 1.0f,
         .tint = {1.0f, 1.0f, 1.0f, 0.2f}, .backdrop = 1, .fallbacks = 1},
        {.deviation = 8.0f, .reach = 0.0f, .band = 0.0f, .scatter = 0.0f, .vivid = 0.0f, .opacity = 1.0f,
         .tint = {0.2f, 0.6f, 1.0f, 0.25f}, .backdrop = 1, .fallbacks = 1},
    };
    umber_command coal_cmds[] = {
        {.kind = UMBER_GRADIENT, .element = 1, .x = 0, .y = 0, .w = (float)W, .h = (float)H,
         .colour = RGBA(220, 40, 40, 255), .colour2 = RGBA(40, 120, 240, 255), .p = {0.0f}},
        {.kind = UMBER_LENS, .element = 10, .x = 0, .y = 0, .w = 64, .h = 56, .radii = {8, 8, 8, 8}, .ref = 0},
        {.kind = UMBER_FILL, .element = 10, .x = 0, .y = 0, .w = 64, .h = 56, .colour = RGBA(255, 0, 255, 255)},
        {.kind = UMBER_LENS, .element = 20, .x = 40, .y = 32, .w = 87, .h = 64, .radii = {8, 8, 8, 8}, .ref = 1},
        {.kind = UMBER_FILL, .element = 20, .x = 40, .y = 32, .w = 87, .h = 64, .colour = RGBA(0, 255, 0, 255)},
    };
    umber_frame coal_frame = {
        .commands = coal_cmds,
        .count = (uint32_t)(sizeof coal_cmds / sizeof *coal_cmds),
        .lenses = coal_lenses,
        .lens_count = 2,
        .clear = RGBA(10, 20, 30, 255),
    };

    /* Separate the two backdrop takes with a transparent no-op fill to produce a non-coalesced reference. */
    umber_lens ref_lenses[] = {coal_lenses[0], coal_lenses[1]};
    ref_lenses[0].backdrop = 1;
    ref_lenses[1].backdrop = 2;
    umber_command ref_cmds[] = {
        coal_cmds[0],
        {.kind = UMBER_FILL, .element = 2, .x = 0, .y = 0, .w = 1, .h = 1, .colour = RGBA(0, 0, 0, 0)},
        coal_cmds[1],
        coal_cmds[2],
        coal_cmds[3],
        coal_cmds[4],
    };
    umber_frame ref_frame = {
        .commands = ref_cmds,
        .count = (uint32_t)(sizeof ref_cmds / sizeof *ref_cmds),
        .lenses = ref_lenses,
        .lens_count = 2,
        .clear = RGBA(10, 20, 30, 255),
    };

    size_t bytes = (size_t)W * H * 4;
    uint8_t *coal_rgba = calloc(bytes, 1);
    uint8_t *ref_rgba = calloc(bytes, 1);
    assert(coal_rgba != NULL && ref_rgba != NULL);

    const umber_glass modes[] = {UMBER_GLASS_FULL, UMBER_GLASS_REDUCED};
    for (size_t m = 0; m < sizeof modes / sizeof *modes; m++) {
        umber_glass_mode(g, modes[m]);
        umber_target_capture(t);
        assert(umber_draw(g, t, &coal_frame, rec) && umber_finish(g, rec));
        assert(rec->lenses == 2 && rec->lens_fallbacks == 0 && rec->pass_breaks == 1);
        /* Edge-anchored lens keeps its full unclamped blur margin past target edges for bit-exact blur. */
        assert(rec->lens_rows[0].region[0] < 0 && rec->lens_rows[0].region[1] < 0);
        assert(rec->lens_rows[1].region[0] + rec->lens_rows[1].region[2] > W);
        unsigned mask_10 = 0, mask_20 = 0;
        for (uint32_t p = 0; p < rec->pass_count; p++) {
            unsigned bit = strcmp(rec->passes[p].name, "lens-down") == 0     ? 1u
                           : strcmp(rec->passes[p].name, "lens-blur-x") == 0 ? 2u
                           : strcmp(rec->passes[p].name, "lens-blur-y") == 0 ? 4u
                                                                             : 0u;
            if (rec->passes[p].element == 10) {
                mask_10 |= bit;
            } else if (rec->passes[p].element == 20) {
                mask_20 |= bit;
            }
        }
        assert(mask_10 == 7u && mask_20 == 7u);
        assert(umber_target_read(t, coal_rgba, bytes));

        umber_target_capture(t);
        assert(umber_draw(g, t, &ref_frame, rec) && umber_finish(g, rec));
        assert(rec->lenses == 2 && rec->pass_breaks == 2);
        assert(umber_target_read(t, ref_rgba, bytes));
        assert(memcmp(coal_rgba, ref_rgba, bytes) == 0);
    }
    umber_glass_mode(g, UMBER_GLASS_FULL);

    /* umber_prepare plans the same lens region regardless of target size, avoiding first-frame texture churn. */
    assert(umber_prepare(g, &coal_frame) == 1);
    int32_t prepared_region[4];
    assert(umber_draw(g, t, &coal_frame, rec) && umber_finish(g, rec));
    memcpy(prepared_region, rec->lens_rows[0].region, sizeof prepared_region);
    umber_target *larger = umber_offscreen_target(b, 256, 200, why, sizeof why);
    assert(larger != NULL);
    assert(umber_draw(g, larger, &coal_frame, rec) && umber_finish(g, rec));
    assert(memcmp(prepared_region, rec->lens_rows[0].region, sizeof prepared_region) == 0);
    umber_target_close(larger);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);

    free(coal_rgba);
    free(ref_rgba);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

int main(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        fprintf(stderr, "usage: %s FONT.ttf CACHE_DIR [ICD_LIBRARY]\n", argv[0]);
        return 2;
    }
    if (argc == 4) {
        void *icd = dlopen(argv[3], RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
        assert(icd && dlclose(icd) == 0);
    }
    test_render_and_inspector(argv[1], argv[2]);
    test_pipeline_cache_reload_and_preserve(argv[2]);
    test_reused_atlas_padding();
    test_clipped_glyph_parity_and_no_opkill(argv[1]);
    test_coalesced_takes_and_lens_parity();
    const char *emoji = getenv("UMBER_TEST_COLOUR_FONT");
    if (emoji != NULL) {
        test_colour_atlas(argv[1], emoji);
        puts("test_colour_atlas OK");
    }
    test_profile = NOTE_10;
    if (emoji != NULL) {
        test_colour_atlas(argv[1], emoji);
    }
    test_render_and_inspector(argv[1], NULL);
    test_reused_atlas_padding();
    test_clipped_glyph_parity_and_no_opkill(argv[1]);
    test_coalesced_takes_and_lens_parity();
    printf("Note 10+ Vulkan 1.1: all shapes, 19-image page split, R8 and colour glyphs, "
           "Full/Reduced/Fallback pixels OK (max delta %d LSB)\n", max_channel_delta);
    test_profile = EXTENSIONS_11;
    test_render_and_inspector(argv[1], NULL);
    puts("Vulkan 1.1 with promoted extensions: bindless, dynamic rendering, sync2 and push descriptors OK");
    test_profile = MIXED_12;
    test_render_and_inspector(argv[1], NULL);
    test_profile = NO_PUSH_13;
    test_render_and_inspector(argv[1], NULL);
    test_profile = NO_HOST_RESET;
    test_render_and_inspector(argv[1], NULL);
    puts("Mixed capabilities: 1.2 paged + sync2 + push, 1.3 bindless + lens sets, 1.1 command query reset OK");
    const enum test_vk_profile rejected[] = {OLD_LOADER, OLD_DEVICE, NO_TIMELINE};
    const char *diagnostics[] = {"loader must offer Vulkan 1.1", "offers Vulkan below 1.1",
                                 "VK_KHR_timeline_semaphore"};
    for (int i = 0; i < 3; i++) {
        char why[512] = "";
        test_profile = rejected[i];
        assert(!umber_vulkan_open(&(umber_vulkan_options){0}, why, sizeof why));
        assert(strstr(why, diagnostics[i]));
    }
    puts("Vulkan baseline: rejected 1.0 loader, 1.0 device and missing timeline semaphore OK");
    printf("test_vulkan OK\n");
    return 0;
}
