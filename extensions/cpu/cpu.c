/* CPU software rasterizer core: lifecycle, text optics, dynamic image slots, and shapes. */
#include "cpu.h"
#include "cpu_internal.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const float CPU_PI = 3.14159265358979323846f;
static const float CPU_SQRT2 = 1.41421356237309504880f;

static float sd_rounded_box(float px, float py, float bx, float by, const float r[4]) {
    float rad = px >= 0.0f ? (py < 0.0f ? r[1] : r[2]) : (py < 0.0f ? r[0] : r[3]);
    float max_r = bx < by ? bx : by;
    if (!isfinite(rad) || rad < 0.0f) {
        rad = 0.0f;
    } else if (rad > max_r) {
        rad = max_r;
    }
    float qx = fabsf(px) - bx + rad;
    float qy = fabsf(py) - by + rad;
    float ox = qx > 0.0f ? qx : 0.0f;
    float oy = qy > 0.0f ? qy : 0.0f;
    float inside = qx > qy ? qx : qy;
    if (inside > 0.0f) {
        inside = 0.0f;
    }
    return hypotf(ox, oy) + inside - rad;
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
    if (c0[3] == 255u) {
        uint8_t px[4];
        cpu_pack_clear_pixel(c0, surf->format, px);
        for (int y = y0; y < y1; y++) {
            uint8_t *p = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
            for (int x = x0; x < x1; x++, p += 4) {
                memcpy(p, px, 4u);
            }
        }
    } else if (c0[3] > 0u) {
        for (int y = y0; y < y1; y++) {
            uint8_t *p = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
            for (int x = x0; x < x1; x++, p += 4) {
                cpu_blend_pixel_fmt(p, surf->format, c0[0], c0[1], c0[2], c0[3]);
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
    if (!is_grad && radii_sharp(cmd->radii) && cmd->x == floorf(cmd->x) && cmd->y == floorf(cmd->y) &&
        cmd->w == floorf(cmd->w) && cmd->h == floorf(cmd->h)) {
        draw_sharp_fill_fast(surf, x0, y0, x1, y1, c0);
        return;
    }
    float cx = cmd->x + cmd->w * 0.5f;
    float cy = cmd->y + cmd->h * 0.5f;
    float hx = cmd->w * 0.5f;
    float hy = cmd->h * 0.5f;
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
    for (int y = y0; y < y1; y++) {
        float py = ((float)y + 0.5f) - cy;
        uint8_t *p = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
        for (int x = x0; x < x1; x++, p += 4) {
            float px = ((float)x + 0.5f) - cx;
            float cov = cpu_clampf(0.5f - sd_rounded_box(px, py, hx, hy, cmd->radii), 0.0f, 1.0f);
            if (cov <= 0.0f) {
                continue;
            }
            uint8_t r = c0[0];
            uint8_t g = c0[1];
            uint8_t b = c0[2];
            uint8_t a = c0[3];
            if (is_grad) {
                float t = cpu_clampf((px * gdx + py * gdy) * ginv + 0.5f, 0.0f, 1.0f);
                r = lerp_u8(c0[0], c1[0], t);
                g = lerp_u8(c0[1], c1[1], t);
                b = lerp_u8(c0[2], c1[2], t);
                a = lerp_u8(c0[3], c1[3], t);
            }
            cpu_blend_pixel_fmt(p, surf->format, r, g, b, (uint32_t)((float)a * cov + 0.5f));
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
    uint8_t c0[4];
    uint8_t c1[4];
    cpu_unpack_rgba(cmd->colour, c0);
    cpu_unpack_rgba(cmd->colour2, c1);
    float mode = isfinite(cmd->p[2]) ? cmd->p[2] : 0.0f;
    float tail = isfinite(cmd->p[3]) ? cmd->p[3] : 0.0f;
    float rad = (isfinite(cmd->p[1]) ? cmd->p[1] : 0.0f) * (CPU_PI / 180.0f);
    float gdx = cosf(rad);
    float gdy = sinf(rad);
    float span = fabsf(gdx) * cmd->w + fabsf(gdy) * cmd->h;
    float ginv = span > 1e-4f ? (1.0f / span) : 0.0f;
    float cx = cmd->x + cmd->w * 0.5f;
    float cy = cmd->y + cmd->h * 0.5f;
    float hx = cmd->w * 0.5f;
    float hy = cmd->h * 0.5f;
    for (int y = y0; y < y1; y++) {
        float py = ((float)y + 0.5f) - cy;
        uint8_t *p = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
        for (int x = x0; x < x1; x++, p += 4) {
            float px = ((float)x + 0.5f) - cx;
            float d = sd_rounded_box(px, py, hx, hy, cmd->radii);
            if (d < -(bw + 1.0f) || d > 1.0f) {
                continue;
            }
            float cov = cpu_clampf(0.5f - d, 0.0f, 1.0f) - cpu_clampf(0.5f - (d + bw), 0.0f, 1.0f);
            if (cov <= 0.0f) {
                continue;
            }
            uint8_t col[4];
            float t = cpu_clampf((px * gdx + py * gdy) * ginv + 0.5f, 0.0f, 1.0f);
            eval_border_colour(c0, c1, mode, tail, t, col);
            cpu_blend_pixel_fmt(p, surf->format, col[0], col[1], col[2], (uint32_t)((float)col[3] * cov + 0.5f));
        }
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
    float inv_s = 1.0f / (sigma * CPU_SQRT2);
    for (int y = y0; y < y1; y++) {
        float py = ((float)y + 0.5f) - cy;
        uint8_t *p = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
        for (int x = x0; x < x1; x++, p += 4) {
            float px = ((float)x + 0.5f) - cx;
            float cov = 0.5f * erfcf(sd_rounded_box(px, py, hx, hy, cmd->radii) * inv_s);
            if (cov <= 0.002f) {
                continue;
            }
            cpu_blend_pixel_fmt(p, surf->format, c0[0], c0[1], c0[2], (uint32_t)((float)c0[3] * cov + 0.5f));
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
            float dist = hypotf(px, py);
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
    for (int y = y0; y < y1; y++) {
        float py = ((float)y + 0.5f) - cy;
        uint8_t *p = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
        for (int x = x0; x < x1; x++, p += 4) {
            float px = ((float)x + 0.5f) - cx;
            float cov = cpu_clampf(0.5f - sd_rounded_box(px, py, hx, hy, cmd->radii), 0.0f, 1.0f);
            if (cov <= 0.0f) {
                continue;
            }
            cpu_punch_pixel_fmt(p, surf->format, cov);
        }
    }
}

static void sample_bilinear_rgba(const uint8_t *row0, const uint8_t *row1, int max_ix, float sx, uint32_t wy0,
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
    float cx = cmd->x + cmd->w * 0.5f;
    float cy = cmd->y + cmd->h * 0.5f;
    float hx = cmd->w * 0.5f;
    float hy = cmd->h * 0.5f;
    bool has_uv = isfinite(cmd->p[0]) && isfinite(cmd->p[1]) && isfinite(cmd->p[2]) && isfinite(cmd->p[3]) &&
                  cmd->p[2] > cmd->p[0] && cmd->p[3] > cmd->p[1];
    float u0 = has_uv ? cmd->p[0] : 0.0f;
    float v0 = has_uv ? cmd->p[1] : 0.0f;
    float u_span = has_uv ? (cmd->p[2] - cmd->p[0]) : 1.0f;
    float v_span = has_uv ? (cmd->p[3] - cmd->p[1]) : 1.0f;
    float inv_w = ((float)img->width * u_span) / cmd->w;
    float inv_h = ((float)img->height * v_span) / cmd->h;
    float u_off = u0 * (float)img->width - 0.5f;
    float v_off = v0 * (float)img->height - 0.5f;
    int max_ix = img->width - 1;
    int max_iy = img->height - 1;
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
        uint32_t wy0 = 256u - wy1;
        const uint8_t *row0 = img->rgba + (size_t)iy0 * (size_t)img->width * 4u;
        const uint8_t *row1 = img->rgba + (size_t)iy1 * (size_t)img->width * 4u;
        uint8_t *dst = surf->pixels + (size_t)y * surf->stride + (size_t)x0 * 4u;
        for (int x = x0; x < x1; x++, dst += 4) {
            float px_abs = (float)x + 0.5f;
            float px = px_abs - cx;
            float cov = sharp ? fminf(cpu_clampf(0.5f - (fabsf(px) - hx), 0.0f, 1.0f), y_cov)
                              : cpu_clampf(0.5f - sd_rounded_box(px, py, hx, hy, cmd->radii), 0.0f, 1.0f);
            if (cov <= 0.0f) {
                continue;
            }
            uint32_t tex[4];
            sample_bilinear_rgba(row0, row1, max_ix, u_off + (px_abs - cmd->x) * inv_w, wy0, wy1, tex);
            if (tex[3] == 0u) {
                continue;
            }
            if (!unit_tint) {
                for (int k = 0; k < 4; k++) {
                    tex[k] = (tex[k] * tint[k] + 127u) / 255u;
                }
                if (tex[3] == 0u) {
                    continue;
                }
            }
            uint32_t sa = cov >= 0.999f ? tex[3] : (uint32_t)((float)tex[3] * cov + 0.5f);
            cpu_blend_pixel_fmt(dst, surf->format, (uint8_t)tex[0], (uint8_t)tex[1], (uint8_t)tex[2], sa);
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
    size_t row_bytes = (size_t)(surf->clip_x1 - surf->clip_x0) * 4u;
    bool all_zero = px[0] == 0u && px[1] == 0u && px[2] == 0u && px[3] == 0u;
    for (int y = surf->clip_y0; y < surf->clip_y1; y++) {
        uint8_t *p = surf->pixels + (size_t)y * surf->stride + (size_t)surf->clip_x0 * 4u;
        if (all_zero) {
            memset(p, 0, row_bytes);
        } else {
            for (int x = surf->clip_x0; x < surf->clip_x1; x++, p += 4) {
                memcpy(p, px, 4u);
            }
        }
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

static void draw_material_command(umber_cpu *c, const umber_frame *frame, const cpu_surface *surf,
                                  const cpu_draw_scope *scope, uint32_t i, bool member, uint32_t *skip) {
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
            umber_cpu_priv_draw_glass(c, frame, surf, i, scope->depth);
        }
        extend_skip(skip, i, frame->count, pl->fallbacks);
        return;
    }
    if (trans && pl->fallbacks > 0u) {
        return;
    }
    if (op > 0.0f && member) {
        umber_command fb = *cmd;
        fb.kind = UMBER_FILL;
        fb.colour = pack_material_rgba(trans ? mat->fallback_colour : mat->base_colour, op);
        draw_fill_or_gradient(surf, frame, &fb, false);
    }
    if (!trans && pl->fallbacks > 0u) {
        extend_skip(skip, i, frame->count, pl->fallbacks);
    }
}

static void draw_lens_command(umber_cpu *c, const umber_frame *frame, const cpu_surface *surf,
                              const cpu_draw_scope *scope, uint32_t i, bool member, uint32_t *skip) {
    const umber_command *cmd = &frame->commands[i];
    if (!umber_cpu_priv_glass_ready(c, frame, cmd, scope->depth)) {
        return;
    }
    if (member) {
        umber_cpu_priv_draw_glass(c, frame, surf, i, scope->depth);
    }
    extend_skip(skip, i, frame->count, frame->lenses[cmd->ref].fallbacks);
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
    uint32_t skip = 0u;
    uint32_t end = scope->end < frame->count ? scope->end : frame->count;
    for (uint32_t i = 0u; i < end; i++) {
        if (i < skip) {
            continue;
        }
        const umber_command *cmd = &frame->commands[i];
        bool member = scope_member(scope, cmd);
        if (cmd->kind == UMBER_MATERIAL) {
            draw_material_command(c, frame, surf, scope, i, member, &skip);
        } else if (cmd->kind == UMBER_LENS) {
            draw_lens_command(c, frame, surf, scope, i, member, &skip);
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
    }
    return true;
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
