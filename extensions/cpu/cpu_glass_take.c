/* CPU glass backdrop takes: the frame's commands below a glass over the backdrop, downsampled and blurred. */
#include "cpu.h"
#include "cpu_glass.h"
#include "cpu_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct glass_src {
    float *rgba;
    int x0, y0, w, h; /* the rectangle it covers in target pixels */
    int32_t u[4]; /* x0, y0, x1, y1 of target and backdrop together */
} glass_src;

static inline int clampi(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline void backdrop_px(const cpu_glass_state *g, int x, int y, uint8_t out[4]) {
    int bx = x - g->bx;
    int by = y - g->by;
    if (g->backdrop == NULL || bx < 0 || by < 0 || bx >= g->bw || by >= g->bh) {
        memset(out, 0, 4u);
        return;
    }
    memcpy(out, g->backdrop + ((size_t)by * (size_t)g->bw + (size_t)bx) * 4u, 4u);
}

static inline void target_over_backdrop(const cpu_glass_state *g, const uint8_t *scratch, int tw, int x, int y,
                                        uint8_t out[4]) {
    uint32_t px = 0u;
    memcpy(&px, scratch + ((size_t)y * (size_t)tw + (size_t)x) * 4u, 4u);
    uint32_t p[4] = {(px >> 16) & 0xFFu, (px >> 8) & 0xFFu, px & 0xFFu, px >> 24};
    uint8_t b[4];
    backdrop_px(g, x, y, b);
    uint32_t inv = 255u - p[3];
    for (int k = 0; k < 4; k++) {
        uint32_t v = p[k] + ((uint32_t)b[k] * inv + 127u) / 255u;
        out[k] = (uint8_t)(v > 255u ? 255u : v);
    }
}

static inline void source_px(const cpu_glass_state *g, const uint8_t *scratch, int tw, int th, int x, int y,
                             uint8_t out[4]) {
    bool in_target = x >= 0 && y >= 0 && x < tw && y < th;
    bool in_backdrop = g->backdrop != NULL && x >= g->bx && y >= g->by && x - g->bx < g->bw && y - g->by < g->bh;
    if (in_target) {
        if (scratch != NULL) {
            target_over_backdrop(g, scratch, tw, x, y, out);
        } else {
            backdrop_px(g, x, y, out);
        }
    } else if (in_backdrop) {
        backdrop_px(g, x, y, out);
    } else {
        int cx = clampi(x, 0, tw - 1);
        int cy = clampi(y, 0, th - 1);
        if (scratch != NULL) {
            target_over_backdrop(g, scratch, tw, cx, cy, out);
        } else {
            backdrop_px(g, cx, cy, out);
        }
    }
}

static inline void decode_px(const cpu_glass_state *g, const uint8_t px[4], bool linear, float *out) {
    float a = (float)px[3] * (1.0f / 255.0f);
    out[3] = a;
    if (!linear) {
        out[0] = (float)px[0] * (1.0f / 255.0f);
        out[1] = (float)px[1] * (1.0f / 255.0f);
        out[2] = (float)px[2] * (1.0f / 255.0f);
    } else if (px[3] == 255u) {
        out[0] = g->s2l_u8[px[0]];
        out[1] = g->s2l_u8[px[1]];
        out[2] = g->s2l_u8[px[2]];
    } else if (px[3] == 0u) {
        out[0] = out[1] = out[2] = 0.0f;
    } else {
        float inv_a = 1.0f / (float)px[3];
        out[0] = umber_cpu_priv_glass_lut(g->s2l, (float)px[0] * inv_a) * a;
        out[1] = umber_cpu_priv_glass_lut(g->s2l, (float)px[1] * inv_a) * a;
        out[2] = umber_cpu_priv_glass_lut(g->s2l, (float)px[2] * inv_a) * a;
    }
}

static bool scope_is_empty(const umber_frame *frame, const cpu_draw_scope *scope) {
    if ((frame->clear >> 24) != 0u) {
        return false;
    }
    uint32_t end = scope->end < frame->count ? scope->end : frame->count;
    if (!scope->screen) {
        return end == 0u;
    }
    for (uint32_t i = 0u; i < end; i++) {
        const umber_command *cmd = &frame->commands[i];
        if (cmd->plane < scope->plane_limit && cmd->reflect < 32u &&
            (scope->sources == 0u || (scope->sources & (UINT32_C(1) << cmd->reflect)) != 0u)) {
            return false;
        }
    }
    return true;
}

static void clear_rect_argb(uint8_t *pixels, size_t stride, int x0, int y0, int x1, int y1, uint32_t clear_u32) {
    int count = x1 - x0;
    if (count <= 0) {
        return;
    }
    for (int y = y0; y < y1; y++) {
        cpu_fill_span_u32(pixels + (size_t)y * stride + (size_t)x0 * 4u, count, clear_u32);
    }
}

static void render_strip(umber_cpu *c, const umber_frame *frame, const cpu_draw_scope *scope,
                         const umber_cpu_target_size *ts, uint8_t *scratch, uint32_t clear_u32, int x0, int y0, int x1,
                         int y1) {
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    cpu_surface surf = {
        .pixels = scratch,
        .width = ts->width,
        .height = ts->height,
        .stride = (size_t)ts->width * 4u,
        .format = UMBER_CPU_FORMAT_ARGB8888,
        .clip_x0 = x0,
        .clip_y0 = y0,
        .clip_x1 = x1,
        .clip_y1 = y1,
    };
    clear_rect_argb(scratch, surf.stride, x0, y0, x1, y1, clear_u32);
    umber_cpu_priv_draw_commands(c, frame, &surf, scope);
}

/* Draws SCOPE into a new target-sized OUT, except where IN_PLACE already holds it. OUT is NULL when nothing is left. */
static bool render_scope(umber_cpu *c, const umber_frame *frame, const cpu_draw_scope *scope,
                         const umber_cpu_target_size *ts, const cpu_surface *in_place, const glass_src *src,
                         uint8_t **out) {
    if (scope_is_empty(frame, scope)) {
        *out = NULL;
        return true;
    }
    int sx0 = clampi(src->x0, 0, ts->width);
    int sy0 = clampi(src->y0, 0, ts->height);
    int sx1 = clampi(src->x0 + src->w, 0, ts->width);
    int sy1 = clampi(src->y0 + src->h, 0, ts->height);
    if (sx0 >= sx1 || sy0 >= sy1) {
        *out = NULL;
        return true;
    }
    int ox0 = sx0, oy0 = sy0, ox1 = sx0, oy1 = sy0;
    if (in_place != NULL) {
        ox0 = sx0 > in_place->clip_x0 ? sx0 : in_place->clip_x0;
        oy0 = sy0 > in_place->clip_y0 ? sy0 : in_place->clip_y0;
        ox1 = sx1 < in_place->clip_x1 ? sx1 : in_place->clip_x1;
        oy1 = sy1 < in_place->clip_y1 ? sy1 : in_place->clip_y1;
        if (ox0 == sx0 && oy0 == sy0 && ox1 == sx1 && oy1 == sy1) {
            *out = NULL;
            return true;
        }
    }
    *out = malloc((size_t)ts->width * (size_t)ts->height * 4u);
    if (*out == NULL) {
        return false;
    }
    uint8_t clear_c[4];
    uint8_t clear_px[4];
    cpu_unpack_rgba(frame->clear, clear_c);
    cpu_pack_clear_pixel(clear_c, UMBER_CPU_FORMAT_ARGB8888, clear_px);
    uint32_t clear_u32 = 0u;
    memcpy(&clear_u32, clear_px, 4u);
    if (in_place != NULL && ox0 < ox1 && oy0 < oy1) {
        render_strip(c, frame, scope, ts, *out, clear_u32, sx0, sy0, sx1, oy0);
        render_strip(c, frame, scope, ts, *out, clear_u32, sx0, oy1, sx1, sy1);
        render_strip(c, frame, scope, ts, *out, clear_u32, sx0, oy0, ox0, oy1);
        render_strip(c, frame, scope, ts, *out, clear_u32, ox1, oy0, sx1, oy1);
    } else {
        render_strip(c, frame, scope, ts, *out, clear_u32, sx0, sy0, sx1, sy1);
    }
    return true;
}

static void filter_extent(const glass_filter *t, int32_t e[4]) {
    e[0] = t->region[0] - t->f;
    e[1] = t->region[1] - t->f;
    e[2] = t->region[0] + t->region[2] + t->f;
    e[3] = t->region[1] + t->region[3] + t->f;
}

static bool plan_source(const glass_take *t, const int32_t u[4], glass_src *src) {
    int32_t e[4];
    filter_extent(&t->body, e);
    if (t->has_rim) {
        int32_t r[4];
        filter_extent(&t->rim, r);
        e[0] = r[0] < e[0] ? r[0] : e[0];
        e[1] = r[1] < e[1] ? r[1] : e[1];
        e[2] = r[2] > e[2] ? r[2] : e[2];
        e[3] = r[3] > e[3] ? r[3] : e[3];
    }
    int x0 = e[0] > u[0] ? e[0] : u[0];
    int y0 = e[1] > u[1] ? e[1] : u[1];
    int x1 = e[2] < u[2] ? e[2] : u[2];
    int y1 = e[3] < u[3] ? e[3] : u[3];
    memcpy(src->u, u, sizeof src->u);
    src->x0 = x0;
    src->y0 = y0;
    src->w = x1 - x0;
    src->h = y1 - y0;
    return src->w > 0 && src->h > 0;
}

static inline bool decode_argb_span(const cpu_glass_state *g, const uint8_t *sp, int count, bool linear, float *out) {
    bool any = false;
    for (int x = 0; x < count; x++, sp += 4, out += 4) {
        uint32_t argb = 0u;
        memcpy(&argb, sp, 4u);
        if (argb == 0u) {
            out[0] = out[1] = out[2] = out[3] = 0.0f;
            continue;
        }
        any = true;
        uint8_t px[4] = {(uint8_t)(argb >> 16), (uint8_t)(argb >> 8), (uint8_t)argb, (uint8_t)(argb >> 24)};
        decode_px(g, px, linear, out);
    }
    return any;
}

static bool decode_in_place_source(const cpu_glass_state *g, const umber_cpu_target_size *ts,
                                   const cpu_surface *in_place, const uint8_t *scratch, bool linear, glass_src *src) {
    int ox0 = src->x0 > in_place->clip_x0 ? src->x0 : in_place->clip_x0;
    int oy0 = src->y0 > in_place->clip_y0 ? src->y0 : in_place->clip_y0;
    int ox1 = src->x0 + src->w < in_place->clip_x1 ? src->x0 + src->w : in_place->clip_x1;
    int oy1 = src->y0 + src->h < in_place->clip_y1 ? src->y0 + src->h : in_place->clip_y1;
    bool any = false;
    for (int y = 0; y < src->h; y++) {
        int ty = src->y0 + y;
        float *row = src->rgba + (size_t)y * (size_t)src->w * 4u;
        if (ty >= oy0 && ty < oy1 && ox0 < ox1) {
            int left = ox0 - src->x0;
            int mid = ox1 - ox0;
            int right = (src->x0 + src->w) - ox1;
            if (left > 0 && scratch != NULL) {
                const uint8_t *sp = scratch + ((size_t)ty * (size_t)ts->width + (size_t)src->x0) * 4u;
                any |= decode_argb_span(g, sp, left, linear, row);
            }
            const uint8_t *ip = in_place->pixels + (size_t)ty * in_place->stride + (size_t)ox0 * 4u;
            any |= decode_argb_span(g, ip, mid, linear, row + (size_t)left * 4u);
            if (right > 0 && scratch != NULL) {
                const uint8_t *sp = scratch + ((size_t)ty * (size_t)ts->width + (size_t)ox1) * 4u;
                any |= decode_argb_span(g, sp, right, linear, row + (size_t)(left + mid) * 4u);
            }
        } else if (scratch != NULL) {
            const uint8_t *sp = scratch + ((size_t)ty * (size_t)ts->width + (size_t)src->x0) * 4u;
            any |= decode_argb_span(g, sp, src->w, linear, row);
        }
    }
    return any;
}

static bool build_source(umber_cpu *c, const umber_frame *frame, const cpu_draw_scope *scope,
                         const umber_cpu_target_size *ts, const cpu_surface *in_place, bool linear, glass_src *src,
                         bool *out_empty) {
    *out_empty = false;
    uint8_t *scratch = NULL;
    if (!render_scope(c, frame, scope, ts, in_place, src, &scratch)) {
        return false;
    }
    src->rgba = malloc((size_t)src->w * (size_t)src->h * 4u * sizeof(float));
    if (src->rgba == NULL) {
        free(scratch);
        return false;
    }
    const cpu_glass_state *g = c->glass;
    bool direct = scratch == NULL && in_place == NULL && g->backdrop != NULL && src->x0 >= g->bx && src->y0 >= g->by &&
                  src->x0 + src->w <= g->bx + g->bw && src->y0 + src->h <= g->by + g->bh;
    if (direct) {
        for (int y = 0; y < src->h; y++) {
            const uint8_t *bp =
                g->backdrop + ((size_t)(src->y0 + y - g->by) * (size_t)g->bw + (size_t)(src->x0 - g->bx)) * 4u;
            float *row = src->rgba + (size_t)y * (size_t)src->w * 4u;
            for (int x = 0; x < src->w; x++, bp += 4, row += 4) {
                decode_px(g, bp, linear, row);
            }
        }
        return true;
    }
    bool own_bounds = g->backdrop == NULL && src->x0 >= 0 && src->y0 >= 0 && src->x0 + src->w <= ts->width &&
                      src->y0 + src->h <= ts->height;
    if (own_bounds && in_place != NULL && !scope_is_empty(frame, scope)) {
        *out_empty = !decode_in_place_source(g, ts, in_place, scratch, linear, src);
        free(scratch);
        return true;
    }
    bool own = scratch != NULL && own_bounds;
    bool any = !own;
    for (int y = 0; y < src->h; y++) {
        float *row = src->rgba + (size_t)y * (size_t)src->w * 4u;
        if (own) {
            const uint8_t *sp = scratch + ((size_t)(src->y0 + y) * (size_t)ts->width + (size_t)src->x0) * 4u;
            any |= decode_argb_span(g, sp, src->w, linear, row);
            continue;
        }
        for (int x = 0; x < src->w; x++) {
            int tx = src->x0 + x;
            int ty = src->y0 + y;
            uint8_t px[4];
            if (in_place != NULL && !scope_is_empty(frame, scope)) {
                int cx = clampi(tx, 0, ts->width - 1);
                int cy = clampi(ty, 0, ts->height - 1);
                const uint8_t *sp = NULL;
                if (cx >= in_place->clip_x0 && cy >= in_place->clip_y0 && cx < in_place->clip_x1 &&
                    cy < in_place->clip_y1) {
                    sp = in_place->pixels + (size_t)cy * in_place->stride + (size_t)cx * 4u;
                } else if (scratch != NULL) {
                    sp = scratch + ((size_t)cy * (size_t)ts->width + (size_t)cx) * 4u;
                }
                if (sp != NULL) {
                    uint32_t argb = 0u;
                    memcpy(&argb, sp, 4u);
                    px[0] = (uint8_t)(argb >> 16);
                    px[1] = (uint8_t)(argb >> 8);
                    px[2] = (uint8_t)argb;
                    px[3] = (uint8_t)(argb >> 24);
                } else {
                    memset(px, 0, 4u);
                }
            } else {
                source_px(g, scratch, ts->width, ts->height, tx, ty, px);
            }
            decode_px(g, px, linear, row + (size_t)x * 4u);
        }
    }
    *out_empty = !any;
    free(scratch);
    return true;
}

static void tent_weights(int f, float *w) {
    memset(w, 0, sizeof(float) * 2u * (size_t)f);
    float total = 0.0f;
    float ff = (float)f;
    for (int k = 0; k < f; k++) {
        float a = 2.0f * (float)(k >> 1) + 0.5f;
        float wa = 1.0f - a / ff;
        float wb = 1.0f - (a + 1.0f) / ff;
        float off = ((k & 1) == 0 ? 1.0f : -1.0f) * (a + wb / (wa + wb));
        float rel = off - 0.5f;
        float i0 = floorf(rel);
        float t = rel - i0;
        int idx = (int)i0 + f;
        w[idx] += (wa + wb) * (1.0f - t);
        w[idx + 1] += (wa + wb) * t;
        total += wa + wb;
    }
    for (int k = 0; k < 2 * f; k++) {
        w[k] /= total;
    }
}

static void downsample_copy(const glass_src *s, glass_filter *t) {
    int in_x0 = clampi(s->u[0] - t->region[0], 0, t->w);
    int in_x1 = clampi(s->u[2] - t->region[0], in_x0, t->w);
    for (int y = 0; y < t->h; y++) {
        int sy = clampi(t->region[1] + y, s->u[1], s->u[3] - 1) - s->y0;
        const float *srow = s->rgba + (size_t)sy * (size_t)s->w * 4u;
        float *drow = t->rgba + (size_t)y * (size_t)t->w * 4u;
        for (int x = 0; x < in_x0; x++) {
            memcpy(drow + (size_t)x * 4u, srow + (size_t)(s->u[0] - s->x0) * 4u, 4u * sizeof(float));
        }
        if (in_x1 > in_x0) {
            int sx0 = t->region[0] + in_x0 - s->x0;
            memcpy(drow + (size_t)in_x0 * 4u, srow + (size_t)sx0 * 4u, (size_t)(in_x1 - in_x0) * 4u * sizeof(float));
        }
        for (int x = in_x1; x < t->w; x++) {
            memcpy(drow + (size_t)x * 4u, srow + (size_t)(s->u[2] - 1 - s->x0) * 4u, 4u * sizeof(float));
        }
    }
}

static void downsample_h(const glass_src *s, const glass_filter *t, const float *w, float *tmp) {
    int f = t->f;
    int taps = 2 * f;
    for (int row = 0; row < s->h; row++) {
        const float *srow = s->rgba + (size_t)row * (size_t)s->w * 4u;
        float *drow = tmp + (size_t)row * (size_t)t->w * 4u;
        for (int x = 0; x < t->w; x++) {
            int sx0 = t->region[0] + x * f + f / 2 - f;
            float a0 = 0.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
            if (sx0 >= s->u[0] && sx0 + taps <= s->u[2]) {
                const float *p = srow + (size_t)(sx0 - s->x0) * 4u;
                for (int j = 0; j < taps; j++, p += 4) {
                    float wj = w[j];
                    a0 += p[0] * wj;
                    a1 += p[1] * wj;
                    a2 += p[2] * wj;
                    a3 += p[3] * wj;
                }
            } else {
                for (int j = 0; j < taps; j++) {
                    int cx = clampi(sx0 + j, s->u[0], s->u[2] - 1) - s->x0;
                    const float *p = srow + (size_t)cx * 4u;
                    float wj = w[j];
                    a0 += p[0] * wj;
                    a1 += p[1] * wj;
                    a2 += p[2] * wj;
                    a3 += p[3] * wj;
                }
            }
            float *o = drow + (size_t)x * 4u;
            o[0] = a0;
            o[1] = a1;
            o[2] = a2;
            o[3] = a3;
        }
    }
}

static void downsample_v(const glass_src *s, glass_filter *t, const float *w, const float *tmp) {
    int f = t->f;
    int taps = 2 * f;
    if (taps <= 0 || taps > 32) {
        return;
    }
    size_t row_floats = (size_t)t->w * 4u;
    for (int y = 0; y < t->h; y++) {
        int cy = t->region[1] + y * f + f / 2;
        const float *rows[32];
        for (int j = 0; j < taps; j++) {
            int sy = clampi(cy - f + j, s->u[1], s->u[3] - 1) - s->y0;
            rows[j] = tmp + (size_t)sy * row_floats;
        }
        float *drow = t->rgba + (size_t)y * row_floats;
        const float *r0 = rows[0];
        float w0 = w[0];
        for (size_t i = 0; i < row_floats; i++) {
            drow[i] = r0[i] * w0;
        }
        for (int j = 1; j < taps; j++) {
            const float *rj = rows[j];
            float wj = w[j];
            for (size_t i = 0; i < row_floats; i++) {
                drow[i] += rj[i] * wj;
            }
        }
    }
}

static bool downsample(const glass_src *s, glass_filter *t) {
    size_t texels = (size_t)t->w * (size_t)t->h;
    t->rgba = malloc(texels * 4u * sizeof(float));
    if (t->rgba == NULL) {
        return false;
    }
    if (t->f == 1) {
        downsample_copy(s, t);
        return true;
    }
    float w[32];
    tent_weights(t->f, w);
    float *tmp = malloc((size_t)t->w * (size_t)s->h * 4u * sizeof(float));
    if (tmp == NULL) {
        return false;
    }
    downsample_h(s, t, w, tmp);
    downsample_v(s, t, w, tmp);
    free(tmp);
    return true;
}

static float *blur_weights(const glass_filter *t) {
    float *kw = calloc((size_t)t->r + 2u, sizeof *kw);
    if (kw == NULL) {
        return NULL;
    }
    float kk = -0.5f / (t->sigma * t->sigma);
    float step = expf(kk);
    float step2 = step * step;
    float wt = step;
    float d = step * step2;
    kw[0] = 1.0f;
    float total = 1.0f;
    for (int i = 1; i <= t->r; i += 2) {
        float a = wt;
        wt *= d;
        d *= step2;
        float b = i + 1 <= t->r ? wt : 0.0f;
        wt *= d;
        d *= step2;
        kw[i] = a;
        kw[i + 1] = b;
        total += 2.0f * (a + b);
    }
    float inv = 1.0f / total;
    for (int i = 0; i <= t->r; i++) {
        kw[i] *= inv;
    }
    return kw;
}

static void blur_h_clamped(const float *srow, float *drow, int w, int x, const float *kw, int r) {
    const float *c = srow + (size_t)x * 4u;
    float w0 = kw[0];
    float a0 = c[0] * w0, a1 = c[1] * w0, a2 = c[2] * w0, a3 = c[3] * w0;
    for (int j = 1; j <= r; j++) {
        const float *pa = srow + (size_t)clampi(x + j, 0, w - 1) * 4u;
        const float *pb = srow + (size_t)clampi(x - j, 0, w - 1) * 4u;
        float wj = kw[j];
        a0 += (pa[0] + pb[0]) * wj;
        a1 += (pa[1] + pb[1]) * wj;
        a2 += (pa[2] + pb[2]) * wj;
        a3 += (pa[3] + pb[3]) * wj;
    }
    float *o = drow + (size_t)x * 4u;
    o[0] = a0;
    o[1] = a1;
    o[2] = a2;
    o[3] = a3;
}

static void blur_h(const float *src, float *dst, int w, int h, const float *kw, int r, const int box[4]) {
    int x0 = box[0], y0 = box[1], x1 = box[2], y1 = box[3];
    if (y0 > 0) {
        memset(dst, 0, (size_t)y0 * (size_t)w * 4u * sizeof(float));
    }
    if (y1 < h) {
        memset(dst + (size_t)y1 * (size_t)w * 4u, 0, (size_t)(h - y1) * (size_t)w * 4u * sizeof(float));
    }
    int in_x0 = r > x0 ? r : x0;
    int in_x1 = w - r < x1 ? w - r : x1;
    if (in_x0 > x1) {
        in_x0 = x1;
    }
    if (in_x1 < in_x0) {
        in_x1 = in_x0;
    }
    for (int y = y0; y < y1; y++) {
        const float *srow = src + (size_t)y * (size_t)w * 4u;
        float *drow = dst + (size_t)y * (size_t)w * 4u;
        if (x0 > 0) {
            memset(drow, 0, (size_t)x0 * 4u * sizeof(float));
        }
        for (int x = x0; x < in_x0; x++) {
            blur_h_clamped(srow, drow, w, x, kw, r);
        }
        for (int x = in_x0; x < in_x1; x++) {
            const float *c = srow + (size_t)x * 4u;
            float w0 = kw[0];
            float a0 = c[0] * w0, a1 = c[1] * w0, a2 = c[2] * w0, a3 = c[3] * w0;
            for (int j = 1; j <= r; j++) {
                const float *pa = c + (size_t)j * 4u;
                const float *pb = c - (size_t)j * 4u;
                float wj = kw[j];
                a0 += (pa[0] + pb[0]) * wj;
                a1 += (pa[1] + pb[1]) * wj;
                a2 += (pa[2] + pb[2]) * wj;
                a3 += (pa[3] + pb[3]) * wj;
            }
            float *o = drow + (size_t)x * 4u;
            o[0] = a0;
            o[1] = a1;
            o[2] = a2;
            o[3] = a3;
        }
        for (int x = in_x1; x < x1; x++) {
            blur_h_clamped(srow, drow, w, x, kw, r);
        }
        if (x1 < w) {
            memset(drow + (size_t)x1 * 4u, 0, (size_t)(w - x1) * 4u * sizeof(float));
        }
    }
}

static void blur_v(const float *src, float *dst, int w, int h, const float *kw, int r, const int box[4]) {
    size_t row_floats = (size_t)w * 4u;
    size_t fx0 = (size_t)box[0] * 4u;
    size_t fx1 = (size_t)box[2] * 4u;
    int y0 = box[1], y1 = box[3];
    if (y0 > 0) {
        memset(dst, 0, (size_t)y0 * row_floats * sizeof(float));
    }
    if (y1 < h) {
        memset(dst + (size_t)y1 * row_floats, 0, (size_t)(h - y1) * row_floats * sizeof(float));
    }
    float w0 = kw[0];
    for (int y = y0; y < y1; y++) {
        const float *c = src + (size_t)y * row_floats;
        float *o = dst + (size_t)y * row_floats;
        if (fx0 > 0u) {
            memset(o, 0, fx0 * sizeof(float));
        }
        for (size_t i = fx0; i < fx1; i++) {
            o[i] = c[i] * w0;
        }
        for (int j = 1; j <= r; j++) {
            const float *pa = src + (size_t)clampi(y + j, 0, h - 1) * row_floats;
            const float *pb = src + (size_t)clampi(y - j, 0, h - 1) * row_floats;
            float wj = kw[j];
            for (size_t i = fx0; i < fx1; i++) {
                o[i] += (pa[i] + pb[i]) * wj;
            }
        }
        if (fx1 < row_floats) {
            memset(o + fx1, 0, (row_floats - fx1) * sizeof(float));
        }
    }
}

static void find_nonzero_bounds(const float *rgba, int w, int h, int b[4]) {
    int x0 = w, y0 = h, x1 = 0, y1 = 0;
    for (int y = 0; y < h; y++) {
        const float *row = rgba + (size_t)y * (size_t)w * 4u;
        int rx0 = w, rx1 = 0;
        for (int x = 0; x < w; x++) {
            const float *p = row + (size_t)x * 4u;
            if (p[0] != 0.0f || p[1] != 0.0f || p[2] != 0.0f || p[3] != 0.0f) {
                if (x < rx0) {
                    rx0 = x;
                }
                rx1 = x + 1;
            }
        }
        if (rx0 < rx1) {
            if (y < y0) {
                y0 = y;
            }
            y1 = y + 1;
            if (rx0 < x0) {
                x0 = rx0;
            }
            if (rx1 > x1) {
                x1 = rx1;
            }
        }
    }
    b[0] = x0;
    b[1] = y0;
    b[2] = x1;
    b[3] = y1;
}

static bool filter_take(const glass_src *s, glass_filter *t) {
    if (!downsample(s, t)) {
        return false;
    }
    if (t->copy_only) {
        return true;
    }
    int nz[4];
    find_nonzero_bounds(t->rgba, t->w, t->h, nz);
    if (nz[0] >= nz[2] || nz[1] >= nz[3]) {
        return true;
    }
    int hbox[4] = {clampi(nz[0] - t->r, 0, t->w), nz[1], clampi(nz[2] + t->r, 0, t->w), nz[3]};
    int vbox[4] = {hbox[0], clampi(nz[1] - t->r, 0, t->h), hbox[2], clampi(nz[3] + t->r, 0, t->h)};
    float *kw = blur_weights(t);
    float *other = malloc((size_t)t->w * (size_t)t->h * 4u * sizeof(float));
    if (kw == NULL || other == NULL) {
        free(kw);
        free(other);
        return false;
    }
    blur_h(t->rgba, other, t->w, t->h, kw, t->r, hbox);
    blur_v(other, t->rgba, t->w, t->h, kw, t->r, vbox);
    free(other);
    free(kw);
    return true;
}

bool umber_cpu_priv_glass_build_take(umber_cpu *c, const umber_frame *frame, const cpu_draw_scope *scope,
                                     const umber_cpu_target_size *ts, const cpu_surface *in_place_surf,
                                     const int32_t u[4], glass_take *t) {
    glass_src src = {0};
    bool empty = false;
    if (!plan_source(t, u, &src) || !build_source(c, frame, scope, ts, in_place_surf, t->linear, &src, &empty)) {
        return false;
    }
    if (empty) {
        free(src.rgba);
        t->empty = true;
        t->bytes = 0u;
        return true;
    }
    bool ok = filter_take(&src, &t->body) && (!t->has_rim || filter_take(&src, &t->rim));
    free(src.rgba);
    t->bytes =
        (size_t)t->body.w * (size_t)t->body.h * 16u + (t->has_rim ? (size_t)t->rim.w * (size_t)t->rim.h * 16u : 0u);
    return ok;
}
