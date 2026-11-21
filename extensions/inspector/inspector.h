/* umber's inspector: an overlay extension (umber.h, umber_overlay) that draws a frame's record over the
 * frame itself. Each part can be shown or not:
 *
 * - boxes: each element's box, the boxes of its commands together, and its tag, from this frame's element rows;
 * - heat: each element's box tinted by its cost, faint where cheap, with a legend in milliseconds: the CPU time
 *   taking its commands in, this frame's, or its GPU time, the finished frame's: the passes of its own and
 *   its share of the main passes by the pixels it covers;
 * - lenses: each lens command's box and backdrop region, and whether it drew as glass or fell back, and why;
 * - totals: the finished frame's CPU spans, GPU passes, counts and device memory, and the overlay's own cost;
 * - events: what the backend recovered from since it opened, the lenses that fell back, and the marks the
 *   application gives.
 *
 * Boxes and CPU times are this frame's; GPU times and totals are those of the newest frame finished, which
 * the inspector names (umber_overlay_view). It draws in one face the application gives, a monospace one,
 * dark ink panels with light text and two-toned strokes, so it reads over light and dark frames alike, on
 * whole device pixels at any density. Element rows need umber_recording's UMBER_RECORD_ELEMENTS, and
 * GPU times per pass UMBER_RECORD_PASSES. It uses umber's public API alone. */
#ifndef UMBER_INSPECTOR_H
#define UMBER_INSPECTOR_H

#include "umber.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct umber_inspector umber_inspector;

typedef enum umber_inspector_part {
    UMBER_INSPECT_BOXES = 1,
    UMBER_INSPECT_HEAT = 2,
    UMBER_INSPECT_LENSES = 4,
    UMBER_INSPECT_TOTALS = 8,
    UMBER_INSPECT_EVENTS = 16,
    UMBER_INSPECT_ALL = 31,
} umber_inspector_part;

typedef enum umber_inspector_heat {
    UMBER_HEAT_CPU = 0, /* this frame's CPU time taking each element's commands in */
    UMBER_HEAT_GPU = 1, /* the finished frame's GPU time: own passes, and the main passes shared by pixels */
} umber_inspector_heat;

/* A mark of the application's own over the frame, shown among the events and outlined where its box is not
 * empty: a fallback the application drew, say, which umber never saw as a lens. */
typedef struct umber_inspector_mark {
    float box[4];       /* x, y, width, height in the target's pixels */
    const char *text;   /* UTF-8, copied */
} umber_inspector_mark;

/* An inspector measuring its text with G, drawing it in FAMILY, a monospace face's, at SCALE device pixels
 * to a pixel; every part shown, heat by CPU. NULL where there is no memory. */
umber_inspector *umber_inspector_open(umber *g, uint32_t family, float scale);
void umber_inspector_close(umber_inspector *ins);

/* The overlay to give umber_overlay, with the inspector as its data. */
void umber_inspector_draw(void *ins, const umber_overlay_view *view, umber_overlay_sink *sink);

/* The parts shown (umber_inspector_part flags) and the heat's measure, from the next frame on. */
void umber_inspector_show(umber_inspector *ins, uint32_t parts, umber_inspector_heat heat);
uint32_t umber_inspector_parts(const umber_inspector *ins);
/* The face and scale drawn in from the next frame on. */
void umber_inspector_style(umber_inspector *ins, uint32_t family, float scale);

/* Names an element beside its tag: NAME writes the name of ELEMENT into OUT, CAPACITY bytes with its
 * terminating zero, or nothing; NULL for tags alone. */
void umber_inspector_names(umber_inspector *ins, size_t (*name)(void *data, uint32_t element, char *out, size_t capacity),
                           void *data);

/* The application's marks for the next frame drawn, COUNT of them, copied; they hold until given again. */
int umber_inspector_marks(umber_inspector *ins, const umber_inspector_mark *marks, uint32_t count);

/* What the inspector drew over the frame it drew last, as one line of JSON into OUT: the frame and the
 * finished frame it drew from, the parts shown, each element's box, tag, name and costs, each lens's
 * outcome, the totals and events as it labelled them, and the heat's legend. Gives the length it would
 * take; 0 where it has drawn nothing yet. */
size_t umber_inspector_json(const umber_inspector *ins, char *out, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
