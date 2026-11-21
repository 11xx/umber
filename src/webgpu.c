/* umber's WebGPU backend (umber_webgpu.h). This side plans each frame for WebGPU's bindings; the GPU
 * work is done by the functions web/umber-webgpu.mjs gives the module as `umber_webgpu`, called
 * once a frame with everything the frame draws.
 *
 * WGSL in browsers has no arrays of textures, so the shapes shader binds a page of PAGE textures
 * per draw (shaders/shapes.slang): each of the plan's draws is split where its instances read more
 * textures than a page holds, in order, so the instances still draw one after another. A lens's
 * blurred texture is a slot like an image's, from the lens base on, and takes a binding of the page
 * of the draw its instance is in. Each draw's uniform block, the push constants of the Vulkan
 * backend, holds the target's size, its first instance and the slot each binding of its page holds;
 * after the draws' blocks come each lens backdrop's three, one for each of its passes (averaging
 * down, blurring across, blurring along), as lens.slang's Pass. A frame is its steps in order, each
 * a draw or a lens backdrop taken. */
#include "backend.h"
#include "umber_webgpu.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IMPORT(name) __attribute__((import_module("umber_webgpu"), import_name(#name)))

enum { PAGE = 16, UNIFORM_STRIDE = 256, LENS_BASE = UMBER_IMAGES + 1, TAKE_PASSES = 3 };
static const uint32_t NO_SLOT = 0xffffffffu, TAKE_STEP = 0x80000000u;
/* the frame's passes the GPU times: a stretch of drawing before each backdrop and after the last,
 * and each backdrop's passes together */
enum { TIMED_PASSES = 2 * UMBER_MAX_LENSES + 1 };

/* A draw's uniform block, shapes.slang's Frame under UMBER_WGSL, at UNIFORM_STRIDE apart. */
typedef struct uniform {
    float viewport[2];
    uint32_t first, lens_base;
    uint32_t pages[PAGE];
    uint8_t pad[UNIFORM_STRIDE - 80];
} uniform;

/* A lens backdrop's pass's uniform block, lens.slang's Pass under UMBER_WGSL. */
typedef struct lens_pass {
    float uv[4];      /* the source's texture coordinates at the pass target's corners */
    float texel[2];   /* one source pixel (down) or one texel along the pass (blur) */
    float factor;     /* down: pixels to a texel, a side; blur: the deviation, in texels */
    float radius;     /* blur: taps each side */
} lens_pass;

/* A draw: COUNT instances from FIRST, its page's slots, punching or drawn over. */
typedef struct draw {
    uint32_t first, count, punch;
    uint32_t pages[PAGE];
} draw;

/* A lens backdrop taken: lens LENS's textures W by H, its passes' uniform blocks from UNIFORM on,
 * and the element its pass's time is counted to. */
typedef struct take {
    uint32_t lens, width, height, uniform, element;
} take;

/* What umber-webgpu.mjs reads of a frame: 32-bit fields and pointers into the module's memory. */
typedef struct frame_args {
    uint32_t target, width, height;
    const umber_instance *instances;
    uint32_t instance_count;
    const draw *draws;
    const uniform *uniforms;
    uint32_t draw_count;
    float clear[4];
    const uint8_t *atlas;
    int32_t dirty[4];
    uint32_t capture;
    double frame;
    double spans_ms[3];     /* filled: the upload, the encoding and the submission */
    const uint32_t *steps;  /* a draw's number, or TAKE_STEP | a backdrop's number */
    uint32_t step_count;
    const take *takes;
    uint32_t take_count;
} frame_args;

/* umber-webgpu.mjs reads these at these offsets */
_Static_assert(sizeof(uniform) == UNIFORM_STRIDE && sizeof(draw) == 76 && sizeof(take) == 20 && sizeof(lens_pass) == 32,
               "a draw's layout");
_Static_assert(offsetof(frame_args, clear) == 32 && offsetof(frame_args, atlas) == 48 && offsetof(frame_args, capture) == 68 &&
                   offsetof(frame_args, frame) == 72 && offsetof(frame_args, spans_ms) == 80 &&
                   offsetof(frame_args, steps) == 104 && offsetof(frame_args, takes) == 112 && sizeof(void *) == 4,
               "a frame's layout, on wasm32");

IMPORT(open) int wg_open(char *why, size_t why_size, char *described, size_t described_size);
IMPORT(lenses) int wg_lenses(char *why, size_t why_size);
IMPORT(texture) int wg_texture(uint32_t slot, int w, int h, const uint8_t *rgba);
IMPORT(drop) void wg_drop(uint32_t slot);
IMPORT(target) int wg_target(uint32_t id, int w, int h);
IMPORT(close_target) void wg_close_target(uint32_t id);
IMPORT(present) int wg_present(uint32_t id, uint32_t canvas);
IMPORT(frame) int wg_frame(frame_args *args);
IMPORT(done) int wg_done(uint32_t id);
IMPORT(read) int wg_read(uint32_t id, uint8_t *rgba, size_t capacity);
IMPORT(times) int wg_times(double frame, double *passes, int capacity);
IMPORT(failure) int wg_failure(char *why, size_t why_size);
IMPORT(destroy) void wg_destroy(void);
IMPORT(lost) int wg_lost(void);
IMPORT(memory) double wg_memory(void);
IMPORT(error) void wg_error(char *out, size_t size);

typedef struct wg {
    umber_backend base;
    char described[256];
    char declined[384];     /* why it takes no lens backdrops; empty where it takes them */
    char error[512];
    uint32_t next_target;
    uint64_t image_bytes;   /* given since the last frame drawn */
    draw *draws;
    uniform *uniforms;      /* the draws', then the backdrops' passes' */
    uint32_t draw_capacity, uniform_capacity;
    uint32_t *steps;
    uint32_t step_capacity;
    take takes[UMBER_MAX_LENSES];
} wg;

typedef struct target {
    umber_target base;
    wg *w;
    uint32_t id;
    int width, height;
    bool capture, captured;
    int captured_w, captured_h;
} target;

static const umber_backend_ops OPS, DECLINING;

/* The reason the last call failed, as the module's side said it. */
static int failed(wg *w, const char *what) {
    char why[384];
    wg_error(why, sizeof why);
    snprintf(w->error, sizeof w->error, "%s: %s", what, why);
    return 0;
}

umber_backend *umber_webgpu_open(char *why, size_t why_size) {
    wg *w = calloc(1, sizeof *w);
    if (w == NULL) {
        snprintf(why, why_size, "no memory for the WebGPU backend");
        return NULL;
    }
    if (!wg_open(why, why_size, w->described, sizeof w->described)) {
        free(w);
        return NULL;
    }
    w->base.ops = wg_lenses(w->declined, sizeof w->declined) ? &OPS : &DECLINING;
    if (w->base.ops == &OPS) w->declined[0] = '\0';
    else if (w->declined[0] == '\0') snprintf(w->declined, sizeof w->declined, "the lens passes were not made");
    return &w->base;
}

const char *umber_webgpu_describe(umber_backend *b) { return ((wg *)b)->described; }

const char *umber_webgpu_declined(umber_backend *b) {
    wg *w = (wg *)b;
    return w->declined[0] != '\0' ? w->declined : NULL;
}

const char *umber_webgpu_error(umber_backend *b) { return ((wg *)b)->error; }

static int op_image(umber_backend *b, uint32_t slot, int width, int height, const uint8_t *rgba) {
    wg *w = (wg *)b;
    if (!wg_texture(slot, width, height, rgba)) return failed(w, "the image's texture");
    w->image_bytes += (uint64_t)width * (uint64_t)height * 4;
    return 1;
}

static void op_drop_image(umber_backend *b, uint32_t slot) { wg_drop(slot); }

/* A target of its own texture, shown on canvas CANVAS after each frame where it is not 0. */
static umber_target *make_target(umber_backend *b, int width, int height, int background, uint32_t canvas, char *why,
                                 size_t why_size) {
    wg *w = (wg *)b;
    target *t = calloc(1, sizeof *t);
    if (t == NULL) {
        snprintf(why, why_size, "no memory for the target");
        return NULL;
    }
    t->base.backend = b;
    t->base.background = background;
    t->w = w;
    t->id = ++w->next_target;
    if (!wg_target(t->id, width, height) || (canvas != 0 && !wg_present(t->id, canvas))) {
        failed(w, canvas != 0 ? "the canvas's target" : "the target");
        snprintf(why, why_size, "%s", w->error);
        wg_close_target(t->id);
        free(t);
        return NULL;
    }
    t->width = width, t->height = height;
    return &t->base;
}

static umber_target *op_offscreen(umber_backend *b, int width, int height, int background, char *why, size_t why_size) {
    return make_target(b, width, height, background, 0, why, why_size);
}

umber_target *umber_webgpu_canvas_target(umber_backend *b, uint32_t canvas, int w, int h, char *why, size_t why_size) {
    if (b == NULL || (b->ops != &OPS && b->ops != &DECLINING)) {
        snprintf(why, why_size, "a canvas target is made on umber's WebGPU backend alone");
        return NULL;
    }
    if (w < 1 || h < 1 || canvas == 0) {
        snprintf(why, why_size, canvas == 0 ? "no canvas was given" : "a target of %dx%d pixels", w, h);
        return NULL;
    }
    return make_target(b, w, h, 0, canvas, why, why_size);
}

static int op_resize(umber_target *base, int width, int height) {
    target *t = (target *)base;
    if (width == t->width && height == t->height) return 1;
    if (!wg_target(t->id, width, height)) return failed(t->w, "resizing the target");
    t->width = width, t->height = height;
    return 1;
}

static void op_size(const umber_target *base, int *width, int *height) {
    const target *t = (const target *)base;
    *width = t->width, *height = t->height;
}

static void op_capture(umber_target *base) { ((target *)base)->capture = true; }

static int op_captured(const umber_target *base, int *width, int *height) {
    const target *t = (const target *)base;
    *width = t->captured ? t->captured_w : 0, *height = t->captured ? t->captured_h : 0;
    return t->captured;
}

static int op_done(umber_target *base) {
    target *t = (target *)base;
    return t->captured && wg_done(t->id);
}

/* Gives the kept frame once its pixels have come back; a page cannot wait for them, so it awaits the
 * module's settle() first. */
static int op_read(umber_target *base, uint8_t *rgba, size_t capacity) {
    target *t = (target *)base;
    if (!t->captured) {
        snprintf(t->w->error, sizeof t->w->error, "no frame drawn into the target was captured");
        return 0;
    }
    size_t bytes = (size_t)t->captured_w * (size_t)t->captured_h * 4;
    if (capacity < bytes) {
        snprintf(t->w->error, sizeof t->w->error, "the captured frame, %dx%d, takes %zu bytes; %zu were given", t->captured_w,
                 t->captured_h, bytes, capacity);
        return 0;
    }
    if (!wg_read(t->id, rgba, capacity)) return failed(t->w, "reading the captured frame");
    return 1;
}

static void op_close_target(umber_target *base) {
    target *t = (target *)base;
    wg_close_target(t->id);
    free(t);
}

/* Room for COUNT of SIZE bytes each in *ITEMS, holding *CAPACITY. */
static bool fit(void **items, uint32_t *capacity, uint32_t count, size_t size) {
    if (count <= *capacity) return true;
    uint32_t grown = *capacity ? *capacity : 64;
    while (grown < count) grown *= 2;
    void *more = realloc(*items, grown * size);
    if (more == NULL) return false;
    *items = more, *capacity = grown;
    return true;
}

/* The texture slot instance I reads, or NO_SLOT: a lens reads its own blurred texture. */
static uint32_t texture_of(const umber_instance *i) {
    if (i->meta[0] == UMBER_I_LENS) return LENS_BASE + i->meta[1];
    return i->meta[0] == UMBER_I_IMAGE || i->meta[0] == UMBER_I_GLYPH ? i->meta[1] : NO_SLOT;
}

/* PLAN's ops as steps: each draw split into pages, so its instances read no more textures than a page
 * holds, and each backdrop taken. */
static int paged(wg *w, const umber_plan *plan, uint32_t *count, uint32_t *steps, uint32_t *takes) {
    uint32_t n = 0, s = 0, t = 0;
    for (const umber_op *o = plan->ops; o < plan->ops + plan->op_count; o++) {
        if (o->kind == UMBER_OP_TAKE) {
            if (w->base.ops->no_lenses || t == UMBER_MAX_LENSES) {
                snprintf(w->error, sizeof w->error, "the plan takes a lens's backdrop, which this backend does not");
                return 0;
            }
            if (!fit((void **)&w->steps, &w->step_capacity, s + 1, sizeof *w->steps)) {
                snprintf(w->error, sizeof w->error, "the frame's steps: no memory");
                return 0;
            }
            w->steps[s++] = TAKE_STEP | t;
            w->takes[t++].lens = o->take.lens;
            continue;
        }
        uint32_t start = o->first, end = o->first + o->count;
        while (start < end) {
            if (!fit((void **)&w->draws, &w->draw_capacity, n + 1, sizeof *w->draws) ||
                !fit((void **)&w->steps, &w->step_capacity, s + 1, sizeof *w->steps)) {
                snprintf(w->error, sizeof w->error, "the frame's draws: no memory");
                return 0;
            }
            w->steps[s++] = n;
            draw *d = &w->draws[n++];
            d->first = start, d->punch = o->punch;
            for (int k = 0; k < PAGE; k++) d->pages[k] = NO_SLOT;
            int held = 0;
            uint32_t i = start;
            for (; i < end; i++) {
                uint32_t slot = texture_of(&plan->instances[i]);
                if (slot == NO_SLOT) continue;
                int k = 0;
                while (k < held && d->pages[k] != slot) k++;
                if (k < held) continue;
                if (held == PAGE) break;
                d->pages[held++] = slot;
            }
            d->count = i - start;
            start = i;
        }
    }
    *count = n, *steps = s, *takes = t;
    return 1;
}

/* Backdrop TAKE's three passes, as the Vulkan backend's take_backdrop gives them: the target's
 * REGION averaged down by the factor into the lens's texture, then blurred across and along. */
static void take_passes(const umber_take *take, int width, int height, int low_w, int low_h, lens_pass p[TAKE_PASSES]) {
    float W = (float)width, H = (float)height;
    const int32_t *r = take->region;
    p[0] = (lens_pass){{(float)r[0] / W, (float)r[1] / H, (float)(r[0] + r[2]) / W, (float)(r[1] + r[3]) / H},
                       {1.0f / W, 1.0f / H}, take->aliased ? 1.0f : (float)take->factor, 0};
    p[1] = (lens_pass){{0, 0, 1, 1}, {1.0f / (float)low_w, 0}, take->sigma, take->radius};
    p[2] = (lens_pass){{0, 0, 1, 1}, {0, 1.0f / (float)low_h}, take->sigma, take->radius};
}

static int op_frame(umber_backend *b, umber_target *base, const umber_plan *plan, umber_record *rec) {
    wg *w = (wg *)b;
    target *t = (target *)base;
    uint32_t count = 0, steps = 0, takes = 0;
    if (!paged(w, plan, &count, &steps, &takes)) return 0;
    if (!fit((void **)&w->uniforms, &w->uniform_capacity, count + TAKE_PASSES * takes, sizeof *w->uniforms)) {
        snprintf(w->error, sizeof w->error, "the frame's uniforms: no memory");
        return 0;
    }
    for (uint32_t k = 0; k < count; k++) {
        uniform *u = &w->uniforms[k];
        memset(u, 0, sizeof *u);
        u->viewport[0] = (float)t->width, u->viewport[1] = (float)t->height;
        u->first = w->draws[k].first;
        u->lens_base = LENS_BASE;
        memcpy(u->pages, w->draws[k].pages, sizeof u->pages);
    }
    uint32_t taken = 0;
    for (const umber_op *o = plan->ops; o < plan->ops + plan->op_count; o++) {
        if (o->kind != UMBER_OP_TAKE) continue;
        take *k = &w->takes[taken];
        k->width = (uint32_t)(o->take.region[2] / o->take.factor), k->height = (uint32_t)(o->take.region[3] / o->take.factor);
        k->uniform = count + TAKE_PASSES * taken, k->element = o->take.element;
        lens_pass p[TAKE_PASSES];
        take_passes(&o->take, t->width, t->height, (int)k->width, (int)k->height, p);
        for (int q = 0; q < TAKE_PASSES; q++) {
            memset(&w->uniforms[k->uniform + q], 0, sizeof w->uniforms[0]);
            memcpy(&w->uniforms[k->uniform + q], &p[q], sizeof p[q]);
        }
        taken++;
    }
    frame_args a = {.target = t->id, .width = (uint32_t)t->width, .height = (uint32_t)t->height, .instances = plan->instances,
                    .instance_count = plan->instance_count, .draws = w->draws, .uniforms = w->uniforms, .draw_count = count,
                    .atlas = plan->atlas, .capture = t->capture, .frame = (double)plan->frame, .steps = w->steps,
                    .step_count = steps, .takes = w->takes, .take_count = takes};
    memcpy(a.clear, plan->clear, sizeof a.clear);
    memcpy(a.dirty, plan->atlas_dirty, sizeof a.dirty);
    if (!wg_frame(&a)) return failed(w, "drawing the frame");
    if (t->capture) {
        t->captured = true, t->captured_w = t->width, t->captured_h = t->height;
        t->capture = false;
    }
    uint64_t instance_bytes = (uint64_t)plan->instance_count * sizeof(umber_instance);
    uint64_t glyph_bytes = plan->atlas_dirty[2] > 0 ? (uint64_t)plan->atlas_dirty[2] * (uint64_t)plan->atlas_dirty[3] * 4 : 0;
    rec->instance_bytes = instance_bytes;
    rec->glyph_bytes = glyph_bytes;
    rec->bytes_uploaded = instance_bytes + glyph_bytes + w->image_bytes;
    w->image_bytes = 0;
    /* a pipeline bound where it changes and after each backdrop, the frame's bindings with each draw;
     * each backdrop three passes, each with a pipeline and a binding of its own */
    rec->draws = count + TAKE_PASSES * takes;
    rec->pass_breaks = takes;
    rec->descriptor_binds = 2 * count + TAKE_PASSES * takes;
    rec->pipeline_binds = TAKE_PASSES * takes;
    bool bound = false;
    uint32_t last_punch = 0;
    for (uint32_t s = 0; s < steps; s++) {
        if (w->steps[s] & TAKE_STEP) {
            bound = false;
            continue;
        }
        uint32_t punch = w->draws[w->steps[s]].punch;
        if (!bound || punch != last_punch) rec->pipeline_binds++;
        bound = true, last_punch = punch;
    }
    rec->cpu_ns[UMBER_SPAN_UPLOAD] = (uint64_t)(a.spans_ms[0] * 1e6);
    rec->cpu_ns[UMBER_SPAN_RECORD] = (uint64_t)(a.spans_ms[1] * 1e6);
    rec->cpu_ns[UMBER_SPAN_SUBMIT] = (uint64_t)(a.spans_ms[2] * 1e6);
    return UMBER_FRAME_DRAWN;
}

/* Fills the GPU time of the frame RECORD names where its timestamps have come back; fails, with its
 * reason, where a call's failure or the device's loss has come back instead. */
static int op_finish(umber_backend *b, umber_record *rec) {
    wg *w = (wg *)b;
    char why[384];
    if (wg_failure(why, sizeof why)) {
        snprintf(w->error, sizeof w->error, "finishing frame %llu: %s", (unsigned long long)rec->frame, why);
        return 0;
    }
    /* each pass's start, end and element: the drawing's stretches, each backdrop's passes between them */
    double passes[3 * TIMED_PASSES];
    int n = wg_times((double)rec->frame, passes, TIMED_PASSES);
    if (n > 0) {
        rec->gpu_ns = (uint64_t)(passes[3 * (n - 1) + 1] - passes[0]);
        if (rec->recorded & UMBER_RECORD_PASSES) {
            rec->pass_count = 0;
            for (int p = 0; p < n && p < UMBER_MAX_PASSES; p++) {
                umber_pass_time *into = &rec->passes[rec->pass_count++];
                bool lens = p % 2 == 1;
                snprintf(into->name, sizeof into->name, "%s", lens ? "lens" : "main");
                into->element = lens ? (uint32_t)passes[3 * p + 2] : 0;
                /* a pass lasts until the next begins, as the Vulkan backend's stamps measure it */
                double end = p + 1 < n ? passes[3 * (p + 1)] : passes[3 * p + 1];
                into->gpu_ns = (uint64_t)(end - passes[3 * p]);
            }
        }
    }
    return 1;
}

/* The frame's GPU times where they have come: WebGPU maps them back as the browser delivers them, so
 * a frame is finished once they have. */
static int op_finished(umber_backend *b, umber_record *rec) {
    char why[384];
    double first[3];
    if (wg_failure(why, sizeof why) || wg_times((double)rec->frame, first, 1) < 1) return 0;
    return op_finish(b, rec);
}

/* umber_prepare's frame, drawn out of sight before this, made every texture its lenses take at their
 * size and ran every pipeline it draws with; WebGPU keeps a lens's textures once, for every frame
 * after it, so nothing is left to make. It fails with a failure WebGPU has said since. */
static int op_prepare(umber_backend *b, const umber_plan *plan) {
    wg *w = (wg *)b;
    char why[384];
    if (!wg_failure(why, sizeof why)) return 1;
    snprintf(w->error, sizeof w->error, "%s", why);
    return 0;
}

static int op_apart(umber_backend *b) { return 0; }
static int op_lost(umber_backend *b) { return wg_lost(); }
static int op_ready(umber_target *t) { return 1; }
static uint64_t op_memory(umber_backend *b) { return (uint64_t)wg_memory(); }
static const char *op_error(umber_backend *b) { return ((wg *)b)->error; }

/* Every texture, target, buffer and query the backend made goes, and the device is the caller's again. */
static void op_destroy(umber_backend *b) {
    wg *w = (wg *)b;
    wg_destroy();
    free(w->draws);
    free(w->uniforms);
    free(w->steps);
    free(w);
}

static const umber_backend_ops OPS = {
    .image = op_image, .drop_image = op_drop_image, .offscreen = op_offscreen, .resize = op_resize, .size = op_size,
    .capture = op_capture, .captured = op_captured, .read = op_read, .done = op_done, .close_target = op_close_target,
    .frame = op_frame, .apart = op_apart, .lost = op_lost, .ready = op_ready, .finish = op_finish, .finished = op_finished, .prepare = op_prepare,
    .memory = op_memory, .error = op_error, .destroy = op_destroy,
};

/* A device on which the lens passes cannot be made: every lens draws its fallbacks. */
static const umber_backend_ops DECLINING = {
    .image = op_image, .drop_image = op_drop_image, .offscreen = op_offscreen, .resize = op_resize, .size = op_size,
    .capture = op_capture, .captured = op_captured, .read = op_read, .done = op_done, .close_target = op_close_target,
    .frame = op_frame, .apart = op_apart, .lost = op_lost, .ready = op_ready, .finish = op_finish, .finished = op_finished, .prepare = op_prepare,
    .memory = op_memory, .error = op_error, .destroy = op_destroy, .no_lenses = true,
};
