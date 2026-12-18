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

/* Rasterizes FRAME into straight-alpha RGBA8 target RGBA (W * H * 4 bytes, R low). */
bool umber_cpu_draw(umber_cpu *c, const umber_frame *frame, uint8_t *rgba, int w, int h);

/* Rasterizes FRAME across TARGET using TARGET->format and TARGET->stride. */
bool umber_cpu_draw_target(umber_cpu *c, const umber_frame *frame, const umber_cpu_target *target);

/* Rasterizes FRAME only within DAMAGE[0..DAMAGE_COUNT-1], leaving pixels outside untouched. */
bool umber_cpu_draw_damaged(umber_cpu *c, const umber_frame *frame, const umber_cpu_target *target,
                            const umber_cpu_rect *damage, uint32_t damage_count);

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
