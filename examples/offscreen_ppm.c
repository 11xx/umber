/* Minimal offscreen Vulkan example: renders shapes, a glass lens and text to a PPM image.
 * Usage: offscreen_ppm FONT.ttf OUT.ppm */
#include "umber.h"
#include "umber_vulkan.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define RGBA(r, g, b, a) ((uint32_t)(r) | (uint32_t)(g) << 8 | (uint32_t)(b) << 16 | (uint32_t)(a) << 24)

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s FONT.ttf OUT.ppm\n", argv[0]);
        return 2;
    }
    const int width = 320;
    const int height = 180;
    char why[512] = "";

    umber_vulkan_options opts = {.frames_in_flight = 1, .cpu = true, .cpu_lenses = true};
    umber_backend *backend = umber_vulkan_open(&opts, why, sizeof why);
    if (backend == NULL) {
        fprintf(stderr, "open backend: %s\n", why);
        return 1;
    }
    umber_face face = {.path = argv[1], .family = 0, .weight = 400};
    umber *g = umber_open(backend, &face, 1, why, sizeof why);
    umber_target *target = g != NULL ? umber_offscreen_target(backend, width, height, why, sizeof why) : NULL;
    if (target == NULL) {
        fprintf(stderr, "open core/target: %s\n", why);
        umber_close(g);
        umber_backend_close(backend);
        return 1;
    }

    const char *label = "umber " UMBER_VERSION;
    umber_lens lens = {
        .deviation = 6.0f,
        .reach = 8.0f,
        .band = 14.0f,
        .scatter = 2.0f,
        .vivid = 0.15f,
        .opacity = 1.0f,
        .tint = {0.95f, 0.96f, 1.0f, 0.22f},
        .backdrop = 2,
        .fallbacks = 1,
    };
    umber_command commands[] = {
        {.kind = UMBER_GRADIENT, .x = 16, .y = 16, .w = 288, .h = 148, .radii = {16, 16, 16, 16},
         .colour = RGBA(34, 88, 164, 255), .colour2 = RGBA(214, 112, 62, 255), .p = {35.0f}},
        {.kind = UMBER_SHADOW, .x = 48, .y = 44, .w = 224, .h = 92, .radii = {14, 14, 14, 14},
         .colour = RGBA(0, 0, 0, 120), .p = {14.0f}},
        {.kind = UMBER_LENS, .x = 48, .y = 44, .w = 224, .h = 92, .radii = {14, 14, 14, 14}, .ref = 0},
        {.kind = UMBER_FILL, .x = 48, .y = 44, .w = 224, .h = 92, .radii = {14, 14, 14, 14},
         .colour = RGBA(240, 244, 248, 210)},
        {.kind = UMBER_BORDER, .x = 48, .y = 44, .w = 224, .h = 92, .radii = {14, 14, 14, 14},
         .colour = RGBA(255, 255, 255, 180), .p = {1.5f}},
        {.kind = UMBER_TEXT, .x = 76, .y = 74, .w = 180, .h = 32, .colour = RGBA(255, 255, 255, 255),
         .p = {20.0f, 700.0f, 0.0f}, .ref = 0, .length = (uint32_t)(sizeof("umber " UMBER_VERSION) - 1), .text = label},
    };
    umber_frame frame = {
        .commands = commands,
        .count = (uint32_t)(sizeof commands / sizeof *commands),
        .lenses = &lens,
        .lens_count = 1,
        .clear = RGBA(18, 22, 28, 255),
    };

    umber_target_capture(target);
    if (!umber_draw(g, target, &frame, NULL) || !umber_finish(g, NULL)) {
        fprintf(stderr, "draw: %s\n", umber_error(g));
        umber_target_close(target);
        umber_close(g);
        umber_backend_close(backend);
        return 1;
    }

    size_t rgba_size = (size_t)width * (size_t)height * 4;
    uint8_t *rgba = malloc(rgba_size);
    if (rgba == NULL || !umber_target_read(target, rgba, rgba_size)) {
        fprintf(stderr, "readback failed\n");
        free(rgba);
        umber_target_close(target);
        umber_close(g);
        umber_backend_close(backend);
        return 1;
    }

    FILE *out = fopen(argv[2], "wb");
    if (out == NULL) {
        perror("fopen");
        free(rgba);
        umber_target_close(target);
        umber_close(g);
        umber_backend_close(backend);
        return 1;
    }
    fprintf(out, "P6\n%d %d\n255\n", width, height);
    for (int i = 0; i < width * height; i++) {
        fwrite(&rgba[4 * i], 1, 3, out);
    }
    fclose(out);
    free(rgba);
    umber_target_close(target);
    umber_close(g);
    umber_backend_close(backend);
    return 0;
}
