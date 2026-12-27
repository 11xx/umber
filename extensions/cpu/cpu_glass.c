/* CPU glass: backdrop storage, filtered backdrop takes, the lens and transmissive material model, cached tiles. */
#define _POSIX_C_SOURCE 200809L
#include "cpu.h"
#include "cpu_glass.h"
#include "cpu_internal.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const size_t GLASS_CACHE_BUDGET = (size_t)48 << 20;

enum {
    GLASS_MAX_DEPTH = 6,
    GLASS_MAX_FACTOR = 16,
    GLASS_ALIGN = 32,
};

static uint64_t glass_now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

static float clamp01(float v) {
    return isfinite(v) ? cpu_clampf(v, 0.0f, 1.0f) : 0.0f;
}

static float nonneg(float v) {
    return isfinite(v) && v > 0.0f ? v : 0.0f;
}

static float finite_or(float v, float d) {
    return isfinite(v) ? v : d;
}

static uint64_t hash_bytes(uint64_t h, const void *data, size_t n) {
    const uint8_t *p = data;
    for (size_t i = 0u; i < n; i++) {
        h ^= p[i];
        h *= UINT64_C(0x100000001b3);
    }
    return h;
}

static uint64_t hash_u64(uint64_t h, uint64_t v) {
    return hash_bytes(h, &v, sizeof v);
}

static const uint64_t HASH_SEED = UINT64_C(0xcbf29ce484222325);

static void build_luts(cpu_glass_state *g) {
    for (int i = 0; i < 256; i++) {
        g->s2l_u8[i] = umber_cpu_priv_srgb_to_linear((float)i / 255.0f);
    }
    for (int i = 0; i <= GLASS_LUT; i++) {
        float x = (float)i / (float)GLASS_LUT;
        g->s2l[i] = umber_cpu_priv_srgb_to_linear(x);
        g->l2s[i] = umber_cpu_priv_linear_to_srgb(x);
    }
}

static cpu_glass_state *glass_state(umber_cpu *c) {
    if (c->glass == NULL) {
        c->glass = calloc(1u, sizeof *c->glass);
        if (c->glass != NULL) {
            build_luts(c->glass);
        }
    }
    return c->glass;
}

static void free_take(glass_take *t) {
    free(t->body.rgba);
    free(t->rim.rgba);
    memset(t, 0, sizeof *t);
}

static void free_layer(glass_layer *l) {
    free(l->s);
    free(l->cov);
    free(l->rim);
    free(l->solid);
    free(l->kind);
    free(l->tile_ok);
    memset(l, 0, sizeof *l);
}

static void free_geom(glass_geom *gm) {
    free(gm->px);
    memset(gm, 0, sizeof *gm);
}

static void drop_caches(cpu_glass_state *g) {
    for (int i = 0; i < GLASS_TAKES; i++) {
        free_take(&g->takes[i]);
    }
    for (int i = 0; i < GLASS_LAYERS; i++) {
        free_layer(&g->layers[i]);
    }
    for (int i = 0; i < GLASS_GEOMS; i++) {
        free_geom(&g->geoms[i]);
    }
}

void umber_cpu_priv_glass_free(umber_cpu *c) {
    if (c == NULL || c->glass == NULL) {
        return;
    }
    drop_caches(c->glass);
    free(c->glass->backdrop);
    free(c->glass);
    c->glass = NULL;
}

static void unpack_backdrop_row(const uint8_t *src, umber_cpu_format fmt, int w, uint8_t *dst) {
    for (int x = 0; x < w; x++, src += 4, dst += 4) {
        if (fmt == UMBER_CPU_FORMAT_RGBA8) {
            uint32_t a = src[3];
            for (int k = 0; k < 3; k++) {
                dst[k] = (uint8_t)(((uint32_t)src[k] * a + 127u) / 255u);
            }
            dst[3] = (uint8_t)a;
            continue;
        }
        uint32_t px = 0u;
        memcpy(&px, src, 4u);
        dst[0] = (uint8_t)((px >> 16) & 0xFFu);
        dst[1] = (uint8_t)((px >> 8) & 0xFFu);
        dst[2] = (uint8_t)(px & 0xFFu);
        dst[3] = fmt == UMBER_CPU_FORMAT_XRGB8888 ? 255u : (uint8_t)(px >> 24);
        if (fmt == UMBER_CPU_FORMAT_ARGB8888) {
            for (int k = 0; k < 3; k++) {
                dst[k] = dst[k] > dst[3] ? dst[3] : dst[k];
            }
        }
    }
}

static bool backdrop_valid(const umber_cpu_backdrop *b) {
    if (b->pixels == NULL) {
        return b->width == 0 && b->height == 0;
    }
    if (b->width <= 0 || b->height <= 0 || (size_t)b->width > SIZE_MAX / 4u || b->stride < (size_t)b->width * 4u ||
        (size_t)b->height > SIZE_MAX / b->stride) {
        return false;
    }
    if ((int64_t)b->x + b->width > INT32_MAX || (int64_t)b->y + b->height > INT32_MAX) {
        return false;
    }
    return b->format == UMBER_CPU_FORMAT_RGBA8 || b->format == UMBER_CPU_FORMAT_ARGB8888 ||
           b->format == UMBER_CPU_FORMAT_XRGB8888;
}

bool umber_cpu_set_backdrop(umber_cpu *c, const umber_cpu_backdrop *backdrop) {
    if (c == NULL) {
        return false;
    }
    if (c->glass != NULL) {
        drop_caches(c->glass);
        free(c->glass->backdrop);
        c->glass->backdrop = NULL;
        c->glass->has_backdrop = false;
        c->glass->bw = c->glass->bh = 0;
    }
    if (backdrop == NULL) {
        return true;
    }
    if (!backdrop_valid(backdrop)) {
        return false;
    }
    cpu_glass_state *g = glass_state(c);
    if (g == NULL) {
        return false;
    }
    if (backdrop->pixels != NULL) {
        g->backdrop = malloc((size_t)backdrop->width * (size_t)backdrop->height * 4u);
        if (g->backdrop == NULL) {
            return false;
        }
        for (int y = 0; y < backdrop->height; y++) {
            unpack_backdrop_row(backdrop->pixels + (size_t)y * backdrop->stride, backdrop->format, backdrop->width,
                                g->backdrop + (size_t)y * (size_t)backdrop->width * 4u);
        }
        g->bw = backdrop->width;
        g->bh = backdrop->height;
    }
    g->bx = backdrop->x;
    g->by = backdrop->y;
    g->has_backdrop = true;
    g->generation++;
    return true;
}

bool umber_cpu_has_backdrop(const umber_cpu *c) {
    return c != NULL && c->glass != NULL && c->glass->has_backdrop;
}

static size_t cache_bytes(const cpu_glass_state *g) {
    size_t total = (size_t)g->bw * (size_t)g->bh * 4u;
    for (int i = 0; i < GLASS_TAKES; i++) {
        total += g->takes[i].bytes;
    }
    for (int i = 0; i < GLASS_LAYERS; i++) {
        total += g->layers[i].bytes;
    }
    for (int i = 0; i < GLASS_GEOMS; i++) {
        total += g->geoms[i].bytes;
    }
    return total;
}

void umber_cpu_glass_stats_get(const umber_cpu *c, umber_cpu_glass_stats *out) {
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof *out);
    if (c == NULL || c->glass == NULL) {
        return;
    }
    *out = c->glass->stats;
    out->cache_bytes = cache_bytes(c->glass);
}

static void lens_params(const umber_lens *lens, const umber_command *cmd, glass_params *p, float *opacity) {
    memset(p, 0, sizeof *p);
    float band = nonneg(lens->band);
    bool rim = band > 0.0f;
    float curve = rim ? clamp01(lens->rim_curve) : 0.0f;
    p->transmission = 1.0f;
    p->frost = nonneg(lens->deviation);
    p->refraction = rim ? -finite_or(lens->reach, 0.0f) : 0.0f;
    p->ior = 1.0f;
    p->rim_band = band;
    p->rim_curve = curve;
    p->edge_gain = curve;
    p->rim_scatter = rim ? nonneg(lens->scatter) : 0.0f;
    p->vivid = finite_or(lens->vivid, 0.0f);
    for (int k = 0; k < 4; k++) {
        p->tint[k] = clamp01(lens->tint[k]);
    }
    p->roughness = 0.15f;
    p->base[0] = p->base[1] = p->base[2] = p->base[3] = 1.0f;
    p->flags = GLASS_LEGACY | GLASS_EXACT | GLASS_ANCHOR_ELEMENT | GLASS_MITRED;
    *opacity = clamp01(lens->opacity);
    (void)cmd;
}

static void material_colours(const umber_material *m, const umber_material_placement *pl, glass_params *p) {
    bool tint_o = (pl->flags & UMBER_MATERIAL_FLAG_TINT_OVERRIDE) != 0u;
    bool rim_o = (pl->flags & UMBER_MATERIAL_FLAG_RIM_LIGHT_OVERRIDE) != 0u;
    for (int k = 0; k < 4; k++) {
        p->base[k] = clamp01(m->base_colour[k]);
        p->tint[k] = clamp01(tint_o ? pl->tint[k] : m->tint[k]);
        p->rim_c0[k] = clamp01(rim_o ? pl->rim_light_colour[k] : m->rim_light_colour[k]);
        p->rim_c1[k] = clamp01(rim_o ? pl->rim_light_colour2[k] : m->rim_light_colour2[k]);
        p->emission[k] = k < 3 ? clamp01(m->emission[k]) : nonneg(m->emission[3]);
        p->absorption[k] = k < 3 ? nonneg(m->absorption[k]) : 0.0f;
    }
    p->rim_angle = finite_or(rim_o ? pl->rim_light_angle : m->rim_light_angle, 0.0f);
}

static void material_params(const umber_material *m, const umber_material_placement *pl, glass_params *p,
                            float *opacity) {
    memset(p, 0, sizeof *p);
    material_colours(m, pl, p);
    p->metallic = clamp01(m->metallic);
    p->roughness = isfinite(m->roughness) ? cpu_clampf(m->roughness, 0.0f, 1.0f) : 0.15f;
    p->transmission = clamp01(m->transmission);
    p->frost = nonneg(m->frost);
    p->refraction = finite_or(m->refraction, 0.0f);
    p->ior = isfinite(m->ior) && m->ior > 0.0f ? m->ior : 1.5f;
    p->rim_band = nonneg(m->rim_band);
    p->rim_curve = clamp01(m->rim_curve);
    p->edge_gain = clamp01(m->edge_gain);
    p->rim_scatter = nonneg(m->rim_scatter);
    p->rim_softness = nonneg(m->rim_softness);
    p->vivid = finite_or(m->vivid, 0.0f);
    p->rim_width = nonneg(m->rim_light_width);
    p->rim_tail = clamp01(m->rim_light_tail);
    p->studio_gain = nonneg(m->studio_gain);
    p->elevation = nonneg(m->elevation);
    p->bulge = finite_or(m->bulge, 0.0f);
    bool exact = m->frost_space == UMBER_FROST_EXACT || (m->flags & UMBER_MATERIAL_FLAG_EXACT) != 0u;
    bool element = m->light_anchor == UMBER_ANCHOR_ELEMENT || (m->flags & UMBER_MATERIAL_FLAG_ANCHOR_ELEMENT) != 0u;
    p->flags = (exact ? GLASS_EXACT : 0u) | (element ? GLASS_ANCHOR_ELEMENT : 0u) |
               ((m->flags & UMBER_MATERIAL_FLAG_MITRED_CORNERS) != 0u ? GLASS_MITRED : 0u);
    *opacity = clamp01(pl->opacity);
}

static bool fold_active(float fold, float waist, float span) {
    return isfinite(fold) && isfinite(waist) && isfinite(span) && waist > 0.0f && span > 0.0f;
}

static bool resolve_glass(const umber_frame *frame, const umber_command *cmd, glass_params *p, float *opacity,
                          glass_source *src) {
    if (!isfinite(cmd->x) || !isfinite(cmd->y) || !isfinite(cmd->w) || !isfinite(cmd->h) || cmd->w <= 0.0f ||
        cmd->h <= 0.0f) {
        return false;
    }
    if (cmd->kind == UMBER_LENS) {
        if (frame->lenses == NULL || cmd->ref >= frame->lens_count) {
            return false;
        }
        const umber_lens *lens = &frame->lenses[cmd->ref];
        if (fold_active(lens->fold, lens->waist, lens->span)) {
            return false;
        }
        lens_params(lens, cmd, p, opacity);
        *src = (glass_source){.backdrop = lens->backdrop, .sources = lens->reflect_sources};
    } else if (cmd->kind == UMBER_MATERIAL) {
        if (frame->placements == NULL || cmd->ref >= frame->placement_count) {
            return false;
        }
        const umber_material_placement *pl = &frame->placements[cmd->ref];
        if (frame->materials == NULL || pl->material >= frame->material_count ||
            fold_active(pl->fold, pl->waist, pl->span)) {
            return false;
        }
        material_params(&frame->materials[pl->material], pl, p, opacity);
        if (p->transmission <= 0.0f) {
            return false;
        }
        *src = (glass_source){.backdrop = pl->backdrop, .sources = pl->reflect_sources};
    } else {
        return false;
    }
    p->box[0] = cmd->x;
    p->box[1] = cmd->y;
    p->box[2] = cmd->w;
    p->box[3] = cmd->h;
    for (int k = 0; k < 4; k++) {
        p->radii[k] = isfinite(cmd->radii[k]) && cmd->radii[k] > 0.0f ? cmd->radii[k] : 0.0f;
    }
    p->dither = 1.0f;
    src->screen = src->backdrop == UMBER_BACKDROP_SCREEN;
    return true;
}

bool umber_cpu_priv_glass_ready(const umber_cpu *c, const umber_frame *frame, const umber_command *cmd,
                                uint32_t depth) {
    if (!umber_cpu_has_backdrop(c) || depth >= GLASS_MAX_DEPTH) {
        return false;
    }
    glass_params p;
    float opacity = 0.0f;
    glass_source src;
    if (!resolve_glass(frame, cmd, &p, &opacity, &src) || opacity <= 0.0f) {
        return false;
    }
    uint32_t index = (uint32_t)(cmd - frame->commands);
    return src.screen || src.backdrop <= index;
}

static uint64_t hash_command(const umber_cpu *c, const umber_frame *frame, const umber_command *cmd, uint64_t h,
                             uint32_t *uses) {
    h = hash_bytes(h, &cmd->kind, sizeof cmd->kind);
    h = hash_bytes(h, &cmd->x, sizeof(float) * 8u);
    h = hash_bytes(h, &cmd->colour, sizeof(uint32_t) * 2u);
    h = hash_bytes(h, cmd->p, sizeof cmd->p);
    h = hash_bytes(h, &cmd->ref, sizeof(uint32_t) * 2u);
    h = hash_bytes(h, &cmd->plane, sizeof cmd->plane);
    h = hash_bytes(h, &cmd->reflect, sizeof cmd->reflect);
    if (cmd->clip > 0u && frame->clips != NULL && (uint32_t)cmd->clip <= frame->clip_count) {
        h = hash_bytes(h, &frame->clips[((size_t)cmd->clip - 1u) * 4u], sizeof(int32_t) * 4u);
    }
    if (cmd->kind == UMBER_TEXT && cmd->text != NULL) {
        h = hash_bytes(h, cmd->text, cmd->length);
        *uses |= 1u;
    } else if (cmd->kind == UMBER_IMAGE) {
        *uses |= 2u;
    } else if (cmd->kind == UMBER_LENS && frame->lenses != NULL && cmd->ref < frame->lens_count) {
        h = hash_bytes(h, &frame->lenses[cmd->ref], sizeof(umber_lens));
    } else if (cmd->kind == UMBER_MATERIAL && frame->placements != NULL && cmd->ref < frame->placement_count) {
        const umber_material_placement *pl = &frame->placements[cmd->ref];
        h = hash_bytes(h, pl, sizeof *pl);
        if (frame->materials != NULL && pl->material < frame->material_count) {
            h = hash_bytes(h, &frame->materials[pl->material], sizeof(umber_material));
        }
        *uses |= 4u;
    }
    (void)c;
    return h;
}

static bool scope_member_of(const cpu_draw_scope *scope, const umber_command *cmd) {
    return !scope->screen || (cmd->plane < scope->plane_limit && cmd->reflect < 32u &&
                              (scope->sources == 0u || (scope->sources & (UINT32_C(1) << cmd->reflect)) != 0u));
}

static uint64_t hash_span_owner(const umber_cpu *c, const umber_frame *frame, const umber_command *cmd,
                                const cpu_draw_scope *scope, uint64_t h) {
    uint32_t fallbacks = 0u;
    uint32_t trans = 0u;
    if (cmd->kind == UMBER_LENS && frame->lenses != NULL && cmd->ref < frame->lens_count) {
        fallbacks = frame->lenses[cmd->ref].fallbacks;
    } else if (cmd->kind == UMBER_MATERIAL && frame->placements != NULL && cmd->ref < frame->placement_count) {
        const umber_material_placement *pl = &frame->placements[cmd->ref];
        fallbacks = pl->fallbacks;
        trans = frame->materials != NULL && pl->material < frame->material_count &&
                isfinite(frame->materials[pl->material].transmission) &&
                frame->materials[pl->material].transmission > 0.0f;
    }
    uint32_t ready = umber_cpu_priv_glass_ready(c, frame, cmd, scope->depth) ? 1u : 0u;
    h = hash_bytes(h, &cmd->kind, sizeof cmd->kind);
    return hash_u64(h, ((uint64_t)fallbacks << 2) | (trans << 1) | ready);
}

static uint64_t hash_scope(const umber_cpu *c, const umber_frame *frame, const cpu_draw_scope *scope) {
    uint64_t h = hash_u64(HASH_SEED, frame->clear);
    uint32_t uses = 0u;
    uint32_t end = scope->end < frame->count ? scope->end : frame->count;
    for (uint32_t i = 0u; i < end; i++) {
        const umber_command *cmd = &frame->commands[i];
        bool member = cmd->kind == UMBER_TURN || scope_member_of(scope, cmd);
        bool owner = cmd->kind == UMBER_LENS || cmd->kind == UMBER_MATERIAL;
        if (!member && !owner) {
            continue;
        }
        h = hash_u64(h, i);
        h = member ? hash_command(c, frame, cmd, h, &uses) : hash_span_owner(c, frame, cmd, scope, h);
    }
    if (uses & 1u) {
        h = hash_bytes(h, &c->text_optics, sizeof c->text_optics);
        h = hash_u64(h, c->text_quarter ? 1u : 0u);
    }
    if (uses & 2u) {
        h = hash_u64(h, c->image_generation);
    }
    if ((uses & 4u) && frame->studio != NULL) {
        h = hash_bytes(h, frame->studio, sizeof *frame->studio);
    }
    h = hash_u64(h, ((uint64_t)scope->sources << 32) | ((uint64_t)scope->plane_limit << 1) | (scope->screen ? 1u : 0u));
    return h;
}

static void kernel_params(double dev, int *out_f, float *out_sigma, int *out_r) {
    int f = 1;
    while (f * 2 <= GLASS_MAX_FACTOR && f * 2 <= dev / 2.5) {
        f *= 2;
    }
    double left = dev * dev / ((double)f * f) - (f > 1 ? 1.0 / 3.0 : 0.0);
    *out_f = f;
    *out_sigma = (float)sqrt(fmax(left, 0.25));
    *out_r = (int)(ceilf(3.5f * (*out_sigma)) + 0.5f);
}

static float rim_reads_legacy(const glass_params *p) {
    if (p->rim_band <= 0.0f) {
        return 0.0f;
    }
    float reach = -p->refraction;
    float thick = fminf(p->box[2], p->box[3]);
    float most = fmaxf(reach, 0.0f);
    float deepest = fminf(p->rim_band, thick * 0.5f);
    for (int i = 0; i <= 64; i++) {
        float d = deepest * (float)i / 64.0f;
        float k = 1.0f - d / p->rim_band;
        most = fmaxf(most, -reach * k * k + p->rim_scatter * k + d - thick);
    }
    return ceilf(most);
}

/* Farthest a rim that reads inward carries past the opposite side of its glass. */
static double inward_overshoot(const glass_params *p, double band) {
    double thick = fmin((double)p->box[2], (double)p->box[3]);
    double most = 0.0;
    for (int i = 0; i <= 64; i++) {
        double d = band * (double)i / 64.0;
        double k = 1.0 - d / band;
        most = fmax(most, (double)p->refraction * k * k + (double)p->rim_scatter * k + d - thick);
    }
    return most + 1.0;
}

/* Reads beyond the glass box (MARGIN) and, from any one pixel, in any direction (REACH). */
typedef struct glass_reads {
    float margin;
    float reach;
} glass_reads;

static glass_reads displacement_reads(const glass_params *p, float softness) {
    double rho0 = 0.5 * fmin((double)p->box[2], (double)p->box[3]);
    double band_eff = fmin((double)p->rim_band, rho0);
    bool tight = false;
    if (band_eff > 0.0 && (p->flags & GLASS_MITRED) == 0u) {
        for (int k = 0; k < 4; k++) {
            tight = tight || fmin((double)p->radii[k], rho0) < band_eff;
        }
    }
    double ref = fabs((double)p->refraction);
    double rim = 0.0;
    double outward = 0.0;
    double soft = 3.5 * (double)softness;
    if (p->rim_band > 0.0f) {
        rim = tight ? 1.70 * ref + 1.35 * p->rim_scatter : ref + p->rim_scatter;
        bool inward = !tight && band_eff > 0.0 && p->refraction > 0.0f && p->bulge == 0.0f;
        outward = inward ? fmin(rim, inward_overshoot(p, band_eff)) : rim;
        rim += soft;
        outward += soft;
    }
    double dome = p->bulge != 0.0f && rho0 > 0.0 ? 1.53960071783900203869 * fabs((double)p->bulge) : 0.0;
    glass_reads out = {
        .margin = (float)ceil(outward + ref * dome),
        .reach = (float)ceil(rim + ref * dome),
    };
    if (p->flags & GLASS_LEGACY) {
        out.margin = fmaxf(out.margin, rim_reads_legacy(p));
        out.reach = fmaxf(out.reach, out.margin);
    }
    return out;
}

static int32_t align_down(double v, int a) {
    return (int32_t)floor(v / (double)a) * a;
}

static int32_t align_up(double v, int a) {
    return (int32_t)ceil(v / (double)a) * a;
}

/* VISIBLE is the part of the glass that can be drawn, as x0, y0, x1, y1. */
static void plan_take(const glass_params *p, const int32_t u[4], const int visible[4], double dev, glass_reads reads,
                      glass_filter *t) {
    kernel_params(dev, &t->f, &t->sigma, &t->r);
    t->copy_only = !(dev > 0.0);
    if (t->copy_only) {
        t->f = 1;
        t->sigma = 0.0f;
        t->r = 0;
    }
    int a = GLASS_ALIGN > t->f ? GLASS_ALIGN : t->f;
    double lim = (double)(t->r + 2) * (double)t->f;
    double pad = (double)reads.margin + lim;
    double far = (double)reads.reach + lim;
    double xlo = (double)visible[0] - far;
    double ylo = (double)visible[1] - far;
    double xhi = (double)visible[2] + far;
    double yhi = (double)visible[3] + far;
    if (!(p->flags & GLASS_TURNED)) {
        xlo = fmax((double)p->box[0] - pad, xlo);
        ylo = fmax((double)p->box[1] - pad, ylo);
        xhi = fmin((double)p->box[0] + (double)p->box[2] + pad, xhi);
        yhi = fmin((double)p->box[1] + (double)p->box[3] + pad, yhi);
    }
    int32_t x0 = align_down(xlo, a);
    int32_t y0 = align_down(ylo, a);
    int32_t x1 = align_up(xhi, a);
    int32_t y1 = align_up(yhi, a);
    int32_t ux0 = align_down((double)u[0] - lim, a);
    int32_t uy0 = align_down((double)u[1] - lim, a);
    int32_t ux1 = align_up((double)u[2] + lim, a);
    int32_t uy1 = align_up((double)u[3] + lim, a);
    t->region[0] = x0 > ux0 ? x0 : ux0;
    t->region[1] = y0 > uy0 ? y0 : uy0;
    t->region[2] = (x1 < ux1 ? x1 : ux1) - t->region[0];
    t->region[3] = (y1 < uy1 ? y1 : uy1) - t->region[1];
    t->w = t->region[2] / t->f;
    t->h = t->region[3] / t->f;
}

/* BOUNDS holds every point the glass samples, as x0, y0, x1, y1. */
static void plan_take_bounds(const int32_t u[4], const int bounds[4], double dev, glass_filter *t) {
    kernel_params(dev, &t->f, &t->sigma, &t->r);
    t->copy_only = !(dev > 0.0);
    if (t->copy_only) {
        t->f = 1;
        t->sigma = 0.0f;
        t->r = 0;
    }
    int a = t->f;
    double lim = (double)(t->r + 2) * (double)t->f;
    int32_t x0 = align_down((double)bounds[0] - lim, a);
    int32_t y0 = align_down((double)bounds[1] - lim, a);
    int32_t x1 = align_up((double)bounds[2] + lim, a);
    int32_t y1 = align_up((double)bounds[3] + lim, a);
    int32_t ux0 = align_down((double)u[0] - lim, a);
    int32_t uy0 = align_down((double)u[1] - lim, a);
    int32_t ux1 = align_up((double)u[2] + lim, a);
    int32_t uy1 = align_up((double)u[3] + lim, a);
    t->region[0] = x0 > ux0 ? x0 : ux0;
    t->region[1] = y0 > uy0 ? y0 : uy0;
    t->region[2] = (x1 < ux1 ? x1 : ux1) - t->region[0];
    t->region[3] = (y1 < uy1 ? y1 : uy1) - t->region[1];
    t->w = t->region[2] / t->f;
    t->h = t->region[3] / t->f;
}

static uint64_t hash_filter(uint64_t h, const glass_filter *t) {
    h = hash_bytes(h, t->region, sizeof t->region);
    h = hash_u64(h, ((uint64_t)(uint32_t)t->f << 32) | (uint32_t)t->r);
    return hash_bytes(h, &t->sigma, sizeof t->sigma);
}

static glass_take *find_take(cpu_glass_state *g, uint64_t key) {
    for (int i = 0; i < GLASS_TAKES; i++) {
        if ((g->takes[i].body.rgba != NULL || g->takes[i].empty) && g->takes[i].key == key) {
            return &g->takes[i];
        }
    }
    return NULL;
}

static void evict_for(cpu_glass_state *g, size_t need, const glass_take *keep_take) {
    while (cache_bytes(g) + need > GLASS_CACHE_BUDGET) {
        uint64_t oldest = UINT64_MAX;
        int which = -1;
        bool layer = false;
        for (int i = 0; i < GLASS_TAKES; i++) {
            if ((g->takes[i].body.rgba != NULL || g->takes[i].empty) && &g->takes[i] != keep_take &&
                g->takes[i].used < oldest) {
                oldest = g->takes[i].used;
                which = i;
                layer = false;
            }
        }
        for (int i = 0; i < GLASS_LAYERS; i++) {
            if (g->layers[i].s != NULL && g->layers[i].used < oldest) {
                oldest = g->layers[i].used;
                which = i;
                layer = true;
            }
        }
        if (which < 0) {
            return;
        }
        if (layer) {
            free_layer(&g->layers[which]);
        } else {
            free_take(&g->takes[which]);
        }
    }
}

static glass_take *take_slot(cpu_glass_state *g) {
    int pick = 0;
    for (int i = 0; i < GLASS_TAKES; i++) {
        if (g->takes[i].body.rgba == NULL && !g->takes[i].empty) {
            return &g->takes[i];
        }
        if (g->takes[i].used < g->takes[pick].used) {
            pick = i;
        }
    }
    free_take(&g->takes[pick]);
    return &g->takes[pick];
}

static void union_rect(const glass_params *p, const umber_cpu_target_size *ts, const cpu_glass_state *g, int32_t u[4]) {
    (void)p;
    u[0] = 0;
    u[1] = 0;
    u[2] = ts->width;
    u[3] = ts->height;
    if (g->bw > 0 && g->bh > 0) {
        u[0] = g->bx < u[0] ? g->bx : u[0];
        u[1] = g->by < u[1] ? g->by : u[1];
        u[2] = g->bx + g->bw > u[2] ? g->bx + g->bw : u[2];
        u[3] = g->by + g->bh > u[3] ? g->by + g->bh : u[3];
    }
}

static glass_take *acquire_take(umber_cpu *c, const umber_frame *frame, const cpu_surface *surf, const glass_params *p,
                                const glass_source *src, uint32_t index, uint32_t depth, const int visible[4],
                                bool in_place, const glass_geom *geom) {
    cpu_glass_state *g = c->glass;
    umber_cpu_target_size ts = {.width = surf->width, .height = surf->height};
    int32_t u[4];
    union_rect(p, &ts, g, u);
    glass_filter body = {0};
    glass_filter rim = {0};
    double dev = (double)p->frost;
    bool has_rim = (p->flags & GLASS_LEGACY) == 0u && p->rim_band > 0.0f && p->rim_softness > 0.0f;
    if (geom != NULL) {
        const int *bb = geom->has_body ? geom->body_bounds : geom->rim_bounds;
        plan_take_bounds(u, bb, dev, &body);
        if (has_rim && geom->has_rim) {
            plan_take_bounds(u, geom->rim_bounds, hypot(dev, (double)p->rim_softness), &rim);
            rim.copy_only = false;
        } else {
            has_rim = false;
        }
    } else {
        plan_take(p, u, visible, dev, displacement_reads(p, 0.0f), &body);
        if (has_rim) {
            plan_take(p, u, visible, hypot(dev, (double)p->rim_softness), displacement_reads(p, p->rim_softness), &rim);
            rim.copy_only = false;
        }
    }
    if (body.w <= 0 || body.h <= 0 || (has_rim && (rim.w <= 0 || rim.h <= 0))) {
        return NULL;
    }
    cpu_draw_scope scope = {.end = src->screen ? frame->count : src->backdrop,
                            .sources = src->sources,
                            .depth = depth + 1u,
                            .plane_limit = frame->commands[index].plane,
                            .screen = src->screen};
    uint64_t key = hash_scope(c, frame, &scope);
    key = hash_u64(key, g->generation);
    key = hash_u64(key, ((uint64_t)(uint32_t)surf->width << 32) | (uint32_t)surf->height);
    key = hash_u64(key, (p->flags & GLASS_EXACT) != 0u ? 1u : 0u);
    key = hash_filter(key, &body);
    key = has_rim ? hash_filter(key, &rim) : key;
    glass_take *t = find_take(g, key);
    g->tick++;
    if (t != NULL) {
        t->used = g->tick;
        g->stats.take_hits++;
        return t;
    }
    uint64_t t0 = glass_now_ns();
    glass_take built = {.key = key, .linear = (p->flags & GLASS_EXACT) == 0u, .has_rim = has_rim};
    built.body = body;
    built.rim = rim;
    const cpu_surface *direct = in_place && surf->format == UMBER_CPU_FORMAT_ARGB8888 ? surf : NULL;
    if (!umber_cpu_priv_glass_build_take(c, frame, &scope, &ts, direct, u, &built)) {
        free_take(&built);
        return NULL;
    }
    evict_for(g, built.bytes, NULL);
    t = take_slot(g);
    *t = built;
    t->used = g->tick;
    g->stats.take_builds++;
    g->stats.take_ns += glass_now_ns() - t0;
    return t;
}

static bool layer_bbox(const umber_frame *frame, const umber_command *cmd, const cpu_surface *surf,
                       const cpu_turn *turn, int out[4]) {
    cpu_surface full = *surf;
    full.clip_x0 = 0;
    full.clip_y0 = 0;
    full.clip_x1 = surf->width;
    full.clip_y1 = surf->height;
    if (turn != NULL) {
        return umber_cpu_priv_turned_bounds(frame, cmd, &full, turn, 1.0f, out);
    }
    return umber_cpu_priv_rect_bounds(frame, cmd->clip, &full, cmd->x, cmd->y, cmd->x + cmd->w, cmd->y + cmd->h,
                                      &out[0], &out[1], &out[2], &out[3]);
}

static bool alloc_layer(glass_layer *l, int w, int h, bool rim) {
    size_t n = (size_t)w * (size_t)h;
    l->tiles_x = (w + GLASS_TILE - 1) / GLASS_TILE;
    l->tiles_y = (h + GLASS_TILE - 1) / GLASS_TILE;
    l->s = malloc(n * 4u * sizeof *l->s);
    l->cov = malloc(n * sizeof *l->cov);
    l->rim = rim ? malloc(n * 4u * sizeof *l->rim) : NULL;
    l->solid = malloc(n * sizeof *l->solid);
    l->kind = malloc(n);
    l->tile_ok = calloc((size_t)l->tiles_x * (size_t)l->tiles_y, 1u);
    l->bytes = n * (8u + 2u + 4u + 1u + (rim ? 8u : 0u)) + (size_t)l->tiles_x * (size_t)l->tiles_y;
    return l->s != NULL && l->cov != NULL && (!rim || l->rim != NULL) && l->solid != NULL && l->kind != NULL &&
           l->tile_ok != NULL;
}

static glass_layer *acquire_layer(cpu_glass_state *g, uint64_t key, const int bbox[4], bool rim,
                                  const glass_take *take) {
    g->tick++;
    int pick = -1;
    for (int i = 0; i < GLASS_LAYERS; i++) {
        if (g->layers[i].s != NULL && g->layers[i].key == key) {
            g->layers[i].used = g->tick;
            return &g->layers[i];
        }
    }
    int w = bbox[2] - bbox[0];
    int h = bbox[3] - bbox[1];
    evict_for(g, (size_t)w * (size_t)h * 23u, take);
    for (int i = 0; i < GLASS_LAYERS; i++) {
        if (g->layers[i].s == NULL) {
            pick = i;
            break;
        }
        if (pick < 0 || g->layers[i].used < g->layers[pick].used) {
            pick = i;
        }
    }
    glass_layer *l = &g->layers[pick];
    free_layer(l);
    if (!alloc_layer(l, w, h, rim)) {
        free_layer(l);
        return NULL;
    }
    l->key = key;
    l->used = g->tick;
    l->x0 = bbox[0];
    l->y0 = bbox[1];
    l->w = w;
    l->h = h;
    return l;
}

/* Whether the glass only bends what the target already holds, with no light, frost or colour of its own. */
static bool can_use_geom(const glass_params *p, bool in_place) {
    bool exact = (p->flags & GLASS_EXACT) != 0u;
    bool legacy = (p->flags & GLASS_LEGACY) != 0u;
    bool abs_on = p->absorption[0] > 0.0f || p->absorption[1] > 0.0f || p->absorption[2] > 0.0f;
    bool rim_light = p->rim_width > 0.0f && (p->rim_c0[3] > 0.0f || p->rim_c1[3] > 0.0f);
    return in_place && exact && !legacy && p->transmission >= 1.0f && p->metallic <= 0.0f && p->emission[3] <= 0.0f &&
           !abs_on && p->studio_gain <= 0.0f && p->bulge == 0.0f && !(p->frost > 0.0f) && p->vivid == 0.0f &&
           p->tint[3] <= 0.0f && !rim_light && p->rim_scatter <= 0.0f && p->rim_band > 0.0f;
}

static glass_geom *acquire_geom(cpu_glass_state *g, const glass_ctx *ctx, const int bbox[4], bool has_rim) {
    glass_geom_key key = {0};
    memcpy(key.box, ctx->p.box, sizeof key.box);
    memcpy(key.radii, ctx->p.radii, sizeof key.radii);
    key.refraction = ctx->p.refraction;
    key.rim_band = ctx->p.rim_band;
    key.rim_curve = ctx->p.rim_curve;
    key.edge_gain = ctx->p.edge_gain;
    key.rim_softness = ctx->p.rim_softness;
    key.dither = ctx->p.dither;
    key.flags = ctx->p.flags;
    memcpy(key.bbox, bbox, sizeof key.bbox);
    key.has_rim = has_rim ? 1u : 0u;
    g->tick++;
    int pick = 0;
    for (int i = 0; i < GLASS_GEOMS; i++) {
        if (g->geoms[i].valid && memcmp(&g->geoms[i].key, &key, sizeof key) == 0) {
            g->geoms[i].used = g->tick;
            return &g->geoms[i];
        }
        if (!g->geoms[i].valid) {
            pick = i;
            break;
        }
        if (g->geoms[i].used < g->geoms[pick].used) {
            pick = i;
        }
    }
    glass_geom *gm = &g->geoms[pick];
    free_geom(gm);
    gm->key = key;
    if (!umber_cpu_priv_glass_build_geom(ctx, bbox, gm)) {
        free_geom(gm);
        return NULL;
    }
    gm->valid = true;
    gm->used = g->tick;
    return gm;
}

void umber_cpu_priv_draw_glass(umber_cpu *c, const umber_frame *frame, const cpu_surface *surf, uint32_t index,
                               uint32_t depth, const cpu_turn *turn) {
    const umber_command *cmd = &frame->commands[index];
    glass_params p;
    float opacity = 0.0f;
    glass_source src;
    int bbox[4];
    if (c->glass == NULL || !resolve_glass(frame, cmd, &p, &opacity, &src) ||
        !layer_bbox(frame, cmd, surf, turn, bbox)) {
        return;
    }
    if (turn != NULL) {
        p.turn = *turn;
        p.flags |= GLASS_TURNED;
    }
    int x0 = bbox[0] > surf->clip_x0 ? bbox[0] : surf->clip_x0;
    int y0 = bbox[1] > surf->clip_y0 ? bbox[1] : surf->clip_y0;
    int x1 = bbox[2] < surf->clip_x1 ? bbox[2] : surf->clip_x1;
    int y1 = bbox[3] < surf->clip_y1 ? bbox[3] : surf->clip_y1;
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    /* Every command below this one is already on the target, over nothing. */
    bool in_place = depth == 0u && !src.screen && src.backdrop == index && c->glass->bw == 0;
    int clip[4] = {x0, y0, x1, y1};
    if (turn == NULL && can_use_geom(&p, in_place) && bbox[0] >= INT16_MIN && bbox[1] >= INT16_MIN &&
        bbox[2] <= INT16_MAX && bbox[3] <= INT16_MAX) {
        glass_take dummy = {.body = {.copy_only = true}, .has_rim = p.rim_softness > 0.0f};
        glass_ctx ctx;
        umber_cpu_priv_glass_prepare(&ctx, c->glass, &p, frame->studio, &dummy, surf->width, surf->height, true);
        glass_geom *geom = acquire_geom(c->glass, &ctx, bbox, dummy.has_rim);
        if (geom != NULL) {
            if (geom->count > 0u) {
                glass_take *take = acquire_take(c, frame, surf, &p, &src, index, depth, bbox, true, geom);
                if (take != NULL) {
                    ctx.take = take;
                    umber_cpu_priv_glass_composite_geom(&ctx, geom, surf, clip, opacity);
                }
            }
            c->glass->stats.drawn++;
            return;
        }
    }
    glass_take *take = acquire_take(c, frame, surf, &p, &src, index, depth, bbox, in_place, NULL);
    if (take == NULL) {
        return;
    }
    glass_ctx ctx;
    umber_cpu_priv_glass_prepare(&ctx, c->glass, &p, frame->studio, take, surf->width, surf->height, in_place);
    uint64_t key = hash_bytes(take->key, &p, sizeof p);
    if (p.studio_gain > 0.0f) {
        key = hash_bytes(key, &ctx.studio, sizeof ctx.studio);
    }
    key = hash_u64(key, ((uint64_t)surf->format << 1) | (ctx.passthrough ? 1u : 0u));
    key = hash_bytes(key, bbox, sizeof(int) * 4u);
    glass_layer *layer = acquire_layer(c->glass, key, bbox, ctx.has_rim_light, take);
    if (layer == NULL) {
        return;
    }
    layer->format = surf->format;
    umber_cpu_priv_glass_composite(c->glass, &ctx, layer, surf, clip, opacity);
    c->glass->stats.drawn++;
}
