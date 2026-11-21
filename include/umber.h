/* umber: a GPU renderer for Clay-style command lists, for user interfaces laid out by Clay or
 * anything like it. A frame is a list of commands in the order they draw: rounded fills, gradients, borders and arcs with per-corner
 * radii, blurred shadows, text, images and lenses, glass that blurs and bends what lies beneath
 * it. The core turns them into one stream of instances and the passes between them; a backend
 * (umber_vulkan.h) draws that stream on a GPU.
 *
 * Every edge where a shape meets what lies beneath it is antialiased by one coverage rule: a pixel
 * takes the share of the pixel-wide span across the outline at its centre that the shape covers.
 * A border's outer edge falls where its fill's does, its inner edge blends into the fill, and a
 * border under a pixel wide draws at the share it covers. Positions are the target's pixels.
 * Colours are 8-bit straight RGBA, red in the low byte; the target holds premultiplied pixels, so
 * a transparent target composites as it is.
 *
 * Every frame gives one record (umber_record): where its CPU time went, each GPU pass's time, its
 * counts, and what each element cost, by the element id each command carries. */
#ifndef UMBER_H
#define UMBER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct umber umber;
typedef struct umber_backend umber_backend;
typedef struct umber_target umber_target;

typedef enum umber_kind {
    UMBER_FILL = 1,     /* colour over the rounded box */
    UMBER_GRADIENT,     /* colour to colour2 across the box at p[0] degrees: 0 left to right, 90 down */
    UMBER_BORDER,       /* the band p[0] wide inside the rounded box's outline */
    UMBER_ARC,          /* the band p[0] wide inside the circle the box holds, from p[1] turns clockwise
                         * from the top through p[2] turns, its ends cut square */
    UMBER_SHADOW,       /* the rounded box blurred by a Gaussian of deviation p[0] / 2 */
    UMBER_TEXT,         /* text, left-aligned and centred vertically in the box, at p[0] pixels, weight p[1]: its
                         * first pixel on the box's left edge, or where p[2] is not 0 its pen's start, ink left of
                         * the pen then lying left of the box */
    UMBER_IMAGE,        /* image ref over the rounded box, tinted by colour */
    UMBER_LENS,         /* glass over the rounded box: what lies beneath, blurred and bent, as the frame's
                         * lens ref (umber_frame.lenses) says */
    UMBER_PUNCH,        /* what lies beneath taken away by the rounded box's coverage, colour and alpha
                         * alike, as a transparent window's see-through region is */
    UMBER_TURN,         /* the ref commands after it drawn turned p[0] degrees clockwise about its box's centre:
                         * fills, gradients, borders, arcs, shadows, images and punches; a text, a lens and the
                         * lens's fallbacks among them draw unturned, so a lens's fallbacks draw where it would,
                         * and a turn among them ends this one. It draws nothing itself, and is no element's box */
} umber_kind;

/* A lens: what the frame holds beneath it when command BACKDROP is about to draw, blurred by a
 * Gaussian of DEVIATION, drawn VIVID times more saturated, bent at a rim BAND deep that reads
 * REACH past its edge (inside it where negative) and scatters SCATTER inward, with TINT over it,
 * its alpha how much, and the whole at OPACITY. Its outline is its command's rounded box, drawn in
 * at a fold where WAIST is above 0: at row FOLD of the target, each side lies WAIST pixels inside the
 * box, easing back to it over SPAN pixels above and below: the box's distance plus WAIST (1 - t^2)^2 where
 * t = (y - FOLD) / SPAN lies within -1 to 1, over its gradient's length. The FALLBACKS commands after
 * its command are what draws in its place where it cannot; where it draws they are passed over. */
typedef struct umber_lens {
    float deviation, reach, band, scatter, vivid, opacity;
    float fold, waist, span;
    float tint[4];
    uint32_t backdrop;
    uint32_t fallbacks;
} umber_lens;

typedef struct umber_command {
    uint16_t kind;
    uint16_t clip;          /* 0, or the clip rectangle (umber_frame.clips) it draws within, from 1 */
    uint32_t element;       /* who drew it, for the record's attribution */
    float x, y, w, h;
    float radii[4];         /* top left, top right, bottom right, bottom left */
    uint32_t colour, colour2;
    float p[4];             /* by kind, above */
    uint32_t ref;           /* an image's number, a text's font family, a lens's index in the frame's lenses */
    uint32_t length;        /* a text's bytes */
    const char *text;       /* a text's UTF-8 */
} umber_command;

/* A frame: its commands in drawing order, clip rectangles in whole pixels, its lenses, which lens
 * commands name by index, and the target cleared to CLEAR (straight RGBA) first. */
typedef struct umber_frame {
    const umber_command *commands;
    uint32_t count;
    const int32_t *clips;   /* x, y, width, height for each */
    uint32_t clip_count;
    const umber_lens *lenses;
    uint32_t lens_count;
    uint32_t clear;
} umber_frame;

/* A face: a font file by path, or its bytes where DATA is not NULL, the face within it, the weight it
 * stands for (0 for the weight its face says), the family it is a weight of, and the group its family
 * is in, 0 unless set, every face of a family in the same one. A text's family draws each character it
 * has; one it lacks draws in the family of the character before it where that family has it, else in
 * the first family after it, in its own group, that has it; a combining mark or joiner draws in the
 * family of the character before it where that family has it. Each draws in its family's face nearest
 * the weight asked for, as a synthetic bold where the weight is 600 or more and that face's is less;
 * so a group added after others changes nothing the others draw or measure. The line of the family a
 * text names places its baseline, family 0's where that family has no face. A core holds at most
 * UMBER_MAX_FACES faces. */
enum { UMBER_MAX_FACES = 128 };
typedef struct umber_face {
    const char *path;
    const void *data;
    size_t size;
    long index;
    int weight;
    int family;
    int group;
} umber_face;

/* What drawing a frame cost. Times in nanoseconds; GPU times are the frame's own timestamps. Spans,
 * counts and the frame's whole GPU time are always recorded; a row per element and per lens, and a
 * time per pass, only where umber_recording asks for them. */
enum { UMBER_SPANS = 7, UMBER_MAX_PASSES = 64, UMBER_MAX_ELEMENTS = 512, UMBER_MAX_LENS_ROWS = 64 };
typedef enum umber_span {
    UMBER_SPAN_INTAKE,      /* commands to instances, text shaped and placed */
    UMBER_SPAN_BATCH,       /* the passes planned */
    UMBER_SPAN_UPLOAD,      /* instances, glyphs and images copied for the GPU */
    UMBER_SPAN_RECORD,      /* the command buffer recorded */
    UMBER_SPAN_SUBMIT,
    UMBER_SPAN_PRESENT,     /* waiting for a target to draw into, and handing it on */
    UMBER_SPAN_WAIT,        /* waiting for the frame's GPU work where asked to */
} umber_span;

typedef enum umber_record_what {
    UMBER_RECORD_ELEMENTS = 1,  /* a row per element, and one per lens command */
    UMBER_RECORD_PASSES = 2,    /* a GPU time per pass */
    UMBER_RECORD_LENSES = 4,    /* a row per lens command, without the element rows */
} umber_record_what;

typedef struct umber_pass_time {
    char name[24];          /* "upload", "main", "lens", "present", "readback" */
    uint32_t element;       /* the lens's element, or 0 */
    uint64_t gpu_ns;
} umber_pass_time;

typedef struct umber_element_cost {
    uint32_t element;
    uint32_t commands;
    uint32_t instances;
    uint32_t glyphs;
    uint64_t pixels;        /* the pixels its instances' quads cover, within their clips */
    uint64_t gpu_ns;        /* the GPU time of passes of its own: a lens's backdrop */
    uint64_t cpu_ns;        /* the CPU time taking its commands in: instances made, text shaped and placed */
    float box[4];           /* x, y, width, height: the boxes of its commands, each cut to its clip, together;
                             * all 0 where every one is cut away */
} umber_element_cost;

/* What became of a lens command: drawn as glass, or its fallbacks drawn in its place, and why. */
typedef enum umber_lens_outcome {
    UMBER_LENS_GLASS = 0,       /* drawn: its backdrop taken, blurred and bent */
    UMBER_LENS_NO_BACKDROPS,    /* the backend takes no backdrops (no_lenses), as WebGPU's does */
    UMBER_LENS_TOO_MANY,        /* past the frame's 32 lenses drawn */
    UMBER_LENS_PAST_BUDGET,     /* past the frame's 64 MiB of blur textures */
    UMBER_LENS_BACKDROP_AFTER,  /* its backdrop names a command after its own */
    UMBER_LENS_UNNAMED,         /* its ref names no lens of the frame's */
    UMBER_LENS_UNSEEN,          /* its opacity is 0 or less */
} umber_lens_outcome;

typedef struct umber_lens_row {
    uint32_t element;
    uint32_t command;       /* its index in the frame */
    uint32_t outcome;       /* umber_lens_outcome */
    float box[4];           /* its command's x, y, width and height */
    int32_t region[4];      /* the backdrop's region, x, y, width, height; all 0 where none was planned */
} umber_lens_row;

typedef struct umber_record {
    uint64_t frame;
    uint32_t recorded;              /* the umber_record_what flags this record holds */
    uint64_t cpu_ns[UMBER_SPANS];
    uint64_t gpu_ns;                /* first timestamp to last */
    uint32_t pass_count;
    umber_pass_time passes[UMBER_MAX_PASSES];
    uint32_t commands, instances, draws, pipeline_binds, descriptor_binds, pass_breaks;
    uint32_t lenses, lens_fallbacks;
    uint64_t bytes_uploaded, instance_bytes, glyph_bytes, image_bytes;
    uint32_t atlas_hits, atlas_misses, atlas_evictions;
    uint32_t runs_shaped, run_hits, glyphs_shaped, glyphs_drawn;
    uint32_t texts_past_box;        /* texts whose last pixel lies past their box's right edge, by more than half a pixel */
    uint32_t texts_measured, measure_runs_shaped, measure_run_hits; /* umber_measure's since the frame before */
    /* What the backend recovered from since it opened, each counted as it drew on: a device opened again after it
     * was lost or its pipelines could not be made, a call tried again once memory was freed, a window's surface made
     * anew, and a device that runs on the CPU opened in the GPU's place. A caller learns of a recovery here alone. */
    uint32_t recovered_devices, recovered_memory, recovered_surfaces, recovered_cpu;
    uint64_t memory_allocated;      /* device memory the backend holds */
    /* The overlay's commands drawn over the frame (umber_overlay), the instances they made, and the CPU time of
     * the overlay's call, of taking its commands in and of reading earlier frames' GPU times for its view, which
     * no span holds; all 0 with no overlay. Its text is shaped, placed and counted with the frame's. */
    uint32_t overlay_commands, overlay_instances;
    uint64_t overlay_ns;
    uint32_t lens_row_count;
    umber_lens_row lens_rows[UMBER_MAX_LENS_ROWS];
    uint32_t element_count;
    umber_element_cost elements[UMBER_MAX_ELEMENTS];
} umber_record;

/* Opens the core on BACKEND, its faces FACES. Gives NULL, with the reason in WHY, where it cannot:
 * a face cannot be read, FreeType does not start, or memory runs out. */
umber *umber_open(umber_backend *backend, const umber_face *faces, int face_count, char *why, size_t why_size);
void umber_close(umber *g);

/* Draws text from now on in FACES, as umber_open's; every glyph and run kept goes. Gives 0, the
 * faces before kept, where one cannot be read. */
int umber_faces(umber *g, const umber_face *faces, int face_count);

/* Closes a backend, once the core and every target drawing with it are closed. */
void umber_backend_close(umber_backend *backend);

/* A target of W by H pixels the backend draws into and keeps, for reading back. Gives NULL, with
 * the reason in WHY, where it cannot be made. A window's target is the backend's own
 * (umber_vulkan.h's umber_window_target). */
umber_target *umber_offscreen_target(umber_backend *backend, int w, int h, char *why, size_t why_size);
/* An offscreen target for work no frame shown waits for. Its frames run on the backend's background
 * lane, with command buffers, fences and descriptor sets of their own, and on a queue of their own
 * where the device gives one (umber_background_apart): a frame drawn into any other target never
 * waits on a background frame's fence, unless it draws an image only a background frame has taken
 * up and that frame has not finished. Where the lanes share a queue, the GPU may run the frames
 * submitted after a background frame only once it has run, so a frame waiting for its own earlier
 * frames waits behind it: a caller that keeps its frames on time then draws nothing into a
 * background target while it draws them. A background frame runs after
 * the frames drawn before it into other targets, draws no text, and takes up only the images it
 * draws; the atlas's changes, the text's counts and the images' bytes stay for the next frame drawn
 * into another target, and umber_finish with no record never names it. */
umber_target *umber_background_target(umber_backend *backend, int w, int h, char *why, size_t why_size);
/* Whether BACKEND runs background targets' frames apart from every other frame on the GPU, on a
 * queue of their own, so a late one never holds up another frame. */
int umber_background_apart(umber_backend *backend);
/* Whether BACKEND's device was lost and no device could be opened again in its place. A backend
 * recovers from a loss itself, drawing on a device it opens again; once it cannot, every frame drawn
 * with it fails at once, its error saying why, and the caller draws another way, or opens another
 * backend once it has closed this one and everything drawing with it. */
int umber_backend_lost(umber_backend *backend);
/* Makes TARGET W by H pixels, waiting for nothing: its image goes once the frames that use it have
 * finished; a window's makes its swapchain again before its next frame, keeping the one before and
 * its present semaphores until the presents to them have finished. Gives 0 on failure. */
int umber_target_resize(umber_target *target, int w, int h);
void umber_target_size(const umber_target *target, int *w, int *h);
/* Has the next frame drawn into TARGET keep its pixels for umber_target_read. */
void umber_target_capture(umber_target *target);
/* The size of the frame TARGET kept, in *W and *H: the size it was drawn at, which a window's
 * target takes from its surface while drawing. Gives 0 where no frame drawn into it was kept. */
int umber_target_captured(const umber_target *target, int *w, int *h);
/* Whether the frame TARGET kept has finished, so umber_target_read gives it without waiting; it
 * waits for nothing itself. Gives 0 while it has not, and where no frame was kept. */
int umber_target_done(umber_target *target);
/* Whether a frame drawn into TARGET now would start at once, with no earlier frame of its lane to
 * wait for. Waits for nothing itself. */
int umber_target_ready(umber_target *target);
/* Waits for the kept frame and gives its pixels, width * height premultiplied RGBA, into RGBA of CAPACITY bytes.
 * Gives 0, writing nothing, where none is kept or it does not fit; a loss after an image it drew was replaced keeps none. */
int umber_target_read(umber_target *target, uint8_t *rgba, size_t capacity);
/* Lets TARGET go. An offscreen target's memory is freed once the frames drawn so far have finished,
 * without waiting for them; a window's target waits for its presents and the device, as its
 * swapchain must. */
void umber_target_close(umber_target *target);

/* Image REF (from 1), W by H straight RGBA pixels; made again where REF had one, so the next frame
 * drawn shows the pixels given last, whatever was given before it. Gives 0 on failure, and REF then
 * has no image. */
int umber_image(umber *g, uint32_t ref, int w, int h, const uint8_t *rgba);
int umber_has_image(const umber *g, uint32_t ref);
/* Lets image REF go: frames drawn from now on draw nothing for it, and its memory is freed once
 * the frames already drawn with it have finished. */
void umber_image_drop(umber *g, uint32_t ref);

/* What each frame's record holds beyond its spans and counts: umber_record_what flags; none at first. */
void umber_recording(umber *g, uint32_t what);

/* Deliberate faults in the lenses umber draws, for showing that whatever judges their quality
 * catches each one; they combine. */
typedef enum umber_fault {
    UMBER_FAULT_UNDITHERED = 1, /* the composite leaves out its dither: smooth gradients band */
    UMBER_FAULT_COARSE = 2,     /* averaging down four times further than the blur allows: hard edges go blocky */
    UMBER_FAULT_ALIASED = 4,    /* averaging down by one read a texel, without the tent: a moving backdrop shimmers */
    UMBER_FAULT_UNBLURRED = 8,  /* the blur left out: what lies beneath shows through sharp */
} umber_fault;

/* The faults the frames drawn from now on carry: umber_fault flags; none at first. */
void umber_faults(umber *g, uint32_t faults);

/* Readies FRAME so that drawing it first costs what drawing it again does: shapes and rasterises
 * its text, and with a backend draws it once into an offscreen target of its own, out of sight, and
 * waits for it, so its glyphs and images are uploaded and every texture it reads has been read once,
 * then makes its lenses' textures in every slot of the frames in flight that holds no unfinished
 * frame. A cold first frame need not show. What it shaped and drew stays out of the next frame's
 * record; what layout measured before it stays in. Gives 0 on failure. */
int umber_prepare(umber *g, const umber_frame *frame);

/* Draws FRAME into TARGET and gives its record in RECORD, or NULL. Gives 0 on failure, with the
 * reason in umber_error. Drawing waits for the frame of TARGET's lane drawn as many frames before as
 * the lane keeps in flight, where it has not finished (umber_target_ready), and for no other. */
int umber_draw(umber *g, umber_target *target, const umber_frame *frame, umber_record *record);

/* Waits for the GPU work of the frame RECORD was drawn with and fills in its wait and its GPU times;
 * with RECORD NULL, the frame drawn last into a window or offscreen target and the record it was
 * drawn with, and nothing where none has been drawn. A background target's frames are finished by
 * umber_target_done and umber_target_read alone, whatever is drawn between. Frames drawn after it
 * leave it its own: a frame's times stay until as many frames after it as the backend keeps in
 * flight have been drawn, and are left out after that. Gives 0 on failure. */
int umber_finish(umber *g, umber_record *record);

/* A text's extent as it draws: a line's from its first pixel to its last, the leftmost of the pen's
 * start and any glyph's ink to the rightmost of the pen's end, floored, and any glyph's ink. */
typedef struct umber_extent {
    float width;        /* the widest line's, in pixels */
    float line;         /* a line's height, the face's of the family measured in at the size and weight */
    uint32_t lines;     /* the lines it is broken into */
    uint32_t breaks;    /* how many lines start after the first: each one's first byte goes into BREAKS */
} umber_extent;

/* TEXT measured at SIZE pixels and WEIGHT in FAMILY as umber_draw draws it, with the same runs and
 * faces, synthetic bold, shaping, kept runs and rounding: a text command as wide as its width draws
 * within its box. A line breaks at each line break and, where WRAP is above 0, after the spaces
 * before the first word that would take it past WRAP pixels, a line holding one word at least; the
 * line's spaces at its break are no part of it. As many breaks as CAPACITY go into BREAKS. Needs no
 * backend: a core opened with none measures. */
umber_extent umber_measure(umber *g, const char *text, uint32_t length, float size, int weight, uint32_t family, float wrap,
                           uint32_t *breaks, uint32_t capacity);

/* An overlay: drawn over a frame after the frame's commands, in the same frame, with umber's own commands,
 * by code outside umber (an extension). DRAW is called for each frame drawn into a window or offscreen
 * target, after the frame's commands are taken in and before its passes are planned, never for a background
 * target's frames or umber_prepare's. Where the glyph atlas fills and the frame is taken in again, its rows
 * made anew, DRAW is called again, and the commands of its last call draw. It reads VIEW and gives its
 * commands through SINK; VIEW and SINK are valid for the call alone.
 *
 * VIEW's RECORD is this frame's record as far as it is made: its counts, its element rows (each element's
 * commands, instances, glyphs, pixels, box and CPU time) and its lens rows, where umber_recording asks for
 * rows; it has no GPU times, spans or text counts yet. A frame's GPU times exist only once the GPU has run
 * it, after it is presented, so VIEW's FINISHED is the newest frame's whole record whose GPU times have come:
 * an earlier frame, or NULL where none has finished since the overlay was set. umber waits for no frame to
 * find it but one the frame's drawing would wait for all the same (DEVELOPMENT.md, Overlays). What an overlay draws of an element's box is this frame's; what it
 * draws of a GPU time is FINISHED's, of the frame FINISHED names. */
typedef struct umber_overlay_view {
    const umber_frame *frame;
    const umber_record *record;
    const umber_record *finished;
    int width, height;              /* the target's pixels */
} umber_overlay_view;

typedef struct umber_overlay_sink umber_overlay_sink;
typedef void (*umber_overlay_draw)(void *data, const umber_overlay_view *view, umber_overlay_sink *sink);

/* Draws DRAW with DATA over each frame from now on; DRAW NULL for none. With none, a frame costs, draws and
 * records exactly what it would were there no overlays at all, and umber keeps nothing for one. One overlay
 * at a time: an application drawing several calls each from its own. Gives 0, with none set and the reason
 * in umber_error, where there is no memory for the records it keeps to find FINISHED among. */
int umber_overlay(umber *g, umber_overlay_draw draw, void *data);

/* A command drawn after those given before it, zeroed, its CLIP naming one of umber_overlay_clip's; NULL
 * where there is no memory for it, and the frame then fails. A fill, gradient, border, arc, shadow, text or
 * image; a lens or a punch draws nothing. Its element is not the frame's: it has no row. */
umber_command *umber_overlay_command(umber_overlay_sink *sink);
/* The clip rectangle W by H at X, Y, as a command over the frame names it; 0 where there is no room for it,
 * and the frame then fails. */
uint16_t umber_overlay_clip(umber_overlay_sink *sink, int32_t x, int32_t y, int32_t w, int32_t h);
/* LENGTH bytes of TEXT kept for the frame, for a text command to name; NULL where there is no memory. */
const char *umber_overlay_text(umber_overlay_sink *sink, const char *text, uint32_t length);

/* Writes RECORD as one line of JSON, with no line break, into OUT. Gives the length it would take. */
size_t umber_record_json(const umber_record *record, char *out, size_t capacity);

const char *umber_error(const umber *g);

#ifdef __cplusplus
}
#endif

#endif
