/* CPU software rasterizer core: lifecycle, text optics, dynamic image slots, and shapes. */
#define _POSIX_C_SOURCE 200809L
#include "cpu.h"
#include "cpu_internal.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const float CPU_PI = 3.14159265358979323846f;
static const float CPU_SQRT2 = 1.41421356237309504880f;

enum {
    CPU_SHADOW_SIDE_MAX = 256,
    CPU_ERFC_STEPS = 256,
    CPU_SPAN = 256, /* columns worked on at a time, so their tables fit on the stack */
};

/* Quantized 0.5 * erfc(z) over z in [0, 2.6] scaled by 65535; negative z uses 1 - f(|z|). */
static const uint16_t CPU_HALF_ERFC_LUT[CPU_ERFC_STEPS + 1] = {
    32768u, 32392u, 32017u, 31641u, 31266u, 30892u, 30517u, 30143u, 29770u, 29397u, 29025u, 28654u, 28283u, 27914u,
    27545u, 27178u, 26812u, 26447u, 26083u, 25720u, 25359u, 25000u, 24642u, 24285u, 23930u, 23577u, 23226u, 22877u,
    22530u, 22184u, 21841u, 21500u, 21161u, 20824u, 20490u, 20158u, 19828u, 19501u, 19176u, 18853u, 18534u, 18217u,
    17902u, 17591u, 17282u, 16976u, 16672u, 16372u, 16074u, 15780u, 15488u, 15199u, 14914u, 14631u, 14352u, 14075u,
    13802u, 13532u, 13265u, 13001u, 12740u, 12483u, 12229u, 11978u, 11730u, 11485u, 11244u, 11006u, 10771u, 10540u,
    10312u, 10087u, 9865u,  9647u,  9432u,  9220u,  9011u,  8806u,  8604u,  8405u,  8209u,  8017u,  7828u,  7642u,
    7459u,  7279u,  7102u,  6929u,  6758u,  6591u,  6426u,  6265u,  6107u,  5951u,  5799u,  5650u,  5503u,  5359u,
    5218u,  5080u,  4945u,  4813u,  4683u,  4556u,  4431u,  4310u,  4191u,  4074u,  3960u,  3848u,  3739u,  3633u,
    3529u,  3427u,  3327u,  3230u,  3136u,  3043u,  2953u,  2864u,  2778u,  2694u,  2612u,  2532u,  2455u,  2379u,
    2305u,  2233u,  2162u,  2094u,  2027u,  1963u,  1900u,  1838u,  1778u,  1720u,  1664u,  1609u,  1555u,  1503u,
    1453u,  1404u,  1356u,  1310u,  1265u,  1222u,  1179u,  1138u,  1099u,  1060u,  1022u,  986u,   951u,   917u,
    884u,   852u,   821u,   791u,   762u,   734u,   706u,   680u,   655u,   630u,   606u,   583u,   561u,   539u,
    518u,   498u,   479u,   460u,   442u,   425u,   408u,   392u,   376u,   361u,   346u,   332u,   319u,   306u,
    293u,   281u,   269u,   258u,   247u,   237u,   227u,   217u,   208u,   199u,   191u,   183u,   175u,   167u,
    160u,   153u,   146u,   140u,   133u,   127u,   122u,   116u,   111u,   106u,   101u,   97u,    92u,    88u,
    84u,    80u,    76u,    73u,    69u,    66u,    63u,    60u,    57u,    54u,    52u,    49u,    47u,    45u,
    42u,    40u,    38u,    36u,    35u,    33u,    31u,    30u,    28u,    27u,    25u,    24u,    23u,    22u,
    21u,    20u,    19u,    18u,    17u,    16u,    15u,    14u,    13u,    13u,    12u,    11u,    11u,    10u,
    10u,    9u,     9u,     8u,     8u,
};

static inline float fast_half_erfc(float z) {
    if (z >= 2.6f) {
        return 0.0f;
    }
    if (z <= -2.6f) {
        return 1.0f;
    }
    float az = fabsf(z);
    float pos = az * ((float)CPU_ERFC_STEPS / 2.6f);
    int idx = (int)pos;
    if (idx >= CPU_ERFC_STEPS) {
        idx = CPU_ERFC_STEPS - 1;
    }
    float frac = pos - (float)idx;
    float a = (float)CPU_HALF_ERFC_LUT[idx];
    float b = (float)CPU_HALF_ERFC_LUT[idx + 1];
    float v = (a + (b - a) * frac) * (1.0f / 65535.0f);
    return z < 0.0f ? (1.0f - v) : v;
}

static uint64_t cpu_now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static void clamp_radii(const float r[4], float hx, float hy, float out[4]) {
    float max_r = hx < hy ? hx : hy;
    for (int i = 0; i < 4; i++) {
        float v = r[i];
        out[i] = (!isfinite(v) || v <= 0.0f) ? 0.0f : (v > max_r ? max_r : v);
    }
}

static inline float sd_rounded_box_clamped(float px, float py, float bx, float by, const float cr[4]) {
    float rad = px >= 0.0f ? (py < 0.0f ? cr[1] : cr[2]) : (py < 0.0f ? cr[0] : cr[3]);
    float qx = fabsf(px) - bx + rad;
    float qy = fabsf(py) - by + rad;
    float ox = qx > 0.0f ? qx : 0.0f;
    float oy = qy > 0.0f ? qy : 0.0f;
    float inside = qx > qy ? qx : qy;
    if (inside > 0.0f) {
        inside = 0.0f;
    }
    return sqrtf(ox * ox + oy * oy) + inside - rad;
}

#if defined(__SSE2__)
/* sd_rounded_box_clamped for the four pixels from X on. */
static inline __m128 sd_rounded_box_four(int x, float py, float cx, float bx, float by, const float cr[4]) {
    const __m128 zero = _mm_setzero_ps();
    __m128 px = _mm_cvtepi32_ps(_mm_add_epi32(_mm_set1_epi32(x), _mm_set_epi32(3, 2, 1, 0)));
    px = _mm_sub_ps(_mm_add_ps(px, _mm_set1_ps(0.5f)), _mm_set1_ps(cx));
    __m128 right = _mm_cmpge_ps(px, zero);
    __m128 rad = _mm_or_ps(_mm_and_ps(right, _mm_set1_ps(py < 0.0f ? cr[1] : cr[2])),
                           _mm_andnot_ps(right, _mm_set1_ps(py < 0.0f ? cr[0] : cr[3])));
    __m128 ax = _mm_andnot_ps(_mm_set1_ps(-0.0f), px);
    __m128 qx = _mm_add_ps(_mm_sub_ps(ax, _mm_set1_ps(bx)), rad);
    __m128 qy = _mm_add_ps(_mm_set1_ps(fabsf(py) - by), rad);
    __m128 ox = _mm_max_ps(qx, zero);
    __m128 oy = _mm_max_ps(qy, zero);
    __m128 inside = _mm_min_ps(_mm_max_ps(qx, qy), zero);
    __m128 outside = _mm_sqrt_ps(_mm_add_ps(_mm_mul_ps(ox, ox), _mm_mul_ps(oy, oy)));
    return _mm_sub_ps(_mm_add_ps(outside, inside), rad);
}

/* fast_half_erfc for four values. */
static inline __m128 fast_half_erfc_four(__m128 z) {
    __m128 az = _mm_andnot_ps(_mm_set1_ps(-0.0f), z);
    __m128 pos = _mm_min_ps(_mm_mul_ps(az, _mm_set1_ps((float)CPU_ERFC_STEPS / 2.6f)), _mm_set1_ps(CPU_ERFC_STEPS));
    __m128i idx = _mm_min_epi16(_mm_cvttps_epi32(pos), _mm_set1_epi32(CPU_ERFC_STEPS - 1));
    __m128 frac = _mm_sub_ps(pos, _mm_cvtepi32_ps(idx));
    int32_t at[4];
    _mm_storeu_si128((__m128i *)(void *)at, idx);
    const uint16_t *lut = CPU_HALF_ERFC_LUT;
    __m128 a = _mm_cvtepi32_ps(_mm_set_epi32(lut[at[3]], lut[at[2]], lut[at[1]], lut[at[0]]));
    __m128 b = _mm_cvtepi32_ps(_mm_set_epi32(lut[at[3] + 1], lut[at[2] + 1], lut[at[1] + 1], lut[at[0] + 1]));
    __m128 one = _mm_set1_ps(1.0f);
    __m128 v = _mm_mul_ps(_mm_add_ps(a, _mm_mul_ps(_mm_sub_ps(b, a), frac)), _mm_set1_ps(1.0f / 65535.0f));
    __m128 negative = _mm_cmplt_ps(z, _mm_setzero_ps());
    v = _mm_or_ps(_mm_and_ps(negative, _mm_sub_ps(one, v)), _mm_andnot_ps(negative, v));
    __m128 low = _mm_cmple_ps(z, _mm_set1_ps(-2.6f));
    v = _mm_andnot_ps(_mm_cmpge_ps(z, _mm_set1_ps(2.6f)), v);
    return _mm_or_ps(_mm_and_ps(low, one), _mm_andnot_ps(low, v));
}

/* RGB with the alpha of COV times ALPHA, rounded like the single pixels. */
static inline void store_covered_four(uint32_t *out, uint32_t rgb, uint32_t alpha, __m128 cov) {
    __m128i a = _mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(_mm_set1_ps((float)alpha), cov), _mm_set1_ps(0.5f)));
    _mm_storeu_si128((__m128i *)(void *)out, _mm_or_si128(_mm_set1_epi32((int)rgb), _mm_slli_epi32(a, 24)));
}
#endif

static int clamp_i_ceil(double v, int lo, int hi) {
    double c = ceil(v);
    if (c <= (double)lo) {
        return lo;
    }
    if (c >= (double)hi) {
        return hi;
    }
    return (int)c;
}

static int clamp_i_floor_plus1(double v, int lo, int hi) {
    double f = floor(v) + 1.0;
    if (f <= (double)lo) {
        return lo;
    }
    if (f >= (double)hi) {
        return hi;
    }
    return (int)f;
}

/* Computes [sx0, sx1) on row PY where SDF <= -PAD is guaranteed. */
static void row_interior_span(float py, float hy, float x_lo, float x_hi, const float cr[4], float pad, int x0, int x1,
                              int *sx0, int *sx1) {
    float ay = fabsf(py);
    if (ay > hy - pad) {
        *sx0 = x1;
        *sx1 = x1;
        return;
    }
    float rad_l = py < 0.0f ? cr[0] : cr[3];
    float rad_r = py < 0.0f ? cr[1] : cr[2];
    float ml = pad;
    float mr = pad;
    if (rad_l > pad) {
        double qy = (double)ay - (double)hy + (double)rad_l;
        if (qy > 0.0) {
            double ri = (double)rad_l - (double)pad;
            double disc = ri * ri - qy * qy;
            ml = (float)((double)rad_l - (disc > 0.0 ? sqrt(disc) : 0.0) + 1e-3);
        }
    }
    if (rad_r > pad) {
        double qy = (double)ay - (double)hy + (double)rad_r;
        if (qy > 0.0) {
            double ri = (double)rad_r - (double)pad;
            double disc = ri * ri - qy * qy;
            mr = (float)((double)rad_r - (disc > 0.0 ? sqrt(disc) : 0.0) + 1e-3);
        }
    }
    int ix0 = clamp_i_ceil((double)x_lo + (double)ml - 0.5, x0, x1);
    int ix1 = clamp_i_floor_plus1((double)x_hi - (double)mr - 0.5, x0, x1);
    while (ix0 < ix1 && ((float)ix0 + 0.5f) < x_lo + ml) {
        ix0++;
    }
    while (ix1 > ix0 && ((float)(ix1 - 1) + 0.5f) > x_hi - mr) {
        ix1--;
    }
    if (ix0 >= ix1) {
        *sx0 = x1;
        *sx1 = x1;
        return;
    }
    *sx0 = ix0;
    *sx1 = ix1;
}

/* Computes outer [ox0, ox1) on row PY beyond which SDF > PAD is guaranteed. */
static void row_outer_span(float py, float hy, float x_lo, float x_hi, const float cr[4], float pad, int x0, int x1,
                           int *ox0, int *ox1) {
    float ay = fabsf(py);
    if (ay > hy + pad) {
        *ox0 = x1;
        *ox1 = x1;
        return;
    }
    float rad_l = py < 0.0f ? cr[0] : cr[3];
    float rad_r = py < 0.0f ? cr[1] : cr[2];
    double ml = -(double)pad;
    double mr = -(double)pad;
    if (rad_l > 0.0f) {
        double qy = (double)ay - (double)hy + (double)rad_l;
        if (qy > 0.0) {
            double ro = (double)rad_l + (double)pad;
            double disc = ro * ro - qy * qy;
            ml = (double)rad_l - (disc > 0.0 ? sqrt(disc) : 0.0) - 1e-3;
        }
    }
    if (rad_r > 0.0f) {
        double qy = (double)ay - (double)hy + (double)rad_r;
        if (qy > 0.0) {
            double ro = (double)rad_r + (double)pad;
            double disc = ro * ro - qy * qy;
            mr = (double)rad_r - (disc > 0.0 ? sqrt(disc) : 0.0) - 1e-3;
        }
    }
    int ix0 = clamp_i_floor_plus1((double)x_lo + ml - 0.5, x0, x1) - 1;
    if (ix0 < x0) {
        ix0 = x0;
    }
    int ix1 = clamp_i_ceil((double)x_hi - mr - 0.5, x0, x1) + 1;
    if (ix1 > x1) {
        ix1 = x1;
    }
    *ox0 = ix0;
    *ox1 = ix1;
}

static uint8_t lerp_u8(uint8_t a, uint8_t b, float t) {
    float v = (float)a + ((float)b - (float)a) * t + 0.5f;
    return v <= 0.0f ? 0u : (v >= 255.0f ? 255u : (uint8_t)v);
}

static bool radii_sharp(const float r[4]) {
    return r[0] <= 0.01f && r[1] <= 0.01f && r[2] <= 0.01f && r[3] <= 0.01f;
}

bool umber_cpu_priv_rect_bounds(const umber_frame *frame, uint16_t clip_idx, const cpu_surface *surf, float fx0,
                                float fy0, float fx1, float fy1, int *x0, int *y0, int *x1, int *y1) {
    if (!isfinite(fx0) || !isfinite(fy0) || !isfinite(fx1) || !isfinite(fy1)) {
        return false;
    }
    double dx0 = floor((double)fx0);
    double dy0 = floor((double)fy0);
    double dx1 = ceil((double)fx1);
    double dy1 = ceil((double)fy1);
    int cx0 = surf->clip_x0;
    int cy0 = surf->clip_y0;
    int cx1 = surf->clip_x1;
    int cy1 = surf->clip_y1;
    if (clip_idx > 0u && frame->clips != NULL && (uint32_t)clip_idx <= frame->clip_count) {
        const int32_t *cl = &frame->clips[(size_t)(clip_idx - 1u) * 4u];
        int64_t rx0 = (int64_t)cl[0];
        int64_t ry0 = (int64_t)cl[1];
        int64_t rx1 = rx0 + (int64_t)cl[2];
        int64_t ry1 = ry0 + (int64_t)cl[3];
        if (rx0 > cx0) {
            cx0 = rx0 > cx1 ? cx1 : (int)rx0;
        }
        if (ry0 > cy0) {
            cy0 = ry0 > cy1 ? cy1 : (int)ry0;
        }
        if (rx1 < cx1) {
            cx1 = rx1 < cx0 ? cx0 : (int)rx1;
        }
        if (ry1 < cy1) {
            cy1 = ry1 < cy0 ? cy0 : (int)ry1;
        }
    }
    if (cx0 >= cx1 || cy0 >= cy1 || dx1 <= (double)cx0 || dy1 <= (double)cy0 || dx0 >= (double)cx1 ||
        dy0 >= (double)cy1) {
        return false;
    }
    *x0 = dx0 > (double)cx0 ? (int)dx0 : cx0;
    *y0 = dy0 > (double)cy0 ? (int)dy0 : cy0;
    *x1 = dx1 < (double)cx1 ? (int)dx1 : cx1;
    *y1 = dy1 < (double)cy1 ? (int)dy1 : cy1;
    return *x0 < *x1 && *y0 < *y1;
}

static void draw_sharp_fill_fast(const cpu_surface *surf, int x0, int y0, int x1, int y1, const uint8_t c0[4]) {
    int count = x1 - x0;
    if (count <= 0 || c0[3] == 0u) {
        return;
    }
    for (int y = y0; y < y1; y++) {
        uint8_t *p = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
        cpu_blend_span_const(p, count, surf->format, c0[0], c0[1], c0[2], c0[3]);
    }
}

static void draw_fill_sdf_span(const cpu_surface *surf, uint8_t *p, int x0, int x1, float py, float cx, float hx,
                               float hy, const float cr[4], const uint8_t c0[4]) {
    int x = x0;
#if defined(__SSE2__)
    uint32_t rgb = (uint32_t)c0[0] | (uint32_t)c0[1] << 8 | (uint32_t)c0[2] << 16;
    for (; x + 4 <= x1; x += 4, p += 16) {
        __m128 d = sd_rounded_box_four(x, py, cx, hx, hy, cr);
        __m128 cov = _mm_sub_ps(_mm_set1_ps(0.5f), d);
        cov = _mm_min_ps(_mm_max_ps(cov, _mm_setzero_ps()), _mm_set1_ps(1.0f));
        uint32_t four[4];
        store_covered_four(four, rgb, c0[3], cov);
        cpu_blend_texels(p, four, 4, surf->format);
    }
#endif
    for (; x < x1; x++, p += 4) {
        float px = ((float)x + 0.5f) - cx;
        float cov = cpu_clampf(0.5f - sd_rounded_box_clamped(px, py, hx, hy, cr), 0.0f, 1.0f);
        if (cov > 0.0f) {
            cpu_blend_pixel_fmt(p, surf->format, c0[0], c0[1], c0[2], (uint32_t)((float)c0[3] * cov + 0.5f));
        }
    }
}

static void draw_grad_span(const cpu_surface *surf, uint8_t *p, int x0, int x1, float py, float cx, float hx, float hy,
                           const float cr[4], const uint8_t c0[4], const uint8_t c1[4], float gdx, float gdy,
                           float ginv, bool interior) {
    for (int x = x0; x < x1; x++, p += 4) {
        float px = ((float)x + 0.5f) - cx;
        float cov = 1.0f;
        if (!interior) {
            cov = cpu_clampf(0.5f - sd_rounded_box_clamped(px, py, hx, hy, cr), 0.0f, 1.0f);
            if (cov <= 0.0f) {
                continue;
            }
        }
        float t = cpu_clampf((px * gdx + py * gdy) * ginv + 0.5f, 0.0f, 1.0f);
        uint8_t r = lerp_u8(c0[0], c1[0], t);
        uint8_t g = lerp_u8(c0[1], c1[1], t);
        uint8_t b = lerp_u8(c0[2], c1[2], t);
        uint8_t a = lerp_u8(c0[3], c1[3], t);
        uint32_t sa = interior ? (uint32_t)a : (uint32_t)((float)a * cov + 0.5f);
        cpu_blend_pixel_fmt(p, surf->format, r, g, b, sa);
    }
}

/* The inside of a gradient from left to right, where every row has the same colours. */
static void draw_level_inside(const cpu_surface *surf, int x0, int y0, int x1, int y1, const umber_command *cmd,
                              const float cr[4], const uint8_t c0[4], const uint8_t c1[4], float ginv) {
    float cx = cmd->x + cmd->w * 0.5f;
    float cy = cmd->y + cmd->h * 0.5f;
    for (int left = x0; left < x1; left += CPU_SPAN) {
        int right = x1 - left < CPU_SPAN ? x1 : left + CPU_SPAN;
        uint32_t texels[CPU_SPAN];
        for (int x = left; x < right; x++) {
            float t = cpu_clampf((((float)x + 0.5f) - cx) * ginv + 0.5f, 0.0f, 1.0f);
            texels[x - left] = (uint32_t)lerp_u8(c0[0], c1[0], t) | (uint32_t)lerp_u8(c0[1], c1[1], t) << 8 |
                               (uint32_t)lerp_u8(c0[2], c1[2], t) << 16 | (uint32_t)lerp_u8(c0[3], c1[3], t) << 24;
        }
        for (int y = y0; y < y1; y++) {
            int in0 = right;
            int in1 = right;
            row_interior_span(((float)y + 0.5f) - cy, cmd->h * 0.5f, cmd->x, cmd->x + cmd->w, cr, 0.5f, left, right,
                              &in0, &in1);
            if (in0 < in1) {
                cpu_blend_texels(surf->pixels + (size_t)y * surf->stride + (size_t)in0 * 4u, texels + (in0 - left),
                                 in1 - in0, surf->format);
            }
        }
    }
}

static void draw_fill_or_gradient(const cpu_surface *surf, const umber_frame *frame, const umber_command *cmd,
                                  bool is_grad) {
    if (!isfinite(cmd->w) || !isfinite(cmd->h) || cmd->w <= 0.0f || cmd->h <= 0.0f) {
        return;
    }
    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    if (!umber_cpu_priv_rect_bounds(frame, cmd->clip, surf, cmd->x, cmd->y, cmd->x + cmd->w, cmd->y + cmd->h, &x0, &y0,
                                    &x1, &y1)) {
        return;
    }
    uint8_t c0[4];
    uint8_t c1[4];
    cpu_unpack_rgba(cmd->colour, c0);
    cpu_unpack_rgba(cmd->colour2, c1);
    if (!is_grad && c0[3] == 0u) {
        return;
    }
    if (is_grad && c0[3] == 0u && c1[3] == 0u) {
        return;
    }
    if (!is_grad && radii_sharp(cmd->radii) && cmd->x == floorf(cmd->x) && cmd->y == floorf(cmd->y) &&
        cmd->w == floorf(cmd->w) && cmd->h == floorf(cmd->h)) {
        draw_sharp_fill_fast(surf, x0, y0, x1, y1, c0);
        return;
    }
    float cx = cmd->x + cmd->w * 0.5f;
    float cy = cmd->y + cmd->h * 0.5f;
    float hx = cmd->w * 0.5f;
    float hy = cmd->h * 0.5f;
    float cr[4];
    clamp_radii(cmd->radii, hx, hy, cr);
    float gdx = 1.0f;
    float gdy = 0.0f;
    float ginv = 0.0f;
    if (is_grad) {
        float rad = (isfinite(cmd->p[0]) ? cmd->p[0] : 0.0f) * (CPU_PI / 180.0f);
        gdx = cosf(rad);
        gdy = sinf(rad);
        float span = fabsf(gdx) * cmd->w + fabsf(gdy) * cmd->h;
        ginv = span > 1e-4f ? (1.0f / span) : 0.0f;
    }
    const bool level = is_grad && gdy == 0.0f;
    if (level) {
        draw_level_inside(surf, x0, y0, x1, y1, cmd, cr, c0, c1, ginv);
    }
    for (int y = y0; y < y1; y++) {
        float py = ((float)y + 0.5f) - cy;
        uint8_t *row = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
        int sx0 = x1;
        int sx1 = x1;
        row_interior_span(py, hy, cmd->x, cmd->x + cmd->w, cr, 0.5f, x0, x1, &sx0, &sx1);
        if (!is_grad) {
            draw_fill_sdf_span(surf, row, x0, sx0, py, cx, hx, hy, cr, c0);
            if (sx0 < sx1) {
                cpu_blend_span_const(row + (size_t)(sx0 - x0) * 4u, sx1 - sx0, surf->format, c0[0], c0[1], c0[2],
                                     c0[3]);
            }
            draw_fill_sdf_span(surf, row + (size_t)(sx1 - x0) * 4u, sx1, x1, py, cx, hx, hy, cr, c0);
        } else {
            bool vertical = fabsf(gdx * ginv) < 1e-6f;
            if (vertical) {
                float t = cpu_clampf(py * gdy * ginv + 0.5f, 0.0f, 1.0f);
                uint8_t rc[4] = {lerp_u8(c0[0], c1[0], t), lerp_u8(c0[1], c1[1], t), lerp_u8(c0[2], c1[2], t),
                                 lerp_u8(c0[3], c1[3], t)};
                if (rc[3] > 0u) {
                    draw_fill_sdf_span(surf, row, x0, sx0, py, cx, hx, hy, cr, rc);
                    if (sx0 < sx1) {
                        cpu_blend_span_const(row + (size_t)(sx0 - x0) * 4u, sx1 - sx0, surf->format, rc[0], rc[1],
                                             rc[2], rc[3]);
                    }
                    draw_fill_sdf_span(surf, row + (size_t)(sx1 - x0) * 4u, sx1, x1, py, cx, hx, hy, cr, rc);
                }
            } else {
                draw_grad_span(surf, row, x0, sx0, py, cx, hx, hy, cr, c0, c1, gdx, gdy, ginv, false);
                if (sx0 < sx1 && !level) {
                    draw_grad_span(surf, row + (size_t)(sx0 - x0) * 4u, sx0, sx1, py, cx, hx, hy, cr, c0, c1, gdx, gdy,
                                   ginv, true);
                }
                draw_grad_span(surf, row + (size_t)(sx1 - x0) * 4u, sx1, x1, py, cx, hx, hy, cr, c0, c1, gdx, gdy, ginv,
                               false);
            }
        }
    }
}

static void eval_border_colour(const uint8_t c0[4], const uint8_t c1[4], float mode, float tail, float t,
                               uint8_t out[4]) {
    if (mode < 0.5f) {
        memcpy(out, c0, 4u);
        return;
    }
    if (mode < 1.5f) {
        for (int k = 0; k < 4; k++) {
            out[k] = lerp_u8(c0[k], c1[k], t);
        }
        return;
    }
    float lo = cpu_clampf(t / 0.38f, 0.0f, 1.0f);
    float hi = cpu_clampf((t - 0.62f) / 0.38f, 0.0f, 1.0f);
    float clamped_tail = cpu_clampf(tail, 0.0f, 1.0f);
    for (int k = 0; k < 4; k++) {
        float a = (float)c0[k] + ((float)c1[k] - (float)c0[k]) * lo;
        float b = (float)c1[k] + ((float)c0[k] - (float)c1[k]) * clamped_tail;
        float v = a + (b - a) * hi + 0.5f;
        out[k] = v <= 0.0f ? 0u : (v >= 255.0f ? 255u : (uint8_t)v);
    }
}

typedef struct border_paint {
    float cx, hx, hy;
    float radii[4];
    float width;
    uint8_t c0[4], c1[4];
    float mode, tail;
    float gdx, gdy, ginv;
} border_paint;

#if defined(__SSE2__)
static inline __m128 clamp_unit_four(__m128 v) {
    return _mm_min_ps(_mm_max_ps(v, _mm_setzero_ps()), _mm_set1_ps(1.0f));
}

/* eval_border_colour for four values of T, with the alpha of each times its COV. */
static inline __m128i border_colour_four(const border_paint *b, __m128 t, __m128 cov) {
    __m128 lo = t;
    __m128 hi = _mm_setzero_ps();
    if (b->mode < 0.5f) {
        lo = hi;
    } else if (b->mode >= 1.5f) {
        lo = clamp_unit_four(_mm_div_ps(t, _mm_set1_ps(0.38f)));
        hi = clamp_unit_four(_mm_div_ps(_mm_sub_ps(t, _mm_set1_ps(0.62f)), _mm_set1_ps(0.38f)));
    }
    float tail = cpu_clampf(b->tail, 0.0f, 1.0f);
    __m128i out = _mm_setzero_si128();
    for (int k = 0; k < 4; k++) {
        float from = (float)b->c0[k];
        float to = (float)b->c1[k];
        __m128 near = _mm_add_ps(_mm_set1_ps(from), _mm_mul_ps(_mm_set1_ps(to - from), lo));
        __m128 far = _mm_set1_ps(to + (from - to) * tail);
        __m128 v = _mm_add_ps(near, _mm_mul_ps(_mm_sub_ps(far, near), hi));
        v = _mm_min_ps(_mm_max_ps(_mm_add_ps(v, _mm_set1_ps(0.5f)), _mm_setzero_ps()), _mm_set1_ps(255.0f));
        __m128i byte = _mm_cvttps_epi32(v);
        if (k == 3) {
            byte = _mm_cvttps_epi32(_mm_add_ps(_mm_mul_ps(_mm_cvtepi32_ps(byte), cov), _mm_set1_ps(0.5f)));
        }
        out = _mm_or_si128(out, _mm_slli_epi32(byte, 8 * k));
    }
    return out;
}
#endif

/* Columns [X0, X1) of a border on row PY. EVEN is the coverage of all of them, or negative if it varies. */
static void draw_border_span(const cpu_surface *surf, uint8_t *p, int x0, int x1, float py, const border_paint *b,
                             float even) {
    if (x0 >= x1 || even == 0.0f) {
        return;
    }
    if (even > 0.0f && b->mode < 0.5f) {
        cpu_blend_span_const(p, x1 - x0, surf->format, b->c0[0], b->c0[1], b->c0[2],
                             (uint32_t)((float)b->c0[3] * even + 0.5f));
        return;
    }
    int x = x0;
#if defined(__SSE2__)
    for (; x + 4 <= x1; x += 4, p += 16) {
        __m128 cov = _mm_set1_ps(even);
        if (even < 0.0f) {
            __m128 d = sd_rounded_box_four(x, py, b->cx, b->hx, b->hy, b->radii);
            __m128 half = _mm_set1_ps(0.5f);
            cov = _mm_sub_ps(clamp_unit_four(_mm_sub_ps(half, d)),
                             clamp_unit_four(_mm_sub_ps(half, _mm_add_ps(d, _mm_set1_ps(b->width)))));
            if (_mm_movemask_ps(_mm_cmpgt_ps(cov, _mm_setzero_ps())) == 0) {
                continue;
            }
        }
        __m128 px = _mm_cvtepi32_ps(_mm_add_epi32(_mm_set1_epi32(x), _mm_set_epi32(3, 2, 1, 0)));
        px = _mm_sub_ps(_mm_add_ps(px, _mm_set1_ps(0.5f)), _mm_set1_ps(b->cx));
        __m128 t;
        if (even < 0.0f) {
            t = _mm_add_ps(_mm_mul_ps(px, _mm_set1_ps(b->gdx)), _mm_set1_ps(py * b->gdy));
            t = _mm_add_ps(_mm_mul_ps(t, _mm_set1_ps(b->ginv)), _mm_set1_ps(0.5f));
        } else {
            t = _mm_add_ps(_mm_mul_ps(px, _mm_set1_ps(b->gdx * b->ginv)), _mm_set1_ps(py * b->gdy * b->ginv + 0.5f));
        }
        t = clamp_unit_four(t);
        uint32_t four[4];
        _mm_storeu_si128((__m128i *)(void *)four, border_colour_four(b, t, _mm_max_ps(cov, _mm_setzero_ps())));
        cpu_blend_texels(p, four, 4, surf->format);
    }
#endif
    for (; x < x1; x++, p += 4) {
        float px = ((float)x + 0.5f) - b->cx;
        float cov = even;
        if (even < 0.0f) {
            float d = sd_rounded_box_clamped(px, py, b->hx, b->hy, b->radii);
            cov = cpu_clampf(0.5f - d, 0.0f, 1.0f) - cpu_clampf(0.5f - (d + b->width), 0.0f, 1.0f);
        }
        if (cov <= 0.0f) {
            continue;
        }
        uint8_t col[4];
        float t = even < 0.0f ? (px * b->gdx + py * b->gdy) * b->ginv + 0.5f
                              : px * (b->gdx * b->ginv) + (py * b->gdy * b->ginv + 0.5f);
        t = cpu_clampf(t, 0.0f, 1.0f);
        eval_border_colour(b->c0, b->c1, b->mode, b->tail, t, col);
        cpu_blend_pixel_fmt(p, surf->format, col[0], col[1], col[2], (uint32_t)((float)col[3] * cov + 0.5f));
    }
}

static void draw_border(const cpu_surface *surf, const umber_frame *frame, const umber_command *cmd) {
    float bw = cmd->p[0];
    if (!isfinite(cmd->w) || !isfinite(cmd->h) || !isfinite(bw) || cmd->w <= 0.0f || cmd->h <= 0.0f || bw <= 0.0f) {
        return;
    }
    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    if (!umber_cpu_priv_rect_bounds(frame, cmd->clip, surf, cmd->x, cmd->y, cmd->x + cmd->w, cmd->y + cmd->h, &x0, &y0,
                                    &x1, &y1)) {
        return;
    }
    border_paint b = {
        .cx = cmd->x + cmd->w * 0.5f,
        .hx = cmd->w * 0.5f,
        .hy = cmd->h * 0.5f,
        .width = bw,
        .mode = isfinite(cmd->p[2]) ? cmd->p[2] : 0.0f,
        .tail = isfinite(cmd->p[3]) ? cmd->p[3] : 0.0f,
    };
    cpu_unpack_rgba(cmd->colour, b.c0);
    cpu_unpack_rgba(cmd->colour2, b.c1);
    if (b.c0[3] == 0u && (b.mode < 0.5f || b.c1[3] == 0u)) {
        return;
    }
    float rad = (isfinite(cmd->p[1]) ? cmd->p[1] : 0.0f) * (CPU_PI / 180.0f);
    b.gdx = cosf(rad);
    b.gdy = sinf(rad);
    float span = fabsf(b.gdx) * cmd->w + fabsf(b.gdy) * cmd->h;
    b.ginv = span > 1e-4f ? (1.0f / span) : 0.0f;
    float cy = cmd->y + cmd->h * 0.5f;
    float hy = b.hy;
    float *cr = b.radii;
    clamp_radii(cmd->radii, b.hx, hy, cr);
    float hollow_pad = bw + 1.0f;
    for (int y = y0; y < y1; y++) {
        float py = ((float)y + 0.5f) - cy;
        uint8_t *row = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
        int ox0 = x1;
        int ox1 = x1;
        row_outer_span(py, hy, cmd->x, cmd->x + cmd->w, cr, 1.0f, x0, x1, &ox0, &ox1);
        if (ox0 >= ox1) {
            continue;
        }
        int hx0 = ox1;
        int hx1 = ox1;
        row_interior_span(py, hy, cmd->x, cmd->x + cmd->w, cr, hollow_pad, ox0, ox1, &hx0, &hx1);
        if (hx0 < hx1) {
            draw_border_span(surf, row + (size_t)(ox0 - x0) * 4u, ox0, hx0, py, &b, -1.0f);
            draw_border_span(surf, row + (size_t)(hx1 - x0) * 4u, hx1, ox1, py, &b, -1.0f);
            continue;
        }
        float rad_l = py < 0.0f ? cr[0] : cr[3];
        float rad_r = py < 0.0f ? cr[1] : cr[2];
        /* Between the corners, and clear of the side borders, the nearest edge is the one above or below. */
        float ml = fmaxf(rad_l, hollow_pad);
        float mr = fmaxf(rad_r, hollow_pad);
        int mid0 = clamp_i_ceil((double)cmd->x + (double)ml - 0.5, ox0, ox1);
        int mid1 = clamp_i_floor_plus1((double)cmd->x + (double)cmd->w - (double)mr - 0.5, ox0, ox1);
        if (mid0 < mid1 && fabsf(py) > hy - hollow_pad) {
            float d = fabsf(py) - hy;
            float cov = cpu_clampf(0.5f - d, 0.0f, 1.0f) - cpu_clampf(0.5f - (d + bw), 0.0f, 1.0f);
            draw_border_span(surf, row + (size_t)(ox0 - x0) * 4u, ox0, mid0, py, &b, -1.0f);
            draw_border_span(surf, row + (size_t)(mid0 - x0) * 4u, mid0, mid1, py, &b, fmaxf(cov, 0.0f));
            draw_border_span(surf, row + (size_t)(mid1 - x0) * 4u, mid1, ox1, py, &b, -1.0f);
        } else {
            draw_border_span(surf, row + (size_t)(ox0 - x0) * 4u, ox0, ox1, py, &b, -1.0f);
        }
    }
}

/* COUNT texels of a shadow on row PY from column X on. */
static void shadow_texels(uint32_t *out, int x, int count, float py, float cx, float hx, float hy, const float cr[4],
                          float inv_s, const uint8_t c0[4]) {
    uint32_t rgb = (uint32_t)c0[0] | (uint32_t)c0[1] << 8 | (uint32_t)c0[2] << 16;
    int i = 0;
#if defined(__SSE2__)
    for (; i + 4 <= count; i += 4) {
        __m128 d = sd_rounded_box_four(x + i, py, cx, hx, hy, cr);
        __m128 cov = fast_half_erfc_four(_mm_mul_ps(d, _mm_set1_ps(inv_s)));
        store_covered_four(out + i, rgb, c0[3], _mm_and_ps(cov, _mm_cmpgt_ps(cov, _mm_set1_ps(0.002f))));
    }
#endif
    for (; i < count; i++) {
        float px = ((float)(x + i) + 0.5f) - cx;
        float cov = fast_half_erfc(sd_rounded_box_clamped(px, py, hx, hy, cr) * inv_s);
        out[i] = rgb | (cov <= 0.002f ? 0u : (uint32_t)((float)c0[3] * cov + 0.5f)) << 24;
    }
}

static void draw_shadow_sdf_span(const cpu_surface *surf, uint8_t *p, int x0, int x1, float py, float cx, float hx,
                                 float hy, const float cr[4], float inv_s, const uint8_t c0[4]) {
    for (int x = x0; x < x1; x += CPU_SPAN, p += CPU_SPAN * 4) {
        int n = x1 - x < CPU_SPAN ? x1 - x : CPU_SPAN;
        uint32_t texels[CPU_SPAN];
        shadow_texels(texels, x, n, py, cx, hx, hy, cr, inv_s, c0);
        cpu_blend_texels(p, texels, n, surf->format);
    }
}

/* Both ends of a row that is its own mirror image. */
static void draw_shadow_ends(const cpu_surface *surf, uint8_t *row, int x0, int x1, int ends, float py, float cx,
                             float hx, float hy, const float cr[4], float inv_s, const uint8_t c0[4]) {
    uint32_t left[CPU_SPAN];
    uint32_t right[CPU_SPAN];
    shadow_texels(left, x0, ends, py, cx, hx, hy, cr, inv_s, c0);
    for (int i = 0; i < ends; i++) {
        right[i] = left[ends - 1 - i];
    }
    cpu_blend_texels(row, left, ends, surf->format);
    cpu_blend_texels(row + (size_t)(x1 - x0 - ends) * 4u, right, ends, surf->format);
}

static void fill_shadow_side_lut(uint32_t *lut, int start_x, int count, float cx, float hx, float inv_s,
                                 const uint8_t c0[4], bool is_right) {
    uint32_t rgb = (uint32_t)c0[0] | (uint32_t)c0[1] << 8 | (uint32_t)c0[2] << 16;
    for (int i = 0; i < count; i++) {
        float px = ((float)(start_x + i) + 0.5f) - cx;
        float d = (is_right ? px : -px) - hx;
        float cov = fast_half_erfc(d * inv_s);
        lut[i] = rgb | (cov <= 0.002f ? 0u : (uint32_t)((float)c0[3] * cov + 0.5f)) << 24;
    }
}

static void draw_shadow(const cpu_surface *surf, const umber_frame *frame, const umber_command *cmd) {
    if (!isfinite(cmd->w) || !isfinite(cmd->h) || cmd->w <= 0.0f || cmd->h <= 0.0f) {
        return;
    }
    float blur = isfinite(cmd->p[0]) && cmd->p[0] > 0.0f ? cmd->p[0] : 1.0f;
    float sigma = blur * 0.5f;
    float pad = ceilf(sigma * 2.5f);
    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    if (!umber_cpu_priv_rect_bounds(frame, cmd->clip, surf, cmd->x - pad, cmd->y - pad, cmd->x + cmd->w + pad,
                                    cmd->y + cmd->h + pad, &x0, &y0, &x1, &y1)) {
        return;
    }
    uint8_t c0[4];
    cpu_unpack_rgba(cmd->colour, c0);
    if (c0[3] == 0u) {
        return;
    }
    float cx = cmd->x + cmd->w * 0.5f;
    float cy = cmd->y + cmd->h * 0.5f;
    float hx = cmd->w * 0.5f;
    float hy = cmd->h * 0.5f;
    float cr[4];
    clamp_radii(cmd->radii, hx, hy, cr);
    float inv_s = 1.0f / (sigma * CPU_SQRT2);
    float sat_d = 2.6f / inv_s;
    float max_lr = cr[0] > cr[3] ? cr[0] : cr[3];
    float max_rr = cr[1] > cr[2] ? cr[1] : cr[2];
    int span_w = x1 - x0;
    int side_n = span_w < CPU_SHADOW_SIDE_MAX ? span_w : CPU_SHADOW_SIDE_MAX;
    uint32_t left_lut[CPU_SHADOW_SIDE_MAX];
    uint32_t right_lut[CPU_SHADOW_SIDE_MAX];
    int right_base = x1 - side_n;
    fill_shadow_side_lut(left_lut, x0, side_n, cx, hx, inv_s, c0, false);
    fill_shadow_side_lut(right_lut, right_base, side_n, cx, hx, inv_s, c0, true);
    bool mirrored = (float)x0 + (float)x1 == 2.0f * cx && cr[0] == cr[1] && cr[2] == cr[3];
    for (int y = y0; y < y1; y++) {
        float py = ((float)y + 0.5f) - cy;
        uint8_t *row = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
        float dy_in = hy - fabsf(py);
        float need_in = dy_in <= 0.0f ? 0.0f : (dy_in < sat_d ? dy_in : sat_d);
        float rad_l = py < 0.0f ? cr[0] : cr[3];
        float rad_r = py < 0.0f ? cr[1] : cr[2];
        float ml = rad_l > need_in ? rad_l : need_in;
        float mr = rad_r > need_in ? rad_r : need_in;
        if (ml + mr > cmd->w) {
            draw_shadow_sdf_span(surf, row, x0, x1, py, cx, hx, hy, cr, inv_s, c0);
            continue;
        }
        int left_end = clamp_i_ceil((double)cmd->x + (double)ml - 0.5, x0, x1);
        int right_start = clamp_i_floor_plus1((double)cmd->x + (double)cmd->w - (double)mr - 0.5, x0, x1);
        while (left_end < x1 && (((float)left_end + 0.5f) - cx) < -hx + ml) {
            left_end++;
        }
        while (right_start > x0 && (((float)(right_start - 1) + 0.5f) - cx) > hx - mr) {
            right_start--;
        }
        if (left_end > right_start) {
            left_end = right_start;
        }
        int ln = left_end - x0;
        int rn = x1 - right_start;
        bool upright = fabsf(py) <= hy - (max_lr > max_rr ? max_lr : max_rr);
        if (mirrored && !upright && ln == rn && ln <= CPU_SPAN) {
            draw_shadow_ends(surf, row, x0, x1, ln, py, cx, hx, hy, cr, inv_s, c0);
            ln = rn = 0;
        }
        if (ln > 0) {
            if (fabsf(py) <= hy - max_lr && ln <= side_n && (((float)(left_end - 1) + 0.5f) - cx) < 0.0f) {
                cpu_blend_texels(row, left_lut, ln, surf->format);
            } else {
                draw_shadow_sdf_span(surf, row, x0, left_end, py, cx, hx, hy, cr, inv_s, c0);
            }
        }
        if (left_end < right_start) {
            float row_cov = fast_half_erfc((fabsf(py) - hy) * inv_s);
            if (row_cov > 0.002f) {
                uint32_t row_sa = (uint32_t)((float)c0[3] * row_cov + 0.5f);
                cpu_blend_span_const(row + (size_t)(left_end - x0) * 4u, right_start - left_end, surf->format, c0[0],
                                     c0[1], c0[2], row_sa);
            }
        }
        if (rn > 0) {
            uint8_t *rp = row + (size_t)(right_start - x0) * 4u;
            if (fabsf(py) <= hy - max_rr && rn <= side_n && (((float)right_start + 0.5f) - cx) >= 0.0f) {
                cpu_blend_texels(rp, right_lut + (right_start - right_base), rn, surf->format);
            } else {
                draw_shadow_sdf_span(surf, rp, right_start, x1, py, cx, hx, hy, cr, inv_s, c0);
            }
        }
    }
}

static void draw_arc(const cpu_surface *surf, const umber_frame *frame, const umber_command *cmd) {
    if (!isfinite(cmd->w) || !isfinite(cmd->h) || !isfinite(cmd->p[0]) || !isfinite(cmd->p[2]) || cmd->w <= 0.0f ||
        cmd->h <= 0.0f || cmd->p[0] <= 0.0f || cmd->p[2] <= 0.0f) {
        return;
    }
    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    if (!umber_cpu_priv_rect_bounds(frame, cmd->clip, surf, cmd->x, cmd->y, cmd->x + cmd->w, cmd->y + cmd->h, &x0, &y0,
                                    &x1, &y1)) {
        return;
    }
    uint8_t c0[4];
    cpu_unpack_rgba(cmd->colour, c0);
    float cx = cmd->x + cmd->w * 0.5f;
    float cy = cmd->y + cmd->h * 0.5f;
    float outer_r = (cmd->w < cmd->h ? cmd->w : cmd->h) * 0.5f;
    float inner_r = outer_r - cmd->p[0];
    if (inner_r < 0.0f) {
        inner_r = 0.0f;
    }
    float start_turn = isfinite(cmd->p[1]) ? cmd->p[1] : 0.0f;
    float sweep_turn = cmd->p[2];
    for (int y = y0; y < y1; y++) {
        float py = ((float)y + 0.5f) - cy;
        uint8_t *p = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
        for (int x = x0; x < x1; x++, p += 4) {
            float px = ((float)x + 0.5f) - cx;
            float dist = sqrtf(px * px + py * py);
            float cov =
                cpu_clampf(0.5f - (dist - outer_r), 0.0f, 1.0f) - cpu_clampf(0.5f - (dist - inner_r), 0.0f, 1.0f);
            if (cov <= 0.0f) {
                continue;
            }
            if (sweep_turn < 1.0f) {
                float turn = atan2f(px, -py) / (2.0f * CPU_PI);
                float rel = turn - start_turn;
                rel = rel - floorf(rel);
                if (rel > sweep_turn) {
                    continue;
                }
            }
            cpu_blend_pixel_fmt(p, surf->format, c0[0], c0[1], c0[2], (uint32_t)((float)c0[3] * cov + 0.5f));
        }
    }
}

static void draw_punch_sdf_span(const cpu_surface *surf, uint8_t *p, int x0, int x1, float py, float cx, float hx,
                                float hy, const float cr[4]) {
    for (int x = x0; x < x1; x++, p += 4) {
        float px = ((float)x + 0.5f) - cx;
        float cov = cpu_clampf(0.5f - sd_rounded_box_clamped(px, py, hx, hy, cr), 0.0f, 1.0f);
        if (cov > 0.0f) {
            cpu_punch_pixel_fmt(p, surf->format, cov);
        }
    }
}

static void draw_punch(const cpu_surface *surf, const umber_frame *frame, const umber_command *cmd) {
    if (!isfinite(cmd->w) || !isfinite(cmd->h) || cmd->w <= 0.0f || cmd->h <= 0.0f) {
        return;
    }
    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    if (!umber_cpu_priv_rect_bounds(frame, cmd->clip, surf, cmd->x, cmd->y, cmd->x + cmd->w, cmd->y + cmd->h, &x0, &y0,
                                    &x1, &y1)) {
        return;
    }
    float cx = cmd->x + cmd->w * 0.5f;
    float cy = cmd->y + cmd->h * 0.5f;
    float hx = cmd->w * 0.5f;
    float hy = cmd->h * 0.5f;
    float cr[4];
    clamp_radii(cmd->radii, hx, hy, cr);
    uint32_t punch_px = surf->format == UMBER_CPU_FORMAT_XRGB8888 ? UINT32_C(0xFF000000) : 0u;
    for (int y = y0; y < y1; y++) {
        float py = ((float)y + 0.5f) - cy;
        uint8_t *row = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
        int ox0 = x1;
        int ox1 = x1;
        row_outer_span(py, hy, cmd->x, cmd->x + cmd->w, cr, 0.5f, x0, x1, &ox0, &ox1);
        if (ox0 >= ox1) {
            continue;
        }
        int sx0 = ox1;
        int sx1 = ox1;
        row_interior_span(py, hy, cmd->x, cmd->x + cmd->w, cr, 0.5f, ox0, ox1, &sx0, &sx1);
        draw_punch_sdf_span(surf, row + (size_t)(ox0 - x0) * 4u, ox0, sx0, py, cx, hx, hy, cr);
        if (sx0 < sx1) {
            cpu_fill_span_u32(row + (size_t)(sx0 - x0) * 4u, sx1 - sx0, punch_px);
        }
        draw_punch_sdf_span(surf, row + (size_t)(sx1 - x0) * 4u, sx1, ox1, py, cx, hx, hy, cr);
    }
}

static inline void sample_bilinear_rgba(const uint8_t *row0, const uint8_t *row1, int max_ix, float sx, uint32_t wy0,
                                        uint32_t wy1, uint32_t out[4]) {
    float csx = cpu_clampf(sx, 0.0f, (float)max_ix);
    int ix0 = (int)floorf(csx);
    int ix1 = ix0 < max_ix ? (ix0 + 1) : max_ix;
    uint32_t wx1 = (uint32_t)lroundf((csx - (float)ix0) * 256.0f);
    uint32_t wx0 = 256u - wx1;
    const uint8_t *p00 = row0 + (size_t)ix0 * 4u;
    const uint8_t *p10 = row0 + (size_t)ix1 * 4u;
    const uint8_t *p01 = row1 + (size_t)ix0 * 4u;
    const uint8_t *p11 = row1 + (size_t)ix1 * 4u;
    uint32_t w00 = wx0 * wy0;
    uint32_t w10 = wx1 * wy0;
    uint32_t w01 = wx0 * wy1;
    uint32_t w11 = wx1 * wy1;
    for (int k = 0; k < 4; k++) {
        out[k] = (p00[k] * w00 + p10[k] * w10 + p01[k] * w01 + p11[k] * w11 + 32768u) >> 16;
    }
}

/* For each column the left one of its two texels and the weight of the right one, of 256. */
typedef struct texel_columns {
    int32_t left[CPU_SPAN];
    uint16_t weight[CPU_SPAN];
    int count, last;
} texel_columns;

static void place_columns(texel_columns *c, int max_ix, int x0, int x1, float origin, float u_off, float inv_w) {
    c->count = x1 - x0;
    c->last = max_ix;
    for (int i = 0; i < c->count; i++) {
        float sx = cpu_clampf(u_off + (((float)(x0 + i) + 0.5f) - origin) * inv_w, 0.0f, (float)max_ix);
        int ix = (int)floorf(sx);
        c->left[i] = ix;
        c->weight[i] = (uint16_t)lroundf((sx - (float)ix) * 256.0f);
        if (ix == max_ix && max_ix > 0) {
            c->left[i] = ix - 1;
            c->weight[i] = 256u;
        }
    }
}

/* Each channel of ROW between the two texels of every column, times 256. */
static void mix_across(const texel_columns *c, const uint8_t *row, uint16_t *out) {
    int i = 0;
#if defined(__SSE2__)
    const __m128i zero = _mm_setzero_si128();
    for (; c->last > 0 && i + 2 <= c->count; i += 2) {
        __m128i a = _mm_loadl_epi64((const __m128i *)(const void *)(row + (size_t)c->left[i] * 4u));
        __m128i b = _mm_loadl_epi64((const __m128i *)(const void *)(row + (size_t)c->left[i + 1] * 4u));
        __m128i near = _mm_unpacklo_epi8(_mm_unpacklo_epi32(a, b), zero);
        __m128i far = _mm_unpackhi_epi8(_mm_unpacklo_epi32(a, b), zero);
        __m128i wf = _mm_unpacklo_epi64(_mm_set1_epi16((short)c->weight[i]), _mm_set1_epi16((short)c->weight[i + 1]));
        __m128i wn = _mm_sub_epi16(_mm_set1_epi16(256), wf);
        __m128i mixed = _mm_add_epi16(_mm_mullo_epi16(near, wn), _mm_mullo_epi16(far, wf));
        _mm_storeu_si128((__m128i *)(void *)(out + (size_t)i * 4u), mixed);
    }
#endif
    for (; i < c->count; i++) {
        const uint8_t *near = row + (size_t)c->left[i] * 4u;
        const uint8_t *far = c->last > 0 ? near + 4 : near;
        for (int k = 0; k < 4; k++) {
            out[(size_t)i * 4u + (size_t)k] = (uint16_t)(near[k] * (256u - c->weight[i]) + far[k] * c->weight[i]);
        }
    }
}

/* Two rows of mix_across, the lower one with a weight of WY1 of 256. */
static void mix_down(const uint16_t *upper, const uint16_t *lower, uint32_t wy1, int count, uint32_t *out) {
    int i = 0;
#if defined(__SSE2__)
    const __m128i below = _mm_set1_epi16((short)wy1);
    const __m128i above = _mm_set1_epi16((short)(256u - wy1));
    const __m128i half = _mm_set1_epi32(32768);
    for (; i + 2 <= count; i += 2) {
        __m128i a = _mm_loadu_si128((const __m128i *)(const void *)(upper + (size_t)i * 4u));
        __m128i b = _mm_loadu_si128((const __m128i *)(const void *)(lower + (size_t)i * 4u));
        __m128i lo0 = _mm_mullo_epi16(a, above), hi0 = _mm_mulhi_epu16(a, above);
        __m128i lo1 = _mm_mullo_epi16(b, below), hi1 = _mm_mulhi_epu16(b, below);
        __m128i first = _mm_add_epi32(_mm_unpacklo_epi16(lo0, hi0), _mm_unpacklo_epi16(lo1, hi1));
        __m128i second = _mm_add_epi32(_mm_unpackhi_epi16(lo0, hi0), _mm_unpackhi_epi16(lo1, hi1));
        first = _mm_srli_epi32(_mm_add_epi32(first, half), 16);
        second = _mm_srli_epi32(_mm_add_epi32(second, half), 16);
        first = _mm_packs_epi32(first, second);
        _mm_storel_epi64((__m128i *)(void *)(out + i), _mm_packus_epi16(first, first));
    }
#endif
    for (; i < count; i++) {
        uint32_t texel = 0u;
        for (size_t k = 0; k < 4u; k++) {
            size_t at = (size_t)i * 4u + k;
            texel |= (upper[at] * (256u - wy1) + lower[at] * wy1 + 32768u) >> 16 << (8u * k);
        }
        out[i] = texel;
    }
}

/* Rows of a picture on their way down, of which neighbouring target rows mostly share one. */
typedef struct mixed_rows {
    uint16_t texels[2][CPU_SPAN * 4];
    int row[2]; /* of the picture, -1 for none */
} mixed_rows;

static const uint16_t *mixed_row(mixed_rows *m, const texel_columns *c, const cpu_image_entry *img, int row,
                                 int other) {
    int at = m->row[0] == row ? 0 : m->row[1] == row ? 1 : m->row[0] == other ? 1 : 0;
    if (m->row[at] != row) {
        mix_across(c, img->rgba + (size_t)row * (size_t)img->width * 4u, m->texels[at]);
        m->row[at] = row;
    }
    return m->texels[at];
}

static void tint_texels(uint32_t *texels, int count, const uint8_t tint[4]) {
    for (int i = 0; i < count; i++) {
        uint32_t out = 0u;
        for (int k = 0; k < 4; k++) {
            out |= ((texels[i] >> (8 * k) & 0xFFu) * tint[k] + 127u) / 255u << (8 * k);
        }
        texels[i] = out;
    }
}

static void draw_image_aligned(const cpu_surface *surf, const cpu_image_entry *img, int ix_base, int iy_base, int x0,
                               int y0, int x1, int y1) {
    int bx0 = x0 > ix_base ? x0 : ix_base;
    int by0 = y0 > iy_base ? y0 : iy_base;
    int bx1 = x1 < ix_base + img->width ? x1 : ix_base + img->width;
    int by1 = y1 < iy_base + img->height ? y1 : iy_base + img->height;
    for (int y = by0; y < by1; y++) {
        const uint8_t *sp = img->rgba + ((size_t)(y - iy_base) * (size_t)img->width + (size_t)(bx0 - ix_base)) * 4u;
        uint8_t *dst = surf->pixels + (size_t)y * surf->stride + (size_t)bx0 * 4u;
        for (int x = bx0; x < bx1; x += CPU_SPAN) {
            int n = bx1 - x < CPU_SPAN ? bx1 - x : CPU_SPAN;
            uint32_t texels[CPU_SPAN];
            memcpy(texels, sp + (size_t)(x - bx0) * 4u, (size_t)n * 4u);
            cpu_blend_texels(dst + (size_t)(x - bx0) * 4u, texels, n, surf->format);
        }
    }
}

static void draw_image(const umber_cpu *c, const cpu_surface *surf, const umber_frame *frame,
                       const umber_command *cmd) {
    if (!isfinite(cmd->w) || !isfinite(cmd->h) || cmd->w <= 0.0f || cmd->h <= 0.0f) {
        return;
    }
    if (cmd->ref < 1u || cmd->ref >= c->image_cap) {
        return;
    }
    const cpu_image_entry *img = &c->images[cmd->ref];
    if (img->rgba == NULL || img->width <= 0 || img->height <= 0) {
        return;
    }
    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    if (!umber_cpu_priv_rect_bounds(frame, cmd->clip, surf, cmd->x, cmd->y, cmd->x + cmd->w, cmd->y + cmd->h, &x0, &y0,
                                    &x1, &y1)) {
        return;
    }
    uint8_t tint[4];
    cpu_unpack_rgba(cmd->colour, tint);
    if (tint[3] == 0u) {
        return;
    }
    bool sharp = radii_sharp(cmd->radii);
    bool unit_tint = tint[0] == 255u && tint[1] == 255u && tint[2] == 255u && tint[3] == 255u;
    bool has_uv = isfinite(cmd->p[0]) && isfinite(cmd->p[1]) && isfinite(cmd->p[2]) && isfinite(cmd->p[3]) &&
                  cmd->p[2] > cmd->p[0] && cmd->p[3] > cmd->p[1];
    if (sharp && unit_tint && !has_uv && cmd->x == floorf(cmd->x) && cmd->y == floorf(cmd->y) &&
        cmd->w == (float)img->width && cmd->h == (float)img->height) {
        draw_image_aligned(surf, img, (int)cmd->x, (int)cmd->y, x0, y0, x1, y1);
        return;
    }
    float cx = cmd->x + cmd->w * 0.5f;
    float cy = cmd->y + cmd->h * 0.5f;
    float hx = cmd->w * 0.5f;
    float hy = cmd->h * 0.5f;
    float cr[4];
    clamp_radii(cmd->radii, hx, hy, cr);
    float u0 = has_uv ? cmd->p[0] : 0.0f;
    float v0 = has_uv ? cmd->p[1] : 0.0f;
    float u_span = has_uv ? (cmd->p[2] - cmd->p[0]) : 1.0f;
    float v_span = has_uv ? (cmd->p[3] - cmd->p[1]) : 1.0f;
    float inv_w = ((float)img->width * u_span) / cmd->w;
    float inv_h = ((float)img->height * v_span) / cmd->h;
    float u_off = u0 * (float)img->width - 0.5f;
    float v_off = v0 * (float)img->height - 0.5f;
    int max_iy = img->height - 1;
    for (int left = x0; left < x1; left += CPU_SPAN) {
        int right = x1 - left < CPU_SPAN ? x1 : left + CPU_SPAN;
        texel_columns columns;
        mixed_rows rows;
        rows.row[0] = rows.row[1] = -1;
        place_columns(&columns, img->width - 1, left, right, cmd->x, u_off, inv_w);
        for (int y = y0; y < y1; y++) {
            float py_abs = (float)y + 0.5f;
            float py = py_abs - cy;
            float y_cov = sharp ? cpu_clampf(0.5f - (fabsf(py) - hy), 0.0f, 1.0f) : 1.0f;
            if (y_cov <= 0.0f) {
                continue;
            }
            float sy = cpu_clampf(v_off + (py_abs - cmd->y) * inv_h, 0.0f, (float)max_iy);
            int iy0 = (int)floorf(sy);
            int iy1 = iy0 < max_iy ? (iy0 + 1) : max_iy;
            uint32_t wy1 = (uint32_t)lroundf((sy - (float)iy0) * 256.0f);
            const uint16_t *upper = mixed_row(&rows, &columns, img, iy0, iy1);
            const uint16_t *lower = mixed_row(&rows, &columns, img, iy1, iy0);
            uint32_t texels[CPU_SPAN];
            mix_down(upper, lower, wy1, right - left, texels);
            if (!unit_tint) {
                tint_texels(texels, right - left, tint);
            }
            int in0 = right;
            int in1 = right;
            row_interior_span(py, hy, cmd->x, cmd->x + cmd->w, cr, 0.5f, left, right, &in0, &in1);
            if (y_cov < 0.999f) {
                in0 = in1 = right;
            }
            for (int x = left; x < right; x++) {
                if (x == in0) {
                    x = in1;
                    if (x >= right) {
                        break;
                    }
                }
                float px = ((float)x + 0.5f) - cx;
                float cov = sharp ? fminf(cpu_clampf(0.5f - (fabsf(px) - hx), 0.0f, 1.0f), y_cov)
                                  : cpu_clampf(0.5f - sd_rounded_box_clamped(px, py, hx, hy, cr), 0.0f, 1.0f);
                uint32_t texel = texels[x - left];
                uint32_t sa = cov >= 0.999f ? texel >> 24 : (uint32_t)((float)(texel >> 24) * cov + 0.5f);
                texels[x - left] = (texel & 0x00FFFFFFu) | sa << 24;
            }
            cpu_blend_texels(surf->pixels + (size_t)y * surf->stride + (size_t)left * 4u, texels, right - left,
                             surf->format);
        }
    }
}

bool umber_cpu_priv_turned_bounds(const umber_frame *frame, const umber_command *cmd, const cpu_surface *surf,
                                  const cpu_turn *turn, float pad, int bounds[4]) {
    float hx = cmd->w * 0.5f;
    float hy = cmd->h * 0.5f;
    float dx = cmd->x + hx - turn->cx;
    float dy = cmd->y + hy - turn->cy;
    float x = turn->cx + (turn->cosine * dx - turn->sine * dy);
    float y = turn->cy + (turn->sine * dx + turn->cosine * dy);
    float ex = fabsf(turn->cosine) * hx + fabsf(turn->sine) * hy + pad;
    float ey = fabsf(turn->sine) * hx + fabsf(turn->cosine) * hy + pad;
    return umber_cpu_priv_rect_bounds(frame, cmd->clip, surf, x - ex, y - ey, x + ex, y + ey, &bounds[0], &bounds[1],
                                      &bounds[2], &bounds[3]);
}

typedef struct turned_paint {
    uint8_t c0[4], c1[4];
    float radii[4];
    float dx, dy, mode, tail;
    float width, start, sweep, inv_sigma;
    const cpu_image_entry *image;
    float u0, v0, du, dv;
} turned_paint;

static bool prepare_turned(const umber_cpu *c, const umber_command *cmd, turned_paint *p) {
    cpu_unpack_rgba(cmd->colour, p->c0);
    cpu_unpack_rgba(cmd->colour2, p->c1);
    clamp_radii(cmd->radii, cmd->w * 0.5f, cmd->h * 0.5f, p->radii);
    p->width = fminf(cmd->w, cmd->h);
    float param = isfinite(cmd->p[0]) ? cmd->p[0] : 0.0f;
    if (cmd->kind == UMBER_BORDER || cmd->kind == UMBER_ARC) {
        p->width = param;
        if (p->width <= 0.0f) {
            return false;
        }
    }
    switch (cmd->kind) {
    case UMBER_BORDER:
    case UMBER_GRADIENT: {
        bool grad = cmd->kind == UMBER_GRADIENT;
        float angle = grad ? param : (isfinite(cmd->p[1]) ? cmd->p[1] : 0.0f);
        float rad = angle * (CPU_PI / 180.0f);
        float dx = cosf(rad);
        float dy = sinf(rad);
        float span = fabsf(dx) * cmd->w + fabsf(dy) * cmd->h;
        p->dx = span > 0.0f ? dx / span : 0.0f;
        p->dy = span > 0.0f ? dy / span : 0.0f;
        p->mode = grad ? 1.0f : (isfinite(cmd->p[2]) ? cmd->p[2] : 0.0f);
        p->tail = isfinite(cmd->p[3]) ? cmd->p[3] : 0.0f;
        return true;
    }
    case UMBER_ARC:
        p->start = isfinite(cmd->p[1]) ? cmd->p[1] : 0.0f;
        p->sweep = cmd->p[2];
        return isfinite(p->sweep) && p->sweep > 0.0f;
    case UMBER_SHADOW:
        if (param >= 0.5f) {
            p->inv_sigma = 1.0f / (param * 0.5f * CPU_SQRT2);
            float r = roundf(fmaxf(fmaxf(p->radii[0], p->radii[1]), fmaxf(p->radii[2], p->radii[3])));
            for (int k = 0; k < 4; k++) {
                p->radii[k] = r;
            }
        }
        return true;
    case UMBER_IMAGE: {
        if (cmd->ref == 0u || cmd->ref >= c->image_cap || c->images[cmd->ref].rgba == NULL) {
            return false;
        }
        p->image = &c->images[cmd->ref];
        bool uv = isfinite(cmd->p[0]) && isfinite(cmd->p[1]) && isfinite(cmd->p[2]) && isfinite(cmd->p[3]) &&
                  cmd->p[2] > cmd->p[0] && cmd->p[3] > cmd->p[1];
        p->u0 = uv ? cmd->p[0] : 0.0f;
        p->v0 = uv ? cmd->p[1] : 0.0f;
        p->du = uv ? cmd->p[2] - p->u0 : 1.0f;
        p->dv = uv ? cmd->p[3] - p->v0 : 1.0f;
        return isfinite(p->du) && isfinite(p->dv);
    }
    case UMBER_FILL:
    case UMBER_PUNCH:
        return true;
    default:
        return false;
    }
}

static void sample_turned(const turned_paint *p, float u, float v, uint8_t colour[4]) {
    const cpu_image_entry *img = p->image;
    /* Above 2^24 the last texel index can round past the row in float. */
    double sx = ((double)p->u0 + (double)u * p->du) * img->width - 0.5;
    double sy = ((double)p->v0 + (double)v * p->dv) * img->height - 0.5;
    sx = fmin(fmax(sx, 0.0), img->width - 1);
    sy = fmin(fmax(sy, 0.0), img->height - 1);
    int ix = (int)sx;
    int iy = (int)sy;
    uint32_t wy = (uint32_t)lround((sy - iy) * 256.0);
    size_t stride = (size_t)img->width * 4u;
    const uint8_t *row = img->rgba + (size_t)iy * stride + (size_t)ix * 4u;
    uint32_t tex[4];
    sample_bilinear_rgba(row, iy + 1 < img->height ? row + stride : row, img->width - 1 - ix, (float)(sx - ix),
                         256u - wy, wy, tex);
    for (int k = 0; k < 4; k++) {
        colour[k] = (uint8_t)cpu_div255(tex[k] * p->c0[k]);
    }
}

static void draw_turned(const umber_cpu *c, const cpu_surface *surf, const umber_frame *frame, const umber_command *cmd,
                        const cpu_turn *turn) {
    if (!(cmd->w > 0.0f && cmd->h > 0.0f) || !isfinite(cmd->w) || !isfinite(cmd->h)) {
        return;
    }
    turned_paint p = {0};
    if (!prepare_turned(c, cmd, &p)) {
        return;
    }
    float pad = p.inv_sigma > 0.0f ? ceilf(1.5f * cmd->p[0]) + 1.0f : 1.0f;
    int b[4];
    if (!umber_cpu_priv_turned_bounds(frame, cmd, surf, turn, pad, b)) {
        return;
    }
    float hx = cmd->w * 0.5f;
    float hy = cmd->h * 0.5f;
    float thick = fminf(cmd->w, cmd->h);
    for (int y = b[1]; y < b[3]; y++) {
        uint8_t *dst = surf->pixels + (size_t)y * surf->stride + (size_t)b[0] * 4u;
        for (int x = b[0]; x < b[2]; x++, dst += 4) {
            float px = (float)x + 0.5f;
            float py = (float)y + 0.5f;
            cpu_unturn(turn, &px, &py);
            px -= cmd->x + hx;
            py -= cmd->y + hy;
            float d;
            if (cmd->kind == UMBER_ARC) {
                float along = atan2f(px, -py) / (2.0f * CPU_PI) - p.start;
                if (along - floorf(along) > p.sweep) {
                    continue;
                }
                d = sqrtf(px * px + py * py) - 0.5f * thick;
            } else {
                d = sd_rounded_box_clamped(px, py, hx, hy, p.radii);
            }
            float cov = p.inv_sigma > 0.0f ? fast_half_erfc(d * p.inv_sigma) : cpu_band_cover(-d, thick, p.width);
            if (cov <= 0.0f) {
                continue;
            }
            if (cmd->kind == UMBER_PUNCH) {
                cpu_punch_pixel_fmt(dst, surf->format, cov);
                continue;
            }
            uint8_t colour[4];
            if (p.image != NULL) {
                sample_turned(&p, (px + hx) / cmd->w, (py + hy) / cmd->h, colour);
            } else {
                float t = cpu_clampf(px * p.dx + py * p.dy + 0.5f, 0.0f, 1.0f);
                eval_border_colour(p.c0, p.c1, p.mode, p.tail, t, colour);
            }
            cpu_blend_pixel_fmt(dst, surf->format, colour[0], colour[1], colour[2], (uint32_t)(colour[3] * cov + 0.5f));
        }
    }
}

static uint32_t pack_material_rgba(const float col[4], float opacity) {
    uint8_t r = (uint8_t)(cpu_clampf(isfinite(col[0]) ? col[0] : 0.0f, 0.0f, 1.0f) * 255.0f + 0.5f);
    uint8_t g = (uint8_t)(cpu_clampf(isfinite(col[1]) ? col[1] : 0.0f, 0.0f, 1.0f) * 255.0f + 0.5f);
    uint8_t b = (uint8_t)(cpu_clampf(isfinite(col[2]) ? col[2] : 0.0f, 0.0f, 1.0f) * 255.0f + 0.5f);
    float raw_a = isfinite(col[3]) ? cpu_clampf(col[3], 0.0f, 1.0f) : 1.0f;
    uint8_t a = (uint8_t)(cpu_clampf(raw_a * opacity, 0.0f, 1.0f) * 255.0f + 0.5f);
    return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
}

umber_cpu *umber_cpu_open(const umber_face *faces, int face_count, char *why, size_t why_size) {
    if (face_count < 0 || (face_count > 0 && faces == NULL)) {
        if (why != NULL && why_size > 0u) {
            snprintf(why, why_size, "invalid face array");
        }
        return NULL;
    }
    umber_cpu *c = calloc(1u, sizeof *c);
    if (c == NULL) {
        if (why != NULL && why_size > 0u) {
            snprintf(why, why_size, "out of memory");
        }
        return NULL;
    }
    c->text_optics = umber_text_optics_default();
    if (!umber_cpu_priv_text_init(c, faces, face_count, why, why_size)) {
        umber_cpu_close(c);
        return NULL;
    }
    return c;
}

static void release_cpu_rgba(uint8_t *rgba, void (*free_fn)(void *ctx, uint8_t *rgba), void *free_ctx) {
    if (rgba == NULL) {
        return;
    }
    if (free_fn != NULL) {
        free_fn(free_ctx, rgba);
    } else {
        free(rgba);
    }
}

static bool ensure_cpu_image_cap(umber_cpu *c, uint32_t slot) {
    if (slot < c->image_cap) {
        return true;
    }
    uint32_t new_cap = c->image_cap == 0u ? 64u : c->image_cap;
    while (new_cap <= slot) {
        new_cap =
            new_cap <= ((uint32_t)UMBER_MAX_IMAGES + 1u) / 2u ? (new_cap * 2u) : ((uint32_t)UMBER_MAX_IMAGES + 1u);
    }
    if (new_cap > (uint32_t)UMBER_MAX_IMAGES + 1u) {
        new_cap = (uint32_t)UMBER_MAX_IMAGES + 1u;
    }
    cpu_image_entry *grown = realloc(c->images, (size_t)new_cap * sizeof *grown);
    if (grown == NULL) {
        return false;
    }
    memset(grown + c->image_cap, 0, (size_t)(new_cap - c->image_cap) * sizeof *grown);
    c->images = grown;
    c->image_cap = new_cap;
    return true;
}

void umber_cpu_close(umber_cpu *c) {
    if (c == NULL) {
        return;
    }
    if (c->images != NULL) {
        for (uint32_t i = 0u; i < c->image_cap; i++) {
            release_cpu_rgba(c->images[i].rgba, c->images[i].free_fn, c->images[i].free_ctx);
        }
        free(c->images);
    }
    umber_cpu_priv_glass_free(c);
    umber_cpu_priv_text_deinit(c);
    free(c);
}

void umber_cpu_set_text_optics(umber_cpu *c, umber_text_optics optics) {
    if (c == NULL) {
        return;
    }
    umber_text_optics def = umber_text_optics_default();
    float gamma = isfinite(optics.gamma) ? fminf(fmaxf(optics.gamma, 1.0f), 3.0f) : def.gamma;
    float contrast = isfinite(optics.contrast) ? fminf(fmaxf(optics.contrast, 0.0f), 1.0f) : def.contrast;
    c->text_optics = (umber_text_optics){
        .gamma = gamma,
        .contrast = contrast == 0.0f ? 0.0f : contrast,
    };
    memset(c->alpha_luts, 0, sizeof c->alpha_luts);
    c->alpha_lut_next = 0u;
}

umber_text_optics umber_cpu_text_optics_get(const umber_cpu *c) {
    return c != NULL ? c->text_optics : umber_text_optics_default();
}

static const uint32_t CPU_IMAGE_FLAG_MASK = UMBER_IMAGE_OPAQUE | UMBER_IMAGE_TRANSPARENT | UMBER_IMAGE_VOLATILE;

bool umber_cpu_set_image_ex(umber_cpu *c, uint32_t slot, int w, int h, const uint8_t *rgba, uint32_t flags) {
    if (c == NULL || slot < 1u || slot > (uint32_t)UMBER_MAX_IMAGES || w <= 0 || h <= 0 || rgba == NULL ||
        (flags & ~CPU_IMAGE_FLAG_MASK) != 0u) {
        return false;
    }
    if ((size_t)w > SIZE_MAX / 4u / (size_t)h) {
        return false;
    }
    size_t bytes = (size_t)w * (size_t)h * 4u;
    if (!ensure_cpu_image_cap(c, slot)) {
        return false;
    }
    c->image_generation++;
    cpu_image_entry *ent = &c->images[slot];
    if (ent->rgba != NULL && ent->width == w && ent->height == h && ent->free_fn == NULL) {
        memcpy(ent->rgba, rgba, bytes);
        return true;
    }
    uint8_t *copy = malloc(bytes);
    if (copy == NULL) {
        return false;
    }
    memcpy(copy, rgba, bytes);
    release_cpu_rgba(ent->rgba, ent->free_fn, ent->free_ctx);
    *ent = (cpu_image_entry){.width = w, .height = h, .rgba = copy};
    return true;
}

bool umber_cpu_set_image(umber_cpu *c, uint32_t slot, int w, int h, const uint8_t *rgba) {
    return umber_cpu_set_image_ex(c, slot, w, h, rgba, 0u);
}

bool umber_cpu_set_image_take(umber_cpu *c, uint32_t slot, int w, int h, uint8_t *rgba,
                              void (*free_fn)(void *ctx, uint8_t *rgba), void *free_ctx, uint32_t flags) {
    if (c == NULL || slot < 1u || slot > (uint32_t)UMBER_MAX_IMAGES || w <= 0 || h <= 0 || rgba == NULL ||
        (flags & ~CPU_IMAGE_FLAG_MASK) != 0u || (size_t)w > SIZE_MAX / 4u / (size_t)h ||
        !ensure_cpu_image_cap(c, slot)) {
        release_cpu_rgba(rgba, free_fn, free_ctx);
        return false;
    }
    c->image_generation++;
    cpu_image_entry *ent = &c->images[slot];
    release_cpu_rgba(ent->rgba, ent->free_fn, ent->free_ctx);
    *ent = (cpu_image_entry){.width = w, .height = h, .rgba = rgba, .free_fn = free_fn, .free_ctx = free_ctx};
    return true;
}

bool umber_cpu_set_image_subrect(umber_cpu *c, uint32_t slot, int x, int y, int w, int h, const uint8_t *rgba,
                                 uint32_t flags) {
    if (c == NULL || slot < 1u || slot >= c->image_cap || rgba == NULL || (flags & ~CPU_IMAGE_FLAG_MASK) != 0u) {
        return false;
    }
    cpu_image_entry *ent = &c->images[slot];
    if (ent->rgba == NULL || x < 0 || y < 0 || w <= 0 || h <= 0 || (int64_t)x + (int64_t)w > (int64_t)ent->width ||
        (int64_t)y + (int64_t)h > (int64_t)ent->height) {
        return false;
    }
    c->image_generation++;
    size_t row_bytes = (size_t)w * 4u;
    for (int row = 0; row < h; row++) {
        uint8_t *dst = ent->rgba + ((size_t)(y + row) * (size_t)ent->width + (size_t)x) * 4u;
        memcpy(dst, rgba + (size_t)row * row_bytes, row_bytes);
    }
    return true;
}

void umber_cpu_drop_image(umber_cpu *c, uint32_t slot) {
    if (c == NULL || slot < 1u || slot >= c->image_cap) {
        return;
    }
    c->image_generation++;
    release_cpu_rgba(c->images[slot].rgba, c->images[slot].free_fn, c->images[slot].free_ctx);
    c->images[slot] = (cpu_image_entry){0};
}

static bool validate_cpu_target(const umber_cpu_target *target) {
    if (target == NULL || target->pixels == NULL || target->width <= 0 || target->height <= 0) {
        return false;
    }
    if (target->format != UMBER_CPU_FORMAT_RGBA8 && target->format != UMBER_CPU_FORMAT_ARGB8888 &&
        target->format != UMBER_CPU_FORMAT_XRGB8888) {
        return false;
    }
    if ((size_t)target->width > SIZE_MAX / 4u) {
        return false;
    }
    size_t row_bytes = (size_t)target->width * 4u;
    if (target->stride < row_bytes || (size_t)target->height > SIZE_MAX / target->stride) {
        return false;
    }
    return true;
}

static bool clamp_damage_rect(const umber_cpu_rect *r, int w, int h, int *x0, int *y0, int *x1, int *y1) {
    if (r->w <= 0 || r->h <= 0) {
        return false;
    }
    int64_t rx0 = (int64_t)r->x;
    int64_t ry0 = (int64_t)r->y;
    int64_t rx1 = rx0 + (int64_t)r->w;
    int64_t ry1 = ry0 + (int64_t)r->h;
    if (rx1 <= 0 || ry1 <= 0 || rx0 >= (int64_t)w || ry0 >= (int64_t)h) {
        return false;
    }
    *x0 = rx0 > 0 ? (int)rx0 : 0;
    *y0 = ry0 > 0 ? (int)ry0 : 0;
    *x1 = rx1 < (int64_t)w ? (int)rx1 : w;
    *y1 = ry1 < (int64_t)h ? (int)ry1 : h;
    return *x0 < *x1 && *y0 < *y1;
}

static void clear_surface_rect(const cpu_surface *surf, const uint8_t px[4]) {
    int count = surf->clip_x1 - surf->clip_x0;
    uint32_t packed = 0u;
    memcpy(&packed, px, 4u);
    for (int y = surf->clip_y0; y < surf->clip_y1; y++) {
        uint8_t *p = surf->pixels + (size_t)y * surf->stride + (size_t)surf->clip_x0 * 4u;
        cpu_fill_span_u32(p, count, packed);
    }
}

static bool scope_member(const cpu_draw_scope *scope, const umber_command *cmd) {
    if (!scope->screen) {
        return true;
    }
    return cmd->plane < scope->plane_limit && cmd->reflect < 32u &&
           (scope->sources == 0u || (scope->sources & (UINT32_C(1) << cmd->reflect)) != 0u);
}

static void extend_skip(uint32_t *skip, uint32_t i, uint32_t count, uint32_t fallbacks) {
    uint32_t rem = count - i - 1u;
    uint32_t end = fallbacks >= rem ? count : i + 1u + fallbacks;
    *skip = end > *skip ? end : *skip;
}

typedef struct cpu_spans {
    cpu_turn turn;
    uint32_t until, skip, unturned;
} cpu_spans;

static void begin_turn(cpu_spans *spans, const umber_command *cmd, uint32_t i, uint32_t count) {
    float angle = cmd->p[0] * CPU_PI / 180.0f;
    spans->until = 0;
    if (angle == 0.0f || !isfinite(angle)) {
        return;
    }
    spans->turn = (cpu_turn){
        .cosine = cosf(angle),
        .sine = sinf(angle),
        .cx = cmd->x + 0.5f * cmd->w,
        .cy = cmd->y + 0.5f * cmd->h,
    };
    extend_skip(&spans->until, i, count, cmd->ref);
}

static void draw_material_command(umber_cpu *c, const umber_frame *frame, const cpu_surface *surf,
                                  const cpu_draw_scope *scope, uint32_t i, bool member, cpu_spans *spans,
                                  const cpu_turn *turn) {
    const umber_command *cmd = &frame->commands[i];
    if (frame->placements == NULL || cmd->ref >= frame->placement_count) {
        return;
    }
    const umber_material_placement *pl = &frame->placements[cmd->ref];
    if (frame->materials == NULL || pl->material >= frame->material_count) {
        return;
    }
    const umber_material *mat = &frame->materials[pl->material];
    float op = isfinite(pl->opacity) ? cpu_clampf(pl->opacity, 0.0f, 1.0f) : 0.0f;
    bool trans = isfinite(mat->transmission) && mat->transmission > 0.0f;
    if (trans && umber_cpu_priv_glass_ready(c, frame, cmd, scope->depth)) {
        if (member) {
            umber_cpu_priv_draw_glass(c, frame, surf, i, scope->depth, turn);
        }
        extend_skip(&spans->skip, i, frame->count, pl->fallbacks);
        return;
    }
    if (trans && pl->fallbacks > 0u) {
        extend_skip(&spans->unturned, i, frame->count, pl->fallbacks);
        return;
    }
    if (op > 0.0f && member) {
        umber_command fb = *cmd;
        fb.kind = UMBER_FILL;
        fb.colour = pack_material_rgba(trans ? mat->fallback_colour : mat->base_colour, op);
        if (turn != NULL) {
            draw_turned(c, surf, frame, &fb, turn);
        } else {
            draw_fill_or_gradient(surf, frame, &fb, false);
        }
    }
    if (!trans && pl->fallbacks > 0u) {
        extend_skip(&spans->skip, i, frame->count, pl->fallbacks);
    }
}

static void draw_lens_command(umber_cpu *c, const umber_frame *frame, const cpu_surface *surf,
                              const cpu_draw_scope *scope, uint32_t i, bool member, cpu_spans *spans,
                              const cpu_turn *turn) {
    const umber_command *cmd = &frame->commands[i];
    if (!umber_cpu_priv_glass_ready(c, frame, cmd, scope->depth)) {
        if (frame->lenses != NULL && cmd->ref < frame->lens_count) {
            extend_skip(&spans->unturned, i, frame->count, frame->lenses[cmd->ref].fallbacks);
        }
        return;
    }
    if (member) {
        umber_cpu_priv_draw_glass(c, frame, surf, i, scope->depth, turn);
    }
    extend_skip(&spans->skip, i, frame->count, frame->lenses[cmd->ref].fallbacks);
}

static void draw_plain_command(umber_cpu *c, const umber_frame *frame, const cpu_surface *surf,
                               const umber_command *cmd) {
    switch (cmd->kind) {
    case UMBER_FILL:
        draw_fill_or_gradient(surf, frame, cmd, false);
        break;
    case UMBER_GRADIENT:
        draw_fill_or_gradient(surf, frame, cmd, true);
        break;
    case UMBER_BORDER:
        draw_border(surf, frame, cmd);
        break;
    case UMBER_SHADOW:
        draw_shadow(surf, frame, cmd);
        break;
    case UMBER_ARC:
        draw_arc(surf, frame, cmd);
        break;
    case UMBER_PUNCH:
        draw_punch(surf, frame, cmd);
        break;
    case UMBER_TEXT:
        umber_cpu_priv_draw_text(c, surf, frame, cmd);
        break;
    case UMBER_IMAGE:
        draw_image(c, surf, frame, cmd);
        break;
    default:
        break;
    }
}

void umber_cpu_priv_draw_commands(umber_cpu *c, const umber_frame *frame, const cpu_surface *surf,
                                  const cpu_draw_scope *scope) {
    cpu_spans spans = {0};
    uint32_t end = scope->end < frame->count ? scope->end : frame->count;
    for (uint32_t i = 0u; i < end; i++) {
        if (i < spans.skip) {
            continue;
        }
        const umber_command *cmd = &frame->commands[i];
        if (cmd->kind == UMBER_TURN) {
            begin_turn(&spans, cmd, i, frame->count);
            continue;
        }
        const cpu_turn *turn = i < spans.until && i >= spans.unturned && cmd->kind != UMBER_TEXT ? &spans.turn : NULL;
        bool member = scope_member(scope, cmd);
        if (cmd->kind == UMBER_MATERIAL) {
            draw_material_command(c, frame, surf, scope, i, member, &spans, turn);
        } else if (cmd->kind == UMBER_LENS) {
            draw_lens_command(c, frame, surf, scope, i, member, &spans, turn);
        } else if (member && turn != NULL) {
            draw_turned(c, surf, frame, cmd, turn);
        } else if (member) {
            draw_plain_command(c, frame, surf, cmd);
        }
    }
}

static bool damage_covered_later(const umber_cpu_rect *damage, uint32_t count, uint32_t idx, int w, int h, int x0,
                                 int y0, int x1, int y1) {
    if (count > 32u) {
        return false;
    }
    for (uint32_t k = idx + 1u; k < count; k++) {
        int lx0 = 0;
        int ly0 = 0;
        int lx1 = 0;
        int ly1 = 0;
        if (clamp_damage_rect(&damage[k], w, h, &lx0, &ly0, &lx1, &ly1) && lx0 <= x0 && ly0 <= y0 && lx1 >= x1 &&
            ly1 >= y1) {
            return true;
        }
    }
    return false;
}

bool umber_cpu_draw_damaged(umber_cpu *c, const umber_frame *frame, const umber_cpu_target *target,
                            const umber_cpu_rect *damage, uint32_t damage_count) {
    if (c == NULL || frame == NULL || !validate_cpu_target(target) || (frame->count > 0u && frame->commands == NULL) ||
        (damage_count > 0u && damage == NULL)) {
        return false;
    }
    if (damage_count == 0u) {
        return true;
    }
    uint64_t t0 = cpu_now_ns();
    uint8_t clear_c[4];
    uint8_t clear_px[4];
    cpu_unpack_rgba(frame->clear, clear_c);
    cpu_pack_clear_pixel(clear_c, target->format, clear_px);
    cpu_surface surf = {
        .pixels = target->pixels,
        .width = target->width,
        .height = target->height,
        .stride = target->stride,
        .format = target->format,
    };
    uint64_t rects = 0u;
    uint64_t pixels = 0u;
    for (uint32_t d = 0u; d < damage_count; d++) {
        int x0 = 0;
        int y0 = 0;
        int x1 = 0;
        int y1 = 0;
        if (!clamp_damage_rect(&damage[d], target->width, target->height, &x0, &y0, &x1, &y1)) {
            continue;
        }
        if (damage_covered_later(damage, damage_count, d, target->width, target->height, x0, y0, x1, y1)) {
            continue;
        }
        surf.clip_x0 = x0;
        surf.clip_y0 = y0;
        surf.clip_x1 = x1;
        surf.clip_y1 = y1;
        clear_surface_rect(&surf, clear_px);
        cpu_draw_scope scope = {.end = frame->count};
        umber_cpu_priv_draw_commands(c, frame, &surf, &scope);
        rects++;
        pixels += (uint64_t)(x1 - x0) * (uint64_t)(y1 - y0);
    }
    uint64_t dt = cpu_now_ns() - t0;
    c->draw_stats.draws++;
    c->draw_stats.damage_rects += rects;
    c->draw_stats.pixels += pixels;
    c->draw_stats.commands += rects * (uint64_t)frame->count;
    c->draw_stats.last_draw_ns = dt;
    c->draw_stats.total_draw_ns += dt;
    return true;
}

void umber_cpu_draw_stats_get(const umber_cpu *c, umber_cpu_draw_stats *out) {
    if (out == NULL) {
        return;
    }
    if (c == NULL) {
        *out = (umber_cpu_draw_stats){0};
        return;
    }
    *out = c->draw_stats;
}

void umber_cpu_draw_stats_reset(umber_cpu *c) {
    if (c != NULL) {
        c->draw_stats = (umber_cpu_draw_stats){0};
    }
}

bool umber_cpu_draw_target(umber_cpu *c, const umber_frame *frame, const umber_cpu_target *target) {
    if (target == NULL) {
        return false;
    }
    umber_cpu_rect full = {.x = 0, .y = 0, .w = target->width, .h = target->height};
    return umber_cpu_draw_damaged(c, frame, target, &full, 1u);
}

bool umber_cpu_draw(umber_cpu *c, const umber_frame *frame, uint8_t *rgba, int w, int h) {
    if (w <= 0 || h <= 0 || (size_t)w > SIZE_MAX / 4u) {
        return false;
    }
    umber_cpu_target target = {
        .pixels = rgba,
        .width = w,
        .height = h,
        .stride = (size_t)w * 4u,
        .format = UMBER_CPU_FORMAT_RGBA8,
    };
    return umber_cpu_draw_target(c, frame, &target);
}
