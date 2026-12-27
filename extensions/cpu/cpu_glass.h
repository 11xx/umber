/* Private CPU glass definitions shared by cpu_glass*.c; never installed publicly. */
#ifndef UMBER_CPU_GLASS_H
#define UMBER_CPU_GLASS_H

#include "cpu_internal.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GLASS_LUT = 4096,
    GLASS_TAKES = 16,
    GLASS_LAYERS = 16,
    GLASS_GEOMS = 8,
    GLASS_TILE = 32,
};

enum {
    GLASS_LEGACY = 1u << 0, /* UMBER_LENS lowered as the GPU lowers it: exact, legacy rim, OVER */
    GLASS_EXACT = 1u << 1,
    GLASS_ANCHOR_ELEMENT = 1u << 2,
    GLASS_MITRED = 1u << 3,
    GLASS_TURNED = 1u << 4,
};

/* Sanitised glass appearance and geometry; every member is 4 bytes so the struct hashes without padding. */
typedef struct glass_params {
    cpu_turn turn;
    float box[4];
    float radii[4];
    float base[4];
    float emission[4];
    float absorption[4];
    float tint[4];
    float rim_c0[4];
    float rim_c1[4];
    float metallic, roughness, transmission, frost, refraction, ior;
    float rim_band, rim_curve, edge_gain, rim_scatter, rim_softness, vivid;
    float rim_width, rim_angle, rim_tail, studio_gain, elevation, bulge;
    float dither;
    uint32_t flags;
} glass_params;

typedef struct glass_source {
    uint32_t backdrop;
    uint32_t sources;
    bool screen;
} glass_source;

typedef struct umber_cpu_target_size {
    int width;
    int height;
} umber_cpu_target_size;

/* One filtered backdrop texture: REGION in target pixels holds W x H texels F pixels apart. */
typedef struct glass_filter {
    int32_t region[4];
    int w, h, f, r;
    float sigma;
    bool copy_only;
    float *rgba;
} glass_filter;

typedef struct glass_take {
    uint64_t key;
    uint64_t used;
    glass_filter body;
    glass_filter rim;
    bool has_rim;
    bool linear;
    bool empty; /* nothing lies beneath, so no texture is kept */
    size_t bytes;
} glass_take;

/* Everything the pixels of a glass_geom depend on, without padding so keys compare as bytes. */
typedef struct glass_geom_key {
    float box[4];
    float radii[4];
    float refraction, rim_band, rim_curve, edge_gain, rim_softness, dither;
    uint32_t flags;
    int bbox[4];
    uint32_t has_rim;
} glass_geom_key;

/* One pixel the rim changes: where it looks, how much of the softened rim it shows, and how much it covers. */
typedef struct glass_rim_px {
    int16_t x, y;
    float qx, qy;
    float soft_w;
    float cov;
    float dither;
} glass_rim_px;

/* The bent rim of clear glass, whose middle shows what lies beneath as it is. It outlasts what it bends. */
typedef struct glass_geom {
    glass_geom_key key;
    bool valid;
    uint64_t used;
    glass_rim_px *px;
    uint32_t count;
    bool has_body;
    bool has_rim;
    int body_bounds[4]; /* everything PX samples, as x0, y0, x1, y1 */
    int rim_bounds[4];
    size_t bytes;
} glass_geom;

typedef struct glass_layer {
    uint64_t key;
    uint64_t used;
    int x0, y0, w, h;
    int tiles_x, tiles_y;
    umber_cpu_format format;
    uint16_t *s; /* premultiplied encoded surface RGBA per pixel */
    uint16_t *cov; /* shape coverage before opacity */
    uint16_t *rim; /* premultiplied rim light RGBA before opacity, when lit */
    uint32_t *solid; /* the target pixel where coverage is whole and no rim light lies */
    uint8_t *kind; /* 0 nothing, 1 solid, 2 blend */
    uint8_t *tile_ok;
    size_t bytes;
} glass_layer;

struct cpu_glass_state {
    uint8_t *backdrop; /* premultiplied RGBA8 */
    int bw, bh;
    int32_t bx, by;
    bool has_backdrop;
    uint64_t generation;
    uint64_t tick;
    float s2l_u8[256];
    float s2l[GLASS_LUT + 1];
    float l2s[GLASS_LUT + 1];
    glass_take takes[GLASS_TAKES];
    glass_layer layers[GLASS_LAYERS];
    glass_geom geoms[GLASS_GEOMS];
    umber_cpu_glass_stats stats;
};

typedef struct glass_softbox {
    float dir[3];
    float right[3];
    bool has_right;
    float hax, hay;
    float cx, sx, cy, sy;
    float radiance[3];
} glass_softbox;

typedef struct glass_studio {
    uint32_t count;
    glass_softbox boxes[UMBER_MAX_STUDIO_LIGHTS];
    float zenith[3], horizon[3], nadir[3];
} glass_studio;

/* Per-draw constants derived once from the params, studio and take. */
typedef struct glass_ctx {
    const cpu_glass_state *g;
    glass_params p;
    const glass_take *take;
    glass_studio studio;
    float viewport[2];
    float hx, hy, cx, cy, rho0;
    float band, rim_h_flat;
    float r_true[4], r_opt[4];
    float base_lin[3];
    float diff_env[3];
    float em_lin[3];
    float tint_lin[3];
    float f0;
    float rim_dx, rim_dy, rim_cx, rim_cy;
    bool has_rim;
    bool has_dome;
    bool has_absorption;
    bool has_studio;
    bool has_rim_light;
    bool plain; /* exact transmission with no surface term: the encoded sample is the result */
    bool passthrough; /* unbent pixels already hold their own backdrop */
} glass_ctx;

static inline float umber_cpu_priv_glass_lut(const float *lut, float x) {
    if (!(x > 0.0f)) {
        return lut[0];
    }
    if (x >= 1.0f) {
        return lut[GLASS_LUT];
    }
    float f = x * (float)GLASS_LUT;
    int i = (int)f;
    float t = f - (float)i;
    return lut[i] + (lut[i + 1] - lut[i]) * t;
}

float umber_cpu_priv_srgb_to_linear(float c);
float umber_cpu_priv_linear_to_srgb(float c);
bool umber_cpu_priv_glass_build_take(umber_cpu *c, const umber_frame *frame, const cpu_draw_scope *scope,
                                     const umber_cpu_target_size *ts, const cpu_surface *in_place_surf,
                                     const int32_t u[4], glass_take *t);
/* IN_PLACE says the target already holds, beneath this glass, exactly what TAKE was rendered from. */
void umber_cpu_priv_glass_prepare(glass_ctx *ctx, const cpu_glass_state *g, const glass_params *p,
                                  const umber_studio *studio, const glass_take *take, int viewport_w, int viewport_h,
                                  bool in_place);
void umber_cpu_priv_glass_composite(cpu_glass_state *g, const glass_ctx *ctx, glass_layer *layer,
                                    const cpu_surface *surf, const int clip[4], float opacity);
bool umber_cpu_priv_glass_build_geom(const glass_ctx *ctx, const int bbox[4], glass_geom *out);
void umber_cpu_priv_glass_composite_geom(const glass_ctx *ctx, const glass_geom *geom, const cpu_surface *surf,
                                         const int clip[4], float opacity);

#endif
