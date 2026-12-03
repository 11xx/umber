#include "autopsy.h"
#include "backend.h"
#include "umber.h"

#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BLACK UINT32_C(0xff000000)
#define RED UINT32_C(0xff0000ff)
#define GREEN UINT32_C(0xff00ff00)
#define HALF_RED UINT32_C(0x800000ff)

typedef struct vp_mock_backend {
    umber_backend base;
    bool gpu_timed;
    bool report_submitted;
    bool skip_next;
    bool fail_next;
    bool replan_once;
    bool ignore_resize;
    int replan_w;
    int replan_h;
    int dynamic_w;
    int dynamic_h;
    bool seq_mismatch_second;
    uint32_t seq_draw_idx;
    uint32_t total_draws;
    uint32_t vp_area_draws;
    uint32_t vp_area_ablation_draws;
    uint32_t vp_area_before_r0;
    uint32_t vp_area_after_r0;
    uint32_t r0_start_draw;
    uint32_t r0_end_draw;
    uint32_t resize_after_draws;
    int resize_w;
    int resize_h;
    bool mixed_gpu_by_kind;
    uint32_t mismatch_variant_mode; /* 1=without_fill, 2=floor, 3=full */
    uint32_t mismatch_on_visit;
    bool mismatch_drop_submitted;
    uint32_t variant_visits;
    uint64_t full_gpu_ns;
    uint64_t empty_gpu_ns;
    uint64_t fill_gpu_ns;
    uint64_t grad_gpu_ns;
    char error[128];
} vp_mock_backend;

typedef struct vp_mock_target {
    umber_target base;
    int width;
    int height;
} vp_mock_target;

static int m_image(umber_backend *b, uint32_t slot, int w, int h, const uint8_t *rgba) {
    return 1;
}
static void m_drop_image(umber_backend *b, uint32_t slot) {}
static umber_target *m_offscreen(umber_backend *b, int w, int h, int bg, char *why, size_t why_size) {
    vp_mock_target *t = calloc(1, sizeof *t);
    assert(t != NULL);
    t->base.backend = b;
    t->base.background = bg;
    t->width = w;
    t->height = h;
    return &t->base;
}
static int m_resize(umber_target *base, int w, int h) {
    vp_mock_target *t = (vp_mock_target *)base;
    vp_mock_backend *m = (vp_mock_backend *)base->backend;
    if (!m->ignore_resize) {
        t->width = w;
        t->height = h;
    }
    return 1;
}
static void m_size(const umber_target *base, int *w, int *h) {
    const vp_mock_target *t = (const vp_mock_target *)base;
    *w = t->width;
    *h = t->height;
}
static void m_capture(umber_target *t) {}
static int m_captured(const umber_target *t, int *w, int *h) {
    return 0;
}
static int m_read(umber_target *t, uint8_t *rgba, size_t cap) {
    return 0;
}
static int m_done(umber_target *t) {
    return 1;
}
static int m_ready(umber_target *t) {
    return 1;
}
static void m_close_target(umber_target *t) {
    free(t);
}
static int m_frame(umber_backend *b, umber_target *base, const umber_plan *plan, umber_record *rec) {
    vp_mock_backend *m = (vp_mock_backend *)b;
    vp_mock_target *t = (vp_mock_target *)base;
    if (m->fail_next) {
        m->fail_next = false;
        snprintf(m->error, sizeof m->error, "injected draw error");
        return 0;
    }
    if (m->skip_next) {
        m->skip_next = false;
        return UMBER_FRAME_SKIPPED;
    }
    if (m->replan_once) {
        m->replan_once = false;
        t->width = m->replan_w;
        t->height = m->replan_h;
        return UMBER_FRAME_REPLAN;
    }
    uint32_t draw_no = m->total_draws++;
    if ((plan->recording & UMBER_RECORD_VIEWPORT_AREA) != 0) {
        m->vp_area_draws++;
        if (m->r0_start_draw > 0 && draw_no < m->r0_start_draw) {
            m->vp_area_before_r0++;
        }
        if (m->r0_end_draw > 0 && draw_no >= m->r0_end_draw) {
            m->vp_area_after_r0++;
        }
        if (plan->instance_count == 1) {
            m->vp_area_ablation_draws++;
        }
    }
    if (m->resize_after_draws > 0 && draw_no >= m->resize_after_draws) {
        t->width = m->resize_w;
        t->height = m->resize_h;
    }
    if (t->base.dynamic_extent && m->dynamic_w > 0 && m->dynamic_h > 0) {
        t->width = m->dynamic_w;
        t->height = m->dynamic_h;
    }
    bool fold = plan->fold_first_fill && plan->op_count > 0 && plan->ops[0].kind == UMBER_OP_DRAW &&
                plan->ops[0].first == 0 && plan->ops[0].count > 0 && (float)t->width <= plan->fold_cover[0] &&
                (float)t->height <= plan->fold_cover[1];
    t->base.folded_clear = fold;
    uint32_t eff_instances = plan->instance_count - (fold ? 1u : 0u);
    rec->draws = eff_instances > 0 ? 1u : 0u;
    rec->pipeline_binds = rec->draws;
    rec->descriptor_binds = rec->draws;
    rec->cpu_ns[UMBER_SPAN_RECORD] = eff_instances > 0 ? 500u : 200u;
    int sub_w = t->width;
    int sub_h = t->height;
    bool report_this = m->report_submitted;
    if (m->seq_mismatch_second) {
        uint32_t idx = m->seq_draw_idx++;
        if ((idx & 1u) == 1u) {
            sub_w = t->width > 20 ? t->width - 20 : t->width;
        }
    }
    if (m->mismatch_variant_mode != 0 && draw_no > 0) {
        bool match = false;
        if (m->mismatch_variant_mode == 1) {
            match = rec->kind_instances[UMBER_STAT_GRADIENT] == 1 && rec->kind_instances[UMBER_STAT_FILL] == 0;
        } else if (m->mismatch_variant_mode == 2) {
            match = plan->instance_count == 0 && rec->commands == 0;
        } else if (m->mismatch_variant_mode == 3) {
            match = plan->instance_count == 2;
        }
        if (match && ++m->variant_visits == m->mismatch_on_visit) {
            if (m->mismatch_drop_submitted) {
                report_this = false;
            } else {
                sub_w = 50;
                sub_h = 100;
            }
        }
    }
    if (report_this) {
        t->base.submitted_width = sub_w;
        t->base.submitted_height = sub_h;
    }
    return UMBER_FRAME_DRAWN;
}
static int m_apart(umber_backend *b) {
    return 0;
}
static int m_lost(umber_backend *b) {
    return 0;
}
static int m_finish(umber_backend *b, umber_record *rec) {
    vp_mock_backend *m = (vp_mock_backend *)b;
    if (m->gpu_timed) {
        rec->flags |= UMBER_RECORD_GPU_TIMED;
        if (m->mixed_gpu_by_kind) {
            uint64_t ns = m->empty_gpu_ns;
            if (rec->kind_instances[UMBER_STAT_FILL] > 0) {
                ns += m->fill_gpu_ns;
            }
            if (rec->kind_instances[UMBER_STAT_GRADIENT] > 0) {
                ns += m->grad_gpu_ns;
            }
            rec->gpu_ns = ns;
        } else {
            rec->gpu_ns = rec->instances > 0 ? m->full_gpu_ns : m->empty_gpu_ns;
        }
        if (rec->recorded & UMBER_RECORD_PASSES) {
            rec->pass_count = 1;
            snprintf(rec->passes[0].name, sizeof rec->passes[0].name, "main");
            rec->passes[0].element = 0;
            rec->passes[0].gpu_ns = rec->gpu_ns;
        }
    }
    return 1;
}
static int m_prepare(umber_backend *b, const umber_plan *plan) {
    return 1;
}
static uint64_t m_memory(umber_backend *b) {
    return 4096;
}
static const char *m_error(umber_backend *b) {
    return ((vp_mock_backend *)b)->error;
}
static void m_destroy(umber_backend *b) {
    free(b);
}

static const umber_backend_ops VP_MOCK_OPS = {
    .image = m_image,
    .drop_image = m_drop_image,
    .offscreen = m_offscreen,
    .resize = m_resize,
    .size = m_size,
    .capture = m_capture,
    .captured = m_captured,
    .read = m_read,
    .done = m_done,
    .ready = m_ready,
    .close_target = m_close_target,
    .frame = m_frame,
    .apart = m_apart,
    .lost = m_lost,
    .finish = m_finish,
    .prepare = m_prepare,
    .memory = m_memory,
    .error = m_error,
    .destroy = m_destroy,
};

static void overlay_fill_cb(void *data, const umber_overlay_view *view, umber_overlay_sink *sink) {
    (void)data;
    umber_command *c = umber_overlay_command(sink);
    assert(c != NULL);
    c->kind = UMBER_FILL;
    c->x = 0;
    c->y = 0;
    c->w = (float)view->width;
    c->h = (float)view->height;
    c->colour = GREEN;
}

static char *serialize_report(const umber_autopsy_report *rep, size_t *len_out) {
    size_t len = umber_autopsy_json(rep, NULL, 0);
    char *buf = malloc(len + 1);
    assert(buf != NULL && umber_autopsy_json(rep, buf, len + 1) == len);
    if (len_out != NULL) {
        *len_out = len;
    }
    return buf;
}

static void test_core_viewport_accounting(void) {
    char why[256] = "";
    vp_mock_backend *m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &VP_MOCK_OPS;
    m->gpu_timed = true;
    m->report_submitted = true;
    m->full_gpu_ns = 3048;
    m->empty_gpu_ns = 1000;

    umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&m->base, 100, 100, why, sizeof why);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(g != NULL && t != NULL && rec != NULL);

    static const int32_t clip[4] = {90, -5, 25, 20};
    umber_command partial = {.kind = UMBER_FILL, .x = -37, .y = 69, .w = 100, .h = 40, .colour = RED, .element = 1};
    umber_frame fr_partial = {.commands = &partial, .count = 1, .clips = clip, .clip_count = 1, .clear = BLACK};

    /* 1. Lightweight extent provenance is recorded without UMBER_RECORD_VIEWPORT_AREA, while area tally stays off. */
    umber_recording(g, 0);
    assert(umber_draw(g, t, &fr_partial, rec) == 1 && umber_finish(g, rec) == 1);
    assert((rec->flags & UMBER_RECORD_VIEWPORT_EXTENT) != 0);
    assert((rec->flags & UMBER_RECORD_VIEWPORT_PIXELS) == 0);
    assert(rec->viewport_width == 100 && rec->viewport_height == 100 &&
           rec->viewport_kind_pixels[UMBER_STAT_FILL] == 0);

    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_KINDS);
    assert(umber_draw(g, t, &fr_partial, rec) == 1 && umber_finish(g, rec) == 1);
    assert((rec->flags & UMBER_RECORD_VIEWPORT_EXTENT) != 0);
    assert((rec->flags & UMBER_RECORD_VIEWPORT_PIXELS) == 0);
    assert(rec->viewport_width == 100 && rec->viewport_height == 100);
    assert(rec->kind_pixels[UMBER_STAT_FILL] == 4284 && rec->viewport_kind_pixels[UMBER_STAT_FILL] == 0);

    char rjson[8192];
    size_t rlen = umber_record_json(rec, rjson, sizeof rjson);
    assert(rlen > 0 && rlen < sizeof rjson);
    assert(strstr(rjson, "\"viewport\":{\"available\":true,\"width\":100,\"height\":100}") != NULL);
    assert(strstr(rjson, "\"viewport_pixels\"") == NULL);

    /* 1b. UMBER_RECORD_VIEWPORT_AREA alone tallies viewport pixels without raw kind pixels. */
    umber_recording(g, UMBER_RECORD_VIEWPORT_AREA);
    assert(umber_draw(g, t, &fr_partial, rec) == 1 && umber_finish(g, rec) == 1);
    assert((rec->flags & UMBER_RECORD_VIEWPORT_EXTENT) != 0 && (rec->flags & UMBER_RECORD_VIEWPORT_PIXELS) != 0);
    assert(rec->kind_pixels[UMBER_STAT_FILL] == 0 && rec->viewport_kind_pixels[UMBER_STAT_FILL] == 2048);

    /* 2. UMBER_RECORD_KINDS | UMBER_RECORD_VIEWPORT_AREA records both raw and viewport-intersected quad areas. */
    umber_recording(g, UMBER_RECORD_KINDS | UMBER_RECORD_VIEWPORT_AREA | UMBER_RECORD_ELEMENTS);
    assert(umber_draw(g, t, &fr_partial, rec) == 1 && umber_finish(g, rec) == 1);
    assert((rec->flags & UMBER_RECORD_VIEWPORT_EXTENT) != 0 && (rec->flags & UMBER_RECORD_VIEWPORT_PIXELS) != 0);
    assert(rec->viewport_width == 100 && rec->viewport_height == 100);
    assert(rec->kind_pixels[UMBER_STAT_FILL] == 4284 && rec->viewport_kind_pixels[UMBER_STAT_FILL] == 2048);
    assert(rec->elements[0].pixels == 4284);

    rlen = umber_record_json(rec, rjson, sizeof rjson);
    assert(rlen > 0 && rlen < sizeof rjson);
    assert(strstr(rjson, "\"viewport\":{\"available\":true,\"width\":100,\"height\":100}") != NULL);
    assert(strstr(rjson, "\"fill\":{\"instances\":1,\"pixels\":4284,\"viewport_pixels\":2048}") != NULL);

    /* 3. Multiplicity > 1x: two translucent 100x100 fills sum to 20,000 viewport pixels (2.0x). */
    umber_command overlap[2] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 100, .h = 100, .colour = HALF_RED, .element = 1},
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 100, .h = 100, .colour = HALF_RED, .element = 2},
    };
    umber_frame fr_overlap = {.commands = overlap, .count = 2, .clear = BLACK};
    assert(umber_draw(g, t, &fr_overlap, rec) == 1 && umber_finish(g, rec) == 1);
    assert((rec->flags & UMBER_RECORD_VIEWPORT_PIXELS) != 0);
    assert(rec->kind_instances[UMBER_STAT_FILL] == 2);
    assert(rec->kind_pixels[UMBER_STAT_FILL] == 2u * 102u * 102u);
    assert(rec->viewport_kind_pixels[UMBER_STAT_FILL] == 20000u);

    /* 4. Skipped draw, failed draw, and unverified backend submission leave viewport unavailable. */
    m->skip_next = true;
    assert(umber_draw(g, t, &fr_partial, rec) == 1);
    assert((rec->flags & UMBER_RECORD_SKIPPED) != 0 &&
           (rec->flags & (UMBER_RECORD_VIEWPORT_EXTENT | UMBER_RECORD_VIEWPORT_PIXELS)) == 0);
    assert(rec->viewport_width == 0 && rec->viewport_height == 0 && rec->viewport_kind_pixels[UMBER_STAT_FILL] == 0);

    m->fail_next = true;
    assert(umber_draw(g, t, &fr_partial, rec) == 0);
    assert((rec->flags & (UMBER_RECORD_VIEWPORT_EXTENT | UMBER_RECORD_VIEWPORT_PIXELS)) == 0);

    m->report_submitted = false;
    assert(umber_draw(g, t, &fr_partial, rec) == 1 && umber_finish(g, rec) == 1);
    assert((rec->flags & (UMBER_RECORD_VIEWPORT_EXTENT | UMBER_RECORD_VIEWPORT_PIXELS)) == 0 &&
           rec->kind_pixels[UMBER_STAT_FILL] == 4284);
    assert(rec->viewport_kind_pixels[UMBER_STAT_FILL] == 0);
    rlen = umber_record_json(rec, rjson, sizeof rjson);
    assert(rlen > 0 && rlen < sizeof rjson);
    assert(strstr(rjson, "\"viewport\":{\"available\":false}") != NULL);
    assert(strstr(rjson, "\"viewport_pixels\"") == NULL);
    m->report_submitted = true;

    /* 5. Dynamic-extent resize during op_frame with deferred clear fold (folded vs unfolded). */
    t->dynamic_extent = true;
    umber_command fold_cmds[2] = {
        {.kind = UMBER_FILL, .x = 0, .y = 0, .w = 100, .h = 100, .colour = RED, .element = 1},
        {.kind = UMBER_FILL, .x = 20, .y = 20, .w = 10, .h = 10, .colour = GREEN, .element = 2},
    };
    umber_frame fr_fold = {.commands = fold_cmds, .count = 2, .clear = BLACK};

    /* 5a. Shrink to 80x80 during submit: fold still covers target, first fill omitted. */
    m->dynamic_w = 80;
    m->dynamic_h = 80;
    assert(umber_draw(g, t, &fr_fold, rec) == 1 && umber_finish(g, rec) == 1);
    assert((rec->flags & UMBER_RECORD_VIEWPORT_PIXELS) != 0);
    assert(rec->viewport_width == 80 && rec->viewport_height == 80);
    assert(rec->instances == 1 && rec->kind_instances[UMBER_STAT_FILL] == 1);
    assert(rec->kind_pixels[UMBER_STAT_FILL] == 144 && rec->viewport_kind_pixels[UMBER_STAT_FILL] == 144);

    /* 5b. Grow to 120x120 during submit: exceeds fold_cover (100x100), first fill drawn and tallied at 120x120. */
    assert(umber_target_resize(t, 100, 100) == 1);
    m->dynamic_w = 120;
    m->dynamic_h = 120;
    assert(umber_draw(g, t, &fr_fold, rec) == 1 && umber_finish(g, rec) == 1);
    assert((rec->flags & UMBER_RECORD_VIEWPORT_PIXELS) != 0);
    assert(rec->viewport_width == 120 && rec->viewport_height == 120);
    assert(rec->instances == 2 && rec->kind_instances[UMBER_STAT_FILL] == 2);
    assert(rec->kind_pixels[UMBER_STAT_FILL] == 102u * 102u + 144u);
    assert(rec->viewport_kind_pixels[UMBER_STAT_FILL] == 101u * 101u + 144u);

    /* 5c. Overlay attached + dynamic resize to 50x100: post-submit re-tally excludes overlay instances. */
    assert(umber_target_resize(t, 100, 100) == 1);
    assert(umber_overlay(g, overlay_fill_cb, NULL) == 1);
    m->dynamic_w = 50;
    m->dynamic_h = 100;
    assert(umber_draw(g, t, &fr_partial, rec) == 1 && umber_finish(g, rec) == 1);
    assert(rec->overlay_instances == 1 && rec->instances == 1);
    assert(rec->viewport_width == 50 && rec->viewport_height == 100);
    assert(rec->kind_pixels[UMBER_STAT_FILL] == 4284 && rec->viewport_kind_pixels[UMBER_STAT_FILL] == 1600);
    assert(umber_overlay(g, NULL, NULL) == 1);
    t->dynamic_extent = false;
    m->dynamic_w = 0;
    m->dynamic_h = 0;

    /* 6. UMBER_FRAME_REPLAN retry picks up resized extent cleanly. */
    assert(umber_target_resize(t, 100, 100) == 1);
    m->replan_once = true;
    m->replan_w = 50;
    m->replan_h = 100;
    assert(umber_draw(g, t, &fr_partial, rec) == 1 && umber_finish(g, rec) == 1);
    assert((rec->flags & UMBER_RECORD_VIEWPORT_PIXELS) != 0);
    assert(rec->viewport_width == 50 && rec->viewport_height == 100);
    assert(rec->viewport_kind_pixels[UMBER_STAT_FILL] == 1600);

    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);
    puts("test_core_viewport_accounting OK");
}

static void test_autopsy_deterministic_and_edge_cases(void) {
    char why[256] = "";
    vp_mock_backend *m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &VP_MOCK_OPS;
    m->gpu_timed = true;
    m->report_submitted = true;
    m->full_gpu_ns = 3048;
    m->empty_gpu_ns = 1000;

    umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&m->base, 100, 100, why, sizeof why);
    assert(g != NULL && t != NULL);

    static const int32_t clip[4] = {90, -5, 25, 20};
    umber_command partial = {.kind = UMBER_FILL, .x = -37, .y = 69, .w = 100, .h = 40, .colour = RED, .element = 1};
    umber_command outside = {.kind = UMBER_FILL, .x = 200, .y = 200, .w = 100, .h = 100, .colour = RED, .element = 1};
    umber_command empty_c = {
        .kind = UMBER_FILL, .clip = 1, .x = 20, .y = 20, .w = 20, .h = 10, .colour = RED, .element = 1};
    umber_frame fr_part = {.commands = &partial, .count = 1, .clear = BLACK};
    umber_frame fr_out = {.commands = &outside, .count = 1, .clear = BLACK};
    umber_frame fr_emp = {.commands = &empty_c, .count = 1, .clips = clip, .clip_count = 1, .clear = BLACK};

    umber_autopsy_options opts = {
        .rounds = 3,
        .warmup = 0,
        .warmup_disabled = true,
        .no_elements = true,
        .seed = 1,
        .glass = UMBER_GLASS_FALLBACK,
        .gpu_clock_path = "/dev/null",
    };

    /* 1. Deterministic +2048 ns over 2048 vp_px -> 1000.000 us/Mpx (not 478.058). */
    umber_capture cap_part = {.width = 100, .height = 100, .frames = &fr_part, .frame_count = 1};
    umber_autopsy_report rep = {0};
    assert(umber_autopsy_run(g, t, &cap_part, &opts, &rep, why, sizeof why) == 1);
    assert(rep.full.viewport_pixels_available && rep.full.total_pixels == 4284 &&
           rep.full.viewport_total_pixels == 2048);
    assert(rep.floor.viewport_pixels_available && rep.floor.viewport_total_pixels == 0);
    assert(rep.primitive_count == 1 && rep.primitives[0].viewport_pixels_available &&
           rep.primitives[0].viewport_pixels == 2048 && fabs(rep.primitives[0].delta_gpu_ns - 2048.0) < 1e-6);
    char *jpos = serialize_report(&rep, NULL);
    assert(strstr(jpos, "\"overdraw_x\":0.205") != NULL);
    assert(strstr(jpos, "\"kpx_per_inst\":2.048") != NULL);
    assert(strstr(jpos, "\"us_per_mpx\":1000.000") != NULL);
    free(jpos);
    umber_autopsy_free(&rep);

    /* 2. Signed negative delta (-2048 ns over 2048 vp_px -> -1000.000 us/Mpx). */
    m->full_gpu_ns = 1000;
    m->empty_gpu_ns = 3048;
    assert(umber_autopsy_run(g, t, &cap_part, &opts, &rep, why, sizeof why) == 1);
    assert(fabs(rep.primitives[0].delta_gpu_ns - (-2048.0)) < 1e-6);
    char *jneg = serialize_report(&rep, NULL);
    assert(strstr(jneg, "\"us_per_mpx\":-1000.000") != NULL);
    free(jneg);
    umber_autopsy_free(&rep);
    m->full_gpu_ns = 3048;
    m->empty_gpu_ns = 1000;

    /* 3. Outside fill: 1 instance, +2048 ns delta, 0 vp_px -> overdraw=0, kpx/i=0, us/Mpx=null. */
    umber_capture cap_out = {.width = 100, .height = 100, .frames = &fr_out, .frame_count = 1};
    assert(umber_autopsy_run(g, t, &cap_out, &opts, &rep, why, sizeof why) == 1);
    assert(rep.full.total_pixels == 10404 && rep.full.viewport_pixels_available && rep.full.viewport_total_pixels == 0);
    assert(rep.primitives[0].instances == 1 && rep.primitives[0].pixels == 10404 &&
           rep.primitives[0].viewport_pixels == 0);
    char *jout = serialize_report(&rep, NULL);
    assert(strstr(jout, "\"viewport_pixels_available\":true,\"viewport_pixels\":0,\"overdraw_x\":0.000,"
                        "\"kpx_per_inst\":0.000,\"us_per_mpx\":null") != NULL);
    free(jout);
    umber_autopsy_free(&rep);

    /* 4. Empty clip: 0 instances, 0 vp_px -> overdraw=0, kpx/i=null, us/Mpx=null. */
    umber_capture cap_emp = {.width = 100, .height = 100, .frames = &fr_emp, .frame_count = 1};
    assert(umber_autopsy_run(g, t, &cap_emp, &opts, &rep, why, sizeof why) == 1);
    char *jemp = serialize_report(&rep, NULL);
    assert(strstr(jemp, "\"viewport_pixels_available\":true,\"viewport_pixels\":0,\"overdraw_x\":0.000,"
                        "\"kpx_per_inst\":null,\"us_per_mpx\":null") != NULL);
    free(jemp);
    umber_autopsy_free(&rep);

    /* 5. Absent GPU timestamps: overdraw & kpx/i stay defined, us/Mpx is null. */
    m->gpu_timed = false;
    assert(umber_autopsy_run(g, t, &cap_part, &opts, &rep, why, sizeof why) == 1);
    assert(!rep.gpu_available && rep.full.viewport_pixels_available);
    char *jng = serialize_report(&rep, NULL);
    assert(strstr(jng, "\"overdraw_x\":0.205,\"kpx_per_inst\":2.048,\"us_per_mpx\":null") != NULL);
    free(jng);
    umber_autopsy_free(&rep);
    m->gpu_timed = true;

    /* 6. Multi-frame capture: matching extents average cleanly; mid-sequence extent change marks unavailable. */
    umber_frame two_frames[2] = {fr_part, fr_out};
    umber_capture cap_two = {.width = 100, .height = 100, .frames = two_frames, .frame_count = 2};
    assert(umber_autopsy_run(g, t, &cap_two, &opts, &rep, why, sizeof why) == 1);
    assert(rep.full.viewport_pixels_available);
    assert(rep.full.total_pixels == (4284u + 10404u) / 2u);
    assert(rep.full.viewport_total_pixels == 1024u);
    umber_autopsy_free(&rep);

    m->seq_mismatch_second = true;
    m->seq_draw_idx = 0;
    assert(umber_autopsy_run(g, t, &cap_two, &opts, &rep, why, sizeof why) == 1);
    assert(!rep.full.viewport_pixels_available && rep.full.viewport_total_pixels == 0);
    assert(rep.full.total_pixels == (4284u + 10404u) / 2u);
    assert(!rep.primitives[0].viewport_pixels_available);
    umber_autopsy_free(&rep);
    m->seq_mismatch_second = false;

    /* 7. Target extent mismatched with capture (80x80 vs 100x100) marks viewport unavailable. */
    assert(umber_target_resize(t, 80, 80) == 1);
    m->ignore_resize = true;
    assert(umber_autopsy_run(g, t, &cap_part, &opts, &rep, why, sizeof why) == 1);
    assert(!rep.full.viewport_pixels_available && !rep.floor.viewport_pixels_available);
    assert(rep.full.total_pixels == 4284 && rep.primitives[0].pixels == 4284);
    char *jmm = serialize_report(&rep, NULL);
    assert(strstr(jmm, "\"viewport_pixels_available\":false,\"viewport_total_pixels\":null") != NULL);
    assert(strstr(jmm, "\"viewport_pixels_available\":false,\"viewport_pixels\":null,\"overdraw_x\":null,"
                       "\"kpx_per_inst\":null,\"us_per_mpx\":null") != NULL);
    free(jmm);
    umber_autopsy_free(&rep);

    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);
    puts("test_autopsy_deterministic_and_edge_cases OK");
}

static char *replace_once(const char *haystack, const char *needle, const char *repl) {
    const char *hit = strstr(haystack, needle);
    assert(hit != NULL);
    size_t pre = (size_t)(hit - haystack);
    size_t nlen = strlen(needle);
    size_t rlen = strlen(repl);
    size_t post = strlen(hit + nlen);
    char *out = malloc(pre + rlen + post + 1);
    assert(out != NULL);
    memcpy(out, haystack, pre);
    memcpy(out + pre, repl, rlen);
    memcpy(out + pre + rlen, hit + nlen, post + 1);
    return out;
}

static void test_json_codec_viewport_compat_and_validation(void) {
    char why[256] = "";
    vp_mock_backend *m = calloc(1, sizeof *m);
    assert(m != NULL);
    m->base.ops = &VP_MOCK_OPS;
    m->gpu_timed = true;
    m->report_submitted = true;
    m->full_gpu_ns = 3048;
    m->empty_gpu_ns = 1000;
    umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&m->base, 100, 100, why, sizeof why);
    assert(g != NULL && t != NULL);

    umber_command partial = {.kind = UMBER_FILL, .x = -37, .y = 69, .w = 100, .h = 40, .colour = RED, .element = 1};
    umber_frame fr = {.commands = &partial, .count = 1, .clear = BLACK};
    umber_capture cap = {.width = 100, .height = 100, .frames = &fr, .frame_count = 1};
    umber_autopsy_options opts = {.rounds = 1,
                                  .warmup = 0,
                                  .warmup_disabled = true,
                                  .no_elements = true,
                                  .seed = 1,
                                  .gpu_clock_path = "/dev/null"};
    umber_autopsy_report rep = {0};
    assert(umber_autopsy_run(g, t, &cap, &opts, &rep, why, sizeof why) == 1);

    size_t jlen = 0;
    char *good = serialize_report(&rep, &jlen);
    umber_autopsy_report parsed = {0};
    assert(umber_autopsy_parse_json(good, jlen, &parsed, why, sizeof why) == 1);
    assert(parsed.full.viewport_pixels_available && parsed.full.viewport_total_pixels == 2048);
    assert(parsed.full.viewport_kind_pixels[UMBER_STAT_FILL] == 2048);
    assert(parsed.primitives[0].viewport_pixels_available && parsed.primitives[0].viewport_pixels == 2048);
    umber_autopsy_free(&parsed);

    /* Malformed/inconsistent viewport availability combinations must be rejected. */
    const struct {
        const char *from;
        const char *to;
    } bad_cases[] = {
        {"\"viewport_pixels_available\":true,\"viewport_total_pixels\":2048",
         "\"viewport_pixels_available\":true,\"viewport_total_pixels\":null"},
        {"\"viewport_pixels_available\":true,\"viewport_total_pixels\":2048", "\"viewport_pixels_available\":true"},
        {"\"viewport_pixels_available\":true,\"viewport_total_pixels\":2048",
         "\"viewport_pixels_available\":false,\"viewport_total_pixels\":2048"},
        {"\"viewport_pixels_available\":true,\"viewport_total_pixels\":2048",
         "\"viewport_pixels_available\":true,\"viewport_total_pixels\":-1"},
        {"\"fill\":{\"instances\":1,\"pixels\":4284,\"viewport_pixels\":2048}",
         "\"fill\":{\"instances\":1,\"pixels\":4284}"},
        {"\"viewport_pixels_available\":true,\"viewport_pixels\":2048",
         "\"viewport_pixels_available\":true,\"viewport_pixels\":null"},
        {"\"viewport_pixels_available\":true,\"viewport_pixels\":2048",
         "\"viewport_pixels_available\":false,\"viewport_pixels\":2048"},
    };
    for (size_t i = 0; i < sizeof bad_cases / sizeof *bad_cases; i++) {
        char *mut = replace_once(good, bad_cases[i].from, bad_cases[i].to);
        umber_autopsy_report bad = {0};
        assert(umber_autopsy_parse_json(mut, strlen(mut), &bad, why, sizeof why) == 0);
        free(mut);
    }

    /* Legacy-style JSON (no viewport_* fields, old numeric derived ratios) parses cleanly as unavailable. */
    umber_autopsy_report legacy_src = rep;
    legacy_src.full.viewport_pixels_available = false;
    legacy_src.floor.viewport_pixels_available = false;
    umber_autopsy_primitive pcopy = rep.primitives[0];
    pcopy.viewport_pixels_available = false;
    legacy_src.primitives = &pcopy;
    char *unavail = serialize_report(&legacy_src, NULL);
    /* Strip viewport_pixels_available / viewport_total_pixels / viewport_pixels to simulate legacy v2 JSON. */
    char *s1 = replace_once(unavail, "\"viewport_pixels_available\":false,\"viewport_total_pixels\":null,", "");
    char *s2 = replace_once(s1, "\"viewport_pixels_available\":false,\"viewport_total_pixels\":null,", "");
    char *s3 = replace_once(s2, "\"viewport_pixels_available\":false,\"viewport_pixels\":null,", "");
    char *legacy = replace_once(s3, "\"overdraw_x\":null", "\"overdraw_x\":0.428");
    free(unavail);
    free(s1);
    free(s2);
    free(s3);
    assert(umber_autopsy_parse_json(legacy, strlen(legacy), &parsed, why, sizeof why) == 1);
    assert(!parsed.full.viewport_pixels_available && !parsed.floor.viewport_pixels_available);
    assert(!parsed.primitives[0].viewport_pixels_available);
    assert(parsed.full.total_pixels == 4284 && parsed.primitives[0].pixels == 4284);
    char *reemit = serialize_report(&parsed, NULL);
    assert(strstr(reemit, "\"overdraw_x\":null") != NULL && strstr(reemit, "\"us_per_mpx\":null") != NULL);
    assert(strstr(reemit, "0.428") == NULL);
    free(reemit);
    free(legacy);
    umber_autopsy_free(&parsed);

    free(good);
    umber_autopsy_free(&rep);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&m->base);
    puts("test_json_codec_viewport_compat_and_validation OK");
}

static const umber_autopsy_primitive *find_prim(const umber_autopsy_report *rep, uint16_t kind) {
    for (uint32_t i = 0; i < rep->primitive_count; i++) {
        if (rep->primitives[i].kind == kind) {
            return &rep->primitives[i];
        }
    }
    return NULL;
}

static void test_autopsy_multiround_and_recording_separation(void) {
    char why[256] = "";
    umber_command partial = {.kind = UMBER_FILL, .x = -37, .y = 69, .w = 100, .h = 40, .colour = RED, .element = 1};
    umber_command mixed[2] = {
        {.kind = UMBER_FILL, .x = -37, .y = 69, .w = 100, .h = 40, .colour = RED, .element = 1},
        {.kind = UMBER_GRADIENT, .x = 20, .y = 20, .w = 10, .h = 10, .colour = GREEN, .colour2 = GREEN, .element = 2},
    };
    umber_frame fr_part = {.commands = &partial, .count = 1, .clear = BLACK};
    umber_frame fr_mix = {.commands = mixed, .count = 2, .clear = BLACK};
    umber_capture cap_part = {.width = 100, .height = 100, .frames = &fr_part, .frame_count = 1};
    umber_capture cap_mix = {.width = 100, .height = 100, .frames = &fr_mix, .frame_count = 1};
    umber_autopsy_options opts = {
        .rounds = 3,
        .warmup = 0,
        .warmup_disabled = true,
        .no_elements = true,
        .seed = 1,
        .glass = UMBER_GLASS_FALLBACK,
        .gpu_clock_path = "/dev/null",
    };

    /* 1. After-first-round resize (positive and negative signed GPU deltas): raw counts/deltas kept, vp unavailable. */
    for (int neg = 0; neg < 2; neg++) {
        vp_mock_backend *m = calloc(1, sizeof *m);
        assert(m != NULL);
        m->base.ops = &VP_MOCK_OPS;
        m->gpu_timed = true;
        m->report_submitted = true;
        m->full_gpu_ns = neg ? 1000 : 3048;
        m->empty_gpu_ns = neg ? 3048 : 1000;
        /* Draw 0 is umber_prepare, draws 1..3 are round 0 (100x100), draws 4..9 are rounds 1..2 (50x100). */
        m->resize_after_draws = 4;
        m->resize_w = 50;
        m->resize_h = 100;

        umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(&m->base, 100, 100, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_autopsy_report rep = {0};
        assert(umber_autopsy_run(g, t, &cap_part, &opts, &rep, why, sizeof why) == 1);
        assert(!rep.full.viewport_pixels_available && rep.full.viewport_total_pixels == 0);
        assert(!rep.floor.viewport_pixels_available && rep.floor.viewport_total_pixels == 0);
        assert(rep.full.total_pixels == 4284 && rep.primitive_count == 1);
        assert(!rep.primitives[0].viewport_pixels_available && rep.primitives[0].viewport_pixels == 0);
        assert(rep.primitives[0].pixels == 4284 && rep.primitives[0].instances == 1);
        assert(rep.gpu_available && fabs(rep.primitives[0].delta_gpu_ns - (neg ? -2048.0 : 2048.0)) < 1e-6);

        size_t jlen = 0;
        char *j = serialize_report(&rep, &jlen);
        assert(strstr(j, "\"viewport_pixels_available\":false,\"viewport_total_pixels\":null") != NULL);
        assert(strstr(j, "\"viewport_pixels_available\":false,\"viewport_pixels\":null,\"overdraw_x\":null,"
                         "\"kpx_per_inst\":null,\"us_per_mpx\":null") != NULL);
        umber_autopsy_report rt = {0};
        assert(umber_autopsy_parse_json(j, jlen, &rt, why, sizeof why) == 1);
        assert(!rt.full.viewport_pixels_available && !rt.floor.viewport_pixels_available &&
               !rt.primitives[0].viewport_pixels_available);
        umber_autopsy_free(&rt);
        free(j);
        umber_autopsy_free(&rep);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(&m->base);
    }

    /* 2. Variant-only mismatch and missing submission across full, floor, and individual primitive ablation. */
    for (int drop = 0; drop < 2; drop++) {
        for (uint32_t mode = 1; mode <= 3; mode++) {
            vp_mock_backend *m = calloc(1, sizeof *m);
            assert(m != NULL);
            m->base.ops = &VP_MOCK_OPS;
            m->gpu_timed = true;
            m->report_submitted = true;
            m->mixed_gpu_by_kind = true;
            m->empty_gpu_ns = 1000;
            m->fill_gpu_ns = 2048;
            m->grad_gpu_ns = 144;
            m->mismatch_variant_mode = mode;
            m->mismatch_on_visit = 3; /* third measured visit (round 2) */
            m->mismatch_drop_submitted = drop != 0;

            umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
            umber_target *t = umber_offscreen_target(&m->base, 100, 100, why, sizeof why);
            assert(g != NULL && t != NULL);
            umber_autopsy_report rep = {0};
            assert(umber_autopsy_run(g, t, &cap_mix, &opts, &rep, why, sizeof why) == 1);
            const umber_autopsy_primitive *pf = find_prim(&rep, UMBER_FILL);
            const umber_autopsy_primitive *pg = find_prim(&rep, UMBER_GRADIENT);
            assert(pf != NULL && pg != NULL);
            assert(rep.full.total_pixels == 4428 && pf->pixels == 4284 && pg->pixels == 144);
            assert(fabs(pf->delta_gpu_ns - 2048.0) < 1e-6 && fabs(pg->delta_gpu_ns - 144.0) < 1e-6);

            if (mode == 1) {
                /* Only without_fill mismatched/missing: full, floor, and gradient stay valid; fill is unavailable. */
                assert(rep.full.viewport_pixels_available && rep.full.viewport_total_pixels == 2192);
                assert(rep.floor.viewport_pixels_available && rep.floor.viewport_total_pixels == 0);
                assert(!pf->viewport_pixels_available && pf->viewport_pixels == 0);
                assert(pg->viewport_pixels_available && pg->viewport_pixels == 144);
            } else if (mode == 2) {
                /* Only floor mismatched/missing: floor unavailable; full and both primitives stay valid. */
                assert(rep.full.viewport_pixels_available && rep.full.viewport_total_pixels == 2192);
                assert(!rep.floor.viewport_pixels_available && rep.floor.viewport_total_pixels == 0);
                assert(pf->viewport_pixels_available && pf->viewport_pixels == 2048);
                assert(pg->viewport_pixels_available && pg->viewport_pixels == 144);
            } else {
                /* Full mismatched/missing: full and all primitives unavailable; floor stays known zero. */
                assert(!rep.full.viewport_pixels_available && rep.full.viewport_total_pixels == 0);
                assert(rep.floor.viewport_pixels_available && rep.floor.viewport_total_pixels == 0);
                assert(!pf->viewport_pixels_available && pf->viewport_pixels == 0);
                assert(!pg->viewport_pixels_available && pg->viewport_pixels == 0);
            }

            size_t jlen = 0;
            char *j = serialize_report(&rep, &jlen);
            umber_autopsy_report rt = {0};
            assert(umber_autopsy_parse_json(j, jlen, &rt, why, sizeof why) == 1);
            assert(rt.full.viewport_pixels_available == rep.full.viewport_pixels_available);
            assert(rt.floor.viewport_pixels_available == rep.floor.viewport_pixels_available);
            assert(find_prim(&rt, UMBER_FILL)->viewport_pixels_available == pf->viewport_pixels_available);
            assert(find_prim(&rt, UMBER_GRADIENT)->viewport_pixels_available == pg->viewport_pixels_available);
            umber_autopsy_free(&rt);
            free(j);
            umber_autopsy_free(&rep);
            umber_target_close(t);
            umber_close(g);
            umber_backend_close(&m->base);
        }
    }

    /* 3. Recording separation: warmup, element ranking, timing-only rounds, and ablations skip viewport-area math. */
    {
        vp_mock_backend *m = calloc(1, sizeof *m);
        assert(m != NULL);
        m->base.ops = &VP_MOCK_OPS;
        m->gpu_timed = true;
        m->report_submitted = true;
        m->mixed_gpu_by_kind = true;
        m->empty_gpu_ns = 1000;
        m->fill_gpu_ns = 2048;
        m->grad_gpu_ns = 144;
        /* Draw 0=prepare, 1..2=warmup(2), 3=probe_elements, 4..9=round 0 (6 variants), 10..21=rounds 1..2. */
        m->r0_start_draw = 4;
        m->r0_end_draw = 10;

        umber_autopsy_options full_opts = opts;
        full_opts.warmup = 2;
        full_opts.warmup_disabled = false;
        full_opts.no_elements = false;

        umber *g = umber_open(&m->base, NULL, 0, why, sizeof why);
        umber_target *t = umber_offscreen_target(&m->base, 100, 100, why, sizeof why);
        assert(g != NULL && t != NULL);
        umber_autopsy_report rep = {0};
        assert(umber_autopsy_run(g, t, &cap_mix, &full_opts, &rep, why, sizeof why) == 1);
        assert(m->total_draws == 22);
        assert(m->vp_area_draws == 2); /* only round-0 full and round-0 floor */
        assert(m->vp_area_before_r0 == 0 && m->vp_area_after_r0 == 0 && m->vp_area_ablation_draws == 0);
        assert(rep.full.viewport_pixels_available && rep.full.viewport_total_pixels == 2192);
        assert(rep.floor.viewport_pixels_available && rep.floor.viewport_total_pixels == 0);
        assert(find_prim(&rep, UMBER_FILL)->viewport_pixels_available &&
               find_prim(&rep, UMBER_FILL)->viewport_pixels == 2048);
        assert(find_prim(&rep, UMBER_GRADIENT)->viewport_pixels_available &&
               find_prim(&rep, UMBER_GRADIENT)->viewport_pixels == 144);
        assert(rep.element_count == 2);
        umber_autopsy_free(&rep);
        umber_target_close(t);
        umber_close(g);
        umber_backend_close(&m->base);
    }

    /* 4. Interleaved slots isolate per-slot after-first-round resize without tainting a stable sibling slot. */
    {
        vp_mock_backend *m0 = calloc(1, sizeof *m0);
        vp_mock_backend *m1 = calloc(1, sizeof *m1);
        assert(m0 != NULL && m1 != NULL);
        m0->base.ops = &VP_MOCK_OPS;
        m0->gpu_timed = true;
        m0->report_submitted = true;
        m0->full_gpu_ns = 3048;
        m0->empty_gpu_ns = 1000;
        *m1 = *m0;
        m1->resize_after_draws = 4;
        m1->resize_w = 50;
        m1->resize_h = 100;

        umber *g0 = umber_open(&m0->base, NULL, 0, why, sizeof why);
        umber *g1 = umber_open(&m1->base, NULL, 0, why, sizeof why);
        umber_target *t0 = umber_offscreen_target(&m0->base, 100, 100, why, sizeof why);
        umber_target *t1 = umber_offscreen_target(&m1->base, 100, 100, why, sizeof why);
        assert(g0 != NULL && g1 != NULL && t0 != NULL && t1 != NULL);

        umber_autopsy_slot slots[2] = {
            {.core = g0, .target = t0, .options = opts},
            {.core = g1, .target = t1, .options = opts},
        };
        umber_autopsy_report reps[2] = {{0}, {0}};
        assert(umber_autopsy_run_interleaved(slots, 2, &cap_part, reps, why, sizeof why) == 1);
        assert(reps[0].full.viewport_pixels_available && reps[0].full.viewport_total_pixels == 2048);
        assert(reps[0].floor.viewport_pixels_available && reps[0].primitives[0].viewport_pixels_available);
        assert(!reps[1].full.viewport_pixels_available && !reps[1].floor.viewport_pixels_available &&
               !reps[1].primitives[0].viewport_pixels_available);
        assert(reps[1].full.total_pixels == 4284 && fabs(reps[1].primitives[0].delta_gpu_ns - 2048.0) < 1e-6);

        umber_autopsy_free(&reps[0]);
        umber_autopsy_free(&reps[1]);
        umber_target_close(t0);
        umber_target_close(t1);
        umber_close(g0);
        umber_close(g1);
        umber_backend_close(&m0->base);
        umber_backend_close(&m1->base);
    }

    puts("test_autopsy_multiround_and_recording_separation OK");
}

int main(void) {
    test_core_viewport_accounting();
    test_autopsy_deterministic_and_edge_cases();
    test_autopsy_multiround_and_recording_separation();
    test_json_codec_viewport_compat_and_validation();
    puts("test_viewport_overdraw OK");
    return 0;
}
