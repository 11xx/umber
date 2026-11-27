/* Internal core-to-backend plan contract; not a public stable interface.
 * Texture slots: 0 atlas, 1..UMBER_IMAGES images, then per-frame lens blurs. */
#ifndef UMBER_BACKEND_H
#define UMBER_BACKEND_H

#include "umber.h"

#include <stdbool.h>
#include <stddef.h>

enum {
    UMBER_ATLAS = 0,
    UMBER_IMAGES = UMBER_MAX_IMAGES,
    UMBER_MAX_LENSES = 64,
    UMBER_ATLAS_SIDE = 2048,
};

typedef struct umber_instance {
    float quad[4];
    float box[4];
    float radii[4];
    float clip[4];
    float c0[4];
    float c1[4];
    float p0[4];
    float p1[4];
    float p2[4];
    uint32_t meta[4]; /* kind, texture, element, flags */
} umber_instance;

_Static_assert(sizeof(umber_instance) == 160 && offsetof(umber_instance, meta) == 144,
               "umber_instance must match shaders/shapes.slang Instance");

enum {
    UMBER_I_FILL = 1,
    UMBER_I_GRADIENT,
    UMBER_I_BORDER,
    UMBER_I_ARC,
    UMBER_I_SHADOW,
    UMBER_I_IMAGE,
    UMBER_I_GLYPH,
    UMBER_I_LENS,
};

enum {
    UMBER_COLOUR_GLYPH = 1,
    UMBER_TURNED = 4,
};

typedef struct umber_take {
    uint32_t lens;
    uint32_t element;
    int32_t region[4];
    int factor;
    float sigma;
    float radius;
    bool aliased;
} umber_take;

typedef enum umber_pipeline {
    UMBER_PIPE_FLAT = 0, /* UMBER_I_FILL, UMBER_I_GRADIENT, flat UMBER_I_BORDER */
    UMBER_PIPE_SOLID, /* UMBER_I_ARC, UMBER_I_SHADOW */
    UMBER_PIPE_TEXTURED, /* UMBER_I_IMAGE, UMBER_I_GLYPH */
    UMBER_PIPE_LENS, /* UMBER_I_LENS */
    UMBER_PIPE_PUNCH, /* UMBER_PUNCH (UMBER_I_FILL with PUNCH blend) */
    UMBER_PIPE_LIT_BORDER, /* directional/specular UMBER_I_BORDER (p[2] > 0) */
    UMBER_PIPE_COUNT,
} umber_pipeline;

typedef struct umber_op {
    enum { UMBER_OP_DRAW, UMBER_OP_TAKE } kind;
    uint32_t first, count;
    umber_pipeline pipe;
    umber_take take;
} umber_op;

typedef struct umber_plan {
    uint64_t frame;
    uint32_t recording;
    bool no_lenses; /* capability used when planning a live frame */
    bool split_pipelines; /* pipeline split mode used when planning a live frame */
    uint32_t max_render_width; /* render width limit used when planning a live frame */
    uint32_t max_render_height; /* render height limit used when planning a live frame */
    bool replay; /* uses the kept frame's original ops */
    bool replay_presented; /* replay captures the presented swapchain image */
    bool fold_first_fill; /* instance 0 is an opaque sharp fill covering [0, 0, fold_cover] */
    bool has_overlay; /* live draw included overlay commands */
    int replay_w; /* exact target width required for replay */
    int replay_h; /* exact target height required for replay */
    uint32_t replay_swap_format; /* exact swapchain VkFormat required for presented replay */
    const umber_frame *source; /* live source frame borrowed during op_frame, or NULL */
    const umber_instance *instances;
    uint32_t instance_count;
    const umber_op *ops;
    uint32_t op_count;
    float clear[4]; /* premultiplied RGBA */
    float folded_clear[4]; /* premultiplied RGBA when instance 0 folds into clear */
    float fold_cover[2]; /* max [x1, y1] extent covered by instance 0 and its clip */
    const uint8_t *atlas; /* R8, UMBER_ATLAS_SIDE bytes per row */
    int32_t atlas_dirty[4];
} umber_plan;

enum {
    UMBER_FRAME_DRAWN = 1,
    UMBER_FRAME_SKIPPED,
    UMBER_FRAME_PRESENT_OUT_OF_DATE,
    UMBER_FRAME_REPLAN, /* device recovery changed the lens capability */
};

static inline bool umber_frame_submitted(int result) {
    return result == UMBER_FRAME_DRAWN || result == UMBER_FRAME_PRESENT_OUT_OF_DATE;
}

typedef struct umber_backend_ops {
    int (*image)(umber_backend *b, uint32_t slot, int w, int h, const uint8_t *rgba);
    void (*drop_image)(umber_backend *b, uint32_t slot);
    umber_target *(*offscreen)(umber_backend *b, int w, int h, int background, char *why, size_t why_size);
    int (*resize)(umber_target *t, int w, int h);
    void (*size)(const umber_target *t, int *w, int *h);
    void (*capture)(umber_target *t);
    int (*captured)(const umber_target *t, int *w, int *h);
    int (*read)(umber_target *t, uint8_t *rgba, size_t capacity);
    int (*done)(umber_target *t);
    void (*close_target)(umber_target *t);
    int (*frame)(umber_backend *b, umber_target *t, const umber_plan *plan, umber_record *record);
    int (*apart)(umber_backend *b);
    int (*lost)(umber_backend *b);
    int (*ready)(umber_target *t);
    int (*finish)(umber_backend *b, umber_record *record);
    int (*finished)(umber_backend *b, umber_record *record);
    int (*prepare)(umber_backend *b, const umber_plan *plan);
    uint64_t (*memory)(umber_backend *b);
    const char *(*error)(umber_backend *b);
    void (*destroy)(umber_backend *b);
} umber_backend_ops;

struct umber_backend {
    const umber_backend_ops *ops;
    umber *core;
    uint64_t next_frame;
    uint64_t atlas_generation;
    bool no_lenses; /* skips UMBER_OP_TAKE and draws lens fallbacks */
    bool split_pipelines; /* splits flat/solid/textured/lens into separate draw ops */
    uint32_t max_render_width; /* 0 if unbounded; caps target and lens texture width */
    uint32_t max_render_height; /* 0 if unbounded; caps target and lens texture height */
};

typedef struct umber_replan {
    umber_plan plan;
    umber_op ops[UMBER_MAX_LENSES + UMBER_PIPE_COUNT];
} umber_replan;

uint64_t umber_atlas_generation(umber_backend *b);
const uint8_t *umber_atlas_pixels(umber_backend *b, int32_t dirty[4]);
bool umber_replan_for_backend(umber_backend *b, const umber_frame *src, bool include_overlay, umber_replan *out);

struct umber_target {
    umber_backend *backend;
    int background;
    bool dynamic_extent; /* extent may change during swapchain acquire */
    bool folded_clear; /* backend applied deferred fold_first_fill on last frame */
    bool last_drawn;
};

#endif
