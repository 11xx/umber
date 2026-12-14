/* Standalone Vulkan rendering, inspector, background target and pipeline cache tests.
 * Usage: test_vulkan FONT.ttf CACHE_DIR */
#include "interpose.h"
#include "backend.h"
#include "corpus/corpus_scenes.h"
#include "inspector.h"
#include "material_ref.h"
#include "shaders.h"
#include "umber.h"
#include "umber_vulkan.h"

#include <assert.h>
#include <dirent.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define RGBA(r, g, b, a) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | (uint32_t)(a) << 24)

static const uint8_t *px(const uint8_t *buf, int w, int x, int y) {
    return buf + ((size_t)y * (size_t)w + (size_t)x) * 4;
}

static bool lose_capture_device;
extern bool test_hide_dual_src_blend;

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
    assert(strstr(desc, "driver= ") == NULL);
    assert(strstr(desc, "0x") != NULL);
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
        {.kind = UMBER_IMAGE,
         .element = 2,
         .x = 60,
         .y = 10,
         .w = 30,
         .h = 30,
         .colour = RGBA(255, 255, 255, 255),
         .ref = 1},
        {.kind = UMBER_GRADIENT,
         .element = 3,
         .x = 100,
         .y = 10,
         .w = 80,
         .h = 40,
         .colour = RGBA(20, 60, 200, 255),
         .colour2 = RGBA(240, 200, 20, 255),
         .p = {0.0f}},
        {.kind = UMBER_LENS, .element = 4, .x = 110, .y = 16, .w = 60, .h = 28, .radii = {6, 6, 6, 6}, .ref = 0},
        {.kind = UMBER_FILL, .element = 4, .x = 110, .y = 16, .w = 60, .h = 28, .colour = RGBA(255, 0, 255, 255)},
        {.kind = UMBER_BORDER,
         .element = 5,
         .x = 10,
         .y = 60,
         .w = 40,
         .h = 40,
         .colour = RGBA(255, 255, 255, 255),
         .p = {4.0f}},
        {.kind = UMBER_ARC,
         .element = 6,
         .x = 60,
         .y = 60,
         .w = 40,
         .h = 40,
         .colour = RGBA(40, 220, 80, 255),
         .p = {6.0f, 0.0f, 0.75f}},
        {.kind = UMBER_TEXT,
         .element = 7,
         .x = 110,
         .y = 66,
         .w = 70,
         .h = 28,
         .colour = RGBA(255, 255, 255, 255),
         .p = {20.0f, 400.0f, 0.0f},
         .ref = 0,
         .length = 2,
         .text = txt},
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

static int find_pipeline_cache_files(const char *dir, char *base_out, size_t base_size, char *glass_out,
                                     size_t glass_size) {
    if (base_out != NULL && base_size > 0) {
        base_out[0] = '\0';
    }
    if (glass_out != NULL && glass_size > 0) {
        glass_out[0] = '\0';
    }
    DIR *d = opendir(dir);
    if (d == NULL) {
        return 0;
    }
    int count = 0;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if (strncmp(ent->d_name, "umber-pipelines-", 16) != 0) {
            continue;
        }
        count++;
        size_t len = strlen(ent->d_name);
        bool is_glass = len > 6 && strcmp(ent->d_name + len - 6, "-glass") == 0;
        if (is_glass && glass_out != NULL && glass_size > 0) {
            snprintf(glass_out, glass_size, "%s/%s", dir, ent->d_name);
        } else if (!is_glass && base_out != NULL && base_size > 0) {
            snprintf(base_out, base_size, "%s/%s", dir, ent->d_name);
        }
    }
    closedir(d);
    return count;
}

static void test_pipeline_cache_reload_and_preserve(const char *cache_dir) {
    /* Second open in the same cache dir must load the written cache (if driver gave >= 32 bytes). */
    char cache_file[512] = "";
    char glass_file[512] = "";
    int found = find_pipeline_cache_files(cache_dir, cache_file, sizeof cache_file, glass_file, sizeof glass_file);
    assert(found <= 1 && glass_file[0] == '\0');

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
        assert(find_pipeline_cache_files(cache_dir, NULL, 0, glass_file, sizeof glass_file) == 1 &&
               glass_file[0] == '\0');
    }
}

static bool stat_unchanged(const struct stat *a, const struct stat *b) {
    return a->st_ino == b->st_ino && a->st_size == b->st_size && a->st_mtim.tv_sec == b->st_mtim.tv_sec &&
           a->st_mtim.tv_nsec == b->st_mtim.tv_nsec;
}

static void test_pipeline_cache_two_tier(const char *settle_dir, const char *single_dir,
                                         const umber_vulkan_options *in) {
    char why[512] = "";
    char base_file[512] = "", glass_file[528] = "";
    umber_vulkan_options opts = *in;
    opts.pipeline_cache_dir = settle_dir;

    umber_backend *b1 = umber_vulkan_open(&opts, why, sizeof why);
    assert(b1 != NULL && strstr(umber_vulkan_describe(b1), "pipeline_cache=absent") != NULL);
    umber *g1 = umber_open(b1, NULL, 0, why, sizeof why);
    umber_target *t1 = umber_offscreen_target(b1, 64, 64, why, sizeof why);
    assert(g1 != NULL && t1 != NULL);

    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 64, .h = 64, .colour = RGBA(40, 80, 120, 255)},
        {.kind = UMBER_PUNCH, .element = 2, .x = 44, .y = 44, .w = 12, .h = 12},
        {.kind = UMBER_BORDER,
         .element = 3,
         .x = 2,
         .y = 2,
         .w = 20,
         .h = 20,
         .colour = RGBA(255, 255, 255, 255),
         .colour2 = RGBA(80, 120, 200, 255),
         .p = {2.0f, 45.0f, (float)UMBER_BORDER_GRADIENT, 0.0f}},
        {.kind = UMBER_LENS, .element = 4, .x = 8, .y = 8, .w = 32, .h = 32, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame punch_fr = {.commands = cmds, .count = 3};
    umber_frame glass_fr = {.commands = cmds, .count = 4, .lenses = &lens, .lens_count = 1};

    /* Frame 1 shapes-only publishes only the base cache before teardown. */
    assert(umber_draw(g1, t1, &shapes_fr, NULL));
    assert(find_pipeline_cache_files(settle_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(base_file[0] != '\0' && glass_file[0] == '\0');
    struct stat st_base = {0};
    assert(stat(base_file, &st_base) == 0 && st_base.st_size > 0);

    /* Clean shapes frames, punch, and lit border without glass never consume -glass. */
    for (int i = 0; i < 3; i++) {
        assert(umber_draw(g1, t1, &shapes_fr, NULL));
    }
    assert(umber_draw(g1, t1, &punch_fr, NULL));
    assert(umber_finish(g1, NULL));
    struct stat st_now = {0};
    assert(find_pipeline_cache_files(settle_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(base_file[0] != '\0' && glass_file[0] == '\0');
    assert(stat(base_file, &st_now) == 0 && stat_unchanged(&st_base, &st_now));

    /* Introducing glass compiles lens pipelines and publishes -glass once. */
    assert(umber_draw(g1, t1, &glass_fr, NULL));
    assert(find_pipeline_cache_files(settle_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(base_file[0] != '\0' && glass_file[0] != '\0');
    struct stat st_glass = {0};
    assert(stat(glass_file, &st_glass) == 0 && st_glass.st_size > 0);
    assert(stat(base_file, &st_now) == 0 && stat_unchanged(&st_base, &st_now));

    /* Subsequent frames keep both files immutable. */
    assert(umber_draw(g1, t1, &glass_fr, NULL));
    assert(umber_finish(g1, NULL));
    assert(find_pipeline_cache_files(settle_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(stat(base_file, &st_now) == 0 && stat_unchanged(&st_base, &st_now));
    assert(stat(glass_file, &st_now) == 0 && stat_unchanged(&st_glass, &st_now));

    /* A warm backend opened while b1 is alive loads -glass and draws shapes + punch + glass cleanly. */
    umber_backend *b2 = umber_vulkan_open(&opts, why, sizeof why);
    assert(b2 != NULL && strstr(umber_vulkan_describe(b2), "pipeline_cache=loaded") != NULL);
    umber *g2 = umber_open(b2, NULL, 0, why, sizeof why);
    umber_target *t2 = umber_offscreen_target(b2, 64, 64, why, sizeof why);
    assert(g2 != NULL && t2 != NULL);
    assert(umber_draw(g2, t2, &glass_fr, NULL) && umber_finish(g2, NULL));
    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b2, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_target_close(t2);
    umber_close(g2);
    umber_backend_close(b2);

    umber_target_close(t1);
    umber_close(g1);
    umber_vulkan_validation(b1, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_backend_close(b1);
    assert(find_pipeline_cache_files(settle_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(stat(base_file, &st_now) == 0 && stat_unchanged(&st_base, &st_now));
    assert(stat(glass_file, &st_now) == 0 && stat_unchanged(&st_glass, &st_now));

    /* When Frame 1 already includes glass, only the single base file is written across cold and warm runs. */
    opts.pipeline_cache_dir = single_dir;
    umber_backend *bs = umber_vulkan_open(&opts, why, sizeof why);
    assert(bs != NULL && strstr(umber_vulkan_describe(bs), "pipeline_cache=absent") != NULL);
    umber *gs = umber_open(bs, NULL, 0, why, sizeof why);
    umber_target *ts = umber_offscreen_target(bs, 64, 64, why, sizeof why);
    assert(gs != NULL && ts != NULL);
    assert(umber_draw(gs, ts, &glass_fr, NULL) && umber_draw(gs, ts, &glass_fr, NULL) && umber_finish(gs, NULL));
    assert(find_pipeline_cache_files(single_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(base_file[0] != '\0' && glass_file[0] == '\0');
    assert(stat(base_file, &st_base) == 0 && st_base.st_size > 0);
    umber_target_close(ts);
    umber_close(gs);
    umber_backend_close(bs);

    bs = umber_vulkan_open(&opts, why, sizeof why);
    assert(bs != NULL && strstr(umber_vulkan_describe(bs), "pipeline_cache=loaded") != NULL);
    gs = umber_open(bs, NULL, 0, why, sizeof why);
    ts = umber_offscreen_target(bs, 64, 64, why, sizeof why);
    assert(gs != NULL && ts != NULL);
    assert(umber_draw(gs, ts, &glass_fr, NULL) && umber_finish(gs, NULL));
    umber_target_close(ts);
    umber_close(gs);
    umber_backend_close(bs);
    assert(find_pipeline_cache_files(single_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(stat(base_file, &st_now) == 0 && stat_unchanged(&st_base, &st_now));
}

static void test_pipeline_cache_races_and_special(const char *race_a_dir, const char *race_b_dir,
                                                  const char *special_dir, const umber_vulkan_options *in) {
    char why[512] = "";
    char base_file[512] = "", glass_file[528] = "";
    umber_vulkan_options opts = *in;
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 64, .h = 64, .colour = RGBA(40, 80, 120, 255)},
        {.kind = UMBER_PUNCH, .element = 2, .x = 44, .y = 44, .w = 12, .h = 12},
        {.kind = UMBER_LENS, .element = 3, .x = 8, .y = 8, .w = 32, .h = 32, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame punch_fr = {.commands = cmds, .count = 2};
    umber_frame glass_fr = {.commands = cmds, .count = 3, .lenses = &lens, .lens_count = 1};

    /* Race (a): winner writes shapes+glass to base; loser sees base covers glass and never writes -glass. */
    opts.pipeline_cache_dir = race_a_dir;
    umber_backend *a = umber_vulkan_open(&opts, why, sizeof why);
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    umber *ga = umber_open(a, NULL, 0, why, sizeof why), *gb = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *ta = umber_offscreen_target(a, 64, 64, why, sizeof why);
    umber_target *tb = umber_offscreen_target(b, 64, 64, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);
    assert(umber_draw(ga, ta, &glass_fr, NULL) && umber_finish(ga, NULL));
    assert(find_pipeline_cache_files(race_a_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    struct stat st_base = {0}, st_now = {0};
    assert(stat(base_file, &st_base) == 0);
    assert(umber_draw(gb, tb, &shapes_fr, NULL) && umber_draw(gb, tb, &punch_fr, NULL) &&
           umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);
    assert(find_pipeline_cache_files(race_a_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(glass_file[0] == '\0' && stat(base_file, &st_now) == 0 && stat_unchanged(&st_base, &st_now));

    /* Race (b): winner writes shapes-only to base; loser with glass sees base lacks glass and publishes -glass. */
    opts.pipeline_cache_dir = race_b_dir;
    a = umber_vulkan_open(&opts, why, sizeof why);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL && b != NULL);
    ga = umber_open(a, NULL, 0, why, sizeof why);
    gb = umber_open(b, NULL, 0, why, sizeof why);
    ta = umber_offscreen_target(a, 64, 64, why, sizeof why);
    tb = umber_offscreen_target(b, 64, 64, why, sizeof why);
    assert(ga != NULL && gb != NULL && ta != NULL && tb != NULL);
    assert(umber_draw(ga, ta, &shapes_fr, NULL) && umber_finish(ga, NULL));
    assert(find_pipeline_cache_files(race_b_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(stat(base_file, &st_base) == 0);
    assert(umber_draw(gb, tb, &glass_fr, NULL) && umber_finish(gb, NULL));
    umber_target_close(tb);
    umber_close(gb);
    umber_backend_close(b);
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);
    assert(find_pipeline_cache_files(race_b_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(glass_file[0] != '\0' && stat(base_file, &st_now) == 0 && stat_unchanged(&st_base, &st_now));

    /* A dangling symlink or FIFO at -glass must be refused as foreign without blocking or falling back. */
    opts.pipeline_cache_dir = special_dir;
    a = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL);
    ga = umber_open(a, NULL, 0, why, sizeof why);
    ta = umber_offscreen_target(a, 64, 64, why, sizeof why);
    assert(ga != NULL && ta != NULL && umber_draw(ga, ta, &shapes_fr, NULL) && umber_finish(ga, NULL));
    umber_target_close(ta);
    umber_close(ga);
    umber_backend_close(a);
    assert(find_pipeline_cache_files(special_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    snprintf(glass_file, sizeof glass_file, "%s-glass", base_file);
    assert(symlink("/nonexistent-umber-cache-target", glass_file) == 0);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=foreign") != NULL);
    umber_backend_close(b);
    struct stat lst = {0};
    assert(lstat(glass_file, &lst) == 0 && S_ISLNK(lst.st_mode));
    assert(unlink(glass_file) == 0);
    assert(mkfifo(glass_file, 0600) == 0);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=foreign") != NULL);
    umber_backend_close(b);
    assert(lstat(glass_file, &lst) == 0 && S_ISFIFO(lst.st_mode));
}

static void test_pipeline_cache_upgrade_and_recovery(const char *upgrade_dir, const char *recover_dir,
                                                     const umber_vulkan_options *in) {
    char why[512] = "";
    char base_file[512] = "", glass_file[528] = "";
    umber_vulkan_options opts = *in;
    umber_lens lens = {.opacity = 1.0f, .band = 6.0f, .deviation = 3.0f, .reach = 4.0f, .backdrop = 1};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 64, .h = 64, .colour = RGBA(40, 80, 120, 255)},
        {.kind = UMBER_PUNCH, .element = 2, .x = 44, .y = 44, .w = 12, .h = 12},
        {.kind = UMBER_LENS, .element = 3, .x = 8, .y = 8, .w = 32, .h = 32, .ref = 0},
    };
    umber_frame shapes_fr = {.commands = cmds, .count = 1};
    umber_frame punch_fr = {.commands = cmds, .count = 2};
    umber_frame glass_fr = {.commands = cmds, .count = 3, .lenses = &lens, .lens_count = 1};

    /* Warm shapes-only base ignores punch and upgrades once to -glass when glass compiles. */
    opts.pipeline_cache_dir = upgrade_dir;
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 64, 64, why, sizeof why);
    assert(g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL) && umber_finish(g, NULL));
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(find_pipeline_cache_files(upgrade_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    struct stat st_base = {0}, st_now = {0};
    assert(stat(base_file, &st_base) == 0);

    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 64, 64, why, sizeof why);
    assert(g != NULL && t != NULL && umber_draw(g, t, &shapes_fr, NULL) && umber_draw(g, t, &punch_fr, NULL) &&
           umber_finish(g, NULL));
    assert(find_pipeline_cache_files(upgrade_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(glass_file[0] == '\0');
    assert(umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    assert(find_pipeline_cache_files(upgrade_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    assert(base_file[0] != '\0' && glass_file[0] != '\0');
    assert(stat(base_file, &st_now) == 0 && stat_unchanged(&st_base, &st_now));
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* A foreign -glass file must be refused without falling back to base or replacing -glass. */
    const char *foreign = "not-an-umber-glass-cache";
    FILE *f = fopen(glass_file, "wb");
    assert(f != NULL && fwrite(foreign, 1, strlen(foreign), f) == strlen(foreign));
    fclose(f);
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=foreign") != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 64, 64, why, sizeof why);
    assert(g != NULL && t != NULL && umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    char check[64] = "";
    f = fopen(glass_file, "rb");
    assert(f != NULL);
    size_t got = fread(check, 1, sizeof check - 1, f);
    fclose(f);
    assert(got == strlen(foreign) && strcmp(check, foreign) == 0);
    assert(stat(base_file, &st_now) == 0 && stat_unchanged(&st_base, &st_now));

    /* Same-device recovery reloads the cache just published by this backend. */
    opts.pipeline_cache_dir = recover_dir;
    b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "pipeline_cache=absent") != NULL);
    g = umber_open(b, NULL, 0, why, sizeof why);
    t = umber_offscreen_target(b, 64, 64, why, sizeof why);
    assert(g != NULL && t != NULL);
    uint8_t rgba[64 * 64 * 4];
    umber_target_capture(t);
    assert(umber_draw(g, t, &shapes_fr, NULL) && umber_target_read(t, rgba, sizeof rgba));
    assert(find_pipeline_cache_files(recover_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    umber_target_capture(t);
    assert(umber_draw(g, t, &shapes_fr, NULL));
    lose_capture_device = true;
    assert(umber_target_read(t, rgba, sizeof rgba) && !lose_capture_device);
    assert(strstr(umber_vulkan_describe(b), "pipeline_cache=loaded") != NULL);
    assert(umber_draw(g, t, &glass_fr, NULL) && umber_finish(g, NULL));
    assert(find_pipeline_cache_files(recover_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 2);
    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_pipeline_cache_settle_flush(const char *cache_dir, const char *tag) {
    char settle_dir[512], single_dir[512], upgrade_dir[512], recover_dir[512];
    char race_a_dir[512], race_b_dir[512], special_dir[512];
    char close_dir[512], ro_dir[512], missing_dir[512], base_file[512], glass_file[512];
    snprintf(settle_dir, sizeof settle_dir, "%s/settle-%s", cache_dir, tag);
    snprintf(single_dir, sizeof single_dir, "%s/single-%s", cache_dir, tag);
    snprintf(upgrade_dir, sizeof upgrade_dir, "%s/upgrade-%s", cache_dir, tag);
    snprintf(recover_dir, sizeof recover_dir, "%s/recover-%s", cache_dir, tag);
    snprintf(race_a_dir, sizeof race_a_dir, "%s/race-a-%s", cache_dir, tag);
    snprintf(race_b_dir, sizeof race_b_dir, "%s/race-b-%s", cache_dir, tag);
    snprintf(special_dir, sizeof special_dir, "%s/special-%s", cache_dir, tag);
    snprintf(close_dir, sizeof close_dir, "%s/close-only-%s", cache_dir, tag);
    snprintf(ro_dir, sizeof ro_dir, "%s/readonly-%s", cache_dir, tag);
    snprintf(missing_dir, sizeof missing_dir, "%s/missing-%s/child", cache_dir, tag);
    assert(mkdir(settle_dir, 0700) == 0);
    assert(mkdir(single_dir, 0700) == 0);
    assert(mkdir(upgrade_dir, 0700) == 0);
    assert(mkdir(recover_dir, 0700) == 0);
    assert(mkdir(race_a_dir, 0700) == 0);
    assert(mkdir(race_b_dir, 0700) == 0);
    assert(mkdir(special_dir, 0700) == 0);
    assert(mkdir(close_dir, 0700) == 0);
    assert(mkdir(ro_dir, 0700) == 0);

    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .cpu = test_profile == NATIVE,
        .cpu_lenses = true,
        .get_instance_proc_addr = test_vk_proc,
        .validation = true,
    };
    test_pipeline_cache_two_tier(settle_dir, single_dir, &opts);
    test_pipeline_cache_upgrade_and_recovery(upgrade_dir, recover_dir, &opts);
    test_pipeline_cache_races_and_special(race_a_dir, race_b_dir, special_dir, &opts);

    /* Graceful teardown still flushes the base cache when no frames were drawn. */
    opts.pipeline_cache_dir = close_dir;
    umber_backend *b3 = umber_vulkan_open(&opts, why, sizeof why);
    assert(b3 != NULL && strstr(umber_vulkan_describe(b3), "pipeline_cache=absent") != NULL);
    umber_backend_close(b3);
    assert(find_pipeline_cache_files(close_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 1);
    assert(base_file[0] != '\0' && glass_file[0] == '\0');
    umber_backend *b4 = umber_vulkan_open(&opts, why, sizeof why);
    assert(b4 != NULL && strstr(umber_vulkan_describe(b4), "pipeline_cache=loaded") != NULL);
    umber_backend_close(b4);

    /* Unwritable and missing cache directories must neither crash, leak, nor fail drawing. */
    assert(chmod(ro_dir, 0500) == 0);
    umber_command fill = {.kind = UMBER_FILL, .element = 1, .w = 32, .h = 32, .colour = RGBA(40, 80, 120, 255)};
    umber_frame fr = {.commands = &fill, .count = 1};
    const char *bad_dirs[2] = {missing_dir, ro_dir};
    for (int i = 0; i < 2; i++) {
        opts.pipeline_cache_dir = bad_dirs[i];
        umber_backend *bb = umber_vulkan_open(&opts, why, sizeof why);
        assert(bb != NULL);
        umber *gb = umber_open(bb, NULL, 0, why, sizeof why);
        umber_target *tb = umber_offscreen_target(bb, 32, 32, why, sizeof why);
        assert(gb != NULL && tb != NULL);
        assert(umber_draw(gb, tb, &fr, NULL));
        assert(umber_draw(gb, tb, &fr, NULL));
        assert(umber_finish(gb, NULL));
        umber_target_close(tb);
        umber_close(gb);
        uint32_t errs = 0, warns = 0;
        umber_vulkan_validation(bb, &errs, &warns);
        assert(errs == 0 && warns == 0);
        umber_backend_close(bb);
    }
    if (geteuid() != 0) {
        assert(find_pipeline_cache_files(ro_dir, base_file, sizeof base_file, glass_file, sizeof glass_file) == 0);
    }
    assert(chmod(ro_dir, 0700) == 0);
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
    umber_command c = {.kind = UMBER_TEXT,
                       .x = 4,
                       .w = 60,
                       .h = 48,
                       .colour = RGBA(255, 255, 255, 128),
                       .p = {24, 400},
                       .length = sizeof text - 1,
                       .text = text};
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

    umber_instance glyph = {.quad = {0.75f, 0.75f, 6.75f, 6.75f},
                            .clip = {0, 0, IMAGE, IMAGE},
                            .c0 = {1, 1, 1, 1},
                            .meta = {UMBER_I_GLYPH, UMBER_ATLAS}};
    umber_op op = {.kind = UMBER_OP_DRAW, .pipe = UMBER_PIPE_TEXTURED, .count = 1};
    umber_plan plan = {.instances = &glyph,
                       .instance_count = 1,
                       .ops = &op,
                       .op_count = 1,
                       .atlas = atlas,
                       .no_lenses = b->no_lenses,
                       .split_pipelines = b->split_pipelines};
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
            float uv[4] = {(float)x / SIDE, (float)y / SIDE, (float)(x + side) / SIDE, (float)(y + side) / SIDE};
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
            {.kind = UMBER_FILL,
             .x = 12,
             .y = 10,
             .w = 80,
             .h = 60,
             .radii = {8, 8, 8, 8},
             .colour = RGBA(40, 120, 200, 220)},
            {.kind = UMBER_TEXT,
             .x = 14,
             .y = 14,
             .w = 100,
             .h = 50,
             .colour = RGBA(255, 240, 220, 255),
             .p = {sizes[s], 400.0f, 0.0f},
             .ref = 0,
             .length = (uint32_t)strlen(word),
             .text = word},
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
    umber_op draw_op = {.kind = UMBER_OP_DRAW, .pipe = UMBER_PIPE_TEXTURED, .count = 1};
    umber_plan plan = {
        .frame = 100,
        .no_lenses = b->no_lenses,
        .split_pipelines = b->split_pipelines,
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
        {.deviation = 8.0f,
         .reach = 4.0f,
         .band = 8.0f,
         .scatter = 1.0f,
         .vivid = 0.1f,
         .opacity = 1.0f,
         .tint = {1.0f, 1.0f, 1.0f, 0.2f},
         .backdrop = 1,
         .fallbacks = 1},
        {.deviation = 8.0f,
         .reach = 0.0f,
         .band = 0.0f,
         .scatter = 0.0f,
         .vivid = 0.0f,
         .opacity = 1.0f,
         .tint = {0.2f, 0.6f, 1.0f, 0.25f},
         .backdrop = 1,
         .fallbacks = 1},
    };
    umber_command coal_cmds[] = {
        {.kind = UMBER_GRADIENT,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = (float)W,
         .h = (float)H,
         .colour = RGBA(220, 40, 40, 255),
         .colour2 = RGBA(40, 120, 240, 255),
         .p = {0.0f}},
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

    /* Separate the two backdrop takes with a transparent no-op fill inside lens 1 to produce a non-coalesced reference. */
    umber_lens ref_lenses[] = {coal_lenses[0], coal_lenses[1]};
    ref_lenses[0].backdrop = 1;
    ref_lenses[1].backdrop = 2;
    umber_command ref_cmds[] = {
        coal_cmds[0], {.kind = UMBER_FILL, .element = 2, .x = 60, .y = 48, .w = 1, .h = 1, .colour = RGBA(0, 0, 0, 0)},
        coal_cmds[1], coal_cmds[2],
        coal_cmds[3], coal_cmds[4],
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

    /* Non-overlapping command between two lenses automatically coalesces into a single pass break. */
    umber_lens auto_lenses[2] = {
        {.deviation = 4.0f, .opacity = 1.0f, .tint = {1, 1, 1, 0.2f}, .backdrop = 1},
        {.deviation = 4.0f, .opacity = 1.0f, .tint = {1, 1, 1, 0.2f}, .backdrop = 3},
    };
    umber_command auto_cmds[4] = {
        {.kind = UMBER_FILL,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = (float)W,
         .h = (float)H,
         .colour = RGBA(40, 80, 120, 255)},
        {.kind = UMBER_LENS, .element = 10, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
        {.kind = UMBER_FILL, .element = 11, .x = 4, .y = 4, .w = 10, .h = 10, .colour = RGBA(220, 220, 40, 255)},
        {.kind = UMBER_LENS, .element = 20, .x = 96, .y = 68, .w = 28, .h = 24, .ref = 1},
    };
    umber_frame auto_fr = {.commands = auto_cmds, .count = 4, .lenses = auto_lenses, .lens_count = 2};
    umber_target_capture(t);
    assert(umber_draw(g, t, &auto_fr, rec) && umber_finish(g, rec));
    assert(rec->lenses == 2 && rec->pass_breaks == 1);
    assert(umber_target_read(t, coal_rgba, bytes));
    auto_lenses[1].backdrop = 1;
    umber_target_capture(t);
    assert(umber_draw(g, t, &auto_fr, rec) && umber_finish(g, rec) && umber_target_read(t, ref_rgba, bytes));
    assert(memcmp(coal_rgba, ref_rgba, bytes) == 0);

    /* Interleaved non-overlapping cards batch pipelines cleanly on Vulkan 1.1 with bit-exact parity. */
    uint8_t card_tex[4 * 4 * 4];
    for (int p = 0; p < 16; p++) {
        card_tex[4 * p + 0] = 60;
        card_tex[4 * p + 1] = 140;
        card_tex[4 * p + 2] = 220;
        card_tex[4 * p + 3] = 255;
    }
    assert(umber_image(g, 1, 4, 4, card_tex));
    umber_command cards[24];
    for (int c = 0; c < 6; c++) {
        float x = 4.0f + (float)(c % 3) * 40.0f;
        float y = 4.0f + (float)(c / 3) * 44.0f;
        cards[4 * c + 0] = (umber_command){
            .kind = UMBER_SHADOW, .x = x, .y = y + 2, .w = 24, .h = 24, .p = {4.0f}, .colour = RGBA(0, 0, 0, 80)};
        cards[4 * c + 1] =
            (umber_command){.kind = UMBER_FILL, .x = x, .y = y, .w = 24, .h = 24, .colour = RGBA(30, 40, 50, 180)};
        cards[4 * c + 2] = (umber_command){
            .kind = UMBER_IMAGE, .x = x + 4, .y = y + 4, .w = 16, .h = 16, .colour = UINT32_MAX, .ref = 1};
        cards[4 * c + 3] = (umber_command){
            .kind = UMBER_BORDER, .x = x, .y = y, .w = 24, .h = 24, .p = {2.0f}, .colour = RGBA(240, 240, 240, 255)};
    }
    umber_frame cards_fr = {.commands = cards, .count = 24, .clear = RGBA(20, 24, 30, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &cards_fr, rec) && umber_finish(g, rec));
    assert(rec->draws <= 6 && rec->pipeline_binds <= 6);
    assert(umber_target_read(t, coal_rgba, bytes));
    assert(px(coal_rgba, W, 16, 16)[0] == 60 && px(coal_rgba, W, 16, 16)[1] == 140);
    assert(px(coal_rgba, W, 5, 5)[0] == 240 && px(coal_rgba, W, 5, 5)[1] == 240);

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

static void test_clear_folding_and_border_polish(void) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    const int W = 128, H = 96;
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    size_t bytes = (size_t)W * H * 4;
    uint8_t *buf = calloc(bytes, 1);
    uint8_t *ref = calloc(bytes, 1);
    assert(g != NULL && t != NULL && rec != NULL && buf != NULL && ref != NULL);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_KINDS);

    /* Opaque full-viewport UMBER_FILL folds into clear and matches drawn readback byte-for-byte. */
    umber_command fold_cmd = {.kind = UMBER_FILL,
                              .element = 7,
                              .x = 0,
                              .y = 0,
                              .w = (float)W,
                              .h = (float)H,
                              .colour = RGBA(44, 88, 132, 255)};
    umber_frame fold_fr = {.commands = &fold_cmd, .count = 1, .clear = RGBA(1, 2, 3, 255)};
    umber_command drawn_pair[2] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 1, .h = 1, .colour = RGBA(0, 0, 0, 0)},
        fold_cmd,
    };
    umber_frame drawn_fr = {.commands = drawn_pair, .count = 2, .clear = RGBA(1, 2, 3, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &drawn_fr, NULL) && umber_target_read(t, ref, bytes));
    umber_target_capture(t);
    assert(umber_draw(g, t, &fold_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->instances == 0 && rec->kind_instances[UMBER_STAT_FILL] == 0);
    assert(rec->element_count == 1 && rec->elements[0].element == 7 && rec->elements[0].commands == 1 &&
           rec->elements[0].instances == 0);
    const uint8_t want_fold[4] = {44, 88, 132, 255};
    assert(memcmp(px(buf, W, 0, 0), want_fold, 4) == 0 && memcmp(px(buf, W, 64, 48), want_fold, 4) == 0);
    assert(memcmp(buf, ref, bytes) == 0);

    /* Extreme finite coordinates and negative radii lose float32 shader precision and must never fold. */
    umber_command extreme_fills[2] = {
        {.kind = UMBER_FILL, .x = -1e9f, .y = -1e9f, .w = 2e9f, .h = 2e9f, .colour = RGBA(255, 0, 0, 255)},
        {.kind = UMBER_FILL,
         .x = 0,
         .y = 0,
         .w = (float)W,
         .h = (float)H,
         .radii = {-16777216.0f, -16777216.0f, -16777216.0f, -16777216.0f},
         .colour = RGBA(255, 0, 0, 255)},
    };
    const uint8_t want_blue[4] = {0, 0, 255, 255};
    for (int k = 0; k < 2; k++) {
        umber_frame ef = {.commands = &extreme_fills[k], .count = 1, .clear = RGBA(0, 0, 255, 255)};
        umber_command ref_pair[2] = {drawn_pair[0], extreme_fills[k]};
        umber_frame erf = {.commands = ref_pair, .count = 2, .clear = RGBA(0, 0, 255, 255)};
        umber_target_capture(t);
        assert(umber_draw(g, t, &erf, NULL) && umber_target_read(t, ref, bytes));
        umber_target_capture(t);
        assert(umber_draw(g, t, &ef, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
        assert(rec->instances == 1 && rec->kind_instances[UMBER_STAT_FILL] == 1);
        assert(memcmp(buf, ref, bytes) == 0);
        if (k == 0) {
            assert(memcmp(px(buf, W, 64, 48), want_blue, 4) == 0);
        } else {
            assert(memcmp(px(buf, W, 0, 0), (uint8_t[]){255, 0, 0, 255}, 4) != 0);
        }
    }

    /* Translucent, rounded, or partially clipped full-viewport fills do not fold. */
    const int32_t partial_clip[4] = {4, 0, W - 4, H};
    umber_command nonfold[3] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = (float)W, .h = (float)H, .colour = RGBA(44, 88, 132, 200)},
        {.kind = UMBER_FILL,
         .x = 0,
         .y = 0,
         .w = (float)W,
         .h = (float)H,
         .radii = {4, 0, 0, 0},
         .colour = RGBA(44, 88, 132, 255)},
        {.kind = UMBER_FILL, .clip = 1, .x = 0, .y = 0, .w = (float)W, .h = (float)H, .colour = RGBA(44, 88, 132, 255)},
    };
    for (int k = 0; k < 3; k++) {
        umber_frame nf = {.commands = &nonfold[k], .count = 1, .clips = partial_clip, .clip_count = 1};
        assert(umber_draw(g, t, &nf, rec) && umber_finish(g, rec));
        assert(rec->instances == 1 && rec->kind_instances[UMBER_STAT_FILL] == 1);
    }

    /* NaN geometry or corner radii must never fold into clear on fixed targets. */
    umber_command nan_fills[3] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = NAN, .h = (float)H, .colour = RGBA(255, 0, 0, 255)},
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = (float)W, .h = NAN, .colour = RGBA(255, 0, 0, 255)},
        {.kind = UMBER_FILL,
         .x = 0,
         .y = 0,
         .w = (float)W,
         .h = (float)H,
         .radii = {NAN, 0, 0, 0},
         .colour = RGBA(255, 0, 0, 255)},
    };
    for (int k = 0; k < 3; k++) {
        umber_frame nf = {.commands = &nan_fills[k], .count = 1, .clear = RGBA(0, 0, 255, 255)};
        umber_target_capture(t);
        assert(umber_draw(g, t, &nf, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
        assert(rec->instances == (k == 2 ? 1u : 0u));
        if (k < 2) {
            assert(memcmp(px(buf, W, 64, 48), want_blue, 4) == 0);
        }
    }

    /* Flat UMBER_BORDER (p[2]==0) stays byte-identical even with unused colour2/p[1]/p[3] set. */
    umber_command b_flat_a = {.kind = UMBER_BORDER,
                              .x = 16,
                              .y = 16,
                              .w = 64,
                              .h = 64,
                              .radii = {12, 12, 12, 12},
                              .colour = RGBA(20, 40, 200, 255),
                              .p = {4.0f, 0.0f, 0.0f, 0.0f}};
    umber_command b_flat_b = b_flat_a;
    b_flat_b.colour2 = RGBA(255, 255, 255, 255);
    b_flat_b.p[1] = 90.0f;
    b_flat_b.p[3] = 0.8f;
    umber_frame fa = {.commands = &b_flat_a, .count = 1, .clear = RGBA(0, 0, 0, 255)};
    umber_frame fb = {.commands = &b_flat_b, .count = 1, .clear = RGBA(0, 0, 0, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fa, NULL) && umber_target_read(t, ref, bytes));
    umber_target_capture(t);
    assert(umber_draw(g, t, &fb, NULL) && umber_target_read(t, buf, bytes));
    assert(memcmp(buf, ref, bytes) == 0);

    /* Mode 1 (UMBER_BORDER_GRADIENT) blends c0 -> c1 along angle p[1]. */
    umber_command b_grad = {.kind = UMBER_BORDER,
                            .x = 16,
                            .y = 16,
                            .w = 64,
                            .h = 64,
                            .colour = RGBA(255, 255, 255, 255),
                            .colour2 = RGBA(10, 10, 10, 255),
                            .p = {4.0f, 90.0f, (float)UMBER_BORDER_GRADIENT, 0.0f}};
    umber_frame fg = {.commands = &b_grad, .count = 1, .clear = RGBA(0, 0, 0, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fg, NULL) && umber_target_read(t, buf, bytes));
    assert(px(buf, W, 48, 18)[0] > 210 && px(buf, W, 48, 78)[0] < 45);

    /* Mode 2 (UMBER_BORDER_SPECULAR) produces bright top-left/right, dim waist, and tail-blended opposite end. */
    umber_command b_spec = {.kind = UMBER_BORDER,
                            .x = 20,
                            .y = 24,
                            .w = 88,
                            .h = 44,
                            .radii = {22, 22, 22, 22},
                            .colour = RGBA(255, 255, 255, 255),
                            .colour2 = RGBA(24, 24, 24, 255),
                            .p = {4.0f, 150.0f, (float)UMBER_BORDER_SPECULAR, 0.55f}};
    umber_frame fs = {.commands = &b_spec, .count = 1, .clear = RGBA(0, 0, 0, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fs, NULL) && umber_target_read(t, buf, bytes));
    assert(px(buf, W, 103, 35)[0] > 180);
    assert(px(buf, W, 64, 26)[0] < 60 && px(buf, W, 64, 66)[0] < 60);
    assert(px(buf, W, 25, 57)[0] > 100 && px(buf, W, 25, 57)[0] < 160);
    assert(px(buf, W, 103, 35)[0] > px(buf, W, 25, 57)[0] + 40);
    static uint8_t spec_reference[128 * 96 * 4];
    compare_reference(spec_reference, buf, bytes);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(buf);
    free(ref);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_lens_rim_curve_and_tight_load(void) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    const int W = 160, H = 100;
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    size_t bytes = (size_t)W * H * 4;
    uint8_t *flat_rim = calloc(bytes, 1);
    uint8_t *curved_rim = calloc(bytes, 1);
    uint8_t *tight_buf = calloc(bytes, 1);
    assert(g != NULL && t != NULL && flat_rim != NULL && curved_rim != NULL && tight_buf != NULL);

    /* High-contrast horizontal band along the top straight edge of a capsule lens exposes rim_curve taper. */
    umber_lens lens = {.deviation = 4.0f,
                       .reach = 10.0f,
                       .band = 12.0f,
                       .scatter = 0.0f,
                       .vivid = 0.0f,
                       .opacity = 1.0f,
                       .backdrop = 2,
                       .fallbacks = 1,
                       .rim_curve = 0.0f};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = (float)W, .h = 26, .colour = RGBA(240, 20, 20, 255)},
        {.kind = UMBER_FILL, .x = 0, .y = 26, .w = (float)W, .h = (float)(H - 26), .colour = RGBA(20, 40, 230, 255)},
        {.kind = UMBER_LENS, .x = 20, .y = 24, .w = 120, .h = 48, .radii = {24, 24, 24, 24}, .ref = 0},
        {.kind = UMBER_FILL, .x = 20, .y = 24, .w = 120, .h = 48, .colour = RGBA(255, 0, 255, 255)},
    };
    umber_frame fr = {.commands = cmds, .count = 4, .lenses = &lens, .lens_count = 1, .clear = RGBA(0, 0, 0, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, NULL) && umber_target_read(t, flat_rim, bytes));
    static uint8_t flat_ref[160 * 100 * 4];
    compare_reference(flat_ref, flat_rim, bytes);

    lens.rim_curve = 1.0f;
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, NULL) && umber_target_read(t, curved_rim, bytes));
    static uint8_t curved_ref[160 * 100 * 4];
    compare_reference(curved_ref, curved_rim, bytes);

    /* Along the straight top edge midpoint (x=80, y=28), rim_curve=1 bends less outward into the red band. */
    int flat_red = 0, curved_red = 0;
    for (int y = 26; y <= 31; y++) {
        flat_red += px(flat_rim, W, 80, y)[0];
        curved_red += px(curved_rim, W, 80, y)[0];
    }
    assert(curved_red < flat_red - 20);

    /* Tight LOAD renderArea preserves untouched pre-take pixels and renders small post-take draws accurately. */
    umber_command tight_cmds[] = {
        cmds[0],
        cmds[1],
        cmds[2],
        cmds[3],
        {.kind = UMBER_FILL, .x = 136, .y = 78, .w = 16, .h = 16, .colour = RGBA(255, 255, 255, 255)},
    };
    umber_frame tight_fr = {
        .commands = tight_cmds, .count = 5, .lenses = &lens, .lens_count = 1, .clear = RGBA(0, 0, 0, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &tight_fr, NULL) && umber_target_read(t, tight_buf, bytes));
    assert(memcmp(px(tight_buf, W, 5, 5), (uint8_t[]){240, 20, 20, 255}, 4) == 0);
    assert(memcmp(px(tight_buf, W, 10, 90), (uint8_t[]){20, 40, 230, 255}, 4) == 0);
    assert(memcmp(px(tight_buf, W, 144, 86), (uint8_t[]){255, 255, 255, 255}, 4) == 0);
    assert(memcmp(px(tight_buf, W, 80, 48), px(curved_rim, W, 80, 48), 4) == 0);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(flat_rim);
    free(curved_rim);
    free(tight_buf);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static uint64_t fnv1a64(const uint8_t *p, size_t n) {
    uint64_t h = UINT64_C(0xcbf29ce484222325);
    for (size_t i = 0; i < n; i++) {
        h = (h ^ p[i]) * UINT64_C(0x100000001b3);
    }
    return h;
}

static void test_lens_noise_exact_and_bindless_batch(void) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    const int W = 193, H = 127;
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    size_t bytes = (size_t)W * H * 4;
    uint8_t *noise = calloc(bytes, 1);
    uint8_t *buf = calloc(bytes, 1);
    assert(g != NULL && t != NULL && noise != NULL && buf != NULL);

    uint32_t rng = 0x12345678u;
    for (size_t i = 0; i < (size_t)W * H; i++) {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        noise[4 * i + 0] = (uint8_t)(rng & 0xffu);
        noise[4 * i + 1] = (uint8_t)((rng >> 8) & 0xffu);
        noise[4 * i + 2] = (uint8_t)((rng >> 16) & 0xffu);
        noise[4 * i + 3] = 255u;
    }
    assert(umber_image(g, 1, W, H, noise) == 1);

    const float devs[2] = {2.1f, 5.5f};
    const uint64_t dev_golden[2] = {UINT64_C(0xa2392a47634f651b), UINT64_C(0x04d5b74494456496)};
    static uint8_t refs[2][193 * 127 * 4];
    for (int d = 0; d < 2; d++) {
        umber_lens lens = {.deviation = devs[d],
                           .reach = 8.0f,
                           .band = 12.0f,
                           .scatter = 1.5f,
                           .vivid = 0.15f,
                           .opacity = 1.0f,
                           .tint = {1.0f, 1.0f, 1.0f, 0.2f},
                           .backdrop = 1,
                           .fallbacks = 1,
                           .rim_curve = 0.0f};
        umber_command cmds[] = {
            {.kind = UMBER_IMAGE, .x = 0, .y = 0, .w = (float)W, .h = (float)H, .colour = UINT32_MAX, .ref = 1},
            {.kind = UMBER_LENS, .x = 24, .y = 18, .w = 145, .h = 91, .radii = {20, 20, 20, 20}, .ref = 0},
            {.kind = UMBER_FILL, .x = 24, .y = 18, .w = 145, .h = 91, .colour = RGBA(255, 0, 255, 255)},
        };
        umber_frame fr = {.commands = cmds, .count = 3, .lenses = &lens, .lens_count = 1, .clear = RGBA(0, 0, 0, 255)};
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, NULL) && umber_target_read(t, buf, bytes));
        assert(fnv1a64(buf, bytes) == dev_golden[d]);
        compare_reference(refs[d], buf, bytes);
    }

    /* Fractional asymmetric lenses with rim_curve == 0 match the exact baseline rim-bend rounding order. */
    const float asym_reach[2] = {-12.38f, -17.73f};
    const float asym_band[2] = {59.125f, 31.625f};
    const uint64_t asym_golden[2] = {UINT64_C(0xe4db39bd9773b23a), UINT64_C(0xefaf19b9d58853f7)};
    static uint8_t asym_refs[2][193 * 127 * 4];
    for (int c = 0; c < 2; c++) {
        umber_lens asym = {.deviation = 0.5f,
                           .reach = asym_reach[c],
                           .band = asym_band[c],
                           .scatter = 0.0f,
                           .vivid = 0.0f,
                           .opacity = 1.0f,
                           .backdrop = 1,
                           .fallbacks = 1,
                           .rim_curve = 0.0f};
        umber_command acmds[] = {
            {.kind = UMBER_IMAGE, .x = 0, .y = 0, .w = (float)W, .h = (float)H, .colour = UINT32_MAX, .ref = 1},
            {.kind = UMBER_LENS,
             .x = 7.3f,
             .y = 5.7f,
             .w = 179.4f,
             .h = 115.6f,
             .radii = {17.3f, 29.7f, 11.1f, 37.9f},
             .ref = 0},
            {.kind = UMBER_FILL, .x = 7.3f, .y = 5.7f, .w = 179.4f, .h = 115.6f, .colour = RGBA(255, 0, 255, 255)},
        };
        umber_frame afr = {.commands = acmds, .count = 3, .lenses = &asym, .lens_count = 1};
        umber_target_capture(t);
        assert(umber_draw(g, t, &afr, NULL) && umber_target_read(t, buf, bytes));
        assert(fnv1a64(buf, bytes) == asym_golden[c]);
        compare_reference(asym_refs[c], buf, bytes);
    }

    /* Bindless plans alternating fills and arcs into a single draw op with no backend coalescing walk. */
    if (!b->split_pipelines) {
        enum { N = 4096 };
        umber_command *alt = calloc(N, sizeof *alt);
        umber_record *rec = calloc(1, sizeof *rec);
        assert(alt != NULL && rec != NULL);
        for (int i = 0; i < N; i++) {
            float x = (float)((i % 64) * 3);
            float y = (float)((i / 64) * 2);
            if ((i & 1) == 0) {
                alt[i] = (umber_command){
                    .kind = UMBER_FILL, .x = x, .y = y, .w = 2, .h = 2, .colour = RGBA(200, 80, 40, 255)};
            } else {
                alt[i] = (umber_command){.kind = UMBER_ARC,
                                         .x = x,
                                         .y = y,
                                         .w = 4,
                                         .h = 4,
                                         .p = {1.0f, 0.0f, 0.5f},
                                         .colour = RGBA(40, 200, 120, 255)};
            }
        }
        umber_frame afr = {.commands = alt, .count = N, .clear = RGBA(0, 0, 0, 255)};
        assert(umber_draw(g, t, &afr, rec) && umber_finish(g, rec));
        assert(rec->instances == N && rec->draws == 1 && rec->pipeline_binds == 1);
        umber_forget_record(g, rec);
        free(rec);
        free(alt);
    }

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(noise);
    free(buf);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_lens_capacity_and_budget(void) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 256, 256, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_recording(g, UMBER_RECORD_PASSES | UMBER_RECORD_LENSES);

    /* 64 small lenses all draw as glass (exercising bits 32..63 of taken); a 65th falls back. */
    umber_lens lenses[65];
    umber_command cmds[1 + 65 * 2];
    cmds[0] = (umber_command){.kind = UMBER_FILL, .element = 1, .w = 256, .h = 256, .colour = RGBA(40, 80, 140, 255)};
    for (uint32_t i = 0; i < 65; i++) {
        float x = (float)((i % 8) * 30 + 4);
        float y = (float)((i / 8) * 28 + 4);
        lenses[i] =
            (umber_lens){.deviation = 2.0f, .opacity = 1.0f, .tint = {1, 1, 1, 0.2f}, .backdrop = 1, .fallbacks = 1};
        cmds[1 + i * 2] =
            (umber_command){.kind = UMBER_LENS, .element = 10 + i, .x = x, .y = y, .w = 24, .h = 22, .ref = i};
        cmds[2 + i * 2] = (umber_command){
            .kind = UMBER_FILL, .element = 10 + i, .x = x, .y = y, .w = 24, .h = 22, .colour = RGBA(255, 0, 255, 255)};
    }
    umber_frame fr65 = {
        .commands = cmds, .count = 1 + 65 * 2, .lenses = lenses, .lens_count = 65, .clear = RGBA(10, 10, 10, 255)};
    assert(umber_draw(g, t, &fr65, rec) && umber_finish(g, rec));
    assert(rec->lenses == 64 && rec->lens_fallbacks == 1);
    assert(rec->lens_row_count == 65);
    for (uint32_t i = 0; i < 64; i++) {
        assert(rec->lens_rows[i].outcome == UMBER_LENS_GLASS);
    }
    assert(rec->lens_rows[64].outcome == UMBER_LENS_TOO_MANY);

    /* Past 64 MiB but under 128 MiB: 16 lenses of 600x600 at deviation=1 (~88 MiB total) draw as glass. */
    umber_lens mid_lenses[16];
    umber_command mid_cmds[1 + 16 * 2];
    mid_cmds[0] = cmds[0];
    for (uint32_t i = 0; i < 16; i++) {
        mid_lenses[i] =
            (umber_lens){.deviation = 1.0f, .opacity = 1.0f, .tint = {1, 1, 1, 0.2f}, .backdrop = 1, .fallbacks = 1};
        mid_cmds[1 + i * 2] =
            (umber_command){.kind = UMBER_LENS, .element = 200 + i, .x = 0, .y = 0, .w = 600, .h = 600, .ref = i};
        mid_cmds[2 + i * 2] = (umber_command){
            .kind = UMBER_FILL, .element = 200 + i, .x = 0, .y = 0, .w = 600, .h = 600, .colour = RGBA(0, 255, 0, 255)};
    }
    umber_frame mid_fr = {.commands = mid_cmds,
                          .count = 1 + 16 * 2,
                          .lenses = mid_lenses,
                          .lens_count = 16,
                          .clear = RGBA(10, 10, 10, 255)};
    assert(umber_draw(g, t, &mid_fr, rec) && umber_finish(g, rec));
    assert(rec->lenses == 16 && rec->lens_fallbacks == 0);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_lens_extent_limits(void) {
    char why[512] = "";
    const int W = 256, H = 256;
    size_t bytes = (size_t)W * H * 4;
    uint8_t *buf = calloc(bytes, 1);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(buf != NULL && rec != NULL);

    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_PASSES | UMBER_RECORD_LENSES);

    /* 1. Oversized wide lens (17000x350 -> padded 17012x362, ~94 MiB < 128 MiB but > 16384) falls back cleanly. */
    umber_lens wide_lens = {.deviation = 1.0f, .opacity = 1.0f, .tint = {1, 1, 1, 0.2f}, .backdrop = 1, .fallbacks = 1};
    umber_command wide_cmds[3] = {
        {.kind = UMBER_FILL,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = (float)W,
         .h = (float)H,
         .colour = RGBA(40, 80, 140, 255)},
        {.kind = UMBER_LENS, .element = 2, .x = 0, .y = 0, .w = 17000, .h = 350, .ref = 0},
        {.kind = UMBER_FILL, .element = 2, .x = 0, .y = 0, .w = 17000, .h = 350, .colour = RGBA(20, 220, 60, 255)},
    };
    umber_frame wide_fr = {
        .commands = wide_cmds, .count = 3, .lenses = &wide_lens, .lens_count = 1, .clear = RGBA(10, 10, 10, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &wide_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 0 && rec->lens_fallbacks == 1);
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET);
    assert(memcmp(px(buf, W, 128, 128), (uint8_t[]){20, 220, 60, 255}, 4) == 0);
    assert(umber_prepare(g, &wide_fr) == 1);

    /* 2. Oversized tall lens (350x17000 -> height > 16384) falls back cleanly. */
    umber_command tall_cmds[3] = {
        wide_cmds[0],
        {.kind = UMBER_LENS, .element = 3, .x = 0, .y = 0, .w = 350, .h = 17000, .ref = 0},
        {.kind = UMBER_FILL, .element = 3, .x = 0, .y = 0, .w = 350, .h = 17000, .colour = RGBA(230, 130, 20, 255)},
    };
    umber_frame tall_fr = {
        .commands = tall_cmds, .count = 3, .lenses = &wide_lens, .lens_count = 1, .clear = RGBA(10, 10, 10, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &tall_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 0 && rec->lens_fallbacks == 1);
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET);
    assert(memcmp(px(buf, W, 128, 128), (uint8_t[]){230, 130, 20, 255}, 4) == 0);

    /* 3. Padding overflow (16380 <= 16384 but padded 16392 > 16384) falls back without affecting a sibling lens. */
    umber_lens pair_lenses[2] = {wide_lens, wide_lens};
    umber_command pair_cmds[5] = {
        wide_cmds[0],
        {.kind = UMBER_LENS, .element = 4, .x = 0, .y = 0, .w = 16380, .h = 100, .ref = 0},
        {.kind = UMBER_FILL, .element = 4, .x = 0, .y = 0, .w = 16380, .h = 100, .colour = RGBA(210, 40, 50, 255)},
        {.kind = UMBER_LENS, .element = 5, .x = 160, .y = 160, .w = 64, .h = 64, .ref = 1},
        {.kind = UMBER_FILL, .element = 5, .x = 160, .y = 160, .w = 64, .h = 64, .colour = RGBA(255, 0, 255, 255)},
    };
    umber_frame pair_fr = {
        .commands = pair_cmds, .count = 5, .lenses = pair_lenses, .lens_count = 2, .clear = RGBA(10, 10, 10, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &pair_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 1 && rec->lens_fallbacks == 1);
    assert(rec->lens_row_count == 2 && rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET &&
           rec->lens_rows[1].outcome == UMBER_LENS_GLASS);
    assert(memcmp(px(buf, W, 20, 20), (uint8_t[]){210, 40, 50, 255}, 4) == 0);
    assert(px(buf, W, 192, 192)[2] > px(buf, W, 192, 192)[0]);

    /* 4. Offscreen target creation and resize reject out-of-range extents cleanly and keep the target usable. */
    why[0] = '\0';
    assert(umber_offscreen_target(b, 17000, 64, why, sizeof why) == NULL && why[0] != '\0');
    why[0] = '\0';
    assert(umber_offscreen_target(b, 64, 17000, why, sizeof why) == NULL && why[0] != '\0');
    assert(umber_target_resize(t, 17000, 64) == 0);
    assert(umber_target_resize(t, 64, 17000) == 0);
    int tw = 0, th = 0;
    umber_target_size(t, &tw, &th);
    assert(tw == W && th == H);
    assert(umber_draw(g, t, &wide_fr, rec) && umber_finish(g, rec));

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* 5. Tighter maxViewportDimensions and maxFramebufferWidth/Height (< maxImageDimension2D) are each enforced. */
    for (int cfg = 0; cfg < 2; cfg++) {
        test_max_viewport[0] = cfg == 0 ? 4096u : 16384u;
        test_max_viewport[1] = cfg == 0 ? 16384u : 4096u;
        test_max_framebuffer[0] = cfg == 0 ? 16384u : 4096u;
        test_max_framebuffer[1] = cfg == 0 ? 4096u : 16384u;
        umber_backend *lb = umber_vulkan_open(&opts, why, sizeof why);
        test_max_viewport[0] = test_max_viewport[1] = 0;
        test_max_framebuffer[0] = test_max_framebuffer[1] = 0;
        assert(lb != NULL && lb->max_render_width == 4096u && lb->max_render_height == 4096u);
        assert(umber_offscreen_target(lb, 5000, 64, why, sizeof why) == NULL);
        assert(umber_offscreen_target(lb, 64, 5000, why, sizeof why) == NULL);
        umber *lg = umber_open(lb, NULL, 0, why, sizeof why);
        umber_target *lt = umber_offscreen_target(lb, W, H, why, sizeof why);
        assert(lg != NULL && lt != NULL);
        umber_recording(lg, UMBER_RECORD_PASSES | UMBER_RECORD_LENSES);

        umber_lens lim_lenses[3] = {wide_lens, wide_lens, wide_lens};
        umber_command lim_cmds[7] = {
            wide_cmds[0],
            {.kind = UMBER_LENS, .element = 10, .x = 0, .y = 0, .w = 5000, .h = 64, .ref = 0},
            {.kind = UMBER_FILL, .element = 10, .x = 0, .y = 0, .w = 5000, .h = 64, .colour = RGBA(10, 200, 200, 255)},
            {.kind = UMBER_LENS, .element = 11, .x = 0, .y = 80, .w = 64, .h = 5000, .ref = 1},
            {.kind = UMBER_FILL, .element = 11, .x = 0, .y = 80, .w = 64, .h = 5000, .colour = RGBA(200, 200, 10, 255)},
            {.kind = UMBER_LENS, .element = 12, .x = 160, .y = 160, .w = 64, .h = 64, .ref = 2},
            {.kind = UMBER_FILL, .element = 12, .x = 160, .y = 160, .w = 64, .h = 64, .colour = RGBA(255, 0, 255, 255)},
        };
        umber_frame lim_fr = {
            .commands = lim_cmds, .count = 7, .lenses = lim_lenses, .lens_count = 3, .clear = RGBA(10, 10, 10, 255)};
        assert(umber_draw(lg, lt, &lim_fr, rec) && umber_finish(lg, rec));
        assert(rec->lenses == 1 && rec->lens_fallbacks == 2 && rec->lens_row_count == 3);
        assert(rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET &&
               rec->lens_rows[1].outcome == UMBER_LENS_PAST_BUDGET && rec->lens_rows[2].outcome == UMBER_LENS_GLASS);
        umber_vulkan_validation(lb, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_target_close(lt);
        umber_close(lg);
        umber_backend_close(lb);
    }

    /* 6. Mid-frame device recovery to smaller render limits replans an admitted lens into a clean fallback. */
    umber_vulkan_options ropts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *rb = umber_vulkan_open(&ropts, why, sizeof why);
    assert(rb != NULL);
    umber *rg = umber_open(rb, NULL, 0, why, sizeof why);
    umber_target *rt = umber_offscreen_target(rb, W, H, why, sizeof why);
    assert(rg != NULL && rt != NULL);
    umber_recording(rg, UMBER_RECORD_PASSES | UMBER_RECORD_LENSES);
    umber_command rcmds[3] = {
        wide_cmds[0],
        {.kind = UMBER_LENS, .element = 20, .x = 0, .y = 0, .w = 5000, .h = 64, .ref = 0},
        {.kind = UMBER_FILL, .element = 20, .x = 0, .y = 0, .w = 5000, .h = 64, .colour = RGBA(90, 40, 200, 255)},
    };
    umber_frame rfr = {
        .commands = rcmds, .count = 3, .lenses = &wide_lens, .lens_count = 1, .clear = RGBA(10, 10, 10, 255)};
    assert(umber_draw(rg, rt, &rfr, rec));
    assert(rec->lenses == 1 && rec->lens_fallbacks == 0 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);

    test_max_viewport[0] = 4096u;
    test_max_viewport[1] = 4096u;
    lose_capture_device = true;
    umber_target_capture(rt);
    assert(umber_draw(rg, rt, &rfr, rec) && umber_finish(rg, rec) && umber_target_read(rt, buf, bytes));
    test_max_viewport[0] = test_max_viewport[1] = 0;
    assert(rec->recovered_devices >= 1 && rec->lenses == 0 && rec->lens_fallbacks == 1);
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET);
    assert(memcmp(px(buf, W, 128, 32), (uint8_t[]){90, 40, 200, 255}, 4) == 0);
    umber_vulkan_validation(rb, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(rt);
    umber_close(rg);
    umber_backend_close(rb);

    /* 7. Recovery with a live offscreen target wider than the replacement device limit fails cleanly. */
    umber_backend *ob = umber_vulkan_open(&ropts, why, sizeof why);
    assert(ob != NULL);
    umber *og = umber_open(ob, NULL, 0, why, sizeof why);
    umber_target *ot = umber_offscreen_target(ob, 5000, 64, why, sizeof why);
    assert(og != NULL && ot != NULL);
    umber_command ocmd = {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 5000, .h = 64, .colour = RGBA(40, 120, 200, 255)};
    umber_frame ofr = {.commands = &ocmd, .count = 1};
    assert(umber_draw(og, ot, &ofr, rec));
    test_max_viewport[0] = 4096u;
    lose_capture_device = true;
    assert(umber_draw(og, ot, &ofr, rec) == 0);
    test_max_viewport[0] = 0;
    assert(!lose_capture_device && umber_backend_lost(ob) == 1);
    assert(strstr(umber_error(og), "exceeds render extent limits") != NULL);
    umber_vulkan_validation(ob, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(ot);
    umber_close(og);
    umber_backend_close(ob);

    free(rec);
    free(buf);
}

static void test_overdraw_and_shadow_punchout(void) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    const int W = 256, H = 256;
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    size_t bytes = (size_t)W * H * 4;
    uint8_t *buf = calloc(bytes, 1);
    uint8_t *ref = calloc(bytes, 1);
    assert(g != NULL && t != NULL && rec != NULL && buf != NULL && ref != NULL);
    umber_recording(g, UMBER_RECORD_KINDS | UMBER_RECORD_ELEMENTS);

    /* 1. Low-alpha shadow tightens grow below full 3*sigma+1 while staying exact on white background. */
    umber_command low_a = {.kind = UMBER_SHADOW,
                           .element = 1,
                           .x = 80,
                           .y = 80,
                           .w = 64,
                           .h = 64,
                           .radii = {8, 8, 8, 8},
                           .p = {42.0f},
                           .colour = RGBA(0, 0, 0, 30)};
    umber_frame low_fr = {.commands = &low_a, .count = 1, .clear = RGBA(255, 255, 255, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &low_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    uint64_t full_3sigma_px = (uint64_t)(64 + 2 * 64) * (uint64_t)(64 + 2 * 64);
    assert(rec->kind_instances[UMBER_STAT_SHADOW] == 1 && rec->kind_pixels[UMBER_STAT_SHADOW] < full_3sigma_px);
    /* Outer rim pixels outside tightened grow must be pure white (zero darkening). */
    assert(memcmp(px(buf, W, 80 - 60, 112), (uint8_t[]){255, 255, 255, 255}, 4) == 0);

    /* 2. 2x2 opaque quadrants merge and punch out a rounded shadow core with bit-exact parity. */
    umber_command tile_opt[5] = {
        {.kind = UMBER_SHADOW,
         .element = 10,
         .x = 64,
         .y = 68,
         .w = 128,
         .h = 128,
         .radii = {16, 16, 16, 16},
         .p = {32.0f},
         .colour = RGBA(0, 0, 0, 48)},
        {.kind = UMBER_FILL,
         .element = 11,
         .x = 64,
         .y = 64,
         .w = 64,
         .h = 64,
         .radii = {16, 0, 0, 0},
         .colour = RGBA(40, 80, 120, 255)},
        {.kind = UMBER_FILL,
         .element = 11,
         .x = 128,
         .y = 64,
         .w = 64,
         .h = 64,
         .radii = {0, 16, 0, 0},
         .colour = RGBA(60, 100, 140, 255)},
        {.kind = UMBER_FILL,
         .element = 11,
         .x = 64,
         .y = 128,
         .w = 64,
         .h = 64,
         .radii = {0, 0, 0, 16},
         .colour = RGBA(80, 120, 160, 255)},
        {.kind = UMBER_FILL,
         .element = 11,
         .x = 128,
         .y = 128,
         .w = 64,
         .h = 64,
         .radii = {0, 0, 16, 0},
         .colour = RGBA(100, 140, 180, 255)},
    };
    /* A disjoint lens take after the shadow splits the stretch so the reference draws the unpunched shadow. */
    umber_lens barrier_lens = {.deviation = 2.0f, .opacity = 1.0f, .backdrop = 1};
    umber_command tile_ref[6] = {
        tile_opt[0], tile_opt[1], tile_opt[2],
        tile_opt[3], tile_opt[4], {.kind = UMBER_LENS, .element = 99, .x = 0, .y = 0, .w = 4, .h = 4, .ref = 0},
    };
    umber_frame tile_opt_fr = {.commands = tile_opt, .count = 5, .clear = RGBA(240, 240, 240, 255)};
    umber_frame tile_ref_fr = {
        .commands = tile_ref, .count = 6, .lenses = &barrier_lens, .lens_count = 1, .clear = RGBA(240, 240, 240, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &tile_ref_fr, rec) && umber_finish(g, rec) && umber_target_read(t, ref, bytes));
    uint64_t ref_shadow_px = rec->kind_pixels[UMBER_STAT_SHADOW];
    umber_target_capture(t);
    assert(umber_draw(g, t, &tile_opt_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->kind_pixels[UMBER_STAT_SHADOW] < ref_shadow_px * 7 / 10);
    for (int y = 8; y < H; y++) {
        for (int x = 8; x < W; x++) {
            assert(memcmp(px(buf, W, x, y), px(ref, W, x, y), 4) == 0);
        }
    }

    /* 3. Opaque lens (opacity=1, backdrop before shadow) punches out its own shadow with bit-exact parity. */
    umber_lens pill_lens = {.deviation = 4.0f, .opacity = 1.0f, .tint = {1, 1, 1, 0.2f}, .backdrop = 1};
    umber_command pill_cmds[3] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 256, .h = 256, .colour = RGBA(40, 90, 140, 255)},
        {.kind = UMBER_SHADOW,
         .element = 2,
         .x = 28,
         .y = 104,
         .w = 200,
         .h = 48,
         .radii = {24, 24, 24, 24},
         .p = {24.0f},
         .colour = RGBA(0, 0, 0, 36)},
        {.kind = UMBER_LENS, .element = 3, .x = 28, .y = 100, .w = 200, .h = 48, .radii = {24, 24, 24, 24}, .ref = 0},
    };
    umber_frame pill_fr = {.commands = pill_cmds, .count = 3, .lenses = &pill_lens, .lens_count = 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &pill_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->kind_pixels[UMBER_STAT_SHADOW] < 24000u);

    /* 4. Opaque image culls covered backing fill; translucent image preserves its backing fill. */
    uint8_t opaque_img[16 * 16 * 4];
    uint8_t alpha_img[16 * 16 * 4];
    for (int p = 0; p < 16 * 16; p++) {
        opaque_img[4 * p + 0] = 20;
        opaque_img[4 * p + 1] = 180;
        opaque_img[4 * p + 2] = 60;
        opaque_img[4 * p + 3] = 255;
        alpha_img[4 * p + 0] = 20;
        alpha_img[4 * p + 1] = 180;
        alpha_img[4 * p + 2] = 60;
        alpha_img[4 * p + 3] = 128;
    }
    assert(umber_image(g, 1, 16, 16, opaque_img));
    assert(umber_image(g, 2, 16, 16, alpha_img));
    umber_command img_cov[4] = {
        {.kind = UMBER_FILL, .element = 1, .x = 10, .y = 10, .w = 40, .h = 40, .colour = RGBA(200, 10, 10, 255)},
        {.kind = UMBER_IMAGE, .element = 2, .x = 10, .y = 10, .w = 40, .h = 40, .colour = UINT32_MAX, .ref = 1},
        {.kind = UMBER_FILL, .element = 3, .x = 70, .y = 10, .w = 40, .h = 40, .colour = RGBA(200, 10, 10, 255)},
        {.kind = UMBER_IMAGE, .element = 4, .x = 70, .y = 10, .w = 40, .h = 40, .colour = UINT32_MAX, .ref = 2},
    };
    umber_frame img_fr = {.commands = img_cov, .count = 4, .clear = RGBA(0, 0, 0, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &img_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->kind_instances[UMBER_STAT_FILL] == 1);
    assert(px(buf, W, 30, 30)[0] == 20 && px(buf, W, 30, 30)[1] == 180);
    assert(px(buf, W, 90, 30)[0] > 90 && px(buf, W, 90, 30)[1] > 80);

    /* 5. Redundant clear-color fill is culled when untouched, preserved when covering earlier content. */
    umber_command clr_noop = {
        .kind = UMBER_FILL, .element = 5, .x = 0, .y = 0, .w = 128, .h = 40, .colour = RGBA(34, 34, 34, 255)};
    umber_frame clr_fr = {.commands = &clr_noop, .count = 1, .clear = RGBA(34, 34, 34, 255)};
    assert(umber_draw(g, t, &clr_fr, rec) && umber_finish(g, rec));
    assert(rec->instances == 0 && rec->kind_instances[UMBER_STAT_FILL] == 0);
    umber_command clr_over[2] = {
        {.kind = UMBER_FILL, .element = 4, .x = 10, .y = 10, .w = 20, .h = 20, .colour = RGBA(255, 0, 0, 255)},
        clr_noop,
    };
    umber_frame clr_over_fr = {.commands = clr_over, .count = 2, .clear = RGBA(34, 34, 34, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &clr_over_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(memcmp(px(buf, W, 20, 20), (uint8_t[]){34, 34, 34, 255}, 4) == 0);

    enum { CLEAR_BURST = 50000 };
    umber_command *burst = calloc(CLEAR_BURST, sizeof *burst);
    assert(burst != NULL);
    for (uint32_t i = 0; i < CLEAR_BURST; i++) {
        burst[i] = (umber_command){.kind = UMBER_FILL,
                                   .x = (float)((i % 60u) * 4u),
                                   .y = (float)(((i / 60u) % 60u) * 4u),
                                   .w = 4,
                                   .h = 4,
                                   .colour = RGBA(34, 34, 34, 255)};
    }
    umber_frame burst_fr = {.commands = burst, .count = CLEAR_BURST, .clear = RGBA(34, 34, 34, 255)};
    assert(umber_draw(g, t, &burst_fr, rec) && umber_finish(g, rec));
    assert(rec->instances == 0 && rec->draws == 0 && rec->kind_instances[UMBER_STAT_FILL] == 0);
    free(burst);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(ref);
    free(buf);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void put_be16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xffu);
}

static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)((v >> 16) & 0xffu);
    p[2] = (uint8_t)((v >> 8) & 0xffu);
    p[3] = (uint8_t)(v & 0xffu);
}

static uint32_t sfnt_checksum(const uint8_t *data, size_t len) {
    uint32_t sum = 0;
    for (size_t i = 0; i < len; i += 4) {
        uint32_t w = 0;
        for (size_t b = 0; b < 4 && i + b < len; b++) {
            w |= (uint32_t)data[i + b] << (24u - 8u * (uint32_t)b);
        }
        sum += w;
    }
    return sum;
}

/* Builds a minimal valid TrueType font whose 'A' glyph has a -2 em left bearing (-2000..-1000 of 1000 upem). */
static size_t build_neg_bearing_ttf(uint8_t *out, size_t cap) {
    uint8_t cmap[44] = {0};
    put_be16(cmap + 0, 0);
    put_be16(cmap + 2, 1);
    put_be16(cmap + 4, 3);
    put_be16(cmap + 6, 1);
    put_be32(cmap + 8, 12);
    put_be16(cmap + 12, 4);
    put_be16(cmap + 14, 32);
    put_be16(cmap + 16, 0);
    put_be16(cmap + 18, 4);
    put_be16(cmap + 20, 4);
    put_be16(cmap + 22, 1);
    put_be16(cmap + 24, 0);
    put_be16(cmap + 26, 0x0041);
    put_be16(cmap + 28, 0xffff);
    put_be16(cmap + 30, 0);
    put_be16(cmap + 32, 0x0041);
    put_be16(cmap + 34, 0xffff);
    put_be16(cmap + 36, (uint16_t)(int16_t)(1 - 0x0041));
    put_be16(cmap + 38, 1);
    put_be16(cmap + 40, 0);
    put_be16(cmap + 42, 0);

    uint8_t glyf[34] = {0};
    put_be16(glyf + 0, 1);
    put_be16(glyf + 2, (uint16_t)(int16_t)-2000);
    put_be16(glyf + 4, 0);
    put_be16(glyf + 6, (uint16_t)(int16_t)-1000);
    put_be16(glyf + 8, 800);
    put_be16(glyf + 10, 3);
    put_be16(glyf + 12, 0);
    glyf[14] = 1;
    glyf[15] = 1;
    glyf[16] = 1;
    glyf[17] = 1;
    put_be16(glyf + 18, (uint16_t)(int16_t)-2000);
    put_be16(glyf + 20, 0);
    put_be16(glyf + 22, 1000);
    put_be16(glyf + 24, 0);
    put_be16(glyf + 26, 0);
    put_be16(glyf + 28, 800);
    put_be16(glyf + 30, 0);
    put_be16(glyf + 32, (uint16_t)(int16_t)-800);

    uint8_t head[54] = {0};
    put_be16(head + 0, 1);
    put_be32(head + 4, 0x00010000u);
    put_be32(head + 12, 0x5f0f3cf5u);
    put_be16(head + 16, 0x000bu);
    put_be16(head + 18, 1000);
    put_be16(head + 36, (uint16_t)(int16_t)-2000);
    put_be16(head + 38, 0);
    put_be16(head + 40, 600);
    put_be16(head + 42, 800);
    put_be16(head + 46, 8);
    put_be16(head + 48, 2);

    uint8_t hhea[36] = {0};
    put_be32(hhea + 0, 0x00010000u);
    put_be16(hhea + 4, 800);
    put_be16(hhea + 6, (uint16_t)(int16_t)-200);
    put_be16(hhea + 10, 600);
    put_be16(hhea + 12, (uint16_t)(int16_t)-2000);
    put_be16(hhea + 16, (uint16_t)(int16_t)-1000);
    put_be16(hhea + 18, 1);
    put_be16(hhea + 34, 2);

    uint8_t hmtx[8] = {0};
    put_be16(hmtx + 0, 600);
    put_be16(hmtx + 2, 0);
    put_be16(hmtx + 4, 600);
    put_be16(hmtx + 6, (uint16_t)(int16_t)-2000);

    uint8_t loca[6] = {0};
    put_be16(loca + 0, 0);
    put_be16(loca + 2, 0);
    put_be16(loca + 4, sizeof glyf / 2);

    uint8_t maxp[32] = {0};
    put_be32(maxp + 0, 0x00010000u);
    put_be16(maxp + 4, 2);
    put_be16(maxp + 6, 4);
    put_be16(maxp + 8, 1);

    uint8_t post[32] = {0};
    put_be32(post + 0, 0x00030000u);

    const struct {
        const char *tag;
        const uint8_t *data;
        size_t len;
    } tables[8] = {
        {"cmap", cmap, sizeof cmap}, {"glyf", glyf, sizeof glyf}, {"head", head, sizeof head},
        {"hhea", hhea, sizeof hhea}, {"hmtx", hmtx, sizeof hmtx}, {"loca", loca, sizeof loca},
        {"maxp", maxp, sizeof maxp}, {"post", post, sizeof post},
    };
    memset(out, 0, cap);
    put_be32(out + 0, 0x00010000u);
    put_be16(out + 4, 8);
    put_be16(out + 6, 128);
    put_be16(out + 8, 3);
    put_be16(out + 10, 0);

    size_t pos = 12 + 8 * 16;
    size_t head_off = 0;
    for (size_t i = 0; i < 8; i++) {
        size_t padded = (tables[i].len + 3u) & ~3u;
        assert(pos + padded <= cap);
        uint8_t *dir = out + 12 + i * 16;
        memcpy(dir, tables[i].tag, 4);
        put_be32(dir + 4, sfnt_checksum(tables[i].data, tables[i].len));
        put_be32(dir + 8, (uint32_t)pos);
        put_be32(dir + 12, (uint32_t)tables[i].len);
        memcpy(out + pos, tables[i].data, tables[i].len);
        if (memcmp(tables[i].tag, "head", 4) == 0) {
            head_off = pos;
        }
        pos += padded;
    }
    put_be32(out + head_off + 8, UINT32_C(0xb1b0afba) - sfnt_checksum(out, pos));
    return pos;
}

static void test_neg_bearing_text_lens_coalescing(const char *font_path) {
    uint8_t ttf[512];
    size_t ttf_len = build_neg_bearing_ttf(ttf, sizeof ttf);

    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_face faces[2] = {
        {.path = font_path, .family = 0, .weight = 400},
        {.data = ttf, .size = ttf_len, .family = 1, .weight = 400},
    };
    umber *g = umber_open(b, faces, 2, why, sizeof why);
    const int W = 256, H = 96;
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    size_t bytes = (size_t)W * H * 4;
    uint8_t *got = calloc(bytes, 1);
    uint8_t *ref = calloc(bytes, 1);
    assert(g != NULL && t != NULL && rec != NULL && got != NULL && ref != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);

    /* Intervening pen-on-edge -2 em glyph at x=200 (20 px) places white ink across x=160..180, overlapping
     * lens 1 at x=161..171 (region ends at x=177). Backdrop take 1 must NOT coalesce ahead of the text. */
    umber_lens lenses[2] = {
        {.deviation = 1.0f, .opacity = 1.0f, .tint = {0, 0, 0, 0}, .backdrop = 1},
        {.deviation = 1.0f, .opacity = 1.0f, .tint = {0, 0, 0, 0}, .backdrop = 3},
    };
    umber_command cmds[4] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = (float)W, .h = (float)H, .colour = RGBA(10, 20, 30, 255)},
        {.kind = UMBER_LENS, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
        {.kind = UMBER_TEXT,
         .x = 200,
         .y = 20,
         .w = 40,
         .h = 24,
         .colour = RGBA(255, 255, 255, 255),
         .p = {20.0f, 400.0f, 1.0f},
         .ref = 1,
         .length = 1,
         .text = "A"},
        {.kind = UMBER_LENS, .x = 161, .y = 24, .w = 10, .h = 10, .ref = 1},
    };
    umber_frame fr = {.commands = cmds, .count = 4, .lenses = lenses, .lens_count = 2, .clear = RGBA(10, 20, 30, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, got, bytes));
    assert(rec->lenses == 2 && rec->pass_breaks == 2 && rec->glyphs_drawn == 1);
    assert(px(got, W, 166, 29)[0] > 200 && px(got, W, 166, 29)[1] > 200 && px(got, W, 166, 29)[2] > 200);

    /* Compare lens 1 pixels bit-exact against a single-lens frame where no earlier take exists. */
    umber_lens ref_lens = {.deviation = 1.0f, .opacity = 1.0f, .tint = {0, 0, 0, 0}, .backdrop = 2};
    umber_command ref_cmds[3] = {cmds[0], cmds[2], cmds[3]};
    ref_cmds[2].ref = 0;
    umber_frame ref_fr = {
        .commands = ref_cmds, .count = 3, .lenses = &ref_lens, .lens_count = 1, .clear = RGBA(10, 20, 30, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &ref_fr, rec) && umber_finish(g, rec) && umber_target_read(t, ref, bytes));
    for (int y = 24; y < 34; y++) {
        for (int x = 161; x < 171; x++) {
            assert(memcmp(px(got, W, x, y), px(ref, W, x, y), 4) == 0);
        }
    }

    /* Shifting the -2 em glyph right so its ink (x=190..210) is disjoint from lens 1's region coalesces cleanly. */
    cmds[2].x = 230.0f;
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
    assert(rec->lenses == 2 && rec->pass_breaks == 1);

    /* Clipping away the overhanging -2 em ink at x=200 also allows coalescing cleanly. */
    int32_t clip[4] = {185, 0, 60, H};
    cmds[2].x = 200.0f;
    cmds[2].clip = 1;
    fr.clips = clip;
    fr.clip_count = 1;
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
    assert(rec->lenses == 2 && rec->pass_breaks == 1);

    /* Standard disjoint text to the left of lens 1 still coalesces cleanly. */
    cmds[2] = (umber_command){.kind = UMBER_TEXT,
                              .x = 40,
                              .y = 24,
                              .w = 40,
                              .h = 24,
                              .colour = RGBA(255, 255, 255, 255),
                              .p = {16.0f, 400.0f, 0.0f},
                              .ref = 0,
                              .length = 2,
                              .text = "Hi"};
    fr.clips = NULL;
    fr.clip_count = 0;
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec));
    assert(rec->lenses == 2 && rec->pass_breaks == 1);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(ref);
    free(got);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_vk11_describe_driver_version(void) {
    char why[512] = "";
    char desc_a[512] = "";
    char desc_b[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = false, .get_instance_proc_addr = test_vk_proc, .validation = true};

    test_driver_version = 0x01020304u;
    umber_backend *a = umber_vulkan_open(&opts, why, sizeof why);
    assert(a != NULL);
    snprintf(desc_a, sizeof desc_a, "%s", umber_vulkan_describe(a));
    assert(strstr(desc_a, "driver=0x01020304 ") != NULL);
    umber_backend_close(a);

    test_driver_version = 0x05060708u;
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    snprintf(desc_b, sizeof desc_b, "%s", umber_vulkan_describe(b));
    assert(strstr(desc_b, "driver=0x05060708 ") != NULL);
    assert(strcmp(desc_a, desc_b) != 0);
    umber_backend_close(b);

    test_driver_version = 0;
}

static uint8_t *load_corpus_pam(const char *font_path, const char *filename, int *out_w, int *out_h) {
    const char *needle = "/fonts/";
    const char *pos = strstr(font_path, needle);
    assert(pos != NULL);
    size_t prefix_len = (size_t)(pos - font_path);
    char path[512];
    int wrote = snprintf(path, sizeof path, "%.*s/corpus/%s", (int)prefix_len, font_path, filename);
    assert(wrote > 0 && (size_t)wrote < sizeof path);
    FILE *f = fopen(path, "rb");
    assert(f != NULL);
    assert(fseek(f, 0, SEEK_END) == 0);
    long sz = ftell(f);
    assert(sz > 0);
    assert(fseek(f, 0, SEEK_SET) == 0);
    uint8_t *raw = malloc((size_t)sz + 1);
    assert(raw != NULL && fread(raw, 1, (size_t)sz, f) == (size_t)sz);
    raw[sz] = 0;
    fclose(f);
    const char *hdr = (const char *)raw;
    const char *end = strstr(hdr, "ENDHDR\n");
    assert(end != NULL);
    int w = 0, h = 0, d = 0, mv = 0;
    assert(sscanf(hdr, "P7\nWIDTH %d\nHEIGHT %d\nDEPTH %d\nMAXVAL %d\n", &w, &h, &d, &mv) == 4);
    assert(w > 0 && h > 0 && d == 4 && mv == 255);
    size_t off = (size_t)((end + 7) - hdr);
    size_t px_bytes = (size_t)w * (size_t)h * 4;
    assert((size_t)sz == off + px_bytes);
    uint8_t *rgba = malloc(px_bytes);
    assert(rgba != NULL);
    memcpy(rgba, raw + off, px_bytes);
    free(raw);
    *out_w = w;
    *out_h = h;
    return rgba;
}

static int max_rgba_diff(const uint8_t *a, const uint8_t *b, size_t bytes) {
    int worst = 0;
    for (size_t i = 0; i < bytes; i++) {
        int d = abs((int)a[i] - (int)b[i]);
        if (d > worst) {
            worst = d;
        }
    }
    return worst;
}

static void render_corpus_scene(umber *g, umber_target *t, const corpus_scene *s, bool use_material, uint8_t *out) {
    umber_command cmds[32];
    uint32_t n = 0;
    for (int k = 0; k < s->bg_count; k++) {
        const corpus_rect *r = &s->bg[k];
        cmds[n++] = (umber_command){
            .kind = r->punch ? UMBER_PUNCH : UMBER_FILL,
            .element = (uint32_t)(k + 1),
            .x = (float)r->x,
            .y = (float)r->y,
            .w = (float)r->w,
            .h = (float)r->h,
            .colour = r->colour,
        };
    }
    if (s->turn_fb.enabled) {
        cmds[n++] = (umber_command){
            .kind = UMBER_TURN,
            .element = 50,
            .x = s->box[0],
            .y = s->box[1],
            .w = s->box[2],
            .h = s->box[3],
            .p = {s->turn_fb.angle, 0, 0, 0},
            .ref = 3,
        };
    }
    umber_lens lens = s->lens;
    umber_material mat = umber_default_material();
    umber_material_placement pl = umber_default_placement(0);
    if (use_material) {
        mat.transmission = 1.0f;
        mat.frost = lens.deviation;
        mat.frost_space = UMBER_FROST_EXACT;
        mat.refraction = -lens.reach;
        mat.rim_band = lens.band;
        mat.rim_curve = lens.rim_curve;
        mat.edge_gain = lens.rim_curve;
        mat.rim_scatter = lens.scatter;
        mat.vivid = lens.vivid;
        memcpy(mat.tint, lens.tint, sizeof mat.tint);
        mat.studio_gain = 0.0f;
        pl.backdrop = lens.backdrop;
        pl.fallbacks = lens.fallbacks;
        pl.opacity = lens.opacity;
        pl.fold = lens.fold;
        pl.waist = lens.waist;
        pl.span = lens.span;
    }
    umber_command shape = {
        .kind = use_material ? UMBER_MATERIAL : UMBER_LENS,
        .element = 100,
        .x = s->box[0],
        .y = s->box[1],
        .w = s->box[2],
        .h = s->box[3],
        .ref = 0,
    };
    memcpy(shape.radii, s->radii, sizeof shape.radii);
    cmds[n++] = shape;
    if (s->turn_fb.enabled) {
        umber_command fb = {
            .kind = UMBER_FILL,
            .element = 101,
            .x = s->box[0],
            .y = s->box[1],
            .w = s->box[2],
            .h = s->box[3],
            .colour = s->turn_fb.fallback_colour,
        };
        memcpy(fb.radii, s->radii, sizeof fb.radii);
        cmds[n++] = fb;
        umber_command badge = {
            .kind = UMBER_FILL,
            .element = 102,
            .x = s->turn_fb.badge_box[0],
            .y = s->turn_fb.badge_box[1],
            .w = s->turn_fb.badge_box[2],
            .h = s->turn_fb.badge_box[3],
            .colour = s->turn_fb.badge_colour,
        };
        memcpy(badge.radii, s->turn_fb.badge_radii, sizeof badge.radii);
        cmds[n++] = badge;
    }
    if (s->border.enabled) {
        umber_command brd = {
            .kind = UMBER_BORDER,
            .element = 103,
            .x = s->box[0],
            .y = s->box[1],
            .w = s->box[2],
            .h = s->box[3],
            .colour = s->border.colour,
            .colour2 = s->border.colour2,
            .p = {s->border.width, s->border.angle, s->border.mode, s->border.tail},
        };
        memcpy(brd.radii, s->radii, sizeof brd.radii);
        cmds[n++] = brd;
    }
    umber_frame fr = {
        .commands = cmds,
        .count = n,
        .lenses = use_material ? NULL : &lens,
        .lens_count = use_material ? 0u : 1u,
        .clear = s->clear,
        .materials = use_material ? &mat : NULL,
        .material_count = use_material ? 1u : 0u,
        .placements = use_material ? &pl : NULL,
        .placement_count = use_material ? 1u : 0u,
    };
    umber_glass_mode(g, s->glass_mode);
    umber_target_capture(t);
    size_t bytes = (size_t)s->width * (size_t)s->height * 4;
    assert(umber_draw(g, t, &fr, NULL) && umber_target_read(t, out, bytes));
}

static void unpack_rgba_f4(uint32_t c, float out[4]) {
    out[0] = (float)(c & 0xffu) / 255.0f;
    out[1] = (float)((c >> 8) & 0xffu) / 255.0f;
    out[2] = (float)((c >> 16) & 0xffu) / 255.0f;
    out[3] = (float)((c >> 24) & 0xffu) / 255.0f;
}

static uint8_t quant_u8_ref(float v) {
    float x = v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
    float q = x * 255.0f + 0.5f;
    return q >= 255.0f ? 255u : (uint8_t)q;
}

static void render_rects_cpu(int w, int h, uint32_t clear, const corpus_rect *rects, int rect_count, uint8_t *dst) {
    float clr[4];
    unpack_rgba_f4(clear, clr);
    uint8_t clear_p[4] = {
        quant_u8_ref(clr[0] * clr[3]),
        quant_u8_ref(clr[1] * clr[3]),
        quant_u8_ref(clr[2] * clr[3]),
        quant_u8_ref(clr[3]),
    };
    for (int i = 0; i < w * h; i++) {
        memcpy(&dst[4 * i], clear_p, 4);
    }
    for (int k = 0; k < rect_count; k++) {
        const corpus_rect *r = &rects[k];
        float c[4];
        unpack_rgba_f4(r->colour, c);
        int x0 = r->x < 0 ? 0 : r->x;
        int y0 = r->y < 0 ? 0 : r->y;
        int x1 = r->x + r->w > w ? w : r->x + r->w;
        int y1 = r->y + r->h > h ? h : r->y + r->h;
        for (int y = y0; y < y1; y++) {
            for (int x = x0; x < x1; x++) {
                uint8_t *p = &dst[(size_t)(y * w + x) * 4];
                if (r->punch) {
                    memset(p, 0, 4);
                } else {
                    float a = c[3];
                    float inv = 1.0f - a;
                    for (int ch = 0; ch < 3; ch++) {
                        p[ch] = quant_u8_ref(c[ch] * a + ((float)p[ch] / 255.0f) * inv);
                    }
                    p[3] = quant_u8_ref(a + ((float)p[3] / 255.0f) * inv);
                }
            }
        }
    }
}

static void render_corpus_ref_corrected(const corpus_scene *s, uint8_t *out) {
    render_rects_cpu(s->width, s->height, s->clear, s->bg, s->bg_count, out);
    umber_ref_material mat;
    umber_ref_placement place;
    umber_ref_liquid_glass_preset(&s->lens, s->box, s->radii, (float)s->width, (float)s->height, false, &mat, &place);
    mat.frost_space = UMBER_REF_FROST_EXACT;
    mat.compat_flags = 0;
    mat.ior = 1.0f;
    mat.studio_gain = 0.0f;
    mat.light_anchor = UMBER_REF_ANCHOR_ELEMENT;
    if (s->border.enabled) {
        unpack_rgba_f4(s->border.colour, mat.rim_light_colour);
        unpack_rgba_f4(s->border.colour2, mat.rim_light_colour2);
        mat.rim_light_width = s->border.width;
        mat.rim_light_angle = s->border.angle;
        mat.rim_light_tail = s->border.tail;
    }
    assert(umber_ref_composite_rgba8(out, s->width, s->height, NULL, &mat, NULL, &place, false) == 1);
}

static void test_material_corpus_parity(const char *font_path) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    assert(g != NULL);
    const char *prof = test_profile == NATIVE ? "vk13" : "note10";
    for (int i = 0; i < CORPUS_SCENE_COUNT; i++) {
        const corpus_scene *s = &CORPUS_SCENES[i];
        int fw = 0, fh = 0;
        uint8_t *oracle = load_corpus_pam(font_path, s->filename, &fw, &fh);
        assert(fw == s->width && fh == s->height);
        size_t bytes = (size_t)fw * (size_t)fh * 4;
        uint8_t *lens_px = calloc(bytes, 1);
        uint8_t *mat_px = calloc(bytes, 1);
        uint8_t *ref_px = calloc(bytes, 1);
        assert(lens_px != NULL && mat_px != NULL && ref_px != NULL);
        umber_target *t = umber_offscreen_target(b, fw, fh, why, sizeof why);
        assert(t != NULL);
        render_corpus_scene(g, t, s, false, lens_px);
        render_corpus_scene(g, t, s, true, mat_px);
        int dl = max_rgba_diff(oracle, lens_px, bytes);
        int dm = max_rgba_diff(oracle, mat_px, bytes);
        assert(dl <= 1);
        bool fixed_scene = strcmp(s->name, "wide_band_tear") == 0 || strcmp(s->name, "sharp_corners") == 0 ||
                           strcmp(s->name, "unequal_corners") == 0 || strcmp(s->name, "meniscus_curve") == 0 ||
                           strcmp(s->name, "transparent_punch") == 0;
        int dref = 0;
        if (!s->turn_fb.enabled) {
            render_corpus_ref_corrected(s, ref_px);
            dref = max_rgba_diff(ref_px, mat_px, bytes);
            assert(dref <= 1);
        }
        if (fixed_scene) {
            assert(dm > 10);
        } else {
            assert(dm <= 1);
        }
        printf("corpus[%s] %-18s lens_vs_940=%d mat_vs_940=%d mat_vs_ref=%d\n", prof, s->name, dl, dm, dref);
        umber_target_close(t);
        free(oracle);
        free(lens_px);
        free(mat_px);
        free(ref_px);
    }
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_close(g);
    umber_backend_close(b);
}

static void test_material_api_and_fallbacks(void) {
    umber_material dm = umber_default_material();
    assert(dm.base_colour[0] == 1.0f && dm.base_colour[3] == 1.0f && fabsf(dm.roughness - 0.15f) < 1e-6f &&
           dm.transmission == 0.0f && dm.frost_space == UMBER_FROST_LINEAR && fabsf(dm.ior - 1.5f) < 1e-6f &&
           dm.light_anchor == UMBER_ANCHOR_SCREEN && dm.studio_gain == 1.0f);
    umber_studio ds = umber_default_studio();
    assert(ds.light_count == 2 && fabsf(ds.shadow_alpha - 0.25f) < 1e-6f && fabsf(ds.shadow_blur_scale - 2.0f) < 1e-6f);
    umber_material_placement dp = umber_default_placement(3);
    assert(dp.material == 3 && dp.opacity == 1.0f && dp.flags == 0);

    char why[512] = "";
    const int W = 128, H = 96;
    size_t bytes = (size_t)W * (size_t)H * 4;
    uint8_t *buf = calloc(bytes, 1);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(buf != NULL && rec != NULL);
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_KINDS | UMBER_RECORD_LENSES | UMBER_RECORD_PASSES);

    /* 1. Non-material frame uploads 0 material bytes. */
    umber_command plain = {
        .kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 32, .h = 32, .colour = RGBA(10, 20, 30, 255)};
    umber_frame plain_fr = {.commands = &plain, .count = 1, .clear = RGBA(0, 0, 0, 255)};
    assert(umber_draw(g, t, &plain_fr, rec) && umber_finish(g, rec));
    assert(rec->material_bytes == 0 && rec->bytes_uploaded == rec->instance_bytes);

    /* 2. Opaque shared material: 6 placements -> 1 GPU row, 0 pass breaks/takes/lens rows, interleaved with images. */
    uint8_t img_px[4 * 4 * 4];
    for (int i = 0; i < 16; i++) {
        img_px[4 * i + 0] = 20;
        img_px[4 * i + 1] = 210;
        img_px[4 * i + 2] = 90;
        img_px[4 * i + 3] = 255;
    }
    assert(umber_image(g, 1, 4, 4, img_px) == 1);
    umber_material opq = umber_default_material();
    opq.studio_gain = 0.0f;
    opq.base_colour[0] = 200.0f / 255.0f;
    opq.base_colour[1] = 80.0f / 255.0f;
    opq.base_colour[2] = 40.0f / 255.0f;
    opq.base_colour[3] = 1.0f;
    umber_material_placement opq_pl[6];
    umber_command opq_cmds[10];
    uint32_t cn = 0;
    opq_cmds[cn++] = (umber_command){
        .kind = UMBER_IMAGE, .element = 1, .x = 0, .y = 0, .w = 16, .h = 16, .colour = UINT32_MAX, .ref = 1};
    for (uint32_t i = 0; i < 6; i++) {
        opq_pl[i] = umber_default_placement(0);
        if (i == 0) {
            opq_pl[i].fallbacks = 1; /* skipped because material is opaque */
        }
        opq_cmds[cn++] = (umber_command){
            .kind = UMBER_MATERIAL,
            .element = 10 + i,
            .x = 20.0f + (float)(i % 3) * 32.0f,
            .y = 8.0f + (float)(i / 3) * 36.0f,
            .w = 24.0f,
            .h = 24.0f,
            .ref = i,
        };
        if (i == 0) {
            opq_cmds[cn++] = (umber_command){
                .kind = UMBER_FILL, .element = 10, .x = 20, .y = 8, .w = 24, .h = 24, .colour = RGBA(255, 0, 255, 255)};
        }
    }
    opq_cmds[cn++] = (umber_command){
        .kind = UMBER_IMAGE, .element = 2, .x = 108, .y = 76, .w = 16, .h = 16, .colour = UINT32_MAX, .ref = 1};
    umber_frame opq_fr = {.commands = opq_cmds,
                          .count = cn,
                          .clear = RGBA(10, 12, 16, 255),
                          .materials = &opq,
                          .material_count = 1,
                          .placements = opq_pl,
                          .placement_count = 6};
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_target_capture(t);
    assert(umber_draw(g, t, &opq_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    umber_faults(g, 0);
    assert(rec->pass_breaks == 0 && rec->lenses == 0 && rec->lens_fallbacks == 0 && rec->lens_row_count == 0);
    assert(rec->kind_instances[UMBER_STAT_MATERIAL] == 6 && rec->kind_pixels[UMBER_STAT_MATERIAL] > 0);
    assert(rec->material_bytes == sizeof(umber_gpu_material) + sizeof(umber_gpu_studio));
    assert(memcmp(px(buf, W, 32, 20), (uint8_t[]){200, 80, 40, 255}, 4) == 0);
    assert(memcmp(px(buf, W, 114, 82), (uint8_t[]){20, 210, 90, 255}, 4) == 0);
    char json[4096];
    umber_record_json(rec, json, sizeof json);
    assert(strstr(json, "\"material_bytes\":448") != NULL && strstr(json, "\"material\":{\"instances\":6,") != NULL);

    /* 3. Explicit TINT_OVERRIDE distinguishes transparent black {0,0,0,0} from absent override. */
    umber_material tinted = umber_default_material();
    tinted.studio_gain = 0.0f;
    tinted.transmission = 1.0f;
    tinted.frost = 1.0f;
    tinted.frost_space = UMBER_FROST_EXACT;
    tinted.tint[0] = 1.0f;
    tinted.tint[1] = 1.0f;
    tinted.tint[2] = 1.0f;
    tinted.tint[3] = 0.90f;
    tinted.fallback_colour[0] = 0.1f;
    tinted.fallback_colour[1] = 0.6f;
    tinted.fallback_colour[2] = 0.2f;
    tinted.fallback_colour[3] = 0.0f; /* alpha ignored on intrinsic fallback: forced opaque */
    umber_material_placement tpl[2] = {umber_default_placement(0), umber_default_placement(0)};
    tpl[0].backdrop = 1;
    tpl[1].backdrop = 1;
    tpl[1].flags = UMBER_MATERIAL_FLAG_TINT_OVERRIDE; /* explicit {0,0,0,0} override */
    umber_command tcmds[3] = {
        {.kind = UMBER_FILL,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = (float)W,
         .h = (float)H,
         .colour = RGBA(20, 40, 180, 255)},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 8, .y = 16, .w = 48, .h = 48, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 3, .x = 72, .y = 16, .w = 48, .h = 48, .ref = 1},
    };
    umber_frame tfr = {.commands = tcmds,
                       .count = 3,
                       .clear = RGBA(0, 0, 0, 255),
                       .materials = &tinted,
                       .material_count = 1,
                       .placements = tpl,
                       .placement_count = 2};
    umber_target_capture(t);
    assert(umber_draw(g, t, &tfr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 2 && rec->lens_fallbacks == 0);
    assert(rec->material_bytes == 2 * sizeof(umber_gpu_material) + sizeof(umber_gpu_studio));
    assert(px(buf, W, 32, 40)[0] > 210 && px(buf, W, 96, 40)[0] < 40 && px(buf, W, 96, 40)[2] > 160);

    /* 4. Default intrinsic fallback_colour under DISABLED, BACKDROP_AFTER, PAST_BUDGET, and TOO_MANY. */
    umber_glass_mode(g, UMBER_GLASS_FALLBACK);
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_target_capture(t);
    assert(umber_draw(g, t, &tfr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 0 && rec->lens_fallbacks == 2 && rec->pass_breaks == 0);
    assert(rec->lens_row_count == 2 && rec->lens_rows[0].outcome == UMBER_LENS_DISABLED &&
           rec->lens_rows[1].outcome == UMBER_LENS_DISABLED);
    assert(abs((int)px(buf, W, 32, 40)[0] - 26) <= 1 && abs((int)px(buf, W, 32, 40)[1] - 153) <= 1 &&
           abs((int)px(buf, W, 32, 40)[2] - 51) <= 1 && px(buf, W, 32, 40)[3] == 255);
    umber_glass_mode(g, UMBER_GLASS_FULL);

    umber_material_placement fb_pl[2] = {umber_default_placement(0), umber_default_placement(0)};
    fb_pl[0].backdrop = 5; /* BACKDROP_AFTER */
    fb_pl[1].backdrop = 1; /* PAST_BUDGET via 17000px box */
    umber_command fb_cmds[3] = {
        tcmds[0],
        {.kind = UMBER_MATERIAL, .element = 4, .x = 8, .y = 8, .w = 32, .h = 32, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 5, .x = 64, .y = 8, .w = 17000, .h = 32, .ref = 1},
    };
    umber_frame fb_fr = {.commands = fb_cmds,
                         .count = 3,
                         .clear = RGBA(0, 0, 0, 255),
                         .materials = &tinted,
                         .material_count = 1,
                         .placements = fb_pl,
                         .placement_count = 2};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fb_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 0 && rec->lens_fallbacks == 2 && rec->pass_breaks == 0);
    assert(rec->lens_rows[0].outcome == UMBER_LENS_BACKDROP_AFTER &&
           rec->lens_rows[1].outcome == UMBER_LENS_PAST_BUDGET);
    assert(abs((int)px(buf, W, 20, 20)[1] - 153) <= 1 && abs((int)px(buf, W, 80, 20)[1] - 153) <= 1);

    umber_material_placement many_pl[UMBER_MAX_LENSES + 1];
    umber_command many_cmds[UMBER_MAX_LENSES + 2];
    many_cmds[0] = tcmds[0];
    for (uint32_t i = 0; i <= UMBER_MAX_LENSES; i++) {
        many_pl[i] = umber_default_placement(0);
        many_pl[i].backdrop = 1;
        many_cmds[i + 1] = (umber_command){
            .kind = UMBER_MATERIAL,
            .element = 100 + i,
            .x = (float)((i % 8) * 14),
            .y = (float)((i / 8) * 10),
            .w = 10.0f,
            .h = 8.0f,
            .ref = i,
        };
    }
    umber_frame many_fr = {.commands = many_cmds,
                           .count = UMBER_MAX_LENSES + 2,
                           .clear = RGBA(0, 0, 0, 255),
                           .materials = &tinted,
                           .material_count = 1,
                           .placements = many_pl,
                           .placement_count = UMBER_MAX_LENSES + 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &many_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == UMBER_MAX_LENSES && rec->lens_fallbacks == 1);
    assert(rec->lens_rows[UMBER_MAX_LENSES].outcome == UMBER_LENS_TOO_MANY);
    assert(abs((int)px(buf, W, 4, 84)[1] - 153) <= 1);

    /* 5. Scoped caller-authored fallback inside UMBER_TURN: skipped on glass, executed unturned on fallback. */
    umber_material_placement sc_pl = umber_default_placement(0);
    sc_pl.backdrop = 1;
    sc_pl.fallbacks = 1;
    umber_command sc_cmds[4] = {
        tcmds[0],
        {.kind = UMBER_TURN, .element = 10, .x = 32, .y = 24, .w = 64, .h = 48, .p = {30.0f}, .ref = 2},
        {.kind = UMBER_MATERIAL, .element = 11, .x = 32, .y = 24, .w = 64, .h = 48, .ref = 0},
        {.kind = UMBER_FILL, .element = 11, .x = 32, .y = 24, .w = 64, .h = 48, .colour = RGBA(240, 200, 30, 255)},
    };
    umber_frame sc_fr = {.commands = sc_cmds,
                         .count = 4,
                         .clear = RGBA(0, 0, 0, 255),
                         .materials = &tinted,
                         .material_count = 1,
                         .placements = &sc_pl,
                         .placement_count = 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &sc_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 1 && rec->lens_fallbacks == 0 && px(buf, W, 64, 48)[0] > 210 && px(buf, W, 64, 48)[2] > 210);
    umber_glass_mode(g, UMBER_GLASS_FALLBACK);
    umber_target_capture(t);
    assert(umber_draw(g, t, &sc_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 0 && rec->lens_fallbacks == 1 && rec->pass_breaks == 0);
    assert(memcmp(px(buf, W, 64, 48), (uint8_t[]){240, 200, 30, 255}, 4) == 0);
    assert(memcmp(px(buf, W, 33, 25), (uint8_t[]){240, 200, 30, 255}, 4) == 0); /* unturned corner! */
    umber_glass_mode(g, UMBER_GLASS_FULL);
    umber_faults(g, 0);

    /* 6. umber_prepare with mixed opaque + glass UMBER_MATERIAL succeeds with 0 validation errors. */
    umber_material mix_mats[2] = {opq, tinted};
    umber_material_placement mix_pl[2] = {umber_default_placement(0), umber_default_placement(1)};
    mix_pl[1].backdrop = 2;
    umber_command mix_cmds[3] = {
        tcmds[0],
        {.kind = UMBER_MATERIAL, .element = 1, .x = 8, .y = 8, .w = 40, .h = 40, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 64, .y = 8, .w = 40, .h = 40, .ref = 1},
    };
    umber_frame mix_fr = {.commands = mix_cmds,
                          .count = 3,
                          .clear = RGBA(0, 0, 0, 255),
                          .materials = mix_mats,
                          .material_count = 2,
                          .placements = mix_pl,
                          .placement_count = 2};
    assert(umber_prepare(g, &mix_fr) == 1);
    assert(umber_draw(g, t, &mix_fr, rec) && umber_finish(g, rec));
    assert(rec->lenses == 1 && rec->kind_instances[UMBER_STAT_MATERIAL] == 2);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(buf);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_material_planner_and_sanitization(void) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    const int W = 64, H = 64;
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    assert(t != NULL && g != NULL);
    umber_record *rec = calloc(1, sizeof *rec);
    size_t bytes = (size_t)W * (size_t)H * 4;
    uint8_t *buf = malloc(bytes);
    uint8_t *ref = malloc(bytes);
    assert(rec != NULL && buf != NULL && ref != NULL);
    umber_recording(g, UMBER_RECORD_KINDS | UMBER_RECORD_LENSES);
    umber_faults(g, UMBER_FAULT_UNDITHERED);

    /* 1. Skipped fallback glass commands do not consume backdrop capacity or emit takes. */
    umber_material mats[2] = {umber_default_material(), umber_default_material()};
    mats[0].studio_gain = 0.0f;
    mats[1].studio_gain = 0.0f;
    mats[0].base_colour[0] = 0.2f;
    mats[0].base_colour[1] = 0.3f;
    mats[0].base_colour[2] = 0.4f;
    mats[1].transmission = 1.0f;
    mats[1].tint[0] = 1.0f;
    mats[1].tint[3] = 1.0f;
    mats[1].fallback_colour[0] = 0.0f;
    mats[1].fallback_colour[1] = 1.0f;
    mats[1].fallback_colour[2] = 0.0f;
    umber_material_placement pls[2] = {umber_default_placement(0), umber_default_placement(1)};
    pls[0].fallbacks = UMBER_MAX_LENSES;
    umber_command cmds[UMBER_MAX_LENSES + 2];
    memset(cmds, 0, sizeof cmds);
    cmds[0] = (umber_command){.kind = UMBER_MATERIAL, .element = 1, .x = 2, .y = 2, .w = 16, .h = 16, .ref = 0};
    for (uint32_t k = 1; k < UMBER_MAX_LENSES + 2; k++) {
        cmds[k] =
            (umber_command){.kind = UMBER_MATERIAL, .element = k + 1, .x = 28, .y = 4, .w = 24, .h = 24, .ref = 1};
    }
    umber_frame fr = {.commands = cmds,
                      .count = UMBER_MAX_LENSES + 2,
                      .clear = RGBA(48, 96, 208, 255),
                      .materials = mats,
                      .material_count = 2,
                      .placements = pls,
                      .placement_count = 2};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 1 && rec->lens_fallbacks == 0 && rec->lens_row_count == 1);
    assert(rec->lens_rows[0].outcome == UMBER_LENS_GLASS && rec->kind_instances[UMBER_STAT_MATERIAL] == 2);
    assert(memcmp(px(buf, W, 40, 16), (uint8_t[]){255, 0, 0, 255}, 4) == 0);

    /* Opaque placement with only skipped glass fallbacks keeps 0 takes and 0 pass breaks. */
    pls[0].fallbacks = 2;
    fr.count = 3;
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 0 && rec->pass_breaks == 0 && rec->lens_fallbacks == 0 && rec->lens_row_count == 0);
    assert(rec->kind_instances[UMBER_STAT_MATERIAL] == 1);

    /* 2. UINT32_MAX fallback/turn spans saturate without wrap on opaque, glass, lens, and unturned scopes. */
    pls[0].fallbacks = UINT32_MAX;
    cmds[1] = (umber_command){
        .kind = UMBER_FILL, .element = 2, .x = 28, .y = 4, .w = 24, .h = 24, .colour = RGBA(255, 0, 0, 255)};
    fr.count = 2;
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->instances == 1 && rec->kind_instances[UMBER_STAT_MATERIAL] == 1 &&
           rec->kind_instances[UMBER_STAT_FILL] == 0);
    assert(memcmp(px(buf, W, 40, 16), (uint8_t[]){48, 96, 208, 255}, 4) == 0);

    pls[1].backdrop = 1;
    pls[1].fallbacks = UINT32_MAX;
    umber_command glass_max[3] = {
        {.kind = UMBER_FILL,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = (float)W,
         .h = (float)H,
         .colour = RGBA(20, 40, 80, 255)},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 4, .y = 4, .w = 16, .h = 16, .ref = 1},
        {.kind = UMBER_FILL, .element = 3, .x = 28, .y = 4, .w = 24, .h = 24, .colour = RGBA(255, 0, 0, 255)},
    };
    umber_frame gmax_fr = {.commands = glass_max,
                           .count = 3,
                           .clear = RGBA(0, 0, 0, 255),
                           .materials = mats,
                           .material_count = 2,
                           .placements = pls,
                           .placement_count = 2};
    umber_target_capture(t);
    assert(umber_draw(g, t, &gmax_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 1 && rec->kind_instances[UMBER_STAT_MATERIAL] == 1);
    assert(memcmp(px(buf, W, 40, 16), (uint8_t[]){20, 40, 80, 255}, 4) == 0);

    umber_lens lmax = {.opacity = 1.0f, .backdrop = 1, .fallbacks = UINT32_MAX, .tint = {1.0f, 0.0f, 0.0f, 1.0f}};
    umber_command lens_max[3] = {
        glass_max[0],
        {.kind = UMBER_LENS, .element = 2, .x = 4, .y = 4, .w = 16, .h = 16, .ref = 0},
        glass_max[2],
    };
    umber_frame lmax_fr = {
        .commands = lens_max, .count = 3, .lenses = &lmax, .lens_count = 1, .clear = RGBA(0, 0, 0, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &lmax_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 1 && rec->kind_instances[UMBER_STAT_LENS] == 1);
    assert(memcmp(px(buf, W, 40, 16), (uint8_t[]){20, 40, 80, 255}, 4) == 0);

    umber_command turn_max[4] = {
        glass_max[0],
        {.kind = UMBER_TURN, .element = 10, .x = 16, .y = 16, .w = 32, .h = 32, .p = {30.0f}, .ref = UINT32_MAX},
        {.kind = UMBER_MATERIAL, .element = 11, .x = 16, .y = 16, .w = 32, .h = 32, .ref = 1},
        {.kind = UMBER_FILL, .element = 11, .x = 16, .y = 16, .w = 32, .h = 32, .colour = RGBA(240, 200, 30, 255)},
    };
    umber_frame tmax_fr = {.commands = turn_max,
                           .count = 4,
                           .clear = RGBA(0, 0, 0, 255),
                           .materials = mats,
                           .material_count = 2,
                           .placements = pls,
                           .placement_count = 2};
    umber_glass_mode(g, UMBER_GLASS_FALLBACK);
    umber_target_capture(t);
    assert(umber_draw(g, t, &tmax_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 0 && rec->material_bytes == 0);
    assert(memcmp(px(buf, W, 17, 17), (uint8_t[]){240, 200, 30, 255}, 4) == 0);
    umber_glass_mode(g, UMBER_GLASS_FULL);

    /* 3. Frames without surviving material instances upload zero material bytes. */
    umber_command flat_cmd = {
        .kind = UMBER_FILL, .element = 1, .x = 4, .y = 4, .w = 16, .h = 16, .colour = RGBA(100, 150, 200, 255)};
    umber_frame flat_fr = {.commands = &flat_cmd,
                           .count = 1,
                           .clear = RGBA(0, 0, 0, 255),
                           .materials = mats,
                           .material_count = 2,
                           .placements = pls,
                           .placement_count = 2};
    assert(umber_draw(g, t, &flat_fr, rec) && umber_finish(g, rec));
    assert(rec->material_bytes == 0);

    int32_t empty_clip[4] = {0, 0, 4, 4};
    umber_command clipped_mat = {
        .kind = UMBER_MATERIAL, .clip = 1, .element = 1, .x = 32, .y = 32, .w = 16, .h = 16, .ref = 0};
    pls[0].fallbacks = 0;
    umber_frame clip_fr = {.commands = &clipped_mat,
                           .count = 1,
                           .clips = empty_clip,
                           .clip_count = 1,
                           .clear = RGBA(0, 0, 0, 255),
                           .materials = mats,
                           .material_count = 2,
                           .placements = pls,
                           .placement_count = 2};
    assert(umber_draw(g, t, &clip_fr, rec) && umber_finish(g, rec));
    assert(rec->instances == 0 && rec->material_bytes == 0);

    /* 4. Non-finite/out-of-range material, fold, and studio inputs normalize deterministically. */
    umber_material clean_m = umber_default_material();
    clean_m.studio_gain = 0.0f;
    clean_m.transmission = 1.0f;
    clean_m.tint[1] = 1.0f;
    clean_m.tint[3] = 1.0f;
    umber_material_placement clean_p = umber_default_placement(0);
    clean_p.backdrop = 1;
    umber_command san_cmds[2] = {
        {.kind = UMBER_FILL, .element = 1, .x = 12, .y = 2, .w = 40, .h = 56, .colour = RGBA(255, 0, 0, 255)},
        {.kind = UMBER_MATERIAL, .element = 2, .x = 16, .y = 8, .w = 24, .h = 40, .ref = 0},
    };
    umber_frame clean_fr = {.commands = san_cmds,
                            .count = 2,
                            .clear = RGBA(0, 0, 255, 255),
                            .materials = &clean_m,
                            .material_count = 1,
                            .placements = &clean_p,
                            .placement_count = 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &clean_fr, rec) && umber_finish(g, rec) && umber_target_read(t, ref, bytes));
    assert(memcmp(px(ref, W, 28, 28), (uint8_t[]){0, 255, 0, 255}, 4) == 0);

    umber_material dirty_m = clean_m;
    dirty_m.frost = -10.0f;
    dirty_m.refraction = NAN;
    dirty_m.rim_band = -6.0f;
    dirty_m.rim_curve = INFINITY;
    dirty_m.edge_gain = INFINITY;
    dirty_m.rim_scatter = -2.0f;
    dirty_m.bulge = NAN;
    dirty_m.vivid = NAN;
    umber_material_placement dirty_p = clean_p;
    dirty_p.fold = 28.0f;
    dirty_p.waist = INFINITY;
    dirty_p.span = INFINITY;
    umber_studio dirty_s = umber_default_studio();
    dirty_s.lights[0].dir[0] = NAN;
    dirty_s.lights[0].half_angle_x = -INFINITY;
    dirty_s.shadow_alpha = NAN;
    umber_frame dirty_fr = clean_fr;
    dirty_fr.materials = &dirty_m;
    dirty_fr.placements = &dirty_p;
    dirty_fr.studio = &dirty_s;
    umber_target_capture(t);
    assert(umber_draw(g, t, &dirty_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 1 && memcmp(buf, ref, bytes) == 0);

    dirty_m.frost = INFINITY;
    umber_target_capture(t);
    assert(umber_draw(g, t, &dirty_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 1 && memcmp(buf, ref, bytes) == 0);

    dirty_m.frost = NAN;
    umber_target_capture(t);
    assert(umber_draw(g, t, &dirty_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 1 && memcmp(buf, ref, bytes) == 0);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(ref);
    free(buf);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_material_eligibility_and_compaction(void) {
    enum { W = 64, H = 64 };
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    size_t bytes = (size_t)W * H * 4;
    uint8_t *buf = malloc(bytes);
    uint8_t *ref = malloc(bytes);
    assert(g != NULL && t != NULL && rec != NULL && buf != NULL && ref != NULL);
    umber_recording(g, UMBER_RECORD_KINDS | UMBER_RECORD_LENSES);
    umber_faults(g, UMBER_FAULT_UNDITHERED);

    /* 1. 64 invisible glass placements must not exhaust takes before a visible glass pane. */
    umber_material glass = umber_default_material();
    glass.studio_gain = 0.0f;
    glass.transmission = 1.0f;
    glass.tint[0] = 1.0f;
    glass.tint[3] = 1.0f;
    glass.fallback_colour[0] = 0.0f;
    glass.fallback_colour[1] = 1.0f;
    glass.fallback_colour[2] = 0.0f;
    umber_material_placement gp = umber_default_placement(0);
    int32_t miss_clip[4] = {21, 0, 2, 2};
    umber_command gcmds[UMBER_MAX_LENSES + 1];
    memset(gcmds, 0, sizeof gcmds);
    uint32_t last = UMBER_MAX_LENSES;
    gcmds[last] = (umber_command){.kind = UMBER_MATERIAL, .x = 16, .y = 16, .w = 8, .h = 8, .element = 500};
    umber_frame single_fr = {.commands = gcmds + last,
                             .count = 1,
                             .clear = RGBA(0, 0, 0, 255),
                             .materials = &glass,
                             .material_count = 1,
                             .placements = &gp,
                             .placement_count = 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &single_fr, rec) && umber_finish(g, rec) && umber_target_read(t, ref, bytes));
    assert(rec->lenses == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
    assert(rec->material_bytes == sizeof(umber_gpu_material) + sizeof(umber_gpu_studio));
    assert(memcmp(px(ref, W, 20, 20), (uint8_t[]){255, 0, 0, 255}, 4) == 0);

    umber_frame gfr = {.commands = gcmds,
                       .count = last + 1,
                       .clips = miss_clip,
                       .clip_count = 1,
                       .clear = RGBA(0, 0, 0, 255),
                       .materials = &glass,
                       .material_count = 1,
                       .placements = &gp,
                       .placement_count = 1};
    const float bad_widths[4] = {0.0f, 4.0f, NAN, -1.0f};
    for (int test = 0; test < 4; test++) {
        for (uint32_t i = 0; i < last; i++) {
            gcmds[i] = (umber_command){.kind = UMBER_MATERIAL, .w = bad_widths[test], .h = 4, .clip = test == 1};
        }
        umber_target_capture(t);
        assert(umber_draw(g, t, &gfr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
        assert(rec->lenses == 1 && rec->lens_fallbacks == 0);
        assert(rec->kind_instances[UMBER_STAT_MATERIAL] == 1);
        assert(rec->lens_rows[last].outcome == UMBER_LENS_GLASS);
        assert(rec->material_bytes == 0u);
        assert(memcmp(px(buf, W, 20, 20), px(ref, W, 20, 20), 4) == 0);
    }

    /* Clipped glass with fallbacks=1 must skip its fallback span without painting it or uploading materials. */
    umber_material_placement gp_fb = gp;
    gp_fb.fallbacks = 1;
    umber_command fb_cmds[2] = {
        {.kind = UMBER_MATERIAL, .x = 0, .y = 0, .w = 4, .h = 4, .clip = 1, .ref = 0},
        {.kind = UMBER_FILL, .x = 16, .y = 16, .w = 8, .h = 8, .colour = RGBA(0, 0, 255, 255)},
    };
    umber_frame fb_fr = {.commands = fb_cmds,
                         .count = 2,
                         .clips = miss_clip,
                         .clip_count = 1,
                         .clear = RGBA(10, 20, 30, 255),
                         .materials = &glass,
                         .material_count = 1,
                         .placements = &gp_fb,
                         .placement_count = 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fb_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 0 && rec->lens_fallbacks == 0 && rec->material_bytes == 0);
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_UNSEEN);
    assert(memcmp(px(buf, W, 20, 20), (uint8_t[]){10, 20, 30, 255}, 4) == 0);

    /* 1b. Clipped glass in disabled or no-backdrops mode still runs caller fallback (material and legacy lens). */
    umber_lens clip_lens = {.opacity = 0.5f, .fallbacks = 1, .tint = {1.0f, 0.0f, 0.0f, 1.0f}};
    fb_fr.lenses = &clip_lens;
    fb_fr.lens_count = 1;
    for (int legacy = 0; legacy < 2; legacy++) {
        fb_cmds[0].kind = legacy ? UMBER_LENS : UMBER_MATERIAL;
        umber_glass_mode(g, UMBER_GLASS_FALLBACK);
        umber_target_capture(t);
        assert(umber_draw(g, t, &fb_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
        assert(rec->lenses == 0 && rec->lens_fallbacks == 1 && rec->lens_rows[0].outcome == UMBER_LENS_DISABLED);
        assert(memcmp(px(buf, W, 20, 20), (uint8_t[]){0, 0, 255, 255}, 4) == 0);
        umber_glass_mode(g, UMBER_GLASS_FULL);
        b->no_lenses = true;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fb_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
        assert(rec->lenses == 0 && rec->lens_fallbacks == 1 && rec->lens_rows[0].outcome == UMBER_LENS_NO_BACKDROPS);
        assert(memcmp(px(buf, W, 20, 20), (uint8_t[]){0, 0, 255, 255}, 4) == 0);
        b->no_lenses = false;
    }
    fb_cmds[0].kind = UMBER_MATERIAL;

    /* 1c. Partially occluded folded opaque material stays inside its box and preserves boundary AA;
     * legacy folded UMBER_LENS preserves AA in the padded strip under partial occlusion. */
    umber_material fold_mat = umber_default_material();
    umber_material_placement fold_pl = umber_default_placement(0);
    fold_pl.fold = 17.0f;
    fold_pl.waist = 10.0f;
    fold_pl.span = 1.6f;
    umber_command fold_cmds[2] = {
        {.kind = UMBER_MATERIAL, .x = 8.0f, .y = 4.0f, .w = 16.0f, .h = 24.0f, .ref = 0},
        {.kind = UMBER_FILL, .x = 6.0f, .y = 2.0f, .w = 7.0f, .h = 28.0f, .colour = RGBA(255, 0, 0, 255)},
    };
    umber_frame fold_fr = {.commands = fold_cmds,
                           .count = 1,
                           .clear = RGBA(0, 0, 0, 255),
                           .materials = &fold_mat,
                           .material_count = 1,
                           .placements = &fold_pl,
                           .placement_count = 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fold_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(px(buf, W, 24, 15)[0] == 0);
    uint8_t fold_alone = px(buf, W, 23, 15)[0];
    assert(fold_alone > 0);
    fold_fr.count = 2;
    umber_target_capture(t);
    assert(umber_draw(g, t, &fold_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(px(buf, W, 24, 15)[0] == 0);
    assert(px(buf, W, 23, 15)[0] == fold_alone);

    umber_lens fold_lens = {
        .opacity = 1.0f, .fold = 17.0f, .waist = 10.0f, .span = 1.6f, .tint = {1.0f, 1.0f, 1.0f, 1.0f}};
    umber_command flens_cmds[2] = {
        {.kind = UMBER_LENS, .x = 8.0f, .y = 4.0f, .w = 16.0f, .h = 24.0f, .ref = 0},
        fold_cmds[1],
    };
    umber_frame flens_fr = {
        .commands = flens_cmds, .count = 1, .lenses = &fold_lens, .lens_count = 1, .clear = RGBA(0, 0, 0, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &flens_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    uint8_t flens_alone = px(buf, W, 24, 15)[0];
    assert(flens_alone > 0);
    flens_fr.count = 2;
    umber_target_capture(t);
    assert(umber_draw(g, t, &flens_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(px(buf, W, 24, 15)[0] == flens_alone);

    /* 2. Mixed clipped + visible distinct opaque materials upload only the surviving row. */
    umber_material omats[8];
    umber_material_placement opls[8];
    umber_command ocmds[8];
    memset(ocmds, 0, sizeof ocmds);
    int32_t corner_clip[4] = {0, 0, 4, 4};
    for (uint32_t i = 0; i < 8; i++) {
        omats[i] = umber_default_material();
        omats[i].studio_gain = 0.0f;
        omats[i].base_colour[0] = i == 5 ? 0.0f : 1.0f;
        omats[i].base_colour[1] = i == 5 ? 1.0f : 0.0f;
        omats[i].base_colour[2] = i == 5 ? 1.0f : 0.0f;
        opls[i] = umber_default_placement(i);
        ocmds[i] = (umber_command){.kind = UMBER_MATERIAL, .x = 16, .y = 16, .w = 8, .h = 8, .ref = i, .clip = i != 5};
    }
    umber_frame ofr = {.commands = ocmds,
                       .count = 8,
                       .clips = corner_clip,
                       .clip_count = 1,
                       .clear = RGBA(0, 0, 0, 255),
                       .materials = omats,
                       .material_count = 8,
                       .placements = opls,
                       .placement_count = 8};
    umber_target_capture(t);
    assert(umber_draw(g, t, &ofr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->kind_instances[UMBER_STAT_MATERIAL] == 1);
    assert(rec->material_bytes == sizeof(umber_gpu_material) + sizeof(umber_gpu_studio));
    assert(memcmp(px(buf, W, 20, 20), (uint8_t[]){0, 255, 255, 255}, 4) == 0);

    /* 3. Fully occluded opaque material uploads zero material bytes; mixed occluded + surviving compacts indices. */
    umber_command occ_only[2] = {
        {.kind = UMBER_MATERIAL, .x = 8, .y = 8, .w = 16, .h = 16, .ref = 0},
        {.kind = UMBER_FILL, .x = 4, .y = 4, .w = 24, .h = 24, .colour = RGBA(0, 0, 255, 255)},
    };
    umber_frame occ_fr = {.commands = occ_only,
                          .count = 2,
                          .clear = RGBA(0, 0, 0, 255),
                          .materials = omats,
                          .material_count = 8,
                          .placements = opls,
                          .placement_count = 8};
    umber_target_capture(t);
    assert(umber_draw(g, t, &occ_fr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->kind_instances[UMBER_STAT_MATERIAL] == 0 && rec->material_bytes == 0);
    assert(memcmp(px(buf, W, 16, 16), (uint8_t[]){0, 0, 255, 255}, 4) == 0);

    umber_material cmats[4];
    umber_material_placement cpls[4];
    for (uint32_t i = 0; i < 4; i++) {
        cmats[i] = umber_default_material();
        cmats[i].studio_gain = 0.0f;
        cpls[i] = umber_default_placement(i);
    }
    cmats[0].base_colour[0] = 1.0f;
    cmats[0].base_colour[1] = 0.0f;
    cmats[0].base_colour[2] = 0.0f;
    cmats[1].base_colour[0] = 0.0f;
    cmats[1].base_colour[1] = 1.0f;
    cmats[1].base_colour[2] = 0.0f;
    cmats[2].base_colour[0] = 0.0f;
    cmats[2].base_colour[1] = 0.0f;
    cmats[2].base_colour[2] = 1.0f;
    cmats[3].base_colour[0] = 1.0f;
    cmats[3].base_colour[1] = 1.0f;
    cmats[3].base_colour[2] = 0.0f;
    umber_command ccmds[6] = {
        {.kind = UMBER_MATERIAL, .x = 4, .y = 4, .w = 8, .h = 8, .ref = 0},
        {.kind = UMBER_FILL, .x = 2, .y = 2, .w = 12, .h = 12, .colour = RGBA(10, 10, 10, 255)},
        {.kind = UMBER_MATERIAL, .x = 16, .y = 4, .w = 8, .h = 8, .ref = 1},
        {.kind = UMBER_MATERIAL, .x = 28, .y = 4, .w = 8, .h = 8, .ref = 2},
        {.kind = UMBER_FILL, .x = 26, .y = 2, .w = 12, .h = 12, .colour = RGBA(10, 10, 10, 255)},
        {.kind = UMBER_MATERIAL, .x = 40, .y = 4, .w = 8, .h = 8, .ref = 3},
    };
    umber_frame cfr = {.commands = ccmds,
                       .count = 6,
                       .clear = RGBA(0, 0, 0, 255),
                       .materials = cmats,
                       .material_count = 4,
                       .placements = cpls,
                       .placement_count = 4};
    umber_target_capture(t);
    assert(umber_draw(g, t, &cfr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->kind_instances[UMBER_STAT_MATERIAL] == 2);
    assert(rec->material_bytes == 2u * sizeof(umber_gpu_material) + sizeof(umber_gpu_studio));
    assert(memcmp(px(buf, W, 8, 8), (uint8_t[]){10, 10, 10, 255}, 4) == 0);
    assert(memcmp(px(buf, W, 20, 8), (uint8_t[]){0, 255, 0, 255}, 4) == 0);
    assert(memcmp(px(buf, W, 32, 8), (uint8_t[]){10, 10, 10, 255}, 4) == 0);
    assert(memcmp(px(buf, W, 44, 8), (uint8_t[]){255, 255, 0, 255}, 4) == 0);

    /* 4. Legacy UMBER_LENS with NaN or negative deviation normalizes cleanly. */
    umber_lens clean_lens = {.deviation = 0.0f, .opacity = 1.0f, .backdrop = 1, .tint = {0.0f, 1.0f, 0.0f, 1.0f}};
    umber_command lcmds[2] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(255, 0, 0, 255)},
        {.kind = UMBER_LENS, .x = 16, .y = 16, .w = 16, .h = 16, .ref = 0},
    };
    umber_frame lfr = {.commands = lcmds, .count = 2, .lenses = &clean_lens, .lens_count = 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &lfr, rec) && umber_finish(g, rec) && umber_target_read(t, ref, bytes));
    assert(rec->lenses == 1);

    umber_lens nan_lens = clean_lens;
    nan_lens.deviation = NAN;
    lfr.lenses = &nan_lens;
    umber_target_capture(t);
    assert(umber_draw(g, t, &lfr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 1 && memcmp(buf, ref, bytes) == 0);

    nan_lens.deviation = -4.0f;
    umber_target_capture(t);
    assert(umber_draw(g, t, &lfr, rec) && umber_finish(g, rec) && umber_target_read(t, buf, bytes));
    assert(rec->lenses == 1 && memcmp(buf, ref, bytes) == 0);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(ref);
    free(buf);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

typedef struct mat_geom_case {
    const char *name;
    int width, height;
    float box[4];
    float radii[4];
    float frost;
    float refraction;
    float rim_band;
    float rim_curve;
    float edge_gain;
    float rim_scatter;
    float bulge;
    float vivid;
    float tint[4];
    float fold, waist, span;
} mat_geom_case;

static int run_mat_geom_case(umber *g, umber_backend *b, const mat_geom_case *tc, uint32_t bg_count,
                             const corpus_rect *bg, uint32_t clear, umber_record *rec) {
    char why[256] = "";
    size_t bytes = (size_t)tc->width * (size_t)tc->height * 4;
    uint8_t *gpu_px = calloc(bytes, 1);
    uint8_t *ref_px = calloc(bytes, 1);
    assert(gpu_px != NULL && ref_px != NULL);
    umber_target *t = umber_offscreen_target(b, tc->width, tc->height, why, sizeof why);
    assert(t != NULL);

    umber_command cmds[32];
    uint32_t n = 0;
    for (uint32_t k = 0; k < bg_count; k++) {
        cmds[n++] = (umber_command){
            .kind = bg[k].punch ? UMBER_PUNCH : UMBER_FILL,
            .element = k + 1,
            .x = (float)bg[k].x,
            .y = (float)bg[k].y,
            .w = (float)bg[k].w,
            .h = (float)bg[k].h,
            .colour = bg[k].colour,
        };
    }
    umber_material mat = umber_default_material();
    mat.transmission = 1.0f;
    mat.frost = tc->frost;
    mat.frost_space = UMBER_FROST_LINEAR;
    mat.refraction = tc->refraction;
    mat.rim_band = tc->rim_band;
    mat.rim_curve = tc->rim_curve;
    mat.edge_gain = tc->edge_gain;
    mat.rim_scatter = tc->rim_scatter;
    mat.bulge = tc->bulge;
    mat.vivid = tc->vivid;
    memcpy(mat.tint, tc->tint, sizeof mat.tint);
    mat.studio_gain = 0.0f;
    umber_material_placement pl = umber_default_placement(0);
    pl.backdrop = n;
    pl.fold = tc->fold;
    pl.waist = tc->waist;
    pl.span = tc->span;
    umber_command mc = {
        .kind = UMBER_MATERIAL,
        .element = 100,
        .x = tc->box[0],
        .y = tc->box[1],
        .w = tc->box[2],
        .h = tc->box[3],
        .ref = 0,
    };
    memcpy(mc.radii, tc->radii, sizeof mc.radii);
    cmds[n++] = mc;
    umber_frame fr = {
        .commands = cmds,
        .count = n,
        .clear = clear,
        .materials = &mat,
        .material_count = 1,
        .placements = &pl,
        .placement_count = 1,
    };
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
    assert(rec->lenses == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);

    render_rects_cpu(tc->width, tc->height, clear, bg, (int)bg_count, ref_px);
    umber_ref_material rmat = umber_ref_default_material();
    rmat.transmission = 1.0f;
    rmat.frost = tc->frost;
    rmat.frost_space = UMBER_REF_FROST_LINEAR;
    rmat.compat_flags = 0;
    rmat.refraction = tc->refraction;
    rmat.ior = 1.0f;
    rmat.rim_band = tc->rim_band;
    rmat.rim_curve = tc->rim_curve;
    rmat.edge_gain = tc->edge_gain;
    rmat.rim_scatter = tc->rim_scatter;
    rmat.bulge = tc->bulge;
    rmat.vivid = tc->vivid;
    memcpy(rmat.tint, tc->tint, sizeof rmat.tint);
    rmat.studio_gain = 0.0f;
    umber_ref_placement rpl = {
        .box = {tc->box[0], tc->box[1], tc->box[2], tc->box[3]},
        .radii = {tc->radii[0], tc->radii[1], tc->radii[2], tc->radii[3]},
        .fold = tc->fold,
        .waist = tc->waist,
        .span = tc->span,
        .opacity = 1.0f,
        .viewport = {(float)tc->width, (float)tc->height},
    };
    assert(umber_ref_composite_rgba8(ref_px, tc->width, tc->height, NULL, &rmat, NULL, &rpl, false) == 1);
    int diff = max_rgba_diff(ref_px, gpu_px, bytes);
    umber_target_close(t);
    free(gpu_px);
    free(ref_px);
    return diff;
}

static void test_material_geometry_and_bulge(void) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    assert(g != NULL);
    umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_KINDS);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    static const corpus_rect bg[] = {
        {0, 0, 48, 48, RGBA(224, 68, 52, 255), false},    {48, 0, 48, 48, RGBA(44, 174, 118, 255), false},
        {0, 48, 48, 48, RGBA(52, 112, 232, 255), false},  {48, 48, 48, 48, RGBA(242, 202, 54, 255), false},
        {0, 38, 96, 8, RGBA(246, 246, 250, 255), false},  {42, 0, 12, 96, RGBA(26, 22, 44, 255), false},
        {20, 16, 10, 64, RGBA(250, 140, 40, 255), false}, {66, 16, 10, 64, RGBA(180, 60, 220, 255), false},
    };
    const uint32_t bg_n = (uint32_t)(sizeof bg / sizeof *bg);
    const uint32_t clear = RGBA(20, 24, 34, 255);

    static const mat_geom_case cases[] = {
        {.name = "pill_bulge_convex",
         .width = 96,
         .height = 96,
         .box = {20, 32, 56, 32},
         .radii = {16, 16, 16, 16},
         .frost = 1.0f,
         .refraction = 8.0f,
         .rim_band = 8.0f,
         .rim_curve = 0.5f,
         .edge_gain = 0.7f,
         .rim_scatter = 4.0f,
         .bulge = 0.4f,
         .vivid = 0.25f,
         .tint = {1.0f, 1.0f, 1.0f, 0.10f}},
        {.name = "square_bulge_minify",
         .width = 96,
         .height = 96,
         .box = {26, 26, 44, 44},
         .radii = {10, 10, 10, 10},
         .frost = 1.0f,
         .refraction = 10.0f,
         .rim_band = 10.0f,
         .rim_curve = 0.25f,
         .edge_gain = 0.5f,
         .rim_scatter = 0.0f,
         .bulge = -0.45f,
         .vivid = 0.1f,
         .tint = {0.95f, 0.98f, 1.0f, 0.08f}},
        {.name = "wide_bar_bulge_zero",
         .width = 96,
         .height = 96,
         .box = {10, 36, 76, 24},
         .radii = {12, 12, 12, 12},
         .frost = 1.25f,
         .refraction = 6.0f,
         .rim_band = 10.0f,
         .rim_curve = 0.8f,
         .edge_gain = 0.8f,
         .rim_scatter = 6.0f,
         .bulge = 0.0f,
         .vivid = 0.3f,
         .tint = {1.0f, 1.0f, 1.0f, 0.12f}},
        {.name = "tall_panel_inverted",
         .width = 96,
         .height = 96,
         .box = {34, 12, 28, 72},
         .radii = {8, 8, 8, 8},
         .frost = 1.0f,
         .refraction = 14.0f,
         .rim_band = 6.0f,
         .rim_curve = 0.0f,
         .edge_gain = 0.0f,
         .rim_scatter = 0.0f,
         .bulge = 0.55f,
         .vivid = 0.0f,
         .tint = {1.0f, 1.0f, 1.0f, 0.06f}},
        {.name = "neg_refract_pos_bulge",
         .width = 96,
         .height = 96,
         .box = {12, 30, 72, 36},
         .radii = {14, 14, 14, 14},
         .frost = 1.5f,
         .refraction = -10.0f,
         .rim_band = 12.0f,
         .rim_curve = 0.6f,
         .edge_gain = 0.9f,
         .rim_scatter = 8.0f,
         .bulge = 0.4f,
         .vivid = 0.2f,
         .tint = {0.9f, 0.95f, 1.0f, 0.14f}},
        {.name = "folded_dome_half_waist",
         .width = 96,
         .height = 96,
         .box = {32, 12, 32, 72},
         .radii = {16, 16, 16, 16},
         .frost = 1.0f,
         .refraction = 6.0f,
         .rim_band = 8.0f,
         .rim_curve = 0.5f,
         .edge_gain = 0.6f,
         .rim_scatter = 4.0f,
         .bulge = 0.5f,
         .vivid = 0.15f,
         .tint = {1.0f, 1.0f, 1.0f, 0.08f},
         .fold = 48.0f,
         .waist = 8.0f,
         .span = 16.0f},
        {.name = "folded_dome_near_closed",
         .width = 96,
         .height = 96,
         .box = {32, 12, 32, 72},
         .radii = {16, 16, 16, 16},
         .frost = 1.0f,
         .refraction = 6.0f,
         .rim_band = 8.0f,
         .rim_curve = 0.4f,
         .edge_gain = 0.5f,
         .rim_scatter = 4.0f,
         .bulge = 0.5f,
         .vivid = 0.1f,
         .tint = {1.0f, 1.0f, 1.0f, 0.08f},
         .fold = 48.0f,
         .waist = 14.4f,
         .span = 16.0f},
        {.name = "wide_band_rail_rod",
         .width = 96,
         .height = 96,
         .box = {46, 16, 4, 64},
         .radii = {2, 2, 2, 2},
         .frost = 0.5f,
         .refraction = -12.0f,
         .rim_band = 14.0f,
         .rim_curve = 0.0f,
         .edge_gain = 0.0f,
         .rim_scatter = 6.0f,
         .bulge = 0.0f,
         .vivid = 0.2f,
         .tint = {1.0f, 1.0f, 1.0f, 0.10f}},
        {.name = "sharp_corners_chamfer",
         .width = 96,
         .height = 96,
         .box = {24, 30, 48, 36},
         .radii = {0, 0, 0, 0},
         .frost = 0.5f,
         .refraction = -16.0f,
         .rim_band = 14.0f,
         .rim_curve = 0.5f,
         .edge_gain = 0.8f,
         .rim_scatter = 4.0f,
         .bulge = 0.0f,
         .vivid = 0.2f,
         .tint = {1.0f, 1.0f, 1.0f, 0.10f}},
        {.name = "unequal_corners_edge_gain",
         .width = 96,
         .height = 96,
         .box = {32, 32, 32, 32},
         .radii = {0, 12, 12, 0},
         .frost = 0.5f,
         .refraction = -12.0f,
         .rim_band = 10.0f,
         .rim_curve = 1.0f,
         .edge_gain = 1.0f,
         .rim_scatter = 0.0f,
         .bulge = 0.0f,
         .vivid = 0.0f,
         .tint = {1.0f, 1.0f, 1.0f, 0.06f}},
    };
    const char *prof = test_profile == NATIVE ? "vk13" : "note10";
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        int diff = run_mat_geom_case(g, b, &cases[i], bg_n, bg, clear, rec);
        printf("mat_geom[%s] %-24s max_diff=%d region=[%d,%d,%d,%d]\n", prof, cases[i].name, diff,
               rec->lens_rows[0].region[0], rec->lens_rows[0].region[1], rec->lens_rows[0].region[2],
               rec->lens_rows[0].region[3]);
        assert(diff <= 1);
    }

    /* Closed-form take margin enlargement for folded bulge + extreme tiny span PAST_BUDGET safety. */
    mat_geom_case flat_fold = cases[5];
    flat_fold.bulge = 0.0f;
    assert(run_mat_geom_case(g, b, &flat_fold, bg_n, bg, clear, rec) <= 1);
    int32_t flat_w = rec->lens_rows[0].region[2];
    int32_t flat_h = rec->lens_rows[0].region[3];
    assert(run_mat_geom_case(g, b, &cases[5], bg_n, bg, clear, rec) <= 1);
    assert(rec->lens_rows[0].region[2] > flat_w && rec->lens_rows[0].region[3] > flat_h);

    umber_target *st = umber_offscreen_target(b, 64, 64, why, sizeof why);
    assert(st != NULL);
    uint8_t *sbuf = calloc(64 * 64 * 4, 1);
    assert(sbuf != NULL);
    umber_material tiny_m = umber_default_material();
    tiny_m.studio_gain = 0.0f;
    tiny_m.transmission = 1.0f;
    tiny_m.frost = 1.0f;
    tiny_m.refraction = 8.0f;
    tiny_m.bulge = 1.0f;
    tiny_m.fallback_colour[0] = 0.2f;
    tiny_m.fallback_colour[1] = 0.8f;
    tiny_m.fallback_colour[2] = 0.4f;
    umber_material_placement tiny_p = umber_default_placement(0);
    tiny_p.backdrop = 0;
    tiny_p.fold = 32.0f;
    tiny_p.waist = 8.0f;
    tiny_p.span = 1e-6f;
    umber_command tiny_cmd = {.kind = UMBER_MATERIAL, .element = 1, .x = 16, .y = 8, .w = 32, .h = 48, .ref = 0};
    umber_frame tiny_fr = {.commands = &tiny_cmd,
                           .count = 1,
                           .clear = RGBA(10, 10, 10, 255),
                           .materials = &tiny_m,
                           .material_count = 1,
                           .placements = &tiny_p,
                           .placement_count = 1};
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_target_capture(st);
    assert(umber_draw(g, st, &tiny_fr, rec) && umber_finish(g, rec) && umber_target_read(st, sbuf, 64 * 64 * 4));
    assert(rec->lenses == 0 && rec->lens_fallbacks == 1 && rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET);
    assert(abs((int)px(sbuf, 64, 32, 32)[0] - 51) <= 1 && abs((int)px(sbuf, 64, 32, 32)[1] - 204) <= 1 &&
           abs((int)px(sbuf, 64, 32, 32)[2] - 102) <= 1);

    /* Opaque folded material with extreme tiny span (1e-20) renders without NaN or validation errors. */
    tiny_m.transmission = 0.0f;
    tiny_m.base_colour[0] = 0.8f;
    tiny_m.base_colour[1] = 0.2f;
    tiny_m.base_colour[2] = 0.6f;
    tiny_p.span = 1e-20f;
    umber_target_capture(st);
    assert(umber_draw(g, st, &tiny_fr, rec) && umber_finish(g, rec) && umber_target_read(st, sbuf, 64 * 64 * 4));
    assert(abs((int)px(sbuf, 64, 32, 16)[0] - 204) <= 1 && abs((int)px(sbuf, 64, 32, 16)[2] - 153) <= 1);

    /* Folded exterior AA parity (shallow, steep, narrow, distant closure, near-tangent, empty, subnormal, occlusion). */
    enum { RW = 64, RH = 64, RBYTES = RW * RH * 4 };
    uint8_t *rbg = malloc(RBYTES);
    uint8_t *ract = malloc(RBYTES);
    uint8_t *rexp = malloc(RBYTES);
    uint8_t *rocc = malloc(RBYTES);
    assert(rbg != NULL && ract != NULL && rexp != NULL && rocc != NULL);
    for (int y = 0; y < RH; y++) {
        for (int x = 0; x < RW; x++) {
            uint8_t *p = rbg + 4 * (y * RW + x);
            p[0] = (uint8_t)(25 + ((x * 73) % 207));
            p[1] = (uint8_t)(13 + ((y * 19) % 230));
            p[2] = (uint8_t)(14 + (((x + y) * 41) % 225));
            p[3] = 255;
        }
    }
    assert(umber_image(g, 1, RW, RH, rbg) == 1);
    umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_KINDS);

    static const struct {
        float x, y, fold, waist, span;
        float radii[4];
        bool check_occlusion;
        int check_x, check_y;
        uint8_t expect_opaque;
    } fold_cases[] = {
        {8.0f, 4.0f, 16.0f, 3.0f, 16.0f, {0}, false, -1, -1, 0},
        {8.0f, 4.0f, 17.0f, 10.0f, 1.6f, {0}, false, -1, -1, 0},
        {8.0f, 4.0f, 16.5f, 5.0f, 0.1f, {0}, false, -1, -1, 0},
        {8.0f, 4.0f, 16.5f, 5.0f, 2e-38f, {0}, false, -1, -1, 0},
        {8.25f, 4.0f, 16.0f, 5.0f, 2.0f, {0}, true, -1, -1, 0},
        {8.0f, 4.0f, 16.25f, 1000.0f, 4.0f, {0}, false, 15, 19, 0},
        {8.25f, 4.0f, 16.5f, FLT_MAX, FLT_MAX, {3, 5, 1, 4}, false, 15, 19, 0},
        {8.25f, 4.0f, 16.5f, 5.0f, FLT_TRUE_MIN, {3, 5, 1, 4}, false, 9, 16, 128},
        {8.25f, 4.0f, -0x1.6478c6p+5f, 0x1.5a4552p+6f, 0x1.362e68p+6f, {3, 5, 6, 7}, false, 15, 21, 0},
        {8.25f, 4.0f, -0x1.6478c6p+5f, 0x1.5a4558p+6f, 0x1.362e68p+6f, {3, 5, 6, 7}, false, 18, 22, 111},
        {8.25f, 4.0f, -0x1.6478c6p+5f, 0x1.5a458p+6f, 0x1.362e68p+6f, {3, 5, 6, 7}, false, -1, -1, 0},
        {8.25f, 4.0f, 0x1p+24f, 0x1p+46f, 0x1p+24f, {3, 5, 6, 7}, false, 16, 16, 0},
        {8.25f, 4.0f, 0x1p+28f, 0x1p+54f, 0x1p+28f, {3, 5, 6, 7}, false, 16, 16, 0},
        {8.25f, 4.0f, 0x1p+50f, 0x1p+98f, 0x1p+50f, {3, 5, 6, 7}, false, 16, 16, 0},
        {8.25f, 4.0f, 0x1p+51f, 0x1p+100f, 0x1p+51f, {3, 5, 6, 7}, false, 16, 16, 0},
        {8.25f, 0.0f, 0x1p+24f, 0x1p+47f, 0x1p+24f, {3, 5, 6, 7}, false, 16, 16, 0},
    };
    for (size_t i = 0; i < sizeof fold_cases / sizeof *fold_cases; i++) {
        umber_command fshape = {
            .kind = UMBER_MATERIAL, .x = fold_cases[i].x, .y = fold_cases[i].y, .w = 16, .h = 24, .element = 2};
        memcpy(fshape.radii, fold_cases[i].radii, sizeof fshape.radii);
        umber_material_placement fpl = umber_default_placement(0);
        fpl.fold = fold_cases[i].fold;
        fpl.waist = fold_cases[i].waist;
        fpl.span = fold_cases[i].span;
        umber_ref_placement rp = {
            .box = {fshape.x, fshape.y, fshape.w, fshape.h},
            .opacity = 1.0f,
            .fold = fpl.fold,
            .waist = fpl.waist,
            .span = fpl.span,
            .viewport = {RW, RH},
        };
        memcpy(rp.radii, fold_cases[i].radii, sizeof rp.radii);
        umber_material opq = umber_default_material();
        opq.studio_gain = 0.0f;
        umber_ref_material rm = umber_ref_default_material();
        rm.frost_space = UMBER_REF_FROST_LINEAR;
        rm.compat_flags = 0;
        rm.ior = 1.0f;
        rm.studio_gain = 0.0f;
        rm.dither = 0.0f;

        /* Opaque folded parity. */
        fpl.backdrop = 0;
        umber_frame ofr = {.commands = &fshape,
                           .count = 1,
                           .materials = &opq,
                           .material_count = 1,
                           .placements = &fpl,
                           .placement_count = 1};
        umber_target_capture(st);
        assert(umber_draw(g, st, &ofr, rec) && umber_finish(g, rec) && umber_target_read(st, ract, RBYTES));
        uint64_t unocc_px = rec->kind_pixels[UMBER_STAT_MATERIAL];
        if (fold_cases[i].check_x >= 0) {
            assert(px(ract, RW, fold_cases[i].check_x, fold_cases[i].check_y)[0] == fold_cases[i].expect_opaque);
            assert(px(ract, RW, fold_cases[i].check_x, fold_cases[i].check_y)[3] == fold_cases[i].expect_opaque);
        }
        for (int y = 0; y < RH; y++) {
            for (int x = 0; x < RW; x++) {
                umber_ref_height_sample hs = umber_ref_eval_height(&rm, &rp, (float)x + 0.5f, (float)y + 0.5f);
                memset(rexp + 4 * (y * RW + x), (int)lroundf(255.0f * hs.coverage), 4);
            }
        }
        int omax = 0;
        for (int k = 0; k < RBYTES; k++) {
            int d = abs((int)ract[k] - (int)rexp[k]);
            if (d > omax) {
                omax = d;
            }
        }
        assert(omax <= 1);
        if (fold_cases[i].check_occlusion) {
            umber_command ocmds[2] = {
                fshape,
                {.kind = UMBER_FILL, .x = 6, .y = 0, .w = 7, .h = RH, .colour = RGBA(255, 0, 0, 255), .element = 3},
            };
            umber_frame occfr = {.commands = ocmds,
                                 .count = 2,
                                 .materials = &opq,
                                 .material_count = 1,
                                 .placements = &fpl,
                                 .placement_count = 1};
            umber_target_capture(st);
            assert(umber_draw(g, st, &occfr, rec) && umber_finish(g, rec) && umber_target_read(st, rocc, RBYTES));
            assert(rec->kind_pixels[UMBER_STAT_MATERIAL] < unocc_px);
            for (int y = 0; y < RH; y++) {
                for (int x = 0; x < RW; x++) {
                    if (x < 6 || x >= 13) {
                        assert(memcmp(px(rocc, RW, x, y), px(ract, RW, x, y), 4) == 0);
                    }
                }
            }
        }

        /* Glass folded parity. */
        umber_material gls = umber_default_material();
        gls.studio_gain = 0.0f;
        gls.transmission = 1.0f;
        gls.frost = 0.5f;
        gls.tint[0] = 1.0f;
        gls.tint[3] = 1.0f;
        fpl.backdrop = 1;
        umber_command gcmds[2] = {
            {.kind = UMBER_IMAGE, .w = RW, .h = RH, .colour = UINT32_MAX, .ref = 1, .element = 1},
            fshape,
        };
        umber_frame gfr = {.commands = gcmds,
                           .count = 2,
                           .materials = &gls,
                           .material_count = 1,
                           .placements = &fpl,
                           .placement_count = 1};
        umber_target_capture(st);
        assert(umber_draw(g, st, &gfr, rec) && umber_finish(g, rec) && umber_target_read(st, ract, RBYTES));
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
        rm.transmission = gls.transmission;
        rm.frost = gls.frost;
        memcpy(rm.tint, gls.tint, sizeof rm.tint);
        memcpy(rexp, rbg, RBYTES);
        assert(umber_ref_composite_rgba8(rexp, RW, RH, NULL, &rm, NULL, &rp, false) == 1);
        int gmax = 0;
        for (int k = 0; k < RBYTES; k++) {
            int d = abs((int)ract[k] - (int)rexp[k]);
            if (d > gmax) {
                gmax = d;
            }
        }
        assert(gmax <= 1);
    }

    /* Float32 extreme-pair stability (large bulge * small refraction, FLT_MAX with zero refraction, tiny span fold). */
    static const struct {
        float bulge, refraction, fold, waist, span;
    } extreme_cases[] = {
        {2e38f, 1e-37f, 0.0f, 0.0f, 0.0f},
        {-2e38f, -1e-37f, 0.0f, 0.0f, 0.0f},
        {FLT_MAX, 0.0f, 0.0f, 0.0f, 0.0f},
        {1e-39f, 8.0f, 16.5f, 1.0f, 2e-38f},
    };
    for (size_t i = 0; i < sizeof extreme_cases / sizeof *extreme_cases; i++) {
        umber_material em = umber_default_material();
        em.studio_gain = 0.0f;
        em.transmission = 1.0f;
        em.frost = 0.5f;
        em.frost_space = UMBER_FROST_EXACT;
        em.bulge = extreme_cases[i].bulge;
        em.refraction = extreme_cases[i].refraction;
        umber_material_placement epl = umber_default_placement(0);
        epl.backdrop = 1;
        epl.fold = extreme_cases[i].fold;
        epl.waist = extreme_cases[i].waist;
        epl.span = extreme_cases[i].span;
        umber_command ecmds[2] = {
            {.kind = UMBER_IMAGE, .w = RW, .h = RH, .colour = UINT32_MAX, .ref = 1, .element = 1},
            {.kind = UMBER_MATERIAL, .x = 8.5f, .y = 8.5f, .w = 32, .h = 32, .radii = {3, 5, 1, 4}, .element = 2},
        };
        umber_frame efr = {.commands = ecmds,
                           .count = 2,
                           .materials = &em,
                           .material_count = 1,
                           .placements = &epl,
                           .placement_count = 1};
        umber_target_capture(st);
        assert(umber_draw(g, st, &efr, rec) && umber_finish(g, rec) && umber_target_read(st, ract, RBYTES));
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
        umber_ref_placement rp = {
            .box = {8.5f, 8.5f, 32.0f, 32.0f},
            .radii = {3.0f, 5.0f, 1.0f, 4.0f},
            .opacity = 1.0f,
            .fold = epl.fold,
            .waist = epl.waist,
            .span = epl.span,
            .viewport = {RW, RH},
        };
        umber_ref_material rm = umber_ref_default_material();
        rm.frost_space = UMBER_REF_FROST_EXACT;
        rm.compat_flags = UMBER_REF_COMPAT_LEGACY_OVER;
        rm.transmission = 1.0f;
        rm.frost = em.frost;
        rm.refraction = em.refraction;
        rm.bulge = em.refraction == 0.0f ? 0.0f : em.bulge;
        rm.ior = 1.0f;
        rm.studio_gain = 0.0f;
        rm.dither = 0.0f;
        memcpy(rexp, rbg, RBYTES);
        assert(umber_ref_composite_rgba8(rexp, RW, RH, NULL, &rm, NULL, &rp, false) == 1);
        int emax = 0;
        for (int k = 0; k < RBYTES; k++) {
            int d = abs((int)ract[k] - (int)rexp[k]);
            if (d > emax) {
                emax = d;
            }
        }
        assert(emax <= 1);
    }

    /* Subnormal refraction/bulge dome products survive float32 FTZ, and subnormal span still bounds take margin. */
    uint8_t *rzero = malloc(RBYTES);
    assert(rzero != NULL);
    umber_command scmds[2] = {
        {.kind = UMBER_IMAGE, .w = RW, .h = RH, .colour = UINT32_MAX, .ref = 1, .element = 1},
        {.kind = UMBER_MATERIAL, .x = 8.25f, .y = 4.0f, .w = 16.0f, .h = 24.0f, .radii = {3, 5, 1, 4}, .element = 2},
    };
    umber_material_placement spl = umber_default_placement(0);
    spl.backdrop = 1;
    umber_material sm = umber_default_material();
    sm.studio_gain = 0.0f;
    sm.transmission = 1.0f;
    sm.frost = 0.5f;
    sm.frost_space = UMBER_FROST_EXACT;
    sm.bulge = 1.0f;
    sm.refraction = (float)((double)2e38f * (double)(FLT_MIN * 0.125f));
    umber_frame sfr = {
        .commands = scmds, .count = 2, .materials = &sm, .material_count = 1, .placements = &spl, .placement_count = 1};
    umber_target_capture(st);
    assert(umber_draw(g, st, &sfr, rec) && umber_finish(g, rec) && umber_target_read(st, rocc, RBYTES));
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);

    sm.bulge = 0.0f;
    sm.refraction = FLT_MIN * 0.125f;
    umber_target_capture(st);
    assert(umber_draw(g, st, &sfr, rec) && umber_finish(g, rec) && umber_target_read(st, rzero, RBYTES));
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);

    static const float subnormal_pairs[][2] = {
        {2e38f, FLT_MIN * 0.125f},
        {-2e38f, -FLT_MIN * 0.125f},
        {FLT_MIN * 0.125f, 2e38f},
    };
    for (size_t i = 0; i < sizeof subnormal_pairs / sizeof *subnormal_pairs; i++) {
        sm.bulge = subnormal_pairs[i][0];
        sm.refraction = subnormal_pairs[i][1];
        umber_target_capture(st);
        assert(umber_draw(g, st, &sfr, rec) && umber_finish(g, rec) && umber_target_read(st, ract, RBYTES));
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
        assert(memcmp(ract, rocc, RBYTES) == 0);
        int zmax = 0;
        for (int k = 0; k < RBYTES; k++) {
            int d = abs((int)ract[k] - (int)rzero[k]);
            if (d > zmax) {
                zmax = d;
            }
        }
        assert(zmax >= 40);
        umber_ref_placement rp = {
            .box = {8.25f, 4.0f, 16.0f, 24.0f},
            .radii = {3.0f, 5.0f, 1.0f, 4.0f},
            .opacity = 1.0f,
            .viewport = {RW, RH},
        };
        umber_ref_material rm = umber_ref_default_material();
        rm.frost_space = UMBER_REF_FROST_EXACT;
        rm.compat_flags = UMBER_REF_COMPAT_LEGACY_OVER;
        rm.transmission = 1.0f;
        rm.frost = sm.frost;
        rm.refraction = sm.refraction;
        rm.bulge = sm.bulge;
        rm.ior = 1.0f;
        rm.studio_gain = 0.0f;
        rm.dither = 0.0f;
        memcpy(rexp, rbg, RBYTES);
        assert(umber_ref_composite_rgba8(rexp, RW, RH, NULL, &rm, NULL, &rp, false) == 1);
        int rmax = 0;
        for (int k = 0; k < RBYTES; k++) {
            int d = abs((int)ract[k] - (int)rexp[k]);
            if (d > rmax) {
                rmax = d;
            }
        }
        assert(rmax <= 1);
    }

    sm.bulge = 1.0f;
    sm.refraction = 1.0f;
    spl.fold = 16.5f;
    spl.waist = 1.0f;
    spl.span = FLT_TRUE_MIN;
    umber_target_capture(st);
    assert(umber_draw(g, st, &sfr, rec) && umber_finish(g, rec) && umber_target_read(st, ract, RBYTES));
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET);
    free(rzero);

    /* Legacy inward-reach UMBER_LENS preserves outward-aware sizing (1608x1608) instead of PAST_BUDGET. */
    umber_lens inward_lens = {
        .deviation = 0.5f,
        .reach = -1000.0f,
        .band = 12.0f,
        .opacity = 1.0f,
        .backdrop = 1,
        .fallbacks = 1,
    };
    umber_command lcmds[3] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = RW, .h = RH, .colour = RGBA(0, 200, 0, 255), .element = 1},
        {.kind = UMBER_LENS, .x = 0, .y = 0, .w = 1600, .h = 1600, .ref = 0, .element = 2},
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = RW, .h = RH, .colour = RGBA(220, 0, 0, 255), .element = 3},
    };
    umber_frame lfr = {.commands = lcmds, .count = 3, .lenses = &inward_lens, .lens_count = 1};
    umber_target_capture(st);
    assert(umber_draw(g, st, &lfr, rec) && umber_finish(g, rec) && umber_target_read(st, ract, RBYTES));
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
    assert(rec->lens_rows[0].region[2] == 1608 && rec->lens_rows[0].region[3] == 1608);
    assert(px(ract, RW, 32, 32)[0] == 0 && px(ract, RW, 32, 32)[1] >= 198 && px(ract, RW, 32, 32)[2] == 0);
    umber_recording(g, UMBER_RECORD_LENSES);

    free(rocc);
    free(rexp);
    free(ract);
    free(rbg);
    umber_faults(g, 0);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(sbuf);
    free(rec);
    umber_target_close(st);
    umber_close(g);
    umber_backend_close(b);
}

static void build_checker_alpha_bg(uint8_t *bg, int w, int h) {
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t *p = bg + 4 * (y * w + x);
            if (x < w / 2) {
                uint8_t v = ((x + y) & 1) ? 255 : 0;
                p[0] = v;
                p[1] = v;
                p[2] = v;
                p[3] = 255;
            } else if (y < h / 2) {
                uint8_t v = ((x + y) & 1) ? 255 : 0;
                p[0] = v;
                p[1] = (uint8_t)(v / 2);
                p[2] = (uint8_t)(255 - v / 2);
                p[3] = 128;
            } else {
                p[0] = (uint8_t)((x * 255) / w);
                p[1] = (uint8_t)((y * 255) / h);
                p[2] = 64;
                p[3] = 255;
            }
        }
    }
}

static void check_transport_frost_and_copy(umber *g, umber_backend *b, umber_target *t, const uint8_t *bg, int w, int h,
                                           umber_record *rec) {
    size_t bytes = (size_t)w * (size_t)h * 4;
    uint8_t *lin_px = malloc(bytes);
    uint8_t *ex_px = malloc(bytes);
    uint8_t *fl_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    assert(lin_px != NULL && ex_px != NULL && fl_px != NULL && ref_px != NULL);
    const char *prof = test_profile == NATIVE ? "vk13" : "note10";

    /* 1. Linear vs. exact frost blur parity (f = 1 at frost = 4.0 and f = 2 at frost = 8.0). */
    const float frosts[2] = {4.0f, 8.0f};
    for (int fi = 0; fi < 2; fi++) {
        umber_material m_lin = umber_default_material();
        m_lin.transmission = 1.0f;
        m_lin.frost = frosts[fi];
        m_lin.frost_space = UMBER_FROST_LINEAR;
        m_lin.vivid = 0.2f;
        m_lin.tint[0] = 0.9f;
        m_lin.tint[1] = 0.95f;
        m_lin.tint[2] = 1.0f;
        m_lin.tint[3] = 0.15f;
        m_lin.studio_gain = 0.0f;
        umber_material m_ex = m_lin;
        m_ex.frost_space = UMBER_FROST_EXACT;
        umber_material m_fl = m_lin;
        m_fl.flags = UMBER_MATERIAL_FLAG_EXACT;
        umber_material_placement pl = umber_default_placement(0);
        pl.backdrop = 1;
        umber_command cmds[2] = {
            {.kind = UMBER_IMAGE,
             .element = 1,
             .x = 0,
             .y = 0,
             .w = (float)w,
             .h = (float)h,
             .colour = UINT32_MAX,
             .ref = 1},
            {.kind = UMBER_MATERIAL,
             .element = 2,
             .x = 12,
             .y = 12,
             .w = 72,
             .h = 72,
             .radii = {10, 10, 10, 10},
             .ref = 0},
        };
        umber_frame fr = {.commands = cmds,
                          .count = 2,
                          .clear = 0,
                          .materials = &m_lin,
                          .material_count = 1,
                          .placements = &pl,
                          .placement_count = 1};
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, lin_px, bytes));
        fr.materials = &m_ex;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, ex_px, bytes));
        fr.materials = &m_fl;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, fl_px, bytes));
        assert(memcmp(ex_px, fl_px, bytes) == 0);

        umber_ref_material rm = umber_ref_default_material();
        rm.transmission = 1.0f;
        rm.frost = frosts[fi];
        rm.frost_space = UMBER_REF_FROST_LINEAR;
        rm.vivid = m_lin.vivid;
        memcpy(rm.tint, m_lin.tint, sizeof rm.tint);
        rm.ior = 1.0f;
        rm.studio_gain = 0.0f;
        umber_ref_placement rp = {
            .box = {12, 12, 72, 72}, .radii = {10, 10, 10, 10}, .opacity = 1.0f, .viewport = {(float)w, (float)h}};
        memcpy(ref_px, bg, bytes);
        assert(umber_ref_composite_rgba8(ref_px, w, h, NULL, &rm, NULL, &rp, false) == 1);
        int dlin = max_rgba_diff(ref_px, lin_px, bytes);

        rm.frost_space = UMBER_REF_FROST_EXACT;
        memcpy(ref_px, bg, bytes);
        assert(umber_ref_composite_rgba8(ref_px, w, h, NULL, &rm, NULL, &rp, false) == 1);
        int dex = max_rgba_diff(ref_px, ex_px, bytes);
        int ddiff = max_rgba_diff(lin_px, ex_px, bytes);
        printf("mat_frost[%s] frost=%.1f lin_vs_ref=%d ex_vs_ref=%d lin_vs_ex=%d\n", prof, frosts[fi], dlin, dex,
               ddiff);
        assert(dlin <= 1 && dex <= 1 && ddiff > 20);
    }

    /* 2. Copy-only clear take (frost == 0): 1 backdrop pass, 2 fewer draws, single scratch image, <= 1 LSB vs L1. */
    umber_recording(g, UMBER_RECORD_PASSES | UMBER_RECORD_LENSES);
    umber_material clear_m = umber_default_material();
    clear_m.transmission = 1.0f;
    clear_m.frost = 0.0f;
    clear_m.studio_gain = 0.0f;
    umber_material_placement clear_pl = umber_default_placement(0);
    clear_pl.backdrop = 1;
    umber_command ccmds[2] = {
        {.kind = UMBER_IMAGE,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = (float)w,
         .h = (float)h,
         .colour = UINT32_MAX,
         .ref = 1},
        {.kind = UMBER_MATERIAL,
         .element = 20,
         .x = 12,
         .y = 12,
         .w = 72,
         .h = 72,
         .radii = {12, 12, 12, 12},
         .ref = 0},
    };
    umber_frame cfr = {.commands = ccmds,
                       .count = 2,
                       .clear = 0,
                       .materials = &clear_m,
                       .material_count = 1,
                       .placements = &clear_pl,
                       .placement_count = 1};
    for (int mode = 0; mode < 4; mode++) {
        clear_m.frost_space = (mode & 1) ? UMBER_FROST_EXACT : UMBER_FROST_LINEAR;
        clear_m.refraction = (mode & 2) ? 8.0f : 0.0f;
        clear_m.rim_band = (mode & 2) ? 10.0f : 0.0f;
        clear_m.bulge = (mode & 2) ? 0.35f : 0.0f;
        umber_target_capture(t);
        assert(umber_draw(g, t, &cfr, rec) && umber_finish(g, rec) && umber_target_read(t, lin_px, bytes));
        assert(rec->lenses == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
        int down_passes = 0, blur_passes = 0;
        for (uint32_t pi = 0; pi < rec->pass_count; pi++) {
            if (strcmp(rec->passes[pi].name, "lens-down") == 0) {
                down_passes++;
            } else if (strncmp(rec->passes[pi].name, "lens-blur-", 10) == 0) {
                blur_passes++;
            }
        }
        assert(down_passes == 1 && blur_passes == 0);
        umber_ref_material rm = umber_ref_default_material();
        rm.transmission = 1.0f;
        rm.frost = 0.0f;
        rm.frost_space = (mode & 1) ? UMBER_REF_FROST_EXACT : UMBER_REF_FROST_LINEAR;
        rm.refraction = clear_m.refraction;
        rm.rim_band = clear_m.rim_band;
        rm.bulge = clear_m.bulge;
        rm.ior = 1.0f;
        rm.studio_gain = 0.0f;
        umber_ref_placement rp = {
            .box = {12, 12, 72, 72}, .radii = {12, 12, 12, 12}, .opacity = 1.0f, .viewport = {(float)w, (float)h}};
        memcpy(ref_px, bg, bytes);
        assert(umber_ref_composite_rgba8(ref_px, w, h, NULL, &rm, NULL, &rp, false) == 1);
        assert(max_rgba_diff(ref_px, lin_px, bytes) <= 1);
    }

    /* Compare pass_count, draws, and slot transitions copy_only -> blurred -> copy_only + mixed frame & prepare. */
    clear_m.frost = 0.0f;
    clear_m.refraction = 0.0f;
    clear_m.rim_band = 0.0f;
    clear_m.bulge = 0.0f;
    assert(umber_draw(g, t, &cfr, rec) && umber_finish(g, rec));
    uint32_t copy_passes = rec->pass_count;
    uint32_t copy_draws = rec->draws;
    clear_m.frost = 1.0f;
    assert(umber_draw(g, t, &cfr, rec) && umber_finish(g, rec));
    assert(rec->pass_count == copy_passes + 2 && rec->draws == copy_draws + 2);
    clear_m.frost = 0.0f;
    assert(umber_draw(g, t, &cfr, rec) && umber_finish(g, rec));
    assert(rec->pass_count == copy_passes && rec->draws == copy_draws);

    umber_material mix_m[2] = {umber_default_material(), umber_default_material()};
    mix_m[0].transmission = 1.0f;
    mix_m[0].frost = 0.0f;
    mix_m[1].transmission = 1.0f;
    mix_m[1].frost = 2.0f;
    umber_material_placement mix_pl[3] = {umber_default_placement(0), umber_default_placement(1),
                                          umber_default_placement(0)};
    mix_pl[0].backdrop = 1;
    mix_pl[1].backdrop = 1;
    mix_pl[2].backdrop = 1;
    umber_command mcmds[4] = {
        ccmds[0],
        {.kind = UMBER_MATERIAL, .element = 30, .x = 4, .y = 4, .w = 24, .h = 24, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 31, .x = 34, .y = 4, .w = 24, .h = 24, .ref = 1},
        {.kind = UMBER_MATERIAL, .element = 32, .x = 64, .y = 4, .w = 24, .h = 24, .ref = 2},
    };
    umber_frame mfr = {.commands = mcmds,
                       .count = 4,
                       .clear = 0,
                       .materials = mix_m,
                       .material_count = 2,
                       .placements = mix_pl,
                       .placement_count = 3};
    assert(umber_prepare(g, &mfr) == 1);
    assert(umber_draw(g, t, &mfr, rec) && umber_finish(g, rec));
    int m_down = 0, m_blur = 0;
    for (uint32_t pi = 0; pi < rec->pass_count; pi++) {
        if (strcmp(rec->passes[pi].name, "lens-down") == 0) {
            m_down++;
        } else if (strncmp(rec->passes[pi].name, "lens-blur-", 10) == 0) {
            m_blur++;
        }
    }
    assert(m_down == 3 && m_blur == 2);

    /* 3. Universal dithering and frost vs. roughness independence. */
    umber_material dm = umber_default_material();
    dm.studio_gain = 0.0f;
    dm.transmission = 1.0f;
    dm.frost = 4.0f;
    dm.tint[0] = 0.5f;
    dm.tint[1] = 0.5f;
    dm.tint[2] = 0.5f;
    dm.tint[3] = 0.25f;
    umber_frame dfr = cfr;
    dfr.materials = &dm;
    for (int kind = 0; kind < 3; kind++) {
        dm.transmission = kind == 2 ? 0.0f : 1.0f;
        dm.frost_space = kind == 1 ? UMBER_FROST_EXACT : UMBER_FROST_LINEAR;
        dm.base_colour[0] = 0.402f;
        dm.base_colour[1] = 0.602f;
        dm.base_colour[2] = 0.802f;
        dm.base_colour[3] = 1.0f;
        umber_faults(g, 0);
        umber_target_capture(t);
        assert(umber_draw(g, t, &dfr, rec) && umber_finish(g, rec) && umber_target_read(t, lin_px, bytes));
        umber_faults(g, UMBER_FAULT_UNDITHERED);
        umber_target_capture(t);
        assert(umber_draw(g, t, &dfr, rec) && umber_finish(g, rec) && umber_target_read(t, ex_px, bytes));
        int d = max_rgba_diff(lin_px, ex_px, bytes);
        assert(d == 1);
    }
    umber_faults(g, 0);

    dm.transmission = 1.0f;
    dm.frost_space = UMBER_FROST_LINEAR;
    for (int clear_pass = 0; clear_pass < 2; clear_pass++) {
        dm.frost = clear_pass ? 0.0f : 4.0f;
        dm.roughness = 0.0f;
        umber_target_capture(t);
        assert(umber_draw(g, t, &dfr, rec) && umber_finish(g, rec) && umber_target_read(t, lin_px, bytes));
        dm.roughness = 1.0f;
        umber_target_capture(t);
        assert(umber_draw(g, t, &dfr, rec) && umber_finish(g, rec) && umber_target_read(t, ex_px, bytes));
        assert(memcmp(lin_px, ex_px, bytes) == 0);
    }

    (void)b;
    free(ref_px);
    free(fl_px);
    free(ex_px);
    free(lin_px);
}

static void test_material_transport_and_alpha(void) {
    enum { W = 96, H = 96 };
    size_t bytes = (size_t)W * H * 4;
    uint8_t *bg = malloc(bytes);
    uint8_t *base_px = malloc(bytes);
    uint8_t *gpu_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    uint8_t *dual_overlap = malloc(bytes);
    uint8_t *punch_overlap = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(bg && base_px && gpu_px && ref_px && dual_overlap && punch_overlap && rec);
    build_checker_alpha_bg(bg, W, H);
    const char *prof = test_profile == NATIVE ? "vk13" : "note10";

    /* Run frost/copy/dither/roughness checks on default dual-source device first. */
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && strstr(umber_vulkan_describe(b), "glass_blend=dual") != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL && umber_image(g, 1, W, H, bg) == 1);
    umber_command bg_only = {.kind = UMBER_IMAGE,
                             .element = 1,
                             .x = 0,
                             .y = 0,
                             .w = (float)W,
                             .h = (float)H,
                             .colour = UINT32_MAX,
                             .ref = 1};
    umber_frame bg_only_fr = {.commands = &bg_only, .count = 1, .clear = 0};
    umber_target_capture(t);
    assert(umber_draw(g, t, &bg_only_fr, rec) && umber_finish(g, rec) && umber_target_read(t, base_px, bytes));
    check_transport_frost_and_copy(g, b, t, base_px, W, H, rec);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);

    /* Transparent destination-alpha preservation under BOTH dualSrcBlend == true and false (PUNCH + ADD). */
    static const corpus_rect alpha_bg[] = {
        {0, 0, 48, 96, RGBA(210, 70, 50, 255), false}, /* opaque left */
        {48, 0, 48, 96, RGBA(60, 140, 230, 128), false}, /* half-transparent right */
        {32, 32, 32, 32, RGBA(0, 0, 0, 0), true}, /* UMBER_PUNCH cleared center */
    };
    uint32_t dual_overlap_draws = 0, punch_overlap_draws = 0;
    for (int hide_dual = 0; hide_dual < 2; hide_dual++) {
        test_hide_dual_src_blend = hide_dual != 0;
        b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        assert(strstr(umber_vulkan_describe(b), hide_dual ? "glass_blend=punch_add" : "glass_blend=dual") != NULL);
        g = umber_open(b, NULL, 0, why, sizeof why);
        t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);

        umber_command bg_cmds[3];
        for (int k = 0; k < 3; k++) {
            bg_cmds[k] = (umber_command){
                .kind = alpha_bg[k].punch ? UMBER_PUNCH : UMBER_FILL,
                .element = (uint32_t)(k + 1),
                .x = (float)alpha_bg[k].x,
                .y = (float)alpha_bg[k].y,
                .w = (float)alpha_bg[k].w,
                .h = (float)alpha_bg[k].h,
                .colour = alpha_bg[k].colour,
            };
        }
        umber_frame base_fr = {.commands = bg_cmds, .count = 3, .clear = 0};
        umber_target_capture(t);
        assert(umber_draw(g, t, &base_fr, rec) && umber_finish(g, rec) && umber_target_read(t, base_px, bytes));
        assert(px(base_px, W, 48, 48)[3] == 0 && px(base_px, W, 80, 16)[3] == 128 && px(base_px, W, 16, 16)[3] == 255);

        /* A. Clear identity pane (opacity 1.0 and 0.5) preserves opaque, half-alpha, and punched pixels. */
        umber_material id_m = umber_default_material();
        id_m.transmission = 1.0f;
        id_m.frost = 0.0f;
        id_m.studio_gain = 0.0f;
        umber_material_placement id_pl = umber_default_placement(0);
        id_pl.backdrop = 3;
        umber_command icmds[4] = {
            bg_cmds[0],
            bg_cmds[1],
            bg_cmds[2],
            {.kind = UMBER_MATERIAL,
             .element = 10,
             .x = 12,
             .y = 12,
             .w = 72,
             .h = 72,
             .radii = {10, 10, 10, 10},
             .ref = 0},
        };
        umber_frame ifr = {.commands = icmds,
                           .count = 4,
                           .clear = 0,
                           .materials = &id_m,
                           .material_count = 1,
                           .placements = &id_pl,
                           .placement_count = 1};
        const float ops[2] = {1.0f, 0.5f};
        for (int oi = 0; oi < 2; oi++) {
            id_pl.opacity = ops[oi];
            umber_target_capture(t);
            assert(umber_draw(g, t, &ifr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            assert(max_rgba_diff(base_px, gpu_px, bytes) <= 1);
            /* Punched center stays exact zero even with dithering enabled. */
            assert(memcmp(px(gpu_px, W, 48, 48), (uint8_t[]){0, 0, 0, 0}, 4) == 0);
            umber_ref_material rm = umber_ref_default_material();
            rm.transmission = 1.0f;
            rm.frost = 0.0f;
            rm.frost_space = UMBER_REF_FROST_LINEAR;
            rm.ior = 1.0f;
            rm.studio_gain = 0.0f;
            umber_ref_placement rp = {
                .box = {12, 12, 72, 72}, .radii = {10, 10, 10, 10}, .opacity = ops[oi], .viewport = {W, H}};
            memcpy(ref_px, base_px, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, NULL, &rm, NULL, &rp, false) == 1);
            assert(max_rgba_diff(ref_px, gpu_px, bytes) <= 1);
        }

        /* B. Tinted blurred glass and partial transmission (0.5) over transparent + punched target vs L1. */
        umber_material cases[2] = {umber_default_material(), umber_default_material()};
        cases[0].transmission = 1.0f;
        cases[0].frost = 2.5f;
        cases[0].tint[0] = 0.2f;
        cases[0].tint[1] = 0.7f;
        cases[0].tint[2] = 0.95f;
        cases[0].tint[3] = 0.35f;
        cases[0].studio_gain = 0.0f;
        cases[1].transmission = 0.5f;
        cases[1].base_colour[0] = 0.9f;
        cases[1].base_colour[1] = 0.3f;
        cases[1].base_colour[2] = 0.2f;
        cases[1].base_colour[3] = 0.8f;
        cases[1].frost = 1.5f;
        cases[1].tint[0] = 0.1f;
        cases[1].tint[1] = 0.4f;
        cases[1].tint[2] = 0.9f;
        cases[1].tint[3] = 0.25f;
        cases[1].studio_gain = 0.0f;
        id_pl.opacity = 0.85f;
        for (int ci = 0; ci < 2; ci++) {
            ifr.materials = &cases[ci];
            umber_target_capture(t);
            assert(umber_draw(g, t, &ifr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            umber_ref_material rm = umber_ref_default_material();
            rm.transmission = cases[ci].transmission;
            memcpy(rm.base_colour, cases[ci].base_colour, sizeof rm.base_colour);
            rm.frost = cases[ci].frost;
            rm.frost_space = UMBER_REF_FROST_LINEAR;
            memcpy(rm.tint, cases[ci].tint, sizeof rm.tint);
            rm.ior = 1.0f;
            rm.studio_gain = 0.0f;
            umber_ref_placement rp = {
                .box = {12, 12, 72, 72}, .radii = {10, 10, 10, 10}, .opacity = 0.85f, .viewport = {W, H}};
            memcpy(ref_px, base_px, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, NULL, &rm, NULL, &rp, false) == 1);
            int d = max_rgba_diff(ref_px, gpu_px, bytes);
            assert(d <= 1);
        }

        /* C. Two overlapping shared-backdrop panes: dual vs punch_add parity and painter's order. */
        umber_material omats[2] = {umber_default_material(), umber_default_material()};
        omats[0].studio_gain = 0.0f;
        omats[1].studio_gain = 0.0f;
        omats[0].transmission = 1.0f;
        omats[0].frost = 2.0f;
        omats[0].tint[0] = 0.95f;
        omats[0].tint[1] = 0.2f;
        omats[0].tint[2] = 0.2f;
        omats[0].tint[3] = 0.5f;
        omats[1].transmission = 1.0f;
        omats[1].frost = 2.0f;
        omats[1].tint[0] = 0.1f;
        omats[1].tint[1] = 0.85f;
        omats[1].tint[2] = 0.3f;
        omats[1].tint[3] = 0.6f;
        umber_material_placement opls[2] = {umber_default_placement(0), umber_default_placement(1)};
        opls[0].backdrop = 3;
        opls[0].opacity = 0.85f;
        opls[1].backdrop = 3;
        opls[1].opacity = 0.8f;
        umber_command ocmds[5] = {
            bg_cmds[0],
            bg_cmds[1],
            bg_cmds[2],
            {.kind = UMBER_MATERIAL,
             .element = 20,
             .x = 12,
             .y = 16,
             .w = 48,
             .h = 48,
             .radii = {8, 8, 8, 8},
             .ref = 0},
            {.kind = UMBER_MATERIAL,
             .element = 21,
             .x = 36,
             .y = 28,
             .w = 48,
             .h = 48,
             .radii = {8, 8, 8, 8},
             .ref = 1},
        };
        umber_frame ofr = {.commands = ocmds,
                           .count = 5,
                           .clear = 0,
                           .materials = omats,
                           .material_count = 2,
                           .placements = opls,
                           .placement_count = 2};
        umber_target_capture(t);
        assert(umber_draw(g, t, &ofr, rec) && umber_finish(g, rec) &&
               umber_target_read(t, hide_dual ? punch_overlap : dual_overlap, bytes));
        if (hide_dual) {
            punch_overlap_draws = rec->draws;
        } else {
            dual_overlap_draws = rec->draws;
        }
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
    test_hide_dual_src_blend = false;
    int overlap_diff = max_rgba_diff(dual_overlap, punch_overlap, bytes);
    printf("mat_alpha[%s] overlap dual_vs_punch_add=%d draws=(%u vs %u)\n", prof, overlap_diff, dual_overlap_draws,
           punch_overlap_draws);
    assert(overlap_diff <= 1);
    assert(punch_overlap_draws > dual_overlap_draws);
    /* Overlap region (48, 40) is dominated by top green pane over bottom red pane, preserving non-255 alpha. */
    assert(px(dual_overlap, W, 48, 40)[1] > px(dual_overlap, W, 48, 40)[0]);
    assert(px(dual_overlap, W, 48, 40)[3] < 245 && px(dual_overlap, W, 48, 40)[3] > 100);

    free(rec);
    free(punch_overlap);
    free(dual_overlap);
    free(ref_px);
    free(gpu_px);
    free(base_px);
    free(bg);
}

static void test_material_copy_budget(void) {
    enum { W = 64, H = 64 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *px_buf = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(px_buf != NULL && rec != NULL);
    const char *prof = test_profile == NOTE_10 ? "note10" : "vk13";
    umber_vulkan_options opts = {
        .frames_in_flight = 1,
        .cpu = test_profile == NATIVE,
        .cpu_lenses = true,
        .validation = true,
    };

    for (int hide_dual = 0; hide_dual < 2; hide_dual++) {
        test_hide_dual_src_blend = hide_dual != 0;
        char why[256] = "";
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_recording(g, UMBER_RECORD_LENSES);
        umber_faults(g, UMBER_FAULT_UNDITHERED);

        umber_material mat = umber_default_material();
        mat.studio_gain = 0.0f;
        mat.transmission = 1.0f;
        mat.fallback_colour[0] = 20.0f / 255.0f;
        mat.fallback_colour[1] = 210.0f / 255.0f;
        mat.fallback_colour[2] = 40.0f / 255.0f;
        mat.fallback_colour[3] = 1.0f;
        umber_material_placement pl = umber_default_placement(0);
        pl.backdrop = 1;
        int32_t clip[4] = {0, 0, W, H};
        umber_command cmds[2] = {
            {.kind = UMBER_FILL, .element = 1, .w = W, .h = H, .colour = RGBA(120, 160, 200, 255)},
            {.kind = UMBER_MATERIAL, .element = 2, .x = 0, .y = 0, .w = 3000, .h = 3000, .clip = 1, .ref = 0},
        };
        umber_frame fr = {
            .commands = cmds,
            .count = 2,
            .clips = clip,
            .clip_count = 1,
            .materials = &mat,
            .material_count = 1,
            .placements = &pl,
            .placement_count = 1,
        };

        /* 1. 3000x3000 clear take (3004^2 * 8 B = 68.8 MiB < 128 MiB) renders glass. */
        mat.frost = 0.0f;
        cmds[1].w = 3000.0f;
        cmds[1].h = 3000.0f;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, px_buf, bytes));
        assert(rec->lenses == 1 && rec->lens_fallbacks == 0 && rec->lens_row_count == 1);
        assert(rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
        const uint8_t *mid = px(px_buf, W, 32, 32);
        assert(mid[0] == 120 && mid[1] == 160 && mid[2] == 200 && mid[3] == 255);

        /* 2. 3000x3000 blurred take (3012^2 * 16 B = 138.4 MiB > 128 MiB) hits PAST_BUDGET. */
        mat.frost = 1.0f;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, px_buf, bytes));
        assert(rec->lenses == 0 && rec->lens_fallbacks == 1 && rec->lens_row_count == 1);
        assert(rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET);
        assert(mid[0] == 20 && mid[1] == 210 && mid[2] == 40 && mid[3] == 255);

        /* 3. 4200x4200 clear take (4204^2 * 8 B = 134.8 MiB > 128 MiB) hits PAST_BUDGET. */
        mat.frost = 0.0f;
        cmds[1].w = 4200.0f;
        cmds[1].h = 4200.0f;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, px_buf, bytes));
        assert(rec->lenses == 0 && rec->lens_fallbacks == 1 && rec->lens_row_count == 1);
        assert(rec->lens_rows[0].outcome == UMBER_LENS_PAST_BUDGET);
        assert(mid[0] == 20 && mid[1] == 210 && mid[2] == 40 && mid[3] == 255);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
    test_hide_dual_src_blend = false;
    printf("mat_copy_budget[%s] 3000_clear=glass 3000_blur=past_budget 4200_clear=past_budget OK\n", prof);
    free(rec);
    free(px_buf);
}

static void test_material_vivid_precision(void) {
    enum { W = 48, H = 48 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *base_px = malloc(bytes);
    uint8_t *gpu_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(base_px != NULL && gpu_px != NULL && ref_px != NULL && rec != NULL);
    const char *prof = test_profile == NOTE_10 ? "note10" : "vk13";
    umber_vulkan_options opts = {
        .frames_in_flight = 1,
        .cpu = test_profile == NATIVE,
        .cpu_lenses = true,
        .validation = true,
    };

    static const struct {
        uint8_t r, g, b;
        float vivid;
        float frost;
        int linear_tol;
        int exact_tol;
    } cases[] = {
        {30, 30, 19, 0.5f, 0.0f, 1, 1},          {20, 37, 20, 0.5f, 0.0f, 1, 1},
        {239, 241, 239, 1.0f, 8.0f, 3, 1},       {190, 217, 190, 4.0f, 0.0f, 7, 3},
        {219, 219, 197, 4.0f, 0.0f, 7, 3},       {231, 248, 231, 8.0f, 0.0f, 13, 5},
        {231, 248, 231, 8.0f, 8.0f, 13, 5},      {239, 241, 239, 16.0f, 8.0f, 25, 8},
        {239, 241, 239, 32.0f, 8.0f, 49, 14},    {239, 241, 239, 128.0f, 8.0f, 193, 53},
        {241, 239, 241, -128.0f, 8.0f, 192, 52},
    };

    for (int hide_dual = 0; hide_dual < 2; hide_dual++) {
        test_hide_dual_src_blend = hide_dual != 0;
        char why[256] = "";
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_faults(g, UMBER_FAULT_UNDITHERED);

        for (size_t ci = 0; ci < sizeof cases / sizeof cases[0]; ci++) {
            uint32_t bg_col = RGBA(cases[ci].r, cases[ci].g, cases[ci].b, 255);
            umber_command cmds[2] = {
                {.kind = UMBER_FILL, .element = 1, .w = W, .h = H, .colour = bg_col},
                {.kind = UMBER_MATERIAL, .element = 2, .x = 4, .y = 4, .w = 40, .h = 40, .ref = 0},
            };
            umber_frame bg_fr = {.commands = cmds, .count = 1};
            umber_target_capture(t);
            assert(umber_draw(g, t, &bg_fr, rec) && umber_finish(g, rec) && umber_target_read(t, base_px, bytes));

            umber_material mat = umber_default_material();
            mat.transmission = 1.0f;
            mat.frost = cases[ci].frost;
            mat.vivid = cases[ci].vivid;
            mat.studio_gain = 0.0f;
            umber_material_placement pl = umber_default_placement(0);
            pl.backdrop = 1;
            umber_frame fr = {
                .commands = cmds,
                .count = 2,
                .materials = &mat,
                .material_count = 1,
                .placements = &pl,
                .placement_count = 1,
            };
            for (int exact = 0; exact < 2; exact++) {
                mat.frost_space = exact ? UMBER_FROST_EXACT : UMBER_FROST_LINEAR;
                umber_target_capture(t);
                assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));

                umber_ref_material rm = umber_ref_default_material();
                rm.transmission = 1.0f;
                rm.frost = cases[ci].frost;
                rm.frost_space = exact ? UMBER_REF_FROST_EXACT : UMBER_REF_FROST_LINEAR;
                rm.vivid = cases[ci].vivid;
                rm.ior = 1.0f;
                rm.studio_gain = 0.0f;
                rm.dither = 0;
                umber_ref_placement rp = {.box = {4, 4, 40, 40}, .opacity = 1.0f, .viewport = {W, H}};
                memcpy(ref_px, base_px, bytes);
                assert(umber_ref_composite_rgba8(ref_px, W, H, NULL, &rm, NULL, &rp, false) == 1);
                int tol = exact ? cases[ci].exact_tol : cases[ci].linear_tol;
                int d = max_rgba_diff(ref_px, gpu_px, bytes);
                assert(d <= tol);
            }
        }
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
    test_hide_dual_src_blend = false;
    printf("mat_vivid_precision[%s] vivid=0.5/4/8/16/32/128 linear+exact bounds OK\n", prof);
    free(rec);
    free(ref_px);
    free(gpu_px);
    free(base_px);
}

static void test_material_stacked_translucent(void) {
    enum { W = 40, H = 36 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *base_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    uint8_t *dual_px = malloc(bytes);
    uint8_t *punch_px = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(base_px != NULL && ref_px != NULL && dual_px != NULL && punch_px != NULL && rec != NULL);
    const char *prof = test_profile == NOTE_10 ? "note10" : "vk13";
    umber_vulkan_options opts = {
        .frames_in_flight = 1,
        .cpu = test_profile == NATIVE,
        .cpu_lenses = true,
        .validation = true,
    };

    umber_material mats[2] = {umber_default_material(), umber_default_material()};
    mats[0].transmission = 1.0f;
    mats[0].frost = 0.0f;
    mats[0].tint[0] = 0.25f;
    mats[0].tint[1] = 0.72f;
    mats[0].tint[2] = 0.45f;
    mats[0].tint[3] = 0.30f;
    mats[0].studio_gain = 0.0f;
    mats[1].transmission = 1.0f;
    mats[1].frost = 1.5f;
    mats[1].refraction = 1.8f;
    mats[1].rim_band = 3.0f;
    mats[1].tint[0] = 0.85f;
    mats[1].tint[1] = 0.28f;
    mats[1].tint[2] = 0.62f;
    mats[1].tint[3] = 0.35f;
    mats[1].studio_gain = 0.0f;

    umber_material_placement pls[2] = {umber_default_placement(0), umber_default_placement(1)};
    pls[0].backdrop = 2;
    pls[0].opacity = 0.55f;
    pls[1].backdrop = 2;
    pls[1].opacity = 0.60f;
    pls[1].fold = 16.5f;
    pls[1].waist = 1.25f;
    pls[1].span = 8.0f;

    umber_command cmds[4] = {
        {.kind = UMBER_FILL, .element = 1, .w = W, .h = H, .colour = RGBA(198, 145, 203, 125)},
        {.kind = UMBER_PUNCH, .element = 2, .x = 18, .y = 0, .w = 5, .h = H},
        {.kind = UMBER_MATERIAL,
         .element = 3,
         .x = 2.3f,
         .y = 2.4f,
         .w = W - 4.5f,
         .h = H - 4.25f,
         .radii = {3, 5, 9, 0},
         .ref = 0},
        {.kind = UMBER_MATERIAL,
         .element = 4,
         .x = 6.0f,
         .y = 5.0f,
         .w = W - 10.0f,
         .h = H - 9.0f,
         .radii = {4, 6, 8, 2},
         .ref = 1},
    };
    umber_frame fr = {
        .commands = cmds,
        .count = 4,
        .materials = mats,
        .material_count = 2,
        .placements = pls,
        .placement_count = 2,
    };

    int max_vs_ref[2] = {0, 0};
    for (int hide_dual = 0; hide_dual < 2; hide_dual++) {
        test_hide_dual_src_blend = hide_dual != 0;
        char why[256] = "";
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_faults(g, UMBER_FAULT_UNDITHERED);

        umber_frame bg_fr = {.commands = cmds, .count = 2};
        umber_target_capture(t);
        assert(umber_draw(g, t, &bg_fr, rec) && umber_finish(g, rec) && umber_target_read(t, base_px, bytes));

        if (hide_dual == 0) {
            memcpy(ref_px, base_px, bytes);
            for (int i = 0; i < 2; i++) {
                umber_ref_material rm = umber_ref_default_material();
                rm.ior = 1.0f;
                rm.dither = 0;
                rm.transmission = mats[i].transmission;
                rm.frost = mats[i].frost;
                rm.refraction = mats[i].refraction;
                rm.rim_band = mats[i].rim_band;
                rm.studio_gain = 0.0f;
                memcpy(rm.tint, mats[i].tint, sizeof rm.tint);
                umber_ref_placement rp = {
                    .box = {cmds[i + 2].x, cmds[i + 2].y, cmds[i + 2].w, cmds[i + 2].h},
                    .radii = {cmds[i + 2].radii[0], cmds[i + 2].radii[1], cmds[i + 2].radii[2], cmds[i + 2].radii[3]},
                    .opacity = pls[i].opacity,
                    .viewport = {W, H},
                    .fold = pls[i].fold,
                    .waist = pls[i].waist,
                    .span = pls[i].span,
                };
                assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, NULL, &rp, false) == 1);
            }
        }

        uint8_t *out = hide_dual ? punch_px : dual_px;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, out, bytes));
        max_vs_ref[hide_dual] = max_rgba_diff(ref_px, out, bytes);
        assert(max_vs_ref[hide_dual] <= 2);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
    test_hide_dual_src_blend = false;
    int dual_vs_punch = max_rgba_diff(dual_px, punch_px, bytes);
    printf("mat_stacked[%s] dual_vs_ref=%d punch_vs_ref=%d dual_vs_punch=%d OK\n", prof, max_vs_ref[0], max_vs_ref[1],
           dual_vs_punch);
    assert(dual_vs_punch <= 1);

    free(rec);
    free(punch_px);
    free(dual_px);
    free(ref_px);
    free(base_px);
}

static umber_ref_studio to_ref_studio(const umber_studio *s) {
    umber_ref_studio out = umber_ref_default_studio();
    if (s == NULL) {
        return out;
    }
    out.count = s->light_count <= UMBER_REF_MAX_SOFTBOXES ? s->light_count : UMBER_REF_MAX_SOFTBOXES;
    for (uint32_t i = 0; i < out.count; i++) {
        memcpy(out.boxes[i].dir, s->lights[i].dir, sizeof out.boxes[i].dir);
        memcpy(out.boxes[i].right, s->lights[i].right, sizeof out.boxes[i].right);
        out.boxes[i].half_angle_x = s->lights[i].half_angle_x;
        out.boxes[i].half_angle_y = s->lights[i].half_angle_y;
        memcpy(out.boxes[i].radiance, s->lights[i].radiance, sizeof out.boxes[i].radiance);
    }
    memcpy(out.ambient_zenith, s->ambient_zenith, sizeof out.ambient_zenith);
    memcpy(out.ambient_horizon, s->ambient_horizon, sizeof out.ambient_horizon);
    memcpy(out.ambient_nadir, s->ambient_nadir, sizeof out.ambient_nadir);
    memcpy(out.shadow_dir, s->shadow_dir, sizeof out.shadow_dir);
    out.shadow_blur_scale = s->shadow_blur_scale;
    out.shadow_alpha = s->shadow_alpha;
    return out;
}

static umber_ref_material to_ref_material(const umber_material *m, bool dither) {
    umber_ref_material rm = umber_ref_default_material();
    memcpy(rm.base_colour, m->base_colour, sizeof rm.base_colour);
    rm.metallic = m->metallic;
    rm.roughness = m->roughness;
    memcpy(rm.emission, m->emission, sizeof rm.emission);
    rm.emission_glow = m->emission_glow;
    rm.transmission = m->transmission;
    rm.frost = m->frost;
    rm.frost_space = (m->frost_space == UMBER_FROST_EXACT || (m->flags & UMBER_MATERIAL_FLAG_EXACT) != 0)
                         ? UMBER_REF_FROST_EXACT
                         : UMBER_REF_FROST_LINEAR;
    rm.refraction = m->refraction;
    rm.ior = m->ior;
    memcpy(rm.absorption, m->absorption, sizeof rm.absorption);
    rm.rim_band = m->rim_band;
    rm.rim_curve = m->rim_curve;
    rm.edge_gain = m->edge_gain;
    rm.rim_scatter = m->rim_scatter;
    rm.rim_softness = m->rim_softness;
    rm.vivid = m->vivid;
    memcpy(rm.tint, m->tint, sizeof rm.tint);
    rm.light_anchor = (m->light_anchor == UMBER_ANCHOR_ELEMENT || (m->flags & UMBER_MATERIAL_FLAG_ANCHOR_ELEMENT) != 0)
                          ? UMBER_REF_ANCHOR_ELEMENT
                          : UMBER_REF_ANCHOR_SCREEN;
    memcpy(rm.rim_light_colour, m->rim_light_colour, sizeof rm.rim_light_colour);
    memcpy(rm.rim_light_colour2, m->rim_light_colour2, sizeof rm.rim_light_colour2);
    rm.rim_light_width = m->rim_light_width;
    rm.rim_light_angle = m->rim_light_angle;
    rm.rim_light_tail = m->rim_light_tail;
    rm.studio_gain = m->studio_gain;
    rm.elevation = m->elevation;
    rm.bulge = m->bulge;
    memcpy(rm.fallback_colour, m->fallback_colour, sizeof rm.fallback_colour);
    rm.mitred_corners = (m->flags & UMBER_MATERIAL_FLAG_MITRED_CORNERS) != 0;
    rm.dither = dither ? 1.0f : 0.0f;
    return rm;
}

static umber_ref_placement to_ref_placement(const umber_command *cmd, const umber_material_placement *pl, int w, int h,
                                            bool force_fb) {
    umber_ref_placement rp = {0};
    rp.box[0] = cmd->x;
    rp.box[1] = cmd->y;
    rp.box[2] = cmd->w;
    rp.box[3] = cmd->h;
    memcpy(rp.radii, cmd->radii, sizeof rp.radii);
    rp.opacity = pl->opacity;
    rp.fold = pl->fold;
    rp.waist = pl->waist;
    rp.span = pl->span;
    rp.viewport[0] = (float)w;
    rp.viewport[1] = (float)h;
    rp.force_fallback = force_fb;
    if ((pl->flags & UMBER_MATERIAL_FLAG_TINT_OVERRIDE) != 0) {
        rp.has_tint_override = true;
        memcpy(rp.tint_override, pl->tint, sizeof rp.tint_override);
    }
    if ((pl->flags & UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE) != 0) {
        rp.has_rim_light_override = true;
        memcpy(rp.rim_light_colour_override, pl->rim_light_colour, sizeof rp.rim_light_colour_override);
        memcpy(rp.rim_light_colour2_override, pl->rim_light_colour2, sizeof rp.rim_light_colour2_override);
        rp.rim_light_angle_override = pl->rim_light_angle;
    }
    return rp;
}

static int max_rect_diff(const uint8_t *a, const uint8_t *b, int stride_w, int ax, int ay, int bx, int by, int rw,
                         int rh) {
    int worst = 0;
    for (int y = 0; y < rh; y++) {
        for (int x = 0; x < rw; x++) {
            const uint8_t *pa = px(a, stride_w, ax + x, ay + y);
            const uint8_t *pb = px(b, stride_w, bx + x, by + y);
            for (int c = 0; c < 4; c++) {
                int d = abs((int)pa[c] - (int)pb[c]);
                if (d > worst) {
                    worst = d;
                }
            }
        }
    }
    return worst;
}

static void test_material_studio_lighting(void) {
    enum { W = 96, H = 96 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *bg = malloc(bytes);
    uint8_t *base_px = malloc(bytes);
    uint8_t *gpu_px = malloc(bytes);
    uint8_t *aux_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(bg && base_px && gpu_px && aux_px && ref_px && rec);
    build_checker_alpha_bg(bg, W, H);
    const char *prof = test_profile == NOTE_10 ? "note10" : "vk13";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};

    int worst_all = 0;
    for (int hide_dual = 0; hide_dual < 2; hide_dual++) {
        test_hide_dual_src_blend = hide_dual != 0;
        char why[256] = "";
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL && umber_image(g, 1, W, H, bg) == 1);
        umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_PASSES);

        umber_command bg_cmd = {
            .kind = UMBER_IMAGE, .element = 1, .w = (float)W, .h = (float)H, .colour = UINT32_MAX, .ref = 1};
        umber_frame bg_fr = {.commands = &bg_cmd, .count = 1, .clear = 0};
        umber_target_capture(t);
        assert(umber_draw(g, t, &bg_fr, rec) && umber_finish(g, rec) && umber_target_read(t, base_px, bytes));

        /* 1. Two identical elements at different coordinates: SCREEN differs, ELEMENT matches identically. */
        umber_studio st = umber_default_studio();
        st.lights[0].dir[0] = -0.25f;
        st.lights[0].dir[1] = -0.30f;
        st.lights[0].dir[2] = 0.88f;
        st.lights[0].half_angle_x = 0.28f;
        st.lights[0].half_angle_y = 0.22f;
        st.lights[0].radiance[0] = 2.4f;
        st.lights[0].radiance[1] = 2.1f;
        st.lights[0].radiance[2] = 1.8f;

        for (int mode = 0; mode < 5; mode++) {
            /* 0=opaque, 1=glass linear, 2=glass exact, 3=fallback trans=1, 4=fallback trans=0.5 */
            bool is_fb = mode >= 3;
            umber_material m = umber_default_material();
            m.base_colour[0] = 0.22f;
            m.base_colour[1] = 0.36f;
            m.base_colour[2] = 0.58f;
            m.base_colour[3] = 1.0f;
            m.rim_band = 10.0f;
            m.rim_curve = 0.4f;
            m.bulge = 0.45f;
            m.roughness = 0.12f;
            m.ior = 1.6f;
            m.studio_gain = 1.0f;
            if (mode == 1 || mode == 2) {
                m.transmission = mode == 1 ? 0.65f : 1.0f;
                m.frost = mode == 1 ? 2.0f : 0.0f;
                m.frost_space = mode == 2 ? UMBER_FROST_EXACT : UMBER_FROST_LINEAR;
                m.refraction = 3.0f;
                m.tint[0] = 0.85f;
                m.tint[1] = 0.92f;
                m.tint[2] = 1.0f;
                m.tint[3] = 0.18f;
            } else if (is_fb) {
                m.transmission = mode == 3 ? 1.0f : 0.5f;
                m.fallback_colour[0] = 0.18f;
                m.fallback_colour[1] = 0.44f;
                m.fallback_colour[2] = 0.32f;
                m.fallback_colour[3] = 1.0f;
            }
            umber_material_placement pls[2] = {umber_default_placement(0), umber_default_placement(0)};
            pls[0].backdrop = 1;
            pls[1].backdrop = 1;
            umber_command cmds[3] = {
                bg_cmd,
                {.kind = UMBER_MATERIAL,
                 .element = 10,
                 .x = 6,
                 .y = 6,
                 .w = 36,
                 .h = 36,
                 .radii = {8, 8, 8, 8},
                 .ref = 0},
                {.kind = UMBER_MATERIAL,
                 .element = 11,
                 .x = 52,
                 .y = 50,
                 .w = 36,
                 .h = 36,
                 .radii = {8, 8, 8, 8},
                 .ref = 1},
            };
            umber_frame fr = {.commands = cmds,
                              .count = 3,
                              .clear = 0,
                              .materials = &m,
                              .material_count = 1,
                              .placements = pls,
                              .placement_count = 2,
                              .studio = &st};
            umber_glass_mode(g, is_fb ? UMBER_GLASS_FALLBACK : UMBER_GLASS_FULL);
            for (int anc = 0; anc < 3; anc++) {
                /* 0=SCREEN, 1=ELEMENT via enum, 2=ELEMENT via flag */
                m.light_anchor = anc == 1 ? UMBER_ANCHOR_ELEMENT : UMBER_ANCHOR_SCREEN;
                m.flags = anc == 2 ? UMBER_MATERIAL_FLAG_ANCHOR_ELEMENT : 0;
                bool use_dither = (anc == 0);
                umber_faults(g, use_dither ? 0 : UMBER_FAULT_UNDITHERED);
                umber_target_capture(t);
                assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
                if (mode == 0) {
                    assert(rec->pass_breaks == 0 && rec->lenses == 0 && rec->lens_row_count == 0);
                }
                umber_ref_material rm = to_ref_material(&m, use_dither);
                umber_ref_studio rs = to_ref_studio(&st);
                memcpy(ref_px, base_px, bytes);
                for (int k = 0; k < 2; k++) {
                    umber_ref_placement rp = to_ref_placement(&cmds[k + 1], &pls[k], W, H, is_fb);
                    assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
                }
                int diff = max_rgba_diff(ref_px, gpu_px, bytes);
                if (diff > worst_all) {
                    worst_all = diff;
                }
                assert(diff <= 1);
                umber_command ucmds[3] = {
                    {.kind = UMBER_FILL, .element = 1, .w = (float)W, .h = (float)H, .colour = RGBA(36, 48, 64, 255)},
                    cmds[1],
                    cmds[2],
                };
                umber_frame ufr = fr;
                ufr.commands = ucmds;
                umber_faults(g, UMBER_FAULT_UNDITHERED);
                umber_target_capture(t);
                assert(umber_draw(g, t, &ufr, rec) && umber_finish(g, rec) && umber_target_read(t, aux_px, bytes));
                int pair = max_rect_diff(aux_px, aux_px, W, 6, 6, 52, 50, 36, 36);
                if (anc == 0) {
                    assert(pair > 5);
                } else {
                    assert(pair == 0);
                }
            }
        }
        umber_glass_mode(g, UMBER_GLASS_FULL);
        umber_faults(g, 0);

        /* 2. Turned opaque material with SCREEN vs ELEMENT anchor matches L1 <= 1 LSB. */
        if (hide_dual == 0) {
            umber_material tm = umber_default_material();
            tm.base_colour[0] = 0.25f;
            tm.base_colour[1] = 0.45f;
            tm.base_colour[2] = 0.70f;
            tm.rim_band = 10.0f;
            tm.bulge = 0.55f;
            tm.ior = 1.55f;
            umber_material_placement tpl = umber_default_placement(0);
            umber_command tcmds[3] = {
                bg_cmd,
                {.kind = UMBER_TURN, .element = 2, .x = 24, .y = 20, .w = 48, .h = 48, .p = {35.0f}, .ref = 1},
                {.kind = UMBER_MATERIAL,
                 .element = 3,
                 .x = 24,
                 .y = 20,
                 .w = 48,
                 .h = 48,
                 .radii = {10, 10, 10, 10},
                 .ref = 0},
            };
            umber_frame tfr = {.commands = tcmds,
                               .count = 3,
                               .clear = 0,
                               .materials = &tm,
                               .material_count = 1,
                               .placements = &tpl,
                               .placement_count = 1,
                               .studio = &st};
            for (int anc = 0; anc < 2; anc++) {
                tm.light_anchor = anc ? UMBER_ANCHOR_ELEMENT : UMBER_ANCHOR_SCREEN;
                umber_target_capture(t);
                assert(umber_draw(g, t, &tfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
                assert(rec->pass_breaks == 0 && rec->lenses == 0);
                umber_ref_material rm = to_ref_material(&tm, true);
                umber_ref_studio rs = to_ref_studio(&st);
                umber_ref_placement rp = to_ref_placement(&tcmds[2], &tpl, W, H, false);
                rp.turned = true;
                rp.turn_angle = 35.0f;
                rp.turn_pivot[0] = 48.0f;
                rp.turn_pivot[1] = 44.0f;
                memcpy(ref_px, base_px, bytes);
                assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
                int diff = max_rgba_diff(ref_px, gpu_px, bytes);
                if (diff > worst_all) {
                    worst_all = diff;
                }
                assert(diff <= 1);
            }
        }

        /* 3. Explicit right hints, collinear/zero Duff ONB fallback, extreme finite right (1e38, 1e-25),
         *    roughness sweep (0, 0.15, 0.5, 1.0), studio_gain scaling, light_count 0 and 4. */
        umber_material sm = umber_default_material();
        sm.base_colour[0] = 0.18f;
        sm.base_colour[1] = 0.22f;
        sm.base_colour[2] = 0.30f;
        sm.rim_band = 14.0f;
        sm.bulge = 0.70f;
        sm.ior = 1.65f;
        sm.roughness = 0.08f;
        umber_material_placement spl = umber_default_placement(0);
        umber_command scmds[2] = {
            bg_cmd,
            {.kind = UMBER_MATERIAL,
             .element = 20,
             .x = 12,
             .y = 12,
             .w = 72,
             .h = 72,
             .radii = {14, 14, 14, 14},
             .ref = 0},
        };
        umber_studio rig = umber_default_studio();
        rig.light_count = 1;
        rig.lights[0] = (umber_material_light){
            .dir = {0.0f, 0.0f, 1.0f},
            .right = {0.70710678f, 0.70710678f, 0.0f},
            .half_angle_x = 0.55f,
            .half_angle_y = 0.08f,
            .radiance = {2.5f, 2.2f, 1.9f},
        };
        umber_frame sfr = {.commands = scmds,
                           .count = 2,
                           .clear = 0,
                           .materials = &sm,
                           .material_count = 1,
                           .placements = &spl,
                           .placement_count = 1,
                           .studio = &rig};

        static const float right_hints[][3] = {
            {0.70710678f, 0.70710678f, 0.0f}, /* rotated explicit right */
            {0.0f, 1.0f, 0.0f}, /* orthogonal vertical strip */
            {0.0f, 0.0f, 0.0f}, /* zero -> Duff ONB fallback */
            {0.0f, 0.0f, 1.0f}, /* collinear at center -> Duff ONB fallback */
            {1e38f, 1e38f, 0.0f}, /* extreme huge finite right */
            {1e-25f, 1e-25f, 0.0f}, /* extreme tiny finite right */
        };
        for (size_t ri = 0; ri < sizeof right_hints / sizeof *right_hints; ri++) {
            memcpy(rig.lights[0].right, right_hints[ri], sizeof rig.lights[0].right);
            umber_target_capture(t);
            assert(umber_draw(g, t, &sfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            umber_ref_material rm = to_ref_material(&sm, true);
            umber_ref_studio rs = to_ref_studio(&rig);
            umber_ref_placement rp = to_ref_placement(&scmds[1], &spl, W, H, false);
            memcpy(ref_px, base_px, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
            int diff = max_rgba_diff(ref_px, gpu_px, bytes);
            if (diff > worst_all) {
                worst_all = diff;
            }
            assert(diff <= 1);
            if (ri == 0) {
                memcpy(aux_px, gpu_px, bytes);
            } else if (ri == 1) {
                assert(max_rgba_diff(aux_px, gpu_px, bytes) > 15);
            } else if (ri == 4 || ri == 5) {
                assert(max_rgba_diff(aux_px, gpu_px, bytes) <= 1);
            }
        }

        /* Roughness sweep (0.0, 0.15, 0.5, 1.0) and studio_gain scaling (0.5, 1.0, 2.0). */
        rig = umber_default_studio();
        const float roughs[4] = {0.0f, 0.15f, 0.5f, 1.0f};
        for (int r = 0; r < 4; r++) {
            sm.roughness = roughs[r];
            umber_target_capture(t);
            assert(umber_draw(g, t, &sfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            umber_ref_material rm = to_ref_material(&sm, true);
            umber_ref_studio rs = to_ref_studio(&rig);
            umber_ref_placement rp = to_ref_placement(&scmds[1], &spl, W, H, false);
            memcpy(ref_px, base_px, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
            int diff = max_rgba_diff(ref_px, gpu_px, bytes);
            if (diff > worst_all) {
                worst_all = diff;
            }
            assert(diff <= 1);
            if (r == 0) {
                memcpy(aux_px, gpu_px, bytes);
            } else if (r == 3) {
                assert(max_rgba_diff(aux_px, gpu_px, bytes) > 15);
            }
        }
        sm.roughness = 0.15f;
        const float gains[3] = {0.5f, 1.0f, 2.0f};
        for (int gi = 0; gi < 3; gi++) {
            sm.studio_gain = gains[gi];
            umber_target_capture(t);
            assert(umber_draw(g, t, &sfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            umber_ref_material rm = to_ref_material(&sm, true);
            umber_ref_studio rs = to_ref_studio(&rig);
            umber_ref_placement rp = to_ref_placement(&scmds[1], &spl, W, H, false);
            memcpy(ref_px, base_px, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
            int diff = max_rgba_diff(ref_px, gpu_px, bytes);
            if (diff > worst_all) {
                worst_all = diff;
            }
            assert(diff <= 1);
        }
        sm.studio_gain = 1.0f;

        /* light_count = 0 (ambient-only) and light_count = 4 (max softboxes). */
        umber_studio rig0 = umber_default_studio();
        rig0.light_count = 0;
        rig0.ambient_zenith[0] = 0.35f;
        rig0.ambient_zenith[1] = 0.45f;
        rig0.ambient_zenith[2] = 0.65f;
        rig0.ambient_horizon[0] = 0.55f;
        rig0.ambient_horizon[1] = 0.30f;
        rig0.ambient_horizon[2] = 0.20f;
        rig0.ambient_nadir[0] = 0.10f;
        rig0.ambient_nadir[1] = 0.40f;
        rig0.ambient_nadir[2] = 0.15f;

        umber_studio rig4 = rig0;
        rig4.light_count = 4;
        rig4.lights[0] =
            (umber_material_light){{-0.45f, -0.35f, 0.80f}, {1.0f, 0.0f, 0.0f}, 0.32f, 0.22f, {1.5f, 0.8f, 0.6f}};
        rig4.lights[1] =
            (umber_material_light){{0.50f, -0.30f, 0.78f}, {0.0f, 1.0f, 0.0f}, 0.26f, 0.24f, {0.6f, 1.4f, 0.9f}};
        rig4.lights[2] =
            (umber_material_light){{-0.30f, 0.55f, 0.72f}, {0.0f, 0.0f, 0.0f}, 0.28f, 0.18f, {0.7f, 0.9f, 1.6f}};
        rig4.lights[3] =
            (umber_material_light){{0.35f, 0.45f, 0.76f}, {-0.6f, 0.8f, 0.0f}, 0.20f, 0.30f, {1.2f, 1.1f, 0.5f}};
        const umber_studio *rigs[2] = {&rig0, &rig4};
        for (int rc = 0; rc < 2; rc++) {
            sfr.studio = rigs[rc];
            umber_target_capture(t);
            assert(umber_draw(g, t, &sfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            umber_ref_material rm = to_ref_material(&sm, true);
            umber_ref_studio rs = to_ref_studio(rigs[rc]);
            umber_ref_placement rp = to_ref_placement(&scmds[1], &spl, W, H, false);
            memcpy(ref_px, base_px, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
            int diff = max_rgba_diff(ref_px, gpu_px, bytes);
            if (diff > worst_all) {
                worst_all = diff;
            }
            assert(diff <= 1);
        }

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
    test_hide_dual_src_blend = false;
    printf("mat_studio[%s] anchors/right/roughness/gain/0..4lights max_diff=%d OK\n", prof, worst_all);
    free(rec);
    free(ref_px);
    free(aux_px);
    free(gpu_px);
    free(base_px);
    free(bg);
}

static float ref_span_over(float s, float lo, float hi) {
    return fmaxf(0.0f, fminf(s + 0.5f, hi) - fmaxf(s - 0.5f, lo));
}

static float ref_band_cover(float s, float thick, float wide) {
    float sc = fminf(s, thick * 0.5f);
    float over = ref_span_over(sc, 0.0f, thick);
    if (2.0f * wide < thick) {
        over -= ref_span_over(sc, wide, thick - wide);
    }
    return over < 0.0f ? 0.0f : (over > 1.0f ? 1.0f : over);
}

/* Single-pass continuous-float Porter-Duff composite of umber_ref_eval_pixel + positional rim light. */
static void ref_composite_single_pass_rim(uint8_t *dst, int w, int h, const uint8_t *bg, const umber_ref_material *m,
                                          const umber_ref_studio *st, const umber_ref_placement *pl) {
    umber_ref_take take = {0};
    bool needs_take = m->transmission > 0.0f && !pl->force_fallback;
    if (needs_take) {
        assert(umber_ref_take_filter(bg, w, h, m, pl, false, &take) == 1);
    }
    float angle = pl->has_rim_light_override ? pl->rim_light_angle_override : m->rim_light_angle;
    float ux = cosf(angle * 3.14159265358979323846f / 180.0f);
    float uy = sinf(angle * 3.14159265358979323846f / 180.0f);
    bool scr = m->light_anchor == UMBER_REF_ANCHOR_SCREEN;
    float rw = scr ? fmaxf(pl->viewport[0], 1.0f) : pl->box[2];
    float rh = scr ? fmaxf(pl->viewport[1], 1.0f) : pl->box[3];
    float rcx = scr ? 0.5f * rw : pl->box[0] + 0.5f * pl->box[2];
    float rcy = scr ? 0.5f * rh : pl->box[1] + 0.5f * pl->box[3];
    float len = fabsf(rw * ux) + fabsf(rh * uy);
    float dx = len > 0.0f ? ux / len : 0.0f;
    float dy = len > 0.0f ? uy / len : 0.0f;
    const float *c0 = pl->has_rim_light_override ? pl->rim_light_colour_override : m->rim_light_colour;
    const float *c1 = pl->has_rim_light_override ? pl->rim_light_colour2_override : m->rim_light_colour2;
    float tail = m->rim_light_tail < 0.0f ? 0.0f : (m->rim_light_tail > 1.0f ? 1.0f : m->rim_light_tail);
    float thick = fminf(pl->box[2], pl->box[3]);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            float sx = (float)x + 0.5f;
            float sy = (float)y + 0.5f;
            umber_ref_height_sample hs = umber_ref_eval_height(m, pl, sx, sy);
            float src[4], cov = 0.0f;
            umber_ref_eval_pixel(m, st, pl, needs_take ? &take : NULL, sx, sy, src, &cov);
            float rcov = m->rim_light_width > 0.0f ? ref_band_cover(-hs.sdf, thick, m->rim_light_width) : 0.0f;
            float ra = 0.0f;
            float rpre[4] = {0};
            if (rcov > 0.0f && (c0[3] > 0.0f || c1[3] > 0.0f)) {
                float t = (sx - rcx) * dx + (sy - rcy) * dy + 0.5f;
                t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
                float lo = t / 0.38f;
                lo = lo < 0.0f ? 0.0f : (lo > 1.0f ? 1.0f : lo);
                float hi = (t - 0.62f) / 0.38f;
                hi = hi < 0.0f ? 0.0f : (hi > 1.0f ? 1.0f : hi);
                float col[4];
                for (int k = 0; k < 4; k++) {
                    float a0 = c0[k] + (c1[k] - c0[k]) * lo;
                    float a1 = c1[k] + (c0[k] - c1[k]) * tail;
                    col[k] = a0 + (a1 - a0) * hi;
                }
                ra = col[3] * rcov * pl->opacity;
                rpre[0] = col[0] * ra;
                rpre[1] = col[1] * ra;
                rpre[2] = col[2] * ra;
                rpre[3] = ra;
            }
            if (cov <= 0.0f && ra <= 0.0f) {
                continue;
            }
            uint8_t *p = &dst[(size_t)(y * w + x) * 4];
            float d[4] = {(float)p[0] / 255.0f, (float)p[1] / 255.0f, (float)p[2] / 255.0f, (float)p[3] / 255.0f};
            float comb[4];
            for (int k = 0; k < 4; k++) {
                comb[k] = rpre[k] + (1.0f - ra) * (src[k] * cov);
            }
            float ccov = needs_take ? (cov + ra - cov * ra) : comb[3];
            for (int k = 0; k < 4; k++) {
                float v = comb[k] + (1.0f - ccov) * d[k];
                v = (v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v)) * 255.0f + 0.5f;
                p[k] = v >= 255.0f ? 255u : (uint8_t)v;
            }
        }
    }
    if (needs_take) {
        umber_ref_take_free(&take);
    }
}

static void test_material_softbox_near_collinear(umber *g, umber_backend *b, umber_record *rec) {
    enum { W = 65, H = 49 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *base_px = calloc(1, bytes);
    uint8_t *gpu_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    assert(base_px && gpu_px && ref_px);
    char why[256] = "";
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(t != NULL);
    umber_faults(g, UMBER_FAULT_UNDITHERED);

    umber_material m = umber_default_material();
    m.light_anchor = UMBER_ANCHOR_ELEMENT;
    m.ior = 3.0f;
    m.roughness = 0.0f;
    m.base_colour[0] = m.base_colour[1] = m.base_colour[2] = 0.0f;
    umber_material_placement pl = umber_default_placement(0);
    umber_command cmd = {.kind = UMBER_MATERIAL, .element = 1, .x = 16, .y = 8, .w = 33, .h = 33};
    umber_studio st = {0};
    st.light_count = 1;
    st.lights[0] = (umber_material_light){
        .dir = {0.4f, 0.2f, 0.88f},
        .right = {0x1.9999fp-2f, 0x1.999a02p-3f, 0x1.c28f5cp-1f},
        .half_angle_x = 0.43f,
        .half_angle_y = 0.23f,
        .radiance = {2.0f, 2.0f, 2.0f},
    };
    umber_frame fr = {.commands = &cmd,
                      .count = 1,
                      .materials = &m,
                      .material_count = 1,
                      .placements = &pl,
                      .placement_count = 1,
                      .studio = &st};
    umber_ref_material rm = to_ref_material(&m, false);
    umber_ref_placement rp = to_ref_placement(&cmd, &pl, W, H, false);

    /* Exact near-collinear witness and explicitly collinear (right == dir) Duff ONB control. */
    for (int c = 0; c < 2; c++) {
        if (c == 1) {
            memcpy(st.lights[0].right, st.lights[0].dir, sizeof st.lights[0].right);
        }
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        umber_ref_studio rs = to_ref_studio(&st);
        memcpy(ref_px, base_px, bytes);
        assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
        assert(max_rgba_diff(ref_px, gpu_px, bytes) <= 1);
        const uint8_t *ctr = px(gpu_px, W, 32, 24);
        if (c == 0) {
            assert(ctr[0] == 0 && ctr[1] == 0 && ctr[2] == 0);
        } else {
            assert(ctr[0] > 100);
        }
    }

    /* Sweep near-collinear hints spanning both sides of the 1e-6 Duff ONB threshold. */
    for (int k = 0; k < 36; k++) {
        float a = 6.2831853f * (float)k / 36.0f;
        float near = 0.85e-6f + (float)(k % 6) * 1.5e-7f;
        st.lights[0].right[0] = st.lights[0].dir[0] + near * cosf(a);
        st.lights[0].right[1] = st.lights[0].dir[1] + near * sinf(a);
        st.lights[0].right[2] = st.lights[0].dir[2];
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        umber_ref_studio rs = to_ref_studio(&st);
        memcpy(ref_px, base_px, bytes);
        assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
        assert(max_rgba_diff(ref_px, gpu_px, bytes) <= 1);
    }

    umber_faults(g, 0);
    umber_target_close(t);
    free(ref_px);
    free(gpu_px);
    free(base_px);
}

static void test_material_extreme_dome_normals(umber *g, umber_backend *b, umber_record *rec) {
    enum { W = 65, H = 49 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *gpu_px = malloc(bytes);
    assert(gpu_px != NULL);
    char why[256] = "";
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(t != NULL);
    umber_faults(g, UMBER_FAULT_UNDITHERED);

    umber_studio st = {0};
    st.ambient_zenith[0] = 0.25f;
    st.ambient_horizon[1] = 0.40f;
    st.ambient_nadir[2] = 0.75f;
    umber_command cmd = {.kind = UMBER_MATERIAL, .element = 1, .x = 16, .y = 8, .w = 33, .h = 33};
    const float bulges[2] = {1e28f, 1e32f};
    const float refrs[2] = {0.0f, 1e-39f};

    for (int fold = 0; fold < 3; fold++) {
        for (int mode = 0; mode < 4; mode++) {
            umber_material m = umber_default_material();
            m.base_colour[0] = m.base_colour[1] = m.base_colour[2] = 0.0f;
            m.fallback_colour[0] = m.fallback_colour[1] = m.fallback_colour[2] = 0.0f;
            m.ior = 1.0f;
            if (mode > 0) {
                m.transmission = 0.85f;
                m.frost_space = mode == 2 ? UMBER_FROST_EXACT : UMBER_FROST_LINEAR;
            }
            umber_glass_mode(g, mode == 3 ? UMBER_GLASS_FALLBACK : UMBER_GLASS_FULL);
            umber_material_placement pl = umber_default_placement(0);
            if (fold > 0) {
                pl.fold = fold == 1 ? 24.0f : nextafterf(26.5f, -INFINITY);
                pl.waist = 4.0f;
                pl.span = fold == 1 ? 6.0f : 0x1p-18f;
            }
            umber_frame fr = {.commands = &cmd,
                              .count = 1,
                              .materials = &m,
                              .material_count = 1,
                              .placements = &pl,
                              .placement_count = 1,
                              .studio = &st};
            for (int r = 0; r < 2; r++) {
                m.refraction = refrs[r];
                for (int bi = 0; bi < 2; bi++) {
                    m.bulge = bulges[bi];
                    umber_target_capture(t);
                    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
                    assert(rec->pass_breaks == (uint32_t)(mode == 1 || mode == 2));
                    const uint8_t *p = px(gpu_px, W, 37, 26);
                    int exp_b = fold == 2 ? 112 : 225;
                    int exp_a = fold == 2 ? 128 : 255;
                    assert(p[0] == 0 && p[1] == 0 && abs((int)p[2] - exp_b) <= 1 && p[3] == exp_a);
                }
            }
        }
    }

    umber_glass_mode(g, UMBER_GLASS_FULL);
    umber_faults(g, 0);
    umber_target_close(t);
    free(gpu_px);
}

static void test_material_grazing_and_rim_light(void) {
    enum { W = 96, H = 96 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *base_px = malloc(bytes);
    uint8_t *gpu_px = malloc(bytes);
    uint8_t *dual_px = malloc(bytes);
    uint8_t *punch_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    uint8_t *fref_px = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(base_px && gpu_px && dual_px && punch_px && ref_px && fref_px && rec);
    const char *prof = test_profile == NOTE_10 ? "note10" : "vk13";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};

    umber_command bg_cmds[3] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 48, .h = 96, .colour = RGBA(200, 70, 50, 255)},
        {.kind = UMBER_FILL, .element = 2, .x = 48, .y = 0, .w = 48, .h = 96, .colour = RGBA(60, 140, 230, 128)},
        {.kind = UMBER_PUNCH, .element = 3, .x = 32, .y = 32, .w = 32, .h = 32},
    };
    umber_studio st = umber_default_studio();
    st.ambient_nadir[0] = 0.08f;
    st.ambient_nadir[1] = 0.42f;
    st.ambient_nadir[2] = 0.24f;

    int worst_grazing = 0;
    int worst_rim = 0;
    for (int hide_dual = 0; hide_dual < 2; hide_dual++) {
        test_hide_dual_src_blend = hide_dual != 0;
        char why[256] = "";
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_PASSES);

        umber_frame bg_fr = {.commands = bg_cmds, .count = 3, .clear = 0};
        umber_target_capture(t);
        assert(umber_draw(g, t, &bg_fr, rec) && umber_finish(g, rec) && umber_target_read(t, base_px, bytes));

        /* 1. Grazing >= 45 deg slopes (|g| >= 1, R.z <= 0) with refraction == 0 and refraction != 0, plus folded. */
        for (int gc = 0; gc < 4; gc++) {
            /* 0=opaque steep bulge+rim, 1=glass linear refr=0, 2=glass exact refr=4, 3=folded steep glass */
            umber_material gm = umber_default_material();
            gm.base_colour[0] = 0.20f;
            gm.base_colour[1] = 0.25f;
            gm.base_colour[2] = 0.35f;
            gm.transmission = gc == 0 ? 0.0f : 1.0f;
            gm.frost = gc == 1 ? 0.0f : 1.5f;
            gm.frost_space = gc == 2 ? UMBER_FROST_EXACT : UMBER_FROST_LINEAR;
            gm.refraction = gc == 2 ? 4.0f : 0.0f;
            gm.rim_band = 14.0f;
            gm.rim_curve = 0.7f;
            gm.bulge = 2.0f;
            gm.ior = 1.6f;
            gm.studio_gain = 1.1f;
            umber_material_placement gpl = umber_default_placement(0);
            gpl.backdrop = 3;
            if (gc == 3) {
                gpl.fold = 48.0f;
                gpl.waist = 8.0f;
                gpl.span = 16.0f;
            }
            umber_command gcmds[4] = {
                bg_cmds[0],
                bg_cmds[1],
                bg_cmds[2],
                {.kind = UMBER_MATERIAL,
                 .element = 10,
                 .x = 12,
                 .y = 12,
                 .w = 72,
                 .h = 72,
                 .radii = {12, 12, 12, 12},
                 .ref = 0},
            };
            umber_frame gfr = {.commands = gcmds,
                               .count = 4,
                               .clear = 0,
                               .materials = &gm,
                               .material_count = 1,
                               .placements = &gpl,
                               .placement_count = 1,
                               .studio = &st};
            umber_target_capture(t);
            assert(umber_draw(g, t, &gfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            umber_ref_material rm = to_ref_material(&gm, true);
            umber_ref_studio rs = to_ref_studio(&st);
            umber_ref_placement rp = to_ref_placement(&gcmds[3], &gpl, W, H, false);
            memcpy(ref_px, base_px, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
            int diff = max_rgba_diff(ref_px, gpu_px, bytes);
            if (diff > worst_grazing) {
                worst_grazing = diff;
            }
            assert(diff <= 1);
        }

        /* Extreme huge bulge (|g| > 1e15 overflow guard): finite nadir reflection, zero NaN. */
        if (hide_dual == 0) {
            test_material_softbox_near_collinear(g, b, rec);
            test_material_extreme_dome_normals(g, b, rec);
            umber_material hm = umber_default_material();
            hm.base_colour[0] = 0.2f;
            hm.base_colour[1] = 0.2f;
            hm.base_colour[2] = 0.2f;
            hm.bulge = 1e15f;
            hm.refraction = 0.0f;
            hm.ior = 1.5f;
            umber_material_placement hpl = umber_default_placement(0);
            umber_command hcmds[4] = {
                bg_cmds[0],
                bg_cmds[1],
                bg_cmds[2],
                {.kind = UMBER_MATERIAL, .element = 11, .x = 16, .y = 16, .w = 64, .h = 64, .ref = 0},
            };
            umber_frame hfr = {.commands = hcmds,
                               .count = 4,
                               .clear = 0,
                               .materials = &hm,
                               .material_count = 1,
                               .placements = &hpl,
                               .placement_count = 1,
                               .studio = &st};
            umber_target_capture(t);
            assert(umber_draw(g, t, &hfr, rec) && umber_finish(g, rec) && umber_target_read(t, dual_px, bytes));
            umber_ref_material rm = to_ref_material(&hm, true);
            umber_ref_studio rs = to_ref_studio(&st);
            umber_ref_placement rp = to_ref_placement(&hcmds[3], &hpl, W, H, false);
            memcpy(ref_px, base_px, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
            assert(max_rgba_diff(ref_px, dual_px, bytes) <= 1);

            hm.bulge = 1e20f;
            umber_target_capture(t);
            assert(umber_draw(g, t, &hfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            assert(max_rgba_diff(dual_px, gpu_px, bytes) <= 1);
        }

        /* 2. Positional rim light: SCREEN vs ELEMENT anchor, per-placement overrides, tail sweep, folded,
         *    opaque + transmissive + translucent opacity=0.6 over opaque/half-alpha/punched destination. */
        umber_material rbase = umber_default_material();
        rbase.base_colour[0] = 0.16f;
        rbase.base_colour[1] = 0.24f;
        rbase.base_colour[2] = 0.34f;
        rbase.rim_light_colour[0] = 1.0f;
        rbase.rim_light_colour[1] = 0.92f;
        rbase.rim_light_colour[2] = 0.72f;
        rbase.rim_light_colour[3] = 0.90f;
        rbase.rim_light_colour2[0] = 0.25f;
        rbase.rim_light_colour2[1] = 0.65f;
        rbase.rim_light_colour2[2] = 1.0f;
        rbase.rim_light_colour2[3] = 0.20f;
        rbase.rim_light_width = 3.5f;
        rbase.rim_light_angle = 45.0f;
        rbase.rim_light_tail = 0.5f;

        /* 2a. Two identical opaque rim-lit elements: SCREEN differs, ELEMENT matches byte-for-byte, 0 pass breaks. */
        umber_material_placement rpls[2] = {umber_default_placement(0), umber_default_placement(0)};
        umber_command rcmds[5] = {
            bg_cmds[0],
            bg_cmds[1],
            bg_cmds[2],
            {.kind = UMBER_MATERIAL, .element = 20, .x = 6, .y = 6, .w = 34, .h = 34, .radii = {8, 8, 8, 8}, .ref = 0},
            {.kind = UMBER_MATERIAL,
             .element = 21,
             .x = 54,
             .y = 54,
             .w = 34,
             .h = 34,
             .radii = {8, 8, 8, 8},
             .ref = 1},
        };
        umber_frame rfr = {.commands = rcmds,
                           .count = 5,
                           .clear = 0,
                           .materials = &rbase,
                           .material_count = 1,
                           .placements = rpls,
                           .placement_count = 2,
                           .studio = &st};
        umber_faults(g, UMBER_FAULT_UNDITHERED);
        for (int anc = 0; anc < 2; anc++) {
            rbase.light_anchor = anc ? UMBER_ANCHOR_ELEMENT : UMBER_ANCHOR_SCREEN;
            umber_target_capture(t);
            assert(umber_draw(g, t, &rfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            assert(rec->pass_breaks == 0 && rec->lenses == 0 && rec->lens_row_count == 0);
            umber_ref_material rm = to_ref_material(&rbase, false);
            umber_ref_studio rs = to_ref_studio(&st);
            memcpy(ref_px, base_px, bytes);
            memcpy(fref_px, base_px, bytes);
            for (int k = 0; k < 2; k++) {
                umber_ref_placement rp = to_ref_placement(&rcmds[k + 3], &rpls[k], W, H, false);
                assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
                ref_composite_single_pass_rim(fref_px, W, H, base_px, &rm, &rs, &rp);
            }
            int diff_sp = max_rgba_diff(fref_px, gpu_px, bytes);
            int diff_2p = max_rgba_diff(ref_px, gpu_px, bytes);
            if (diff_sp > worst_rim) {
                worst_rim = diff_sp;
            }
            assert(diff_sp <= 1 && diff_2p <= 2);
            /* Fully-covered opaque surface + rim pixels (base_a == 1, opacity == 1) match two-pass L1 within <= 1 LSB. */
            for (int k = 0; k < 2; k++) {
                umber_ref_placement rp = to_ref_placement(&rcmds[k + 3], &rpls[k], W, H, false);
                for (int y = 0; y < H; y++) {
                    for (int x = 0; x < W; x++) {
                        umber_ref_height_sample hs = umber_ref_eval_height(&rm, &rp, (float)x + 0.5f, (float)y + 0.5f);
                        if (hs.coverage >= 1.0f) {
                            assert(max_rect_diff(ref_px, gpu_px, W, x, y, x, y, 1, 1) <= 1);
                        }
                    }
                }
            }
            /* Check SCREEN differs and ELEMENT is byte-identical over a uniform clear background (rim light alone). */
            umber_material rim_only = rbase;
            rim_only.studio_gain = 0.0f;
            umber_frame ufr = rfr;
            ufr.commands = &rcmds[3];
            ufr.count = 2;
            ufr.materials = &rim_only;
            umber_target_capture(t);
            assert(umber_draw(g, t, &ufr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            int pair = max_rect_diff(gpu_px, gpu_px, W, 6, 6, 54, 54, 34, 34);
            if (anc == 0) {
                assert(pair > 20);
            } else {
                assert(pair == 0);
            }
        }
        umber_faults(g, 0);

        /* 2b. Two distinct per-placement rim overrides on the same base material in one frame. */
        rpls[0].flags = UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE;
        rpls[0].rim_light_angle = 20.0f;
        rpls[0].rim_light_colour[0] = 1.0f;
        rpls[0].rim_light_colour[1] = 0.25f;
        rpls[0].rim_light_colour[2] = 0.15f;
        rpls[0].rim_light_colour[3] = 0.95f;
        rpls[0].rim_light_colour2[0] = 1.0f;
        rpls[0].rim_light_colour2[1] = 0.90f;
        rpls[0].rim_light_colour2[2] = 0.20f;
        rpls[0].rim_light_colour2[3] = 0.45f;
        rpls[1].flags = UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE;
        rpls[1].rim_light_angle = 210.0f;
        rpls[1].rim_light_colour[0] = 0.15f;
        rpls[1].rim_light_colour[1] = 0.95f;
        rpls[1].rim_light_colour[2] = 0.85f;
        rpls[1].rim_light_colour[3] = 0.95f;
        rpls[1].rim_light_colour2[0] = 0.20f;
        rpls[1].rim_light_colour2[1] = 0.30f;
        rpls[1].rim_light_colour2[2] = 1.0f;
        rpls[1].rim_light_colour2[3] = 0.40f;
        umber_target_capture(t);
        assert(umber_draw(g, t, &rfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        assert(rec->pass_breaks == 0 &&
               rec->material_bytes == 2 * sizeof(umber_gpu_material) + sizeof(umber_gpu_studio));
        {
            umber_ref_material rm = to_ref_material(&rbase, true);
            umber_ref_studio rs = to_ref_studio(&st);
            memcpy(ref_px, base_px, bytes);
            memcpy(fref_px, base_px, bytes);
            for (int k = 0; k < 2; k++) {
                umber_ref_placement rp = to_ref_placement(&rcmds[k + 3], &rpls[k], W, H, false);
                assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
                ref_composite_single_pass_rim(fref_px, W, H, base_px, &rm, &rs, &rp);
            }
            int diff_sp = max_rgba_diff(fref_px, gpu_px, bytes);
            int diff_2p = max_rgba_diff(ref_px, gpu_px, bytes);
            if (diff_sp > worst_rim) {
                worst_rim = diff_sp;
            }
            assert(diff_sp <= 1 && diff_2p <= 2);
        }

        /* 2c. Tail sweep (0.0, 0.5, 1.0) and folded outlines (normal + near-closed waist). */
        const float tails[3] = {0.0f, 0.5f, 1.0f};
        umber_material_placement fpl = umber_default_placement(0);
        fpl.backdrop = 3;
        fpl.fold = 48.0f;
        fpl.span = 14.0f;
        umber_command fcmds[4] = {
            bg_cmds[0],
            bg_cmds[1],
            bg_cmds[2],
            {.kind = UMBER_MATERIAL,
             .element = 30,
             .x = 16,
             .y = 12,
             .w = 64,
             .h = 72,
             .radii = {10, 10, 10, 10},
             .ref = 0},
        };
        umber_frame ffr = {.commands = fcmds,
                           .count = 4,
                           .clear = 0,
                           .materials = &rbase,
                           .material_count = 1,
                           .placements = &fpl,
                           .placement_count = 1,
                           .studio = &st};
        for (int ti = 0; ti < 3; ti++) {
            rbase.rim_light_tail = tails[ti];
            fpl.waist = ti == 2 ? 29.0f : (ti == 1 ? 12.0f : 0.0f); /* includes near-closed waist on w=64 */
            rbase.transmission = ti == 0 ? 0.0f : 1.0f;
            rbase.frost = ti == 1 ? 1.5f : 0.0f;
            rbase.frost_space = ti == 2 ? UMBER_FROST_EXACT : UMBER_FROST_LINEAR;
            umber_target_capture(t);
            assert(umber_draw(g, t, &ffr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            umber_ref_material rm = to_ref_material(&rbase, true);
            umber_ref_studio rs = to_ref_studio(&st);
            umber_ref_placement rp = to_ref_placement(&fcmds[3], &fpl, W, H, false);
            memcpy(ref_px, base_px, bytes);
            memcpy(fref_px, base_px, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
            ref_composite_single_pass_rim(fref_px, W, H, base_px, &rm, &rs, &rp);
            int diff_sp = max_rgba_diff(fref_px, gpu_px, bytes);
            int diff_2p = max_rgba_diff(ref_px, gpu_px, bytes);
            if (diff_sp > worst_rim) {
                worst_rim = diff_sp;
            }
            assert(diff_sp <= 1 && diff_2p <= 2);
        }

        /* 2d. Translucent (opacity=0.6) transmissive + studio + rim light over opaque, half-alpha, and punched dst:
         *     critical test verifying dualSrcBlend and PUNCH+ADD both match L1 <= 1 LSB and each other <= 1 LSB. */
        umber_material tm = rbase;
        tm.transmission = 1.0f;
        tm.frost = 1.5f;
        tm.frost_space = UMBER_FROST_LINEAR;
        tm.refraction = 3.0f;
        tm.rim_band = 10.0f;
        tm.bulge = 0.4f;
        tm.tint[0] = 0.7f;
        tm.tint[1] = 0.85f;
        tm.tint[2] = 1.0f;
        tm.tint[3] = 0.25f;
        tm.rim_light_width = 4.0f;
        tm.rim_light_tail = 0.6f;
        tm.light_anchor = UMBER_ANCHOR_SCREEN;
        fpl.waist = 0.0f;
        fpl.opacity = 0.6f;
        ffr.materials = &tm;
        umber_target_capture(t);
        uint8_t *dst_out = hide_dual ? punch_px : dual_px;
        assert(umber_draw(g, t, &ffr, rec) && umber_finish(g, rec) && umber_target_read(t, dst_out, bytes));
        {
            umber_ref_material rm = to_ref_material(&tm, true);
            umber_ref_studio rs = to_ref_studio(&st);
            umber_ref_placement rp = to_ref_placement(&fcmds[3], &fpl, W, H, false);
            memcpy(ref_px, base_px, bytes);
            memcpy(fref_px, base_px, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
            ref_composite_single_pass_rim(fref_px, W, H, base_px, &rm, &rs, &rp);
            int diff_sp = max_rgba_diff(fref_px, dst_out, bytes);
            int diff_2p = max_rgba_diff(ref_px, dst_out, bytes);
            if (diff_sp > worst_rim) {
                worst_rim = diff_sp;
            }
            assert(diff_sp <= 1 && diff_2p <= 2);
        }

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
    test_hide_dual_src_blend = false;
    int dual_vs_punch = max_rgba_diff(dual_px, punch_px, bytes);
    printf("mat_grazing_rim[%s] grazing_diff=%d rim_diff=%d translucent_dual_vs_punch=%d OK\n", prof, worst_grazing,
           worst_rim, dual_vs_punch);
    assert(dual_vs_punch <= 1);

    free(rec);
    free(fref_px);
    free(ref_px);
    free(punch_px);
    free(dual_px);
    free(gpu_px);
    free(base_px);
}

static void test_material_corner_bevel_invariants(void) {
    enum { W = 160, H = 144, N = 10 };
    const size_t bytes = (size_t)W * H * 4;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1,
                                 .cpu = test_profile == NATIVE,
                                 .cpu_lenses = true,
                                 .get_instance_proc_addr = test_vk_proc,
                                 .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_record *rec = calloc(1, sizeof *rec);
    uint8_t *bg = malloc(bytes);
    uint8_t *gpu_a = malloc(bytes);
    uint8_t *gpu_b = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    float *raw_bg = malloc((size_t)W * H * 4 * sizeof *raw_bg);
    assert(rec && bg && gpu_a && gpu_b && ref_px && raw_bg);

    static const uint32_t colors[N] = {
        RGBA(255, 0, 0, 255),     RGBA(0, 0, 255, 255),    RGBA(4, 12, 220, 255),    RGBA(0, 210, 0, 255),
        RGBA(250, 255, 100, 255), RGBA(239, 50, 150, 255), RGBA(250, 210, 128, 255), RGBA(30, 75, 120, 255),
        RGBA(175, 29, 34, 255),   RGBA(150, 200, 30, 255),
    };
    static const int edges[N + 1] = {0, 14, 25, 36, 45, 50, 61, 74, 89, 104, H};
    umber_command cmds[N + 1];
    memset(cmds, 0, sizeof cmds);
    for (int i = 0; i < N; i++) {
        cmds[i] = (umber_command){
            .kind = UMBER_FILL,
            .element = (uint32_t)i + 1,
            .y = (float)edges[i],
            .w = (float)W,
            .h = (float)(edges[i + 1] - edges[i]),
            .colour = colors[i],
        };
        for (int y = edges[i]; y < edges[i + 1]; y++) {
            for (int x = 0; x < W; x++) {
                for (int k = 0; k < 4; k++) {
                    size_t ix = (size_t)(y * W + x) * 4 + (size_t)k;
                    bg[ix] = (uint8_t)(colors[i] >> (8 * k));
                    raw_bg[ix] = (float)bg[ix] / 255.0f;
                }
            }
        }
    }
    umber_studio st = umber_default_studio();
    umber_ref_studio rst = to_ref_studio(&st);

    /* 1. Folded smooth tight-corner take containment: GPU matches independent full-backdrop evaluation. */
    {
        umber_material m = umber_default_material();
        m.transmission = 1.0f;
        m.rim_band = 14.0f;
        m.rim_curve = 0.5f;
        m.refraction = -20.0f;
        m.rim_scatter = 1.0f;
        m.studio_gain = 0.0f;
        m.frost_space = UMBER_FROST_EXACT;
        umber_material_placement pl = umber_default_placement(0);
        pl.backdrop = N;
        pl.fold = 80.0f;
        pl.waist = 8.0f;
        pl.span = 1.0f;
        cmds[N] = (umber_command){
            .kind = UMBER_MATERIAL, .element = 99, .x = 30.0f, .y = 80.0f, .w = 48.0f, .h = 40.0f, .ref = 0};
        umber_frame fr = {.commands = cmds,
                          .count = N + 1,
                          .materials = &m,
                          .material_count = 1,
                          .placements = &pl,
                          .placement_count = 1,
                          .studio = &st};
        umber_ref_take full = {
            .region = {0, 0, W, H}, .width = W, .height = H, .factor = 1, .copy_only = true, .rgba = raw_bg};
        for (int mode = 0; mode < 2; mode++) {
            m.flags = mode ? UMBER_MATERIAL_FLAG_MITRED_CORNERS : 0;
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_a, bytes));
            assert(rec->lenses == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
            if (mode == 0) {
                assert(rec->lens_rows[0].region[1] <= 42);
            } else {
                assert(rec->lens_rows[0].region[1] == 57);
            }
            umber_ref_material rm = to_ref_material(&m, false);
            umber_ref_placement rp = to_ref_placement(&cmds[N], &pl, W, H, false);
            memcpy(ref_px, bg, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, bg, &rm, &rst, &rp, false) == 1);
            assert(max_rgba_diff(ref_px, gpu_a, bytes) <= 1);
            float out[4], cov = 0.0f;
            umber_ref_eval_pixel(&rm, &rst, &rp, &full, 35.5f, 80.5f, out, &cov);
            size_t ch = (size_t)(80 * W + 35) * 4;
            for (int c = 0; c < 3; c++) {
                int expect = (int)lroundf((out[c] * cov + raw_bg[ch + (size_t)c] * (1.0f - cov)) * 255.0f);
                assert(abs((int)gpu_a[ch + (size_t)c] - expect) <= 1);
            }
            umber_forget_record(g, rec);
        }
    }

    /* 2. Folded unequal midline continuity across lx = 0 under +/-0.0001 px translation. */
    {
        umber_material m = umber_default_material();
        m.transmission = 1.0f;
        m.rim_band = 14.0f;
        m.rim_curve = 0.5f;
        m.edge_gain = 1.0f;
        m.refraction = -20.0f;
        m.rim_scatter = 1.0f;
        m.studio_gain = 0.0f;
        m.frost_space = UMBER_FROST_EXACT;
        umber_material_placement pl = umber_default_placement(0);
        pl.backdrop = N;
        pl.fold = 63.875f;
        pl.waist = 22.0f;
        pl.span = 12.0f;
        cmds[N] = (umber_command){.kind = UMBER_MATERIAL,
                                  .element = 99,
                                  .x = 30.5f,
                                  .y = 59.875f,
                                  .w = 48.0f,
                                  .h = 40.0f,
                                  .radii = {0.0f, 16.0f, 16.0f, 6.0f},
                                  .ref = 0};
        umber_frame fr = {.commands = cmds,
                          .count = N + 1,
                          .materials = &m,
                          .material_count = 1,
                          .placements = &pl,
                          .placement_count = 1,
                          .studio = &st};
        for (int mode = 0; mode < 2; mode++) {
            m.flags = mode ? UMBER_MATERIAL_FLAG_MITRED_CORNERS : 0;
            cmds[N].x = 30.5f + 0.0001f;
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_a, bytes));
            umber_forget_record(g, rec);
            cmds[N].x = 30.5f - 0.0001f;
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_b, bytes));
            umber_forget_record(g, rec);
            size_t ch = (size_t)(70 * W + 54) * 4;
            assert(memcmp(&gpu_a[ch], &gpu_b[ch], 4) == 0);
        }
    }

    /* 3. Unequal wide-quadrant byte identity: wide quadrants (r_q >= band_eff) match across smooth and mitred. */
    {
        umber_material m = umber_default_material();
        m.transmission = 1.0f;
        m.rim_band = 14.0f;
        m.rim_curve = 0.5f;
        m.edge_gain = 1.0f;
        m.refraction = -20.0f;
        m.rim_scatter = 1.0f;
        m.studio_gain = 0.0f;
        m.frost_space = UMBER_FROST_EXACT;
        umber_material_placement pl = umber_default_placement(0);
        pl.backdrop = N;
        cmds[N] = (umber_command){.kind = UMBER_MATERIAL,
                                  .element = 99,
                                  .x = 16.0f,
                                  .y = 20.0f,
                                  .w = 64.0f,
                                  .h = 56.0f,
                                  .radii = {0.0f, 16.0f, 16.0f, 6.0f},
                                  .ref = 0};
        umber_frame fr = {.commands = cmds,
                          .count = N + 1,
                          .materials = &m,
                          .material_count = 1,
                          .placements = &pl,
                          .placement_count = 1,
                          .studio = &st};
        m.flags = 0;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_a, bytes));
        umber_forget_record(g, rec);
        m.flags = UMBER_MATERIAL_FLAG_MITRED_CORNERS;
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_b, bytes));
        umber_forget_record(g, rec);
        for (int y = 0; y < H; y++) {
            for (int x = 48; x < W; x++) {
                size_t ch = (size_t)(y * W + x) * 4;
                assert(memcmp(&gpu_a[ch], &gpu_b[ch], 4) == 0);
            }
        }
    }

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    free(raw_bg);
    free(ref_px);
    free(gpu_b);
    free(gpu_a);
    free(bg);
    free(rec);
}

static void test_material_corner_bevel(void) {
    enum { W = 96, H = 96 };
    const size_t bytes = (size_t)W * H * 4;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 2,
                                 .cpu = test_profile == NATIVE,
                                 .cpu_lenses = true,
                                 .get_instance_proc_addr = test_vk_proc,
                                 .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_KINDS);
    umber_record *rec = calloc(1, sizeof *rec);
    uint8_t *base_px = malloc(bytes);
    uint8_t *gpu_smooth = malloc(bytes);
    uint8_t *gpu_mitred = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    assert(rec && base_px && gpu_smooth && gpu_mitred && ref_px);

    static const corpus_rect bg[] = {
        {0, 0, 48, 48, RGBA(224, 68, 52, 255), false},    {48, 0, 48, 48, RGBA(44, 174, 118, 255), false},
        {0, 48, 48, 48, RGBA(52, 112, 232, 255), false},  {48, 48, 48, 48, RGBA(242, 202, 54, 255), false},
        {0, 38, 96, 8, RGBA(246, 246, 250, 255), false},  {42, 0, 12, 96, RGBA(26, 22, 44, 255), false},
        {20, 16, 10, 64, RGBA(250, 140, 40, 255), false}, {66, 16, 10, 64, RGBA(180, 60, 220, 255), false},
    };
    const uint32_t bg_n = (uint32_t)(sizeof bg / sizeof *bg);
    const uint32_t clear = RGBA(20, 24, 34, 255);
    render_rects_cpu(W, H, clear, bg, (int)bg_n, base_px);

    umber_studio st = umber_default_studio();
    umber_ref_studio rst = to_ref_studio(&st);

    struct {
        const char *name;
        float box[4];
        float radii[4];
        float rim_band;
        float rim_curve;
        float edge_gain;
        float rim_scatter;
        float fold;
        float waist;
        float span;
        bool tight;
    } cases[] = {
        {"sharp_r0", {20, 24, 56, 48}, {0, 0, 0, 0}, 14.0f, 0.4f, 0.8f, 6.0f, 0, 0, 0, true},
        {"mid_r6", {20, 24, 56, 48}, {6, 6, 6, 6}, 14.0f, 0.5f, 0.7f, 4.0f, 0, 0, 0, true},
        {"unequal_0_16_16_6", {16, 20, 64, 56}, {0, 16, 16, 6}, 14.0f, 0.6f, 0.8f, 4.0f, 0, 0, 0, true},
        {"folded_r4", {24, 12, 48, 72}, {4, 4, 4, 4}, 12.0f, 0.3f, 0.5f, 4.0f, 24.0f, 6.0f, 16.0f, true},
        {"wide_r_ge_band", {16, 20, 64, 56}, {14, 16, 18, 20}, 14.0f, 0.6f, 0.8f, 6.0f, 0, 0, 0, false},
    };

    const char *prof = test_profile == NOTE_10 ? "note10" : "vk13";
    int worst_diff = 0;
    for (size_t ci = 0; ci < sizeof cases / sizeof *cases; ci++) {
        for (int shade = 0; shade < 3; shade++) {
            int32_t region_smooth_w = 0, region_mitred_w = 0;
            for (int mode = 0; mode < 2; mode++) {
                umber_material m = umber_default_material();
                m.rim_band = cases[ci].rim_band;
                m.rim_curve = cases[ci].rim_curve;
                m.edge_gain = cases[ci].edge_gain;
                m.rim_scatter = cases[ci].rim_scatter;
                if (mode == 1) {
                    m.flags |= UMBER_MATERIAL_FLAG_MITRED_CORNERS;
                }
                if (shade == 0) {
                    m.transmission = 1.0f;
                    m.frost = 0.5f;
                    m.refraction = -14.0f;
                    m.ior = 1.0f;
                    m.studio_gain = 0.0f;
                    m.tint[0] = m.tint[1] = m.tint[2] = 1.0f;
                    m.tint[3] = 0.10f;
                } else if (shade == 1) {
                    m.transmission = 1.0f;
                    m.frost = 0.5f;
                    m.refraction = -14.0f;
                    m.ior = 1.5f;
                    m.roughness = 0.2f;
                    m.studio_gain = 1.0f;
                    m.tint[0] = 0.94f;
                    m.tint[1] = 0.97f;
                    m.tint[2] = 1.0f;
                    m.tint[3] = 0.12f;
                } else {
                    m.transmission = 0.0f;
                    m.base_colour[0] = 0.28f;
                    m.base_colour[1] = 0.36f;
                    m.base_colour[2] = 0.48f;
                    m.base_colour[3] = 1.0f;
                    m.ior = 1.5f;
                    m.roughness = 0.18f;
                    m.studio_gain = 1.2f;
                }
                umber_material_placement pl = umber_default_placement(0);
                pl.backdrop = bg_n;
                pl.fold = cases[ci].fold;
                pl.waist = cases[ci].waist;
                pl.span = cases[ci].span;
                umber_command cmds[16];
                uint32_t n = 0;
                for (uint32_t k = 0; k < bg_n; k++) {
                    cmds[n++] = (umber_command){
                        .kind = UMBER_FILL,
                        .element = k + 1,
                        .x = (float)bg[k].x,
                        .y = (float)bg[k].y,
                        .w = (float)bg[k].w,
                        .h = (float)bg[k].h,
                        .colour = bg[k].colour,
                    };
                }
                umber_command mc = {
                    .kind = UMBER_MATERIAL,
                    .element = 100,
                    .x = cases[ci].box[0],
                    .y = cases[ci].box[1],
                    .w = cases[ci].box[2],
                    .h = cases[ci].box[3],
                    .ref = 0,
                };
                memcpy(mc.radii, cases[ci].radii, sizeof mc.radii);
                cmds[n++] = mc;
                umber_frame fr = {
                    .commands = cmds,
                    .count = n,
                    .clear = clear,
                    .materials = &m,
                    .material_count = 1,
                    .placements = &pl,
                    .placement_count = 1,
                    .studio = &st,
                };
                uint8_t *dst_gpu = mode == 0 ? gpu_smooth : gpu_mitred;
                umber_target_capture(t);
                assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, dst_gpu, bytes));
                if (shade < 2) {
                    assert(rec->lenses == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);
                    if (mode == 0) {
                        region_smooth_w = rec->lens_rows[0].region[2];
                    } else {
                        region_mitred_w = rec->lens_rows[0].region[2];
                    }
                }
                umber_ref_material rm = to_ref_material(&m, true);
                umber_ref_placement rp = to_ref_placement(&mc, &pl, W, H, false);
                memcpy(ref_px, base_px, bytes);
                assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rst, &rp, false) == 1);
                int diff = max_rgba_diff(ref_px, dst_gpu, bytes);
                if (diff > worst_diff) {
                    worst_diff = diff;
                }
                assert(diff <= 1);
            }
            int mode_diff = max_rgba_diff(gpu_smooth, gpu_mitred, bytes);
            if (!cases[ci].tight) {
                assert(mode_diff == 0);
                if (shade < 2) {
                    assert(region_smooth_w == region_mitred_w);
                }
            } else {
                if (ci == 0) {
                    assert(mode_diff > 5);
                }
                if (shade < 2) {
                    assert(region_smooth_w > region_mitred_w);
                }
            }
        }
    }
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    free(ref_px);
    free(gpu_mitred);
    free(gpu_smooth);
    free(base_px);
    free(rec);
    test_material_corner_bevel_invariants();
    printf("mat_corner_bevel[%s] worst_ref_diff=%d wide_exact_diff=0 invariants OK\n", prof, worst_diff);
}

static void assert_no_lens_passes(const umber_record *rec, bool opaque_only) {
    assert(rec->pass_breaks == 0 && rec->lenses == 0);
    if (opaque_only) {
        assert(rec->lens_row_count == 0);
    } else {
        assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_DISABLED);
    }
    for (uint32_t i = 0; i < rec->pass_count; i++) {
        assert(strncmp(rec->passes[i].name, "lens-", 5) != 0);
    }
}

static void test_material_metallic_and_absorption(void) {
    enum { W = 96, H = 96 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *bg = malloc(bytes);
    uint8_t *base_px = malloc(bytes);
    uint8_t *gpu_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(bg && base_px && gpu_px && ref_px && rec);
    build_checker_alpha_bg(bg, W, H);
    const char *prof = test_profile == NOTE_10 ? "note10" : "vk13";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    int worst_metal = 0;
    int worst_abs = 0;
    for (int hide_dual = 0; hide_dual < 2; hide_dual++) {
        test_hide_dual_src_blend = hide_dual != 0;
        char why[256] = "";
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL && umber_image(g, 1, W, H, bg) == 1);
        umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_PASSES);

        umber_command bg_cmd = {
            .kind = UMBER_IMAGE, .element = 1, .w = (float)W, .h = (float)H, .colour = UINT32_MAX, .ref = 1};
        umber_frame bg_fr = {.commands = &bg_cmd, .count = 1, .clear = 0};
        umber_target_capture(t);
        assert(umber_draw(g, t, &bg_fr, rec) && umber_finish(g, rec) && umber_target_read(t, base_px, bytes));

        umber_studio st = umber_default_studio();
        st.shadow_alpha = 0.0f;
        /* 1. Opaque metallic (gold, chrome, half-metal) and dielectric roughness/IOR sweeps. */
        const float metals[4] = {1.0f, 1.0f, 0.5f, 0.0f};
        const float roughs[3] = {0.05f, 0.30f, 0.70f};
        const float iors[3] = {1.2f, 1.5f, 2.4f};
        const float cols[4][4] = {
            {1.0f, 0.78f, 0.34f, 1.0f},
            {0.95f, 0.95f, 0.97f, 1.0f},
            {0.45f, 0.68f, 0.90f, 1.0f},
            {0.30f, 0.42f, 0.66f, 0.85f},
        };
        for (int ci = 0; ci < 4; ci++) {
            for (int ri = 0; ri < 3; ri++) {
                umber_material m = umber_default_material();
                memcpy(m.base_colour, cols[ci], sizeof m.base_colour);
                m.metallic = metals[ci];
                m.roughness = roughs[ri];
                m.ior = iors[ri];
                m.rim_band = 10.0f;
                m.rim_curve = 0.4f;
                m.bulge = 0.40f;
                m.studio_gain = 1.0f;
                umber_material_placement pl = umber_default_placement(0);
                umber_command cmds[2] = {
                    bg_cmd,
                    {.kind = UMBER_MATERIAL,
                     .element = 10,
                     .x = 12,
                     .y = 12,
                     .w = 72,
                     .h = 72,
                     .radii = {14, 14, 14, 14},
                     .ref = 0},
                };
                umber_frame fr = {.commands = cmds,
                                  .count = 2,
                                  .materials = &m,
                                  .material_count = 1,
                                  .placements = &pl,
                                  .placement_count = 1,
                                  .studio = &st};
                umber_faults(g, 0);
                umber_target_capture(t);
                assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
                assert_no_lens_passes(rec, true);
                umber_ref_material rm = to_ref_material(&m, true);
                umber_ref_studio rs = to_ref_studio(&st);
                umber_ref_placement rp = to_ref_placement(&cmds[1], &pl, W, H, false);
                memcpy(ref_px, base_px, bytes);
                assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
                int diff = max_rgba_diff(ref_px, gpu_px, bytes);
                if (diff > worst_metal) {
                    worst_metal = diff;
                }
                assert(diff <= 1);
            }
        }

        /* 2. Beer-Lambert absorbing glass (linear, exact, fallback) and extreme bulge with zero absorption. */
        for (int mode = 0; mode < 4; mode++) {
            bool is_fb = mode == 2;
            bool is_extreme = mode == 3;
            umber_material m = umber_default_material();
            m.transmission = mode == 0 ? 0.75f : 1.0f;
            m.frost = mode == 0 ? 2.0f : 0.0f;
            m.frost_space = mode == 1 ? UMBER_FROST_EXACT : UMBER_FROST_LINEAR;
            m.refraction = is_extreme ? 0.0f : 3.5f;
            m.rim_band = 10.0f;
            m.rim_curve = 0.5f;
            m.bulge = is_extreme ? 1e35f : 0.45f;
            m.elevation = mode == 1 ? 0.0f : 4.0f;
            m.studio_gain = is_extreme ? 0.0f : 1.0f;
            if (!is_extreme) {
                m.absorption[0] = 0.045f;
                m.absorption[1] = 0.015f;
                m.absorption[2] = 0.005f;
            }
            m.fallback_colour[0] = 0.75f;
            m.fallback_colour[1] = 0.80f;
            m.fallback_colour[2] = 0.85f;
            m.fallback_colour[3] = 1.0f;
            m.tint[0] = 0.88f;
            m.tint[1] = 0.94f;
            m.tint[2] = 1.0f;
            m.tint[3] = 0.15f;
            umber_material_placement pl = umber_default_placement(0);
            pl.backdrop = 1;
            umber_command cmds[2] = {
                bg_cmd,
                {.kind = UMBER_MATERIAL,
                 .element = 20,
                 .x = 12,
                 .y = 12,
                 .w = 72,
                 .h = 72,
                 .radii = {14, 14, 14, 14},
                 .ref = 0},
            };
            umber_frame fr = {.commands = cmds,
                              .count = 2,
                              .materials = &m,
                              .material_count = 1,
                              .placements = &pl,
                              .placement_count = 1,
                              .studio = &st};
            umber_glass_mode(g, is_fb ? UMBER_GLASS_FALLBACK : UMBER_GLASS_FULL);
            umber_faults(g, 0);
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            if (is_fb) {
                assert_no_lens_passes(rec, false);
            }
            umber_ref_material rm = to_ref_material(&m, true);
            umber_ref_studio rs = to_ref_studio(&st);
            umber_ref_placement rp = to_ref_placement(&cmds[1], &pl, W, H, is_fb);
            memcpy(ref_px, base_px, bytes);
            assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rm, &rs, &rp, false) == 1);
            int diff = max_rgba_diff(ref_px, gpu_px, bytes);
            if (diff > worst_abs) {
                worst_abs = diff;
            }
            assert(diff <= 1);
        }

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
    test_hide_dual_src_blend = false;
    free(bg);
    free(base_px);
    free(gpu_px);
    free(ref_px);
    free(rec);
    printf("mat_metallic_absorption[%s] worst_metal=%d worst_abs=%d OK\n", prof, worst_metal, worst_abs);
}

static void test_material_emission_and_glow(void) {
    enum { W = 64, H = 64 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *gpu_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    uint8_t *base_px = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(gpu_px && ref_px && base_px && rec);
    const char *prof = test_profile == NOTE_10 ? "note10" : "vk13";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    int worst_glow = 0;
    for (int hide_dual = 0; hide_dual < 2; hide_dual++) {
        test_hide_dual_src_blend = hide_dual != 0;
        char why[256] = "";
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_PASSES);
        umber_faults(g, 0);

        /* 1. Opaque emissive + glow over opaque black and over punched clear (RGB <= A everywhere). */
        umber_material rmat = umber_default_material();
        rmat.base_colour[0] = 0.1f;
        rmat.base_colour[1] = 0.1f;
        rmat.base_colour[2] = 0.1f;
        rmat.base_colour[3] = 1.0f;
        rmat.studio_gain = 0.0f;
        rmat.emission[0] = 1.0f;
        rmat.emission[1] = 0.0f;
        rmat.emission[2] = 0.0f;
        rmat.emission[3] = 1.0f;
        rmat.emission_glow = 8.0f;
        umber_material_placement rpl = umber_default_placement(0);
        umber_command rcmd = {
            .kind = UMBER_MATERIAL, .element = 1, .x = 16, .y = 16, .w = 32, .h = 32, .radii = {8, 8, 8, 8}, .ref = 0};
        for (int clear_mode = 0; clear_mode < 2; clear_mode++) {
            uint32_t clear_c = clear_mode == 0 ? RGBA(0, 0, 0, 255) : RGBA(0, 0, 0, 0);
            umber_frame fr = {.commands = &rcmd,
                              .count = 1,
                              .clear = clear_c,
                              .materials = &rmat,
                              .material_count = 1,
                              .placements = &rpl,
                              .placement_count = 1};
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
            assert_no_lens_passes(rec, true);
            memset(ref_px, 0, bytes);
            if (clear_mode == 0) {
                for (size_t i = 0; i < (size_t)W * H; i++) {
                    ref_px[4 * i + 3] = 255;
                }
            }
            umber_ref_material rm = to_ref_material(&rmat, true);
            umber_ref_placement rp = to_ref_placement(&rcmd, &rpl, W, H, false);
            assert(umber_ref_composite_rgba8(ref_px, W, H, NULL, &rm, NULL, &rp, false) == 1);
            const uint8_t *wpx = px(gpu_px, W, 49, 32);
            assert(abs((int)wpx[0] - 160) <= 1 && wpx[1] == 0 && wpx[2] == 0);
            if (clear_mode == 1) {
                for (size_t i = 0; i < (size_t)W * H; i++) {
                    const uint8_t *p = &gpu_px[4 * i];
                    assert(p[0] <= p[3] && p[1] <= p[3] && p[2] <= p[3]);
                }
            }
            int diff = max_rgba_diff(ref_px, gpu_px, bytes);
            if (diff > worst_glow) {
                worst_glow = diff;
            }
            assert(diff <= 1);
        }

        /* 2. Halo-only clip: box outside clip while outer glow extends into clip. */
        int32_t halo_clip[4] = {49, 16, 15, 32};
        umber_command ccmd = rcmd;
        ccmd.clip = 1;
        umber_frame cfr = {.commands = &ccmd,
                           .count = 1,
                           .clips = halo_clip,
                           .clip_count = 1,
                           .clear = RGBA(0, 0, 0, 255),
                           .materials = &rmat,
                           .material_count = 1,
                           .placements = &rpl,
                           .placement_count = 1};
        umber_target_capture(t);
        assert(umber_draw(g, t, &cfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        assert_no_lens_passes(rec, true);
        assert(abs((int)px(gpu_px, W, 49, 32)[0] - 160) <= 1 && px(gpu_px, W, 32, 32)[0] == 0);

        /* 3. Transmissive emissive + glow: glass must not refract its own outer glow. */
        umber_material gmat = umber_default_material();
        gmat.studio_gain = 0.0f;
        gmat.transmission = 1.0f;
        gmat.frost = 2.0f;
        gmat.refraction = -8.0f;
        gmat.rim_band = 10.0f;
        gmat.emission[0] = 0.0f;
        gmat.emission[1] = 1.0f;
        gmat.emission[2] = 0.0f;
        gmat.emission[3] = 0.8f;
        gmat.emission_glow = 8.0f;
        umber_material_placement gpl = umber_default_placement(0);
        gpl.backdrop = 1;
        umber_command gcmds[2] = {
            {.kind = UMBER_FILL, .element = 1, .x = 8, .y = 8, .w = 48, .h = 6, .colour = RGBA(0, 0, 220, 255)},
            {.kind = UMBER_MATERIAL, .element = 2, .x = 16, .y = 16, .w = 32, .h = 32, .radii = {8, 8, 8, 8}, .ref = 0},
        };
        umber_frame bg_gfr = {.commands = &gcmds[0], .count = 1, .clear = RGBA(0, 0, 0, 255)};
        umber_target_capture(t);
        assert(umber_draw(g, t, &bg_gfr, rec) && umber_finish(g, rec) && umber_target_read(t, base_px, bytes));
        umber_frame gfr = {.commands = gcmds,
                           .count = 2,
                           .clear = RGBA(0, 0, 0, 255),
                           .materials = &gmat,
                           .material_count = 1,
                           .placements = &gpl,
                           .placement_count = 1};
        umber_glass_mode(g, UMBER_GLASS_FULL);
        umber_target_capture(t);
        assert(umber_draw(g, t, &gfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        assert(rec->lenses == 1);
        umber_ref_material rgm = to_ref_material(&gmat, true);
        umber_ref_placement rgp = to_ref_placement(&gcmds[1], &gpl, W, H, false);
        memcpy(ref_px, base_px, bytes);
        assert(umber_ref_composite_rgba8(ref_px, W, H, base_px, &rgm, NULL, &rgp, false) == 1);
        int gdiff = max_rgba_diff(ref_px, gpu_px, bytes);
        if (gdiff > worst_glow) {
            worst_glow = gdiff;
        }
        assert(gdiff <= 1);

        /* 4. Folded silhouette glow (notch/neck/body attenuation matching reference). */
        umber_material fmat = rmat;
        fmat.emission[0] = 0.0f;
        fmat.emission[1] = 1.0f;
        fmat.emission[2] = 0.0f;
        umber_material_placement fpl = umber_default_placement(0);
        fpl.fold = 32.0f;
        fpl.waist = 15.0f;
        fpl.span = 8.0f;
        umber_command fcmd = {
            .kind = UMBER_MATERIAL, .element = 3, .x = 16, .y = 8, .w = 32, .h = 48, .radii = {8, 8, 8, 8}, .ref = 0};
        umber_frame ffr = {.commands = &fcmd,
                           .count = 1,
                           .clear = RGBA(0, 0, 0, 255),
                           .materials = &fmat,
                           .material_count = 1,
                           .placements = &fpl,
                           .placement_count = 1};
        umber_target_capture(t);
        assert(umber_draw(g, t, &ffr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        assert_no_lens_passes(rec, true);
        memset(ref_px, 0, bytes);
        for (size_t i = 0; i < (size_t)W * H; i++) {
            ref_px[4 * i + 3] = 255;
        }
        umber_ref_material rfm = to_ref_material(&fmat, true);
        umber_ref_placement rfp = to_ref_placement(&fcmd, &fpl, W, H, false);
        assert(umber_ref_composite_rgba8(ref_px, W, H, NULL, &rfm, NULL, &rfp, false) == 1);
        assert(px(gpu_px, W, 18, 32)[1] + 80 < px(gpu_px, W, 30, 32)[1]);
        int fdiff = max_rgba_diff(ref_px, gpu_px, bytes);
        if (fdiff > worst_glow) {
            worst_glow = fdiff;
        }
        assert(fdiff <= 1);

        /* 5. Turned opaque emissive + glow (90 deg CW bar over clear target). */
        umber_material_placement tpl = umber_default_placement(0);
        umber_command tcmds[2] = {
            {.kind = UMBER_TURN, .element = 4, .x = 12, .y = 26, .w = 40, .h = 12, .ref = 1, .p = {90.0f}},
            {.kind = UMBER_MATERIAL, .element = 4, .x = 12, .y = 26, .w = 40, .h = 12, .radii = {4, 4, 4, 4}, .ref = 0},
        };
        umber_frame tfr = {.commands = tcmds,
                           .count = 2,
                           .clear = RGBA(0, 0, 0, 0),
                           .materials = &fmat,
                           .material_count = 1,
                           .placements = &tpl,
                           .placement_count = 1};
        umber_target_capture(t);
        assert(umber_draw(g, t, &tfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        assert_no_lens_passes(rec, true);
        memset(ref_px, 0, bytes);
        umber_ref_placement rtp = to_ref_placement(&tcmds[1], &tpl, W, H, false);
        rtp.turned = true;
        rtp.turn_angle = 90.0f;
        rtp.turn_pivot[0] = 32.0f;
        rtp.turn_pivot[1] = 32.0f;
        assert(umber_ref_composite_rgba8(ref_px, W, H, NULL, &rfm, NULL, &rtp, false) == 1);
        for (size_t i = 0; i < (size_t)W * H; i++) {
            assert(gpu_px[4 * i + 1] <= gpu_px[4 * i + 3]);
        }
        assert(px(gpu_px, W, 32, 14)[1] > 200 && px(gpu_px, W, 14, 32)[1] < 15);
        int tdiff = max_rgba_diff(ref_px, gpu_px, bytes);
        if (tdiff > worst_glow) {
            worst_glow = tdiff;
        }
        assert(tdiff <= 1);

        /* 6. Bright emission[3] = 3.0 unclipped halo + fallback glow vs scoped fallback suppression. */
        umber_material bmat = rmat;
        bmat.emission[3] = 3.0f;
        bmat.emission_glow = 6.0f;
        umber_frame bfr = {.commands = &rcmd,
                           .count = 1,
                           .clear = RGBA(0, 0, 0, 255),
                           .materials = &bmat,
                           .material_count = 1,
                           .placements = &rpl,
                           .placement_count = 1};
        umber_target_capture(t);
        assert(umber_draw(g, t, &bfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        memset(ref_px, 0, bytes);
        for (size_t i = 0; i < (size_t)W * H; i++) {
            ref_px[4 * i + 3] = 255;
        }
        umber_ref_material rbm = to_ref_material(&bmat, true);
        umber_ref_placement rbp = to_ref_placement(&rcmd, &rpl, W, H, false);
        assert(umber_ref_composite_rgba8(ref_px, W, H, NULL, &rbm, NULL, &rbp, false) == 1);
        int bdiff = max_rgba_diff(ref_px, gpu_px, bytes);
        if (bdiff > worst_glow) {
            worst_glow = bdiff;
        }
        assert(bdiff <= 1);

        umber_material fbmat = rmat;
        fbmat.transmission = 1.0f;
        fbmat.fallback_colour[0] = 0.2f;
        fbmat.fallback_colour[1] = 0.2f;
        fbmat.fallback_colour[2] = 0.2f;
        umber_material_placement fbpl[2] = {umber_default_placement(0), umber_default_placement(0)};
        fbpl[0].fallbacks = 0;
        fbpl[1].fallbacks = 1;
        umber_command fbcmds[2] = {
            {.kind = UMBER_MATERIAL, .element = 5, .x = 16, .y = 16, .w = 32, .h = 32, .radii = {8, 8, 8, 8}, .ref = 0},
            {.kind = UMBER_FILL, .element = 6, .x = 16, .y = 16, .w = 32, .h = 32, .colour = RGBA(0, 0, 180, 255)},
        };
        umber_glass_mode(g, UMBER_GLASS_FALLBACK);
        umber_frame fbfr0 = {.commands = &fbcmds[0],
                             .count = 1,
                             .clear = RGBA(0, 0, 0, 255),
                             .materials = &fbmat,
                             .material_count = 1,
                             .placements = &fbpl[0],
                             .placement_count = 1};
        umber_target_capture(t);
        assert(umber_draw(g, t, &fbfr0, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        assert_no_lens_passes(rec, false);
        assert(abs((int)px(gpu_px, W, 49, 32)[0] - 160) <= 1);

        fbcmds[0].ref = 1;
        umber_frame fbfr1 = {.commands = fbcmds,
                             .count = 2,
                             .clear = RGBA(0, 0, 0, 255),
                             .materials = &fbmat,
                             .material_count = 1,
                             .placements = fbpl,
                             .placement_count = 2};
        umber_target_capture(t);
        assert(umber_draw(g, t, &fbfr1, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        assert_no_lens_passes(rec, false);
        assert(px(gpu_px, W, 49, 32)[0] == 0 && px(gpu_px, W, 32, 32)[2] == 180);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
    test_hide_dual_src_blend = false;
    free(gpu_px);
    free(ref_px);
    free(base_px);
    free(rec);
    printf("mat_emission_glow[%s] worst_ref_diff=%d OK\n", prof, worst_glow);
}

static void test_material_dither_and_direct_swapchain(void) {
    enum { W = 256, H = 64 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *dith_px = malloc(bytes);
    uint8_t *flat_px = malloc(bytes);
    uint8_t *ref_dith = malloc(bytes);
    uint8_t *ref_flat = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(dith_px && flat_px && ref_dith && ref_flat && rec);
    const char *prof = test_profile == NOTE_10 ? "note10" : "vk13";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    char why[256] = "";
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_PASSES);

    umber_studio st = umber_default_studio();
    st.shadow_alpha = 0.0f;
    umber_material m = umber_default_material();
    m.base_colour[0] = 0.85f;
    m.base_colour[1] = 0.82f;
    m.base_colour[2] = 0.78f;
    m.base_colour[3] = 1.0f;
    m.metallic = 1.0f;
    m.roughness = 0.45f;
    m.bulge = 0.12f;
    m.studio_gain = 1.0f;
    m.emission[0] = 0.2f;
    m.emission[1] = 0.4f;
    m.emission[2] = 0.8f;
    m.emission[3] = 0.35f;
    m.emission_glow = 6.0f;
    umber_material_placement pl = umber_default_placement(0);
    umber_command cmd = {
        .kind = UMBER_MATERIAL, .element = 1, .x = 8, .y = 8, .w = 240, .h = 48, .radii = {8, 8, 8, 8}, .ref = 0};
    umber_frame fr = {.commands = &cmd,
                      .count = 1,
                      .clear = RGBA(0, 0, 0, 255),
                      .materials = &m,
                      .material_count = 1,
                      .placements = &pl,
                      .placement_count = 1,
                      .studio = &st};

    /* Warm up buffers and capture baseline memory; opaque metallic + glow must allocate zero RGBA16F scratch. */
    umber_faults(g, 0);
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, dith_px, bytes));
    assert_no_lens_passes(rec, true);
    uint64_t mem_after_first = rec->memory_allocated;

    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, flat_px, bytes));
    assert_no_lens_passes(rec, true);
    assert(rec->memory_allocated == mem_after_first);

    memset(ref_dith, 0, bytes);
    memset(ref_flat, 0, bytes);
    for (size_t i = 0; i < (size_t)W * H; i++) {
        ref_dith[4 * i + 3] = 255;
        ref_flat[4 * i + 3] = 255;
    }
    umber_ref_studio rs = to_ref_studio(&st);
    umber_ref_placement rp = to_ref_placement(&cmd, &pl, W, H, false);
    umber_ref_material rm_d = to_ref_material(&m, true);
    umber_ref_material rm_f = to_ref_material(&m, false);
    assert(umber_ref_composite_rgba8(ref_dith, W, H, NULL, &rm_d, &rs, &rp, false) == 1);
    assert(umber_ref_composite_rgba8(ref_flat, W, H, NULL, &rm_f, &rs, &rp, false) == 1);
    assert(max_rgba_diff(ref_dith, dith_px, bytes) <= 1);
    assert(max_rgba_diff(ref_flat, flat_px, bytes) <= 1);
    assert(max_rgba_diff(ref_flat, dith_px, bytes) <= 1);

    int changed = 0;
    for (int y = 16; y < 48; y++) {
        for (int x = 16; x < 240; x++) {
            const uint8_t *pd = px(dith_px, W, x, y);
            const uint8_t *pf = px(flat_px, W, x, y);
            if (pd[0] != pf[0] || pd[1] != pf[1] || pd[2] != pf[2]) {
                changed++;
            }
        }
    }
    assert(changed > 500);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    free(dith_px);
    free(flat_px);
    free(ref_dith);
    free(ref_flat);
    free(rec);
    printf("mat_dither_direct[%s] dithered_pixels=%d OK\n", prof, changed);
}

static void assert_zero_width_fallback_span(umber *g, umber_target *t, umber_record *rec, uint8_t *gpu_px, size_t bytes,
                                            int w) {
    umber_material m = umber_default_material();
    umber_material_placement pl = umber_default_placement(0);
    pl.fallbacks = 1;
    umber_command cmds[2] = {
        {.kind = UMBER_MATERIAL, .element = 1, .x = 24, .y = 24, .w = 0, .h = 12},
        {.kind = UMBER_FILL, .element = 2, .x = 18, .y = 18, .w = 24, .h = 24, .colour = RGBA(255, 0, 255, 255)},
    };
    umber_frame fr = {.commands = cmds,
                      .count = 2,
                      .clear = RGBA(0, 0, 0, 255),
                      .materials = &m,
                      .material_count = 1,
                      .placements = &pl,
                      .placement_count = 1};
    for (int v = 0; v < 3; v++) {
        m.transmission = v > 0 ? 1.0f : 0.0f;
        umber_glass_mode(g, v == 2 ? UMBER_GLASS_FALLBACK : UMBER_GLASS_FULL);
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        const uint8_t *s = px(gpu_px, w, 20, 20);
        if (v < 2) {
            assert(s[0] == 0 && s[1] == 0 && s[2] == 0 && s[3] == 255);
            assert(rec->kind_instances[UMBER_STAT_FILL] == 0 && rec->kind_instances[UMBER_STAT_MATERIAL] == 0);
        } else {
            assert(s[0] == 255 && s[1] == 0 && s[2] == 255 && s[3] == 255);
            assert(rec->kind_instances[UMBER_STAT_FILL] == 1 && rec->kind_instances[UMBER_STAT_MATERIAL] == 0);
        }
        assert(rec->lenses == 0);
    }
    umber_glass_mode(g, UMBER_GLASS_FULL);
}

static void assert_extreme_glow_and_absorption(umber *g, umber_target *t, umber_record *rec, uint8_t *gpu_px,
                                               uint8_t *ref_px, uint8_t *white_px, size_t bytes, int w, int h) {
    umber_studio st = umber_default_studio();
    st.shadow_alpha = 0.0f;
    umber_material_placement pl = umber_default_placement(0);
    umber_faults(g, UMBER_FAULT_UNDITHERED);

    /* Wide distant glow without quad-extent clipping. */
    umber_material gm = umber_default_material();
    gm.emission[0] = 1.0f;
    gm.emission[3] = 20.0f;
    gm.emission_glow = 8000000.0f;
    gm.studio_gain = 0.0f;
    const float xs[2] = {-9999990.0f, -10000080.0f};
    for (int k = 0; k < 2; k++) {
        umber_command gc = {
            .kind = UMBER_MATERIAL, .element = 10, .x = xs[k], .y = 16, .w = 32, .h = 48, .radii = {7, 15, 10, 3}};
        umber_frame gfr = {.commands = &gc,
                           .count = 1,
                           .clear = 0,
                           .materials = &gm,
                           .material_count = 1,
                           .placements = &pl,
                           .placement_count = 1,
                           .studio = &st};
        umber_target_capture(t);
        assert(umber_draw(g, t, &gfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        memset(ref_px, 0, bytes);
        umber_ref_material rm = to_ref_material(&gm, false);
        umber_ref_placement rp = to_ref_placement(&gc, &pl, w, h, false);
        assert(umber_ref_composite_rgba8(ref_px, w, h, ref_px, &rm, &((umber_ref_studio){0}), &rp, false) == 1);
        assert(max_rgba_diff(ref_px, gpu_px, bytes) <= 1);
        const uint8_t *edge = px(gpu_px, w, 42, 0);
        assert(abs((int)edge[0] - 99) <= 1 && edge[1] == 0 && edge[2] == 0 && abs((int)edge[3] - 99) <= 1);
    }

    /* Finite FLT_MAX dome peak and overflow-safe zero-absorption channels. */
    umber_material dm = umber_default_material();
    dm.transmission = 1.0f;
    dm.frost_space = UMBER_FROST_EXACT;
    dm.studio_gain = 0.0f;
    dm.bulge = FLT_MAX;
    dm.absorption[0] = 0.15f;
    umber_command small = {.kind = UMBER_MATERIAL, .element = 11, .x = 31.5f, .y = 39.5f, .w = 2, .h = 2};
    umber_frame dfr = {.commands = &small,
                       .count = 1,
                       .clear = UINT32_MAX,
                       .materials = &dm,
                       .material_count = 1,
                       .placements = &pl,
                       .placement_count = 1,
                       .studio = &st};
    umber_target_capture(t);
    assert(umber_draw(g, t, &dfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
    memcpy(ref_px, white_px, bytes);
    umber_ref_material drm = to_ref_material(&dm, false);
    umber_ref_placement drp = to_ref_placement(&small, &pl, w, h, false);
    assert(umber_ref_composite_rgba8(ref_px, w, h, white_px, &drm, &((umber_ref_studio){0}), &drp, false) == 1);
    assert(max_rgba_diff(ref_px, gpu_px, bytes) <= 1);
    const uint8_t *pk = px(gpu_px, w, 32, 40);
    assert(pk[0] == 0 && pk[1] == 255 && pk[2] == 255 && pk[3] == 255);

    dm.elevation = FLT_MAX;
    umber_target_capture(t);
    assert(umber_draw(g, t, &dfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
    pk = px(gpu_px, w, 32, 40);
    assert(pk[0] == 0 && pk[1] == 255 && pk[2] == 255 && pk[3] == 255);

    /* Unclamped finite Beer-Lambert thickness (bulge 1e35, absorption 1e-32). */
    umber_material bm = umber_default_material();
    bm.transmission = 1.0f;
    bm.frost_space = UMBER_FROST_LINEAR;
    bm.studio_gain = 0.0f;
    bm.bulge = 1e35f;
    bm.absorption[0] = 1e-32f;
    bm.absorption[1] = FLT_MAX;
    bm.absorption[2] = 0.05f;
    umber_command box = {.kind = UMBER_MATERIAL, .element = 12, .x = 16, .y = 16, .w = 32, .h = 48};
    umber_frame bfr = {.commands = &box,
                       .count = 1,
                       .clear = UINT32_MAX,
                       .materials = &bm,
                       .material_count = 1,
                       .placements = &pl,
                       .placement_count = 1,
                       .studio = &st};
    umber_target_capture(t);
    assert(umber_draw(g, t, &bfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
    memcpy(ref_px, white_px, bytes);
    umber_ref_material brm = to_ref_material(&bm, false);
    umber_ref_placement brp = to_ref_placement(&box, &pl, w, h, false);
    assert(umber_ref_composite_rgba8(ref_px, w, h, white_px, &brm, &((umber_ref_studio){0}), &brp, false) == 1);
    assert(max_rgba_diff(ref_px, gpu_px, bytes) <= 1);
    const uint8_t *in = px(gpu_px, w, 29, 16);
    assert(in[0] == 0 && in[1] == 0 && in[2] == 0 && in[3] == 255);
}

static void test_material_surface_edge_regressions(void) {
    enum { W = 96, H = 96 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *gpu_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    uint8_t *white_px = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(gpu_px && ref_px && white_px && rec);
    memset(white_px, 255, bytes);
    const char *prof = test_profile == NOTE_10 ? "note10" : "vk13";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    for (int hide_dual = 0; hide_dual < 2; hide_dual++) {
        test_hide_dual_src_blend = hide_dual != 0;
        char why[256] = "";
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_KINDS);
        assert_zero_width_fallback_span(g, t, rec, gpu_px, bytes, W);
        assert_extreme_glow_and_absorption(g, t, rec, gpu_px, ref_px, white_px, bytes, W, H);
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
    test_hide_dual_src_blend = false;
    free(gpu_px);
    free(ref_px);
    free(white_px);
    free(rec);
    printf("mat_surface_edges[%s] OK\n", prof);
}

enum { SHADOW_W = 64, SHADOW_H = 64, SHADOW_BYTES = SHADOW_W * SHADOW_H * 4 };

static void read_shadow_frame(umber *g, umber_target *t, const umber_frame *fr, umber_record *rec, uint8_t *gpu) {
    umber_target_capture(t);
    assert(umber_draw(g, t, fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu, SHADOW_BYTES));
}

static void ref_shadow_layer(uint8_t *dst, const uint8_t *take, const umber_frame *fr, size_t k, bool fallback,
                             bool turned) {
    const umber_command *c = &fr->commands[k];
    const umber_material_placement *p = &fr->placements[c->ref];
    umber_ref_material m = to_ref_material(&fr->materials[p->material], false);
    umber_ref_studio studio = to_ref_studio(fr->studio);
    umber_ref_placement rp = to_ref_placement(c, p, SHADOW_W, SHADOW_H, fallback);
    if (turned) {
        rp.turned = true;
        rp.turn_angle = fr->commands[k - 1].p[0];
        rp.turn_pivot[0] = c->x + 0.5f * c->w;
        rp.turn_pivot[1] = c->y + 0.5f * c->h;
    }
    assert(umber_ref_composite_rgba8(dst, SHADOW_W, SHADOW_H, take, &m, &studio, &rp, false) == 1);
}

static void assert_shadow_parity(umber *g, umber_target *t, umber_record *rec) {
    umber_studio st = umber_default_studio();
    st.shadow_dir[0] = 1.5f;
    st.shadow_dir[1] = 0.625f;
    st.shadow_blur_scale = 0.75f;
    st.shadow_alpha = 0.75f;
    umber_material mats[2] = {umber_default_material(), umber_default_material()};
    mats[0].studio_gain = 0.0f;
    mats[0].elevation = 8.0f;
    mats[0].refraction = 12.0f;
    mats[0].bulge = 0.4f;
    mats[0].rim_band = 7.0f;
    mats[0].edge_gain = 4.0f;
    mats[1] = mats[0];
    mats[1].transmission = 1.0f;
    mats[1].elevation = 0.0f;
    umber_material_placement pls[2] = {umber_default_placement(0), umber_default_placement(1)};
    pls[0].backdrop = 2;
    pls[1].backdrop = 3;
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .w = SHADOW_W, .h = SHADOW_H, .colour = UINT32_MAX},
        {.kind = UMBER_TURN, .x = 12, .y = 13, .w = 24, .h = 32, .ref = 1},
        {.kind = UMBER_MATERIAL, .x = 12, .y = 13, .w = 24, .h = 32, .radii = {5.5f, 5.5f, 5.5f, 5.5f}},
        {.kind = UMBER_MATERIAL, .x = 33, .y = 17, .w = 25, .h = 31, .radii = {4, 4, 4, 4}, .ref = 1},
    };
    umber_frame fr = {.commands = cmds,
                      .count = 3,
                      .materials = mats,
                      .material_count = 2,
                      .placements = pls,
                      .placement_count = 2,
                      .studio = &st};
    uint8_t white[SHADOW_BYTES], gpu[SHADOW_BYTES], ref[SHADOW_BYTES], first[SHADOW_BYTES], wrong[SHADOW_BYTES];
    memset(white, 255, sizeof white);
    for (int glass = 0; glass <= 1; glass++) {
        mats[0].transmission = (float)glass;
        for (int shape = 0; shape < 4; shape++) {
            cmds[1].p[0] = shape == 3 ? 90.0f : 0.0f;
            cmds[1].ref = shape == 3 ? 1u : 0u;
            cmds[2].radii[1] = shape == 1 ? 10.0f : 5.5f;
            pls[0].fold = 28.0f;
            pls[0].span = 9.0f;
            pls[0].waist = shape == 2 ? 7.0f : 0.0f;
            pls[0].opacity = shape == 2 ? 0.625f : 1.0f;
            read_shadow_frame(g, t, &fr, rec, gpu);
            memcpy(ref, white, sizeof ref);
            ref_shadow_layer(ref, white, &fr, 2, false, shape == 3);
            int diff = max_rgba_diff(ref, gpu, sizeof ref);
            if (diff > 1) {
                fprintf(stderr, "Shadow parity glass=%d shape=%d diff=%d\n", glass, shape, diff);
            }
            assert(diff <= 1);
            assert(rec->kind_instances[UMBER_STAT_SHADOW] == (shape == 0 ? 1u : 0u));
            assert(rec->kind_instances[UMBER_STAT_MATERIAL] == (shape == 0 ? 1u : 2u));
            if (glass && shape == 0) {
                memcpy(first, ref, sizeof first);
                umber_material saved = mats[0];
                mats[0].transmission = 0.0f;
                mats[0].base_colour[3] = 0.0f;
                memcpy(wrong, white, sizeof wrong);
                ref_shadow_layer(wrong, NULL, &fr, 2, false, false);
                mats[0] = saved;
                memcpy(ref, white, sizeof ref);
                ref_shadow_layer(ref, wrong, &fr, 2, false, false);
                assert(max_rgba_diff(first, ref, sizeof ref) > 8);
                memcpy(ref, first, sizeof ref);
                fr.count = 4;
                read_shadow_frame(g, t, &fr, rec, gpu);
                assert(rec->lenses == 2);
                ref_shadow_layer(ref, first, &fr, 3, false, false);
                assert(max_rgba_diff(gpu, ref, sizeof ref) <= 1);
                ref_shadow_layer(first, white, &fr, 3, false, false);
                assert(max_rgba_diff(ref, first, sizeof ref) > 8);
                fr.count = 3;
            }
        }
    }
}

static void assert_shadow_edges(umber *g, umber_target *t, umber_record *rec) {
    umber_material m = umber_default_material();
    m.studio_gain = 0.0f;
    m.elevation = 8.0f;
    umber_material_placement pl = umber_default_placement(0);
    umber_studio st = umber_default_studio();
    st.shadow_dir[0] = -2.0f;
    st.shadow_dir[1] = 0.0f;
    st.shadow_alpha = 0.5f;
    const int32_t clip[] = {0, 0, SHADOW_W, SHADOW_H};
    umber_command cmds[] = {
        {.kind = UMBER_MATERIAL, .clip = 1, .x = 66, .y = 16, .w = 24, .h = 32, .radii = {3, 3, 3, 3}},
        {.kind = UMBER_FILL, .x = 12, .y = 12, .w = 25, .h = 26, .colour = UINT32_MAX},
    };
    umber_frame fr = {.commands = cmds,
                      .count = 1,
                      .clear = UINT32_MAX,
                      .materials = &m,
                      .material_count = 1,
                      .placements = &pl,
                      .placement_count = 1,
                      .studio = &st};
    fr.clips = clip;
    fr.clip_count = 1;
    uint8_t gpu[SHADOW_BYTES], ref[SHADOW_BYTES];
    read_shadow_frame(g, t, &fr, rec, gpu);
    memset(ref, 255, sizeof ref);
    ref_shadow_layer(ref, NULL, &fr, 0, false, false);
    assert(max_rgba_diff(gpu, ref, sizeof ref) <= 1);
    assert(rec->kind_instances[UMBER_STAT_SHADOW] == 1 && rec->material_bytes == 0);
    assert(px(gpu, SHADOW_W, 58, 32)[0] < 160);

    cmds[0].x = 12;
    m.transmission = 1.0f;
    umber_glass_mode(g, UMBER_GLASS_FALLBACK);
    read_shadow_frame(g, t, &fr, rec, gpu);
    memset(ref, 255, sizeof ref);
    ref_shadow_layer(ref, NULL, &fr, 0, true, false);
    assert(max_rgba_diff(gpu, ref, sizeof ref) <= 1);
    pl.fallbacks = 1;
    fr.count = 2;
    read_shadow_frame(g, t, &fr, rec, gpu);
    assert(rec->kind_instances[UMBER_STAT_SHADOW] == 0 && rec->kind_instances[UMBER_STAT_MATERIAL] == 0);
    for (size_t j = 0; j < sizeof gpu; j++) {
        assert(gpu[j] == 255);
    }

    m.transmission = 0.0f;
    m.elevation = FLT_MAX;
    pl.fallbacks = 0;
    fr.count = 1;
    cmds[0].radii[1] = 6.0f;
    for (int mode = 0; mode < 4; mode++) {
        st.shadow_dir[0] = mode == 3 ? 2.0f : 0.45f;
        st.shadow_dir[1] = 0.55f;
        st.shadow_blur_scale = mode == 2 ? 2.0f : 0.8f;
        pl.fold = 30.0f;
        pl.span = 9.0f;
        pl.waist = mode == 1 ? 6.0f : 0.0f;
        read_shadow_frame(g, t, &fr, rec, gpu);
        memset(ref, 255, sizeof ref);
        ref_shadow_layer(ref, NULL, &fr, 0, false, false);
        assert(max_rgba_diff(gpu, ref, sizeof ref) <= 1);
        assert(rec->kind_instances[UMBER_STAT_MATERIAL] == (mode == 3 ? 1u : 2u));
    }
}

static void assert_shadow_over_fill(umber *g, umber_target *t, umber_record *rec) {
    umber_studio st = umber_default_studio();
    st.shadow_dir[0] = 1.5f;
    st.shadow_dir[1] = 0.0f;
    st.shadow_alpha = 0.5f;
    st.shadow_blur_scale = 0.75f;
    umber_material m = umber_default_material();
    m.studio_gain = 0.0f;
    m.elevation = 12.0f;
    umber_material_placement p = umber_default_placement(0);
    const umber_command cmds[] = {
        {.kind = UMBER_FILL, .x = 4, .y = 4, .w = 56, .h = 56, .colour = RGBA(80, 160, 240, 255)},
        {.kind = UMBER_MATERIAL, .x = 12, .y = 14, .w = 24, .h = 32, .radii = {2, 6, 8, 3}},
        {.kind = UMBER_FILL, .x = 48, .y = 15, .w = 6, .h = 36, .colour = UINT32_MAX},
    };
    umber_frame fr = {.commands = cmds,
                      .count = 1,
                      .clear = UINT32_MAX,
                      .materials = &m,
                      .material_count = 1,
                      .placements = &p,
                      .placement_count = 1,
                      .studio = &st};
    uint8_t gpu[SHADOW_BYTES], ref[SHADOW_BYTES];
    read_shadow_frame(g, t, &fr, rec, ref);
    fr.count = 3;
    ref_shadow_layer(ref, NULL, &fr, 1, false, false);
    for (int y = 15; y < 51; y++) {
        memset(&ref[(y * SHADOW_W + 48) * 4], 255, 6 * 4);
    }
    read_shadow_frame(g, t, &fr, rec, gpu);
    assert(max_rgba_diff(gpu, ref, sizeof ref) <= 1);
    const uint8_t *shadow = px(gpu, SHADOW_W, 42, 30);
    assert(shadow[0] > 30 && shadow[0] < 60 && shadow[3] == 255);
}

static void test_material_elevation_shadows(void) {
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    char why[256] = "";
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, SHADOW_W, SHADOW_H, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g && t && rec);
    umber_recording(g, UMBER_RECORD_KINDS | UMBER_RECORD_LENSES);
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    assert_shadow_parity(g, t, rec);
    assert_shadow_edges(g, t, rec);
    assert_shadow_over_fill(g, t, rec);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static int test_turned_optics(void) {
    char why[256] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b);
    fprintf(stderr, "turned optics: %s\n", umber_vulkan_describe(b));
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, SHADOW_W, SHADOW_H, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g && t && rec);
    umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_ELEMENTS);
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_material m = umber_default_material();
    m.transmission = 1.0f;
    m.frost_space = UMBER_FROST_EXACT;
    m.refraction = -8.0f;
    m.rim_band = 8.0f;
    umber_material_placement pl = umber_default_placement(0);
    pl.backdrop = 1;
    umber_lens lens = {.backdrop = 1, .opacity = 1.0f, .reach = 8.0f, .band = 8.0f};
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .y = 55, .w = 64, .h = 9, .colour = RGBA(240, 20, 10, 255)},
        {.kind = UMBER_TURN, .x = 30, .y = 30, .ref = 1, .p = {90.0f}},
        {.kind = UMBER_MATERIAL, .element = 17, .x = 34, .y = 30, .w = 20, .h = 10, .radii = {1, 2, 3, 0}},
    };
    const int32_t clip[] = {19, 34, 36, 20};
    cmds[2].clip = 1;
    umber_frame fr = {.commands = cmds,
                      .count = 3,
                      .clear = RGBA(8, 12, 16, 255),
                      .clips = clip,
                      .clip_count = 1,
                      .materials = &m,
                      .material_count = 1,
                      .placements = &pl,
                      .placement_count = 1,
                      .lenses = &lens,
                      .lens_count = 1};
    uint8_t gpu[SHADOW_BYTES];
    int failures = 0;
    for (int mode = 0; mode < 2; mode++) {
        cmds[2].kind = mode == 0 ? UMBER_MATERIAL : UMBER_LENS;
        read_shadow_frame(g, t, &fr, rec, gpu);
        int red = px(gpu, SHADOW_W, 25, 53)[0];
        int outside = px(gpu, SHADOW_W, 25, 54)[0];
        const umber_lens_row *row = &rec->lens_rows[0];
        fprintf(stderr, "kind=%u turned red=%d outside=%d takes=%u region=%d,%d,%d,%d\n", cmds[2].kind, red, outside,
                rec->lenses, row->region[0], row->region[1], row->region[2], row->region[3]);
        failures += red < 230 || outside != 8 || rec->lenses != 1 || row->region[1] + row->region[3] < 62;
    }
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    fprintf(stderr, "validation errors=%u warnings=%u\n", errors, warnings);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    return failures + (errors != 0 || warnings != 0);
}

static void test_turned_glass_reference(void) {
    char why[256] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 1, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, SHADOW_W, SHADOW_H, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g && t && rec);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_LENSES);
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_material m = umber_default_material();
    m.studio_gain = 0.0f;
    m.transmission = 1.0f;
    m.frost_space = UMBER_FROST_EXACT;
    m.refraction = -8.0f;
    m.rim_band = 5.0f;
    m.bulge = 0.14f;
    umber_material_placement pl = umber_default_placement(0);
    pl.backdrop = 2;
    pl.opacity = 0.625f;
    const umber_command cmds[] = {
        {.kind = UMBER_FILL, .y = 55, .w = 64, .h = 9, .colour = RGBA(240, 20, 10, 255)},
        {.kind = UMBER_PUNCH, .x = 24, .y = 51, .w = 3, .h = 3, .colour = UINT32_MAX},
        {.kind = UMBER_TURN, .x = 30, .y = 30, .ref = 1, .p = {90.0f}},
        {.kind = UMBER_MATERIAL, .element = 17, .x = 34, .y = 30, .w = 20, .h = 10, .radii = {1, 2, 3, 0}},
    };
    umber_frame fr = {.commands = cmds,
                      .count = 2,
                      .clear = RGBA(8, 12, 16, 255),
                      .materials = &m,
                      .material_count = 1,
                      .placements = &pl,
                      .placement_count = 1};
    uint8_t take[SHADOW_BYTES], expected[SHADOW_BYTES], gpu[SHADOW_BYTES];
    read_shadow_frame(g, t, &fr, rec, take);
    fr.count = 4;
    for (int folded = 0; folded < 2; folded++) {
        pl.fold = 35.0f;
        pl.span = 4.0f;
        pl.waist = folded ? 1.0f : 0.0f;
        umber_ref_material rm = to_ref_material(&m, false);
        umber_ref_studio rs = to_ref_studio(NULL);
        umber_ref_placement rp = to_ref_placement(&cmds[3], &pl, SHADOW_W, SHADOW_H, false);
        rp.turned = true;
        rp.turn_angle = 90.0f;
        rp.turn_pivot[0] = rp.turn_pivot[1] = 30.0f;
        memcpy(expected, take, sizeof expected);
        assert(umber_ref_composite_rgba8(expected, SHADOW_W, SHADOW_H, take, &rm, &rs, &rp, false));
        assert(umber_prepare(g, &fr));
        read_shadow_frame(g, t, &fr, rec, gpu);
        int delta = max_rgba_diff(gpu, expected, sizeof gpu);
        fprintf(stderr, "turned glass reference folded=%d max_delta=%d\n", folded, delta);
        assert(delta <= 1);
        const float *box = NULL;
        for (uint32_t i = 0; i < rec->element_count; i++) {
            if (rec->elements[i].element == 17) {
                box = rec->elements[i].box;
            }
        }
        assert(box != NULL);
        assert(fabsf(box[0] - 20.0f) < 0.01f && fabsf(box[1] - 34.0f) < 0.01f);
        assert(fabsf(box[2] - 10.0f) < 0.01f && fabsf(box[3] - 20.0f) < 0.01f);
    }
    m.frost = 7.0f;
    assert(umber_prepare(g, &fr));
    read_shadow_frame(g, t, &fr, rec, gpu);
    assert(rec->lenses == 1);
    const int32_t *region = rec->lens_rows[0].region;
    for (int i = 0; i < 4; i++) {
        assert(region[i] % 2 == 0);
    }
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_material_prepared_and_early_out_parity(void) {
    enum { W = 112, H = 96 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *bg_px = malloc(bytes);
    uint8_t *gpu_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(bg_px && gpu_px && ref_px && rec);
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1,
                                 .cpu = test_profile == NATIVE,
                                 .cpu_lenses = true,
                                 .get_instance_proc_addr = test_vk_proc,
                                 .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_faults(g, UMBER_FAULT_UNDITHERED);

    umber_command bg_cmds[2] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(24, 34, 52, 255)},
        {.kind = UMBER_FILL, .element = 2, .x = 40, .y = 0, .w = 40, .h = H, .colour = RGBA(190, 95, 55, 255)},
    };
    umber_frame bg_fr = {.commands = bg_cmds, .count = 2};
    umber_target_capture(t);
    assert(umber_draw(g, t, &bg_fr, rec) && umber_finish(g, rec) && umber_target_read(t, bg_px, bytes));

    /* Studio spans half-angles <= pi/4, == pi/4, > pi/4, and > 0.49*pi clamp with non-unit dir. */
    umber_studio st = {0};
    st.light_count = 3;
    st.lights[0] = (umber_material_light){
        .dir = {-0.4f, -0.3f, 1.8f}, .half_angle_x = 0.22f, .half_angle_y = 1.28f, .radiance = {1.1f, 0.95f, 0.85f}};
    st.lights[1] = (umber_material_light){
        .dir = {0.5f, 0.35f, 0.7f}, .half_angle_x = 1.45f, .half_angle_y = 0.18f, .radiance = {0.6f, 0.8f, 1.15f}};
    st.lights[2] = (umber_material_light){
        .dir = {0.0f, 0.2f, 0.95f}, .half_angle_x = 2.2f, .half_angle_y = 0.785398f, .radiance = {0.4f, 0.5f, 0.45f}};
    st.ambient_zenith[0] = 0.20f;
    st.ambient_zenith[1] = 0.24f;
    st.ambient_zenith[2] = 0.32f;
    st.ambient_horizon[0] = 0.14f;
    st.ambient_horizon[1] = 0.16f;
    st.ambient_horizon[2] = 0.20f;
    st.ambient_nadir[0] = 0.08f;
    st.ambient_nadir[1] = 0.10f;
    st.ambient_nadir[2] = 0.14f;
    st.shadow_dir[0] = 0.45f;
    st.shadow_dir[1] = 0.65f;
    st.shadow_blur_scale = 0.5f;
    st.shadow_alpha = 0.45f;
    umber_ref_studio rs = to_ref_studio(&st);

    /* A1. Turned rounded folded opaque with high IOR/emission, elevation shadow, and rim light. */
    umber_material om = umber_default_material();
    om.base_colour[0] = 0.30f;
    om.base_colour[1] = 0.52f;
    om.base_colour[2] = 0.74f;
    om.base_colour[3] = 0.92f;
    om.metallic = 0.35f;
    om.roughness = 0.28f;
    om.ior = 3.2f;
    om.rim_band = 6.0f;
    om.rim_curve = 0.5f;
    om.bulge = 0.25f;
    om.emission[0] = 0.95f;
    om.emission[1] = 0.42f;
    om.emission[2] = 0.18f;
    om.emission[3] = 1.6f;
    om.elevation = 6.0f;
    om.rim_light_width = 2.5f;
    om.rim_light_colour[0] = 1.0f;
    om.rim_light_colour[1] = 0.95f;
    om.rim_light_colour[2] = 0.85f;
    om.rim_light_colour[3] = 0.7f;
    om.rim_light_colour2[0] = 0.6f;
    om.rim_light_colour2[1] = 0.8f;
    om.rim_light_colour2[2] = 1.0f;
    om.rim_light_colour2[3] = 0.5f;
    umber_material_placement opl = umber_default_placement(0);
    opl.fold = 48.0f;
    opl.waist = 7.0f;
    opl.span = 14.0f;
    umber_command ocmds[4] = {
        bg_cmds[0],
        bg_cmds[1],
        {.kind = UMBER_TURN, .element = 3, .x = 56, .y = 48, .p = {23.0f}, .ref = 1},
        {.kind = UMBER_MATERIAL, .element = 4, .x = 28, .y = 24, .w = 56, .h = 48, .radii = {10, 4, 12, 6}, .ref = 0},
    };
    umber_frame ofr = {.commands = ocmds,
                       .count = 4,
                       .materials = &om,
                       .material_count = 1,
                       .placements = &opl,
                       .placement_count = 1,
                       .studio = &st};
    umber_target_capture(t);
    assert(umber_draw(g, t, &ofr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
    umber_ref_material orm = to_ref_material(&om, false);
    umber_ref_placement orp = to_ref_placement(&ocmds[3], &opl, W, H, false);
    orp.turned = true;
    orp.turn_angle = 23.0f;
    orp.turn_pivot[0] = 56.0f;
    orp.turn_pivot[1] = 48.0f;
    memcpy(ref_px, bg_px, bytes);
    assert(umber_ref_composite_rgba8(ref_px, W, H, bg_px, &orm, &rs, &orp, false) == 1);
    assert(max_rgba_diff(ref_px, gpu_px, bytes) <= 2);
    /* Verify zero-coverage exterior still carries elevation shadow. */
    int ext_shadow = 0;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            umber_ref_height_sample hs = umber_ref_eval_height(&orm, &orp, (float)x + 0.5f, (float)y + 0.5f);
            if (hs.coverage <= 0.0f) {
                const uint8_t *gp = px(gpu_px, W, x, y);
                const uint8_t *bp = px(bg_px, W, x, y);
                int d = abs((int)gp[0] - (int)bp[0]) + abs((int)gp[1] - (int)bp[1]) + abs((int)gp[2] - (int)bp[2]);
                if (d > ext_shadow) {
                    ext_shadow = d;
                }
            }
        }
    }
    assert(ext_shadow >= 40);

    /* A2. Turned rounded folded opaque with outer emission glow over black preserves exterior glow. */
    umber_material glow_m = om;
    glow_m.elevation = 0.0f;
    glow_m.rim_light_width = 0.0f;
    glow_m.emission_glow = 7.0f;
    umber_command glow_cmds[2] = {ocmds[2], ocmds[3]};
    umber_frame glow_fr = {.commands = glow_cmds,
                           .count = 2,
                           .clear = RGBA(0, 0, 0, 255),
                           .materials = &glow_m,
                           .material_count = 1,
                           .placements = &opl,
                           .placement_count = 1,
                           .studio = &st};
    umber_target_capture(t);
    assert(umber_draw(g, t, &glow_fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
    memset(ref_px, 0, bytes);
    for (size_t k = 0; k < (size_t)W * H; k++) {
        ref_px[4 * k + 3] = 255;
    }
    umber_ref_material grm_glow = to_ref_material(&glow_m, false);
    assert(umber_ref_composite_rgba8(ref_px, W, H, NULL, &grm_glow, &rs, &orp, false) == 1);
    assert(max_rgba_diff(ref_px, gpu_px, bytes) <= 1);
    int ext_glow = 0;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            umber_ref_height_sample hs = umber_ref_eval_height(&grm_glow, &orp, (float)x + 0.5f, (float)y + 0.5f);
            if (hs.coverage <= 0.0f) {
                const uint8_t *gp = px(gpu_px, W, x, y);
                if ((int)gp[0] > ext_glow) {
                    ext_glow = (int)gp[0];
                }
            }
        }
    }
    assert(ext_glow >= 60);

    /* B. Turned rounded transmissive glass (LINEAR & EXACT) with rim, bulge, tint, absorption, and studio. */
    for (int sp = 0; sp < 2; sp++) {
        umber_material gm = umber_default_material();
        gm.base_colour[0] = 0.25f;
        gm.base_colour[1] = 0.65f;
        gm.base_colour[2] = 0.85f;
        gm.base_colour[3] = 0.7f;
        gm.transmission = 0.8f;
        gm.frost = sp == 0 ? 3.0f : 0.0f;
        gm.frost_space = sp == 0 ? UMBER_FROST_LINEAR : UMBER_FROST_EXACT;
        gm.refraction = -6.0f;
        gm.ior = 1.65f;
        gm.rim_band = 5.0f;
        gm.rim_curve = 0.4f;
        gm.bulge = 0.2f;
        gm.absorption[0] = 0.04f;
        gm.absorption[1] = 0.01f;
        gm.absorption[2] = 0.02f;
        gm.tint[0] = 0.85f;
        gm.tint[1] = 0.92f;
        gm.tint[2] = 1.0f;
        gm.tint[3] = 0.3f;
        gm.elevation = 3.0f;
        umber_material_placement gpl = umber_default_placement(0);
        gpl.backdrop = 2;
        umber_command gcmds[4] = {
            bg_cmds[0],
            bg_cmds[1],
            {.kind = UMBER_TURN, .element = 5, .x = 56, .y = 48, .p = {-17.0f}, .ref = 1},
            {.kind = UMBER_MATERIAL,
             .element = 6,
             .x = 24,
             .y = 20,
             .w = 64,
             .h = 56,
             .radii = {12, 3, 9, 5},
             .ref = 0},
        };
        umber_frame gfr = {.commands = gcmds,
                           .count = 4,
                           .materials = &gm,
                           .material_count = 1,
                           .placements = &gpl,
                           .placement_count = 1,
                           .studio = &st};
        umber_target_capture(t);
        assert(umber_draw(g, t, &gfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        umber_ref_material grm = to_ref_material(&gm, false);
        umber_ref_placement grp = to_ref_placement(&gcmds[3], &gpl, W, H, false);
        grp.turned = true;
        grp.turn_angle = -17.0f;
        grp.turn_pivot[0] = 56.0f;
        grp.turn_pivot[1] = 48.0f;
        memcpy(ref_px, bg_px, bytes);
        assert(umber_ref_composite_rgba8(ref_px, W, H, bg_px, &grm, &rs, &grp, false) == 1);
        assert(max_rgba_diff(ref_px, gpu_px, bytes) <= 1);
    }

    /* C. Conditional sRGB vs linear packing: unshaded opaque, unshaded fallback, and absorbed fallback. */
    for (int mode = 0; mode < 3; mode++) {
        umber_material cm = umber_default_material();
        cm.studio_gain = 0.0f;
        cm.base_colour[0] = 0.35f;
        cm.base_colour[1] = 0.55f;
        cm.base_colour[2] = 0.75f;
        cm.base_colour[3] = 0.85f;
        cm.fallback_colour[0] = 0.72f;
        cm.fallback_colour[1] = 0.38f;
        cm.fallback_colour[2] = 0.24f;
        cm.transmission = mode == 0 ? 0.0f : (mode == 1 ? 1.0f : 0.75f);
        if (mode == 2) {
            cm.absorption[0] = 0.08f;
            cm.absorption[1] = 0.03f;
            cm.absorption[2] = 0.01f;
            cm.elevation = 4.0f;
            cm.bulge = 0.25f;
            cm.rim_band = 5.0f;
        }
        umber_glass_mode(g, mode == 0 ? UMBER_GLASS_FULL : UMBER_GLASS_FALLBACK);
        umber_material_placement cpl = umber_default_placement(0);
        umber_command ccmds[3] = {
            bg_cmds[0],
            bg_cmds[1],
            {.kind = UMBER_MATERIAL,
             .element = 7,
             .x = 24,
             .y = 20,
             .w = 64,
             .h = 56,
             .radii = {10, 6, 8, 4},
             .ref = 0},
        };
        umber_frame cfr = {.commands = ccmds,
                           .count = 3,
                           .materials = &cm,
                           .material_count = 1,
                           .placements = &cpl,
                           .placement_count = 1,
                           .studio = &st};
        umber_target_capture(t);
        assert(umber_draw(g, t, &cfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        umber_ref_material crm = to_ref_material(&cm, false);
        umber_ref_placement crp = to_ref_placement(&ccmds[2], &cpl, W, H, mode != 0);
        memcpy(ref_px, bg_px, bytes);
        assert(umber_ref_composite_rgba8(ref_px, W, H, bg_px, &crm, &rs, &crp, false) == 1);
        assert(max_rgba_diff(ref_px, gpu_px, bytes) <= 1);
    }

    umber_glass_mode(g, UMBER_GLASS_FULL);
    umber_faults(g, 0);
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    free(ref_px);
    free(gpu_px);
    free(bg_px);
}

static void test_p2c_atlas_clip_bg_and_selective_uploads(const char *font_path) {
    char why[512] = "";

    /* 1. Multi-rect sparse atlas upload on Vulkan: two distant 16x16 rects (512 B vs >4 MiB bbox) + exact pixels. */
    {
        enum { W = 64, H = 32, SIDE = UMBER_ATLAS_SIDE };
        umber_vulkan_options opts = {.frames_in_flight = 2, .cpu = test_profile == NATIVE, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        umber_record *rec = calloc(1, sizeof *rec);
        uint8_t *atlas = calloc(SIDE, SIDE);
        assert(t != NULL && rec != NULL && atlas != NULL);

        const int gx0 = 4, gy0 = 4, gx1 = SIDE - 20, gy1 = SIDE - 20;
        for (int r = 1; r < 15; r++) {
            for (int c = 1; c < 15; c++) {
                atlas[(size_t)(gy0 + r) * SIDE + (size_t)(gx0 + c)] = 255;
                atlas[(size_t)(gy1 + r) * SIDE + (size_t)(gx1 + c)] = 255;
            }
        }
        umber_instance inst[2] = {
            {
                .quad = {4, 4, 20, 20},
                .box = {4, 4, 16, 16},
                .clip = {0, 0, W, H},
                .c0 = {1, 0, 0, 1},
                .p1 = {(float)gx0 / SIDE, (float)gy0 / SIDE, (float)(gx0 + 16) / SIDE, (float)(gy0 + 16) / SIDE},
                .meta = {UMBER_I_GLYPH, UMBER_ATLAS, 1, 0},
            },
            {
                .quad = {36, 4, 52, 20},
                .box = {36, 4, 16, 16},
                .clip = {0, 0, W, H},
                .c0 = {0, 1, 0, 1},
                .p1 = {(float)gx1 / SIDE, (float)gy1 / SIDE, (float)(gx1 + 16) / SIDE, (float)(gy1 + 16) / SIDE},
                .meta = {UMBER_I_GLYPH, UMBER_ATLAS, 2, 0},
            },
        };
        umber_op op = {.kind = UMBER_OP_DRAW, .pipe = UMBER_PIPE_TEXTURED, .first = 0, .count = 2};
        umber_plan plan = {
            .frame = 1,
            .no_lenses = b->no_lenses,
            .split_pipelines = b->split_pipelines,
            .instances = inst,
            .instance_count = 2,
            .ops = &op,
            .op_count = 1,
            .atlas = atlas,
            .atlas_dirty = {gx0, gy0, gx1 + 16 - gx0, gy1 + 16 - gy0},
            .atlas_dirty_rects = {{gx0, gy0, 16, 16}, {gx1, gy1, 16, 16}},
            .atlas_dirty_count = 2,
        };
        umber_target_capture(t);
        assert(b->ops->frame(b, t, &plan, rec) == UMBER_FRAME_DRAWN && b->ops->finish(b, rec));
        uint64_t bbox_bytes = (uint64_t)plan.atlas_dirty[2] * (uint64_t)plan.atlas_dirty[3];
        assert(rec->glyph_bytes == 512u && bbox_bytes > 4000000u);
        uint8_t rgba[W * H * 4];
        assert(umber_target_read(t, rgba, sizeof rgba));
        assert(memcmp(px(rgba, W, 12, 12), (uint8_t[]){255, 0, 0, 255}, 4) == 0);
        assert(memcmp(px(rgba, W, 44, 12), (uint8_t[]){0, 255, 0, 255}, 4) == 0);
        assert(memcmp(px(rgba, W, 28, 12), (uint8_t[]){0, 0, 0, 0}, 4) == 0);
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        if (test_profile == NATIVE) {
            printf("witness vk_sparse_atlas: multi_bytes=%llu bbox_bytes=%llu\n", (unsigned long long)rec->glyph_bytes,
                   (unsigned long long)bbox_bytes);
        }
        free(atlas);
        free(rec);
        umber_target_close(t);
        umber_backend_close(b);
    }

    /* 2. Clipped-offscreen text on Vulkan: 0 atlas misses for offscreen text + bit-exact straddling clip parity. */
    {
        enum { W = 128, H = 64 };
        umber_vulkan_options opts = {.frames_in_flight = 2, .cpu = test_profile == NATIVE, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber_face face = {.path = font_path, .family = 0, .weight = 400};
        umber *g = umber_open(b, &face, 1, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        umber_record *rec = calloc(1, sizeof *rec);
        assert(g != NULL && t != NULL && rec != NULL);

        int32_t clip[4] = {18, 10, 44, 28};
        const char *offscreen = "QXZJVK789";
        const char *visible = "AbCdEfGh";
        umber_command off_cmd = {.kind = UMBER_TEXT,
                                 .x = 200,
                                 .y = 10,
                                 .w = 20,
                                 .h = 28,
                                 .clip = 1,
                                 .colour = RGBA(255, 255, 255, 255),
                                 .text = offscreen,
                                 .length = (uint32_t)strlen(offscreen),
                                 .p = {18.0f, 400.0f}};
        umber_frame off_fr = {
            .commands = &off_cmd, .count = 1, .clips = clip, .clip_count = 1, .clear = RGBA(8, 12, 16, 255)};
        assert(umber_draw(g, t, &off_fr, rec) && umber_finish(g, rec));
        assert(rec->atlas_misses == 0 && rec->glyph_bytes == 0 && rec->glyphs_drawn == 0 && rec->texts_past_box == 1);

        umber_command vis_cmds[2] = {
            {.kind = UMBER_TEXT,
             .x = 8,
             .y = 10,
             .w = 110,
             .h = 28,
             .clip = 1,
             .colour = RGBA(240, 220, 180, 255),
             .text = visible,
             .length = (uint32_t)strlen(visible),
             .p = {19.5f, 400.0f}},
            off_cmd,
        };
        umber_frame clip_fr = {
            .commands = vis_cmds, .count = 2, .clips = clip, .clip_count = 1, .clear = RGBA(8, 12, 16, 255)};
        uint8_t clip_px[W * H * 4], full_px[W * H * 4];
        umber_target_capture(t);
        assert(umber_draw(g, t, &clip_fr, rec) && umber_finish(g, rec) &&
               umber_target_read(t, clip_px, sizeof clip_px));
        assert(rec->glyphs_drawn > 0 && rec->atlas_misses < strlen(visible));

        vis_cmds[0].clip = 0;
        umber_frame full_fr = {.commands = &vis_cmds[0], .count = 1, .clear = RGBA(8, 12, 16, 255)};
        umber_target_capture(t);
        assert(umber_draw(g, t, &full_fr, rec) && umber_finish(g, rec) &&
               umber_target_read(t, full_px, sizeof full_px));
        const uint8_t clr[4] = {8, 12, 16, 255};
        for (int y = 0; y < H; y++) {
            for (int x = 0; x < W; x++) {
                bool inside = x >= clip[0] && x < clip[0] + clip[2] && y >= clip[1] && y < clip[1] + clip[3];
                assert(memcmp(px(clip_px, W, x, y), inside ? px(full_px, W, x, y) : clr, 4) == 0);
            }
        }
        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        free(rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 3. Referenced-texture set on background upload selection + front waits_for_back correctness. */
    {
        enum { W = 64, H = 64, TOTAL_IMGS = 256, IMG_SIDE = 4, IMG_BYTES = IMG_SIDE * IMG_SIDE * 4 };
        umber_vulkan_options opts = {.frames_in_flight = 2, .cpu = test_profile == NATIVE, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *front = umber_offscreen_target(b, W, H, why, sizeof why);
        umber_target *bg = umber_background_target(b, W, H, why, sizeof why);
        umber_record *rec = calloc(1, sizeof *rec);
        assert(g != NULL && front != NULL && bg != NULL && rec != NULL);

        uint8_t img_px[IMG_BYTES];
        for (uint32_t slot = 1; slot <= TOTAL_IMGS; slot++) {
            for (int k = 0; k < IMG_SIDE * IMG_SIDE; k++) {
                img_px[4 * k + 0] = (uint8_t)(slot & 255u);
                img_px[4 * k + 1] = (uint8_t)((slot * 3u) & 255u);
                img_px[4 * k + 2] = (uint8_t)(255u - (slot & 255u));
                img_px[4 * k + 3] = 255u;
            }
            assert(umber_image(g, slot, IMG_SIDE, IMG_SIDE, img_px) == 1);
        }
        const uint32_t picked[4] = {7u, 64u, 129u, 255u};
        enum { BG_CMDS = 400 };
        umber_command bg_cmds[BG_CMDS];
        for (uint32_t i = 0; i < BG_CMDS - 4; i++) {
            bg_cmds[i] = (umber_command){.kind = UMBER_FILL,
                                         .element = 1,
                                         .x = (float)(i % 60),
                                         .y = 32.0f,
                                         .w = 2,
                                         .h = 2,
                                         .colour = RGBA(10, 20, 30, 255)};
        }
        for (uint32_t j = 0; j < 4; j++) {
            bg_cmds[BG_CMDS - 4 + j] = (umber_command){.kind = UMBER_IMAGE,
                                                       .element = 10 + j,
                                                       .x = (float)(j * 16),
                                                       .y = 0,
                                                       .w = 16,
                                                       .h = 16,
                                                       .colour = UINT32_MAX,
                                                       .ref = picked[j]};
        }
        umber_frame bg_fr = {.commands = bg_cmds, .count = BG_CMDS, .clear = RGBA(0, 0, 0, 255)};
        umber_target_capture(bg);
        assert(umber_draw(g, bg, &bg_fr, rec) && umber_finish(g, rec));
        assert(rec->bytes_uploaded == rec->instance_bytes + 4u * IMG_BYTES);
        uint8_t bg_px[W * H * 4];
        assert(umber_target_read(bg, bg_px, sizeof bg_px));
        for (uint32_t j = 0; j < 4; j++) {
            uint32_t slot = picked[j];
            uint8_t want[4] = {(uint8_t)(slot & 255u), (uint8_t)((slot * 3u) & 255u), (uint8_t)(255u - (slot & 255u)),
                               255u};
            assert(memcmp(px(bg_px, W, (int)(j * 16 + 8), 8), want, 4) == 0);
        }

        /* Front draws a background-uploaded slot (129) + a still-pending slot (200) -> carries remaining 252 images. */
        umber_command fcmds[2] = {
            {.kind = UMBER_IMAGE, .element = 1, .x = 0, .y = 0, .w = 16, .h = 16, .colour = UINT32_MAX, .ref = 129u},
            {.kind = UMBER_IMAGE, .element = 2, .x = 24, .y = 0, .w = 16, .h = 16, .colour = UINT32_MAX, .ref = 200u},
        };
        umber_frame ffr = {.commands = fcmds, .count = 2, .clear = RGBA(0, 0, 0, 255)};
        umber_target_capture(front);
        assert(umber_draw(g, front, &ffr, rec) && umber_finish(g, rec));
        assert(rec->bytes_uploaded == rec->instance_bytes + (TOTAL_IMGS - 4u) * IMG_BYTES);
        uint8_t fpx[W * H * 4];
        assert(umber_target_read(front, fpx, sizeof fpx));
        assert(memcmp(px(fpx, W, 8, 8), (uint8_t[]){129u, (uint8_t)(129u * 3u), 126u, 255u}, 4) == 0);
        assert(memcmp(px(fpx, W, 32, 8), (uint8_t[]){200u, (uint8_t)(200u * 3u), 55u, 255u}, 4) == 0);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        umber_forget_record(g, rec);
        free(rec);
        umber_target_close(bg);
        umber_target_close(front);
        umber_close(g);
        umber_backend_close(b);
    }

    /* 4. Generation-aware selective instance/material/studio uploads respecting per-slot ownership (2 and 3 slots). */
    for (int fif = 2; fif <= 3; fif++) {
        enum { W = 96, H = 64 };
        umber_vulkan_options opts = {.frames_in_flight = fif, .cpu = test_profile == NATIVE, .validation = true};
        umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
        assert(b != NULL);
        umber *g = umber_open(b, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
        umber_record *rec = calloc(1, sizeof *rec);
        assert(g != NULL && t != NULL && rec != NULL);
        umber_faults(g, UMBER_FAULT_UNDITHERED);

        umber_material mats[2] = {umber_default_material(), umber_default_material()};
        mats[0].studio_gain = 1.0f;
        mats[0].base_colour[0] = 0.8f;
        mats[0].base_colour[1] = 0.2f;
        mats[0].base_colour[2] = 0.2f;
        mats[1].studio_gain = 0.0f;
        mats[1].base_colour[0] = 0.2f;
        mats[1].base_colour[1] = 0.7f;
        mats[1].base_colour[2] = 0.9f;
        umber_material_placement pls[2] = {umber_default_placement(0), umber_default_placement(1)};
        umber_studio studio = umber_default_studio();
        umber_command cmds[3] = {
            {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(12, 16, 24, 255)},
            {.kind = UMBER_MATERIAL, .element = 2, .x = 8, .y = 8, .w = 32, .h = 32, .ref = 0},
            {.kind = UMBER_MATERIAL, .element = 3, .x = 52, .y = 8, .w = 32, .h = 32, .ref = 1},
        };
        umber_frame fr = {
            .commands = cmds,
            .count = 3,
            .clear = RGBA(0, 0, 0, 255),
            .materials = mats,
            .material_count = 2,
            .placements = pls,
            .placement_count = 2,
            .studio = &studio,
        };
        uint8_t ref_a[W * H * 4], got[W * H * 4];
        const uint64_t exp_inst = 2u * sizeof(umber_instance); /* fill folds into clear -> 2 material instances */
        const uint64_t exp_mat = 2u * sizeof(umber_gpu_material) + sizeof(umber_gpu_studio);

        for (int k = 0; k < fif + 3; k++) {
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, got, sizeof got));
            if (k == 0) {
                memcpy(ref_a, got, sizeof ref_a);
            } else {
                assert(memcmp(got, ref_a, sizeof ref_a) == 0);
            }
            if (k < fif) {
                assert(rec->instance_bytes == exp_inst && rec->material_bytes == exp_mat);
                assert(rec->bytes_uploaded == exp_inst + exp_mat);
            } else {
                assert(rec->instance_bytes == 0 && rec->material_bytes == 0 && rec->bytes_uploaded == 0);
            }
        }

        /* Mutate 1 instance coordinate only -> every slot uploads instances, skips materials/studio. */
        cmds[1].x = 12.0f;
        uint8_t ref_b[W * H * 4];
        for (int k = 0; k < fif + 2; k++) {
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, got, sizeof got));
            if (k == 0) {
                memcpy(ref_b, got, sizeof ref_b);
                assert(memcmp(ref_b, ref_a, sizeof ref_a) != 0);
            } else {
                assert(memcmp(got, ref_b, sizeof ref_b) == 0);
            }
            assert(rec->instance_bytes == (k < fif ? exp_inst : 0u));
            assert(rec->material_bytes == 0u);
        }

        /* Mutate studio only -> skips instances and material table, uploads only 256-byte studio per slot. */
        studio.ambient_zenith[0] = 0.95f;
        studio.ambient_horizon[0] = 0.85f;
        uint8_t ref_c[W * H * 4];
        for (int k = 0; k < fif + 1; k++) {
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, got, sizeof got));
            if (k == 0) {
                memcpy(ref_c, got, sizeof ref_c);
                assert(memcmp(ref_c, ref_b, sizeof ref_b) != 0);
            } else {
                assert(memcmp(got, ref_c, sizeof ref_c) == 0);
            }
            assert(rec->instance_bytes == 0u);
            assert(rec->material_bytes == (k < fif ? sizeof(umber_gpu_studio) : 0u));
        }

        /* Mutate a material row -> skips instances, uploads full material table + studio per slot. */
        mats[1].base_colour[1] = 0.1f;
        uint8_t ref_d[W * H * 4];
        for (int k = 0; k < fif + 1; k++) {
            umber_target_capture(t);
            assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, got, sizeof got));
            if (k == 0) {
                memcpy(ref_d, got, sizeof ref_d);
                assert(memcmp(ref_d, ref_c, sizeof ref_c) != 0);
            } else {
                assert(memcmp(got, ref_d, sizeof ref_d) == 0);
            }
            assert(rec->instance_bytes == 0u);
            assert(rec->material_bytes == (k < fif ? exp_mat : 0u));
        }

        /* Grow instance buffer past initial 64 KiB allocation -> forces reallocation + fresh upload per slot. */
        enum { MANY = 500 };
        umber_command *many = calloc(MANY, sizeof *many);
        assert(many != NULL);
        for (uint32_t i = 0; i < MANY; i++) {
            many[i] = (umber_command){.kind = UMBER_FILL,
                                      .element = 100 + (i % 16),
                                      .x = (float)((i % 48) * 2),
                                      .y = (float)((i / 48) * 5),
                                      .w = 1.5f,
                                      .h = 4.0f,
                                      .colour = RGBA(40 + (i & 127), 100, 180, 200)};
        }
        umber_frame grow_fr = {.commands = many, .count = MANY, .clear = RGBA(0, 0, 0, 255)};
        uint8_t ref_e[W * H * 4];
        for (int k = 0; k < fif + 2; k++) {
            umber_target_capture(t);
            assert(umber_draw(g, t, &grow_fr, rec) && umber_finish(g, rec) && umber_target_read(t, got, sizeof got));
            if (k == 0) {
                memcpy(ref_e, got, sizeof ref_e);
            } else {
                assert(memcmp(got, ref_e, sizeof ref_e) == 0);
            }
            assert(rec->instance_bytes == (k < fif ? (uint64_t)MANY * sizeof(umber_instance) : 0u));
            assert(rec->material_bytes == 0u);
        }
        free(many);

        uint32_t errors = 0, warnings = 0;
        umber_vulkan_validation(b, &errors, &warnings);
        assert(errors == 0 && warnings == 0);
        if (test_profile == NATIVE) {
            printf("witness vk_selective_uploads (fif=%d): cold=%lluB warm=0B studio_only=%zuB grow=%lluB OK\n", fif,
                   (unsigned long long)(exp_inst + exp_mat), sizeof(umber_gpu_studio),
                   (unsigned long long)((uint64_t)MANY * sizeof(umber_instance)));
        }
        umber_forget_record(g, rec);
        free(rec);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(b);
    }
}

static void fill_partial_alpha_pattern(uint8_t *rgba, int w, int h) {
    /* Four horizontal bands with straight sRGB and a = 0, 0.25 (64), 0.75 (191), 1.0 (255). */
    static const uint8_t alphas[4] = {0, 64, 191, 255};
    for (int y = 0; y < h; y++) {
        uint8_t a = alphas[(y * 4) / h];
        for (int x = 0; x < w; x++) {
            int cell = ((x / 7) + (y / 5)) & 3;
            uint8_t sr = cell == 0 ? 245 : (cell == 1 ? 20 : (cell == 2 ? 235 : 40));
            uint8_t sg = cell == 0 ? 35 : (cell == 1 ? 225 : (cell == 2 ? 210 : 60));
            uint8_t sb = cell == 0 ? 50 : (cell == 1 ? 240 : (cell == 2 ? 25 : 230));
            /* Add sharp 1-px stripes near edges to stress clamping and high-frequency aliasing. */
            if (x == 0 || y == 0 || x == w - 1 || y == h - 1 || ((x + y) % 11 == 0)) {
                sr = 250;
                sg = 120;
                sb = 15;
            }
            uint8_t *p = &rgba[(size_t)(y * w + x) * 4];
            p[0] = sr;
            p[1] = sg;
            p[2] = sb;
            p[3] = a;
        }
    }
}

static void test_p2a_separable_linear_backdrop(void) {
    /* Odd prime target dimensions to exercise non-divisible extents and edge clamping. */
    enum { W = 197, H = 131 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *bg_img = malloc(bytes);
    uint8_t *bg = malloc(bytes);
    uint8_t *gpu_px = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(bg_img != NULL && bg != NULL && gpu_px != NULL && ref_px != NULL && rec != NULL);
    fill_partial_alpha_pattern(bg_img, W, H);

    const char *prof = test_profile == NOTE_10 ? "note10" : "vk13";
    umber_vulkan_options opts = {
        .frames_in_flight = 3,
        .cpu = test_profile == NATIVE,
        .cpu_lenses = true,
        .validation = true,
    };
    char why[256] = "";
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    assert(umber_image(g, 1, W, H, bg_img) == 1);
    umber_command bg_cmd = {.kind = UMBER_IMAGE,
                            .element = 1,
                            .x = 0,
                            .y = 0,
                            .w = (float)W,
                            .h = (float)H,
                            .colour = UINT32_MAX,
                            .ref = 1};
    umber_frame bg_fr = {.commands = &bg_cmd, .count = 1, .clear = 0};
    umber_target_capture(t);
    assert(umber_draw(g, t, &bg_fr, rec) && umber_finish(g, rec) && umber_target_read(t, bg, bytes));
    assert(bg[3] == 0 && bg[((H / 4 + 2) * W + 5) * 4 + 3] == 64 && bg[((H / 2 + 2) * W + 5) * 4 + 3] == 191 &&
           bg[((H - 2) * W + 5) * 4 + 3] == 255);
    umber_recording(g, UMBER_RECORD_PASSES | UMBER_RECORD_LENSES);

    static const float frosts[5] = {4.0f, 8.0f, 16.0f, 32.0f, 64.0f};
    static const float boxes[4][4] = {
        {13.0f, 17.0f, 73.0f, 59.0f}, /* odd interior box */
        {0.0f, 0.0f, 67.0f, 53.0f}, /* top-left edge flush */
        {134.0f, 76.0f, 63.0f, 55.0f}, /* bottom-right edge flush */
        {-9.0f, -7.0f, 121.0f, 145.0f}, /* overflows all 4 target edges */
    };
    int worst_lin = 0, worst_ex = 0;
    for (int fi = 0; fi < 5; fi++) {
        for (int bi = 0; bi < 4; bi++) {
            for (int exact = 0; exact < 2; exact++) {
                if (exact && fi != 3 && fi != 4) {
                    continue;
                }
                umber_material m = umber_default_material();
                m.transmission = 1.0f;
                m.frost = frosts[fi];
                m.frost_space = exact ? UMBER_FROST_EXACT : UMBER_FROST_LINEAR;
                m.vivid = 0.15f;
                m.tint[0] = 0.9f;
                m.tint[1] = 0.95f;
                m.tint[2] = 1.0f;
                m.tint[3] = 0.12f;
                m.studio_gain = 0.0f;
                umber_material_placement pl = umber_default_placement(0);
                pl.backdrop = 1;
                umber_command cmds[2] = {
                    {.kind = UMBER_IMAGE,
                     .element = 1,
                     .x = 0,
                     .y = 0,
                     .w = (float)W,
                     .h = (float)H,
                     .colour = UINT32_MAX,
                     .ref = 1},
                    {.kind = UMBER_MATERIAL,
                     .element = 2,
                     .x = boxes[bi][0],
                     .y = boxes[bi][1],
                     .w = boxes[bi][2],
                     .h = boxes[bi][3],
                     .radii = {7, 7, 7, 7},
                     .ref = 0},
                };
                umber_frame fr = {.commands = cmds,
                                  .count = 2,
                                  .clear = 0,
                                  .materials = &m,
                                  .material_count = 1,
                                  .placements = &pl,
                                  .placement_count = 1};
                umber_target_capture(t);
                assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
                assert(rec->lenses == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS);

                umber_ref_material rm = umber_ref_default_material();
                rm.transmission = 1.0f;
                rm.frost = m.frost;
                rm.frost_space = exact ? UMBER_REF_FROST_EXACT : UMBER_REF_FROST_LINEAR;
                rm.vivid = m.vivid;
                memcpy(rm.tint, m.tint, sizeof rm.tint);
                rm.ior = 1.0f;
                rm.studio_gain = 0.0f;
                umber_ref_placement rp = {
                    .box = {boxes[bi][0], boxes[bi][1], boxes[bi][2], boxes[bi][3]},
                    .radii = {7, 7, 7, 7},
                    .opacity = 1.0f,
                    .viewport = {(float)W, (float)H},
                };
                memcpy(ref_px, bg, bytes);
                assert(umber_ref_composite_rgba8(ref_px, W, H, NULL, &rm, NULL, &rp, false) == 1);
                int d = max_rgba_diff(ref_px, gpu_px, bytes);
                if (exact) {
                    if (d > worst_ex) {
                        worst_ex = d;
                    }
                } else if (d > worst_lin) {
                    worst_lin = d;
                }
                assert(d <= 1);
            }
        }
    }

    /* Multi-factor mixed frame (f=2, f=8, f=16) sharing per-slot down_mid + umber_prepare across 3 ring slots. */
    umber_material mm[3] = {umber_default_material(), umber_default_material(), umber_default_material()};
    float mf[3] = {8.0f, 32.0f, 64.0f};
    umber_material_placement mp[3];
    for (int k = 0; k < 3; k++) {
        mm[k].transmission = 1.0f;
        mm[k].frost = mf[k];
        mm[k].frost_space = UMBER_FROST_LINEAR;
        mm[k].studio_gain = 0.0f;
        mp[k] = umber_default_placement((uint32_t)k);
        mp[k].backdrop = 1;
    }
    umber_command mcmds[4] = {
        {.kind = UMBER_IMAGE, .element = 1, .w = (float)W, .h = (float)H, .colour = UINT32_MAX, .ref = 1},
        {.kind = UMBER_MATERIAL, .element = 10, .x = 5, .y = 5, .w = 57, .h = 121, .ref = 0},
        {.kind = UMBER_MATERIAL, .element = 11, .x = 69, .y = 9, .w = 59, .h = 113, .ref = 1},
        {.kind = UMBER_MATERIAL, .element = 12, .x = 135, .y = 3, .w = 57, .h = 125, .ref = 2},
    };
    umber_frame mfr = {.commands = mcmds,
                       .count = 4,
                       .clear = 0,
                       .materials = mm,
                       .material_count = 3,
                       .placements = mp,
                       .placement_count = 3};
    assert(umber_prepare(g, &mfr) == 1);
    for (int frame_i = 0; frame_i < 4; frame_i++) {
        umber_target_capture(t);
        assert(umber_draw(g, t, &mfr, rec) && umber_finish(g, rec) && umber_target_read(t, gpu_px, bytes));
        assert(rec->lenses == 3 && rec->lens_fallbacks == 0);
        int downs = 0, bx = 0, by = 0;
        for (uint32_t pi = 0; pi < rec->pass_count; pi++) {
            downs += strcmp(rec->passes[pi].name, "lens-down") == 0;
            bx += strcmp(rec->passes[pi].name, "lens-blur-x") == 0;
            by += strcmp(rec->passes[pi].name, "lens-blur-y") == 0;
        }
        assert(downs == 3 && bx == 3 && by == 3);
    }
    memcpy(ref_px, bg, bytes);
    for (int k = 0; k < 3; k++) {
        umber_ref_material rm = umber_ref_default_material();
        rm.transmission = 1.0f;
        rm.frost = mf[k];
        rm.frost_space = UMBER_REF_FROST_LINEAR;
        rm.ior = 1.0f;
        rm.studio_gain = 0.0f;
        umber_ref_placement rp = {
            .box = {mcmds[k + 1].x, mcmds[k + 1].y, mcmds[k + 1].w, mcmds[k + 1].h},
            .opacity = 1.0f,
            .viewport = {(float)W, (float)H},
        };
        assert(umber_ref_composite_rgba8(ref_px, W, H, bg, &rm, NULL, &rp, false) == 1);
    }
    int multi_d = max_rgba_diff(ref_px, gpu_px, bytes);
    assert(multi_d <= 1);

    /* Also exercise UMBER_FAULT_COARSE (f=32) to verify large power-of-two separable path cleanly validates. */
    umber_faults(g, UMBER_FAULT_COARSE);
    assert(umber_draw(g, t, &mfr, rec) && umber_finish(g, rec));
    umber_faults(g, 0);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    printf("p2a_separable_linear_backdrop[%s]: f=1..16 lin_max_diff=%d ex_max_diff=%d multi_max_diff=%d OK\n", prof,
           worst_lin, worst_ex, multi_d);
    umber_forget_record(g, rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    free(rec);
    free(ref_px);
    free(gpu_px);
    free(bg);
    free(bg_img);
}

static void test_p2b_direct_compact_vs_full_parity(umber_backend *b, umber_target *t, int W, int H) {
    uint8_t *atlas = calloc((size_t)UMBER_ATLAS_SIDE * UMBER_ATLAS_SIDE, 1);
    assert(atlas != NULL);
    /* Synthetic monochrome glyph at (16, 16) size 16x16 covering all gradient levels 0..255. */
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            atlas[(size_t)(16 + y) * UMBER_ATLAS_SIDE + (size_t)(16 + x)] = (uint8_t)(y * 16 + x);
        }
    }
    /* Synthetic 4-plane premultiplied colour glyph at (1024+16, 1024+16) size 12x12. */
    for (int y = 0; y < 12; y++) {
        for (int x = 0; x < 12; x++) {
            uint8_t a = (uint8_t)(160 + ((x + y) * 4));
            atlas[(size_t)(1040 + y) * UMBER_ATLAS_SIDE + (size_t)(1040 + x)] = (uint8_t)(a * 3 / 4);
            atlas[(size_t)(1040 + y) * UMBER_ATLAS_SIDE + (size_t)(1552 + x)] = (uint8_t)(a / 2);
            atlas[(size_t)(1552 + y) * UMBER_ATLAS_SIDE + (size_t)(1040 + x)] = (uint8_t)(a / 4);
            atlas[(size_t)(1552 + y) * UMBER_ATLAS_SIDE + (size_t)(1552 + x)] = a;
        }
    }
    uint8_t dummy_img[4] = {255, 255, 255, 255};
    assert(b->ops->image(b, 1, 1, 1, dummy_img));

    const float u0 = 16.0f / 2048.0f, v0 = 16.0f / 2048.0f, u1 = 32.0f / 2048.0f, v1 = 32.0f / 2048.0f;
    const float cu0 = 1040.0f / 2048.0f, cv0 = 1040.0f / 2048.0f, cu1 = 1052.0f / 2048.0f, cv1 = 1052.0f / 2048.0f;
    umber_instance rects[16];
    uint32_t nr = 0;
    for (uint32_t i = 0; i < 16; i++) {
        float x = (float)(4 + (i % 4) * 44);
        float y = (float)(4 + (i / 4) * 20);
        uint32_t col = RGBA(30 + i * 13, 60 + i * 9, 90 + i * 7, i < 8 ? 255u : (40u + i * 12u));
        float rx0 = x + (i == 3 ? 4.0f : 0.0f);
        float ry0 = y + (i == 5 ? 3.0f : 0.0f);
        float rx1 = x + 36.0f - (i == 7 ? 5.0f : 0.0f);
        float ry1 = y + 14.0f - (i == 11 ? 2.0f : 0.0f);
        rects[nr++] = (umber_instance){
            .quad = {rx0, ry0, rx1, ry1},
            .box = {x, y, 36.0f, 14.0f},
            .clip = {rx0, ry0, rx1, ry1},
            .c0 = {(float)(col & 255u) / 255.0f, (float)((col >> 8) & 255u) / 255.0f,
                   (float)((col >> 16) & 255u) / 255.0f, (float)(col >> 24) / 255.0f},
            .meta = {UMBER_I_FILL, 0, i + 1u, 0},
        };
    }

    umber_instance glyphs[18];
    uint32_t ng = 0;
    /* 1:1 unclipped monochrome glyphs, clipped 1:1 glyphs, fractional magnified, minified 4-tap, and colour glyph. */
    for (uint32_t i = 0; i < 16; i++) {
        float x = (float)(8 + (i % 8) * 22);
        float y = (float)(92 + (i / 8) * 32);
        uint32_t col = RGBA(240 - i * 10, 80 + i * 9, 40 + i * 12, i < 10 ? 255u : (96u + i * 8u));
        umber_instance g = {
            .quad = {x, y, x + 16.0f, y + 16.0f},
            .box = {x, y, 16.0f, 16.0f},
            .clip = {0, 0, (float)W, (float)H},
            .c0 = {(float)(col & 255u) / 255.0f, (float)((col >> 8) & 255u) / 255.0f,
                   (float)((col >> 16) & 255u) / 255.0f, (float)(col >> 24) / 255.0f},
            .p1 = {u0, v0, u1, v1},
            .meta = {UMBER_I_GLYPH, UMBER_ATLAS, 100u + i, 0},
        };
        if (i == 2) { /* Clipped on left and bottom */
            g.quad[0] += 3.0f;
            g.quad[3] -= 4.0f;
        } else if (i == 5) { /* Clipped on top and right */
            g.quad[1] += 2.0f;
            g.quad[2] -= 5.0f;
        } else if (i == 8) { /* Fractional subpixel unclipped magnified */
            g.quad[0] = x + 0.35f;
            g.quad[1] = y + 0.65f;
            g.quad[2] = g.quad[0] + 21.5f;
            g.quad[3] = g.quad[1] + 19.25f;
            g.box[0] = g.quad[0];
            g.box[1] = g.quad[1];
            g.box[2] = g.quad[2] - g.quad[0];
            g.box[3] = g.quad[3] - g.quad[1];
        } else if (i == 11) { /* Minified 4-tap fractional glyph */
            g.quad[0] = x + 0.25f;
            g.quad[1] = y + 0.75f;
            g.quad[2] = g.quad[0] + 9.5f;
            g.quad[3] = g.quad[1] + 8.5f;
            g.box[0] = g.quad[0];
            g.box[1] = g.quad[1];
            g.box[2] = g.quad[2] - g.quad[0];
            g.box[3] = g.quad[3] - g.quad[1];
            g.p0[0] = 1.0f;
        }
        glyphs[ng++] = g;
    }
    /* Colour glyph must stay on full 160B path and match identically. */
    glyphs[ng++] = (umber_instance){
        .quad = {140.0f, 160.0f, 152.0f, 172.0f},
        .box = {140.0f, 160.0f, 12.0f, 12.0f},
        .clip = {0, 0, (float)W, (float)H},
        .c0 = {1, 1, 1, 1},
        .p1 = {cu0, cv0, cu1, cv1},
        .meta = {UMBER_I_GLYPH, UMBER_ATLAS, 200u, UMBER_COLOUR_GLYPH},
    };

    umber_instance compact_all[33];
    memcpy(compact_all, rects, nr * sizeof *rects);
    memcpy(compact_all + nr, glyphs, ng * sizeof *glyphs);
    umber_op ops_c[2] = {
        {.kind = UMBER_OP_DRAW, .first = 0, .count = nr, .pipe = UMBER_PIPE_FLAT},
        {.kind = UMBER_OP_DRAW, .first = nr, .count = ng, .pipe = UMBER_PIPE_TEXTURED},
    };
    umber_op op_bindless = {.kind = UMBER_OP_DRAW, .first = 0, .count = nr + ng, .pipe = UMBER_PIPE_FLAT};
    umber_plan plan_c = {
        .frame = 9001,
        .no_lenses = b->no_lenses,
        .split_pipelines = b->split_pipelines,
        .instances = compact_all,
        .instance_count = nr + ng,
        .ops = b->split_pipelines ? ops_c : &op_bindless,
        .op_count = b->split_pipelines ? 2u : 1u,
        .clear = {0.06f, 0.08f, 0.12f, 1.0f},
        .atlas = atlas,
        .atlas_dirty = {0, 0, UMBER_ATLAS_SIDE, UMBER_ATLAS_SIDE},
    };

    /* Interleave zero-area full sentinels between every instance so 100% execute through full 160B shaders. */
    umber_instance full_all[66];
    uint32_t nf = 0;
    for (uint32_t i = 0; i < nr; i++) {
        full_all[nf++] = (umber_instance){
            .quad = {0, 0, 0, 0}, .box = {0, 0, 1, 1}, .meta = {UMBER_I_GRADIENT, 0, 0, 0}};
        full_all[nf++] = rects[i];
    }
    uint32_t glyph_start = nf;
    for (uint32_t i = 0; i < ng; i++) {
        full_all[nf++] = (umber_instance){
            .quad = {0, 0, 0, 0}, .box = {0, 0, 1, 1}, .p1 = {0, 0, 1, 1}, .meta = {UMBER_I_IMAGE, 1, 0, 0}};
        full_all[nf++] = glyphs[i];
    }
    umber_op ops_f[2] = {
        {.kind = UMBER_OP_DRAW, .first = 0, .count = glyph_start, .pipe = UMBER_PIPE_FLAT},
        {.kind = UMBER_OP_DRAW, .first = glyph_start, .count = nf - glyph_start, .pipe = UMBER_PIPE_TEXTURED},
    };
    umber_op op_full_b = {.kind = UMBER_OP_DRAW, .first = 0, .count = nf, .pipe = UMBER_PIPE_FLAT};
    umber_plan plan_f = {
        .frame = 9002,
        .no_lenses = b->no_lenses,
        .split_pipelines = b->split_pipelines,
        .instances = full_all,
        .instance_count = nf,
        .ops = b->split_pipelines ? ops_f : &op_full_b,
        .op_count = b->split_pipelines ? 2u : 1u,
        .clear = {0.06f, 0.08f, 0.12f, 1.0f},
        .atlas = atlas,
    };

    size_t bytes = (size_t)W * (size_t)H * 4u;
    uint8_t *px_c = calloc(bytes, 1);
    uint8_t *px_f = calloc(bytes, 1);
    umber_record *rec_c = calloc(1, sizeof *rec_c);
    umber_record *rec_f = calloc(1, sizeof *rec_f);
    assert(px_c && px_f && rec_c && rec_f);

    b->ops->capture(t);
    assert(b->ops->frame(b, t, &plan_c, rec_c) == UMBER_FRAME_DRAWN);
    assert(b->ops->finish(b, rec_c));
    assert(b->ops->read(t, px_c, bytes));

    b->ops->capture(t);
    assert(b->ops->frame(b, t, &plan_f, rec_f) == UMBER_FRAME_DRAWN);
    assert(b->ops->finish(b, rec_f));
    assert(b->ops->read(t, px_f, bytes));

    /* Compact batch uploaded 32B for all 32 compact rects/glyphs + 160B for 1 colour glyph. */
    assert(rec_c->instance_bytes == 32u * 32u + 160u);
    assert(rec_f->instance_bytes == (uint64_t)nf * sizeof(umber_instance));
    assert(memcmp(px_c, px_f, bytes) == 0);

    free(rec_c);
    free(rec_f);
    free(px_c);
    free(px_f);
    free(atlas);
}

static void test_p2b_compact_instances_and_fast_pipelines(const char *font_path) {
    char why[512] = "";
    const int fif = 2;
    umber_vulkan_options opts = {
        .frames_in_flight = fif, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    const int W = 256, H = 256;
    umber_target *direct_t = umber_offscreen_target(b, 192, 192, why, sizeof why);
    assert(direct_t != NULL);
    test_p2b_direct_compact_vs_full_parity(b, direct_t, 192, 192);
    umber_target_close(direct_t);

    umber_face face = {.path = font_path, .weight = 400, .family = 0};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);

    /* 1. Interleaved card UI: 64 cards x (1 sharp opaque rect + 12 monochrome glyphs) unifies to 1 compact_fast draw. */
    enum { CARDS = 64 };
    umber_command card_cmds[CARDS * 2];
    char card_labels[CARDS][16];
    for (int i = 0; i < CARDS; i++) {
        int c = i % 8, r = i / 8;
        int x = 4 + c * 31, y = 4 + r * 31;
        card_cmds[2 * i] = (umber_command){
            .kind = UMBER_FILL, .element = (uint32_t)(1 + i), .x = (float)x, .y = (float)y, .w = 29, .h = 29,
            .colour = RGBA(30 + c * 15, 44 + r * 12, 70, 255)};
        snprintf(card_labels[i], sizeof card_labels[i], "C%02d:%03d", i, i * 7);
        card_cmds[2 * i + 1] = (umber_command){
            .kind = UMBER_TEXT, .element = (uint32_t)(1 + i), .x = (float)(x + 2), .y = (float)(y + 6),
            .w = 25, .h = 16, .colour = RGBA(240, 245, 255, 255), .p = {10.0f, 400.0f, 0, 0},
            .ref = 0, .length = (uint32_t)strlen(card_labels[i]), .text = card_labels[i]};
    }
    umber_frame card_fr = {.commands = card_cmds, .count = CARDS * 2, .clear = RGBA(12, 16, 24, 255)};
    size_t bytes = (size_t)W * (size_t)H * 4u;
    uint8_t *card_px = calloc(bytes, 1);
    assert(card_px != NULL);
    umber_target_capture(t);
    assert(umber_draw(g, t, &card_fr, rec) && umber_finish(g, rec) && umber_target_read(t, card_px, bytes));
    assert(rec->instances > 400);
    assert(rec->instance_bytes == (uint64_t)rec->instances * 32u);
    if (!b->split_pipelines) {
        assert(rec->draws == 1 && rec->pipeline_binds == 1 && rec->descriptor_binds == 1);
    }

    /* 2. Complex mixed scene (sharp/rounded/bordered/rotated/punch/image/text fractional+clipped+minified/materials). */
    uint8_t img_px[16 * 16 * 4];
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            int p = (y * 16 + x) * 4;
            img_px[p + 0] = (uint8_t)(40 + x * 12);
            img_px[p + 1] = (uint8_t)(80 + y * 10);
            img_px[p + 2] = 200;
            img_px[p + 3] = 255;
        }
    }
    assert(umber_image(g, 2, 16, 16, img_px));
    int32_t clips[4] = {18, 130, 80, 24};
    umber_material mat = umber_default_material();
    mat.base_colour[0] = 0.3f;
    mat.base_colour[1] = 0.6f;
    mat.base_colour[2] = 0.9f;
    mat.metallic = 0.4f;
    umber_material_placement pl = umber_default_placement(0);
    umber_command mix_cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 256, .h = 256, .colour = RGBA(18, 22, 30, 255)},
        {.kind = UMBER_FILL, .element = 2, .x = 12, .y = 12, .w = 60, .h = 40, .colour = RGBA(180, 60, 50, 255)},
        {.kind = UMBER_FILL, .element = 3, .x = 20, .y = 20, .w = 60, .h = 40, .colour = RGBA(40, 180, 90, 140)},
        {.kind = UMBER_FILL, .element = 4, .x = 90, .y = 12, .w = 50, .h = 40, .radii = {10, 6, 10, 6},
         .colour = RGBA(70, 120, 220, 255)},
        {.kind = UMBER_BORDER, .element = 5, .x = 90, .y = 12, .w = 50, .h = 40, .radii = {10, 6, 10, 6},
         .colour = RGBA(240, 220, 120, 255), .colour2 = RGBA(100, 180, 255, 255),
         .p = {2.0f, 35.0f, (float)UMBER_BORDER_SPECULAR, 0.5f}},
        {.kind = UMBER_TURN, .element = 6, .x = 160, .y = 12, .w = 40, .h = 40, .p = {22.0f}, .ref = 1},
        {.kind = UMBER_FILL, .element = 6, .x = 160, .y = 12, .w = 40, .h = 40, .colour = RGBA(210, 140, 40, 255)},
        {.kind = UMBER_IMAGE, .element = 7, .x = 212, .y = 12, .w = 32, .h = 32, .colour = UINT32_MAX, .ref = 2},
        {.kind = UMBER_PUNCH, .element = 8, .x = 16, .y = 66, .w = 24, .h = 24, .radii = {4, 4, 4, 4}},
        {.kind = UMBER_TEXT, .element = 9, .x = 12, .y = 100, .w = 230, .h = 22, .colour = RGBA(235, 240, 250, 255),
         .p = {14.0f, 400.0f, 0, 0}, .ref = 0, .length = 22, .text = "Whole-pixel glyph run!"},
        {.kind = UMBER_TEXT, .element = 10, .clip = 1, .x = 12, .y = 132, .w = 180, .h = 22,
         .colour = RGBA(255, 210, 120, 220), .p = {14.0f, 400.0f, 0, 0}, .ref = 0, .length = 20,
         .text = "Clipped 1:1 text run"},
        {.kind = UMBER_TEXT, .element = 11, .x = 12.3f, .y = 160.4f, .w = 220, .h = 24,
         .colour = RGBA(160, 230, 180, 255), .p = {13.5f, 400.0f, 0, 0}, .ref = 0, .length = 21,
         .text = "Fractional 13.5px run"},
        {.kind = UMBER_TEXT, .element = 12, .x = 12.2f, .y = 188.6f, .w = 220, .h = 16,
         .colour = RGBA(210, 180, 255, 255), .p = {6.3f, 400.0f, 0, 0}, .ref = 0, .length = 21,
         .text = "Minified 6.3px 4-tap!"},
        {.kind = UMBER_MATERIAL, .element = 13, .x = 150, .y = 190, .w = 90, .h = 54, .radii = {12, 12, 12, 12},
         .ref = 0},
    };
    umber_frame mix_fr = {
        .commands = mix_cmds, .count = (uint32_t)(sizeof mix_cmds / sizeof *mix_cmds),
        .clips = clips, .clip_count = 1, .clear = RGBA(0, 0, 0, 255),
        .materials = &mat, .material_count = 1, .placements = &pl, .placement_count = 1,
    };
    uint8_t *mix_px = calloc(bytes, 1);
    assert(mix_px != NULL);
    umber_target_capture(t);
    assert(umber_draw(g, t, &mix_fr, rec) && umber_finish(g, rec) && umber_target_read(t, mix_px, bytes));
    static uint8_t native_card_ref[256 * 256 * 4];
    static uint8_t native_mix_ref[256 * 256 * 4];
    static bool have_native_ref;
    if (test_profile == NATIVE) {
        memcpy(native_card_ref, card_px, bytes);
        memcpy(native_mix_ref, mix_px, bytes);
        have_native_ref = true;
    } else if (have_native_ref) {
        assert(memcmp(card_px, native_card_ref, bytes) == 0);
        assert(memcmp(mix_px, native_mix_ref, bytes) == 0);
    }

    /* 3. High-instance compact growth (>64 KiB) + independent selective upload reuse for compact vs full buffers. */
    enum { CRECTS = 400, CLINES = 64, RFULL = 4 };
    umber_command *big = calloc(CRECTS + CLINES + RFULL, sizeof *big);
    char (*lines)[48] = calloc(CLINES, sizeof *lines);
    assert(big != NULL && lines != NULL);
    uint32_t nb = 0;
    for (int i = 0; i < CRECTS; i++) {
        big[nb++] = (umber_command){
            .kind = UMBER_FILL, .element = (uint32_t)(1 + (i % 32)),
            .x = (float)((i % 20) * 12), .y = (float)((i / 20) * 12), .w = 10, .h = 10,
            .colour = RGBA(40 + (i % 120), 80, 140, 255)};
    }
    for (int i = 0; i < CLINES; i++) {
        snprintf(lines[i], sizeof lines[i], "line-%02d: compact glyph benchmark row #%03d", i, i * 11);
        big[nb++] = (umber_command){
            .kind = UMBER_TEXT, .element = (uint32_t)(50 + (i % 32)),
            .x = 4.0f, .y = (float)((i % 16) * 15), .w = 248.0f, .h = 14.0f,
            .colour = RGBA(230, 235, 245, 255), .p = {10.0f, 400.0f, 0, 0},
            .ref = 0, .length = (uint32_t)strlen(lines[i]), .text = lines[i]};
    }
    for (int i = 0; i < RFULL; i++) {
        big[nb++] = (umber_command){
            .kind = UMBER_FILL, .element = (uint32_t)(200 + i),
            .x = (float)(16 + i * 50), .y = 200.0f, .w = 40.0f, .h = 40.0f,
            .radii = {8, 8, 8, 8}, .colour = RGBA(200, 90 + i * 30, 60, 255)};
    }
    umber_frame big_fr = {.commands = big, .count = nb, .clear = RGBA(8, 10, 14, 255)};
    uint64_t compact_n = 0, expected_cold = 0;
    for (int k = 0; k < fif + 2; k++) {
        assert(umber_draw(g, t, &big_fr, rec) && umber_finish(g, rec));
        if (k == 0) {
            assert(rec->instances > 2500);
            compact_n = rec->instances - RFULL;
            assert(compact_n * 32u > 65536u); /* Grew compact buffer past initial 64 KiB allocation. */
            expected_cold = compact_n * 32u + (uint64_t)RFULL * sizeof(umber_instance);
            assert(expected_cold * 4u < (uint64_t)rec->instances * sizeof(umber_instance)); /* >75% reduction. */
        }
        assert(rec->instance_bytes == (k < fif ? expected_cold : 0u));
        if (k >= fif) {
            assert(rec->bytes_uploaded == 0u);
        }
    }
    /* Mutate ONLY a full rounded rect -> only full buffer uploads; compact buffer stays 0 B! */
    big[nb - 1].colour = RGBA(90, 220, 120, 255);
    for (int k = 0; k < fif + 1; k++) {
        assert(umber_draw(g, t, &big_fr, rec) && umber_finish(g, rec));
        assert(rec->instance_bytes == (k < fif ? (uint64_t)RFULL * sizeof(umber_instance) : 0u));
    }
    /* Mutate ONLY a compact rect -> only compact buffer uploads; full buffer stays 0 B! */
    big[0].colour = RGBA(220, 80, 190, 255);
    for (int k = 0; k < fif + 1; k++) {
        assert(umber_draw(g, t, &big_fr, rec) && umber_finish(g, rec));
        assert(rec->instance_bytes == (k < fif ? compact_n * 32u : 0u));
    }

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    if (test_profile == NATIVE) {
        double pct_red = 100.0 * (1.0 - (double)expected_cold / ((double)(compact_n + RFULL) * sizeof(umber_instance)));
        printf("witness p2b_compact_instances: max_diff=0 inst=%llu cold=%lluB (-%.1f%%) warm=0B "
               "full_only=%lluB compact_only=%lluB OK\n",
               (unsigned long long)(compact_n + RFULL), (unsigned long long)expected_cold, pct_red,
               (unsigned long long)((uint64_t)RFULL * sizeof(umber_instance)), (unsigned long long)(compact_n * 32u));
    }

    free(lines);
    free(big);
    free(mix_px);
    free(card_px);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_material_rim_softness(const char *font) {
    enum { W = 192, H = 192 };
    const size_t bytes = (size_t)W * H * 4;
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 2,
                                 .cpu = test_profile == NATIVE,
                                 .cpu_lenses = true,
                                 .get_instance_proc_addr = test_vk_proc,
                                 .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_face face = {.path = font, .weight = 400, .family = 0};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_LENSES | UMBER_RECORD_PASSES | UMBER_RECORD_ELEMENTS);
    umber_record *rec = calloc(1, sizeof *rec);
    uint8_t *base_px = malloc(bytes);
    uint8_t *gpu_px = malloc(bytes);
    uint8_t *gpu_zero = malloc(bytes);
    uint8_t *ref_px = malloc(bytes);
    assert(rec && base_px && gpu_px && gpu_zero && ref_px);

    /* Crisp vivid striped backdrop (vertical + horizontal neighbours) so 2D softness is testable. */
    corpus_rect bg[16];
    int bg_n = 0;
    for (int i = 0; i < 8; i++) {
        uint32_t col = (i & 1) ? RGBA(238, 32, 210, 255) : RGBA(24, 198, 72, 255);
        bg[bg_n++] = (corpus_rect){i * 24, 0, 24, 192, col, false};
    }
    for (int j = 0; j < 4; j++) {
        uint32_t col = (j & 1) ? RGBA(250, 200, 24, 255) : RGBA(24, 96, 245, 255);
        bg[bg_n++] = (corpus_rect){0, j * 48 + 8, 192, 12, col, false};
    }
    const uint32_t clear = RGBA(18, 22, 32, 255);
    render_rects_cpu(W, H, clear, bg, bg_n, base_px);

    struct {
        const char *name;
        float frost;
        float soft;
        float scatter;
        float angle;
        float waist;
        float span;
        uint32_t flags;
        bool reduced;
    } cases[] = {
        {"clear_s0", 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, false},
        {"clear_s16", 0.0f, 16.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, false},
        {"clear_s48", 0.0f, 48.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0, false},
        {"frost8_s32", 8.0f, 32.0f, 2.0f, 0.0f, 0.0f, 0.0f, 0, false},
        {"exact_s32", 0.0f, 32.0f, 0.0f, 0.0f, 0.0f, 0.0f, UMBER_MATERIAL_FLAG_EXACT, false},
        {"mitred_s24", 0.0f, 24.0f, 3.0f, 0.0f, 0.0f, 0.0f, UMBER_MATERIAL_FLAG_MITRED_CORNERS, false},
        {"turned_s24", 0.0f, 24.0f, 2.0f, 35.0f, 0.0f, 0.0f, 0, false},
        {"folded_s24", 0.0f, 24.0f, 2.0f, 0.0f, 10.0f, 24.0f, 0, false},
        {"reduced_s32", 0.0f, 32.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, true},
    };

    int worst_diff = 0;
    for (size_t ci = 0; ci < sizeof cases / sizeof *cases; ci++) {
        umber_glass_mode(g, cases[ci].reduced ? UMBER_GLASS_REDUCED : UMBER_GLASS_FULL);
        umber_faults(g, UMBER_FAULT_UNDITHERED);

        umber_material m = umber_default_material();
        m.transmission = 1.0f;
        m.frost = cases[ci].frost;
        m.refraction = -12.0f;
        m.rim_band = 24.0f;
        m.rim_curve = 0.5f;
        m.rim_scatter = cases[ci].scatter;
        m.rim_softness = cases[ci].soft;
        m.ior = 1.0f;
        m.studio_gain = 0.0f;
        m.flags = cases[ci].flags;
        if (cases[ci].flags & UMBER_MATERIAL_FLAG_EXACT) {
            m.frost_space = UMBER_FROST_EXACT;
        }

        umber_material_placement pl = umber_default_placement(0);
        pl.backdrop = 0;
        if (cases[ci].waist > 0.0f) {
            pl.fold = 96.0f;
            pl.waist = cases[ci].waist;
            pl.span = cases[ci].span;
        }

        umber_command cmds[20];
        uint32_t cn = 0;
        for (int i = 0; i < bg_n; i++) {
            cmds[cn++] = (umber_command){
                .kind = UMBER_FILL, .element = (uint32_t)(i + 1), .x = (float)bg[i].x, .y = (float)bg[i].y,
                .w = (float)bg[i].w, .h = (float)bg[i].h, .colour = bg[i].colour,
            };
        }
        bool turned = cases[ci].angle != 0.0f;
        if (turned) {
            cmds[cn++] = (umber_command){
                .kind = UMBER_TURN, .element = 99, .x = 40.0f, .y = 40.0f, .w = 112.0f, .h = 112.0f,
                .p = {cases[ci].angle}, .ref = 1,
            };
        }
        uint32_t mat_idx = cn;
        float r = (cases[ci].flags & UMBER_MATERIAL_FLAG_MITRED_CORNERS) ? 4.0f : 24.0f;
        cmds[cn++] = (umber_command){
            .kind = UMBER_MATERIAL, .element = 100, .x = 40.0f, .y = 40.0f, .w = 112.0f, .h = 112.0f,
            .radii = {r, r, r, r},  .ref = 0,
        };
        pl.backdrop = turned ? mat_idx - 1 : mat_idx;
        umber_frame fr = {
            .commands = cmds, .count = cn, .clear = clear, .materials = &m, .material_count = 1, .placements = &pl,
            .placement_count = 1,
        };

        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) == 1 && umber_finish(g, rec) == 1);
        assert(umber_target_read(t, gpu_px, bytes) == 1);
        assert(rec->lenses == 1 && rec->lens_fallbacks == 0);
        if (ci == 0) {
            memcpy(gpu_zero, gpu_px, bytes);
        }
        if (ci == 1 || ci == 2) {
            /* Interior pixels stay bit-exact sharp at frost == 0 even when rim_softness is 16 or 48. */
            for (int y = 76; y < 116; y++) {
                for (int x = 76; x < 116; x++) {
                    size_t off = (size_t)(y * W + x) * 4;
                    assert(memcmp(&gpu_zero[off], &gpu_px[off], 4) == 0);
                }
            }
        }

        memcpy(ref_px, base_px, bytes);
        umber_ref_material rm = to_ref_material(&m, false);
        umber_ref_placement rp = to_ref_placement(&cmds[mat_idx], &pl, W, H, false);
        if (turned) {
            rp.turned = true;
            rp.turn_angle = cases[ci].angle;
            rp.turn_pivot[0] = 96.0f;
            rp.turn_pivot[1] = 96.0f;
        }
        assert(umber_ref_composite_rgba8(ref_px, W, H, NULL, &rm, NULL, &rp, cases[ci].reduced) == 1);
        int max_d = 0;
        for (size_t i = 0; i < bytes; i++) {
            int d = abs((int)gpu_px[i] - (int)ref_px[i]);
            if (d > max_d) {
                max_d = d;
            }
        }
        if (max_d > worst_diff) {
            worst_diff = max_d;
        }
        assert(max_d <= 2);

        /* Verify inspector JSON exposes rim_softness and pill renders cleanly on clear_s16. */
        if (ci == 1) {
            umber_inspector *ins = umber_inspector_open(g, 0, 1.0f);
            assert(ins != NULL && umber_overlay(g, umber_inspector_draw, ins) == 1);
            assert(umber_draw(g, t, &fr, rec) == 1 && umber_finish(g, rec) == 1);
            char ijson[1 << 16];
            size_t ilen = umber_inspector_json(ins, ijson, sizeof ijson);
            assert(ilen > 40 && ilen < sizeof ijson && strstr(ijson, "\"rim_softness\":16") != NULL);
            assert(umber_overlay(g, NULL, NULL) == 1);
            umber_inspector_close(ins);
        }
    }

    /* Sanitization (NaN, negative, -Inf) and UMBER_FAULT_UNBLURRED match rim_softness == 0 byte-for-byte. */
    umber_glass_mode(g, UMBER_GLASS_FULL);
    const float bad_vals[3] = {-5.0f, NAN, -INFINITY};
    for (int bi = 0; bi < 4; bi++) {
        umber_faults(g, UMBER_FAULT_UNDITHERED | (bi == 3 ? UMBER_FAULT_UNBLURRED : 0u));
        umber_material m = umber_default_material();
        m.transmission = 1.0f;
        m.refraction = -12.0f;
        m.rim_band = 24.0f;
        m.rim_curve = 0.5f;
        m.rim_softness = bi < 3 ? bad_vals[bi] : 32.0f;
        m.ior = 1.0f;
        m.studio_gain = 0.0f;
        umber_material_placement pl = umber_default_placement(0);
        umber_command cmds[16];
        for (int i = 0; i < bg_n; i++) {
            cmds[i] = (umber_command){
                .kind = UMBER_FILL, .element = (uint32_t)(i + 1), .x = (float)bg[i].x, .y = (float)bg[i].y,
                .w = (float)bg[i].w, .h = (float)bg[i].h, .colour = bg[i].colour,
            };
        }
        cmds[bg_n] = (umber_command){
            .kind = UMBER_MATERIAL, .element = 100, .x = 40.0f, .y = 40.0f, .w = 112.0f, .h = 112.0f,
            .radii = {24.0f, 24.0f, 24.0f, 24.0f}, .ref = 0,
        };
        pl.backdrop = (uint32_t)bg_n;
        umber_frame fr = {
            .commands = cmds, .count = (uint32_t)(bg_n + 1), .clear = clear, .materials = &m, .material_count = 1,
            .placements = &pl, .placement_count = 1,
        };
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) == 1 && umber_finish(g, rec) == 1);
        assert(umber_target_read(t, gpu_px, bytes) == 1);
        assert(memcmp(gpu_px, gpu_zero, bytes) == 0);
    }

    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);
    if (test_profile == NATIVE) {
        printf("material_rim_softness (%s): max_ref_diff=%d LSB OK\n",
               test_profile == NOTE_10 ? "note10" : "vk13", worst_diff);
    }
    umber_forget_record(g, rec);
    free(rec);
    free(base_px);
    free(gpu_px);
    free(gpu_zero);
    free(ref_px);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_screen_space_backdrops(void) {
    enum { W = 192, H = 128 };
    const size_t bytes = (size_t)W * (size_t)H * 4;
    char why[256] = "";
    umber_vulkan_options opts = {.frames_in_flight = 1,
                                 .cpu = test_profile == NATIVE,
                                 .cpu_lenses = true,
                                 .get_instance_proc_addr = test_vk_proc,
                                 .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_LENSES | UMBER_RECORD_KINDS | UMBER_RECORD_PASSES);
    umber_faults(g, UMBER_FAULT_UNDITHERED);

    umber_record *rec = calloc(1, sizeof *rec);
    uint8_t *px_a = calloc(bytes, 1);
    uint8_t *px_b = calloc(bytes, 1);
    uint8_t *px_c = calloc(bytes, 1);
    assert(rec && px_a && px_b && px_c);

    umber_material glass = umber_default_material();
    glass.studio_gain = 0.0f;
    glass.transmission = 1.0f;
    glass.frost = 2.0f;
    glass.frost_space = UMBER_FROST_EXACT;
    glass.refraction = -12.0f;
    glass.rim_band = 14.0f;
    glass.rim_scatter = 2.0f;
    glass.tint[3] = 0.0f;

    /* 1 & 4 & 10. Order independence, prefix fast-path parity, and negative control fault. */
    umber_material_placement pl_screen = umber_default_placement(0);
    pl_screen.backdrop = UMBER_BACKDROP_SCREEN;
    umber_material_placement pl_legacy_before = umber_default_placement(0);
    pl_legacy_before.backdrop = 2; /* captures bg + row */
    umber_material_placement pl_legacy_fault = umber_default_placement(0);
    pl_legacy_fault.backdrop = 1; /* negative control: misses later row */

    umber_command cmds_before[] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(16, 20, 28, 255), .plane = 0},
        {.kind = UMBER_FILL, .element = 2, .x = 104, .y = 20, .w = 60, .h = 88, .colour = RGBA(240, 60, 20, 255), .plane = 0},
        {.kind = UMBER_MATERIAL, .element = 3, .x = 24, .y = 24, .w = 80, .h = 80, .radii = {12, 12, 12, 12}, .ref = 0, .plane = 1},
    };
    umber_command cmds_after[] = {
        cmds_before[0],
        cmds_before[2],
        cmds_before[1],
    };
    umber_frame fr_legacy = {.commands = cmds_before, .count = 3, .clear = RGBA(0, 0, 0, 255),
                             .materials = &glass, .material_count = 1, .placements = &pl_legacy_before, .placement_count = 1};
    umber_frame fr_prefix = {.commands = cmds_before, .count = 3, .clear = RGBA(0, 0, 0, 255),
                             .materials = &glass, .material_count = 1, .placements = &pl_screen, .placement_count = 1};
    umber_frame fr_side = {.commands = cmds_after, .count = 3, .clear = RGBA(0, 0, 0, 255),
                           .materials = &glass, .material_count = 1, .placements = &pl_screen, .placement_count = 1};
    umber_frame fr_fault = {.commands = cmds_after, .count = 3, .clear = RGBA(0, 0, 0, 255),
                            .materials = &glass, .material_count = 1, .placements = &pl_legacy_fault, .placement_count = 1};

    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_legacy, rec) && umber_finish(g, rec) && umber_target_read(t, px_a, bytes));
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_prefix, rec) && umber_finish(g, rec) && umber_target_read(t, px_b, bytes));
    assert(rec->backdrop_passes == 0 && rec->backdrop_instances == 0);
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].outcome == UMBER_LENS_GLASS && rec->lens_rows[0].backdrop == 2);
    assert(memcmp(px_a, px_b, bytes) == 0);
    char json[8192];
    size_t jlen = umber_record_json(rec, json, sizeof json);
    assert(jlen < sizeof json && strstr(json, "\"backdrop_passes\":0,\"backdrop_instances\":0") != NULL);

    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_side, rec) && umber_finish(g, rec) && umber_target_read(t, px_c, bytes));
    assert(rec->backdrop_passes == 1 && rec->backdrop_instances >= 1 && rec->pass_breaks == 0);
    assert(rec->lens_row_count == 1 && rec->lens_rows[0].backdrop == UMBER_BACKDROP_SCREEN);
    /* Right rim of glass (x=96..103, y=40..88) reflects later red row identically to prefix order. */
    for (int y = 36; y < 92; y++) {
        for (int x = 28; x < 103; x++) {
            assert(memcmp(px(px_b, W, x, y), px(px_c, W, x, y), 4) == 0);
        }
    }
    /* Negative control: reading from main target before the later row misses the red rim reflection. */
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_fault, rec) && umber_finish(g, rec) && umber_target_read(t, px_a, bytes));
    int max_fault_diff = 0;
    for (int y = 40; y < 88; y++) {
        for (int x = 90; x < 103; x++) {
            int dr = abs((int)px(px_c, W, x, y)[0] - (int)px(px_a, W, x, y)[0]);
            if (dr > max_fault_diff) {
                max_fault_diff = dr;
            }
        }
    }
    assert(max_fault_diff > 40);

    /* 2. Same-plane child excluded from G1, while higher-plane G2 sees both G1 (demoted) and the child. */
    umber_material_placement pl_two[2] = {pl_screen, pl_screen};
    umber_command cmds_planes[] = {
        {.kind = UMBER_FILL, .element = 10, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(12, 16, 20, 255), .plane = 0},
        {.kind = UMBER_MATERIAL, .element = 11, .x = 20, .y = 20, .w = 80, .h = 80, .radii = {8, 8, 8, 8}, .ref = 0, .plane = 1},
        {.kind = UMBER_FILL, .element = 12, .x = 102, .y = 28, .w = 32, .h = 64, .colour = RGBA(0, 240, 240, 255), .plane = 1},
        {.kind = UMBER_MATERIAL, .element = 13, .x = 92, .y = 24, .w = 64, .h = 72, .radii = {8, 8, 8, 8}, .ref = 1, .plane = 2},
    };
    umber_frame fr_planes = {.commands = cmds_planes, .count = 4, .clear = RGBA(0, 0, 0, 255),
                             .materials = &glass, .material_count = 1, .placements = pl_two, .placement_count = 2};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_planes, rec) && umber_finish(g, rec) && umber_target_read(t, px_a, bytes));
    /* A trailing plane-0 fill puts G2 off the prefix fast-path, forcing iterative demotion of G1 too. */
    umber_command cmds_demote[] = {
        cmds_planes[0],
        cmds_planes[1],
        cmds_planes[2],
        cmds_planes[3],
        {.kind = UMBER_FILL, .element = 14, .x = 164, .y = 10, .w = 20, .h = 20, .colour = RGBA(240, 240, 0, 255), .plane = 0},
    };
    umber_frame fr_demote = {.commands = cmds_demote, .count = 5, .clear = RGBA(0, 0, 0, 255),
                             .materials = &glass, .material_count = 1, .placements = pl_two, .placement_count = 2};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_demote, rec) && umber_finish(g, rec) && umber_target_read(t, px_b, bytes));
    assert(rec->backdrop_passes == 2 && rec->pass_breaks == 0);
    assert(rec->lens_rows[0].backdrop == UMBER_BACKDROP_SCREEN && rec->lens_rows[1].backdrop == UMBER_BACKDROP_SCREEN);
    /* G1 right rim (x=88, y=60) must NOT reflect cyan same-plane child; G2 interior (x=116, y=60) MUST show cyan. */
    assert(px(px_b, W, 88, 60)[1] < 40 && px(px_b, W, 88, 60)[2] < 45);
    assert(px(px_b, W, 116, 60)[1] > 180 && px(px_b, W, 116, 60)[2] > 180);

    /* 3. UMBER_UNREFLECTED opt-out, reserved reflect values (32..254), and reflect_sources masks. */
    umber_material clear_glass = glass;
    clear_glass.frost = 0.0f;
    clear_glass.refraction = 0.0f;
    clear_glass.rim_band = 0.0f;
    umber_material_placement pl_groups[3] = {pl_screen, pl_screen, pl_screen};
    pl_groups[0].reflect_sources = 1u << 0;
    pl_groups[1].reflect_sources = 1u << 1;
    pl_groups[2].reflect_sources = 0u; /* all reflectable groups */
    umber_command cmds_groups[] = {
        {.kind = UMBER_FILL, .element = 20, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(10, 10, 10, 255), .plane = 0, .reflect = UMBER_UNREFLECTED},
        {.kind = UMBER_FILL, .element = 21, .x = 8, .y = 8, .w = 48, .h = 48, .colour = RGBA(240, 20, 20, 255), .plane = 0, .reflect = UMBER_UNREFLECTED},
        {.kind = UMBER_FILL, .element = 22, .x = 8, .y = 8, .w = 48, .h = 48, .colour = RGBA(20, 240, 20, 255), .plane = 0, .reflect = 42},
        {.kind = UMBER_FILL, .element = 23, .x = 64, .y = 8, .w = 48, .h = 48, .colour = RGBA(20, 220, 40, 255), .plane = 0, .reflect = 0},
        {.kind = UMBER_FILL, .element = 24, .x = 64, .y = 8, .w = 48, .h = 48, .colour = RGBA(20, 40, 220, 255), .plane = 0, .reflect = 1},
        {.kind = UMBER_MATERIAL, .element = 25, .x = 8, .y = 8, .w = 48, .h = 48, .ref = 2, .plane = 1},
        {.kind = UMBER_MATERIAL, .element = 26, .x = 64, .y = 8, .w = 48, .h = 48, .ref = 0, .plane = 1},
        {.kind = UMBER_MATERIAL, .element = 27, .x = 64, .y = 64, .w = 48, .h = 48, .ref = 1, .plane = 1},
        {.kind = UMBER_FILL, .element = 28, .x = 64, .y = 64, .w = 48, .h = 48, .colour = RGBA(20, 40, 220, 255), .plane = 0, .reflect = 1},
    };
    umber_frame fr_groups = {.commands = cmds_groups, .count = 9, .clear = RGBA(30, 30, 30, 255),
                             .materials = &clear_glass, .material_count = 1, .placements = pl_groups, .placement_count = 3};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_groups, rec) && umber_finish(g, rec) && umber_target_read(t, px_a, bytes));
    /* Glass at (8,8) sees neither UMBER_UNREFLECTED red nor reserved-42 green -> sees scratch clear (30,30,30). */
    assert(abs((int)px(px_a, W, 32, 32)[0] - 30) <= 1 && abs((int)px(px_a, W, 32, 32)[1] - 30) <= 1);
    /* Glass at (64,8) has reflect_sources = group 0 -> sees green (20,220,40), NOT group-1 blue! */
    assert(px(px_a, W, 88, 32)[1] > 200 && px(px_a, W, 88, 32)[2] < 60);
    /* Glass at (64,64) has reflect_sources = group 1 -> sees later group-1 blue (20,40,220)! */
    assert(px(px_a, W, 88, 88)[2] > 200 && px(px_a, W, 88, 88)[1] < 60);

    /* 5. Elevated glass shadow excluded from own backdrop and visible to higher-plane glass. */
    umber_material elev_glass = clear_glass;
    elev_glass.elevation = 8.0f;
    umber_studio st_dark = umber_default_studio();
    st_dark.shadow_dir[0] = 2.0f;
    st_dark.shadow_dir[1] = 0.0f;
    st_dark.shadow_blur_scale = 0.5f;
    st_dark.shadow_alpha = 0.8f;
    umber_studio st_none = st_dark;
    st_none.shadow_alpha = 0.0f;
    umber_command cmds_shadow[] = {
        {.kind = UMBER_FILL, .element = 30, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(240, 240, 240, 255), .plane = 0},
        {.kind = UMBER_MATERIAL, .element = 31, .x = 20, .y = 20, .w = 48, .h = 48, .ref = 0, .plane = 1},
        {.kind = UMBER_MATERIAL, .element = 32, .x = 70, .y = 20, .w = 24, .h = 48, .ref = 1, .plane = 2},
        {.kind = UMBER_FILL, .element = 33, .x = 150, .y = 20, .w = 20, .h = 20, .colour = RGBA(240, 240, 240, 255), .plane = 0},
    };
    umber_frame fr_sh_on = {.commands = cmds_shadow, .count = 4, .clear = RGBA(240, 240, 240, 255),
                            .materials = &elev_glass, .material_count = 1, .placements = pl_two, .placement_count = 2, .studio = &st_dark};
    umber_frame fr_sh_off = fr_sh_on;
    fr_sh_off.studio = &st_none;
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_sh_on, rec) && umber_finish(g, rec) && umber_target_read(t, px_a, bytes));
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_sh_off, rec) && umber_finish(g, rec) && umber_target_read(t, px_b, bytes));
    /* G1 interior at (56, 44) overlaps its own right-shifted shadow (x=36..84), yet G1's backdrop excludes it! */
    assert(memcmp(px(px_a, W, 56, 44), px(px_b, W, 56, 44), 4) == 0);
    /* G2 at plane 2 over (76, 44) sees G1's shadow darkened cleanly. */
    assert(px(px_a, W, 76, 44)[0] + 80 < px(px_b, W, 76, 44)[0]);

    /* 6. UMBER_PUNCH see-through parity in scratch B vs main target. */
    umber_command cmds_punch_prefix[] = {
        {.kind = UMBER_FILL, .element = 40, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(220, 40, 40, 255), .plane = 0},
        {.kind = UMBER_PUNCH, .element = 41, .x = 40, .y = 32, .w = 40, .h = 40, .colour = UINT32_MAX, .plane = 0},
        {.kind = UMBER_MATERIAL, .element = 42, .x = 24, .y = 20, .w = 72, .h = 64, .ref = 0, .plane = 1},
    };
    umber_command cmds_punch_side[] = {cmds_punch_prefix[0], cmds_punch_prefix[2], cmds_punch_prefix[1]};
    umber_frame fr_pp = {.commands = cmds_punch_prefix, .count = 3, .clear = RGBA(0, 0, 0, 0),
                         .materials = &clear_glass, .material_count = 1, .placements = &pl_screen, .placement_count = 1};
    umber_frame fr_ps = {.commands = cmds_punch_side, .count = 3, .clear = RGBA(0, 0, 0, 0),
                         .materials = &clear_glass, .material_count = 1, .placements = &pl_screen, .placement_count = 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_pp, rec) && umber_finish(g, rec) && umber_target_read(t, px_a, bytes));
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_ps, rec) && umber_finish(g, rec) && umber_target_read(t, px_b, bytes));
    assert(rec->backdrop_passes == 1);
    for (int y = 24; y < 80; y++) {
        for (int x = 28; x < 92; x++) {
            assert(memcmp(px(px_a, W, x, y), px(px_b, W, x, y), 4) == 0);
        }
    }
    assert(px(px_b, W, 60, 52)[3] == 0);

    /* 7. Clear-fold fill honoured when reflected and falls back to frame.clear when unreflected. */
    umber_command cmds_cf_ref[] = {
        {.kind = UMBER_FILL, .element = 50, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(220, 40, 20, 255), .plane = 0, .reflect = 0},
        {.kind = UMBER_MATERIAL, .element = 51, .x = 20, .y = 20, .w = 48, .h = 48, .ref = 0, .plane = 1},
        {.kind = UMBER_FILL, .element = 52, .x = 140, .y = 20, .w = 24, .h = 24, .colour = RGBA(20, 220, 40, 255), .plane = 0},
    };
    umber_command cmds_cf_unref[] = {cmds_cf_ref[0], cmds_cf_ref[1], cmds_cf_ref[2]};
    cmds_cf_unref[0].reflect = UMBER_UNREFLECTED;
    umber_frame fr_cfr = {.commands = cmds_cf_ref, .count = 3, .clear = RGBA(20, 40, 220, 255),
                          .materials = &clear_glass, .material_count = 1, .placements = &pl_screen, .placement_count = 1};
    umber_frame fr_cfu = {.commands = cmds_cf_unref, .count = 3, .clear = RGBA(20, 40, 220, 255),
                          .materials = &clear_glass, .material_count = 1, .placements = &pl_screen, .placement_count = 1};
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_cfr, rec) && umber_finish(g, rec) && umber_target_read(t, px_a, bytes));
    assert(px(px_a, W, 40, 40)[0] > 200 && px(px_a, W, 40, 40)[2] < 40);
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_cfu, rec) && umber_finish(g, rec) && umber_target_read(t, px_b, bytes));
    assert(px(px_b, W, 40, 40)[2] > 200 && px(px_b, W, 40, 40)[0] < 40);
    assert(px(px_b, W, 100, 100)[0] > 200 && px(px_b, W, 100, 100)[2] < 40);

    /* 8. UMBER_OPT_NO_COALESCE pixel parity (1 coalesced side block vs 2 separate blocks). */
    umber_command cmds_coal[] = {
        {.kind = UMBER_FILL, .element = 60, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(18, 24, 34, 255), .plane = 0},
        {.kind = UMBER_MATERIAL, .element = 61, .x = 16, .y = 20, .w = 56, .h = 80, .radii = {10, 10, 10, 10}, .ref = 0, .plane = 1},
        {.kind = UMBER_MATERIAL, .element = 62, .x = 112, .y = 20, .w = 56, .h = 80, .radii = {10, 10, 10, 10}, .ref = 1, .plane = 1},
        {.kind = UMBER_FILL, .element = 63, .x = 76, .y = 24, .w = 32, .h = 72, .colour = RGBA(240, 160, 20, 255), .plane = 0},
    };
    umber_frame fr_coal = {.commands = cmds_coal, .count = 4, .clear = RGBA(0, 0, 0, 255),
                           .materials = &glass, .material_count = 1, .placements = pl_two, .placement_count = 2};
    umber_optimizer(g, 0);
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_coal, rec) && umber_finish(g, rec) && umber_target_read(t, px_a, bytes));
    assert(rec->backdrop_passes == 1 && rec->lenses == 2);
    umber_optimizer(g, UMBER_OPT_NO_COALESCE);
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_coal, rec) && umber_finish(g, rec) && umber_target_read(t, px_b, bytes));
    assert(rec->backdrop_passes == 2 && rec->lenses == 2);
    assert(memcmp(px_a, px_b, bytes) == 0);
    umber_optimizer(g, 0);

    /* 9. umber_prepare + target resize with screen-space compose block. */
    assert(umber_prepare(g, &fr_coal));
    assert(umber_target_resize(t, 224, 144));
    uint8_t *px_rs = calloc(224u * 144u * 4u, 1);
    assert(px_rs != NULL);
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr_coal, rec) && umber_finish(g, rec) && umber_target_read(t, px_rs, 224u * 144u * 4u));
    assert(rec->backdrop_passes == 1 && rec->lenses == 2);
    free(px_rs);
    assert(umber_target_resize(t, W, H));

    /* 11. Folded-SDF GPU vs umber_ref parity across smooth (guards active) and steep folds. */
    const float fold_cases[2][3] = {
        {64.0f, 8.0f, 32.0f},  /* smooth: waist/span = 0.25 (span + Lipschitz + peak-skip active) */
        {64.0f, 22.0f, 10.0f}, /* steep: waist/span = 2.2 (peak root + scalar FoldedCrit selector) */
    };
    umber_material fold_mat = glass;
    fold_mat.frost = 0.0f;
    fold_mat.refraction = -6.0f;
    fold_mat.rim_band = 10.0f;
    fold_mat.rim_scatter = 1.0f;
    umber_ref_material ref_mat = umber_ref_default_material();
    ref_mat.studio_gain = 0.0f;
    ref_mat.transmission = 1.0f;
    ref_mat.frost = 0.0f;
    ref_mat.frost_space = UMBER_REF_FROST_EXACT;
    ref_mat.refraction = -6.0f;
    ref_mat.rim_band = 10.0f;
    ref_mat.rim_scatter = 1.0f;
    ref_mat.tint[3] = 0.0f;
    ref_mat.dither = 0.0f;
    umber_ref_studio ref_studio = umber_ref_default_studio();
    for (int ci = 0; ci < 2; ci++) {
        umber_material_placement fp = umber_default_placement(0);
        fp.backdrop = UMBER_BACKDROP_SCREEN;
        fp.fold = fold_cases[ci][0];
        fp.waist = fold_cases[ci][1];
        fp.span = fold_cases[ci][2];
        umber_command fbg[] = {
            {.kind = UMBER_FILL, .element = 70, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(24, 32, 48, 255), .plane = 0},
            {.kind = UMBER_FILL, .element = 71, .x = 12, .y = 12, .w = 168, .h = 104, .colour = RGBA(180, 70, 90, 255), .plane = 0},
            {.kind = UMBER_FILL, .element = 73, .x = 40, .y = 48, .w = 112, .h = 32, .colour = RGBA(40, 210, 190, 255), .plane = 0},
        };
        umber_command fcmds[] = {
            fbg[0],
            fbg[1],
            fbg[2],
            {.kind = UMBER_MATERIAL, .element = 72, .x = 40, .y = 16, .w = 112, .h = 96, .radii = {14, 14, 14, 14}, .ref = 0, .plane = 1},
        };
        umber_frame fbg_fr = {.commands = fbg, .count = 3, .clear = RGBA(0, 0, 0, 255)};
        umber_frame f_fr = {.commands = fcmds, .count = 4, .clear = RGBA(0, 0, 0, 255),
                            .materials = &fold_mat, .material_count = 1, .placements = &fp, .placement_count = 1};
        umber_target_capture(t);
        assert(umber_draw(g, t, &fbg_fr, rec) && umber_finish(g, rec) && umber_target_read(t, px_a, bytes));
        umber_target_capture(t);
        assert(umber_draw(g, t, &f_fr, rec) && umber_finish(g, rec) && umber_target_read(t, px_b, bytes));
        umber_ref_placement rp = {
            .box = {40, 16, 112, 96},
            .radii = {14, 14, 14, 14},
            .fold = fp.fold,
            .waist = fp.waist,
            .span = fp.span,
            .opacity = 1.0f,
            .viewport = {W, H},
        };
        memcpy(px_c, px_a, bytes);
        assert(umber_ref_composite_rgba8(px_c, W, H, px_a, &ref_mat, &ref_studio, &rp, false) == 1);
        int worst = 0;
        for (size_t i = 0; i < bytes; i++) {
            int d = abs((int)px_b[i] - (int)px_c[i]);
            if (d > worst) {
                worst = d;
            }
        }
        assert(worst <= 1);
    }

    uint32_t errs = 0, warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    assert(errs == 0 && warns == 0);
    printf("screen_space_backdrops (%s): OK\n", test_profile == NOTE_10 ? "vk11" : "vk13");
    umber_forget_record(g, rec);
    free(rec);
    free(px_a);
    free(px_b);
    free(px_c);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static int count_named_pass(const umber_record *rec, const char *name) {
    int n = 0;
    for (uint32_t i = 0; i < rec->pass_count; i++) {
        if (strcmp(rec->passes[i].name, name) == 0) {
            n++;
        }
    }
    return n;
}

static void draw_and_read(umber *g, umber_target *t, const umber_frame *fr, umber_record *rec, uint8_t *out,
                          size_t bytes) {
    umber_target_capture(t);
    assert(umber_draw(g, t, fr, rec) == 1 && umber_finish(g, rec) == 1 && umber_target_read(t, out, bytes) == 1);
}

static void test_temporal_screen_and_partial(umber *g, umber_target *t, umber *ref_g, umber_target *ref_t,
                                             umber_record *rec, umber_record *ref_rec, uint8_t *got, uint8_t *want) {
    enum { W = 256, H = 128 };
    const size_t bytes = (size_t)W * (size_t)H * 4;
    uint8_t img_a[16 * 16 * 4], img_b[16 * 16 * 4];
    for (size_t i = 0; i < 16 * 16; i++) {
        img_a[4 * i + 0] = 220;
        img_a[4 * i + 1] = 40;
        img_a[4 * i + 2] = 60;
        img_a[4 * i + 3] = 255;
        img_b[4 * i + 0] = 30;
        img_b[4 * i + 1] = 210;
        img_b[4 * i + 2] = 240;
        img_b[4 * i + 3] = 255;
    }
    assert(umber_image(g, 1, 16, 16, img_a) == 1 && umber_image(ref_g, 1, 16, 16, img_a) == 1);

    umber_material glass = umber_default_material();
    glass.transmission = 1.0f;
    glass.frost = 6.0f;
    glass.frost_space = UMBER_FROST_EXACT;
    glass.refraction = -10.0f;
    glass.rim_band = 10.0f;
    glass.rim_scatter = 2.0f;
    glass.tint[0] = 0.9f;
    glass.tint[1] = 0.95f;
    glass.tint[2] = 1.0f;
    glass.tint[3] = 0.14f;
    umber_material_placement pls[2] = {umber_default_placement(0), umber_default_placement(0)};
    pls[0].backdrop = UMBER_BACKDROP_SCREEN;
    pls[1].backdrop = UMBER_BACKDROP_SCREEN;
    const char *txt_a = "Hello glass";
    const char *txt_b = "Quartz Z9!";
    umber_command cmds[] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(18, 22, 30, 255), .plane = 0},
        {.kind = UMBER_MATERIAL,
         .element = 2,
         .x = 12,
         .y = 16,
         .w = 96,
         .h = 92,
         .radii = {10, 10, 10, 10},
         .ref = 0,
         .plane = 1},
        {.kind = UMBER_MATERIAL,
         .element = 3,
         .x = 148,
         .y = 16,
         .w = 96,
         .h = 92,
         .radii = {10, 10, 10, 10},
         .ref = 1,
         .plane = 1},
        {.kind = UMBER_FILL,
         .element = 4,
         .x = 24,
         .y = 28,
         .w = 40,
         .h = 40,
         .colour = RGBA(240, 80, 30, 255),
         .plane = 0},
        {.kind = UMBER_IMAGE,
         .element = 5,
         .x = 64,
         .y = 54,
         .w = 32,
         .h = 32,
         .colour = UINT32_MAX,
         .ref = 1,
         .plane = 0},
        {.kind = UMBER_TEXT,
         .element = 6,
         .x = 18,
         .y = 82,
         .w = 88,
         .h = 20,
         .colour = RGBA(240, 240, 255, 255),
         .p = {14.0f, 400.0f, 0.0f},
         .length = (uint32_t)strlen(txt_a),
         .text = txt_a,
         .plane = 0},
        {.kind = UMBER_FILL,
         .element = 7,
         .x = 164,
         .y = 32,
         .w = 56,
         .h = 56,
         .colour = RGBA(40, 210, 120, 255),
         .plane = 0},
        {.kind = UMBER_FILL,
         .element = 8,
         .x = 28,
         .y = 24,
         .w = 20,
         .h = 12,
         .colour = RGBA(250, 220, 60, 255),
         .plane = 2},
    };
    umber_frame fr = {.commands = cmds,
                      .count = (uint32_t)(sizeof cmds / sizeof *cmds),
                      .clear = RGBA(0, 0, 0, 255),
                      .materials = &glass,
                      .material_count = 1,
                      .placements = pls,
                      .placement_count = 2};

    /* 1. Static identical frames across 2-slot ring: 0 uploads & 0 backdrop/lens passes once both slots warm. */
    draw_and_read(ref_g, ref_t, &fr, ref_rec, want, bytes);
    for (int f = 0; f < 4; f++) {
        draw_and_read(g, t, &fr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
        if (f >= 2) {
            assert(rec->bytes_uploaded == 0 && rec->instance_bytes == 0 && rec->material_bytes == 0 &&
                   rec->glyph_bytes == 0);
            assert(rec->atlas_misses == 0 && rec->runs_shaped == 0 && rec->atlas_hits > 0 && rec->run_hits > 0);
            assert(count_named_pass(rec, "backdrop") == 0 && count_named_pass(rec, "lens-down") == 0 &&
                   count_named_pass(rec, "lens-blur-x") == 0 && count_named_pass(rec, "lens-blur-y") == 0);
        }
    }

    /* 2a. Optical surface/lighting edits (tint/vivid/edge_gain/rim angle): 0 backdrop/lens passes, pixels update. */
    uint8_t *prev = malloc(bytes);
    assert(prev != NULL);
    memcpy(prev, got, bytes);
    glass.tint[0] = 0.2f;
    glass.tint[2] = 0.95f;
    glass.tint[3] = 0.35f;
    glass.vivid = 0.25f;
    glass.edge_gain = 1.4f;
    glass.rim_light_angle = 135.0f;
    draw_and_read(ref_g, ref_t, &fr, ref_rec, want, bytes);
    assert(memcmp(want, prev, bytes) != 0);
    for (int f = 0; f < 2; f++) {
        draw_and_read(g, t, &fr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
        assert(count_named_pass(rec, "backdrop") == 0 && count_named_pass(rec, "lens-down") == 0 &&
               count_named_pass(rec, "lens-blur-x") == 0 && count_named_pass(rec, "lens-blur-y") == 0);
    }

    /* 2b. Refraction widening changes capture region: must invalidate & recompute both lenses with 0-diff parity. */
    glass.refraction = -18.0f;
    draw_and_read(ref_g, ref_t, &fr, ref_rec, want, bytes);
    for (int f = 0; f < 2; f++) {
        draw_and_read(g, t, &fr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
        assert(count_named_pass(rec, "backdrop") == 1 && count_named_pass(rec, "lens-down") == 2 &&
               count_named_pass(rec, "lens-blur-x") == 2 && count_named_pass(rec, "lens-blur-y") == 2);
    }

    /* 3. Moving chrome ABOVE the glass plane: 0 backdrop/lens passes on both ring slots. */
    cmds[7].x = 166.0f;
    cmds[7].y = 48.0f;
    draw_and_read(ref_g, ref_t, &fr, ref_rec, want, bytes);
    for (int f = 0; f < 2; f++) {
        draw_and_read(g, t, &fr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
        assert(count_named_pass(rec, "backdrop") == 0 && count_named_pass(rec, "lens-down") == 0 &&
               count_named_pass(rec, "lens-blur-x") == 0 && count_named_pass(rec, "lens-blur-y") == 0);
    }

    /* 4. Partial backdrop mutation: mutate behind lens 1 only -> only 1 lens recomputes per slot. */
    cmds[6].colour = RGBA(240, 30, 210, 255);
    draw_and_read(ref_g, ref_t, &fr, ref_rec, want, bytes);
    for (int f = 0; f < 2; f++) {
        draw_and_read(g, t, &fr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
        assert(count_named_pass(rec, "backdrop") == 1 && count_named_pass(rec, "lens-down") == 1 &&
               count_named_pass(rec, "lens-blur-x") == 1 && count_named_pass(rec, "lens-blur-y") == 1);
    }

    /* 6a/b/c. Backdrop fill move, text/atlas upload, and image replacement all invalidate and match 0-diff. */
    cmds[3].x = 34.0f;
    cmds[3].colour = RGBA(30, 110, 250, 255);
    draw_and_read(ref_g, ref_t, &fr, ref_rec, want, bytes);
    for (int f = 0; f < 2; f++) {
        draw_and_read(g, t, &fr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
    }
    cmds[5].text = txt_b;
    cmds[5].length = (uint32_t)strlen(txt_b);
    draw_and_read(ref_g, ref_t, &fr, ref_rec, want, bytes);
    for (int f = 0; f < 2; f++) {
        draw_and_read(g, t, &fr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
    }
    assert(umber_image(g, 1, 16, 16, img_b) == 1 && umber_image(ref_g, 1, 16, 16, img_b) == 1);
    draw_and_read(ref_g, ref_t, &fr, ref_rec, want, bytes);
    for (int f = 0; f < 2; f++) {
        draw_and_read(g, t, &fr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
    }
    free(prev);
}

static void test_temporal_prefix_nested_resize(umber *g, umber_target *t, umber *ref_g, umber_target *ref_t,
                                               umber_record *rec, umber_record *ref_rec, uint8_t *got, uint8_t *want) {
    enum { W = 256, H = 128 };
    const size_t bytes = (size_t)W * (size_t)H * 4;
    umber_material glass = umber_default_material();
    glass.transmission = 1.0f;
    glass.frost = 5.0f;
    glass.frost_space = UMBER_FROST_EXACT;
    glass.refraction = -8.0f;
    glass.rim_band = 8.0f;
    glass.tint[3] = 0.12f;
    umber_material_placement pl = umber_default_placement(0);
    pl.backdrop = UMBER_BACKDROP_SCREEN;

    /* 5. Prefix fast-path glass: warm slots, then edit tint & overlay -> 0 pass_breaks and 0 lens passes. */
    umber_command pcmds[] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(24, 30, 44, 255), .plane = 0},
        {.kind = UMBER_FILL,
         .element = 2,
         .x = 40,
         .y = 24,
         .w = 80,
         .h = 72,
         .colour = RGBA(240, 120, 40, 255),
         .plane = 0},
        {.kind = UMBER_MATERIAL,
         .element = 3,
         .x = 24,
         .y = 16,
         .w = 120,
         .h = 92,
         .radii = {12, 12, 12, 12},
         .ref = 0,
         .plane = 1},
        {.kind = UMBER_FILL,
         .element = 4,
         .x = 50,
         .y = 40,
         .w = 24,
         .h = 16,
         .colour = RGBA(255, 255, 255, 255),
         .plane = 2},
    };
    umber_frame pfr = {.commands = pcmds,
                       .count = 4,
                       .clear = RGBA(0, 0, 0, 255),
                       .materials = &glass,
                       .material_count = 1,
                       .placements = &pl,
                       .placement_count = 1};
    draw_and_read(ref_g, ref_t, &pfr, ref_rec, want, bytes);
    for (int f = 0; f < 4; f++) {
        draw_and_read(g, t, &pfr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
        if (f >= 2) {
            assert(rec->pass_breaks == 0 && count_named_pass(rec, "lens-down") == 0 &&
                   count_named_pass(rec, "lens-blur-x") == 0 && count_named_pass(rec, "lens-blur-y") == 0);
        }
    }
    glass.tint[0] = 0.85f;
    glass.tint[1] = 0.25f;
    glass.tint[3] = 0.30f;
    pcmds[3].x = 76.0f;
    draw_and_read(ref_g, ref_t, &pfr, ref_rec, want, bytes);
    for (int f = 0; f < 2; f++) {
        draw_and_read(g, t, &pfr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
        assert(rec->pass_breaks == 0 && count_named_pass(rec, "lens-down") == 0 &&
               count_named_pass(rec, "lens-blur-x") == 0 && count_named_pass(rec, "lens-blur-y") == 0);
    }

    /* 6e. Nested 2-plane glass: mutating plane-0 under plane-1 invalidates BOTH plane 1 and plane 2. */
    umber_material_placement pls2[2] = {pl, pl};
    umber_command ncmds[] = {
        {.kind = UMBER_FILL,
         .element = 10,
         .x = 0,
         .y = 0,
         .w = W,
         .h = H,
         .colour = RGBA(12, 16, 22, 255),
         .plane = 0},
        {.kind = UMBER_MATERIAL,
         .element = 11,
         .x = 20,
         .y = 18,
         .w = 100,
         .h = 90,
         .radii = {8, 8, 8, 8},
         .ref = 0,
         .plane = 1},
        {.kind = UMBER_MATERIAL,
         .element = 12,
         .x = 60,
         .y = 26,
         .w = 96,
         .h = 74,
         .radii = {8, 8, 8, 8},
         .ref = 1,
         .plane = 2},
        {.kind = UMBER_FILL,
         .element = 13,
         .x = 28,
         .y = 32,
         .w = 48,
         .h = 56,
         .colour = RGBA(240, 40, 40, 255),
         .plane = 0},
    };
    umber_frame nfr = {.commands = ncmds,
                       .count = 4,
                       .clear = RGBA(0, 0, 0, 255),
                       .materials = &glass,
                       .material_count = 1,
                       .placements = pls2,
                       .placement_count = 2};
    draw_and_read(ref_g, ref_t, &nfr, ref_rec, want, bytes);
    for (int f = 0; f < 4; f++) {
        draw_and_read(g, t, &nfr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
        if (f >= 2) {
            assert(count_named_pass(rec, "backdrop") == 0 && count_named_pass(rec, "lens-down") == 0);
        }
    }
    ncmds[3].colour = RGBA(40, 240, 60, 255);
    draw_and_read(ref_g, ref_t, &nfr, ref_rec, want, bytes);
    for (int f = 0; f < 2; f++) {
        draw_and_read(g, t, &nfr, rec, got, bytes);
        assert(memcmp(got, want, bytes) == 0);
        assert(count_named_pass(rec, "backdrop") == 2 && count_named_pass(rec, "lens-down") == 2);
    }

    /* 6d. Target resize invalidates cached plans and lens textures cleanly. */
    enum { RW = 192, RH = 96 };
    const size_t rbytes = (size_t)RW * (size_t)RH * 4;
    assert(umber_target_resize(t, RW, RH) == 1 && umber_target_resize(ref_t, RW, RH) == 1);
    draw_and_read(ref_g, ref_t, &nfr, ref_rec, want, rbytes);
    for (int f = 0; f < 2; f++) {
        draw_and_read(g, t, &nfr, rec, got, rbytes);
        assert(memcmp(got, want, rbytes) == 0);
    }
}

static void test_temporal_coherence_and_backdrop_reuse(const char *font_path) {
    enum { W = 256, H = 128 };
    const size_t bytes = (size_t)W * (size_t)H * 4;
    char why[256] = "";
    umber_vulkan_options opts = {.frames_in_flight = 2,
                                 .cpu = test_profile == NATIVE,
                                 .cpu_lenses = true,
                                 .get_instance_proc_addr = test_vk_proc,
                                 .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    umber_backend *ref_b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL && ref_b != NULL);
    umber_face face = {.path = font_path, .family = 0, .weight = 400};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    umber *ref_g = umber_open(ref_b, &face, 1, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    umber_target *ref_t = umber_offscreen_target(ref_b, W, H, why, sizeof why);
    assert(g && ref_g && t && ref_t);
    umber_recording(g, UMBER_RECORD_PASSES);
    umber_recording(ref_g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_LENSES | UMBER_RECORD_PASSES);
    umber_faults(g, UMBER_FAULT_UNDITHERED);
    umber_faults(ref_g, UMBER_FAULT_UNDITHERED);

    umber_record *rec = calloc(1, sizeof *rec);
    umber_record *ref_rec = calloc(1, sizeof *ref_rec);
    uint8_t *got = calloc(bytes, 1);
    uint8_t *want = calloc(bytes, 1);
    assert(rec && ref_rec && got && want);

    test_temporal_screen_and_partial(g, t, ref_g, ref_t, rec, ref_rec, got, want);
    test_temporal_prefix_nested_resize(g, t, ref_g, ref_t, rec, ref_rec, got, want);

    uint32_t errs = 0, warns = 0, ref_errs = 0, ref_warns = 0;
    umber_vulkan_validation(b, &errs, &warns);
    umber_vulkan_validation(ref_b, &ref_errs, &ref_warns);
    assert(errs == 0 && warns == 0 && ref_errs == 0 && ref_warns == 0);
    printf("temporal_coherence_and_backdrop_reuse (%s): OK\n", test_profile == NOTE_10 ? "vk11" : "vk13");

    umber_forget_record(g, rec);
    umber_forget_record(ref_g, ref_rec);
    free(rec);
    free(ref_rec);
    free(got);
    free(want);
    umber_target_close(t);
    umber_target_close(ref_t);
    umber_close(g);
    umber_close(ref_g);
    umber_backend_close(b);
    umber_backend_close(ref_b);
}

static float glyph_gamma_cover_ref(float cover, const float fg[3], float inv_gamma, float contrast) {
    float c = cover < 0.0f ? 0.0f : (cover > 1.0f ? 1.0f : cover);
    if (c <= 0.0f || c >= 1.0f || (inv_gamma == 1.0f && contrast <= 0.0f)) {
        return c;
    }
    float lum = 0.2126f * fg[0] + 0.7152f * fg[1] + 0.0722f * fg[2];
    lum = lum < 0.0f ? 0.0f : (lum > 1.0f ? 1.0f : lum);
    if (contrast > 0.0f) {
        float k = contrast * (1.0f - lum);
        c = (c * (1.0f + k)) / (1.0f + k * c);
        if (c >= 1.0f) {
            return 1.0f;
        }
    }
    float a_dark = 1.0f - powf(1.0f - c, inv_gamma);
    float a_light = powf(c, inv_gamma);
    return a_dark + (a_light - a_dark) * lum;
}

static void test_text_optics_rendering(const char *font_path) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2, .cpu = test_profile == NATIVE, .cpu_lenses = true, .validation = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    const int W = 128, H = 96;
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(t != NULL);

    uint8_t *atlas = calloc((size_t)UMBER_ATLAS_SIDE * UMBER_ATLAS_SIDE, 1);
    assert(atlas != NULL);
    /* Synthetic 16x16 monochrome glyph at (16, 16) holding exact coverage ramp 0..255. */
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            atlas[(size_t)(16 + y) * UMBER_ATLAS_SIDE + (size_t)(16 + x)] = (uint8_t)(y * 16 + x);
        }
    }
    /* Synthetic 12x12 4-plane premultiplied colour glyph at (1040, 1040). */
    for (int y = 0; y < 12; y++) {
        for (int x = 0; x < 12; x++) {
            uint8_t a = (uint8_t)(120 + (x + y) * 5);
            atlas[(size_t)(1040 + y) * UMBER_ATLAS_SIDE + (size_t)(1040 + x)] = (uint8_t)(a * 3 / 4);
            atlas[(size_t)(1040 + y) * UMBER_ATLAS_SIDE + (size_t)(1552 + x)] = (uint8_t)(a / 2);
            atlas[(size_t)(1552 + y) * UMBER_ATLAS_SIDE + (size_t)(1040 + x)] = (uint8_t)(a / 4);
            atlas[(size_t)(1552 + y) * UMBER_ATLAS_SIDE + (size_t)(1552 + x)] = a;
        }
    }

    const float u0 = 16.0f / 2048.0f, v0 = 16.0f / 2048.0f, u1 = 32.0f / 2048.0f, v1 = 32.0f / 2048.0f;
    const float cu0 = 1040.0f / 2048.0f, cv0 = 1040.0f / 2048.0f, cu1 = 1052.0f / 2048.0f, cv1 = 1052.0f / 2048.0f;
    /* Top band [0..48): dark panel [0..64) & light panel [64..128); bottom [48..96) stays clear=0 for pure alpha check. */
    umber_instance insts[9] = {
        {.quad = {0, 0, 64, 48},
         .box = {0, 0, 64, 48},
         .clip = {0, 0, (float)W, (float)H},
         .c0 = {27.0f / 255.0f, 27.0f / 255.0f, 29.0f / 255.0f, 1.0f},
         .meta = {UMBER_I_FILL, 0, 1, 0}},
        {.quad = {64, 0, (float)W, 48},
         .box = {64, 0, 64, 48},
         .clip = {0, 0, (float)W, (float)H},
         .c0 = {245.0f / 255.0f, 245.0f / 255.0f, 245.0f / 255.0f, 1.0f},
         .meta = {UMBER_I_FILL, 0, 2, 0}},
        /* Light-on-dark (#ececef) monochrome ramp at (8, 8) */
        {.quad = {8, 8, 24, 24},
         .box = {8, 8, 16, 16},
         .clip = {0, 0, (float)W, (float)H},
         .c0 = {236.0f / 255.0f, 236.0f / 255.0f, 239.0f / 255.0f, 1.0f},
         .p1 = {u0, v0, u1, v1},
         .meta = {UMBER_I_GLYPH, UMBER_ATLAS, 3, 0}},
        /* Pure white (#ffffff, lum=1.0) monochrome ramp at (32, 8) */
        {.quad = {32, 8, 48, 24},
         .box = {32, 8, 16, 16},
         .clip = {0, 0, (float)W, (float)H},
         .c0 = {1.0f, 1.0f, 1.0f, 1.0f},
         .p1 = {u0, v0, u1, v1},
         .meta = {UMBER_I_GLYPH, UMBER_ATLAS, 4, 0}},
        /* Dark-on-light (#1d1d1d) monochrome ramp at (72, 8) */
        {.quad = {72, 8, 88, 24},
         .box = {72, 8, 16, 16},
         .clip = {0, 0, (float)W, (float)H},
         .c0 = {29.0f / 255.0f, 29.0f / 255.0f, 29.0f / 255.0f, 1.0f},
         .p1 = {u0, v0, u1, v1},
         .meta = {UMBER_I_GLYPH, UMBER_ATLAS, 5, 0}},
        /* Colour glyph (emoji) at (96, 8) — must be invariant under text optics. */
        {.quad = {96, 8, 108, 20},
         .box = {96, 8, 12, 12},
         .clip = {0, 0, (float)W, (float)H},
         .c0 = {1.0f, 1.0f, 1.0f, 1.0f},
         .p1 = {cu0, cv0, cu1, cv1},
         .meta = {UMBER_I_GLYPH, UMBER_ATLAS, 6, UMBER_COLOUR_GLYPH}},
        /* Light fg on transparent clear=0 at (8, 56) for exact alpha monotonicity. */
        {.quad = {8, 56, 24, 72},
         .box = {8, 56, 16, 16},
         .clip = {0, 0, (float)W, (float)H},
         .c0 = {236.0f / 255.0f, 236.0f / 255.0f, 239.0f / 255.0f, 1.0f},
         .p1 = {u0, v0, u1, v1},
         .meta = {UMBER_I_GLYPH, UMBER_ATLAS, 7, 0}},
        /* Dark fg on transparent clear=0 at (72, 56) for exact alpha monotonicity. */
        {.quad = {72, 56, 88, 72},
         .box = {72, 56, 16, 16},
         .clip = {0, 0, (float)W, (float)H},
         .c0 = {29.0f / 255.0f, 29.0f / 255.0f, 29.0f / 255.0f, 1.0f},
         .p1 = {u0, v0, u1, v1},
         .meta = {UMBER_I_GLYPH, UMBER_ATLAS, 8, 0}},
        {.quad = {0, 0, 0, 0}, .box = {0, 0, 1, 1}, .meta = {UMBER_I_GRADIENT, 0, 0, 0}},
    };
    umber_op ops_split[2] = {
        {.kind = UMBER_OP_DRAW, .first = 0, .count = 2, .pipe = UMBER_PIPE_FLAT},
        {.kind = UMBER_OP_DRAW, .first = 2, .count = 6, .pipe = UMBER_PIPE_TEXTURED},
    };
    umber_op op_flat = {.kind = UMBER_OP_DRAW, .first = 0, .count = 8, .pipe = UMBER_PIPE_FLAT};
    umber_text_optics def = umber_text_optics_default();
    const float gammas[4] = {1.0f, def.gamma, def.gamma, 2.4f};
    const float contrasts[4] = {0.0f, 0.0f, def.contrast, 0.9f};
    size_t bytes = (size_t)W * (size_t)H * 4u;
    uint8_t *buf[4];
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    for (int k = 0; k < 4; k++) {
        buf[k] = calloc(bytes, 1);
        assert(buf[k] != NULL);
        umber_plan plan = {
            .frame = (uint64_t)(9500 + k),
            .no_lenses = b->no_lenses,
            .split_pipelines = b->split_pipelines,
            .instances = insts,
            .instance_count = 8,
            .ops = b->split_pipelines ? ops_split : &op_flat,
            .op_count = b->split_pipelines ? 2u : 1u,
            .atlas = atlas,
            .atlas_dirty = {0, 0, k == 0 ? UMBER_ATLAS_SIDE : 0, k == 0 ? UMBER_ATLAS_SIDE : 0},
            .text_inv_gamma = 1.0f / gammas[k],
            .text_contrast = contrasts[k],
        };
        b->ops->capture(t);
        assert(b->ops->frame(b, t, &plan, rec) == UMBER_FRAME_DRAWN);
        assert(b->ops->finish(b, rec));
        assert(b->ops->read(t, buf[k], bytes));
    }

    /* 1. Exact boundary preservation (0 -> bg, 255 -> fg), strict alpha monotonicity on clear=0,
     *    and 1-LSB agreement with the closed-form glyph_gamma_cover across all 0..255 coverage steps. */
    for (int k = 0; k < 4; k++) {
        assert(px(buf[k], W, 8, 8)[0] == 27 && px(buf[k], W, 23, 23)[0] == 236);
        assert(px(buf[k], W, 32, 8)[0] == 27 && px(buf[k], W, 47, 23)[0] == 255);
        assert(px(buf[k], W, 72, 8)[0] == 245 && px(buf[k], W, 87, 23)[0] == 29);
        assert(px(buf[k], W, 8, 56)[3] == 0 && px(buf[k], W, 23, 71)[3] == 255);
        assert(px(buf[k], W, 72, 56)[3] == 0 && px(buf[k], W, 87, 71)[3] == 255);
        int prev_la = -1, prev_da = -1;
        for (int v = 0; v < 256; v++) {
            int gx = v & 15, gy = v >> 4;
            float c = (float)v / 255.0f;
            float a_l = glyph_gamma_cover_ref(c, insts[2].c0, 1.0f / gammas[k], contrasts[k]);
            float a_d = glyph_gamma_cover_ref(c, insts[4].c0, 1.0f / gammas[k], contrasts[k]);
            int la = px(buf[k], W, 8 + gx, 56 + gy)[3];
            int da = px(buf[k], W, 72 + gx, 56 + gy)[3];
            assert(la >= prev_la && da >= prev_da);
            assert(abs(la - (int)lroundf(a_l * 255.0f)) <= 1);
            assert(abs(da - (int)lroundf(a_d * 255.0f)) <= 1);
            prev_la = la;
            prev_da = da;
            int want_l = (int)lroundf(27.0f * (1.0f - a_l) + 236.0f * a_l);
            int want_d = (int)lroundf(245.0f * (1.0f - a_d) + 29.0f * a_d);
            assert(abs((int)px(buf[k], W, 8 + gx, 8 + gy)[0] - want_l) <= 1);
            assert(abs((int)px(buf[k], W, 72 + gx, 8 + gy)[0] - want_d) <= 1);
        }
    }

    /* 2. Light text on dark: default (k=2) lifts mid-coverage luminance strictly above legacy (k=0). */
    assert(px(buf[2], W, 8 + 0, 8 + 8)[0] > px(buf[0], W, 8 + 0, 8 + 8)[0] + 15);
    /* Pure white on dark (lum=1.0) is invariant to contrast at equal gamma (k=1 vs k=2). */
    for (int y = 8; y < 24; y++) {
        for (int x = 32; x < 48; x++) {
            assert(memcmp(px(buf[1], W, x, y), px(buf[2], W, x, y), 4) == 0);
        }
    }

    /* 3. Dark text on light: mid-coverage (v=128) is lighter/less bloated than legacy (k=0),
     *    while contrast=def.contrast (k=2) recovers stem density over contrast=0 (k=1). */
    assert(px(buf[2], W, 72 + 0, 8 + 8)[0] > px(buf[0], W, 72 + 0, 8 + 8)[0] + 8);
    assert(px(buf[2], W, 72 + 0, 8 + 8)[0] < px(buf[1], W, 72 + 0, 8 + 8)[0] - 5);

    /* 4. Colour glyph (emoji) is bit-exact invariant across all optics presets. */
    for (int k = 1; k < 4; k++) {
        for (int y = 8; y < 20; y++) {
            for (int x = 96; x < 108; x++) {
                assert(memcmp(px(buf[0], W, x, y), px(buf[k], W, x, y), 4) == 0);
            }
        }
    }

    /* 5. Compact vs full shader bit-exact parity under calibrated default (def.gamma, def.contrast). */
    umber_instance full_insts[10] = {
        insts[8], insts[0], insts[8], insts[1], insts[8], insts[2], insts[8], insts[3], insts[8], insts[4],
    };
    umber_op ops_full_split[2] = {
        {.kind = UMBER_OP_DRAW, .first = 0, .count = 4, .pipe = UMBER_PIPE_FLAT},
        {.kind = UMBER_OP_DRAW, .first = 4, .count = 6, .pipe = UMBER_PIPE_TEXTURED},
    };
    umber_op op_full_flat = {.kind = UMBER_OP_DRAW, .first = 0, .count = 10, .pipe = UMBER_PIPE_FLAT};
    uint8_t *full_buf = calloc(bytes, 1);
    assert(full_buf != NULL);
    umber_plan full_plan = {
        .frame = 9510,
        .no_lenses = b->no_lenses,
        .split_pipelines = b->split_pipelines,
        .instances = full_insts,
        .instance_count = 10,
        .ops = b->split_pipelines ? ops_full_split : &op_full_flat,
        .op_count = b->split_pipelines ? 2u : 1u,
        .atlas = atlas,
        .text_inv_gamma = 1.0f / def.gamma,
        .text_contrast = def.contrast,
    };
    b->ops->capture(t);
    assert(b->ops->frame(b, t, &full_plan, rec) == UMBER_FRAME_DRAWN);
    assert(b->ops->finish(b, rec));
    assert(b->ops->read(t, full_buf, bytes));
    for (int y = 8; y < 24; y++) {
        for (int x = 8; x < 88; x++) {
            assert(memcmp(px(buf[2], W, x, y), px(full_buf, W, x, y), 4) == 0);
        }
    }

    /* 6. End-to-end umber_draw + lens backdrop cache invalidation when text optics change. */
    umber_face face = {.path = font_path, .family = 0, .weight = 400};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    assert(g != NULL);
    umber_lens lens = {.deviation = 0.0f, .opacity = 1.0f, .backdrop = UMBER_BACKDROP_SCREEN};
    umber_command cmds[3] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = (float)W, .h = (float)H, .colour = RGBA(20, 20, 22, 255)},
        {.kind = UMBER_TEXT,
         .x = 12,
         .y = 20,
         .w = 100,
         .h = 30,
         .colour = RGBA(240, 240, 244, 255),
         .p = {14.0f, 400.0f, 0.0f},
         .length = 6,
         .text = "Optics"},
        {.kind = UMBER_LENS, .element = 1, .x = 8, .y = 16, .w = 96, .h = 36, .ref = 0, .plane = 1},
    };
    umber_frame fr = {.commands = cmds, .count = 3, .lenses = &lens, .lens_count = 1, .clear = RGBA(20, 20, 22, 255)};
    uint8_t *lens_a = calloc(bytes, 1);
    uint8_t *lens_b = calloc(bytes, 1);
    assert(lens_a && lens_b);
    umber_set_text_optics(g, (umber_text_optics){.gamma = 1.0f, .contrast = 0.0f});
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, lens_a, bytes));
    umber_set_text_optics(g, (umber_text_optics){.gamma = 2.4f, .contrast = 0.0f});
    umber_target_capture(t);
    assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, lens_b, bytes));
    assert(memcmp(lens_a, lens_b, bytes) != 0);

    free(lens_a);
    free(lens_b);
    free(full_buf);
    for (int k = 0; k < 4; k++) {
        free(buf[k]);
    }
    free(rec);
    free(atlas);
    umber_close(g);
    umber_target_close(t);
    umber_backend_close(b);
}

static void build_lens_reuse_scene(umber_command *cmds, uint32_t *count_out, umber_material *mats,
                                   umber_material_placement *places, umber_lens *lenses, bool magenta_bg, int mw,
                                   int mh, int cw, int ch) {
    uint32_t n = 0;
    if (magenta_bg) {
        cmds[n++] = (umber_command){
            .kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 320, .h = 240, .colour = 0xffff00ffu};
    } else {
        cmds[n++] = (umber_command){
            .kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 320, .h = 240, .colour = 0xff408000u};
        for (int y = 0; y < 240; y += 16) {
            for (int x = 0; x < 320; x += 16) {
                if (((x / 16) ^ (y / 16)) & 1) {
                    cmds[n++] = (umber_command){.kind = UMBER_FILL,
                                                .element = 2,
                                                .x = (float)x,
                                                .y = (float)y,
                                                .w = 16,
                                                .h = 16,
                                                .colour = 0xff55a810u};
                }
            }
        }
    }
    mats[0] = umber_default_material();
    mats[0].transmission = 1.0f;
    mats[0].frost = 8.0f;
    mats[0].refraction = 18.0f;
    mats[0].rim_band = 18.0f;
    mats[0].rim_scatter = 12.0f;
    mats[0].rim_softness = 16.0f;
    mats[0].vivid = 0.2f;
    mats[0].studio_gain = 0.0f;
    places[0] = (umber_material_placement){.material = 0, .backdrop = UMBER_BACKDROP_SCREEN, .opacity = 1.0f};
    cmds[n++] = (umber_command){
        .kind = UMBER_MATERIAL, .element = 10, .x = 12, .y = 12, .w = (float)mw, .h = (float)mh, .ref = 0};

    mats[1] = umber_default_material();
    mats[1].transmission = 1.0f;
    mats[1].frost = 0.0f;
    mats[1].refraction = 14.0f;
    mats[1].rim_band = 14.0f;
    mats[1].rim_softness = 0.0f;
    mats[1].studio_gain = 0.0f;
    places[1] = (umber_material_placement){.material = 1, .backdrop = UMBER_BACKDROP_SCREEN, .opacity = 1.0f};
    cmds[n++] = (umber_command){
        .kind = UMBER_MATERIAL, .element = 11, .x = 204, .y = 12, .w = (float)cw, .h = (float)ch, .ref = 1};

    lenses[0] = (umber_lens){.backdrop = UMBER_BACKDROP_SCREEN,
                             .deviation = 6.0f,
                             .band = 14.0f,
                             .reach = 14.0f,
                             .scatter = 10.0f,
                             .opacity = 1.0f};
    cmds[n++] =
        (umber_command){.kind = UMBER_LENS, .element = 12, .x = 12, .y = 164, .w = (float)cw, .h = (float)ch, .ref = 0};
    *count_out = n;
}

static void render_fresh_lens_reuse_ref(const umber_vulkan_options *opts, const umber_frame *fr, uint8_t *out,
                                        size_t bytes) {
    char why[256] = "";
    umber_backend *b = umber_vulkan_open(opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, 320, 240, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);
    umber_target_capture(t);
    assert(umber_draw(g, t, fr, rec) && umber_finish(g, rec) && umber_target_read(t, out, bytes));
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static void test_lens_capacity_reuse_and_no_padding_bleed(void) {
    enum { W = 320, H = 240 };
    const size_t bytes = (size_t)W * H * 4;
    uint8_t *got = malloc(bytes);
    uint8_t *ref = malloc(bytes);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(got != NULL && ref != NULL && rec != NULL);

    umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .cpu = test_profile == NATIVE,
        .cpu_lenses = true,
        .validation = true,
    };
    char why[256] = "";
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    assert(g != NULL && t != NULL);
    umber_recording(g, UMBER_RECORD_LENSES);

    umber_command cmds[256];
    umber_material mats[2];
    umber_material_placement places[2];
    umber_lens lenses[1];
    uint32_t count = 0;
    /* Pollute both in-flight slots' oversized capacity padding with bright magenta. */
    build_lens_reuse_scene(cmds, &count, mats, places, lenses, true, 180, 140, 100, 64);
    umber_frame warm = {.commands = cmds,
                        .count = count,
                        .lenses = lenses,
                        .lens_count = 1,
                        .materials = mats,
                        .material_count = 2,
                        .placements = places,
                        .placement_count = 2,
                        .clear = 0xffff00ffu};
    for (int f = 0; f < 2; f++) {
        assert(umber_draw(g, t, &warm, rec) && rec->lenses == 3);
    }

    static const int sizes[][4] = {
        {179, 139, 99, 63}, {178, 138, 98, 62}, {173, 133, 93, 57},
        {164, 124, 84, 48}, {179, 139, 99, 63}, {178, 138, 98, 62},
    };
    int worst_diff = 0;
    for (size_t k = 0; k < sizeof sizes / sizeof *sizes; k++) {
        build_lens_reuse_scene(cmds, &count, mats, places, lenses, false, sizes[k][0], sizes[k][1], sizes[k][2],
                               sizes[k][3]);
        umber_frame fr = {.commands = cmds,
                          .count = count,
                          .lenses = lenses,
                          .lens_count = 1,
                          .materials = mats,
                          .material_count = 2,
                          .placements = places,
                          .placement_count = 2,
                          .clear = 0xff408000u};
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, rec) && umber_finish(g, rec) && umber_target_read(t, got, bytes));
        assert(rec->lenses == 3 && rec->lens_fallbacks == 0);
        render_fresh_lens_reuse_ref(&opts, &fr, ref, bytes);
        for (size_t i = 0; i < bytes; i++) {
            int d = abs((int)got[i] - (int)ref[i]);
            if (d > worst_diff) {
                worst_diff = d;
            }
        }
        assert(worst_diff <= 1);
    }
    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    printf("lens_capacity_reuse_and_no_padding_bleed (%s): max_diff=%d OK\n", test_profile == NOTE_10 ? "vk11" : "vk13",
           worst_diff);
    free(rec);
    free(ref);
    free(got);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

typedef struct vk_take_ctx {
    int frees;
    uint8_t *last_ptr;
} vk_take_ctx;

static void vk_take_free(void *ctx, uint8_t *rgba) {
    vk_take_ctx *t = (vk_take_ctx *)ctx;
    t->frees++;
    t->last_ptr = rgba;
    free(rgba);
}

static void fill_rgba_solid(uint8_t *dst, int pixels, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    for (int i = 0; i < pixels; i++) {
        dst[4 * i + 0] = r;
        dst[4 * i + 1] = g;
        dst[4 * i + 2] = b;
        dst[4 * i + 3] = a;
    }
}

static void test_phase_b_images(void) {
    enum { W = 128, H = 64 };
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .cpu = test_profile == NATIVE,
        .cpu_lenses = true,
        .get_instance_proc_addr = test_vk_proc,
        .validation = true,
    };
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    umber_target *bg = umber_background_target(b, W, H, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    uint8_t *fb = malloc((size_t)W * (size_t)H * 4u);
    assert(g != NULL && t != NULL && bg != NULL && rec != NULL && fb != NULL);
    umber_recording(g, UMBER_RECORD_KINDS);

    /* 1. OPAQUE / TRANSPARENT flags skip CPU alpha scan; OPAQUE|TRANSPARENT stays conservatively non-opaque. */
    uint8_t semi[16 * 16 * 4];
    uint8_t solid[16 * 16 * 4];
    fill_rgba_solid(semi, 16 * 16, 20u, 180u, 60u, 128u);
    fill_rgba_solid(solid, 16 * 16, 20u, 180u, 60u, 255u);
    assert(umber_image_ex(g, 1u, 16, 16, semi, UMBER_IMAGE_OPAQUE) == 1);
    assert(umber_image_ex(g, 2u, 16, 16, solid, UMBER_IMAGE_TRANSPARENT) == 1);
    assert(umber_image_ex(g, 3u, 16, 16, solid, UMBER_IMAGE_OPAQUE | UMBER_IMAGE_TRANSPARENT) == 1);
    assert(umber_image_ex(g, 4u, 16, 16, solid, 1u << 10) == 0);
    assert(!umber_has_image(g, 4u));
    umber_command flag_cmds[6] = {
        {.kind = UMBER_FILL, .element = 1, .x = 0, .y = 0, .w = 32, .h = 32, .colour = RGBA(200, 10, 10, 255)},
        {.kind = UMBER_IMAGE, .element = 2, .x = 0, .y = 0, .w = 32, .h = 32, .colour = UINT32_MAX, .ref = 1u},
        {.kind = UMBER_FILL, .element = 3, .x = 40, .y = 0, .w = 32, .h = 32, .colour = RGBA(200, 10, 10, 255)},
        {.kind = UMBER_IMAGE, .element = 4, .x = 40, .y = 0, .w = 32, .h = 32, .colour = UINT32_MAX, .ref = 2u},
        {.kind = UMBER_FILL, .element = 5, .x = 80, .y = 0, .w = 32, .h = 32, .colour = RGBA(200, 10, 10, 255)},
        {.kind = UMBER_IMAGE, .element = 6, .x = 80, .y = 0, .w = 32, .h = 32, .colour = UINT32_MAX, .ref = 3u},
    };
    umber_frame flag_fr = {.commands = flag_cmds, .count = 6u, .clear = RGBA(0, 0, 0, 255)};
    assert(umber_draw(g, t, &flag_fr, rec) && umber_finish(g, rec));
    /* Slot 1 (OPAQUE hint) culls its fill; slots 2 and 3 (TRANSPARENT / both) keep theirs. */
    assert(rec->kind_instances[UMBER_STAT_FILL] == 2u);

    /* 2. Volatile image renders identically to normal image and supports same-size in-place updates + BG/FRONT sync. */
    uint8_t red[16 * 16 * 4];
    uint8_t green[16 * 16 * 4];
    uint8_t blue[16 * 16 * 4];
    fill_rgba_solid(red, 16 * 16, 220u, 30u, 20u, 255u);
    fill_rgba_solid(green, 16 * 16, 20u, 210u, 40u, 255u);
    fill_rgba_solid(blue, 16 * 16, 30u, 60u, 230u, 255u);
    assert(umber_image_ex(g, 5u, 16, 16, red, UMBER_IMAGE_VOLATILE | UMBER_IMAGE_OPAQUE) == 1);
    assert(umber_has_image(g, 5u) == 1 && umber_image_was_lost(g, 5u) == 0);
    umber_command single_cmd = {
        .kind = UMBER_IMAGE, .element = 10, .x = 0, .y = 0, .w = 32, .h = 32, .colour = UINT32_MAX, .ref = 5u};
    umber_frame single_fr = {.commands = &single_cmd, .count = 1u, .clear = RGBA(0, 0, 0, 255)};
    /* Draw on BACKGROUND, then immediately update slot 5 in-place and draw on FRONT without waiting. */
    assert(umber_draw(g, bg, &single_fr, NULL));
    assert(umber_image_ex(g, 5u, 16, 16, green, UMBER_IMAGE_VOLATILE | UMBER_IMAGE_OPAQUE) == 1);
    umber_target_capture(t);
    assert(umber_draw(g, t, &single_fr, rec));
    /* Back-to-back in-place update while previous FRONT frame is still in flight. */
    assert(umber_image_ex(g, 5u, 16, 16, blue, UMBER_IMAGE_VOLATILE | UMBER_IMAGE_OPAQUE) == 1);
    assert(umber_finish(g, rec) && umber_target_read(t, fb, (size_t)W * (size_t)H * 4u));
    assert(px(fb, W, 16, 16)[0] == 20u && px(fb, W, 16, 16)[1] == 210u && px(fb, W, 16, 16)[2] == 40u);
    umber_target_capture(t);
    assert(umber_draw(g, t, &single_fr, rec) && umber_finish(g, rec) &&
           umber_target_read(t, fb, (size_t)W * (size_t)H * 4u));
    assert(px(fb, W, 16, 16)[0] == 30u && px(fb, W, 16, 16)[1] == 60u && px(fb, W, 16, 16)[2] == 230u);

    /* 3. Atlas subrect updates (multi-tile batch + follow-up patch + UV crop + bounds check + opacity drop). */
    uint8_t base32[32 * 32 * 4];
    uint8_t q0[16 * 16 * 4];
    uint8_t q1[16 * 16 * 4];
    uint8_t q2[16 * 16 * 4];
    uint8_t patch8[8 * 8 * 4];
    fill_rgba_solid(base32, 32 * 32, 10u, 10u, 10u, 255u);
    fill_rgba_solid(q0, 16 * 16, 230u, 20u, 20u, 255u);
    fill_rgba_solid(q1, 16 * 16, 20u, 220u, 30u, 255u);
    fill_rgba_solid(q2, 16 * 16, 30u, 40u, 230u, 255u);
    fill_rgba_solid(patch8, 8 * 8, 240u, 200u, 10u, 128u);
    for (int pass = 0; pass < 2; pass++) {
        uint32_t slot = (uint32_t)(10 + pass);
        uint32_t fl = pass == 0 ? UMBER_IMAGE_OPAQUE : (UMBER_IMAGE_OPAQUE | UMBER_IMAGE_VOLATILE);
        assert(umber_image_ex(g, slot, 32, 32, base32, fl) == 1);
        assert(umber_image_subrect(g, slot, 0, 0, 16, 16, q0, UMBER_IMAGE_OPAQUE) == 1);
        assert(umber_image_subrect(g, slot, 16, 0, 16, 16, q1, UMBER_IMAGE_OPAQUE) == 1);
        assert(umber_image_subrect(g, slot, 0, 16, 16, 16, q2, UMBER_IMAGE_OPAQUE) == 1);
        /* Out-of-bounds and bad flags rejected without corrupting slot. */
        assert(umber_image_subrect(g, slot, -1, 0, 8, 8, patch8, 0u) == 0);
        assert(umber_image_subrect(g, slot, 28, 0, 8, 8, patch8, 0u) == 0);
        assert(umber_image_subrect(g, slot, 0, 28, 8, 8, patch8, 0u) == 0);
        assert(umber_image_subrect(g, slot, 0, 0, 0, 8, patch8, 0u) == 0);
        assert(umber_image_subrect(g, slot, 0, 0, 8, 8, patch8, 1u << 12) == 0);
        assert(umber_image_subrect(g, 99u, 0, 0, 8, 8, patch8, 0u) == 0);

        umber_command atlas_cmds[4] = {
            {.kind = UMBER_FILL, .element = 20, .x = 0, .y = 0, .w = 32, .h = 32, .colour = RGBA(100, 100, 100, 255)},
            {.kind = UMBER_IMAGE, .element = 21, .x = 0, .y = 0, .w = 32, .h = 32, .colour = UINT32_MAX, .ref = slot},
            {.kind = UMBER_IMAGE,
             .element = 22,
             .x = 40,
             .y = 0,
             .w = 16,
             .h = 16,
             .colour = UINT32_MAX,
             .p = {0.5f, 0.0f, 1.0f, 0.5f},
             .ref = slot},
            {.kind = UMBER_IMAGE,
             .element = 23,
             .x = 64,
             .y = 0,
             .w = 16,
             .h = 16,
             .colour = UINT32_MAX,
             .p = {0.0f, 0.5f, 0.5f, 1.0f},
             .ref = slot},
        };
        umber_frame atlas_fr = {.commands = atlas_cmds, .count = 4u, .clear = RGBA(0, 0, 0, 255)};
        umber_target_capture(t);
        assert(umber_draw(g, t, &atlas_fr, rec) && umber_finish(g, rec) &&
               umber_target_read(t, fb, (size_t)W * (size_t)H * 4u));
        assert(rec->kind_instances[UMBER_STAT_FILL] == 0u);
        assert(px(fb, W, 8, 8)[0] == 230u && px(fb, W, 8, 8)[1] == 20u);
        assert(px(fb, W, 24, 8)[1] == 220u && px(fb, W, 24, 8)[2] == 30u);
        assert(px(fb, W, 8, 24)[2] == 230u);
        assert(px(fb, W, 24, 24)[0] == 10u && px(fb, W, 24, 24)[1] == 10u);
        assert(px(fb, W, 48, 8)[1] == 220u && px(fb, W, 48, 8)[2] == 30u);
        assert(px(fb, W, 72, 8)[2] == 230u && px(fb, W, 72, 8)[0] == 30u);

        /* Single 8x8 translucent patch clears occluder status and uploads only 256 image bytes. */
        assert(umber_image_subrect(g, slot, 20, 20, 8, 8, patch8, 0u) == 1);
        umber_target_capture(t);
        assert(umber_draw(g, t, &atlas_fr, rec) && umber_finish(g, rec) &&
               umber_target_read(t, fb, (size_t)W * (size_t)H * 4u));
        assert(rec->kind_instances[UMBER_STAT_FILL] == 1u);
        assert(rec->image_bytes == 8u * 8u * 4u);
        assert(px(fb, W, 24, 24)[0] > 150u && px(fb, W, 24, 24)[1] > 130u);
    }

    /* 4. umber_image_take ownership contract across volatile, non-volatile, error, NULL, and backend close. */
    vk_take_ctx tctx = {0};
    uint8_t *vbuf = malloc(16u * 16u * 4u);
    assert(vbuf != NULL);
    fill_rgba_solid(vbuf, 16 * 16, 180u, 90u, 220u, 255u);
    assert(umber_image_take(g, 20u, 16, 16, vbuf, vk_take_free, &tctx, UMBER_IMAGE_VOLATILE | UMBER_IMAGE_OPAQUE) ==
           1);
    assert(tctx.frees == 1 && tctx.last_ptr == vbuf);

    uint8_t *kbuf = malloc(16u * 16u * 4u);
    assert(kbuf != NULL);
    fill_rgba_solid(kbuf, 16 * 16, 60u, 190u, 240u, 255u);
    assert(umber_image_take(g, 21u, 16, 16, kbuf, vk_take_free, &tctx, UMBER_IMAGE_OPAQUE) == 1);
    assert(tctx.frees == 1);
    umber_command take_cmds[2] = {
        {.kind = UMBER_IMAGE, .element = 30, .x = 0, .y = 0, .w = 16, .h = 16, .colour = UINT32_MAX, .ref = 20u},
        {.kind = UMBER_IMAGE, .element = 31, .x = 20, .y = 0, .w = 16, .h = 16, .colour = UINT32_MAX, .ref = 21u},
    };
    umber_frame take_fr = {.commands = take_cmds, .count = 2u, .clear = RGBA(0, 0, 0, 255)};
    umber_target_capture(t);
    assert(umber_draw(g, t, &take_fr, rec) && umber_finish(g, rec) &&
           umber_target_read(t, fb, (size_t)W * (size_t)H * 4u));
    assert(px(fb, W, 8, 8)[0] == 180u && px(fb, W, 8, 8)[2] == 220u);
    assert(px(fb, W, 28, 8)[1] == 190u && px(fb, W, 28, 8)[2] == 240u);
    umber_image_drop(g, 21u);
    assert(tctx.frees == 2 && tctx.last_ptr == kbuf);

    uint8_t *ebuf = malloc(16u * 16u * 4u);
    assert(ebuf != NULL);
    assert(umber_image_take(g, 0u, 16, 16, ebuf, vk_take_free, &tctx, 0u) == 0);
    assert(tctx.frees == 3 && tctx.last_ptr == ebuf);
    uint8_t *ebuf2 = malloc(16u * 16u * 4u);
    assert(ebuf2 != NULL);
    assert(umber_image_take(g, 22u, 0, 16, ebuf2, vk_take_free, &tctx, 0u) == 0);
    assert(tctx.frees == 4 && tctx.last_ptr == ebuf2);
    assert(umber_image_take(g, 22u, 16, 16, NULL, vk_take_free, &tctx, 0u) == 0);
    assert(tctx.frees == 4);

    uint8_t *close_buf = malloc(16u * 16u * 4u);
    uint8_t *std_buf = malloc(16u * 16u * 4u);
    assert(close_buf != NULL && std_buf != NULL);
    fill_rgba_solid(close_buf, 16 * 16, 10u, 20u, 30u, 255u);
    fill_rgba_solid(std_buf, 16 * 16, 40u, 50u, 60u, 255u);
    assert(umber_image_take(g, 23u, 16, 16, close_buf, vk_take_free, &tctx, 0u) == 1);
    assert(umber_image_take(g, 24u, 16, 16, std_buf, NULL, NULL, 0u) == 1);

    uint32_t errors = 0, warnings = 0;
    umber_vulkan_validation(b, &errors, &warnings);
    assert(errors == 0 && warnings == 0);
    free(fb);
    free(rec);
    umber_target_close(bg);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
    assert(tctx.frees == 5 && tctx.last_ptr == close_buf);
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
    test_pipeline_cache_settle_flush(argv[2], "vk13");
    test_reused_atlas_padding();
    test_clipped_glyph_parity_and_no_opkill(argv[1]);
    test_coalesced_takes_and_lens_parity();
    test_clear_folding_and_border_polish();
    test_lens_rim_curve_and_tight_load();
    test_lens_noise_exact_and_bindless_batch();
    test_lens_capacity_and_budget();
    test_lens_extent_limits();
    test_overdraw_and_shadow_punchout();
    test_neg_bearing_text_lens_coalescing(argv[1]);
    test_material_corpus_parity(argv[1]);
    test_material_geometry_and_bulge();
    test_material_transport_and_alpha();
    test_material_copy_budget();
    test_material_vivid_precision();
    test_material_stacked_translucent();
    test_material_studio_lighting();
    test_material_grazing_and_rim_light();
    test_material_corner_bevel();
    test_material_rim_softness(argv[1]);
    test_material_metallic_and_absorption();
    test_material_emission_and_glow();
    test_material_dither_and_direct_swapchain();
    test_material_surface_edge_regressions();
    test_material_elevation_shadows();
    test_hide_dual_src_blend = test_profile == NOTE_10;
    assert(test_turned_optics() == 0);
    test_turned_glass_reference();
    test_hide_dual_src_blend = false;
    test_material_api_and_fallbacks();
    test_material_planner_and_sanitization();
    test_material_eligibility_and_compaction();
    test_material_prepared_and_early_out_parity();
    test_p2c_atlas_clip_bg_and_selective_uploads(argv[1]);
    test_p2a_separable_linear_backdrop();
    test_p2b_compact_instances_and_fast_pipelines(argv[1]);
    test_screen_space_backdrops();
    test_temporal_coherence_and_backdrop_reuse(argv[1]);
    test_lens_capacity_reuse_and_no_padding_bleed();
    test_text_optics_rendering(argv[1]);
    test_phase_b_images();
    const char *emoji = getenv("UMBER_TEST_COLOUR_FONT");
    if (emoji != NULL) {
        test_colour_atlas(argv[1], emoji);
        puts("test_colour_atlas OK");
    }
    test_profile = NOTE_10;
    test_vk11_describe_driver_version();
    test_pipeline_cache_settle_flush(argv[2], "note10");
    if (emoji != NULL) {
        test_colour_atlas(argv[1], emoji);
    }
    test_render_and_inspector(argv[1], NULL);
    test_reused_atlas_padding();
    test_clipped_glyph_parity_and_no_opkill(argv[1]);
    test_coalesced_takes_and_lens_parity();
    test_clear_folding_and_border_polish();
    test_lens_rim_curve_and_tight_load();
    test_lens_noise_exact_and_bindless_batch();
    test_lens_capacity_and_budget();
    test_lens_extent_limits();
    test_overdraw_and_shadow_punchout();
    test_neg_bearing_text_lens_coalescing(argv[1]);
    test_material_corpus_parity(argv[1]);
    test_material_geometry_and_bulge();
    test_material_transport_and_alpha();
    test_material_copy_budget();
    test_material_vivid_precision();
    test_material_stacked_translucent();
    test_material_studio_lighting();
    test_material_grazing_and_rim_light();
    test_material_corner_bevel();
    test_material_rim_softness(argv[1]);
    test_material_metallic_and_absorption();
    test_material_emission_and_glow();
    test_material_dither_and_direct_swapchain();
    test_material_surface_edge_regressions();
    test_material_elevation_shadows();
    test_hide_dual_src_blend = test_profile == NOTE_10;
    assert(test_turned_optics() == 0);
    test_turned_glass_reference();
    test_hide_dual_src_blend = false;
    test_material_api_and_fallbacks();
    test_material_planner_and_sanitization();
    test_material_eligibility_and_compaction();
    test_material_prepared_and_early_out_parity();
    test_p2c_atlas_clip_bg_and_selective_uploads(argv[1]);
    test_p2a_separable_linear_backdrop();
    test_p2b_compact_instances_and_fast_pipelines(argv[1]);
    test_screen_space_backdrops();
    test_temporal_coherence_and_backdrop_reuse(argv[1]);
    test_lens_capacity_reuse_and_no_padding_bleed();
    test_text_optics_rendering(argv[1]);
    test_phase_b_images();
    printf("Note 10+ Vulkan 1.1: all shapes, 19-image page split, R8 and colour glyphs, "
           "Full/Reduced/Fallback pixels OK (max delta %d LSB)\n",
           max_channel_delta);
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
