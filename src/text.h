/* Text for umber's core: faces through FreeType, runs shaped by HarfBuzz and kept, and glyphs
 * rasterised once into an atlas whose pixels the core owns and a backend uploads. A text is split
 * into runs of one family and one script (Latin, Greek and Cyrillic in one face sharing a run), each character in the family umber_face's comment gives it,
 * each run shaped by HarfBuzz in its script and that script's direction, with no language; a run draws
 * in its family's face nearest the weight asked for, as CSS matches weights, emboldened as SDL_ttf emboldens where the weight is
 * bold and the face is not. Glyphs are hinted vertically alone (FreeType's light target) and placed
 * on whole pixels, each at its pen floored, the pen carried across runs unrounded; the line's
 * baseline from the face of the family the text names, centred in the box. A face of fixed strikes, as colour emoji are,
 * is drawn scaled to family 0's line. Measuring and placing share the runs, faces and rounding, so a
 * text measured is as wide as it draws. */
#ifndef UMBER_TEXT_H
#define UMBER_TEXT_H

#include "backend.h"

typedef struct umber_text umber_text;

umber_text *umber_text_open(const umber_face *faces, int count, char *why, size_t why_size);
void umber_text_close(umber_text *t);

/* A glyph placed: its quad in pixels, its rectangle in the atlas, 0 to 1, and whether its texture is
 * colour, premultiplied, rather than white coverage. */
typedef struct umber_placed {
    float quad[4];
    float uv[4];
    bool colour;
} umber_placed;

/* Places TEXT's glyphs left-aligned and centred vertically in BOX at PX pixels and WEIGHT, from
 * FAMILY, into OUT, at most CAPACITY, its first pixel on the box's left edge rounded, or its pen's
 * start there where PEN_ON_EDGE, and its last pixel's right edge into RIGHT. Gives how many, or -1 where the atlas filled and was emptied:
 * every glyph placed before in this frame is gone, and the frame must place its text again; -2
 * where umber_text_error has a reason. */
int umber_text_place(umber_text *t, const char *text, uint32_t length, int px, int weight, uint32_t family,
                     const float box[4], bool pen_on_edge, umber_placed *out, int capacity, float *right);

/* Why a face could not be opened or sized, a run shaped, or a glyph loaded or rendered, FreeType's
 * error with it, or NULL where nothing failed; the first failure stays. A text measured that could not
 * be is measured as far as it was, and every frame drawn after it fails with this reason. */
const char *umber_text_error(const umber_text *t);

/* umber_measure's text at PX pixels. */
umber_extent umber_text_measure(umber_text *t, const char *text, uint32_t length, int px, int weight, uint32_t family,
                                float wrap, uint32_t *breaks, uint32_t capacity);

/* The atlas's pixels, UMBER_ATLAS_SIDE square RGBA, and the rectangle changed since they last went up. */
const uint8_t *umber_text_atlas(umber_text *t, int32_t dirty[4]);
/* The changed rectangle went up with a frame drawn. */
void umber_text_uploaded(umber_text *t);

/* Drawing's counts since the last call, into the record. */
void umber_text_take(umber_text *t, umber_record *record);
/* umber_text_measure's counts since the last call, into the record. */
void umber_text_take_measuring(umber_text *t, umber_record *record);

#endif
