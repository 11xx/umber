/* CPU software rasterizer and shaped single-line text geometry extension for umber frames.
 * Built against public umber.h, FreeType, and HarfBuzz with zero mutable globals. */
#ifndef UMBER_CPU_H
#define UMBER_CPU_H

#include "umber.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct umber_cpu umber_cpu;

/* Opens a CPU rasterizer copying FACES (path or memory); returns NULL writing WHY on failure. */
umber_cpu *umber_cpu_open(const umber_face *faces, int face_count, char *why, size_t why_size);

/* Releases all resources owned by C. Safe on NULL. */
void umber_cpu_close(umber_cpu *c);

#define UMBER_CPU_HAS_TEXT_QUARTER 1

/* Enables quarter-pixel outline placement and native metrics for drawing and queries (default off).
 * With it enabled, only explicit clips trim text and p[2] selects pen alignment over ink alignment. */
void umber_cpu_set_text_quarter(umber_cpu *c, bool enabled);

/* Sets C's monochrome glyph gamma/contrast curve, clamping finite out-of-range values. */
void umber_cpu_set_text_optics(umber_cpu *c, umber_text_optics optics);

/* Returns C's active text optics (or calibrated defaults when C is NULL). */
umber_text_optics umber_cpu_text_optics_get(const umber_cpu *c);

/* Uploads straight RGBA8 pixels into dynamic slot SLOT (1..UMBER_MAX_IMAGES), copying RGBA. */
bool umber_cpu_set_image(umber_cpu *c, uint32_t slot, int w, int h, const uint8_t *rgba);

/* Uploads straight RGBA8 pixels into dynamic slot SLOT with umber_image_flag hints. */
bool umber_cpu_set_image_ex(umber_cpu *c, uint32_t slot, int w, int h, const uint8_t *rgba, uint32_t flags);

/* Transfers ownership of caller-allocated RGBA into dynamic slot SLOT; frees via FREE_FN or free. */
bool umber_cpu_set_image_take(umber_cpu *c, uint32_t slot, int w, int h, uint8_t *rgba,
                              void (*free_fn)(void *ctx, uint8_t *rgba), void *free_ctx, uint32_t flags);

/* Updates bounded sub-rectangle (X, Y, W, H) of resident dynamic slot SLOT with straight RGBA8. */
bool umber_cpu_set_image_subrect(umber_cpu *c, uint32_t slot, int x, int y, int w, int h, const uint8_t *rgba,
                                 uint32_t flags);

/* Drops any image held in SLOT; safe on NULL or empty slots. */
void umber_cpu_drop_image(umber_cpu *c, uint32_t slot);

/* Pixel layout for caller-owned umber_cpu_target buffers. */
typedef enum umber_cpu_format {
    UMBER_CPU_FORMAT_RGBA8 = 0, /* 4-byte R, G, B, A matching umber_cpu_draw */
    UMBER_CPU_FORMAT_ARGB8888 = 1, /* native-endian premultiplied wl_shm ARGB8888 (0xAARRGGBB) */
    UMBER_CPU_FORMAT_XRGB8888 = 2, /* native-endian opaque wl_shm XRGB8888 (0xFFRRGGBB) */
} umber_cpu_format;

/* Integer pixel rectangle for damage-limited rasterization. */
typedef struct umber_cpu_rect {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} umber_cpu_rect;

/* Caller-owned raster target with explicit byte stride and pixel format. */
typedef struct umber_cpu_target {
    uint8_t *pixels;
    int width;
    int height;
    size_t stride; /* bytes per row; must be >= (size_t)width * 4 */
    umber_cpu_format format;
} umber_cpu_target;

/* Rasterizes FRAME into straight-alpha RGBA8 target RGBA (W * H * 4 bytes, R low).
 * UMBER_TURN leaves text, clips and caller-supplied fallback spans upright. Folded glass
 * uses the CPU fallback path even inside a turn. */
bool umber_cpu_draw(umber_cpu *c, const umber_frame *frame, uint8_t *rgba, int w, int h);

/* Rasterizes FRAME across TARGET using TARGET->format and TARGET->stride. */
bool umber_cpu_draw_target(umber_cpu *c, const umber_frame *frame, const umber_cpu_target *target);

/* Rasterizes FRAME only within DAMAGE[0..DAMAGE_COUNT-1], leaving pixels outside untouched.
 * For moving commands, include both transformed footprints and their shadow extents. */
bool umber_cpu_draw_damaged(umber_cpu *c, const umber_frame *frame, const umber_cpu_target *target,
                            const umber_cpu_rect *damage, uint32_t damage_count);

#define UMBER_CPU_HAS_GLASS 1

/* Pixels lying beneath C's targets, placed at target pixel (X, Y); glass refracts them. */
typedef struct umber_cpu_backdrop {
    const uint8_t *pixels; /* NULL with zero size: a transparent backdrop */
    int width;
    int height;
    size_t stride; /* bytes per row; must be >= (size_t)width * 4 */
    umber_cpu_format format;
    int32_t x;
    int32_t y;
} umber_cpu_backdrop;

/* Copies BACKDROP for later draws' UMBER_LENS and transmissive materials; NULL drops it and every glass cache.
 * Returns false and holds no backdrop on invalid input or allocation failure. */
bool umber_cpu_set_backdrop(umber_cpu *c, const umber_cpu_backdrop *backdrop);

/* Returns true while C holds a backdrop. */
bool umber_cpu_has_backdrop(const umber_cpu *c);

/* Cumulative glass counters since C opened. */
typedef struct umber_cpu_glass_stats {
    uint64_t drawn; /* glass commands drawn from the backdrop */
    uint64_t take_builds; /* filtered backdrop takes built */
    uint64_t take_hits; /* filtered backdrop takes reused */
    uint64_t layer_tiles; /* 32 x 32 glass tiles evaluated */
    uint64_t take_ns; /* time building takes */
    uint64_t layer_ns; /* time evaluating tiles */
    uint64_t cache_bytes; /* bytes the backdrop and glass caches hold now */
} umber_cpu_glass_stats;

/* Writes C's glass counters into OUT (zeroes when C is NULL). */
void umber_cpu_glass_stats_get(const umber_cpu *c, umber_cpu_glass_stats *out);

#define UMBER_CPU_HAS_DRAW_STATS 1

/* Cumulative software rasterization counters since C opened or was reset. */
typedef struct umber_cpu_draw_stats {
    uint64_t draws; /* draw calls completed */
    uint64_t damage_rects; /* non-empty clamped damage rectangles rasterized */
    uint64_t pixels; /* total pixels inside rasterized damage rectangles */
    uint64_t commands; /* total frame commands visited across draws */
    uint64_t last_draw_ns; /* monotonic wall time of the most recent draw */
    uint64_t total_draw_ns; /* cumulative monotonic wall time across all draws */
    uint64_t text_drawn; /* text commands rasterized */
    uint64_t text_culled; /* text commands skipped outside the damage rect */
    uint64_t text_cache_hits; /* text commands served from the shaped-run cache */
    uint64_t text_cache_misses; /* text commands shaped via HarfBuzz */
} umber_cpu_draw_stats;

/* Writes C's draw counters into OUT (zeroes when C is NULL). */
void umber_cpu_draw_stats_get(const umber_cpu *c, umber_cpu_draw_stats *out);

/* Zeroes C's draw counters; safe on NULL. */
void umber_cpu_draw_stats_reset(umber_cpu *c);

/* Hit-tests pixel X relative to run start against shaped single-line UTF-8 TEXT. */
bool umber_cpu_text_hit(umber_cpu *c, const char *text, uint32_t length, float size, int weight, uint32_t family,
                        float x, umber_text_hit_result *out);

/* Computes caret geometry at UTF-8 BYTE_OFFSET for shaped single-line TEXT. */
bool umber_cpu_text_caret(umber_cpu *c, const char *text, uint32_t length, float size, int weight, uint32_t family,
                          uint32_t byte_offset, umber_text_caret_rect *out);

/* Computes selection rectangles for [START_BYTE, END_BYTE), returning total rect count. */
uint32_t umber_cpu_text_selection_rects(umber_cpu *c, const char *text, uint32_t length, float size, int weight,
                                        uint32_t family, uint32_t start_byte, uint32_t end_byte,
                                        umber_text_sel_rect *out_rects, uint32_t capacity);

#ifdef __cplusplus
}
#endif

#endif
