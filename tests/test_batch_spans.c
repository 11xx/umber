/* Unit and regression tests for P0/P1-A: span attribution, diagnostics,
 * 256x256 dependency-bitset batch_chunk() parity, and sorted lens-event cursor parity. */
#define _POSIX_C_SOURCE 200809L
#include "backend.h"
#include "umber.h"

#include <assert.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RGBA(r, g, b, a) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | (uint32_t)(a) << 24)

typedef struct rec_backend {
    umber_backend base;
    umber_instance *instances;
    uint32_t instance_count;
    uint32_t instance_cap;
    umber_op *ops;
    uint32_t op_count;
    uint32_t op_cap;
    uint32_t material_count;
    bool has_materials;
    umber_pass_time inject_passes[UMBER_MAX_PASSES];
    uint32_t inject_pass_count;
} rec_backend;

typedef struct rec_target {
    umber_target base;
    int w;
    int h;
} rec_target;

static int mock_image(umber_backend *b, uint32_t slot, int w, int h, const uint8_t *rgba) {
    (void)b;
    (void)slot;
    (void)w;
    (void)h;
    (void)rgba;
    return 1;
}

static void mock_drop_image(umber_backend *b, uint32_t slot) {
    (void)b;
    (void)slot;
}

static umber_target *mock_offscreen(umber_backend *b, int w, int h, int background, char *why, size_t why_size) {
    (void)why;
    (void)why_size;
    rec_target *t = calloc(1, sizeof *t);
    assert(t != NULL);
    t->base.backend = b;
    t->base.background = background;
    t->w = w;
    t->h = h;
    return &t->base;
}

static int mock_resize(umber_target *base, int w, int h) {
    rec_target *t = (rec_target *)base;
    t->w = w;
    t->h = h;
    return 1;
}

static void mock_size(const umber_target *base, int *w, int *h) {
    const rec_target *t = (const rec_target *)base;
    *w = t->w;
    *h = t->h;
}

static void mock_capture(umber_target *t) {
    (void)t;
}

static int mock_captured(const umber_target *t, int *w, int *h) {
    (void)t;
    (void)w;
    (void)h;
    return 0;
}

static int mock_read(umber_target *t, uint8_t *rgba, size_t cap) {
    (void)t;
    (void)rgba;
    (void)cap;
    return 0;
}

static int mock_done(umber_target *t) {
    (void)t;
    return 1;
}

static void mock_close_target(umber_target *t) {
    free(t);
}

static int mock_frame(umber_backend *base, umber_target *target, const umber_plan *plan, umber_record *rec) {
    rec_backend *b = (rec_backend *)base;
    rec_target *t = (rec_target *)target;
    if (plan->instance_count > b->instance_cap) {
        umber_instance *ni = realloc(b->instances, (size_t)plan->instance_count * sizeof *ni);
        assert(ni != NULL);
        b->instances = ni;
        b->instance_cap = plan->instance_count;
    }
    if (plan->instance_count > 0) {
        memcpy(b->instances, plan->instances, (size_t)plan->instance_count * sizeof *b->instances);
    }
    b->instance_count = plan->instance_count;
    if (plan->op_count > b->op_cap) {
        umber_op *no = realloc(b->ops, (size_t)plan->op_count * sizeof *no);
        assert(no != NULL);
        b->ops = no;
        b->op_cap = plan->op_count;
    }
    if (plan->op_count > 0) {
        memcpy(b->ops, plan->ops, (size_t)plan->op_count * sizeof *b->ops);
    }
    b->op_count = plan->op_count;
    b->material_count = plan->material_count;
    b->has_materials = plan->has_materials;
    uint32_t draws = 0;
    uint32_t breaks = 0;
    for (uint32_t i = 0; i < plan->op_count; i++) {
        if (plan->ops[i].kind == UMBER_OP_DRAW) {
            draws++;
        } else if (plan->ops[i].kind == UMBER_OP_TAKE) {
            breaks++;
        }
    }
    rec->draws = draws;
    rec->pass_breaks = breaks;
    target->submitted_width = t->w;
    target->submitted_height = t->h;
    return UMBER_FRAME_DRAWN;
}

static int mock_apart(umber_backend *b) {
    (void)b;
    return 0;
}

static int mock_lost(umber_backend *b) {
    (void)b;
    return 0;
}

static int mock_ready(umber_target *t) {
    (void)t;
    return 1;
}

static int mock_finish(umber_backend *base, umber_record *rec) {
    rec_backend *b = (rec_backend *)base;
    if (b->inject_pass_count > 0 && (rec->recorded & UMBER_RECORD_PASSES) != 0) {
        rec->pass_count = b->inject_pass_count;
        memcpy(rec->passes, b->inject_passes, (size_t)b->inject_pass_count * sizeof *rec->passes);
    }
    return 1;
}

static int mock_finished(umber_backend *b, umber_record *rec) {
    (void)b;
    (void)rec;
    return 1;
}

static int mock_prepare(umber_backend *b, const umber_plan *plan) {
    (void)b;
    (void)plan;
    return 1;
}

static uint64_t mock_memory(umber_backend *b) {
    (void)b;
    return 0;
}

static const char *mock_error(umber_backend *b) {
    (void)b;
    return "";
}

static void mock_destroy(umber_backend *base) {
    rec_backend *b = (rec_backend *)base;
    free(b->instances);
    free(b->ops);
    free(b);
}

static const umber_backend_ops MOCK_OPS = {
    .image = mock_image,
    .drop_image = mock_drop_image,
    .offscreen = mock_offscreen,
    .resize = mock_resize,
    .size = mock_size,
    .capture = mock_capture,
    .captured = mock_captured,
    .read = mock_read,
    .done = mock_done,
    .close_target = mock_close_target,
    .frame = mock_frame,
    .apart = mock_apart,
    .lost = mock_lost,
    .ready = mock_ready,
    .finish = mock_finish,
    .finished = mock_finished,
    .prepare = mock_prepare,
    .memory = mock_memory,
    .error = mock_error,
    .destroy = mock_destroy,
};

static rec_backend *open_mock_backend(void) {
    rec_backend *b = calloc(1, sizeof *b);
    assert(b != NULL);
    b->base.ops = &MOCK_OPS;
    b->base.split_pipelines = true;
    return b;
}

static uint64_t xorshift64(uint64_t *state) {
    uint64_t x = *state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    *state = x;
    return x;
}

static bool ref_quads_overlap(const float a[4], const float b[4]) {
    return a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3];
}

static umber_pipeline ref_pipe_of_instance(bool split, const umber_instance *in) {
    if (in->meta[0] == UMBER_I_MATERIAL) {
        if ((in->meta[3] & UMBER_INST_GLOW) != 0) {
            return UMBER_PIPE_MATERIAL_GLOW;
        }
        return (in->meta[3] & UMBER_INST_GLASS) != 0 ? UMBER_PIPE_MATERIAL_GLASS : UMBER_PIPE_MATERIAL_OPAQUE;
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

static bool ref_same_shadow(const umber_instance *a, const umber_instance *b) {
    return a->meta[0] == UMBER_I_SHADOW && b->meta[0] == UMBER_I_SHADOW && a->box[0] == b->box[0] &&
           a->box[1] == b->box[1] && a->box[2] == b->box[2] && a->box[3] == b->box[3];
}

typedef struct ref_node {
    uint32_t first;
    uint32_t count;
    umber_pipeline pipe;
    float bbox[4];
} ref_node;

/* Reference naive pairwise O(N^2) batch_chunk() oracle matching the pre-bitset algorithm. */
static void ref_naive_batch_stretch(bool split, umber_instance *insts, uint32_t total, bool skip_low_switch_chunks) {
    if (total <= 2) {
        return;
    }
    uint32_t switches = 0;
    umber_pipeline prev = ref_pipe_of_instance(split, &insts[0]);
    for (uint32_t i = 1; i < total; i++) {
        umber_pipeline next = ref_pipe_of_instance(split, &insts[i]);
        if (next != prev) {
            switches++;
            prev = next;
        }
    }
    if (switches < 2) {
        return;
    }
    umber_instance *tmp = malloc((size_t)total * sizeof *tmp);
    assert(tmp != NULL);
    uint32_t pos = 0;
    while (pos < total) {
        ref_node nodes[256];
        uint32_t n = 0;
        uint32_t chunk_switches = 0;
        uint32_t i = pos;
        while (i < total && n < 256) {
            umber_pipeline p = ref_pipe_of_instance(split, &insts[i]);
            ref_node nd = {.first = i, .count = 1, .pipe = p};
            memcpy(nd.bbox, insts[i].quad, sizeof nd.bbox);
            uint32_t j = i + 1;
            while (j < total) {
                if (ref_pipe_of_instance(split, &insts[j]) != p) {
                    break;
                }
                bool merge = (insts[i].meta[0] == UMBER_I_GLYPH && insts[j].meta[0] == UMBER_I_GLYPH) ||
                             ref_same_shadow(&insts[i], &insts[j]);
                if (!merge) {
                    break;
                }
                nd.bbox[0] = fminf(nd.bbox[0], insts[j].quad[0]);
                nd.bbox[1] = fminf(nd.bbox[1], insts[j].quad[1]);
                nd.bbox[2] = fmaxf(nd.bbox[2], insts[j].quad[2]);
                nd.bbox[3] = fmaxf(nd.bbox[3], insts[j].quad[3]);
                nd.count++;
                j++;
            }
            if (n > 0 && nodes[n - 1].pipe != p) {
                chunk_switches++;
            }
            nodes[n++] = nd;
            i = j;
        }
        uint32_t chunk_end = nodes[n - 1].first + nodes[n - 1].count;
        if (n >= 3 && (!skip_low_switch_chunks || chunk_switches >= 2)) {
            uint16_t blockers[256] = {0};
            uint16_t ready[UMBER_PIPE_COUNT][256];
            uint16_t head[UMBER_PIPE_COUNT] = {0};
            uint16_t tail[UMBER_PIPE_COUNT] = {0};
            uint16_t order[256];
            for (uint32_t a = 0; a < n; a++) {
                for (uint32_t b = a + 1; b < n; b++) {
                    if (ref_quads_overlap(nodes[a].bbox, nodes[b].bbox)) {
                        blockers[b]++;
                    }
                }
                if (blockers[a] == 0) {
                    ready[nodes[a].pipe][tail[nodes[a].pipe]++] = (uint16_t)a;
                }
            }
            umber_pipeline cur = nodes[0].pipe;
            bool moved = false;
            for (uint32_t step = 0; step < n; step++) {
                if (head[cur] == tail[cur]) {
                    uint32_t best_cnt = 0;
                    uint32_t best_idx = n;
                    for (int p = 0; p < UMBER_PIPE_COUNT; p++) {
                        uint32_t cnt = (uint32_t)(tail[p] - head[p]);
                        if (cnt > best_cnt || (cnt == best_cnt && cnt > 0 && ready[p][head[p]] < best_idx)) {
                            best_cnt = cnt;
                            best_idx = ready[p][head[p]];
                            cur = (umber_pipeline)p;
                        }
                    }
                }
                uint32_t pick = ready[cur][head[cur]++];
                order[step] = (uint16_t)pick;
                moved |= pick != step;
                for (uint32_t b = pick + 1; b < n; b++) {
                    if (blockers[b] > 0 && ref_quads_overlap(nodes[pick].bbox, nodes[b].bbox)) {
                        if (--blockers[b] == 0) {
                            ready[nodes[b].pipe][tail[nodes[b].pipe]++] = (uint16_t)b;
                        }
                    }
                }
            }
            if (moved) {
                uint32_t out = 0;
                for (uint32_t step = 0; step < n; step++) {
                    const ref_node *nd = &nodes[order[step]];
                    memcpy(tmp + out, insts + nd->first, nd->count * sizeof *tmp);
                    out += nd->count;
                }
                memcpy(insts + pos, tmp, (chunk_end - pos) * sizeof *tmp);
            }
        }
        pos = chunk_end;
    }
    free(tmp);
}

static umber_command make_pipe_cmd(int pipe_sel, uint32_t elem, float x, float y, float w, float h) {
    switch (pipe_sel) {
    case 0: /* UMBER_PIPE_FLAT */
        return (umber_command){
            .kind = UMBER_FILL, .element = elem, .x = x, .y = y, .w = w, .h = h, .colour = RGBA(120, 80, 200, 180)};
    case 1: /* UMBER_PIPE_SOLID */
        return (umber_command){.kind = UMBER_ARC,
                               .element = elem,
                               .x = x,
                               .y = y,
                               .w = w,
                               .h = h,
                               .colour = RGBA(80, 220, 140, 255),
                               .p = {4.0f, 0.0f, 0.75f}};
    case 2: /* UMBER_PIPE_TEXTURED */
        return (umber_command){.kind = UMBER_IMAGE,
                               .element = elem,
                               .x = x,
                               .y = y,
                               .w = w,
                               .h = h,
                               .colour = RGBA(255, 255, 255, 255),
                               .ref = 1};
    case 3: /* UMBER_PIPE_LIT_BORDER */
        return (umber_command){.kind = UMBER_BORDER,
                               .element = elem,
                               .x = x,
                               .y = y,
                               .w = w,
                               .h = h,
                               .colour = RGBA(220, 230, 255, 180),
                               .colour2 = RGBA(80, 100, 140, 120),
                               .p = {2.0f, 45.0f, 0.6f, 0.4f}};
    default: /* UMBER_PIPE_MATERIAL_OPAQUE */
        return (umber_command){.kind = UMBER_MATERIAL, .element = elem, .x = x, .y = y, .w = w, .h = h, .ref = 0};
    }
}

static void assert_valid_topological_order(const umber_instance *orig, const umber_instance *got, uint32_t n) {
    uint32_t *pos_of = malloc((size_t)(n + 1) * sizeof *pos_of);
    assert(pos_of != NULL);
    for (uint32_t i = 0; i <= n; i++) {
        pos_of[i] = UINT32_MAX;
    }
    for (uint32_t i = 0; i < n; i++) {
        uint32_t id = got[i].meta[2];
        assert(id >= 1 && id <= n && pos_of[id] == UINT32_MAX);
        pos_of[id] = i;
    }
    for (uint32_t i = 0; i < n; i++) {
        uint32_t id_i = orig[i].meta[2];
        for (uint32_t j = i + 1; j < n; j++) {
            if (ref_quads_overlap(orig[i].quad, orig[j].quad)) {
                uint32_t id_j = orig[j].meta[2];
                assert(pos_of[id_i] < pos_of[id_j]);
            }
        }
    }
    free(pos_of);
}

static void verify_batch_case(rec_backend *b, umber *g, umber_target *t, const umber_frame *fr,
                              bool exact_oracle_parity) {
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    /* Capture unbatched submission order (with occlusion disabled so only batching runs). */
    umber_optimizer(g, UMBER_OPT_NO_OCCLUSION | UMBER_OPT_NO_BATCH);
    assert(umber_draw(g, t, fr, rec) == 1 && umber_finish(g, rec) == 1);
    uint32_t n = b->instance_count;
    umber_instance *unbatched = malloc((size_t)(n > 0 ? n : 1) * sizeof *unbatched);
    umber_instance *oracle = malloc((size_t)(n > 0 ? n : 1) * sizeof *oracle);
    assert(unbatched != NULL && oracle != NULL);
    if (n > 0) {
        memcpy(unbatched, b->instances, (size_t)n * sizeof *unbatched);
        memcpy(oracle, b->instances, (size_t)n * sizeof *oracle);
    }

    /* Run real bitset batch_chunk() (occlusion still off so batching sees identical inputs). */
    umber_optimizer(g, UMBER_OPT_NO_OCCLUSION);
    assert(umber_draw(g, t, fr, rec) == 1 && umber_finish(g, rec) == 1);
    assert(b->instance_count == n);

    ref_naive_batch_stretch(b->base.split_pipelines, oracle, n, true);
    if (exact_oracle_parity) {
        for (uint32_t i = 0; i < n; i++) {
            assert(b->instances[i].meta[2] == oracle[i].meta[2]);
            assert(b->instances[i].meta[0] == oracle[i].meta[0]);
            assert(memcmp(b->instances[i].quad, oracle[i].quad, sizeof oracle[i].quad) == 0);
        }
    }
    if (n <= 600) {
        assert_valid_topological_order(unbatched, b->instances, n);
    }
    umber_forget_record(g, rec);
    free(unbatched);
    free(oracle);
    free(rec);
}

static void test_bitset_batch_parity(void) {
    rec_backend *b = open_mock_backend();
    char why[256] = "";
    umber *g = umber_open(&b->base, NULL, 0, why, sizeof why);
    assert(g != NULL);
    umber_target *t = umber_offscreen_target(&b->base, 1280, 800, why, sizeof why);
    assert(t != NULL);
    uint8_t img_px[4 * 4 * 4];
    memset(img_px, 255, sizeof img_px);
    assert(umber_image(g, 1, 4, 4, img_px) == 1);

    umber_material mat = umber_default_material();
    umber_material_placement pl = umber_default_placement(0);

    /* 1. Boundary chunk sizes across every 64-bit word boundary and multi-chunk boundary. */
    static const uint32_t SIZES[] = {1, 2, 3, 63, 64, 65, 127, 128, 129, 191, 192, 193, 255, 256, 257, 320, 512, 600};
    umber_command *cmds = calloc(640, sizeof *cmds);
    assert(cmds != NULL);
    uint64_t rng = UINT64_C(0x123456789abcdef1);
    for (size_t si = 0; si < sizeof SIZES / sizeof *SIZES; si++) {
        uint32_t n = SIZES[si];
        for (uint32_t i = 0; i < n; i++) {
            float x = (float)(xorshift64(&rng) % 400);
            float y = (float)(xorshift64(&rng) % 400);
            float w = 16.0f + (float)(xorshift64(&rng) % 80);
            float h = 16.0f + (float)(xorshift64(&rng) % 80);
            cmds[i] = make_pipe_cmd((int)(i % 5), i + 1u, x, y, w, h);
        }
        umber_frame fr = {
            .commands = cmds,
            .count = n,
            .clear = RGBA(10, 12, 16, 255),
            .materials = &mat,
            .material_count = 1,
            .placements = &pl,
            .placement_count = 1,
        };
        verify_batch_case(b, g, t, &fr, true);
    }

    /* 2. All-disjoint mixed-pipeline chunk (!any_edge fast path across all 4 bitset words). */
    for (uint32_t i = 0; i < 256; i++) {
        float x = (float)((i % 16u) * 64u);
        float y = (float)((i / 16u) * 44u);
        cmds[i] = make_pipe_cmd((int)(i % 5), i + 1u, x, y, 40.0f, 30.0f);
    }
    umber_frame disjoint_fr = {
        .commands = cmds,
        .count = 256,
        .clear = RGBA(10, 12, 16, 255),
        .materials = &mat,
        .material_count = 1,
        .placements = &pl,
        .placement_count = 1,
    };
    verify_batch_case(b, g, t, &disjoint_fr, true);
    /* Disjoint 256 nodes across 4 split pipelines (FLAT, SOLID, TEXTURED, MATERIAL_OPAQUE) collapse to 4 draws. */
    assert(b->op_count == 4);

    /* 2b. Non-split backend path (UMBER_PIPE_FLAT, UMBER_PIPE_LIT_BORDER, UMBER_PIPE_MATERIAL_OPAQUE). */
    b->base.split_pipelines = false;
    verify_batch_case(b, g, t, &disjoint_fr, true);
    assert(b->op_count == 3);
    b->base.split_pipelines = true;

    /* 3. Touching edges (zero overlap) vs 1px overlap across every 64-bit word boundary. */
    for (uint32_t i = 0; i < 256; i++) {
        float x = (float)((i % 16u) * 20u);
        float y = (float)((i / 16u) * 20u);
        float w = (i == 63 || i == 64 || i == 127 || i == 128 || i == 191 || i == 192 || i == 255) ? 21.0f : 20.0f;
        float h = (i % 17 == 0) ? 21.0f : 20.0f;
        cmds[i] = make_pipe_cmd((int)(i % 4), i + 1u, x, y, w, h);
    }
    umber_frame touch_fr = {.commands = cmds, .count = 256, .clear = RGBA(10, 12, 16, 255)};
    verify_batch_case(b, g, t, &touch_fr, true);

    /* 4. Cross-word sparse overlap: word 0 overlaps ONLY node 255 in word 3; words 1..2 disjoint. */
    for (uint32_t i = 0; i < 256; i++) {
        float x, y;
        if (i == 0 || i == 63 || i == 255) {
            x = 20.0f;
            y = 20.0f;
        } else if (i < 64) {
            x = 100.0f + (float)i * 20.0f;
            y = 10.0f;
        } else if (i < 128) {
            x = 100.0f + (float)(i - 64) * 20.0f;
            y = 120.0f;
        } else if (i < 192) {
            x = 100.0f + (float)(i - 128) * 20.0f;
            y = 240.0f;
        } else {
            x = 100.0f + (float)(i - 192) * 20.0f;
            y = 360.0f;
        }
        cmds[i] = make_pipe_cmd((int)(i % 4), i + 1u, x, y, 16.0f, 16.0f);
    }
    umber_frame sparse_fr = {.commands = cmds, .count = 256, .clear = RGBA(10, 12, 16, 255)};
    verify_batch_case(b, g, t, &sparse_fr, true);

    /* 5. Dense random stress across 32 seeds and 5 overlap densities (5%, 20%, 50%, 85%, 100%). */
    static const float SPANS[5] = {900.0f, 450.0f, 220.0f, 90.0f, 1.0f};
    static const float SIZES_BOX[5] = {24.0f, 48.0f, 64.0f, 72.0f, 100.0f};
    for (uint32_t seed = 1; seed <= 32; seed++) {
        uint64_t sr = UINT64_C(0x9e3779b97f4a7c15) * seed + 7u;
        int d = (int)(seed % 5);
        uint32_t n = (seed % 3 == 0) ? 256u : (seed % 3 == 1) ? 193u : 310u;
        for (uint32_t i = 0; i < n; i++) {
            float x = 10.0f + (float)(xorshift64(&sr) % (uint64_t)SPANS[d]);
            float y = 10.0f + (float)(xorshift64(&sr) % (uint64_t)SPANS[d]);
            int ps = (int)(xorshift64(&sr) % 5u);
            cmds[i] = make_pipe_cmd(ps, i + 1u, x, y, SIZES_BOX[d], SIZES_BOX[d]);
        }
        umber_frame rfr = {
            .commands = cmds,
            .count = n,
            .clear = RGBA(10, 12, 16, 255),
            .materials = &mat,
            .material_count = 1,
            .placements = &pl,
            .placement_count = 1,
        };
        verify_batch_case(b, g, t, &rfr, true);
    }

    /* 6. Single-switch chunk 0 followed by high-switch chunk 1 (chunk_switches early-exit boundary). */
    for (uint32_t i = 0; i < 200; i++) {
        cmds[i] =
            make_pipe_cmd(0, i + 1u, 10.0f + (float)(i % 40) * 15.0f, 10.0f + (float)(i / 40) * 15.0f, 20.0f, 20.0f);
    }
    for (uint32_t i = 200; i < 256; i++) {
        cmds[i] = make_pipe_cmd(1, i + 1u, 10.0f + (float)(i % 40) * 15.0f, 100.0f, 20.0f, 20.0f);
    }
    for (uint32_t i = 256; i < 320; i++) {
        cmds[i] = make_pipe_cmd((int)(i % 3), i + 1u, 10.0f + (float)((i - 256) % 16) * 40.0f,
                                200.0f + (float)((i - 256) / 16) * 40.0f, 24.0f, 24.0f);
    }
    umber_frame mixed_chunk_fr = {.commands = cmds, .count = 320, .clear = RGBA(10, 12, 16, 255)};
    verify_batch_case(b, g, t, &mixed_chunk_fr, true);

    /* 7. Tie-breaking adversarial case: 4 pipelines with identical ready queue sizes. */
    for (uint32_t i = 0; i < 16; i++) {
        cmds[i] = make_pipe_cmd((int)(i % 4), i + 1u, (float)i * 30.0f, 20.0f, 20.0f, 20.0f);
    }
    umber_frame tie_fr = {.commands = cmds, .count = 16, .clear = RGBA(10, 12, 16, 255)};
    verify_batch_case(b, g, t, &tie_fr, true);

    free(cmds);
    umber_optimizer(g, 0);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&b->base);
    puts("test_bitset_batch_parity OK");
}

typedef struct expected_take {
    uint32_t before_instances;
    uint32_t lens_idx;
    uint32_t element;
} expected_take;

static void test_lens_event_cursor_parity(void) {
    rec_backend *b = open_mock_backend();
    char why[256] = "";
    umber *g = umber_open(&b->base, NULL, 0, why, sizeof why);
    assert(g != NULL);
    umber_target *t = umber_offscreen_target(&b->base, 1280, 800, why, sizeof why);
    assert(t != NULL);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);

    /* Build a complex multi-lens scene exercising all 64 UMBER_MAX_LENSES slots, out-of-order
     * backdrop indices, tied backdrop indices (stable tie-breaking), backdrop=0, mixed UMBER_LENS
     * and transmissive UMBER_MATERIAL, plus skipped fallback/unseen lenses. */
    umber_command cmds[300];
    umber_lens lenses[64];
    umber_material mat = umber_default_material();
    mat.transmission = 0.85f;
    mat.frost = 6.0f;
    umber_material_placement pls[16];
    memset(cmds, 0, sizeof cmds);
    memset(lenses, 0, sizeof lenses);
    uint32_t n = 0;
    uint32_t fill_before_cmd[301];

    /* 20 base fills at commands 0..19. */
    for (uint32_t i = 0; i < 20; i++) {
        fill_before_cmd[n] = i;
        cmds[n++] = (umber_command){.kind = UMBER_FILL,
                                    .element = 1000u + i,
                                    .x = 10.0f + (float)i * 40.0f,
                                    .y = 10.0f,
                                    .w = 30.0f,
                                    .h = 30.0f,
                                    .colour = RGBA(40 + i * 5, 60, 120, 200)};
    }

    uint32_t planned_bd[64];
    uint32_t planned_elem[64];
    uint32_t planned_count = 0;

    /* Deliberately out-of-order + tied backdrops across 48 UMBER_LENS + 16 UMBER_MATERIAL = 64 lenses. */
    static const uint32_t BD_PATTERN[16] = {18, 0, 12, 5, 12, 0, 19, 3, 5, 18, 1, 7, 7, 15, 0, 19};
    for (uint32_t li = 0; li < 48; li++) {
        uint32_t bd = BD_PATTERN[li % 16];
        /* Also insert an intervening fill every 4 lenses so backdrop > 19 occurs too. */
        if (li % 4 == 2) {
            fill_before_cmd[n] = fill_before_cmd[n - 1] + 1u;
            cmds[n++] = (umber_command){.kind = UMBER_FILL,
                                        .element = 2000u + li,
                                        .x = 10.0f + (float)li * 20.0f,
                                        .y = 80.0f,
                                        .w = 18.0f,
                                        .h = 18.0f,
                                        .colour = RGBA(90, 120, 160, 200)};
            if (li >= 16) {
                bd = n - 1u;
            }
        }
        lenses[li] = (umber_lens){
            .deviation = 4.0f,
            .reach = 4.0f,
            .band = 6.0f,
            .scatter = 1.0f,
            .opacity = 1.0f,
            .tint = {1.0f, 1.0f, 1.0f, 0.2f},
            .backdrop = bd,
            .fallbacks = 1,
        };
        fill_before_cmd[n] = fill_before_cmd[n - 1] + 1u;
        uint32_t el = 100u + li;
        cmds[n++] = (umber_command){.kind = UMBER_LENS,
                                    .element = el,
                                    .x = 10.0f + (float)(li % 16) * 48.0f,
                                    .y = 140.0f + (float)(li / 16) * 48.0f,
                                    .w = 32.0f,
                                    .h = 32.0f,
                                    .ref = li};
        /* Fallback command skipped by lens planning. */
        fill_before_cmd[n] = fill_before_cmd[n - 1];
        cmds[n++] = (umber_command){.kind = UMBER_FILL,
                                    .element = el,
                                    .x = 10.0f,
                                    .y = 10.0f,
                                    .w = 32.0f,
                                    .h = 32.0f,
                                    .colour = RGBA(10, 10, 10, 255)};
        planned_bd[planned_count] = bd;
        planned_elem[planned_count] = el;
        planned_count++;
    }

    /* Insert an opacity-0 skipped lens and an invalid backdrop>k lens to verify skip/fallback paths. */
    lenses[48] = (umber_lens){.deviation = 4.0f, .opacity = 0.0f, .backdrop = 2, .fallbacks = 0};
    fill_before_cmd[n] = fill_before_cmd[n - 1];
    cmds[n++] = (umber_command){.kind = UMBER_LENS, .element = 900, .x = 10, .y = 320, .w = 24, .h = 24, .ref = 48};

    for (uint32_t mi = 0; mi < 16; mi++) {
        uint32_t bd = BD_PATTERN[(mi + 3) % 16];
        pls[mi] = umber_default_placement(0);
        pls[mi].backdrop = bd;
        pls[mi].fallbacks = 0;
        fill_before_cmd[n] = fill_before_cmd[n - 1] + 1u;
        uint32_t el = 300u + mi;
        cmds[n++] = (umber_command){.kind = UMBER_MATERIAL,
                                    .element = el,
                                    .x = 10.0f + (float)mi * 48.0f,
                                    .y = 400.0f,
                                    .w = 32.0f,
                                    .h = 32.0f,
                                    .ref = mi};
        planned_bd[planned_count] = bd;
        planned_elem[planned_count] = el;
        planned_count++;
    }
    assert(planned_count == 64);
    fill_before_cmd[n] = fill_before_cmd[n - 1];

    /* Build naive reference take emission sequence matching original O(commands * lenses) scan. */
    expected_take exp[64];
    uint32_t exp_count = 0;
    uint64_t taken = 0;
    uint32_t inst_so_far = 0;
    uint32_t skip = 0;
    for (uint32_t k = 0; k <= n; k++) {
        for (uint32_t l = 0; l < planned_count; l++) {
            if (planned_bd[l] == k && !(taken & (1ull << l))) {
                exp[exp_count++] = (expected_take){
                    .before_instances = inst_so_far,
                    .lens_idx = l,
                    .element = planned_elem[l],
                };
                taken |= 1ull << l;
            }
        }
        if (k == n) {
            break;
        }
        if (k < skip) {
            continue;
        }
        if (cmds[k].kind == UMBER_LENS) {
            if (lenses[cmds[k].ref].opacity > 0.0f) {
                inst_so_far++;
                skip = k + 1u + lenses[cmds[k].ref].fallbacks;
            }
        } else {
            inst_so_far++;
        }
    }
    assert(exp_count == 64);

    umber_frame fr = {
        .commands = cmds,
        .count = n,
        .clear = RGBA(12, 16, 24, 255),
        .lenses = lenses,
        .lens_count = 49,
        .materials = &mat,
        .material_count = 1,
        .placements = pls,
        .placement_count = 16,
    };

    /* Disable coalescing + occlusion + batching so raw emitted UMBER_OP_TAKE order is directly observed. */
    umber_optimizer(g, UMBER_OPT_NO_COALESCE | UMBER_OPT_NO_OCCLUSION | UMBER_OPT_NO_BATCH);
    assert(umber_draw(g, t, &fr, rec) == 1 && umber_finish(g, rec) == 1);
    assert(rec->lenses == 64);

    uint32_t seen_takes = 0;
    uint32_t drawn_so_far = 0;
    for (uint32_t i = 0; i < b->op_count; i++) {
        if (b->ops[i].kind == UMBER_OP_DRAW) {
            drawn_so_far += b->ops[i].count;
        } else if (b->ops[i].kind == UMBER_OP_TAKE) {
            assert(seen_takes < exp_count);
            assert(drawn_so_far == exp[seen_takes].before_instances);
            assert(b->ops[i].take.lens == exp[seen_takes].lens_idx);
            assert(b->ops[i].take.element == exp[seen_takes].element);
            seen_takes++;
        }
    }
    assert(seen_takes == 64);

    /* Now enable coalescing and verify pass breaks are <= uncoalesced (actually strictly reduced here). */
    uint32_t uncoalesced_groups = 0;
    for (uint32_t i = 0; i < b->op_count; i++) {
        if (b->ops[i].kind == UMBER_OP_TAKE && (i == 0 || b->ops[i - 1].kind != UMBER_OP_TAKE)) {
            uncoalesced_groups++;
        }
    }
    umber_optimizer(g, UMBER_OPT_NO_OCCLUSION | UMBER_OPT_NO_BATCH);
    assert(umber_draw(g, t, &fr, rec) == 1 && umber_finish(g, rec) == 1);
    uint32_t coalesced_groups = 0;
    uint32_t coalesced_takes = 0;
    for (uint32_t i = 0; i < b->op_count; i++) {
        if (b->ops[i].kind == UMBER_OP_TAKE) {
            coalesced_takes++;
            if (i == 0 || b->ops[i - 1].kind != UMBER_OP_TAKE) {
                coalesced_groups++;
            }
        }
    }
    assert(coalesced_takes == 64);
    assert(coalesced_groups < uncoalesced_groups);

    umber_optimizer(g, 0);
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&b->base);
    puts("test_lens_event_cursor_parity OK");
}

static void test_span_attribution_and_diagnostics(const char *font_path) {
    rec_backend *b = open_mock_backend();
    char why[256] = "";
    umber_face face = {.path = font_path, .weight = 400, .family = 0};
    umber *g = umber_open(&b->base, &face, 1, why, sizeof why);
    assert(g != NULL);
    umber_target *t = umber_offscreen_target(&b->base, 1280, 800, why, sizeof why);
    assert(t != NULL);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    uint8_t img_px[4 * 4 * 4];
    memset(img_px, 255, sizeof img_px);
    assert(umber_image(g, 1, 4, 4, img_px) == 1);

    /* 1. Optimizer mask API and unknown-bit masking. */
    assert(umber_optimizer_disabled(NULL) == 0u);
    assert(umber_optimizer_disabled(g) == 0u);
    umber_optimizer(g, 0xFFFFu);
    uint32_t all_valid =
        UMBER_OPT_NO_BATCH | UMBER_OPT_NO_OCCLUSION | UMBER_OPT_NO_COALESCE | UMBER_OPT_NO_MATERIAL_COMPACT;
    assert(umber_optimizer_disabled(g) == all_valid);
    umber_optimizer(g, 0u);
    assert(umber_optimizer_disabled(g) == 0u);

    /* 2. Dense 512-node mixed-pipeline scene: UMBER_SPAN_BATCH captures batch_chunk() work. */
    umber_command cmds[520];
    memset(cmds, 0, sizeof cmds);
    uint64_t rng = UINT64_C(0xfeedfacecafebeef);
    for (uint32_t i = 0; i < 512; i++) {
        float x = 20.0f + (float)(xorshift64(&rng) % 600);
        float y = 20.0f + (float)(xorshift64(&rng) % 400);
        cmds[i] = make_pipe_cmd((int)(i % 4), 1u + (i % 64u), x, y, 48.0f, 36.0f);
    }
    umber_frame dense_fr = {.commands = cmds, .count = 512, .clear = RGBA(12, 16, 24, 255)};

    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_KINDS);
    umber_optimizer(g, 0u);
    assert(umber_draw(g, t, &dense_fr, rec) == 1 && umber_finish(g, rec) == 1);
    umber_diagnostics diag = {0};
    assert(umber_frame_diagnostics(g, rec, &diag) == 1);
    assert(diag.frame == rec->frame);
    assert(diag.instances_before_optimization == 512);
    assert(diag.batch_ns > 0);
    assert(diag.occlusion_ns > 0);
    assert(rec->cpu_ns[UMBER_SPAN_BATCH] > 0);
    assert(rec->cpu_ns[UMBER_SPAN_BATCH] >= diag.batch_ns);
    assert(diag.measure_ns == 0 && diag.placement_ns == 0);
    uint32_t batched_draws = rec->draws;

    /* NULL record resolves to the latest visible frame. */
    umber_diagnostics diag_last = {0};
    assert(umber_frame_diagnostics(g, NULL, &diag_last) == 1);
    assert(diag_last.frame == diag.frame && diag_last.batch_ns == diag.batch_ns);

    /* Disabling batching zeroes batch_ns and increases draw calls significantly. */
    umber_optimizer(g, UMBER_OPT_NO_BATCH);
    assert(umber_draw(g, t, &dense_fr, rec) == 1 && umber_finish(g, rec) == 1);
    umber_diagnostics diag_nb = {0};
    assert(umber_frame_diagnostics(g, rec, &diag_nb) == 1);
    assert(diag_nb.batch_ns == 0);
    assert(rec->draws > batched_draws);

    /* 3. Occlusion ablation: background gradient + opaque occluder cover. */
    umber_command occ_cmds[3] = {
        {.kind = UMBER_GRADIENT,
         .element = 1,
         .x = 0,
         .y = 0,
         .w = 200,
         .h = 200,
         .colour = RGBA(30, 50, 80, 255),
         .colour2 = RGBA(80, 50, 30, 255)},
        {.kind = UMBER_FILL, .element = 2, .x = 0, .y = 0, .w = 200, .h = 200, .colour = RGBA(100, 120, 140, 255)},
        {.kind = UMBER_FILL, .element = 3, .x = 40, .y = 40, .w = 50, .h = 50, .colour = RGBA(12, 16, 24, 255)},
    };
    umber_frame occ_fr = {.commands = occ_cmds, .count = 3, .clear = RGBA(12, 16, 24, 255)};
    umber_optimizer(g, 0u);
    assert(umber_draw(g, t, &occ_fr, rec) == 1 && umber_finish(g, rec) == 1);
    umber_diagnostics d_occ = {0};
    assert(umber_frame_diagnostics(g, rec, &d_occ) == 1);
    assert(d_occ.instances_before_optimization == 3 && d_occ.instances_after_optimization == 2);

    umber_optimizer(g, UMBER_OPT_NO_OCCLUSION);
    assert(umber_draw(g, t, &occ_fr, rec) == 1 && umber_finish(g, rec) == 1);
    umber_diagnostics d_no_occ = {0};
    assert(umber_frame_diagnostics(g, rec, &d_no_occ) == 1);
    assert(d_no_occ.occlusion_ns == 0);
    assert(d_no_occ.instances_before_optimization == 3 && d_no_occ.instances_after_optimization == 3);

    /* 4. Material compaction ablation: occluded opaque material row compacted unless disabled. */
    umber_material mats[2] = {umber_default_material(), umber_default_material()};
    mats[0].base_colour[0] = 0.2f;
    mats[1].base_colour[0] = 0.8f;
    umber_material_placement pls[2] = {umber_default_placement(0), umber_default_placement(1)};
    umber_command mat_cmds[3] = {
        {.kind = UMBER_MATERIAL, .element = 1, .x = 20, .y = 20, .w = 40, .h = 40, .ref = 0},
        {.kind = UMBER_FILL, .element = 2, .x = 10, .y = 10, .w = 80, .h = 80, .colour = RGBA(40, 40, 40, 255)},
        {.kind = UMBER_MATERIAL, .element = 3, .x = 120, .y = 20, .w = 40, .h = 40, .ref = 1},
    };
    umber_frame mat_fr = {
        .commands = mat_cmds,
        .count = 3,
        .clear = RGBA(12, 16, 24, 255),
        .materials = mats,
        .material_count = 2,
        .placements = pls,
        .placement_count = 2,
    };
    umber_optimizer(g, 0u);
    assert(umber_draw(g, t, &mat_fr, rec) == 1 && umber_finish(g, rec) == 1);
    assert(b->material_count == 1);

    umber_optimizer(g, UMBER_OPT_NO_MATERIAL_COMPACT);
    assert(umber_draw(g, t, &mat_fr, rec) == 1 && umber_finish(g, rec) == 1);
    umber_diagnostics d_nomat = {0};
    assert(umber_frame_diagnostics(g, rec, &d_nomat) == 1);
    assert(b->material_count == 2 && d_nomat.material_compact_ns == 0);

    /* 5. UMBER_RECORD_DIAGNOSTICS enables measure_ns and placement_ns; disabled path stays 0. */
    umber_optimizer(g, 0u);
    umber_recording(g, UMBER_RECORD_DIAGNOSTICS);
    const char *txt = "Diagnostics timing probe 0123456789";
    umber_extent ext = umber_measure(g, txt, (uint32_t)strlen(txt), 18.0f, 400, 0, 0.0f, NULL, 0);
    assert(ext.width > 0.0f);
    umber_command txt_cmd = {
        .kind = UMBER_TEXT,
        .element = 7,
        .x = 16,
        .y = 16,
        .w = 400,
        .h = 40,
        .colour = RGBA(255, 255, 255, 255),
        .p = {18.0f, 400.0f, 0.0f},
        .length = (uint32_t)strlen(txt),
        .text = txt,
    };
    umber_frame txt_fr = {.commands = &txt_cmd, .count = 1, .clear = RGBA(12, 16, 24, 255)};
    assert(umber_draw(g, t, &txt_fr, rec) == 1 && umber_finish(g, rec) == 1);
    umber_diagnostics d_txt = {0};
    assert(umber_frame_diagnostics(g, rec, &d_txt) == 1);
    assert(d_txt.measure_ns > 0 && d_txt.placement_ns > 0);

    /* Stale and foreign record queries return 0 and zero *out. */
    umber_record stale = *rec;
    stale.frame = rec->frame + 99u;
    assert(umber_frame_diagnostics(g, &stale, &d_txt) == 0 && d_txt.frame == 0 && d_txt.batch_ns == 0);
    umber_record foreign = *rec;
    foreign.core_id = rec->core_id + 1u;
    assert(umber_frame_diagnostics(g, &foreign, &d_txt) == 0 && d_txt.frame == 0);

    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&b->base);
    puts("test_span_attribution_and_diagnostics OK");
}

static void test_element_record_hash_scaling_and_passes(void) {
    rec_backend *b = open_mock_backend();
    char why[256] = "";
    umber *g = umber_open(&b->base, NULL, 0, why, sizeof why);
    umber_target *t = umber_offscreen_target(&b->base, 512, 512, why, sizeof why);
    umber_record *rec1 = calloc(1, sizeof *rec1);
    umber_record *rec2 = calloc(1, sizeof *rec2);
    assert(g != NULL && t != NULL && rec1 != NULL && rec2 != NULL);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_PASSES);

    /* 4,000 commands across 640 distinct element IDs (including 0 and hash-colliding IDs > 512 overflow). */
    enum { DISTINCT = 640, CMD_COUNT = 4000 };
    uint32_t ids[DISTINCT];
    ids[0] = 0u;
    for (uint32_t i = 1; i < DISTINCT; i++) {
        ids[i] = 1000u + i * 1024u + (i & 7u);
    }
    umber_command *cmds = calloc(CMD_COUNT, sizeof *cmds);
    assert(cmds != NULL);
    uint32_t exp_cmds[UMBER_MAX_ELEMENTS] = {0};
    for (uint32_t k = 0; k < CMD_COUNT; k++) {
        uint32_t slot = k < DISTINCT ? k : (k * 37u) % DISTINCT;
        uint32_t eid = ids[slot];
        cmds[k] = (umber_command){
            .kind = UMBER_FILL,
            .element = eid,
            .x = (float)((k % 128u) * 3u),
            .y = (float)(((k / 128u) % 64u) * 6u),
            .w = 2.0f,
            .h = 4.0f,
            .colour = RGBA(40 + (k & 127), 80, 160, 200),
        };
        if (slot < UMBER_MAX_ELEMENTS) {
            exp_cmds[slot]++;
        }
    }
    umber_frame fr1 = {.commands = cmds, .count = CMD_COUNT, .clear = RGBA(10, 10, 10, 255)};
    assert(umber_draw(g, t, &fr1, rec1) == 1);
    assert(rec1->element_count == UMBER_MAX_ELEMENTS);
    assert((rec1->flags & UMBER_RECORD_ELEMENTS_OVERFLOW) != 0);
    for (uint32_t i = 0; i < UMBER_MAX_ELEMENTS; i++) {
        assert(rec1->elements[i].element == ids[i]);
        assert(rec1->elements[i].commands == exp_cmds[i]);
        assert(rec1->elements[i].instances == exp_cmds[i]);
        assert(rec1->elements[i].pixels == (uint64_t)exp_cmds[i] * 24u);
    }
    const uint32_t *ov_ids = NULL;
    uint32_t ov_count = 0;
    assert(umber_overflow_elements(g, rec1, &ov_ids, &ov_count) == 1);
    assert(ov_count == DISTINCT - UMBER_MAX_ELEMENTS);
    for (uint32_t i = 0; i < ov_count; i++) {
        assert(ov_ids[i] == ids[UMBER_MAX_ELEMENTS + i]);
    }

    /* Draw frame 2 before finishing frame 1 so rec1 exercises credit_passes's pipelined local_hash path
     * and rec2 exercises credit_passes's core elem_hash reuse path (including pass-only element insertion). */
    umber_command fr2_cmds[3] = {
        {.kind = UMBER_FILL, .element = 42, .x = 0, .y = 0, .w = 10, .h = 10, .colour = RGBA(20, 30, 40, 255)},
        {.kind = UMBER_FILL, .element = 99, .x = 20, .y = 0, .w = 10, .h = 10, .colour = RGBA(50, 60, 70, 255)},
        {.kind = UMBER_FILL, .element = 42, .x = 40, .y = 0, .w = 10, .h = 10, .colour = RGBA(80, 90, 100, 255)},
    };
    umber_frame fr2 = {.commands = fr2_cmds, .count = 3, .clear = RGBA(0, 0, 0, 255)};
    assert(umber_draw(g, t, &fr2, rec2) == 1);
    assert(rec2->element_count == 2 && rec2->elements[0].element == 42 && rec2->elements[1].element == 99);

    b->inject_pass_count = UMBER_MAX_PASSES;
    uint64_t exp_gpu[UMBER_MAX_ELEMENTS] = {0};
    for (uint32_t p = 0; p < UMBER_MAX_PASSES; p++) {
        uint32_t slot = (p * 13u) % (UMBER_MAX_ELEMENTS - 1u) + 1u; /* non-zero element IDs */
        uint64_t ns = 1000ull + p * 17ull;
        b->inject_passes[p] = (umber_pass_time){.element = ids[slot], .gpu_ns = ns};
        exp_gpu[slot] += ns;
    }
    assert(umber_finish(g, rec1) == 1);
    for (uint32_t i = 0; i < UMBER_MAX_ELEMENTS; i++) {
        assert(rec1->elements[i].element == ids[i]);
        assert(rec1->elements[i].gpu_ns == exp_gpu[i]);
    }

    b->inject_pass_count = 3;
    b->inject_passes[0] = (umber_pass_time){.element = 99, .gpu_ns = 300};
    b->inject_passes[1] = (umber_pass_time){.element = 42, .gpu_ns = 700};
    b->inject_passes[2] = (umber_pass_time){.element = 777, .gpu_ns = 500};
    assert(umber_finish(g, rec2) == 1);
    assert(rec2->element_count == 3);
    assert(rec2->elements[0].element == 42 && rec2->elements[0].gpu_ns == 700);
    assert(rec2->elements[1].element == 99 && rec2->elements[1].gpu_ns == 300);
    assert(rec2->elements[2].element == 777 && rec2->elements[2].gpu_ns == 500);
    b->inject_pass_count = 0;

    free(cmds);
    umber_forget_record(g, rec1);
    umber_forget_record(g, rec2);
    free(rec1);
    free(rec2);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&b->base);
    puts("test_element_record_hash_scaling_and_passes OK");
}

static void test_poll_missing_hook_and_cross_lane_retirement(void) {
    char why[128] = "";
    umber_backend_ops no_poll_ops = MOCK_OPS;
    no_poll_ops.finished = NULL;

    rec_backend *b = open_mock_backend();
    b->base.ops = &no_poll_ops;
    umber *g = umber_open(&b->base, NULL, 0, why, sizeof why);
    assert(g != NULL);
    umber_target *t = umber_offscreen_target(&b->base, 64, 64, why, sizeof why);
    assert(t != NULL);
    umber_record *rec = calloc(1, sizeof *rec);
    assert(rec != NULL);
    const umber_command cmd = {.kind = UMBER_FILL, .element = 11u, .x = 0, .y = 0, .w = 16, .h = 16};
    const umber_frame fr = {.commands = &cmd, .count = 1};

    /* Async backend (finish != NULL) omitting finished hook must return UMBER_POLL_ERROR without retiring rec. */
    assert(umber_draw(g, t, &fr, rec) == 1);
    assert(umber_poll_record(g, rec) == UMBER_POLL_ERROR);
    assert(umber_error(g)[0] != '\0');
    /* Switching to real poll hook proves the failed poll did NOT retire the record. */
    b->base.ops = &MOCK_OPS;
    assert(umber_poll_record(g, rec) == UMBER_POLL_COMPLETE);
    assert(umber_poll_record(g, rec) == UMBER_POLL_EXPIRED);

    /* Purely synchronous backend (both finish == NULL and finished == NULL) completes on poll and retires. */
    umber_backend_ops sync_ops = MOCK_OPS;
    sync_ops.finish = NULL;
    sync_ops.finished = NULL;
    b->base.ops = &sync_ops;
    assert(umber_draw(g, t, &fr, rec) == 1);
    assert(umber_poll_record(g, rec) == UMBER_POLL_COMPLETE);
    assert(umber_poll_record(g, rec) == UMBER_POLL_EXPIRED);

    b->base.ops = &MOCK_OPS;
    umber_forget_record(g, rec);
    free(rec);
    umber_target_close(t);
    umber_close(g);
    umber_backend_close(&b->base);
    puts("test_poll_missing_hook_and_cross_lane_retirement OK");
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s FONT.ttf\n", argv[0]);
        return 2;
    }
    test_bitset_batch_parity();
    test_lens_event_cursor_parity();
    test_span_attribution_and_diagnostics(argv[1]);
    test_element_record_hash_scaling_and_passes();
    test_poll_missing_hook_and_cross_lane_retirement();
    puts("test_batch_spans OK");
    return 0;
}
