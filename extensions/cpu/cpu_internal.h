/* Private cross-TU definitions for libumber_cpu; never installed publicly. */
#ifndef UMBER_CPU_INTERNAL_H
#define UMBER_CPU_INTERNAL_H

#include "cpu.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(__SSE2__)
#include <emmintrin.h>
#endif

#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb-ft.h>
#include <hb.h>

enum {
    CPU_GLYPH_CACHE_SLOTS = 2048,
    CPU_ALPHA_LUT_SLOTS = 8,
    CPU_SHAPED_CACHE_SETS = 128,
    CPU_SHAPED_CACHE_WAYS = 2,
    CPU_SHAPED_CACHE_MAX_LEN = 512,
    CPU_SHAPED_CACHE_MAX_GLYPHS = 512,
    CPU_CLUSTER_CACHE_SLOTS = 128,
    CPU_CLUSTER_CACHE_BUCKETS = 256,
    CPU_CLUSTER_CACHE_MAX_KEY_BYTES = 64 << 10,
    CPU_CLUSTER_CACHE_MAX_BYTES = 4 << 20,
    CPU_CLUSTER_NONE = -1,
};

typedef struct cpu_alpha_lut_entry {
    uint32_t colour;
    bool valid;
    uint8_t lut[256];
} cpu_alpha_lut_entry;

typedef struct cpu_shaped_glyph {
    uint32_t codepoint;
    float gx;
    float oy;
    float scale;
    uint16_t face_idx;
    uint16_t line_face;
    int16_t smear;
    uint8_t phases;
} cpu_shaped_glyph;

typedef struct cpu_shaped_entry {
    uint64_t hash;
    int px;
    int weight;
    uint32_t family;
    uint32_t length;
    bool text_quarter;
    bool used;
    bool has_ink_bounds;
    bool has_any_ink;
    float ink_left;
    float ink_top;
    float ink_bot;
    float ink_min_x;
    float ink_max_x;
    uint32_t glyph_count;
    void *storage;
    cpu_shaped_glyph *glyphs;
    char *text;
} cpu_shaped_entry;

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
    umber_cpu_draw_stats draw_stats;
    cpu_alpha_lut_entry alpha_luts[CPU_ALPHA_LUT_SLOTS];
    uint32_t alpha_lut_next;
    cpu_shaped_entry shaped_cache[CPU_SHAPED_CACHE_SETS * CPU_SHAPED_CACHE_WAYS];
    uint8_t shaped_replace[CPU_SHAPED_CACHE_SETS];
    cpu_cluster_cache cluster_cache;
    cpu_cluster_span *cluster_scratch;
    uint32_t cluster_scratch_cap;
};

static inline float cpu_clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

/* Exact rounded division by 255 for all products in [0, 65025]. */
static inline uint32_t cpu_div255(uint32_t v) {
    uint32_t t = v + 128u;
    return (t + (t >> 8)) >> 8;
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
    dst[0] = (uint8_t)cpu_div255((uint32_t)sr * sa + (uint32_t)dst[0] * inv);
    dst[1] = (uint8_t)cpu_div255((uint32_t)sg * sa + (uint32_t)dst[1] * inv);
    dst[2] = (uint8_t)cpu_div255((uint32_t)sb * sa + (uint32_t)dst[2] * inv);
    uint32_t out_a = sa + cpu_div255((uint32_t)dst[3] * inv);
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
    uint32_t pr = a == 255u ? c[0] : cpu_div255((uint32_t)c[0] * a);
    uint32_t pg = a == 255u ? c[1] : cpu_div255((uint32_t)c[1] * a);
    uint32_t pb = a == 255u ? c[2] : cpu_div255((uint32_t)c[2] * a);
    uint32_t oa = fmt == UMBER_CPU_FORMAT_XRGB8888 ? 255u : a;
    uint32_t px = (oa << 24) | (pr << 16) | (pg << 8) | pb;
    memcpy(out, &px, 4u);
}

static inline void cpu_fill_span_u32(uint8_t *dst, int count, uint32_t px) {
    if (count <= 0) {
        return;
    }
    if (px == 0u) {
        memset(dst, 0, (size_t)count * 4u);
        return;
    }
    int i = 0;
#if defined(__SSE2__)
    __m128i vpx = _mm_set1_epi32((int)px);
    for (; i + 4 <= count; i += 4) {
        _mm_storeu_si128((__m128i *)(dst + (size_t)i * 4u), vpx);
    }
#endif
    for (; i < count; i++) {
        memcpy(dst + (size_t)i * 4u, &px, 4u);
    }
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
    uint32_t inv = 255u - sa;
    uint32_t rb = (dpx & 0x00FF00FFu) * inv + (((uint32_t)sr * sa) << 16 | ((uint32_t)sb * sa)) + 0x00800080u;
    rb = ((rb + ((rb >> 8) & 0x00FF00FFu)) >> 8) & 0x00FF00FFu;
    uint32_t ga = ((dpx >> 8) & 0x00FF00FFu) * inv + (((255u * sa) << 16) | ((uint32_t)sg * sa)) + 0x00800080u;
    ga = ((ga + ((ga >> 8) & 0x00FF00FFu)) >> 8) & 0x00FF00FFu;
    uint32_t opx =
        fmt == UMBER_CPU_FORMAT_ARGB8888 ? (rb | (ga << 8)) : (UINT32_C(0xFF000000) | rb | ((ga & 0xFFu) << 8));
    memcpy(dst, &opx, 4u);
}

static inline void cpu_blend_span_const(uint8_t *dst, int count, umber_cpu_format fmt, uint8_t sr, uint8_t sg,
                                        uint8_t sb, uint32_t sa) {
    if (count <= 0 || sa == 0u) {
        return;
    }
    if (sa >= 255u) {
        uint8_t raw[4] = {sr, sg, sb, 255u};
        uint8_t packed[4];
        cpu_pack_clear_pixel(raw, fmt, packed);
        uint32_t px = 0u;
        memcpy(&px, packed, 4u);
        cpu_fill_span_u32(dst, count, px);
        return;
    }
    uint32_t inv = 255u - sa;
    int i = 0;
#if defined(__SSE2__)
    if (count >= 4) {
        __m128i zero = _mm_setzero_si128();
        __m128i vinv = _mm_set1_epi16((short)inv);
        uint16_t c0 = (uint16_t)((fmt == UMBER_CPU_FORMAT_RGBA8 ? (uint32_t)sr : (uint32_t)sb) * sa + 128u);
        uint16_t c1 = (uint16_t)((uint32_t)sg * sa + 128u);
        uint16_t c2 = (uint16_t)((fmt == UMBER_CPU_FORMAT_RGBA8 ? (uint32_t)sb : (uint32_t)sr) * sa + 128u);
        uint16_t c3 = (uint16_t)(255u * sa + 128u);
        __m128i vsrc =
            _mm_set_epi16((short)c3, (short)c2, (short)c1, (short)c0, (short)c3, (short)c2, (short)c1, (short)c0);
        __m128i alpha_or =
            fmt == UMBER_CPU_FORMAT_XRGB8888 ? _mm_set1_epi32((int)UINT32_C(0xFF000000)) : _mm_setzero_si128();
        for (; i + 4 <= count; i += 4) {
            __m128i v = _mm_loadu_si128((const __m128i *)(dst + (size_t)i * 4u));
            __m128i lo = _mm_add_epi16(_mm_mullo_epi16(_mm_unpacklo_epi8(v, zero), vinv), vsrc);
            __m128i hi = _mm_add_epi16(_mm_mullo_epi16(_mm_unpackhi_epi8(v, zero), vinv), vsrc);
            lo = _mm_srli_epi16(_mm_add_epi16(lo, _mm_srli_epi16(lo, 8)), 8);
            hi = _mm_srli_epi16(_mm_add_epi16(hi, _mm_srli_epi16(hi, 8)), 8);
            __m128i out = _mm_or_si128(_mm_packus_epi16(lo, hi), alpha_or);
            _mm_storeu_si128((__m128i *)(dst + (size_t)i * 4u), out);
        }
    }
#endif
    dst += (size_t)i * 4u;
    int rem = count - i;
    if (rem <= 0) {
        return;
    }
    if (fmt == UMBER_CPU_FORMAT_RGBA8) {
        uint32_t sra = (uint32_t)sr * sa;
        uint32_t sga = (uint32_t)sg * sa;
        uint32_t sba = (uint32_t)sb * sa;
        for (int k = 0; k < rem; k++, dst += 4) {
            dst[0] = (uint8_t)cpu_div255(sra + (uint32_t)dst[0] * inv);
            dst[1] = (uint8_t)cpu_div255(sga + (uint32_t)dst[1] * inv);
            dst[2] = (uint8_t)cpu_div255(sba + (uint32_t)dst[2] * inv);
            uint32_t oa = sa + cpu_div255((uint32_t)dst[3] * inv);
            dst[3] = (uint8_t)(oa > 255u ? 255u : oa);
        }
        return;
    }
    uint32_t srb_a = (((uint32_t)sr * sa) << 16) | ((uint32_t)sb * sa);
    uint32_t sga_a = ((255u * sa) << 16) | ((uint32_t)sg * sa);
    if (fmt == UMBER_CPU_FORMAT_ARGB8888) {
        for (int k = 0; k < rem; k++, dst += 4) {
            uint32_t dpx = 0u;
            memcpy(&dpx, dst, 4u);
            uint32_t rb = (dpx & 0x00FF00FFu) * inv + srb_a + 0x00800080u;
            rb = ((rb + ((rb >> 8) & 0x00FF00FFu)) >> 8) & 0x00FF00FFu;
            uint32_t ga = ((dpx >> 8) & 0x00FF00FFu) * inv + sga_a + 0x00800080u;
            ga = ((ga + ((ga >> 8) & 0x00FF00FFu)) >> 8) & 0x00FF00FFu;
            uint32_t opx = rb | (ga << 8);
            memcpy(dst, &opx, 4u);
        }
        return;
    }
    uint32_t sga_x = (uint32_t)sg * sa;
    for (int k = 0; k < rem; k++, dst += 4) {
        uint32_t dpx = 0u;
        memcpy(&dpx, dst, 4u);
        uint32_t rb = (dpx & 0x00FF00FFu) * inv + srb_a + 0x00800080u;
        rb = ((rb + ((rb >> 8) & 0x00FF00FFu)) >> 8) & 0x00FF00FFu;
        uint32_t g = cpu_div255(((dpx >> 8) & 0xFFu) * inv + sga_x);
        uint32_t opx = UINT32_C(0xFF000000) | rb | (g << 8);
        memcpy(dst, &opx, 4u);
    }
}

/* Blends COUNT straight RGBA8 pixels (R low) over DST, with the rounding of cpu_blend_pixel_fmt. */
static inline void cpu_blend_texels(uint8_t *dst, const uint32_t *src, int count, umber_cpu_format fmt) {
    int i = 0;
#if defined(__SSE2__)
    const __m128i zero = _mm_setzero_si128();
    const __m128i alpha = _mm_set1_epi32((int)UINT32_C(0xFF000000));
    const __m128i low = _mm_set1_epi32(0x000000FF);
    const __m128i green = _mm_set1_epi32(0x0000FF00);
    for (; i + 4 <= count; i += 4) {
        __m128i s = _mm_loadu_si128((const __m128i *)(const void *)(src + i));
        __m128i a = _mm_and_si128(s, alpha);
        if (_mm_movemask_epi8(_mm_cmpeq_epi32(a, zero)) == 0xFFFF) {
            continue;
        }
        if (fmt != UMBER_CPU_FORMAT_RGBA8) {
            __m128i r = _mm_slli_epi32(_mm_and_si128(s, low), 16);
            __m128i b = _mm_and_si128(_mm_srli_epi32(s, 16), low);
            s = _mm_or_si128(_mm_or_si128(r, b), _mm_or_si128(_mm_and_si128(s, green), a));
        }
        __m128i *at = (__m128i *)(void *)(dst + (size_t)i * 4u);
        if (_mm_movemask_epi8(_mm_cmpeq_epi32(a, alpha)) == 0xFFFF) {
            _mm_storeu_si128(at, s);
            continue;
        }
        __m128i d = _mm_loadu_si128(at);
        __m128i full = _mm_or_si128(s, alpha);
        __m128i out[2];
        for (int half = 0; half < 2; half++) {
            __m128i sv = half ? _mm_unpackhi_epi8(s, zero) : _mm_unpacklo_epi8(s, zero);
            __m128i fv = half ? _mm_unpackhi_epi8(full, zero) : _mm_unpacklo_epi8(full, zero);
            __m128i dv = half ? _mm_unpackhi_epi8(d, zero) : _mm_unpacklo_epi8(d, zero);
            __m128i sa = _mm_shufflehi_epi16(_mm_shufflelo_epi16(sv, 0xFF), 0xFF);
            __m128i inv = _mm_sub_epi16(_mm_set1_epi16(255), sa);
            __m128i v = _mm_add_epi16(_mm_mullo_epi16(fv, sa), _mm_mullo_epi16(dv, inv));
            v = _mm_add_epi16(v, _mm_set1_epi16(128));
            out[half] = _mm_srli_epi16(_mm_add_epi16(v, _mm_srli_epi16(v, 8)), 8);
        }
        __m128i packed = _mm_packus_epi16(out[0], out[1]);
        _mm_storeu_si128(at, fmt == UMBER_CPU_FORMAT_XRGB8888 ? _mm_or_si128(packed, alpha) : packed);
    }
#endif
    for (; i < count; i++) {
        uint32_t s = src[i];
        cpu_blend_pixel_fmt(dst + (size_t)i * 4u, fmt, (uint8_t)s, (uint8_t)(s >> 8), (uint8_t)(s >> 16), s >> 24);
    }
}

static inline void cpu_punch_pixel_fmt(uint8_t *dst, umber_cpu_format fmt, float cov) {
    if (fmt == UMBER_CPU_FORMAT_RGBA8) {
        if (cov >= 1.0f) {
            dst[0] = dst[1] = dst[2] = dst[3] = 0u;
        } else {
            uint32_t keep = (uint32_t)((1.0f - cov) * 255.0f + 0.5f);
            for (int k = 0; k < 4; k++) {
                dst[k] = (uint8_t)cpu_div255((uint32_t)dst[k] * keep);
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
    uint32_t b = cpu_div255((dpx & 0xFFu) * keep);
    uint32_t g = cpu_div255(((dpx >> 8) & 0xFFu) * keep);
    uint32_t r = cpu_div255(((dpx >> 16) & 0xFFu) * keep);
    uint32_t a = fmt == UMBER_CPU_FORMAT_XRGB8888 ? 255u : cpu_div255(((dpx >> 24) & 0xFFu) * keep);
    uint32_t opx = (a << 24) | (r << 16) | (g << 8) | b;
    memcpy(dst, &opx, 4u);
}

static inline float cpu_span_over(float s, float lo, float hi) {
    return fmaxf(0.0f, fminf(s + 0.5f, hi) - fmaxf(s - 0.5f, lo));
}

static inline float cpu_band_cover(float s, float thick, float wide) {
    float sc = fminf(s, thick * 0.5f);
    float over = cpu_span_over(sc, 0.0f, thick);
    if (2.0f * wide < thick) {
        over -= cpu_span_over(sc, wide, thick - wide);
    }
    return cpu_clampf(over, 0.0f, 1.0f);
}

typedef struct cpu_turn {
    float cosine, sine, cx, cy;
} cpu_turn;

static inline void cpu_unturn(const cpu_turn *turn, float *x, float *y) {
    float dx = *x - turn->cx;
    float dy = *y - turn->cy;
    *x = turn->cx + (turn->cosine * dx + turn->sine * dy);
    *y = turn->cy + (turn->cosine * dy - turn->sine * dx);
}

bool umber_cpu_priv_turned_bounds(const umber_frame *frame, const umber_command *cmd, const cpu_surface *surf,
                                  const cpu_turn *turn, float pad, int bounds[4]);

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
                               uint32_t depth, const cpu_turn *turn);
void umber_cpu_priv_glass_free(umber_cpu *c);
bool umber_cpu_priv_rect_bounds(const umber_frame *frame, uint16_t clip_idx, const cpu_surface *surf, float fx0,
                                float fy0, float fx1, float fy1, int *x0, int *y0, int *x1, int *y1);
bool umber_cpu_priv_text_init(umber_cpu *c, const umber_face *faces, int face_count, char *why, size_t why_size);
void umber_cpu_priv_text_deinit(umber_cpu *c);
void umber_cpu_priv_draw_text(umber_cpu *c, const cpu_surface *surf, const umber_frame *frame,
                              const umber_command *cmd);

#endif
