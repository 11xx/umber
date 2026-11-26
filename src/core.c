/* umber's core: command intake, lens planning, overlay hooks and frame records. */
#define _POSIX_C_SOURCE 199309L
#include "backend.h"
#include "text.h"

#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum {
    LARGEST_FACTOR = 16,
    LENS_BUDGET = 128 << 20, /* blur textures a frame's lenses may hold together */
    PREPARED_MOST = 4096, /* max side for umber_prepare's offscreen target */
    KEPT_RECORDS = 4, /* ring of recent frame records kept for overlays */
    OVER_TEXT_BLOCK = 64 << 10,
};

typedef enum intake_status {
    INTAKE_FAILED = -1,
    INTAKE_DONE = 1,
} intake_status;

_Static_assert(offsetof(umber_record, passes) < offsetof(umber_record, lens_rows) &&
                   offsetof(umber_record, lens_rows) < offsetof(umber_record, elements) &&
                   offsetof(umber_record, elements) + sizeof(((umber_record *)0)->elements) == sizeof(umber_record),
               "passes, lens_rows and elements must be the trailing fields of umber_record");

static const char *const SPAN_NAMES[] = {"intake", "batch", "upload", "record", "submit", "present", "wait"};
static const char *const KIND_NAMES[] = {
    "fill", "gradient", "border", "arc", "shadow", "image", "glyph", "lens", "punch",
};
static const char *const LENS_OUTCOMES[] = {
    "glass", "no-backdrops", "too-many", "past-budget", "backdrop-after", "unnamed", "unseen", "disabled",
};

_Static_assert(sizeof SPAN_NAMES / sizeof *SPAN_NAMES == UMBER_SPANS, "SPAN_NAMES must match UMBER_SPANS");
_Static_assert(sizeof KIND_NAMES / sizeof *KIND_NAMES == UMBER_STAT_KINDS, "KIND_NAMES must match UMBER_STAT_KINDS");
_Static_assert(sizeof LENS_OUTCOMES / sizeof *LENS_OUTCOMES == UMBER_LENS_DISABLED + 1,
               "LENS_OUTCOMES must cover umber_lens_outcome");

typedef struct over_text {
    struct over_text *next;
    size_t used;
    size_t capacity;
    char bytes[];
} over_text;

struct umber_overlay_sink {
    umber *g;
};

typedef struct overlay {
    umber_overlay_draw draw;
    void *data;
    umber_overlay_sink sink;
    umber_command *commands;
    uint32_t count;
    uint32_t capacity;
    int32_t *clips;
    uint32_t clip_count;
    uint32_t clip_capacity;
    over_text *texts;
    bool starved;
    umber_record *kept[KEPT_RECORDS];
    enum { KEPT_NONE, KEPT_WAITING, KEPT_FINISHED } state[KEPT_RECORDS];
    uint32_t next;
} overlay;

typedef struct frame_overlay {
    umber_overlay_view view;
    uint64_t intake_ns;
    uint64_t polled_ns;
    uint64_t waited_ns;
} frame_overlay;

typedef struct overflow_set {
    uint32_t *ids;
    uint32_t *table;
    uint32_t count;
    uint32_t capacity;
    uint32_t table_cap;
    uint64_t frame;
    bool valid;
    bool incomplete;
} overflow_set;

struct umber {
    uint64_t id;
    umber_backend *backend;
    umber_text *text;
    umber_instance *instances;
    uint32_t instance_capacity;
    uint32_t instance_count;
    umber_op *ops;
    uint32_t op_capacity;
    uint32_t op_count;
    umber_placed *placed;
    int placed_capacity;
    bool images[UMBER_IMAGES + 1];
    uint64_t image_bytes; /* uploaded since the last visible frame */
    uint64_t atlas_generation;
    umber_glass glass;
    uint32_t recording;
    uint32_t faults;
    umber_record *last; /* last unfinished visible draw's record, for umber_finish(g, NULL) */
    uint64_t last_visible_frame;
    bool last_visible_valid;
    umber_record scratch[2]; /* fallback records when caller passes NULL (front, background) */
    overflow_set overflow[2]; /* latest submitted overflow set per lane (0: visible, 1: background) */
    overflow_set overflow_staging; /* in-progress draw scratch; swapped on submission success */
    overlay over;
    char error[256];
};

static _Atomic uint64_t next_core_id;

static uint64_t now_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

static void overlay_free(overlay *o);

umber *umber_open(umber_backend *backend, const umber_face *faces, int face_count, char *why, size_t why_size) {
    if (backend != NULL && backend->core != NULL) {
        snprintf(why, why_size, "the backend already has an attached core");
        return NULL;
    }
    umber *g = calloc(1, sizeof *g);
    if (g == NULL) {
        snprintf(why, why_size, "no memory for umber");
        return NULL;
    }
    g->id = atomic_fetch_add_explicit(&next_core_id, 1, memory_order_relaxed) + 1;
    g->text = umber_text_open(faces, face_count, why, why_size);
    if (g->text == NULL) {
        umber_close(g);
        return NULL;
    }
    g->backend = backend;
    if (backend != NULL) {
        backend->core = g;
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
    g->atlas_generation = umber_text_atlas_generation(t);
    if (g->backend != NULL) {
        g->backend->atlas_generation++;
    }
    return 1;
}

uint64_t umber_atlas_generation(umber_backend *b) {
    if (b->core != NULL) {
        uint64_t generation = umber_text_atlas_generation(b->core->text);
        if (generation != b->core->atlas_generation) {
            b->core->atlas_generation = generation;
            b->atlas_generation++;
        }
    }
    return b->atlas_generation;
}

const uint8_t *umber_atlas_pixels(umber_backend *b, int32_t dirty[4]) {
    return b->core != NULL ? umber_text_atlas(b->core->text, dirty) : NULL;
}

void umber_glass_mode(umber *g, umber_glass mode) {
    if (mode == UMBER_GLASS_FULL || mode == UMBER_GLASS_REDUCED || mode == UMBER_GLASS_FALLBACK) {
        g->glass = mode;
    }
}

void umber_recording(umber *g, uint32_t what) {
    g->recording = what & (UMBER_RECORD_ELEMENTS | UMBER_RECORD_PASSES | UMBER_RECORD_LENSES | UMBER_RECORD_KINDS);
}

void umber_faults(umber *g, uint32_t faults) {
    g->faults = faults & (UMBER_FAULT_UNDITHERED | UMBER_FAULT_COARSE | UMBER_FAULT_ALIASED | UMBER_FAULT_UNBLURRED);
}

static void overflow_free(overflow_set *s) {
    free(s->ids);
    free(s->table);
    memset(s, 0, sizeof *s);
}

void umber_close(umber *g) {
    if (g == NULL) {
        return;
    }
    if (g->backend != NULL) {
        g->backend->core = NULL;
        g->backend->atlas_generation++;
    }
    overlay_free(&g->over);
    umber_text_close(g->text);
    free(g->instances);
    free(g->ops);
    free(g->placed);
    overflow_free(&g->overflow[0]);
    overflow_free(&g->overflow[1]);
    overflow_free(&g->overflow_staging);
    free(g);
}

const char *umber_error(const umber *g) {
    return g->error;
}

void umber_backend_close(umber_backend *backend) {
    if (backend != NULL) {
        backend->ops->destroy(backend);
    }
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

void umber_target_size(const umber_target *t, int *w, int *h) {
    t->backend->ops->size(t, w, h);
}
void umber_target_capture(umber_target *t) {
    t->backend->ops->capture(t);
}
int umber_target_captured(const umber_target *t, int *w, int *h) {
    return t->backend->ops->captured(t, w, h);
}
int umber_target_read(umber_target *t, uint8_t *rgba, size_t capacity) {
    return t->backend->ops->read(t, rgba, capacity);
}
int umber_target_done(umber_target *t) {
    return t->backend->ops->done(t);
}
int umber_target_ready(umber_target *t) {
    return t->backend->ops->ready(t);
}
int umber_background_apart(umber_backend *backend) {
    return backend->ops->apart(backend);
}
int umber_backend_lost(umber_backend *backend) {
    return backend->ops->lost(backend);
}

void umber_target_close(umber_target *t) {
    if (t != NULL) {
        t->backend->ops->close_target(t);
    }
}

int umber_image(umber *g, uint32_t ref, int w, int h, const uint8_t *rgba) {
    if (ref < 1 || ref > UMBER_IMAGES || g->backend == NULL) {
        snprintf(g->error, sizeof g->error, "image %u: a backend and a valid image slot are required", ref);
        return 0;
    }
    if (w < 1 || h < 1 || (size_t)w > SIZE_MAX / 4 / (size_t)h) {
        snprintf(g->error, sizeof g->error, "image %u: invalid RGBA dimensions %dx%d", ref, w, h);
        umber_image_drop(g, ref);
        return 0;
    }
    if (!g->backend->ops->image(g->backend, ref, w, h, rgba)) {
        snprintf(g->error, sizeof g->error, "image %u: %s", ref, g->backend->ops->error(g->backend));
        g->images[ref] = false; /* a failed replacement leaves the slot empty */
        return 0;
    }
    g->images[ref] = true;
    g->image_bytes += (uint64_t)w * (uint64_t)h * 4;
    return 1;
}

int umber_has_image(const umber *g, uint32_t ref) {
    return ref >= 1 && ref <= UMBER_IMAGES && g->images[ref];
}

void umber_image_drop(umber *g, uint32_t ref) {
    if (!umber_has_image(g, ref)) {
        return;
    }
    g->backend->ops->drop_image(g->backend, ref);
    g->images[ref] = false;
}

static bool text_size(float size) {
    return size > 0 && (double)size <= INT_MAX;
}

bool umber_measure_checked(umber *g, const char *text, uint32_t length, float size, int weight, uint32_t family,
                           float wrap, uint32_t *breaks, uint32_t capacity, umber_extent *out) {
    if (g == NULL || !text_size(size) || !isfinite(wrap) || length > INT_MAX || (text == NULL && length != 0) ||
        (breaks == NULL && capacity != 0)) {
        return false;
    }
    if (!umber_text_measure(g->text, text != NULL ? text : "", length, size, weight, family, wrap, breaks, capacity,
                            out)) {
        snprintf(g->error, sizeof g->error, "%s", umber_text_error(g->text));
        return false;
    }
    return true;
}

umber_extent umber_measure(umber *g, const char *text, uint32_t length, float size, int weight, uint32_t family,
                           float wrap, uint32_t *breaks, uint32_t capacity) {
    umber_extent out = {0};
    umber_measure_checked(g, text, length, size, weight, family, wrap, breaks, capacity, &out);
    return out;
}

static umber_instance *instance(umber *g) {
    if (g->instance_count == g->instance_capacity) {
        uint32_t capacity = g->instance_capacity ? 2 * g->instance_capacity : 4096;
        umber_instance *grown = realloc(g->instances, capacity * sizeof *grown);
        if (grown == NULL) {
            return NULL;
        }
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
        if (grown == NULL) {
            return NULL;
        }
        g->ops = grown;
        g->op_capacity = capacity;
    }
    return &g->ops[g->op_count++];
}

static void straight(uint32_t c, float out[4]) {
    out[0] = (float)(c & 0xff) / 255.0f;
    out[1] = (float)((c >> 8) & 0xff) / 255.0f;
    out[2] = (float)((c >> 16) & 0xff) / 255.0f;
    out[3] = (float)((c >> 24) & 0xff) / 255.0f;
}

static uint32_t overflow_hash(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

static void overflow_reset(overflow_set *s) {
    if (s->count > 0) {
        memset(s->table, 0, s->table_cap * sizeof *s->table);
        s->count = 0;
    }
    s->incomplete = false;
}

static void overflow_add(overflow_set *s, uint32_t element) {
    if (s == NULL || element == 0) {
        return;
    }
    if ((s->count + 1u) * 2u > s->table_cap) {
        uint32_t nc = s->table_cap ? s->table_cap * 2u : 64u;
        if (nc <= s->table_cap) {
            s->incomplete = true;
            return;
        }
        uint32_t *nt = calloc(nc, sizeof *nt);
        if (nt == NULL) {
            s->incomplete = true;
            return;
        }
        uint32_t mask = nc - 1u;
        for (uint32_t i = 0; i < s->count; i++) {
            uint32_t id = s->ids[i];
            uint32_t idx = overflow_hash(id) & mask;
            while (nt[idx] != 0) {
                idx = (idx + 1u) & mask;
            }
            nt[idx] = id;
        }
        free(s->table);
        s->table = nt;
        s->table_cap = nc;
    }
    uint32_t mask = s->table_cap - 1u;
    uint32_t idx = overflow_hash(element) & mask;
    while (s->table[idx] != 0) {
        if (s->table[idx] == element) {
            return;
        }
        idx = (idx + 1u) & mask;
    }
    if (s->count == s->capacity) {
        uint32_t nc = s->capacity ? s->capacity * 2u : 32u;
        if (nc <= s->capacity) {
            s->incomplete = true;
            return;
        }
        uint32_t *ne = realloc(s->ids, (size_t)nc * sizeof *ne);
        if (ne == NULL) {
            s->incomplete = true;
            return;
        }
        s->ids = ne;
        s->capacity = nc;
    }
    s->table[idx] = element;
    s->ids[s->count++] = element;
}

static overflow_set *overflow_for_frame(umber *g, uint64_t frame) {
    for (int lane = 0; lane < 2; lane++) {
        if (g->overflow[lane].valid && g->overflow[lane].frame == frame) {
            return &g->overflow[lane];
        }
    }
    return NULL;
}

static umber_element_cost *cost_of(umber_record *r, overflow_set *ov, uint32_t element) {
    if (!(r->recorded & UMBER_RECORD_ELEMENTS)) {
        return NULL;
    }
    for (uint32_t i = 0; i < r->element_count; i++) {
        if (r->elements[i].element == element) {
            return &r->elements[i];
        }
    }
    if (r->element_count == UMBER_MAX_ELEMENTS) {
        r->flags |= UMBER_RECORD_ELEMENTS_OVERFLOW;
        overflow_add(ov, element);
        return NULL;
    }
    umber_element_cost *c = &r->elements[r->element_count++];
    memset(c, 0, sizeof *c);
    c->element = element;
    return c;
}

/* Sets I's quad to [x0, x1] x [y0, y1] intersected with I->clip; false if empty. */
static bool place(umber_instance *i, float x0, float y0, float x1, float y1) {
    x0 = fmaxf(x0, i->clip[0]);
    y0 = fmaxf(y0, i->clip[1]);
    x1 = fminf(x1, i->clip[2]);
    y1 = fminf(y1, i->clip[3]);
    if (x1 <= x0 || y1 <= y0) {
        return false;
    }
    i->quad[0] = floorf(x0);
    i->quad[1] = floorf(y0);
    i->quad[2] = ceilf(x1);
    i->quad[3] = ceilf(y1);
    return true;
}

static void grow_box(umber_element_cost *c, float x0, float y0, float x1, float y1) {
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    if (c->box[2] > 0) {
        x0 = fminf(x0, c->box[0]);
        y0 = fminf(y0, c->box[1]);
        x1 = fmaxf(x1, c->box[0] + c->box[2]);
        y1 = fmaxf(y1, c->box[1] + c->box[3]);
    }
    c->box[0] = x0;
    c->box[1] = y0;
    c->box[2] = x1 - x0;
    c->box[3] = y1 - y0;
}

typedef struct turn {
    uint32_t until;
    float cosine;
    float sine;
    float cx;
    float cy;
} turn;

static turn turn_of(const umber_command *c, uint32_t k) {
    float a = c->p[0] * 3.14159265358979f / 180.0f;
    return (turn){
        .until = k + 1 + c->ref,
        .cosine = cosf(a),
        .sine = sinf(a),
        .cx = c->x + 0.5f * c->w,
        .cy = c->y + 0.5f * c->h,
    };
}

static bool turns(const umber_command *c) {
    return c->kind != UMBER_TURN && c->kind != UMBER_TEXT && c->kind != UMBER_LENS;
}

static void turned_bounds(const turn *t, float x0, float y0, float x1, float y1, float out[4]) {
    out[0] = 1e30f;
    out[1] = 1e30f;
    out[2] = -1e30f;
    out[3] = -1e30f;
    for (int corner = 0; corner < 4; corner++) {
        float dx = ((corner & 1) ? x1 : x0) - t->cx;
        float dy = ((corner & 2) ? y1 : y0) - t->cy;
        float x = t->cx + t->cosine * dx - t->sine * dy;
        float y = t->cy + t->sine * dx + t->cosine * dy;
        out[0] = fminf(out[0], x);
        out[1] = fminf(out[1], y);
        out[2] = fmaxf(out[2], x);
        out[3] = fmaxf(out[3], y);
    }
}

static umber_stat_kind stat_kind_of(uint16_t kind) {
    switch (kind) {
    case UMBER_GRADIENT:
        return UMBER_STAT_GRADIENT;
    case UMBER_BORDER:
        return UMBER_STAT_BORDER;
    case UMBER_ARC:
        return UMBER_STAT_ARC;
    case UMBER_SHADOW:
        return UMBER_STAT_SHADOW;
    case UMBER_TEXT:
        return UMBER_STAT_GLYPH;
    case UMBER_IMAGE:
        return UMBER_STAT_IMAGE;
    case UMBER_LENS:
        return UMBER_STAT_LENS;
    case UMBER_PUNCH:
        return UMBER_STAT_PUNCH;
    default:
        return UMBER_STAT_FILL;
    }
}

static uint64_t sat_add_u64(uint64_t a, uint64_t b) {
    return a > UINT64_MAX - b ? UINT64_MAX : a + b;
}

static uint64_t span_u64(float a, float b) {
    double lo = floor((double)a);
    double hi = ceil((double)b);
    if (!isfinite(lo) || !isfinite(hi) || hi <= lo) {
        return 0;
    }
    if (lo >= -(double)(INT64_MAX / 2) && hi <= (double)(INT64_MAX / 2)) {
        return (uint64_t)((int64_t)hi - (int64_t)lo);
    }
    double d = hi - lo;
    return (!isfinite(d) || d >= 18446744073709551616.0) ? UINT64_MAX : (uint64_t)d;
}

static uint64_t instance_pixels(const umber_instance *i) {
    uint64_t w = span_u64(i->quad[0], i->quad[2]);
    uint64_t h = span_u64(i->quad[1], i->quad[3]);
    return w > 0 && h > UINT64_MAX / w ? UINT64_MAX : w * h;
}

typedef struct clear_fold {
    uint32_t clear_rgba;
    bool defer;
    uint32_t deferred_rgba;
    float cover[2];
    umber_element_cost *ec;
    uint64_t other_fill_pixels;
    uint64_t other_ec_pixels;
} clear_fold;

static void count_recorded(umber_record *r, umber_element_cost *c, const umber_instance *i, uint16_t cmd_kind,
                           clear_fold *cf) {
    bool kinds = (r->recorded & UMBER_RECORD_KINDS) != 0;
    if (!kinds && c == NULL) {
        return;
    }
    uint64_t pixels = instance_pixels(i);
    if (kinds) {
        umber_stat_kind kind = stat_kind_of(cmd_kind);
        r->kind_instances[kind]++;
        r->kind_pixels[kind] = sat_add_u64(r->kind_pixels[kind], pixels);
        if (cf != NULL && cf->defer && kind == UMBER_STAT_FILL) {
            cf->other_fill_pixels = sat_add_u64(cf->other_fill_pixels, pixels);
        }
    }
    if (c != NULL) {
        c->instances++;
        c->pixels = sat_add_u64(c->pixels, pixels);
        if (cf != NULL && cf->defer && c == cf->ec) {
            cf->other_ec_pixels = sat_add_u64(cf->other_ec_pixels, pixels);
        }
        if (cmd_kind == UMBER_TEXT) {
            c->glyphs++;
        }
    }
}

/* Maximum distance past a lens box its rim may sample; folded lenses can read full reach + scatter. */
static float rim_reads(const umber_lens *lens, float thick) {
    if (lens->band <= 0) {
        return 0;
    }
    if (lens->waist > 0 && lens->span > 0) {
        return fabsf(lens->reach) + lens->scatter;
    }
    float most = fmaxf(lens->reach, 0);
    float deepest = fminf(lens->band, thick / 2);
    for (int i = 0; i <= 64; i++) {
        float d = deepest * (float)i / 64.0f;
        float k = 1.0f - d / lens->band;
        most = fmaxf(most, -lens->reach * k * k + lens->scatter * k + d - thick);
    }
    return ceilf(most);
}

static uint64_t plan_lens(const umber_command *c, const umber_lens *lens, uint32_t faults, umber_glass glass,
                          umber_take *t) {
    double deviation = (faults & UMBER_FAULT_UNBLURRED) ? 0 : lens->deviation;
    int f = 1;
    while (f * 2 <= LARGEST_FACTOR && f * 2 <= deviation / 3) {
        f *= 2;
    }
    if (faults & UMBER_FAULT_COARSE) {
        f *= 4;
    }
    t->aliased = (faults & UMBER_FAULT_ALIASED) != 0;
    /* tent downsample and linear reconstruction each contribute f^2 / 6 variance */
    double left = deviation * deviation / ((double)f * f) - (f > 1 ? 1.0 / 3.0 : 0.0);
    t->factor = f;
    t->sigma = (float)sqrt(fmax(left, 0.25));
    t->radius = ceilf((glass == UMBER_GLASS_REDUCED ? 2 : 4) * t->sigma);
    float margin = rim_reads(lens, fminf(c->w, c->h)) + (t->radius + 2) * (float)f;
    if (!isfinite(margin) || !isfinite(c->x) || !isfinite(c->y) || !isfinite(c->w) || !isfinite(c->h) || c->w < 0.0f ||
        c->h < 0.0f) {
        return UINT64_MAX;
    }
    double fx0 = floor(((double)c->x - (double)margin) / (double)f);
    double fy0 = floor(((double)c->y - (double)margin) / (double)f);
    double fx1 = ceil(((double)c->x + (double)c->w + (double)margin) / (double)f);
    double fy1 = ceil(((double)c->y + (double)c->h + (double)margin) / (double)f);
    double lim = (double)(INT32_MAX / (4 * f));
    if (fx0 < -lim || fy0 < -lim || fx1 > lim || fy1 > lim || fx1 <= fx0 || fy1 <= fy0) {
        return UINT64_MAX;
    }
    int64_t x0 = (int64_t)fx0 * f;
    int64_t y0 = (int64_t)fy0 * f;
    int64_t rw = (int64_t)fx1 * f - x0;
    int64_t rh = (int64_t)fy1 * f - y0;
    if (x0 < INT32_MIN || y0 < INT32_MIN || x0 > INT32_MAX || y0 > INT32_MAX || rw > INT32_MAX || rh > INT32_MAX) {
        return UINT64_MAX;
    }
    t->region[0] = (int32_t)x0;
    t->region[1] = (int32_t)y0;
    t->region[2] = (int32_t)rw;
    t->region[3] = (int32_t)rh;
    uint64_t lw = (uint64_t)(rw / f);
    uint64_t lh = (uint64_t)(rh / f);
    if (lw > 0 && lh > UINT64_MAX / 16 / lw) {
        return UINT64_MAX;
    }
    return lw * lh * 16;
}

static const umber_lens *lens_of(const umber_frame *frame, const umber_command *c) {
    return c->ref < frame->lens_count ? &frame->lenses[c->ref] : NULL;
}

static intake_status starved(umber *g, const char *what) {
    snprintf(g->error, sizeof g->error, "the frame's %s: no memory", what);
    return INTAKE_FAILED;
}

typedef struct planned {
    uint32_t count;
    uint32_t at[UMBER_MAX_LENSES];
    uint32_t backdrop[UMBER_MAX_LENSES];
    umber_take takes[UMBER_MAX_LENSES];
} planned;

static void lens_row(umber_record *r, uint32_t k, const umber_command *c, uint32_t outcome, const umber_take *t) {
    if (!(r->recorded & (UMBER_RECORD_ELEMENTS | UMBER_RECORD_LENSES)) || r->lens_row_count == UMBER_MAX_LENS_ROWS) {
        return;
    }
    umber_lens_row *row = &r->lens_rows[r->lens_row_count++];
    *row = (umber_lens_row){.element = c->element, .command = k, .outcome = outcome, .box = {c->x, c->y, c->w, c->h}};
    if (t != NULL) {
        memcpy(row->region, t->region, sizeof row->region);
    }
}

static void clip_of(const int32_t *clips, uint32_t count, uint16_t n, float out[4]) {
    out[0] = -1e9f;
    out[1] = -1e9f;
    out[2] = 1e9f;
    out[3] = 1e9f;
    if (n == 0 || n > count) {
        return;
    }
    const int32_t *cr = &clips[4 * (n - 1)];
    out[0] = (float)cr[0];
    out[1] = (float)cr[1];
    out[2] = (float)((int64_t)cr[0] + (int64_t)cr[2]);
    out[3] = (float)((int64_t)cr[1] + (int64_t)cr[3]);
}

static intake_status take_in_text(umber *g, const umber_command *c, const float clip[4], umber_element_cost *ec,
                                  umber_record *r, bool own, clear_fold *cf) {
    double weight = c->p[1];
    if (!text_size(c->p[0]) || !isfinite(weight) || weight < INT_MIN || weight > INT_MAX || c->length > INT_MAX) {
        snprintf(g->error, sizeof g->error, "text size, weight or length is out of range");
        return INTAKE_FAILED;
    }
    float box[4] = {c->x, c->y, c->w, c->h};
    float right = 0;
    int n = umber_text_place(g->text, c->text, c->length, c->p[0], (int)weight, c->ref, box, c->p[2] != 0, &g->placed,
                             &g->placed_capacity, &right);
    if (n < 0) {
        const char *error = umber_text_error(g->text);
        if (error != NULL) {
            snprintf(g->error, sizeof g->error, "%s", error);
        }
        return INTAKE_FAILED;
    }
    r->glyphs_drawn += (uint32_t)n;
    if (own) {
        r->texts_past_box += right > c->x + c->w + 0.5f;
    }
    float colour[4];
    straight(c->colour, colour);
    for (int q = 0; q < n; q++) {
        const float *gq = g->placed[q].quad;
        float x0 = fmaxf(gq[0], clip[0]);
        float y0 = fmaxf(gq[1], clip[1]);
        float x1 = fminf(gq[2], clip[2]);
        float y1 = fminf(gq[3], clip[3]);
        if (x1 <= x0 || y1 <= y0) {
            continue;
        }
        umber_instance *i = instance(g);
        if (i == NULL) {
            return starved(g, "glyphs");
        }
        i->quad[0] = x0;
        i->quad[1] = y0;
        i->quad[2] = x1;
        i->quad[3] = y1;
        i->box[0] = gq[0];
        i->box[1] = gq[1];
        i->box[2] = gq[2] - gq[0];
        i->box[3] = gq[3] - gq[1];
        memcpy(i->p1, g->placed[q].uv, sizeof i->p1);
        memcpy(i->clip, clip, 4 * sizeof *clip);
        memcpy(i->c0, colour, sizeof i->c0);
        r->instances++;
        if (own && (r->recorded & (UMBER_RECORD_ELEMENTS | UMBER_RECORD_KINDS)) != 0) {
            count_recorded(r, ec, i, UMBER_TEXT, cf);
        }
        i->p0[0] = g->placed[q].minified ? 1 : 0;
        i->meta[0] = UMBER_I_GLYPH;
        i->meta[1] = UMBER_ATLAS;
        i->meta[2] = c->element;
        i->meta[3] = g->placed[q].colour ? UMBER_COLOUR_GLYPH : 0;
    }
    return INTAKE_DONE;
}

static bool fill_lens_instance(umber *g, umber_instance *i, uint32_t k, const umber_command *c,
                               const umber_frame *frame, const planned *lenses, uint32_t *skip) {
    uint32_t l = 0;
    while (lenses != NULL && l < lenses->count && lenses->at[l] != k) {
        l++;
    }
    if (lenses == NULL || l == lenses->count) {
        return false;
    }
    const umber_take *t = &lenses->takes[l];
    const umber_lens *lens = lens_of(frame, c);
    bool rim = lens->band > 0;
    bool folded = lens->waist > 0 && lens->span > 0;
    i->meta[0] = UMBER_I_LENS;
    i->meta[1] = l;
    memcpy(i->c1, lens->tint, sizeof i->c1);
    i->p0[0] = rim ? lens->reach : 0;
    i->p0[1] = rim ? lens->band : 0;
    i->p0[2] = lens->opacity;
    i->p0[3] = (g->faults & UMBER_FAULT_UNDITHERED) ? 0.0f : 1.0f;
    i->p1[0] = (float)t->region[0];
    i->p1[1] = (float)t->region[1];
    i->p1[2] = (float)t->region[2];
    i->p1[3] = (float)t->region[3];
    i->p2[0] = lens->vivid;
    i->p2[1] = rim ? lens->scatter : 0;
    i->p2[2] = rim ? fminf(fmaxf(lens->rim_curve, 0.0f), 1.0f) : 0.0f;
    i->c0[0] = folded ? lens->fold : 0;
    i->c0[1] = folded ? lens->waist : 0;
    i->c0[2] = folded ? lens->span : 1.0f;
    i->c0[3] = 0;
    *skip = k + 1 + lens->fallbacks;
    return true;
}

static bool fill_shape_instance(umber *g, umber_instance *i, uint32_t k, const umber_command *c,
                                const umber_frame *frame, const planned *lenses, uint32_t *skip, float *grow) {
    bool keep = c->w > 0 && c->h > 0;
    switch (c->kind) {
    case UMBER_FILL:
        i->meta[0] = UMBER_I_FILL;
        return keep;
    case UMBER_PUNCH:
        i->meta[0] = UMBER_I_FILL;
        i->c0[0] = 0;
        i->c0[1] = 0;
        i->c0[2] = 0;
        i->c0[3] = 1.0f;
        return keep;
    case UMBER_GRADIENT: {
        i->meta[0] = UMBER_I_GRADIENT;
        straight(c->colour2, i->c1);
        float ux = cosf(c->p[0] * 3.14159265f / 180.0f);
        float uy = sinf(c->p[0] * 3.14159265f / 180.0f);
        float length = fabsf(c->w * ux) + fabsf(c->h * uy);
        i->p0[0] = length > 0 ? ux / length : 0;
        i->p0[1] = length > 0 ? uy / length : 0;
        return keep;
    }
    case UMBER_BORDER:
        i->meta[0] = UMBER_I_BORDER;
        i->p0[0] = c->p[0];
        if (c->p[2] > 0.0f) {
            straight(c->colour2, i->c1);
            float ux = cosf(c->p[1] * 3.14159265f / 180.0f);
            float uy = sinf(c->p[1] * 3.14159265f / 180.0f);
            float length = fabsf(c->w * ux) + fabsf(c->h * uy);
            i->p0[1] = length > 0 ? ux / length : 0;
            i->p0[2] = length > 0 ? uy / length : 0;
            i->p0[3] = c->p[2];
            i->p1[0] = fminf(fmaxf(c->p[3], 0.0f), 1.0f);
        }
        return keep && c->p[0] > 0;
    case UMBER_ARC:
        i->meta[0] = UMBER_I_ARC;
        i->p0[0] = c->p[0];
        i->p0[1] = c->p[1];
        i->p0[2] = c->p[2];
        return keep && c->p[0] > 0 && c->p[2] > 0;
    case UMBER_SHADOW: {
        float blur = c->p[0];
        if (blur < 0.5f) {
            i->meta[0] = UMBER_I_FILL;
            return keep;
        }
        i->meta[0] = UMBER_I_SHADOW;
        float radius = fmaxf(fmaxf(c->radii[0], c->radii[1]), fmaxf(c->radii[2], c->radii[3]));
        i->p0[0] = blur;
        i->p0[1] = roundf(fminf(radius, fminf(c->w, c->h) / 2));
        *grow = ceilf(blur * 1.5f) + 1;
        return keep;
    }
    case UMBER_IMAGE:
        i->meta[0] = UMBER_I_IMAGE;
        i->meta[1] = c->ref;
        i->p1[0] = 0;
        i->p1[1] = 0;
        i->p1[2] = 1.0f;
        i->p1[3] = 1.0f;
        return keep && umber_has_image(g, c->ref);
    case UMBER_LENS:
        return fill_lens_instance(g, i, k, c, frame, lenses, skip) && keep;
    default:
        return false;
    }
}

static intake_status take_in(umber *g, uint32_t k, const umber_command *c, const float clip[4], umber_element_cost *ec,
                             umber_record *r, const umber_frame *frame, const planned *lenses, uint32_t *skip, bool own,
                             clear_fold *cf, const turn *turned) {
    if (c->kind == UMBER_TURN) {
        return INTAKE_DONE;
    }
    if (c->kind == UMBER_TEXT) {
        return take_in_text(g, c, clip, ec, r, own, cf);
    }
    umber_instance *i = instance(g);
    if (i == NULL) {
        return starved(g, "instances");
    }
    memcpy(i->clip, clip, 4 * sizeof *clip);
    i->box[0] = c->x;
    i->box[1] = c->y;
    i->box[2] = c->w;
    i->box[3] = c->h;
    memcpy(i->radii, c->radii, sizeof i->radii);
    straight(c->colour, i->c0);
    i->meta[2] = c->element;
    float grow = 1.0f;
    bool keep = fill_shape_instance(g, i, k, c, frame, lenses, skip, &grow);
    float x0 = c->x;
    float y0 = c->y;
    float x1 = c->x + c->w;
    float y1 = c->y + c->h;
    if (keep && turned != NULL) {
        float b[4];
        turned_bounds(turned, x0 - grow, y0 - grow, x1 + grow, y1 + grow, b);
        x0 = b[0] + grow;
        y0 = b[1] + grow;
        x1 = b[2] - grow;
        y1 = b[3] - grow;
        i->p2[0] = turned->cosine;
        i->p2[1] = turned->sine;
        i->p2[2] = turned->cx;
        i->p2[3] = turned->cy;
        i->meta[3] |= UMBER_TURNED;
    }
    if (!keep || !place(i, x0 - grow, y0 - grow, x1 + grow, y1 + grow)) {
        g->instance_count--;
        return INTAKE_DONE;
    }
    r->instances++;
    if (own && (r->recorded & (UMBER_RECORD_ELEMENTS | UMBER_RECORD_KINDS)) != 0) {
        count_recorded(r, ec, i, c->kind, cf);
    }
    return INTAKE_DONE;
}

static umber_pipeline pipe_of_instance(bool split, uint16_t cmd_kind, const umber_instance *in) {
    if (cmd_kind == UMBER_PUNCH) {
        return UMBER_PIPE_PUNCH;
    }
    if (!split) {
        return in->meta[0] == UMBER_I_BORDER && in->p0[3] > 0.0f ? UMBER_PIPE_LIT_BORDER : UMBER_PIPE_FLAT;
    }
    switch (in->meta[0]) {
    case UMBER_I_ARC:
    case UMBER_I_SHADOW:
        return UMBER_PIPE_SOLID;
    case UMBER_I_IMAGE:
    case UMBER_I_GLYPH:
        return UMBER_PIPE_TEXTURED;
    case UMBER_I_LENS:
        return UMBER_PIPE_LENS;
    default:
        return UMBER_PIPE_FLAT;
    }
}

static bool end_draw_to(umber *g, uint32_t *first, uint32_t limit, umber_pipeline pipe) {
    if (limit == *first) {
        return true;
    }
    umber_op *o = op(g);
    if (o == NULL) {
        return false;
    }
    *o = (umber_op){.kind = UMBER_OP_DRAW, .first = *first, .count = limit - *first, .pipe = pipe};
    *first = limit;
    return true;
}

static bool switch_pipe(umber *g, bool split, uint32_t *first, uint32_t before, umber_pipeline *pipe,
                        uint16_t cmd_kind) {
    if (g->instance_count == before) {
        return true;
    }
    umber_pipeline wanted = pipe_of_instance(split, cmd_kind, &g->instances[before]);
    if (wanted != *pipe && !end_draw_to(g, first, before, *pipe)) {
        return false;
    }
    *pipe = wanted;
    return true;
}

/* Sharp opaque fills within float32 exact half-pixel coverage bounds may fold into clear. */
static bool is_foldable_fill(const umber_command *c, const float clip[4], const turn *turned, float cover[2]) {
    if (turned != NULL || c->kind != UMBER_FILL || (c->colour >> 24) != 255u) {
        return false;
    }
    if (!isfinite(c->x) || !isfinite(c->y) || !isfinite(c->w) || !isfinite(c->h) || !isfinite(c->radii[0]) ||
        !isfinite(c->radii[1]) || !isfinite(c->radii[2]) || !isfinite(c->radii[3]) || !isfinite(clip[0]) ||
        !isfinite(clip[1]) || !isfinite(clip[2]) || !isfinite(clip[3])) {
        return false;
    }
    if (!(c->radii[0] == 0.0f && c->radii[1] == 0.0f && c->radii[2] == 0.0f && c->radii[3] == 0.0f && c->x <= 0.0f &&
          c->y <= 0.0f && c->x >= -16384.0f && c->y >= -16384.0f && c->w > 0.0f && c->h > 0.0f && c->w <= 16384.0f &&
          c->h <= 16384.0f && clip[0] <= 0.0f && clip[1] <= 0.0f)) {
        return false;
    }
    float x1 = c->x + c->w;
    float y1 = c->y + c->h;
    if (!isfinite(x1) || !isfinite(y1)) {
        return false;
    }
    cover[0] = fminf(x1, clip[2]);
    cover[1] = fminf(y1, clip[3]);
    return isfinite(cover[0]) && isfinite(cover[1]) && cover[0] > 0.0f && cover[1] > 0.0f;
}

static intake_status overlay_made(umber *g, const umber_overlay_view *view);

static void plan_frame_lenses(umber *g, const umber_frame *frame, umber_record *r, planned *lenses) {
    uint64_t bytes = 0;
    bool no_lenses = g->backend != NULL && g->backend->no_lenses;
    for (uint32_t k = 0; k < frame->count; k++) {
        const umber_command *c = &frame->commands[k];
        if (c->kind != UMBER_LENS) {
            continue;
        }
        const umber_lens *lens = lens_of(frame, c);
        if (lens == NULL || lens->opacity <= 0) {
            lens_row(r, k, c, lens == NULL ? UMBER_LENS_UNNAMED : UMBER_LENS_UNSEEN, NULL);
            continue;
        }
        if (g->glass == UMBER_GLASS_FALLBACK || no_lenses) {
            uint32_t outcome = g->glass == UMBER_GLASS_FALLBACK ? UMBER_LENS_DISABLED : UMBER_LENS_NO_BACKDROPS;
            lens_row(r, k, c, outcome, NULL);
            r->lens_fallbacks++;
            continue;
        }
        umber_take t = {.lens = lenses->count, .element = c->element};
        uint64_t cost = plan_lens(c, lens, g->faults, g->glass, &t);
        uint32_t outcome = lenses->count == UMBER_MAX_LENSES                  ? UMBER_LENS_TOO_MANY
                           : cost > LENS_BUDGET || bytes > LENS_BUDGET - cost ? UMBER_LENS_PAST_BUDGET
                           : lens->backdrop > k                               ? UMBER_LENS_BACKDROP_AFTER
                                                                              : UMBER_LENS_GLASS;
        lens_row(r, k, c, outcome, &t);
        if (outcome != UMBER_LENS_GLASS) {
            r->lens_fallbacks++;
            continue;
        }
        bytes += cost;
        lenses->at[lenses->count] = k;
        lenses->backdrop[lenses->count] = lens->backdrop;
        lenses->takes[lenses->count++] = t;
    }
    r->lenses = lenses->count;
}

static intake_status intake_frame_commands(umber *g, const umber_frame *frame, umber_record *r, overflow_set *ov,
                                           const planned *lenses, bool split, uint32_t *first, umber_pipeline *pipe,
                                           int tw, int th, bool defer_fold, clear_fold *cf) {
    uint64_t taken = 0;
    uint32_t skip = 0, unturned = 0;
    turn turning = {0};
    bool folded = false;
    bool timed = (r->recorded & UMBER_RECORD_ELEMENTS) != 0;
    umber_element_cost *timing = NULL;
    uint64_t since = timed ? now_ns() : 0;
    for (uint32_t k = 0; k <= frame->count; k++) {
        for (uint32_t l = 0; l < lenses->count; l++) {
            if (lenses->backdrop[l] != k || (taken & (1ull << l))) {
                continue;
            }
            if (!end_draw_to(g, first, g->instance_count, *pipe)) {
                return starved(g, "passes");
            }
            umber_op *o = op(g);
            if (o == NULL) {
                return starved(g, "passes");
            }
            *o = (umber_op){.kind = UMBER_OP_TAKE, .take = lenses->takes[l]};
            taken |= 1ull << l;
        }
        if (k == frame->count) {
            break;
        }
        const umber_command *c = &frame->commands[k];
        if (k < skip) {
            continue;
        }
        umber_element_cost *ec = cost_of(r, ov, c->element);
        if (timed && ec != timing) {
            uint64_t t = now_ns();
            if (timing != NULL) {
                timing->cpu_ns += t - since;
            }
            since = t;
            timing = ec;
        }
        float clip[4];
        clip_of(frame->clips, frame->clip_count, c->clip, clip);
        if (c->kind == UMBER_TURN) {
            turning = turn_of(c, k);
        }
        if (c->kind == UMBER_LENS) {
            const umber_lens *lens = lens_of(frame, c);
            uint32_t end = k + 1 + (lens != NULL ? lens->fallbacks : 0);
            if (end > unturned) {
                unturned = end;
            }
        }
        const turn *turned = k < turning.until && k >= unturned && turns(c) ? &turning : NULL;
        if (ec != NULL) {
            float b[4] = {c->x, c->y, c->x + c->w, c->y + c->h};
            if (turned != NULL) {
                turned_bounds(turned, c->x, c->y, c->x + c->w, c->y + c->h, b);
            }
            ec->commands++;
            if (c->kind != UMBER_TURN) {
                grow_box(ec, fmaxf(b[0], clip[0]), fmaxf(b[1], clip[1]), fminf(b[2], clip[2]), fminf(b[3], clip[3]));
            }
        }
        float cover[2];
        bool fold_ok = tw > 0 && th > 0 && !folded && g->instance_count == 0 && g->op_count == 0 &&
                       is_foldable_fill(c, clip, turned, cover);
        if (fold_ok && !defer_fold && cover[0] >= (float)tw && cover[1] >= (float)th) {
            cf->clear_rgba = c->colour;
            folded = true;
            continue;
        }
        uint32_t before = g->instance_count;
        bool defer_this = fold_ok && defer_fold;
        intake_status took = take_in(g, k, c, clip, ec, r, frame, lenses, &skip, true, cf, turned);
        if (took != INTAKE_DONE) {
            return took;
        }
        if (defer_this && g->instance_count == 1) {
            cf->defer = true;
            cf->deferred_rgba = c->colour;
            cf->cover[0] = cover[0];
            cf->cover[1] = cover[1];
            cf->ec = ec;
            folded = true;
        }
        if (!switch_pipe(g, split, first, before, pipe, c->kind)) {
            return starved(g, "passes");
        }
    }
    if (timing != NULL) {
        timing->cpu_ns += now_ns() - since;
    }
    return INTAKE_DONE;
}

static intake_status intake_overlay_commands(umber *g, const umber_frame *frame, umber_record *r, frame_overlay *over,
                                             bool split, uint32_t *first, umber_pipeline *pipe) {
    uint64_t t0 = now_ns();
    intake_status made = overlay_made(g, &over->view);
    if (made != INTAKE_DONE) {
        return made;
    }
    const overlay *o = &g->over;
    uint32_t own = r->instances;
    uint32_t skip = 0;
    turn turning = {0};
    for (uint32_t k = 0; k < o->count; k++) {
        const umber_command *c = &o->commands[k];
        if (c->kind == UMBER_TURN) {
            turning = turn_of(c, k);
        }
        if (c->kind == UMBER_LENS || c->kind == UMBER_PUNCH) {
            continue;
        }
        float clip[4];
        clip_of(o->clips, o->clip_count, c->clip, clip);
        const turn *turned = k < turning.until && turns(c) ? &turning : NULL;
        uint32_t before = g->instance_count;
        intake_status took = take_in(g, k, c, clip, NULL, r, frame, NULL, &skip, false, NULL, turned);
        if (took != INTAKE_DONE) {
            return took;
        }
        if (!switch_pipe(g, split, first, before, pipe, c->kind)) {
            return starved(g, "passes");
        }
    }
    r->overlay_commands = o->count;
    r->overlay_instances = r->instances - own;
    r->instances = own;
    over->intake_ns = now_ns() - t0;
    return INTAKE_DONE;
}

static intake_status intake(umber *g, const umber_frame *frame, umber_record *r, overflow_set *ov, frame_overlay *over,
                            bool split, int tw, int th, bool defer_fold, clear_fold *cf) {
    g->instance_count = 0;
    g->op_count = 0;
    r->instances = 0;
    if (r->recorded & UMBER_RECORD_KINDS) {
        memset(r->kind_instances, 0, sizeof r->kind_instances);
        memset(r->kind_pixels, 0, sizeof r->kind_pixels);
    }
    r->element_count = 0;
    r->flags &= ~UMBER_RECORD_ELEMENTS_OVERFLOW;
    if (ov != NULL) {
        overflow_reset(ov);
    }
    r->lenses = 0;
    r->lens_fallbacks = 0;
    r->lens_row_count = 0;
    r->texts_past_box = 0;
    r->glyphs_drawn = 0;
    r->overlay_commands = 0;
    r->overlay_instances = 0;
    r->overlay_ns = 0;
    if (over != NULL) {
        over->intake_ns = 0;
    }
    *cf = (clear_fold){.clear_rgba = frame->clear};
    planned lenses = {0};
    plan_frame_lenses(g, frame, r, &lenses);
    uint32_t first = 0;
    umber_pipeline pipe = UMBER_PIPE_FLAT;
    intake_status status =
        intake_frame_commands(g, frame, r, ov, &lenses, split, &first, &pipe, tw, th, defer_fold, cf);
    if (status != INTAKE_DONE) {
        return status;
    }
    if (over != NULL) {
        status = intake_overlay_commands(g, frame, r, over, split, &first, &pipe);
        if (status != INTAKE_DONE) {
            return status;
        }
    }
    if (!end_draw_to(g, &first, g->instance_count, pipe)) {
        return starved(g, "passes");
    }
    return INTAKE_DONE;
}

static int intake_whole(umber *g, const umber_frame *frame, umber_record *r, overflow_set *ov, frame_overlay *over,
                        bool reset_text_counters, bool split, int tw, int th, bool defer_fold, clear_fold *cf) {
    umber_text_begin(g->text, reset_text_counters);
    intake_status taken;
    do {
        taken = intake(g, frame, r, ov, over, split, tw, th, defer_fold, cf);
    } while (taken == INTAKE_FAILED && umber_text_retry(g->text));
    umber_text_end(g->text);
    return taken == INTAKE_DONE;
}

static void overlay_keep(umber *g, const umber_record *r);
static const umber_record *overlay_finished(umber *g);
static uint64_t overlay_before_frame(umber *g, umber_target *target, uint64_t *polled);

static void premul_rgba(uint32_t rgba, float out[4]) {
    float c[4];
    straight(rgba, c);
    for (int k = 0; k < 3; k++) {
        out[k] = c[k] * c[3];
    }
    out[3] = c[3];
}

static umber_plan frame_plan(umber *g, const clear_fold *cf, const umber_record *r, bool background, bool no_lenses,
                             bool split) {
    umber_plan plan = {
        .frame = r->frame,
        .recording = r->recorded,
        .no_lenses = no_lenses,
        .split_pipelines = split,
        .fold_first_fill = cf->defer,
        .fold_cover = {cf->cover[0], cf->cover[1]},
        .instances = g->instances,
        .instance_count = g->instance_count,
        .ops = g->ops,
        .op_count = g->op_count,
    };
    premul_rgba(cf->clear_rgba, plan.clear);
    if (cf->defer) {
        premul_rgba(cf->deferred_rgba, plan.folded_clear);
    }
    if (!background) {
        plan.atlas = umber_text_atlas(g->text, plan.atlas_dirty);
    }
    return plan;
}

static void omit_folded_fill(umber_record *r, const clear_fold *cf) {
    if (r->instances > 0) {
        r->instances--;
    }
    if ((r->recorded & UMBER_RECORD_KINDS) != 0 && r->kind_instances[UMBER_STAT_FILL] > 0) {
        r->kind_instances[UMBER_STAT_FILL]--;
        r->kind_pixels[UMBER_STAT_FILL] = cf->other_fill_pixels;
    }
    if ((r->recorded & UMBER_RECORD_ELEMENTS) != 0 && cf->ec != NULL && cf->ec->instances > 0) {
        cf->ec->instances--;
        cf->ec->pixels = cf->other_ec_pixels;
    }
}

static int submit_frame_plan(umber *g, umber_target *target, const umber_frame *frame, umber_record *r,
                             frame_overlay *over, bool preparing, int tw, int th) {
    for (int attempt = 0; attempt < 2; attempt++) {
        bool no_lenses = g->backend->no_lenses;
        bool split = g->backend->split_pipelines;
        uint64_t t0 = now_ns();
        overflow_set *ov = preparing ? NULL : &g->overflow_staging;
        clear_fold cf = {0};
        if (!intake_whole(g, frame, r, ov, over, attempt == 0, split, tw, th, target->dynamic_extent, &cf)) {
            return 0;
        }
        uint64_t t1 = now_ns();
        umber_plan plan = frame_plan(g, &cf, r, target->background != 0, no_lenses, split);
        uint64_t t2 = now_ns();
        uint64_t overlay_ns = over != NULL ? over->intake_ns : 0;
        r->cpu_ns[UMBER_SPAN_INTAKE] += t1 - t0;
        r->cpu_ns[UMBER_SPAN_BATCH] += t2 - t1;
        if (over != NULL && attempt == 0) {
            over->waited_ns = overlay_before_frame(g, target, &over->polled_ns);
        }
        r->overlay_ns = over != NULL ? overlay_ns + over->polled_ns : 0;
        int drawn = g->backend->ops->frame(g->backend, target, &plan, r);
        if (drawn != UMBER_FRAME_REPLAN) {
            if (cf.defer && umber_frame_submitted(drawn) && target->folded_clear) {
                omit_folded_fill(r, &cf);
            }
            r->cpu_ns[UMBER_SPAN_INTAKE] -= overlay_ns;
            if (!target->background) {
                umber_text_take(g->text, r);
                if (!preparing) {
                    umber_text_take_measuring(g->text, r);
                }
                r->image_bytes = g->image_bytes;
                g->image_bytes = 0;
            }
            if (drawn == 0) {
                snprintf(g->error, sizeof g->error, "%s", g->backend->ops->error(g->backend));
            }
            return drawn;
        }
    }
    snprintf(g->error, sizeof g->error, "backend capability changed again while drawing the frame");
    return 0;
}

static int draw(umber *g, umber_target *target, const umber_frame *frame, umber_record *r, bool preparing) {
    if (g->backend != target->backend) {
        snprintf(g->error, sizeof g->error, "the core and target must share a backend");
        return 0;
    }
    bool background = target->background != 0;
    memset(r, 0, offsetof(umber_record, passes));
    r->frame = g->backend->next_frame++;
    r->core_id = g->id;
    r->recorded = r != &g->scratch[background] ? g->recording : 0;
    r->commands = frame->count;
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
    int tw = 0, th = 0;
    if (target->backend->ops->size != NULL) {
        target->backend->ops->size(target, &tw, &th);
    }
    frame_overlay overlay_state = {0};
    frame_overlay *over = NULL;
    if (g->over.draw != NULL && !background && !preparing) {
        uint64_t p0 = now_ns();
        overlay_state.view = (umber_overlay_view){
            .frame = frame, .record = r, .finished = overlay_finished(g), .width = tw, .height = th};
        over = &overlay_state;
        over->polled_ns = now_ns() - p0;
    }
    int drawn = submit_frame_plan(g, target, frame, r, over, preparing, preparing ? 0 : tw, preparing ? 0 : th);
    if (!drawn) {
        return 0;
    }
    if (drawn == UMBER_FRAME_SKIPPED) {
        r->flags |= UMBER_RECORD_SKIPPED;
    }
    r->cpu_ns[UMBER_SPAN_PRESENT] += overlay_state.waited_ns;
    if (!preparing && umber_frame_submitted(drawn)) {
        int lane = background ? 1 : 0;
        overflow_set prev = g->overflow[lane];
        g->overflow[lane] = g->overflow_staging;
        g->overflow[lane].frame = r->frame;
        g->overflow[lane].valid = true;
        g->overflow_staging = prev;
    }
    if (!background) {
        if (umber_frame_submitted(drawn)) {
            umber_text_uploaded(g->text);
        } else {
            g->image_bytes = r->image_bytes;
        }
        if (!preparing) {
            g->last = r;
            g->last_visible_frame = r->frame;
            g->last_visible_valid = true;
        }
    }
    r->memory_allocated = g->backend->ops->memory(g->backend);
    if (over != NULL && drawn == UMBER_FRAME_DRAWN) {
        overlay_keep(g, r);
    }
    return drawn;
}

int umber_draw(umber *g, umber_target *target, const umber_frame *frame, umber_record *record) {
    int drawn = draw(g, target, frame, record != NULL ? record : &g->scratch[target->background != 0], false);
    target->last_drawn = drawn == UMBER_FRAME_DRAWN;
    return drawn != 0;
}

int umber_prepare(umber *g, const umber_frame *frame) {
    umber_record *scratch = calloc(1, sizeof *scratch);
    if (scratch == NULL) {
        snprintf(g->error, sizeof g->error, "preparing: no memory");
        return 0;
    }
    if (g->backend == NULL || g->backend->ops->prepare == NULL) {
        clear_fold cf = {0};
        int made = intake_whole(g, frame, scratch, NULL, NULL, true, false, 0, 0, false, &cf);
        umber_text_take(g->text, scratch);
        g->instance_count = 0;
        g->op_count = 0;
        free(scratch);
        return made;
    }
    float right = 1.0f;
    float bottom = 1.0f;
    for (uint32_t i = 0; i < frame->count; i++) {
        const umber_command *c = &frame->commands[i];
        if (c->x + c->w > right) {
            right = c->x + c->w;
        }
        if (c->y + c->h > bottom) {
            bottom = c->y + c->h;
        }
    }
    int w = right < (float)PREPARED_MOST ? (int)ceilf(right) : PREPARED_MOST;
    int h = bottom < (float)PREPARED_MOST ? (int)ceilf(bottom) : PREPARED_MOST;
    char why[256] = "";
    umber_target *t = g->backend->ops->offscreen(g->backend, w, h, 0, why, sizeof why);
    if (t == NULL) {
        snprintf(g->error, sizeof g->error, "preparing: %.240s", why);
        free(scratch);
        return 0;
    }
    int made = draw(g, t, frame, scratch, true) && umber_finish(g, scratch);
    free(scratch);
    g->backend->ops->close_target(t);
    umber_plan plan = {.ops = g->ops, .op_count = g->op_count};
    if (made && !g->backend->ops->prepare(g->backend, &plan)) {
        snprintf(g->error, sizeof g->error, "preparing: %s", g->backend->ops->error(g->backend));
        made = 0;
    }
    return made;
}

static void credit_passes(umber *g, umber_record *record) {
    overflow_set *ov = record->core_id == g->id ? overflow_for_frame(g, record->frame) : NULL;
    for (uint32_t e = 0; e < record->element_count; e++) {
        record->elements[e].gpu_ns = 0;
    }
    for (uint32_t p = 0; p < record->pass_count; p++) {
        if (record->passes[p].element == 0) {
            continue;
        }
        umber_element_cost *c = cost_of(record, ov, record->passes[p].element);
        if (c != NULL) {
            c->gpu_ns += record->passes[p].gpu_ns;
        }
    }
}

int umber_finish(umber *g, umber_record *record) {
    if (record == NULL) {
        record = g->last;
        if (record == NULL) {
            return 1;
        }
        if (!g->last_visible_valid || record->core_id != g->id || record->frame != g->last_visible_frame) {
            snprintf(g->error, sizeof g->error, "the last visible record buffer was overwritten");
            return 0;
        }
    } else if (record->core_id != g->id) {
        snprintf(g->error, sizeof g->error, "record does not belong to this umber core");
        return 0;
    }
    if (!g->backend->ops->finish(g->backend, record)) {
        snprintf(g->error, sizeof g->error, "%s", g->backend->ops->error(g->backend));
        return 0;
    }
    credit_passes(g, record);
    overlay *o = &g->over;
    for (uint32_t k = 0; o->draw != NULL && k < KEPT_RECORDS; k++) {
        if (o->state[k] != KEPT_WAITING || o->kept[k]->frame != record->frame) {
            continue;
        }
        memcpy(o->kept[k], record, sizeof *record);
        o->state[k] = KEPT_FINISHED;
    }
    return 1;
}

void umber_forget_record(umber *g, const umber_record *record) {
    if (g != NULL && record != NULL && g->last == record) {
        g->last = NULL;
    }
}

int umber_overflow_elements(const umber *g, const umber_record *record, const uint32_t **ids, uint32_t *count) {
    if (ids != NULL) {
        *ids = NULL;
    }
    if (count != NULL) {
        *count = 0;
    }
    if (g == NULL) {
        return 0;
    }
    const overflow_set *s = NULL;
    if (record == NULL) {
        if (g->last_visible_valid && g->overflow[0].valid && g->overflow[0].frame == g->last_visible_frame) {
            s = &g->overflow[0];
        }
    } else if (record->core_id == g->id) {
        for (int lane = 0; lane < 2; lane++) {
            if (g->overflow[lane].valid && g->overflow[lane].frame == record->frame) {
                s = &g->overflow[lane];
                break;
            }
        }
    }
    if (s == NULL) {
        return 0;
    }
    if (ids != NULL) {
        *ids = s->count > 0 ? s->ids : NULL;
    }
    if (count != NULL) {
        *count = s->count;
    }
    return s->incomplete ? 0 : 1;
}

static void overlay_free(overlay *o) {
    free(o->commands);
    free(o->clips);
    while (o->texts != NULL) {
        over_text *next = o->texts->next;
        free(o->texts);
        o->texts = next;
    }
    for (int k = 0; k < KEPT_RECORDS; k++) {
        free(o->kept[k]);
    }
    memset(o, 0, sizeof *o);
}

int umber_overlay(umber *g, umber_overlay_draw overlay_fn, void *data) {
    overlay *o = &g->over;
    if (overlay_fn == NULL) {
        overlay_free(o);
        return 1;
    }
    for (int k = 0; k < KEPT_RECORDS; k++) {
        if (o->kept[k] == NULL) {
            o->kept[k] = malloc(sizeof *o->kept[k]);
        }
        if (o->kept[k] == NULL) {
            overlay_free(o);
            snprintf(g->error, sizeof g->error, "the overlay's records: no memory");
            return 0;
        }
    }
    o->draw = overlay_fn;
    o->data = data;
    o->sink.g = g;
    return 1;
}

static void overlay_keep(umber *g, const umber_record *r) {
    overlay *o = &g->over;
    memcpy(o->kept[o->next], r, sizeof *r);
    o->state[o->next] = KEPT_WAITING;
    o->next = (o->next + 1) % KEPT_RECORDS;
}

static void overlay_poll(umber *g) {
    overlay *o = &g->over;
    for (int k = 0; k < KEPT_RECORDS && g->backend->ops->finished != NULL; k++) {
        if (o->state[k] != KEPT_WAITING) {
            continue;
        }
        int got = g->backend->ops->finished(g->backend, o->kept[k]);
        if (got > 0) {
            credit_passes(g, o->kept[k]);
        }
        o->state[k] = got > 0 ? KEPT_FINISHED : got < 0 ? KEPT_NONE : KEPT_WAITING;
    }
}

static const umber_record *overlay_finished(umber *g) {
    overlay_poll(g);
    const overlay *o = &g->over;
    const umber_record *newest = NULL;
    for (int k = 0; k < KEPT_RECORDS; k++) {
        if (o->state[k] == KEPT_FINISHED && (newest == NULL || o->kept[k]->frame > newest->frame)) {
            newest = o->kept[k];
        }
    }
    return newest;
}

/* Reads GPU times for kept frames before the next draw reuses the oldest ring slot. */
static uint64_t overlay_before_frame(umber *g, umber_target *target, uint64_t *polled) {
    uint64_t p0 = now_ns();
    overlay_poll(g);
    *polled += now_ns() - p0;
    overlay *o = &g->over;
    if (g->backend->ops->ready == NULL || g->backend->ops->ready(target)) {
        return 0;
    }
    int oldest = -1;
    for (int k = 0; k < KEPT_RECORDS; k++) {
        if (o->state[k] == KEPT_WAITING && (oldest < 0 || o->kept[k]->frame < o->kept[oldest]->frame)) {
            oldest = k;
        }
    }
    if (oldest < 0) {
        return 0;
    }
    uint64_t own = o->kept[oldest]->cpu_ns[UMBER_SPAN_WAIT];
    uint64_t t0 = now_ns();
    if (g->backend->ops->finish(g->backend, o->kept[oldest])) {
        o->kept[oldest]->cpu_ns[UMBER_SPAN_WAIT] = own;
        credit_passes(g, o->kept[oldest]);
        o->state[oldest] = KEPT_FINISHED;
    }
    return now_ns() - t0;
}

static intake_status overlay_made(umber *g, const umber_overlay_view *view) {
    overlay *o = &g->over;
    o->count = 0;
    o->clip_count = 0;
    o->starved = false;
    for (over_text *t = o->texts; t != NULL; t = t->next) {
        t->used = 0;
    }
    o->draw(o->data, view, &o->sink);
    return o->starved ? starved(g, "overlay's commands") : INTAKE_DONE;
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
        o->commands = grown;
        o->capacity = capacity;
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
        o->clips = grown;
        o->clip_capacity = capacity;
    }
    int32_t *c = &o->clips[4 * o->clip_count++];
    c[0] = x;
    c[1] = y;
    c[2] = w;
    c[3] = h;
    return (uint16_t)o->clip_count;
}

const char *umber_overlay_text(umber_overlay_sink *sink, const char *text, uint32_t length) {
    overlay *o = &sink->g->over;
    over_text *t = o->texts;
    while (t != NULL && t->capacity - t->used < length) {
        t = t->next;
    }
    if (t == NULL) {
        size_t capacity = length > OVER_TEXT_BLOCK ? length : OVER_TEXT_BLOCK;
        t = malloc(sizeof *t + capacity);
        if (t == NULL) {
            o->starved = true;
            return NULL;
        }
        t->used = 0;
        t->capacity = capacity;
        t->next = o->texts;
        o->texts = t;
    }
    char *at = t->bytes + t->used;
    memcpy(at, text, length);
    t->used += length;
    return at;
}

#if defined(__GNUC__) || defined(__clang__)
static size_t json_appendf(char *out, size_t capacity, size_t n, const char *fmt, ...)
    __attribute__((format(printf, 4, 5)));
#endif

static size_t json_appendf(char *out, size_t capacity, size_t n, const char *fmt, ...) {
    char *dst = n < capacity ? out + n : NULL;
    size_t left = n < capacity ? capacity - n : 0;
    va_list args;
    va_start(args, fmt);
    int wrote = vsnprintf(dst, left, fmt, args);
    va_end(args);
    return wrote > 0 ? n + (size_t)wrote : n;
}

static size_t json_write_rows(const umber_record *r, char *out, size_t capacity, size_t n) {
    for (uint32_t e = 0; e < r->element_count; e++) {
        const umber_element_cost *c = &r->elements[e];
        n = json_appendf(out, capacity, n, "%s[%u,%u,%u,%u,%llu,%llu,%llu,%g,%g,%g,%g]", e ? "," : "", c->element,
                         c->commands, c->instances, c->glyphs, (unsigned long long)c->pixels,
                         (unsigned long long)c->gpu_ns, (unsigned long long)c->cpu_ns, c->box[0], c->box[1], c->box[2],
                         c->box[3]);
    }
    n = json_appendf(out, capacity, n, "],\"lens_rows\":[");
    for (uint32_t l = 0; l < r->lens_row_count; l++) {
        const umber_lens_row *w = &r->lens_rows[l];
        const char *name =
            w->outcome < sizeof LENS_OUTCOMES / sizeof *LENS_OUTCOMES ? LENS_OUTCOMES[w->outcome] : "unknown";
        n = json_appendf(out, capacity, n, "%s[%u,%u,\"%s\",%g,%g,%g,%g,%d,%d,%d,%d]", l ? "," : "", w->element,
                         w->command, name, w->box[0], w->box[1], w->box[2], w->box[3], w->region[0], w->region[1],
                         w->region[2], w->region[3]);
    }
    return json_appendf(out, capacity, n, "],\"overlay\":{\"commands\":%u,\"instances\":%u,\"cpu_ns\":%llu}}",
                        r->overlay_commands, r->overlay_instances, (unsigned long long)r->overlay_ns);
}

static size_t json_write_kinds(const umber_record *r, char *out, size_t capacity, size_t n) {
    n = json_appendf(out, capacity, n, ",\"kinds\":{");
    for (int k = 0; k < UMBER_STAT_KINDS; k++) {
        n = json_appendf(out, capacity, n, "%s\"%s\":{\"instances\":%u,\"pixels\":%llu}", k ? "," : "", KIND_NAMES[k],
                         r->kind_instances[k], (unsigned long long)r->kind_pixels[k]);
    }
    return json_appendf(out, capacity, n, "}");
}

size_t umber_record_json(const umber_record *r, char *out, size_t capacity) {
    size_t n = json_appendf(out, capacity, 0, "{\"frame\":%llu,\"recorded\":%u,\"cpu_ns\":{",
                            (unsigned long long)r->frame, r->recorded);
    for (int s = 0; s < UMBER_SPANS; s++) {
        n = json_appendf(out, capacity, n, "%s\"%s\":%llu", s ? "," : "", SPAN_NAMES[s],
                         (unsigned long long)r->cpu_ns[s]);
    }
    n = json_appendf(out, capacity, n, "},\"gpu_ns\":%llu,\"passes\":[", (unsigned long long)r->gpu_ns);
    for (uint32_t p = 0; p < r->pass_count; p++) {
        n = json_appendf(out, capacity, n, "%s{\"name\":\"%s\",\"element\":%u,\"gpu_ns\":%llu}", p ? "," : "",
                         r->passes[p].name, r->passes[p].element, (unsigned long long)r->passes[p].gpu_ns);
    }
    n = json_appendf(
        out, capacity, n,
        "],\"counts\":{\"commands\":%u,\"instances\":%u,\"draws\":%u,\"pipeline_binds\":%u,\"descriptor_binds\":%u,"
        "\"pass_breaks\":%u,\"lenses\":%u,\"lens_fallbacks\":%u,\"bytes_uploaded\":%llu,\"instance_bytes\":%llu,"
        "\"glyph_bytes\":%llu,\"image_bytes\":%llu,\"atlas_hits\":%u,\"atlas_misses\":%u,\"atlas_evictions\":%u,"
        "\"runs_shaped\":%u,\"run_hits\":%u,\"glyphs_shaped\":%u,\"glyphs_drawn\":%u,\"texts_past_box\":%u,"
        "\"texts_measured\":%u,\"measure_runs_shaped\":%u,\"measure_run_hits\":%u,\"memory_allocated\":%llu}",
        r->commands, r->instances, r->draws, r->pipeline_binds, r->descriptor_binds, r->pass_breaks, r->lenses,
        r->lens_fallbacks, (unsigned long long)r->bytes_uploaded, (unsigned long long)r->instance_bytes,
        (unsigned long long)r->glyph_bytes, (unsigned long long)r->image_bytes, r->atlas_hits, r->atlas_misses,
        r->atlas_evictions, r->runs_shaped, r->run_hits, r->glyphs_shaped, r->glyphs_drawn, r->texts_past_box,
        r->texts_measured, r->measure_runs_shaped, r->measure_run_hits, (unsigned long long)r->memory_allocated);
    n = json_write_kinds(r, out, capacity, n);
    n = json_appendf(out, capacity, n,
                     ",\"recovered\":{\"devices\":%u,\"memory\":%u,\"surfaces\":%u,\"cpu\":%u},\"elements\":[",
                     r->recovered_devices, r->recovered_memory, r->recovered_surfaces, r->recovered_cpu);
    return json_write_rows(r, out, capacity, n);
}
