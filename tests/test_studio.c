/* Comprehensive tests for libumber_studio: core panel, framing, 8 widgets, measure-then-place
 * card metrics, action coalescing, OKLCH boxes, inspector + overlay target on Vulkan, UAX #29
 * grapheme/field soft-wrap pins, edge-tab spread, JSON compat, 8 backdrops, and thumbnails. */
#include "autopsy.h"
#include "inspector.h"
#include "studio.h"
#include "studio_isolate.h"
#include "studio_pins.h"
#include "studio_questions.h"
#include "studio_thumb.h"
#include "umber.h"
#include "umber_vulkan.h"

#include <assert.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct rec_draw_op {
    int kind;
    float x, y, w, h;
    uint32_t rgba;
    char text[64];
} rec_draw_op;

enum {
    OP_FILL = 1,
    OP_BORDER = 2,
    OP_SHADOW = 3,
    OP_GRAD = 4,
    OP_TEXT_UI = 5,
    OP_TEXT_MONO = 6,
    OP_IMAGE = 7,
};

typedef struct rec_canvas {
    rec_draw_op ops[4096];
    int count;
    int clip_set;
    int32_t clip[4];
} rec_canvas;

static void rc_push(rec_canvas *rc, int kind, float x, float y, float w, float h, uint32_t rgba, const char *txt,
                    uint32_t len) {
    if (rc->count >= 4096) {
        return;
    }
    rec_draw_op *o = &rc->ops[rc->count++];
    memset(o, 0, sizeof *o);
    o->kind = kind;
    o->x = x;
    o->y = y;
    o->w = w;
    o->h = h;
    o->rgba = rgba;
    if (txt != NULL && len > 0) {
        size_t n = len < sizeof o->text - 1 ? len : sizeof o->text - 1;
        memcpy(o->text, txt, n);
        o->text[n] = '\0';
    }
}

static void rc_clip(void *u, const int32_t *r) {
    rec_canvas *rc = u;
    if (r == NULL) {
        rc->clip_set = 0;
    } else {
        rc->clip_set = 1;
        memcpy(rc->clip, r, sizeof rc->clip);
    }
}
static void rc_fill(void *u, float x, float y, float w, float h, float r, uint32_t c) {
    (void)r;
    rc_push(u, OP_FILL, x, y, w, h, c, NULL, 0);
}
static void rc_border(void *u, float x, float y, float w, float h, float b, float r, uint32_t c) {
    (void)b;
    (void)r;
    rc_push(u, OP_BORDER, x, y, w, h, c, NULL, 0);
}
static void rc_shadow(void *u, float x, float y, float w, float h, float r, float bl, uint32_t c) {
    (void)r;
    (void)bl;
    rc_push(u, OP_SHADOW, x, y, w, h, c, NULL, 0);
}
static void rc_grad(void *u, float x, float y, float w, float h, float r, uint32_t c0, uint32_t c1, float ang) {
    (void)r;
    (void)c1;
    (void)ang;
    rc_push(u, OP_GRAD, x, y, w, h, c0, NULL, 0);
}
static void rc_text_ui(void *u, float x, float y, float h, float sz, int wt, uint32_t c, const char *s, uint32_t n) {
    (void)sz;
    (void)wt;
    rc_push(u, OP_TEXT_UI, x, y, 0.0f, h, c, s, n);
}
static void rc_text_mono(void *u, float x, float y, float h, float sz, int wt, uint32_t c, const char *s, uint32_t n) {
    (void)sz;
    (void)wt;
    rc_push(u, OP_TEXT_MONO, x, y, 0.0f, h, c, s, n);
}
static void rc_image(void *u, float x, float y, float w, float h, uint32_t ref, uint32_t tint) {
    (void)ref;
    rc_push(u, OP_IMAGE, x, y, w, h, tint, NULL, 0);
}

static umber_studio_canvas_ops make_rec_ops(rec_canvas *rc) {
    memset(rc, 0, sizeof *rc);
    return (umber_studio_canvas_ops){
        .clip = rc_clip,
        .fill = rc_fill,
        .border = rc_border,
        .shadow = rc_shadow,
        .gradient = rc_grad,
        .text_ui = rc_text_ui,
        .text_mono = rc_text_mono,
        .image = rc_image,
        .user = rc,
    };
}

static int rects_overlap(umber_rect a, umber_rect b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static void test_framing_and_contract(umber *measure_core) {
    umber_studio_layout lay = {0};
    assert(umber_studio_compute_layout(1024.0f, 640.0f, UMBER_STUDIO_DOCK_RIGHT, 0.0f, 0.0f, 1600.0f, 900.0f, &lay));
    assert(lay.is_framed == 1);
    assert(!rects_overlap(lay.canvas_rect, lay.panel_rect));
    assert(lay.canvas_rect.w == 1024.0f && lay.canvas_rect.h == 640.0f);

    float lx = 0.0f;
    float ly = 0.0f;
    assert(umber_studio_window_to_canvas(&lay, 1, lay.panel_rect.x + 10.0f, lay.panel_rect.y + 10.0f, &lx, &ly) ==
           UMBER_STUDIO_TARGET_PANEL);
    assert(fabsf(lx - 10.0f) < 1e-3f && fabsf(ly - 10.0f) < 1e-3f);
    assert(umber_studio_window_to_canvas(&lay, 1, lay.canvas_rect.x + 25.0f, lay.canvas_rect.y + 30.0f, &lx, &ly) ==
           UMBER_STUDIO_TARGET_CANVAS);
    assert(fabsf(lx - 25.0f) < 1e-3f && fabsf(ly - 30.0f) < 1e-3f);
    assert(umber_studio_window_to_canvas(&lay, 1, 2.0f, 2.0f, &lx, &ly) == UMBER_STUDIO_TARGET_WORKSPACE);

    assert(umber_studio_compute_layout(412.0f, 892.0f, UMBER_STUDIO_DOCK_LEFT, 0.0f, 0.0f, 1400.0f, 960.0f, &lay));
    assert(lay.is_framed == 1);
    assert(!rects_overlap(lay.canvas_rect, lay.panel_rect));

    umber_studio_config cfg = {
        .measure_core = measure_core,
        .ui_family = 0,
        .mono_family = 0,
        .inspector_family = 0,
        .title = "Test Studio",
        .features = UMBER_STUDIO_FEAT_ALL,
    };
    umber_studio_ctx *st = umber_studio_open(&cfg);
    assert(st != NULL);

    static const char *const WNAMES[UMBER_STUDIO_W_COUNT] = {
        "slider", "toggle", "choice", "bitmask", "colour", "compound", "text", "notice",
    };
    static const char *const TNAMES[3] = {"element", "tokens", "inspector"};
    char err[160] = "";
    assert(umber_studio_verify_contract(st, UMBER_STUDIO_W_COUNT, WNAMES, 3, TNAMES, err, sizeof err) == 1);
    assert(umber_studio_verify_contract(st, UMBER_STUDIO_W_COUNT - 1, WNAMES, 3, TNAMES, err, sizeof err) == 0);
    assert(err[0] != '\0');

    float w1 = umber_studio_measure_ui(st, 13, 400, "Hello Studio", -1);
    float w2 = umber_studio_measure_ui(st, 13, 400, "Hello Studio", -1);
    assert(w1 > 0.0f && w1 == w2);
    float adv1 = umber_studio_mono_advance(st, 12, 400);
    float adv2 = umber_studio_mono_advance(st, 12, 400);
    assert(adv1 > 0.0f && adv1 == adv2);
    umber_studio_invalidate_text_cache(st);
    assert(umber_studio_measure_ui(st, 13, 400, "Hello Studio", -1) == w1);

    umber_studio_close(st);
}

static void test_widgets_card_metrics_and_actions(umber *measure_core) {
    umber_studio_config cfg = {.measure_core = measure_core, .features = UMBER_STUDIO_FEAT_ALL};
    umber_studio_ctx *st = umber_studio_open(&cfg);
    assert(st != NULL);
    umber_studio_set_surface_scale(st, 0, 1.5f, 1.5f);
    umber_studio_set_frame(st, 1, 1, 0, (umber_rect){0, 0, 1200, 800}, (umber_rect){780, 12, 400, 776}, "unframed",
                           UMBER_STUDIO_DOCK_RIGHT, 0, 0, 1, 0, 0, "element", "Button", "");

    static const char *const CHOICES[] = {"flat", "raised", "glass"};
    static const int C_ACT[] = {0, 1, 0};
    static const char *const SLOTS[] = {"light", "dark"};
    static const char *const SLBLS[] = {"Light", "Dark"};
    static const uint32_t SRGBA[] = {0xffcc6633u, 0x803366ccu};
    static const umber_studio_compound_part PARTS[2] = {
        {"x", "Offset X", -20.0f, 20.0f, 1.0f, 4.0f, UMBER_STUDIO_FMT_INT},
        {"blur", "Blur", 0.0f, 48.0f, 0.5f, 12.0f, UMBER_STUDIO_FMT_FLOAT},
    };
    umber_studio_item_desc items[8] = {
        {.handle = 101,
         .label = "Radius",
         .subtitle = "Corner radius in logical pixels",
         .group = "Geometry",
         .value = "8",
         .summary = "Controls rounded corner radius on cards and buttons.",
         .widget_kind = UMBER_STUDIO_W_SLIDER,
         .slider_format = UMBER_STUDIO_FMT_INT,
         .min_val = 0.0f,
         .max_val = 32.0f,
         .step = 1.0f,
         .default_val = 8.0f},
        {.handle = 102, .label = "Border", .group = "Geometry", .value = "true", .widget_kind = UMBER_STUDIO_W_TOGGLE},
        {.handle = 103,
         .label = "Surface",
         .group = "Style",
         .value = "raised",
         .widget_kind = UMBER_STUDIO_W_CHOICE,
         .choice_count = 3,
         .choice_values = CHOICES,
         .choice_labels = CHOICES,
         .choice_active = C_ACT},
        {.handle = 104,
         .label = "Reflects",
         .group = "Style",
         .value = "raised",
         .widget_kind = UMBER_STUDIO_W_BITMASK,
         .choice_count = 3,
         .choice_values = CHOICES,
         .choice_labels = CHOICES,
         .choice_active = C_ACT},
        {.handle = 105,
         .label = "Accent",
         .group = "Colour",
         .value = "#3366cc",
         .widget_kind = UMBER_STUDIO_W_COLOUR,
         .flags = UMBER_STUDIO_ITEM_HAS_ANGLE,
         .colour_slot_count = 2,
         .colour_slot_keys = SLOTS,
         .colour_slot_labels = SLBLS,
         .colour_slot_rgba = SRGBA,
         .colour_slot_active = 0,
         .colour_angle = 90.0f,
         .has_resolved_colour = 1,
         .resolved_colour = 0xffcc6633u,
         .has_resolved_light = 1,
         .resolved_light = 0xffe8eef6u,
         .has_resolved_dark = 1,
         .resolved_dark = 0xff243040u},
        {.handle = 106,
         .label = "Shadow",
         .group = "Effects",
         .value = "4 12",
         .widget_kind = UMBER_STUDIO_W_COMPOUND,
         .flags = UMBER_STUDIO_ITEM_HAS_UNIFORM_SPLIT,
         .compound_count = 2,
         .compound_parts = PARTS,
         .compound_split = 1},
        {.handle = 107,
         .label = "Formula",
         .group = "Advanced",
         .value = "mix(accent, 0.2)",
         .widget_kind = UMBER_STUDIO_W_TEXT},
        {.handle = 108,
         .label = "Notice",
         .group = "Advanced",
         .disabled_reason = "Controlled by active theme recipe.",
         .notice_action_label = "Override here",
         .notice_action_value = "override",
         .widget_kind = UMBER_STUDIO_W_NOTICE},
    };
    assert(umber_studio_set_items(st, items, 8) == 8);

    rec_canvas rc;
    umber_studio_canvas_ops ops = make_rec_ops(&rc);
    for (int i = 0; i < 8; i++) {
        umber_studio_set_selected(st, items[i].handle);
        umber_studio_draw_panel(st, &ops, (umber_rect){0, 0, 420, 860}, 1.0f, 1);
        umber_studio_card_metrics cm = {0};
        assert(umber_studio_last_card_metrics(st, &cm) == 1);
        assert(cm.card_bottom > cm.card_top);
        assert(cm.max_card_hit_bottom <= cm.card_bottom + 0.5f);
        assert(cm.card_bottom <= cm.list_top);
    }

    assert(umber_studio_patch_value(st, 101, "8", 0, 0, 0) == 0);
    assert(umber_studio_patch_value(st, 101, "12", 1, 1, 0) == 1);
    assert(umber_studio_patch_value(st, 101, "12", 1, 1, 0) == 0);

    float h = 0.0f, s = 0.0f, v = 0.0f, a = 0.0f;
    uint32_t orig = 0x803366ccu;
    umber_studio_rgb_to_hsva(orig, &h, &s, &v, &a);
    uint32_t back = umber_studio_hsva_to_rgba(h, s, v, a);
    assert(abs((int)(orig & 0xffu) - (int)(back & 0xffu)) <= 1);
    assert(abs((int)((orig >> 8) & 0xffu) - (int)((back >> 8) & 0xffu)) <= 1);
    assert(abs((int)((orig >> 16) & 0xffu) - (int)((back >> 16) & 0xffu)) <= 1);
    assert(abs((int)((orig >> 24) & 0xffu) - (int)((back >> 24) & 0xffu)) <= 1);
    uint32_t parsed = 0;
    int has_a = 0;
    assert(umber_studio_parse_hex_rgba("#cc663380", &parsed, &has_a) == 1 && has_a == 1 && parsed == orig);
    char hex_out[16];
    umber_studio_format_hex_rgba(orig, 0, hex_out, sizeof hex_out);
    assert(strcmp(hex_out, "#cc663380") == 0);

    /* Action queue coalescing and ordering across non-drag boundaries. */
    umber_studio_push_action(st, UMBER_STUDIO_ACT_SET_VALUE, 101, "", "", "", "10", 0);
    umber_studio_push_action(st, UMBER_STUDIO_ACT_SET_VALUE, 101, "", "", "", "14", 0);
    umber_studio_push_action(st, UMBER_STUDIO_ACT_SAVE, 0, "", "", "", "", 0);
    umber_studio_push_action(st, UMBER_STUDIO_ACT_SET_VALUE, 101, "", "", "", "16", 0);
    umber_studio_push_action(st, UMBER_STUDIO_ACT_ISOLATE_PAN, 0, "5.0", "2.0", "", "", 0);
    umber_studio_push_action(st, UMBER_STUDIO_ACT_ISOLATE_PAN, 0, "3.5", "-1.0", "", "", 0);
    umber_studio_push_action(st, UMBER_STUDIO_ACT_ISOLATE_PAN, 0, "0", "0", "", "", 1);

    umber_studio_action act;
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_SET_VALUE && strcmp(act.val, "14") == 0);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_SAVE);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_SET_VALUE && strcmp(act.val, "16") == 0);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_ISOLATE_PAN && act.flag == 0);
    assert(fabs(strtod(act.sec, NULL) - 8.5) < 0.05 && fabs(strtod(act.name, NULL) - 1.0) < 0.05);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_ISOLATE_PAN && act.flag == 1);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_NONE);

    /* Interactive pointer drags: slider drag, wheel stepping, hold-to-compare on leave/focus-loss,
     * HSVA drag, inline text edit, and semantic cursor hints. */
    umber_studio_set_selected(st, 101);
    umber_studio_draw_panel(st, &ops, (umber_rect){0, 0, 420, 860}, 1.0f, 1);
    umber_studio_card_metrics cm_sl = {0};
    assert(umber_studio_last_card_metrics(st, &cm_sl) == 1);
    /* Scan inside the slider card to find the slider hit (EW_RESIZE), readout (TEXT), and compare button. */
    float slider_x = -1.0f, slider_y = -1.0f;
    float readout_x = -1.0f, readout_y = -1.0f;
    for (float y = cm_sl.card_top + 4.0f; y < cm_sl.card_bottom; y += 2.0f) {
        umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_MOVE, 200.0f, y, 0.0f);
        if (slider_x < 0.0f && umber_studio_cursor_hint(st) == UMBER_STUDIO_CURSOR_EW_RESIZE) {
            slider_x = 200.0f;
            slider_y = y;
        }
        umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_MOVE, 370.0f, y, 0.0f);
        if (readout_x < 0.0f && umber_studio_cursor_hint(st) == UMBER_STUDIO_CURSOR_TEXT) {
            readout_x = 370.0f;
            readout_y = y;
        }
    }
    assert(slider_x > 0.0f && readout_x > 0.0f);
    assert(umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_DOWN, slider_x, slider_y, 0.0f) == 1);
    assert(umber_studio_value_gesture(st) == 1 && umber_studio_dragging(st) == 1);
    umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_MOVE, slider_x + 40.0f, slider_y, 0.0f);
    umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_UP, slider_x + 40.0f, slider_y, 0.0f);
    assert(umber_studio_value_gesture(st) == 0 && umber_studio_dragging(st) == 0);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_SET_VALUE);
    /* Wheel stepping over hovered slider. */
    assert(umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_WHEEL, slider_x, slider_y, -1.0f) == 1);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_SET_VALUE);
    /* Inline readout text edit + backspace + enter commit. */
    assert(umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_DOWN, readout_x, readout_y, 0.0f) == 1);
    assert(umber_studio_text_focused(st) == 1);
    assert(umber_studio_text_input(st, "9") == 1);
    assert(umber_studio_key(st, UMBER_STUDIO_KEY_BACKSPACE, 0) == 1);
    assert(umber_studio_key(st, UMBER_STUDIO_KEY_ENTER, 0) == 1);
    assert(umber_studio_text_focused(st) == 0);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_SET_VALUE);

    /* Hold-to-compare cleared on mouse-leave and focus-loss. */
    float cmp_x = 420.0f - 10.0f - 24.0f - 4.0f - 24.0f - 4.0f - 36.0f - 4.0f - 42.0f - 4.0f - 21.0f;
    assert(umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_DOWN, cmp_x, 20.0f, 0.0f) == 1);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_COMPARE && act.flag == 1);
    umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_LEAVE, 0.0f, 0.0f, 0.0f);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_COMPARE && act.flag == 0);
    assert(umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_DOWN, cmp_x, 20.0f, 0.0f) == 1);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_COMPARE && act.flag == 1);
    umber_studio_focus_lost(st);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_COMPARE && act.flag == 0);

    /* HSVA SV-quad crosshair cursor and drag. */
    umber_studio_set_selected(st, 105);
    umber_studio_draw_panel(st, &ops, (umber_rect){0, 0, 420, 860}, 1.0f, 1);
    umber_studio_card_metrics cm_col = {0};
    assert(umber_studio_last_card_metrics(st, &cm_col) == 1);
    float sv_y = -1.0f;
    for (float y = cm_col.card_top + 4.0f; y < cm_col.card_bottom; y += 4.0f) {
        umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_MOVE, 180.0f, y, 0.0f);
        if (umber_studio_cursor_hint(st) == UMBER_STUDIO_CURSOR_CROSSHAIR) {
            sv_y = y;
            break;
        }
    }
    assert(sv_y > 0.0f);
    assert(umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_DOWN, 180.0f, sv_y, 0.0f) == 1);
    assert(umber_studio_value_gesture(st) == 1);
    umber_studio_pointer(st, 1, UMBER_STUDIO_PTR_UP, 180.0f, sv_y, 0.0f);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_SET_PART);

    /* Help modal via '?' text input and Escape, plus live-glass bypass reporting. */
    assert(umber_studio_text_input(st, "?") == 1 && umber_studio_help_open(st) == 1);
    assert(umber_studio_key(st, UMBER_STUDIO_KEY_ESCAPE, 0) == 1 && umber_studio_help_open(st) == 0);
    umber_studio_set_glass_tier(st, UMBER_GLASS_FULL, 0);
    assert(umber_studio_live_glass_bypassed(st) == 1);
    umber_studio_set_glass_tier(st, UMBER_GLASS_FALLBACK, 1);
    assert(umber_studio_live_glass_bypassed(st) == 0);

    /* OKLCH 72-hue graph coloring ensures touching / parent-child boxes never collide. */
    umber_studio_layout_box boxes[3] = {
        {.id = 1, .parent_id = 0, .box = {0, 0, 200, 100}},
        {.id = 2, .parent_id = 1, .box = {10, 10, 80, 40}},
        {.id = 3, .parent_id = 1, .box = {92, 10, 80, 40}},
    };
    umber_studio_color_layout_boxes(boxes, 3);
    assert(boxes[0].fill_rgb != 0 && boxes[1].fill_rgb != 0 && boxes[2].fill_rgb != 0);
    assert(boxes[0].fill_rgb != boxes[1].fill_rgb);
    assert(boxes[1].fill_rgb != boxes[2].fill_rgb);
    assert(boxes[0].fill_rgb != boxes[2].fill_rgb);

    /* Flash timing and quadratic ease-out activation. */
    umber_rect frect = {10, 10, 50, 30};
    umber_studio_flash_boxes(st, &frect, 1, "radius", 1, 1000, 750);
    assert(umber_studio_flash_active(st, 1200) == 1);
    assert(umber_studio_flash_active(st, 1750) == 0);

    umber_studio_close(st);
}

static void test_pins_grapheme_field_and_json(umber *measure_core, const char *scratch_dir) {
    /* UAX #29 grapheme clusters: ASCII, combining accent, CR+LF, Hangul, ZWJ emoji, flags. */
    const char *comb = "e\xcc\x81";
    size_t br[32];
    assert(umber_studio_grapheme_breaks(comb, strlen(comb), br, 32) == 2);
    assert(br[0] == 0 && br[1] == strlen(comb));

    const char *crlf = "a\r\nb";
    assert(umber_studio_grapheme_breaks(crlf, strlen(crlf), br, 32) == 4);
    assert(br[0] == 0 && br[1] == 1 && br[2] == 3 && br[3] == 4);

    /* Hangul Jamo L + V + T (U+1100 U+1161 U+11A8) stays 1 cluster. */
    const char *hangul = "\xe1\x84\x80\xe1\x85\xa1\xe1\x86\xa8";
    assert(umber_studio_grapheme_breaks(hangul, strlen(hangul), br, 32) == 2);

    /* ZWJ emoji sequence: woman scientist (U+1F469 U+200D U+1F52C) stays 1 cluster. */
    const char *zwj = "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x94\xac!";
    assert(umber_studio_grapheme_breaks(zwj, strlen(zwj), br, 32) == 3);
    assert(br[1] == strlen(zwj) - 1);

    /* Regional flags: 3 indicators pair first two, split third! */
    const char *flags = "\xf0\x9f\x87\xba\xf0\x9f\x87\xb8\xf0\x9f\x87\xac";
    assert(umber_studio_grapheme_breaks(flags, strlen(flags), br, 32) == 3);
    assert(br[1] == 8 && br[2] == 12);

    /* Field soft-wrap retaining trailing space + trailing flag + goal column navigation. */
    umber_studio_pin_field f;
    umber_studio_field_open(&f, "hello world again");
    size_t starts[16], ends[16];
    int n = umber_studio_field_wrap(&f, 10, starts, ends, 16);
    assert(n == 3);
    /* First wrapped line retains trailing space: "hello " (0..6). */
    assert(starts[0] == 0 && ends[0] == 6 && f.text[ends[0] - 1] == ' ');
    assert(starts[1] == 6 && ends[1] == 12 && f.text[ends[1] - 1] == ' ');
    assert(starts[2] == 12 && ends[2] == 17);

    /* Move to row 0, press END -> caret at byte 6 with trailing=1 stays on row 0 col 6! */
    f.caret = 2;
    f.trailing = 0;
    f.has_goal = 0;
    umber_studio_field_edit(&f, 10, UMBER_STUDIO_EDIT_END);
    int row = -1, col = -1;
    umber_studio_field_caret_pos(&f, 10, &row, &col);
    assert(f.caret == 6 && f.trailing == 1 && row == 0 && col == 6);

    /* Pressing DOWN keeps goal column 6 on row 1 (len 6 -> trailing at byte 12). */
    umber_studio_field_edit(&f, 10, UMBER_STUDIO_EDIT_DOWN);
    umber_studio_field_caret_pos(&f, 10, &row, &col);
    assert(row == 1 && col == 6);

    /* Backspace deletes whole ZWJ emoji in one press; display line maps unsupported glyph to U+25A1. */
    umber_studio_field_open(&f, zwj);
    char disp[64];
    umber_studio_field_display_line(f.text, f.len, disp, sizeof disp);
    assert(strcmp(disp, "\xe2\x96\xa1!") == 0);
    assert(strcmp(f.text, zwj) == 0);
    umber_studio_field_edit(&f, 40, UMBER_STUDIO_EDIT_LEFT);
    umber_studio_field_edit(&f, 40, UMBER_STUDIO_EDIT_BACKSPACE);
    assert(strcmp(f.text, "!") == 0);

    /* over_prefix breaks at space in latter half (col > cols / 2). */
    const char *hdr = "abcdef ghijkl";
    assert(umber_studio_over_prefix(hdr, 10, 1) == 6);

    /* Pins layout, edge-tab spread(), collision card placement, reverse hit-test, drag + focus-loss. */
    umber_studio_config cfg = {.measure_core = measure_core};
    umber_studio_ctx *st = umber_studio_open(&cfg);
    umber_studio_pins *pins = umber_studio_pins_open();
    assert(st != NULL && pins != NULL);

    for (int i = 0; i < 3; i++) {
        umber_studio_pin desc = {
            .view = "library",
            .theme = "light",
            .node_id = (uint64_t)(10 + i),
            .u = 0.5f,
            .v = 0.5f,
            .shot_w = 1280,
            .shot_h = 800,
        };
        snprintf(desc.node_label, sizeof desc.node_label, "row-%d", i);
        snprintf(desc.text, sizeof desc.text, "Note %d\nLine two", i + 1);
        int idx = umber_studio_pins_add(pins, &desc);
        assert(idx == i);
        /* Place all 3 pins scrolled above view_clip so all become top edge tabs and spread() de-overlaps! */
        umber_studio_pins_set_resolved(pins, idx, 1, 200.0f, -40.0f, (umber_rect){180, -60, 40, 20},
                                       (umber_rect){0, 0, 800, 600});
    }
    umber_studio_pins_layout(pins, st, (umber_rect){0, 0, 800, 600}, 800, 600, 1.0f);
    umber_rect r0, r1, r2;
    int e0 = 0, e1 = 0, e2 = 0;
    assert(umber_studio_pins_badge_rect(pins, 0, &r0, &e0) && e0 == 1);
    assert(umber_studio_pins_badge_rect(pins, 1, &r1, &e1) && e1 == 1);
    assert(umber_studio_pins_badge_rect(pins, 2, &r2, &e2) && e2 == 1);
    assert(r0.x + r0.w + 3.5f <= r1.x && r1.x + r1.w + 3.5f <= r2.x);

    /* Move pin 0 and pin 1 to same in-view point; open pin 0 must win reverse hit-test! */
    umber_studio_pins_set_resolved(pins, 0, 1, 300.0f, 200.0f, (umber_rect){260, 180, 100, 40},
                                   (umber_rect){0, 0, 800, 600});
    umber_studio_pins_set_resolved(pins, 1, 1, 300.0f, 200.0f, (umber_rect){260, 180, 100, 40},
                                   (umber_rect){0, 0, 800, 600});
    umber_studio_pins_set_open(pins, 0);
    umber_studio_pins_layout(pins, st, (umber_rect){0, 0, 800, 600}, 800, 600, 1.0f);
    assert(umber_studio_pins_badge_rect(pins, 0, &r0, &e0) && e0 == 0);
    assert(umber_studio_pins_hit_test(pins, r0.x + 2.0f, r0.y + 2.0f) == 0);

    /* Draw open card and verify it does NOT overlap the open badge rect! */
    rec_canvas rc;
    umber_studio_canvas_ops ops = make_rec_ops(&rc);
    umber_studio_pins_draw_marks(pins, st, &ops, (umber_rect){0, 0, 800, 600}, 800, 600, 1.0f);
    umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 800, 600}, 800, 600, 1.0f);
    umber_studio_pin_card_view cv = {0};
    assert(umber_studio_pins_card_view(pins, &cv) == 1);
    assert(!rects_overlap(cv.card_box, r0));
    assert(cv.caret_visible == 1);

    /* Drag threshold (>4px) and focus-loss cancel restoring original coordinates. */
    int out_idx = -1;
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_DOWN, r0.x + 2.0f, r0.y + 2.0f, &out_idx) ==
           UMBER_STUDIO_PIN_EV_CONSUMED);
    assert(out_idx == 0);
    umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_MOVE, r0.x + 22.0f, r0.y + 12.0f, &out_idx);
    assert(umber_studio_pins_dragging(pins) == 1);
    assert(umber_studio_pins_get(pins, 0)->resolved_x > 315.0f);
    umber_studio_pins_focus_lost(pins);
    assert(umber_studio_pins_dragging(pins) == 0);
    assert(fabsf(umber_studio_pins_get(pins, 0)->resolved_x - 300.0f) < 0.5f);

    /* Card placement clears both dot and badge across right, left, below, and above fallbacks. */
    const float test_pts[4][2] = {
        {100.0f, 200.0f}, /* right */
        {720.0f, 200.0f}, /* left */
        {210.0f, 90.0f}, /* below (narrow frame) */
        {210.0f, 360.0f}, /* above (narrow frame) */
    };
    const int test_dims[4][2] = {{800, 600}, {800, 600}, {420, 440}, {420, 440}};
    for (int k = 0; k < 4; k++) {
        umber_rect canvas = {0.0f, 0.0f, (float)test_dims[k][0], (float)test_dims[k][1]};
        umber_studio_pins_set_resolved(pins, 0, 1, test_pts[k][0], test_pts[k][1],
                                       (umber_rect){test_pts[k][0] - 20.0f, test_pts[k][1] - 10.0f, 40.0f, 20.0f},
                                       canvas);
        umber_studio_pins_set_open(pins, 0);
        umber_studio_pins_draw_marks(pins, st, &ops, canvas, test_dims[k][0], test_dims[k][1], 1.0f);
        umber_studio_pins_draw_card(pins, st, &ops, canvas, test_dims[k][0], test_dims[k][1], 1.0f);
        umber_rect badge_r = {0};
        assert(umber_studio_pins_badge_rect(pins, 0, &badge_r, NULL) == 1);
        assert(umber_studio_pins_card_view(pins, &cv) == 1);
        assert(!rects_overlap(cv.card_box, badge_r));
        umber_rect dot_box = {test_pts[k][0] - 2.0f, test_pts[k][1] - 2.0f, 4.0f, 4.0f};
        assert(!rects_overlap(cv.card_box, dot_box));
    }

    /* Retake hover state toggles tooltip ("Retake screenshot") cleanly on PTR_MOVE. */
    umber_studio_pins_set_resolved(pins, 0, 1, 100.0f, 200.0f, (umber_rect){80, 190, 40, 20},
                                   (umber_rect){0, 0, 800, 600});
    umber_studio_pins_set_open(pins, 0);
    umber_studio_pins_draw_marks(pins, st, &ops, (umber_rect){0, 0, 800, 600}, 800, 600, 1.0f);
    umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 800, 600}, 800, 600, 1.0f);
    assert(umber_studio_pins_card_view(pins, &cv) == 1 && cv.hover_retake == 0);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_MOVE, cv.retake_box.x + cv.retake_box.w * 0.5f,
                                     cv.retake_box.y + cv.retake_box.h * 0.5f,
                                     &out_idx) == UMBER_STUDIO_PIN_EV_CONSUMED);
    assert(umber_studio_pins_card_view(pins, &cv) == 1 && cv.hover_retake == 1);
    rc.count = 0;
    umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 800, 600}, 800, 600, 1.0f);
    int saw_tip = 0;
    for (int i = 0; i < rc.count; i++) {
        if (rc.ops[i].kind == OP_TEXT_MONO && strcmp(rc.ops[i].text, "Retake screenshot") == 0) {
            saw_tip = 1;
            break;
        }
    }
    assert(saw_tip == 1);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_MOVE, 1.0f, 1.0f, &out_idx) ==
           UMBER_STUDIO_PIN_EV_CONSUMED);
    assert(umber_studio_pins_card_view(pins, &cv) == 1 && cv.hover_retake == 0);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_MOVE, 2.0f, 2.0f, &out_idx) ==
           UMBER_STUDIO_PIN_EV_NONE);

    /* Auto-scrolling card viewport keeps caret visible while typing and navigating up/down. */
    umber_studio_pins_set_open(pins, 0);
    umber_studio_pins_set_text(pins, 0, "L0");
    umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 800, 130}, 800, 130, 1.0f);
    for (int ln = 1; ln <= 10; ln++) {
        char buf[16];
        snprintf(buf, sizeof buf, "L%d", ln);
        assert(umber_studio_pins_key(pins, UMBER_STUDIO_KEY_ENTER, UMBER_STUDIO_MOD_SHIFT) ==
               UMBER_STUDIO_PIN_EV_CONSUMED);
        assert(umber_studio_pins_text_input(pins, buf) == UMBER_STUDIO_PIN_EV_CONSUMED);
        umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 800, 130}, 800, 130, 1.0f);
        assert(umber_studio_pins_card_view(pins, &cv) == 1);
        assert(cv.caret_visible == 1);
    }
    assert(cv.wrapped_count >= 11 && cv.fits < cv.wrapped_count && cv.top > 0);
    for (int ln = 0; ln < 12; ln++) {
        assert(umber_studio_pins_key(pins, UMBER_STUDIO_KEY_UP, 0) == UMBER_STUDIO_PIN_EV_CONSUMED);
        assert(umber_studio_pins_card_view(pins, &cv) == 1 && cv.caret_visible == 1);
    }
    assert(cv.top == 0 && cv.caret_piece == 0);

    /* F9 pin-mode toggle + click-to-drop opens card cleanly for immediate typing without release dismissal. */
    umber_studio_pins_set_open(pins, -1);
    assert(umber_studio_pins_armed(pins) == 0);
    assert(umber_studio_pins_key(pins, UMBER_STUDIO_KEY_PINS, 0) == UMBER_STUDIO_PIN_EV_CONSUMED);
    assert(umber_studio_pins_armed(pins) == 1);
    assert(umber_studio_pins_key(pins, UMBER_STUDIO_KEY_ESCAPE, 0) == UMBER_STUDIO_PIN_EV_CONSUMED);
    assert(umber_studio_pins_armed(pins) == 0);
    assert(umber_studio_pins_key(pins, UMBER_STUDIO_KEY_PINS, 0) == UMBER_STUDIO_PIN_EV_CONSUMED);
    assert(umber_studio_pins_armed(pins) == 1);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_DOWN, 520.0f, 340.0f, &out_idx) ==
           UMBER_STUDIO_PIN_EV_DROP_REQUEST);
    umber_studio_pin dropped = {.view = "library", .theme = "light", .node_id = 99, .u = 0.5f, .v = 0.5f};
    snprintf(dropped.node_label, sizeof dropped.node_label, "dropped");
    int drop_idx = umber_studio_pins_add(pins, &dropped);
    assert(drop_idx >= 0 && umber_studio_pins_open_index(pins) == drop_idx);
    umber_studio_pins_set_resolved(pins, drop_idx, 1, 520.0f, 340.0f, (umber_rect){500, 320, 40, 40},
                                   (umber_rect){0, 0, 800, 600});
    umber_studio_pins_set_armed(pins, 0);
    /* Residual jitter and mouse-up of the drop click must be consumed without dismissing the open card! */
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_MOVE, 521.0f, 341.0f, &out_idx) ==
           UMBER_STUDIO_PIN_EV_CONSUMED);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_UP, 521.0f, 341.0f, &out_idx) ==
           UMBER_STUDIO_PIN_EV_CONSUMED);
    assert(out_idx == drop_idx && umber_studio_pins_open_index(pins) == drop_idx && !umber_studio_pins_dragging(pins));
    assert(umber_studio_pins_text_input(pins, "Immediate note") == UMBER_STUDIO_PIN_EV_CONSUMED);
    assert(strcmp(umber_studio_pins_get(pins, drop_idx)->text, "Immediate note") == 0);
    assert(umber_studio_pins_key(pins, UMBER_STUDIO_KEY_ENTER, 0) == UMBER_STUDIO_PIN_EV_SAVED);
    /* Remove the extra dropped pin and restore pin 0 text so downstream JSON assertions stay intact. */
    assert(umber_studio_pins_remove(pins, drop_idx) == 1);
    assert(umber_studio_pins_set_text(pins, 0, "Note 1\nLine two") == 1);

    /* JSON round-trip for BOTH umber-pins/1 and muzaiten-pins/1! */
    char path1[512];
    char path2[512];
    snprintf(path1, sizeof path1, "%s/umber-test-pins-1.json", scratch_dir);
    snprintf(path2, sizeof path2, "%s/umber-test-pins-2.json", scratch_dir);
    char err[128] = "";
    assert(umber_studio_pins_save_json(pins, path1, UMBER_STUDIO_PINS_FMT_UMBER, err, sizeof err) == 1);
    assert(umber_studio_pins_save_json(pins, path2, UMBER_STUDIO_PINS_FMT_COMPAT, err, sizeof err) == 1);
    umber_studio_pins *loaded = umber_studio_pins_open();
    assert(umber_studio_pins_load_json(loaded, path1, err, sizeof err) == 1);
    assert(umber_studio_pins_count(loaded) == 3);
    assert(strcmp(umber_studio_pins_get(loaded, 0)->text, "Note 1\nLine two") == 0);
    assert(umber_studio_pins_load_json(loaded, path2, err, sizeof err) == 1);
    assert(umber_studio_pins_count(loaded) == 3);
    assert(umber_studio_pins_get(loaded, 2)->node_id == 12);
    remove(path1);
    remove(path2);

    umber_studio_pins_close(loaded);
    umber_studio_pins_close(pins);
    umber_studio_close(st);
}

static void test_pins_drop_switch_and_long_note(umber *measure_core) {
    umber_studio_config cfg = {.measure_core = measure_core};
    umber_studio_ctx *st = umber_studio_open(&cfg);
    umber_studio_pins *pins = umber_studio_pins_open();
    assert(st != NULL && pins != NULL);
    rec_canvas rc = {0};
    umber_studio_canvas_ops ops = make_rec_ops(&rc);
    int out_idx = -1;

    umber_studio_pin a = {.view = "v", .theme = "dark", .node_id = 10, .u = 0.5f, .v = 0.5f};
    snprintf(a.node_label, sizeof a.node_label, "A");
    umber_studio_pin b = {.view = "v", .theme = "dark", .node_id = 22, .u = 0.5f, .v = 0.5f};
    snprintf(b.node_label, sizeof b.node_label, "B");
    assert(umber_studio_pins_add(pins, &a) == 0);
    assert(umber_studio_pins_add(pins, &b) == 1);
    umber_studio_pins_set_resolved(pins, 0, 1, 200.0f, 150.0f, (umber_rect){180, 130, 40, 40},
                                   (umber_rect){0, 0, 800, 600});
    umber_studio_pins_set_resolved(pins, 1, 1, 500.0f, 350.0f, (umber_rect){480, 330, 40, 40},
                                   (umber_rect){0, 0, 800, 600});
    umber_studio_pins_draw_marks(pins, st, &ops, (umber_rect){0, 0, 800, 600}, 800, 600, 1.0f);

    /* Switching open pin invalidates prior card hit boxes before repaint. */
    umber_studio_pins_set_open(pins, 0);
    umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 800, 600}, 800, 600, 1.0f);
    umber_studio_pin_card_view cv = {0};
    assert(umber_studio_pins_card_view(pins, &cv) == 1);
    umber_rect old_rem = cv.remove_box;
    umber_studio_pins_set_open(pins, 1);
    assert(umber_studio_pins_card_view(pins, &cv) == 0);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_DOWN, old_rem.x + 4.0f, old_rem.y + 4.0f, &out_idx) !=
           UMBER_STUDIO_PIN_EV_REMOVED);
    assert(umber_studio_pins_count(pins) == 2);

    /* Missed drop release must not stick drag on the next click of an existing pin. */
    umber_studio_pins_set_open(pins, -1);
    umber_studio_pins_set_armed(pins, 1);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_DOWN, 650.0f, 500.0f, &out_idx) ==
           UMBER_STUDIO_PIN_EV_DROP_REQUEST);
    umber_studio_pins_set_armed(pins, 0);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_DOWN, 200.0f, 150.0f, &out_idx) ==
           UMBER_STUDIO_PIN_EV_CONSUMED);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_UP, 200.0f, 150.0f, &out_idx) ==
           UMBER_STUDIO_PIN_EV_OPENED);
    assert(umber_studio_pins_open_index(pins) == 0 && !umber_studio_pins_dragging(pins));
    float orig_x = umber_studio_pins_get(pins, 0)->resolved_x;
    umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_MOVE, 225.0f, 160.0f, &out_idx);
    assert(fabsf(umber_studio_pins_get(pins, 0)->resolved_x - orig_x) < 1e-4f);

    /* Long accepted note (605 bytes, 601 rows) scrolls past 512 and draws TAIL. */
    char long_note[700];
    long_note[0] = 'a';
    memset(long_note + 1, '\n', 600);
    memcpy(long_note + 601, "TAIL", 5);
    umber_studio_pins_set_text(pins, 0, long_note);
    umber_studio_pins_set_open(pins, 0);
    rc.count = 0;
    umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 220, 130}, 220, 130, 1.0f);
    assert(umber_studio_pins_card_view(pins, &cv) == 1);
    assert(cv.wrapped_count == 601 && cv.caret_piece == 600 && cv.caret_visible == 1);
    int saw_tail = 0;
    for (int i = 0; i < rc.count; i++) {
        if (rc.ops[i].kind == OP_TEXT_MONO && strcmp(rc.ops[i].text, "TAIL") == 0) {
            saw_tail = 1;
            break;
        }
    }
    assert(saw_tail == 1);
    umber_studio_pins_close(pins);
    umber_studio_close(st);
}

static void test_pins_tight_viewport_and_leave(umber *measure_core) {
    umber_studio_config cfg = {.measure_core = measure_core};
    umber_studio_ctx *st = umber_studio_open(&cfg);
    umber_studio_pins *pins = umber_studio_pins_open();
    assert(st != NULL && pins != NULL);
    rec_canvas rc = {0};
    umber_studio_canvas_ops ops = make_rec_ops(&rc);
    int out_idx = -1;
    umber_studio_pin a = {.view = "v", .theme = "dark", .node_id = 10, .u = 0.5f, .v = 0.5f};
    snprintf(a.node_label, sizeof a.node_label, "A");
    assert(umber_studio_pins_add(pins, &a) == 0);
    umber_studio_pins_set_resolved(pins, 0, 1, 100.0f, 30.0f, (umber_rect){80, 10, 40, 40},
                                   (umber_rect){0, 0, 220, 58});
    umber_studio_pins_set_text(pins, 0, "short");
    umber_studio_pins_set_open(pins, 0);

    /* 220x58 fully clipped body reports fits == 0, caret_visible == 0, and clamped tooltip. */
    umber_studio_pins_draw_marks(pins, st, &ops, (umber_rect){0, 0, 220, 58}, 220, 58, 1.0f);
    umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 220, 58}, 220, 58, 1.0f);
    umber_studio_pin_card_view cv = {0};
    assert(umber_studio_pins_card_view(pins, &cv) == 1 && cv.fits == 0 && cv.caret_visible == 0);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_MOVE, cv.retake_box.x + 4.0f, cv.retake_box.y + 4.0f,
                                     &out_idx) == UMBER_STUDIO_PIN_EV_CONSUMED);
    rc.count = 0;
    umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 220, 58}, 220, 58, 1.0f);
    int tip_checked = 0;
    for (int i = 0; i < rc.count; i++) {
        if (rc.ops[i].kind == OP_FILL && rc.ops[i].rgba == 0xFAF0F0F0u) {
            assert(rc.ops[i].x >= 0.0f && rc.ops[i].y >= 0.0f);
            assert(rc.ops[i].x + rc.ops[i].w <= 220.0f && rc.ops[i].y + rc.ops[i].h <= 58.0f);
            tip_checked++;
        }
    }
    assert(tip_checked == 1);

    /* Narrow 130x130 tooltip fits horizontally; PTR_LEAVE returns CONSUMED once then NONE. */
    umber_studio_pins_draw_marks(pins, st, &ops, (umber_rect){0, 0, 130, 130}, 130, 130, 1.0f);
    umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 130, 130}, 130, 130, 1.0f);
    assert(umber_studio_pins_card_view(pins, &cv) == 1);
    umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_MOVE, cv.retake_box.x + 2.0f, cv.retake_box.y + 2.0f,
                              &out_idx);
    rc.count = 0;
    umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 130, 130}, 130, 130, 1.0f);
    tip_checked = 0;
    for (int i = 0; i < rc.count; i++) {
        if (rc.ops[i].kind == OP_FILL && rc.ops[i].rgba == 0xFAF0F0F0u) {
            assert(rc.ops[i].x >= 0.0f && rc.ops[i].x + rc.ops[i].w <= 130.0f);
            assert(rc.ops[i].y >= 0.0f && rc.ops[i].y + rc.ops[i].h <= 130.0f);
            tip_checked++;
        }
    }
    assert(tip_checked == 1);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_LEAVE, 0.0f, 0.0f, &out_idx) ==
           UMBER_STUDIO_PIN_EV_CONSUMED);
    assert(umber_studio_pins_pointer(pins, st, UMBER_STUDIO_PTR_LEAVE, 0.0f, 0.0f, &out_idx) ==
           UMBER_STUDIO_PIN_EV_NONE);
    umber_studio_pins_draw_card(pins, st, &ops, (umber_rect){0, 0, 0, 0}, 0, 0, 1.0f);
    assert(umber_studio_pins_card_view(pins, &cv) == 1 && cv.fits == 0 && cv.caret_visible == 0);
    umber_studio_pins_close(pins);
    umber_studio_close(st);
}

static void test_isolate_and_thumb(void) {
    umber_studio_isolate *iso = umber_studio_isolate_open();
    assert(iso != NULL);
    umber_studio_isolate_set_zoom(iso, UMBER_STUDIO_ZOOM_2X);
    assert(umber_studio_isolate_zoom_scale(iso) == 2.0f);
    umber_studio_isolate_tick(iso, 0.5f);
    float px = 0.0f, py = 0.0f;
    umber_studio_isolate_pan_get(iso, &px, &py);
    assert(px > 0.0f && py > 0.0f);

    /* All 8 procedural backdrops + atomic refcount + scrolling phase. */
    for (int k = 0; k < UMBER_STUDIO_BACKDROP_COUNT; k++) {
        assert(umber_studio_backdrop_from_name(umber_studio_backdrop_name(k)) == k);
        umber_studio_backdrop *bg = umber_studio_backdrop_build(k, 320.0f, 200.0f, px, py, 0, (uint32_t)(k + 1), 1024);
        assert(bg != NULL && umber_studio_backdrop_count(bg) >= 1);
        if (k == UMBER_STUDIO_BG_SCROLLING) {
            assert(umber_studio_backdrop_stripes(bg) > 1);
        }
        umber_studio_backdrop_retain(bg);
        umber_studio_backdrop_release(bg);
        umber_studio_backdrop_release(bg);
    }

    /* Swatch strip 1x8 vs 2x4 auto-layout + non-overlapping caption bar. */
    umber_rect sw[8], cap;
    int cols = 0, rows = 0;
    umber_studio_isolate_swatch_layout(0, 0, 320.0f, 1.0f, sw, &cap, &cols, &rows);
    assert(cols == 8 && rows == 1 && cap.y >= sw[0].y + sw[0].h);
    umber_studio_isolate_swatch_layout(0, 0, 180.0f, 1.0f, sw, &cap, &cols, &rows);
    assert(cols == 4 && rows == 2 && cap.y >= sw[4].y + sw[4].h);

    /* 1-texel transparent-fringe RGB bleed preserves alpha==0 while copying RGB. */
    uint8_t tile[3 * 3 * 4];
    memset(tile, 0, sizeof tile);
    tile[(1 * 3 + 1) * 4 + 0] = 100;
    tile[(1 * 3 + 1) * 4 + 1] = 50;
    tile[(1 * 3 + 1) * 4 + 2] = 20;
    tile[(1 * 3 + 1) * 4 + 3] = 128;
    umber_studio_backdrop_bleed_fringe(tile, 3, 3);
    assert(tile[(1 * 3 + 1) * 4 + 0] == 199 && tile[(1 * 3 + 1) * 4 + 3] == 128);
    assert(tile[0] == 199 && tile[3] == 0);

    /* Telemetry HUD formatting. */
    umber_record rec = {.lenses = 2, .lens_fallbacks = 0, .draws = 4, .instances = 42, .gpu_ns = 1500000};
    umber_diagnostics diag = {.instances_before_optimization = 60, .instances_after_optimization = 42};
    char tlines[6][128];
    int tn = umber_studio_isolate_format_telemetry(&rec, &diag, "full", 2, 10, tlines, 6);
    assert(tn == 4 && strstr(tlines[0], "12 cmds") != NULL && strstr(tlines[3], "60->42") != NULL);

    /* Thumbnail crop-intersecting CRC32 dirty detector (incl. SHADOW reach and TURN span). */
    umber_command cmds[5] = {
        {.kind = UMBER_FILL, .x = 10, .y = 10, .w = 40, .h = 40, .colour = 0xff112233u},
        {.kind = UMBER_FILL, .x = 300, .y = 300, .w = 20, .h = 20, .colour = 0xff445566u},
        {.kind = UMBER_SHADOW, .x = 56, .y = 10, .w = 20, .h = 20, .colour = 0x80000000u, .p = {4.0f}},
        {.kind = UMBER_TURN, .x = 20, .y = 20, .w = 10, .h = 10, .ref = 1, .p = {45.0f}},
        {.kind = UMBER_FILL, .x = 250, .y = 250, .w = 10, .h = 10, .colour = 0xff123456u},
    };
    umber_frame fr = {.commands = cmds, .count = 5, .clear = 0xff000000u};
    umber_rect crop = {0, 0, 50, 50};
    uint32_t h0 = umber_studio_thumb_hash_frame(&fr, crop, 1, NULL);
    cmds[1].colour = 0xff778899u; /* outside crop -> CRC must not change */
    assert(umber_studio_thumb_hash_frame(&fr, crop, 1, NULL) == h0);
    cmds[2].colour = 0xa0000000u; /* shadow 4*reach=16 reaches into crop -> CRC must change! */
    uint32_t h1 = umber_studio_thumb_hash_frame(&fr, crop, 1, NULL);
    assert(h1 != h0);
    cmds[4].colour = 0xff654321u; /* inside active UMBER_TURN span -> hashed conservatively! */
    assert(umber_studio_thumb_hash_frame(&fr, crop, 1, NULL) != h1);

    /* Pure C11 bilinear aspect-fit + unpremultiply scaler. */
    uint8_t src[144 * 96 * 4];
    for (int i = 0; i < 144 * 96; i++) {
        src[4 * i + 0] = 128;
        src[4 * i + 1] = 64;
        src[4 * i + 2] = 0;
        src[4 * i + 3] = 128;
    }
    umber_studio_thumb_pixels out_px = {0};
    assert(umber_studio_thumb_scale_rgba(src, 144, 96, 144 * 4, 0, 0, 144, 96, 1, &out_px) == 1);
    assert(out_px.width == UMBER_STUDIO_THUMB_WIDTH && out_px.height == UMBER_STUDIO_THUMB_HEIGHT);
    uint8_t *p0 = (uint8_t *)out_px.rgba;
    assert(p0[0] == 255 && p0[1] == 128 && p0[2] == 0 && p0[3] == 128);

    /* Thumbnail state machine: urgent capture, 200ms throttle, suppression, SKIPPED recovery. */
    umber_studio_thumb *th = umber_studio_thumb_open();
    assert(th != NULL);
    umber_studio_thumb_set_target(th, 2, 42, (umber_rect){0, 0, 50, 50});
    umber_studio_thumb_crop req = {0};
    assert(umber_studio_thumb_prepare(th, 1, &fr, NULL, (umber_rect){0, 0, 200, 200}, 1.0f, 1, NULL, 1000, &req) == 1);
    umber_studio_thumb_begin(th, req.seq, 1000);
    assert(umber_studio_thumb_on_record_flags(th, req.seq, UMBER_RECORD_SKIPPED) == 1);
    assert(umber_studio_thumb_due_ms(th, 1, 1250) == 0);
    umber_studio_thumb_set_suppressed(th, 1);
    assert(umber_studio_thumb_due_ms(th, 1, 1300) == -1);
    umber_studio_thumb_set_suppressed(th, 0);
    assert(umber_studio_thumb_due_ms(th, 1, 1300) == 0);
    umber_studio_thumb_close(th);
    umber_studio_isolate_close(iso);
}

static void test_vulkan_overlay_target_and_backdrops(const char *font_path) {
    char why[256] = "";
    umber_vulkan_options opts = {.cpu = 1, .validation = 1};
    umber_backend *b = umber_vulkan_open(&opts, why, sizeof why);
    assert(b != NULL);
    umber_face face = {.path = font_path, .weight = 400, .family = 0, .group = 0};
    umber *g = umber_open(b, &face, 1, why, sizeof why);
    assert(g != NULL);
    umber *mcore = umber_open(NULL, &face, 1, why, sizeof why);
    assert(mcore != NULL);

    umber_target *t1 = umber_offscreen_target(b, 640, 480, why, sizeof why);
    umber_target *t2 = umber_offscreen_target(b, 320, 240, why, sizeof why);
    assert(t1 != NULL && t2 != NULL);

    umber_studio_config cfg = {
        .measure_core = mcore,
        .ui_family = 0,
        .mono_family = 0,
        .inspector_family = 0,
        .features = UMBER_STUDIO_FEAT_ALL,
        .overlay_target = t1,
    };
    umber_studio_ctx *st = umber_studio_open(&cfg);
    assert(st != NULL);
    umber_studio_set_frame(st, 1, 1, 0, (umber_rect){0, 0, 640, 480}, (umber_rect){300, 12, 328, 456}, "unframed",
                           UMBER_STUDIO_DOCK_RIGHT, 1, 0, 0, 0, 0, "inspector", "Root", "");
    umber_studio_inspector_show(st, UMBER_INSPECT_BOXES | UMBER_INSPECT_TOTALS, UMBER_HEAT_CPU);
    umber_recording(g, UMBER_RECORD_ELEMENTS | UMBER_RECORD_DIAGNOSTICS);
    assert(umber_overlay(g, umber_studio_draw_overlay, st) == 1);

    umber_command scene_cmd = {
        .kind = UMBER_FILL, .element = 7, .x = 20, .y = 20, .w = 120, .h = 80, .colour = 0xff336699u};
    umber_frame fr = {.commands = &scene_cmd, .count = 1, .clear = 0xff101218u};
    umber_record rec2 = {0};
    assert(umber_draw(g, t2, &fr, &rec2) == 1);
    assert(rec2.overlay_commands == 0); /* overlay_target == t1 skipped t2! */

    umber_record rec1 = {0};
    umber_target_capture(t1);
    assert(umber_draw(g, t1, &fr, &rec1) == 1);
    assert(rec1.overlay_commands > 0);
    assert(umber_finish(g, &rec1) == 1);

    umber_diagnostics diag = {0};
    assert(umber_frame_diagnostics(g, &rec1, &diag) == 1);
    umber_studio_update_diagnostics(st, &rec1, &diag, 0);

    /* Verify async thumbnail target poll on captured offscreen frame. */
    umber_studio_thumb *th = umber_studio_thumb_open();
    umber_studio_thumb_set_target(th, 2, 1, (umber_rect){20, 20, 120, 80});
    umber_studio_thumb_crop req = {0};
    assert(umber_studio_thumb_prepare(th, 1, &fr, NULL, (umber_rect){0, 0, 640, 480}, 1.0f, 0, NULL, 5000, &req) == 1);
    umber_studio_thumb_begin(th, req.seq, 5000);
    assert(umber_studio_thumb_poll_target(th, t1, req.x, req.y, req.w, req.h, 5005) == 1);
    umber_studio_thumb_pixels px = {0};
    uint64_t rev = 0;
    assert(umber_studio_thumb_pixels_get(th, &px, &rev) == 1 && rev == 1 && px.width > 0);
    umber_studio_thumb_close(th);

    /* Verify resident pre-lens backdrop cache emits 1 static / 2 scrolling UMBER_IMAGE commands. */
    assert(umber_overlay(g, NULL, NULL) == 1);
    umber_studio_backdrop_cache *cache = umber_studio_backdrop_cache_open(100, 101, 102);
    umber_studio_backdrop *sbg = umber_studio_backdrop_build(UMBER_STUDIO_BG_CHECKER, 160, 120, 0, 0, 0, 1, 512);
    umber_command out_cmds[8];
    int n_static =
        umber_studio_backdrop_cache_emit(cache, g, b, sbg, (umber_studio_backdrop_pan){0}, 1.0f, 0, 0, 0, out_cmds, 8);
    assert(n_static == 1 && out_cmds[0].kind == UMBER_IMAGE && out_cmds[0].ref == 100);
    umber_studio_backdrop *mbg = umber_studio_backdrop_build(UMBER_STUDIO_BG_SCROLLING, 160, 120, 0, 0, 0, 2, 512);
    int n_scroll = umber_studio_backdrop_cache_emit(cache, g, b, mbg, umber_studio_backdrop_scroll_phase(10.0f, 5.0f),
                                                    1.0f, 0, 0, 0, out_cmds, 8);
    assert(n_scroll == 2 && out_cmds[0].kind == UMBER_IMAGE && out_cmds[1].kind == UMBER_IMAGE);
    umber_studio_backdrop_release(sbg);
    umber_studio_backdrop_release(mbg);
    umber_studio_backdrop_cache_close(cache, g);

    uint32_t v_err = 0, v_warn = 0;
    umber_vulkan_validation(b, &v_err, &v_warn);
    assert(v_err == 0 && v_warn == 0);

    umber_studio_close(st);
    umber_target_close(t2);
    umber_target_close(t1);
    umber_close(mcore);
    umber_close(g);
    umber_backend_close(b);
}

static void test_questions_and_compact_actions(umber *measure_core) {
    assert((UMBER_STUDIO_FEAT_ALL & UMBER_STUDIO_FEAT_QUESTIONS) == 0);
    umber_studio_config cfg = {
        .measure_core = measure_core,
        .features = UMBER_STUDIO_FEAT_ALL | UMBER_STUDIO_FEAT_QUESTIONS,
    };
    umber_studio_ctx *st = umber_studio_open(&cfg);
    assert(st != NULL);

    umber_studio_push_action(st, UMBER_STUDIO_ACT_TOGGLE_COMPACT, 0, "", "", "", "", 1);
    umber_studio_push_action(st, UMBER_STUDIO_ACT_ISOLATE_KIND, 0, "", "", "", "confirm-dialog", 0);
    umber_studio_action act = {0};
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_TOGGLE_COMPACT &&
           act.kind == UMBER_STUDIO_ACT_TOGGLE_COMPACT && act.flag == 1);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_ISOLATE_KIND &&
           act.kind == UMBER_STUDIO_ACT_ISOLATE_KIND && strcmp(act.val, "confirm-dialog") == 0);
    assert(umber_studio_poll_action(st, &act) == UMBER_STUDIO_ACT_NONE);

    umber_studio_questions *q = umber_studio_questions_open();
    assert(q != NULL);
    umber_studio_question_mark marks[3] = {
        {.x = 240.0f,
         .y = 180.0f,
         .box = {200.0f, 160.0f, 80.0f, 40.0f},
         .view = {0.0f, 0.0f, 800.0f, 600.0f},
         .number = 1,
         .kind = UMBER_STUDIO_QUESTION_ON_ELEMENT},
        {.x = 950.0f,
         .y = 260.0f,
         .box = {920.0f, 240.0f, 60.0f, 40.0f},
         .view = {0.0f, 0.0f, 800.0f, 600.0f},
         .number = 2,
         .kind = UMBER_STUDIO_QUESTION_ON_ELEMENT},
        {.x = 0.0f,
         .y = 0.0f,
         .box = {0.0f, 0.0f, 0.0f, 0.0f},
         .view = {0.0f, 0.0f, 800.0f, 600.0f},
         .number = 3,
         .kind = UMBER_STUDIO_QUESTION_ON_SCREEN},
    };
    umber_studio_questions_set_marks(q, 3, marks, 0, 0);

    rec_canvas rc;
    umber_studio_canvas_ops ops = make_rec_ops(&rc);
    umber_studio_questions_draw_marks(q, st, &ops, 800, 600, 1.0f);
    assert(rc.count > 0);

    umber_rect lit = {0};
    assert(umber_studio_questions_pointed(q, &lit) == 1 && lit.w > 0.0f && lit.h > 0.0f);
    umber_rect mboxes[4];
    assert(umber_studio_questions_mark_boxes(q, mboxes, 4) == 3);
    assert(mboxes[0].w > 0.0f && mboxes[1].w > 0.0f && mboxes[2].w > 0.0f);
    assert(umber_studio_questions_pin_at(q, mboxes[0].x + mboxes[0].w * 0.5f, mboxes[0].y + mboxes[0].h * 0.5f) == 0);
    assert(umber_studio_questions_pin_at(q, mboxes[1].x + mboxes[1].w * 0.5f, mboxes[1].y + mboxes[1].h * 0.5f) == 1);

    static const char *const LINES[] = {
        "Question #1 — spacing", "1. Keep current spacing",       "2. Tighten to 8px",
        "3. Custom: 10px",       "Enter to answer, Esc to close",
    };
    static const int TONES[] = {0, 0, 2, 0, 1};
    static const int ROWS[] = {-1, 0, 1, 2, UMBER_STUDIO_QUESTION_ROW_FOOT};
    umber_studio_question_card_desc card = {
        .open = 1,
        .placed = 1,
        .x = 240.0f,
        .y = 180.0f,
        .line_count = 5,
        .lines = LINES,
        .tones = TONES,
        .rows = ROWS,
        .chosen = 1,
        .answer_label = "Answer",
        .fresh = 1,
        .follow = 1,
        .pages = 0,
        .caret_line = 3,
        .caret_column = 12,
    };
    umber_studio_questions_set_card(q, &card);
    rc.count = 0;
    umber_studio_questions_draw_card(q, st, &ops, 800, 600, 1.0f);
    assert(rc.count > 0);

    umber_rect cboxes[8];
    int nrows = umber_studio_questions_card_boxes(q, st, cboxes, 8);
    assert(nrows == 3);
    assert(cboxes[0].w > 0.0f && cboxes[1].w > 0.0f && cboxes[2].w > 0.0f && cboxes[3].w > 0.0f);

    umber_studio_question_card_view view = {0};
    assert(umber_studio_questions_card_view(q, st, &view) == 0);
    assert(view.body >= 3 && view.fits >= 3 && (view.seen_mask & 0x7) == 0x7 && view.caret_piece >= 0);

    umber_studio_questions_reset(q);
    assert(umber_studio_questions_card_view(q, st, &view) == -1);
    umber_studio_questions_close(q);
    umber_studio_close(st);
}

int main(int argc, char **argv) {
    assert(argc >= 3);
    if (argc >= 4 && argv[3][0] != '\0') {
        void *icd = dlopen(argv[3], RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
        assert(icd != NULL && dlclose(icd) == 0);
    }
    const char *font_path = argv[1];
    const char *scratch_dir = argv[2];
    char why[256] = "";
    umber_face face = {.path = font_path, .weight = 400, .family = 0, .group = 0};
    umber *mcore = umber_open(NULL, &face, 1, why, sizeof why);
    assert(mcore != NULL);

    test_framing_and_contract(mcore);
    test_widgets_card_metrics_and_actions(mcore);
    test_questions_and_compact_actions(mcore);
    test_pins_grapheme_field_and_json(mcore, scratch_dir);
    test_pins_drop_switch_and_long_note(mcore);
    test_pins_tight_viewport_and_leave(mcore);
    test_isolate_and_thumb();
    test_vulkan_overlay_target_and_backdrops(font_path);

    umber_close(mcore);
    printf("test_studio OK\n");
    return 0;
}
