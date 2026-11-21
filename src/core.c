/* umber's core: commands to the instance stream and the passes between them, text through text.c,
 * the lenses planned, and each frame's record. Nothing here touches a GPU. */
#define _POSIX_C_SOURCE 199309L
#include "backend.h"
#include "text.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum {
    LARGEST_FACTOR = 16,
    LENS_BUDGET = 64 << 20,  /* the blur textures a frame's lenses may hold together */
    GLYPHS_PER_TEXT = 4096,
    PREPARED_MOST = 4096,    /* the side of umber_prepare's target at most: every Vulkan device's image allows it */
    KEPT_RECORDS = 4,        /* the records an overlay's finished one is found among: past any ring's frames in flight */
    OVER_TEXT_BLOCK = 64 << 10,
};

/* A block of the overlay's text, kept from frame to frame and filled again. */
typedef struct over_text {
    struct over_text *next;
    size_t used, capacity;
    char bytes[];
} over_text;

struct umber_overlay_sink {
    umber *g;
};

/* The overlay and what it gives a frame (umber_overlay). */
typedef struct overlay {
    umber_overlay_draw draw;
    void *data;
    umber_overlay_sink sink;
    umber_command *commands;
    uint32_t count, capacity;
    int32_t *clips;
    uint32_t clip_count, clip_capacity;
    over_text *texts;
    bool starved;
    uint64_t call_ns;        /* the overlay's calls for the frame being taken in, every time it is taken in */
    umber_record *kept[KEPT_RECORDS]; /* the latest frames' records, for the newest finished */
    enum { KEPT_NONE, KEPT_WAITING, KEPT_FINISHED } state[KEPT_RECORDS];
    uint32_t next;
} overlay;

struct umber {
    umber_backend *backend;
    umber_text *text;
    umber_instance *instances;
    uint32_t instance_capacity, instance_count;
    umber_op *ops;
    uint32_t op_capacity, op_count;
    umber_placed *placed;
    bool images[UMBER_IMAGES + 1];
    uint64_t image_bytes;   /* uploaded since the last frame */
    uint64_t frame;
    uint32_t recording;     /* umber_record_what */
    uint32_t faults;        /* umber_fault */
    umber_record *last;     /* the record of the visible frame drawn last, for umber_finish */
    umber_record scratch[2]; /* the records of frames drawn with none: a visible one's, a background one's */
    overlay over;
    char error[256];
};

static uint64_t now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

umber *umber_open(umber_backend *backend, const umber_face *faces, int face_count, char *why, size_t why_size) {
    umber *g = calloc(1, sizeof *g);
    if (g == NULL) {
        snprintf(why, why_size, "no memory for umber");
        return NULL;
    }
    g->backend = backend;
    g->text = umber_text_open(faces, face_count, why, why_size);
    g->placed = g->text != NULL ? malloc(GLYPHS_PER_TEXT * sizeof *g->placed) : NULL;
    if (g->text == NULL || g->placed == NULL) {
        if (g->text != NULL) snprintf(why, why_size, "no memory for placing glyphs");
        umber_close(g);
        return NULL;
    }
    return g;
}

int umber_faces(umber *g, const umber_face *faces, int face_count) {
    char why[256] = "";
    umber_text *t = umber_text_open(faces, face_count, why, sizeof why);
    if (t == NULL) {
        snprintf(g->error, sizeof g->error, "%s", why);
        return 0;
    }
    umber_text_close(g->text);
    g->text = t;
    return 1;
}

void umber_recording(umber *g, uint32_t what) {
    g->recording = what & (UMBER_RECORD_ELEMENTS | UMBER_RECORD_PASSES | UMBER_RECORD_LENSES);
}

void umber_faults(umber *g, uint32_t faults) {
    g->faults = faults & (UMBER_FAULT_UNDITHERED | UMBER_FAULT_COARSE | UMBER_FAULT_ALIASED | UMBER_FAULT_UNBLURRED);
}

static void overlay_free(overlay *o);

void umber_close(umber *g) {
    if (g == NULL) return;
    overlay_free(&g->over);
    umber_text_close(g->text);
    free(g->instances);
    free(g->ops);
    free(g->placed);
    free(g);
}

const char *umber_error(const umber *g) { return g->error; }

void umber_backend_close(umber_backend *backend) {
    if (backend != NULL) backend->ops->destroy(backend);
}

static umber_target *offscreen(umber_backend *backend, int w, int h, int background, char *why, size_t why_size) {
    if (w < 1 || h < 1) {
        snprintf(why, why_size, "a target of %dx%d pixels", w, h);
        return NULL;
    }
    return backend->ops->offscreen(backend, w, h, background, why, why_size);
}

umber_target *umber_offscreen_target(umber_backend *backend, int w, int h, char *why, size_t why_size) {
    return offscreen(backend, w, h, 0, why, why_size);
}

umber_target *umber_background_target(umber_backend *backend, int w, int h, char *why, size_t why_size) {
    return offscreen(backend, w, h, 1, why, why_size);
}

int umber_target_resize(umber_target *t, int w, int h) {
    return w >= 1 && h >= 1 && t->backend->ops->resize(t, w, h);
}

void umber_target_size(const umber_target *t, int *w, int *h) { t->backend->ops->size(t, w, h); }
void umber_target_capture(umber_target *t) { t->backend->ops->capture(t); }
int umber_target_captured(const umber_target *t, int *w, int *h) { return t->backend->ops->captured(t, w, h); }
int umber_target_read(umber_target *t, uint8_t *rgba, size_t capacity) { return t->backend->ops->read(t, rgba, capacity); }
int umber_target_done(umber_target *t) { return t->backend->ops->done(t); }
int umber_target_ready(umber_target *t) { return t->backend->ops->ready(t); }
int umber_background_apart(umber_backend *backend) { return backend->ops->apart(backend); }
int umber_backend_lost(umber_backend *backend) { return backend->ops->lost(backend); }

void umber_target_close(umber_target *t) {
    if (t != NULL) t->backend->ops->close_target(t);
}

int umber_image(umber *g, uint32_t ref, int w, int h, const uint8_t *rgba) {
    if (ref < 1 || ref > UMBER_IMAGES || w < 1 || h < 1) return 0;
    if (!g->backend->ops->image(g->backend, ref, w, h, rgba)) {
        snprintf(g->error, sizeof g->error, "image %u: %s", ref, g->backend->ops->error(g->backend));
        g->images[ref] = false; /* a replacement that failed leaves the reference without an image */
        return 0;
    }
    g->images[ref] = true;
    g->image_bytes += (uint64_t)w * (uint64_t)h * 4;
    return 1;
}

int umber_has_image(const umber *g, uint32_t ref) { return ref >= 1 && ref <= UMBER_IMAGES && g->images[ref]; }

void umber_image_drop(umber *g, uint32_t ref) {
    if (!umber_has_image(g, ref)) return;
    g->backend->ops->drop_image(g->backend, ref);
    g->images[ref] = false;
}

umber_extent umber_measure(umber *g, const char *text, uint32_t length, float size, int weight, uint32_t family, float wrap,
                           uint32_t *breaks, uint32_t capacity) {
    return umber_text_measure(g->text, text, length, (int)lroundf(size), weight, family, wrap, breaks, capacity);
}

/* intake ------------------------------------------------------------------------------------ */

static umber_instance *instance(umber *g) {
    if (g->instance_count == g->instance_capacity) {
        uint32_t capacity = g->instance_capacity ? 2 * g->instance_capacity : 4096;
        umber_instance *grown = realloc(g->instances, capacity * sizeof *grown);
        if (grown == NULL) return NULL;
        g->instances = grown;
        g->instance_capacity = capacity;
    }
    umber_instance *i = &g->instances[g->instance_count++];
    memset(i, 0, sizeof *i);
    return i;
}

static umber_op *op(umber *g) {
    if (g->op_count == g->op_capacity) {
        uint32_t capacity = g->op_capacity ? 2 * g->op_capacity : 64;
        umber_op *grown = realloc(g->ops, capacity * sizeof *grown);
        if (grown == NULL) return NULL;
        g->ops = grown;
        g->op_capacity = capacity;
    }
    return &g->ops[g->op_count++];
}

static void straight(uint32_t c, float out[4]) {
    out[0] = (float)(c & 0xff) / 255.0f;
    out[1] = (float)((c >> 8) & 0xff) / 255.0f;
    out[2] = (float)((c >> 16) & 0xff) / 255.0f;
    out[3] = (float)(c >> 24) / 255.0f;
}

typedef struct costs {
    umber_element_cost *e;
} costs;

/* The record's row for ELEMENT, made where it has none and there is room; none where rows are not asked for. */
static umber_element_cost *cost_of(umber_record *r, uint32_t element) {
    if (!(r->recorded & UMBER_RECORD_ELEMENTS)) return NULL;
    for (uint32_t i = 0; i < r->element_count; i++) {
        if (r->elements[i].element == element) return &r->elements[i];
    }
    if (r->element_count == UMBER_MAX_ELEMENTS) return NULL;
    umber_element_cost *c = &r->elements[r->element_count++];
    memset(c, 0, sizeof *c);
    c->element = element;
    return c;
}

/* Sets I's quad to what it may touch, X0 to X1 by Y0 to Y1, cut to its clip; false where nothing is left. */
static bool place(umber_instance *i, float x0, float y0, float x1, float y1) {
    x0 = fmaxf(x0, i->clip[0]), y0 = fmaxf(y0, i->clip[1]);
    x1 = fminf(x1, i->clip[2]), y1 = fminf(y1, i->clip[3]);
    if (x1 <= x0 || y1 <= y0) return false;
    i->quad[0] = floorf(x0), i->quad[1] = floorf(y0), i->quad[2] = ceilf(x1), i->quad[3] = ceilf(y1);
    return true;
}

/* Grows C's box by X0 to X1 by Y0 to Y1. */
static void grow_box(umber_element_cost *c, float x0, float y0, float x1, float y1) {
    if (x1 <= x0 || y1 <= y0) return;
    if (c->box[2] > 0) {
        x0 = fminf(x0, c->box[0]), y0 = fminf(y0, c->box[1]);
        x1 = fmaxf(x1, c->box[0] + c->box[2]), y1 = fmaxf(y1, c->box[1] + c->box[3]);
    }
    c->box[0] = x0, c->box[1] = y0, c->box[2] = x1 - x0, c->box[3] = y1 - y0;
}

/* A turn (UMBER_TURN): commands before UNTIL drawn turned about (CX, CY), its cosine and sine. */
typedef struct turn {
    uint32_t until;
    float cosine, sine, cx, cy;
} turn;

/* The turn command C begins, at index K. */
static turn turn_of(const umber_command *c, uint32_t k) {
    float a = c->p[0] * 3.14159265358979f / 180.0f;
    return (turn){.until = k + 1 + c->ref, .cosine = cosf(a), .sine = sinf(a), .cx = c->x + 0.5f * c->w, .cy = c->y + 0.5f * c->h};
}

/* Whether a turn draws C turned: a text or a lens draws unturned, and a turn draws nothing; a lens's
 * fallbacks draw unturned too, which the intake decides by where they lie. */
static bool turns(const umber_command *c) {
    return c->kind != UMBER_TURN && c->kind != UMBER_TEXT && c->kind != UMBER_LENS;
}

/* The bounds of the rectangle X0 to X1 by Y0 to Y1 turned by T, into OUT as x0, y0, x1, y1. */
static void turned_bounds(const turn *t, float x0, float y0, float x1, float y1, float out[4]) {
    out[0] = out[1] = 1e30f, out[2] = out[3] = -1e30f;
    for (int corner = 0; corner < 4; corner++) {
        float dx = ((corner & 1) ? x1 : x0) - t->cx, dy = ((corner & 2) ? y1 : y0) - t->cy;
        float x = t->cx + t->cosine * dx - t->sine * dy, y = t->cy + t->sine * dx + t->cosine * dy;
        out[0] = fminf(out[0], x), out[1] = fminf(out[1], y), out[2] = fmaxf(out[2], x), out[3] = fmaxf(out[3], y);
    }
}

static void count(umber_record *r, umber_element_cost *c, const umber_instance *i) {
    r->instances++;
    if (c != NULL) {
        c->instances++;
        c->pixels += (uint64_t)((i->quad[2] - i->quad[0]) * (i->quad[3] - i->quad[1]));
    }
}

/* How far past its box a lens THICK across at its thinnest may read what lies beneath it: outward by its
 * rim's reach where that is positive, and past its far side where the rim's reach inward and its scatter
 * from there cross the box. At a depth D inside its edge the rim reads (-reach k^2 + scatter k) further
 * in, k = 1 - D / band, so it passes the far side by that less THICK - D. A lens drawn in at a fold, whose
 * outline is no box, may read the whole of both past its edge. */
static float rim_reads(const umber_lens *lens, float thick) {
    if (lens->band <= 0) return 0;
    if (lens->waist > 0 && lens->span > 0) return fabsf(lens->reach) + lens->scatter;
    float most = fmaxf(lens->reach, 0), deepest = fminf(lens->band, thick / 2);
    for (int i = 0; i <= 64; i++) {
        float d = deepest * (float)i / 64, k = 1 - d / lens->band;
        most = fmaxf(most, -lens->reach * k * k + lens->scatter * k + d - thick);
    }
    return ceilf(most);
}

/* A lens's plan: how far it averages down, the blur left, and the region its texture covers. */
static uint64_t plan_lens(const umber_command *c, const umber_lens *lens, uint32_t faults, umber_take *t) {
    double deviation = (faults & UMBER_FAULT_UNBLURRED) ? 0 : lens->deviation;
    int f = 1;
    while (f * 2 <= LARGEST_FACTOR && f * 2 <= deviation / 3) f *= 2;
    if (faults & UMBER_FAULT_COARSE) f *= 4;
    t->aliased = (faults & UMBER_FAULT_ALIASED) != 0;
    /* averaging down by a tent and reading back between texels each blur by f^2 / 6 */
    double left = deviation * deviation / ((double)f * f) - (f > 1 ? 1.0 / 3.0 : 0.0);
    t->factor = f;
    t->sigma = (float)sqrt(fmax(left, 0.25));
    t->radius = ceilf(4 * t->sigma);
    float margin = rim_reads(lens, fminf(c->w, c->h)) + (t->radius + 2) * (float)f;
    int x0 = (int)floorf((c->x - margin) / (float)f) * f;
    int y0 = (int)floorf((c->y - margin) / (float)f) * f;
    int x1 = (int)ceilf((c->x + c->w + margin) / (float)f) * f;
    int y1 = (int)ceilf((c->y + c->h + margin) / (float)f) * f;
    t->region[0] = x0, t->region[1] = y0, t->region[2] = x1 - x0, t->region[3] = y1 - y0;
    return (uint64_t)(t->region[2] / f) * (uint64_t)(t->region[3] / f) * 8 * 2;
}

/* The lens command C names, or NULL where it names none. */
static const umber_lens *lens_of(const umber_frame *frame, const umber_command *c) {
    return c->ref < frame->lens_count ? &frame->lenses[c->ref] : NULL;
}

/* An intake that ran out of memory: -1, with the reason. */
static int starved(umber *g, const char *what) {
    snprintf(g->error, sizeof g->error, "the frame's %s: no memory", what);
    return -1;
}

/* The lenses of a frame that draw, and where each takes its backdrop. */
typedef struct planned {
    uint32_t count;
    uint32_t at[UMBER_MAX_LENSES], backdrop[UMBER_MAX_LENSES];
    umber_take takes[UMBER_MAX_LENSES];
} planned;

/* The record's row for lens command K, where rows are asked for and there is room. */
static void lens_row(umber_record *r, uint32_t k, const umber_command *c, uint32_t outcome, const umber_take *t) {
    if (!(r->recorded & (UMBER_RECORD_ELEMENTS | UMBER_RECORD_LENSES)) || r->lens_row_count == UMBER_MAX_LENS_ROWS) return;
    umber_lens_row *row = &r->lens_rows[r->lens_row_count++];
    *row = (umber_lens_row){.element = c->element, .command = k, .outcome = outcome, .box = {c->x, c->y, c->w, c->h}};
    if (t != NULL) memcpy(row->region, t->region, sizeof row->region);
}

/* Clip rectangle N of CLIPS as x0, y0, x1, y1 into OUT; everywhere for 0 or one past them. */
static void clip_of(const int32_t *clips, uint32_t count, uint16_t n, float out[4]) {
    out[0] = out[1] = -1e9f, out[2] = out[3] = 1e9f;
    if (n == 0 || n > count) return;
    const int32_t *cr = &clips[4 * (n - 1)];
    out[0] = (float)cr[0], out[1] = (float)cr[1], out[2] = (float)(cr[0] + cr[2]), out[3] = (float)(cr[1] + cr[3]);
}

/* Command C's instances, cut to CLIP, counted in EC where it has a row: 1, 0 where the atlas filled
 * and was emptied, or -1 on failure. A lens is drawn as LENSES planned it, *SKIP then past its
 * fallbacks; with LENSES NULL, as the overlay's are, it draws nothing. OWN for the frame's own
 * commands, whose texts past their box are counted. */
static int take_in(umber *g, uint32_t k, const umber_command *c, const float clip[4], umber_element_cost *ec,
                   umber_record *r, const umber_frame *frame, const planned *lenses, uint32_t *skip, bool own, const turn *turned) {
    float x0 = c->x, y0 = c->y, x1 = c->x + c->w, y1 = c->y + c->h;
    if (c->kind == UMBER_TURN) return 1;
    if (c->kind == UMBER_TEXT) {
        float box[4] = {c->x, c->y, c->w, c->h}, right = 0;
        int n = umber_text_place(g->text, c->text, c->length, (int)lroundf(c->p[0]), (int)c->p[1], c->ref, box,
                                 c->p[2] != 0, g->placed, GLYPHS_PER_TEXT, &right);
        if (n == -2) {
            snprintf(g->error, sizeof g->error, "%s", umber_text_error(g->text));
            return -1;
        }
        if (n < 0) return 0;
        if (own) r->texts_past_box += right > c->x + c->w + 0.5f;
        for (int q = 0; q < n; q++) {
            umber_instance *i = instance(g);
            if (i == NULL) return starved(g, "glyphs");
            memcpy(i->clip, clip, 4 * sizeof *clip);
            if (!place(i, g->placed[q].quad[0], g->placed[q].quad[1], g->placed[q].quad[2], g->placed[q].quad[3])) {
                g->instance_count--;
                continue;
            }
            count(r, ec, i);
            /* the quad is the glyph's whole box; its clipped part reads its own texels */
            memcpy(i->quad, g->placed[q].quad, sizeof i->quad);
            memcpy(i->p1, g->placed[q].uv, sizeof i->p1);
            memcpy(i->clip, clip, 4 * sizeof *clip);
            straight(c->colour, i->c0);
            i->meta[0] = UMBER_I_GLYPH, i->meta[1] = UMBER_ATLAS, i->meta[2] = c->element;
            i->meta[3] = g->placed[q].colour ? UMBER_COLOUR_GLYPH : 0;
            if (ec != NULL) ec->glyphs++;
        }
        return 1;
    }
    umber_instance *i = instance(g);
    if (i == NULL) return starved(g, "instances");
    memcpy(i->clip, clip, 4 * sizeof *clip);
    i->box[0] = c->x, i->box[1] = c->y, i->box[2] = c->w, i->box[3] = c->h;
    memcpy(i->radii, c->radii, sizeof i->radii);
    straight(c->colour, i->c0);
    i->meta[2] = c->element;
    float grow = 1;
    bool keep = c->w > 0 && c->h > 0;
    switch (c->kind) {
    case UMBER_FILL:
        i->meta[0] = UMBER_I_FILL;
        break;
    case UMBER_PUNCH:
        /* opaque black, which the punch's blend reads as coverage alone */
        i->meta[0] = UMBER_I_FILL;
        i->c0[0] = i->c0[1] = i->c0[2] = 0, i->c0[3] = 1;
        break;
    case UMBER_GRADIENT: {
        i->meta[0] = UMBER_I_GRADIENT;
        straight(c->colour2, i->c1);
        float ux = cosf(c->p[0] * 3.14159265f / 180.0f), uy = sinf(c->p[0] * 3.14159265f / 180.0f);
        float length = fabsf(c->w * ux) + fabsf(c->h * uy);
        i->p0[0] = length > 0 ? ux / length : 0, i->p0[1] = length > 0 ? uy / length : 0;
        break;
    }
    case UMBER_BORDER:
        i->meta[0] = UMBER_I_BORDER;
        i->p0[0] = c->p[0];
        keep = keep && c->p[0] > 0;
        break;
    case UMBER_ARC:
        i->meta[0] = UMBER_I_ARC;
        i->p0[0] = c->p[0], i->p0[1] = c->p[1], i->p0[2] = c->p[2];
        keep = keep && c->p[0] > 0 && c->p[2] > 0;
        break;
    case UMBER_SHADOW: {
        float blur = c->p[0];
        if (blur < 0.5f) {
            i->meta[0] = UMBER_I_FILL;
            break;
        }
        i->meta[0] = UMBER_I_SHADOW;
        float radius = fmaxf(fmaxf(c->radii[0], c->radii[1]), fmaxf(c->radii[2], c->radii[3]));
        i->p0[0] = blur, i->p0[1] = roundf(fminf(radius, fminf(c->w, c->h) / 2));
        grow = ceilf(blur * 1.5f) + 1;
        break;
    }
    case UMBER_IMAGE:
        i->meta[0] = UMBER_I_IMAGE;
        i->meta[1] = c->ref;
        i->p1[0] = 0, i->p1[1] = 0, i->p1[2] = 1, i->p1[3] = 1;
        keep = keep && umber_has_image(g, c->ref);
        break;
    case UMBER_LENS: {
        uint32_t l = 0;
        while (lenses != NULL && l < lenses->count && lenses->at[l] != k) l++;
        if (lenses == NULL || l == lenses->count) {
            /* its fallbacks draw in its place */
            g->instance_count--;
            return 1;
        }
        const umber_take *t = &lenses->takes[l];
        const umber_lens *lens = lens_of(frame, c);
        i->meta[0] = UMBER_I_LENS;
        i->meta[1] = l;
        memcpy(i->c1, lens->tint, sizeof i->c1);
        bool rim = lens->band > 0;
        i->p0[0] = rim ? lens->reach : 0, i->p0[1] = rim ? lens->band : 0, i->p0[2] = lens->opacity;
        i->p0[3] = (g->faults & UMBER_FAULT_UNDITHERED) ? 0 : 1;
        i->p1[0] = (float)t->region[0], i->p1[1] = (float)t->region[1], i->p1[2] = (float)t->region[2], i->p1[3] = (float)t->region[3];
        i->p2[0] = lens->vivid, i->p2[1] = rim ? lens->scatter : 0;
        bool folded = lens->waist > 0 && lens->span > 0;
        i->c0[0] = folded ? lens->fold : 0, i->c0[1] = folded ? lens->waist : 0, i->c0[2] = folded ? lens->span : 1, i->c0[3] = 0;
        *skip = k + 1 + lens->fallbacks;
        break;
    }
    default:
        keep = false;
    }
    if (turned != NULL) {
        /* the fragment shader turns each pixel back into the shape's own frame */
        float b[4];
        turned_bounds(turned, x0 - grow, y0 - grow, x1 + grow, y1 + grow, b);
        x0 = b[0] + grow, y0 = b[1] + grow, x1 = b[2] - grow, y1 = b[3] - grow;
        i->p2[0] = turned->cosine, i->p2[1] = turned->sine, i->p2[2] = turned->cx, i->p2[3] = turned->cy;
        i->meta[3] |= UMBER_TURNED;
    }
    if (!keep || !place(i, x0 - grow, y0 - grow, x1 + grow, y1 + grow)) {
        g->instance_count--;
        return 1;
    }
    count(r, ec, i);
    return 1;
}

/* Ends the draw that started at instance *FIRST, if it holds any: false where there is no memory. */
static bool end_draw(umber *g, uint32_t *first, bool punching) {
    if (g->instance_count == *first) return true;
    umber_op *o = op(g);
    if (o == NULL) return false;
    *o = (umber_op){.kind = UMBER_OP_DRAW, .first = *first, .count = g->instance_count - *first, .punch = punching};
    *first = g->instance_count;
    return true;
}

static int overlay_made(umber *g, const umber_overlay_view *view);

/* FRAME's instances and passes, then, where VIEW is not NULL, the overlay's over them: 1, 0 where
 * the atlas filled and was emptied, or -1 on failure with the reason in g->error. */
static int intake(umber *g, const umber_frame *frame, umber_record *r, const umber_overlay_view *view) {
    g->instance_count = 0;
    g->op_count = 0;
    r->instances = 0;
    r->element_count = 0;
    r->lenses = r->lens_fallbacks = 0;
    r->lens_row_count = 0;
    r->texts_past_box = 0;
    r->overlay_commands = r->overlay_instances = 0;
    r->overlay_ns = 0;
    planned lenses = {0};
    uint64_t bytes = 0;
    bool no_lenses = g->backend != NULL && g->backend->ops->no_lenses;
    for (uint32_t k = 0; k < frame->count; k++) {
        const umber_command *c = &frame->commands[k];
        if (c->kind != UMBER_LENS) continue;
        const umber_lens *lens = lens_of(frame, c);
        if (lens == NULL || lens->opacity <= 0) {
            lens_row(r, k, c, lens == NULL ? UMBER_LENS_UNNAMED : UMBER_LENS_UNSEEN, NULL);
            continue;
        }
        umber_take t = {.lens = lenses.count, .element = c->element};
        uint64_t cost = plan_lens(c, lens, g->faults, &t);
        uint32_t outcome = no_lenses                       ? UMBER_LENS_NO_BACKDROPS
                           : lenses.count == UMBER_MAX_LENSES ? UMBER_LENS_TOO_MANY
                           : bytes + cost > LENS_BUDGET       ? UMBER_LENS_PAST_BUDGET
                           : lens->backdrop > k               ? UMBER_LENS_BACKDROP_AFTER
                                                              : UMBER_LENS_GLASS;
        lens_row(r, k, c, outcome, &t);
        if (outcome != UMBER_LENS_GLASS) {
            r->lens_fallbacks++;
            continue;
        }
        bytes += cost;
        lenses.at[lenses.count] = k;
        lenses.backdrop[lenses.count] = lens->backdrop;
        lenses.takes[lenses.count++] = t;
    }
    r->lenses = lenses.count;
    uint32_t taken = 0, first = 0, skip = 0;
    bool punching = false;
    turn turning = {0};
    uint32_t unturned = 0;  /* commands before it draw unturned: the lenses met and their fallbacks, nested or not */
    /* each element's CPU time, counted from one element's commands to the next's */
    bool timed = (r->recorded & UMBER_RECORD_ELEMENTS) != 0;
    umber_element_cost *timing = NULL;
    uint64_t since = timed ? now_ns() : 0;
    for (uint32_t k = 0; k <= frame->count; k++) {
        /* backdrops taken before command K: what the frame holds when it is about to draw */
        for (uint32_t l = 0; l < lenses.count; l++) {
            if (lenses.backdrop[l] != k || (taken & (1u << l))) continue;
            if (!end_draw(g, &first, punching)) return starved(g, "passes");
            umber_op *o = op(g);
            if (o == NULL) return starved(g, "passes");
            *o = (umber_op){.kind = UMBER_OP_TAKE, .take = lenses.takes[l]};
            taken |= 1u << l;
        }
        if (k == frame->count) break;
        const umber_command *c = &frame->commands[k];
        if (k < skip) continue;
        if ((c->kind == UMBER_PUNCH) != punching) {
            /* a punch draws through a blend of its own, so it starts and ends a draw */
            if (!end_draw(g, &first, punching)) return starved(g, "passes");
            punching = c->kind == UMBER_PUNCH;
        }
        umber_element_cost *ec = cost_of(r, c->element);
        if (timed && ec != timing) {
            uint64_t t = now_ns();
            if (timing != NULL) timing->cpu_ns += t - since;
            since = t, timing = ec;
        }
        float clip[4];
        clip_of(frame->clips, frame->clip_count, c->clip, clip);
        if (c->kind == UMBER_TURN) turning = turn_of(c, k);
        if (c->kind == UMBER_LENS) {
            /* its fallbacks draw where and as it would, unturned, whether it draws or not */
            const umber_lens *lens = lens_of(frame, c);
            uint32_t end = k + 1 + (lens != NULL ? lens->fallbacks : 0);
            if (end > unturned) unturned = end;
        }
        const turn *turned = k < turning.until && k >= unturned && turns(c) ? &turning : NULL;
        if (ec != NULL) {
            float b[4] = {c->x, c->y, c->x + c->w, c->y + c->h};
            if (turned != NULL) turned_bounds(turned, c->x, c->y, c->x + c->w, c->y + c->h, b);
            ec->commands++;
            /* a turn draws nothing: its box is no element's */
            if (c->kind != UMBER_TURN) grow_box(ec, fmaxf(b[0], clip[0]), fmaxf(b[1], clip[1]), fminf(b[2], clip[2]), fminf(b[3], clip[3]));
        }
        int took = take_in(g, k, c, clip, ec, r, frame, &lenses, &skip, true, turned);
        if (took <= 0) return took;
    }
    if (timing != NULL) timing->cpu_ns += now_ns() - since;
    if (view != NULL) {
        /* the frame's own commands are in, its rows whole: the overlay's draw over them */
        /* the overlay's commands join the frame's last draw, which a punch's blend ends */
        if (punching && !end_draw(g, &first, punching)) return starved(g, "passes");
        punching = false;
        int made = overlay_made(g, view);
        if (made <= 0) return made;
        uint64_t t0 = now_ns();
        const overlay *o = &g->over;
        uint32_t own = r->instances;
        turning = (turn){0};
        for (uint32_t k = 0; k < o->count; k++) {
            const umber_command *c = &o->commands[k];
            if (c->kind == UMBER_TURN) turning = turn_of(c, k);
            if (c->kind == UMBER_LENS || c->kind == UMBER_PUNCH) continue;
            float clip[4];
            clip_of(o->clips, o->clip_count, c->clip, clip);
            const turn *turned = k < turning.until && turns(c) ? &turning : NULL;
            int took = take_in(g, k, c, clip, NULL, r, frame, NULL, &skip, false, turned);
            if (took <= 0) return took;
        }
        r->overlay_commands = o->count;
        r->overlay_instances = r->instances - own;
        r->instances = own;
        r->overlay_ns = o->call_ns + (now_ns() - t0);
    }
    if (!end_draw(g, &first, punching)) return starved(g, "passes");
    return 1;
}

/* FRAME's instances and passes, and the overlay's where VIEW is not NULL, its atlas placed again where it filled. */
static int intake_whole(umber *g, const umber_frame *frame, umber_record *r, const umber_overlay_view *view) {
    int taken = intake(g, frame, r, view);
    /* the atlas filled and was emptied: the frame's glyphs are placed again into it */
    if (taken == 0) taken = intake(g, frame, r, view);
    if (taken != 0) return taken > 0;
    snprintf(g->error, sizeof g->error, "the frame's text does not fit the glyph atlas");
    return 0;
}

static void overlay_keep(umber *g, const umber_record *r);
static const umber_record *overlay_finished(umber *g);
static uint64_t overlay_before_frame(umber *g, umber_target *target, uint64_t *polled);

/* Draws FRAME into TARGET, its record into R. A frame umber_prepare draws leaves what layout
 * measured for the next frame's record, and is no frame umber_finish finishes unasked. */
static int draw(umber *g, umber_target *target, const umber_frame *frame, umber_record *r, bool preparing) {
    bool background = target->background != 0;
    memset(r, 0, offsetof(umber_record, elements));
    r->frame = g->frame++;
    r->recorded = r != &g->scratch[background] ? g->recording : 0;
    r->commands = frame->count;
    /* a text that could not be measured, shaped or rendered left the frame laid out without it */
    const char *text_failed = umber_text_error(g->text);
    if (text_failed != NULL) {
        snprintf(g->error, sizeof g->error, "%s", text_failed);
        return 0;
    }
    for (uint32_t i = 0; background && i < frame->count; i++) {
        if (frame->commands[i].kind == UMBER_TEXT) {
            snprintf(g->error, sizeof g->error, "a background target draws no text: command %u is one", i);
            return 0;
        }
    }
    umber_overlay_view view, *viewing = NULL;
    uint64_t polled = 0;  /* reading earlier frames' GPU times for the overlay, which a driver may block in */
    if (g->over.draw != NULL && !background && !preparing) {
        uint64_t p0 = now_ns();
        int w = 0, h = 0;
        if (target->backend->ops->size != NULL) target->backend->ops->size(target, &w, &h);
        view = (umber_overlay_view){.frame = frame, .record = r, .finished = overlay_finished(g), .width = w, .height = h};
        viewing = &view;
        polled = now_ns() - p0;
    }
    g->over.call_ns = 0;
    uint64_t t0 = now_ns();
    if (!intake_whole(g, frame, r, viewing)) return 0;
    uint64_t t1 = now_ns();
    umber_plan plan = {.frame = r->frame, .recording = r->recorded, .instances = g->instances, .instance_count = g->instance_count,
                       .ops = g->ops, .op_count = g->op_count};
    float clear[4];
    straight(frame->clear, clear);
    for (int k = 0; k < 3; k++) plan.clear[k] = clear[k] * clear[3];
    plan.clear[3] = clear[3];
    /* a background frame leaves the atlas's changes, the text's counts and the images' bytes to the
     * next frame drawn into a window or an offscreen target */
    if (!background) {
        plan.atlas = umber_text_atlas(g->text, plan.atlas_dirty);
        umber_text_take(g->text, r);
        if (!preparing) umber_text_take_measuring(g->text, r);
        r->image_bytes = g->image_bytes;
        g->image_bytes = 0;
    }
    uint64_t t2 = now_ns();
    r->cpu_ns[UMBER_SPAN_INTAKE] = t1 - t0 - r->overlay_ns;
    r->cpu_ns[UMBER_SPAN_BATCH] = t2 - t1;
    uint64_t waited = viewing != NULL ? overlay_before_frame(g, target, &polled) : 0;
    r->overlay_ns += polled;
    int drawn = g->backend->ops->frame(g->backend, target, &plan, r);
    if (!drawn) {
        snprintf(g->error, sizeof g->error, "%s", g->backend->ops->error(g->backend));
        return 0;
    }
    /* waiting for a slot to draw into is the present span's, whether umber or the backend waited */
    r->cpu_ns[UMBER_SPAN_PRESENT] += waited;
    if (!background) {
        if (drawn == UMBER_FRAME_DRAWN) {
            umber_text_uploaded(g->text);
        } else {
            /* nothing went up: the atlas's changes and the images' bytes wait for the next frame drawn */
            g->image_bytes = r->image_bytes;
        }
        if (!preparing) g->last = r;
    }
    r->memory_allocated = g->backend->ops->memory(g->backend);
    if (viewing != NULL && drawn == UMBER_FRAME_DRAWN) overlay_keep(g, r);
    return 1;
}

int umber_draw(umber *g, umber_target *target, const umber_frame *frame, umber_record *record) {
    return draw(g, target, frame, record != NULL ? record : &g->scratch[target->background != 0], false);
}

int umber_prepare(umber *g, const umber_frame *frame) {
    static umber_record scratch;
    if (g->backend == NULL || g->backend->ops->prepare == NULL) {
        memset(&scratch, 0, offsetof(umber_record, elements));
        int made = intake_whole(g, frame, &scratch, NULL);
        /* what preparing shaped and placed is its own, not the next frame's; what layout measured
         * before it stays for the next frame's record */
        umber_text_take(g->text, &scratch);
        g->instance_count = g->op_count = 0;
        return made;
    }
    /* drawn once, out of sight, into a target that holds every command, and waited for: its text
     * placed and its glyphs and images uploaded, every texture it reads read once, then its lenses'
     * textures made in each slot of the frames in flight */
    float right = 1, bottom = 1;
    for (uint32_t i = 0; i < frame->count; i++) {
        const umber_command *c = &frame->commands[i];
        right = c->x + c->w > right ? c->x + c->w : right;
        bottom = c->y + c->h > bottom ? c->y + c->h : bottom;
    }
    int w = right < PREPARED_MOST ? (int)ceilf(right) : PREPARED_MOST, h = bottom < PREPARED_MOST ? (int)ceilf(bottom) : PREPARED_MOST;
    char why[256] = "";
    umber_target *t = g->backend->ops->offscreen(g->backend, w, h, 0, why, sizeof why);
    if (t == NULL) {
        snprintf(g->error, sizeof g->error, "preparing: %s", why);
        return 0;
    }
    int made = draw(g, t, frame, &scratch, true) && umber_finish(g, &scratch);
    /* closed first, so the backend frees its target, whose frame has finished, along with the rest */
    g->backend->ops->close_target(t);
    umber_plan plan = {.ops = g->ops, .op_count = g->op_count};
    if (made && !g->backend->ops->prepare(g->backend, &plan)) {
        snprintf(g->error, sizeof g->error, "preparing: %s", g->backend->ops->error(g->backend));
        made = 0;
    }
    return made;
}

/* Gives each element's row the GPU time of the passes of its own, however often RECORD is finished. */
static void credit_passes(umber_record *record) {
    for (uint32_t e = 0; e < record->element_count; e++) record->elements[e].gpu_ns = 0;
    for (uint32_t p = 0; p < record->pass_count; p++) {
        if (record->passes[p].element == 0) continue;
        umber_element_cost *c = cost_of(record, record->passes[p].element);
        if (c != NULL) c->gpu_ns += record->passes[p].gpu_ns;
    }
}

int umber_finish(umber *g, umber_record *record) {
    if (record == NULL) record = g->last;
    /* no visible frame drawn: nothing to finish */
    if (record == NULL) return 1;
    if (!g->backend->ops->finish(g->backend, record)) {
        snprintf(g->error, sizeof g->error, "%s", g->backend->ops->error(g->backend));
        return 0;
    }
    credit_passes(record);
    /* the overlay's copy of the frame's record finished with it */
    overlay *o = &g->over;
    for (uint32_t k = 0; o->draw != NULL && k < KEPT_RECORDS; k++) {
        if (o->state[k] != KEPT_WAITING || o->kept[k]->frame != record->frame) continue;
        memcpy(o->kept[k], record, sizeof *record);
        o->state[k] = KEPT_FINISHED;
    }
    return 1;
}

/* the overlay ---------------------------------------------------------------------------------- */

static void overlay_free(overlay *o) {
    free(o->commands);
    free(o->clips);
    while (o->texts != NULL) {
        over_text *next = o->texts->next;
        free(o->texts);
        o->texts = next;
    }
    for (int k = 0; k < KEPT_RECORDS; k++) free(o->kept[k]);
    memset(o, 0, sizeof *o);
}

int umber_overlay(umber *g, umber_overlay_draw draw, void *data) {
    overlay *o = &g->over;
    if (draw == NULL) {
        overlay_free(o);
        return 1;
    }
    for (int k = 0; k < KEPT_RECORDS; k++) {
        if (o->kept[k] == NULL) o->kept[k] = malloc(sizeof *o->kept[k]);
        if (o->kept[k] == NULL) {
            overlay_free(o);
            snprintf(g->error, sizeof g->error, "the overlay's records: no memory");
            return 0;
        }
    }
    o->draw = draw, o->data = data, o->sink.g = g;
    return 1;
}

/* Keeps a copy of R, a frame just drawn, until its GPU times come. */
static void overlay_keep(umber *g, const umber_record *r) {
    overlay *o = &g->over;
    memcpy(o->kept[o->next], r, sizeof *r);
    o->state[o->next] = KEPT_WAITING;
    o->next = (o->next + 1) % KEPT_RECORDS;
}

/* Asks the backend, without waiting, for the GPU times of each kept record still waiting for them. */
static void overlay_poll(umber *g) {
    overlay *o = &g->over;
    for (int k = 0; k < KEPT_RECORDS && g->backend->ops->finished != NULL; k++) {
        if (o->state[k] != KEPT_WAITING) continue;
        int got = g->backend->ops->finished(g->backend, o->kept[k]);
        if (got > 0) credit_passes(o->kept[k]);
        o->state[k] = got > 0 ? KEPT_FINISHED : got < 0 ? KEPT_NONE : KEPT_WAITING;
    }
}

/* The newest kept record whose GPU times have come, asking the backend for them without waiting;
 * NULL where none has. */
static const umber_record *overlay_finished(umber *g) {
    overlay_poll(g);
    const overlay *o = &g->over;
    const umber_record *newest = NULL;
    for (int k = 0; k < KEPT_RECORDS; k++) {
        if (o->state[k] == KEPT_FINISHED && (newest == NULL || o->kept[k]->frame > newest->frame)) newest = o->kept[k];
    }
    return newest;
}

/* Reads the GPU times of the kept frames a frame about to draw into TARGET would let go unread: adds
 * the time asking for them took to *POLLED, and gives how long it waited. A frame drawn into a lane
 * whose every slot holds an unfinished frame waits for the oldest of them and takes its slot,
 * timestamps and all; with the ring full, that oldest kept frame is waited for first, a wait the
 * frame's drawing would make all the same, and its times read. The wait is the frame's, which its
 * present span holds. */
static uint64_t overlay_before_frame(umber *g, umber_target *target, uint64_t *polled) {
    uint64_t p0 = now_ns();
    overlay_poll(g);
    *polled += now_ns() - p0;
    overlay *o = &g->over;
    if (g->backend->ops->ready == NULL || g->backend->ops->ready(target)) return 0;
    int oldest = -1;
    for (int k = 0; k < KEPT_RECORDS; k++) {
        if (o->state[k] == KEPT_WAITING && (oldest < 0 || o->kept[k]->frame < o->kept[oldest]->frame)) oldest = k;
    }
    if (oldest < 0) return 0;
    uint64_t own = o->kept[oldest]->cpu_ns[UMBER_SPAN_WAIT], t0 = now_ns();
    if (g->backend->ops->finish(g->backend, o->kept[oldest])) {
        /* the kept frame's own wait span is its caller's to fill, by umber_finish */
        o->kept[oldest]->cpu_ns[UMBER_SPAN_WAIT] = own;
        credit_passes(o->kept[oldest]);
        o->state[oldest] = KEPT_FINISHED;
    }
    return now_ns() - t0;
}

/* Has the overlay give its commands over VIEW, the frame's commands just taken in: 1, or -1 where it
 * found no memory for them. A frame taken in again calls it again, its rows made anew. */
static int overlay_made(umber *g, const umber_overlay_view *view) {
    overlay *o = &g->over;
    o->count = o->clip_count = 0;
    o->starved = false;
    for (over_text *t = o->texts; t != NULL; t = t->next) t->used = 0;
    uint64_t t0 = now_ns();
    o->draw(o->data, view, &o->sink);
    o->call_ns += now_ns() - t0;
    return o->starved ? starved(g, "overlay's commands") : 1;
}

umber_command *umber_overlay_command(umber_overlay_sink *sink) {
    overlay *o = &sink->g->over;
    if (o->count == o->capacity) {
        uint32_t capacity = o->capacity ? 2 * o->capacity : 256;
        umber_command *grown = realloc(o->commands, capacity * sizeof *grown);
        if (grown == NULL) {
            o->starved = true;
            return NULL;
        }
        o->commands = grown, o->capacity = capacity;
    }
    umber_command *c = &o->commands[o->count++];
    memset(c, 0, sizeof *c);
    return c;
}

uint16_t umber_overlay_clip(umber_overlay_sink *sink, int32_t x, int32_t y, int32_t w, int32_t h) {
    overlay *o = &sink->g->over;
    if (o->clip_count == UINT16_MAX) {
        o->starved = true;
        return 0;
    }
    if (o->clip_count == o->clip_capacity) {
        uint32_t capacity = o->clip_capacity ? 2 * o->clip_capacity : 64;
        int32_t *grown = realloc(o->clips, capacity * 4 * sizeof *grown);
        if (grown == NULL) {
            o->starved = true;
            return 0;
        }
        o->clips = grown, o->clip_capacity = capacity;
    }
    int32_t *c = &o->clips[4 * o->clip_count++];
    c[0] = x, c[1] = y, c[2] = w, c[3] = h;
    return (uint16_t)o->clip_count;
}

const char *umber_overlay_text(umber_overlay_sink *sink, const char *text, uint32_t length) {
    overlay *o = &sink->g->over;
    over_text *t = o->texts;
    while (t != NULL && t->capacity - t->used < length) t = t->next;
    if (t == NULL) {
        size_t capacity = length > OVER_TEXT_BLOCK ? length : OVER_TEXT_BLOCK;
        t = malloc(sizeof *t + capacity);
        if (t == NULL) {
            o->starved = true;
            return NULL;
        }
        t->used = 0, t->capacity = capacity, t->next = o->texts;
        o->texts = t;
    }
    char *at = t->bytes + t->used;
    memcpy(at, text, length);
    t->used += length;
    return at;
}

/* the record ---------------------------------------------------------------------------------- */

size_t umber_record_json(const umber_record *r, char *out, size_t capacity) {
    static const char *spans[UMBER_SPANS] = {"intake", "batch", "upload", "record", "submit", "present", "wait"};
    static const char *outcomes[] = {"glass", "no-backdrops", "too-many", "past-budget", "backdrop-after", "unnamed", "unseen"};
    size_t n = 0;
#define PUT(...) n += (size_t)snprintf(out + (n < capacity ? n : capacity), n < capacity ? capacity - n : 0, __VA_ARGS__)
    PUT("{\"frame\":%llu,\"recorded\":%u,\"cpu_ns\":{", (unsigned long long)r->frame, r->recorded);
    for (int s = 0; s < UMBER_SPANS; s++) PUT("%s\"%s\":%llu", s ? "," : "", spans[s], (unsigned long long)r->cpu_ns[s]);
    PUT("},\"gpu_ns\":%llu,\"passes\":[", (unsigned long long)r->gpu_ns);
    for (uint32_t p = 0; p < r->pass_count; p++) {
        PUT("%s{\"name\":\"%s\",\"element\":%u,\"gpu_ns\":%llu}", p ? "," : "", r->passes[p].name, r->passes[p].element,
            (unsigned long long)r->passes[p].gpu_ns);
    }
    PUT("],\"counts\":{\"commands\":%u,\"instances\":%u,\"draws\":%u,\"pipeline_binds\":%u,\"descriptor_binds\":%u,"
        "\"pass_breaks\":%u,\"lenses\":%u,\"lens_fallbacks\":%u,\"bytes_uploaded\":%llu,\"instance_bytes\":%llu,"
        "\"glyph_bytes\":%llu,\"image_bytes\":%llu,\"atlas_hits\":%u,\"atlas_misses\":%u,\"atlas_evictions\":%u,"
        "\"runs_shaped\":%u,\"run_hits\":%u,\"glyphs_shaped\":%u,\"glyphs_drawn\":%u,\"texts_past_box\":%u,"
        "\"texts_measured\":%u,\"measure_runs_shaped\":%u,\"measure_run_hits\":%u,\"memory_allocated\":%llu},"
        "\"recovered\":{\"devices\":%u,\"memory\":%u,\"surfaces\":%u,\"cpu\":%u},\"elements\":[",
        r->commands, r->instances, r->draws, r->pipeline_binds, r->descriptor_binds, r->pass_breaks, r->lenses,
        r->lens_fallbacks, (unsigned long long)r->bytes_uploaded, (unsigned long long)r->instance_bytes,
        (unsigned long long)r->glyph_bytes, (unsigned long long)r->image_bytes, r->atlas_hits, r->atlas_misses,
        r->atlas_evictions, r->runs_shaped, r->run_hits, r->glyphs_shaped, r->glyphs_drawn, r->texts_past_box,
        r->texts_measured, r->measure_runs_shaped, r->measure_run_hits, (unsigned long long)r->memory_allocated,
        r->recovered_devices, r->recovered_memory, r->recovered_surfaces, r->recovered_cpu);
    for (uint32_t e = 0; e < r->element_count; e++) {
        const umber_element_cost *c = &r->elements[e];
        PUT("%s[%u,%u,%u,%u,%llu,%llu,%llu,%g,%g,%g,%g]", e ? "," : "", c->element, c->commands, c->instances, c->glyphs,
            (unsigned long long)c->pixels, (unsigned long long)c->gpu_ns, (unsigned long long)c->cpu_ns, c->box[0], c->box[1],
            c->box[2], c->box[3]);
    }
    PUT("],\"lens_rows\":[");
    for (uint32_t l = 0; l < r->lens_row_count; l++) {
        const umber_lens_row *w = &r->lens_rows[l];
        PUT("%s[%u,%u,\"%s\",%g,%g,%g,%g,%d,%d,%d,%d]", l ? "," : "", w->element, w->command,
            w->outcome < sizeof outcomes / sizeof *outcomes ? outcomes[w->outcome] : "unknown", w->box[0], w->box[1], w->box[2],
            w->box[3], w->region[0], w->region[1], w->region[2], w->region[3]);
    }
    PUT("],\"overlay\":{\"commands\":%u,\"instances\":%u,\"cpu_ns\":%llu}}", r->overlay_commands, r->overlay_instances,
        (unsigned long long)r->overlay_ns);
#undef PUT
    return n;
}
