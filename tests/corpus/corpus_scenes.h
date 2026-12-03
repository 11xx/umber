/* Shared deterministic Liquid Glass corpus scene descriptors for baseline fixtures and reference tests. */
#ifndef UMBER_CORPUS_SCENES_H
#define UMBER_CORPUS_SCENES_H

#include "umber.h"

#include <stdbool.h>
#include <stdint.h>

#define CORPUS_RGBA(r, g, b, a) \
    ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | ((uint32_t)(a) << 24))

typedef struct corpus_rect {
    int x, y, w, h;
    uint32_t colour;
    bool punch;
} corpus_rect;

typedef struct corpus_border {
    bool enabled;
    float width;
    float angle;
    float mode;
    float tail;
    uint32_t colour;
    uint32_t colour2;
} corpus_border;

typedef struct corpus_turn_fallback {
    bool enabled;
    float angle;
    uint32_t fallback_colour;
    float badge_box[4];
    float badge_radii[4];
    uint32_t badge_colour;
} corpus_turn_fallback;

typedef struct corpus_scene {
    const char *name;
    const char *filename;
    int width;
    int height;
    uint32_t clear;
    int bg_count;
    corpus_rect bg[10];
    float box[4];
    float radii[4];
    umber_lens lens;
    umber_glass glass_mode;
    corpus_border border;
    corpus_turn_fallback turn_fb;
} corpus_scene;

enum { CORPUS_SCENE_COUNT = 9 };

static const corpus_scene CORPUS_SCENES[CORPUS_SCENE_COUNT] = {
    {
        .name = "unfolded_pill",
        .filename = "01_unfolded_pill.pam",
        .width = 80,
        .height = 64,
        .clear = CORPUS_RGBA(22, 30, 48, 255),
        .bg_count = 6,
        .bg =
            {
                {0, 0, 26, 64, CORPUS_RGBA(218, 68, 52, 255), false},
                {26, 0, 28, 64, CORPUS_RGBA(44, 174, 118, 255), false},
                {54, 0, 26, 64, CORPUS_RGBA(56, 112, 232, 255), false},
                {0, 24, 80, 16, CORPUS_RGBA(244, 212, 64, 255), false},
                {16, 10, 16, 44, CORPUS_RGBA(30, 22, 54, 255), false},
                {48, 10, 16, 44, CORPUS_RGBA(245, 245, 250, 255), false},
            },
        .box = {12.0f, 12.0f, 56.0f, 40.0f},
        .radii = {20.0f, 20.0f, 20.0f, 20.0f},
        .lens =
            {
                .deviation = 3.0f,
                .reach = -16.0f,
                .band = 14.0f,
                .scatter = 10.0f,
                .vivid = 0.4f,
                .opacity = 1.0f,
                .tint = {0.96f, 0.98f, 1.0f, 0.22f},
                .backdrop = 6,
                .fallbacks = 0,
                .rim_curve = 0.0f,
            },
        .glass_mode = UMBER_GLASS_FULL,
    },
    {
        .name = "folded_bar",
        .filename = "02_folded_bar.pam",
        .width = 80,
        .height = 80,
        .clear = CORPUS_RGBA(28, 32, 42, 255),
        .bg_count = 6,
        .bg =
            {
                {0, 0, 40, 40, CORPUS_RGBA(212, 74, 62, 255), false},
                {40, 0, 40, 40, CORPUS_RGBA(48, 134, 224, 255), false},
                {0, 40, 40, 40, CORPUS_RGBA(52, 184, 114, 255), false},
                {40, 40, 40, 40, CORPUS_RGBA(236, 186, 46, 255), false},
                {0, 34, 80, 12, CORPUS_RGBA(242, 244, 248, 255), false},
                {36, 0, 8, 80, CORPUS_RGBA(24, 20, 36, 255), false},
            },
        .box = {16.0f, 8.0f, 48.0f, 64.0f},
        .radii = {16.0f, 16.0f, 16.0f, 16.0f},
        .lens =
            {
                .deviation = 1.0f,
                .reach = -5.0f,
                .band = 14.0f,
                .scatter = 8.0f,
                .vivid = 0.0f,
                .opacity = 1.0f,
                .fold = 40.0f,
                .waist = 6.0f,
                .span = 20.0f,
                .tint = {1.0f, 1.0f, 1.0f, 0.08f},
                .backdrop = 6,
                .fallbacks = 0,
                .rim_curve = 0.0f,
            },
        .glass_mode = UMBER_GLASS_FULL,
    },
    {
        .name = "meniscus_curve",
        .filename = "03_meniscus_curve.pam",
        .width = 96,
        .height = 64,
        .clear = CORPUS_RGBA(18, 26, 38, 255),
        .bg_count = 6,
        .bg =
            {
                {0, 0, 32, 64, CORPUS_RGBA(224, 82, 54, 255), false},
                {32, 0, 32, 64, CORPUS_RGBA(44, 168, 214, 255), false},
                {64, 0, 32, 64, CORPUS_RGBA(154, 72, 212, 255), false},
                {0, 12, 96, 10, CORPUS_RGBA(250, 232, 82, 255), false},
                {0, 42, 96, 10, CORPUS_RGBA(48, 216, 128, 255), false},
                {42, 0, 12, 64, CORPUS_RGBA(24, 28, 42, 255), false},
            },
        .box = {8.0f, 12.0f, 80.0f, 40.0f},
        .radii = {18.0f, 18.0f, 18.0f, 18.0f},
        .lens =
            {
                .deviation = 1.25f,
                .reach = -24.0f,
                .band = 16.0f,
                .scatter = 16.0f,
                .vivid = 0.4f,
                .opacity = 1.0f,
                .tint = {0.95f, 0.97f, 1.0f, 0.18f},
                .backdrop = 6,
                .fallbacks = 0,
                .rim_curve = 0.85f,
            },
        .glass_mode = UMBER_GLASS_FULL,
    },
    {
        .name = "specular_border",
        .filename = "04_specular_border.pam",
        .width = 80,
        .height = 64,
        .clear = CORPUS_RGBA(26, 30, 38, 255),
        .bg_count = 4,
        .bg =
            {
                {0, 0, 40, 32, CORPUS_RGBA(198, 66, 78, 255), false},
                {40, 0, 40, 32, CORPUS_RGBA(46, 122, 210, 255), false},
                {0, 32, 40, 32, CORPUS_RGBA(56, 168, 96, 255), false},
                {40, 32, 40, 32, CORPUS_RGBA(228, 174, 52, 255), false},
            },
        .box = {12.0f, 12.0f, 56.0f, 40.0f},
        .radii = {16.0f, 16.0f, 16.0f, 16.0f},
        .lens =
            {
                .deviation = 4.0f,
                .reach = -11.0f,
                .band = 12.0f,
                .scatter = 0.0f,
                .vivid = 0.4f,
                .opacity = 1.0f,
                .tint = {1.0f, 1.0f, 1.0f, 0.20f},
                .backdrop = 4,
                .fallbacks = 0,
                .rim_curve = 0.0f,
            },
        .glass_mode = UMBER_GLASS_FULL,
        .border =
            {
                .enabled = true,
                .width = 2.0f,
                .angle = 60.0f,
                .mode = (float)UMBER_BORDER_SPECULAR,
                .tail = 0.7f,
                .colour = CORPUS_RGBA(255, 255, 255, 242),
                .colour2 = CORPUS_RGBA(255, 255, 255, 56),
            },
    },
    {
        .name = "wide_band_tear",
        .filename = "05_wide_band_tear.pam",
        .width = 80,
        .height = 64,
        .clear = CORPUS_RGBA(20, 24, 34, 255),
        .bg_count = 6,
        .bg =
            {
                {0, 0, 80, 32, CORPUS_RGBA(228, 64, 52, 255), false},
                {0, 32, 80, 32, CORPUS_RGBA(44, 128, 236, 255), false},
                {0, 14, 80, 8, CORPUS_RGBA(246, 224, 56, 255), false},
                {0, 42, 80, 8, CORPUS_RGBA(56, 214, 128, 255), false},
                {24, 0, 10, 64, CORPUS_RGBA(245, 245, 250, 255), false},
                {46, 0, 10, 64, CORPUS_RGBA(28, 24, 48, 255), false},
            },
        .box = {14.0f, 20.0f, 52.0f, 24.0f},
        .radii = {12.0f, 12.0f, 12.0f, 12.0f},
        .lens =
            {
                .deviation = 0.5f,
                .reach = 20.0f,
                .band = 22.0f,
                .scatter = 12.0f,
                .vivid = 0.3f,
                .opacity = 1.0f,
                .tint = {1.0f, 1.0f, 1.0f, 0.12f},
                .backdrop = 6,
                .fallbacks = 0,
                .rim_curve = 0.0f,
            },
        .glass_mode = UMBER_GLASS_FULL,
    },
    {
        .name = "sharp_corners",
        .filename = "06_sharp_corners.pam",
        .width = 80,
        .height = 64,
        .clear = CORPUS_RGBA(24, 28, 36, 255),
        .bg_count = 6,
        .bg =
            {
                {0, 0, 40, 32, CORPUS_RGBA(226, 72, 58, 255), false},
                {40, 0, 40, 32, CORPUS_RGBA(52, 178, 122, 255), false},
                {0, 32, 40, 32, CORPUS_RGBA(54, 114, 232, 255), false},
                {40, 32, 40, 32, CORPUS_RGBA(242, 198, 52, 255), false},
                {10, 8, 60, 8, CORPUS_RGBA(246, 246, 250, 255), false},
                {10, 48, 60, 8, CORPUS_RGBA(22, 20, 42, 255), false},
            },
        .box = {14.0f, 12.0f, 52.0f, 40.0f},
        .radii = {0.0f, 0.0f, 0.0f, 0.0f},
        .lens =
            {
                .deviation = 0.5f,
                .reach = -18.0f,
                .band = 14.0f,
                .scatter = 6.0f,
                .vivid = 0.25f,
                .opacity = 1.0f,
                .tint = {1.0f, 1.0f, 1.0f, 0.12f},
                .backdrop = 6,
                .fallbacks = 0,
                .rim_curve = 0.0f,
            },
        .glass_mode = UMBER_GLASS_FULL,
    },
    {
        .name = "unequal_corners",
        .filename = "07_unequal_corners.pam",
        .width = 48,
        .height = 48,
        .clear = CORPUS_RGBA(20, 24, 32, 255),
        .bg_count = 6,
        .bg =
            {
                {0, 0, 48, 16, CORPUS_RGBA(236, 56, 56, 255), false},
                {0, 16, 48, 16, CORPUS_RGBA(52, 212, 92, 255), false},
                {0, 32, 48, 16, CORPUS_RGBA(54, 108, 242, 255), false},
                {0, 6, 48, 4, CORPUS_RGBA(252, 236, 62, 255), false},
                {0, 10, 48, 4, CORPUS_RGBA(24, 20, 46, 255), false},
                {22, 0, 4, 48, CORPUS_RGBA(248, 248, 252, 255), false},
            },
        .box = {14.0f, 14.0f, 20.0f, 20.0f},
        .radii = {0.0f, 10.0f, 10.0f, 0.0f},
        .lens =
            {
                .deviation = 0.25f,
                .reach = 10.0f,
                .band = 8.0f,
                .scatter = 0.0f,
                .vivid = 0.0f,
                .opacity = 1.0f,
                .tint = {1.0f, 1.0f, 1.0f, 0.05f},
                .backdrop = 6,
                .fallbacks = 0,
                .rim_curve = 1.0f,
            },
        .glass_mode = UMBER_GLASS_FULL,
    },
    {
        .name = "transparent_punch",
        .filename = "08_transparent_punch.pam",
        .width = 80,
        .height = 64,
        .clear = CORPUS_RGBA(0, 0, 0, 0),
        .bg_count = 4,
        .bg =
            {
                {4, 4, 36, 56, CORPUS_RGBA(220, 80, 64, 128), false},
                {40, 4, 36, 56, CORPUS_RGBA(64, 148, 236, 192), false},
                {8, 26, 64, 12, CORPUS_RGBA(240, 220, 72, 160), false},
                {28, 20, 24, 24, CORPUS_RGBA(0, 0, 0, 0), true},
            },
        .box = {14.0f, 12.0f, 52.0f, 40.0f},
        .radii = {14.0f, 14.0f, 14.0f, 14.0f},
        .lens =
            {
                .deviation = 2.0f,
                .reach = -8.0f,
                .band = 10.0f,
                .scatter = 0.0f,
                .vivid = 0.2f,
                .opacity = 1.0f,
                .tint = {1.0f, 1.0f, 1.0f, 0.10f},
                .backdrop = 4,
                .fallbacks = 0,
                .rim_curve = 0.0f,
            },
        .glass_mode = UMBER_GLASS_FULL,
    },
    {
        .name = "turned_fallback",
        .filename = "09_turned_fallback.pam",
        .width = 80,
        .height = 64,
        .clear = CORPUS_RGBA(22, 28, 38, 255),
        .bg_count = 2,
        .bg =
            {
                {0, 0, 40, 64, CORPUS_RGBA(56, 108, 196, 255), false},
                {40, 0, 40, 64, CORPUS_RGBA(186, 86, 64, 255), false},
            },
        .box = {16.0f, 14.0f, 48.0f, 36.0f},
        .radii = {10.0f, 10.0f, 10.0f, 10.0f},
        .lens =
            {
                .deviation = 4.0f,
                .reach = -10.0f,
                .band = 12.0f,
                .scatter = 0.0f,
                .vivid = 0.3f,
                .opacity = 1.0f,
                .tint = {1.0f, 1.0f, 1.0f, 0.20f},
                .backdrop = 2,
                .fallbacks = 1,
                .rim_curve = 0.0f,
            },
        .glass_mode = UMBER_GLASS_FALLBACK,
        .turn_fb =
            {
                .enabled = true,
                .angle = 25.0f,
                .fallback_colour = CORPUS_RGBA(220, 228, 240, 220),
                .badge_box = {28.0f, 24.0f, 24.0f, 16.0f},
                .badge_radii = {4.0f, 4.0f, 4.0f, 4.0f},
                .badge_colour = CORPUS_RGBA(210, 80, 50, 255),
            },
    },
};

#endif
