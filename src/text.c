#define _POSIX_C_SOURCE 200809L
#include "text.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_TABLES_H
#include <hb-ft.h>
#include <hb.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    MAX_FACES = UMBER_MAX_FACES,
    MAX_SIZED = 256,       /* faces opened at a size */
    GLYPH_SLOTS = 1 << 15, /* the atlas's table, a power of two */
    RUN_SLOTS = 1 << 13,   /* the shaped runs' table */
    RUN_GLYPHS = 1 << 20,  /* glyphs the shaped runs hold together */
    BOLD = 600,
    PAD = 1,               /* clear pixels around each glyph in the atlas */
};

typedef struct face {
    FT_Face base;          /* unsized, for its characters */
    char *path;
    void *data;
    size_t size;
    long index;
    int weight, family, group;
    bool scalable, colour;
} face;

/* A face at a size in pixels. */
typedef struct sized {
    int face, px;
    FT_Face ft;
    hb_font_t *hb;
    float scale;           /* drawn at this many times its raster: 1, but for a strike more than twice as tall as family 0's line */
    bool embolden;         /* drawn as a synthetic bold */
    int bold;              /* how far a synthetic bold smears each glyph rightward and widens its advance, in
                            * pixels: a tenth of its pixels per em, as SDL_ttf emboldens; 0 for a face drawn at
                            * its own weight */
    int ascent, height;
} sized;

typedef struct glyph {
    uint64_t key;          /* sized << 32 | glyph + 1; 0 for empty */
    int16_t x, y, w, h;    /* in the atlas */
    int16_t left, top;     /* from the pen and the baseline, in pixels as drawn */
    bool colour;
} glyph;

typedef struct shaped {
    uint64_t hash;         /* 0 for empty */
    int sized;
    uint32_t first, count; /* in the runs' glyph pool */
    float advance;         /* how far it moves the pen, in pixels as drawn, unrounded */
} shaped;

typedef struct run_glyph {
    uint32_t id;
    float x, y;            /* offset from the run's pen, in pixels */
    int16_t left, width;   /* its ink across, from its pen floored, in pixels as drawn */
} run_glyph;

struct umber_text {
    FT_Library ft;
    face faces[MAX_FACES];
    int face_count, family_count;
    /* the families that have a face, in ascending order, each with its faces: family named[k]'s are
     * by_family[first_of[k]] to by_family[first_of[k + 1]] */
    int named[MAX_FACES], first_of[MAX_FACES + 1], by_family[MAX_FACES];
    int named_count;
    sized sized[MAX_SIZED];
    int sized_count;
    glyph *glyphs;
    uint32_t glyph_count;
    uint8_t *atlas;
    int shelf_x, shelf_y, shelf_h;
    int32_t dirty[4];      /* x0, y0, x1, y1; x1 <= x0 for none */
    shaped *runs;
    uint32_t run_count;
    struct run *split;     /* the runs of the text being measured or placed, grown as a text needs */
    int split_capacity;
    run_glyph *pool;
    uint32_t pool_used, pool_capacity;
    hb_buffer_t *buffer;
    uint32_t atlas_emptied;
    char error[256];       /* why a face could not be sized, a run shaped or a glyph rendered, or empty */
    bool measuring;        /* shaping for umber_text_measure, whose counts are its own */
    uint32_t hits, misses, evictions, shaped, run_hits, shaped_glyphs, drawn;
    uint32_t measured, measure_shaped, measure_hits;
};

static int distance(int weight, int has) {
    int d = has - weight;
    if (weight > 500) return d >= 0 ? d : 1000 - d;
    if (weight < 400) return d <= 0 ? -d : 1000 + d;
    if (has >= 400 && has <= 500) return d < 0 ? -d : d;
    return has < 400 ? 100 + (400 - has) : 1000 + has;
}

umber_text *umber_text_open(const umber_face *faces, int count, char *why, size_t why_size) {
    umber_text *t = calloc(1, sizeof *t);
    FT_Error started = t != NULL ? FT_Init_FreeType(&t->ft) : 0;
    if (t == NULL || started != 0) {
        snprintf(why, why_size, t == NULL ? "no memory for text" : "FreeType did not start: FreeType error %d", started);
        free(t);
        return NULL;
    }
    if (count > MAX_FACES) {
        snprintf(why, why_size, "%d faces given, and a core holds at most %d", count, MAX_FACES);
        umber_text_close(t);
        return NULL;
    }
    for (int i = 0; i < count; i++) {
        face *f = &t->faces[t->face_count];
        FT_Error e;
        f->index = faces[i].index;
        if ((faces[i].data != NULL ? (f->data = malloc(faces[i].size ? faces[i].size : 1)) == NULL
                                   : faces[i].path == NULL || (f->path = strdup(faces[i].path)) == NULL)) {
            snprintf(why, why_size, "face %d (%s): %s", i, faces[i].path != NULL ? faces[i].path : "bytes",
                     faces[i].data == NULL && faces[i].path == NULL ? "neither bytes nor a path" : "no memory");
            umber_text_close(t);
            return NULL;
        }
        if (faces[i].data != NULL) {
            memcpy(f->data, faces[i].data, faces[i].size);
            f->size = faces[i].size;
            e = FT_New_Memory_Face(t->ft, f->data, (FT_Long)f->size, f->index, &f->base);
        } else {
            e = FT_New_Face(t->ft, f->path, f->index, &f->base);
        }
        if (e != 0) {
            snprintf(why, why_size, "face %d (%s) did not open: FreeType error %d", i,
                     faces[i].path != NULL ? faces[i].path : "bytes", e);
            free(f->data);
            free(f->path);
            umber_text_close(t);
            return NULL;
        }
        f->family = faces[i].family;
        f->group = faces[i].group;
        f->weight = faces[i].weight;
        if (f->weight == 0) {
            TT_OS2 *os2 = FT_Get_Sfnt_Table(f->base, FT_SFNT_OS2);
            f->weight = os2 != NULL && os2->usWeightClass > 0 ? os2->usWeightClass : 400;
        }
        f->scalable = FT_IS_SCALABLE(f->base);
        f->colour = FT_HAS_COLOR(f->base);
        t->family_count = f->family + 1 > t->family_count ? f->family + 1 : t->family_count;
        t->face_count++;
    }
    /* the faces by family, each family's in the order given */
    for (int i = 0; i < t->face_count; i++) {
        int at = i;
        while (at > 0 && t->faces[t->by_family[at - 1]].family > t->faces[i].family) {
            t->by_family[at] = t->by_family[at - 1];
            at--;
        }
        t->by_family[at] = i;
    }
    for (int i = 0; i < t->face_count; i++) {
        int family = t->faces[t->by_family[i]].family;
        if (t->named_count == 0 || t->named[t->named_count - 1] != family) {
            t->first_of[t->named_count] = i;
            t->named[t->named_count++] = family;
        }
    }
    t->first_of[t->named_count] = t->face_count;
    t->glyphs = calloc(GLYPH_SLOTS, sizeof *t->glyphs);
    t->atlas = calloc((size_t)UMBER_ATLAS_SIDE * UMBER_ATLAS_SIDE, 4);
    t->runs = calloc(RUN_SLOTS, sizeof *t->runs);
    t->pool = calloc(RUN_GLYPHS, sizeof *t->pool);
    t->pool_capacity = RUN_GLYPHS;
    t->buffer = hb_buffer_create();
    if (t->glyphs == NULL || t->atlas == NULL || t->runs == NULL || t->pool == NULL || !hb_buffer_allocation_successful(t->buffer)) {
        snprintf(why, why_size, "no memory for text");
        umber_text_close(t);
        return NULL;
    }
    return t;
}

void umber_text_close(umber_text *t) {
    if (t == NULL) return;
    for (int i = 0; i < t->sized_count; i++) {
        hb_font_destroy(t->sized[i].hb);
        FT_Done_Face(t->sized[i].ft);
    }
    for (int i = 0; i < t->face_count; i++) {
        FT_Done_Face(t->faces[i].base);
        free(t->faces[i].data);
        free(t->faces[i].path);
    }
    if (t->buffer != NULL) hb_buffer_destroy(t->buffer);
    FT_Done_FreeType(t->ft);
    free(t->glyphs);
    free(t->atlas);
    free(t->runs);
    free(t->split);
    free(t->pool);
    free(t);
}

/* Whether FreeType's E, from WHAT, failed: the first failure is kept as t->error, with its cause. */
static bool freetype_failed(umber_text *t, FT_Error e, const char *what) {
    if (e == 0) return false;
    const char *said = FT_Error_String(e);
    if (t->error[0] == '\0')
        snprintf(t->error, sizeof t->error, "%s: FreeType error %d%s%s%s", what, e, said ? " (" : "", said ? said : "", said ? ")" : "");
    return true;
}

/* Where FAMILY is, or would be, among the families that have a face. */
static int named_at(const umber_text *t, int family) {
    int lo = 0, hi = t->named_count;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (t->named[mid] < family) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

/* The face of the K'th family that has one nearest WEIGHT. */
static int face_of_named(const umber_text *t, int k, int weight) {
    int best = t->by_family[t->first_of[k]];
    for (int j = t->first_of[k] + 1; j < t->first_of[k + 1]; j++) {
        int i = t->by_family[j];
        if (distance(weight, t->faces[i].weight) < distance(weight, t->faces[best].weight)) best = i;
    }
    return best;
}

/* The face of FAMILY nearest WEIGHT, or -1. */
static int face_for(const umber_text *t, int family, int weight) {
    int k = named_at(t, family);
    return k < t->named_count && t->named[k] == family ? face_of_named(t, k, weight) : -1;
}

/* The face whose line places a text's baseline: its family's nearest WEIGHT, family 0's where its
 * family has none. */
static int line_face(const umber_text *t, uint32_t family, int weight) {
    int fi = family < (uint32_t)t->family_count ? face_for(t, (int)family, weight) : -1;
    return fi >= 0 ? fi : face_for(t, 0, weight);
}

static void empty_atlas(umber_text *t);

static void empty_runs(umber_text *t) {
    memset(t->runs, 0, RUN_SLOTS * sizeof *t->runs);
    t->run_count = 0;
    t->pool_used = 0;
}

/* Every sized face closed, with the runs and glyphs keyed by their places. */
static void empty_sized(umber_text *t) {
    for (int i = 0; i < t->sized_count; i++) {
        hb_font_destroy(t->sized[i].hb);
        FT_Done_Face(t->sized[i].ft);
    }
    t->sized_count = 0;
    empty_runs(t);
    empty_atlas(t);
}

/* Face FI at PX pixels for WEIGHT, emboldened where WEIGHT is bold and the face is not, opened when
 * first asked for. */
static sized *sized_for(umber_text *t, int fi, int px, int weight) {
    bool embolden = weight >= BOLD && t->faces[fi].weight < BOLD;
    for (int i = 0; i < t->sized_count; i++) {
        if (t->sized[i].face == fi && t->sized[i].px == px && t->sized[i].embolden == embolden) {
            return &t->sized[i];
        }
    }
    face *f = &t->faces[fi];
    int needs = f->family > 0 && !f->scalable ? 2 : 1;  /* a strike opens its line's face below */
    if (t->sized_count + needs > MAX_SIZED) empty_sized(t);
    int at = t->sized_count;
    sized *s = &t->sized[at];
    *s = (sized){.face = fi, .px = px, .scale = 1, .embolden = embolden};
    /* a face of its own for each size, so sizes keep their own glyph slots and metrics */
    char what[160];
    snprintf(what, sizeof what, "face %d (%.100s) at %d pixels", fi, f->path != NULL ? f->path : "bytes", px);
    FT_Error e = f->data != NULL ? FT_New_Memory_Face(t->ft, f->data, (FT_Long)f->size, f->index, &s->ft)
                                 : FT_New_Face(t->ft, f->path, f->index, &s->ft);
    if (freetype_failed(t, e, what)) return NULL;
    /* the size is set before its metrics are read */
    if (f->scalable) {
        if (freetype_failed(t, FT_Set_Pixel_Sizes(s->ft, 0, (FT_UInt)px), what)) {
            FT_Done_Face(s->ft);
            return NULL;
        }
        FT_Size_Metrics *m = &s->ft->size->metrics;
        s->ascent = (int)((FT_MulFix(s->ft->ascender, m->y_scale) + 63) >> 6);
        s->height = (int)((FT_MulFix(s->ft->ascender - s->ft->descender, m->y_scale) + 63) >> 6);
    } else {
        int best = 0;
        for (int i = 1; i < s->ft->num_fixed_sizes; i++) {
            if (abs(s->ft->available_sizes[i].height - px) < abs(s->ft->available_sizes[best].height - px)) best = i;
        }
        if (s->ft->num_fixed_sizes < 1 || freetype_failed(t, FT_Select_Size(s->ft, best), what)) {
            if (t->error[0] == '\0') snprintf(t->error, sizeof t->error, "%s: the face has neither outlines nor sizes", what);
            FT_Done_Face(s->ft);
            return NULL;
        }
        s->ascent = (int)((s->ft->size->metrics.ascender + 63) >> 6);
        s->height = (int)((s->ft->size->metrics.ascender - s->ft->size->metrics.descender + 63) >> 6);
    }
    s->bold = embolden ? s->ft->size->metrics.y_ppem / 10 : 0;
    s->hb = hb_ft_font_create_referenced(s->ft);
    if (s->hb == hb_font_get_empty()) {
        /* HarfBuzz gives its empty font where it cannot make one; the face's own reference goes */
        FT_Done_Face(s->ft);
        if (t->error[0] == '\0') snprintf(t->error, sizeof t->error, "%s: no memory for its HarfBuzz font", what);
        return NULL;
    }
    hb_ft_font_set_load_flags(s->hb, FT_LOAD_TARGET_LIGHT | (f->colour ? FT_LOAD_COLOR : 0));
    t->sized_count++;
    if (f->family > 0 && !f->scalable) {
        /* opening family 0's face may add its own entry after this one's */
        int main_face = face_for(t, 0, weight);
        sized *line = main_face >= 0 ? sized_for(t, main_face, px, weight) : NULL;
        s = &t->sized[at];
        if (line != NULL && s->height > 2 * line->height) {
            s->scale = (float)line->height / (float)s->height;
        }
    }
    return &t->sized[at];
}

static uint32_t step_utf8(const char **p, const char *end) {
    const uint8_t *s = (const uint8_t *)*p;
    uint32_t c = s[0];
    int n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
    if ((const char *)s + n > end) n = 1;
    if (n == 2) c = (c & 0x1f) << 6 | (s[1] & 0x3f);
    else if (n == 3) c = (c & 0x0f) << 12 | (s[1] & 0x3f) << 6 | (s[2] & 0x3f);
    else if (n == 4) c = (c & 0x07) << 18 | (s[1] & 0x3f) << 12 | (s[2] & 0x3f) << 6 | (s[3] & 0x3f);
    *p += n;
    return c;
}

/* Whether FAMILY's face nearest WEIGHT holds CP. */
static bool holds(const umber_text *t, int family, uint32_t cp, int weight) {
    int i = face_for(t, family, weight);
    return i >= 0 && FT_Get_Char_Index(t->faces[i].base, cp) != 0;
}

/* The family CP draws from in a text of family FIRST, after a character drawn from family BEFORE (-1
 * for none): FIRST where it holds CP; else BEFORE where it holds CP, so a script's punctuation more
 * than one family holds stays in the family of the text around it; else the first family after
 * FIRST, in its group, holding CP, a colour face first where EMOJI asks for one; FIRST where none does. */
static int family_for(const umber_text *t, uint32_t cp, uint32_t first, int before, int weight, bool emoji) {
    int k = named_at(t, (int)first);
    if (k == t->named_count || t->named[k] != (int)first) return (int)first;
    int group = t->faces[t->by_family[t->first_of[k]]].group;
    if (emoji) {
        for (int j = k; j < t->named_count; j++) {
            int i = face_of_named(t, j, weight);
            if (t->faces[i].group == group && t->faces[i].colour && FT_Get_Char_Index(t->faces[i].base, cp) != 0) return t->named[j];
        }
    }
    if (holds(t, (int)first, cp, weight)) return (int)first;
    if (before >= 0 && holds(t, before, cp, weight)) return before;
    for (int j = k + 1; j < t->named_count; j++) {
        int i = face_of_named(t, j, weight);
        if (t->faces[i].group == group && FT_Get_Char_Index(t->faces[i].base, cp) != 0) return t->named[j];
    }
    return (int)first;
}

/* A run: characters of one family and of scripts shaped alike, shaped together. */
typedef struct run {
    int family;
    hb_script_t script;    /* its first character's of a script of its own, HB_SCRIPT_INVALID for none */
    const char *chars;
    uint32_t length;
} run;

/* Whether characters of SCRIPT take the script of the characters around them. */
static bool shared_script(hb_script_t script) {
    return script == HB_SCRIPT_COMMON || script == HB_SCRIPT_INHERITED || script == HB_SCRIPT_UNKNOWN;
}

/* Whether a run of SCRIPT takes characters of SCRIPT2 in its face: the same script, or Latin, Greek
 * and Cyrillic, which HarfBuzz shapes alike, left to right in its default shaper. */
static bool same_shaping(hb_script_t script, hb_script_t script2) {
    bool alphabet = script == HB_SCRIPT_LATIN || script == HB_SCRIPT_GREEK || script == HB_SCRIPT_CYRILLIC;
    bool alphabet2 = script2 == HB_SCRIPT_LATIN || script2 == HB_SCRIPT_GREEK || script2 == HB_SCRIPT_CYRILLIC;
    return script == script2 || (alphabet && alphabet2);
}

/* TEXT of family FIRST in runs, into t->split, grown as the text needs: a run ends where the next
 * character draws from another family or is of a script shaped otherwise. A character of the
 * inherited script (a combining mark, a joiner or a variation selector) draws from the family of the
 * character before it where that family holds it, so a cluster is shaped whole in one face; a
 * presentation selector goes with the character before it. Characters of no script of their own take
 * the script of the run they are in. Gives how many runs, or -1, why in t->error, where there is no
 * memory for them. */
static int runs_of(umber_text *t, const char *text, uint32_t length, uint32_t first, int weight) {
    hb_unicode_funcs_t *unicode = hb_unicode_funcs_get_default();
    run *out = t->split;
    int n = 0;
    const char *p = text, *end = text + length;
    while (p < end) {
        const char *start = p;
        uint32_t cp = step_utf8(&p, end);
        const char *next = p;
        uint32_t selector = p < end ? step_utf8(&next, end) : 0;
        hb_script_t script = hb_unicode_script(unicode, cp);
        int before = n > 0 ? out[n - 1].family : -1;
        int family = script == HB_SCRIPT_INHERITED && before >= 0 && selector != 0xFE0F && holds(t, before, cp, weight)
                         ? before
                         : family_for(t, cp, first, before, weight, selector == 0xFE0F);
        if (selector == 0xFE0F || selector == 0xFE0E) p = next;
        run *last = n > 0 ? &out[n - 1] : NULL;
        bool joins = last != NULL && last->family == family &&
                     (shared_script(script) || last->script == HB_SCRIPT_INVALID || same_shaping(last->script, script));
        if (joins) {
            last->length += (uint32_t)(p - start);
            if (last->script == HB_SCRIPT_INVALID && !shared_script(script)) last->script = script;
            continue;
        }
        if (n == t->split_capacity) {
            int more = n > 0 ? 2 * n : 64;
            run *grown = realloc(t->split, (size_t)more * sizeof *grown);
            if (grown == NULL) {
                snprintf(t->error, sizeof t->error, "no memory for a text's %d runs", more);
                return -1;
            }
            t->split = out = grown, t->split_capacity = more;
        }
        out[n++] = (run){family, shared_script(script) ? HB_SCRIPT_INVALID : script, start, (uint32_t)(p - start)};
    }
    return n;
}

/* Glyph ID's ink across in S as it is rasterised: its left edge from its pen floored and its width,
 * in pixels as drawn; a synthetic bold's smear widens it. A glyph whose raster has no size takes its
 * outline's box, as SDL_ttf measures it. */
static void ink_of(umber_text *t, sized *s, uint32_t id, int *left, int *width) {
    *left = *width = 0;
    FT_Int32 flags = FT_LOAD_TARGET_LIGHT | (t->faces[s->face].colour ? FT_LOAD_COLOR : 0);
    if (!freetype_failed(t, FT_Load_Glyph(s->ft, id, flags), "loading a glyph to measure it")) {
        /* FreeType gives an outline's raster its size as it loads it */
        FT_GlyphSlot slot = s->ft->glyph;
        int l = slot->bitmap_left, w = (int)slot->bitmap.width;
        if (l == 0 && w == 0 && slot->bitmap_top == 0 && slot->bitmap.rows == 0) {
            l = (int)(slot->metrics.horiBearingX >> 6);
            w = (int)((slot->metrics.horiBearingX + slot->metrics.width + 63) >> 6) - l;
        }
        *left = (int)lroundf((float)l * s->scale);
        *width = (int)lroundf((float)w * s->scale);
    }
    *width += s->bold;
}

static uint64_t hash_run(const char *chars, uint32_t length, int sized) {
    uint64_t h = 1469598103934665603ULL ^ (uint64_t)sized << 40;
    for (uint32_t i = 0; i < length; i++) h = (h ^ (uint8_t)chars[i]) * 1099511628211ULL;
    return h == 0 ? 1 : h;
}

/* RUN shaped in S, kept across frames. */
static const shaped *shape(umber_text *t, sized *s, const run *r) {
    int si = (int)(s - t->sized);
    uint64_t h = hash_run(r->chars, r->length, si);
    uint32_t i = (uint32_t)h & (RUN_SLOTS - 1);
    for (;; i = (i + 1) & (RUN_SLOTS - 1)) {
        if (t->runs[i].hash == 0) break;
        if (t->runs[i].hash == h && t->runs[i].sized == si) {
            if (t->measuring) t->measure_hits++;
            else t->run_hits++;
            return &t->runs[i];
        }
    }
    hb_buffer_clear_contents(t->buffer);
    hb_buffer_add_utf8(t->buffer, r->chars, (int)r->length, 0, (int)r->length);
    /* the run's script, its direction, and no language, so a face's default forms draw whatever the
     * process's locale */
    hb_direction_t direction = hb_script_get_horizontal_direction(r->script);
    hb_buffer_set_script(t->buffer, r->script);
    hb_buffer_set_direction(t->buffer, direction == HB_DIRECTION_INVALID ? HB_DIRECTION_LTR : direction);
    hb_shape(s->hb, t->buffer, NULL, 0);
    if (!hb_buffer_allocation_successful(t->buffer)) {
        snprintf(t->error, sizeof t->error, "shaping a run: no memory");
        return NULL;
    }
    unsigned n = 0;
    hb_glyph_info_t *info = hb_buffer_get_glyph_infos(t->buffer, &n);
    hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(t->buffer, NULL);
    if (t->run_count >= RUN_SLOTS / 2 || t->pool_used + n > t->pool_capacity) {
        empty_runs(t);
        i = (uint32_t)h & (RUN_SLOTS - 1);
    }
    if (n > t->pool_capacity) {
        run_glyph *grown = realloc(t->pool, (size_t)n * sizeof *grown);
        if (grown == NULL) {
            snprintf(t->error, sizeof t->error, "no memory for a run of %u glyphs", n);
            return NULL;
        }
        t->pool = grown;
        t->pool_capacity = n;
    }
    shaped *k = &t->runs[i];
    *k = (shaped){h, si, t->pool_used, n, 0};
    float pen = 0;
    for (unsigned g = 0; g < n; g++) {
        int left = 0, width = 0;
        ink_of(t, s, info[g].codepoint, &left, &width);
        t->pool[t->pool_used + g] = (run_glyph){info[g].codepoint, (pen + pos[g].x_offset / 64.0f) * s->scale,
                                                 -pos[g].y_offset / 64.0f * s->scale, (int16_t)left, (int16_t)width};
        pen += pos[g].x_advance / 64.0f + (float)s->bold;
    }
    /* a run measured without one of its glyphs is not kept */
    if (t->error[0] != '\0') {
        k->hash = 0;
        return NULL;
    }
    k->advance = pen * s->scale;
    t->pool_used += n;
    t->run_count++;
    if (t->measuring) {
        t->measure_shaped++;
    } else {
        t->shaped++;
        t->shaped_glyphs += n;
    }
    return k;
}

static void empty_atlas(umber_text *t) {
    uint32_t live = 0;
    for (uint32_t i = 0; i < GLYPH_SLOTS; i++) live += t->glyphs[i].key != 0;
    t->evictions += live;
    t->atlas_emptied++;
    memset(t->glyphs, 0, GLYPH_SLOTS * sizeof *t->glyphs);
    memset(t->atlas, 0, (size_t)UMBER_ATLAS_SIDE * UMBER_ATLAS_SIDE * 4);
    t->glyph_count = 0;
    t->shelf_x = t->shelf_y = t->shelf_h = 0;
    t->dirty[0] = t->dirty[1] = 0;
    t->dirty[2] = t->dirty[3] = UMBER_ATLAS_SIDE;
}

static void mark(umber_text *t, int x, int y, int w, int h) {
    if (t->dirty[2] <= t->dirty[0]) {
        t->dirty[0] = x, t->dirty[1] = y, t->dirty[2] = x + w, t->dirty[3] = y + h;
        return;
    }
    t->dirty[0] = x < t->dirty[0] ? x : t->dirty[0];
    t->dirty[1] = y < t->dirty[1] ? y : t->dirty[1];
    t->dirty[2] = x + w > t->dirty[2] ? x + w : t->dirty[2];
    t->dirty[3] = y + h > t->dirty[3] ? y + h : t->dirty[3];
}

/* Room for W by H in the atlas, on its shelves; false when it is full. */
static bool room(umber_text *t, int w, int h, int *x, int *y) {
    if (t->shelf_x + w + PAD > UMBER_ATLAS_SIDE) {
        t->shelf_y += t->shelf_h + PAD;
        t->shelf_x = 0;
        t->shelf_h = 0;
    }
    if (t->shelf_y + h + PAD > UMBER_ATLAS_SIDE || w + PAD > UMBER_ATLAS_SIDE) return false;
    *x = t->shelf_x + PAD;
    *y = t->shelf_y + PAD;
    t->shelf_x += w + PAD;
    t->shelf_h = h > t->shelf_h ? h : t->shelf_h;
    return true;
}

/* Glyph ID of S in the atlas, rasterised when it is not; NULL where it has no pixels, and FULL set
 * where the atlas had to be emptied. */
static const glyph *glyph_of(umber_text *t, sized *s, uint32_t id, bool *full) {
    uint64_t key = (uint64_t)(s - t->sized) << 32 | (uint64_t)(id + 1);
    uint32_t i = (uint32_t)((key * 0x9E3779B97F4A7C15ULL) >> 49) & (GLYPH_SLOTS - 1);
    for (;; i = (i + 1) & (GLYPH_SLOTS - 1)) {
        if (t->glyphs[i].key == key) {
            t->hits++;
            return t->glyphs[i].w > 0 ? &t->glyphs[i] : NULL;
        }
        if (t->glyphs[i].key == 0) break;
    }
    t->misses++;
    face *f = &t->faces[s->face];
    FT_Int32 flags = FT_LOAD_TARGET_LIGHT | (f->colour ? FT_LOAD_COLOR : 0);
    if (freetype_failed(t, FT_Load_Glyph(s->ft, id, flags), "loading a glyph") ||
        freetype_failed(t, FT_Render_Glyph(s->ft->glyph, FT_RENDER_MODE_NORMAL), "rendering a glyph"))
        return NULL;
    FT_Bitmap *b = &s->ft->glyph->bitmap;
    int sw = (int)b->width, sh = (int)b->rows;
    glyph g = {.key = key, .left = (int16_t)lroundf(s->ft->glyph->bitmap_left * s->scale),
               .top = (int16_t)lroundf(s->ft->glyph->bitmap_top * s->scale),
               .colour = b->pixel_mode == FT_PIXEL_MODE_BGRA};
    /* a synthetic bold's coverage is smeared rightward over columns of its own */
    int smear = g.colour || sw == 0 ? 0 : s->bold;
    int w = (int)lroundf(sw * s->scale) + smear, h = (int)lroundf(sh * s->scale);
    if (w > 0 && h > 0) {
        int x, y;
        if (t->glyph_count >= GLYPH_SLOTS / 2 || !room(t, w, h, &x, &y)) {
            empty_atlas(t);
            *full = true;
            return NULL;
        }
        g.x = (int16_t)x, g.y = (int16_t)y, g.w = (int16_t)w, g.h = (int16_t)h;
        for (int r = 0; r < h; r++) {
            uint8_t *out = t->atlas + ((size_t)(y + r) * UMBER_ATLAS_SIDE + (size_t)x) * 4;
            for (int c = 0; c < w - smear; c++, out += 4) {
                /* a scaled strike is read by a box over the source pixels it covers */
                int x0 = (int)(c / s->scale), x1 = (int)((c + 1) / s->scale), y0 = (int)(r / s->scale), y1 = (int)((r + 1) / s->scale);
                x1 = x1 > x0 ? x1 : x0 + 1, y1 = y1 > y0 ? y1 : y0 + 1;
                x1 = x1 < sw ? x1 : sw, y1 = y1 < sh ? y1 : sh;
                uint32_t sum[4] = {0, 0, 0, 0}, n = 0;
                for (int yy = y0; yy < y1; yy++) {
                    for (int xx = x0; xx < x1; xx++, n++) {
                        const uint8_t *in = b->buffer + (size_t)yy * (size_t)b->pitch;
                        if (g.colour) {
                            sum[0] += in[4 * xx + 2], sum[1] += in[4 * xx + 1], sum[2] += in[4 * xx], sum[3] += in[4 * xx + 3];
                        } else {
                            sum[0] += 255, sum[1] += 255, sum[2] += 255, sum[3] += in[xx];
                        }
                    }
                }
                for (int k = 0; k < 4; k++) out[k] = (uint8_t)(n > 0 ? (sum[k] + n / 2) / n : 0);
            }
            /* each pass adds every column's coverage to the one right of it, held to full, as SDL_ttf
             * emboldens a glyph */
            uint8_t *row = t->atlas + ((size_t)(y + r) * UMBER_ATLAS_SIDE + (size_t)x) * 4;
            for (int c = w - smear; c < w; c++) row[4 * c] = row[4 * c + 1] = row[4 * c + 2] = 255;
            for (int pass = 0; pass < smear; pass++) {
                for (int c = w - 1; c > 0; c--) {
                    int a = row[4 * c + 3] + row[4 * (c - 1) + 3];
                    row[4 * c + 3] = (uint8_t)(a > 255 ? 255 : a);
                }
            }
        }
        mark(t, x, y, w, h);
        t->glyph_count++;
    }
    t->glyphs[i] = g;
    return g.w > 0 ? &t->glyphs[i] : NULL;
}

/* A line's extent: from its first pixel, the leftmost of the pen's start and any glyph's ink, to
 * its last, the rightmost of the pen's end floored and any glyph's ink, from the pen's start. */
typedef struct extent {
    int left, right;
} extent;

static void reach(extent *e, int from, int width) {
    e->left = from < e->left ? from : e->left;
    e->right = from + width > e->right ? from + width : e->right;
}

/* TEXT on one line from pen 0: the pen carried across its runs unrounded, so a glyph lies where it
 * would were every glyph before it in its own face. */
static extent line_extent(umber_text *t, const char *text, uint32_t length, int px, int weight, uint32_t family) {
    int n = runs_of(t, text, length, family, weight);
    const run *runs = t->split;
    extent e = {0, 0};
    float pen = 0;
    for (int r = 0; r < n; r++) {
        int fi = face_for(t, runs[r].family, weight);
        sized *s = fi >= 0 ? sized_for(t, fi, px, weight) : NULL;
        if (s == NULL) continue;
        const shaped *k = shape(t, s, &runs[r]);
        if (k == NULL) break;
        for (uint32_t gi = 0; gi < k->count; gi++) {
            const run_glyph *rg = &t->pool[k->first + gi];
            reach(&e, (int)floorf(pen + rg->x) + rg->left, rg->width);
        }
        pen += k->advance;
    }
    reach(&e, (int)floorf(pen), 0);
    return e;
}

static uint32_t skip_spaces(const char *text, uint32_t i, uint32_t end) {
    while (i < end && text[i] == ' ') i++;
    return i;
}

static uint32_t word_end(const char *text, uint32_t i, uint32_t end) {
    while (i < end && text[i] != ' ') i++;
    return i;
}

umber_extent umber_text_measure(umber_text *t, const char *text, uint32_t length, int px, int weight, uint32_t family,
                                float wrap, uint32_t *breaks, uint32_t capacity) {
    t->measuring = true;
    t->measured++;
    umber_extent out = {0};
    int main_face = line_face(t, family, weight);
    sized *line = main_face >= 0 ? sized_for(t, main_face, px, weight) : NULL;
    out.line = line != NULL ? (float)line->height : 0;
    for (uint32_t para = 0;;) {
        uint32_t end = para;
        while (end < length && text[end] != '\n') end++;
        for (uint32_t start = para;;) {
            /* the first word always, then each next while the line holds it; unwrapped, all of it */
            uint32_t to = wrap > 0 ? word_end(text, skip_spaces(text, start, end), end) : end;
            extent e = line_extent(t, text + start, to - start, px, weight, family);
            while (to < end) {
                uint32_t further = word_end(text, skip_spaces(text, to, end), end);
                if (further == to) break;
                extent f = line_extent(t, text + start, further - start, px, weight, family);
                if (wrap > 0 && (float)(f.right - f.left) > wrap) break;
                to = further, e = f;
            }
            out.lines++;
            out.width = fmaxf(out.width, (float)(e.right - e.left));
            uint32_t next = skip_spaces(text, to, end);
            if (next >= end) break;
            if (out.breaks < capacity) breaks[out.breaks] = next;
            out.breaks++;
            start = next;
        }
        if (end >= length) break;
        para = end + 1;
        if (out.breaks < capacity) breaks[out.breaks] = para;
        out.breaks++;
    }
    t->measuring = false;
    return out;
}

int umber_text_place(umber_text *t, const char *text, uint32_t length, int px, int weight, uint32_t family,
                     const float box[4], bool pen_on_edge, umber_placed *out, int capacity, float *right) {
    /* a text measured that could not be shaped laid out wrong, so nothing draws after it */
    if (t->error[0] != '\0') return -2;
    uint32_t emptied = t->atlas_emptied;
    int n = runs_of(t, text, length, family, weight);
    const run *runs = t->split;
    int main_face = line_face(t, family, weight);
    sized *line = main_face >= 0 ? sized_for(t, main_face, px, weight) : NULL;
    if (t->error[0] != '\0') return -2;
    if (t->atlas_emptied != emptied) return -1;
    if (n == 0 || line == NULL) return 0;
    float x = floorf(box[0] + 0.5f);
    float baseline = floorf(box[1] + (box[3] - (float)line->height) / 2 + (float)line->ascent + 0.5f);
    extent e = {0, 0};
    float pen = 0;
    int placed = 0;
    for (int r = 0; r < n; r++) {
        int fi = face_for(t, runs[r].family, weight);
        sized *s = fi >= 0 ? sized_for(t, fi, px, weight) : NULL;
        if (s == NULL && t->error[0] != '\0') return -2;
        if (t->atlas_emptied != emptied) return -1;
        if (s == NULL) continue;
        const shaped *k = shape(t, s, &runs[r]);
        if (k == NULL) return -2;
        for (uint32_t gi = 0; gi < k->count; gi++) {
            const run_glyph *rg = &t->pool[k->first + gi];
            float at = floorf(pen + rg->x);
            reach(&e, (int)at + rg->left, rg->width);
            if (placed == capacity) continue;
            bool full = false;
            const glyph *g = glyph_of(t, s, rg->id, &full);
            if (full) return -1;
            if (g == NULL && t->error[0] != '\0') return -2;
            if (g == NULL) continue;
            float gx = x + at + g->left, gy = baseline + roundf(rg->y) - g->top;
            out[placed++] = (umber_placed){
                {gx, gy, gx + g->w, gy + g->h},
                {(float)g->x / UMBER_ATLAS_SIDE, (float)g->y / UMBER_ATLAS_SIDE, (float)(g->x + g->w) / UMBER_ATLAS_SIDE,
                 (float)(g->y + g->h) / UMBER_ATLAS_SIDE},
                g->colour};
        }
        pen += k->advance;
    }
    reach(&e, (int)floorf(pen), 0);
    /* the line starts where its first pixel does, so its ink never lies left of its box; or, asked
     * to, where its pen does, so its glyphs keep their columns whatever ink lies left of the pen */
    int shift = pen_on_edge ? 0 : -e.left;
    for (int q = 0; q < placed; q++) {
        out[q].quad[0] += (float)shift;
        out[q].quad[2] += (float)shift;
    }
    *right = x + (float)(e.right + shift);
    t->drawn += (uint32_t)placed;
    return placed;
}

const char *umber_text_error(const umber_text *t) { return t->error[0] != '\0' ? t->error : NULL; }

const uint8_t *umber_text_atlas(umber_text *t, int32_t dirty[4]) {
    if (t->dirty[2] > t->dirty[0]) {
        dirty[0] = t->dirty[0], dirty[1] = t->dirty[1];
        dirty[2] = t->dirty[2] - t->dirty[0], dirty[3] = t->dirty[3] - t->dirty[1];
    } else {
        dirty[0] = dirty[1] = dirty[2] = dirty[3] = 0;
    }
    return t->atlas;
}

void umber_text_uploaded(umber_text *t) { t->dirty[0] = t->dirty[1] = t->dirty[2] = t->dirty[3] = 0; }

void umber_text_take(umber_text *t, umber_record *r) {
    r->atlas_hits = t->hits, r->atlas_misses = t->misses, r->atlas_evictions = t->evictions;
    r->runs_shaped = t->shaped, r->run_hits = t->run_hits, r->glyphs_shaped = t->shaped_glyphs, r->glyphs_drawn = t->drawn;
    t->hits = t->misses = t->evictions = t->shaped = t->run_hits = t->shaped_glyphs = t->drawn = 0;
}

void umber_text_take_measuring(umber_text *t, umber_record *r) {
    r->texts_measured = t->measured, r->measure_runs_shaped = t->measure_shaped, r->measure_run_hits = t->measure_hits;
    t->measured = t->measure_shaped = t->measure_hits = 0;
}
