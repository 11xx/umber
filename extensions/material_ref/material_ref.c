/* GPU-free C11 normative scalar reference for umber's principled 2D material model. */
#include "material_ref.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const float REF_PI = 3.14159265358979323846f;
static const float REF_SQRT2 = 1.41421356237309504880f;
static const float REF_DOME_SLOPE_K = 1.53960071783900203869f; /* 8 / (3 * sqrt(3)) */
enum { REF_MAX_FACTOR = 16 };

static float clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

static float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

static float smoothstep01(float x) {
    float t = clampf(x, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

static float smoothstep_range(float e0, float e1, float x) {
    float denom = e1 - e0;
    if (fabsf(denom) < 1e-7f) {
        return x < e0 ? 0.0f : 1.0f;
    }
    return smoothstep01((x - e0) / denom);
}

static float srgb_to_linear(float c) {
    float x = clampf(c, 0.0f, 1.0f);
    return x <= 0.04045f ? x / 12.92f : powf((x + 0.055f) / 1.055f, 2.4f);
}

static float linear_to_srgb(float c) {
    float x = clampf(c, 0.0f, 1.0f);
    return x <= 0.0031308f ? x * 12.92f : 1.055f * powf(x, 1.0f / 2.4f) - 0.055f;
}

static uint8_t to_u8(float x) {
    float v = clampf(x, 0.0f, 1.0f) * 255.0f + 0.5f;
    return v >= 255.0f ? 255u : (uint8_t)v;
}

static float erf_approx(float x) {
    float ax = fabsf(x);
    float t = 1.0f / (1.0f + 0.3275911f * ax);
    float poly = ((((1.061405429f * t - 1.453152027f) * t + 1.421413741f) * t - 0.284496736f) * t + 0.254829592f) * t;
    float y = 1.0f - poly * expf(-ax * ax);
    return x < 0.0f ? -y : y;
}

static float span_over(float s, float lo, float hi) {
    return fmaxf(0.0f, fminf(s + 0.5f, hi) - fmaxf(s - 0.5f, lo));
}

static float band_cover(float s, float thick, float wide) {
    float sc = fminf(s, thick * 0.5f);
    float over = span_over(sc, 0.0f, thick);
    if (2.0f * wide < thick) {
        over -= span_over(sc, wide, thick - wide);
    }
    return clampf(over, 0.0f, 1.0f);
}

static float rounded_box_sdf(float lx, float ly, float hx, float hy, const float radii[4]) {
    float r = lx < 0.0f ? (ly < 0.0f ? radii[0] : radii[3]) : (ly < 0.0f ? radii[1] : radii[2]);
    r = clampf(r, 0.0f, fminf(hx, hy));
    float qx = fabsf(lx) - hx + r;
    float qy = fabsf(ly) - hy + r;
    return hypotf(fmaxf(qx, 0.0f), fmaxf(qy, 0.0f)) + fminf(fmaxf(qx, qy), 0.0f) - r;
}

static void rounded_box_grad(float lx, float ly, float hx, float hy, const float radii[4], float *out_d,
                             float out_g[2]) {
    float r = lx < 0.0f ? (ly < 0.0f ? radii[0] : radii[3]) : (ly < 0.0f ? radii[1] : radii[2]);
    r = clampf(r, 0.0f, fminf(hx, hy));
    float sx = lx < 0.0f ? -1.0f : 1.0f;
    float sy = ly < 0.0f ? -1.0f : 1.0f;
    float qx = fabsf(lx) - hx + r;
    float qy = fabsf(ly) - hy + r;
    if (qx > 0.0f && qy > 0.0f) {
        float len = hypotf(qx, qy);
        *out_d = len - r;
        if (len > 1e-7f) {
            out_g[0] = sx * (qx / len);
            out_g[1] = sy * (qy / len);
        } else {
            out_g[0] = sx * 0.70710678f;
            out_g[1] = sy * 0.70710678f;
        }
    } else if (qx > qy) {
        *out_d = qx - r;
        out_g[0] = sx;
        out_g[1] = 0.0f;
    } else if (qy > qx) {
        *out_d = qy - r;
        out_g[0] = 0.0f;
        out_g[1] = sy;
    } else {
        *out_d = qx - r;
        out_g[0] = sx * 0.70710678f;
        out_g[1] = sy * 0.70710678f;
    }
}

static float folded_outline_raw(const umber_ref_placement *place, const float radii[4], float px, float py) {
    float cx = place->box[0] + 0.5f * place->box[2];
    float cy = place->box[1] + 0.5f * place->box[3];
    float d = rounded_box_sdf(px - cx, py - cy, 0.5f * place->box[2], 0.5f * place->box[3], radii);
    if (place->waist > 0.0f && place->span > 0.0f) {
        float t = (py - place->fold) / place->span;
        if (fabsf(t) < 1.0f) {
            float b = 1.0f - t * t;
            d += place->waist * b * b;
        }
    }
    return d;
}

static void folded_outline_eval(const umber_ref_placement *place, const float radii[4], float px, float py,
                                float *out_d, float out_g[2], float *out_n) {
    float d = folded_outline_raw(place, radii, px, py);
    float gx = folded_outline_raw(place, radii, px + 0.5f, py) - folded_outline_raw(place, radii, px - 0.5f, py);
    float gy = folded_outline_raw(place, radii, px, py + 0.5f) - folded_outline_raw(place, radii, px, py - 0.5f);
    float n = hypotf(gx, gy);
    *out_d = n > 0.0f ? d / n : d;
    out_g[0] = gx;
    out_g[1] = gy;
    *out_n = n;
}

static void to_local(const umber_ref_placement *place, float px, float py, float *lx, float *ly) {
    if (!place->turned) {
        *lx = px;
        *ly = py;
        return;
    }
    float a = place->turn_angle * REF_PI / 180.0f;
    float c = cosf(a);
    float s = sinf(a);
    float dx = px - place->turn_pivot[0];
    float dy = py - place->turn_pivot[1];
    *lx = place->turn_pivot[0] + c * dx + s * dy;
    *ly = place->turn_pivot[1] + c * dy - s * dx;
}

static void local_vec_to_screen(const umber_ref_placement *place, float vx, float vy, float out[2]) {
    if (!place->turned) {
        out[0] = vx;
        out[1] = vy;
        return;
    }
    float a = place->turn_angle * REF_PI / 180.0f;
    float c = cosf(a);
    float s = sinf(a);
    out[0] = c * vx - s * vy;
    out[1] = s * vx + c * vy;
}

static float legacy_edge_taper(float lx, float ly, float hx, float hy, const float radii[4], float gain) {
    float r = lx < 0.0f ? (ly < 0.0f ? radii[0] : radii[3]) : (ly < 0.0f ? radii[1] : radii[2]);
    r = clampf(r, 0.0f, fminf(hx, hy));
    float ix = fmaxf(hx - r, 0.0f);
    float iy = fmaxf(hy - r, 0.0f);
    float edge_pos = 0.0f;
    if (ix >= iy) {
        if (ix > 0.0f && fabsf(lx) < ix) {
            edge_pos = clampf(1.0f - fabsf(lx) / fmaxf(ix, 1.0f), 0.0f, 1.0f);
        }
    } else if (iy > 0.0f && fabsf(ly) < iy) {
        edge_pos = clampf(1.0f - fabsf(ly) / fmaxf(iy, 1.0f), 0.0f, 1.0f);
    }
    return 1.0f - 0.45f * gain * smoothstep01(edge_pos);
}

static float side_edge_pos(float coord, float lo, float hi) {
    float span = 0.5f * (hi - lo);
    if (span <= 0.0f || coord <= lo || coord >= hi) {
        return 0.0f;
    }
    float mid = 0.5f * (lo + hi);
    return clampf(1.0f - fabsf(coord - mid) / fmaxf(span, 1.0f), 0.0f, 1.0f);
}

static float continuous_edge_taper(float lx, float ly, float hx, float hy, const float r[4], float nx, float ny,
                                   float gain) {
    float weight_pos = 0.0f;
    if (hx >= hy) {
        float u_top = side_edge_pos(lx, -hx + r[0], hx - r[1]);
        float u_bot = side_edge_pos(lx, -hx + r[3], hx - r[2]);
        float w_top = fmaxf(-ny, 0.0f);
        float w_bot = fmaxf(ny, 0.0f);
        weight_pos = (w_top * w_top) * smoothstep01(u_top) + (w_bot * w_bot) * smoothstep01(u_bot);
    } else {
        float u_left = side_edge_pos(ly, -hy + r[0], hy - r[3]);
        float u_right = side_edge_pos(ly, -hy + r[1], hy - r[2]);
        float w_left = fmaxf(-nx, 0.0f);
        float w_right = fmaxf(nx, 0.0f);
        weight_pos = (w_left * w_left) * smoothstep01(u_left) + (w_right * w_right) * smoothstep01(u_right);
    }
    return 1.0f - 0.45f * gain * clampf(weight_pos, 0.0f, 1.0f);
}

static void eval_dome(const umber_ref_material *mat, const umber_ref_placement *place, float lx, float ly, float px,
                      float py, float hx, float hy, float rho0, umber_ref_height_sample *out) {
    (void)px;
    if (mat->bulge == 0.0f || rho0 <= 0.0f) {
        return;
    }
    float dx = lx;
    float dy = ly;
    if (hx >= hy) {
        float half_spine = hx - hy;
        dx = lx - clampf(lx, -half_spine, half_spine);
    } else {
        float half_spine = hy - hx;
        dy = ly - clampf(ly, -half_spine, half_spine);
    }
    float inv_r2 = 1.0f / (rho0 * rho0);
    float u = (dx * dx + dy * dy) * inv_r2;
    float dux = 2.0f * dx * inv_r2;
    float duy = 2.0f * dy * inv_r2;
    if (place->waist > 0.0f && place->span > 0.0f) {
        float wr = clampf(place->waist / rho0, 0.0f, 1.0f);
        float alpha = wr * (2.0f - wr);
        float t = (py - place->fold) / place->span;
        if (fabsf(t) < 1.0f) {
            float omt2 = 1.0f - t * t;
            u += alpha * omt2 * omt2;
            duy += alpha * (-4.0f * t * omt2) / place->span;
        }
    }
    float m = fmaxf(1.0f - u, 0.0f);
    out->h_dome = mat->bulge * rho0 * m * m;
    float scale = -2.0f * mat->bulge * rho0 * m;
    out->grad_dome[0] = scale * dux;
    out->grad_dome[1] = scale * duy;
}

static void eval_rim(const umber_ref_material *mat, const umber_ref_placement *place, float px, float py, float lx,
                     float ly, float hx, float hy, float rho0, float d_true, const float g_true[2], float n_true,
                     umber_ref_height_sample *out) {
    float band_eff = (mat->compat_flags & UMBER_REF_COMPAT_LEGACY_BAND) ? fmaxf(mat->rim_band, 0.0f)
                                                                        : fminf(fmaxf(mat->rim_band, 0.0f), rho0);
    if (band_eff <= 0.0f) {
        return;
    }
    float r_opt[4];
    for (int k = 0; k < 4; k++) {
        float rk = clampf(place->radii[k], 0.0f, rho0);
        r_opt[k] = (mat->compat_flags & UMBER_REF_COMPAT_LEGACY_CORNERS) ? rk : fminf(fmaxf(rk, band_eff), rho0);
    }
    float d_rim = d_true;
    float g_rim[2] = {g_true[0], g_true[1]};
    float n_rim = n_true;
    bool folded = place->waist > 0.0f && place->span > 0.0f;
    if (folded) {
        if (!(mat->compat_flags & UMBER_REF_COMPAT_LEGACY_CORNERS)) {
            folded_outline_eval(place, r_opt, px, py, &d_rim, g_rim, &n_rim);
        }
    } else if (mat->compat_flags & UMBER_REF_COMPAT_LEGACY_FD_GRAD) {
        d_rim = rounded_box_sdf(lx, ly, hx, hy, r_opt);
        if (-d_rim < band_eff) {
            g_rim[0] = rounded_box_sdf(lx + 0.5f, ly, hx, hy, r_opt) - rounded_box_sdf(lx - 0.5f, ly, hx, hy, r_opt);
            g_rim[1] = rounded_box_sdf(lx, ly + 0.5f, hx, hy, r_opt) - rounded_box_sdf(lx, ly - 0.5f, hx, hy, r_opt);
            n_rim = hypotf(g_rim[0], g_rim[1]);
        }
    } else {
        rounded_box_grad(lx, ly, hx, hy, r_opt, &d_rim, g_rim);
        n_rim = hypotf(g_rim[0], g_rim[1]);
    }
    float s_rim = -d_rim;
    out->s_rim = s_rim;
    float c = clampf(mat->rim_curve, 0.0f, 1.0f);
    if (s_rim >= band_eff) {
        out->h_rim = band_eff * ((1.0f - c) / 3.0f + c / 4.0f);
        return;
    }
    float k = clampf(1.0f - s_rim / band_eff, 0.0f, 1.0f);
    float w = lerpf(k * k, k * k * k, c);
    out->h_rim =
        s_rim >= 0.0f ? band_eff * ((1.0f - c) * (1.0f - k * k * k) / 3.0f + c * (1.0f - k * k * k * k) / 4.0f) : s_rim;
    if (n_rim <= 1e-7f || k <= 0.0f) {
        return;
    }
    float nx = g_rim[0] / n_rim;
    float ny = g_rim[1] / n_rim;
    out->grad_rim[0] = -w * nx;
    out->grad_rim[1] = -w * ny;
    float gain = clampf(mat->edge_gain, 0.0f, 1.0f);
    float taper = 1.0f;
    if (gain > 0.0f) {
        taper = (mat->compat_flags & UMBER_REF_COMPAT_LEGACY_TAPER)
                    ? legacy_edge_taper(lx, ly, hx, hy, r_opt, gain)
                    : continuous_edge_taper(lx, ly, hx, hy, r_opt, nx, ny, gain);
    }
    out->edge_taper = taper;
    out->disp_rim[0] = out->grad_rim[0] * taper;
    out->disp_rim[1] = out->grad_rim[1] * taper;
    float scatter_k = lerpf(k, k * k, 0.5f * c) * taper;
    out->smear_dir[0] = -nx * mat->rim_scatter * scatter_k;
    out->smear_dir[1] = -ny * mat->rim_scatter * scatter_k;
}

umber_ref_material umber_ref_default_material(void) {
    return (umber_ref_material){
        .base_colour = {1.0f, 1.0f, 1.0f, 1.0f},
        .metallic = 0.0f,
        .roughness = 0.15f,
        .emission = {0.0f, 0.0f, 0.0f, 0.0f},
        .emission_glow = 0.0f,
        .transmission = 0.0f,
        .frost = 0.0f,
        .frost_space = UMBER_REF_FROST_LINEAR,
        .refraction = 0.0f,
        .ior = 1.5f,
        .absorption = {0.0f, 0.0f, 0.0f, 0.0f},
        .rim_band = 0.0f,
        .rim_curve = 0.0f,
        .edge_gain = 0.0f,
        .rim_scatter = 0.0f,
        .vivid = 0.0f,
        .tint = {0.0f, 0.0f, 0.0f, 0.0f},
        .light_anchor = UMBER_REF_ANCHOR_SCREEN,
        .rim_light_colour = {0.0f, 0.0f, 0.0f, 0.0f},
        .rim_light_colour2 = {0.0f, 0.0f, 0.0f, 0.0f},
        .rim_light_width = 0.0f,
        .rim_light_angle = 60.0f,
        .rim_light_tail = 0.0f,
        .studio_gain = 1.0f,
        .elevation = 0.0f,
        .bulge = 0.0f,
        .fallback_colour = {0.9f, 0.9f, 0.92f, 1.0f},
        .compat_flags = UMBER_REF_COMPAT_NONE,
        .dither = 1.0f,
    };
}

umber_ref_studio umber_ref_default_studio(void) {
    return (umber_ref_studio){
        .count = 2,
        .boxes =
            {
                {
                    .dir = {-0.35f, -0.45f, 0.82f},
                    .right = {0.0f, 0.0f, 0.0f},
                    .half_angle_x = 0.42f,
                    .half_angle_y = 0.28f,
                    .radiance = {1.35f, 1.35f, 1.40f},
                },
                {
                    .dir = {0.48f, 0.32f, 0.82f},
                    .right = {0.0f, 0.0f, 0.0f},
                    .half_angle_x = 0.36f,
                    .half_angle_y = 0.24f,
                    .radiance = {0.55f, 0.58f, 0.65f},
                },
            },
        .ambient_zenith = {0.22f, 0.24f, 0.28f},
        .ambient_horizon = {0.14f, 0.15f, 0.17f},
        .ambient_nadir = {0.06f, 0.06f, 0.07f},
        .shadow_dir = {0.0f, 0.5f},
        .shadow_blur_scale = 2.0f,
        .shadow_alpha = 0.25f,
    };
}

void umber_ref_liquid_glass_preset(const umber_lens *lens, const float box[4], const float radii[4], float viewport_w,
                                   float viewport_h, bool exact_940f6864, umber_ref_material *out_mat,
                                   umber_ref_placement *out_place) {
    umber_ref_material m = umber_ref_default_material();
    umber_ref_placement p = {0};
    p.opacity = 1.0f;
    p.viewport[0] = viewport_w;
    p.viewport[1] = viewport_h;
    if (box != NULL) {
        memcpy(p.box, box, sizeof p.box);
    }
    if (radii != NULL) {
        memcpy(p.radii, radii, sizeof p.radii);
    }
    if (lens != NULL) {
        bool rim = lens->band > 0.0f;
        m.transmission = 1.0f;
        m.frost = lens->deviation;
        m.frost_space = exact_940f6864 ? UMBER_REF_FROST_EXACT : UMBER_REF_FROST_LINEAR;
        m.refraction = rim ? -lens->reach : 0.0f;
        m.ior = 1.0f;
        m.rim_band = rim ? lens->band : 0.0f;
        m.rim_curve = rim ? clampf(lens->rim_curve, 0.0f, 1.0f) : 0.0f;
        m.edge_gain = m.rim_curve;
        m.rim_scatter = rim ? lens->scatter : 0.0f;
        m.vivid = lens->vivid;
        memcpy(m.tint, lens->tint, sizeof m.tint);
        m.studio_gain = 0.0f;
        m.compat_flags = exact_940f6864 ? UMBER_REF_COMPAT_LEGACY_940F6864 : UMBER_REF_COMPAT_NONE;
        p.opacity = lens->opacity;
        if (lens->waist > 0.0f && lens->span > 0.0f) {
            p.fold = lens->fold;
            p.waist = lens->waist;
            p.span = lens->span;
        }
    }
    if (out_mat != NULL) {
        *out_mat = m;
    }
    if (out_place != NULL) {
        *out_place = p;
    }
}

static float legacy_rim_reads(const umber_ref_material *mat, const umber_ref_placement *place) {
    if (mat->rim_band <= 0.0f) {
        return 0.0f;
    }
    float reach = -mat->refraction;
    if (place->waist > 0.0f && place->span > 0.0f) {
        return fabsf(reach) + mat->rim_scatter;
    }
    float thick = fminf(place->box[2], place->box[3]);
    float most = fmaxf(reach, 0.0f);
    float deepest = fminf(mat->rim_band, thick * 0.5f);
    for (int i = 0; i <= 64; i++) {
        float d = deepest * (float)i / 64.0f;
        float k = 1.0f - d / mat->rim_band;
        most = fmaxf(most, -reach * k * k + mat->rim_scatter * k + d - thick);
    }
    return ceilf(most);
}

float umber_ref_take_margin(const umber_ref_material *mat, const umber_ref_placement *place) {
    if (mat == NULL || place == NULL || place->box[2] <= 0.0f || place->box[3] <= 0.0f) {
        return 0.0f;
    }
    float rho0 = 0.5f * fminf(place->box[2], place->box[3]);
    float rim_disp = mat->rim_band > 0.0f ? fabsf(mat->refraction) + fmaxf(mat->rim_scatter, 0.0f) : 0.0f;
    float dome_slope = 0.0f;
    if (mat->bulge != 0.0f && rho0 > 0.0f) {
        float ab = fabsf(mat->bulge);
        dome_slope = REF_DOME_SLOPE_K * ab;
        if (place->waist > 0.0f && place->span > 0.0f) {
            float wr = clampf(place->waist / rho0, 0.0f, 1.0f);
            float alpha = wr * (2.0f - wr);
            dome_slope += 2.0f * rho0 * alpha * (2.0f * REF_DOME_SLOPE_K) * ab / place->span;
        }
    }
    return ceilf(rim_disp + fabsf(mat->refraction) * dome_slope);
}

static void sample_f4(const float *buf, int w, int h, float u, float v, float out[4]) {
    float fx = clampf(u * (float)w - 0.5f, 0.0f, (float)(w - 1));
    float fy = clampf(v * (float)h - 0.5f, 0.0f, (float)(h - 1));
    int x0 = (int)floorf(fx);
    int y0 = (int)floorf(fy);
    int x1 = x0 + 1 < w ? x0 + 1 : w - 1;
    int y1 = y0 + 1 < h ? y0 + 1 : h - 1;
    float ax = fx - (float)x0;
    float ay = fy - (float)y0;
    const float *p00 = &buf[(size_t)(y0 * w + x0) * 4];
    const float *p10 = &buf[(size_t)(y0 * w + x1) * 4];
    const float *p01 = &buf[(size_t)(y1 * w + x0) * 4];
    const float *p11 = &buf[(size_t)(y1 * w + x1) * 4];
    for (int c = 0; c < 4; c++) {
        float top = lerpf(p00[c], p10[c], ax);
        float bot = lerpf(p01[c], p11[c], ax);
        out[c] = lerpf(top, bot, ay);
    }
}

static void tent_tap(int k, float f, float *out_off, float *out_w) {
    float a = 2.0f * (float)(k >> 1) + 0.5f;
    float wa = 1.0f - a / f;
    float wb = 1.0f - (a + 1.0f) / f;
    float side = (k & 1) == 0 ? 1.0f : -1.0f;
    *out_off = side * (a + wb / (wa + wb));
    *out_w = wa + wb;
}

static void downsample_pass(const float *src, int sw, int sh, const int32_t region[4], int factor, float *dst, int lw,
                            int lh) {
    float tx = 1.0f / (float)sw;
    float ty = 1.0f / (float)sh;
    float f = (float)factor;
    for (int y = 0; y < lh; y++) {
        float v = ((float)region[1] + ((float)y + 0.5f) * f) * ty;
        for (int x = 0; x < lw; x++) {
            float u = ((float)region[0] + ((float)x + 0.5f) * f) * tx;
            float *out = &dst[(size_t)(y * lw + x) * 4];
            if (factor <= 1) {
                sample_f4(src, sw, sh, u, v, out);
                continue;
            }
            float sum[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            float total = 0.0f;
            for (int j = 0; j < factor; j++) {
                float oj = 0.0f, wj = 0.0f;
                tent_tap(j, f, &oj, &wj);
                for (int i = 0; i < factor; i++) {
                    float oi = 0.0f, wi = 0.0f;
                    tent_tap(i, f, &oi, &wi);
                    float s[4];
                    sample_f4(src, sw, sh, u + oi * tx, v + oj * ty, s);
                    float w = wi * wj;
                    for (int c = 0; c < 4; c++) {
                        sum[c] += s[c] * w;
                    }
                    total += w;
                }
            }
            for (int c = 0; c < 4; c++) {
                out[c] = sum[c] / total;
            }
        }
    }
}

static void blur_pass(const float *src, float *dst, int w, int h, float dx, float dy, float sigma, float radius) {
    int r = (int)(radius + 0.5f);
    float k = -0.5f / (sigma * sigma);
    float step = expf(k);
    float step2 = step * step;
    for (int y = 0; y < h; y++) {
        float v = ((float)y + 0.5f) / (float)h;
        for (int x = 0; x < w; x++) {
            float u = ((float)x + 0.5f) / (float)w;
            float sum[4];
            sample_f4(src, w, h, u, v, sum);
            float total = 1.0f;
            float wt = step;
            float d = step * step2;
            for (int i = 1; i <= r; i += 2) {
                float a = wt;
                wt *= d;
                d *= step2;
                float b = i + 1 <= r ? wt : 0.0f;
                wt *= d;
                d *= step2;
                float ab = a + b;
                float at = (float)i + b / ab;
                float sp[4], sm[4];
                sample_f4(src, w, h, u + dx * at, v + dy * at, sp);
                sample_f4(src, w, h, u - dx * at, v - dy * at, sm);
                for (int c = 0; c < 4; c++) {
                    sum[c] += (sp[c] + sm[c]) * ab;
                }
                total += 2.0f * ab;
            }
            float *out = &dst[(size_t)(y * w + x) * 4];
            for (int c = 0; c < 4; c++) {
                out[c] = sum[c] / total;
            }
        }
    }
}

static void placement_screen_bounds(const umber_ref_placement *place, float out[4]) {
    float x0 = place->box[0];
    float y0 = place->box[1];
    float x1 = x0 + place->box[2];
    float y1 = y0 + place->box[3];
    if (!place->turned) {
        out[0] = x0;
        out[1] = y0;
        out[2] = x1;
        out[3] = y1;
        return;
    }
    float a = place->turn_angle * REF_PI / 180.0f;
    float c = cosf(a);
    float s = sinf(a);
    out[0] = 1e30f;
    out[1] = 1e30f;
    out[2] = -1e30f;
    out[3] = -1e30f;
    for (int corner = 0; corner < 4; corner++) {
        float dx = ((corner & 1) ? x1 : x0) - place->turn_pivot[0];
        float dy = ((corner & 2) ? y1 : y0) - place->turn_pivot[1];
        float x = place->turn_pivot[0] + c * dx - s * dy;
        float y = place->turn_pivot[1] + s * dx + c * dy;
        out[0] = fminf(out[0], x);
        out[1] = fminf(out[1], y);
        out[2] = fmaxf(out[2], x);
        out[3] = fmaxf(out[3], y);
    }
}

static void decode_target_rgba(const uint8_t *src, int w, int h, bool linear, float *dst) {
    size_t count = (size_t)w * (size_t)h;
    for (size_t i = 0; i < count; i++) {
        float r = (float)src[4 * i + 0] / 255.0f;
        float g = (float)src[4 * i + 1] / 255.0f;
        float b = (float)src[4 * i + 2] / 255.0f;
        float a = (float)src[4 * i + 3] / 255.0f;
        if (linear) {
            if (a > 1e-6f) {
                r = srgb_to_linear(r / a) * a;
                g = srgb_to_linear(g / a) * a;
                b = srgb_to_linear(b / a) * a;
            } else {
                r = 0.0f;
                g = 0.0f;
                b = 0.0f;
            }
        }
        dst[4 * i + 0] = r;
        dst[4 * i + 1] = g;
        dst[4 * i + 2] = b;
        dst[4 * i + 3] = a;
    }
}

int umber_ref_take_filter(const uint8_t *target_rgba, int target_w, int target_h, const umber_ref_material *mat,
                          const umber_ref_placement *place, bool reduced_blur, umber_ref_take *out_take) {
    if (out_take == NULL) {
        return 0;
    }
    memset(out_take, 0, sizeof *out_take);
    if (target_rgba == NULL || target_w <= 0 || target_h <= 0 || mat == NULL || place == NULL ||
        place->box[2] <= 0.0f || place->box[3] <= 0.0f) {
        return 0;
    }
    bool copy_only = !(mat->frost > 0.0f);
    int f = 1;
    float sigma = 0.0f;
    float radius = 0.0f;
    if (!copy_only) {
        double dev = (double)mat->frost;
        while (f * 2 <= REF_MAX_FACTOR && f * 2 <= dev / 2.5) {
            f *= 2;
        }
        double left = dev * dev / ((double)f * f) - (f > 1 ? 1.0 / 3.0 : 0.0);
        sigma = (float)sqrt(fmax(left, 0.25));
        radius = ceilf((reduced_blur ? 2.0f : 3.5f) * sigma);
    }
    bool use_legacy_margin =
        (mat->compat_flags & UMBER_REF_COMPAT_LEGACY_BAND) != 0 && mat->bulge == 0.0f && !place->turned;
    float rim_m = use_legacy_margin ? legacy_rim_reads(mat, place) : umber_ref_take_margin(mat, place);
    float margin = rim_m + (radius + 2.0f) * (float)f;
    float bounds[4];
    placement_screen_bounds(place, bounds);
    int32_t x0 = (int32_t)floor(((double)bounds[0] - (double)margin) / (double)f) * f;
    int32_t y0 = (int32_t)floor(((double)bounds[1] - (double)margin) / (double)f) * f;
    int32_t x1 = (int32_t)ceil(((double)bounds[2] + (double)margin) / (double)f) * f;
    int32_t y1 = (int32_t)ceil(((double)bounds[3] + (double)margin) / (double)f) * f;
    int lw = (x1 - x0) / f;
    int lh = (y1 - y0) / f;
    if (lw <= 0 || lh <= 0) {
        return 0;
    }
    bool linear = mat->frost_space == UMBER_REF_FROST_LINEAR;
    float *src = calloc((size_t)target_w * (size_t)target_h * 4, sizeof *src);
    float *low = calloc((size_t)lw * (size_t)lh * 4, sizeof *low);
    float *other = copy_only ? NULL : calloc((size_t)lw * (size_t)lh * 4, sizeof *other);
    if (src == NULL || low == NULL || (!copy_only && other == NULL)) {
        free(src);
        free(low);
        free(other);
        return 0;
    }
    decode_target_rgba(target_rgba, target_w, target_h, linear, src);
    int32_t region[4] = {x0, y0, x1 - x0, y1 - y0};
    downsample_pass(src, target_w, target_h, region, f, low, lw, lh);
    if (!copy_only) {
        blur_pass(low, other, lw, lh, 1.0f / (float)lw, 0.0f, sigma, radius);
        blur_pass(other, low, lw, lh, 0.0f, 1.0f / (float)lh, sigma, radius);
    }
    free(src);
    free(other);
    memcpy(out_take->region, region, sizeof region);
    out_take->width = lw;
    out_take->height = lh;
    out_take->factor = f;
    out_take->sigma = sigma;
    out_take->radius = radius;
    out_take->copy_only = copy_only;
    out_take->linear_light = linear;
    out_take->rgba = low;
    return 1;
}

void umber_ref_take_free(umber_ref_take *take) {
    if (take == NULL) {
        return;
    }
    free(take->rgba);
    memset(take, 0, sizeof *take);
}

umber_ref_height_sample umber_ref_eval_height(const umber_ref_material *mat, const umber_ref_placement *place, float px,
                                              float py) {
    umber_ref_height_sample out = {.sdf = 1e6f, .edge_taper = 1.0f, .dome_jacobian = 1.0f};
    if (mat == NULL || place == NULL || place->box[2] <= 0.0f || place->box[3] <= 0.0f) {
        return out;
    }
    float plx = 0.0f, ply = 0.0f;
    to_local(place, px, py, &plx, &ply);
    float cx = place->box[0] + 0.5f * place->box[2];
    float cy = place->box[1] + 0.5f * place->box[3];
    float hx = 0.5f * place->box[2];
    float hy = 0.5f * place->box[3];
    float rho0 = fminf(hx, hy);
    float lx = plx - cx;
    float ly = ply - cy;
    float d_true = 0.0f;
    float g_true[2] = {0.0f, 0.0f};
    float n_true = 0.0f;
    if (place->waist > 0.0f && place->span > 0.0f) {
        folded_outline_eval(place, place->radii, plx, ply, &d_true, g_true, &n_true);
    } else {
        d_true = rounded_box_sdf(lx, ly, hx, hy, place->radii);
    }
    out.sdf = d_true;
    out.coverage = clampf(0.5f - d_true, 0.0f, 1.0f);
    out.dome_jacobian = rho0 > 0.0f ? 1.0f - 4.0f * mat->refraction * mat->bulge / rho0 : 1.0f;
    eval_rim(mat, place, plx, ply, lx, ly, hx, hy, rho0, d_true, g_true, n_true, &out);
    eval_dome(mat, place, lx, ly, plx, ply, hx, hy, rho0, &out);
    out.height = out.h_rim + out.h_dome;
    out.grad_normal[0] = out.grad_rim[0] + out.grad_dome[0];
    out.grad_normal[1] = out.grad_rim[1] + out.grad_dome[1];
    out.grad_disp[0] = out.disp_rim[0] + out.grad_dome[0];
    out.grad_disp[1] = out.disp_rim[1] + out.grad_dome[1];
    return out;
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

static void cross3(const float a[3], const float b[3], float out[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static float dot3(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static float eval_softbox_vis(const float R[3], const umber_ref_softbox *box, float ax, float ay, float roughness) {
    float shifted[3] = {box->dir[0] - 0.25f * ax, box->dir[1] - 0.25f * ay, box->dir[2]};
    float ldir[3];
    norm3(shifted, ldir);
    float r_hint[3] = {box->right[0], box->right[1], box->right[2]};
    if (dot3(r_hint, r_hint) < 1e-7f) {
        r_hint[0] = fabsf(ldir[0]) < 0.9f ? 1.0f : 0.0f;
        r_hint[1] = fabsf(ldir[0]) < 0.9f ? 0.0f : 1.0f;
        r_hint[2] = 0.0f;
    }
    float proj = dot3(r_hint, ldir);
    float r_ortho[3] = {r_hint[0] - proj * ldir[0], r_hint[1] - proj * ldir[1], r_hint[2] - proj * ldir[2]};
    float lright[3], lup[3];
    norm3(r_ortho, lright);
    cross3(ldir, lright, lup);
    float hx = clampf(box->half_angle_x, 0.01f, 0.49f * REF_PI);
    float hy = clampf(box->half_angle_y, 0.01f, 0.49f * REF_PI);
    float cx = cosf(hx), sx = sinf(hx);
    float cy = cosf(hy), sy = sinf(hy);
    float r_dot_d = dot3(R, ldir);
    float r_dot_r = dot3(R, lright);
    float r_dot_u = dot3(R, lup);
    float d_x = fmaxf(cx * r_dot_r - sx * r_dot_d, -cx * r_dot_r - sx * r_dot_d);
    float d_y = fmaxf(cy * r_dot_u - sy * r_dot_d, -cy * r_dot_u - sy * r_dot_d);
    float rough2 = roughness * roughness;
    float soft = 0.02f + 0.55f * rough2;
    float in_x = smoothstep_range(soft, -soft, d_x);
    float in_y = smoothstep_range(soft, -soft, d_y);
    return in_x * in_y / (1.0f + 2.5f * rough2);
}

void umber_ref_eval_studio(const umber_ref_material *mat, const umber_ref_studio *studio,
                           const umber_ref_placement *place, const float grad[2], float px, float py,
                           float out_rgb[3]) {
    out_rgb[0] = 0.0f;
    out_rgb[1] = 0.0f;
    out_rgb[2] = 0.0f;
    if (mat == NULL || studio == NULL || mat->studio_gain <= 0.0f) {
        return;
    }
    float g[2] = {grad != NULL ? grad[0] : 0.0f, grad != NULL ? grad[1] : 0.0f};
    if (place != NULL && place->turned && mat->light_anchor == UMBER_REF_ANCHOR_SCREEN) {
        local_vec_to_screen(place, g[0], g[1], g);
    }
    float g2 = g[0] * g[0] + g[1] * g[1];
    float inv = 1.0f / (1.0f + g2);
    float R[3] = {-2.0f * g[0] * inv, -2.0f * g[1] * inv, (1.0f - g2) * inv};
    float ax = 0.0f, ay = 0.0f;
    if (place != NULL) {
        if (mat->light_anchor == UMBER_REF_ANCHOR_ELEMENT) {
            float plx = 0.0f, ply = 0.0f;
            to_local(place, px, py, &plx, &ply);
            float cx = place->box[0] + 0.5f * place->box[2];
            float cy = place->box[1] + 0.5f * place->box[3];
            ax = clampf(2.0f * (plx - cx) / fmaxf(place->box[2], 1.0f), -1.0f, 1.0f);
            ay = clampf(2.0f * (ply - cy) / fmaxf(place->box[3], 1.0f), -1.0f, 1.0f);
        } else {
            ax = clampf(2.0f * px / fmaxf(place->viewport[0], 1.0f) - 1.0f, -1.0f, 1.0f);
            ay = clampf(2.0f * py / fmaxf(place->viewport[1], 1.0f) - 1.0f, -1.0f, 1.0f);
        }
    }
    for (int c = 0; c < 3; c++) {
        out_rgb[c] = R[2] >= 0.0f ? lerpf(studio->ambient_horizon[c], studio->ambient_zenith[c], R[2])
                                  : lerpf(studio->ambient_horizon[c], studio->ambient_nadir[c], -R[2]);
    }
    float rough = clampf(mat->roughness, 0.0f, 1.0f);
    uint32_t n = studio->count < UMBER_REF_MAX_SOFTBOXES ? studio->count : UMBER_REF_MAX_SOFTBOXES;
    for (uint32_t i = 0; i < n; i++) {
        float vis = eval_softbox_vis(R, &studio->boxes[i], ax, ay, rough);
        for (int c = 0; c < 3; c++) {
            out_rgb[c] += vis * studio->boxes[i].radiance[c];
        }
    }
    for (int c = 0; c < 3; c++) {
        out_rgb[c] *= mat->studio_gain;
    }
}

static void sample_backdrop_with_smear(const umber_ref_take *take, const float q[2], const float smear[2],
                                       float out[4]) {
    float rx = (float)take->region[0];
    float ry = (float)take->region[1];
    float rw = (float)take->region[2];
    float rh = (float)take->region[3];
    sample_f4(take->rgba, take->width, take->height, (q[0] - rx) / rw, (q[1] - ry) / rh, out);
    if (smear[0] * smear[0] + smear[1] * smear[1] > 0.0f) {
        for (int s = 1; s < 8; s++) {
            float t = (float)s / 7.0f;
            float tap[4];
            sample_f4(take->rgba, take->width, take->height, (q[0] + smear[0] * t - rx) / rw,
                      (q[1] + smear[1] * t - ry) / rh, tap);
            for (int c = 0; c < 4; c++) {
                out[c] += tap[c];
            }
        }
        for (int c = 0; c < 4; c++) {
            out[c] /= 8.0f;
        }
    }
}

static float ig_dither_noise(float px, float py) {
    float fx = floorf(px);
    float fy = floorf(py);
    float dot = fx * 0.06711056f + fy * 0.00583715f;
    float f1 = dot - floorf(dot);
    float p = 52.9829189f * f1;
    return p - floorf(p);
}

static void apply_vivid_straight(float rgb[3], float vivid, bool clamp_hi) {
    float grey = 0.213f * rgb[0] + 0.715f * rgb[1] + 0.072f * rgb[2];
    for (int c = 0; c < 3; c++) {
        float v = grey + (rgb[c] - grey) * (1.0f + vivid);
        rgb[c] = clamp_hi ? clampf(v, 0.0f, 1.0f) : fmaxf(v, 0.0f);
    }
}

static void studio_diffuse_env(const umber_ref_material *mat, const umber_ref_studio *studio, float out[3]) {
    if (studio == NULL || mat->studio_gain <= 0.0f) {
        out[0] = 1.0f;
        out[1] = 1.0f;
        out[2] = 1.0f;
        return;
    }
    for (int c = 0; c < 3; c++) {
        out[c] = 0.5f * (studio->ambient_zenith[c] + studio->ambient_horizon[c]);
    }
    uint32_t n = studio->count < UMBER_REF_MAX_SOFTBOXES ? studio->count : UMBER_REF_MAX_SOFTBOXES;
    for (uint32_t i = 0; i < n; i++) {
        float ldir[3];
        norm3(studio->boxes[i].dir, ldir);
        float ndl = fmaxf(ldir[2], 0.0f);
        float solid =
            clampf((4.0f * studio->boxes[i].half_angle_x * studio->boxes[i].half_angle_y) / REF_PI, 0.0f, 1.0f);
        for (int c = 0; c < 3; c++) {
            out[c] += studio->boxes[i].radiance[c] * ndl * solid;
        }
    }
    for (int c = 0; c < 3; c++) {
        out[c] *= mat->studio_gain;
    }
}

static void eval_exact_srgb_pixel(const umber_ref_material *mat, const umber_ref_studio *studio,
                                  const umber_ref_placement *place, const umber_ref_take *take,
                                  const umber_ref_height_sample *hs, const float tint[4], float px, float py,
                                  float out_src[4], float *out_cover) {
    float disp[2], smear[2];
    local_vec_to_screen(place, mat->refraction * hs->grad_disp[0], mat->refraction * hs->grad_disp[1], disp);
    local_vec_to_screen(place, hs->smear_dir[0], hs->smear_dir[1], smear);
    float q[2] = {px + disp[0], py + disp[1]};
    float sample[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (mat->transmission > 0.0f && !place->force_fallback && take != NULL && take->rgba != NULL) {
        sample_backdrop_with_smear(take, q, smear, sample);
    } else if (mat->transmission > 0.0f && place->force_fallback) {
        float fa = clampf(mat->fallback_colour[3], 0.0f, 1.0f);
        sample[0] = mat->fallback_colour[0] * fa;
        sample[1] = mat->fallback_colour[1] * fa;
        sample[2] = mat->fallback_colour[2] * fa;
        sample[3] = fa;
    }
    float cov = hs->coverage * clampf(place->opacity, 0.0f, 1.0f);
    *out_cover = cov;
    float noise = (ig_dither_noise(px, py) - 0.5f) * mat->dither / 255.0f;
    if ((mat->compat_flags & UMBER_REF_COMPAT_LEGACY_OVER) != 0) {
        float c[3] = {sample[0], sample[1], sample[2]};
        apply_vivid_straight(c, mat->vivid, true);
        for (int k = 0; k < 3; k++) {
            c[k] = lerpf(c[k], tint[k], tint[3]);
        }
        bool has_lin = mat->studio_gain > 0.0f || mat->metallic > 0.0f || mat->emission[3] > 0.0f ||
                       mat->absorption[0] > 0.0f || mat->absorption[1] > 0.0f || mat->absorption[2] > 0.0f;
        if (has_lin) {
            float lstudio[3];
            umber_ref_eval_studio(mat, studio, place, hs->grad_normal, px, py, lstudio);
            float thick = fmaxf(mat->elevation, 0.0f) + fmaxf(hs->height, 0.0f);
            for (int k = 0; k < 3; k++) {
                float cl = srgb_to_linear(c[k]) * expf(-fmaxf(mat->absorption[k], 0.0f) * thick);
                cl += lstudio[k] + srgb_to_linear(mat->emission[k]) * mat->emission[3];
                c[k] = linear_to_srgb(cl);
            }
        }
        for (int k = 0; k < 3; k++) {
            out_src[k] = (c[k] + noise) * cov;
        }
        out_src[3] = cov;
        return;
    }
    float sa = clampf(sample[3], 0.0f, 1.0f);
    float srgb[3] = {sample[0], sample[1], sample[2]};
    if (sa > 1e-6f) {
        float st[3] = {srgb[0] / sa, srgb[1] / sa, srgb[2] / sa};
        apply_vivid_straight(st, mat->vivid, true);
        for (int k = 0; k < 3; k++) {
            srgb[k] = st[k] * sa;
        }
    }
    float ta = clampf(tint[3], 0.0f, 1.0f);
    for (int k = 0; k < 3; k++) {
        srgb[k] = tint[k] * ta + srgb[k] * (1.0f - ta);
    }
    sa = ta + sa * (1.0f - ta);
    for (int k = 0; k < 3; k++) {
        out_src[k] = clampf(srgb[k] + noise * sa, 0.0f, 1.0f);
    }
    out_src[3] = clampf(sa, 0.0f, 1.0f);
}

static void eval_linear_pixel(const umber_ref_material *mat, const umber_ref_studio *studio,
                              const umber_ref_placement *place, const umber_ref_take *take,
                              const umber_ref_height_sample *hs, const float tint[4], float px, float py,
                              float out_src[4], float *out_cover) {
    float cov = hs->coverage * clampf(place->opacity, 0.0f, 1.0f);
    *out_cover = cov;
    float base_lin[3] = {srgb_to_linear(mat->base_colour[0]), srgb_to_linear(mat->base_colour[1]),
                         srgb_to_linear(mat->base_colour[2])};
    float base_a = clampf(mat->base_colour[3], 0.0f, 1.0f);
    float tint_lin[3] = {srgb_to_linear(tint[0]), srgb_to_linear(tint[1]), srgb_to_linear(tint[2])};
    float ta = clampf(tint[3], 0.0f, 1.0f);
    float thick = fmaxf(mat->elevation, 0.0f) + fmaxf(hs->height, 0.0f);
    float atten[3] = {expf(-fmaxf(mat->absorption[0], 0.0f) * thick), expf(-fmaxf(mat->absorption[1], 0.0f) * thick),
                      expf(-fmaxf(mat->absorption[2], 0.0f) * thick)};
    float diff_env[3];
    studio_diffuse_env(mat, studio, diff_env);
    float body_rgb[3] = {base_lin[0] * diff_env[0] * base_a, base_lin[1] * diff_env[1] * base_a,
                         base_lin[2] * diff_env[2] * base_a};
    float body_a = base_a;
    float trans = clampf(mat->transmission, 0.0f, 1.0f);
    if (trans > 0.0f) {
        float trgb[3] = {0.0f, 0.0f, 0.0f};
        float tra = 0.0f;
        if (!place->force_fallback && take != NULL && take->rgba != NULL) {
            float disp[2], smear[2], sample[4];
            local_vec_to_screen(place, mat->refraction * hs->grad_disp[0], mat->refraction * hs->grad_disp[1], disp);
            local_vec_to_screen(place, hs->smear_dir[0], hs->smear_dir[1], smear);
            float q[2] = {px + disp[0], py + disp[1]};
            sample_backdrop_with_smear(take, q, smear, sample);
            tra = clampf(sample[3], 0.0f, 1.0f);
            if (tra > 1e-6f) {
                float st[3] = {sample[0] / tra, sample[1] / tra, sample[2] / tra};
                apply_vivid_straight(st, mat->vivid, false);
                for (int k = 0; k < 3; k++) {
                    trgb[k] = st[k] * atten[k] * tra;
                }
            }
            for (int k = 0; k < 3; k++) {
                trgb[k] = tint_lin[k] * ta + trgb[k] * (1.0f - ta);
            }
            tra = ta + tra * (1.0f - ta);
        } else {
            tra = clampf(mat->fallback_colour[3], 0.0f, 1.0f);
            for (int k = 0; k < 3; k++) {
                trgb[k] = srgb_to_linear(mat->fallback_colour[k]) * atten[k] * tra;
            }
        }
        for (int k = 0; k < 3; k++) {
            body_rgb[k] = lerpf(body_rgb[k], trgb[k], trans);
        }
        body_a = lerpf(body_a, tra, trans);
    }
    float g2 = hs->grad_normal[0] * hs->grad_normal[0] + hs->grad_normal[1] * hs->grad_normal[1];
    float cos_th = 1.0f / sqrtf(1.0f + g2);
    float one_m = 1.0f - cos_th;
    float schlick = one_m * one_m * one_m * one_m * one_m;
    float ior = fmaxf(mat->ior, 1.0f);
    float f0_ratio = (ior - 1.0f) / (ior + 1.0f);
    float f0_d = f0_ratio * f0_ratio;
    float f_d = f0_d + (1.0f - f0_d) * schlick;
    float metal = clampf(mat->metallic, 0.0f, 1.0f);
    float lstudio[3];
    umber_ref_eval_studio(mat, studio, place, hs->grad_normal, px, py, lstudio);
    float em_str = fmaxf(mat->emission[3], 0.0f);
    float srgb_lin[3];
    for (int k = 0; k < 3; k++) {
        float f_m = base_lin[k] + (1.0f - base_lin[k]) * schlick;
        float f_eff = lerpf(f_d, f_m, metal);
        float em_k = srgb_to_linear(mat->emission[k]) * em_str;
        srgb_lin[k] = body_rgb[k] * (1.0f - metal) * (1.0f - f_d) + f_eff * lstudio[k] + em_k;
    }
    float spec_a = mat->studio_gain > 0.0f ? clampf(f_d, 0.0f, 1.0f) : 0.0f;
    float sa = clampf(body_a + (1.0f - body_a) * fmaxf(fmaxf(spec_a, metal), clampf(em_str, 0.0f, 1.0f)), 0.0f, 1.0f);
    float noise = (ig_dither_noise(px, py) - 0.5f) * mat->dither / 255.0f;
    for (int k = 0; k < 3; k++) {
        float enc = sa > 1e-6f ? linear_to_srgb(srgb_lin[k] / sa) * sa : 0.0f;
        out_src[k] = clampf(enc + noise * sa, 0.0f, 1.0f);
    }
    out_src[3] = sa;
}

void umber_ref_eval_pixel(const umber_ref_material *mat, const umber_ref_studio *studio,
                          const umber_ref_placement *place, const umber_ref_take *take, float px, float py,
                          float out_src[4], float *out_cover) {
    float dummy_cov = 0.0f;
    if (out_cover == NULL) {
        out_cover = &dummy_cov;
    }
    if (out_src == NULL) {
        return;
    }
    out_src[0] = out_src[1] = out_src[2] = out_src[3] = 0.0f;
    *out_cover = 0.0f;
    if (mat == NULL || place == NULL) {
        return;
    }
    umber_ref_height_sample hs = umber_ref_eval_height(mat, place, px, py);
    if (hs.coverage <= 0.0f || place->opacity <= 0.0f) {
        return;
    }
    const float *tint = place->has_tint_override ? place->tint_override : mat->tint;
    if (mat->frost_space == UMBER_REF_FROST_EXACT) {
        eval_exact_srgb_pixel(mat, studio, place, take, &hs, tint, px, py, out_src, out_cover);
    } else {
        eval_linear_pixel(mat, studio, place, take, &hs, tint, px, py, out_src, out_cover);
    }
}

static void blend_over_u8(uint8_t *px, const float src[4]) {
    uint8_t sq[4] = {to_u8(src[0]), to_u8(src[1]), to_u8(src[2]), to_u8(src[3])};
    unsigned inv = 255u - (unsigned)sq[3];
    for (int c = 0; c < 4; c++) {
        unsigned v = (unsigned)sq[c] + ((unsigned)px[c] * inv + 127u) / 255u;
        px[c] = v > 255u ? 255u : (uint8_t)v;
    }
}

static void blend_replace_u8(uint8_t *px, const float src[4], float cover) {
    float dst[4] = {(float)px[0] / 255.0f, (float)px[1] / 255.0f, (float)px[2] / 255.0f, (float)px[3] / 255.0f};
    float inv = 1.0f - clampf(cover, 0.0f, 1.0f);
    for (int c = 0; c < 4; c++) {
        px[c] = to_u8(cover * src[c] + inv * dst[c]);
    }
}

static void composite_elevation_shadow(uint8_t *dst, int w, int h, const umber_ref_material *mat,
                                       const umber_ref_studio *studio, const umber_ref_placement *place) {
    if (mat->elevation <= 0.0f || studio == NULL || studio->shadow_alpha <= 0.0f || place->opacity <= 0.0f) {
        return;
    }
    float ox = studio->shadow_dir[0] * mat->elevation;
    float oy = studio->shadow_dir[1] * mat->elevation;
    float blur = fmaxf(studio->shadow_blur_scale * mat->elevation, 1.0f);
    float denom = blur * 0.5f * REF_SQRT2;
    float sa_base = clampf(studio->shadow_alpha * place->opacity, 0.0f, 1.0f);
    float cx = place->box[0] + 0.5f * place->box[2];
    float cy = place->box[1] + 0.5f * place->box[3];
    float hx = 0.5f * place->box[2];
    float hy = 0.5f * place->box[3];
    bool folded = place->waist > 0.0f && place->span > 0.0f;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            float plx = 0.0f, ply = 0.0f;
            to_local(place, (float)x + 0.5f - ox, (float)y + 0.5f - oy, &plx, &ply);
            float d = 0.0f;
            if (folded) {
                float g[2], n = 0.0f;
                folded_outline_eval(place, place->radii, plx, ply, &d, g, &n);
            } else {
                d = rounded_box_sdf(plx - cx, ply - cy, hx, hy, place->radii);
            }
            float cov = clampf(0.5f - 0.5f * erf_approx(d / denom), 0.0f, 1.0f);
            float a = sa_base * cov;
            if (a > 1e-5f) {
                float src[4] = {0.0f, 0.0f, 0.0f, a};
                blend_over_u8(&dst[(size_t)(y * w + x) * 4], src);
            }
        }
    }
}

static void composite_emission_glow(uint8_t *dst, int w, int h, const umber_ref_material *mat,
                                    const umber_ref_placement *place) {
    float em_str = fmaxf(mat->emission[3], 0.0f);
    if (mat->emission_glow <= 0.0f || em_str <= 0.0f || place->opacity <= 0.0f) {
        return;
    }
    float em_rgb[3] = {srgb_to_linear(mat->emission[0]) * em_str, srgb_to_linear(mat->emission[1]) * em_str,
                       srgb_to_linear(mat->emission[2]) * em_str};
    if (em_rgb[0] + em_rgb[1] + em_rgb[2] <= 0.0f) {
        return;
    }
    float denom = mat->emission_glow * 0.5f * REF_SQRT2;
    float cx = place->box[0] + 0.5f * place->box[2];
    float cy = place->box[1] + 0.5f * place->box[3];
    float hx = 0.5f * place->box[2];
    float hy = 0.5f * place->box[3];
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            float plx = 0.0f, ply = 0.0f;
            to_local(place, (float)x + 0.5f, (float)y + 0.5f, &plx, &ply);
            float d = rounded_box_sdf(plx - cx, ply - cy, hx, hy, place->radii);
            float cov = clampf(0.5f - 0.5f * erf_approx(d / denom), 0.0f, 1.0f) * place->opacity;
            if (cov <= 1e-5f) {
                continue;
            }
            uint8_t *px = &dst[(size_t)(y * w + x) * 4];
            for (int c = 0; c < 3; c++) {
                float add_srgb = linear_to_srgb(em_rgb[c] * cov);
                px[c] = to_u8((float)px[c] / 255.0f + add_srgb);
            }
        }
    }
}

static void composite_rim_light(uint8_t *dst, int w, int h, const umber_ref_material *mat,
                                const umber_ref_placement *place) {
    if (mat->rim_light_width <= 0.0f || place->opacity <= 0.0f) {
        return;
    }
    const float *c0 = place->has_rim_light_override ? place->rim_light_colour_override : mat->rim_light_colour;
    const float *c1 = place->has_rim_light_override ? place->rim_light_colour2_override : mat->rim_light_colour2;
    if (c0[3] <= 0.0f && c1[3] <= 0.0f) {
        return;
    }
    float angle = place->has_rim_light_override ? place->rim_light_angle_override : mat->rim_light_angle;
    float ux = cosf(angle * REF_PI / 180.0f);
    float uy = sinf(angle * REF_PI / 180.0f);
    bool screen_anchor =
        mat->light_anchor == UMBER_REF_ANCHOR_SCREEN && mat->frost_space != UMBER_REF_FROST_EXACT && !place->turned;
    float ref_w = screen_anchor ? fmaxf(place->viewport[0], 1.0f) : place->box[2];
    float ref_h = screen_anchor ? fmaxf(place->viewport[1], 1.0f) : place->box[3];
    float ref_cx = screen_anchor ? 0.5f * ref_w : place->box[0] + 0.5f * place->box[2];
    float ref_cy = screen_anchor ? 0.5f * ref_h : place->box[1] + 0.5f * place->box[3];
    float len = fabsf(ref_w * ux) + fabsf(ref_h * uy);
    float dx = len > 0.0f ? ux / len : 0.0f;
    float dy = len > 0.0f ? uy / len : 0.0f;
    float tail = clampf(mat->rim_light_tail, 0.0f, 1.0f);
    float thick = fminf(place->box[2], place->box[3]);
    bool folded = place->waist > 0.0f && place->span > 0.0f;
    float cx = place->box[0] + 0.5f * place->box[2];
    float cy = place->box[1] + 0.5f * place->box[3];
    float hx = 0.5f * place->box[2];
    float hy = 0.5f * place->box[3];
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            float sx = (float)x + 0.5f;
            float sy = (float)y + 0.5f;
            float plx = 0.0f, ply = 0.0f;
            to_local(place, sx, sy, &plx, &ply);
            float d = 0.0f;
            if (folded) {
                float g[2], n = 0.0f;
                folded_outline_eval(place, place->radii, plx, ply, &d, g, &n);
            } else {
                d = rounded_box_sdf(plx - cx, ply - cy, hx, hy, place->radii);
            }
            float cov = band_cover(-d, thick, mat->rim_light_width);
            if (cov <= 0.0f) {
                continue;
            }
            float rx = (screen_anchor ? sx : plx) - ref_cx;
            float ry = (screen_anchor ? sy : ply) - ref_cy;
            float t = clampf(rx * dx + ry * dy + 0.5f, 0.0f, 1.0f);
            float lo = clampf(t / 0.38f, 0.0f, 1.0f);
            float hi = clampf((t - 0.62f) / 0.38f, 0.0f, 1.0f);
            float col[4];
            for (int k = 0; k < 4; k++) {
                col[k] = lerpf(lerpf(c0[k], c1[k], lo), lerpf(c1[k], c0[k], tail), hi);
            }
            float a = col[3] * cov * place->opacity;
            float premul[4] = {col[0] * a, col[1] * a, col[2] * a, a};
            blend_over_u8(&dst[(size_t)(y * w + x) * 4], premul);
        }
    }
}

int umber_ref_composite_rgba8(uint8_t *dst_rgba, int width, int height, const uint8_t *backdrop_rgba,
                              const umber_ref_material *mat, const umber_ref_studio *studio,
                              const umber_ref_placement *place, bool reduced_blur) {
    if (dst_rgba == NULL || width <= 0 || height <= 0 || mat == NULL || place == NULL) {
        return 0;
    }
    umber_ref_take take = {0};
    bool needs_take = mat->transmission > 0.0f && !place->force_fallback;
    if (needs_take) {
        const uint8_t *src_bg = backdrop_rgba != NULL ? backdrop_rgba : dst_rgba;
        if (!umber_ref_take_filter(src_bg, width, height, mat, place, reduced_blur, &take)) {
            return 0;
        }
    }
    composite_elevation_shadow(dst_rgba, width, height, mat, studio, place);
    composite_emission_glow(dst_rgba, width, height, mat, place);
    bool legacy_over = (mat->compat_flags & UMBER_REF_COMPAT_LEGACY_OVER) != 0;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            float src[4], cov = 0.0f;
            umber_ref_eval_pixel(mat, studio, place, needs_take ? &take : NULL, (float)x + 0.5f, (float)y + 0.5f, src,
                                 &cov);
            if (cov <= 0.0f) {
                continue;
            }
            uint8_t *px = &dst_rgba[(size_t)(y * width + x) * 4];
            if (legacy_over) {
                blend_over_u8(px, src);
            } else {
                blend_replace_u8(px, src, cov);
            }
        }
    }
    composite_rim_light(dst_rgba, width, height, mat, place);
    umber_ref_take_free(&take);
    return 1;
}
