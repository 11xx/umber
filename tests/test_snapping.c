/* Unit and Vulkan GPU rasterisation conformance tests for umber coordinate snapping helpers. */
#include "umber.h"
#include "umber_vulkan.h"

#include <assert.h>
#include <dlfcn.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RGBA(r, g, b, a) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | (uint32_t)(a) << 24)

static const uint8_t *pixel_at(const uint8_t *buf, int w, int x, int y) {
    return buf + ((size_t)y * (size_t)w + (size_t)x) * 4u;
}

static bool is_pos_zero(float v) {
    return v == 0.0f && !signbit(v);
}

static bool rect_is_empty(umber_rect r) {
    return is_pos_zero(r.x) && is_pos_zero(r.y) && is_pos_zero(r.w) && is_pos_zero(r.h);
}

static umber_rect intersect_rects(umber_rect a, umber_rect b) {
    float x0 = fmaxf(a.x, b.x);
    float y0 = fmaxf(a.y, b.y);
    float x1 = fminf(a.x + a.w, b.x + b.w);
    float y1 = fminf(a.y + a.h, b.y + b.h);
    if (!(x1 > x0 && y1 > y0)) {
        return (umber_rect){0.0f, 0.0f, 0.0f, 0.0f};
    }
    return (umber_rect){x0, y0, x1 - x0, y1 - y0};
}

static void test_snap_text_scale(void) {
    /* Positive control: raw Wayland pixel/logical density flips 14 px strike at 1.25x across 800..802. */
    long px800 = lround(800.0 * 1.25 + 1e-6);
    long px801 = lround(801.0 * 1.25 + 1e-6);
    long px802 = lround(802.0 * 1.25 + 1e-6);
    assert(lroundf(14.0f * ((float)px800 / 800.0f)) == 18);
    assert(lroundf(14.0f * ((float)px801 / 801.0f)) == 17);
    assert(lroundf(14.0f * ((float)px802 / 802.0f)) == 18);

    /* Sweep logical extents 121..3999 at Wayland 1/120 lattice scales: exact recovery and zero strike flips. */
    const double scales[] = {1.0, 1.25, 1.5, 1.75, 2.0, 2.5, 160.0 / 120.0};
    const int font_sizes[] = {10, 14, 18, 22, 26, 30};
    for (size_t si = 0; si < sizeof scales / sizeof *scales; si++) {
        double exact = scales[si];
        float expected = (float)exact;
        long expected_strikes[sizeof font_sizes / sizeof *font_sizes];
        for (size_t fi = 0; fi < sizeof font_sizes / sizeof *font_sizes; fi++) {
            expected_strikes[fi] = lroundf((float)font_sizes[fi] * expected);
        }
        float prev = 0.0f;
        for (int w = 121; w <= 3999; w++) {
            long px = lround((double)w * exact + 1e-6);
            float raw = (float)px / (float)w;
            float snapped_init = umber_snap_text_scale(raw, (float)w, 0.0f);
            float snapped_hold = umber_snap_text_scale(raw, (float)w, prev);
            assert(snapped_init == expected);
            assert(snapped_hold == expected);
            for (size_t fi = 0; fi < sizeof font_sizes / sizeof *font_sizes; fi++) {
                assert(lroundf((float)font_sizes[fi] * snapped_init) == expected_strikes[fi]);
            }
            prev = snapped_hold;
        }
    }

    /* Sub-120 logical extents hold valid previous scale, or pass raw density on initial open. */
    assert(umber_snap_text_scale(150.0f / 120.0f, 120.0f, 1.5f) == 1.5f);
    assert(umber_snap_text_scale(100.0f / 79.0f, 79.0f, 1.25f) == 1.25f);
    assert(umber_snap_text_scale(1.75f, 1.0f, 1.25f) == 1.25f);
    assert(umber_snap_text_scale(1.75f, 0.0f, 1.25f) == 1.25f);
    assert(umber_snap_text_scale(1.75f, -10.0f, 1.25f) == 1.25f);
    assert(umber_snap_text_scale(1.75f, NAN, 1.25f) == 1.25f);
    assert(umber_snap_text_scale(1.75f, INFINITY, 1.25f) == 1.25f);
    assert(umber_snap_text_scale(1.25f, 120.0f, 0.0f) == 1.25f);
    assert(umber_snap_text_scale(1.13f, 80.0f, -1.0f) == 1.13f);
    assert(umber_snap_text_scale(1.13f, 80.0f, NAN) == 1.13f);

    /* Invalid raw density falls back to valid previous scale or 1.0f. */
    assert(umber_snap_text_scale(NAN, 800.0f, 1.5f) == 1.5f);
    assert(umber_snap_text_scale(INFINITY, 800.0f, 1.5f) == 1.5f);
    assert(umber_snap_text_scale(-INFINITY, 800.0f, 1.5f) == 1.5f);
    assert(umber_snap_text_scale(0.0f, 800.0f, 1.5f) == 1.5f);
    assert(umber_snap_text_scale(-0.0f, 800.0f, 1.5f) == 1.5f);
    assert(umber_snap_text_scale(-1.25f, 800.0f, 1.5f) == 1.5f);
    assert(umber_snap_text_scale(NAN, 800.0f, 0.0f) == 1.0f);
    assert(umber_snap_text_scale(0.0f, 800.0f, -2.0f) == 1.0f);
    assert(umber_snap_text_scale(-1.0f, 800.0f, NAN) == 1.0f);
    assert(umber_snap_text_scale(INFINITY, 800.0f, INFINITY) == 1.0f);

    /* Genuinely off-lattice custom scales are preserved rather than mis-snapped. */
    assert(umber_snap_text_scale(1.13f, 800.0f, 0.0f) == 1.13f);
    assert(umber_snap_text_scale(1.13f, 800.0f, 1.0f) == 1.13f);
    assert(umber_snap_text_scale(1.37f, 1000.0f, 0.0f) == 1.37f);
    assert(umber_snap_text_scale(0.87f, 1000.0f, 1.25f) == 0.87f);
    assert(umber_snap_text_scale(0.001f, 800.0f, 0.0f) == 0.001f);
    assert(umber_snap_text_scale(FLT_MAX, 800.0f, 1.0f) == FLT_MAX);
}

static void test_snap_edge_exact_and_edge_cases(void) {
    /* Exact half-integers and zero normalization at scale 1.0. */
    assert(umber_snap_edge(85.5f, 1.0f) == 85.0f);
    assert(is_pos_zero(umber_snap_edge(0.5f, 1.0f)));
    assert(umber_snap_edge(-0.5f, 1.0f) == -1.0f);
    assert(umber_snap_edge(-10.5f, 1.0f) == -11.0f);
    assert(is_pos_zero(umber_snap_edge(0.0f, 1.0f)));
    assert(is_pos_zero(umber_snap_edge(-0.0f, 1.0f)));
    assert(is_pos_zero(umber_snap_edge(0.25f, 1.0f)));
    assert(is_pos_zero(umber_snap_edge(-0.25f, 1.0f)));
    assert(is_pos_zero(umber_snap_edge(0.4999f, 1.0f)));
    assert(umber_snap_edge(0.5001f, 1.0f) == 1.0f);
    assert(umber_snap_edge(-0.5001f, 1.0f) == -1.0f);

    /* Exact half-integers produced under fractional scales. */
    assert(umber_snap_edge(68.4f, 1.25f) == 85.0f); /* 68.4 * 1.25 == 85.5 */
    assert(umber_snap_edge(57.0f, 1.5f) == 85.0f); /* 57 * 1.5 == 85.5 */
    assert(umber_snap_edge(2.0f, 1.75f) == 3.0f); /* 2 * 1.75 == 3.5 */
    assert(umber_snap_edge(-2.0f, 1.75f) == -4.0f); /* -2 * 1.75 == -3.5 */
    assert(umber_snap_edge(42.75f, 2.0f) == 85.0f); /* 42.75 * 2 == 85.5 */

    /* Pixel-centre half-open invariant across standard and asymmetric scales. */
    const float scales[] = {1.0f, 1.25f, 1.5f, 1.75f, 2.0f, 1199.0f / 800.0f, 653.0f / 435.0f};
    for (size_t si = 0; si < sizeof scales / sizeof *scales; si++) {
        float scale = scales[si];
        for (int k = -40; k <= 40; k++) {
            float logical = (float)k * 0.37f;
            float snapped = umber_snap_edge(logical, scale);
            assert(isfinite(snapped));
            assert(snapped == floorf(snapped));
            assert(!signbit(snapped) || snapped != 0.0f);
            float dev = logical * scale;
            int base = (int)snapped;
            for (int i = base - 3; i <= base + 3; i++) {
                bool in_continuous = ((float)i + 0.5f) >= dev;
                bool in_snapped = i >= base;
                if (fabsf(((float)i + 0.5f) - dev) > 1e-5f) {
                    assert(in_continuous == in_snapped);
                }
            }
        }
    }

    /* Degenerate, non-finite, non-positive scale, and overflow inputs. */
    assert(is_pos_zero(umber_snap_edge(NAN, 1.0f)));
    assert(is_pos_zero(umber_snap_edge(INFINITY, 1.0f)));
    assert(is_pos_zero(umber_snap_edge(-INFINITY, 1.0f)));
    assert(is_pos_zero(umber_snap_edge(10.0f, NAN)));
    assert(is_pos_zero(umber_snap_edge(10.0f, INFINITY)));
    assert(is_pos_zero(umber_snap_edge(10.0f, -INFINITY)));
    assert(is_pos_zero(umber_snap_edge(10.0f, 0.0f)));
    assert(is_pos_zero(umber_snap_edge(10.0f, -0.0f)));
    assert(is_pos_zero(umber_snap_edge(10.0f, -1.5f)));
    assert(is_pos_zero(umber_snap_edge(FLT_MAX, 2.0f)));
    assert(is_pos_zero(umber_snap_edge(-FLT_MAX, 2.0f)));
    assert(is_pos_zero(umber_snap_edge(1e25f, 1e20f)));
}

static void test_snap_rect_and_tiling(void) {
    const float pairs[][2] = {
        {1.0f, 1.0f}, {1.25f, 1.25f}, {1.5f, 1.5f}, {1.75f, 1.75f}, {2.0f, 2.0f}, {1199.0f / 800.0f, 653.0f / 435.0f},
    };

    /* 100 fractional adjacent sibling boundaries horizontally and vertically: zero gaps, zero overlaps. */
    for (size_t pi = 0; pi < sizeof pairs / sizeof *pairs; pi++) {
        float sx = pairs[pi][0];
        float sy = pairs[pi][1];
        float edges[101];
        edges[0] = -37.35f;
        for (int k = 0; k < 100; k++) {
            edges[k + 1] = edges[k] + 3.13f + (float)(k % 7) * 0.17f;
        }

        float expected_x0 = umber_snap_edge(edges[0], sx);
        float expected_x1 = umber_snap_edge(edges[100], sx);
        float sum_w = 0.0f;
        umber_rect prev_h = {0};
        for (int k = 0; k < 100; k++) {
            umber_rect r = umber_snap_rect(edges[k], 12.3f, edges[k + 1] - edges[k], 19.7f, sx, sy);
            assert(r.w > 0.0f && r.h > 0.0f);
            assert(!signbit(r.x) || r.x != 0.0f);
            assert(!signbit(r.y) || r.y != 0.0f);
            if (k > 0) {
                assert(prev_h.x + prev_h.w == r.x);
                assert(prev_h.y == r.y && prev_h.h == r.h);
            } else {
                assert(r.x == expected_x0);
            }
            sum_w += r.w;
            prev_h = r;
        }
        assert(prev_h.x + prev_h.w == expected_x1);
        assert(sum_w == expected_x1 - expected_x0);

        float expected_y0 = umber_snap_edge(edges[0], sy);
        float expected_y1 = umber_snap_edge(edges[100], sy);
        float sum_h = 0.0f;
        umber_rect prev_v = {0};
        for (int k = 0; k < 100; k++) {
            umber_rect r = umber_snap_rect(8.4f, edges[k], 24.6f, edges[k + 1] - edges[k], sx, sy);
            assert(r.w > 0.0f && r.h > 0.0f);
            if (k > 0) {
                assert(prev_v.y + prev_v.h == r.y);
                assert(prev_v.x == r.x && prev_v.w == r.w);
            } else {
                assert(r.y == expected_y0);
            }
            sum_h += r.h;
            prev_v = r;
        }
        assert(prev_v.y + prev_v.h == expected_y1);
        assert(sum_h == expected_y1 - expected_y0);
    }

    /* Negative half-integer box at scale 1.0. */
    umber_rect neg = umber_snap_rect(-10.5f, -0.5f, 20.0f, 10.0f, 1.0f, 1.0f);
    assert(neg.x == -11.0f && neg.y == -1.0f && neg.w == 20.0f && neg.h == 10.0f);

    /* Exact half-integer seam split at 85.5: [10.5, 85.5) and [85.5, 120.5). */
    umber_rect left = umber_snap_rect(10.5f, 0.5f, 75.0f, 10.0f, 1.0f, 1.0f);
    umber_rect right = umber_snap_rect(85.5f, 0.5f, 35.0f, 10.0f, 1.0f, 1.0f);
    assert(left.x == 10.0f && left.w == 75.0f);
    assert(right.x == 85.0f && right.w == 35.0f);
    assert(left.x + left.w == right.x);
    assert(is_pos_zero(left.y) && is_pos_zero(right.y));

    /* Degenerate, collapsed, non-finite, non-positive, and overflowing rects. */
    assert(rect_is_empty(umber_snap_rect(0.0f, 0.0f, 0.0f, 10.0f, 1.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(0.0f, 0.0f, 10.0f, 0.0f, 1.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(0.0f, 0.0f, -5.0f, 10.0f, 1.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(0.0f, 0.0f, 10.0f, -5.0f, 1.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(0.1f, 0.1f, 0.1f, 10.0f, 1.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(0.1f, 0.1f, 10.0f, 0.1f, 1.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(NAN, 0.0f, 10.0f, 10.0f, 1.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(0.0f, INFINITY, 10.0f, 10.0f, 1.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(0.0f, 0.0f, NAN, 10.0f, 1.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(0.0f, 0.0f, 10.0f, INFINITY, 1.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(0.0f, 0.0f, 10.0f, 10.0f, 0.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(0.0f, 0.0f, 10.0f, 10.0f, 1.0f, -1.0f)));
    assert(rect_is_empty(umber_snap_rect(0.0f, 0.0f, 10.0f, 10.0f, NAN, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(3e38f, 0.0f, 3e38f, 10.0f, 1.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(-2e38f, 0.0f, 2e38f + 10.0f, 10.0f, 2.0f, 1.0f)));
    assert(rect_is_empty(umber_snap_rect(-1e38f, 0.0f, 2e38f, 10.0f, 2.0f, 1.0f)));
}

static void test_snap_clip_bounds(void) {
    /* Safe no-op on NULL output. */
    umber_snap_clip(1.0f, 2.0f, 3.0f, 4.0f, 1.5f, 1.5f, NULL);

    int32_t clip[4] = {-99, -99, -99, -99};
    umber_snap_clip(10.3f, 20.6f, 30.2f, 40.4f, 1.5f, 1.5f, clip);
    umber_rect r = umber_snap_rect(10.3f, 20.6f, 30.2f, 40.4f, 1.5f, 1.5f);
    assert(clip[0] == (int32_t)r.x && clip[1] == (int32_t)r.y);
    assert(clip[2] == (int32_t)r.w && clip[3] == (int32_t)r.h);

    /* Negative origin and empty/invalid reset. */
    umber_snap_clip(-10.5f, -0.5f, 20.0f, 10.0f, 1.0f, 1.0f, clip);
    assert(clip[0] == -11 && clip[1] == -1 && clip[2] == 20 && clip[3] == 10);

    clip[0] = clip[1] = clip[2] = clip[3] = 77;
    umber_snap_clip(NAN, 0.0f, 10.0f, 10.0f, 1.0f, 1.0f, clip);
    assert(clip[0] == 0 && clip[1] == 0 && clip[2] == 0 && clip[3] == 0);

    clip[0] = clip[1] = clip[2] = clip[3] = 77;
    umber_snap_clip(0.0f, 0.0f, -1.0f, 10.0f, 1.0f, 1.0f, clip);
    assert(clip[0] == 0 && clip[1] == 0 && clip[2] == 0 && clip[3] == 0);

    /* Saturation past INT32_MIN..INT32_MAX without float-to-int UB or signed overflow. */
    umber_snap_clip(-1e12f, -1e12f, 2e12f, 2e12f, 1.0f, 1.0f, clip);
    assert(clip[0] == INT32_MIN && clip[1] == INT32_MIN && clip[2] == INT32_MAX && clip[3] == INT32_MAX);

    umber_snap_clip(100.0f, 200.0f, 1e12f, 1e12f, 1.0f, 1.0f, clip);
    assert(clip[0] == 100 && clip[1] == 200);
    assert(clip[2] == INT32_MAX - 100 && clip[3] == INT32_MAX - 200);

    umber_snap_clip(3e9f, -3e9f, 1024.0f, 1024.0f, 1.0f, 1.0f, clip);
    assert(clip[0] == INT32_MAX && clip[1] == INT32_MIN && clip[2] == 0 && clip[3] == 0);

    umber_snap_clip(2147483520.0f, 0.0f, 256.0f, 10.0f, 1.0f, 1.0f, clip);
    assert(clip[0] == 2147483520 && clip[1] == 0 && clip[2] == INT32_MAX - 2147483520 && clip[3] == 10);
}

static void test_logical_to_pixel(void) {
    float px = -1.0f;
    float py = -1.0f;
    float sx = 1199.0f / 800.0f;
    float sy = 653.0f / 435.0f;
    umber_logical_to_pixel(100.0f, 50.0f, sx, sy, &px, &py);
    assert(px == 100.0f * sx && py == 50.0f * sy);

    /* Independent NULL outputs. */
    px = -5.0f;
    py = -5.0f;
    umber_logical_to_pixel(20.0f, 30.0f, 1.5f, 2.0f, &px, NULL);
    assert(px == 30.0f && py == -5.0f);
    umber_logical_to_pixel(20.0f, 30.0f, 1.5f, 2.0f, NULL, &py);
    assert(px == 30.0f && py == 60.0f);
    umber_logical_to_pixel(20.0f, 30.0f, 1.5f, 2.0f, NULL, NULL);

    /* -0.0f normalization and invalid/overflow per-axis handling. */
    umber_logical_to_pixel(-0.0f, 0.0f, 1.25f, 1.75f, &px, &py);
    assert(is_pos_zero(px) && is_pos_zero(py));

    umber_logical_to_pixel(10.0f, 20.0f, -1.0f, 1.5f, &px, &py);
    assert(is_pos_zero(px) && py == 30.0f);

    umber_logical_to_pixel(10.0f, 20.0f, 1.5f, 0.0f, &px, &py);
    assert(px == 15.0f && is_pos_zero(py));

    umber_logical_to_pixel(NAN, INFINITY, 1.5f, 1.5f, &px, &py);
    assert(is_pos_zero(px) && is_pos_zero(py));

    umber_logical_to_pixel(FLT_MAX, -FLT_MAX, 2.0f, 2.0f, &px, &py);
    assert(is_pos_zero(px) && is_pos_zero(py));
}

static void test_rect_contains_pixel(void) {
    umber_rect r = {10.0f, 20.0f, 30.0f, 40.0f};
    assert(umber_rect_contains_pixel(r, 10.0f, 20.0f) == 1);
    assert(umber_rect_contains_pixel(r, 10.5f, 20.5f) == 1);
    assert(umber_rect_contains_pixel(r, 39.5f, 59.5f) == 1);
    assert(umber_rect_contains_pixel(r, nextafterf(40.0f, 0.0f), nextafterf(60.0f, 0.0f)) == 1);
    assert(umber_rect_contains_pixel(r, 40.0f, 20.0f) == 0);
    assert(umber_rect_contains_pixel(r, 10.0f, 60.0f) == 0);
    assert(umber_rect_contains_pixel(r, 40.0f, 60.0f) == 0);
    assert(umber_rect_contains_pixel(r, nextafterf(10.0f, 0.0f), 20.0f) == 0);
    assert(umber_rect_contains_pixel(r, 10.0f, nextafterf(20.0f, 0.0f)) == 0);

    umber_rect neg = {-11.0f, -5.0f, 20.0f, 10.0f};
    assert(umber_rect_contains_pixel(neg, -11.0f, -5.0f) == 1);
    assert(umber_rect_contains_pixel(neg, 8.999f, 4.999f) == 1);
    assert(umber_rect_contains_pixel(neg, 9.0f, 0.0f) == 0);
    assert(umber_rect_contains_pixel(neg, 0.0f, 5.0f) == 0);

    assert(umber_rect_contains_pixel((umber_rect){0.0f, 0.0f, 0.0f, 10.0f}, 0.0f, 5.0f) == 0);
    assert(umber_rect_contains_pixel((umber_rect){0.0f, 0.0f, 10.0f, -1.0f}, 5.0f, 0.0f) == 0);
    assert(umber_rect_contains_pixel((umber_rect){NAN, 0.0f, 10.0f, 10.0f}, 5.0f, 5.0f) == 0);
    assert(umber_rect_contains_pixel(r, NAN, 25.0f) == 0);
    assert(umber_rect_contains_pixel(r, 15.0f, INFINITY) == 0);

    umber_rect huge = {2e38f, 0.0f, 2e38f, 10.0f};
    assert(umber_rect_contains_pixel(huge, 3e38f, 5.0f) == 1);
    assert(umber_rect_contains_pixel(huge, 1e38f, 5.0f) == 0);
}

static void check_fill_band(const uint8_t *buf, int tw, int th, umber_rect box, uint8_t r, uint8_t g, uint8_t b,
                            uint8_t a) {
    int x0 = (int)box.x;
    int y0 = (int)box.y;
    int x1 = (int)(box.x + box.w);
    int y1 = (int)(box.y + box.h);
    assert(x0 >= 3 && y0 >= 3 && x1 + 3 <= tw && y1 + 3 <= th);

    for (int iy = y0 - 3; iy < y1 + 3; iy++) {
        for (int ix = x0 - 3; ix < x1 + 3; ix++) {
            bool near_x = (ix < x0 + 3) || (ix >= x1 - 3);
            bool near_y = (iy < y0 + 3) || (iy >= y1 - 3);
            if (!near_x && !near_y) {
                continue;
            }
            int inside = umber_rect_contains_pixel(box, (float)ix + 0.5f, (float)iy + 0.5f);
            int inside_lo = umber_rect_contains_pixel(box, (float)ix, (float)iy);
            assert(inside == inside_lo);
            if (ix == x0 && iy >= y0 && iy < y1) {
                assert(umber_rect_contains_pixel(box, (float)ix, (float)iy + 0.5f) == 1);
                assert(umber_rect_contains_pixel(box, (float)(ix - 1), (float)iy + 0.5f) == 0);
            }
            if (ix == x1 - 1 && iy >= y0 && iy < y1) {
                assert(umber_rect_contains_pixel(box, (float)ix, (float)iy + 0.5f) == 1);
                assert(umber_rect_contains_pixel(box, (float)(ix + 1), (float)iy + 0.5f) == 0);
            }
            if (iy == y0 && ix >= x0 && ix < x1) {
                assert(umber_rect_contains_pixel(box, (float)ix + 0.5f, (float)iy) == 1);
                assert(umber_rect_contains_pixel(box, (float)ix + 0.5f, (float)(iy - 1)) == 0);
            }
            if (iy == y1 - 1 && ix >= x0 && ix < x1) {
                assert(umber_rect_contains_pixel(box, (float)ix + 0.5f, (float)iy) == 1);
                assert(umber_rect_contains_pixel(box, (float)ix + 0.5f, (float)(iy + 1)) == 0);
            }
            const uint8_t *p = pixel_at(buf, tw, ix, iy);
            if (inside) {
                assert(p[0] == r && p[1] == g && p[2] == b && p[3] == a);
            } else {
                assert(p[0] == 0 && p[1] == 0 && p[2] == 0 && p[3] == 0);
            }
        }
    }
}

static void check_border_band(const uint8_t *buf, int tw, int th, umber_rect box, int bw) {
    int x0 = (int)box.x;
    int y0 = (int)box.y;
    int x1 = (int)(box.x + box.w);
    int y1 = (int)(box.y + box.h);
    assert(x0 >= 3 && y0 >= 3 && x1 + 3 <= tw && y1 + 3 <= th);

    for (int iy = y0 - 3; iy < y1 + 3; iy++) {
        for (int ix = x0 - 3; ix < x1 + 3; ix++) {
            int inside = umber_rect_contains_pixel(box, (float)ix + 0.5f, (float)iy + 0.5f);
            const uint8_t *p = pixel_at(buf, tw, ix, iy);
            if (!inside) {
                assert(p[3] == 0);
            } else {
                int dist_l = ix - x0;
                int dist_r = (x1 - 1) - ix;
                int dist_t = iy - y0;
                int dist_b = (y1 - 1) - iy;
                int edge_dist = dist_l;
                if (dist_r < edge_dist) {
                    edge_dist = dist_r;
                }
                if (dist_t < edge_dist) {
                    edge_dist = dist_t;
                }
                if (dist_b < edge_dist) {
                    edge_dist = dist_b;
                }
                if (edge_dist < bw) {
                    assert(p[3] == 255);
                } else {
                    assert(p[3] == 0);
                }
            }
        }
    }
}

static void draw_and_read(umber *g, umber_target *t, const umber_frame *frame, uint8_t *rgba, size_t cap) {
    umber_record rec = {0};
    umber_target_capture(t);
    assert(umber_draw(g, t, frame, &rec) == 1);
    assert(umber_target_read(t, rgba, cap) == 1);
    assert(umber_finish(g, &rec) == 1);
}

static void verify_scale_on_gpu(umber *g, umber_target *t, int tw, int th, float sx, float sy) {
    size_t cap = (size_t)tw * (size_t)th * 4u;
    uint8_t *buf = malloc(cap);
    assert(buf != NULL);

    /* Pass 1: Standard SDF pipeline (small command count below compact promotion threshold). */
    umber_rect fill_a = umber_snap_rect(10.3f, 11.7f, 23.4f, 18.6f, sx, sy);
    umber_rect fill_raw = umber_snap_rect(55.2f, 12.1f, 32.7f, 26.5f, sx, sy);
    int32_t clip[4];
    umber_snap_clip(61.4f, 16.6f, 19.3f, 15.8f, sx, sy, clip);
    umber_rect clip_rect = umber_snap_rect(61.4f, 16.6f, 19.3f, 15.8f, sx, sy);
    umber_rect fill_clipped = intersect_rects(fill_raw, clip_rect);
    assert(fill_clipped.w >= 4.0f && fill_clipped.h >= 4.0f);

    umber_rect border_box = umber_snap_rect(105.7f, 10.4f, 26.8f, 22.3f, sx, sy);
    umber_command std_cmds[3] = {
        {.kind = UMBER_FILL,
         .element = 1,
         .x = fill_a.x,
         .y = fill_a.y,
         .w = fill_a.w,
         .h = fill_a.h,
         .colour = RGBA(220, 40, 60, 255)},
        {.kind = UMBER_FILL,
         .clip = 1,
         .element = 2,
         .x = fill_raw.x,
         .y = fill_raw.y,
         .w = fill_raw.w,
         .h = fill_raw.h,
         .colour = RGBA(40, 200, 90, 255)},
        {.kind = UMBER_BORDER,
         .element = 3,
         .x = border_box.x,
         .y = border_box.y,
         .w = border_box.w,
         .h = border_box.h,
         .colour = RGBA(240, 220, 50, 255),
         .p = {2.0f}},
    };
    umber_frame std_frame = {.commands = std_cmds, .count = 3, .clips = clip, .clip_count = 1, .clear = 0};
    draw_and_read(g, t, &std_frame, buf, cap);
    check_fill_band(buf, tw, th, fill_a, 220, 40, 60, 255);
    check_fill_band(buf, tw, th, fill_clipped, 40, 200, 90, 255);
    check_border_band(buf, tw, th, border_box, 2);

    /* Pass 2: Adjacent siblings (opaque + translucent) and >= 8 fills to exercise compact rect pipeline too. */
    float seam_x = 120.5f / sx;
    float sib_lx = seam_x - 19.5f;
    float sib_lw = seam_x - sib_lx;
    float sib_rx = sib_lx + sib_lw;
    if (sx == 1.0f) {
        assert(sib_rx == 120.5f);
    }
    umber_rect sib_l = umber_snap_rect(sib_lx, 35.3f, sib_lw, 16.4f, sx, sy);
    umber_rect sib_r = umber_snap_rect(sib_rx, 35.3f, 21.7f, 16.4f, sx, sy);
    assert(sib_l.x + sib_l.w == sib_r.x);
    assert(sib_l.y == sib_r.y && sib_l.h == sib_r.h);

    umber_rect sib_t = umber_snap_rect(10.2f, 65.4f, 22.6f, 14.3f, sx, sy);
    umber_rect sib_b = umber_snap_rect(10.2f, 65.4f + 14.3f, 22.6f, 15.9f, sx, sy);
    assert(sib_t.y + sib_t.h == sib_b.y);
    assert(sib_t.x == sib_b.x && sib_t.w == sib_b.w);

    float seam_x2 = 165.5f / sx;
    float semi_lx = seam_x2 - 17.5f;
    float semi_lw = seam_x2 - semi_lx;
    float semi_rx = semi_lx + semi_lw;
    umber_rect semi_l = umber_snap_rect(semi_lx, 68.6f, semi_lw, 16.3f, sx, sy);
    umber_rect semi_r = umber_snap_rect(semi_rx, 68.6f, 18.9f, 16.3f, sx, sy);
    assert(semi_l.x + semi_l.w == semi_r.x);

    umber_rect extra[4];
    umber_command batch_cmds[10];
    memset(batch_cmds, 0, sizeof batch_cmds);
    batch_cmds[0] = (umber_command){.kind = UMBER_FILL,
                                    .element = 10,
                                    .x = sib_l.x,
                                    .y = sib_l.y,
                                    .w = sib_l.w,
                                    .h = sib_l.h,
                                    .colour = RGBA(240, 30, 30, 255)};
    batch_cmds[1] = (umber_command){.kind = UMBER_FILL,
                                    .element = 11,
                                    .x = sib_r.x,
                                    .y = sib_r.y,
                                    .w = sib_r.w,
                                    .h = sib_r.h,
                                    .colour = RGBA(30, 60, 240, 255)};
    batch_cmds[2] = (umber_command){.kind = UMBER_FILL,
                                    .element = 12,
                                    .x = sib_t.x,
                                    .y = sib_t.y,
                                    .w = sib_t.w,
                                    .h = sib_t.h,
                                    .colour = RGBA(30, 210, 80, 255)};
    batch_cmds[3] = (umber_command){.kind = UMBER_FILL,
                                    .element = 13,
                                    .x = sib_b.x,
                                    .y = sib_b.y,
                                    .w = sib_b.w,
                                    .h = sib_b.h,
                                    .colour = RGBA(230, 180, 20, 255)};
    for (int i = 0; i < 4; i++) {
        extra[i] = umber_snap_rect(8.3f + (float)i * 32.7f, 8.6f, 16.4f, 13.3f, sx, sy);
        batch_cmds[4 + i] = (umber_command){.kind = UMBER_FILL,
                                            .element = (uint32_t)(14 + i),
                                            .x = extra[i].x,
                                            .y = extra[i].y,
                                            .w = extra[i].w,
                                            .h = extra[i].h,
                                            .colour = RGBA(180, 70, 210, 255)};
    }
    batch_cmds[8] = (umber_command){.kind = UMBER_FILL,
                                    .element = 18,
                                    .x = semi_l.x,
                                    .y = semi_l.y,
                                    .w = semi_l.w,
                                    .h = semi_l.h,
                                    .colour = RGBA(200, 0, 0, 128)};
    batch_cmds[9] = (umber_command){.kind = UMBER_FILL,
                                    .element = 19,
                                    .x = semi_r.x,
                                    .y = semi_r.y,
                                    .w = semi_r.w,
                                    .h = semi_r.h,
                                    .colour = RGBA(0, 0, 200, 128)};

    umber_frame batch_frame = {.commands = batch_cmds, .count = 10, .clear = 0};
    draw_and_read(g, t, &batch_frame, buf, cap);

    for (int i = 0; i < 4; i++) {
        check_fill_band(buf, tw, th, extra[i], 180, 70, 210, 255);
    }

    /* Check opaque horizontal siblings: 0 px seam and 0 px overlap. */
    for (int iy = (int)sib_l.y - 3; iy < (int)(sib_l.y + sib_l.h) + 3; iy++) {
        for (int ix = (int)sib_l.x - 3; ix < (int)(sib_r.x + sib_r.w) + 3; ix++) {
            int in_l = umber_rect_contains_pixel(sib_l, (float)ix + 0.5f, (float)iy + 0.5f);
            int in_r = umber_rect_contains_pixel(sib_r, (float)ix + 0.5f, (float)iy + 0.5f);
            assert(!(in_l && in_r));
            const uint8_t *p = pixel_at(buf, tw, ix, iy);
            if (in_l) {
                assert(p[0] == 240 && p[1] == 30 && p[2] == 30 && p[3] == 255);
            } else if (in_r) {
                assert(p[0] == 30 && p[1] == 60 && p[2] == 240 && p[3] == 255);
            } else {
                assert(p[3] == 0);
            }
        }
    }

    /* Check opaque vertical siblings: 0 px seam and 0 px overlap. */
    for (int iy = (int)sib_t.y - 3; iy < (int)(sib_b.y + sib_b.h) + 3; iy++) {
        for (int ix = (int)sib_t.x - 3; ix < (int)(sib_t.x + sib_t.w) + 3; ix++) {
            int in_t = umber_rect_contains_pixel(sib_t, (float)ix + 0.5f, (float)iy + 0.5f);
            int in_b = umber_rect_contains_pixel(sib_b, (float)ix + 0.5f, (float)iy + 0.5f);
            assert(!(in_t && in_b));
            const uint8_t *p = pixel_at(buf, tw, ix, iy);
            if (in_t) {
                assert(p[0] == 30 && p[1] == 210 && p[2] == 80 && p[3] == 255);
            } else if (in_b) {
                assert(p[0] == 230 && p[1] == 180 && p[2] == 20 && p[3] == 255);
            } else {
                assert(p[3] == 0);
            }
        }
    }

    /* Check translucent horizontal siblings: exact single-layer alpha (128), proving zero overlap and zero seam. */
    for (int iy = (int)semi_l.y - 3; iy < (int)(semi_l.y + semi_l.h) + 3; iy++) {
        for (int ix = (int)semi_l.x - 3; ix < (int)(semi_r.x + semi_r.w) + 3; ix++) {
            int in_l = umber_rect_contains_pixel(semi_l, (float)ix + 0.5f, (float)iy + 0.5f);
            int in_r = umber_rect_contains_pixel(semi_r, (float)ix + 0.5f, (float)iy + 0.5f);
            assert(!(in_l && in_r));
            const uint8_t *p = pixel_at(buf, tw, ix, iy);
            if (in_l) {
                assert(p[3] == 128 && p[0] > 0 && p[2] == 0);
            } else if (in_r) {
                assert(p[3] == 128 && p[2] > 0 && p[0] == 0);
            } else {
                assert(p[3] == 0);
            }
        }
    }

    free(buf);
}

static void test_vulkan_gpu_rasterization_conformance(uint32_t compat_flags) {
    char why[512] = "";
    umber_vulkan_options opts = {
        .frames_in_flight = 2,
        .cpu = true,
        .validation = true,
        .compat_flags = compat_flags,
    };
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    if (b == NULL) {
        fprintf(stderr, "umber_vulkan_open failed: %s\n", why);
        exit(1);
    }
    umber *g = umber_open(b, NULL, 0, why, sizeof why);
    assert(g != NULL);
    const int tw = 360;
    const int th = 260;
    umber_target *t = umber_offscreen_target(b, tw, th, why, sizeof why);
    assert(t != NULL);

    const float scales[][2] = {
        {1.0f, 1.0f}, {1.25f, 1.25f}, {1.5f, 1.5f}, {1.75f, 1.75f}, {2.0f, 2.0f}, {1199.0f / 800.0f, 653.0f / 435.0f},
    };
    for (size_t i = 0; i < sizeof scales / sizeof *scales; i++) {
        verify_scale_on_gpu(g, t, tw, th, scales[i][0], scales[i][1]);
    }

    uint32_t v_err = 0;
    uint32_t v_warn = 0;
    umber_vulkan_validation(b, &v_err, &v_warn);
    assert(v_err == 0 && v_warn == 0);

    umber_target_close(t);
    umber_close(g);
    umber_backend_close(b);
}

int main(int argc, char **argv) {
    if (argc == 2) {
        void *icd = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
        assert(icd != NULL && dlclose(icd) == 0);
    }
    test_snap_text_scale();
    test_snap_edge_exact_and_edge_cases();
    test_snap_rect_and_tiling();
    test_snap_clip_bounds();
    test_logical_to_pixel();
    test_rect_contains_pixel();
    test_vulkan_gpu_rasterization_conformance(0);
    test_vulkan_gpu_rasterization_conformance(UMBER_VULKAN_COMPAT_VK11);
    puts("test_snapping OK");
    return 0;
}
