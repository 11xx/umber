/* Tests for libumber_cpu glass: golden corpus parity, scalar reference parity, Vulkan parity, damage parity,
 * caching, nesting, fallbacks, and the 575 x 300 frame cost.
 * Usage: test_cpu_glass CORPUS_DIR REGULAR.ttf [--vulkan] [--bench] */
#define _POSIX_C_SOURCE 199309L
#include "corpus_scenes.h"
#include "cpu.h"
#include "material_ref.h"
#include "umber.h"
#include "umber_vulkan.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define RGBA(r, g, b, a) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec / 1e6;
}

static uint8_t *load_pam(const char *dir, const char *name, int *w, int *h) {
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    assert(f != NULL);
    assert(fseek(f, 0, SEEK_END) == 0);
    long sz = ftell(f);
    assert(sz > 0 && fseek(f, 0, SEEK_SET) == 0);
    char *raw = malloc((size_t)sz + 1u);
    assert(raw != NULL && fread(raw, 1u, (size_t)sz, f) == (size_t)sz);
    raw[sz] = 0;
    fclose(f);
    const char *end = strstr(raw, "ENDHDR\n");
    int d = 0, mv = 0;
    assert(end != NULL && sscanf(raw, "P7\nWIDTH %d\nHEIGHT %d\nDEPTH %d\nMAXVAL %d\n", w, h, &d, &mv) == 4);
    size_t off = (size_t)(end + 7 - raw);
    size_t bytes = (size_t)*w * (size_t)*h * 4u;
    assert(d == 4 && mv == 255 && (size_t)sz == off + bytes);
    uint8_t *rgba = malloc(bytes);
    assert(rgba != NULL);
    memcpy(rgba, raw + off, bytes);
    free(raw);
    return rgba;
}

/* Converts a native-endian premultiplied ARGB8888 buffer to premultiplied RGBA bytes. */
static void argb_to_rgba(const uint8_t *argb, int pixels, uint8_t *rgba) {
    for (int i = 0; i < pixels; i++) {
        uint32_t px = 0u;
        memcpy(&px, argb + (size_t)i * 4u, 4u);
        rgba[i * 4 + 0] = (uint8_t)(px >> 16);
        rgba[i * 4 + 1] = (uint8_t)(px >> 8);
        rgba[i * 4 + 2] = (uint8_t)px;
        rgba[i * 4 + 3] = (uint8_t)(px >> 24);
    }
}

static int max_diff(const uint8_t *a, const uint8_t *b, size_t bytes, size_t *where) {
    int worst = 0;
    for (size_t i = 0; i < bytes; i++) {
        int d = abs((int)a[i] - (int)b[i]);
        if (d > worst) {
            worst = d;
            if (where != NULL) {
                *where = i;
            }
        }
    }
    return worst;
}

static bool draw_argb(umber_cpu *c, const umber_frame *fr, int w, int h, uint8_t *argb) {
    umber_cpu_target t = {.pixels = argb, .width = w, .height = h, .stride = (size_t)w * 4u,
                          .format = UMBER_CPU_FORMAT_ARGB8888};
    return umber_cpu_draw_target(c, fr, &t);
}

static uint32_t corpus_commands(const corpus_scene *s, umber_command *cmds) {
    uint32_t n = 0;
    for (int k = 0; k < s->bg_count; k++) {
        const corpus_rect *r = &s->bg[k];
        cmds[n++] = (umber_command){.kind = r->punch ? UMBER_PUNCH : UMBER_FILL, .element = (uint32_t)(k + 1),
                                    .x = (float)r->x, .y = (float)r->y, .w = (float)r->w, .h = (float)r->h,
                                    .colour = r->colour};
    }
    umber_command lens = {.kind = UMBER_LENS, .element = 100, .x = s->box[0], .y = s->box[1], .w = s->box[2],
                          .h = s->box[3]};
    memcpy(lens.radii, s->radii, sizeof lens.radii);
    cmds[n++] = lens;
    if (s->border.enabled) {
        umber_command b = {.kind = UMBER_BORDER, .element = 103, .x = s->box[0], .y = s->box[1], .w = s->box[2],
                           .h = s->box[3], .colour = s->border.colour, .colour2 = s->border.colour2,
                           .p = {s->border.width, s->border.angle, s->border.mode, s->border.tail}};
        memcpy(b.radii, s->radii, sizeof b.radii);
        cmds[n++] = b;
    }
    return n;
}

static void test_corpus_golden(const char *corpus_dir) {
    char why[256] = "";
    umber_cpu *c = umber_cpu_open(NULL, 0, why, sizeof why);
    assert(c != NULL);
    umber_cpu_backdrop clear_backdrop = {0};
    assert(umber_cpu_set_backdrop(c, &clear_backdrop) && umber_cpu_has_backdrop(c));
    int checked = 0;
    for (int i = 0; i < CORPUS_SCENE_COUNT; i++) {
        const corpus_scene *s = &CORPUS_SCENES[i];
        if (s->turn_fb.enabled || (s->lens.waist > 0.0f && s->lens.span > 0.0f)) {
            continue;
        }
        int w = 0, h = 0;
        uint8_t *oracle = load_pam(corpus_dir, s->filename, &w, &h);
        assert(w == s->width && h == s->height);
        umber_command cmds[16];
        umber_lens lens = s->lens;
        umber_frame fr = {.commands = cmds, .count = corpus_commands(s, cmds), .lenses = &lens, .lens_count = 1,
                          .clear = s->clear};
        size_t bytes = (size_t)w * (size_t)h * 4u;
        uint8_t *argb = calloc(bytes, 1u);
        uint8_t *got = calloc(bytes, 1u);
        assert(argb != NULL && got != NULL && draw_argb(c, &fr, w, h, argb));
        argb_to_rgba(argb, w * h, got);
        size_t at = 0;
        int d = max_diff(oracle, got, bytes, &at);
        printf("cpu glass corpus %-16s max_diff=%d at (%zu,%zu)\n", s->name, d, (at / 4u) % (size_t)w,
               (at / 4u) / (size_t)w);
        assert(d <= 2);
        checked++;
        free(argb);
        free(got);
        free(oracle);
    }
    assert(checked >= 6);
    umber_cpu_close(c);
}

/* A deterministic backdrop with hard edges, gradients and saturated colour, premultiplied RGBA. */
static void make_backdrop(uint8_t *rgba, int w, int h, uint8_t alpha) {
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t *p = rgba + ((size_t)y * (size_t)w + (size_t)x) * 4u;
            int band = (x / 23 + y / 17) % 4;
            uint8_t r = (uint8_t)(band == 0 ? 230 : (x * 255) / (w - 1));
            uint8_t g = (uint8_t)(band == 1 ? 210 : (y * 255) / (h - 1));
            uint8_t b = (uint8_t)(band == 2 ? 240 : ((x + y) * 3) & 255);
            if (band == 3) {
                r = g = b = (uint8_t)(((x / 7 + y / 5) & 1) ? 250 : 12);
            }
            p[0] = (uint8_t)((r * alpha + 127) / 255);
            p[1] = (uint8_t)((g * alpha + 127) / 255);
            p[2] = (uint8_t)((b * alpha + 127) / 255);
            p[3] = alpha;
        }
    }
}

static umber_ref_material ref_of(const umber_material *m) {
    umber_ref_material r = umber_ref_default_material();
    memcpy(r.base_colour, m->base_colour, sizeof r.base_colour);
    r.metallic = m->metallic;
    r.roughness = m->roughness;
    memcpy(r.emission, m->emission, sizeof r.emission);
    r.transmission = m->transmission;
    r.frost = m->frost;
    r.frost_space = m->frost_space == UMBER_FROST_EXACT ? UMBER_REF_FROST_EXACT : UMBER_REF_FROST_LINEAR;
    r.refraction = m->refraction;
    r.ior = m->ior;
    memcpy(r.absorption, m->absorption, sizeof r.absorption);
    r.rim_band = m->rim_band;
    r.rim_curve = m->rim_curve;
    r.edge_gain = m->edge_gain;
    r.rim_scatter = m->rim_scatter;
    r.rim_softness = m->rim_softness;
    r.vivid = m->vivid;
    memcpy(r.tint, m->tint, sizeof r.tint);
    r.light_anchor = m->light_anchor == UMBER_ANCHOR_ELEMENT ? UMBER_REF_ANCHOR_ELEMENT : UMBER_REF_ANCHOR_SCREEN;
    memcpy(r.rim_light_colour, m->rim_light_colour, sizeof r.rim_light_colour);
    memcpy(r.rim_light_colour2, m->rim_light_colour2, sizeof r.rim_light_colour2);
    r.rim_light_width = m->rim_light_width;
    r.rim_light_angle = m->rim_light_angle;
    r.rim_light_tail = m->rim_light_tail;
    r.studio_gain = m->studio_gain;
    r.elevation = 0.0f;
    r.bulge = m->bulge;
    r.mitred_corners = (m->flags & UMBER_MATERIAL_FLAG_MITRED_CORNERS) != 0u;
    return r;
}

static umber_ref_studio ref_studio_default(void) {
    return umber_ref_default_studio();
}

enum { MAT_CASES = 7 };

static umber_material material_case(int i) {
    umber_material m = umber_default_material();
    m.transmission = 1.0f;
    m.frost = 6.0f;
    m.refraction = -11.0f;
    m.rim_band = 12.0f;
    m.rim_scatter = 6.0f;
    m.vivid = 0.4f;
    m.tint[0] = m.tint[1] = m.tint[2] = 1.0f;
    m.tint[3] = 0.07f;
    m.studio_gain = 0.0f;
    if (i == 1) {
        m.frost_space = UMBER_FROST_EXACT;
        m.rim_softness = 3.0f;
        m.rim_curve = 0.6f;
        m.edge_gain = 0.6f;
    } else if (i == 2) {
        m.studio_gain = 1.0f;
        m.rim_light_colour[0] = m.rim_light_colour[1] = m.rim_light_colour[2] = 1.0f;
        m.rim_light_colour[3] = 0.8f;
        m.rim_light_colour2[0] = m.rim_light_colour2[1] = m.rim_light_colour2[2] = 1.0f;
        m.rim_light_colour2[3] = 0.1f;
        m.rim_light_width = 1.5f;
        m.rim_light_tail = 0.5f;
    } else if (i == 3) {
        m.transmission = 0.6f;
        m.base_colour[0] = 0.2f;
        m.base_colour[1] = 0.4f;
        m.base_colour[2] = 0.9f;
        m.frost = 0.0f;
        m.refraction = 20.0f;
        m.bulge = 0.2f;
        m.absorption[0] = 0.01f;
    } else if (i == 4) {
        m.flags = UMBER_MATERIAL_FLAG_MITRED_CORNERS;
        m.frost = 1.25f;
        m.refraction = -32.0f;
        m.rim_band = 20.0f;
        m.rim_scatter = 24.0f;
        m.rim_curve = 0.3f;
        m.vivid = 0.7f;
    } else if (i == 5) {
        m.frost = 34.0f;
        m.vivid = 0.3f;
        m.studio_gain = 0.6f;
        m.light_anchor = UMBER_ANCHOR_ELEMENT;
    } else if (i == 6) {
        /* Clear glass whose rim mirrors what lies inside it. */
        m.frost_space = UMBER_FROST_EXACT;
        m.frost = 0.0f;
        m.refraction = 44.0f;
        m.rim_scatter = 0.0f;
        m.rim_softness = 1.5f;
        m.vivid = 0.0f;
        m.tint[3] = 0.0f;
    }
    return m;
}

static void material_case_radii(int i, float radii[4]) {
    float r = i == 4 ? 6.0f : (i == 0 ? 30.0f : (i == 6 ? 40.0f : 18.0f));
    radii[0] = radii[1] = radii[2] = radii[3] = r;
    if (i == 1) {
        radii[1] = 4.0f;
    }
}

static void test_reference_parity(void) {
    enum { W = 160, H = 112 };
    static uint8_t bd[W * H * 4];
    make_backdrop(bd, W, H, 255);
    char why[256] = "";
    umber_cpu *c = umber_cpu_open(NULL, 0, why, sizeof why);
    assert(c != NULL);
    umber_cpu_backdrop b = {.pixels = bd, .width = W, .height = H, .stride = W * 4u, .format = UMBER_CPU_FORMAT_RGBA8};
    assert(umber_cpu_set_backdrop(c, &b));
    for (int i = 0; i < MAT_CASES; i++) {
        umber_material m = material_case(i);
        umber_material_placement pl = umber_default_placement(0);
        umber_command cmd = {.kind = UMBER_MATERIAL, .x = 17.0f, .y = 13.0f, .w = 120.0f, .h = 80.0f};
        material_case_radii(i, cmd.radii);
        umber_studio studio = umber_default_studio();
        umber_frame fr = {.commands = &cmd, .count = 1, .materials = &m, .material_count = 1, .placements = &pl,
                          .placement_count = 1, .studio = &studio};
        static uint8_t argb[W * H * 4], got[W * H * 4], want[W * H * 4];
        assert(draw_argb(c, &fr, W, H, argb));
        argb_to_rgba(argb, W * H, got);
        memset(want, 0, sizeof want);
        umber_ref_material rm = ref_of(&m);
        umber_ref_studio rs = ref_studio_default();
        umber_ref_placement rp = {.box = {cmd.x, cmd.y, cmd.w, cmd.h}, .opacity = 1.0f, .viewport = {W, H}};
        memcpy(rp.radii, cmd.radii, sizeof rp.radii);
        assert(umber_ref_composite_rgba8(want, W, H, bd, &rm, &rs, &rp, false) == 1);
        size_t at = 0;
        int d = max_diff(want, got, sizeof want, &at);
        printf("cpu glass vs reference case %d max_diff=%d at (%zu,%zu)\n", i, d, (at / 4u) % W, (at / 4u) / W);
        assert(d <= 2);
    }
    umber_cpu_close(c);
}

static uint32_t stripe_commands(int w, int h, umber_command *cmds) {
    static const uint32_t cols[6] = {RGBA(218, 68, 52, 255),  RGBA(44, 174, 118, 255), RGBA(56, 112, 232, 255),
                                     RGBA(244, 212, 64, 255), RGBA(30, 22, 54, 255),   RGBA(245, 245, 250, 255)};
    uint32_t n = 0;
    for (int k = 0; k < 6; k++) {
        cmds[n++] = (umber_command){.kind = UMBER_FILL, .x = (float)(k * w / 6), .y = 0.0f, .w = (float)(w / 6 + 1),
                                    .h = (float)h, .colour = cols[k]};
    }
    cmds[n++] = (umber_command){.kind = UMBER_FILL, .x = 0.0f, .y = (float)(h / 3), .w = (float)w, .h = 9.0f,
                                .colour = RGBA(250, 250, 250, 255)};
    cmds[n++] = (umber_command){.kind = UMBER_FILL, .x = (float)(w / 2), .y = 0.0f, .w = 7.0f, .h = (float)h,
                                .colour = RGBA(10, 12, 20, 255)};
    return n;
}

/* Clear glass over its own frame leaves unbent pixels alone; the long way round must agree. */
static void test_in_frame_glass(void) {
    enum { W = 200, H = 120 };
    char why[256] = "";
    umber_cpu *near = umber_cpu_open(NULL, 0, why, sizeof why);
    umber_cpu *far = umber_cpu_open(NULL, 0, why, sizeof why);
    assert(near != NULL && far != NULL);
    static const uint8_t dot[4];
    umber_cpu_backdrop none = {0};
    umber_cpu_backdrop held = {.pixels = dot, .width = 1, .height = 1, .stride = 4u, .format = UMBER_CPU_FORMAT_RGBA8};
    assert(umber_cpu_set_backdrop(near, &none) && umber_cpu_set_backdrop(far, &held));
    static const uint32_t clears[2] = {0u, RGBA(20, 24, 30, 255)};
    for (int i = 0; i < 2; i++) {
        umber_command cmds[16];
        uint32_t n = stripe_commands(W, H, cmds);
        for (uint32_t k = 0; k < n; k++) {
            cmds[k].colour = (cmds[k].colour & 0x00FFFFFFu) | (i == 0 ? 0xA0000000u : 0xFF000000u);
        }
        umber_material m = material_case(6);
        umber_material_placement pl = umber_default_placement(0);
        pl.backdrop = n;
        cmds[n++] = (umber_command){.kind = UMBER_MATERIAL, .x = 12, .y = 10, .w = 176, .h = 100,
                                    .radii = {50, 50, 50, 50}};
        umber_frame fr = {.commands = cmds, .count = n, .clear = clears[i], .materials = &m, .material_count = 1,
                          .placements = &pl, .placement_count = 1};
        umber_frame bare = fr;
        bare.count = n - 1u;
        static uint8_t a[W * H * 4], b[W * H * 4], under[W * H * 4];
        assert(draw_argb(near, &fr, W, H, a) && draw_argb(far, &fr, W, H, b) && draw_argb(near, &bare, W, H, under));
        size_t at = 0;
        assert(max_diff(a, b, sizeof a, &at) <= 1);
        size_t middle = ((size_t)60 * W + 40u) * 4u;
        assert(memcmp(a + middle, under + middle, 120u * 4u) == 0);
        assert(max_diff(a, under, sizeof a, &at) > 60);
    }
    umber_cpu_close(near);
    umber_cpu_close(far);
}

/* Clear rims are drawn from kept geometry when the target already holds what they bend. Whatever moves beneath
 * them, they must match the same rims drawn from a capture. */
static void test_kept_rims(void) {
    enum { W = 200, H = 120, RIMS = 6, FRAMES = 3 };
    char why[256] = "";
    umber_cpu *near = umber_cpu_open(NULL, 0, why, sizeof why);
    umber_cpu *far = umber_cpu_open(NULL, 0, why, sizeof why);
    static const uint8_t dot[4];
    umber_cpu_backdrop none = {0};
    umber_cpu_backdrop held = {.pixels = dot, .width = 1, .height = 1, .stride = 4u, .format = UMBER_CPU_FORMAT_RGBA8};
    assert(near != NULL && far != NULL && umber_cpu_set_backdrop(near, &none) && umber_cpu_set_backdrop(far, &held));
    static const int32_t clip[4] = {0, 0, 90, 70};
    for (int i = 0; i < RIMS * FRAMES; i++) {
        int rim = i / FRAMES;
        umber_material m = umber_default_material();
        m.transmission = 1.0f;
        m.frost = m.studio_gain = 0.0f;
        m.flags = UMBER_MATERIAL_FLAG_EXACT | (rim == 4 ? UMBER_MATERIAL_FLAG_MITRED_CORNERS : 0u);
        m.refraction = rim == 1 ? -18.0f : 24.0f;
        m.rim_band = rim == 2 ? 30.0f : 12.0f;
        m.rim_softness = rim == 3 ? 0.0f : 0.3f * (float)(rim + 1);
        m.edge_gain = rim >= 4 ? 0.8f : 0.0f;
        umber_material_placement pl = umber_default_placement(0);
        pl.backdrop = 2;
        pl.opacity = rim == 5 ? 0.6f : 1.0f;
        float r = rim == 4 ? 4.0f : 34.0f;
        umber_command cmds[3] = {
            {.kind = UMBER_FILL, .x = 60, .y = 4, .w = 70, .h = 112, .colour = RGBA(40, 120, 210, 160)},
            {.kind = UMBER_FILL, .x = (float)(8 + 11 * i), .y = 6, .w = 9, .h = 100, .colour = RGBA(250, 200, 40, 255)},
            {.kind = UMBER_MATERIAL, .clip = rim == 2 ? 1 : 0, .x = 12, .y = 10, .w = 176, .h = 100,
             .radii = {r, r, r, r}},
        };
        umber_frame fr = {.commands = cmds, .count = 3, .clips = clip, .clip_count = 1, .materials = &m,
                          .material_count = 1, .placements = &pl, .placement_count = 1};
        static uint8_t a[W * H * 4], b[W * H * 4];
        size_t at = 0;
        assert(draw_argb(near, &fr, W, H, a) && draw_argb(far, &fr, W, H, b));
        assert(max_diff(a, b, sizeof a, &at) <= 1);
    }
    umber_cpu_close(near);
    umber_cpu_close(far);
}

/* A clip narrows what glass captures and must not change the pixels it leaves visible. */
static void test_clipped_glass(void) {
    enum { W = 320, H = 200 };
    char why[256] = "";
    umber_cpu *c = umber_cpu_open(NULL, 0, why, sizeof why);
    static uint8_t bd[W * H * 4], whole[W * H * 4], part[W * H * 4];
    make_backdrop(bd, W, H, 255);
    umber_cpu_backdrop b = {.pixels = bd, .width = W, .height = H, .stride = W * 4u, .format = UMBER_CPU_FORMAT_RGBA8};
    assert(c != NULL && umber_cpu_set_backdrop(c, &b));
    static const int32_t clip[4] = {150, 60, 57, 81};
    for (int i = 0; i < MAT_CASES; i++) {
        umber_material m = material_case(i);
        umber_material_placement pl = umber_default_placement(0);
        umber_command cmd = {.kind = UMBER_MATERIAL, .x = 10, .y = 12, .w = 290, .h = 170};
        material_case_radii(i, cmd.radii);
        umber_frame fr = {.commands = &cmd, .count = 1, .clips = clip, .clip_count = 1, .materials = &m,
                          .material_count = 1, .placements = &pl, .placement_count = 1};
        assert(draw_argb(c, &fr, W, H, whole));
        cmd.clip = 1;
        assert(draw_argb(c, &fr, W, H, part));
        for (int y = clip[1]; y < clip[1] + clip[3]; y++) {
            size_t off = ((size_t)y * W + (size_t)clip[0]) * 4u;
            assert(memcmp(whole + off, part + off, (size_t)clip[2] * 4u) == 0);
        }
    }
    umber_cpu_close(c);
}

static void test_turn_cache(void) {
    enum { S = 96 };
    char why[256] = "";
    umber_cpu *cpu = umber_cpu_open(NULL, 0, why, sizeof why);
    assert(cpu && umber_cpu_set_backdrop(cpu, &(umber_cpu_backdrop){0}));
    umber_lens lens = {.opacity = 1, .backdrop = UMBER_BACKDROP_SCREEN};
    umber_command cmds[] = {
        {.kind = UMBER_TURN, .w = S, .h = S, .p = {90}, .ref = 1, .reflect = UMBER_UNREFLECTED},
        {.kind = UMBER_FILL, .x = 12, .y = 26, .w = 68, .h = 12, .colour = RGBA(255, 0, 0, 255)},
        {.kind = UMBER_LENS, .w = S, .h = S, .plane = 1},
    };
    umber_frame frame = {.commands = cmds, .count = 3, .lenses = &lens, .lens_count = 1};
    uint8_t pixels[S * S * 4];
    assert(umber_cpu_draw(cpu, &frame, pixels, S, S));
    assert(pixels[(32 * S + 64) * 4] == 255 && pixels[(32 * S + 32) * 4] == 0);
    cmds[0].p[0] = -90;
    assert(umber_cpu_draw(cpu, &frame, pixels, S, S));
    assert(pixels[(32 * S + 64) * 4] == 0 && pixels[(32 * S + 32) * 4] == 255);

    /* Opposite turns about the centre share layer bounds but cover different pixels. */
    lens.tint[0] = lens.tint[3] = 1;
    lens.backdrop = 0;
    cmds[1] = (umber_command){.kind = UMBER_LENS, .x = 4, .y = 22, .w = 88, .h = 52};
    frame.count = 2;
    cmds[0].p[0] = 30;
    assert(umber_cpu_draw(cpu, &frame, pixels, S, S));
    assert(pixels[(20 * S + 20) * 4 + 3] == 255);
    cmds[0].p[0] = -30;
    umber_cpu_target target = {.pixels = pixels, .width = S, .height = S, .stride = S * 4};
    umber_cpu_rect tiles[] = {{0, 0, 32, S}, {32, 0, 32, S}, {64, 0, 32, S}};
    assert(umber_cpu_draw_damaged(cpu, &frame, &target, tiles, 3));
    assert(pixels[(20 * S + 20) * 4 + 3] == 0 && pixels[(20 * S + 75) * 4 + 3] == 255);
    umber_cpu_close(cpu);
}

static void test_vulkan_parity(void) {
    enum { W = 192, H = 128 };
    char why[512] = "";
    umber_vulkan_options opts = {.frames_in_flight = 2, .cpu_lenses = true};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    if (b == NULL) {
        printf("cpu glass vulkan parity skipped: %s\n", why);
        return;
    }
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(b, W, H, why, sizeof why);
    umber_cpu *c = umber_cpu_open(NULL, 0, why, sizeof why);
    assert(g != NULL && t != NULL && c != NULL);
    umber_cpu_backdrop clear_backdrop = {0};
    assert(umber_cpu_set_backdrop(c, &clear_backdrop));
    for (int test = 0; test < 2 * (MAT_CASES + 1); test++) {
        int i = test % (MAT_CASES + 1);
        umber_command cmds[16];
        uint32_t n = stripe_commands(W, H, cmds);
        uint32_t bd = n;
        umber_material m = material_case(i < MAT_CASES ? i : 0);
        umber_material_placement pl = umber_default_placement(0);
        pl.backdrop = bd;
        umber_lens lens = {.deviation = 11.0f, .reach = -11.0f, .band = 12.0f, .scatter = 4.0f, .vivid = 0.4f,
                           .opacity = 1.0f, .tint = {1, 1, 1, 0.07f}, .backdrop = bd, .rim_curve = 0.3f};
        umber_command glass = {.kind = i < MAT_CASES ? UMBER_MATERIAL : UMBER_LENS, .x = 22.0f, .y = 19.0f,
                               .w = 150.0f, .h = 92.0f};
        material_case_radii(i < MAT_CASES ? i : 0, glass.radii);
        if (test > MAT_CASES) {
            cmds[n++] = (umber_command){.kind = UMBER_TURN, .x = 8, .y = 6, .w = 160, .h = 100, .p = {6}, .ref = 1};
        }
        cmds[n++] = glass;
        umber_studio studio = umber_default_studio();
        umber_frame fr = {.commands = cmds, .count = n, .clear = RGBA(20, 24, 30, 255), .lenses = &lens,
                          .lens_count = 1, .materials = &m, .material_count = 1, .placements = &pl,
                          .placement_count = 1, .studio = &studio};
        static uint8_t gpu[W * H * 4], argb[W * H * 4], cpu[W * H * 4];
        umber_target_capture(t);
        assert(umber_draw(g, t, &fr, NULL) && umber_target_read(t, gpu, sizeof gpu));
        assert(draw_argb(c, &fr, W, H, argb));
        argb_to_rgba(argb, W * H, cpu);
        size_t at = 0;
        int d = max_diff(gpu, cpu, sizeof gpu, &at);
        printf("cpu glass vs vulkan case %d max_diff=%d at (%zu,%zu)\n", test, d, (at / 4u) % W, (at / 4u) / W);
        assert(d <= 3);
    }
    umber_cpu_close(c);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

static umber_frame panel_frame(umber_command *cmds, uint32_t *count, umber_lens *lenses, const char *text, int w,
                               int h) {
    uint32_t n = 0;
    lenses[0] = (umber_lens){.deviation = 11.0f, .reach = -11.0f, .band = 12.0f, .vivid = 0.4f, .opacity = 1.0f,
                             .tint = {1, 1, 1, 0.07f}, .backdrop = 0};
    lenses[1] = (umber_lens){.deviation = 0.25f, .reach = 24.0f, .band = 14.0f, .scatter = 32.0f, .vivid = 0.7f,
                             .opacity = 1.0f, .backdrop = 3};
    cmds[n++] = (umber_command){.kind = UMBER_LENS, .x = 0, .y = 0, .w = (float)w, .h = (float)h,
                                .radii = {26, 26, 26, 26}, .ref = 0};
    cmds[n++] = (umber_command){.kind = UMBER_BORDER, .x = 0, .y = 0, .w = (float)w, .h = (float)h,
                                .radii = {26, 26, 26, 26}, .colour = RGBA(255, 255, 255, 200),
                                .colour2 = RGBA(255, 255, 255, 30), .p = {1.5f, 60.0f, 2.0f, 0.5f}};
    cmds[n++] = (umber_command){.kind = UMBER_FILL, .x = 16, .y = 64, .w = (float)w - 32, .h = 40,
                                .radii = {10, 10, 10, 10}, .colour = RGBA(255, 255, 255, 40)};
    cmds[n++] = (umber_command){.kind = UMBER_LENS, .x = 24, .y = 18, .w = 120, .h = 34,
                                .radii = {17, 17, 17, 17}, .ref = 1};
    for (int row = 0; row < 5; row++) {
        cmds[n++] = (umber_command){.kind = UMBER_TEXT, .x = 28, .y = 70.0f + 44.0f * (float)row, .w = 400, .h = 28,
                                    .colour = RGBA(20, 20, 24, 255), .p = {16, 400, 0, 0}, .text = text,
                                    .length = (uint32_t)strlen(text)};
    }
    *count = n;
    return (umber_frame){.commands = cmds, .count = n, .lenses = lenses, .lens_count = 2, .clear = 0u};
}

static void test_damage_parity_and_caching(const char *font) {
    enum { W = 575, H = 300 };
    static uint8_t bd[W * H * 4];
    make_backdrop(bd, W, H, 255);
    umber_face face = {.path = font, .weight = 400};
    char why[256] = "";
    umber_cpu *a = umber_cpu_open(&face, 1, why, sizeof why);
    umber_cpu *b = umber_cpu_open(&face, 1, why, sizeof why);
    assert(a != NULL && b != NULL);
    umber_cpu_backdrop bk = {.pixels = bd, .width = W, .height = H, .stride = W * 4u,
                             .format = UMBER_CPU_FORMAT_RGBA8};
    assert(umber_cpu_set_backdrop(a, &bk) && umber_cpu_set_backdrop(b, &bk));
    umber_command cmds[16];
    umber_lens lenses[2];
    uint32_t n = 0;
    umber_frame fr = panel_frame(cmds, &n, lenses, "Liquid glass row", W, H);
    static uint8_t full[W * H * 4], dmg[W * H * 4], again[W * H * 4];
    assert(draw_argb(a, &fr, W, H, full));
    umber_cpu_glass_stats st = {0};
    umber_cpu_glass_stats_get(a, &st);
    printf("cpu glass panel: drawn=%llu builds=%llu hits=%llu tiles=%llu\n", (unsigned long long)st.drawn,
           (unsigned long long)st.take_builds, (unsigned long long)st.take_hits, (unsigned long long)st.layer_tiles);
    assert(st.drawn == 3 && st.take_builds == 2 && st.take_hits == 1 && st.cache_bytes > 0u);
    uint64_t tiles = st.layer_tiles;
    assert(draw_argb(a, &fr, W, H, again) && memcmp(full, again, sizeof full) == 0);
    umber_cpu_glass_stats_get(a, &st);
    assert(st.take_hits == 3 && st.take_builds == 2 && st.layer_tiles == tiles);
    for (size_t i = 0; i < sizeof dmg; i++) {
        dmg[i] = (uint8_t)(i * 131u);
    }
    umber_cpu_target tg = {.pixels = dmg, .width = W, .height = H, .stride = W * 4u,
                           .format = UMBER_CPU_FORMAT_ARGB8888};
    umber_cpu_rect rects[3] = {{0, 0, 70, 50}, {200, 90, 160, 120}, {500, 250, 75, 50}};
    assert(umber_cpu_draw_damaged(b, &fr, &tg, rects, 3));
    for (int k = 0; k < 3; k++) {
        for (int y = rects[k].y; y < rects[k].y + rects[k].h; y++) {
            size_t off = ((size_t)y * W + (size_t)rects[k].x) * 4u;
            assert(memcmp(full + off, dmg + off, (size_t)rects[k].w * 4u) == 0);
        }
    }
    umber_cpu_glass_stats sb = {0};
    umber_cpu_glass_stats_get(b, &sb);
    assert(sb.layer_tiles < tiles);
    umber_cpu_rect whole = {0, 0, W, H};
    assert(umber_cpu_draw_damaged(b, &fr, &tg, &whole, 1) && memcmp(full, dmg, sizeof full) == 0);
    bk.pixels = full;
    bk.format = UMBER_CPU_FORMAT_ARGB8888;
    assert(umber_cpu_set_backdrop(a, &bk));
    assert(draw_argb(a, &fr, W, H, again) && memcmp(full, again, sizeof full) != 0);
    umber_cpu_glass_stats_get(a, &st);
    uint64_t drawn = st.drawn;
    assert(drawn == 8);
    assert(umber_cpu_set_backdrop(a, NULL) && !umber_cpu_has_backdrop(a));
    umber_cpu_glass_stats_get(a, &st);
    assert(st.cache_bytes == 0u);
    assert(draw_argb(a, &fr, W, H, again));
    umber_cpu_glass_stats_get(a, &st);
    assert(st.drawn == drawn);
    umber_cpu_close(a);
    umber_cpu_close(b);
}

static void test_fallbacks_and_screen(void) {
    enum { W = 64, H = 48 };
    char why[256] = "";
    umber_cpu *c = umber_cpu_open(NULL, 0, why, sizeof why);
    assert(c != NULL);
    umber_lens folded = {.deviation = 2, .reach = -4, .band = 6, .opacity = 1, .fold = 24, .waist = 4, .span = 10,
                         .backdrop = 1, .fallbacks = 1};
    umber_command cmds[4] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(200, 30, 30, 255)},
        {.kind = UMBER_LENS, .x = 8, .y = 8, .w = 48, .h = 32},
        {.kind = UMBER_FILL, .x = 8, .y = 8, .w = 48, .h = 32, .colour = RGBA(0, 0, 255, 255)},
    };
    umber_frame fr = {.commands = cmds, .count = 3, .lenses = &folded, .lens_count = 1};
    static uint8_t px[W * H * 4];
    umber_cpu_backdrop clear_backdrop = {0};
    assert(umber_cpu_set_backdrop(c, &clear_backdrop));
    assert(draw_argb(c, &fr, W, H, px));
    uint32_t mid = 0;
    memcpy(&mid, px + ((size_t)24 * W + 32) * 4u, 4u);
    assert(mid == 0xFF0000FFu);
    folded.waist = 0.0f;
    assert(draw_argb(c, &fr, W, H, px));
    memcpy(&mid, px + ((size_t)24 * W + 32) * 4u, 4u);
    assert(((mid >> 16) & 0xFFu) > 150u && (mid & 0xFFu) < 60u);
    umber_lens screen = {.deviation = 0, .opacity = 1, .backdrop = UMBER_BACKDROP_SCREEN};
    umber_command sc[3] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(10, 200, 10, 255), .plane = 0},
        {.kind = UMBER_LENS, .x = 0, .y = 0, .w = W, .h = H, .plane = 1},
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = W, .h = H, .colour = RGBA(255, 0, 0, 255), .plane = 2},
    };
    umber_frame sf = {.commands = sc, .count = 2, .lenses = &screen, .lens_count = 1};
    assert(draw_argb(c, &sf, W, H, px));
    memcpy(&mid, px + ((size_t)24 * W + 32) * 4u, 4u);
    assert(((mid >> 8) & 0xFFu) > 150u);
    umber_cpu_glass_stats st0 = {0};
    umber_cpu_glass_stats_get(c, &st0);
    sf.count = 3;
    sc[2].colour = RGBA(255, 0, 0, 0);
    assert(draw_argb(c, &sf, W, H, px));
    umber_cpu_glass_stats st1 = {0};
    umber_cpu_glass_stats_get(c, &st1);
    assert(st1.take_builds == st0.take_builds && st1.take_hits == st0.take_hits + 1u);
    umber_cpu_backdrop bad = {.pixels = px, .width = 4, .height = 4, .stride = 8, .format = UMBER_CPU_FORMAT_RGBA8};
    assert(!umber_cpu_set_backdrop(c, &bad) && !umber_cpu_has_backdrop(c));

    /* Offset backdrop and RGBA8 / XRGB8888 / non-tight-stride targets. */
    enum { BW = 96, BH = 72 };
    uint8_t *big = calloc((size_t)BW * (size_t)BH * 4u, 1u);
    assert(big != NULL);
    make_backdrop(big, BW, BH, 255);
    umber_cpu_backdrop off = {.pixels = big, .width = BW, .height = BH, .stride = (size_t)BW * 4u,
                              .format = UMBER_CPU_FORMAT_RGBA8, .x = -16, .y = -12};
    assert(umber_cpu_set_backdrop(c, &off));
    umber_material mat = material_case(0);
    umber_material_placement pl = umber_default_placement(0);
    umber_command mcmd = {.kind = UMBER_MATERIAL, .x = 4, .y = 4, .w = 56, .h = 40, .radii = {12, 12, 12, 12}};
    umber_frame mf = {.commands = &mcmd, .count = 1, .materials = &mat, .material_count = 1, .placements = &pl,
                      .placement_count = 1, .clear = 0u};
    size_t stride = (size_t)(W + 5) * 4u;
    uint8_t *rgba_out = calloc((size_t)H * stride, 1u);
    uint8_t *xrgb_out = calloc((size_t)H * stride, 1u);
    assert(rgba_out != NULL && xrgb_out != NULL);
    umber_cpu_target t_rgba = {.pixels = rgba_out, .width = W, .height = H, .stride = stride,
                               .format = UMBER_CPU_FORMAT_RGBA8};
    umber_cpu_target t_xrgb = {.pixels = xrgb_out, .width = W, .height = H, .stride = stride,
                               .format = UMBER_CPU_FORMAT_XRGB8888};
    assert(umber_cpu_draw_target(c, &mf, &t_rgba) && umber_cpu_draw_target(c, &mf, &t_xrgb));
    /* Center pixel inside the glass must be opaque in RGBA8 and match XRGB8888 RGB channels. */
    const uint8_t *rp = rgba_out + (size_t)24 * stride + (size_t)32 * 4u;
    uint32_t xp = 0u;
    memcpy(&xp, xrgb_out + (size_t)24 * stride + (size_t)32 * 4u, 4u);
    assert(rp[3] == 255u && (xp >> 24) == 255u);
    assert(abs((int)rp[0] - (int)((xp >> 16) & 0xFFu)) <= 1);
    assert(abs((int)rp[1] - (int)((xp >> 8) & 0xFFu)) <= 1);
    assert(abs((int)rp[2] - (int)(xp & 0xFFu)) <= 1);
    free(rgba_out);
    free(xrgb_out);
    free(big);
    umber_cpu_close(c);
}

static void bench(const char *font) {
    enum { W = 575, H = 300, ROUNDS = 200 };
    static uint8_t bd[W * H * 4];
    make_backdrop(bd, W, H, 255);
    umber_face face = {.path = font, .weight = 400};
    char why[256] = "";
    umber_cpu *c = umber_cpu_open(&face, 1, why, sizeof why);
    assert(c != NULL);
    umber_cpu_backdrop bk = {.pixels = bd, .width = W, .height = H, .stride = W * 4u,
                             .format = UMBER_CPU_FORMAT_RGBA8};
    umber_command cmds[16];
    umber_lens lenses[2];
    uint32_t n = 0;
    umber_frame fr = panel_frame(cmds, &n, lenses, "Liquid glass row", W, H);
    static uint8_t px[W * H * 4];
    umber_frame plain = fr;
    plain.count = 0;
    double t0 = now_ms();
    for (int i = 0; i < ROUNDS; i++) {
        assert(draw_argb(c, &fr, W, H, px));
    }
    double no_glass = (now_ms() - t0) / ROUNDS;
    double set0 = now_ms();
    assert(umber_cpu_set_backdrop(c, &bk));
    double set_ms = now_ms() - set0;
    double c0 = now_ms();
    assert(draw_argb(c, &fr, W, H, px));
    double cold = now_ms() - c0;
    umber_cpu_glass_stats st = {0};
    const char *cold_env = getenv("UMBER_GLASS_BENCH_COLD");
    for (int i = 0; cold_env != NULL && i < atoi(cold_env); i++) {
        assert(umber_cpu_set_backdrop(c, &bk) && draw_argb(c, &fr, W, H, px));
    }
    umber_cpu_glass_stats_get(c, &st);
    t0 = now_ms();
    for (int i = 0; i < ROUNDS; i++) {
        assert(draw_argb(c, &fr, W, H, px));
    }
    double warm = (now_ms() - t0) / ROUNDS;
    umber_cpu_target tg = {.pixels = px, .width = W, .height = H, .stride = W * 4u,
                           .format = UMBER_CPU_FORMAT_ARGB8888};
    umber_cpu_rect caret = {28, 70, 200, 28};
    t0 = now_ms();
    for (int i = 0; i < ROUNDS; i++) {
        assert(umber_cpu_draw_damaged(c, &fr, &tg, &caret, 1));
    }
    double damaged = (now_ms() - t0) / ROUNDS;
    umber_cpu_glass_stats_get(c, &st);
    printf("cpu glass bench %dx%d: no-backdrop frame %.3f ms, set_backdrop %.3f ms, cold glass frame %.3f ms "
           "(takes %.3f ms, tiles %.3f ms), warm full frame %.3f ms, 200x28 damage %.3f ms, cache %.2f MiB\n",
           W, H, no_glass, set_ms, cold, (double)st.take_ns / 1e6, (double)st.layer_ns / 1e6, warm, damaged,
           (double)st.cache_bytes / 1048576.0);
    /* Also measure transmissive UMBER_MATERIAL at 575x300 (Liquid Glass panel). */
    umber_material mat = material_case(2);
    umber_material_placement pl = umber_default_placement(0);
    umber_command mcmds[8];
    mcmds[0] = (umber_command){.kind = UMBER_MATERIAL, .x = 0, .y = 0, .w = (float)W, .h = (float)H,
                               .radii = {26, 26, 26, 26}, .ref = 0};
    for (int row = 0; row < 5; row++) {
        mcmds[1 + row] = (umber_command){.kind = UMBER_TEXT, .x = 28, .y = 70.0f + 44.0f * (float)row, .w = 400,
                                         .h = 28, .colour = RGBA(20, 20, 24, 255), .p = {16, 400, 0, 0},
                                         .text = "Liquid glass row", .length = 16};
    }
    umber_studio studio = umber_default_studio();
    umber_frame mfr = {.commands = mcmds, .count = 6, .materials = &mat, .material_count = 1, .placements = &pl,
                       .placement_count = 1, .studio = &studio, .clear = 0u};
    assert(umber_cpu_set_backdrop(c, &bk));
    double mc0 = now_ms();
    assert(draw_argb(c, &mfr, W, H, px));
    double mat_cold = now_ms() - mc0;
    t0 = now_ms();
    for (int i = 0; i < ROUNDS; i++) {
        assert(draw_argb(c, &mfr, W, H, px));
    }
    double mat_warm = (now_ms() - t0) / ROUNDS;
    printf("cpu glass material bench %dx%d: cold %.3f ms, warm full frame %.3f ms\n", W, H, mat_cold, mat_warm);
    (void)plain;
    umber_cpu_close(c);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    assert(argc >= 3);
    bool vulkan = false;
    bool do_bench = false;
    for (int i = 3; i < argc; i++) {
        vulkan = vulkan || strcmp(argv[i], "--vulkan") == 0;
        do_bench = do_bench || strcmp(argv[i], "--bench") == 0;
    }
    if (do_bench) {
        bench(argv[2]);
        return 0;
    }
    test_corpus_golden(argv[1]);
    test_reference_parity();
    test_in_frame_glass();
    test_kept_rims();
    test_clipped_glass();
    test_damage_parity_and_caching(argv[2]);
    test_fallbacks_and_screen();
    test_turn_cache();
    if (vulkan) {
        test_vulkan_parity();
    }
    printf("test_cpu_glass OK\n");
    return 0;
}
