/* The contract between umber's core and a backend. The core owns everything that needs no GPU:
 * commands to instances, text shaped and placed, the glyph atlas's pixels, the lenses' planning,
 * the passes' order, and the record. A backend owns the GPU: textures, the instance stream's
 * upload, the passes, presenting and timestamps. Every backend draws the same plan with the same
 * shaders (shaders/, compiled to SPIR-V for Vulkan and to WGSL for WebGPU).
 *
 * Textures are numbered slots: 0 is the glyph atlas, 1 to UMBER_IMAGES images, and each lens of a
 * frame has its own blurred texture, which an instance names by the lens's number in the plan; the
 * backend says where those slots start with the frame's lens base. A backend that takes no lens
 * backdrops says so (no_lenses), and the core plans every lens as its fallbacks. */
#ifndef UMBER_BACKEND_H
#define UMBER_BACKEND_H

#include "umber.h"

#include <stdbool.h>

enum { UMBER_ATLAS = 0, UMBER_IMAGES = 2048, UMBER_MAX_LENSES = 32, UMBER_ATLAS_SIDE = 2048 };

/* What the shaders read for each instance; shapes.slang's Instance. */
typedef struct umber_instance {
    float quad[4];
    float box[4];
    float radii[4];
    float clip[4];
    float c0[4];        /* its colour, straight; a lens's fold: its row, waist and span */
    float c1[4];
    float p0[4];
    float p1[4];
    float p2[4];        /* a lens's saturation and scatter; a turned instance's turn: cosine, sine, centre */
    uint32_t meta[4];   /* kind, texture, element, flags */
} umber_instance;

enum { UMBER_I_FILL = 1, UMBER_I_GRADIENT, UMBER_I_BORDER, UMBER_I_ARC, UMBER_I_SHADOW, UMBER_I_IMAGE, UMBER_I_GLYPH,
       UMBER_I_LENS };
enum { UMBER_COLOUR_GLYPH = 1, UMBER_TURNED = 4 };

/* A lens's backdrop: the target's pixels in REGION, on the factor's grid, averaged down by FACTOR
 * into a texture REGION / FACTOR in size, and blurred there by SIGMA texels, RADIUS taps a side. */
typedef struct umber_take {
    uint32_t lens;          /* its number in the frame */
    uint32_t element;
    int32_t region[4];
    int factor;
    float sigma;
    float radius;
    bool aliased;           /* averaged down by one read a texel rather than the tent (UMBER_FAULT_ALIASED) */
} umber_take;

/* What a frame does, in order: draw instances, or take a lens's backdrop from what is drawn so far. */
typedef struct umber_op {
    enum { UMBER_OP_DRAW, UMBER_OP_TAKE } kind;
    uint32_t first, count;  /* DRAW */
    bool punch;             /* DRAW: each instance takes away what lies beneath by its coverage */
    umber_take take;        /* TAKE */
} umber_op;

typedef struct umber_plan {
    uint64_t frame;         /* the record's frame number, which umber_finish asks for again */
    uint32_t recording;     /* umber_record_what: UMBER_RECORD_PASSES asks a timestamp per pass */
    const umber_instance *instances;
    uint32_t instance_count;
    const umber_op *ops;
    uint32_t op_count;
    float clear[4];         /* premultiplied */
    /* the atlas's pixels and the rectangle of them changed since the last frame (w 0 for none) */
    const uint8_t *atlas;
    int32_t atlas_dirty[4];
} umber_plan;

enum { UMBER_FRAME_DRAWN = 1, UMBER_FRAME_SKIPPED = 2 };

typedef struct umber_backend_ops {
    /* Makes texture SLOT W by H from straight RGBA pixels, uploaded before the next frame draws. */
    int (*image)(umber_backend *b, uint32_t slot, int w, int h, const uint8_t *rgba);
    /* Lets SLOT's texture go once the frames drawn so far have finished with it. */
    void (*drop_image)(umber_backend *b, uint32_t slot);
    /* An offscreen target, a background one where BACKGROUND (umber_background_target). */
    umber_target *(*offscreen)(umber_backend *b, int w, int h, int background, char *why, size_t why_size);
    int (*resize)(umber_target *t, int w, int h);
    void (*size)(const umber_target *t, int *w, int *h);
    void (*capture)(umber_target *t);
    int (*captured)(const umber_target *t, int *w, int *h);
    int (*read)(umber_target *t, uint8_t *rgba, size_t capacity);
    /* Whether T's kept frame has finished, without waiting. */
    int (*done)(umber_target *t);
    void (*close_target)(umber_target *t);
    /* Draws PLAN into T, filling the record's upload, record, submit and present spans and its counts.
     * Gives UMBER_FRAME_DRAWN; UMBER_FRAME_SKIPPED where T has no area to draw into now, nothing of the
     * plan uploaded; or 0 on failure. */
    int (*frame)(umber_backend *b, umber_target *t, const umber_plan *plan, umber_record *record);
    /* Whether background frames run on a queue of their own (umber_background_apart). */
    int (*apart)(umber_backend *b);
    /* Whether the device was lost (umber_backend_lost): every frame from then on gives 0. */
    int (*lost)(umber_backend *b);
    /* Whether the next frame drawn into T would start without waiting for an earlier one, without waiting. */
    int (*ready)(umber_target *t);
    /* Waits for the GPU work of the frame RECORD names (its frame number, as the plan gave it),
     * filling the wait span and the GPU times, where the backend still holds them. */
    int (*finish)(umber_backend *b, umber_record *record);
    /* Fills the GPU times of the frame RECORD names where it has finished, without waiting: 1 where it
     * filled them, 0 where the frame has not finished, -1 where the backend no longer holds them. Optional:
     * an overlay's finished record (umber_overlay_view) comes from it, or from umber_finish alone. */
    int (*finished)(umber_backend *b, umber_record *record);
    /* Makes ready, in every slot of the frames in flight holding no unfinished frame, what a frame
     * drawing PLAN makes in its slot: its lenses' textures. Gives 0 on failure. Optional: where a
     * backend has it, umber_prepare first draws the frame into an offscreen target of its own and
     * waits for it, then calls it; where it has not, umber_prepare draws nothing. */
    int (*prepare)(umber_backend *b, const umber_plan *plan);
    uint64_t (*memory)(umber_backend *b);
    const char *(*error)(umber_backend *b);
    void (*destroy)(umber_backend *b);
    /* Whether it takes no lens backdrops: its plans hold no UMBER_OP_TAKE and no lens instance, and
     * every lens draws its fallbacks, counted in the record's lens_fallbacks. */
    bool no_lenses;
} umber_backend_ops;

struct umber_backend {
    const umber_backend_ops *ops;
};

struct umber_target {
    umber_backend *backend;
    int background;     /* its frames draw on the backend's background lane */
};

#endif
