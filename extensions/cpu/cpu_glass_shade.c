/* CPU glass shading: the analytic heightfield, studio light, transmitted grade, rim light, tiles, compositing. */
#define _POSIX_C_SOURCE 200809L
#include "cpu.h"
#include "cpu_glass.h"
#include "cpu_internal.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const float SH_PI = 3.14159265358979323846f;

typedef struct glass_hs {
    float cov, sdf, rim_k, height;
    float gn[2]; /* surface normal gradient */
    float gd[2]; /* displacement gradient */
    float smear[2];
} glass_hs;

typedef struct glass_rim {
    float h, k;
    float grad[2], disp[2], smear[2];
} glass_rim;

typedef struct rim_normal {
    float d;
    float n[2];
    bool has;
    bool smooth;
    float q[2];
    float u, p;
} rim_normal;

float umber_cpu_priv_srgb_to_linear(float c) {
    float x = cpu_clampf(c, 0.0f, 1.0f);
    if (x >= 1.0f) {
        return 1.0f;
    }
    return x <= 0.04045f ? x / 12.92f : powf((x + 0.055f) / 1.055f, 2.4f);
}

float umber_cpu_priv_linear_to_srgb(float c) {
    float x = cpu_clampf(c, 0.0f, 1.0f);
    if (x >= 1.0f) {
        return 1.0f;
    }
    return x <= 0.0031308f ? x * 12.92f : 1.055f * powf(x, 1.0f / 2.4f) - 0.055f;
}

static inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

static inline float smooth01(float x) {
    float t = cpu_clampf(x, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

static inline float smooth_range(float e0, float e1, float x) {
    float denom = e1 - e0;
    if (fabsf(denom) < 1e-7f) {
        return x < e0 ? 0.0f : 1.0f;
    }
    return smooth01((x - e0) / denom);
}

static inline float rbox_sdf_clamped(float lx, float ly, float hx, float hy, const float r_clamped[4]) {
    float r = lx < 0.0f ? (ly < 0.0f ? r_clamped[0] : r_clamped[3]) : (ly < 0.0f ? r_clamped[1] : r_clamped[2]);
    float qx = fabsf(lx) - hx + r;
    float qy = fabsf(ly) - hy + r;
    if (qx > 0.0f && qy > 0.0f) {
        return sqrtf(qx * qx + qy * qy) - r;
    }
    return fmaxf(qx, qy) - r;
}

static float legacy_taper(float lx, float ly, float hx, float hy, const float r_true[4], float gain) {
    float r = lx < 0.0f ? (ly < 0.0f ? r_true[0] : r_true[3]) : (ly < 0.0f ? r_true[1] : r_true[2]);
    float ix = fmaxf(hx - r, 0.0f);
    float iy = fmaxf(hy - r, 0.0f);
    float edge = 0.0f;
    if (ix >= iy) {
        if (ix > 0.0f && fabsf(lx) < ix) {
            edge = cpu_clampf(1.0f - fabsf(lx) / fmaxf(ix, 1.0f), 0.0f, 1.0f);
        }
    } else if (iy > 0.0f && fabsf(ly) < iy) {
        edge = cpu_clampf(1.0f - fabsf(ly) / fmaxf(iy, 1.0f), 0.0f, 1.0f);
    }
    return 1.0f - 0.45f * gain * smooth01(edge);
}

static inline float side_pos(double coord, double lo, double hi) {
    double half = 0.5 * (hi - lo);
    if (!(half > 0.0) || coord <= lo || coord >= hi) {
        return 0.0f;
    }
    double u = 1.0 - fabs(coord - 0.5 * (lo + hi)) / half;
    return cpu_clampf((float)u, 0.0f, 1.0f);
}

static float continuous_taper(float lx, float ly, float hx, float hy, const float r[4], float nx, float ny,
                              float gain) {
    float u_top = side_pos((double)lx, -(double)hx + (double)r[0], (double)hx - (double)r[1]);
    float u_bot = side_pos((double)lx, -(double)hx + (double)r[3], (double)hx - (double)r[2]);
    float u_left = side_pos((double)ly, -(double)hy + (double)r[0], (double)hy - (double)r[3]);
    float u_right = side_pos((double)ly, -(double)hy + (double)r[1], (double)hy - (double)r[2]);
    float w_top = fmaxf(-ny, 0.0f);
    float w_bot = fmaxf(ny, 0.0f);
    float w_left = fmaxf(-nx, 0.0f);
    float w_right = fmaxf(nx, 0.0f);
    float pos = (w_top * w_top) * smooth01(u_top) + (w_bot * w_bot) * smooth01(u_bot) +
                (w_left * w_left) * smooth01(u_left) + (w_right * w_right) * smooth01(u_right);
    return 1.0f - 0.45f * gain * cpu_clampf(pos, 0.0f, 1.0f);
}

static inline float rim_profile(float k, float c, float b) {
    float k3 = k * k * k;
    return b * ((1.0f - c) * (1.0f - k3) / 3.0f + c * (1.0f - k3 * k) / 4.0f);
}

static void smooth_corner(float qx, float qy, float sx, float sy, float r_true, float r_use, float band,
                          rim_normal *o) {
    float u = cpu_clampf(r_true / band, 0.0f, 1.0f);
    float p = 4.0f - 2.0f * u;
    float m = fmaxf(qx, qy);
    float rx = qx / m;
    float ry = qy / m;
    float rxp = rx > 0.0f ? powf(rx, p) : 0.0f;
    float ryp = ry > 0.0f ? powf(ry, p) : 0.0f;
    float norm_s = powf(rxp + ryp, 1.0f / p);
    o->d = m * norm_s - r_use;
    float ux = rx / norm_s;
    float uy = ry / norm_s;
    o->n[0] = sx * (ux > 0.0f ? powf(ux, p - 1.0f) : 0.0f);
    o->n[1] = sy * (uy > 0.0f ? powf(uy, p - 1.0f) : 0.0f);
    o->smooth = true;
    o->u = u;
    o->p = p;
}

static void box_normal(const glass_ctx *ctx, float lx, float ly, bool mitred, rim_normal *o) {
    int qi = lx < 0.0f ? (ly < 0.0f ? 0 : 3) : (ly < 0.0f ? 1 : 2);
    float rq_true = ctx->r_true[qi];
    float rq_opt = ctx->r_opt[qi];
    float r_use = mitred ? rq_true : rq_opt;
    float sx = lx < 0.0f ? -1.0f : 1.0f;
    float sy = ly < 0.0f ? -1.0f : 1.0f;
    float qx = fabsf(lx) - ctx->hx + r_use;
    float qy = fabsf(ly) - ctx->hy + r_use;
    o->smooth = false;
    o->q[0] = qx;
    o->q[1] = qy;
    o->u = 1.0f;
    o->p = 2.0f;
    if (qx > 0.0f && qy > 0.0f) {
        if (!mitred && rq_true < ctx->band) {
            smooth_corner(qx, qy, sx, sy, rq_true, r_use, ctx->band, o);
        } else {
            float len = sqrtf(qx * qx + qy * qy);
            o->d = len - r_use;
            o->n[0] = len > 1e-7f ? sx * (qx / len) : sx * 0.70710678f;
            o->n[1] = len > 1e-7f ? sy * (qy / len) : sy * 0.70710678f;
        }
    } else if (qx > qy) {
        o->d = qx - r_use;
        o->n[0] = sx;
        o->n[1] = 0.0f;
    } else if (qy > qx) {
        o->d = qy - r_use;
        o->n[0] = 0.0f;
        o->n[1] = sy;
    } else {
        o->d = qx - r_use;
        o->n[0] = sx * 0.70710678f;
        o->n[1] = sy * 0.70710678f;
    }
}

static void rim_normal_of(const glass_ctx *ctx, float lx, float ly, float sdf, rim_normal *o) {
    bool legacy = (ctx->p.flags & GLASS_LEGACY) != 0u;
    memset(o, 0, sizeof *o);
    o->u = 1.0f;
    o->p = 2.0f;
    float g[2] = {0.0f, 0.0f};
    if (legacy) {
        o->d = sdf;
        if (-o->d < ctx->band) {
            g[0] = rbox_sdf_clamped(lx + 0.5f, ly, ctx->hx, ctx->hy, ctx->r_true) -
                   rbox_sdf_clamped(lx - 0.5f, ly, ctx->hx, ctx->hy, ctx->r_true);
            g[1] = rbox_sdf_clamped(lx, ly + 0.5f, ctx->hx, ctx->hy, ctx->r_true) -
                   rbox_sdf_clamped(lx, ly - 0.5f, ctx->hx, ctx->hy, ctx->r_true);
        }
    } else {
        box_normal(ctx, lx, ly, (ctx->p.flags & GLASS_MITRED) != 0u, o);
        g[0] = o->n[0];
        g[1] = o->n[1];
    }
    float n = sqrtf(g[0] * g[0] + g[1] * g[1]);
    o->n[0] = o->n[1] = 0.0f;
    if (n > 1e-7f) {
        o->n[0] = g[0] / n;
        o->n[1] = g[1] / n;
        o->has = true;
    }
}

static void eval_rim(const glass_ctx *ctx, float lx, float ly, float sdf, glass_rim *o) {
    if (!ctx->has_rim) {
        return;
    }
    const glass_params *p = &ctx->p;
    bool legacy = (p->flags & GLASS_LEGACY) != 0u;
    float band = ctx->band;
    if (-sdf >= band) {
        if (legacy || (p->flags & GLASS_MITRED) != 0u) {
            o->h = ctx->rim_h_flat;
            return;
        }
        int qi = lx < 0.0f ? (ly < 0.0f ? 0 : 3) : (ly < 0.0f ? 1 : 2);
        if (ctx->r_true[qi] >= band || (fabsf(lx) <= ctx->hx - band && fabsf(ly) <= ctx->hy - band)) {
            o->h = ctx->rim_h_flat;
            return;
        }
    }
    rim_normal rn;
    rim_normal_of(ctx, lx, ly, sdf, &rn);
    float s_rim = -rn.d;
    float c = p->rim_curve;
    if (s_rim >= band) {
        o->h = ctx->rim_h_flat;
        return;
    }
    float k_cap = 1.0f;
    if (rn.smooth) {
        float k_corner = powf(2.0f, 1.0f / rn.p) * (1.0f - rn.u + rn.u * 0.7071067811865476f);
        float cwx = rn.q[0] >= 0.125f * band ? 1.0f : smooth01((8.0f * rn.q[0]) / band);
        float cwy = rn.q[1] >= 0.125f * band ? 1.0f : smooth01((8.0f * rn.q[1]) / band);
        k_cap = 1.0f + (cwx * cwy) * (k_corner - 1.0f);
    }
    float k = cpu_clampf(1.0f - s_rim / band, 0.0f, k_cap);
    o->k = k;
    float w = lerpf(k * k, k * k * k, c);
    o->h = rn.smooth ? rim_profile(k, c, band) : (s_rim >= 0.0f ? rim_profile(k, c, band) : s_rim);
    if (!rn.has || k <= 0.0f) {
        return;
    }
    o->grad[0] = -w * rn.n[0];
    o->grad[1] = -w * rn.n[1];
    float taper = 1.0f;
    if (p->edge_gain > 0.0f) {
        taper = legacy ? legacy_taper(lx, ly, ctx->hx, ctx->hy, ctx->r_true, p->edge_gain)
                       : continuous_taper(lx, ly, ctx->hx, ctx->hy, ctx->r_opt, rn.n[0], rn.n[1], p->edge_gain);
    }
    o->disp[0] = o->grad[0] * taper;
    o->disp[1] = o->grad[1] * taper;
    float scatter_k = lerpf(k, k * k, 0.5f * c) * taper;
    o->smear[0] = -rn.n[0] * p->rim_scatter * scatter_k;
    o->smear[1] = -rn.n[1] * p->rim_scatter * scatter_k;
}

static void eval_dome(const glass_ctx *ctx, float lx, float ly, float *h, float g[2]) {
    *h = 0.0f;
    g[0] = g[1] = 0.0f;
    if (!ctx->has_dome) {
        return;
    }
    double dx = (double)lx;
    double dy = (double)ly;
    if (ctx->hx >= ctx->hy) {
        double half = (double)ctx->hx - (double)ctx->hy;
        dx -= dx < -half ? -half : (dx > half ? half : dx);
    } else {
        double half = (double)ctx->hy - (double)ctx->hx;
        dy -= dy < -half ? -half : (dy > half ? half : dy);
    }
    double r0 = (double)ctx->rho0;
    double nx = dx / r0;
    double ny = dy / r0;
    double u = nx * nx + ny * ny;
    double m = u < 1.0 ? 1.0 - u : 0.0;
    if (m <= 0.0) {
        return;
    }
    double bulge = (double)ctx->p.bulge;
    float hf = (float)(bulge * r0 * m * m);
    float gx = (float)(-2.0 * bulge * m * 2.0 * nx);
    float gy = (float)(-2.0 * bulge * m * 2.0 * ny);
    *h = isfinite(hf) ? hf : 0.0f;
    g[0] = isfinite(gx) ? gx : 0.0f;
    g[1] = isfinite(gy) ? gy : 0.0f;
}

static void rotate_vector(const cpu_turn *turn, float v[2]) {
    float x = v[0];
    v[0] = turn->cosine * x - turn->sine * v[1];
    v[1] = turn->sine * x + turn->cosine * v[1];
}

static inline void eval_height(const glass_ctx *ctx, float px, float py, glass_hs *hs) {
    memset(hs, 0, sizeof *hs);
    if (ctx->p.flags & GLASS_TURNED) {
        cpu_unturn(&ctx->p.turn, &px, &py);
    }
    float lx = px - ctx->cx;
    float ly = py - ctx->cy;
    hs->sdf = rbox_sdf_clamped(lx, ly, ctx->hx, ctx->hy, ctx->r_true);
    hs->cov = cpu_clampf(0.5f - hs->sdf, 0.0f, 1.0f);
    if (hs->cov <= 0.0f) {
        return;
    }
    glass_rim rim = {0};
    eval_rim(ctx, lx, ly, hs->sdf, &rim);
    float h_dome = 0.0f;
    float g_dome[2] = {0.0f, 0.0f};
    if (ctx->has_dome) {
        eval_dome(ctx, lx, ly, &h_dome, g_dome);
    }
    hs->rim_k = rim.k;
    hs->height = rim.h + h_dome;
    hs->gn[0] = rim.grad[0] + g_dome[0];
    hs->gn[1] = rim.grad[1] + g_dome[1];
    hs->gd[0] = rim.disp[0] + g_dome[0];
    hs->gd[1] = rim.disp[1] + g_dome[1];
    hs->smear[0] = rim.smear[0];
    hs->smear[1] = rim.smear[1];
    if (ctx->p.flags & GLASS_TURNED) {
        rotate_vector(&ctx->p.turn, hs->gd);
        rotate_vector(&ctx->p.turn, hs->smear);
        if (!(ctx->p.flags & GLASS_ANCHOR_ELEMENT)) {
            rotate_vector(&ctx->p.turn, hs->gn);
        }
    }
}

static void norm3(const float v[3], float out[3]) {
    float len = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (len > 1e-7f) {
        out[0] = v[0] / len;
        out[1] = v[1] / len;
        out[2] = v[2] / len;
    } else {
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 1.0f;
    }
}

static void duff_onb(const float n[3], float right[3], float up[3]) {
    float s = n[2] >= 0.0f ? 1.0f : -1.0f;
    float a = -1.0f / (s + n[2]);
    float b = n[0] * n[1] * a;
    right[0] = 1.0f + s * n[0] * n[0] * a;
    right[1] = s * b;
    right[2] = -s * n[0];
    up[0] = b;
    up[1] = s + n[1] * n[1] * a;
    up[2] = -n[1];
}

static void softbox_basis(const glass_softbox *box, const float ldir[3], float lr[3], float lu[3]) {
    if (!box->has_right) {
        duff_onb(ldir, lr, lu);
        return;
    }
    double rhx = (double)box->right[0];
    double rhy = (double)box->right[1];
    double rhz = (double)box->right[2];
    double len = hypot(hypot(rhx, rhy), rhz);
    double ux = rhx / len;
    double uy = rhy / len;
    double uz = rhz / len;
    double proj = ux * (double)ldir[0] + uy * (double)ldir[1] + uz * (double)ldir[2];
    double ox = ux - proj * (double)ldir[0];
    double oy = uy - proj * (double)ldir[1];
    double oz = uz - proj * (double)ldir[2];
    double olen = hypot(hypot(ox, oy), oz);
    if (!(olen > 1e-6) || !isfinite(olen)) {
        duff_onb(ldir, lr, lu);
        return;
    }
    lr[0] = (float)(ox / olen);
    lr[1] = (float)(oy / olen);
    lr[2] = (float)(oz / olen);
    lu[0] = ldir[1] * lr[2] - ldir[2] * lr[1];
    lu[1] = ldir[2] * lr[0] - ldir[0] * lr[2];
    lu[2] = ldir[0] * lr[1] - ldir[1] * lr[0];
}

static float softbox_vis(const float R[3], const glass_softbox *box, float ax, float ay, float rough) {
    float shifted[3] = {box->dir[0] - 0.25f * ax, box->dir[1] - 0.25f * ay, box->dir[2]};
    float ldir[3], lr[3], lu[3];
    norm3(shifted, ldir);
    softbox_basis(box, ldir, lr, lu);
    float rd = R[0] * ldir[0] + R[1] * ldir[1] + R[2] * ldir[2];
    float rr = R[0] * lr[0] + R[1] * lr[1] + R[2] * lr[2];
    float ru = R[0] * lu[0] + R[1] * lu[1] + R[2] * lu[2];
    float d_x = fmaxf(box->cx * rr - box->sx * rd, -box->cx * rr - box->sx * rd);
    float d_y = fmaxf(box->cy * ru - box->sy * rd, -box->cy * ru - box->sy * rd);
    float rough2 = rough * rough;
    float soft = 0.02f + 0.55f * rough2;
    return smooth_range(soft, -soft, d_x) * smooth_range(soft, -soft, d_y) / (1.0f + 2.5f * rough2);
}

static void eval_studio(const glass_ctx *ctx, const float g[2], float px, float py, float out[3]) {
    const glass_params *p = &ctx->p;
    float g2 = g[0] * g[0] + g[1] * g[1];
    float inv = 1.0f / (1.0f + g2);
    float R[3] = {-2.0f * g[0] * inv, -2.0f * g[1] * inv, (1.0f - g2) * inv};
    float ax, ay;
    if (p->flags & GLASS_ANCHOR_ELEMENT) {
        if (p->flags & GLASS_TURNED) {
            cpu_unturn(&p->turn, &px, &py);
        }
        ax = cpu_clampf(2.0f * (px - ctx->cx) / fmaxf(p->box[2], 1.0f), -1.0f, 1.0f);
        ay = cpu_clampf(2.0f * (py - ctx->cy) / fmaxf(p->box[3], 1.0f), -1.0f, 1.0f);
    } else {
        ax = cpu_clampf(2.0f * px / fmaxf(ctx->viewport[0], 1.0f) - 1.0f, -1.0f, 1.0f);
        ay = cpu_clampf(2.0f * py / fmaxf(ctx->viewport[1], 1.0f) - 1.0f, -1.0f, 1.0f);
    }
    const glass_studio *s = &ctx->studio;
    for (int c = 0; c < 3; c++) {
        out[c] = R[2] >= 0.0f ? lerpf(s->horizon[c], s->zenith[c], R[2]) : lerpf(s->horizon[c], s->nadir[c], -R[2]);
    }
    for (uint32_t i = 0; i < s->count; i++) {
        float vis = softbox_vis(R, &s->boxes[i], ax, ay, p->roughness);
        for (int c = 0; c < 3; c++) {
            out[c] += vis * s->boxes[i].radiance[c];
        }
    }
    for (int c = 0; c < 3; c++) {
        out[c] *= p->studio_gain;
    }
}

static inline void sample_filter(const glass_filter *t, float qx, float qy, float out[4]) {
    if (t->rgba == NULL) {
        out[0] = out[1] = out[2] = out[3] = 0.0f;
        return;
    }
    float inv_f = 1.0f / (float)t->f;
    float fx = cpu_clampf((qx - (float)t->region[0]) * inv_f - 0.5f, 0.0f, (float)(t->w - 1));
    float fy = cpu_clampf((qy - (float)t->region[1]) * inv_f - 0.5f, 0.0f, (float)(t->h - 1));
    int x0 = (int)fx;
    int y0 = (int)fy;
    int x1 = x0 + 1 < t->w ? x0 + 1 : t->w - 1;
    int y1 = y0 + 1 < t->h ? y0 + 1 : t->h - 1;
    float ax = fx - (float)x0;
    float ay = fy - (float)y0;
    const float *p00 = t->rgba + ((size_t)y0 * (size_t)t->w + (size_t)x0) * 4u;
    const float *p10 = t->rgba + ((size_t)y0 * (size_t)t->w + (size_t)x1) * 4u;
    const float *p01 = t->rgba + ((size_t)y1 * (size_t)t->w + (size_t)x0) * 4u;
    const float *p11 = t->rgba + ((size_t)y1 * (size_t)t->w + (size_t)x1) * 4u;
    for (int c = 0; c < 4; c++) {
        out[c] = lerpf(lerpf(p00[c], p10[c], ax), lerpf(p01[c], p11[c], ax), ay);
    }
}

static inline void sample_smear(const glass_filter *t, const float q[2], const float smear[2], float out[4]) {
    sample_filter(t, q[0], q[1], out);
    if (smear[0] * smear[0] + smear[1] * smear[1] <= 0.0f) {
        return;
    }
    for (int s = 1; s < 8; s++) {
        float tt = (float)s * (1.0f / 7.0f);
        float tap[4];
        sample_filter(t, q[0] + smear[0] * tt, q[1] + smear[1] * tt, tap);
        for (int c = 0; c < 4; c++) {
            out[c] += tap[c];
        }
    }
    for (int c = 0; c < 4; c++) {
        out[c] *= 0.125f;
    }
}

static inline float fract_fast(float v) {
    if (v >= 0.0f && v < 8388608.0f) {
        return v - (float)(int)v;
    }
    return v - floorf(v);
}

static inline float dither_noise(int ix, int iy) {
    float dot = (float)ix * 0.06711056f + (float)iy * 0.00583715f;
    return fract_fast(52.9829189f * fract_fast(dot));
}

static inline void apply_vivid(float rgb[3], float vivid, bool clamp_hi) {
    float grey = 0.213f * rgb[0] + 0.715f * rgb[1] + 0.072f * rgb[2];
    float sat = 1.0f + vivid;
    for (int c = 0; c < 3; c++) {
        float v = grey + (rgb[c] - grey) * sat;
        rgb[c] = clamp_hi ? cpu_clampf(v, 0.0f, 1.0f) : fmaxf(v, 0.0f);
    }
}

static inline void legacy_pixel(const glass_ctx *ctx, const glass_hs *hs, int ix, int iy, float px, float py,
                                float out[4]) {
    const glass_params *p = &ctx->p;
    float q[2] = {px + p->refraction * hs->gd[0], py + p->refraction * hs->gd[1]};
    float s[4];
    sample_smear(&ctx->take->body, q, hs->smear, s);
    apply_vivid(s, p->vivid, true);
    float noise = (dither_noise(ix, iy) - 0.5f) * p->dither * (1.0f / 255.0f);
    for (int k = 0; k < 3; k++) {
        out[k] = cpu_clampf(lerpf(s[k], p->tint[k], p->tint[3]) + noise, 0.0f, 1.0f);
    }
    out[3] = 1.0f;
}

static inline void transmitted_sample(const glass_ctx *ctx, const glass_hs *hs, float px, float py, float s[4]) {
    const glass_params *p = &ctx->p;
    const glass_take *t = ctx->take;
    float q[2] = {px + p->refraction * hs->gd[0], py + p->refraction * hs->gd[1]};
    float soft_w = 0.0f;
    if (t->has_rim && hs->rim_k > 0.0f) {
        soft_w = smooth01(2.0f * hs->rim_k) * cpu_clampf(p->rim_softness * 2.0f, 0.0f, 1.0f);
    }
    if (soft_w >= 1.0f) {
        sample_smear(&t->rim, q, hs->smear, s);
        return;
    }
    sample_smear(&t->body, q, hs->smear, s);
    if (soft_w > 0.0f) {
        float r[4];
        sample_smear(&t->rim, q, hs->smear, r);
        for (int k = 0; k < 4; k++) {
            s[k] = lerpf(s[k], r[k], soft_w);
        }
    }
}

static inline void transmitted(const glass_ctx *ctx, const glass_hs *hs, const float atten[3], float px, float py,
                               float rgb[3], float *alpha) {
    const glass_params *p = &ctx->p;
    float s[4];
    transmitted_sample(ctx, hs, px, py, s);
    float tra = cpu_clampf(s[3], 0.0f, 1.0f);
    float ta = p->tint[3];
    rgb[0] = rgb[1] = rgb[2] = 0.0f;
    if (p->flags & GLASS_EXACT) {
        float enc[3] = {0.0f, 0.0f, 0.0f};
        if (tra > 1e-6f) {
            float inv_a = 1.0f / tra;
            float st[3] = {cpu_clampf(s[0] * inv_a, 0.0f, 1.0f), cpu_clampf(s[1] * inv_a, 0.0f, 1.0f),
                           cpu_clampf(s[2] * inv_a, 0.0f, 1.0f)};
            apply_vivid(st, p->vivid, true);
            for (int k = 0; k < 3; k++) {
                enc[k] = st[k] * tra;
            }
        }
        for (int k = 0; k < 3; k++) {
            enc[k] = p->tint[k] * ta + enc[k] * (1.0f - ta);
        }
        tra = cpu_clampf(ta + tra * (1.0f - ta), 0.0f, 1.0f);
        if (tra > 1e-6f) {
            float inv_a = 1.0f / tra;
            for (int k = 0; k < 3; k++) {
                rgb[k] = umber_cpu_priv_glass_lut(ctx->g->s2l, enc[k] * inv_a) * atten[k] * tra;
            }
        }
        *alpha = tra;
        return;
    }
    float lin[3] = {0.0f, 0.0f, 0.0f};
    if (tra > 1e-6f) {
        float inv_a = 1.0f / tra;
        float st[3] = {s[0] * inv_a, s[1] * inv_a, s[2] * inv_a};
        apply_vivid(st, p->vivid, false);
        for (int k = 0; k < 3; k++) {
            lin[k] = st[k] * atten[k] * tra;
        }
    }
    for (int k = 0; k < 3; k++) {
        rgb[k] = ctx->tint_lin[k] * ta + lin[k] * (1.0f - ta);
    }
    *alpha = cpu_clampf(ta + tra * (1.0f - ta), 0.0f, 1.0f);
}

static inline void plain_pixel(const glass_ctx *ctx, const glass_hs *hs, int ix, int iy, float px, float py,
                               float out[4]) {
    const glass_params *p = &ctx->p;
    float s[4];
    transmitted_sample(ctx, hs, px, py, s);
    float under = cpu_clampf(s[3], 0.0f, 1.0f);
    float ta = p->tint[3];
    float a = cpu_clampf(ta + under * (1.0f - ta), 0.0f, 1.0f);
    if (under > 1e-6f && p->vivid != 0.0f) {
        float st[3];
        for (int k = 0; k < 3; k++) {
            st[k] = cpu_clampf(s[k] / under, 0.0f, 1.0f);
        }
        apply_vivid(st, p->vivid, true);
        for (int k = 0; k < 3; k++) {
            s[k] = st[k] * under;
        }
    }
    float noise = (dither_noise(ix, iy) - 0.5f) * p->dither * (1.0f / 255.0f) * a;
    for (int k = 0; k < 3; k++) {
        out[k] = cpu_clampf(p->tint[k] * ta + s[k] * (1.0f - ta) + noise, 0.0f, a);
    }
    out[3] = a;
}

static void surface_pixel(const glass_ctx *ctx, const glass_hs *hs, int ix, int iy, float px, float py, float out[4]) {
    if (ctx->plain) {
        plain_pixel(ctx, hs, ix, iy, px, py, out);
        return;
    }
    const glass_params *p = &ctx->p;
    float atten[3] = {1.0f, 1.0f, 1.0f};
    if (ctx->has_absorption) {
        float thick = p->elevation + fmaxf(hs->height, 0.0f);
        for (int k = 0; k < 3; k++) {
            if (p->absorption[k] > 0.0f) {
                atten[k] = expf(-p->absorption[k] * thick);
            }
        }
    }
    float f_a = (1.0f - p->transmission) * p->base[3];
    float trgb[3], tra = 0.0f;
    transmitted(ctx, hs, atten, px, py, trgb, &tra);
    float body[3];
    for (int k = 0; k < 3; k++) {
        body[k] = ctx->base_lin[k] * ctx->diff_env[k] * f_a + (1.0f - f_a) * trgb[k];
    }
    float body_a = cpu_clampf(f_a + (1.0f - f_a) * tra, 0.0f, 1.0f);
    float f_d = 0.0f;
    float lstudio[3] = {0.0f, 0.0f, 0.0f};
    float schlick = 0.0f;
    if (ctx->has_studio) {
        float g2 = hs->gn[0] * hs->gn[0] + hs->gn[1] * hs->gn[1];
        float one_m = 1.0f - 1.0f / sqrtf(1.0f + g2);
        schlick = one_m * one_m * one_m * one_m * one_m;
        f_d = ctx->f0 + (1.0f - ctx->f0) * schlick;
        eval_studio(ctx, hs->gn, px, py, lstudio);
    }
    float lin[3];
    for (int k = 0; k < 3; k++) {
        float f_m = ctx->base_lin[k] + (1.0f - ctx->base_lin[k]) * schlick;
        float f_eff = lerpf(f_d, f_m, p->metallic);
        lin[k] = body[k] * (1.0f - p->metallic) * (1.0f - f_d) + f_eff * lstudio[k] + ctx->em_lin[k];
    }
    float spec_a = ctx->has_studio ? cpu_clampf(f_d, 0.0f, 1.0f) : 0.0f;
    float em_a = cpu_clampf(p->emission[3], 0.0f, 1.0f);
    float sa = cpu_clampf(body_a + (1.0f - body_a) * fmaxf(fmaxf(spec_a, p->metallic), em_a), 0.0f, 1.0f);
    float noise = (dither_noise(ix, iy) - 0.5f) * p->dither * (1.0f / 255.0f);
    if (sa > 1e-6f) {
        float inv_a = 1.0f / sa;
        for (int k = 0; k < 3; k++) {
            float enc = umber_cpu_priv_glass_lut(ctx->g->l2s, lin[k] * inv_a) * sa;
            out[k] = cpu_clampf(enc + noise * sa, 0.0f, sa);
        }
    } else {
        out[0] = out[1] = out[2] = 0.0f;
    }
    out[3] = sa;
}

static void rim_light(const glass_ctx *ctx, const glass_hs *hs, float px, float py, float out[4]) {
    const glass_params *p = &ctx->p;
    float cov = cpu_band_cover(-hs->sdf, fminf(p->box[2], p->box[3]), p->rim_width);
    if (cov <= 0.0f) {
        return;
    }
    if ((p->flags & GLASS_TURNED) && (p->flags & GLASS_ANCHOR_ELEMENT)) {
        cpu_unturn(&p->turn, &px, &py);
    }
    float t = cpu_clampf((px - ctx->rim_cx) * ctx->rim_dx + (py - ctx->rim_cy) * ctx->rim_dy + 0.5f, 0.0f, 1.0f);
    float lo = cpu_clampf(t * (1.0f / 0.38f), 0.0f, 1.0f);
    float hi = cpu_clampf((t - 0.62f) * (1.0f / 0.38f), 0.0f, 1.0f);
    float col[4];
    for (int k = 0; k < 4; k++) {
        col[k] = lerpf(lerpf(p->rim_c0[k], p->rim_c1[k], lo), lerpf(p->rim_c1[k], p->rim_c0[k], p->rim_tail), hi);
    }
    float a = col[3] * cov;
    out[0] = col[0] * a;
    out[1] = col[1] * a;
    out[2] = col[2] * a;
    out[3] = a;
}

static void prepare_studio(glass_ctx *ctx, const umber_studio *in) {
    umber_studio def = umber_default_studio();
    const umber_studio *s = in != NULL ? in : &def;
    glass_studio *o = &ctx->studio;
    memset(o, 0, sizeof *o);
    o->count = s->light_count < UMBER_MAX_STUDIO_LIGHTS ? s->light_count : UMBER_MAX_STUDIO_LIGHTS;
    for (uint32_t i = 0; i < o->count; i++) {
        const umber_material_light *l = &s->lights[i];
        glass_softbox *b = &o->boxes[i];
        double rl = 0.0;
        for (int k = 0; k < 3; k++) {
            b->dir[k] = isfinite(l->dir[k]) ? l->dir[k] : 0.0f;
            b->right[k] = isfinite(l->right[k]) ? l->right[k] : 0.0f;
            b->radiance[k] = isfinite(l->radiance[k]) && l->radiance[k] > 0.0f ? l->radiance[k] : 0.0f;
            rl += (double)b->right[k] * (double)b->right[k];
        }
        b->has_right = rl > 0.0 && isfinite(rl);
        b->hax = isfinite(l->half_angle_x) && l->half_angle_x > 0.0f ? l->half_angle_x : 0.0f;
        b->hay = isfinite(l->half_angle_y) && l->half_angle_y > 0.0f ? l->half_angle_y : 0.0f;
        float hx = cpu_clampf(b->hax, 0.01f, 0.49f * SH_PI);
        float hy = cpu_clampf(b->hay, 0.01f, 0.49f * SH_PI);
        b->cx = cosf(hx);
        b->sx = sinf(hx);
        b->cy = cosf(hy);
        b->sy = sinf(hy);
    }
    for (int k = 0; k < 3; k++) {
        o->zenith[k] = isfinite(s->ambient_zenith[k]) && s->ambient_zenith[k] > 0.0f ? s->ambient_zenith[k] : 0.0f;
        o->horizon[k] = isfinite(s->ambient_horizon[k]) && s->ambient_horizon[k] > 0.0f ? s->ambient_horizon[k] : 0.0f;
        o->nadir[k] = isfinite(s->ambient_nadir[k]) && s->ambient_nadir[k] > 0.0f ? s->ambient_nadir[k] : 0.0f;
    }
}

static void prepare_env(glass_ctx *ctx) {
    const glass_params *p = &ctx->p;
    for (int c = 0; c < 3; c++) {
        ctx->diff_env[c] = 1.0f;
    }
    if (p->studio_gain <= 0.0f) {
        return;
    }
    const glass_studio *s = &ctx->studio;
    for (int c = 0; c < 3; c++) {
        ctx->diff_env[c] = 0.5f * (s->zenith[c] + s->horizon[c]);
    }
    for (uint32_t i = 0; i < s->count; i++) {
        float ldir[3];
        norm3(s->boxes[i].dir, ldir);
        float solid = cpu_clampf((4.0f * s->boxes[i].hax * s->boxes[i].hay) / SH_PI, 0.0f, 1.0f);
        for (int c = 0; c < 3; c++) {
            ctx->diff_env[c] += s->boxes[i].radiance[c] * fmaxf(ldir[2], 0.0f) * solid;
        }
    }
    for (int c = 0; c < 3; c++) {
        ctx->diff_env[c] *= p->studio_gain;
    }
}

void umber_cpu_priv_glass_prepare(glass_ctx *ctx, const cpu_glass_state *g, const glass_params *p,
                                  const umber_studio *studio, const glass_take *take, int viewport_w, int viewport_h,
                                  bool in_place) {
    memset(ctx, 0, sizeof *ctx);
    ctx->g = g;
    ctx->p = *p;
    ctx->take = take;
    ctx->viewport[0] = (float)viewport_w;
    ctx->viewport[1] = (float)viewport_h;
    ctx->hx = 0.5f * p->box[2];
    ctx->hy = 0.5f * p->box[3];
    ctx->cx = p->box[0] + ctx->hx;
    ctx->cy = p->box[1] + ctx->hy;
    ctx->rho0 = fminf(ctx->hx, ctx->hy);
    bool legacy = (p->flags & GLASS_LEGACY) != 0u;
    ctx->band = legacy ? p->rim_band : fminf(p->rim_band, ctx->rho0);
    ctx->has_rim = ctx->band > 1e-18f;
    ctx->rim_h_flat = ctx->band * ((1.0f - p->rim_curve) / 3.0f + p->rim_curve / 4.0f);
    for (int k = 0; k < 4; k++) {
        ctx->r_true[k] = cpu_clampf(p->radii[k], 0.0f, ctx->rho0);
        ctx->r_opt[k] = fminf(fmaxf(ctx->r_true[k], ctx->band), ctx->rho0);
    }
    ctx->has_dome = p->bulge != 0.0f && ctx->rho0 > 0.0f;
    ctx->has_absorption = p->absorption[0] > 0.0f || p->absorption[1] > 0.0f || p->absorption[2] > 0.0f;
    ctx->has_studio = p->studio_gain > 0.0f;
    ctx->plain = (p->flags & GLASS_EXACT) != 0u && p->transmission >= 1.0f && p->metallic <= 0.0f &&
                 p->emission[3] <= 0.0f && !ctx->has_absorption && !ctx->has_studio;
    if (!ctx->plain) {
        prepare_studio(ctx, studio);
        prepare_env(ctx);
        for (int k = 0; k < 3; k++) {
            ctx->base_lin[k] = umber_cpu_priv_srgb_to_linear(p->base[k]);
            ctx->em_lin[k] = umber_cpu_priv_srgb_to_linear(p->emission[k]) * p->emission[3];
            ctx->tint_lin[k] = umber_cpu_priv_srgb_to_linear(p->tint[k]);
        }
    }
    ctx->passthrough =
        in_place && ctx->plain && !ctx->has_dome && take->body.copy_only && p->vivid == 0.0f && p->tint[3] <= 0.0f;
    float ior = fmaxf(p->ior, 1.0f);
    float r = (ior - 1.0f) / (ior + 1.0f);
    ctx->f0 = r * r;
    ctx->has_rim_light = !legacy && p->rim_width > 0.0f && (p->rim_c0[3] > 0.0f || p->rim_c1[3] > 0.0f);
    float ux = cosf(p->rim_angle * SH_PI / 180.0f);
    float uy = sinf(p->rim_angle * SH_PI / 180.0f);
    bool screen = (p->flags & GLASS_ANCHOR_ELEMENT) == 0u;
    float ref_w = screen ? fmaxf(ctx->viewport[0], 1.0f) : p->box[2];
    float ref_h = screen ? fmaxf(ctx->viewport[1], 1.0f) : p->box[3];
    ctx->rim_cx = screen ? 0.5f * ref_w : ctx->cx;
    ctx->rim_cy = screen ? 0.5f * ref_h : ctx->cy;
    float len = fabsf(ref_w * ux) + fabsf(ref_h * uy);
    ctx->rim_dx = len > 0.0f ? ux / len : 0.0f;
    ctx->rim_dy = len > 0.0f ? uy / len : 0.0f;
}

static inline uint8_t to_u8(float x) {
    float v = cpu_clampf(x, 0.0f, 1.0f) * 255.0f + 0.5f;
    return v >= 255.0f ? 255u : (uint8_t)v;
}

static inline uint16_t to_u16(float x) {
    return (uint16_t)(cpu_clampf(x, 0.0f, 1.0f) * 65535.0f + 0.5f);
}

static inline uint32_t pack_px(const float s[4], umber_cpu_format fmt) {
    uint8_t a = to_u8(s[3]);
    if (fmt == UMBER_CPU_FORMAT_RGBA8) {
        if (a == 0u) {
            return 0u;
        }
        float inv = 1.0f / s[3];
        uint8_t b[4] = {to_u8(s[0] * inv), to_u8(s[1] * inv), to_u8(s[2] * inv), a};
        uint32_t px = 0u;
        memcpy(&px, b, 4u);
        return px;
    }
    uint32_t oa = fmt == UMBER_CPU_FORMAT_XRGB8888 ? 255u : a;
    return (oa << 24) | ((uint32_t)to_u8(s[0]) << 16) | ((uint32_t)to_u8(s[1]) << 8) | (uint32_t)to_u8(s[2]);
}

static inline void unpack_px(const uint8_t *dst, umber_cpu_format fmt, float d[4]) {
    if (fmt == UMBER_CPU_FORMAT_RGBA8) {
        float a = (float)dst[3] * (1.0f / 255.0f);
        for (int k = 0; k < 3; k++) {
            d[k] = (float)dst[k] * (1.0f / 255.0f) * a;
        }
        d[3] = a;
        return;
    }
    uint32_t px = 0u;
    memcpy(&px, dst, 4u);
    d[0] = (float)((px >> 16) & 0xFFu) * (1.0f / 255.0f);
    d[1] = (float)((px >> 8) & 0xFFu) * (1.0f / 255.0f);
    d[2] = (float)(px & 0xFFu) * (1.0f / 255.0f);
    d[3] = fmt == UMBER_CPU_FORMAT_XRGB8888 ? 1.0f : (float)(px >> 24) * (1.0f / 255.0f);
}

static bool tile_is_interior(const glass_ctx *ctx, const glass_layer *l, int lx0, int ly0, int lx1, int ly1) {
    if (ctx->has_dome || ctx->has_studio || (ctx->p.flags & GLASS_TURNED)) {
        return false;
    }
    float pad = fmaxf(ctx->band, ctx->has_rim_light ? ctx->p.rim_width + 0.5f : 0.5f);
    float px0 = (float)(l->x0 + lx0) + 0.5f - ctx->cx;
    float px1 = (float)(l->x0 + lx1 - 1) + 0.5f - ctx->cx;
    float py0 = (float)(l->y0 + ly0) + 0.5f - ctx->cy;
    float py1 = (float)(l->y0 + ly1 - 1) + 0.5f - ctx->cy;
    float least = fminf(fminf(ctx->r_true[0], ctx->r_true[1]), fminf(ctx->r_true[2], ctx->r_true[3]));
    if (least >= ctx->band) {
        /* The inset outline is convex, so a tile lies inside it when its four corner pixels do. */
        return rbox_sdf_clamped(px0, py0, ctx->hx, ctx->hy, ctx->r_true) <= -pad &&
               rbox_sdf_clamped(px1, py0, ctx->hx, ctx->hy, ctx->r_true) <= -pad &&
               rbox_sdf_clamped(px0, py1, ctx->hx, ctx->hy, ctx->r_true) <= -pad &&
               rbox_sdf_clamped(px1, py1, ctx->hx, ctx->hy, ctx->r_true) <= -pad;
    }
    for (int k = 0; k < 4; k++) {
        pad = fmaxf(pad, ctx->r_true[k]);
    }
    return px0 >= pad - ctx->hx && px1 <= ctx->hx - pad && py0 >= pad - ctx->hy && py1 <= ctx->hy - pad;
}

static void clear_tile(glass_layer *l, int lx0, int ly0, int lx1, int ly1) {
    for (int y = ly0; y < ly1; y++) {
        size_t i = (size_t)y * (size_t)l->w + (size_t)lx0;
        memset(l->kind + i, 0, (size_t)(lx1 - lx0));
    }
}

static void eval_tile_interior(const glass_ctx *ctx, glass_layer *l, int lx0, int ly0, int lx1, int ly1) {
    const glass_params *p = &ctx->p;
    const glass_filter *t = &ctx->take->body;
    bool legacy = (p->flags & GLASS_LEGACY) != 0u;
    float inv_f = 1.0f / (float)t->f;
    float max_fx = (float)(t->w - 1);
    float max_fy = (float)(t->h - 1);
    glass_hs hs = {.cov = 1.0f, .sdf = -1.0f, .height = ctx->rim_h_flat};
    for (int y = ly0; y < ly1; y++) {
        int iy = l->y0 + y;
        float py = (float)iy + 0.5f;
        float fy = cpu_clampf((py - (float)t->region[1]) * inv_f - 0.5f, 0.0f, max_fy);
        int y0 = (int)fy;
        int y1 = y0 + 1 < t->h ? y0 + 1 : t->h - 1;
        float ay = fy - (float)y0;
        const float *r0 = t->rgba != NULL ? t->rgba + (size_t)y0 * (size_t)t->w * 4u : NULL;
        const float *r1 = t->rgba != NULL ? t->rgba + (size_t)y1 * (size_t)t->w * 4u : NULL;
        size_t i = (size_t)y * (size_t)l->w + (size_t)lx0;
        for (int x = lx0; x < lx1; x++, i++) {
            int ix = l->x0 + x;
            float px = (float)ix + 0.5f;
            float s[4];
            if (legacy) {
                if (t->rgba == NULL) {
                    s[0] = s[1] = s[2] = 0.0f;
                } else {
                    float fx = cpu_clampf((px - (float)t->region[0]) * inv_f - 0.5f, 0.0f, max_fx);
                    int x0 = (int)fx;
                    int x1 = x0 + 1 < t->w ? x0 + 1 : t->w - 1;
                    float ax = fx - (float)x0;
                    const float *p00 = r0 + (size_t)x0 * 4u;
                    const float *p10 = r0 + (size_t)x1 * 4u;
                    const float *p01 = r1 + (size_t)x0 * 4u;
                    const float *p11 = r1 + (size_t)x1 * 4u;
                    for (int c = 0; c < 3; c++) {
                        s[c] = lerpf(lerpf(p00[c], p10[c], ax), lerpf(p01[c], p11[c], ax), ay);
                    }
                }
                apply_vivid(s, p->vivid, true);
                float noise = (dither_noise(ix, iy) - 0.5f) * p->dither * (1.0f / 255.0f);
                for (int k = 0; k < 3; k++) {
                    s[k] = cpu_clampf(lerpf(s[k], p->tint[k], p->tint[3]) + noise, 0.0f, 1.0f);
                }
                s[3] = 1.0f;
            } else {
                surface_pixel(ctx, &hs, ix, iy, px, py, s);
            }
            l->s[i * 4u + 0u] = to_u16(s[0]);
            l->s[i * 4u + 1u] = to_u16(s[1]);
            l->s[i * 4u + 2u] = to_u16(s[2]);
            l->s[i * 4u + 3u] = to_u16(s[3]);
            if (l->rim != NULL) {
                l->rim[i * 4u + 0u] = l->rim[i * 4u + 1u] = l->rim[i * 4u + 2u] = l->rim[i * 4u + 3u] = 0u;
            }
            l->cov[i] = 65535u;
            l->kind[i] = 1u;
            l->solid[i] = pack_px(s, l->format);
        }
    }
}

static void eval_tile(const glass_ctx *ctx, glass_layer *l, int tx, int ty) {
    int lx0 = tx * GLASS_TILE;
    int ly0 = ty * GLASS_TILE;
    int lx1 = lx0 + GLASS_TILE < l->w ? lx0 + GLASS_TILE : l->w;
    int ly1 = ly0 + GLASS_TILE < l->h ? ly0 + GLASS_TILE : l->h;
    if (tile_is_interior(ctx, l, lx0, ly0, lx1, ly1)) {
        if (ctx->passthrough) {
            clear_tile(l, lx0, ly0, lx1, ly1);
            return;
        }
        eval_tile_interior(ctx, l, lx0, ly0, lx1, ly1);
        return;
    }
    bool legacy = (ctx->p.flags & GLASS_LEGACY) != 0u;
    for (int y = ly0; y < ly1; y++) {
        int iy = l->y0 + y;
        float py = (float)iy + 0.5f;
        for (int x = lx0; x < lx1; x++) {
            size_t i = (size_t)y * (size_t)l->w + (size_t)x;
            int ix = l->x0 + x;
            float px = (float)ix + 0.5f;
            glass_hs hs;
            eval_height(ctx, px, py, &hs);
            if (ctx->passthrough && hs.cov > 0.0f && hs.rim_k <= 0.0f && !ctx->has_rim_light) {
                l->kind[i] = 0u;
                continue;
            }
            float s[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            float rim[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            if (hs.cov > 0.0f) {
                if (legacy) {
                    legacy_pixel(ctx, &hs, ix, iy, px, py, s);
                } else {
                    surface_pixel(ctx, &hs, ix, iy, px, py, s);
                }
                if (ctx->has_rim_light) {
                    rim_light(ctx, &hs, px, py, rim);
                }
            }
            for (int k = 0; k < 4; k++) {
                l->s[i * 4u + (size_t)k] = to_u16(s[k]);
                if (l->rim != NULL) {
                    l->rim[i * 4u + (size_t)k] = to_u16(rim[k]);
                }
            }
            l->cov[i] = to_u16(hs.cov);
            l->kind[i] = hs.cov <= 0.0f && rim[3] <= 0.0f ? 0u : (hs.cov >= 1.0f && rim[3] <= 0.0f ? 1u : 2u);
            l->solid[i] = l->kind[i] == 1u ? pack_px(s, l->format) : 0u;
        }
    }
}

static inline void blend_px(const glass_layer *l, size_t i, uint8_t *dst, umber_cpu_format fmt, float opacity) {
    float c = (float)l->cov[i] * (1.0f / 65535.0f) * opacity;
    float r[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    if (l->rim != NULL) {
        for (int k = 0; k < 4; k++) {
            r[k] = (float)l->rim[i * 4u + (size_t)k] * (1.0f / 65535.0f) * opacity;
        }
    }
    float d[4];
    unpack_px(dst, fmt, d);
    float out[4];
    for (int k = 0; k < 4; k++) {
        float s = (float)l->s[i * 4u + (size_t)k] * (1.0f / 65535.0f);
        out[k] = r[k] + (1.0f - r[3]) * (c * s + (1.0f - c) * d[k]);
    }
    uint32_t px = pack_px(out, fmt);
    memcpy(dst, &px, 4u);
}

static void ensure_tiles(cpu_glass_state *g, const glass_ctx *ctx, glass_layer *l, const int clip[4]) {
    int tx0 = (clip[0] - l->x0) / GLASS_TILE;
    int ty0 = (clip[1] - l->y0) / GLASS_TILE;
    int tx1 = (clip[2] - l->x0 - 1) / GLASS_TILE;
    int ty1 = (clip[3] - l->y0 - 1) / GLASS_TILE;
    uint64_t t0 = 0u;
    for (int ty = ty0; ty <= ty1; ty++) {
        for (int tx = tx0; tx <= tx1; tx++) {
            uint8_t *ok = &l->tile_ok[(size_t)ty * (size_t)l->tiles_x + (size_t)tx];
            if (*ok) {
                continue;
            }
            if (t0 == 0u) {
                struct timespec ts;
                clock_gettime(CLOCK_MONOTONIC, &ts);
                t0 = (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
            }
            eval_tile(ctx, l, tx, ty);
            *ok = 1u;
            g->stats.layer_tiles++;
        }
    }
    if (t0 != 0u) {
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        g->stats.layer_ns += (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec - t0;
    }
}

static void expand_bounds(int b[4], bool *has, float qx, float qy) {
    int x0 = (int)floorf(qx - 0.5f);
    int y0 = (int)floorf(qy - 0.5f);
    int x1 = (int)ceilf(qx + 0.5f);
    int y1 = (int)ceilf(qy + 0.5f);
    if (!*has) {
        b[0] = x0;
        b[1] = y0;
        b[2] = x1;
        b[3] = y1;
        *has = true;
        return;
    }
    if (x0 < b[0]) {
        b[0] = x0;
    }
    if (y0 < b[1]) {
        b[1] = y0;
    }
    if (x1 > b[2]) {
        b[2] = x1;
    }
    if (y1 > b[3]) {
        b[3] = y1;
    }
}

bool umber_cpu_priv_glass_build_geom(const glass_ctx *ctx, const int bbox[4], glass_geom *out) {
    const glass_params *p = &ctx->p;
    float soft_scale = ctx->take->has_rim ? cpu_clampf(p->rim_softness * 2.0f, 0.0f, 1.0f) : 0.0f;
    float dither_scale = p->dither * (1.0f / 255.0f);
    size_t cap = 0u;
    uint32_t count = 0u;
    glass_rim_px *list = NULL;
    for (int iy = bbox[1]; iy < bbox[3]; iy++) {
        float py = (float)iy + 0.5f;
        for (int ix = bbox[0]; ix < bbox[2]; ix++) {
            float px = (float)ix + 0.5f;
            glass_hs hs;
            eval_height(ctx, px, py, &hs);
            if (hs.cov <= 0.0f || hs.rim_k <= 0.0f) {
                continue;
            }
            if ((size_t)count == cap) {
                size_t ncap = cap == 0u ? 1024u : cap * 2u;
                glass_rim_px *grown = realloc(list, ncap * sizeof *grown);
                if (grown == NULL) {
                    free(list);
                    return false;
                }
                list = grown;
                cap = ncap;
            }
            float qx = px + p->refraction * hs.gd[0];
            float qy = py + p->refraction * hs.gd[1];
            float sw = soft_scale > 0.0f ? smooth01(2.0f * hs.rim_k) * soft_scale : 0.0f;
            list[count++] = (glass_rim_px){
                .x = (int16_t)ix,
                .y = (int16_t)iy,
                .qx = qx,
                .qy = qy,
                .soft_w = sw,
                .cov = hs.cov,
                .dither = (dither_noise(ix, iy) - 0.5f) * dither_scale,
            };
            if (sw < 1.0f) {
                expand_bounds(out->body_bounds, &out->has_body, qx, qy);
            }
            if (sw > 0.0f) {
                expand_bounds(out->rim_bounds, &out->has_rim, qx, qy);
            }
        }
    }
    out->px = list;
    out->count = count;
    out->bytes = cap * sizeof *list;
    return true;
}

void umber_cpu_priv_glass_composite_geom(const glass_ctx *ctx, const glass_geom *geom, const cpu_surface *surf,
                                         const int clip[4], float opacity) {
    const glass_take *t = ctx->take;
    const uint32_t nothing = surf->format == UMBER_CPU_FORMAT_XRGB8888 ? UINT32_C(0xFF000000) : 0u;
    for (uint32_t i = 0u; i < geom->count; i++) {
        const glass_rim_px *rp = &geom->px[i];
        if (rp->x < clip[0] || rp->x >= clip[2] || rp->y < clip[1] || rp->y >= clip[3]) {
            continue;
        }
        float s[4];
        sample_filter(rp->soft_w >= 1.0f ? &t->rim : &t->body, rp->qx, rp->qy, s);
        if (rp->soft_w > 0.0f && rp->soft_w < 1.0f) {
            float r[4];
            sample_filter(&t->rim, rp->qx, rp->qy, r);
            for (int k = 0; k < 4; k++) {
                s[k] = lerpf(s[k], r[k], rp->soft_w);
            }
        }
        uint8_t *dst = surf->pixels + (size_t)rp->y * surf->stride + (size_t)rp->x * 4u;
        float a = cpu_clampf(s[3], 0.0f, 1.0f);
        if (a <= 0.0f && memcmp(dst, &nothing, 4u) == 0) {
            continue;
        }
        float noise = rp->dither * a;
        float out[4] = {cpu_clampf(s[0] + noise, 0.0f, a), cpu_clampf(s[1] + noise, 0.0f, a),
                        cpu_clampf(s[2] + noise, 0.0f, a), a};
        float cover = rp->cov * opacity;
        if (cover < 1.0f) {
            float d[4];
            unpack_px(dst, surf->format, d);
            for (int k = 0; k < 4; k++) {
                out[k] = cover * out[k] + (1.0f - cover) * d[k];
            }
        }
        uint32_t px = pack_px(out, surf->format);
        memcpy(dst, &px, 4u);
    }
}

void umber_cpu_priv_glass_composite(cpu_glass_state *g, const glass_ctx *ctx, glass_layer *layer,
                                    const cpu_surface *surf, const int clip[4], float opacity) {
    ensure_tiles(g, ctx, layer, clip);
    bool whole = opacity >= 1.0f;
    for (int y = clip[1]; y < clip[3]; y++) {
        uint8_t *dst = surf->pixels + (size_t)y * surf->stride + (size_t)clip[0] * 4u;
        size_t i = (size_t)(y - layer->y0) * (size_t)layer->w + (size_t)(clip[0] - layer->x0);
        for (int x = clip[0]; x < clip[2]; x++, dst += 4, i++) {
            uint8_t kind = layer->kind[i];
            if (kind == 0u) {
                continue;
            }
            if (kind == 1u && whole) {
                memcpy(dst, &layer->solid[i], 4u);
            } else {
                blend_px(layer, i, dst, surf->format, opacity);
            }
        }
    }
}
