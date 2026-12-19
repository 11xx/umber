/* Private cross-TU definitions for libumber_cpu; never installed publicly. */
#ifndef UMBER_CPU_INTERNAL_H
#define UMBER_CPU_INTERNAL_H

#include "cpu.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb-ft.h>
#include <hb.h>

enum {
    CPU_GLYPH_CACHE_SLOTS = 2048,
    CPU_CLUSTER_CACHE_SLOTS = 128,
    CPU_CLUSTER_CACHE_BUCKETS = 256,
    CPU_CLUSTER_CACHE_MAX_KEY_BYTES = 64 << 10,
    CPU_CLUSTER_CACHE_MAX_BYTES = 4 << 20,
    CPU_CLUSTER_NONE = -1,
};

typedef struct cpu_cluster_span {
    float vis_x0;
    float vis_x1;
    uint32_t byte_start;
    uint32_t byte_end;
    bool rtl;
} cpu_cluster_span;

typedef struct cpu_cluster_key {
    int px;
    int weight;
    uint32_t family;
    uint32_t length;
    bool text_quarter;
} cpu_cluster_key;

typedef struct cpu_cluster_entry {
    uint64_t hash;
    cpu_cluster_key key;
    void *storage;
    cpu_cluster_span *clusters;
    char *text;
    uint32_t count;
    float advance;
    float line_height;
    bool monotonic_ltr;
    size_t bytes;
    int16_t lru_prev;
    int16_t lru_next;
    int16_t hash_prev;
    int16_t hash_next;
    bool active;
} cpu_cluster_entry;

typedef struct cpu_cluster_cache {
    cpu_cluster_entry entries[CPU_CLUSTER_CACHE_SLOTS];
    int16_t buckets[CPU_CLUSTER_CACHE_BUCKETS];
    int16_t lru_head;
    int16_t lru_tail;
    int16_t free_head;
    uint32_t count;
    size_t bytes;
} cpu_cluster_cache;

typedef struct cpu_image_entry {
    int width;
    int height;
    uint8_t *rgba;
    void (*free_fn)(void *ctx, uint8_t *rgba);
    void *free_ctx;
} cpu_image_entry;

typedef struct cpu_face_entry {
    FT_Face ft_face;
    hb_font_t *hb_font;
    uint8_t *font_data;
    int family;
    int weight;
    uint16_t group;
    int default_load_flags;
    int current_px;
    float strike_scale;
} cpu_face_entry;

typedef struct cpu_glyph_entry {
    uint64_t key;
    bool used;
    bool is_color;
    bool embedded_bitmap;
    int width;
    int height;
    int left;
    int top;
    uint8_t *bitmap;
} cpu_glyph_entry;

typedef struct cpu_glass_state cpu_glass_state;

struct umber_cpu {
    cpu_glass_state *glass;
    uint64_t image_generation;
    FT_Library ft;
    cpu_face_entry faces[UMBER_MAX_FACES];
    int face_count;
    hb_buffer_t *hb_buf;
    cpu_glyph_entry cache[CPU_GLYPH_CACHE_SLOTS];
    cpu_image_entry *images;
    uint32_t image_cap;
    umber_text_optics text_optics;
    bool text_quarter;
    cpu_cluster_cache cluster_cache;
    cpu_cluster_span *cluster_scratch;
    uint32_t cluster_scratch_cap;
};

static inline float cpu_clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline void cpu_unpack_rgba(uint32_t c, uint8_t out[4]) {
    out[0] = (uint8_t)(c & 0xFFu);
    out[1] = (uint8_t)((c >> 8) & 0xFFu);
    out[2] = (uint8_t)((c >> 16) & 0xFFu);
    out[3] = (uint8_t)((c >> 24) & 0xFFu);
}

static inline void cpu_blend_pixel(uint8_t *dst, uint8_t sr, uint8_t sg, uint8_t sb, uint32_t sa) {
    if (sa == 0u) {
        return;
    }
    if (sa >= 255u) {
        dst[0] = sr;
        dst[1] = sg;
        dst[2] = sb;
        dst[3] = 255u;
        return;
    }
    uint32_t inv = 255u - sa;
    dst[0] = (uint8_t)((sr * sa + dst[0] * inv + 127u) / 255u);
    dst[1] = (uint8_t)((sg * sa + dst[1] * inv + 127u) / 255u);
    dst[2] = (uint8_t)((sb * sa + dst[2] * inv + 127u) / 255u);
    uint32_t out_a = sa + (dst[3] * inv + 127u) / 255u;
    dst[3] = (uint8_t)(out_a > 255u ? 255u : out_a);
}

typedef struct cpu_surface {
    uint8_t *pixels;
    int width;
    int height;
    size_t stride;
    umber_cpu_format format;
    int clip_x0;
    int clip_y0;
    int clip_x1;
    int clip_y1;
} cpu_surface;

static inline void cpu_pack_clear_pixel(const uint8_t c[4], umber_cpu_format fmt, uint8_t out[4]) {
    if (fmt == UMBER_CPU_FORMAT_RGBA8) {
        memcpy(out, c, 4u);
        return;
    }
    uint32_t a = c[3];
    uint32_t pr = a == 255u ? c[0] : ((uint32_t)c[0] * a + 127u) / 255u;
    uint32_t pg = a == 255u ? c[1] : ((uint32_t)c[1] * a + 127u) / 255u;
    uint32_t pb = a == 255u ? c[2] : ((uint32_t)c[2] * a + 127u) / 255u;
    uint32_t oa = fmt == UMBER_CPU_FORMAT_XRGB8888 ? 255u : a;
    uint32_t px = (oa << 24) | (pr << 16) | (pg << 8) | pb;
    memcpy(out, &px, 4u);
}

static inline void cpu_blend_pixel_fmt(uint8_t *dst, umber_cpu_format fmt, uint8_t sr, uint8_t sg, uint8_t sb,
                                       uint32_t sa) {
    if (fmt == UMBER_CPU_FORMAT_RGBA8) {
        cpu_blend_pixel(dst, sr, sg, sb, sa);
        return;
    }
    if (sa == 0u) {
        return;
    }
    if (sa >= 255u) {
        uint32_t px = (UINT32_C(255) << 24) | ((uint32_t)sr << 16) | ((uint32_t)sg << 8) | (uint32_t)sb;
        memcpy(dst, &px, 4u);
        return;
    }
    uint32_t dpx = 0u;
    memcpy(&dpx, dst, 4u);
    uint32_t db = dpx & 0xFFu;
    uint32_t dg = (dpx >> 8) & 0xFFu;
    uint32_t dr = (dpx >> 16) & 0xFFu;
    uint32_t da = (dpx >> 24) & 0xFFu;
    uint32_t inv = 255u - sa;
    uint32_t r = ((uint32_t)sr * sa + dr * inv + 127u) / 255u;
    uint32_t g = ((uint32_t)sg * sa + dg * inv + 127u) / 255u;
    uint32_t b = ((uint32_t)sb * sa + db * inv + 127u) / 255u;
    uint32_t oa = 255u;
    if (fmt == UMBER_CPU_FORMAT_ARGB8888) {
        oa = sa + (da * inv + 127u) / 255u;
        if (oa > 255u) {
            oa = 255u;
        }
    }
    uint32_t opx = (oa << 24) | (r << 16) | (g << 8) | b;
    memcpy(dst, &opx, 4u);
}

static inline void cpu_punch_pixel_fmt(uint8_t *dst, umber_cpu_format fmt, float cov) {
    if (fmt == UMBER_CPU_FORMAT_RGBA8) {
        if (cov >= 1.0f) {
            dst[0] = dst[1] = dst[2] = dst[3] = 0u;
        } else {
            uint32_t keep = (uint32_t)((1.0f - cov) * 255.0f + 0.5f);
            for (int k = 0; k < 4; k++) {
                dst[k] = (uint8_t)(((uint32_t)dst[k] * keep + 127u) / 255u);
            }
        }
        return;
    }
    if (cov >= 1.0f) {
        uint32_t px = fmt == UMBER_CPU_FORMAT_XRGB8888 ? UINT32_C(0xFF000000) : 0u;
        memcpy(dst, &px, 4u);
        return;
    }
    uint32_t dpx = 0u;
    memcpy(&dpx, dst, 4u);
    uint32_t keep = (uint32_t)((1.0f - cov) * 255.0f + 0.5f);
    uint32_t b = ((dpx & 0xFFu) * keep + 127u) / 255u;
    uint32_t g = (((dpx >> 8) & 0xFFu) * keep + 127u) / 255u;
    uint32_t r = (((dpx >> 16) & 0xFFu) * keep + 127u) / 255u;
    uint32_t a = fmt == UMBER_CPU_FORMAT_XRGB8888 ? 255u : ((((dpx >> 24) & 0xFFu) * keep + 127u) / 255u);
    uint32_t opx = (a << 24) | (r << 16) | (g << 8) | b;
    memcpy(dst, &opx, 4u);
}

/* Commands one draw visits: [0, end), or with SCREEN only those below PLANE_LIMIT in SOURCES. */
typedef struct cpu_draw_scope {
    uint32_t end;
    uint32_t sources;
    uint32_t depth;
    uint16_t plane_limit;
    bool screen;
} cpu_draw_scope;

void umber_cpu_priv_draw_commands(umber_cpu *c, const umber_frame *frame, const cpu_surface *surf,
                                  const cpu_draw_scope *scope);
bool umber_cpu_priv_glass_ready(const umber_cpu *c, const umber_frame *frame, const umber_command *cmd, uint32_t depth);
void umber_cpu_priv_draw_glass(umber_cpu *c, const umber_frame *frame, const cpu_surface *surf, uint32_t index,
                               uint32_t depth);
void umber_cpu_priv_glass_free(umber_cpu *c);
bool umber_cpu_priv_rect_bounds(const umber_frame *frame, uint16_t clip_idx, const cpu_surface *surf, float fx0,
                                float fy0, float fx1, float fy1, int *x0, int *y0, int *x1, int *y1);
bool umber_cpu_priv_text_init(umber_cpu *c, const umber_face *faces, int face_count, char *why, size_t why_size);
void umber_cpu_priv_text_deinit(umber_cpu *c);
void umber_cpu_priv_draw_text(umber_cpu *c, const cpu_surface *surf, const umber_frame *frame,
                              const umber_command *cmd);

#endif
